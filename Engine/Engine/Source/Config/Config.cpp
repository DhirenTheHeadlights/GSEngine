module;

#include <cstdio>

module gse.config;

import std;

import gse.assert;
import gse.meta;

namespace gse::config {
	constexpr int max_walk_up = 8;
	constexpr std::string_view manifest_name = "gse.manifest";

	struct resolved {
		run_mode mode;
		std::string exe_stem;
		std::filesystem::path exe_file;
		std::filesystem::path root;
		std::filesystem::path build_root;
		std::filesystem::path source;
		std::filesystem::path resources;
		std::filesystem::path baked_resources;
		std::filesystem::path user_config;
		std::filesystem::path user_state;
		std::filesystem::path projects;
		std::filesystem::path project;
		std::filesystem::path project_data;
		std::filesystem::path project_assets;
		std::filesystem::path project_baked;
		std::filesystem::path project_settings;
		bool project_explicit;
		std::filesystem::path logs;
		std::filesystem::path cache;
		std::filesystem::path crash;
		std::filesystem::path profile;
		std::filesystem::path captures;
		bool debug_asset_output;
	};

	[[noreturn]] auto fatal(
		std::string_view detail
	) -> void;

	auto trim(
		std::string_view text
	) -> std::string_view;

	auto find_manifest(
		const std::filesystem::path& start
	) -> std::filesystem::path;

	auto read_file(
		const std::filesystem::path& path
	) -> std::string;

	auto env_path(
		const char* name
	) -> std::filesystem::path;

	auto env_flag(
		const char* name
	) -> bool;

	auto resolve() -> resolved;

	auto table() -> const resolved&;

	auto resolve_content_roots() -> std::vector<content_root>;

	auto relative_tag(
		const std::filesystem::path& baked_path,
		const std::filesystem::path& base
	) -> std::string;

	auto root_of(
		const std::filesystem::path& baked_path
	) -> const content_root*;
}

auto gse::config::fatal(const std::string_view detail) -> void {
	std::fputs("gse.config: ", stderr);
	std::fwrite(detail.data(), 1, detail.size(), stderr);
	std::fputs("\ngse.config: cannot resolve engine paths; exiting.\n", stderr);
	std::fflush(stderr);
	fatal_exit(3);
}

auto gse::config::trim(const std::string_view text) -> std::string_view {
	constexpr std::string_view blanks = " \t\r";
	const std::size_t begin = text.find_first_not_of(blanks);
	if (begin == std::string_view::npos) {
		return {};
	}
	return text.substr(begin, text.find_last_not_of(blanks) - begin + 1);
}

auto gse::config::find_manifest(const std::filesystem::path& start) -> std::filesystem::path {
	std::filesystem::path directory = start;
	for (int level = 0; level < max_walk_up; ++level) {
		std::error_code ec;
		const std::filesystem::path candidate = directory / manifest_name;
		if (std::filesystem::exists(candidate, ec)) {
			return candidate;
		}
		const std::filesystem::path parent = directory.parent_path();
		if (parent.empty() || parent == directory) {
			break;
		}
		directory = parent;
	}
	return {};
}

auto gse::config::read_file(const std::filesystem::path& path) -> std::string {
	std::ifstream stream(path, std::ios::binary);
	if (!stream) {
		return {};
	}
	return { std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>() };
}

auto gse::config::manifest_value(const std::string_view text, const std::string_view key) -> std::string {
	std::size_t position = 0;
	while (const std::optional<std::string_view> entry = next_line(text, position)) {
		const std::size_t separator = entry->find('=');
		if (separator != std::string_view::npos && trim(entry->substr(0, separator)) == key) {
			return std::string(trim(entry->substr(separator + 1)));
		}
	}
	return {};
}

auto gse::config::env_path(const char* name) -> std::filesystem::path {
	const char* value = std::getenv(name);
	if (value == nullptr || *value == '\0') {
		return {};
	}
	return { value };
}

