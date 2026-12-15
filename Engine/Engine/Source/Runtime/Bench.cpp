module gse.runtime:bench_impl;

import gse.audio;
import gse.concurrency;
import gse.config;
import gse.containers;
import gse.core;
import gse.diag;
import gse.ecs;
import gse.fluid;
import gse.fs;
import gse.log;
import gse.math;
import gse.os;
import gse.physics;
import gse.scenario;
import gse.test;
import gse.time;
import gse.weather;
import std;

import :bench;
import :engine;
import :scene;
import :state_dump;
import :world_system;

namespace gse {
	constexpr int bench_settle_frame_limit = 6000;
	constexpr time bench_content_hold_limit = seconds(120.f);
	constexpr int state_digest_lead_frames = 8;

	auto world_body_order(
		std::span<const id> owners
	) -> std::vector<std::size_t>;

	auto bench_run_dir(
		const bench_config& config
	) -> std::filesystem::path;

	auto start_trace_sinks(
		const bench_config& config,
		engine& e
	) -> void;

	constexpr std::size_t bench_runs_kept = 20;

	struct bench_file {
		std::filesystem::file_time_type written;
		byte_count size;
	};

	auto expiring_bench_file(
		const std::filesystem::directory_entry& entry
	) -> bool;

	auto prune_bench_runs(
		const std::filesystem::path& run_dir
	) -> void;

	auto prune_bench_root(
		const std::filesystem::path& root
	) -> void;

	auto prune_scenario_stills() -> void;

	auto prune_run_artefacts(
		const std::filesystem::path& run_dir
	) -> void;

	auto require_free_space(
		const std::filesystem::path& run_dir,
		std::string_view moment,
		bench_state& state
	) -> void;

	auto compare_against_baseline(
		const bench_config& config,
		const std::filesystem::path& run_dir,
		std::string_view stamp,
		const profile::run_summary& summary,
		const std::filesystem::path& profile_path
	) -> bool;

	auto report_scenario_failure(
		const test::failure& f
	) -> void;

	auto report_state_digests(
		registry& reg,
		bench_state& state
	) -> void;
}

auto gse::world_populated(registry& reg) -> bool {
	return !reg.owner_ids<physics::transform_component>().empty();
}

auto gse::content_holds(registry& reg) -> std::vector<std::string> {
	const auto owners = reg.owner_ids<content_loading>();
	const auto holds = reg.components<content_loading>();
	std::vector<std::string> named;
	for (const std::size_t index : world_body_order(owners)) {
		named.push_back(std::format("{} held by {}", owners[index], holds[index].holder));
	}
	return named;
}

auto gse::world_body_order(const std::span<const id> owners) -> std::vector<std::size_t> {
	std::vector<std::size_t> order(owners.size());
	std::ranges::iota(order, std::size_t{ 0 });
	std::ranges::sort(
		order,
		[owners](const std::size_t a, const std::size_t b) {
			return owners[a].number() < owners[b].number();
		}
	);
	return order;
}

auto gse::world_state_hash(registry& reg) -> std::uint64_t {
	const auto owners = reg.owner_ids<physics::transform_component>();
	const auto transforms = reg.components<physics::transform_component>();

	const auto order = world_body_order(owners);

	std::ostringstream buffer;
	binary_writer writer(buffer);

	for (const std::size_t index : order) {
		const id owner = owners[index];
		const auto* motion = reg.try_component<physics::motion_component>(owner);
		if (!motion) {
			continue;
		}
		const std::uint64_t number = owner.number();
		writer & number;
		writer & transforms[index];
		writer & *motion;
	}

	const auto digest_owners = reg.owner_ids<state_digest>();
	const auto digests = reg.components<state_digest>();
	for (const std::size_t index : world_body_order(digest_owners)) {
		const std::uint64_t number = digest_owners[index].number();
		writer & number;
		writer & digests[index].value;
		writer & digests[index].step;
	}

	return stable_id(buffer.view());
}

