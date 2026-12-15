export module gse.fs:copy;

import std;

export namespace gse::fs {
	auto copy_file(
		const std::filesystem::path& from,
		const std::filesystem::path& to
	) -> std::expected<void, std::string>;

	auto copy_tree(
		const std::filesystem::path& from,
		const std::filesystem::path& to
	) -> std::expected<std::size_t, std::string>;

	auto copy_runtime(
		const std::filesystem::path& from,
		const std::filesystem::path& to
	) -> std::expected<std::size_t, std::string>;

	auto read_text(
		const std::filesystem::path& path
	) -> std::string;

	auto write_text(
		const std::filesystem::path& path,
		std::string_view text
	) -> std::expected<void, std::string>;
}

namespace gse::fs {
	constexpr std::string_view runtime_manifest_name = "gse.runtime";

	std::atomic<std::uint64_t> staging_id{ 0 };

	auto runtime_files(
		const std::filesystem::path& exe_dir
	) -> std::expected<std::vector<std::filesystem::path>, std::string>;
}

auto gse::fs::runtime_files(const std::filesystem::path& exe_dir) -> std::expected<std::vector<std::filesystem::path>, std::string> {
	const std::filesystem::path manifest = exe_dir / runtime_manifest_name;
	std::ifstream in(manifest);
	if (!in) {
		return std::unexpected(std::format("{} is missing - rebuild to regenerate it", manifest.generic_display_string()));
	}
	std::vector<std::filesystem::path> files{ std::filesystem::path(runtime_manifest_name) };
	for (std::string line; std::getline(in, line);) {
		if (!line.empty() && line.back() == '\r') {
			line.pop_back();
		}
		if (!line.empty()) {
			files.emplace_back(line);
		}
	}
	return files;
}

auto gse::fs::copy_runtime(const std::filesystem::path& from, const std::filesystem::path& to) -> std::expected<std::size_t, std::string> {
	const std::expected<std::vector<std::filesystem::path>, std::string> files = runtime_files(from);
	if (!files) {
		return std::unexpected(files.error());
	}
	for (const std::filesystem::path& file : *files) {
		if (const std::expected<void, std::string> copied = fs::copy_file(from / file, to / file); !copied) {
			return std::unexpected(copied.error());
		}
	}
	return files->size();
}

auto gse::fs::copy_file(const std::filesystem::path& from, const std::filesystem::path& to) -> std::expected<void, std::string> {
	std::error_code ec;
	std::filesystem::create_directories(to.parent_path(), ec);
	std::filesystem::copy_file(from, to, std::filesystem::copy_options::overwrite_existing, ec);
	if (ec) {
		return std::unexpected(std::format("could not copy {} to {}: {}", from.generic_display_string(), to.generic_display_string(), ec.message()));
	}
	return {};
}

auto gse::fs::copy_tree(const std::filesystem::path& from, const std::filesystem::path& to) -> std::expected<std::size_t, std::string> {
	std::error_code ec;
	std::size_t count = 0;
	for (const std::filesystem::directory_entry& entry : std::filesystem::recursive_directory_iterator(from, ec)) {
		if (!entry.is_regular_file()) {
			continue;
		}
		if (const auto copied = fs::copy_file(entry.path(), to / entry.path().lexically_relative(from)); !copied) {
			return std::unexpected(copied.error());
		}
		++count;
	}
	if (ec) {
		return std::unexpected(std::format("could not walk {}: {}", from.generic_display_string(), ec.message()));
	}
	return count;
}

auto gse::fs::read_text(const std::filesystem::path& path) -> std::string {
	std::ifstream in(path, std::ios::binary);
	return { std::istreambuf_iterator(in), std::istreambuf_iterator<char>() };
}

auto gse::fs::write_text(const std::filesystem::path& path, const std::string_view text) -> std::expected<void, std::string> {
	std::error_code ec;
	std::filesystem::create_directories(path.parent_path(), ec);
	if (ec) {
		return std::unexpected(std::format("could not create {}: {}", path.parent_path().generic_display_string(), ec.message()));
	}

	std::filesystem::path staging = path;
	staging += std::format(".{}.tmp", staging_id.fetch_add(1, std::memory_order_relaxed));

	{
		std::ofstream out(staging, std::ios::binary | std::ios::trunc);
		out.write(text.data(), static_cast<std::streamsize>(text.size()));
		out.close();
		if (!out) {
			std::filesystem::remove(staging, ec);
			return std::unexpected(std::format("could not write {}", staging.generic_display_string()));
		}
	}

	std::filesystem::rename(staging, path, ec);
	if (ec) {
		const std::string reason = ec.message();
		std::filesystem::remove(staging, ec);
		return std::unexpected(std::format("could not replace {}: {}", path.generic_display_string(), reason));
	}

	return {};
}