auto gse::config::env_flag(const char* name) -> bool {
	const char* value = std::getenv(name);
	if (value == nullptr || *value == '\0') {
		return false;
	}
	return std::string_view(value) != "0";
}

auto gse::config::generic(const std::filesystem::path& value) -> std::filesystem::path {
	return { value.generic_string<std::filesystem::path::value_type>() };
}

auto gse::config::resolve() -> resolved {
	const std::filesystem::path executable = executable_path();
	if (executable.empty()) {
		fatal("could not determine the running executable's path");
	}

	const std::filesystem::path manifest = find_manifest(executable.parent_path());
	if (manifest.empty()) {
		fatal("no gse.manifest found within 8 directories above the executable; run from a build tree or an install image");
	}

	const std::string text = read_file(manifest);
	const std::string mode_text = manifest_value(text, "mode");
	const std::string root_text = manifest_value(text, "root");

	run_mode active = run_mode::dev;
	enum_from_string(mode_text, active);
	const bool installed = active == run_mode::installed;

	const std::filesystem::path build = manifest.parent_path();

	std::filesystem::path root = env_path("GSE_ROOT_DIR");
	if (root.empty()) {
		root = root_text.empty() ? build : std::filesystem::path(root_text);
	}

	std::filesystem::path config_root = env_path("GSE_USER_DIR");
	if (config_root.empty()) {
		const std::filesystem::path appdata = known_folder(known_directory::roaming_app_data);
		if (appdata.empty()) {
			fatal("could not resolve the roaming AppData folder");
		}
		config_root = appdata / "GSE";
	}

	std::filesystem::path projects = env_path("GSE_PROJECTS_DIR");
	if (projects.empty()) {
		const std::filesystem::path profile = known_folder(known_directory::user_profile);
		if (profile.empty()) {
			fatal("could not resolve the user profile folder");
		}
		projects = profile / "GSEProjects";
	}

	std::filesystem::path project = env_path("GSE_PROJECT_DIR");
	bool project_explicit = !project.empty();
	if (project.empty()) {
		const std::string project_text = manifest_value(text, "project");
		project_explicit = !project_text.empty() || installed;
		project = project_text.empty() ? root : std::filesystem::path(project_text);
	}

	std::filesystem::path state_root = env_path("GSE_STATE_DIR");
	if (state_root.empty()) {
		const std::filesystem::path local = known_folder(known_directory::local_app_data);
		if (local.empty()) {
			fatal("could not resolve the local AppData folder");
		}
		state_root = local / "GSE";
	}

	const std::filesystem::path project_settings = installed
		? generic(state_root / "config" / executable.stem() / project_settings_name)
		: project_explicit ? project_settings_path_for(project) : std::filesystem::path{};

	return {
		.mode = active,
		.exe_stem = executable.stem().native_encoded_string(),
		.exe_file = generic(executable),
		.root = generic(root),
		.build_root = generic(build),
		.source = generic(active == run_mode::installed ? root / "Engine" / "Source" : root / "Engine" / "Engine"),
		.resources = generic(root / "Engine" / "Resources"),
		.baked_resources = generic(active == run_mode::installed ? root / "Engine" / "Baked" : build / "Engine" / "Resources"),
		.user_config = generic(config_root),
		.user_state = generic(state_root),
		.projects = generic(projects),
		.project = generic(project),
		.project_data = generic(installed ? state_root / "data" / executable.stem() : project / project_data_subdir),
		.project_assets = generic(project / project_assets_subdir),
		.project_baked = generic(project / project_baked_subdir),
		.project_settings = project_settings,
		.project_explicit = project_explicit,
		.logs = generic(state_root / "logs"),
		.cache = generic(state_root / "cache"),
		.crash = generic(state_root / "crash"),
		.profile = generic(state_root / "profile"),
		.captures = generic(state_root / "captures"),
		.debug_asset_output = env_flag("GSE_ASSET_DEBUG_OUTPUT")
	};
}

auto gse::config::table() -> const resolved& {
	static const resolved value = resolve();
	return value;
}

