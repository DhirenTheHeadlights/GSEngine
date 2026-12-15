module gse.ide.agent:session_impl;

import std;
import gse;
import gse.win32;
import gse.win32.environment;

import gse.ide.analysis;
import gse.ide.build;
import gse.ide.config;

import :blame;
import :chats;
import :layout;
import :model;
import :phase;
import :session;
import :stream;

namespace {
	std::atomic_bool token_prompt_requested = false;

	auto repoint_goal_record(gse::ide::agent::session& s) -> void {
		if (!s.goal || s.goal->record.empty()) {
			return;
		}
		std::error_code ec;
		if (std::filesystem::exists(s.goal->record, ec)) {
			return;
		}
		std::filesystem::path relocated = gse::ide::config::worktree_for(s.cwd).project_root / "docs" / s.goal->record.filename();
		if (!std::filesystem::exists(relocated, ec)) {
			return;
		}
		gse::log::println(gse::log::level::info, gse::log::category::task, "agent: chat '{}' goal record '{}' is missing - using '{}'", s.name, s.goal->record.generic_display_string(), relocated.generic_display_string());
		s.goal->record = std::move(relocated);
	}
}

auto gse::ide::agent::request_token_prompt() -> void {
	token_prompt_requested.store(true);
}

auto gse::ide::agent::take_token_prompt_request() -> bool {
	return token_prompt_requested.exchange(false);
}

auto gse::ide::agent::open_token_prompt(data& d) -> void {
	if (!std::holds_alternative<token_entry>(d.token_prompt)) {
		d.token_prompt = token_entry{};
	}
}

auto gse::ide::agent::save_agent_token(const std::string_view token) -> bool {
	const std::wstring value(token.begin(), token.end());
	if (!win32::write_user_registry_string(L"Environment", oauth_token_name.data(), value.c_str())) {
		return false;
	}
	return win32::SetEnvironmentVariableW(oauth_token_name.data(), value.c_str()) != 0;
}

auto gse::ide::agent::agent_credentials() -> credentials {
	// Prefer the saved user value so an editor launched by an older parent
	// process still picks up a token changed in the editor.
	std::wstring value = win32::user_environment_value(oauth_token_name);
	if (value.empty()) {
		value = environment_value(oauth_token_name);
	}
	if (value.empty()) {
		return {};
	}

	return {
		.environment = win32::environment_with_variable(oauth_token_name, value),
		.token_value = std::string(value.begin(), value.end()),
		.token = true,
	};
}

auto gse::ide::agent::sessions_path() -> std::filesystem::path {
	return config::project_state_dir() / "agent_sessions.bin";
}

auto gse::ide::agent::save_sessions(const data& d) -> void {
	std::ostringstream out(std::ios::binary);
	binary_writer writer(out, sessions_magic, sessions_version);
	writer & d.sessions & d.active & d.chat_names & d.overview_active & d.closed & d.next_id;
	layout_store::replace(sessions_path(), std::move(out).str());
}

auto gse::ide::agent::load_sessions(data& d) -> void {
	const std::filesystem::path path = sessions_path();
	std::ifstream in(path, std::ios::binary);
	if (!in) {
		return;
	}

	binary_reader reader(in);
	std::uint32_t magic = 0;
	std::uint32_t version = 0;
	std::uint32_t epoch = 0;
	reader & magic & version & epoch;
	if (magic != sessions_magic || epoch != archive_format_epoch) {
		log::println(log::level::warning, log::category::task, "agent: '{}' is magic {:#x} epoch {}, expected magic {:#x} epoch {} - previous sessions were dropped", path.generic_display_string(), magic, epoch, sessions_magic, archive_format_epoch);
		return;
	}
	if (version > sessions_version) {
		log::println(log::level::warning, log::category::task, "agent: '{}' is version {}, newer than this editor's version {} - previous sessions were dropped", path.generic_display_string(), version, sessions_version);
		return;
	}
	if (version < first_schema_sessions_version) {
		log::println(log::level::warning, log::category::task, "agent: '{}' is version {}, written before the schema was embedded at version {} - previous sessions were dropped", path.generic_display_string(), version, first_schema_sessions_version);
		return;
	}

	std::vector<session> restored;
	std::uint32_t active = 0;
	std::unordered_map<std::string, std::string> names;
	bool overview = true;
	std::vector<session> closed;
	std::uint32_t issued = 0;
	reader & restored & active;
	if (version >= chat_names_sessions_version) {
		reader & names;
	}
	if (version >= overview_sessions_version) {
		reader & overview;
	}
	if (version >= closed_sessions_version) {
		reader & closed;
	}
	if (version >= next_id_sessions_version) {
		reader & issued;
	}
	if (!reader.valid()) {
		log::println(log::level::error, log::category::task, "agent: could not read '{}' - previous sessions were dropped", path.generic_display_string());
		return;
	}

	for (const std::string& skipped : reader.skipped_fields()) {
		log::println(log::level::warning, log::category::task, "agent: '{}' was written at version {}, dropping field {}", path.generic_display_string(), version, skipped);
	}

	d.sessions = std::move(restored);
	d.active = active;
	d.chat_names = std::move(names);
	d.overview_active = overview;
	d.closed = std::move(closed);
	d.next_id = std::max(d.next_id, issued);
	for (session& s : d.sessions) {
		std::erase_if(s.unbuilt, [](const auto& entry) {
			return entry.second == 0;
		});
		std::erase_if(s.touched, [](const auto& entry) {
			return entry.second.mtime == 0;
		});
		if (s.sync) {
			s.kind = chat_kind::sync;
		}
		repoint_goal_record(s);
		attach_runtime(s);
		d.next_id = std::max(d.next_id, s.id);
	}
	for (session& s : d.closed) {
		repoint_goal_record(s);
		d.next_id = std::max(d.next_id, s.id);
	}
}

