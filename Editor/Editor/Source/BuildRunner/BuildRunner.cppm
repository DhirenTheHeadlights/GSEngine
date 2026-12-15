export module gse.ide.build:build_runner;

import gse;
import gse.config;
import gse.gpu;
import gse.ide.config;
import gse.win32;
import std;

import :configs;
import :inbox;
import :profiles;
import :snapshots;
import :spawn;
import :staging;

export namespace gse::ide::build_runner {
	struct stop_session_request {};

	struct kill_games_request {
		std::vector<std::uint32_t> pids;
	};

	struct [[= reveals<"Terminal">{}]] build_request {
		build_target target = build_target::game;
		job work;
		std::string config;
		std::string profile;
		std::string tree;
		[[= reveal_quiet]] std::string inbox_id;
	};

	struct select_profile_request {
		std::string name;
	};

	struct edit_profiles_request {
		std::vector<build_profile> profiles;
		std::string active;
	};

	enum class stream_kind : std::uint8_t {
		none,
		build_game,
		build_editor,
		game,
		package_sdk,
	};

	struct build_error {
		std::filesystem::path file;
		std::uint32_t line = 0;
		std::string message;
		std::vector<std::string> notes;
		std::vector<std::filesystem::path> related;
	};

	struct build_finished {
		id key;
		std::uint32_t run = 0;
		stream_kind kind = stream_kind::none;
		std::vector<build_error> errors;
		std::vector<std::string> output;
		std::vector<std::string> results;
		std::vector<std::uint32_t> pids;
		std::string tree;
		std::string inbox_id;
		bool succeeded = false;
		bool built = false;
	};

	struct source_changed {
		std::filesystem::path path;
		id file;
		std::int64_t mtime = 0;
	};

	struct stream_opened {
		std::string name;
		stream_kind kind = stream_kind::none;
		std::shared_ptr<spawn::output_stream> stream;
		std::optional<std::uint32_t> attached_instance;
		std::uint32_t run = 0;
	};

	constexpr std::uint32_t max_attached_instances = 4;

	enum class viewport_owner : std::uint8_t {
		owner,
		agent,
	};

	enum class instance_stage : std::uint8_t {
		ended,
		awaiting_surface,
		active,
	};

	struct viewport_launching {
		viewport_owner owner = viewport_owner::owner;
	};

	struct attached_surface_ready {
		std::uint32_t generation = 0;
		std::uint32_t instance = 0;
		std::uint32_t revision = 0;
		std::shared_ptr<const attached_surface_message> message;
	};

	struct viewport_attached {
		viewport_owner owner = viewport_owner::owner;
		std::uint32_t generation = 0;
		std::array<instance_stage, max_attached_instances> instances{};
		std::array<std::optional<attached_surface_ready>, max_attached_instances> surfaces{};
	};

	struct viewport_failed {
		std::uint32_t generation = 0;
		std::string reason;
	};

	using viewport_state = std::variant<std::monostate, viewport_launching, viewport_attached, viewport_failed>;

	[[nodiscard]] auto session_for(
		const viewport_state& viewport,
		std::uint32_t generation,
		std::uint32_t instance
	) -> bool;

	[[nodiscard]] auto instance_active(
		const viewport_state& viewport,
		std::uint32_t instance
	) -> bool;

	struct attached_surface_imported {
		std::uint32_t generation = 0;
		std::uint32_t instance = 0;
		std::uint32_t revision = 0;
	};

	struct attached_surface_rejected {
		std::uint32_t generation = 0;
		std::uint32_t instance = 0;
		std::string reason;
	};

	struct attached_session_ended {
		std::uint32_t generation = 0;
		std::uint32_t instance = 0;
	};

	struct attached_fatal_reported {
		std::uint32_t generation = 0;
		std::uint32_t instance = 0;
		std::string file;
		std::uint32_t line = 0;
		std::string function;
		std::string comment;
	};

	struct attached_input {
		std::uint32_t instance = 0;
		input::event event;
	};

	struct attached_resize {
		std::uint32_t instance = 0;
		vec2u extent{ 0, 0 };
	};

	struct launched_child {
		std::uint32_t instance = 0;
		void* process = nullptr;
		void* job = nullptr;
		void* output = nullptr;
		std::uint32_t pid = 0;
		void* surface_pipe = nullptr;
		bool attached = false;
		std::string label;
		std::string snapshot;
	};

	struct build_completion {
		id key;
		stream_kind kind = stream_kind::none;
		std::string tree;
		std::vector<build_error> errors;
		std::vector<std::string> output;
		std::vector<std::string> results;
		bool succeeded = false;
		bool built = false;
		bool game_launched = false;
		std::uint32_t generation = 0;
		std::filesystem::path graph_path;
		std::vector<launched_child> children;
	};

	struct server_status {
		bool running = false;
		std::uint16_t port = 0;
	};

	struct attached_game {
		std::uint32_t generation = 0;
		std::uint32_t instance = 0;
		void* process = nullptr;
		std::uint32_t pid = 0;
		std::shared_ptr<spawn::output_stream> stream;
		void* output = nullptr;
		bool owns_pipe = false;
		std::string pending;
		std::string snapshot;
	};

	enum class surface_pipe_stage : std::uint8_t {
		closed,
		listening [[
			= entered_from({ closed }),
			= returns_to({ closed })
		]],
		connected [[
			= entered_from({ listening }),
			= returns_to({ closed, listening })
		]],
		surface_received [[
			= entered_from({ connected }),
			= returns_to({ closed, listening })
		]],
	};

	struct surface_pipe {
		std::uint32_t generation = 0;
		std::uint32_t instance = 0;
		void* handle = nullptr;
		lifecycle<surface_pipe_stage> stage;
		std::size_t received = 0;
		std::optional<std::uint32_t> magic;
		std::uint32_t revision_base = 0;
		std::uint32_t last_revision = 0;
		std::array<char, std::max(sizeof(attached_surface_message), sizeof(attached_fatal_message))> bytes{};
		std::vector<char> pending_tail;
	};

	enum class editor_watch_stage : std::uint8_t {
		awaiting_baseline,
		watching [[
			= entered_from({ awaiting_baseline })
		]],
		unavailable [[
			= entered_from({ awaiting_baseline })
		]],
		restart_held [[
			= entered_from({ watching })
		]],
		restarting [[
			= entered_from({ watching, restart_held })
		]],
	};

	struct staged_probe {
		std::string current;
		std::string error;
	};

	struct [[= system_state<"Build Runner">{}]] data {
		[[= shared]] bool building = false;
		[[= shared]] std::uint32_t game_generation = 0;
		std::uint32_t build_run = 0;
		[[= shared]] std::filesystem::path game_graph_path;
		[[= shared]] viewport_state viewport;
		[[= shared]] std::uint32_t running_games = 0;
		[[= shared]] play_session session;
		[[= shared]] server_status server;
		[[= shared]] std::vector<build_profile> profiles;
		[[= shared]] std::string active_profile;
		task::pending<build_completion> job;
		std::shared_ptr<spawn::output_stream> active_stream;
		std::vector<attached_game> games;
		std::vector<attached_game> stopping;
		time stopping_deadline;
		std::array<surface_pipe, max_attached_instances> pipes{
			surface_pipe{
				.stage = { "surface_pipe 0", log::category::general },
			},
			surface_pipe{
				.stage = { "surface_pipe 1", log::category::general },
			},
			surface_pipe{
				.stage = { "surface_pipe 2", log::category::general },
			},
			surface_pipe{
				.stage = { "surface_pipe 3", log::category::general },
			},
		};
		std::string editor_stamp;
		lifecycle<editor_watch_stage> editor_watch{ "editor_watch", log::category::general };
		time next_image_poll{};
		task::pending<staged_probe> image_check;
		std::string inbox_id;
	};

	[[= system_init{}]]
	auto init(
		data& d
	) -> async::task<>;

	[[= system_run<>{}]]
	auto run(
		context& ctx,
		data& d,
		channel_read<attached_surface_imported, attached_surface_rejected, build_request, stop_session_request, kill_games_request, attached_input, attached_resize, select_profile_request, edit_profiles_request> requests_in,
		channel_write<attached_session_ended, stream_opened, build_finished, attached_surface_ready, attached_fatal_reported> events_out
	) -> async::task<>;

	[[= system_persist{}]]
	auto persist(
		const data& d
	) -> void;

	[[= system_shutdown{}]]
	auto shutdown(
		data& d
	) -> void;

	auto request_for_profile(
		const build_profile& profile,
		job work
	) -> build_request;

	enum class analysis_hold : std::uint8_t {
		job,
		quiet_lease,
	};

	auto hold_analysis(
		analysis_hold reason,
		bool held
	) -> void;

	auto analysis_pause_requested() -> bool;

	auto report_analysis_busy(
		bool busy
	) -> void;

	auto analysis_busy() -> bool;

	auto is_build_source(
		const std::filesystem::path& path
	) -> bool;

	auto is_build_touch(
		id file,
		std::int64_t mtime
	) -> bool;

	auto build_key(
		const config::worktree& tree,
		std::string_view target
	) -> id;

	auto build_keys_for(
		const std::filesystem::path& file
	) -> std::vector<id>;

	auto build_times() -> std::unordered_map<id, std::int64_t>;
}

namespace gse::ide::build_runner {
	auto analysis_pause_state() -> std::atomic<std::uint8_t>&;

	auto analysis_busy_state() -> std::atomic<bool>&;

	constexpr std::uint32_t source_state_magic = 0x47534253;
	constexpr std::uint32_t source_state_version = 2;
	constexpr std::uint32_t build_state_magic = 0x47534254;
	constexpr std::uint32_t build_state_version = 1;

	constexpr std::array<std::string_view, 10> build_source_extensions = {
		".cppm",
		".cpp",
		".ixx",
		".cc",
		".cxx",
		".c",
		".h",
		".hpp",
		".hxx",
		".inl",
	};

	constexpr std::string_view module_write_signature = "failed to write compiled module";
	constexpr std::string_view module_read_signature = "failed to read compiled module";
	constexpr std::string_view file_exists_signature = "File exists";
	constexpr std::string_view dependency_cycle_signature = "build stopped: dependency cycle:";
	constexpr std::string_view ninja_deps_name = ".ninja_deps";

	struct source_fingerprint {
		std::uintmax_t size = 0;
		std::int64_t mtime = 0;

		auto operator==(
			const source_fingerprint& other
		) const -> bool = default;
	};

	auto find_build_dir(
		const std::filesystem::path& candidate
	) -> std::filesystem::path;

	auto project_source_roots(
		const config::worktree& tree,
		std::string_view target
	) -> std::vector<std::filesystem::path>;

	auto is_inside(
		const std::filesystem::path& file,
		const std::filesystem::path& root
	) -> bool;

	struct build_touch_log {
		std::mutex mutex;
		std::unordered_map<id, std::int64_t> stamps;
	};

	auto build_touches() -> build_touch_log&;

	auto begin_build_touches() -> void;

	auto note_build_touch(
		const std::filesystem::path& file,
		std::int64_t mtime
	) -> void;

	auto source_state_path() -> std::filesystem::path;

	auto build_state_path() -> std::filesystem::path;

	auto record_build_time(
		id key,
		std::int64_t built_at
	) -> void;

	auto source_snapshot_time() -> std::int64_t;

	auto load_source_state(
		const std::filesystem::path& path
	) -> std::unordered_map<std::string, source_fingerprint>;

	auto save_source_state(
		const std::filesystem::path& path,
		const std::unordered_map<std::string, source_fingerprint>& state
	) -> void;

	auto refresh_changed_sources(
		spawn::output_stream& stream,
		const config::worktree& tree,
		std::string_view target
	) -> void;

	auto cache_value(
		const std::filesystem::path& build_dir,
		std::string_view key
	) -> std::string;

	auto compiler_bin_dir(
		const std::filesystem::path& build_dir
	) -> std::filesystem::path;

	auto retarget_build_path(
		const std::filesystem::path& path,
		const std::filesystem::path& from,
		const std::filesystem::path& to
	) -> std::filesystem::path;

	auto worktree_for_config(
		const config::worktree& tree,
		std::string_view name
	) -> config::worktree;

	auto engine_build_dir_for_config(
		const config::worktree& tree,
		std::string_view name
	) -> std::filesystem::path;

	auto editor_preset_build_dir(
	) -> std::filesystem::path;

	auto preset_configure_command(
		const std::filesystem::path& engine_dir,
		std::string_view name
	) -> std::wstring;

	auto configure_command(
		const config::worktree& tree,
		const std::filesystem::path& project_dir,
		const std::filesystem::path& build_dir,
		const std::filesystem::path& inherit_from
	) -> std::wstring;

	auto sdk_configure_command(
		const config::worktree& tree,
		const std::filesystem::path& build_dir
	) -> std::wstring;

	auto sdk_toolchain_bin(
		const config::worktree& tree
	) -> std::expected<std::filesystem::path, std::string>;

	auto ensure_sdk_configured(
		spawn::output_stream& stream,
		const config::worktree& tree
	) -> std::filesystem::path;

