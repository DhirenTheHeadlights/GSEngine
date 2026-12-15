export module gse.tests.fs_retention;

import gse.core;
import gse.fs;
import gse.math;
import gse.process;
import gse.test;
import std;

export namespace gse::tests::fs_retention {
	[[= test::unit{ .tags = "fs_retention" }]]
	auto oldest_entries_past_the_budget_are_removed(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "fs_retention" }]]
	auto newest_entry_survives_a_budget_it_exceeds(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "fs_retention" }]]
	auto filtered_entries_are_left_alone(
		test::context& ctx
	) -> void;
}

namespace gse::tests::fs_retention {
	constexpr std::size_t entry_bytes = 10;

	auto aged_file(
		const std::filesystem::path& path,
		std::chrono::hours age
	) -> void;

	auto three_aged_runs(
		const std::filesystem::path& dir
	) -> void;

	auto any_entry(
		const std::filesystem::directory_entry& entry
	) -> bool;
}

auto gse::tests::fs_retention::aged_file(const std::filesystem::path& path, const std::chrono::hours age) -> void {
	std::error_code ec;
	std::filesystem::create_directories(path.parent_path(), ec);
	{
		std::ofstream out(path, std::ios::binary | std::ios::trunc);
		out << std::string(entry_bytes, 'x');
	}
	std::filesystem::last_write_time(path, std::filesystem::file_time_type::clock::now() - age, ec);
}

auto gse::tests::fs_retention::three_aged_runs(const std::filesystem::path& dir) -> void {
	aged_file(dir / "old", std::chrono::hours(3));
	aged_file(dir / "middle", std::chrono::hours(2));
	aged_file(dir / "new", std::chrono::hours(1));
}

auto gse::tests::fs_retention::any_entry(const std::filesystem::directory_entry&) -> bool {
	return true;
}

auto gse::tests::fs_retention::oldest_entries_past_the_budget_are_removed(test::context& ctx) -> void {
	const std::filesystem::path dir = process::temporary_path("retention_budget", "d");
	const auto _ = make_scope_exit(
		[&dir] {
			std::error_code ec;
			std::filesystem::remove_all(dir, ec);
		}
	);
	three_aged_runs(dir);

	fs::prune_to_budget(dir, bytes(25.0), any_entry);

	std::error_code ec;
	ctx.expect(std::filesystem::exists(dir / "new", ec));
	ctx.expect(std::filesystem::exists(dir / "middle", ec));
	ctx.expect(!std::filesystem::exists(dir / "old", ec));
	ctx.expect_eq(fs::tree_size(dir), byte_count(bytes(20.0)));
}

auto gse::tests::fs_retention::newest_entry_survives_a_budget_it_exceeds(test::context& ctx) -> void {
	const std::filesystem::path dir = process::temporary_path("retention_newest", "d");
	const auto _ = make_scope_exit(
		[&dir] {
			std::error_code ec;
			std::filesystem::remove_all(dir, ec);
		}
	);
	three_aged_runs(dir);

	fs::prune_to_budget(dir, bytes(1.0), any_entry);

	std::error_code ec;
	ctx.expect(std::filesystem::exists(dir / "new", ec));
	ctx.expect(!std::filesystem::exists(dir / "middle", ec));
	ctx.expect(!std::filesystem::exists(dir / "old", ec));
}

auto gse::tests::fs_retention::filtered_entries_are_left_alone(test::context& ctx) -> void {
	const std::filesystem::path dir = process::temporary_path("retention_filter", "d");
	const auto _ = make_scope_exit(
		[&dir] {
			std::error_code ec;
			std::filesystem::remove_all(dir, ec);
		}
	);
	three_aged_runs(dir);
	aged_file(dir / "old.run", std::chrono::hours(5));
	aged_file(dir / "new.run", std::chrono::hours(4));

	fs::prune_to_budget(
		dir,
		bytes(1.0),
		[](const std::filesystem::directory_entry& entry) {
			return entry.path().extension() == ".run";
		}
	);

	std::error_code ec;
	ctx.expect(std::filesystem::exists(dir / "old", ec));
	ctx.expect(std::filesystem::exists(dir / "middle", ec));
	ctx.expect(std::filesystem::exists(dir / "new", ec));
	ctx.expect(std::filesystem::exists(dir / "new.run", ec));
	ctx.expect(!std::filesystem::exists(dir / "old.run", ec));
}
