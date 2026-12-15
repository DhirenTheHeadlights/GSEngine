export module gse.tests.watchdog;

import gse.core;
import gse.diag;
import gse.math;
import gse.test;
import std;

export namespace gse::tests::watchdog {
	[[= test::unit{ .tags = "watchdog" }]]
	auto first_stall_reports_with_stacks(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "watchdog" }]]
	auto pulses_double_within_an_episode(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "watchdog" }]]
	auto recurring_stall_is_suppressed_until_the_cooldown_expires(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "watchdog" }]]
	auto cooldown_doubles_and_caps(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "watchdog" }]]
	auto hang_escapes_the_cooldown(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "watchdog" }]]
	auto sections_do_not_share_a_cooldown(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "watchdog" }]]
	auto suppressed_episodes_are_carried_into_the_next_report(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "watchdog" }]]
	auto quiet_section_forgets_its_cooldown(
		test::context& ctx
	) -> void;
}

namespace gse::tests::watchdog {
	auto stalled(
		gse::watchdog::stall_tracker& tracker,
		id section,
		time elapsed,
		time now
	) -> gse::watchdog::stall_report;

	auto progressed(
		gse::watchdog::stall_tracker& tracker,
		id section,
		time now
	) -> void;
}

auto gse::tests::watchdog::stalled(gse::watchdog::stall_tracker& tracker, const id section, const time elapsed, const time now) -> gse::watchdog::stall_report {
	const time budget = seconds(3.f);
	return tracker.observe(section, budget, elapsed, now);
}

auto gse::tests::watchdog::progressed(gse::watchdog::stall_tracker& tracker, const id section, const time now) -> void {
	const time budget = seconds(3.f);
	tracker.observe(section, budget, time{}, now);
}

auto gse::tests::watchdog::first_stall_reports_with_stacks(test::context& ctx) -> void {
	using gse::watchdog::stall_verdict;
	gse::watchdog::stall_tracker tracker;
	const id section = generate_id("tests.watchdog.first");

	ctx.expect_eq(
		stalled(tracker, section, seconds(2.9f), seconds(9.9f)).verdict,
		stall_verdict::quiet
	);
	const auto first = stalled(tracker, section, seconds(3.1f), seconds(10.f));
	ctx.expect_eq(first.verdict, stall_verdict::report_with_stacks);
	ctx.expect_eq(first.pulse, 1);
	ctx.expect_eq(first.suppressed, std::size_t{ 0 });
}

auto gse::tests::watchdog::pulses_double_within_an_episode(test::context& ctx) -> void {
	using gse::watchdog::stall_verdict;
	gse::watchdog::stall_tracker tracker;
	const id section = generate_id("tests.watchdog.pulses");

	ctx.expect_eq(
		stalled(tracker, section, seconds(3.1f), seconds(10.f)).verdict,
		stall_verdict::report_with_stacks
	);
	ctx.expect_eq(
		stalled(tracker, section, seconds(5.f), seconds(12.f)).verdict,
		stall_verdict::quiet
	);
	const auto second = stalled(tracker, section, seconds(6.1f), seconds(13.f));
	ctx.expect_eq(second.verdict, stall_verdict::report);
	ctx.expect_eq(second.pulse, 2);
	ctx.expect_eq(
		stalled(tracker, section, seconds(9.f), seconds(16.f)).verdict,
		stall_verdict::quiet
	);
	const auto third = stalled(tracker, section, seconds(12.1f), seconds(19.f));
	ctx.expect_eq(third.verdict, stall_verdict::report);
	ctx.expect_eq(third.pulse, 3);
}

auto gse::tests::watchdog::recurring_stall_is_suppressed_until_the_cooldown_expires(test::context& ctx) -> void {
	using gse::watchdog::stall_verdict;
	gse::watchdog::stall_tracker tracker;
	const id section = generate_id("tests.watchdog.recurring");

	ctx.expect_eq(
		stalled(tracker, section, seconds(3.3f), seconds(10.f)).verdict,
		stall_verdict::report_with_stacks
	);
	for (const float at : { 14.f, 18.f, 22.f, 26.f, 30.f, 34.f, 38.f }) {
		progressed(tracker, section, seconds(at - 1.f));
		ctx.expect_eq(
			stalled(tracker, section, seconds(3.3f), seconds(at)).verdict,
			stall_verdict::suppressed
		);
	}
	progressed(tracker, section, seconds(41.f));
	ctx.expect_eq(
		stalled(tracker, section, seconds(3.3f), seconds(42.f)).verdict,
		stall_verdict::report_with_stacks
	);
}

auto gse::tests::watchdog::cooldown_doubles_and_caps(test::context& ctx) -> void {
	using gse::watchdog::stall_verdict;
	gse::watchdog::stall_tracker tracker;
	const id section = generate_id("tests.watchdog.backoff");
	const time period = seconds(7.f);

	std::vector<time> captures;
	for (int tick = 0; tick < 300; ++tick) {
		const time now = period * static_cast<float>(tick);
		if (stalled(tracker, section, seconds(3.3f), now).verdict == stall_verdict::report_with_stacks) {
			captures.push_back(now);
		}
		progressed(tracker, section, now + seconds(1.f));
	}

	const std::array expected{
		seconds(30.f),
		seconds(60.f),
		seconds(120.f),
		seconds(240.f),
		seconds(480.f),
		seconds(480.f),
	};
	ctx.expect(captures.size() > expected.size());
	for (std::size_t index = 0; index < expected.size() && index + 1 < captures.size(); ++index) {
		const time gap = captures[index + 1] - captures[index];
		ctx.expect(gap >= expected[index]);
		ctx.expect(gap < expected[index] + period);
	}
}