	auto ensure_engine_configured(
		spawn::output_stream& stream,
		const config::worktree& tree,
		const std::filesystem::path& build_dir,
		std::string_view name
	) -> bool;

	auto ensure_configured(
		spawn::output_stream& stream,
		const config::worktree& tree,
		std::string_view name
	) -> std::filesystem::path;

	auto build_command(
		const std::filesystem::path& build_dir,
		std::string_view target
	) -> std::wstring;

	auto probe_staged(
		const std::filesystem::path& output,
		bool adopt
	) -> staged_probe;

	auto watch_editor_image(
		data& d
	) -> void;

	auto collect_module_write_conflicts(
		std::span<const std::string> lines,
		const std::filesystem::path& build_dir
	) -> std::vector<std::filesystem::path>;

	struct diagnostic_site {
		std::filesystem::path file;
		std::uint32_t line = 0;
	};

	auto parse_diagnostic_site(
		std::string_view text,
		const std::filesystem::path& build_dir
	) -> std::optional<diagnostic_site>;

	auto collect_error_sites(
		std::span<const std::string> lines,
		const std::filesystem::path& build_dir
	) -> std::vector<build_error>;

	auto failure_excerpt(
		std::span<const std::string> lines
	) -> std::vector<std::string>;

	auto clear_stale_module_file(
		spawn::output_stream& stream,
		const std::filesystem::path& file
	) -> bool;

	auto collect_dependency_cycle(
		std::span<const std::string> lines
	) -> std::string;

	auto clear_dependency_log(
		spawn::output_stream& stream,
		const std::filesystem::path& build_dir
	) -> bool;

	struct build_outcome {
		int code = 0;
		std::vector<build_error> errors;
		std::vector<std::string> output;
	};

	auto run_build_with_module_recovery(
		const std::stop_token& st,
		spawn::output_stream& stream,
		const std::wstring& command,
		const std::filesystem::path& source_dir,
		const std::filesystem::path& build_dir,
		const std::filesystem::path& compiler_bin
	) -> build_outcome;

	struct game_args {
		engine_config engine;
	};

	struct game_host {
		std::filesystem::path program;
		std::vector<std::string> prefix;
		std::filesystem::path working_dir;
		std::string snapshot;
		bool attachable = true;
	};

	struct attach_slot {
		std::uint32_t generation = 0;
		std::uint32_t instance = 0;
	};

	auto refuse(
		build_completion& completion,
		spawn::output_stream& stream,
		std::string reason
	) -> void;

	auto wasm_launcher(
		const config::worktree& tree
	) -> std::filesystem::path;

	auto wasm_server(
		const config::worktree& tree
	) -> std::filesystem::path;

	auto game_host_for(
		const config::worktree& tree,
		std::string_view pinned_name
	) -> std::expected<game_host, std::string>;

	auto browser_host_for(
		spawn::output_stream& stream,
		const config::worktree& tree,
		const game_host& fallback
	) -> game_host;

	auto test_report_path(
		std::uint32_t generation
	) -> std::filesystem::path;

	auto engine_config_for(
		const launch_spec& launch,
		std::uint32_t processes,
		std::uint32_t generation
	) -> engine_config;

	auto launch_process(
		build_completion& completion,
		spawn::output_stream& stream,
		const game_host& host,
		engine_config config,
		std::string label,
		std::optional<attach_slot> attach
	) -> void;

	auto launch_session(
		build_completion& completion,
		spawn::output_stream& stream,
		const config::worktree& tree,
		const launch_spec& launch,
		std::uint32_t generation
	) -> void;

	auto run_snapshot_job(
		build_completion& completion,
		spawn::output_stream& stream,
		const config::worktree& tree,
		const build_request& request,
		std::span<const std::string> in_use
	) -> void;

	auto build_game(
		const std::stop_token& st,
		build_completion& completion,
		spawn::output_stream& stream,
		const config::worktree& tree,
		const build_request& request,
		std::uint32_t next_generation
	) -> void;

	auto editor_tree_build_dir(
		spawn::output_stream& stream
	) -> std::filesystem::path;

	auto rebuild_editor(
		const std::stop_token& st,
		build_completion& completion,
		spawn::output_stream& stream
	) -> void;

	auto build_tool(
		const std::stop_token& st,
		build_completion& completion,
		spawn::output_stream& stream,
		build_target target
	) -> void;

	auto build_worker(
		const std::stop_token& st,
		std::shared_ptr<spawn::output_stream> stream,
		build_request request,
		std::uint32_t next_generation,
		std::vector<std::string> snapshots_in_use
	) -> build_completion;


	auto start_build(
		channel_write<attached_session_ended, stream_opened, build_finished, attached_surface_ready, attached_fatal_reported> events_out,
		data& d,
		const build_request& request
	) -> void;

	auto drain_completion(
		channel_write<attached_session_ended, stream_opened, build_finished, attached_surface_ready, attached_fatal_reported> events_out,
		data& d
	) -> void;

	auto poll_games(
		channel_write<attached_session_ended, stream_opened, build_finished, attached_surface_ready, attached_fatal_reported> events_out,
		data& d
	) -> void;

	auto report_game_exit(
		spawn::output_stream& stream,
		std::uint32_t pid,
		std::uint32_t exit_code
	) -> void;

	auto reap_game(
		attached_game& game
	) -> void;

	auto stop_games(
		data& d,
		std::string_view reason
	) -> std::optional<std::uint32_t>;

	auto stop_attached_session(
		data& d,
		std::string_view reason
	) -> std::optional<std::uint32_t>;

	auto poll_stopping_games(
		data& d,
		bool block_until_exit
	) -> void;

	auto close_surface_pipe(
		data& d,
		std::uint32_t instance
	) -> void;

	auto reset_surface_reads(
		surface_pipe& pipe
	) -> void;

	auto message_size(
		std::uint32_t magic
	) -> std::size_t;

	auto release_surface_client(
		data& d,
		std::uint32_t instance
	) -> void;

	auto adopt_surface_client(
		data& d,
		std::uint32_t instance
	) -> void;

	auto import_surface_handles(
		attached_surface_message& message
	) -> bool;

	auto own_surface_message(
		attached_surface_message message
	) -> std::shared_ptr<const attached_surface_message>;

	auto poll_surface_pipe(
		channel_write<attached_session_ended, stream_opened, build_finished, attached_surface_ready, attached_fatal_reported> events_out,
		data& d,
		std::uint32_t instance
	) -> void;

	auto flush_pipe_tail(
		data& d,
		std::uint32_t instance
	) -> void;

	auto write_pipe_message(
		data& d,
		std::uint32_t instance,
		const void* bytes,
		std::size_t size
	) -> void;

	auto send_attached_input(
		data& d,
		std::uint32_t instance,
		const input::event& event
	) -> void;

	auto send_attached_resize(
		data& d,
		std::uint32_t instance,
		vec2u extent
	) -> void;
}

auto gse::ide::build_runner::find_build_dir(const std::filesystem::path& candidate) -> std::filesystem::path {
	std::error_code ec;
	if (!std::filesystem::exists(candidate / "build.ninja", ec)) {
		return {};
	}
	return candidate;
}

auto gse::ide::build_runner::project_source_roots(const config::worktree& tree, const std::string_view target) -> std::vector<std::filesystem::path> {
	if (target == config::editor_target) {
		return {
			gse::config::source_dir(),
			config::source_dir(),
		};
	}
	return {
		tree.engine_source,
		tree.project_source,
	};
}

auto gse::ide::build_runner::is_build_source(const std::filesystem::path& path) -> bool {
	std::string extension = path.extension().generic_native_encoded_string();
	std::ranges::transform(extension, extension.begin(), [](const unsigned char ch) {
		return static_cast<char>(std::tolower(ch));
	});
	return std::ranges::contains(build_source_extensions, extension);
}

auto gse::ide::build_runner::build_touches() -> build_touch_log& {
	static build_touch_log log;
	return log;
}

auto gse::ide::build_runner::begin_build_touches() -> void {
	build_touch_log& log = build_touches();
	std::lock_guard _(log.mutex);
	log.stamps.clear();
}

auto gse::ide::build_runner::note_build_touch(const std::filesystem::path& file, const std::int64_t mtime) -> void {
	build_touch_log& log = build_touches();
	std::lock_guard _(log.mutex);
	log.stamps[config::path_id(file)] = mtime;
}

auto gse::ide::build_runner::is_build_touch(const id file, const std::int64_t mtime) -> bool {
	build_touch_log& log = build_touches();
	std::lock_guard _(log.mutex);
	const auto found = log.stamps.find(file);
	return found != log.stamps.end() && found->second == mtime;
}

auto gse::ide::build_runner::is_inside(const std::filesystem::path& file, const std::filesystem::path& root) -> bool {
	if (root.empty()) {
		return false;
	}
	const std::filesystem::path relative = file.lexically_relative(root);
	return !relative.empty() && *relative.begin() != "..";
}

auto gse::ide::build_runner::build_key(const config::worktree& tree, const std::string_view target) -> id {
	return generate_temp_id(stable_id(std::format("{}/{}", tree.name, target)));
}

auto gse::ide::build_runner::build_keys_for(const std::filesystem::path& file) -> std::vector<id> {
	if (!is_build_source(file)) {
		return {};
	}

	std::vector<id> keys;
	if (is_inside(file, config::source_dir())) {
		keys.push_back(build_key(config::primary(), config::editor_target));
		return keys;
	}
	for (const config::worktree& tree : config::worktrees()) {
		if (is_inside(file, tree.engine_source) || is_inside(file, tree.project_source)) {
			keys.push_back(build_key(tree, tree.game_target));
		}
	}
	return keys;
}

auto gse::ide::build_runner::source_state_path() -> std::filesystem::path {
	return gse::config::cache_dir() / "source_state.bin";
}

auto gse::ide::build_runner::build_state_path() -> std::filesystem::path {
	return gse::config::cache_dir() / "build_state.bin";
}

auto gse::ide::build_runner::build_times() -> std::unordered_map<id, std::int64_t> {
	std::ifstream in(build_state_path(), std::ios::binary);
	if (!in) {
		return {};
	}
	binary_reader reader(in);
	std::uint32_t magic = 0;
	std::uint32_t version = 0;
	std::uint32_t epoch = 0;
	reader & magic & version & epoch;
	if (!in || magic != build_state_magic || version != build_state_version || epoch != archive_format_epoch) {
		return {};
	}
	std::unordered_map<id, std::int64_t> times;
	reader & times;
	if (!in) {
		return {};
	}
	return times;
}

auto gse::ide::build_runner::record_build_time(const id key, const std::int64_t built_at) -> void {
	std::unordered_map<id, std::int64_t> times = build_times();
	times[key] = built_at;

	const std::filesystem::path path = build_state_path();
	std::filesystem::path temp = path;
	temp += ".tmp";
	{
		std::ofstream out(temp, std::ios::binary | std::ios::trunc);
		if (!out) {
			return;
		}
		binary_writer writer(out, build_state_magic, build_state_version);
		writer & times;
	}
	std::error_code ec;
	std::filesystem::rename(temp, path, ec);
}

auto gse::ide::build_runner::source_snapshot_time() -> std::int64_t {
	return static_cast<std::int64_t>(std::filesystem::file_time_type::clock::now().time_since_epoch().count());
}

auto gse::ide::build_runner::load_source_state(const std::filesystem::path& path) -> std::unordered_map<std::string, source_fingerprint> {
	std::ifstream in(path, std::ios::binary);
	if (!in) {
		return {};
	}
	binary_reader reader(in);
	std::uint32_t magic = 0;
	std::uint32_t version = 0;
	std::uint32_t epoch = 0;
	reader & magic & version & epoch;
	if (!in || magic != source_state_magic || version != source_state_version || epoch != archive_format_epoch) {
		return {};
	}
	std::unordered_map<std::string, source_fingerprint> state;
	reader & state;
	if (!in) {
		return {};
	}
	return state;
}

auto gse::ide::build_runner::save_source_state(const std::filesystem::path& path, const std::unordered_map<std::string, source_fingerprint>& state) -> void {
	std::filesystem::path temp = path;
	temp += ".tmp";
	{
		std::ofstream out(temp, std::ios::binary | std::ios::trunc);
		if (!out) {
			return;
		}
		binary_writer writer(out, source_state_magic, source_state_version);
		writer & state;
	}
	std::error_code ec;
	std::filesystem::rename(temp, path, ec);
}