auto gse::ide::agent::adopt_inherited(data& d) -> void {
	for (const handoff& adopted : inherited_handoffs()) {
		if (!inherited_handle(adopted.output) || !inherited_handle(adopted.input)) {
			log::println(log::level::warning, log::category::task, "agent: session {} was handed off with handles this process never inherited - ignoring the stale argument", adopted.session);
			continue;
		}

		const auto match = std::ranges::find(d.sessions, adopted.session, &session::id);
		if (match != d.sessions.end() && !match->link) {
			adopt_session(*match, adopted);
			continue;
		}
		discard_handoff(adopted);
	}

	std::erase_if(d.sessions, [](const session& s) {
		return s.sync.has_value() && !s.link;
	});
	for (session& s : d.sessions) {
		if (!s.link) {
			lose_link(s);
		}
	}

	if (!d.overview_active && std::ranges::none_of(d.sessions, [&](const session& s) {
		return s.id == d.active;
	})) {
		d.overview_active = true;
	}
}

auto gse::ide::agent::inherited_handle(void* handle) -> bool {
	win32::DWORD flags = 0;
	return win32::valid_handle(handle) && win32::GetHandleInformation(handle, &flags) != 0;
}

auto gse::ide::agent::discard_handoff(const handoff& adopted) -> void {
	spawn::terminate(adopted.process, adopted.job);
	for (void* handle : { adopted.process, adopted.job, adopted.output, adopted.input }) {
		if (inherited_handle(handle)) {
			win32::CloseHandle(handle);
		}
	}
}

auto gse::ide::agent::attach_runtime(session& s) -> void {
	s.full.filter = row_filter::conversation;
	s.changes.filter = row_filter::changes;
	s.everything.filter = row_filter::all;
	s.followup.filter = row_filter::conversation;
	s.live_run.filter = row_filter::conversation;

	for (transcript_view* v : views_of(s)) {
		v->log_id = generate_temp_id(hash_of("agent_log", s.id, v->filter));
	}
	s.followup.log_id = generate_temp_id(hash_of("agent_followup", s.id));
	s.live_run.log_id = generate_temp_id(hash_of("agent_live_run", s.id));
}

auto gse::ide::agent::inherited_handoffs() -> std::vector<handoff> {
	int count = 0;
	wchar_t** arguments = win32::CommandLineToArgvW(win32::GetCommandLineW(), &count);
	if (arguments == nullptr) {
		return {};
	}

	std::vector<handoff> adopted;
	for (int index = 1; index < count; ++index) {
		const std::wstring_view argument(arguments[index]);
		if (!argument.starts_with(handoff_option)) {
			continue;
		}

		std::array<std::uintptr_t, 5> fields{};
		std::size_t field = 0;
		bool parsed = true;
		for (std::wstring_view rest = argument.substr(handoff_option.size()); parsed && field < fields.size(); ++field) {
			const std::size_t comma = rest.find(L',');
			const std::wstring_view token = rest.substr(0, comma);
			for (const wchar_t digit : token) {
				if (digit < L'0' || digit > L'9') {
					parsed = false;
					break;
				}
				fields[field] = fields[field] * 10u + static_cast<std::uintptr_t>(digit - L'0');
			}
			parsed = parsed && !token.empty();
			rest = comma == std::wstring_view::npos ? std::wstring_view{} : rest.substr(comma + 1);
		}

		if (!parsed || field != fields.size()) {
			continue;
		}

		adopted.push_back({
			.session = static_cast<std::uint32_t>(fields[0]),
			.process = reinterpret_cast<void*>(fields[1]),
			.job = reinterpret_cast<void*>(fields[2]),
			.output = reinterpret_cast<void*>(fields[3]),
			.input = reinterpret_cast<void*>(fields[4]),
		});
	}

	win32::LocalFree(arguments);
	return adopted;
}

