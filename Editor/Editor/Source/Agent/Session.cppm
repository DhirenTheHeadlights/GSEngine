export module gse.ide.agent:session;

import std;
import gse;

import gse.ide.analysis;

import :model;

namespace gse::ide::agent {
	constexpr std::string_view agent_command = "claude -p --output-format stream-json --input-format stream-json --verbose --permission-mode auto";
	constexpr std::string_view read_only_denied_tools = R"( --disallowed-tools "Bash Edit Write NotebookEdit Agent mcp__gse__gse_build mcp__gse__gse_package_sdk mcp__gse__gse_delete_file mcp__gse__gse_format")";
	constexpr std::string_view sync_denied_tools = R"( --disallowed-tools "Write NotebookEdit Agent Task TodoWrite WebSearch WebFetch mcp__gse__gse_package_sdk mcp__gse__gse_run mcp__gse__gse_snapshot mcp__gse__gse_delete_file mcp__gse__gse_format")";
	constexpr std::wstring_view resume_option = L" --resume ";
	constexpr std::string_view inquiry_command_head = R"(claude -p --output-format stream-json --input-format stream-json --verbose --tools "Read Grep Glob" --strict-mcp-config --no-session-persistence --fork-session)";
	constexpr std::string_view mcp_config_format = R"( --mcp-config "{{\"mcpServers\":{{\"gse\":{{\"command\":\"node\",\"args\":[\"{}\"]}}}}}}")";
	constexpr std::string_view step_gate_hook_format = R"( --settings "{{\"hooks\":{{\"PreToolUse\":[{{\"matcher\":\"Edit|Write|NotebookEdit\",\"hooks\":[{{\"type\":\"command\",\"command\":\"node {} {}\"}}]}}]}}}}")";
	constexpr std::wstring_view oauth_token_name = L"CLAUDE_CODE_OAUTH_TOKEN";
	constexpr std::wstring_view config_dir_name = L"CLAUDE_CONFIG_DIR";
	constexpr std::wstring_view user_profile_name = L"USERPROFILE";
	constexpr std::wstring_view handoff_option = L"--agent-handoff=";
	constexpr std::string_view builtin_model_aliases[] = { "opus", "sonnet", "haiku", "fable" };
	constexpr std::int64_t limit_backoff_seconds = 300;
	constexpr std::string_view usage_url = "https://api.anthropic.com/api/oauth/usage";
	constexpr std::string_view oauth_beta = "oauth-2025-04-20";
	constexpr std::int64_t usage_refresh_seconds = 60;
	constexpr std::uint32_t sessions_magic = 0x47534147;
	constexpr std::uint32_t sessions_version = 11;
	constexpr std::uint32_t first_schema_sessions_version = 3;
	constexpr std::uint32_t chat_names_sessions_version = 5;
	constexpr std::uint32_t overview_sessions_version = 9;
	constexpr std::uint32_t closed_sessions_version = 10;
	constexpr std::uint32_t next_id_sessions_version = 11;

	struct handoff {
		std::uint32_t session = 0;
		void* process = nullptr;
		void* job = nullptr;
		void* output = nullptr;
		void* input = nullptr;
	};

	struct credentials {
		std::vector<wchar_t> environment;
		std::string token_value;
		bool token = false;
	};

	auto agent_credentials() -> credentials;
	auto request_token_prompt() -> void;
	auto take_token_prompt_request() -> bool;

	auto open_token_prompt(
		data& d
	) -> void;

	auto save_agent_token(std::string_view token) -> bool;

	auto sessions_path() -> std::filesystem::path;

	auto save_sessions(
		const data& d
	) -> void;

	auto load_sessions(
		data& d
	) -> void;

	auto attach_runtime(
		session& s
	) -> void;

	auto inherited_handoffs() -> std::vector<handoff>;

	auto adopt_inherited(
		data& d
	) -> void;

	auto inherited_handle(
		void* handle
	) -> bool;

	auto discard_handoff(
		const handoff& adopted
	) -> void;

	auto adopt_session(
		session& s,
		const handoff& adopted
	) -> void;

	auto hand_off_session(
		session& s
	) -> bool;

	auto create_session(
		data& d,
		const std::filesystem::path& cwd,
		chat_kind origin,
		std::optional<task_phase> starting = std::nullopt
	) -> session&;

	auto create_sync_session(
		data& d,
		sync_request request
	) -> session&;

	auto is_chat(
		const session& s
	) -> bool;

	auto sync_session(
		data& d
	) -> session*;

	constexpr std::ptrdiff_t max_sync_history = 20;

	auto trim_sync_history(
		data& d
	) -> void;

	auto session_command(
		const session& s,
		const std::filesystem::path& prompt
	) -> std::wstring;

	auto launch_session(
		session& s
	) -> bool;

	auto inquiry_command(
		const session& s
	) -> std::wstring;

	auto launch_inquiry(
		const session& s,
		std::string_view prompt
	) -> inquiry_fork;

	auto pump_inquiry(
		inquiry_fork& fork
	) -> void;

	auto end_inquiry(
		inquiry_fork& fork
	) -> void;

	auto append_row(
		session& s,
		transcript_row row
	) -> void;

	auto pump_session(
		session& s
	) -> void;

	auto live_of(
		session& s
	) -> live_turn*;

	auto live_of(
		const session& s
	) -> const live_turn*;

	auto asleep(
		session& s
	) -> hibernation*;

	auto asleep(
		const session& s
	) -> const hibernation*;

	auto held_of(
		const session& s
	) -> const held_turn*;

	auto finish_turn(
		session& s,
		const json::value& result
	) -> void;

	auto settle_turn(
		session& s
	) -> void;

	auto lose_link(
		session& s
	) -> void;

	auto sleep_session(
		session& s,
		std::string wake_prompt
	) -> void;

	auto take_sleep(
		session& s
	) -> hibernation;

	auto restart_session(
		session& s
	) -> void;

	auto stop_session(
		session& s
	) -> void;

	auto close_session(
		session& s
	) -> void;

	auto owns_transcript(
		const session& s,
		std::string_view agent_id
	) -> bool;

	auto remember_name(
		data& d,
		const session& s
	) -> void;

	auto persisted(
		const session& s
	) -> session;

	auto erase_session(
		data& d,
		std::uint32_t session_id
	) -> void;

	auto request_close(
		data& d,
		std::uint32_t session_id
	) -> void;

	auto send_to_session(
		session& s,
		std::string_view prompt,
		std::span<const gui::image_attachment> attachments,
		bool editor_driven = false,
		std::optional<transcript_row> shown = std::nullopt
	) -> bool;

	auto interrupt_session(
		session& s
	) -> void;

	auto active_session(
		data& d
	) -> session*;

	auto environment_value(
		std::wstring_view name
	) -> std::wstring;

	auto environment_path(
		std::wstring_view name
	) -> std::filesystem::path;

	auto refresh_usage(
		data& d
	) -> void;

	auto apply_usage(
		data& d,
		const http::result& result
	) -> void;

	auto unix_now() -> std::int64_t;

	auto claude_home() -> std::filesystem::path;

	auto claude_config_file() -> std::filesystem::path;

	auto load_model_options() -> std::vector<model_option>;

	auto available_models() -> std::span<const model_option>;
}