auto gse::write_state_frame(registry& reg, std::ostream& out, const std::uint32_t frame) -> void {
	const auto owners = reg.owner_ids<physics::transform_component>();
	const auto transforms = reg.components<physics::transform_component>();

	const auto order = world_body_order(owners);

	binary_writer writer(out);

	for (const std::size_t index : order) {
		const id owner = owners[index];
		const auto* motion = reg.try_component<physics::motion_component>(owner);
		if (!motion) {
			continue;
		}
		state_dump_record record{
			.owner = owner.number(),
			.frame = frame,
			.position = transforms[index].position,
			.velocity = motion->current_velocity,
			.orientation = transforms[index].orientation,
			.angular_velocity = motion->angular_velocity,
		};
		writer & record;
	}
}

auto gse::bench_world_ready(const bench_config& config, engine& e) -> bool {
	return e.all_settled() && (config.scene.empty() || world_populated(e.registry())) && e.registry().owner_ids<content_loading>().empty();
}

auto gse::report_scenario_failure(const test::failure& f) -> void {
	log::println(
		log::level::error,
		log::category::general,
		"bench: scenario expectation failed at {}:{}: {}",
		f.location.file_name(),
		f.location.line(),
		f.message
	);
}

auto gse::report_state_digests(registry& reg, bench_state& state) -> void {
	const auto digest_owners = reg.owner_ids<state_digest>();
	const auto digests = reg.components<state_digest>();
	for (const std::size_t index : world_body_order(digest_owners)) {
		const id owner = digest_owners[index];
		const auto& digest = digests[index];
		if (!digest.taken) {
			log::println(
				log::level::error,
				log::category::general,
				"bench: owner {} produced no state digest, so the world-state hash does not cover it",
				owner.number()
			);
			state.failures.push_back(
				std::format("owner {} produced no state digest", owner.number())
			);
			continue;
		}
		log::println(
			log::category::general,
			"bench: owner {} digest {:#018x} at step {}",
			owner.number(),
			digest.value,
			digest.step
		);
	}
}

auto gse::drive_scenario(const bench_config& config, bench_state& state, engine& e) -> void {
	if (!config.scenario_body) {
		return;
	}

	if (!state.scenario_ctx) {
		state.scenario_ctx.emplace(
			e.make_channel_writer(),
			&state.gate,
			&e.registry(),
			&report_scenario_failure
		);
		state.scenario_task = config.scenario_body(*state.scenario_ctx);
		state.scenario_task.start();
		return;
	}

	state.scenario_ctx->advance_frame();

	if (!state.gate.armed) {
		return;
	}

	if (state.gate.until_settled) {
		if (!bench_world_ready(config, e)) {
			return;
		}
	}
	else {
		if (state.gate.frames_remaining > 0) {
			--state.gate.frames_remaining;
		}
		if (state.gate.frames_remaining > 0) {
			return;
		}
	}

	state.gate.armed = false;
	if (!async::resume_checked(state.gate.resume)) {
		log::println(
			log::level::error,
			log::category::general,
			"bench: the scenario coroutine frame went stale; the rest of the scripted workload will not run"
		);
		state.failures.emplace_back("the scenario coroutine frame went stale");
	}
}

auto gse::bench_run_dir(const bench_config& config) -> std::filesystem::path {
	const std::string stem = config.scenario.empty() ? std::format("{}_bench", config::executable_stem()) : config.scenario;
	return config::profile_dir() / "bench" / stem;
}

