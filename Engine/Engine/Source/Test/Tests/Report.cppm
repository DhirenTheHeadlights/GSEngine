export module gse.tests.report;

import std;

import gse.test;

export namespace gse::tests::report {
	[[= test::unit{ .tags = "report" }]]
	auto a_report_carries_counts_and_names(
		test::context& ctx
	) -> void;
}

auto gse::tests::report::a_report_carries_counts_and_names(test::context& ctx) -> void {
	const test::tally counts{
		.passed = 3,
		.failed = { "first_failure", "second_failure" },
		.skipped = { "needs_a_device" },
	};
	const std::string expected =
		"passed 3\n"
		"failed 2\n"
		"skipped 1\n"
		"failed_test first_failure\n"
		"failed_test second_failure\n"
		"skipped_test needs_a_device\n";
	ctx.expect_eq(test::report_text(counts), expected);
}