auto gse::ide::build_runner::refresh_changed_sources(spawn::output_stream& stream, const config::worktree& tree, const std::string_view target) -> void {
	const std::filesystem::path state_path = source_state_path();
	std::error_code exists_ec;
	const bool seeding = !std::filesystem::exists(state_path, exists_ec);
	const std::unordered_map<std::string, source_fingerprint> previous = load_source_state(state_path);
	begin_build_touches();

	std::unordered_map<std::string, source_fingerprint> current = previous;
	std::size_t refreshed = 0;

	for (const std::filesystem::path& source_root : project_source_roots(tree, target)) {
		std::error_code walk_ec;
		if (!std::filesystem::is_directory(source_root, walk_ec)) {
			continue;
		}
		auto iterator = std::filesystem::recursive_directory_iterator(source_root, std::filesystem::directory_options::skip_permission_denied, walk_ec);
		const std::filesystem::recursive_directory_iterator end;
		for (; iterator != end; iterator.increment(walk_ec)) {
			if (walk_ec) {
				break;
			}
			const std::filesystem::directory_entry& entry = *iterator;
			std::error_code entry_ec;
			if (!entry.is_regular_file(entry_ec) || entry_ec || !is_build_source(entry.path())) {
				continue;
			}
			std::error_code size_ec;
			std::error_code time_ec;
			const std::uintmax_t size = entry.file_size(size_ec);
			const std::filesystem::file_time_type mtime = entry.last_write_time(time_ec);
			if (size_ec || time_ec) {
				continue;
			}
			source_fingerprint fingerprint{
				.size = size,
				.mtime = static_cast<std::int64_t>(mtime.time_since_epoch().count()),
			};
			std::string key = entry.path().generic_native_encoded_string();
			const auto found = previous.find(key);
			if (!seeding && (found == previous.end() || found->second != fingerprint)) {
				std::error_code touch_ec;
				std::filesystem::last_write_time(entry.path(), std::filesystem::file_time_type::clock::now(), touch_ec);
				if (!touch_ec) {
					++refreshed;
					std::error_code read_ec;
					const std::filesystem::file_time_type touched = std::filesystem::last_write_time(entry.path(), read_ec);
					if (!read_ec) {
						fingerprint.mtime = static_cast<std::int64_t>(touched.time_since_epoch().count());
					}
					note_build_touch(entry.path(), fingerprint.mtime);
				}
			}
			current[std::move(key)] = fingerprint;
		}
	}

	save_source_state(state_path, current);

	if (seeding) {
		spawn::emit(stream, "indexed " + std::to_string(current.size()) + " sources for change tracking");
	}
	else if (refreshed > 0) {
		spawn::emit(stream, "refreshed " + std::to_string(refreshed) + " changed source(s) before build");
	}
}

auto gse::ide::build_runner::cache_value(const std::filesystem::path& build_dir, const std::string_view key) -> std::string {
	std::ifstream cache(build_dir / "CMakeCache.txt");
	if (!cache) {
		return {};
	}

	const std::string prefix = std::string(key) + ":";
	std::string line;
	while (std::getline(cache, line)) {
		if (!line.starts_with(prefix)) {
			continue;
		}
		const std::size_t equals = line.find('=');
		if (equals == std::string::npos) {
			break;
		}
		return line.substr(equals + 1);
	}
	return {};
}

auto gse::ide::build_runner::compiler_bin_dir(const std::filesystem::path& build_dir) -> std::filesystem::path {
	const std::string compiler = cache_value(build_dir, "CMAKE_CXX_COMPILER");
	if (compiler.empty()) {
		return {};
	}
	std::filesystem::path bin = std::filesystem::path(compiler).parent_path();
	bin.make_preferred();
	return bin;
}

auto gse::ide::build_runner::retarget_build_path(const std::filesystem::path& path, const std::filesystem::path& from, const std::filesystem::path& to) -> std::filesystem::path {
	if (path == from) {
		return to;
	}
	if (path.empty() || !is_inside(path, from)) {
		return path;
	}
	return gse::config::generic(to / path.lexically_relative(from));
}

auto gse::ide::build_runner::worktree_for_config(const config::worktree& tree, const std::string_view name) -> config::worktree {
	if (name.empty() || name == active_build_config()) {
		return tree;
	}

	const build_config* selected = build_config_for(name);
	if (selected == nullptr) {
		return tree;
	}

	const std::filesystem::path& from = tree.project_build;
	const std::filesystem::path to = gse::config::generic(from.parent_path() / selected->directory);
	if (from.empty() || from == to) {
		return tree;
	}

	config::worktree out = tree;
	out.project_build = to;
	out.project_output = retarget_build_path(tree.project_output, from, to);
	out.project_compile_commands = retarget_build_path(tree.project_compile_commands, from, to);
	out.game_executable = retarget_build_path(tree.game_executable, from, to);
	return out;
}

auto gse::ide::build_runner::engine_build_dir_for_config(const config::worktree& tree, const std::string_view name) -> std::filesystem::path {
	const std::filesystem::path& editor_build = config::build_dir();
	if (name.empty() || name == active_build_config()) {
		return editor_build;
	}

	const build_config* selected = build_config_for(name);
	if (selected == nullptr) {
		return editor_build;
	}
	if (selected->source_relative.empty()) {
		return gse::config::generic(editor_build.parent_path() / selected->directory);
	}
	return gse::config::generic(tree.engine_root / selected->source_relative);
}

auto gse::ide::build_runner::editor_preset_build_dir() -> std::filesystem::path {
	const build_config* active = build_config_for(active_build_config());
	if (active == nullptr || active->source_relative.empty()) {
		return config::build_dir();
	}
	return gse::config::generic(gse::config::root_dir() / active->source_relative);
}

auto gse::ide::build_runner::preset_configure_command(const std::filesystem::path& engine_dir, const std::string_view name) -> std::wstring {
	return L"cmd.exe /c cmake -S \"" + engine_dir.wstring() + L"\" --preset " + std::wstring(name.begin(), name.end());
}

auto gse::ide::build_runner::ensure_engine_configured(spawn::output_stream& stream, const config::worktree& tree, const std::filesystem::path& build_dir, const std::string_view name) -> bool {
	if (!find_build_dir(build_dir).empty()) {
		return true;
	}

	if (name.empty() || name == active_build_config()) {
		spawn::emit(stream, "the editor's own build tree at " + build_dir.generic_display_string() + " is not configured");
		return false;
	}

	if (build_config_for(name) == nullptr) {
		spawn::emit(stream, "no build configuration named '" + std::string(name) + "' is defined in CMakePresets.json");
		return false;
	}

	spawn::emit(stream, "configuring the " + std::string(name) + " build tree; the first build of a configuration compiles everything");
	const std::filesystem::path compiler_bin = compiler_bin_dir(config::build_dir());
	if (spawn::run_capture(stream, preset_configure_command(tree.engine_root, name), tree.engine_root.wstring(), compiler_bin) != 0) {
		spawn::emit(stream, "configure failed");
		return false;
	}
	return !find_build_dir(build_dir).empty();
}

auto gse::ide::build_runner::configure_command(const config::worktree& tree, const std::filesystem::path& project_dir, const std::filesystem::path& build_dir, const std::filesystem::path& inherit_from) -> std::wstring {
	std::wstring command = L"cmd.exe /c cmake -G Ninja -S \"" + project_dir.wstring() + L"\" -B \"" + build_dir.wstring() + L"\"";
	command += L" -DGSE_ENGINE_DIR=\"" + tree.engine_root.wstring() + L"\"";
	command += L" -DVCPKG_MANIFEST_MODE=OFF";
	command += L" -DVCPKG_INSTALLED_DIR=\"" + (inherit_from / "vcpkg_installed").wstring() + L"\"";

	constexpr std::array<std::string_view, 7> inherited = {
		"CMAKE_TOOLCHAIN_FILE",
		"VCPKG_TARGET_TRIPLET",
		"VCPKG_OVERLAY_PORTS",
		"VCPKG_OVERLAY_TRIPLETS",
		"CMAKE_C_COMPILER",
		"CMAKE_CXX_COMPILER",
		"CMAKE_BUILD_TYPE",
	};

	for (const std::string_view key : inherited) {
		const std::string value = cache_value(inherit_from, key);
		if (value.empty()) {
			continue;
		}
		const std::wstring wide_key(key.begin(), key.end());
		command += L" -D" + wide_key + L"=\"" + std::filesystem::path(value).wstring() + L"\"";
	}

	return command;
}

auto gse::ide::build_runner::sdk_configure_command(const config::worktree& tree, const std::filesystem::path& build_dir) -> std::wstring {
	std::wstring command = L"cmd.exe /c cmake -G Ninja -S \"" + tree.project_root.wstring() + L"\" -B \"" + build_dir.wstring() + L"\"";
	command += L" -DGSE_SDK_DIR=\"" + tree.engine_root.wstring() + L"\"";
	return command;
}

auto gse::ide::build_runner::sdk_toolchain_bin(const config::worktree& tree) -> std::expected<std::filesystem::path, std::string> {
	const std::string required = gse::config::manifest_value(fs::read_text(tree.engine_root / "gse.manifest"), "toolchain");
	if (required.empty()) {
		return std::unexpected("the SDK image's gse.manifest names no toolchain");
	}
	const std::filesystem::path editor_bin = compiler_bin_dir(config::build_dir());
	const auto resolved = fs::resolve_links(editor_bin);
	if (!resolved) {
		return std::unexpected(resolved.error());
	}
	const std::string installed = resolved->parent_path().filename().generic_native_encoded_string();
	if (installed != required) {
		return std::unexpected(std::format("the SDK was built with toolchain '{}' but this editor runs '{}'; BMIs do not survive a compiler change, so install that release before building against this image", required, installed));
	}
	return *resolved;
}

auto gse::ide::build_runner::ensure_sdk_configured(spawn::output_stream& stream, const config::worktree& tree) -> std::filesystem::path {
	const std::filesystem::path& build_dir = tree.project_build;
	std::error_code ec;

	const auto compiler_bin = sdk_toolchain_bin(tree);
	if (!compiler_bin) {
		spawn::emit(stream, compiler_bin.error());
		log::println(log::level::error, log::category::task, "sdk build refused for {}: {}", tree.project_root.generic_display_string(), compiler_bin.error());
		return {};
	}

	if (!find_build_dir(build_dir).empty()) {
		const std::string bound = cache_value(build_dir, "GSE_SDK_DIR");
		const std::string expected = tree.engine_root.generic_native_encoded_string();
		if (bound == expected) {
			return build_dir;
		}
		spawn::emit(stream, "build tree was configured against " + (bound.empty() ? std::string("a source engine tree") : bound));
		spawn::emit(stream, "project now binds the SDK image " + expected + "; removing the stale build tree...");
		std::filesystem::remove_all(build_dir, ec);
		if (ec) {
			spawn::emit(stream, "could not remove " + build_dir.generic_display_string() + "; delete it and build again");
			return {};
		}
		ec.clear();
	}

	if (!std::filesystem::exists(tree.project_root / "CMakeLists.txt", ec)) {
		return {};
	}

	spawn::emit(stream, "configuring " + tree.project_root.generic_display_string() + " against the SDK image " + tree.engine_root.generic_display_string() + "...");
	std::filesystem::create_directories(build_dir, ec);
	if (spawn::run_capture(stream, sdk_configure_command(tree, build_dir), tree.project_root.wstring(), *compiler_bin) != 0) {
		spawn::emit(stream, "configure failed");
		return {};
	}
	return find_build_dir(build_dir);
}

auto gse::ide::build_runner::ensure_configured(spawn::output_stream& stream, const config::worktree& tree, const std::string_view name) -> std::filesystem::path {
	const std::filesystem::path& build_dir = tree.project_build;
	std::error_code ec;

	if (tree.installed) {
		return ensure_sdk_configured(stream, tree);
	}

	if (is_inside(tree.project_root, tree.engine_root)) {
		return ensure_engine_configured(stream, tree, build_dir, name) ? find_build_dir(build_dir) : std::filesystem::path{};
	}

	if (!find_build_dir(build_dir).empty()) {
		const std::string bound = cache_value(build_dir, "GSE_ENGINE_DIR");
		const std::string expected = tree.engine_root.generic_native_encoded_string();
		if (bound.empty() || bound == expected) {
			return build_dir;
		}

		spawn::emit(stream, "build tree was configured against " + bound);
		spawn::emit(stream, "project now binds " + expected + "; removing the stale build tree...");
		std::filesystem::remove_all(build_dir, ec);
		if (ec) {
			spawn::emit(stream, "could not remove " + build_dir.generic_display_string() + "; delete it and build again");
			return {};
		}
		ec.clear();
	}

	const std::filesystem::path& project_dir = tree.project_root;
	if (!std::filesystem::exists(project_dir / "CMakeLists.txt", ec)) {
		return {};
	}

	const std::filesystem::path engine_build = engine_build_dir_for_config(tree, name);
	if (!ensure_engine_configured(stream, tree, engine_build, name)) {
		return {};
	}

	spawn::emit(stream, "configuring " + project_dir.generic_display_string() + "...");
	std::filesystem::create_directories(build_dir, ec);

	const std::filesystem::path compiler_bin = compiler_bin_dir(engine_build);
	if (spawn::run_capture(stream, configure_command(tree, project_dir, build_dir, engine_build), project_dir.wstring(), compiler_bin) != 0) {
		spawn::emit(stream, "configure failed");
		return {};
	}

	return find_build_dir(build_dir);
}

auto gse::ide::build_runner::build_command(const std::filesystem::path& build_dir, const std::string_view target) -> std::wstring {
	std::wstring command = L"cmd.exe /c cmake --build \"" + build_dir.wstring() + L"\" --target ";
	command += std::wstring(target.begin(), target.end());
	return command;
}