auto gse::prune_bench_runs(const std::filesystem::path& run_dir) -> void {
	const auto is_summary = [](const std::filesystem::directory_entry& entry) {
		std::error_code ec;
		const std::string name = entry.path().filename().native_encoded_string();
		return entry.is_regular_file(ec) && name.ends_with(".txt") && !name.ends_with(".diff.txt");
	};

	std::error_code ec;
	std::vector<std::filesystem::file_time_type> summaries;
	for (const auto& entry : std::filesystem::directory_iterator(run_dir, ec)) {
		if (is_summary(entry)) {
			summaries.push_back(entry.last_write_time(ec));
		}
	}
	if (summaries.size() <= bench_runs_kept) {
		return;
	}

	std::ranges::nth_element(
		summaries,
		summaries.begin() + bench_runs_kept,
		std::ranges::greater{}
	);
	config::prune_older_than(run_dir, summaries[bench_runs_kept], expiring_bench_file);
}

auto gse::expiring_bench_file(const std::filesystem::directory_entry& entry) -> bool {
	std::error_code ec;
	return entry.is_regular_file(ec) && entry.path().filename() != "baseline.gsprof";
}

auto gse::prune_bench_root(const std::filesystem::path& root) -> void {
	const byte_count budget = gibibytes(16.0);

	std::error_code ec;
	std::vector<std::filesystem::path> scenario_dirs;
	std::vector<bench_file> files;
	for (const auto& scenario_dir : std::filesystem::directory_iterator(root, ec)) {
		if (!scenario_dir.is_directory(ec)) {
			continue;
		}
		scenario_dirs.push_back(scenario_dir.path());
		for (const auto& entry : std::filesystem::directory_iterator(scenario_dir.path(), ec)) {
			if (expiring_bench_file(entry)) {
				files.push_back({
					.written = entry.last_write_time(ec),
					.size = fs::tree_size(entry.path()),
				});
			}
		}
	}
	if (files.empty()) {
		return;
	}

	std::ranges::sort(files, std::ranges::greater{}, &bench_file::written);

	byte_count kept = files.front().size;
	const auto first_over = std::ranges::find_if(
		files.begin() + 1,
		files.end(),
		[&kept, budget](const bench_file& file) {
			kept += file.size;
			return kept > budget;
		}
	);
	if (first_over == files.end()) {
		return;
	}

	const std::filesystem::file_time_type cutoff = std::prev(first_over)->written;
	for (const std::filesystem::path& scenario_dir : scenario_dirs) {
		config::prune_older_than(scenario_dir, cutoff, expiring_bench_file);
		if (std::filesystem::is_empty(scenario_dir, ec)) {
			std::filesystem::remove(scenario_dir, ec);
		}
	}
}

auto gse::prune_scenario_stills() -> void {
	const byte_count budget = gibibytes(4.0);
	fs::prune_to_budget(
		config::screenshots_dir(),
		budget,
		[](const std::filesystem::directory_entry& entry) {
			std::error_code ec;
			return entry.is_directory(ec);
		}
	);
}

auto gse::prune_run_artefacts(const std::filesystem::path& run_dir) -> void {
	const std::filesystem::path root = run_dir.parent_path();
	std::error_code ec;
	std::filesystem::create_directories(root, ec);
	const std::optional<os::unique_handle> claim = os::try_lock_file(root / "retention.lock");
	if (!claim) {
		log::println(
			log::category::general,
			"bench: another process is pruning run artefacts; this run leaves retention to it"
		);
		return;
	}

	prune_bench_runs(run_dir);
	prune_bench_root(root);
	prune_scenario_stills();
}

auto gse::require_free_space(const std::filesystem::path& run_dir, const std::string_view moment, bench_state& state) -> void {
	const byte_count floor = gibibytes(1.0);
	const std::optional<byte_count> free = fs::available_space(run_dir);
	if (!free || *free >= floor) {
		return;
	}

	log::println(
		log::level::error,
		log::category::general,
		"bench: {:.1f:MiB} free on the volume holding {} at the {} of the run, under the {:.1f:MiB} a run needs to write its artefacts whole",
		*free,
		run_dir.display_string(),
		moment,
		floor
	);
	state.failures.push_back(
		std::format(
			"only {:.1f:MiB} of disk was free at the {} of the run, so its traces and stills may be empty",
			*free,
			moment
		)
	);
}