auto gse::ide::agent::adopt_session(session& s, const handoff& adopted) -> void {
	for (void* handle : { adopted.process, adopted.job, adopted.output, adopted.input }) {
		if (win32::valid_handle(handle)) {
			win32::SetHandleInformation(handle, win32::handle_flag_inherit, 0);
		}
	}

	s.link = agent_link{
		.process = os::unique_handle(adopted.process),
		.job = os::unique_handle(adopted.job),
		.output = os::unique_handle(adopted.output),
		.input = os::unique_handle(adopted.input),
	};
	s.launched_model_id = s.model_id;
	s.launched_effort = s.requested_effort;

	append_row(s, {
		.kind = row_kind::note,
		.text = "reattached across the editor restart",
	});
}

auto gse::ide::agent::hand_off_session(session& s) -> bool {
	if (!s.link) {
		return false;
	}

	const std::array<void*, 4> released{
		s.link->process.release(),
		s.link->job.release(),
		s.link->output.release(),
		s.link->input.release(),
	};
	s.link.reset();

	std::array<void*, 4> carried{};
	std::ranges::transform(
		released,
		carried.begin(),
		[](void* handle) {
			return win32::valid_handle(handle) ? app::carry_handle(handle) : handle;
		}
	);

	app::add_relaunch_handoff(std::format(
		L"{}{},{},{},{},{}",
		handoff_option,
		s.id,
		reinterpret_cast<std::uintptr_t>(carried[0]),
		reinterpret_cast<std::uintptr_t>(carried[1]),
		reinterpret_cast<std::uintptr_t>(carried[2]),
		reinterpret_cast<std::uintptr_t>(carried[3])
	));
	return true;
}

auto gse::ide::agent::create_session(data& d, const std::filesystem::path& cwd, const chat_kind origin, const std::optional<task_phase> starting) -> session& {
	const task_phase entered = starting.value_or(style_of(origin).starts);
	assert(std::ranges::contains(reachable_phases(origin), entered), "agent: a {} chat cannot start in {} - it is not reachable from where that kind of chat begins", origin, entered);

	const std::uint32_t session_id = ++d.next_id;
	d.sessions.push_back({
		.id = session_id,
		.name = std::format("Agent {}", session_id),
		.cwd = cwd.empty() ? config::primary().project_root : cwd,
		.kind = origin,
		.history = loaded_history{},
		.runs = { {
			.phase = entered,
			.started = unix_now(),
		} },
		.model_id = d.default_model.value,
		.requested_effort = d.default_effort,
	});
	attach_runtime(d.sessions.back());
	d.active = session_id;
	return d.sessions.back();
}

auto gse::ide::agent::create_sync_session(data& d, sync_request request) -> session& {
	const std::uint32_t session_id = ++d.next_id;
	d.sessions.push_back({
		.id = session_id,
		.name = std::format("Sync {}", request.root.filename().generic_display_string()),
		.cwd = request.root,
		.kind = chat_kind::sync,
		.history = loaded_history{},
		.chosen_view = transcript_mode::transcript,
		.sync = std::move(request),
		.runs = { {
			.phase = style_of(chat_kind::sync).starts,
			.started = unix_now(),
		} },
		.model_id = d.default_model.value,
		.requested_effort = d.default_effort,
	});
	attach_runtime(d.sessions.back());
	d.sync_open = session_id;
	trim_sync_history(d);
	return *std::ranges::find(d.sessions, session_id, &session::id);
}

auto gse::ide::agent::is_chat(const session& s) -> bool {
	return !s.sync.has_value();
}

auto gse::ide::agent::sync_session(data& d) -> session* {
	const auto found = std::ranges::find_if(d.sessions, [&](const session& s) {
		return !is_chat(s) && s.id == d.sync_open;
	});
	return found != d.sessions.end() ? &*found : nullptr;
}

auto gse::ide::agent::trim_sync_history(data& d) -> void {
	while (std::ranges::count_if(d.sessions, std::not_fn(is_chat)) > max_sync_history) {
		const auto oldest = std::ranges::find_if(d.sessions, [&](const session& s) {
			return !is_chat(s) && s.id != d.sync_open;
		});
		if (oldest == d.sessions.end()) {
			return;
		}
		erase_session(d, oldest->id);
	}
}

