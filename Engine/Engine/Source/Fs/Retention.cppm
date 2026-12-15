export module gse.fs:retention;

import gse.config;
import gse.math;
import std;

export namespace gse::fs {
	auto tree_size(
		const std::filesystem::path& path
	) -> byte_count;

	auto available_space(
		const std::filesystem::path& path
	) -> std::optional<byte_count>;

	auto prune_to_budget(
		const std::filesystem::path& dir,
		byte_count budget,
		const config::retention_filter& filter
	) -> void;
}

namespace gse::fs {
	struct aged_entry {
		std::filesystem::file_time_type written;
		byte_count size;
		std::filesystem::path path;
	};
}

auto gse::fs::tree_size(const std::filesystem::path& path) -> byte_count {
	std::error_code ec;
	if (std::filesystem::is_regular_file(path, ec)) {
		const std::uintmax_t size = std::filesystem::file_size(path, ec);
		if (ec) {
			return {};
		}
		return bytes(static_cast<double>(size));
	}

	byte_count total{};
	for (const std::filesystem::directory_entry& entry : std::filesystem::recursive_directory_iterator(path, ec)) {
		if (!entry.is_regular_file(ec)) {
			continue;
		}
		if (const std::uintmax_t size = entry.file_size(ec); !ec) {
			total += bytes(static_cast<double>(size));
		}
	}
	return total;
}

auto gse::fs::available_space(const std::filesystem::path& path) -> std::optional<byte_count> {
	std::error_code ec;
	std::filesystem::path existing = path;
	while (!std::filesystem::exists(existing, ec) && existing.has_relative_path()) {
		existing = existing.parent_path();
	}

	const std::filesystem::space_info info = std::filesystem::space(existing, ec);
	if (ec) {
		return std::nullopt;
	}
	return bytes(static_cast<double>(info.available));
}

auto gse::fs::prune_to_budget(const std::filesystem::path& dir, const byte_count budget, const config::retention_filter& filter) -> void {
	std::error_code ec;
	std::vector<aged_entry> existing;
	for (const auto& entry : std::filesystem::directory_iterator(dir, ec)) {
		if (filter(entry)) {
			existing.push_back({
				.written = entry.last_write_time(ec),
				.size = tree_size(entry.path()),
				.path = entry.path(),
			});
		}
	}

	std::ranges::sort(existing, std::ranges::greater{}, &aged_entry::written);

	byte_count kept = existing.empty() ? byte_count{} : existing.front().size;
	bool over = false;
	for (const aged_entry& entry : existing | std::views::drop(1)) {
		kept += entry.size;
		over = over || kept > budget;
		if (over) {
			std::filesystem::remove_all(entry.path, ec);
		}
	}
}