auto gse::ide::build_runner::watch_editor_image(data& d) -> void {
	const editor_watch_stage stage = d.editor_watch.state();
	if (stage == editor_watch_stage::restarting || stage == editor_watch_stage::unavailable) {
		return;
	}

	if (stage == editor_watch_stage::awaiting_baseline) {
		d.editor_stamp = staging::running_stamp(os::current_executable(), config::editor_executable());
		if (d.editor_stamp.empty()) {
			log::println(log::level::warning, log::category::general, "editor_watch: this instance does not run from a staged image under {}, so rebuilds will not relaunch it", config::editor_executable().parent_path());
			d.editor_watch.enter(editor_watch_stage::unavailable);
			return;
		}
		log::println(log::level::info, log::category::general, "editor_watch: running staged image {}", d.editor_stamp);
		d.editor_watch.enter(editor_watch_stage::watching);
		return;
	}

	const time now = system_clock::now<time>();
	std::optional<staged_probe> probe = d.image_check.take();
	if (!probe) {
		if (!d.image_check.active() && now >= d.next_image_poll) {
			d.next_image_poll = now + seconds(1.f);
			d.image_check.start([adopt = !d.job.active()] {
				return probe_staged(config::editor_executable(), adopt);
			}, trace_id<"build_runner::image_probe">(), task::lane::io);
		}
		return;
	}

	if (!probe->error.empty()) {
		log::println(log::level::warning, log::category::general, "editor_watch: could not stage an outside build: {}", probe->error);
	}
	if (probe->current.empty() || probe->current == d.editor_stamp) {
		return;
	}

	if (d.job.active() || std::holds_alternative<viewport_attached>(d.viewport) || app::relaunch_pending()) {
		if (stage != editor_watch_stage::restart_held) {
			log::println(
				log::level::info,
				log::category::general,
				"editor_watch: staged image {} replaces {}, restart held (building {}, session {}, relaunching {})",
				probe->current,
				d.editor_stamp,
				d.job.active(),
				std::holds_alternative<viewport_attached>(d.viewport),
				app::relaunch_pending()
			);
			d.editor_watch.enter(editor_watch_stage::restart_held);
		}
		return;
	}

	const std::filesystem::path image = staging::current(config::editor_executable());
	if (image.empty()) {
		return;
	}
	log::println(log::level::info, log::category::general, "editor_watch: relaunching into staged image {}", probe->current);
	d.editor_watch.enter(editor_watch_stage::restarting);
	app::relaunch_self_on_exit(image, app::relaunch_reason::handover);
	gse::shutdown();
}

auto gse::ide::build_runner::probe_staged(const std::filesystem::path& output, const bool adopt) -> staged_probe {
	staged_probe probe;
	if (adopt && staging::awaiting_stage(output)) {
		if (const std::expected<std::filesystem::path, std::string> staged = staging::stage(output); !staged) {
			probe.error = staged.error();
		}
	}
	probe.current = staging::current_stamp(output);
	return probe;
}

auto gse::ide::build_runner::collect_module_write_conflicts(
	const std::span<const std::string> lines,
	const std::filesystem::path& build_dir
) -> std::vector<std::filesystem::path> {
	const bool write_failed = std::ranges::any_of(lines, [](const std::string& line) {
		return line.find(module_write_signature) != std::string::npos;
	});
	const bool file_exists = std::ranges::any_of(lines, [](const std::string& line) {
		return line.find(file_exists_signature) != std::string::npos;
	});
	const bool read_failed = std::ranges::any_of(lines, [](const std::string& line) {
		return line.find(module_read_signature) != std::string::npos;
	});
	if (!(write_failed && file_exists) && !read_failed) {
		return {};
	}

	constexpr std::string_view failed_marker = "FAILED:";
	constexpr std::string_view note_marker = "compiled module file is '";

	std::vector<std::filesystem::path> conflicts;
	std::unordered_set<std::string> seen;
	const std::filesystem::path normalized_build_dir = std::filesystem::absolute(build_dir).lexically_normal();
	for (const std::string& line : lines) {
		std::vector<std::string> candidates;
		if (line.starts_with(failed_marker)) {
			std::istringstream tokens(line.substr(failed_marker.size()));
			std::string token;
			while (tokens >> token) {
				if (!token.starts_with('[')) {
					candidates.push_back(token);
				}
			}
		}
		else {
			const std::size_t marker = line.find(note_marker);
			if (marker != std::string::npos) {
				const std::size_t begin = marker + note_marker.size();
				const std::size_t end = line.find('\'', begin);
				if (end != std::string::npos) {
					candidates.push_back(line.substr(begin, end - begin));
				}
			}
		}

		for (std::string& candidate : candidates) {
			std::filesystem::path gcm = std::move(candidate);
			if (gcm.extension() != ".gcm") {
				continue;
			}
			if (gcm.is_relative()) {
				gcm = normalized_build_dir / gcm;
			}
			gcm = std::filesystem::absolute(gcm).lexically_normal();
			const std::filesystem::path relative = gcm.lexically_relative(normalized_build_dir);
			if (relative.empty() || relative.is_absolute() || *relative.begin() == "..") {
				continue;
			}
			if (seen.insert(gcm.generic_native_encoded_string()).second) {
				conflicts.push_back(std::move(gcm));
			}
		}
	}
	return conflicts;
}

auto gse::ide::build_runner::parse_diagnostic_site(std::string_view text, const std::filesystem::path& build_dir) -> std::optional<diagnostic_site> {
	while (!text.empty() && (text.back() == ':' || text.back() == ',' || text.back() == ' ')) {
		text.remove_suffix(1);
	}
	while (!text.empty() && text.front() == ' ') {
		text.remove_prefix(1);
	}

	const auto trailing_number = [](std::string_view& head) -> std::optional<std::uint32_t> {
		const std::size_t colon = head.rfind(':');
		if (colon == std::string_view::npos || colon + 1 == head.size()) {
			return std::nullopt;
		}
		const std::string_view digits = head.substr(colon + 1);
		if (!std::ranges::all_of(digits, [](const unsigned char ch) { return std::isdigit(ch) != 0; })) {
			return std::nullopt;
		}
		std::uint32_t value = 0;
		if (std::from_chars(digits.data(), digits.data() + digits.size(), value).ec != std::errc{}) {
			return std::nullopt;
		}
		head = head.substr(0, colon);
		return value;
	};

	std::optional<std::uint32_t> last = trailing_number(text);
	if (!last) {
		return std::nullopt;
	}
	if (const std::optional<std::uint32_t> earlier = trailing_number(text)) {
		last = earlier;
	}

	std::filesystem::path file(text);
	if (file.empty() || !is_build_source(file)) {
		return std::nullopt;
	}
	if (file.is_relative()) {
		file = build_dir / file;
	}
	return diagnostic_site{
		.file = std::filesystem::absolute(file).lexically_normal(),
		.line = *last,
	};
}

auto gse::ide::build_runner::collect_error_sites(const std::span<const std::string> lines, const std::filesystem::path& build_dir) -> std::vector<build_error> {
	constexpr std::size_t max_errors = 32;
	constexpr std::size_t max_notes = 4;
	constexpr std::string_view error_marker = ": error: ";
	constexpr std::string_view fatal_marker = ": fatal error: ";
	constexpr std::string_view note_marker = ": note: ";
	constexpr std::string_view included_marker = "In file included from ";
	constexpr std::string_view imported_marker = "In module imported at ";
	constexpr std::string_view chain_marker = "from ";

	std::vector<build_error> errors;
	std::vector<std::filesystem::path> context;

	for (const std::string& line : lines) {
		std::string_view text = line;
		while (!text.empty() && text.front() == ' ') {
			text.remove_prefix(1);
		}

		if (text.starts_with(included_marker) || text.starts_with(imported_marker)) {
			context.clear();
			const std::size_t marker = text.starts_with(included_marker) ? included_marker.size() : imported_marker.size();
			if (const std::optional<diagnostic_site> site = parse_diagnostic_site(text.substr(marker), build_dir)) {
				context.push_back(site->file);
			}
			continue;
		}
		if (text.starts_with(chain_marker)) {
			if (const std::optional<diagnostic_site> site = parse_diagnostic_site(text.substr(chain_marker.size()), build_dir)) {
				context.push_back(site->file);
			}
			continue;
		}

		const std::size_t error_at = text.find(error_marker);
		const std::size_t fatal_at = text.find(fatal_marker);
		const std::size_t note_at = text.find(note_marker);
		const std::size_t head_end = std::min({ error_at, fatal_at, note_at });
		if (head_end == std::string_view::npos) {
			continue;
		}

		const std::size_t marker_size = head_end == fatal_at
			? fatal_marker.size()
			: head_end == error_at ? error_marker.size() : note_marker.size();

		const std::optional<diagnostic_site> site = parse_diagnostic_site(text.substr(0, head_end), build_dir);
		if (!site) {
			continue;
		}

		if (head_end == note_at) {
			if (errors.empty()) {
				continue;
			}
			build_error& owner = errors.back();
			if (owner.file != site->file && !std::ranges::contains(owner.related, site->file)) {
				owner.related.push_back(site->file);
			}
			if (owner.notes.size() < max_notes) {
				owner.notes.push_back(std::format("{}:{}: note: {}", site->file.generic_display_string(), site->line, text.substr(head_end + marker_size)));
			}
			continue;
		}

		if (errors.size() >= max_errors) {
			continue;
		}

		std::vector<std::filesystem::path> related = context;
		std::erase(related, site->file);
		errors.push_back({
			.file = site->file,
			.line = site->line,
			.message = std::string(text.substr(head_end + marker_size)),
			.related = std::move(related),
		});
	}

	return errors;
}

auto gse::ide::build_runner::failure_excerpt(const std::span<const std::string> lines) -> std::vector<std::string> {
	constexpr std::size_t max_lines = 80;

	const auto failed = std::ranges::find_if(lines, [](const std::string& line) {
		return line.starts_with("FAILED:");
	});
	const std::span<const std::string> from = failed != lines.end()
		? lines.subspan(static_cast<std::size_t>(failed - lines.begin()))
		: lines.last(std::min(lines.size(), max_lines));
	const std::span<const std::string> kept = from.first(std::min(from.size(), max_lines));
	return { kept.begin(), kept.end() };
}

auto gse::ide::build_runner::analysis_pause_state() -> std::atomic<std::uint8_t>& {
	static std::atomic<std::uint8_t> holds = 0;
	return holds;
}

auto gse::ide::build_runner::analysis_busy_state() -> std::atomic<bool>& {
	static std::atomic<bool> busy = false;
	return busy;
}

auto gse::ide::build_runner::hold_analysis(const analysis_hold reason, const bool held) -> void {
	const auto bit = static_cast<std::uint8_t>(1u << std::to_underlying(reason));
	if (held) {
		analysis_pause_state().fetch_or(bit, std::memory_order_acq_rel);
	}
	else {
		analysis_pause_state().fetch_and(static_cast<std::uint8_t>(~bit), std::memory_order_acq_rel);
	}
}

auto gse::ide::build_runner::analysis_pause_requested() -> bool {
	return analysis_pause_state().load(std::memory_order_acquire) != 0;
}

auto gse::ide::build_runner::report_analysis_busy(const bool busy) -> void {
	analysis_busy_state().store(busy, std::memory_order_release);
}

auto gse::ide::build_runner::analysis_busy() -> bool {
	return analysis_busy_state().load(std::memory_order_acquire);
}

auto gse::ide::build_runner::clear_stale_module_file(spawn::output_stream& stream, const std::filesystem::path& file) -> bool {
	constexpr int clear_attempts = 40;
	constexpr std::chrono::milliseconds clear_retry_delay(250);

	std::error_code ec;
	for (int attempt = 0; attempt < clear_attempts; ++attempt) {
		ec.clear();
		if (std::filesystem::remove(file, ec)) {
			return true;
		}
		if (!ec) {
			return false;
		}
		std::this_thread::sleep_for(clear_retry_delay);
	}

	spawn::emit(stream, "could not clear stale module cache file " + file.generic_display_string() + " after " + std::to_string(clear_attempts) + " attempts: " + ec.message());
	return false;
}

auto gse::ide::build_runner::collect_dependency_cycle(const std::span<const std::string> lines) -> std::string {
	for (const std::string& line : lines) {
		const std::size_t marker = line.find(dependency_cycle_signature);
		if (marker == std::string::npos) {
			continue;
		}

		const std::string tail = line.substr(marker + dependency_cycle_signature.size());
		const std::size_t begin = tail.find_first_not_of(" \t");
		const std::size_t end = tail.find_last_not_of(" \t\r.");
		if (begin == std::string::npos || end == std::string::npos || end < begin) {
			return {};
		}
		return tail.substr(begin, end - begin + 1);
	}
	return {};
}