auto gse::ide::agent::session_command(const session& s, const std::filesystem::path& prompt) -> std::wstring {
	std::wstring command(agent_command.begin(), agent_command.end());

	if (s.sync) {
		command.append(sync_denied_tools.begin(), sync_denied_tools.end());
	}
	else if (policy_of(current_phase(s)).read_only) {
		command.append(read_only_denied_tools.begin(), read_only_denied_tools.end());
	}

	if (!prompt.empty()) {
		command += L" --append-system-prompt-file \"";
		command += prompt.wstring();
		command += L'"';
	}

	if (!s.model_id.empty()) {
		command += L" --model ";
		command.append(s.model_id.begin(), s.model_id.end());
	}
	if (s.requested_effort != agent_effort::inherit) {
		const std::string_view level = enum_to_string(s.requested_effort);
		command += L" --effort ";
		command.append(level.begin(), level.end());
	}

	const std::filesystem::path server = config::worktree_for(s.cwd).engine_root / "Tools" / "gse-mcp" / "server.mjs";
	const std::string mcp = std::format(mcp_config_format, server.generic_display_string());
	command.append(mcp.begin(), mcp.end());

	if (!s.sync && current_phase(s) == task_phase::apply) {
		const std::filesystem::path gate = config::worktree_for(s.cwd).engine_root / "Tools" / "gse-mcp" / "step-gate.mjs";
		const std::string hook = std::format(step_gate_hook_format, gate.generic_display_string(), step_gate_path(s).generic_display_string());
		command.append(hook.begin(), hook.end());
	}

	if (s.info.agent_id.empty()) {
		return command;
	}
	command += resume_option;
	command.append(s.info.agent_id.begin(), s.info.agent_id.end());
	return command;
}

auto gse::ide::agent::launch_session(session& s) -> bool {
	const credentials creds = agent_credentials();
	if (!creds.token) {
		request_token_prompt();
		s.info.failure = "Set a Claude token in the agent panel before starting a session.";
		return false;
	}

	refresh_step_gate(s);
	const spawn::launched child = spawn::launch_streamed(session_command(s, write_phase_prompt(s)), s.cwd.wstring(), creds.environment);
	if (!win32::valid_handle(child.process)) {
		s.info.failure = "Could not launch Claude. Check that claude is on PATH.";
		return false;
	}

	s.link = agent_link{
		.process = os::unique_handle(child.process),
		.job = os::unique_handle(child.job),
		.output = os::unique_handle(child.output),
		.input = os::unique_handle(child.input),
	};
	s.launched_model_id = s.model_id;
	s.launched_effort = s.requested_effort;
	s.info.failure.reset();

	if (!s.info.agent_id.empty()) {
		append_row(s, {
			.kind = row_kind::note,
			.text = std::format("resuming {}", s.info.agent_id),
		});
	}
	return true;
}

auto gse::ide::agent::inquiry_command(const session& s) -> std::wstring {
	std::wstring command(inquiry_command_head.begin(), inquiry_command_head.end());
	if (!s.model_id.empty()) {
		command += L" --model ";
		command.append(s.model_id.begin(), s.model_id.end());
	}
	command += resume_option;
	command.append(s.info.agent_id.begin(), s.info.agent_id.end());
	return command;
}

auto gse::ide::agent::launch_inquiry(const session& s, const std::string_view prompt) -> inquiry_fork {
	const spawn::launched child = spawn::launch_streamed(inquiry_command(s), s.cwd.wstring(), agent_credentials().environment);
	inquiry_fork fork{
		.session = s.id,
		.process = child.process,
		.job = child.job,
		.output = child.output,
	};
	if (!win32::valid_handle(child.process)) {
		fork.verdict = inquiry_verdict::silent;
		return fork;
	}

	const std::string message = user_message(prompt, {});
	win32::DWORD written = 0;
	if (!win32::WriteFile(child.input, message.data(), static_cast<win32::DWORD>(message.size()), &written, nullptr)) {
		fork.verdict = inquiry_verdict::silent;
	}
	win32::CloseHandle(child.input);
	if (fork.verdict != inquiry_verdict::pending) {
		end_inquiry(fork);
	}
	return fork;
}

