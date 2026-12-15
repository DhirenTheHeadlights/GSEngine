module gse.ide.viewport;

import std;
import gse;
import gse.gpu;
import gse.gpu_record;
import gse.ide.build;

namespace gse::ide::viewport {
	constexpr gpu::sampler_desc viewport_sampler{
		.min = gpu::sampler_filter::linear,
		.mag = gpu::sampler_filter::linear,
		.address_u = gpu::sampler_address_mode::clamp_to_edge,
		.address_v = gpu::sampler_address_mode::clamp_to_edge,
		.address_w = gpu::sampler_address_mode::clamp_to_edge,
	};

	constexpr vec2u viewport_extent{ 1280, 720 };

	constexpr time produced_wait_slice = milliseconds(100.f);

	auto watch_produced_semaphore(
		gpu::device& device,
		gpu::handle<gpu::semaphore> semaphore
	) -> task::thread;

	auto destroy_imported_session(
		gpu::device& device,
		imported_session& session
	) -> void;

	auto reset_session(
		data& d,
		std::uint32_t generation,
		std::uint32_t instance,
		std::uint64_t frame_count
	) -> void;

	auto collect_retiring_sessions(
		gpu::device& device,
		std::uint64_t frame_count,
		data& d
	) -> void;

	auto retire_superseded(
		data& d,
		const imported_session& current,
		std::uint64_t frame_count
	) -> void;
}

auto gse::ide::viewport::watch_produced_semaphore(gpu::device& device, const gpu::handle<gpu::semaphore> semaphore) -> task::thread {
	return task::spawn(log::thread_role::background, [&device, semaphore](const std::stop_token& st) {
		std::uint64_t seen = device.semaphore_counter_value(semaphore);
		while (!st.stop_requested()) {
			if (seen == std::numeric_limits<std::uint64_t>::max()) {
				log::println(log::level::warning, log::category::render, "Editor viewport: the game's shared fence reads as removed; stopping the produced-frame watcher");
				return;
			}
			if (!device.wait_semaphore_for(semaphore, seen + 1, produced_wait_slice)) {
				continue;
			}
			const std::uint64_t current = device.semaphore_counter_value(semaphore);
			if (current <= seen) {
				log::println(log::level::warning, log::category::render, "Editor viewport: the game's shared fence signalled without advancing past {}; stopping the produced-frame watcher", seen);
				return;
			}
			seen = current;
			frame_demand::request_redraw();
		}
	});
}

auto gse::ide::viewport::destroy_imported_session(gpu::device& device, imported_session& session) -> void {
	if (session.produced_waiter.joinable()) {
		session.produced_waiter.request_stop();
		session.produced_waiter.join();
	}
	for (gpu::bindless_handle& slot : session.slots) {
		slot = {};
	}
	for (const gpu::shared_surface& surface : session.surfaces) {
		if (surface.image) {
			device.destroy_shared_surface(surface);
		}
	}
	if (session.produced_semaphore) {
		device.retire(session.produced_semaphore);
	}
	if (session.consumed_semaphore) {
		device.retire(session.consumed_semaphore);
	}
	session = imported_session{};
}

auto gse::ide::viewport::reset_session(data& d, const std::uint32_t generation, const std::uint32_t instance, const std::uint64_t frame_count) -> void {
	const auto same = [generation, instance](const auto& e) {
		return e.generation == generation && e.instance == instance;
	};
	std::erase_if(d.pending, same);
	for (imported_session& session : d.imported) {
		if (!same(session)) {
			continue;
		}
		if (session.instance < build_runner::max_attached_instances) {
			d.instance_live[session.instance] = false;
			d.instance_slots[session.instance] = {};
		}
		d.retiring.push_back({
			.session = std::move(session),
			.retire_at_frame = frame_count + gpu::max_frames_in_flight + 1,
		});
	}
	std::erase_if(d.imported, same);
	if (d.imported.empty()) {
		d.display_slot = d.slots[0].slot();
		d.extent = viewport_extent;
	}
}

auto gse::ide::viewport::retire_superseded(data& d, const imported_session& current, const std::uint64_t frame_count) -> void {
	const auto superseded = [&current](const imported_session& session) {
		return session.generation == current.generation && session.instance == current.instance && session.revision != current.revision;
	};
	for (imported_session& session : d.imported) {
		if (!superseded(session)) {
			continue;
		}
		const auto owned = [&session](const gpu::bindless_slot slot) {
			return std::ranges::any_of(session.slots, [slot](const gpu::bindless_handle& handle) {
				return handle.slot() == slot;
			});
		};
		if (owned(d.display_slot)) {
			d.display_slot = d.slots[0].slot();
		}
		if (session.instance < build_runner::max_attached_instances && owned(d.instance_slots[session.instance])) {
			d.instance_slots[session.instance] = {};
		}
		d.retiring.push_back({
			.session = std::move(session),
			.retire_at_frame = frame_count + gpu::max_frames_in_flight + 1,
		});
	}
	std::erase_if(d.imported, superseded);
}

