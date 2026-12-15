module gse.gpu:context_impl;

import gse.assert;
import gse.concurrency;
import gse.core;
import gse.diag;
import gse.log;
import gse.os;
import gse.save;
import std;

import :backend_state;
import :context;
import :device;
import :frame;
import :render_graph;
import :swap_chain;

auto gse::gpu::context::create_device(data& d, const std::optional<shared_view<window::data>> window_s, save::registry* const save_reg) -> void {
	const auto requested_backend = d.backend;
	gpu::shader_cache_enabled = d.shader_cache_enabled;
	d.device = device::create(window_s, d.validation_layers_enabled, d.backend, d.device_settings);
	if (save_reg && d.backend != requested_backend) {
		save_reg->save_now();
	}
}

auto gse::gpu::context::init(const std::optional<shared_view<window::data>> window_s, const std::optional<shared_view<offscreen::data>> offscreen_s, data& d) -> async::task<> {
	assert(d.device != nullptr, "gpu::context::init runs after the engine created the device; registration reads its capabilities first");

	if (window_s) {
		d.swapchain = swap_chain::create(
			d.device->boot_surface(),
			window::viewport(window_s->primary.handle),
			(*window_s).current_present_mode,
			*d.device
		);
	}

	d.frame = frame::create(*d.device, d.swapchain.get());
	d.render_graph = std::make_unique<render_graph>(*d.device, *d.frame);
	d.render_graph->set_output_clear(
		d.dark_background ? color_clear{ .r = 0.05f, .g = 0.05f, .b = 0.06f, .a = 1.0f } : color_clear{}
	);
	if (offscreen_s) {
		if (auto created = d.render_graph->set_offscreen_output({ .extent = { offscreen_s->offscreen_width, offscreen_s->offscreen_height } }); !created) {
			log::println(log::level::error, log::category::render, "offscreen output creation failed: {}", created.error());
		}
	}

	return {};
}

auto gse::gpu::context::create_presentation(data& d, const window_opened& win) -> window_presentation* {
	const surface surface = d.device->create_surface(win.handle);

	auto presentation = std::make_unique<window_presentation>();
	presentation->window = win.id;
	presentation->surface = surface;
	presentation->swapchain = swap_chain::create(
		surface,
		win.size,
		win.present_mode,
		*d.device
	);
	window_presentation* raw = presentation.get();
	d.secondaries.push_back(std::move(presentation));
	return raw;
}

auto gse::gpu::context::sync_present_targets(data& d, window::data& windows) -> void {
	std::vector<id> closed;
	for (const present_target& t : d.frame->targets()) {
		if (t.window_id.exists() && !window::find_surface(windows, t.window_id)) {
			closed.push_back(t.window_id);
		}
	}
	for (const id window : closed) {
		d.frame->remove_present_target(window);
	}

	for (const auto& presentation : d.secondaries) {
		if (d.frame->target(presentation->window)) {
			continue;
		}
		if (window::window_surface* surface = window::find_surface(windows, presentation->window)) {
			d.frame->add_present_target(presentation->window, presentation->swapchain.get(), surface);
		}
	}
}

auto gse::gpu::context::destroy_presentation(data& d, const id window) -> void {
	const auto it = std::ranges::find_if(d.secondaries, [window](const auto& held) {
		return held->window == window;
	});
	if (it == d.secondaries.end()) {
		return;
	}

	d.device->wait_idle();

	d.frame->remove_present_target(window);
	(*it)->swapchain.reset();
	d.device->destroy_surface((*it)->surface);

	d.secondaries.erase(it);
}

auto gse::gpu::context::find_presentation(data& d, const id window) -> window_presentation* {
	const auto it = std::ranges::find_if(d.secondaries, [window](const auto& held) {
		return held->window == window;
	});
	return it == d.secondaries.end() ? nullptr : it->get();
}

auto gse::gpu::context::wait_idle(const data& d) -> void {
	d.device->wait_idle();
}

auto gse::gpu::context::run(gse::context& ctx, data& d, const channel_read<gpu_resume_request, window_opened, window_closed> resume_in) -> async::task<> {
	for (const auto& req : resume_in.of<gpu_resume_request>()) {
		req.resume.resume_with(d);
	}

	for (const auto& req : resume_in.of<window_opened>()) {
		(void)create_presentation(d, req);
	}

	for (const auto& req : resume_in.of<window_closed>()) {
		destroy_presentation(d, req.id);
	}

	if (d.render_graph) {
		d.render_graph->set_gpu_timestamps_enabled(d.gpu_profiling.timestamps);
		d.render_graph->set_gpu_pipeline_stats_enabled(d.gpu_profiling.pipeline_stats);
		d.render_graph->set_gpu_intra_pass_marks_enabled(d.gpu_profiling.intra_pass_marks);
		d.render_graph->set_log_render_graph(d.log_render_graph);
	}

	d.device->set_perf_metrics({
		.enabled = d.gpu_perf_metrics.enabled && d.gpu_profiling.timestamps,
		.metrics = d.gpu_perf_metrics.names,
		.device_index = d.gpu_perf_metrics.device,
		.sampling_interval = d.gpu_perf_metrics.interval,
		.lock_clocks = d.gpu_perf_metrics.lock_clocks,
	});

	return {};
}

auto gse::gpu::context::shutdown(data& d) -> void {
	if (!d.device) {
		return;
	}

	d.device->wait_idle();

	for (const auto& presentation : d.secondaries) {
		d.frame->remove_present_target(presentation->window);
		presentation->swapchain.reset();
		d.device->destroy_surface(presentation->surface);
	}
	d.secondaries.clear();

	d.render_graph.reset();
	d.frame.reset();
	d.swapchain.reset();
	d.device.reset();
}

auto gse::gpu::context::apply_pending_resizes(data& d) -> void {
	d.frame->apply_pending_resizes();
}

auto gse::gpu::context::begin_frame(data& d, window::window_surface* window_s) -> std::expected<frame_token, frame_status> {
	d.render_graph->reset_pending_submits();
	advance_shared_output(d);
	d.device->collect_garbage();
	d.frame->set_present_target(window_s);

	auto result = d.frame->begin();

	return result;
}

auto gse::gpu::context::end_frame(data& d) -> void {
	auto aux_subs = d.render_graph->take_aux_submissions();
	auto graphics_waits = d.render_graph->take_graphics_extra_waits();
	auto graphics_buffers = d.render_graph->take_graphics_buffers();
	auto graphics_signals = d.render_graph->take_graphics_extra_signals();
	auto graphics_leading_buffers = d.render_graph->take_graphics_leading_buffers();
	std::vector<semaphore_submit_info> graphics_leading_waits;

	auto& transient_graphics = d.device->transient().queue(queue_id::graphics);
	if (const auto transient_value = transient_graphics.pending_value(); transient_value > 0) {
		const semaphore_submit_info transient_wait{
			.semaphore = transient_graphics.timeline_handle(),
			.value = transient_value,
			.stages = pipeline_stage_flag::all_commands,
		};
		graphics_waits.push_back(transient_wait);
		graphics_leading_waits.push_back(transient_wait);
	}

	d.frame->end(aux_subs, graphics_waits, graphics_buffers, graphics_signals, graphics_leading_buffers, graphics_leading_waits);
}