auto gse::ide::agent::pump_inquiry(inquiry_fork& fork) -> void {
	if (fork.verdict != inquiry_verdict::pending) {
		return;
	}

	std::vector<std::string> lines;
	const bool open = spawn::read_lines(fork.output, fork.pending, lines);
	for (const std::string& line : lines) {
		const std::expected<json::value, json::parse_error> event = json::parse(line);
		if (!event || string_at(*event, "type") != "result") {
			continue;
		}
		fork.answer = string_at(*event, "result");

		std::string_view verdict = fork.answer;
		verdict = verdict.substr(0, verdict.find_last_not_of(" \t\r\n") + 1);
		if (const std::size_t newline = verdict.rfind('\n'); newline != std::string_view::npos) {
			verdict.remove_prefix(newline + 1);
		}
		fork.verdict = verdict.contains("NOT_MINE")
			? inquiry_verdict::denied
			: verdict.contains("CLAIM") ? inquiry_verdict::claimed : inquiry_verdict::silent;
	}

	if (!open && fork.verdict == inquiry_verdict::pending) {
		fork.verdict = inquiry_verdict::silent;
	}
	if (fork.verdict != inquiry_verdict::pending) {
		end_inquiry(fork);
	}
}

auto gse::ide::agent::end_inquiry(inquiry_fork& fork) -> void {
	spawn::terminate(fork.process, fork.job);
	for (void** handle : { &fork.output, &fork.job, &fork.process }) {
		if (win32::valid_handle(*handle)) {
			win32::CloseHandle(*handle);
			*handle = nullptr;
		}
	}
	if (fork.verdict == inquiry_verdict::pending) {
		fork.verdict = inquiry_verdict::silent;
	}
}

auto gse::ide::agent::append_row(session& s, transcript_row row) -> void {
	hydrate_session(s);

	if (row.kind == row_kind::retry && !s.rows.empty() && s.rows.back().kind == row_kind::retry) {
		return;
	}

	if (row.kind == row_kind::tool && !row.file.empty() && !(row.added.empty() && row.removed.empty())) {
		capture_base(s, row.file);
		note_written_file(s, row.file, row.added);
		record_step_edit(s, row);
	}
	if (row.stamped == 0) {
		row.stamped = unix_now();
	}
	row.agent = s.info.agent_id;
	s.rows.push_back(std::move(row));
}

auto gse::ide::agent::pump_session(session& s) -> void {
	std::vector<std::string> lines;
	const bool open = spawn::read_lines(s.link->output.handle(), s.link->pending, lines);

	for (const std::string& line : lines) {
		if (line.empty()) {
			continue;
		}
		const std::expected<json::value, json::parse_error> event = json::parse(line);
		if (!event) {
			append_row(s, {
				.kind = row_kind::note,
				.text = line,
			});
			continue;
		}
		const std::string_view kind = string_at(*event, "type");
		if (live_turn* live = live_of(s)) {
			live->limited_until = std::max(live->limited_until, limit_reset_at(*event));
			if (kind == "user") {
				live->active_tool = tool_kind::other;
				live->action = thinking_phrase(s);
			}
			else if (kind == "assistant" && live->action.empty()) {
				live->action = thinking_phrase(s);
			}
		}

		const std::string_view uuid = anchorable(*event) ? string_at(*event, "uuid") : std::string_view{};
		std::vector<transcript_row> rows = summarize(*event, s.info);
		if (live_turn* live = live_of(s)) {
			for (const transcript_row& row : rows) {
				if (row.kind == row_kind::tool) {
					live->active_tool = tool_kind_of(row.text);
					live->action = action_phrase(row);
				}
				else if (row.kind == row_kind::text) {
					live->active_tool = tool_kind::other;
					live->action = "writing back";
				}
			}
		}
		for (transcript_row& row : rows) {
			row.uuid = uuid;
			append_row(s, std::move(row));
		}

		if (kind == "result") {
			finish_turn(s, *event);
		}
	}

	track_run_id(s);

	if (!open) {
		append_row(s, {
			.kind = row_kind::note,
			.text = "agent exited",
		});
		lose_link(s);
	}
}

auto gse::ide::agent::live_of(session& s) -> live_turn* {
	return std::get_if<live_turn>(&s.turn);
}

auto gse::ide::agent::live_of(const session& s) -> const live_turn* {
	return std::get_if<live_turn>(&s.turn);
}

auto gse::ide::agent::asleep(session& s) -> hibernation* {
	if (live_turn* live = live_of(s); live && live->sleep_after) {
		return &*live->sleep_after;
	}
	return std::get_if<hibernation>(&s.turn);
}

auto gse::ide::agent::asleep(const session& s) -> const hibernation* {
	if (const live_turn* live = live_of(s); live && live->sleep_after) {
		return &*live->sleep_after;
	}
	return std::get_if<hibernation>(&s.turn);
}

auto gse::ide::agent::held_of(const session& s) -> const held_turn* {
	return std::get_if<held_turn>(&s.turn);
}

