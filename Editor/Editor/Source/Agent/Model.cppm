export module gse.ide.agent:model;

import gse;
import gse.ide.build;
import gse.ide.config;
import gse.ide.git;
import gse.ide.navigation;
import gse.ide.net;
import std;

import :canvas;

export namespace gse::ide::agent {
	constexpr std::string_view panel_name = "Agent";

	struct row_style {
		char prefix[8] = "  ";
		vec4f gui::style::* color = &gui::style::color_text_secondary;
	};

	enum class row_kind : std::uint8_t {
		note,
		user [[= row_style{ .prefix = "", .color = &gui::style::color_text }]],
		text [[= row_style{ .prefix = "", .color = &gui::style::color_accent }]],
		tool [[= row_style{ .prefix = "- ", .color = &gui::style::color_accent_dim }]],
		phase [[= row_style{ .prefix = "# ", .color = &gui::style::color_folder }]],
		denial [[= row_style{ .prefix = "x ", .color = &gui::style::color_warning }]],
		failure [[= row_style{ .prefix = "! ", .color = &gui::style::color_error }]],
		retry [[= row_style{ .prefix = "~ ", .color = &gui::style::color_warning }]],
		gap [[= row_style{ .prefix = "? ", .color = &gui::style::color_warning }]],
		question [[= row_style{ .prefix = "> ", .color = &gui::style::color_folder }]],
		canvas [[= row_style{ .prefix = "* ", .color = &gui::style::color_accent_dim }]],
		answer [[= row_style{ .prefix = "", .color = &gui::style::color_text }]],
	};

	struct phase_policy {
		char label[24] = "";
		char enter_label[24] = "";
		char opening[96] = "";
		vec4f gui::style::* color = &gui::style::color_text_secondary;
		bool read_only = false;
		bool fresh_context = false;
		bool side_thread = false;
		bool gated = false;
		bool gates_under_goal = false;
		bool goal_only = false;
	};

	enum class task_phase : std::uint8_t {
		scope [[= phase_policy{
			.label = "scoping",
			.color = &gui::style::color_folder,
			.read_only = true,
			.fresh_context = true,
			.gated = true,
		}]],
		apply [[
			= phase_policy{
				.label = "applying",
				.enter_label = "Start applying",
				.opening = "The scope is approved. Implement it now, following your phase instructions.",
				.color = &gui::style::color_added,
			},
			= entered_from({ scope })
		]],
		review [[
			= phase_policy{
				.label = "reviewing",
				.opening = "Review the change now, following your phase instructions.",
				.color = &gui::style::color_accent,
				.read_only = true,
				.fresh_context = true,
				.side_thread = true,
			},
			= entered_from({ apply })
		]],
		revise [[
			= phase_policy{
				.label = "revising",
				.opening = "Address the review findings now, following your phase instructions.",
				.color = &gui::style::color_warning,
			},
			= entered_from({ review }),
			= returns_to({ review })
		]],
		summarize [[
			= phase_policy{
				.label = "summarizing",
				.opening = "Write the owner's summary of this task now, following your phase instructions.",
				.color = &gui::style::color_file,
				.read_only = true,
				.fresh_context = true,
				.side_thread = true,
				.gates_under_goal = true,
			},
			= entered_from({ review }),
			= returns_to({ scope })
		]],
		settled [[
			= phase_policy{ .label = "settled", .color = &gui::style::color_text_disabled },
			= entered_from({ summarize }),
			= returns_to({ scope })
		]],
		steer [[
			= phase_policy{
				.label = "steering",
				.enter_label = "Continue goal",
				.opening = "Steer the goal now, following your phase instructions.",
				.color = &gui::style::color_accent_dim,
				.fresh_context = true,
				.gates_under_goal = true,
				.goal_only = true,
			},
			= entered_from({ summarize }),
			= returns_to({ scope, review, settled }),
			= reentered()
		]],
	};

	struct verdict_policy {
		task_phase next = task_phase::steer;
		bool gated = false;
		vec4f gui::style::* color = &gui::style::color_text_secondary;
	};

	enum class goal_verdict : std::uint8_t {
		task [[= verdict_policy{ .next = task_phase::scope, .color = &gui::style::color_accent }]],
		met [[= verdict_policy{ .next = task_phase::settled, .color = &gui::style::color_added }]],
		escalate [[= verdict_policy{
			.next = task_phase::steer,
			.gated = true,
			.color = &gui::style::color_warning,
		}]],
	};

	struct criterion_style {
		char label[8] = "open";
		char mark[4] = "[ ]";
		vec4f gui::style::* color = &gui::style::color_text_secondary;
	};

