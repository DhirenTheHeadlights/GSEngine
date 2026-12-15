export module gse.tests.args;

import std;

import gse.math;
import gse.meta;
import gse.test;

export namespace gse::tests::args {
	[[= test::unit{ .tags = "args" }]]
	auto default_values_write_no_words(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "args" }]]
	auto flags_are_spelled_from_member_names(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "args", .isolated = true }]]
	auto written_args_parse_back(
		test::context& ctx
	) -> void;
}

namespace gse::tests::args {
	enum class sample_mode : std::uint8_t {
		idle,
		busy,
	};

	struct sample_group {
		std::string scenario;
		bool quiet = false;
		int repeat = 1;
	};

	struct sample {
		std::string title = "untitled";
		bool create_window = true;
		bool attached = false;
		std::uint32_t worker_threads = 0;
		time exit_after{};
		sample_mode mode = sample_mode::idle;
		std::vector<std::string> setting;
		sample_group bench;
	};
}

auto gse::tests::args::default_values_write_no_words(test::context& ctx) -> void {
	ctx.expect(write_args(sample{}).empty());
}

auto gse::tests::args::flags_are_spelled_from_member_names(test::context& ctx) -> void {
	const std::vector<std::string> words = write_args(sample{
		.create_window = false,
		.attached = true,
		.worker_threads = 6,
		.setting = { "Graphics.backend=dx12" },
		.bench = {
			.scenario = "physics_stress",
			.quiet = true,
		},
	});
	const std::vector<std::string> expected = {
		"--no-create-window",
		"--attached",
		"--worker-threads",
		"6",
		"--setting",
		"Graphics.backend=dx12",
		"--bench-scenario",
		"physics_stress",
		"--bench-quiet",
	};
	ctx.expect_eq(words, expected);
}

auto gse::tests::args::written_args_parse_back(test::context& ctx) -> void {
	const sample written{
		.title = "two words",
		.create_window = false,
		.attached = true,
		.worker_threads = 6,
		.exit_after = seconds(2.5f),
		.mode = sample_mode::busy,
		.setting = { "Graphics.backend=dx12", "Fluid.quality=fast" },
		.bench = {
			.scenario = "physics_stress",
			.quiet = true,
			.repeat = 3,
		},
	};
	const std::vector<std::string> words = write_args(written);
	const sample read = parse_args<sample>(words).config;

	ctx.expect_eq(read.title, written.title);
	ctx.expect_eq(read.create_window, written.create_window);
	ctx.expect_eq(read.attached, written.attached);
	ctx.expect_eq(read.worker_threads, written.worker_threads);
	ctx.expect_eq(read.exit_after, written.exit_after);
	ctx.expect_eq(read.mode, written.mode);
	ctx.expect_eq(read.setting, written.setting);
	ctx.expect_eq(read.bench.scenario, written.bench.scenario);
	ctx.expect_eq(read.bench.quiet, written.bench.quiet);
	ctx.expect_eq(read.bench.repeat, written.bench.repeat);
}
