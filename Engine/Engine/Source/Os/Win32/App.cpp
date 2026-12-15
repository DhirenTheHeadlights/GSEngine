module gse.os:app_impl;

import std;

import gse.log;
import gse.time;
import gse.win32;

import :app;

namespace gse::app {
	constexpr int relaunch_attempts = 20;
	constexpr auto relaunch_retry_delay = std::chrono::milliseconds(250);
	constexpr std::wstring_view supervisor_option = L"--engine-supervisor=";
	constexpr int max_restart_streak = 5;

	struct launch_command {
		std::filesystem::path application;
		std::wstring base_line;
		std::wstring handoff_line;
		std::filesystem::path working_dir;
		std::vector<void*> handles;
		relaunch_reason reason = relaunch_reason::handover;
	};

	struct supervisor_link {
		void* pipe = nullptr;
		void* process = nullptr;
	};

	struct supervised_child {
		void* process = nullptr;
		void* pipe = nullptr;
	};

	struct relaunch_requested {
		launch_command command;
	};

	struct closed {};

	struct crashed {
		std::uint32_t code = 0;
	};

	using child_exit = std::variant<relaunch_requested, closed, crashed>;

	auto link_from_command_line() -> std::optional<supervisor_link>;

	auto without_prefixes(
		std::wstring line,
		std::span<const std::wstring> prefixes
	) -> std::wstring;

	auto resolve(
		const relaunch_plan& plan
	) -> launch_command;

	auto start_process(
		const launch_command& command,
		std::span<void* const> extra_handles,
		std::wstring_view extra_argument
	) -> void*;

	auto start_supervised(
		const launch_command& command
	) -> std::optional<supervised_child>;

	auto send_to_supervisor(
		const supervisor_link& link,
		const launch_command& command
	) -> void;

	auto drain(
		void* pipe
	) -> std::vector<std::byte>;

	auto parse(
		std::span<const std::byte> bytes
	) -> std::optional<launch_command>;

	auto exit_code_of(
		void* process
	) -> std::uint32_t;

	auto outcome_of(
		std::span<const std::byte> message,
		std::uint32_t code
	) -> child_exit;

	auto restart_of(
		const launch_command& command
	) -> launch_command;

	auto next_restart_streak(
		int streak,
		time uptime
	) -> int;

	auto append_value(
		std::vector<std::byte>& out,
		std::uint64_t value
	) -> void;

	auto append_text(
		std::vector<std::byte>& out,
		std::wstring_view text
	) -> void;

	auto read_value(
		std::span<const std::byte>& in
	) -> std::optional<std::uint64_t>;

	auto read_text(
		std::span<const std::byte>& in
	) -> std::optional<std::wstring>;
}

auto gse::app::link_from_command_line() -> std::optional<supervisor_link> {
	const std::wstring_view line = win32::GetCommandLineW();
	const std::size_t at = line.find(supervisor_option);
	if (at == std::wstring_view::npos) {
		return std::nullopt;
	}
	wchar_t* end = nullptr;
	const std::uint64_t pipe = std::wcstoull(line.data() + at + supervisor_option.size(), &end, 10);
	const std::uint64_t process = std::wcstoull(end + 1, nullptr, 10);
	return supervisor_link{
		.pipe = reinterpret_cast<void*>(pipe),
		.process = reinterpret_cast<void*>(process),
	};
}

auto gse::app::without_prefixes(std::wstring line, const std::span<const std::wstring> prefixes) -> std::wstring {
	for (const std::wstring& prefix : prefixes) {
		for (std::size_t at = line.find(prefix); at != std::wstring::npos; at = line.find(prefix, at)) {
			const std::size_t end = line.find_first_of(L" \t", at);
			const std::size_t begin = at > 0 && (line[at - 1] == L' ' || line[at - 1] == L'\t') ? at - 1 : at;
			line.erase(begin, end == std::wstring::npos ? std::wstring::npos : end - begin);
			at = begin;
		}
	}
	return line;
}