	enum class criterion_state : std::uint8_t {
		met [[= criterion_style{
			.label = "met",
			.mark = "[x]",
			.color = &gui::style::color_added,
		}]],
		owner [[= criterion_style{
			.label = "owner",
			.mark = "[?]",
			.color = &gui::style::color_warning,
		}]],
		open [[= criterion_style{
			.label = "open",
			.mark = "[ ]",
			.color = &gui::style::color_text_secondary,
		}]],
	};

	struct criterion_report {
		std::string id;
		criterion_state state = criterion_state::open;
		std::string note;
	};

	struct file_stamp {
		bool exists = false;
		std::uintmax_t size = 0;
		std::int64_t written = 0;

		auto operator==(
			const file_stamp&
		) const -> bool = default;
	};

	struct awaited_process {
		std::uint32_t pid = 0;
		std::uint64_t created = 0;
		[[= archive_skip{}]] os::unique_handle handle;
	};

	struct awaited_file {
		std::filesystem::path path;
		file_stamp baseline;
	};

	struct await_condition {
		std::string then;
		std::optional<awaited_process> process;
		std::optional<awaited_file> file;
		std::int64_t deadline = 0;
		bool capped = false;
	};

	struct inbox_scan {
		std::vector<build_inbox::request> requests;
		std::vector<build_inbox::hibernate_request> hibernations;
		std::vector<build_inbox::phase_report> phase_reports;
		std::vector<build_inbox::await_request> awaits;
		std::vector<build_inbox::ask_request> asks;
		std::vector<build_inbox::gap_report> gaps;
		std::vector<build_inbox::step_request> steps;
		std::vector<build_inbox::draw_request> draws;
		std::vector<build_inbox::presence> presence;
		std::optional<build_inbox::lease_record> foreign_lease;
		std::vector<std::pair<std::filesystem::path, file_stamp>> stamps;
		std::unordered_map<id, std::int64_t> built;
	};

	struct chat_look {
		char label[16] = "chat";
		std::span<const gui::symbol::stroke> (*symbol)() = &gui::symbol::chat;
		vec4f gui::style::* color = &gui::style::color_text_secondary;
	};

	enum class goal_stage : std::uint8_t {
		proposed,
		pursuing [[= chat_look{
			.label = "goal",
			.symbol = &gui::symbol::target,
			.color = &gui::style::color_accent,
		}]],
		met [[= chat_look{
			.label = "goal",
			.symbol = &gui::symbol::target,
			.color = &gui::style::color_accent,
		}]],
	};

	struct goal_state {
		std::filesystem::path record;
		goal_stage stage = goal_stage::pursuing;
		std::uint32_t steers_left = 0;
		std::optional<await_condition> waiting;
		std::vector<criterion_report> criteria;
		std::string aim;
	};

	struct question_option {
		std::string label;
		bool chosen = false;
	};

	struct transcript_row {
		row_kind kind = row_kind::note;
		std::string text;
		std::string detail;
		std::string uuid;
		std::string agent;
		task_phase phase = task_phase::settled;
		std::int64_t stamped = 0;
		std::filesystem::path file;
		std::vector<std::string> removed;
		std::vector<std::string> added;
		std::vector<question_option> options;
		[[= archive_skip{}]] std::optional<std::uint32_t> start_line;
	};

	struct [[= reveals<"Agent">{}]] start_request {
		std::string prompt;
		std::filesystem::path cwd;
	};

	struct sync_file {
		std::filesystem::path relative;
		char code = '\0';
		std::optional<git::line_delta> lines;
	};

	struct sync_request {
		std::filesystem::path root;
		std::string branch;
		std::string upstream;
		std::string message;
		int ahead = 0;
		int behind = 0;
		std::vector<sync_file> files;
	};

	struct sync_held {
		std::filesystem::path root;
		std::vector<std::string> waiting_on;
	};

	struct sync_release {
		std::filesystem::path root;
	};

	struct sync_finished {
		std::filesystem::path root;
		std::string summary;
		std::string failure;
	};

	struct blame_offer {
		std::uint32_t session = 0;
		std::string session_name;
		std::filesystem::path file;
		std::uint32_t line = 0;
		std::uint32_t extra = 0;
		std::uint32_t asking = 0;
		std::uint32_t run = 0;
		build_runner::stream_kind kind = build_runner::stream_kind::none;
	};

	struct dispatch_request {
		std::uint32_t session = 0;
	};