auto gse::config::warm_up() -> void {
	(void)table();
}

auto gse::config::mode() -> run_mode {
	return table().mode;
}

auto gse::config::debug_asset_output() -> bool {
	return table().debug_asset_output;
}

auto gse::config::executable_stem() -> std::string_view {
	return table().exe_stem;
}

auto gse::config::executable_file() -> const std::filesystem::path& {
	return table().exe_file;
}

auto gse::config::root_dir() -> const std::filesystem::path& {
	return table().root;
}

auto gse::config::build_root() -> const std::filesystem::path& {
	return table().build_root;
}

auto gse::config::source_dir() -> const std::filesystem::path& {
	return table().source;
}

auto gse::config::resource_path() -> const std::filesystem::path& {
	return table().resources;
}

auto gse::config::baked_resource_path() -> const std::filesystem::path& {
	return table().baked_resources;
}

auto gse::config::project_assets_path() -> const std::filesystem::path& {
	return table().project_assets;
}

auto gse::config::project_baked_path() -> const std::filesystem::path& {
	return table().project_baked;
}

auto gse::config::has_project() -> bool {
	return table().project_explicit;
}

auto gse::config::resolve_content_roots() -> std::vector<content_root> {
	std::vector<content_root> roots;
	roots.push_back({
		.source = resource_path(),
		.baked = baked_resource_path(),
		.prefix = engine_asset_prefix,
		.built_in = true
	});

	if (has_project()) {
		roots.push_back({
			.source = project_assets_path(),
			.baked = project_baked_path(),
			.prefix = {},
			.built_in = false
		});
	}

	return roots;
}

auto gse::config::content_roots() -> std::span<const content_root> {
	static const std::vector<content_root> value = resolve_content_roots();
	return value;
}

auto gse::config::shader_roots() -> std::span<const std::filesystem::path> {
	static const std::vector<std::filesystem::path> value = [] {
		std::vector<std::filesystem::path> roots;
		for (const content_root& root : content_roots()) {
			if (auto shaders = root.source / "Shaders"; std::filesystem::is_directory(shaders)) {
				roots.push_back(std::move(shaders));
			}
		}
		return roots;
	}();
	return value;
}

auto gse::config::shader_file(const std::filesystem::path& relative) -> std::filesystem::path {
	std::filesystem::path found;
	for (const std::filesystem::path& root : shader_roots()) {
		if (auto candidate = root / relative; std::filesystem::is_regular_file(candidate)) {
			assert(found.empty(), "shader {} exists in more than one shader root", relative.generic_display_string());
			found = std::move(candidate);
		}
	}
	assert(!found.empty(), "shader {} is in no shader root", relative.generic_display_string());
	return found;
}

auto gse::config::relative_tag(const std::filesystem::path& baked_path, const std::filesystem::path& base) -> std::string {
	std::string result = baked_path.lexically_relative(base).generic_native_encoded_string();
	if (const std::size_t dot = result.find_last_of('.'); dot != std::string::npos) {
		result = result.substr(0, dot);
	}
	return result;
}

auto gse::config::root_of(const std::filesystem::path& baked_path) -> const content_root* {
	for (const content_root& root : content_roots()) {
		if (root.baked.empty()) {
			continue;
		}
		const std::string relative = baked_path.lexically_relative(root.baked).generic_native_encoded_string();
		if (relative.empty() || relative.starts_with("..")) {
			continue;
		}
		return &root;
	}
	return nullptr;
}

auto gse::config::asset_tag(const std::filesystem::path& baked_path) -> std::string {
	if (const content_root* root = root_of(baked_path)) {
		return std::string(root->prefix) + relative_tag(baked_path, root->baked);
	}
	return relative_tag(baked_path, baked_path.parent_path());
}

auto gse::config::asset_prefix_of(const std::filesystem::path& baked_path) -> std::string_view {
	const content_root* root = root_of(baked_path);
	return root ? root->prefix : std::string_view{};
}

