export module gse.tests.os_process;

import gse.core;
import gse.os;
import gse.process;
import gse.test;
import std;

export namespace gse::tests::os_process {
	[[= test::unit{ .tags = "os_process" }]]
	auto a_held_file_lock_refuses_a_second_and_is_granted_after_release(
		test::context& ctx
	) -> void;
}

auto gse::tests::os_process::a_held_file_lock_refuses_a_second_and_is_granted_after_release(test::context& ctx) -> void {
	const std::filesystem::path path = process::temporary_path("file_lock", "lock");
	const auto _ = make_scope_exit(
		[&path] {
			std::error_code ec;
			std::filesystem::remove(path, ec);
		}
	);

	std::optional<os::unique_handle> held = os::try_lock_file(path);
	ctx.expect(held.has_value());
	ctx.expect(!os::try_lock_file(path).has_value());

	held.reset();
	ctx.expect(os::try_lock_file(path).has_value());
}