auto gse::ide::viewport::collect_retiring_sessions(gpu::device& device, const std::uint64_t frame_count, data& d) -> void {
	std::erase_if(d.retiring, [&](retiring_session& retiring) {
		if (frame_count < retiring.retire_at_frame) {
			return false;
		}
		destroy_imported_session(device, retiring.session);
		return true;
	});
}

auto gse::ide::viewport::init(const shared_view<gpu::context::data> gpu_s, data& d) -> async::task<> {
	for (std::size_t i = 0; i < per_frame_resource<gpu::image>::frames_in_flight; ++i) {
		d.targets[i] = gpu_s.device->create_image(
			{
				.size = viewport_extent,
				.format = gpu::image_format::r8g8b8a8_unorm,
				.usage = { gpu::image_flag::color_attachment, gpu::image_flag::sampled },
			},
			"editor_viewport"
		);
		gpu::transition_image_to(*gpu_s.device, d.targets[i]);
		d.slots[i] = gpu_s.device->register_texture(d.targets[i], viewport_sampler);
	}
	d.extent = viewport_extent;
	d.ready = true;
	log::println(log::category::render, "Editor viewport: {}x{} render target ready", viewport_extent.x(), viewport_extent.y());
	return {};
}

auto gse::ide::viewport::frame(const context& ctx, const shared_view<gpu::context::data> gpu_s, data& d, const channel_write<gpu::render_pass_request> pass_out, const channel_read<build_runner::attached_session_ended, build_runner::attached_surface_ready> surface_in, const channel_write<build_runner::attached_surface_rejected, build_runner::attached_surface_imported> surface_out, const shared_view<build_runner::data> build_d) -> async::task<> {
	const std::uint64_t frame_count = gpu_s.frame->frame_count();

	for (const build_runner::attached_session_ended& ended : surface_in.of<build_runner::attached_session_ended>()) {
		reset_session(d, ended.generation, ended.instance, frame_count);
	}

	std::erase_if(d.pending, [&build_d](const pending_session& p) {
		return !build_runner::session_for(build_d.viewport, p.generation, p.instance);
	});
	for (const imported_session& session : d.imported) {
		if (!build_runner::session_for(build_d.viewport, session.generation, session.instance)) {
			reset_session(d, session.generation, session.instance, frame_count);
			break;
		}
	}

	const auto accept_surface = [&](const build_runner::attached_surface_ready& ready) {
		if (!build_runner::session_for(build_d.viewport, ready.generation, ready.instance)) {
			return;
		}
		if (!ready.message) {
			surface_out.push<build_runner::attached_surface_rejected>({
				.generation = ready.generation,
				.instance = ready.instance,
				.reason = "The game never described its shared surface.",
			});
			return;
		}
		const auto same = [&ready](const auto& e) {
			return e.generation == ready.generation && e.instance == ready.instance && e.revision == ready.revision;
		};
		if (std::ranges::any_of(d.pending, same) || std::ranges::any_of(d.imported, same)) {
			return;
		}
		if (ready.message->backend != gpu::active_backend) {
			log::println(
				log::level::error,
				log::category::render,
				"Editor viewport: game runs {} but editor runs {}; shared surfaces cannot cross graphics APIs",
				ready.message->backend,
				gpu::active_backend
			);
			surface_out.push<build_runner::attached_surface_rejected>({
				.generation = ready.generation,
				.instance = ready.instance,
				.reason = std::format(
					"The game runs {} but the editor runs {}. Shared surfaces cannot cross graphics APIs, so it cannot be shown here. Set Graphics.backend to {} for both, then play again.",
					ready.message->backend,
					gpu::active_backend,
					gpu::active_backend
				),
			});
		}
		else {
			d.pending.push_back(pending_session{
				.generation = ready.generation,
				.instance = ready.instance,
				.revision = ready.revision,
				.message = ready.message,
			});
		}
	};

	for (const build_runner::attached_surface_ready& ready : surface_in.of<build_runner::attached_surface_ready>()) {
		accept_surface(ready);
	}
	if (const build_runner::viewport_attached* attached = std::get_if<build_runner::viewport_attached>(&build_d.viewport)) {
		for (const std::optional<build_runner::attached_surface_ready>& surface : attached->surfaces) {
			if (surface) {
				accept_surface(*surface);
			}
		}
	}

	if (!d.ready || !gpu_s.render_graph->frame_in_progress()) {
		co_return;
	}
	collect_retiring_sessions(*gpu_s.device, frame_count, d);

	while (!d.pending.empty()) {
		const pending_session pending = std::move(d.pending.front());
		d.pending.erase(d.pending.begin());
		const gpu::shared_surface_desc desc{
			.extent = pending.message->extent,
			.format = pending.message->format,
		};
		imported_session imported{
			.generation = pending.generation,
			.instance = pending.instance,
			.revision = pending.revision,
		};
		bool ok = true;
		std::string failure;
		for (std::size_t i = 0; i < attached_ring_size; ++i) {
			if (ok) {
				const auto surface = gpu_s.device->import_shared_surface(desc, pending.message->surface_handles[i]);
				if (surface) {
					imported.surfaces[i] = *surface;
					const gpu::image_view_create_info view_info{
						.format = imported.surfaces[i].format,
						.view_type = gpu::image_view_type::e2d,
						.aspects = gpu::image_aspect_flags(gpu::image_aspect_flag::color),
						.level_count = 1,
						.layer_count = 1,
					};
					gpu::image wrapped(
						imported.surfaces[i].image,
						imported.surfaces[i].view,
						imported.surfaces[i].format,
						{ imported.surfaces[i].extent.x(), imported.surfaces[i].extent.y(), 1 },
						view_info
					);
					gpu::transition_image_to(*gpu_s.device, wrapped);
					imported.slots[i] = gpu_s.device->register_texture(wrapped, viewport_sampler);
				}
				else {
					log::println(log::level::error, log::category::render, "Editor viewport: import_shared_surface[{}] failed: {}", i, surface.error());
					failure = std::format("Importing the game's shared surface {} failed: {}", i, surface.error());
					ok = false;
				}
			}
		}
		if (ok) {
			const auto produced = gpu_s.device->import_semaphore_handle(pending.message->produced_semaphore_handle);
			if (produced) {
				imported.produced_semaphore = *produced;
			}
			else {
				log::println(log::level::error, log::category::render, "Editor viewport: import produced semaphore failed: {}", produced.error());
				failure = std::format("Importing the game's produced semaphore failed: {}", produced.error());
				ok = false;
			}
		}
		if (ok) {
			const auto consumed = gpu_s.device->import_semaphore_handle(pending.message->consumed_semaphore_handle);
			if (consumed) {
				imported.consumed_semaphore = *consumed;
			}
			else {
				log::println(log::level::error, log::category::render, "Editor viewport: import consumed semaphore failed: {}", consumed.error());
				failure = std::format("Importing the game's consumed semaphore failed: {}", consumed.error());
				ok = false;
			}
		}
		if (ok) {
			if (pending.instance < build_runner::max_attached_instances) {
				d.instance_extents[pending.instance] = pending.message->extent;
				d.instance_live[pending.instance] = true;
			}
			if (pending.instance == 0) {
				d.extent = pending.message->extent;
			}
			imported.produced_waiter = watch_produced_semaphore(*gpu_s.device, imported.produced_semaphore);
			retire_superseded(d, imported, frame_count);
			d.imported.push_back(std::move(imported));
			surface_out.push<build_runner::attached_surface_imported>({
				.generation = pending.generation,
				.instance = pending.instance,
				.revision = pending.revision,
			});
			log::println(log::category::render, "Editor viewport: imported surface ring {}x{} for instance {}", pending.message->extent.x(), pending.message->extent.y(), pending.instance);
		}
		else {
			d.retiring.push_back({
				.session = std::move(imported),
				.retire_at_frame = frame_count + gpu::max_frames_in_flight + 1,
			});
			surface_out.push<build_runner::attached_surface_rejected>({
				.generation = pending.generation,
				.instance = pending.instance,
				.reason = std::move(failure),
			});
		}
	}

	if (!d.imported.empty()) {
		for (imported_session& session : d.imported) {
			const std::uint64_t produced_value = gpu_s.device->semaphore_counter_value(session.produced_semaphore);
			if (produced_value == 0) {
				continue;
			}
			const std::size_t slot = static_cast<std::size_t>(produced_value % attached_ring_size);
			if (session.instance < build_runner::max_attached_instances) {
				d.instance_slots[session.instance] = session.slots[slot].slot();
			}
			if (session.instance == 0) {
				d.display_slot = session.slots[slot].slot();
			}
			gpu_s.render_graph->add_graphics_wait({
				.semaphore = session.produced_semaphore,
				.value = produced_value,
				.stages = gpu::pipeline_stage_flag::all_commands,
			});
			const std::uint64_t released_value = produced_value >= attached_ring_size
				? produced_value - (attached_ring_size - 1)
				: 0;
			if (released_value > session.released_value) {
				gpu_s.render_graph->add_graphics_signal({
					.semaphore = session.consumed_semaphore,
					.value = released_value,
					.stages = gpu::pipeline_stage_flag::all_commands,
				});
				session.released_value = released_value;
			}
		}
		co_return;
	}

	const auto frame_index = gpu_s.render_graph->current_frame();
	constexpr std::size_t buffers = per_frame_resource<gpu::image>::frames_in_flight;
	d.display_slot = d.slots[(frame_index + 1) % buffers].slot();

	co_await gpu::pass<^^frame>(pass_out)
		.color(gpu::clear_color(
			gpu::color_clear{
				.r = 0.10f,
				.g = 0.13f,
				.b = 0.20f,
				.a = 1.0f,
			},
			d.targets[frame_index]
		));
}