auto gse::ide::build_runner::clear_dependency_log(spawn::output_stream& stream, const std::filesystem::path& build_dir) -> bool {
	constexpr int clear_attempts = 20;
	constexpr std::chrono::milliseconds clear_retry_delay(100);

	const std::filesystem::path deps = build_dir / ninja_deps_name;

	std::error_code ec;
	if (!std::filesystem::exists(deps, ec)) {
		spawn::emit(stream, "there is no ninja dependency log to clear, so the cycle is in the module sources themselves");
		return false;
	}

	for (int attempt = 0; attempt < clear_attempts; ++attempt) {
		ec.clear();
		if (std::filesystem::remove(deps, ec)) {
			spawn::emit(stream, "cleared the stale ninja dependency log " + deps.generic_display_string());
			spawn::emit(stream, "the retry rescans every module, so this build runs long");
			return true;
		}
		if (!ec) {
			return false;
		}
		std::this_thread::sleep_for(clear_retry_delay);
	}

	spawn::emit(stream, "could not clear " + deps.generic_display_string() + " after " + std::to_string(clear_attempts) + " attempts: " + ec.message());
	return false;
}

auto gse::ide::build_runner::run_build_with_module_recovery(
	const std::stop_token& st,
	spawn::output_stream& stream,
	const std::wstring& command,
	const std::filesystem::path& source_dir,
	const std::filesystem::path& build_dir,
	const std::filesystem::path& compiler_bin
) -> build_outcome {
	constexpr int max_attempts = 16;
	constexpr int analysis_wait_polls = 400;
	constexpr std::chrono::milliseconds analysis_poll_delay(50);

	for (int waited = 0; waited < analysis_wait_polls; ++waited) {
		if (!analysis_busy() || st.stop_requested() || stream.terminated.load(std::memory_order_acquire)) {
			break;
		}
		if (waited == 0) {
			spawn::emit(stream, "waiting for semantic analysis to release compiled modules...");
		}
		std::this_thread::sleep_for(analysis_poll_delay);
	}

	std::unordered_set<std::string> recovered;
	for (int attempt = 1; ; ++attempt) {
		spawn::begin_transcript(stream);
		const int code = spawn::run_capture(stream, command, source_dir.wstring(), compiler_bin);
		const std::vector<std::string> transcript = spawn::take_transcript(stream);
		const auto finish = [&]() -> build_outcome {
			return {
				.code = code,
				.errors = code == 0 ? std::vector<build_error>{} : collect_error_sites(transcript, build_dir),
				.output = code == 0 ? std::vector<std::string>{} : failure_excerpt(transcript),
			};
		};

		if (code == 0 || attempt >= max_attempts || st.stop_requested() || stream.terminated.load(std::memory_order_acquire)) {
			return finish();
		}

		if (const std::string cycle = collect_dependency_cycle(transcript); !cycle.empty()) {
			const std::string key = (build_dir / ninja_deps_name).generic_native_encoded_string();
			if (recovered.contains(key)) {
				spawn::emit(stream, "the dependency cycle survived clearing the ninja dependency log, so it is a real module cycle: " + cycle);
				return finish();
			}

			spawn::emit(stream, "ninja reported a dependency cycle: " + cycle);
			if (!clear_dependency_log(stream, build_dir)) {
				return finish();
			}

			recovered.insert(key);
			continue;
		}

		const std::vector<std::filesystem::path> conflicts = collect_module_write_conflicts(transcript, build_dir);
		if (conflicts.empty()) {
			return finish();
		}

		std::size_t cleared = 0;
		for (const std::filesystem::path& gcm : conflicts) {
			const std::string key = gcm.generic_native_encoded_string();
			if (recovered.contains(key)) {
				continue;
			}
			if (clear_stale_module_file(stream, gcm)) {
				recovered.insert(key);
				++cleared;
			}
		}

		if (cleared == 0) {
			return finish();
		}

		spawn::emit(stream, "cleared " + std::to_string(cleared) + " stale module cache file(s); retrying build");
	}
}

auto gse::ide::build_runner::refuse(build_completion& completion, spawn::output_stream& stream, std::string reason) -> void {
	spawn::emit(stream, reason);
	completion.output.push_back(std::move(reason));
	completion.succeeded = false;
}

auto gse::ide::build_runner::wasm_launcher(const config::worktree& tree) -> std::filesystem::path {
	std::filesystem::path launcher = tree.game_executable;
	launcher.replace_extension(".mjs");
	std::error_code ec;
	return std::filesystem::exists(launcher, ec) ? launcher : std::filesystem::path{};
}

auto gse::ide::build_runner::wasm_server(const config::worktree& tree) -> std::filesystem::path {
	const std::filesystem::path server = tree.game_executable.parent_path() / "serve.mjs";
	std::error_code ec;
	return std::filesystem::exists(server, ec) ? server : std::filesystem::path{};
}

auto gse::ide::build_runner::game_host_for(const config::worktree& tree, const std::string_view pinned_name) -> std::expected<game_host, std::string> {
	if (!pinned_name.empty()) {
		const snapshots::layout pinned = snapshots::layout_of(tree, pinned_name);
		std::error_code ec;
		if (!std::filesystem::exists(pinned.executable, ec)) {
			return std::unexpected(std::format("no snapshot named '{}' in this tree - {}", pinned_name, snapshots::listing(tree)));
		}
		return game_host{
			.program = pinned.executable,
			.working_dir = pinned.project,
			.snapshot = std::string(pinned_name),
		};
	}

	const std::filesystem::path launcher = wasm_launcher(tree);
	std::error_code ec;
	if (!launcher.empty()) {
		if (std::filesystem::exists(tree.game_executable, ec)) {
			return game_host{
				.program = tree.game_executable,
				.working_dir = tree.project_root,
				.attachable = false,
			};
		}
		return game_host{
			.program = "node",
			.prefix = { launcher.generic_display_string() },
			.working_dir = tree.project_root,
			.attachable = false,
		};
	}
	if (std::filesystem::exists(tree.game_executable, ec)) {
		if (staging::awaiting_stage(tree.game_executable)) {
			if (const std::expected<std::filesystem::path, std::string> staged = staging::stage(tree.game_executable); !staged) {
				return std::unexpected(staged.error());
			}
		}
		if (std::filesystem::path image = staging::current(tree.game_executable); !image.empty()) {
			return game_host{
				.program = std::move(image),
				.working_dir = tree.project_root,
			};
		}
		return std::unexpected(std::format("{} has not been staged yet - build it again", tree.game_executable.generic_display_string()));
	}
	return std::unexpected(std::format("no {} executable at {} - build it before asking for a run", tree.game_target, tree.game_executable.generic_display_string()));
}

auto gse::ide::build_runner::browser_host_for(spawn::output_stream& stream, const config::worktree& tree, const game_host& fallback) -> game_host {
	if (wasm_launcher(tree).empty()) {
		return fallback;
	}
	const std::filesystem::path server = wasm_server(tree);
	if (server.empty()) {
		spawn::emit(stream, "no serve.mjs beside " + tree.game_executable.generic_display_string() + "; running under node instead of the browser");
		return fallback;
	}
	return {
		.program = "node",
		.prefix = { server.generic_display_string(), "--open", "--headed", "--" },
		.working_dir = tree.project_root,
		.attachable = false,
	};
}

auto gse::ide::build_runner::test_report_path(const std::uint32_t generation) -> std::filesystem::path {
	return build_inbox::exits_dir() / std::format("tests_{}_{}.txt", win32::GetCurrentProcessId(), generation);
}

auto gse::ide::build_runner::engine_config_for(const launch_spec& launch, const std::uint32_t processes, const std::uint32_t generation) -> engine_config {
	const std::uint32_t hardware = std::max<std::uint32_t>(2, std::thread::hardware_concurrency());
	engine_config config{
		.worker_threads = std::max<std::uint32_t>(2, hardware / processes),
		.setting = launch.settings,
	};

	if (const scenario_run* scripted = std::get_if<scenario_run>(&launch.run)) {
		config.bench.scenario = scripted->name;
		config.bench.quiet = scripted->quiet;
	}
	else if (const timed_run* timed = std::get_if<timed_run>(&launch.run)) {
		config.exit_after = timed->exit_after;
	}
	else if (const test_run* tests = std::get_if<test_run>(&launch.run)) {
		config.test = {
			.filter = tests->filter,
			.tags = tests->tags,
			.report_out = test_report_path(generation).generic_display_string(),
			.all = tests->filter.empty() && tests->tags.empty(),
			.repeat = tests->repeat,
		};
	}
	return config;
}

auto gse::ide::build_runner::launch_process(build_completion& completion, spawn::output_stream& stream, const game_host& host, engine_config config, std::string label, const std::optional<attach_slot> attach) -> void {
	void* pipe = nullptr;
	std::filesystem::path graph_file;
	if (attach) {
		const win32::DWORD editor_pid = win32::GetCurrentProcessId();
		const std::string pipe_name = std::format("\\\\.\\pipe\\gse_editor_{}_{}_{}", editor_pid, attach->generation, attach->instance);
		const std::wstring wide_pipe(pipe_name.begin(), pipe_name.end());

		pipe = win32::CreateNamedPipeW(wide_pipe.c_str(), win32::pipe_access_duplex, win32::pipe_type_byte | win32::pipe_nowait, 1, sizeof(attached_input_message) * 512, sizeof(attached_surface_message) * 2, 0, nullptr);
		if (!win32::valid_handle(pipe)) {
			refuse(completion, stream, "failed to create the editor pipe for " + label);
			return;
		}

		config.attached = true;
		config.ipc_pipe_name = pipe_name;
		config.parent_pid = editor_pid;
		config.setting.insert(config.setting.begin(), std::format("Graphics.backend={}", enum_to_string(gpu::active_backend)));
		if (attach->instance == 0) {
			graph_file = std::filesystem::temp_directory_path() / std::format("gse_editor_game_graph_{}_{}_{}.bin", editor_pid, attach->generation, attach->instance);
			config.dump_system_graph_path = graph_file.generic_display_string();
		}
	}

	std::vector<std::string> words = host.prefix;
	words.append_range(write_args(game_args{
		.engine = std::move(config),
	}));

	const spawn::launched child = spawn::launch_streamed(os::command_line_of(host.program, words), host.working_dir.wstring());
	if (!win32::valid_handle(child.process)) {
		if (attach) {
			win32::CloseHandle(pipe);
		}
		refuse(completion, stream, "failed to launch " + label);
		return;
	}

	if (win32::valid_handle(child.input)) {
		win32::CloseHandle(child.input);
	}

	spawn::emit(stream, "launched " + label + " (pid " + std::to_string(child.pid) + ")");

	if (attach) {
		completion.game_launched = true;
		if (attach->instance == 0) {
			completion.graph_path = graph_file;
		}
	}
	completion.children.push_back({
		.instance = attach ? attach->instance : 0u,
		.process = child.process,
		.job = child.job,
		.output = child.output,
		.pid = child.pid,
		.surface_pipe = pipe,
		.attached = attach.has_value(),
		.label = std::move(label),
		.snapshot = host.snapshot,
	});
}

auto gse::ide::build_runner::launch_session(build_completion& completion, spawn::output_stream& stream, const config::worktree& tree, const launch_spec& launch, const std::uint32_t generation) -> void {
	const std::expected<game_host, std::string> host = game_host_for(tree, launch.snapshot);
	if (!host) {
		refuse(completion, stream, host.error());
		return;
	}

	const play_session& session = launch.session;
	const bool alone = runs_alone(launch);
	const bool dedicated_server = session.dedicated_server && !alone;
	const std::uint32_t clients = alone ? 1u : std::min<std::uint32_t>(std::max<std::uint32_t>(effective_clients(session), 1), max_attached_instances);
	const std::uint32_t processes = clients + (dedicated_server ? 1u : 0u) + 1u;

	engine_config shared = engine_config_for(launch, processes, generation);

	if (dedicated_server) {
		engine_config server = shared;
		server.net.role = network::session_role::dedicated;
		server.net.listen_port = session.base_port;
		launch_process(completion, stream, *host, std::move(server), "server", std::nullopt);
		shared.net.connect = std::format("127.0.0.1:{}", session.base_port);
	}

	const bool tests = std::holds_alternative<test_run>(launch.run);
	if (tests) {
		completion.results.push_back("report " + shared.test.report_out);
	}

	const game_host client = session.browser ? browser_host_for(stream, tree, *host) : *host;
	for (std::uint32_t i = 0; i < clients; ++i) {
		launch_process(
			completion,
			stream,
			client,
			shared,
			tests ? std::string("tests") : std::format("client {}", i + 1),
			takes_viewport(launch) && client.attachable ? std::optional(attach_slot{ .generation = generation, .instance = i }) : std::nullopt
		);
	}
}