	struct session_info {
		std::string agent_id;
		std::string model;
		std::int64_t turns = 0;
		time api_time{};
		double cost = 0.0;
		std::int64_t context_used = 0;
		std::int64_t context_base = 0;
		std::optional<std::string> failure;
		[[= archive_skip{}]] byte_count tool_bytes;
		[[= archive_skip{}]] byte_count tool_peak;
		[[= archive_skip{}]] std::string tool_peak_name;
		[[= archive_skip{}]] std::unordered_map<std::string, std::string> tool_names;
	};

	constexpr std::uint32_t unplaced_line = ~0u;

	struct group_marker {
		std::uint32_t row = 0;
		std::uint32_t line = 0;
		std::uint32_t rows = 0;
		std::uint32_t toggle_line = unplaced_line;
	};

	struct link_marker {
		std::uint32_t first_line = 0;
		std::uint32_t last_line = 0;
		std::uint32_t row = 0;
	};

	struct target_marker {
		std::uint32_t line = 0;
		std::uint32_t start_col = 0;
		std::uint32_t end_col = 0;
		std::string target;
	};

	struct diff_view {
		std::uint32_t row = 0;
		std::uint32_t line = unplaced_line;
		std::uint32_t first_line = unplaced_line;
		std::uint32_t width = 0;
		std::size_t columns = 0;
		std::size_t overflow = 0;
		gui::scroll_state scroll;
	};

	struct canvas_view {
		std::uint32_t row = 0;
		std::uint32_t first_line = unplaced_line;
		canvas_tally tally;
	};

	enum class row_filter : std::uint8_t {
		all,
		conversation,
		changes,
	};

	struct hover_link_memo {
		std::string token;
		std::filesystem::path base;
		std::optional<link_hit> hit;
	};

	struct transcript_view {
		row_filter filter = row_filter::all;
		gui::text_buffer buffer;
		gui::text_area_state state;
		std::vector<gui::text_span> spans;
		std::vector<gui::text_stop> stops;
		std::vector<gui::text_rule> rules;
		std::vector<gui::text_block> blocks;
		std::vector<link_marker> links;
		std::vector<target_marker> targets;
		std::vector<std::uint32_t> line_rows;
		std::vector<group_marker> groups;
		std::vector<group_marker> previews;
		std::vector<diff_view> diffs;
		std::vector<canvas_view> canvases;
		std::optional<std::uint32_t> viewing_canvas;
		std::optional<hover_link_memo> hover_link;
		std::size_t flushed_rows = 0;
		std::size_t first_row = 0;
		float wrap_width = 0.f;
		std::uint64_t style_key = 0;
		gse::id log_id;
	};

	struct mode_style {
		char label[16] = "";
	};

	enum class transcript_mode : std::uint8_t {
		summary [[= mode_style{ .label = "Summary" }]],
		transcript [[= mode_style{ .label = "Transcript" }]],
		everything [[= mode_style{ .label = "Everything" }]],
	};

	struct touched_source {
		id build_key;
		std::int64_t mtime = 0;
		bool wrote = false;
		std::vector<std::vector<std::string>> hunks;
		[[= archive_skip{}]] std::filesystem::path file;
	};

	struct blamed_error {
		std::filesystem::path file;
		std::uint32_t line = 0;
		std::string message;
		std::vector<std::string> notes;
		std::vector<std::string> output;
		[[= archive_skip{}]] std::filesystem::path via;
	};

	enum class inquiry_verdict : std::uint8_t {
		pending,
		claimed,
		denied,
		silent,
	};

	struct inquiry_fork {
		std::uint32_t session = 0;
		void* process = nullptr;
		void* job = nullptr;
		void* output = nullptr;
		std::string pending;
		std::string answer;
		inquiry_verdict verdict = inquiry_verdict::pending;
	};

	struct unclaimed_inquiry {
		id build;
		std::uint32_t run = 0;
		build_runner::stream_kind kind = build_runner::stream_kind::none;
		std::vector<inquiry_fork> forks;
		clock asked;
	};

	enum class build_wait : std::uint8_t {
		none,
		queued,
		building,
	};

	struct hold_style {
		char label[64] = "";
		char brief[32] = "";
		bool names_blocker = false;
	};