auto gse::app::resolve(const relaunch_plan& plan) -> launch_command {
	launch_command command{
		.handles = plan.handles,
	};
	for (const std::wstring& argument : plan.handoff_arguments) {
		command.handoff_line += L" " + argument;
	}

	if (const relaunch_self* self = std::get_if<relaunch_self>(&plan.target)) {
		std::vector<std::wstring> dropped = plan.dropped_prefixes;
		dropped.emplace_back(supervisor_option);
		command.application = self->image;
		command.reason = self->reason;
		command.base_line = without_prefixes(win32::GetCommandLineW(), dropped);
		for (const std::wstring& argument : plan.pinned_arguments) {
			if (command.base_line.find(argument) == std::wstring::npos) {
				command.base_line += L" " + argument;
			}
		}
		return command;
	}

	const relaunch_program& program = std::get<relaunch_program>(plan.target);
	command.working_dir = program.working_dir;
	command.base_line = L"\"" + program.executable.wstring() + L"\"";
	for (const std::filesystem::path& argument : program.arguments) {
		command.base_line += L" \"" + argument.wstring() + L"\"";
	}
	if (program.arguments.empty()) {
		for (const std::wstring& argument : plan.pinned_arguments) {
			command.base_line += L" " + argument;
		}
	}
	return command;
}

auto gse::app::start_process(const launch_command& command, const std::span<void* const> extra_handles, const std::wstring_view extra_argument) -> void* {
	using namespace gse::win32;

	const std::array<void*, 3> std_handles{
		GetStdHandle(std_input_handle),
		GetStdHandle(std_output_handle),
		GetStdHandle(std_error_handle),
	};
	std::vector<void*> handles = command.handles;
	handles.insert(handles.end(), extra_handles.begin(), extra_handles.end());
	for (void* handle : std_handles) {
		if (valid_handle(handle) && !std::ranges::contains(handles, handle)) {
			handles.push_back(handle);
		}
	}

	std::vector<std::byte> attribute_memory;
	LPPROC_THREAD_ATTRIBUTE_LIST attribute_list = nullptr;
	if (!handles.empty()) {
		for (void* handle : handles) {
			SetHandleInformation(handle, handle_flag_inherit, handle_flag_inherit);
		}

		SIZE_T attribute_size = 0;
		InitializeProcThreadAttributeList(nullptr, 1, 0, &attribute_size);
		attribute_memory.resize(attribute_size);
		attribute_list = reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(attribute_memory.data());
		const bool prepared = InitializeProcThreadAttributeList(attribute_list, 1, 0, &attribute_size) && UpdateProcThreadAttribute(attribute_list, 0, proc_thread_attribute_handle_list, handles.data(), handles.size() * sizeof(void*), nullptr, nullptr);
		if (!prepared) {
			attribute_list = nullptr;
		}
	}

	const bool pass_std_handles = attribute_list != nullptr && std::ranges::any_of(std_handles, [](void* handle) {
		return valid_handle(handle);
	});
	STARTUPINFOEXW startup{
		.StartupInfo = {
			.cb = static_cast<DWORD>(attribute_list != nullptr ? sizeof(STARTUPINFOEXW) : sizeof(STARTUPINFOW)),
			.dwFlags = pass_std_handles ? startf_use_std_handles : 0u,
			.hStdInput = pass_std_handles ? std_handles[0] : nullptr,
			.hStdOutput = pass_std_handles ? std_handles[1] : nullptr,
			.hStdError = pass_std_handles ? std_handles[2] : nullptr,
		},
		.lpAttributeList = attribute_list,
	};

	const std::wstring line = command.base_line + command.handoff_line + std::wstring(extra_argument);
	std::vector<wchar_t> buffer(line.begin(), line.end());
	buffer.push_back(0);
	const std::wstring application = command.application.wstring();
	const std::wstring working = command.working_dir.wstring();

	void* started = nullptr;
	DWORD error = 0;
	for (int attempt = 0; attempt < relaunch_attempts && started == nullptr; ++attempt) {
		PROCESS_INFORMATION process{};
		if (CreateProcessW(application.empty() ? nullptr : application.c_str(), buffer.data(), nullptr, nullptr, attribute_list != nullptr ? 1 : 0, attribute_list != nullptr ? extended_startupinfo_present : 0u, nullptr, working.empty() ? nullptr : working.c_str(), &startup.StartupInfo, &process)) {
			CloseHandle(process.hThread);
			started = process.hProcess;
			if (attempt > 0) {
				log::println(
					log::level::warning,
					log::category::general,
					"relaunch: started '{}' on attempt {} (last win32 error {})",
					command.application.generic_display_string(),
					attempt + 1,
					error
				);
			}
		}
		else {
			error = GetLastError();
			std::this_thread::sleep_for(relaunch_retry_delay);
		}
	}

	if (attribute_list != nullptr) {
		DeleteProcThreadAttributeList(attribute_list);
	}
	if (started == nullptr) {
		log::println(
			log::level::error,
			log::category::general,
			"relaunch: could not start '{}' after {} attempts (win32 error {})",
			command.application.generic_display_string(),
			relaunch_attempts,
			error
		);
	}
	return started;
}