auto gse::ide::build_runner::build_game(
	const std::stop_token& st,
	build_completion& completion,
	spawn::output_stream& stream,
	const config::worktree& tree,
	const build_request& request,
	const std::uint32_t next_generation
) -> void {
	if (const run_only* run = std::get_if<run_only>(&request.work)) {
		spawn::emit(stream, run->launch.snapshot.empty()
			? "running the existing " + tree.game_target + " without building"
			: "running " + tree.game_target + " from snapshot '" + run->launch.snapshot + "'");
		completion.generation = next_generation;
		completion.succeeded = true;
		if (!st.stop_requested()) {
			launch_session(completion, stream, tree, run->launch, next_generation);
		}
		return;
	}

	const std::filesystem::path build_dir = ensure_configured(stream, tree, request.config);
	if (build_dir.empty()) {
		refuse(completion, stream, "configured build directory is unavailable");
		return;
	}

	refresh_changed_sources(stream, tree, tree.game_target);
	const std::int64_t snapshot = source_snapshot_time();
	const std::filesystem::path compiler_bin = compiler_bin_dir(build_dir);

	spawn::emit(stream, "building " + tree.game_target + "...");
	completion.built = true;
	build_outcome outcome = run_build_with_module_recovery(st, stream, build_command(build_dir, tree.game_target), tree.project_root, build_dir, compiler_bin);
	if (outcome.code != 0) {
		spawn::emit(stream, "build failed (exit " + std::to_string(outcome.code) + ")");
		completion.errors = std::move(outcome.errors);
		completion.output = std::move(outcome.output);
		return;
	}

	spawn::emit(stream, "build succeeded");
	record_build_time(build_key(tree, tree.game_target), snapshot);
	if (wasm_launcher(tree).empty()) {
		if (const std::expected<std::filesystem::path, std::string> staged = staging::stage(tree.game_executable); !staged) {
			spawn::emit(stream, "the build could not be staged: " + staged.error());
		}
		else if (const std::size_t held = staging::sweep(tree.game_executable); held > 0) {
			spawn::emit(stream, std::format("{} earlier build(s) are still running; they keep their own copy and are cleaned up once they exit", held));
		}
	}
	completion.generation = next_generation;
	completion.succeeded = true;

	if (const build_and_run* run = std::get_if<build_and_run>(&request.work); run && !st.stop_requested()) {
		launch_session(completion, stream, tree, run->launch, next_generation);
	}
}

auto gse::ide::build_runner::editor_tree_build_dir(spawn::output_stream& stream) -> std::filesystem::path {
	const std::filesystem::path& running_build = config::build_dir();
	const std::filesystem::path preset_build = editor_preset_build_dir();

	if (config::canonical_path(preset_build) != config::canonical_path(running_build)) {
		spawn::emit(stream, "the editor runs from " + running_build.generic_display_string() + ", but CMakePresets.json builds " + std::string(active_build_config()) + " in " + preset_build.generic_display_string() + "; building there");
		if (find_build_dir(preset_build).empty()) {
			spawn::emit(stream, "configuring " + preset_build.generic_display_string() + "; the first build of a tree compiles everything");
			const std::filesystem::path& root = gse::config::root_dir();
			if (spawn::run_capture(stream, preset_configure_command(root, active_build_config()), root.wstring(), compiler_bin_dir(running_build)) != 0) {
				spawn::emit(stream, "configure failed");
				return {};
			}
		}
	}

	const std::filesystem::path build_dir = find_build_dir(preset_build);
	if (build_dir.empty()) {
		spawn::emit(stream, "configured build directory is unavailable");
	}
	return build_dir;
}

auto gse::ide::build_runner::build_tool(const std::stop_token& st, build_completion& completion, spawn::output_stream& stream, const build_target target) -> void {
	const std::filesystem::path build_dir = editor_tree_build_dir(stream);
	if (build_dir.empty()) {
		return;
	}

	spawn::emit(stream, "building " + std::string(cmake_target(target)) + "...");
	completion.built = true;
	build_outcome outcome = run_build_with_module_recovery(st, stream, build_command(build_dir, cmake_target(target)), gse::config::root_dir(), build_dir, compiler_bin_dir(build_dir));
	if (outcome.code != 0) {
		spawn::emit(stream, "build failed (exit " + std::to_string(outcome.code) + ")");
		completion.errors = std::move(outcome.errors);
		completion.output = std::move(outcome.output);
		return;
	}
	completion.succeeded = true;
}

auto gse::ide::build_runner::rebuild_editor(const std::stop_token& st, build_completion& completion, spawn::output_stream& stream) -> void {
	const std::filesystem::path& running_build = config::build_dir();
	const std::filesystem::path preset_build = editor_preset_build_dir();
	const bool relocating = config::canonical_path(preset_build) != config::canonical_path(running_build);

	const std::filesystem::path build_dir = editor_tree_build_dir(stream);
	if (build_dir.empty()) {
		return;
	}

	refresh_changed_sources(stream, config::primary(), config::editor_target);
	const std::int64_t snapshot = source_snapshot_time();
	const std::filesystem::path compiler_bin = compiler_bin_dir(build_dir);

	const std::filesystem::path editor_exe = relocating
		? retarget_build_path(config::editor_executable(), running_build, preset_build)
		: config::editor_executable();

	spawn::emit(stream, "rebuilding editor...");
	completion.built = true;
	build_outcome outcome = run_build_with_module_recovery(st, stream, build_command(build_dir, config::editor_target), gse::config::root_dir(), build_dir, compiler_bin);
	if (outcome.code != 0) {
		spawn::emit(stream, "rebuild failed (exit " + std::to_string(outcome.code) + "); the running editor is unchanged");
		completion.errors = std::move(outcome.errors);
		completion.output = std::move(outcome.output);
		return;
	}

	const std::expected<std::filesystem::path, std::string> staged = staging::stage(editor_exe);
	if (!staged) {
		spawn::emit(stream, "rebuild succeeded but could not be staged: " + staged.error());
		return;
	}
	if (const std::size_t held = staging::sweep(editor_exe); held > 0) {
		spawn::emit(stream, std::format("{} earlier editor image(s) are still running; they are cleaned up once those instances exit", held));
	}

	if (relocating) {
		spawn::emit(stream, "relaunching from " + editor_exe.generic_display_string() + "; " + running_build.generic_display_string() + " is no longer used and can be deleted once nothing runs from it");
	}

	record_build_time(build_key(config::primary(), config::editor_target), snapshot);

	if (st.stop_requested()) {
		return;
	}

	completion.succeeded = true;

	spawn::emit(stream, "rebuild succeeded; relaunching editor from " + staged->generic_display_string());
	app::relaunch_self_on_exit(*staged, app::relaunch_reason::handover);
	gse::shutdown();
}

auto gse::ide::build_runner::run_snapshot_job(build_completion& completion, spawn::output_stream& stream, const config::worktree& tree, const build_request& request, const std::span<const std::string> in_use) -> void {
	if (const drop_snapshot* dropped = std::get_if<drop_snapshot>(&request.work)) {
		if (std::ranges::contains(in_use, dropped->name)) {
			refuse(completion, stream, std::format("a game started from snapshot '{}' is still running - drop it once that run has exited", dropped->name));
			return;
		}
		if (const std::expected<void, std::string> removed = snapshots::drop(tree, dropped->name); !removed) {
			refuse(completion, stream, removed.error());
			return;
		}
		spawn::emit(stream, "dropped snapshot '" + dropped->name + "'");
		completion.succeeded = true;
		return;
	}

	const take_snapshot& taken = std::get<take_snapshot>(request.work);
	const std::expected<snapshots::summary, std::string> pinned = taken.from.empty()
		? snapshots::take(tree, taken.name)
		: snapshots::derive(tree, taken.from, taken.name);
	if (!pinned) {
		refuse(completion, stream, pinned.error());
		return;
	}

	spawn::emit(stream, std::format("snapshot '{}' holds {} files, {:.1f:MiB}, at {}", taken.name, pinned->files, pinned->size, pinned->where.root.generic_display_string()));
	completion.results = {
		"snapshot " + pinned->where.root.generic_display_string(),
		"resources " + pinned->where.resources.generic_display_string(),
		"project " + pinned->where.project.generic_display_string(),
		std::format("files {}", pinned->files),
		std::format("size {:.1f:MiB}", pinned->size),
	};
	completion.succeeded = true;
}

auto gse::ide::build_runner::build_worker(const std::stop_token& st, const std::shared_ptr<spawn::output_stream> stream, const build_request request, const std::uint32_t next_generation, const std::vector<std::string> snapshots_in_use) -> build_completion {
	const auto trees = config::worktrees();
	const auto named = std::ranges::find(trees, request.tree, &config::worktree::name);
	const config::worktree& base = named != trees.end() ? *named : config::primary();
	const bool editor = request.target == build_target::editor;
	const bool editor_tree = editor || is_tool(request.target);
	build_completion completion{
		.key = editor_tree
			? build_key(config::primary(), cmake_target(request.target))
			: build_key(base, base.game_target),
		.kind = editor_tree ? stream_kind::build_editor : stream_kind::build_game,
		.tree = editor_tree ? config::primary().name : base.name,
	};

	if (is_tool(request.target)) {
		build_tool(st, completion, *stream, request.target);
	}
	else if (editor) {
		if (!request.config.empty() && request.config != active_build_config()) {
			spawn::emit(*stream, "the editor always rebuilds in the configuration it is running, so '" + request.config + "' was ignored");
		}
		rebuild_editor(st, completion, *stream);
	}
	else if (!request.config.empty() && build_config_for(request.config) == nullptr) {
		spawn::emit(*stream, "no build configuration named '" + request.config + "' is defined in CMakePresets.json");
	}
	else {
		const config::worktree tree = worktree_for_config(base, request.config);
		if (!request.config.empty() && request.config != active_build_config()) {
			spawn::emit(*stream, "building in " + std::string(build_config_label(request.config)) + " (" + tree.project_build.generic_display_string() + ")");
		}
		if (compiles(request.work) || launch_of(request.work)) {
			build_game(st, completion, *stream, tree, request, next_generation);
		}
		else {
			run_snapshot_job(completion, *stream, tree, request, snapshots_in_use);
		}
	}

	spawn::close_process(*stream);
	return completion;
}

auto gse::ide::build_runner::start_build(const channel_write<attached_session_ended, stream_opened, build_finished, attached_surface_ready, attached_fatal_reported> events_out, data& d, const build_request& request) -> void {
	if (d.job.active()) {
		return;
	}

	if (std::holds_alternative<viewport_failed>(d.viewport)) {
		d.viewport = std::monostate{};
	}

	build_request resolved = request;
	std::string profile_note;
	if (!resolved.profile.empty()) {
		if (const build_profile* named = profile_for(d.profiles, resolved.profile)) {
			resolved.config = named->config;
			if (launch_spec* launch = launch_of(resolved.work)) {
				launch->session = named->session;
			}
		}
		else {
			profile_note = "no build profile named '" + resolved.profile + "'; building with the editor's own configuration and one attached client";
			log::println(log::level::warning, log::category::task, "{}", profile_note);
		}
	}

	const launch_spec* launch = resolved.target == build_target::game ? launch_of(std::as_const(resolved.work)) : nullptr;
	const bool claims_viewport = launch && takes_viewport(*launch);
	if (const viewport_attached* live = std::get_if<viewport_attached>(&d.viewport); claims_viewport && !resolved.inbox_id.empty() && live && live->owner == viewport_owner::agent && !std::ranges::all_of(live->instances, [](const instance_stage stage) { return stage == instance_stage::ended; })) {
		log::println(log::level::info, log::category::task, "build_runner: refused agent launch {} - an agent's attached game (generation {}) still owns the viewport", resolved.inbox_id, live->generation);
		return;
	}
	if (const std::optional<std::uint32_t> ended = claims_viewport ? stop_attached_session(d, "an attached launch takes the viewport") : std::nullopt) {
		events_out.push<attached_session_ended>({
			.generation = *ended,
		});
	}
	if (launch && !std::holds_alternative<test_run>(launch->run)) {
		d.session = launch->session;
	}

	std::string name = job_label(resolved.target, resolved.work);
	if (resolved.target == build_target::game && !resolved.config.empty() && resolved.config != active_build_config()) {
		name += " [" + std::string(build_config_label(resolved.config)) + "]";
	}
	if (!resolved.tree.empty() && resolved.tree != config::primary().name) {
		name += " (" + resolved.tree + ")";
	}

	auto stream = std::make_shared<spawn::output_stream>();
	stream->running.store(true, std::memory_order_release);
	if (!profile_note.empty()) {
		spawn::emit(*stream, profile_note);
	}
	++d.build_run;
	events_out.push<stream_opened>({
		.name = name,
		.kind = resolved.target == build_target::game ? stream_kind::build_game : stream_kind::build_editor,
		.stream = stream,
		.run = d.build_run,
	});

	hold_analysis(analysis_hold::job, true);

	if (claims_viewport) {
		d.viewport = viewport_launching{
			.owner = resolved.inbox_id.empty() ? viewport_owner::owner : viewport_owner::agent,
		};
	}

	std::vector<std::string> snapshots_in_use;
	for (const attached_game& game : d.games) {
		if (!game.snapshot.empty()) {
			snapshots_in_use.push_back(game.snapshot);
		}
	}

	d.inbox_id = resolved.inbox_id;
	d.active_stream = stream;
	d.job.start(
		[stream = std::move(stream), resolved = std::move(resolved), generation = d.game_generation + 1, snapshots_in_use = std::move(snapshots_in_use)](const std::stop_token& st) mutable {
			return build_worker(st, std::move(stream), std::move(resolved), generation, std::move(snapshots_in_use));
		},
		trace_id<"build_runner::build">(),
		task::lane::background
	);
}

