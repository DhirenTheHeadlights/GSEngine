export module gse.ide.agent:blame;

import gse;
import gse.ide.build;
import std;

import :model;

namespace gse::ide::agent {
	struct pending_crash {
		std::filesystem::path path;
		std::string record;
	};

	auto note_source_change(
		session& s,
		const std::filesystem::path& file,
		id file_key,
		std::int64_t mtime
	) -> id;

	auto note_written_file(
		session& s,
		const std::filesystem::path& file,
		std::span<const std::string> added
	) -> void;

	auto working_on_files(
		const session& s
	) -> bool;

	auto is_busy(
		const session& s
	) -> bool;

	auto parked(
		const session& s
	) -> bool;

	auto edit_settle() -> time;

	auto editing_tree(
		const session& s
	) -> bool;

	auto blocks_builds(
		const data& d,
		const queued_build& queued,
		const session& s
	) -> bool;

	auto build_wait_for(
		const data& d,
		const session& s
	) -> build_wait;

	auto queued_for(
		const data& d,
		const session& s
	) -> const queued_build*;

	auto state_of(
		const data& d,
		const session& s
	) -> agent_state;

	auto style_of(
		agent_state state
	) -> state_style;

	auto style_of(
		chat_kind kind
	) -> kind_style;

	auto look_of(
		const session& s
	) -> chat_look;

	auto status_label(
		const data& d,
		const session& s
	) -> std::string;

	auto exe_label(
		const session& s
	) -> std::string;

	auto attribute_change(
		data& d,
		const build_runner::source_changed& change
	) -> void;

	auto merge_build_times(
		data& d,
		const std::unordered_map<id, std::int64_t>& scanned
	) -> void;

	auto built_through(
		const data& d,
		id key
	) -> std::int64_t;

	auto edits_built(
		const data& d,
		const session& s
	) -> bool;

	auto edits_settled(
		const data& d,
		const session& s
	) -> bool;

	auto note_build_attempts(
		data& d,
		const build_runner::build_finished& finished
	) -> void;

	auto refresh_stale(
		data& d
	) -> void;

	auto unbuilt_label(
		const session& s
	) -> std::string;

	struct blame_pass {
		std::unordered_map<std::filesystem::path, id> ids;
		std::unordered_map<std::filesystem::path, std::vector<std::string>> lines;
		std::unordered_map<std::filesystem::path, std::string> declared;
	};

	auto id_of(
		blame_pass& pass,
		const std::filesystem::path& file
	) -> id;

	auto lines_of(
		blame_pass& pass,
		const std::filesystem::path& file
	) -> const std::vector<std::string>&;

	auto declared_of(
		blame_pass& pass,
		const std::filesystem::path& file
	) -> const std::string&;

	auto touch_owner(
		data& d,
		blame_pass& pass,
		std::span<const std::filesystem::path> files
	) -> session*;

	auto hunk_owner(
		data& d,
		blame_pass& pass,
		const std::filesystem::path& file,
		std::uint32_t line
	) -> session*;

	struct blame_match {
		session* owner = nullptr;
		bool at_line = false;
		std::filesystem::path via;
	};

	auto trim_blank(
		std::string_view text
	) -> std::string_view;

	auto declared_module(
		std::span<const std::string> lines
	) -> std::string;

	auto imported_modules(
		std::span<const std::string> lines
	) -> std::vector<std::string>;

	auto dependency_owner(
		data& d,
		blame_pass& pass,
		const std::filesystem::path& file
	) -> blame_match;

	auto blame_owner(
		data& d,
		blame_pass& pass,
		const build_runner::build_error& error
	) -> blame_match;

	auto blame_owners(
		data& d,
		blame_pass& pass,
		const build_runner::build_finished& finished
	) -> std::vector<blame_match>;

	auto attribute_build_errors(
		data& d,
		const build_runner::build_finished& finished,
		std::span<const blame_match> owners,
		channel_write<blame_offer> offers
	) -> void;

	auto inquiry_patience() -> time;

	auto inquiry_candidates(
		data& d
	) -> std::vector<session*>;

	auto inquiry_prompt(
		std::span<const blamed_error> errors
	) -> std::string;

	auto start_inquiry(
		data& d,
		build_runner::stream_kind kind,
		std::uint32_t run
	) -> std::uint32_t;

	auto cancel_inquiry(
		data& d
	) -> void;

	auto service_inquiry(
		data& d,
		channel_write<blame_offer> offers
	) -> void;

	auto build_patience() -> time;

	auto blocker_for(
		const data& d,
		const queued_build& queued
	) -> std::string;

	auto sync_blockers(
		const data& d,
		const sync_request& request
	) -> std::vector<std::string>;