	enum class build_hold : std::uint8_t {
		none,
		building [[= hold_style{
			.label = "the editor is already running a build",
			.brief = "behind a running build",
		}]],
		editor_restart [[= hold_style{
			.label = "the editor is rebuilding itself and will restart",
			.brief = "until the editor restarts",
		}]],
		game_running [[= hold_style{
			.label = "another chat's game is still running in the viewport",
			.brief = "behind a running game",
		}]],
		tree_busy [[= hold_style{
			.label = "another chat is still working in this tree",
			.brief = "behind",
			.names_blocker = true,
		}]],
		draining [[= hold_style{
			.label = "waiting for the machine to go quiet",
			.brief = "until the machine is quiet",
		}]],
		quiet_lease [[= hold_style{
			.label = "a benchmark holds the quiet-machine lease",
			.brief = "behind a benchmark",
			.names_blocker = true,
		}]],
	};

	constexpr std::ptrdiff_t max_exclusive_per_chat = 3;

	struct quiet_lease {
		std::string id;
		std::string agent;
		std::vector<std::uint32_t> pids;
		time expires{};
		time settled{};
		bool launched = false;
	};

	struct build_hold_state {
		build_hold reason = build_hold::none;
		std::string blocker;
	};

	struct formatted_source {
		std::filesystem::path path;
		std::string agent;
		build_inbox::format_outcome outcome = build_inbox::format_outcome::unchanged;
	};

	enum class build_dispatch_stage : std::uint8_t {
		idle,
		formatting [[
			= entered_from({ idle }),
			= returns_to({ idle })
		]],
		dispatched [[
			= entered_from({ idle, formatting }),
			= returns_to({ idle })
		]],
		building [[
			= entered_from({ dispatched }),
			= returns_to({ idle })
		]],
	};

	struct model_option {
		std::string value;
		std::string label;
	};

	enum class agent_effort : std::uint8_t {
		inherit [[= settings::option_label{ .text = "Default" }]],
		low,
		medium,
		high,
		xhigh [[= settings::option_label{ .text = "X-High" }]],
		max,
	};

	struct state_style {
		char label[24] = "ready";
		vec4f gui::style::* color = &gui::style::color_text_secondary;
		vec4f gui::style::* activity = &gui::style::color_accent;
		bool waits = false;
		bool holds_turn = false;
	};

	enum class agent_state : std::uint8_t {
		ready [[= state_style{ .label = "ready", .color = &gui::style::color_text_secondary }]],
		failed [[= state_style{ .label = "stopped", .color = &gui::style::color_error }]],
		advancing [[= state_style{
			.label = "moving on to",
			.color = &gui::style::color_folder,
			.waits = true,
		}]],
		working [[= state_style{ .label = "working", .color = &gui::style::color_accent }]],
		editing [[= state_style{
			.label = "editing files",
			.color = &gui::style::color_added,
			.activity = &gui::style::color_added,
		}]],
		build_queued [[= state_style{
			.label = "build queued",
			.color = &gui::style::color_warning,
			.waits = true,
		}]],
		compiling [[= state_style{
			.label = "compiling",
			.color = &gui::style::color_folder,
			.waits = true,
		}]],
		hibernating [[= state_style{
			.label = "hibernating",
			.color = &gui::style::color_file,
			.waits = true,
		}]],
		awaiting_approval [[= state_style{
			.label = "waiting for approval",
			.color = &gui::style::color_folder,
			.waits = true,
		}]],
		awaiting_goal [[= state_style{
			.label = "waiting on the goal",
			.color = &gui::style::color_file,
			.waits = true,
		}]],
		awaiting_answer [[= state_style{
			.label = "waiting on your answer",
			.color = &gui::style::color_folder,
			.waits = true,
		}]],
		rate_limited [[= state_style{
			.label = "usage limit reached",
			.color = &gui::style::color_warning,
			.waits = true,
			.holds_turn = true,
		}]],
		offline [[= state_style{
			.label = "offline",
			.color = &gui::style::color_warning,
			.waits = true,
			.holds_turn = true,
		}]],
	};

	struct kind_style {
		chat_look look;
		task_phase starts = task_phase::scope;
		bool phased = true;
		bool unattended = false;
	};

	enum class chat_kind : std::uint8_t {
		chat [[= kind_style{
			.look = {
				.label = "chat",
				.symbol = &gui::symbol::chat,
				.color = &gui::style::color_text_secondary,
			},
		}]],
		sync [[= kind_style{
			.look = {
				.label = "sync",
				.symbol = &gui::symbol::restart,
				.color = &gui::style::color_folder,
			},
			.starts = task_phase::settled,
			.phased = false,
		}]],
		crash [[= kind_style{
			.look = {
				.label = "crash",
				.symbol = &gui::symbol::burst,
				.color = &gui::style::color_error,
			},
			.unattended = true,
		}]],
		build_error [[= kind_style{
			.look = {
				.label = "build error",
				.symbol = &gui::symbol::hammer,
				.color = &gui::style::color_error,
			},
			.starts = task_phase::apply,
		}]],
	};