auto gse::ide::build_runner::drain_completion(const channel_write<attached_session_ended, stream_opened, build_finished, attached_surface_ready, attached_fatal_reported> events_out, data& d) -> void {
	std::optional<build_completion> finished = d.job.take();
	if (!finished) {
		return;
	}
	hold_analysis(analysis_hold::job, false);

	if (finished->generation != 0) {
		d.game_generation = finished->generation;
	}
	if (finished->game_launched) {
		d.game_graph_path = std::move(finished->graph_path);
		for (attached_game& game : d.games) {
			game.owns_pipe = false;
		}
	}

	if (d.inbox_id.empty() && !finished->children.empty()) {
		if (const std::optional<std::uint32_t> ended = stop_games(d, "the owner started a new play session")) {
			events_out.push<attached_session_ended>({
				.generation = *ended,
			});
		}
	}

	const viewport_launching* launching = std::get_if<viewport_launching>(&d.viewport);
	viewport_attached attached{
		.owner = launching ? launching->owner : viewport_owner::owner,
		.generation = finished->generation,
	};
	std::vector<std::uint32_t> pids;
	for (launched_child& child : finished->children) {
		pids.push_back(child.pid);
		if (child.attached && child.instance < max_attached_instances) {
			close_surface_pipe(d, child.instance);
			d.pipes[child.instance].generation = finished->generation;
			d.pipes[child.instance].instance = child.instance;
			d.pipes[child.instance].handle = child.surface_pipe;
			d.pipes[child.instance].stage.enter(surface_pipe_stage::listening);
			attached.instances[child.instance] = instance_stage::awaiting_surface;
		}

		auto child_stream = std::make_shared<spawn::output_stream>();
		child_stream->running.store(true, std::memory_order_release);
		spawn::attach_process(*child_stream, child.process, child.job);
		events_out.push<stream_opened>({
			.name = std::format("{} {}", child.label, child.pid),
			.kind = stream_kind::game,
			.stream = child_stream,
			.attached_instance = child.attached ? std::optional(child.instance) : std::nullopt,
		});

		d.games.push_back({
			.generation = finished->generation,
			.instance = child.instance,
			.process = child.process,
			.pid = child.pid,
			.stream = std::move(child_stream),
			.output = child.output,
			.owns_pipe = child.attached,
			.snapshot = std::move(child.snapshot),
		});
	}
	if (std::ranges::contains(attached.instances, instance_stage::awaiting_surface)) {
		d.viewport = attached;
	}
	else if (launching) {
		d.viewport = std::monostate{};
	}
	d.active_stream.reset();

	events_out.push<build_finished>({
		.key = finished->key,
		.run = d.build_run,
		.kind = finished->kind,
		.errors = std::move(finished->errors),
		.output = std::move(finished->output),
		.results = std::move(finished->results),
		.pids = std::move(pids),
		.tree = std::move(finished->tree),
		.inbox_id = std::exchange(d.inbox_id, {}),
		.succeeded = finished->succeeded,
		.built = finished->built,
	});
}

auto gse::ide::build_runner::poll_games(const channel_write<attached_session_ended, stream_opened, build_finished, attached_surface_ready, attached_fatal_reported> events_out, data& d) -> void {
	for (std::size_t i = 0; i < d.games.size();) {
		attached_game& game = d.games[i];
		if (game.output && !spawn::pump_output(*game.stream, game.output, game.pending)) {
			win32::CloseHandle(game.output);
			game.output = nullptr;
		}
		if (win32::WaitForSingleObject(game.process, 0) != win32::wait_object_0 || spawn::job_active(*game.stream)) {
			++i;
			continue;
		}
		reap_game(game);

		const bool owned_pipe = game.owns_pipe;
		const std::uint32_t generation = game.generation;
		const std::uint32_t instance = game.instance;

		if (owned_pipe) {
			poll_surface_pipe(events_out, d, instance);
			close_surface_pipe(d, instance);
			if (session_for(d.viewport, generation, instance)) {
				viewport_attached& attached = std::get<viewport_attached>(d.viewport);
				attached.instances[instance] = instance_stage::ended;
				attached.surfaces[instance].reset();
				if (std::ranges::all_of(attached.instances, [](const instance_stage stage) { return stage == instance_stage::ended; })) {
					d.viewport = std::monostate{};
				}
			}
			events_out.push<attached_session_ended>({
				.generation = generation,
				.instance = instance,
			});
		}
		d.games.erase(d.games.begin() + static_cast<std::ptrdiff_t>(i));

		const bool clients_remain = std::ranges::any_of(d.games, [generation](const attached_game& sibling) {
			return sibling.generation == generation && sibling.owns_pipe;
		});

		if (owned_pipe && !clients_remain) {
			for (attached_game& sibling : d.games) {
				if (sibling.generation == generation) {
					spawn::terminate_process(*sibling.stream);
				}
			}
		}
	}
}

auto gse::ide::build_runner::report_game_exit(spawn::output_stream& stream, const std::uint32_t pid, const std::uint32_t exit_code) -> void {
	constexpr std::size_t tail_lines = 40;

	std::vector<std::string> lines;
	{
		std::lock_guard _(stream.mutex);
		const std::size_t first = stream.lines.size() > tail_lines ? stream.lines.size() - tail_lines : 0;
		lines.assign(stream.lines.begin() + static_cast<std::ptrdiff_t>(first), stream.lines.end());
	}
	build_inbox::publish_exit(pid, exit_code, lines);

	spawn::emit(stream, std::format("game (pid {}) exited with code 0x{:x}", pid, exit_code));
	if (exit_code == 0) {
		log::println(log::level::info, log::category::general, "game (pid {}) exited with code 0", pid);
		return;
	}

	std::string tail;
	for (const std::string& line : lines) {
		tail += "\n  ";
		tail += line;
	}
	log::println(log::level::error, log::category::general, "game (pid {}) exited with code 0x{:x}; last output:{}", pid, exit_code, tail);
}

auto gse::ide::build_runner::poll_stopping_games(data& d, const bool block_until_exit) -> void {
	if (d.stopping.empty()) {
		return;
	}

	const bool expired = system_clock::now<time>() >= d.stopping_deadline;

	std::erase_if(
		d.stopping,
		[&](attached_game& game) {
			const win32::DWORD timeout = block_until_exit ? 5000 : 0;
			if (!expired && win32::WaitForSingleObject(game.process, timeout) != win32::wait_object_0) {
				return false;
			}
			reap_game(game);
			return true;
		}
	);
}

auto gse::ide::build_runner::reap_game(attached_game& game) -> void {
	if (game.output) {
		spawn::pump_output(*game.stream, game.output, game.pending);
		win32::CloseHandle(game.output);
		game.output = nullptr;
	}
	win32::DWORD exit_code = 0;
	win32::GetExitCodeProcess(game.process, &exit_code);
	spawn::close_process(*game.stream);
	win32::CloseHandle(game.process);
	report_game_exit(*game.stream, game.pid, exit_code);
}

auto gse::ide::build_runner::stop_games(data& d, const std::string_view reason) -> std::optional<std::uint32_t> {
	const viewport_attached* attached = std::get_if<viewport_attached>(&d.viewport);
	const std::optional<std::uint32_t> ended = attached ? std::optional(attached->generation) : std::nullopt;
	std::ranges::stable_sort(d.games, [](const attached_game& a, const attached_game& b) {
		return a.owns_pipe && !b.owns_pipe;
	});
	for (attached_game& game : d.games) {
		log::println(log::level::info, log::category::general, "build_runner: terminating game (pid {}, generation {}) - {}", game.pid, game.generation, reason);
		spawn::terminate_process(*game.stream);
		d.stopping.push_back(std::move(game));
	}
	d.games.clear();
	d.stopping_deadline = system_clock::now<time>() + seconds(5.f);
	for (std::uint32_t instance = 0; instance < max_attached_instances; ++instance) {
		close_surface_pipe(d, instance);
	}
	if (ended) {
		d.viewport = std::monostate{};
	}
	return ended;
}

auto gse::ide::build_runner::stop_attached_session(data& d, const std::string_view reason) -> std::optional<std::uint32_t> {
	const viewport_attached* live = std::get_if<viewport_attached>(&d.viewport);
	if (!live) {
		return std::nullopt;
	}
	const viewport_attached stopped = *live;
	const std::uint32_t generation = stopped.generation;

	const auto [first, last] = std::ranges::stable_partition(d.games, [generation](const attached_game& game) {
		return game.generation != generation;
	});
	std::ranges::stable_sort(first, last, [](const attached_game& a, const attached_game& b) {
		return a.owns_pipe && !b.owns_pipe;
	});
	for (attached_game& game : std::ranges::subrange(first, last)) {
		log::println(log::level::info, log::category::general, "build_runner: terminating attached game (pid {}, generation {}, {}-owned) - {}", game.pid, generation, stopped.owner == viewport_owner::agent ? "agent" : "owner", reason);
		spawn::terminate_process(*game.stream);
		d.stopping.push_back(std::move(game));
	}
	d.games.erase(first, last);
	d.stopping_deadline = system_clock::now<time>() + seconds(5.f);

	for (std::uint32_t instance = 0; instance < max_attached_instances; ++instance) {
		if (stopped.instances[instance] != instance_stage::ended) {
			close_surface_pipe(d, instance);
		}
	}
	d.viewport = std::monostate{};
	return generation;
}

auto gse::ide::build_runner::close_surface_pipe(data& d, const std::uint32_t instance) -> void {
	if (instance >= max_attached_instances) {
		return;
	}
	surface_pipe& pipe = d.pipes[instance];
	if (pipe.stage.state() != surface_pipe_stage::closed) {
		win32::DisconnectNamedPipe(pipe.handle);
		win32::CloseHandle(pipe.handle);
		pipe.stage.enter(surface_pipe_stage::closed);
	}
	pipe.handle = nullptr;
	reset_surface_reads(pipe);
	pipe.generation = 0;
	pipe.revision_base = 0;
	pipe.last_revision = 0;
}

auto gse::ide::build_runner::reset_surface_reads(surface_pipe& pipe) -> void {
	pipe.received = 0;
	pipe.magic.reset();
	pipe.pending_tail.clear();
}

auto gse::ide::build_runner::message_size(const std::uint32_t magic) -> std::size_t {
	if (magic == attached_surface_magic) {
		return sizeof(attached_surface_message);
	}
	if (magic == attached_fatal_magic) {
		return sizeof(attached_fatal_message);
	}
	return 0;
}

auto gse::ide::build_runner::release_surface_client(data& d, const std::uint32_t instance) -> void {
	surface_pipe& pipe = d.pipes[instance];
	const auto owner = std::ranges::find_if(d.games, [&pipe, instance](const attached_game& game) {
		return game.owns_pipe && game.instance == instance && game.generation == pipe.generation;
	});
	if (owner == d.games.end() || !spawn::job_active(*owner->stream)) {
		close_surface_pipe(d, instance);
		return;
	}
	win32::DisconnectNamedPipe(pipe.handle);
	pipe.stage.enter(surface_pipe_stage::listening);
	reset_surface_reads(pipe);
	pipe.revision_base = pipe.last_revision;
	if (session_for(d.viewport, pipe.generation, instance)) {
		viewport_attached& attached = std::get<viewport_attached>(d.viewport);
		attached.instances[instance] = instance_stage::awaiting_surface;
		attached.surfaces[instance].reset();
	}
}

auto gse::ide::build_runner::adopt_surface_client(data& d, const std::uint32_t instance) -> void {
	const surface_pipe& pipe = d.pipes[instance];
	unsigned long client = 0;
	if (!win32::GetNamedPipeClientProcessId(pipe.handle, &client)) {
		return;
	}
	const auto owner = std::ranges::find_if(d.games, [&pipe, instance](const attached_game& game) {
		return game.owns_pipe && game.instance == instance && game.generation == pipe.generation;
	});
	if (owner == d.games.end() || owner->pid == client) {
		return;
	}
	void* process = win32::OpenProcess(win32::synchronize | win32::process_query_limited_information, 0, client);
	if (!win32::valid_handle(process)) {
		return;
	}
	win32::CloseHandle(owner->process);
	owner->process = process;
	owner->pid = static_cast<std::uint32_t>(client);
	spawn::adopt_process(*owner->stream, process);
	spawn::emit(*owner->stream, std::format("relaunched as pid {}", client));
}

auto gse::ide::build_runner::session_for(const viewport_state& viewport, const std::uint32_t generation, const std::uint32_t instance) -> bool {
	const viewport_attached* attached = std::get_if<viewport_attached>(&viewport);
	return attached
		&& attached->generation == generation
		&& instance < max_attached_instances
		&& attached->instances[instance] != instance_stage::ended;
}

auto gse::ide::build_runner::instance_active(const viewport_state& viewport, const std::uint32_t instance) -> bool {
	const viewport_attached* attached = std::get_if<viewport_attached>(&viewport);
	return attached
		&& instance < max_attached_instances
		&& attached->instances[instance] == instance_stage::active;
}