auto gse::compare_against_baseline(const bench_config& config, const std::filesystem::path& run_dir, const std::string_view stamp, const profile::run_summary& summary, const std::filesystem::path& profile_path) -> bool {
	const std::filesystem::path baseline_path = run_dir / "baseline.gsprof";

	if (config.update_baseline) {
		std::error_code ec;
		std::filesystem::copy_file(
			profile_path,
			baseline_path,
			std::filesystem::copy_options::overwrite_existing,
			ec
		);
		if (ec) {
			log::println(
				log::level::error,
				log::category::general,
				"bench: could not record the baseline at {}: {}",
				baseline_path.display_string(),
				ec.message()
			);
		}
		else {
			log::println(
				log::category::general,
				"bench: recorded this run as the baseline at {}",
				baseline_path.display_string()
			);
		}
		return false;
	}

	if (!std::filesystem::exists(baseline_path)) {
		log::println(
			log::category::general,
			"bench: no baseline at {}; rerun with --engine-bench-update-baseline to record this run as one",
			baseline_path.display_string()
		);
		return false;
	}

	const auto baseline_file = profile::load_report(baseline_path);
	if (!baseline_file) {
		log::println(
			log::level::error,
			log::category::general,
			"bench: the baseline at {} could not be read, so this run was not compared",
			baseline_path.display_string()
		);
		return false;
	}

	const profile::run_summary baseline = profile::summarize(*baseline_file);
	const profile::run_diff diff = profile::diff_summaries(
		baseline,
		summary,
		config.regression_threshold
	);
	const std::filesystem::path diff_path = run_dir / std::format("{}.diff.txt", stamp);
	profile::write_diff(diff, diff_path);

	log::println(
		diff.regressed ? log::level::error : log::level::info,
		log::category::general,
		"bench: frame p50 {:.3f:ms} -> {:.3f:ms} ({:.3f}x against a {:.3f}x threshold), p95 {:.3f:ms} -> {:.3f:ms} ({:.3f}x); {} — see {}",
		diff.baseline_frame_p50,
		diff.current_frame_p50,
		diff.frame_p50_ratio,
		diff.threshold,
		diff.baseline_frame_p95,
		diff.current_frame_p95,
		diff.frame_p95_ratio,
		diff.regressed ? "REGRESSED" : "within threshold",
		diff_path.display_string()
	);

	return diff.regressed;
}

auto gse::begin_bench(const bench_config& config) -> void {
	if (config.pacing != scenario::pacing::wall_clock) {
		system_clock::set_fixed_step_override(0);
	}
	profile::set_enabled(true);
	profile::set_frame_recording(true);
	profile::set_recording_capacity(static_cast<std::size_t>(std::max(config.frames, 1)));

	log::println(
		log::category::general,
		"bench: {} pacing, {} warmup frames then {} measured frames",
		config.pacing,
		config.warmup_frames,
		config.frames
	);

	if (!config.scenario.empty() && !config.scenario_body) {
		log::println(
			log::level::error,
			log::category::general,
			"bench: scenario '{}' was named but no body was resolved for it; the application owns that lookup, so this run measures an unscripted world",
			config.scenario
		);
	}
}

auto gse::start_trace_sinks(const bench_config& config, engine& e) -> void {
	const std::filesystem::path run_dir = bench_run_dir(config);
	const std::string stamp = system_clock::timestamp_filename();
	e.make_channel_writer().push<weather::trace_sink_request>({
		.stem = run_dir / std::format("{}.weather", stamp),
	});
	e.make_channel_writer().push<fluid::trace_sink_request>({
		.stem = run_dir / std::format("{}.{}.fluid", stamp, log::active_file().stem().display_string()),
	});
}

