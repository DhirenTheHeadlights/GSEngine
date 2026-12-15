export module gse.config;

import std;

export namespace gse::config {
	enum class run_mode : std::uint8_t {
		dev,
		installed
	};

	auto warm_up() -> void;

	auto mode() -> run_mode;

	auto debug_asset_output() -> bool;

	auto executable_stem() -> std::string_view;

	auto executable_file() -> const std::filesystem::path&;

	auto generic(
		const std::filesystem::path& value
	) -> std::filesystem::path;

	auto manifest_value(
		std::string_view text,
		std::string_view key
	) -> std::string;

	auto root_dir() -> const std::filesystem::path&;

	auto build_root() -> const std::filesystem::path&;

	auto source_dir() -> const std::filesystem::path&;

	auto resource_path() -> const std::filesystem::path&;

	auto baked_resource_path() -> const std::filesystem::path&;

	constexpr std::string_view engine_asset_prefix = "engine:";

	constexpr std::string_view project_assets_subdir = "Assets";
	constexpr std::string_view project_baked_subdir = ".gse/baked";
	constexpr std::string_view project_data_subdir = ".gse/data";
	constexpr std::string_view project_config_subdir = "Config";
	constexpr std::string_view project_settings_name = "settings.ini";

	struct content_root {
		std::filesystem::path source;
		std::filesystem::path baked;
		std::string_view prefix;
		bool built_in = false;
	};

	auto content_roots() -> std::span<const content_root>;

	auto shader_roots() -> std::span<const std::filesystem::path>;

	auto shader_file(
		const std::filesystem::path& relative
	) -> std::filesystem::path;

	auto project_assets_path() -> const std::filesystem::path&;

	auto project_baked_path() -> const std::filesystem::path&;

	auto has_project() -> bool;

	auto asset_tag(
		const std::filesystem::path& baked_path
	) -> std::string;

	auto asset_prefix_of(
		const std::filesystem::path& baked_path
	) -> std::string_view;

	auto baked_root_of(
		const std::filesystem::path& baked_path
	) -> const std::filesystem::path&;

	auto source_root_of(
		const std::filesystem::path& baked_path
	) -> const std::filesystem::path&;

	auto source_root_containing(
		const std::filesystem::path& source_path
	) -> const std::filesystem::path&;

	auto baked_root_for_source(
		const std::filesystem::path& source_root
	) -> const std::filesystem::path&;

	auto user_config_dir() -> const std::filesystem::path&;

	auto user_state_dir() -> const std::filesystem::path&;

	auto projects_root() -> const std::filesystem::path&;

	auto project_root() -> const std::filesystem::path&;

	auto project_data_dir() -> const std::filesystem::path&;

	auto project_settings_path() -> const std::filesystem::path&;

	auto project_settings_path_for(
		const std::filesystem::path& root
	) -> std::filesystem::path;

	auto shipped_project_settings_path() -> std::filesystem::path;

	auto project_data_path(
		const std::filesystem::path& relative
	) -> std::filesystem::path;

	auto logs_dir() -> const std::filesystem::path&;

	auto cache_dir() -> const std::filesystem::path&;

	auto crash_dir() -> const std::filesystem::path&;

	auto profile_dir() -> const std::filesystem::path&;

	auto captures_dir() -> const std::filesystem::path&;

	auto screenshots_dir() -> std::filesystem::path;

	using retention_filter = std::function<bool(const std::filesystem::directory_entry&)>;

	auto prune_oldest(
		const std::filesystem::path& dir,
		std::size_t keep,
		const retention_filter& filter
	) -> void;

	auto prune_older_than(
		const std::filesystem::path& dir,
		std::filesystem::file_time_type cutoff,
		const retention_filter& filter
	) -> void;
}

namespace gse::config {
	enum class known_directory : std::uint8_t {
		roaming_app_data,
		user_profile,
		local_app_data,
	};

	auto executable_path() -> std::filesystem::path;

	auto known_folder(
		known_directory folder
	) -> std::filesystem::path;
}