auto gse::tests::watchdog::hang_escapes_the_cooldown(test::context& ctx) -> void {
	using gse::watchdog::stall_verdict;
	gse::watchdog::stall_tracker tracker;
	const id section = generate_id("tests.watchdog.escape");

	ctx.expect_eq(
		stalled(tracker, section, seconds(3.1f), seconds(10.f)).verdict,
		stall_verdict::report_with_stacks
	);
	progressed(tracker, section, seconds(11.f));
	ctx.expect_eq(
		stalled(tracker, section, seconds(3.1f), seconds(14.1f)).verdict,
		stall_verdict::suppressed
	);
	const auto escaped = stalled(tracker, section, seconds(6.1f), seconds(17.1f));
	ctx.expect_eq(escaped.verdict, stall_verdict::report_with_stacks);
	ctx.expect_eq(escaped.pulse, 2);
	ctx.expect_eq(escaped.suppressed, std::size_t{ 0 });
	const auto later = stalled(tracker, section, seconds(12.1f), seconds(23.1f));
	ctx.expect_eq(later.verdict, stall_verdict::report);
	ctx.expect_eq(later.pulse, 3);
}

auto gse::tests::watchdog::sections_do_not_share_a_cooldown(test::context& ctx) -> void {
	using gse::watchdog::stall_verdict;
	gse::watchdog::stall_tracker tracker;
	const id boot = generate_id("tests.watchdog.boot");
	const id update = generate_id("tests.watchdog.update");

	ctx.expect_eq(
		stalled(tracker, boot, seconds(3.1f), seconds(10.f)).verdict,
		stall_verdict::report_with_stacks
	);
	progressed(tracker, boot, seconds(11.f));
	ctx.expect_eq(
		stalled(tracker, update, seconds(3.1f), seconds(14.1f)).verdict,
		stall_verdict::report_with_stacks
	);
	progressed(tracker, update, seconds(15.f));
	ctx.expect_eq(
		stalled(tracker, boot, seconds(3.1f), seconds(18.1f)).verdict,
		stall_verdict::suppressed
	);
}

auto gse::tests::watchdog::suppressed_episodes_are_carried_into_the_next_report(test::context& ctx) -> void {
	using gse::watchdog::stall_verdict;
	gse::watchdog::stall_tracker tracker;
	const id section = generate_id("tests.watchdog.carried");
	const time worst = seconds(3.5f);

	stalled(tracker, section, seconds(3.1f), seconds(10.f));
	progressed(tracker, section, seconds(11.f));
	stalled(tracker, section, seconds(3.2f), seconds(15.f));
	progressed(tracker, section, seconds(16.f));
	stalled(tracker, section, seconds(3.2f), seconds(20.f));
	stalled(tracker, section, worst, seconds(20.3f));
	progressed(tracker, section, seconds(21.f));
	stalled(tracker, section, seconds(3.3f), seconds(25.f));
	progressed(tracker, section, seconds(26.f));

	const auto report = stalled(tracker, section, seconds(3.1f), seconds(41.f));
	ctx.expect_eq(report.verdict, stall_verdict::report_with_stacks);
	ctx.expect_eq(report.suppressed, std::size_t{ 3 });
	ctx.expect_eq(report.worst_suppressed, worst);

	progressed(tracker, section, seconds(42.f));
	stalled(tracker, section, seconds(3.2f), seconds(50.f));
	progressed(tracker, section, seconds(51.f));
	const auto next = stalled(tracker, section, seconds(3.1f), seconds(102.f));
	ctx.expect_eq(next.verdict, stall_verdict::report_with_stacks);
	ctx.expect_eq(next.suppressed, std::size_t{ 1 });
}

auto gse::tests::watchdog::quiet_section_forgets_its_cooldown(test::context& ctx) -> void {
	using gse::watchdog::stall_verdict;
	gse::watchdog::stall_tracker tracker;
	const id section = generate_id("tests.watchdog.forgets");

	stalled(tracker, section, seconds(3.1f), seconds(10.f));
	progressed(tracker, section, seconds(11.f));
	stalled(tracker, section, seconds(3.1f), seconds(41.f));
	progressed(tracker, section, seconds(42.f));

	ctx.expect_eq(
		stalled(tracker, section, seconds(3.1f), seconds(110.f)).verdict,
		stall_verdict::report_with_stacks
	);
	progressed(tracker, section, seconds(111.f));
	ctx.expect_eq(
		stalled(tracker, section, seconds(3.1f), seconds(125.f)).verdict,
		stall_verdict::suppressed
	);
	progressed(tracker, section, seconds(126.f));
	ctx.expect_eq(
		stalled(tracker, section, seconds(3.1f), seconds(141.f)).verdict,
		stall_verdict::report_with_stacks
	);
}