auto gse::ide::agent::finish_turn(session& s, const json::value& result) -> void {
	s.recent_turn.emplace();

	live_turn* live = live_of(s);
	if (!live) {
		return;
	}
	if (live->stopping || live->sleep_after) {
		settle_turn(s);
		return;
	}

	if (retryable_failure(result)) {
		const std::int64_t until = usage_limited(result) && live->limited_until <= unix_now()
			? unix_now() + limit_backoff_seconds
			: live->limited_until;
		s.turn = held_turn{
			.editor_driven = live->editor_driven,
			.attempts = live->retries + 1,
			.until = until,
		};

		const std::int64_t remaining = until - unix_now();
		append_row(s, {
			.kind = row_kind::note,
			.text = remaining > 0
				? std::format("usage limit reached - holding this turn, resending in {}m", std::max<std::int64_t>(remaining / 60, 1))
				: "holding this turn - it will be resent once the connection is back",
		});
		return;
	}

	if (turn_failed(result)) {
		s.turn = std::monostate{};
		return;
	}

	s.turn = ended_turn{ .editor_driven = live->editor_driven };
	s.resume_attempts = 0;
}

auto gse::ide::agent::settle_turn(session& s) -> void {
	live_turn* live = live_of(s);
	if (!live) {
		return;
	}
	if (live->sleep_after) {
		hibernation sleep = std::move(*live->sleep_after);
		s.turn = std::move(sleep);
		return;
	}
	s.turn = std::monostate{};
}

auto gse::ide::agent::lose_link(session& s) -> void {
	s.link.reset();
	if (const live_turn* live = live_of(s); live && (live->stopping || live->sleep_after)) {
		settle_turn(s);
	}
}

auto gse::ide::agent::sleep_session(session& s, std::string wake_prompt) -> void {
	if (live_turn* live = live_of(s)) {
		live->sleep_after = hibernation{ .wake_prompt = std::move(wake_prompt) };
		return;
	}
	s.turn = hibernation{ .wake_prompt = std::move(wake_prompt) };
}

auto gse::ide::agent::take_sleep(session& s) -> hibernation {
	hibernation* found = asleep(s);
	if (!found) {
		return {};
	}
	hibernation sleep = std::move(*found);
	if (live_turn* live = live_of(s)) {
		live->sleep_after.reset();
	}
	else {
		s.turn = std::monostate{};
	}
	return sleep;
}

auto gse::ide::agent::stop_session(session& s) -> void {
	if (s.link) {
		spawn::terminate(s.link->process.handle(), s.link->job.handle());
	}
	close_session(s);
	settle_turn(s);
}

auto gse::ide::agent::restart_session(session& s) -> void {
	stop_session(s);

	if (!launch_session(s)) {
		append_row(s, {
			.kind = row_kind::failure,
			.text = "could not relaunch 'claude' with the new settings",
			.detail = "the conversation is intact - press + to start a new chat, or reopen the panel",
		});
	}
}

auto gse::ide::agent::close_session(session& s) -> void {
	if (fork_asked* asked = std::get_if<fork_asked>(&s.fork)) {
		end_inquiry(asked->process);
	}
	s.link.reset();
}

auto gse::ide::agent::owns_transcript(const session& s, const std::string_view agent_id) -> bool {
	return s.info.agent_id == agent_id || std::ranges::contains(s.runs, agent_id, &phase_run::agent_id);
}

auto gse::ide::agent::remember_name(data& d, const session& s) -> void {
	if (s.name.empty()) {
		return;
	}
	if (!s.info.agent_id.empty()) {
		d.chat_names[s.info.agent_id] = s.name;
	}
	for (const phase_run& run : s.runs) {
		if (!run.agent_id.empty()) {
			d.chat_names[run.agent_id] = s.name;
		}
	}
}

auto gse::ide::agent::persisted(const session& s) -> session {
	std::stringstream buffer(std::ios::in | std::ios::out | std::ios::binary);
	binary_writer writer(buffer);
	writer & s;

	session out;
	binary_reader reader(buffer);
	reader & out;
	return out;
}

auto gse::ide::agent::erase_session(data& d, const std::uint32_t session_id) -> void {
	const auto found = std::ranges::find(d.sessions, session_id, &session::id);
	if (found == d.sessions.end()) {
		return;
	}

	stop_session(*found);
	remember_name(d, *found);

	const auto index = static_cast<std::size_t>(std::distance(d.sessions.begin(), found));
	const bool was_active = d.active == session_id;
	if (!found->info.agent_id.empty() && !found->sync) {
		d.closed.push_back(persisted(*found));
	}
	else {
		std::error_code ec;
		std::filesystem::remove_all(session_scratch(*found), ec);
	}
	d.sessions.erase(found);

	if (d.sync_open == session_id) {
		d.sync_open = 0;
	}
	if (d.renaming == session_id) {
		d.renaming = 0;
	}
	if (d.pending_close == session_id) {
		d.pending_close = 0;
	}
	if (d.sessions.empty()) {
		d.active = 0;
		d.info_open = false;
	}
	else if (was_active) {
		d.active = d.sessions[std::min(index, d.sessions.size() - 1)].id;
	}
}

