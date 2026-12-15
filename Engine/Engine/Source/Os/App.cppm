export module gse.os:app;

import std;

import :process;

export namespace gse::app {
	enum class relaunch_reason : std::uint8_t {
		handover,
		recovery,
	};

	auto relaunch_on_exit(
		std::filesystem::path executable,
		std::filesystem::path working_dir = {},
		std::vector<std::filesystem::path> arguments = {}
	) -> void;

	auto relaunch_self_on_exit(
		std::filesystem::path image,
		relaunch_reason reason
	) -> void;

	auto relaunch_self_on_exit(
		relaunch_reason reason
	) -> void;

	auto relaunch_pending() -> bool;

	auto pin_relaunch_argument(
		std::wstring argument
	) -> void;

	auto carry_handle(
		void* handle
	) -> void*;

	auto add_relaunch_handoff(
		std::wstring argument
	) -> void;

	auto drop_relaunch_arguments(
		std::wstring prefix
	) -> void;

	auto run_pending_relaunch() -> void;

	auto become_supervisor() -> std::optional<int>;
}

namespace gse::app {
	struct relaunch_self {
		std::filesystem::path image;
		relaunch_reason reason = relaunch_reason::handover;
	};

	struct relaunch_program {
		std::filesystem::path executable;
		std::filesystem::path working_dir;
		std::vector<std::filesystem::path> arguments;
	};

	struct relaunch_plan {
		std::variant<relaunch_self, relaunch_program> target;
		std::vector<void*> handles;
		std::vector<std::wstring> handoff_arguments;
		std::vector<std::wstring> dropped_prefixes;
		std::vector<std::wstring> pinned_arguments;
	};

	auto start_relaunch(
		const relaunch_plan& plan
	) -> void;

	auto carry_handle_into_next(
		void* handle
	) -> void*;

	std::mutex relaunch_mutex;
	std::optional<relaunch_plan> queued_relaunch;
	std::vector<std::wstring> pinned_relaunch_arguments;
}

auto gse::app::relaunch_on_exit(std::filesystem::path executable, std::filesystem::path working_dir, std::vector<std::filesystem::path> arguments) -> void {
	std::lock_guard _(relaunch_mutex);
	queued_relaunch = relaunch_plan{
		.target = relaunch_program{
			.executable = std::move(executable),
			.working_dir = std::move(working_dir),
			.arguments = std::move(arguments),
		},
	};
}

auto gse::app::relaunch_self_on_exit(std::filesystem::path image, const relaunch_reason reason) -> void {
	std::lock_guard _(relaunch_mutex);
	queued_relaunch = relaunch_plan{
		.target = relaunch_self{
			.image = std::move(image),
			.reason = reason,
		},
	};
}

auto gse::app::relaunch_self_on_exit(const relaunch_reason reason) -> void {
	relaunch_self_on_exit(os::current_executable(), reason);
}

auto gse::app::relaunch_pending() -> bool {
	std::lock_guard _(relaunch_mutex);
	return queued_relaunch.has_value();
}

auto gse::app::pin_relaunch_argument(std::wstring argument) -> void {
	std::lock_guard _(relaunch_mutex);
	if (!std::ranges::contains(pinned_relaunch_arguments, argument)) {
		pinned_relaunch_arguments.push_back(std::move(argument));
	}
}

auto gse::app::carry_handle(void* handle) -> void* {
	void* carried = carry_handle_into_next(handle);
	std::lock_guard _(relaunch_mutex);
	queued_relaunch->handles.push_back(carried);
	return carried;
}

auto gse::app::add_relaunch_handoff(std::wstring argument) -> void {
	std::lock_guard _(relaunch_mutex);
	queued_relaunch->handoff_arguments.push_back(std::move(argument));
}

auto gse::app::drop_relaunch_arguments(std::wstring prefix) -> void {
	std::lock_guard _(relaunch_mutex);
	if (!std::ranges::contains(queued_relaunch->dropped_prefixes, prefix)) {
		queued_relaunch->dropped_prefixes.push_back(std::move(prefix));
	}
}

auto gse::app::run_pending_relaunch() -> void {
	std::optional<relaunch_plan> plan;
	{
		std::lock_guard _(relaunch_mutex);
		plan = std::exchange(queued_relaunch, std::nullopt);
		if (plan) {
			plan->pinned_arguments = pinned_relaunch_arguments;
		}
	}
	if (plan) {
		start_relaunch(*plan);
	}
}