	auto active_elsewhere(
		const data& d,
		const queued_build& queued
	) -> std::string;

	auto refresh_presence(
		data& d
	) -> void;

	auto retire_presence(
		data& d
	) -> void;

	auto quiet_lease_cap() -> time;

	auto hold_for(
		const data& d,
		const queued_build& queued,
		bool building,
		bool game_attached,
		std::uint32_t running_games
	) -> build_hold_state;

	auto blocker_name(
		const data& d,
		std::string_view blocker
	) -> std::string;

	auto holding_builds(
		const data& d,
		const session& s
	) -> std::size_t;

	auto hold_message(
		const build_hold_state& hold,
		std::string_view blocker
	) -> std::string;

	auto hold_label(
		const data& d,
		const queued_build& queued
	) -> std::string;

	auto queue_label(
		const queued_build& queued
	) -> std::string;

	auto scan_inbox(
		const std::vector<std::filesystem::path>& watched,
		id project
	) -> inbox_scan;

	auto accept_requests(
		data& d,
		std::vector<build_inbox::request>& requests
	) -> void;

	auto report_hold(
		queued_build& queued,
		const build_hold_state& hold,
		std::string_view blocker
	) -> void;

	auto request_of(
		const queued_build& queued
	) -> build_inbox::request;

	auto cancel_queued(
		data& d,
		std::string_view id
	) -> void;

	auto force_queued(
		data& d,
		std::string_view id
	) -> void;

	auto retire_dispatch(
		data& d
	) -> void;

	auto hand_off_builds(
		data& d,
		bool relaunching
	) -> void;

	auto accept_hibernations(
		data& d,
		std::vector<build_inbox::hibernate_request>& hibernations
	) -> bool;

	auto claimed_session(
		data& d,
		std::string_view agent,
		const std::filesystem::path& cwd
	) -> session*;

	auto resume_with(
		session& s,
		std::string message,
		std::optional<transcript_row> shown = std::nullopt
	) -> void;

	auto wake_session(
		session& s,
		std::string_view lead
	) -> void;

	auto wake_observers(
		data& d,
		const build_runner::build_finished& finished
	) -> void;

	auto build_queued_for(
		const data& d,
		const session& s
	) -> bool;

	auto prune_built_lead(
		const data& d,
		session& s
	) -> std::string;

	auto wake_covered(
		data& d
	) -> void;

	auto resume_interrupted(
		data& d
	) -> void;

	auto hibernating_count(
		const data& d
	) -> std::size_t;

	auto nudge_unclosed_phases(
		data& d
	) -> void;

	auto release_lease(
		data& d,
		std::string_view why
	) -> void;

	auto service_lease(
		data& d,
		channel_write<build_runner::kill_games_request> kills,
		std::uint32_t running_games
	) -> void;

	auto poll_build_inbox(
		data& d,
		channel_write<build_runner::build_request, build_runner::kill_games_request, build_inbox::format_batch_request> builds,
		bool building,
		bool game_attached,
		std::uint32_t running_games
	) -> bool;

	auto format_targets(
		data& d
	) -> std::vector<std::filesystem::path>;

	auto send_active_build(
		data& d,
		channel_write<build_runner::build_request> builds
	) -> void;

	auto finish_formatting(
		data& d,
		const build_inbox::format_batch_done& done,
		channel_write<build_runner::build_request> builds
	) -> void;

	auto formatted_note(
		const data& d,
		const queued_build& waiter
	) -> std::vector<std::string>;

	auto publish_inbox_result(
		data& d,
		blame_pass& pass,
		const build_runner::build_finished& finished,
		std::span<const blame_match> owners
	) -> void;

	auto dispatch_blame(
		data& d,
		std::uint32_t session_id
	) -> void;

	auto fix_unclaimed(
		data& d,
		std::span<const std::string> denied = {}
	) -> void;

	auto triage_crashes(
		data& d
	) -> void;

	auto record_field(
		std::string_view record,
		std::string_view key
	) -> std::string_view;

	auto crash_prompt(
		std::span<const pending_crash> reports
	) -> std::string;

	auto set_aside(
		const std::filesystem::path& report,
		std::string_view suffix
	) -> std::filesystem::path;

	auto blame_label(
		const session& s
	) -> std::string;

	auto blame_prompt(
		std::string_view lead,
		std::span<const blamed_error> errors
	) -> std::string;

	auto describe_errors(
		std::span<const blamed_error> errors
	) -> std::string;

	auto link_delay(
		const data& d
	) -> time;

	auto resume_waiting(
		data& d
	) -> void;

	auto service_link(
		data& d
	) -> void;

	auto link_label(
		const data& d,
		const session& s
	) -> std::string;
}