auto gse::ide::build_runner::import_surface_handles(attached_surface_message& message) -> bool {
	void* game = win32::OpenProcess(win32::process_dup_handle, 0, message.pid);
	if (!win32::valid_handle(game)) {
		return false;
	}

	std::array<void*, attached_ring_size> surfaces{};
	void* produced_semaphore = nullptr;
	void* consumed_semaphore = nullptr;
	bool ok = true;
	for (std::size_t i = 0; i < attached_ring_size; ++i) {
		if (!win32::DuplicateHandle(game, message.surface_handles[i], win32::GetCurrentProcess(), &surfaces[i], 0, 0, win32::duplicate_same_access)) {
			ok = false;
		}
	}
	if (ok && !win32::DuplicateHandle(game, message.produced_semaphore_handle, win32::GetCurrentProcess(), &produced_semaphore, 0, 0, win32::duplicate_same_access)) {
		ok = false;
	}
	if (ok && !win32::DuplicateHandle(game, message.consumed_semaphore_handle, win32::GetCurrentProcess(), &consumed_semaphore, 0, 0, win32::duplicate_same_access)) {
		ok = false;
	}
	win32::CloseHandle(game);

	if (!ok) {
		for (void* surface : surfaces) {
			if (win32::valid_handle(surface)) {
				win32::CloseHandle(surface);
			}
		}
		if (win32::valid_handle(produced_semaphore)) {
			win32::CloseHandle(produced_semaphore);
		}
		if (win32::valid_handle(consumed_semaphore)) {
			win32::CloseHandle(consumed_semaphore);
		}
		return false;
	}

	for (std::size_t i = 0; i < attached_ring_size; ++i) {
		message.surface_handles[i] = surfaces[i];
	}
	message.produced_semaphore_handle = produced_semaphore;
	message.consumed_semaphore_handle = consumed_semaphore;
	return true;
}

auto gse::ide::build_runner::own_surface_message(attached_surface_message message) -> std::shared_ptr<const attached_surface_message> {
	return {
		new attached_surface_message(std::move(message)),
		[](const attached_surface_message* owned) {
			for (void* surface : owned->surface_handles) {
				if (win32::valid_handle(surface)) {
					win32::CloseHandle(surface);
				}
			}
			if (win32::valid_handle(owned->produced_semaphore_handle)) {
				win32::CloseHandle(owned->produced_semaphore_handle);
			}
			if (win32::valid_handle(owned->consumed_semaphore_handle)) {
				win32::CloseHandle(owned->consumed_semaphore_handle);
			}
			delete owned;
		},
	};
}

auto gse::ide::build_runner::poll_surface_pipe(const channel_write<attached_session_ended, stream_opened, build_finished, attached_surface_ready, attached_fatal_reported> events_out, data& d, const std::uint32_t instance) -> void {
	surface_pipe& pipe = d.pipes[instance];
	if (pipe.stage.state() == surface_pipe_stage::closed) {
		return;
	}

	if (pipe.stage.state() == surface_pipe_stage::listening) {
		if (win32::ConnectNamedPipe(pipe.handle, nullptr) == 0) {
			const win32::DWORD error = win32::GetLastError();
			if (error == win32::error_pipe_listening) {
				return;
			}
			if (error != win32::error_pipe_connected) {
				close_surface_pipe(d, instance);
				return;
			}
		}
		pipe.stage.enter(surface_pipe_stage::connected);
		adopt_surface_client(d, instance);
	}

	win32::DWORD available = 0;
	while (true) {
		if (!win32::PeekNamedPipe(pipe.handle, nullptr, 0, nullptr, &available, nullptr)) {
			if (win32::GetLastError() == win32::error_broken_pipe) {
				release_surface_client(d, instance);
			}
			return;
		}
		if (available == 0) {
			return;
		}
		win32::DWORD read = 0;
		const std::size_t expected = pipe.magic ? message_size(*pipe.magic) : sizeof(std::uint32_t);
		const auto remaining = static_cast<win32::DWORD>(expected - pipe.received);
		if (!win32::ReadFile(pipe.handle, pipe.bytes.data() + pipe.received, remaining, &read, nullptr)) {
			const win32::DWORD error = win32::GetLastError();
			if (error == win32::error_broken_pipe) {
				release_surface_client(d, instance);
			}
			else if (error != win32::error_no_data) {
				close_surface_pipe(d, instance);
			}
			return;
		}
		if (read == 0) {
			return;
		}
		pipe.received += read;
		if (pipe.received < expected) {
			continue;
		}

		if (!pipe.magic) {
			std::uint32_t magic = 0;
			std::memcpy(&magic, pipe.bytes.data(), sizeof(magic));
			if (message_size(magic) == 0) {
				log::println(log::level::warning, log::category::general, "attached pipe: unknown message magic {:#x} from instance {}; closing pipe", magic, instance);
				close_surface_pipe(d, instance);
				return;
			}
			pipe.magic = magic;
			continue;
		}

		if (*pipe.magic == attached_surface_magic) {
			attached_surface_message surface{};
			std::memcpy(&surface, pipe.bytes.data(), sizeof(surface));
			if (!import_surface_handles(surface)) {
				close_surface_pipe(d, instance);
				return;
			}
			pipe.last_revision = pipe.revision_base + surface.revision;
			const attached_surface_ready ready{
				.generation = pipe.generation,
				.instance = instance,
				.revision = pipe.last_revision,
				.message = own_surface_message(std::move(surface)),
			};
			if (session_for(d.viewport, pipe.generation, instance)) {
				std::get<viewport_attached>(d.viewport).surfaces[instance] = ready;
			}
			events_out.push<attached_surface_ready>(ready);
			if (pipe.stage.state() == surface_pipe_stage::connected) {
				pipe.stage.enter(surface_pipe_stage::surface_received);
			}
			frame_demand::request_redraw();
		}
		else {
			attached_fatal_message fatal{};
			std::memcpy(&fatal, pipe.bytes.data(), sizeof(fatal));
			events_out.push<attached_fatal_reported>({
				.generation = pipe.generation,
				.instance = instance,
				.file = fatal.file,
				.line = fatal.line,
				.function = fatal.function,
				.comment = fatal.comment,
			});
		}

		pipe.received = 0;
		pipe.magic.reset();
	}
}

auto gse::ide::build_runner::flush_pipe_tail(data& d, const std::uint32_t instance) -> void {
	surface_pipe& pipe = d.pipes[instance];
	if (pipe.pending_tail.empty()) {
		return;
	}
	win32::DWORD written = 0;
	if (!win32::WriteFile(pipe.handle, pipe.pending_tail.data(), static_cast<win32::DWORD>(pipe.pending_tail.size()), &written, nullptr)) {
		log::println(log::level::warning, log::category::general, "attached pipe: write failed (error {}); closing pipe", win32::GetLastError());
		close_surface_pipe(d, instance);
		return;
	}
	pipe.pending_tail.erase(pipe.pending_tail.begin(), pipe.pending_tail.begin() + written);
}

auto gse::ide::build_runner::write_pipe_message(data& d, const std::uint32_t instance, const void* bytes, const std::size_t size) -> void {
	surface_pipe& pipe = d.pipes[instance];
	if (pipe.stage.state() != surface_pipe_stage::surface_received) {
		return;
	}
	flush_pipe_tail(d, instance);
	if (pipe.stage.state() == surface_pipe_stage::closed || !pipe.pending_tail.empty()) {
		return;
	}
	win32::DWORD written = 0;
	if (!win32::WriteFile(pipe.handle, bytes, static_cast<win32::DWORD>(size), &written, nullptr)) {
		log::println(log::level::warning, log::category::general, "attached pipe: write failed (error {}); closing pipe", win32::GetLastError());
		close_surface_pipe(d, instance);
		return;
	}
	if (written < size) {
		const auto* tail = static_cast<const char*>(bytes) + written;
		pipe.pending_tail.assign(tail, tail + (size - written));
	}
}

auto gse::ide::build_runner::send_attached_input(data& d, const std::uint32_t instance, const input::event& event) -> void {
	const attached_input_message message{
		.magic = attached_input_magic,
		.event = event,
	};
	write_pipe_message(d, instance, &message, sizeof(message));
}

auto gse::ide::build_runner::send_attached_resize(data& d, const std::uint32_t instance, const vec2u extent) -> void {
	const attached_resize_message message{
		.magic = attached_resize_magic,
		.extent = extent,
	};
	write_pipe_message(d, instance, &message, sizeof(message));
}

auto gse::ide::build_runner::init(data& d) -> async::task<> {
	load_profiles(d.profiles, d.active_profile);
	return {};
}

auto gse::ide::build_runner::request_for_profile(const build_profile& profile, job work) -> build_request {
	if (launch_spec* launch = launch_of(work)) {
		launch->session = profile.session;
	}
	return {
		.target = build_target::game,
		.work = std::move(work),
		.config = profile.config,
	};
}

auto gse::ide::build_runner::run(context& ctx, data& d, const channel_read<attached_surface_imported, attached_surface_rejected, build_request, stop_session_request, kill_games_request, attached_input, attached_resize, select_profile_request, edit_profiles_request> requests_in, const channel_write<attached_session_ended, stream_opened, build_finished, attached_surface_ready, attached_fatal_reported> events_out) -> async::task<> {
	for (const edit_profiles_request& edited : requests_in.of<edit_profiles_request>()) {
		if (edited.profiles.empty()) {
			continue;
		}
		d.profiles = edited.profiles;
		d.active_profile = profile_for(d.profiles, edited.active) != nullptr ? edited.active : d.profiles.front().name;
	}
	for (const select_profile_request& selected : requests_in.of<select_profile_request>()) {
		if (profile_for(d.profiles, selected.name) != nullptr) {
			d.active_profile = selected.name;
		}
	}
	for (const attached_surface_imported& imported : requests_in.of<attached_surface_imported>()) {
		if (session_for(d.viewport, imported.generation, imported.instance)) {
			viewport_attached& attached = std::get<viewport_attached>(d.viewport);
			attached.instances[imported.instance] = instance_stage::active;
			if (attached.surfaces[imported.instance] && attached.surfaces[imported.instance]->revision == imported.revision) {
				attached.surfaces[imported.instance].reset();
			}
		}
	}
	for (const attached_surface_rejected& rejected : requests_in.of<attached_surface_rejected>()) {
		if (session_for(d.viewport, rejected.generation, rejected.instance)) {
			(void)stop_attached_session(d, "the game's surface was rejected");
			d.viewport = viewport_failed{
				.generation = rejected.generation,
				.reason = rejected.reason,
			};
			events_out.push<attached_session_ended>({
				.generation = rejected.generation,
			});
		}
	}
	for (const auto& _ : requests_in.of<stop_session_request>()) {
		if (std::holds_alternative<viewport_failed>(d.viewport)) {
			d.viewport = std::monostate{};
		}
		if (const std::optional<std::uint32_t> ended = stop_attached_session(d, "a stop was requested")) {
			events_out.push<attached_session_ended>({
				.generation = *ended,
			});
		}
	}

	for (const kill_games_request& kill : requests_in.of<kill_games_request>()) {
		for (attached_game& game : d.games) {
			if (std::ranges::contains(kill.pids, game.pid)) {
				spawn::terminate_process(*game.stream);
			}
		}
	}

	for (const build_request& request : requests_in.of<build_request>()) {
		start_build(events_out, d, request);
	}
	drain_completion(events_out, d);
	d.building = d.job.active();
	poll_games(events_out, d);
	d.running_games = static_cast<std::uint32_t>(d.games.size());
	poll_stopping_games(d, false);
	d.server = {
		.running = d.session.dedicated_server && std::ranges::any_of(d.games, [](const attached_game& game) {
			return !game.owns_pipe;
		}),
		.port = d.session.base_port,
	};
	for (std::uint32_t instance = 0; instance < max_attached_instances; ++instance) {
		poll_surface_pipe(events_out, d, instance);
		flush_pipe_tail(d, instance);
	}
	for (const attached_input& forwarded : requests_in.of<attached_input>()) {
		send_attached_input(d, forwarded.instance, forwarded.event);
	}

	for (const attached_resize& resized : requests_in.of<attached_resize>()) {
		send_attached_resize(d, resized.instance, resized.extent);
	}
	if (const viewport_attached* attached = std::get_if<viewport_attached>(&d.viewport); attached && attached->instances[0] != instance_stage::ended && d.pipes[0].stage.state() == surface_pipe_stage::closed) {
		if (const std::optional<std::uint32_t> ended = stop_attached_session(d, "the surface pipe closed")) {
			events_out.push<attached_session_ended>({
				.generation = *ended,
			});
		}
	}
	watch_editor_image(d);
	return {};
}

auto gse::ide::build_runner::persist(const data& d) -> void {
	save_profiles(d.profiles, d.active_profile);
}

auto gse::ide::build_runner::shutdown(data& d) -> void {
	d.job.cancel();
	if (d.active_stream) {
		spawn::terminate_process(*d.active_stream);
	}
	(void)stop_games(d, "the editor is shutting down");
	poll_stopping_games(d, true);
}