auto gse::ide::agent::request_close(data& d, const std::uint32_t session_id) -> void {
	const auto found = std::ranges::find(d.sessions, session_id, &session::id);
	if (found == d.sessions.end()) {
		return;
	}
	if (found->link) {
		d.pending_close = session_id;
		return;
	}
	erase_session(d, session_id);
}

auto gse::ide::agent::send_to_session(session& s, const std::string_view prompt, const std::span<const gui::image_attachment> attachments, const bool editor_driven, std::optional<transcript_row> shown) -> bool {
	const bool settings_stale = s.launched_model_id != s.model_id || s.launched_effort != s.requested_effort;
	if (s.link && !live_of(s) && settings_stale) {
		restart_session(s);
	}
	if (!s.link) {
		s.info.failure = "Message not sent: Claude is not connected. Your draft has been kept.";
		append_row(s, { .kind = row_kind::failure, .text = *s.info.failure });
		return false;
	}

	const std::string message = user_message(prompt, attachments);
	win32::DWORD written = 0;
	if (!win32::WriteFile(s.link->input.handle(), message.data(), static_cast<win32::DWORD>(message.size()), &written, nullptr)
		|| written != message.size()) {
		stop_session(s);
		s.info.failure = "Message not sent: the Claude connection failed. Your draft has been kept; try sending again.";
		append_row(s, { .kind = row_kind::failure, .text = *s.info.failure });
		return false;
	}

	s.info.failure.reset();
	const held_turn* held = held_of(s);
	const live_turn* live = live_of(s);
	s.turn = live_turn{
		.editor_driven = editor_driven,
		.retries = held ? held->attempts : live ? live->retries : 0,
		.action = thinking_phrase(s),
	};

	append_row(s, shown ? std::move(*shown) : transcript_row{
		.kind = row_kind::user,
		.text = std::string(prompt),
		.detail = attachments.empty()
			? std::string{}
			: std::format("{} image(s) attached", attachments.size()),
	});
	return true;
}

auto gse::ide::agent::interrupt_session(session& s) -> void {
	if (held_of(s)) {
		s.turn = std::monostate{};
		return;
	}
	live_turn* live = live_of(s);
	if (!live) {
		return;
	}
	if (!s.link) {
		settle_turn(s);
		return;
	}
	live->stopping = true;

	const std::string message = std::format(
		R"({{"type":"control_request","request_id":"stop_{}_{}","request":{{"subtype":"interrupt"}}}})" "\n",
		s.id,
		s.next_control++
	);

	win32::DWORD written = 0;
	if (!win32::WriteFile(s.link->input.handle(), message.data(), static_cast<win32::DWORD>(message.size()), &written, nullptr)) {
		append_row(s, {
			.kind = row_kind::failure,
			.text = "failed to interrupt the agent",
		});
		return;
	}

	live->action = "stopping";
}

auto gse::ide::agent::active_session(data& d) -> session* {
	session* last = nullptr;
	for (session& s : d.sessions) {
		if (!is_chat(s)) {
			continue;
		}
		if (s.id == d.active) {
			return &s;
		}
		last = &s;
	}
	return last;
}

auto gse::ide::agent::environment_value(const std::wstring_view name) -> std::wstring {
	const win32::DWORD needed = win32::GetEnvironmentVariableW(name.data(), nullptr, 0);
	if (needed == 0) {
		return {};
	}

	std::wstring value(needed, L'\0');
	const win32::DWORD written = win32::GetEnvironmentVariableW(name.data(), value.data(), needed);
	value.resize(written);
	return value;
}

auto gse::ide::agent::environment_path(const std::wstring_view name) -> std::filesystem::path {
	const std::wstring value = environment_value(name);
	if (value.empty()) {
		return {};
	}

	return value;
}

auto gse::ide::agent::refresh_usage(data& d) -> void {
	if (d.usage_client && d.usage_ticket.exists()) {
		for (http::completion& done : d.usage_client->poll()) {
			if (done.ticket == d.usage_ticket) {
				d.usage_ticket.reset();
				apply_usage(d, done.value);
			}
		}
		return;
	}

	if (!d.info_open || unix_now() - d.usage.fetched < usage_refresh_seconds) {
		return;
	}
	d.usage.fetched = unix_now();

	const credentials creds = agent_credentials();
	if (creds.token_value.empty()) {
		d.usage.windows.clear();
		d.usage.error = "no CLAUDE_CODE_OAUTH_TOKEN";
		return;
	}

	if (!d.usage_client) {
		d.usage_client = std::make_unique<http::client>();
	}

	d.usage_ticket = d.usage_client->send({
		.url = std::string(usage_url),
		.headers = {
			{ .name = "Authorization", .value = "Bearer " + creds.token_value },
			{ .name = "anthropic-beta", .value = std::string(oauth_beta) },
			{ .name = "Content-Type", .value = "application/json" },
		},
		.timeout = seconds(10.f),
	});
}