auto gse::step_bench(const bench_config& config, bench_state& state, engine& e) -> bool {
	drive_scenario(config, state, e);

	switch (state.phase.state()) {
		case bench_phase::awaiting_scene:
		case bench_phase::settling: {
			if (state.phase.state() == bench_phase::awaiting_scene) {
				if (config.scene.empty()) {
					state.phase.enter(bench_phase::settling);
				}
				else if (const auto scene_id = find_or_generate_id(config.scene); find_scene(e.world(), scene_id)) {
					activate_scene(e.world(), scene_id);
					log::println(
						log::category::general,
						"bench: requested scene '{}'",
						config.scene
					);
					state.phase.enter(bench_phase::settling);
				}
				if (state.phase.state() == bench_phase::settling && config.pacing != scenario::pacing::wall_clock) {
					start_trace_sinks(config, e);
				}
			}

			if (bench_world_ready(config, e)) {
				if (state.held) {
					log::println(
						log::category::general,
						"bench: content held the world for {:.1f:ms} of wall time before it was ready",
						state.held->elapsed<double>()
					);
				}
				state.phase.enter(bench_phase::warmup);
				state.frames_in_phase = 0;
				const std::filesystem::path run_dir = bench_run_dir(config);
				prune_run_artefacts(run_dir);
				require_free_space(run_dir, "start", state);
				if (config.pacing != scenario::pacing::wall_clock) {
					system_clock::set_fixed_step_override(1);
					const std::string stamp = system_clock::timestamp_filename();
					if (config.record_audio) {
						e.make_channel_writer().push<audio::offline_sink_request>({
							.path = run_dir / std::format("{}.wav", stamp),
						});
					}
				}
				break;
			}

			if (!e.registry().owner_ids<content_loading>().empty()) {
				if (!state.held) {
					state.held.emplace();
				}
				if (state.held->elapsed() < bench_content_hold_limit) {
					break;
				}
				const std::vector<std::string> holds = content_holds(e.registry());
				log::println(
					log::level::error,
					log::category::general,
					"bench: content was still loading after {::s} of wall time ({}); aborting without a measurement",
					bench_content_hold_limit,
					holds
				);
				state.failures.push_back(
					std::format(
						"the world never became ready: content was still loading after {::s} ({})",
						bench_content_hold_limit,
						holds
					)
				);
				state.phase.enter(bench_phase::done);
				return true;
			}

			if (++state.frames_in_phase >= bench_settle_frame_limit) {
				log::println(
					log::level::error,
					log::category::general,
					"bench: world never became ready within {} frames (phase {}, scene '{}' registered={} populated={} settled={}); aborting without a measurement",
					bench_settle_frame_limit,
					state.phase.state(),
					config.scene,
					config.scene.empty() || find_scene(e.world(), find_or_generate_id(config.scene)) != nullptr,
					world_populated(e.registry()),
					e.all_settled()
				);
				state.failures.push_back(
					std::format(
						"the world never became ready within {} frames",
						bench_settle_frame_limit
					)
				);
				state.phase.enter(bench_phase::done);
				return true;
			}
			break;
		}
		case bench_phase::warmup: {
			if (++state.frames_in_phase >= config.warmup_frames) {
				profile::reset();
				state.phase.enter(bench_phase::measuring);
				state.frames_in_phase = 0;
				if (!config.state_dump_out.empty()) {
					state.state_dump.open(
						config.state_dump_out,
						std::ios::binary | std::ios::trunc
					);
					if (state.state_dump) {
						binary_writer _(state.state_dump, state_dump_magic, state_dump_version);
						log::println(
							log::category::general,
							"bench: recording per-frame world state to {}",
							config.state_dump_out
						);
					}
					else {
						log::println(
							log::level::error,
							log::category::general,
							"bench: could not open {} for the state dump; this run records timings only",
							config.state_dump_out
						);
					}
				}
			}
			break;
		}
		case bench_phase::measuring: {
			if (state.state_dump.is_open()) {
				write_state_frame(
					e.registry(),
					state.state_dump,
					static_cast<std::uint32_t>(state.frames_in_phase)
				);
			}
			if (state.frames_in_phase == std::max(config.frames - state_digest_lead_frames, 0)) {
				e.make_channel_writer().push(state_digest_request{});
			}
			if (++state.frames_in_phase >= config.frames) {
				state.phase.enter(bench_phase::done);
				state.state_dump.close();
				finish_bench(config, state, e);
				return true;
			}
			break;
		}
		case bench_phase::done: {
			break;
		}
	}

	return false;
}