auto gse::app::start_supervised(const launch_command& command) -> std::optional<supervised_child> {
	using namespace gse::win32;

	void* read = nullptr;
	void* write = nullptr;
	if (!CreatePipe(&read, &write, nullptr, 0)) {
		log::println(
			log::level::error,
			log::category::general,
			"supervisor: could not create the child pipe (win32 error {})",
			GetLastError()
		);
		return std::nullopt;
	}
	void* self = nullptr;
	DuplicateHandle(
		GetCurrentProcess(),
		GetCurrentProcess(),
		GetCurrentProcess(),
		&self,
		process_dup_handle,
		0,
		0
	);

	const std::array<void*, 2> link{ write, self };
	const std::wstring argument = std::format(
		L" {}{},{}",
		supervisor_option,
		reinterpret_cast<std::uintptr_t>(write),
		reinterpret_cast<std::uintptr_t>(self)
	);
	void* process = start_process(command, link, argument);

	CloseHandle(write);
	CloseHandle(self);
	for (void* handle : command.handles) {
		CloseHandle(handle);
	}
	if (process == nullptr) {
		CloseHandle(read);
		return std::nullopt;
	}
	return supervised_child{
		.process = process,
		.pipe = read,
	};
}

auto gse::app::send_to_supervisor(const supervisor_link& link, const launch_command& command) -> void {
	std::vector<std::byte> message;
	append_value(message, std::to_underlying(command.reason));
	append_text(message, command.application.wstring());
	append_text(message, command.base_line);
	append_text(message, command.handoff_line);
	append_text(message, command.working_dir.wstring());
	append_value(message, command.handles.size());
	for (void* handle : command.handles) {
		append_value(message, reinterpret_cast<std::uintptr_t>(handle));
	}

	win32::DWORD written = 0;
	if (!win32::WriteFile(link.pipe, message.data(), static_cast<win32::DWORD>(message.size()), &written, nullptr) || written != message.size()) {
		log::println(
			log::level::error,
			log::category::general,
			"relaunch: could not hand the relaunch to the supervisor (win32 error {})",
			win32::GetLastError()
		);
	}
	win32::CloseHandle(link.pipe);
}

auto gse::app::drain(void* pipe) -> std::vector<std::byte> {
	std::vector<std::byte> bytes;
	std::array<std::byte, 4096> chunk{};
	win32::DWORD read = 0;
	while (win32::ReadFile(pipe, chunk.data(), static_cast<win32::DWORD>(chunk.size()), &read, nullptr) && read > 0) {
		bytes.insert(bytes.end(), chunk.begin(), chunk.begin() + read);
	}
	return bytes;
}

auto gse::app::parse(std::span<const std::byte> bytes) -> std::optional<launch_command> {
	const std::optional<std::uint64_t> reason = read_value(bytes);
	const std::optional<std::wstring> application = read_text(bytes);
	const std::optional<std::wstring> base_line = read_text(bytes);
	const std::optional<std::wstring> handoff_line = read_text(bytes);
	const std::optional<std::wstring> working_dir = read_text(bytes);
	const std::optional<std::uint64_t> count = read_value(bytes);
	if (!reason || !application || !base_line || !handoff_line || !working_dir || !count) {
		return std::nullopt;
	}

	launch_command command{
		.application = *application,
		.base_line = *base_line,
		.handoff_line = *handoff_line,
		.working_dir = *working_dir,
		.reason = static_cast<relaunch_reason>(*reason),
	};
	for (std::uint64_t i = 0; i < *count; ++i) {
		const std::optional<std::uint64_t> handle = read_value(bytes);
		if (!handle) {
			return std::nullopt;
		}
		command.handles.push_back(reinterpret_cast<void*>(*handle));
	}
	return command;
}

auto gse::app::exit_code_of(void* process) -> std::uint32_t {
	win32::WaitForSingleObject(process, win32::infinite);
	win32::DWORD code = 0;
	win32::GetExitCodeProcess(process, &code);
	return code;
}

auto gse::app::outcome_of(const std::span<const std::byte> message, const std::uint32_t code) -> child_exit {
	if (std::optional<launch_command> command = parse(message)) {
		return relaunch_requested{
			.command = std::move(*command),
		};
	}
	if (code == 0) {
		return closed{};
	}
	return crashed{
		.code = code,
	};
}

auto gse::app::restart_of(const launch_command& command) -> launch_command {
	return {
		.application = command.application,
		.base_line = command.base_line,
		.working_dir = command.working_dir,
		.reason = relaunch_reason::recovery,
	};
}