	enum class transition_stage : std::uint8_t {
		held,
		approved,
	};

	struct tool_flavor {
		char match[40] = "";
		char verb[32] = "";
	};

	enum class tool_kind : std::uint8_t {
		other,
		read [[= tool_flavor{ .match = "Read", .verb = "reading" }]],
		glob [[= tool_flavor{ .match = "Glob", .verb = "sifting for" }]],
		grep [[= tool_flavor{ .match = "Grep", .verb = "rummaging for" }]],
		edit [[= tool_flavor{ .match = "Edit", .verb = "rewriting" }]],
		write [[= tool_flavor{ .match = "Write", .verb = "drafting" }]],
		notebook [[= tool_flavor{ .match = "NotebookEdit", .verb = "rewriting" }]],
		shell [[= tool_flavor{ .match = "Bash", .verb = "at the shell:" }]],
		shell_ps [[= tool_flavor{ .match = "PowerShell", .verb = "at the shell:" }]],
		build [[= tool_flavor{ .match = "mcp__gse__gse_build", .verb = "feeding the compiler" }]],
		build_status [[= tool_flavor{
			.match = "mcp__gse__gse_build_status",
			.verb = "checking on the build",
		}]],
		run [[= tool_flavor{ .match = "mcp__gse__gse_run", .verb = "taking it for a spin" }]],
		log [[= tool_flavor{ .match = "mcp__gse__gse_log_query", .verb = "reading the logs" }]],
		symbol [[= tool_flavor{ .match = "mcp__gse__gse_symbol_query", .verb = "chasing down" }]],
		trace [[= tool_flavor{
			.match = "mcp__gse__gse_trace_query",
			.verb = "squinting at a trace",
		}]],
		hibernate [[= tool_flavor{ .match = "mcp__gse__gse_hibernate", .verb = "dozing off" }]],
		phase_done [[= tool_flavor{
			.match = "mcp__gse__gse_phase_done",
			.verb = "handing in the work",
		}]],
		report_gap [[= tool_flavor{
			.match = "mcp__gse__gse_report_gap",
			.verb = "filing a complaint",
		}]],
		remove [[= tool_flavor{
			.match = "mcp__gse__gse_delete_file",
			.verb = "taking out the trash",
		}]],
		format [[= tool_flavor{ .match = "mcp__gse__gse_format", .verb = "tidying up" }]],
		task [[= tool_flavor{ .match = "Task", .verb = "delegating" }]],
		agent [[= tool_flavor{ .match = "Agent", .verb = "delegating" }]],
		web_search [[= tool_flavor{ .match = "WebSearch", .verb = "consulting the internet" }]],
		web_fetch [[= tool_flavor{ .match = "WebFetch", .verb = "consulting the internet" }]],
		todo [[= tool_flavor{ .match = "TodoWrite", .verb = "making a list" }]],
		skill [[= tool_flavor{ .match = "Skill", .verb = "reading the manual" }]],
		await [[= tool_flavor{ .match = "mcp__gse__gse_await", .verb = "settling in to wait" }]],
		draw [[= tool_flavor{ .match = "mcp__gse__gse_draw", .verb = "sketching" }]],
		step [[= tool_flavor{ .match = "mcp__gse__gse_step", .verb = "ticking off a step" }]],
		symbolize [[= tool_flavor{
			.match = "mcp__gse__gse_symbolize",
			.verb = "decoding the wreckage",
		}]],
		git [[= tool_flavor{ .match = "mcp__gse__gse_git", .verb = "digging through history" }]],
		snapshot [[= tool_flavor{ .match = "mcp__gse__gse_snapshot", .verb = "pinning a build" }]],
	};

	struct step_style {
		char label[12] = "";
		char glyph[4] = "";
		vec4f gui::style::* color = &gui::style::color_text_secondary;
	};

	enum class step_state : std::uint8_t {
		remaining [[= step_style{ .label = "remaining", .glyph = "[ ]" }]],
		current [[= step_style{
			.label = "current",
			.glyph = "[>]",
			.color = &gui::style::color_accent,
		}]],
		done [[= step_style{ .label = "done", .glyph = "[x]", .color = &gui::style::color_added }]],
		unreported [[= step_style{
			.label = "unreported",
			.glyph = "[-]",
			.color = &gui::style::color_text_disabled,
		}]],
	};

	struct split_style {
		char label[16] = "";
		float ratio = 0.5f;
		float minimum = 8.f;
	};