auto gse::finish_bench(const bench_config& config, bench_state& state, engine& e) -> void {
	if (config.scenario_body && !state.scenario_task.done()) {
		log::println(
			log::level::warning,
			log::category::general,
			"bench: the frame budget expired while the scenario was still running, so part of the scripted workload never happened"
		);
	}

	const std::filesystem::path run_dir = bench_run_dir(config);
	const std::string stamp = system_clock::timestamp_filename();
	const std::filesystem::path profile_path = config.profile_out.empty() ? run_dir / std::format("{}.gsprof", stamp) : std::filesystem::path(config.profile_out);
	const std::filesystem::path summary_path = config.summary_out.empty() ? run_dir / std::format("{}.txt", stamp) : std::filesystem::path(config.summary_out);

	const profile::report_file file = profile::build_report_file();
	const profile::run_summary summary = profile::summarize(file);
	profile::write_summary(summary, summary_path);
	if (std::ofstream label(summary_path, std::ios::binary | std::ios::app); label) {
		label << std::format("quiet: {}\n", config.quiet ? "yes" : "no");
	}
	profile::dump_report(profile_path);
	require_free_space(run_dir, "end", state);
	if (compare_against_baseline(config, run_dir, stamp, summary, profile_path)) {
		state.failures.emplace_back("the frame time regressed against the recorded baseline");
	}

	if (state.scenario_ctx) {
		for (const test::failure& f : state.scenario_ctx->failures()) {
			state.failures.push_back(
				std::format("{}:{}: {}", f.location.file_name(), f.location.line(), f.message)
			);
		}
	}

	report_state_digests(e.registry(), state);

	if (summary.frames == 0) {
		log::println(
			log::level::error,
			log::category::general,
			"bench: {} frames were recorded, so every percentile below is zero by absence rather than by measurement; the world-state hash is still valid but no timing from this run is",
			summary.frames
		);
		state.failures.emplace_back("no frame was measured, so this run produced no timing");
	}

	log::println(
		log::category::general,
		"bench: {} frames measured, p50 {:.3f:ms} p95 {:.3f:ms} p99 {:.3f:ms}, world-state hash {:#018x}, quiet {}",
		summary.frames,
		summary.frame_p50,
		summary.frame_p95,
		summary.frame_p99,
		world_state_hash(e.registry()),
		config.quiet ? "yes" : "no"
	);
	log::println(
		log::category::general,
		"bench: wrote {} and {}",
		profile_path.display_string(),
		summary_path.display_string()
	);
}

auto gse::bench_exit_code(const bench_state& state) -> int {
	if (state.phase.state() != bench_phase::done) {
		log::println(
			log::level::error,
			log::category::general,
			"bench: the run ended during the {} phase, so it measured nothing, ran no expectation and compared against no baseline",
			state.phase.state()
		);
		return 1;
	}

	if (state.failures.empty()) {
		log::println(log::category::general, "bench: PASSED");
		return 0;
	}

	log::println(
		log::level::error,
		log::category::general,
		"bench: FAILED, {} reason(s):",
		state.failures.size()
	);
	for (const std::string& reason : state.failures) {
		log::println(log::level::error, log::category::general, "bench:   {}", reason);
	}
	return 1;
}