auto gse::config::baked_root_of(const std::filesystem::path& baked_path) -> const std::filesystem::path& {
	const content_root* root = root_of(baked_path);
	return root ? root->baked : baked_resource_path();
}

auto gse::config::source_root_of(const std::filesystem::path& baked_path) -> const std::filesystem::path& {
	const content_root* root = root_of(baked_path);
	return root ? root->source : resource_path();
}

auto gse::config::source_root_containing(const std::filesystem::path& source_path) -> const std::filesystem::path& {
	for (const content_root& root : content_roots()) {
		if (root.source.empty()) {
			continue;
		}
		const std::string relative = source_path.lexically_relative(root.source).generic_native_encoded_string();
		if (relative.empty() || relative.starts_with("..")) {
			continue;
		}
		return root.source;
	}
	return resource_path();
}

auto gse::config::baked_root_for_source(const std::filesystem::path& source_root) -> const std::filesystem::path& {
	for (const content_root& root : content_roots()) {
		if (root.source == source_root) {
			return root.baked;
		}
	}
	return baked_resource_path();
}

auto gse::config::user_config_dir() -> const std::filesystem::path& {
	return table().user_config;
}

auto gse::config::projects_root() -> const std::filesystem::path& {
	return table().projects;
}

auto gse::config::project_root() -> const std::filesystem::path& {
	return table().project;
}

auto gse::config::project_data_dir() -> const std::filesystem::path& {
	return table().project_data;
}

auto gse::config::project_settings_path() -> const std::filesystem::path& {
	return table().project_settings;
}

auto gse::config::project_settings_path_for(const std::filesystem::path& root) -> std::filesystem::path {
	return generic(root / project_config_subdir / project_settings_name);
}

auto gse::config::shipped_project_settings_path() -> std::filesystem::path {
	const resolved& t = table();
	return t.mode == run_mode::installed ? project_settings_path_for(t.project) : std::filesystem::path{};
}

auto gse::config::project_data_path(const std::filesystem::path& relative) -> std::filesystem::path {
	if (relative.is_absolute()) {
		return generic(relative);
	}
	return generic(project_data_dir() / relative);
}

auto gse::config::user_state_dir() -> const std::filesystem::path& {
	return table().user_state;
}

auto gse::config::logs_dir() -> const std::filesystem::path& {
	return table().logs;
}

auto gse::config::cache_dir() -> const std::filesystem::path& {
	return table().cache;
}

auto gse::config::crash_dir() -> const std::filesystem::path& {
	return table().crash;
}

auto gse::config::profile_dir() -> const std::filesystem::path& {
	return table().profile;
}

auto gse::config::captures_dir() -> const std::filesystem::path& {
	return table().captures;
}

auto gse::config::screenshots_dir() -> std::filesystem::path {
	return captures_dir() / "screenshots";
}

auto gse::config::prune_oldest(const std::filesystem::path& dir, const std::size_t keep, const retention_filter& filter) -> void {
	std::error_code ec;
	std::vector<std::pair<std::filesystem::file_time_type, std::filesystem::path>> existing;
	for (const auto& entry : std::filesystem::directory_iterator(dir, ec)) {
		if (filter(entry)) {
			existing.emplace_back(entry.last_write_time(ec), entry.path());
		}
	}

	std::ranges::sort(existing, std::ranges::greater{}, [](const auto& row) {
		return row.first;
	});

	for (const auto& stale : existing | std::views::drop(keep) | std::views::values) {
		std::filesystem::remove_all(stale, ec);
	}
}

auto gse::config::prune_older_than(const std::filesystem::path& dir, const std::filesystem::file_time_type cutoff, const retention_filter& filter) -> void {
	std::error_code ec;
	std::vector<std::filesystem::path> stale;
	for (const auto& entry : std::filesystem::directory_iterator(dir, ec)) {
		if (filter(entry) && entry.last_write_time(ec) < cutoff) {
			stale.push_back(entry.path());
		}
	}

	for (const std::filesystem::path& path : stale) {
		std::filesystem::remove_all(path, ec);
	}
}
