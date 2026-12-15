export module gse.ide.build:snapshots;

import std;
import gse;
import gse.config;
import gse.ide.config;

export namespace gse::ide::snapshots {
	constexpr std::size_t max_name_length = 48;

	struct layout {
		std::filesystem::path root;
		std::filesystem::path executable;
		std::filesystem::path resources;
		std::filesystem::path project;
	};

	struct summary {
		layout where;
		std::size_t files = 0;
		byte_count size;
	};

	auto valid_name(
		std::string_view name
	) -> bool;

	auto directory(
		const config::worktree& tree
	) -> std::filesystem::path;

	auto layout_of(
		const config::worktree& tree,
		std::string_view name
	) -> layout;

	auto listing(
		const config::worktree& tree
	) -> std::string;

	auto take(
		const config::worktree& tree,
		std::string_view name
	) -> std::expected<summary, std::string>;

	auto derive(
		const config::worktree& tree,
		std::string_view from,
		std::string_view name
	) -> std::expected<summary, std::string>;

	auto drop(
		const config::worktree& tree,
		std::string_view name
	) -> std::expected<void, std::string>;
}

namespace gse::ide::snapshots {
	constexpr std::string_view manifest_name = "gse.manifest";

	struct tree_copy {
		std::filesystem::path from;
		std::filesystem::path to;
		bool required = false;
	};

	auto engine_root_of(
		const layout& where
	) -> std::filesystem::path;

	auto write_manifest(
		const layout& where
	) -> std::expected<void, std::string>;

	auto measure(
		const layout& where
	) -> summary;

	auto live_trees(
		const config::worktree& tree,
		const layout& where
	) -> std::array<tree_copy, 5>;

	auto live_size(
		const config::worktree& tree,
		const layout& where
	) -> byte_count;

	auto room_for(
		const config::worktree& tree,
		std::string_view name,
		byte_count needed
	) -> std::expected<void, std::string>;

	auto copy_live_tree(
		const config::worktree& tree,
		const layout& where
	) -> std::expected<void, std::string>;
}

auto gse::ide::snapshots::valid_name(const std::string_view name) -> bool {
	const auto allowed = [](const char c) {
		return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-';
	};
	return !name.empty() && name.size() <= max_name_length && std::ranges::all_of(name, allowed);
}

auto gse::ide::snapshots::directory(const config::worktree& tree) -> std::filesystem::path {
	return tree.project_build / "snapshots";
}

auto gse::ide::snapshots::layout_of(const config::worktree& tree, const std::string_view name) -> layout {
	const std::filesystem::path root = directory(tree) / name;
	return {
		.root = root,
		.executable = root / "bin" / tree.game_executable.filename(),
		.resources = root / "root" / "Engine" / "Resources",
		.project = root / "root" / tree.project_root.filename(),
	};
}

auto gse::ide::snapshots::engine_root_of(const layout& where) -> std::filesystem::path {
	return where.root / "root";
}

auto gse::ide::snapshots::listing(const config::worktree& tree) -> std::string {
	std::vector<std::string> names;
	std::error_code ec;
	for (const std::filesystem::directory_entry& entry : std::filesystem::directory_iterator(directory(tree), ec)) {
		if (entry.is_directory(ec)) {
			names.push_back(entry.path().filename().generic_display_string());
		}
	}
	if (names.empty()) {
		return "this tree holds no snapshots yet; take one with gse_snapshot";
	}

	std::ranges::sort(names);
	const std::filesystem::file_time_type now = std::filesystem::file_time_type::clock::now();
	std::string out = "the snapshots here are:";
	for (const std::string& name : names) {
		const layout where = layout_of(tree, name);
		const std::filesystem::file_time_type taken = std::filesystem::last_write_time(where.root / manifest_name, ec);
		const time_t<double> age = seconds(std::chrono::duration<double>(now - taken).count());
		out += std::format(" {} ({:.0f:MiB}, {:.1f:hr} old)", name, fs::tree_size(where.root), age);
	}
	return out;
}

auto gse::ide::snapshots::write_manifest(const layout& where) -> std::expected<void, std::string> {
	return fs::write_text(
		where.root / manifest_name,
		std::format("mode = dev\nroot = {}\nproject = {}\n", engine_root_of(where).generic_display_string(), where.project.generic_display_string())
	);
}

auto gse::ide::snapshots::measure(const layout& where) -> summary {
	summary out{
		.where = where,
	};
	std::uintmax_t total = 0;
	std::error_code ec;
	for (const std::filesystem::directory_entry& entry : std::filesystem::recursive_directory_iterator(where.root, ec)) {
		if (!entry.is_regular_file(ec)) {
			continue;
		}
		++out.files;
		if (const std::uintmax_t size = entry.file_size(ec); !ec) {
			total += size;
		}
	}
	out.size = bytes(static_cast<double>(total));
	return out;
}