	enum class split_kind : std::uint8_t {
		plan_followup [[= split_style{
			.label = "plan_followup",
			.ratio = 0.62f,
			.minimum = 14.f,
		}]],
		plan_files [[= split_style{ .label = "plan_files", .ratio = 0.58f }]],
		apply_diffs [[= split_style{ .label = "apply_diffs", .ratio = 0.36f }]],
		goal_ledger [[= split_style{ .label = "goal_ledger", .ratio = 0.48f }]],
	};

	struct split_memory {
		float ratio = 0.f;
		[[= archive_skip{}]] gui::layout::split_drag_state drag;
	};

	auto split_ratio(
		std::span<const split_memory> splits,
		split_kind kind
	) -> float;

	struct step_edit {
		std::filesystem::path file;
		std::vector<std::string> removed;
		std::vector<std::string> added;
		std::optional<std::uint32_t> step;
		std::int64_t stamped = 0;
	};

	struct phase_run {
		task_phase phase = task_phase::scope;
		std::string agent_id;
		std::uint32_t first_row = 0;
		std::int64_t started = 0;
		std::string summary;
		std::uint32_t findings = 0;
		std::vector<build_inbox::plan_step> steps;
		std::vector<step_state> progress;
		std::vector<step_edit> edits;
		std::optional<goal_verdict> verdict;
	};

	struct phase_gate {
		task_phase from = task_phase::scope;
		transition_stage stage = transition_stage::held;
		std::string summary;
		std::string note;
		std::uint32_t findings = 0;
		std::optional<goal_verdict> verdict;
		std::vector<build_inbox::plan_step> steps;
		std::uint32_t first_row = std::numeric_limits<std::uint32_t>::max();
	};

	struct build_fix {
		std::vector<blamed_error> errors;
		std::vector<std::string> denied;
		std::string diagnosis;
	};

	struct pending_question {
		std::string question;
		std::string context;
		std::vector<question_option> options;
		bool multi = false;
		std::optional<std::string> answer;
	};

	struct handoff_capture {
		std::filesystem::path scratch;
		std::filesystem::path record;
		std::filesystem::path touched;
		std::filesystem::path diff;
		std::filesystem::path log;
		std::filesystem::path gaps;
		std::string heading;
		std::string summary;
		std::vector<std::filesystem::path> written;
		std::vector<std::filesystem::path> bases;
		std::vector<transcript_row> edits;
		std::vector<transcript_row> shortfalls;
		bool replace_record = false;
	};

	struct queued_build {
		std::string id;
		std::string agent;
		std::string profile;
		std::string config;
		std::filesystem::path cwd;
		std::filesystem::path project;
		build_runner::build_target target = build_runner::build_target::game;
		build_runner::job work;
		bool forced = false;
		const config::worktree* tree = nullptr;
		time requested;
		build_hold reported = build_hold::none;
		std::string blocker;
	};

	struct agent_link {
		os::unique_handle process;
		os::unique_handle job;
		os::unique_handle output;
		os::unique_handle input;
		std::string pending;
	};

	struct hibernation {
		std::string wake_prompt;
		[[= archive_skip{}]] std::string blocker;
	};

	struct live_turn {
		bool editor_driven = false;
		bool stopping = false;
		std::uint32_t retries = 0;
		std::int64_t limited_until = 0;
		std::optional<hibernation> sleep_after;
		[[= archive_skip{}]] clock started;
		[[= archive_skip{}]] bool wrote = false;
		[[= archive_skip{}]] tool_kind active_tool = tool_kind::other;
		[[= archive_skip{}]] std::string action;
		[[= archive_skip{}]] std::string woke_by;
	};

	struct ended_turn {
		bool editor_driven = false;
	};

	struct held_turn {
		bool editor_driven = false;
		std::uint32_t attempts = 0;
		std::int64_t until = 0;
	};

	using turn_state = std::variant<std::monostate, live_turn, ended_turn, held_turn, hibernation>;

	struct usage_window {
		std::string label;
		double utilization = 0.0;
		std::int64_t resets_at = 0;
	};

	struct account_usage {
		std::vector<usage_window> windows;
		std::string error;
		std::int64_t fetched = 0;
	};

	struct past_chat {
		std::string agent_id;
		std::filesystem::path path;
		std::string summary;
		std::int64_t modified = 0;
	};

	struct fork_composing {
		std::string question;
		gui::text_input_state input;
	};

	struct fork_asked {
		std::string about;
		inquiry_fork process;
		transcript_view answer;
	};

	using phase_fork = std::variant<std::monostate, fork_composing, fork_asked>;