auto gse::app::next_restart_streak(const int streak, const time uptime) -> int {
	if (uptime >= seconds(120.f)) {
		return 1;
	}
	return streak + 1;
}

auto gse::app::append_value(std::vector<std::byte>& out, const std::uint64_t value) -> void {
	const auto bytes = std::bit_cast<std::array<std::byte, sizeof(value)>>(value);
	out.insert(out.end(), bytes.begin(), bytes.end());
}

auto gse::app::append_text(std::vector<std::byte>& out, const std::wstring_view text) -> void {
	append_value(out, text.size());
	const auto* begin = reinterpret_cast<const std::byte*>(text.data());
	out.insert(out.end(), begin, begin + text.size() * sizeof(wchar_t));
}

auto gse::app::read_value(std::span<const std::byte>& in) -> std::optional<std::uint64_t> {
	if (in.size() < sizeof(std::uint64_t)) {
		return std::nullopt;
	}
	std::array<std::byte, sizeof(std::uint64_t)> bytes{};
	std::ranges::copy(in.first(bytes.size()), bytes.begin());
	in = in.subspan(bytes.size());
	return std::bit_cast<std::uint64_t>(bytes);
}

auto gse::app::read_text(std::span<const std::byte>& in) -> std::optional<std::wstring> {
	const std::optional<std::uint64_t> length = read_value(in);
	if (!length || in.size() < *length * sizeof(wchar_t)) {
		return std::nullopt;
	}
	std::wstring text(*length, L'\0');
	std::memcpy(text.data(), in.data(), *length * sizeof(wchar_t));
	in = in.subspan(*length * sizeof(wchar_t));
	return text;
}

auto gse::app::carry_handle_into_next(void* handle) -> void* {
	const std::optional<supervisor_link> link = link_from_command_line();
	if (!link) {
		return handle;
	}
	void* carried = nullptr;
	if (!win32::DuplicateHandle(win32::GetCurrentProcess(), handle, link->process, &carried, 0, 1, win32::duplicate_same_access | win32::duplicate_close_source)) {
		log::println(
			log::level::error,
			log::category::general,
			"relaunch: could not carry a handle to the supervisor (win32 error {})",
			win32::GetLastError()
		);
	}
	return carried;
}

auto gse::app::start_relaunch(const relaunch_plan& plan) -> void {
	const launch_command command = resolve(plan);
	if (const std::optional<supervisor_link> link = link_from_command_line()) {
		send_to_supervisor(*link, command);
		return;
	}
	if (void* process = start_process(command, {}, {})) {
		win32::CloseHandle(process);
	}
}

auto gse::app::become_supervisor() -> std::optional<int> {
	if (const std::optional<supervisor_link> link = link_from_command_line()) {
		win32::SetHandleInformation(link->pipe, win32::handle_flag_inherit, 0);
		win32::SetHandleInformation(link->process, win32::handle_flag_inherit, 0);
		return std::nullopt;
	}

	launch_command next{
		.application = os::current_executable(),
		.base_line = win32::GetCommandLineW(),
	};
	int streak = 0;
	while (true) {
		const std::optional<supervised_child> child = start_supervised(next);
		if (!child) {
			return 3;
		}

		clock alive;
		const std::vector<std::byte> message = drain(child->pipe);
		const std::uint32_t code = exit_code_of(child->process);
		win32::CloseHandle(child->pipe);
		win32::CloseHandle(child->process);

		child_exit ended = outcome_of(message, code);
		if (std::holds_alternative<closed>(ended)) {
			return 0;
		}

		relaunch_requested* request = std::get_if<relaunch_requested>(&ended);
		const relaunch_reason reason = request ? request->command.reason : relaunch_reason::recovery;
		if (reason == relaunch_reason::handover) {
			streak = 0;
		}
		else {
			const time uptime = alive.elapsed();
			streak = next_restart_streak(streak, uptime);
			if (streak > max_restart_streak) {
				log::println(
					log::level::error,
					log::category::runtime,
					"supervisor: child exited with code {} {::s} after launch, after {} consecutive restarts - not restarting again",
					code,
					uptime,
					max_restart_streak
				);
				return static_cast<int>(code);
			}
			log::println(
				log::level::error,
				log::category::runtime,
				"supervisor: child exited with code {} {::s} after launch - restarting ({}/{})",
				code,
				uptime,
				streak,
				max_restart_streak
			);
		}

		next = request ? std::move(request->command) : restart_of(next);
	}
}