auto gse::ide::agent::apply_usage(data& d, const http::result& result) -> void {
	if (!result) {
		d.usage.error = http::message(result.error());
		return;
	}
	if (!result->ok()) {
		d.usage.error = std::format("usage request returned {}", result->status);
		return;
	}

	const std::expected<json::value, json::parse_error> root = json::parse(result->body);
	if (!root || !root->is_object()) {
		d.usage.error = "usage response was not json";
		return;
	}

	constexpr std::pair<std::string_view, std::string_view> windows[] = {
		{ "five_hour", "session (5h)" },
		{ "seven_day", "week (all models)" },
		{ "seven_day_opus", "week (opus)" },
		{ "seven_day_sonnet", "week (sonnet)" },
	};

	d.usage.windows.clear();
	d.usage.error.clear();
	for (const auto& [key, label] : windows) {
		const json::value* window = root->find(key);
		if (!window || !window->is_object()) {
			continue;
		}
		const json::value* used = window->find("utilization");
		const json::value* resets = window->find("resets_at");
		if (!used || !used->is_number()) {
			continue;
		}
		d.usage.windows.push_back({
			.label = std::string(label),
			.utilization = used->number(),
			.resets_at = !resets
				? 0
				: resets->is_number()
				? resets->integer()
				: parse_timestamp(resets->text()),
		});
	}

	if (d.usage.windows.empty()) {
		d.usage.error = "no usage windows reported";
	}
}

auto gse::ide::agent::load_model_options() -> std::vector<model_option> {
	std::vector<model_option> out;
	for (const std::string_view alias : builtin_model_aliases) {
		out.push_back({
			.value = std::string(alias),
			.label = std::string(alias),
		});
	}

	const std::filesystem::path file = claude_config_file();
	std::ifstream in(file, std::ios::binary);
	if (!in) {
		log::println(log::level::warning, log::category::task, "agent: could not read '{}' - the model list is empty, so chats use the claude default", file);
		return out;
	}

	const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
	const std::expected<json::value, json::parse_error> root = json::parse(text);
	if (!root) {
		log::println(log::level::warning, log::category::task, "agent: '{}' is not valid json - the model list is empty", file);
		return out;
	}

	const json::value* cached = root->find("additionalModelOptionsCache");
	if (!cached || !cached->is_array()) {
		log::println(log::level::info, log::category::task, "agent: '{}' has no cached model list yet - open the model picker in a terminal claude once to populate it", file);
		return out;
	}

	for (const json::value& entry : cached->elements()) {
		const json::value* id = entry.find("value");
		if (!id || id->text().empty()) {
			continue;
		}
		const json::value* disabled = entry.find("disabled");
		if (disabled && disabled->is_boolean() && disabled->boolean()) {
			continue;
		}
		if (std::ranges::any_of(out, [id](const model_option& known) {
			return known.value == id->text();
		})) {
			continue;
		}

		const json::value* described = entry.find("description");
		const json::value* labelled = entry.find("label");
		std::string_view label = described ? described->text() : std::string_view{};
		label = label.substr(0, label.find(" \xC2\xB7 "));
		if (label.empty() && labelled) {
			label = labelled->text();
		}

		out.push_back({
			.value = std::string(id->text()),
			.label = label.empty() ? std::string(id->text()) : std::string(label),
		});
	}

	log::println(log::level::info, log::category::task, "agent: {} model(s) available from '{}'", out.size(), file);
	return out;
}

auto gse::ide::agent::available_models() -> std::span<const model_option> {
	static const std::vector<model_option> cached = load_model_options();
	return cached;
}

auto gse::ide::agent::unix_now() -> std::int64_t {
	return std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();
}

auto gse::ide::agent::claude_config_file() -> std::filesystem::path {
	const std::filesystem::path home = claude_home();
	return home.empty() ? std::filesystem::path{} : home.parent_path() / ".claude.json";
}

auto gse::ide::agent::claude_home() -> std::filesystem::path {
	if (std::filesystem::path configured = environment_path(config_dir_name); !configured.empty()) {
		return configured;
	}

	const std::filesystem::path profile = environment_path(user_profile_name);
	if (profile.empty()) {
		return {};
	}

	return profile / ".claude";
}