	struct restored_history {
		std::vector<transcript_row> rows;
		session_info info;
		bool found = false;
	};

	struct cold_history {};

	struct loading_history {
		task::pending<restored_history> pending;
		std::uint32_t rows = 0;
		std::uint32_t runs = 0;
		std::optional<phase_gate> gate;
	};

	struct loaded_history {};

	using history_stage = std::variant<cold_history, loading_history, loaded_history>;

	struct chat_visit {
		std::int64_t entered = 0;
		std::optional<std::int64_t> unseen_since;
		bool placing = true;
		bool send_switched = false;
	};

	struct session {
		std::uint32_t id = 0;
		std::string name;
		std::filesystem::path cwd;
		chat_kind kind = chat_kind::chat;
		session_info info;
		[[= archive_skip{}]] std::optional<agent_link> link;
		turn_state turn;
		[[= archive_skip{}]] std::vector<transcript_row> rows;
		[[= archive_skip{}]] std::int64_t message_chars = 0;
		[[= archive_skip{}]] std::size_t counted_rows = 0;
		[[= archive_skip{}]] history_stage history;
		[[= archive_skip{}]] transcript_view full;
		[[= archive_skip{}]] transcript_view changes;
		[[= archive_skip{}]] transcript_view everything;
		[[= archive_skip{}]] transcript_view followup;
		[[= archive_skip{}]] transcript_view live_run;
		[[= archive_skip{}]] transcript_mode chosen_view = transcript_mode::summary;
		bool changes_open = false;
		float changes_ratio = 0.55f;
		[[= archive_skip{}]] gui::layout::split_drag_state changes_drag;
		[[= archive_skip{}]] std::optional<std::uint32_t> changes_focus;
		gui::text_buffer draft;
		[[= archive_skip{}]] gui::text_area_state draft_state;
		[[= archive_skip{}]] gui::image_attachments attachments;
		[[= archive_skip{}]] gui::text_input_state name_state;
		[[= archive_skip{}]] std::vector<std::uint32_t> expanded_groups;
		std::optional<sync_request> sync;
		std::optional<std::string> sync_announcement;
		std::vector<phase_run> runs;
		std::optional<phase_gate> gate;
		std::optional<goal_state> goal;
		std::optional<pending_question> question;
		[[= archive_skip{}]] std::optional<std::uint32_t> plan_selected;
		[[= archive_skip{}]] std::uint32_t lifecycle_page = 0;
		[[= archive_skip{}]] std::optional<std::uint32_t> lifecycle_cycle;
		[[= archive_skip{}]] std::string wait_shown;
		std::int64_t seen = 0;
		[[= archive_skip{}]] std::optional<chat_visit> visit;
		[[= archive_skip{}]] phase_fork fork;
		[[= archive_skip{}]] transcript_view plan_summary;
		[[= archive_skip{}]] transcript_view step_diffs;
		[[= archive_skip{}]] std::vector<transcript_row> step_rows;
		std::vector<canvas_record> canvases;
		[[= archive_skip{}]]
		task::pending<bool> handoff;
		std::string model_id;
		agent_effort requested_effort = agent_effort::inherit;
		[[= archive_skip{}]] std::string launched_model_id;
		[[= archive_skip{}]] agent_effort launched_effort = agent_effort::inherit;
		[[= archive_skip{}]] gui::dropdown_state model_dropdown;
		std::unordered_map<gse::id, std::int64_t> unbuilt;
		std::unordered_map<gse::id, std::int64_t> attempted;
		std::unordered_map<gse::id, touched_source> touched;
		std::vector<blamed_error> blame;
		gse::id blame_build;
		std::optional<build_fix> fix;
		[[= archive_skip{}]] std::uint32_t nudges = 0;
		std::uint32_t resume_attempts = 0;
		[[= archive_skip{}]] bool stale = false;
		[[= archive_skip{}]] std::optional<clock> recent_turn;
		[[= archive_skip{}]] std::optional<clock> last_write;
		[[= archive_skip{}]] bool published_presence = false;
		[[= archive_skip{}]] std::uint32_t next_control = 0;
	};

	auto awaiting_answer(
		const session& s
	) -> bool;

	struct token_entry {
		std::string draft;
		std::string error;
		gui::text_input_state input;
	};

	struct token_cancelled {};

	using token_prompt_stage = std::variant<std::monostate, token_entry, token_cancelled>;

