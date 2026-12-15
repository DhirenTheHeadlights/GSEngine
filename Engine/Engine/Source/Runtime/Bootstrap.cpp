module gse.runtime:bootstrap_impl;

import gse.assert;
import gse.concurrency;
import gse.config;
import gse.containers;
import gse.core;
import gse.diag;
import gse.ecs;
import gse.gpu;
import gse.introspection;
import gse.log;
import gse.math;
import gse.network;
import gse.os;
import gse.scenario;
import gse.stacktrace;
import gse.time;
import std;

import :attached_link;
import :bench;
import :bootstrap;
import :engine;
import :frame_pacing;

namespace gse {
	std::atomic<bool> should_shutdown = false;
}

auto gse::shutdown() -> void {
	should_shutdown.store(true, std::memory_order_release);
}

auto gse::start(app_setup_fn setup, const engine_config& config) -> int {
	install_crash_handlers();
	enable_dpi_awareness();

	std::set_terminate(
		[] {
			const auto stack = capture_stacktrace(1);
			log::println(
				log::level::error,
				log::category::general,
				"std::terminate called\nStack:\n{}",
				stack
			);
			log::flush();
			report_crash("std::terminate", stack);
			fatal_exit(3);
		}
	);

	if (config.supervised) {
		if (const std::optional<int> code = app::become_supervisor()) {
			return *code;
		}
	}

	if (config.bake_assets) {
		return bake_game_assets();
	}
	if (!config.bake_climate.empty()) {
		if (config.worker_threads > 0 && config.worker_threads != std::thread::hardware_concurrency()) {
			log::println(
				log::level::warning,
				log::category::general,
				"climate run: --engine-worker-threads {} is not applied; a climate run steps on all {} hardware threads",
				config.worker_threads,
				std::thread::hardware_concurrency()
			);
		}
		task::yield_to_other_processes();
		return task::start(
			[&] -> int {
				return bake_planet_climate(
					config.bake_climate,
					config.climate_years,
					config.climate_heating
				);
			},
			std::thread::hardware_concurrency()
		);
	}

	should_shutdown.store(false, std::memory_order_relaxed);

	if (config.bench.enabled) {
		begin_bench(config.bench);
	}

	engine e(config);
	log::println(log::level::info, "Starting GSEngine...");

	const std::size_t worker_threads = config.worker_threads > 0 ? std::max<std::size_t>(2, config.worker_threads) : std::thread::hardware_concurrency();
	const time exit_budget = seconds(10.f);

	const int code = task::start(
		[&] -> int {
			e.initialize(setup);
			trace::finalize_frame();
			trace::set_enabled(config.trace);

			watchdog::start();

			log::set_level(log::level::info);
			log::enable_backtrace(256);
			log::set_async(true);

			void* editor_pipe = nullptr;
			std::uint32_t announced_revision = 0;
			bool graph_dumped = false;
			attached_pipe_reader pipe_reader{};
			frame_pacing pacing{};
			bench_state bench{};
			const bool dedicated = !e.presents() && !config.bench.enabled && network::resolve_role(config.net) == network::session_role::dedicated;
			if (!config.bench.enabled) {
				profile::set_frame_recording(config.attached);
			}
			if (dedicated && config.net.dashboard) {
				log::set_console_output(false);
			}

			if (config.attached && !config.ipc_pipe_name.empty()) {
				const auto pipe = open_editor_pipe(config.ipc_pipe_name);
				assert(
					pipe.has_value(),
					"attached mode: could not open editor pipe {} ({})",
					config.ipc_pipe_name,
					pipe ? std::string() : pipe.error()
				);
				editor_pipe = *pipe;
				set_fatal_pipe(editor_pipe);
				install_fatal_reporter(&report_fatal_to_editor);
				log::println(
					log::level::info,
					log::category::general,
					"attached to editor via {} (pid {})",
					config.ipc_pipe_name,
					attached_process_id()
				);
			}

			const auto loop_id = trace_id<"frame::loop">();
			const auto pace_id = trace_id<"frame::pace">();
			const auto poll_id = trace_id<"frame::poll_events">();
			const auto wait_id = trace_id<"frame::wait_events">();
			const auto flip_channels_id = trace_id<"frame::flip_channels">();
			const auto finalize_id = trace_id<"frame::finalize_trace">();
			const auto ingest_id = trace_id<"frame::ingest_profile">();
			const auto update_id = trace_id<"engine::update">();
			const auto render_id = trace_id<"engine::render">();
			const auto bench_id = trace_id<"bench::step">();

			const bool reactive = e.presents() && config.cadence == loop_cadence::reactive;
			const auto idle_floor = seconds(1.f);

			const auto slow_frame_window = seconds(5.f);
			std::size_t slow_frames = 0;
			time_t<double, seconds> slow_frame_worst{};
			time_t<double, seconds> slow_frame_worst_update{};
			time_t<double, seconds> slow_frame_worst_render{};
			interval_timer<> slow_frame_report{ slow_frame_window };

			if (reactive) {
				frame_demand::install_waker(window::post_wake);
			}

			window::install_resize_pump(
				[&e] {
					const auto step_begin = system_clock::now<time_t<double, seconds>>();
					e.apply_pending_resizes();
					const auto recreate_end = system_clock::now<time_t<double, seconds>>();
					e.update();
					const auto update_end = system_clock::now<time_t<double, seconds>>();
					e.render();
					e.flip_channels();
					const auto step_end = system_clock::now<time_t<double, seconds>>();
					const auto pump = window::take_resize_pump_stats();

					log::println(
						log::category::render,
						"[resize] step idle={:.2f:ms} wm_size={} throttled={} recreate={:.2f:ms} update={:.2f:ms} render={:.2f:ms} total={:.2f:ms} presented={}",
						pump.idle,
						pump.wm_size,
						pump.throttled,
						recreate_end - step_begin,
						update_end - recreate_end,
						step_end - update_end,
						step_end - step_begin,
						e.frame_presented()
					);
				}
			);

			const auto exit_deadline = system_clock::now<time_t<double, seconds>>() + config.exit_after;

			while (!should_shutdown.load(std::memory_order_acquire)) {
				{
					trace::scope_guard _{ loop_id };
					watchdog::section _{ loop_id, seconds(5.f) };
					if (dedicated && e.all_settled()) {
						trace::scope_guard _{ pace_id };
						pace_dedicated(pacing);
					}
					if (reactive && e.all_settled() && !frame_demand::active()) {
						trace::scope_guard _{ wait_id };
						window::wait_events(frame_demand::wait_budget(idle_floor));
					}

					{
						trace::scope_guard _{ poll_id };
						e.tick_window();
					}

					if (e.window_should_close()) {
						shutdown();
					}

					(void)frame_demand::take_tick();

					if (editor_pipe) {
						drain_editor_pipe(editor_pipe, pipe_reader, e);
					}

					e.apply_pending_resizes();

					{
						trace::scope_guard _{ e.id() };
						const auto update_begin = system_clock::now<time_t<double, seconds>>();
						{
							trace::scope_guard _{ update_id };
							watchdog::section _{ update_id, seconds(3.f) };
							e.update();
						}
						const auto update_end = system_clock::now<time_t<double, seconds>>();

						if (const bool redraw = frame_demand::take_redraw(); !reactive || !e.all_settled() || redraw) {
							trace::scope_guard _{ render_id };
							watchdog::section _{ render_id, seconds(3.f) };
							e.render();
						}
						else {
							e.finalize_reloads();
						}

						if (const auto render_end = system_clock::now<time_t<double, seconds>>(); render_end - update_begin > milliseconds(100.0)) {
							++slow_frames;
							if (const auto frame_time = render_end - update_begin; frame_time > slow_frame_worst) {
								slow_frame_worst = frame_time;
								slow_frame_worst_update = update_end - update_begin;
								slow_frame_worst_render = render_end - update_end;
							}
						}
					}

					if (slow_frame_report.tick() && slow_frames != 0) {
						log::println(
							log::level::warning,
							log::category::general,
							"{} slow frames in the last {:.0f:s}, worst update={:.1f:ms} render={:.1f:ms}",
							slow_frames,
							slow_frame_window,
							slow_frame_worst_update,
							slow_frame_worst_render
						);
						slow_frames = 0;
						slow_frame_worst = {};
						slow_frame_worst_update = {};
						slow_frame_worst_render = {};
					}

					if (editor_pipe) {
						if (const auto shared = e.shared_output(); shared && shared->revision != announced_revision) {
							announce_attached_surface(editor_pipe, *shared);
							announced_revision = shared->revision;
							log::println(
								log::category::general,
								"announced shared surface ring to editor: {}x{} (revision {})",
								shared->output.extent.x(),
								shared->output.extent.y(),
								shared->revision
							);
						}
					}

					if (!graph_dumped && !config.dump_system_graph_path.empty() && e.all_settled()) {
						const introspection::system_graph graph = e.snapshot_graph();
						std::ofstream graph_out(config.dump_system_graph_path, std::ios::binary);
						if (graph_out) {
							binary_writer writer(
								graph_out,
								introspection::system_graph_magic,
								introspection::system_graph_version
							);
							writer & graph.nodes;
							writer & graph.edges;
						}
						graph_dumped = true;
						log::println(
							log::category::general,
							"wrote system graph: {} nodes to {}",
							graph.nodes.size(),
							config.dump_system_graph_path
						);
					}

					{
						trace::scope_guard _{ flip_channels_id };
						e.flip_channels();
					}
				}

				{
					trace::scope_guard _{ finalize_id };
					trace::finalize_frame();
				}
				{
					trace::scope_guard _{ ingest_id };
					profile::ingest_frame();
				}

				if (config.bench.enabled) {
					watchdog::section _{ bench_id, seconds(10.f) };
					if (step_bench(config.bench, bench, e)) {
						shutdown();
					}
				}
				else if (config.exit_after > time{} && system_clock::now<time_t<double, seconds>>() >= exit_deadline) {
					log::println(
						log::category::runtime,
						"exit: the {::s} run bound elapsed",
						config.exit_after
					);
					shutdown();
				}
			}

			frame_demand::clear_waker();
			window::install_resize_pump({});

			pace_shutdown(pacing);

			{
				watchdog::section _{ trace_id<"exit::task_drain">(), exit_budget };
				task::request_shutdown();
				if (!task::wait_idle_for(exit_budget)) {
					log::println(
						log::level::error,
						log::category::task,
						"exit: jobs still in flight after {::s}; shutting systems down anyway",
						exit_budget
					);
				}
			}

			{
				watchdog::section _{ trace_id<"exit::engine_shutdown">(), exit_budget };
				e.shutdown();
			}

			return config.bench.enabled ? bench_exit_code(bench) : 0;
		},
		worker_threads
	);

	{
		watchdog::section _{ trace_id<"exit::log_drain">(), exit_budget };
		log::set_async(false);
	}

	{
		watchdog::section _{ trace_id<"exit::relaunch">(), exit_budget };
		app::run_pending_relaunch();
	}

	watchdog::stop();

	return code;
}
