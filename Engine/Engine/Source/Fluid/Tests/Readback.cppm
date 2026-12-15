export module gse.tests.fluid_readback;

import std;

import gse.fluid;
import gse.gpu;
import gse.test;

export namespace gse::tests::fluid_readback {
	[[= test::unit{ .tags = "fluid" }]]
	auto a_decision_reads_the_same_row_however_far_the_readback_has_run(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "fluid" }]]
	auto one_tick_a_frame_reads_exactly_the_seen_tick(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "fluid" }]]
	auto several_ticks_a_frame_read_the_newest_row_that_arrived(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "fluid" }]]
	auto a_late_readback_falls_back_to_the_newest_older_row(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "fluid" }]]
	auto nothing_is_read_before_the_first_row_arrives(
		test::context& ctx
	) -> void;
}

namespace gse::tests::fluid_readback {
	auto arrived(
		std::uint64_t through
	) -> std::vector<fluid::exchange_row>;

	auto read_tick(
		std::span<const fluid::exchange_row> rows,
		std::uint64_t seen
	) -> std::uint64_t;

	struct framed_read {
		std::uint64_t arrived = 0;
		std::uint64_t seen = 0;
		std::uint64_t read = 0;
	};

	auto read_each_frame(
		std::uint64_t ticks_a_frame,
		std::uint64_t frames
	) -> std::vector<framed_read>;
}

auto gse::tests::fluid_readback::arrived(const std::uint64_t through) -> std::vector<fluid::exchange_row> {
	std::vector<fluid::exchange_row> rows;
	for (std::uint64_t tick = 1; tick <= through; ++tick) {
		rows.push_back({
			.tick = tick,
			.active = tick % 3 == 0,
		});
	}
	return rows;
}

auto gse::tests::fluid_readback::read_tick(const std::span<const fluid::exchange_row> rows, const std::uint64_t seen) -> std::uint64_t {
	const fluid::exchange_row* row = fluid::row_at(rows, seen);
	return row ? row->tick : 0;
}

auto gse::tests::fluid_readback::a_decision_reads_the_same_row_however_far_the_readback_has_run(test::context& ctx) -> void {
	for (std::uint64_t seen = 1; seen <= 12; ++seen) {
		for (std::uint64_t ahead = 0; ahead <= 3; ++ahead) {
			ctx.expect_eq(read_tick(arrived(seen + ahead), seen), seen);
		}
	}
}

auto gse::tests::fluid_readback::read_each_frame(const std::uint64_t ticks_a_frame, const std::uint64_t frames) -> std::vector<framed_read> {
	constexpr std::uint64_t lag = gpu::max_frames_in_flight;
	std::vector<fluid::exchange_row> rows;
	std::vector<framed_read> reads;
	std::uint64_t arrived_through = 0;
	for (std::uint64_t frame = 1; frame <= frames; ++frame) {
		const std::uint64_t ready = frame > lag ? (frame - lag) * ticks_a_frame : 0;
		for (std::uint64_t tick = arrived_through + 1; tick <= ready; ++tick) {
			rows.push_back({ .tick = tick });
		}
		arrived_through = ready;
		const std::uint64_t queued = frame * ticks_a_frame;
		const std::uint64_t seen = queued > lag ? queued - lag : 0;
		fluid::keep_readable(rows, seen);
		reads.push_back({
			.arrived = ready,
			.seen = seen,
			.read = read_tick(rows, seen),
		});
	}
	return reads;
}

auto gse::tests::fluid_readback::one_tick_a_frame_reads_exactly_the_seen_tick(test::context& ctx) -> void {
	for (const framed_read& frame : read_each_frame(1, 16)) {
		if (frame.arrived > 0) {
			ctx.expect_eq(frame.read, frame.seen);
		}
	}
}

auto gse::tests::fluid_readback::several_ticks_a_frame_read_the_newest_row_that_arrived(test::context& ctx) -> void {
	for (const std::uint64_t ticks_a_frame : { std::uint64_t{ 2 }, std::uint64_t{ 4 } }) {
		for (const framed_read& frame : read_each_frame(ticks_a_frame, 16)) {
			if (frame.arrived > 0) {
				ctx.expect_eq(frame.read, frame.arrived);
			}
		}
	}
}

auto gse::tests::fluid_readback::a_late_readback_falls_back_to_the_newest_older_row(test::context& ctx) -> void {
	ctx.expect_eq(read_tick(arrived(7), 9), std::uint64_t{ 7 });
}

auto gse::tests::fluid_readback::nothing_is_read_before_the_first_row_arrives(test::context& ctx) -> void {
	ctx.expect_eq(read_tick(arrived(0), 4), std::uint64_t{ 0 });
	ctx.expect_eq(read_tick(arrived(5), 0), std::uint64_t{ 0 });
}