	struct [[= system_state<"Agent">{}, = settings::category<"Agent">{}]] data {
		[[= shared]] std::vector<session> sessions;
		[[= archive_skip{}]] std::vector<start_request> token_pending_starts;
		[[= archive_skip{}]] std::vector<sync_request> token_pending_syncs;
		[[= archive_skip{}]] std::optional<sync_request> held_sync;
		[[= archive_skip{}]] std::vector<std::string> held_on;
		[[= archive_skip{}]] token_prompt_stage token_prompt;
		[[= archive_skip{}]] bool authenticated = false;
		std::uint32_t next_id = 0;
		[[= shared]] std::uint32_t active = 0;
		[[= shared, = archive_skip{}]] gui::motion_stats motion;
		std::uint32_t renaming = 0;
		std::uint32_t pending_close = 0;
		[[= archive_skip{}]] bool naming_new_chat = false;
		[[= archive_skip{}]] std::string new_chat_name;
		[[= archive_skip{}]] gui::text_input_state new_chat_name_state;
		gui::interaction::click_state tab_click;
		gui::tab_strip_state tab_strip;
		rectf info_anchor;
		bool info_open = false;
		bool overview_active = true;
		[[= shared]] std::vector<split_memory> splits;
		[[
			= settings::describe<"Model new chats start on. Options come from the model list claude itself caches, so new releases appear without an editor update. Leave it empty to pass no --model flag.">{}
		]]
		settings::choice default_model;

		[[
			= settings::describe<"Reasoning effort new chats start on. 'Default' passes no --effort flag, so your global effortLevel setting applies.">{}
		]]
		agent_effort default_effort = agent_effort::inherit;

		[[
			= settings::describe<"Steering runs a goal may start before it stops and asks you to continue. A run starts after every finished task and every wake; approving the stop grants this many again.">{},
			= settings::range<1, 200>{}
		]]
		int goal_steer_budget = 20;

		[[
			= settings::describe<"When a build error lands in files no chat edited and every chat that was asked denies causing it, start a new chat to fix it. Off leaves a link in the build terminal to start one by hand.">{}
		]]
		bool auto_fix_unclaimed = true;
		[[= archive_skip{}]] rectf history_anchor;
		[[= archive_skip{}]] bool history_open = false;
		[[= archive_skip{}]] std::vector<past_chat> history;
		[[= archive_skip{}]] task::pending<std::vector<std::string>> history_summaries;
		[[= shared]] std::uint32_t sync_open = 0;
		[[= archive_skip{}]] rectf sync_history_anchor;
		[[= archive_skip{}]] bool sync_history_open = false;
		std::unordered_map<std::string, std::string> chat_names;
		std::vector<session> closed;
		bool initialized = false;
		std::vector<blamed_error> unclaimed;
		id unclaimed_build;
		std::string unclaimed_tree;
		[[= archive_skip{}]] std::optional<unclaimed_inquiry> inquiry;
		[[= archive_skip{}]] std::unordered_map<id, std::int64_t> built;
		[[= archive_skip{}]] std::unique_ptr<http::client> usage_client;
		[[= archive_skip{}]] id usage_ticket;
		[[= archive_skip{}]] account_usage usage;
		[[= archive_skip{}]] net::probe link;
		[[= archive_skip{}]] std::optional<clock> link_clock;
		[[= archive_skip{}]] std::uint32_t link_misses = 0;
		[[= archive_skip{}]] time next_inbox_poll;
		[[= archive_skip{}]] task::pending<inbox_scan> inbox_job;
		[[= archive_skip{}]] id project_identity;
		[[= archive_skip{}]] std::vector<build_inbox::presence> presence;
		[[= archive_skip{}]] time next_presence_write;
		[[= archive_skip{}]] std::vector<queued_build> inbox_queue;
		[[= archive_skip{}]] std::vector<queued_build> inbox_active;
		[[= archive_skip{}]] time inbox_dispatch_deadline;
		[[= archive_skip{}]] std::uint32_t format_batch = 0;
		[[= archive_skip{}]] std::vector<formatted_source> formatted;
		[[= archive_skip{}]] std::optional<quiet_lease> lease;
		[[= archive_skip{}]] std::optional<build_inbox::lease_record> foreign_lease;
		[[= archive_skip{}]] time next_lease_write;
		[[= archive_skip{}]] std::shared_ptr<build_inbox::lease_answer> lease_claim;
		[[= archive_skip{}]] std::optional<quiet_lease> claimed_lease;
		[[= archive_skip{}]] std::shared_ptr<build_inbox::lease_answer> lease_heartbeat;
		[[= archive_skip{}]]
		gse::lifecycle<build_dispatch_stage> build_dispatch{ "build_dispatch", log::category::task };
	};
}