auto gse::ide::snapshots::live_trees(const config::worktree& tree, const layout& where) -> std::array<tree_copy, 5> {
	return {{
		{
			.from = tree.engine_root / "Engine" / "Resources",
			.to = where.resources,
			.required = true,
		},
		{
			.from = tree.project_build / "Engine" / "Resources",
			.to = where.root / "Engine" / "Resources",
			.required = true,
		},
		{
			.from = tree.project_root / gse::config::project_assets_subdir,
			.to = where.project / gse::config::project_assets_subdir,
		},
		{
			.from = tree.project_root / gse::config::project_baked_subdir,
			.to = where.project / gse::config::project_baked_subdir,
		},
		{
			.from = tree.project_root / gse::config::project_config_subdir,
			.to = where.project / gse::config::project_config_subdir,
		},
	}};
}

auto gse::ide::snapshots::live_size(const config::worktree& tree, const layout& where) -> byte_count {
	byte_count total = fs::tree_size(tree.game_executable);
	for (const tree_copy& copied : live_trees(tree, where)) {
		total += fs::tree_size(copied.from);
	}
	return total;
}

auto gse::ide::snapshots::room_for(const config::worktree& tree, const std::string_view name, const byte_count needed) -> std::expected<void, std::string> {
	const byte_count margin = gibibytes(1.0);
	const std::optional<byte_count> free = fs::available_space(directory(tree));
	if (!free || *free >= needed + margin) {
		return {};
	}
	return std::unexpected(std::format("snapshot '{}' needs {:.0f:MiB} and its volume has {:.0f:MiB} free, which would leave under {:.0f:MiB} - drop a snapshot first; {}", name, needed, *free, margin, listing(tree)));
}

auto gse::ide::snapshots::copy_live_tree(const config::worktree& tree, const layout& where) -> std::expected<void, std::string> {
	const std::filesystem::path bin_source = tree.game_executable.parent_path();
	const std::filesystem::path bin = where.executable.parent_path();

	std::error_code ec;
	for (const tree_copy& copied : live_trees(tree, where)) {
		if (!std::filesystem::exists(copied.from, ec)) {
			if (copied.required) {
				return std::unexpected(std::format("{} does not exist - build and run the game once so its resources and baked assets are in place", copied.from.generic_display_string()));
			}
			continue;
		}
		if (const std::expected<std::size_t, std::string> done = fs::copy_tree(copied.from, copied.to); !done) {
			return std::unexpected(done.error());
		}
	}

	if (const std::expected<std::size_t, std::string> done = fs::copy_runtime(bin_source, bin); !done) {
		return std::unexpected(done.error());
	}
	return fs::copy_file(tree.game_executable, where.executable);
}

auto gse::ide::snapshots::take(const config::worktree& tree, const std::string_view name) -> std::expected<summary, std::string> {
	if (tree.installed) {
		return std::unexpected("this project builds against an installed SDK image, and a snapshot pins a source-tree build");
	}

	const layout where = layout_of(tree, name);
	std::error_code ec;
	if (std::filesystem::exists(where.root, ec)) {
		return std::unexpected(std::format("a snapshot named '{}' already exists - drop it first, or pick another name", name));
	}
	if (!std::filesystem::exists(tree.game_executable, ec)) {
		return std::unexpected(std::format("no {} executable at {} - build it before pinning it", tree.game_target, tree.game_executable.generic_display_string()));
	}
	if (const std::expected<void, std::string> room = room_for(tree, name, live_size(tree, where)); !room) {
		return std::unexpected(room.error());
	}

	const std::expected<void, std::string> copied = copy_live_tree(tree, where).and_then([&where] {
		return write_manifest(where);
	});
	if (!copied) {
		std::filesystem::remove_all(where.root, ec);
		return std::unexpected(copied.error());
	}
	return measure(where);
}

auto gse::ide::snapshots::derive(const config::worktree& tree, const std::string_view from, const std::string_view name) -> std::expected<summary, std::string> {
	const layout source = layout_of(tree, from);
	const layout where = layout_of(tree, name);
	std::error_code ec;
	if (!std::filesystem::exists(source.executable, ec)) {
		return std::unexpected(std::format("no snapshot named '{}' to copy from - {}", from, listing(tree)));
	}
	if (std::filesystem::exists(where.root, ec)) {
		return std::unexpected(std::format("a snapshot named '{}' already exists - drop it first, or pick another name", name));
	}
	if (const std::expected<void, std::string> room = room_for(tree, name, fs::tree_size(source.root)); !room) {
		return std::unexpected(room.error());
	}

	const std::expected<void, std::string> copied = fs::copy_tree(source.root, where.root).and_then([&where](std::size_t) {
		return write_manifest(where);
	});
	if (!copied) {
		std::filesystem::remove_all(where.root, ec);
		return std::unexpected(copied.error());
	}
	return measure(where);
}

auto gse::ide::snapshots::drop(const config::worktree& tree, const std::string_view name) -> std::expected<void, std::string> {
	const layout where = layout_of(tree, name);
	std::error_code ec;
	if (!std::filesystem::exists(where.root, ec)) {
		return std::unexpected(std::format("no snapshot named '{}' to drop - {}", name, listing(tree)));
	}
	std::filesystem::remove_all(where.root, ec);
	if (ec) {
		return std::unexpected(std::format("could not remove {}: {}", where.root.generic_display_string(), ec.message()));
	}
	return {};
}
