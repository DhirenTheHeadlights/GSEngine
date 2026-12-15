module gse.graphics:liquid_renderer_impl;

import gse.assets;
import gse.concurrency;
import gse.containers;
import gse.core;
import gse.ecs;
import gse.fluid;
import gse.gpu;
import gse.gpu_record;
import gse.math;
import gse.meta;
import std;

import :atmosphere_renderer;
import :camera_latch_renderer;
import :forward_renderer;
import :liquid_renderer;
import :render_targets;
import :shared_shaders;
import :sky_renderer;
import :surface_cover_renderer;

namespace gse::renderer::liquid {
	struct [[= shaders::shader_struct]] copy_push_constants {
		vec2u extent;
		std::uint32_t stride;
	};

	struct copy_bindings {
		shaders::texture2d<vec4f> hdr_in;
		shaders::texture2d<vec4f> depth_in;
		shaders::storage_image<vec4f> color_out;
		shaders::ssbo_readwrite<float> depth_out;
	};

	using copy_entry = gpu::compute_entry<
		gpu::body_path<"Fluid/liquid_copy">,
		gpu::bindings<copy_bindings>,
		gpu::threads<8, 8, 1>,
		gpu::push_constant<copy_push_constants>
	>;

	struct [[= shaders::shader_struct]] surface_push_constants {
		vec3<position> origin;
		length cell;
		vec3f sun_direction;
		length depth_unit;
		vec3f sun_color;
		length film_depth;
		vec2u extent;
		std::uint32_t grid_x;
		std::uint32_t grid_z;
		velocity foam_speed;
		length ice_opaque;
		std::uint32_t stride;
		float snow_per_water;
		length ceiling;
		std::uint32_t region_i0;
		std::uint32_t region_i1;
		std::uint32_t region_k0;
		std::uint32_t region_k1;
		std::uint32_t reflection_steps;
		std::uint32_t body_count;
	};

	struct surface_bindings {
		shaders::ssbo_readonly<std::uint32_t> depth;
		shaders::ssbo_readonly<vec2f> discharge;
		shaders::ssbo_readonly<float> bed;
		shaders::ssbo_readonly<float> lift;
		shaders::ssbo_readonly<std::uint32_t> slots;
		shaders::ssbo_readonly<std::uint32_t> gate;
		shaders::ssbo_readonly<std::uint32_t> ice;
		shaders::ssbo_readonly<std::uint32_t> snow;
		shaders::ssbo_readonly<liquid_optic> optics;
		shaders::texture2d<vec4f> scene_color_in;
		shaders::ssbo_readonly<float> scene_depth_in;
	};

	using surface_entry = gpu::graphics_entry<
		gpu::body_path<"Fluid/liquid_surface">,
		gpu::types<type_pack<liquid_optic>>,
		gpu::bindings<shaders::standard_3d::camera, surface_bindings, shaders::standard_3d::sky_view, atmosphere::bindings>,
		gpu::helpers<"Atmosphere/atmosphere_common", "Fluid/liquid_optics", "Fluid/liquid_screen", "Fluid/heightfield_region", "Fluid/heightfield_floor", "Fluid/heightfield_surface">,
		gpu::vertex_stage<>,
	gpu::fragment_stage<>,
	gpu::push_constant<surface_push_constants>,
	gpu::rasterization<gpu::polygon_mode::fill, gpu::cull_mode::none>,
	gpu::color_targets<gpu::color_format::hdr>,
	gpu::depth<true, true, gpu::compare_op::greater_or_equal>
	>;

	struct [[= shaders::shader_struct]] particle_push_constants {
		length radius;
		std::uint32_t stride;
		vec2u extent;
		vec3f sun_direction;
		std::uint32_t budget;
		vec3f sun_color;
		float thickness_scale;
		length smooth_depth;
		std::uint32_t optic_base;
		std::uint32_t mode;
		std::uint32_t sheet;
		float thickness_gain;
		length smooth_reach;
		std::uint32_t smooth_taps;
		std::uint32_t grid_x;
		vec3<position> origin;
		length cell;
		vec3<position> region_min;
		length depth_unit;
		vec3<position> region_max;
		length film_depth;
		std::uint32_t grid_z;
		std::uint32_t reflection_steps;
		std::uint32_t body_count;
		std::uint32_t region_i0;
		std::uint32_t region_i1;
		std::uint32_t region_k0;
		std::uint32_t region_k1;
		velocity foam_speed;
		time streak_time;
	};

	struct [[= shaders::shader_constant_block]] particle_bin_limits {
		std::uint32_t bin_tile = 16;
		std::uint32_t bin_scan_threads = 1024;
		std::uint32_t particle_max_footprint = 16;
		std::uint32_t rect_bin_word = limits.rect_words - 3;
	};

	constexpr particle_bin_limits bins{};

	struct [[= shaders::shader_struct]] bounds_push_constants {
		vec3<position> tank_min;
		length reach;
		vec3<position> tank_max;
		std::uint32_t margin;
		vec2u extent;
		std::uint32_t tile;
	};

	struct bounds_bindings {
		shaders::ssbo_readwrite<std::uint32_t> rect;
	};

	struct particle_bindings {
		shaders::ssbo_readonly<vec4f> positions;
		shaders::ssbo_readonly<vec4f> velocities;
		shaders::ssbo_readonly<std::uint32_t> liquid_slots;
		shaders::ssbo_readonly<std::uint32_t> control;
		shaders::ssbo_readwrite<std::uint32_t> packed;
		shaders::ssbo_readwrite<std::uint32_t> thickness;
		shaders::ssbo_readwrite<std::uint32_t> foam;
		shaders::ssbo_readonly<float> scene_depth_in;
		shaders::ssbo_readonly<std::uint32_t> rect;
		shaders::ssbo_readwrite<std::uint32_t> bin_counts;
		shaders::ssbo_readwrite<std::uint32_t> bin_ends;
		shaders::ssbo_readwrite<std::uint32_t> bin_list;
	};

	struct bin_scan_bindings {
		shaders::ssbo_readonly<std::uint32_t> rect;
		shaders::ssbo_readonly<std::uint32_t> bin_counts;
		shaders::ssbo_readwrite<std::uint32_t> bin_ends;
	};

	struct sheet_bindings {
		shaders::texture2d<vec4f> sheet_in;
	};

	struct smooth_bindings {
		shaders::ssbo_readonly<std::uint32_t> packed;
		shaders::ssbo_readonly<float> smooth_in;
		shaders::ssbo_readwrite<float> smooth_out;
		shaders::ssbo_readonly<std::uint32_t> rect;
	};

	struct composite_bindings {
		shaders::ssbo_readonly<std::uint32_t> packed;
		shaders::ssbo_readonly<std::uint32_t> thickness;
		shaders::ssbo_readonly<std::uint32_t> foam;
		shaders::ssbo_readonly<float> smooth_in;
		shaders::ssbo_readonly<liquid_optic> optics;
		shaders::texture2d<vec4f> scene_color_in;
		shaders::ssbo_readonly<float> scene_depth_in;
		shaders::ssbo_readonly<std::uint32_t> rect;
		shaders::ssbo_readonly<std::uint32_t> depth;
		shaders::ssbo_readonly<float> bed;
		shaders::ssbo_readonly<std::uint32_t> slots;
		shaders::ssbo_readonly<std::uint32_t> gate;
		shaders::ssbo_readonly<float> lift;
	};

	using bounds_entry = gpu::compute_entry<
		gpu::body_path<"Fluid/particle_bounds">,
		gpu::types<shaders::common::shader_types, type_pack<particle_bin_limits>>,
		gpu::bindings<shaders::standard_3d::camera, bounds_bindings>,
		gpu::helpers<"Fluid/particle_rect">,
		gpu::threads<1>,
		gpu::push_constant<bounds_push_constants>
	>;

	template <fixed_string Body, std::uint32_t X, std::uint32_t Y>
	using particle_bin_entry = gpu::compute_entry<
		gpu::body_path<Body>,
		gpu::types<shaders::common::shader_types, type_pack<particle_bin_limits, fluid::fluid_control_words>>,
		gpu::bindings<shaders::standard_3d::camera, particle_bindings>,
		gpu::helpers<"Fluid/particle_rect", "Fluid/particle_footprint">,
		gpu::threads<X, Y, 1>,
		gpu::push_constant<particle_push_constants>
	>;

	using bin_count_entry = particle_bin_entry<"Fluid/particle_bin_count", 64, 1>;
	using bin_fill_entry = particle_bin_entry<"Fluid/particle_bin_fill", 64, 1>;
	using splat_entry = particle_bin_entry<"Fluid/particle_splat", bins.bin_tile, bins.bin_tile>;

	using bin_scan_entry = gpu::compute_entry<
		gpu::body_path<"Fluid/particle_bin_scan">,
		gpu::types<type_pack<particle_bin_limits>>,
		gpu::bindings<bin_scan_bindings>,
		gpu::threads<bins.bin_scan_threads>,
		gpu::push_constant<particle_push_constants>
	>;

	using smooth_entry = gpu::compute_entry<
		gpu::body_path<"Fluid/particle_smooth">,
		gpu::types<shaders::common::shader_types>,
		gpu::bindings<shaders::standard_3d::camera, smooth_bindings, sheet_bindings>,
		gpu::helpers<"Fluid/particle_rect">,
		gpu::threads<limits.rect_tile, limits.rect_tile, 1>,
		gpu::push_constant<particle_push_constants>
	>;

	using composite_entry = gpu::graphics_entry<
		gpu::body_path<"Fluid/particle_composite">,
		gpu::types<type_pack<liquid_optic>>,
		gpu::bindings<shaders::standard_3d::camera, composite_bindings, sheet_bindings, shaders::standard_3d::sky_view, atmosphere::bindings>,
		gpu::helpers<"Atmosphere/atmosphere_common", "Fluid/liquid_optics", "Fluid/liquid_screen", "Fluid/particle_rect", "Fluid/heightfield_region", "Fluid/heightfield_floor", "Fluid/heightfield_surface">,
		gpu::fullscreen_pass,
		gpu::push_constant<particle_push_constants>,
		gpu::color_targets<gpu::color_format::hdr>,
		gpu::blend<gpu::blend_preset::alpha>
	>;

	auto recreate_targets(
		shared_view<gpu::context::data> gpu_s,
		data& d
	) -> void;

	auto optic_of(
		const fluid::liquid_optics& optics
	) -> liquid_optic;

	auto refresh_optics(
		data& d,
		gpu::device& device,
		shared_view<asset::data> assets_s,
		const shared_view<fluid::data>& fluid
	) -> void;
}

auto gse::renderer::liquid::recreate_targets(const shared_view<gpu::context::data> gpu_s, data& d) -> void {
	const vec2u extent = gpu_s.render_graph->allocated_extent();
	if (extent.x() == 0 || extent.y() == 0) {
		return;
	}
	d.scene_color = gpu_s.device->create_image(
		{
			.size = extent,
			.format = gpu::image_format::r16g16b16a16_sfloat,
			.usage = { gpu::image_flag::storage, gpu::image_flag::sampled },
		},
		"liquid.scene_color"
	);
	gpu::transition_image_to(*gpu_s.device, d.scene_color);
	d.sheet_depth = gpu_s.device->create_image(
		{
			.size = extent,
			.format = gpu::image_format::d32_sfloat,
			.usage = { gpu::image_flag::sampled, gpu::image_flag::depth_attachment },
		},
		"liquid.sheet_depth"
	);
	gpu::transition_image_to(*gpu_s.device, d.sheet_depth);

	const auto& hdr = gpu_s.render_graph->framebuffer_image<targets::hdr_color>();
	if (hdr.handle()) {
		if (!d.hdr_view.valid()) {
			d.hdr_view = gpu_s.device->allocate_image_slot();
		}
		gpu_s.device->write_sampled_image(d.hdr_view.slot(), hdr);
	}
	if (!d.depth_view.valid()) {
		d.depth_view = gpu_s.device->allocate_image_slot();
	}
	gpu_s.device->write_sampled_image(d.depth_view.slot(), gpu_s.render_graph->depth_image());

	const std::size_t pixels = static_cast<std::size_t>(extent.x()) * extent.y();
	const auto create = [&](const std::string_view name) {
		return gpu_s.device->create_buffer<std::uint32_t>(
			pixels,
			{ .usage = gpu::buffer_flag::storage, .writable = true, .device_local = true },
			name
		);
	};
	d.scene_depth = create("liquid.scene_depth");
	d.packed = create("liquid.particle_packed");
	d.thickness = create("liquid.particle_thickness");
	d.foam = create("liquid.particle_foam");
	d.smooth_front = create("liquid.particle_smooth_front");
	d.smooth_back = create("liquid.particle_smooth_back");

	const std::size_t bin_slots = static_cast<std::size_t>((extent.x() + bins.bin_tile - 1) / bins.bin_tile) * ((extent.y() + bins.bin_tile - 1) / bins.bin_tile);
	d.bin_counts = gpu_s.device->create_buffer<std::uint32_t>(
		bin_slots,
		{
			.usage = { gpu::buffer_flag::storage, gpu::buffer_flag::transfer_dst },
			.writable = true,
			.device_local = true,
		},
		"liquid.particle_bin_counts"
	);
	d.bin_ends = gpu_s.device->create_buffer<std::uint32_t>(
		bin_slots,
		{ .usage = gpu::buffer_flag::storage, .writable = true, .device_local = true },
		"liquid.particle_bin_ends"
	);
}

auto gse::renderer::liquid::optic_of(const fluid::liquid_optics& optics) -> liquid_optic {
	const auto per = [](const inverse_length_t<double> value) {
		return quantity_cast<inverse_length>(value);
	};
	return {
		.absorption = vec3<inverse_length>(
			per(optics.absorption_red),
			per(optics.absorption_green),
			per(optics.absorption_blue)
		),
		.refractive_index = static_cast<float>(optics.refractive_index),
		.scattering = vec3<inverse_length>(
			per(optics.scattering_red),
			per(optics.scattering_green),
			per(optics.scattering_blue)
		),
		.foam = static_cast<float>(optics.foam),
	};
}

auto gse::renderer::liquid::refresh_optics(data& d, gpu::device& device, const shared_view<asset::data> assets_s, const shared_view<fluid::data>& fluid) -> void {
	std::array<id, limits.optic_slots> wanted{};
	if (fluid.basin_view) {
		std::ranges::copy_n(
			fluid.basin_view->liquids.begin(),
			fluid.basin_view->liquid_count,
			wanted.begin()
		);
	}
	if (fluid.particle_view) {
		std::ranges::copy_n(
			fluid.particle_view->liquids.begin(),
			fluid.particle_view->liquid_count,
			wanted.begin() + limits.particle_optic_base
		);
	}

	std::array<liquid_optic, limits.optic_slots> table{};
	std::array<bool, limits.optic_slots> loaded{};
	for (std::uint32_t slot = 0; slot < limits.optic_slots; ++slot) {
		if (!wanted[slot].exists()) {
			continue;
		}
		const auto handle = asset::try_get<fluid::liquid>(assets_s, wanted[slot]);
		if (!handle.valid()) {
			continue;
		}
		table[slot] = optic_of(handle.resolve()->properties().optics);
		loaded[slot] = true;
	}

	if (d.optics.valid() && wanted == d.optic_ids && loaded == d.optic_loaded) {
		return;
	}
	d.optics = device.create_buffer<liquid_optic>(
		table.size(),
		{ .usage = gpu::buffer_flag::storage },
		"liquid.optics"
	);
	d.optics.host_write(std::span<const liquid_optic>(table));
	d.optic_ids = wanted;
	d.optic_loaded = loaded;
}

auto gse::renderer::liquid::init(context& ctx, const shared_view<gpu::context::data> gpu_s, data& d) -> async::task<> {
	d.copy_pipeline = gpu::build_compute_program(*gpu_s.device, copy_entry::pod);
	d.surface_pipeline = gpu::build_graphics_program(*gpu_s.device, surface_entry::pod);
	d.bounds_pipeline = gpu::build_compute_program(*gpu_s.device, bounds_entry::pod);
	d.bin_count_pipeline = gpu::build_compute_program(*gpu_s.device, bin_count_entry::pod);
	d.bin_scan_pipeline = gpu::build_compute_program(*gpu_s.device, bin_scan_entry::pod);
	d.bin_fill_pipeline = gpu::build_compute_program(*gpu_s.device, bin_fill_entry::pod);
	d.splat_pipeline = gpu::build_compute_program(*gpu_s.device, splat_entry::pod);
	d.smooth_pipeline = gpu::build_compute_program(*gpu_s.device, smooth_entry::pod);
	d.composite_pipeline = gpu::build_graphics_program(*gpu_s.device, composite_entry::pod);
	d.particle_rect = gpu_s.device->create_buffer<std::uint32_t>(
		limits.rect_words,
		{
			.usage = { gpu::buffer_flag::storage, gpu::buffer_flag::indirect },
			.writable = true,
			.device_local = true,
		},
		"liquid.particle_rect"
	);
	const std::uint32_t bins_across = (2 * bins.particle_max_footprint + bins.bin_tile - 1) / bins.bin_tile + 1;
	d.bin_list = gpu_s.device->create_buffer<std::uint32_t>(
		static_cast<std::size_t>(fluid::pbf.particle_budget) * bins_across * bins_across,
		{ .usage = gpu::buffer_flag::storage, .writable = true, .device_local = true },
		"liquid.particle_bin_list"
	);

	recreate_targets(gpu_s, d);
	gpu_s.render_graph->on_resize(
		[gpu_s, &d]() {
			recreate_targets(gpu_s, d);
		}
	);
	return {};
}

auto gse::renderer::liquid::frame(const context& ctx, const shared_view<gpu::context::data> gpu_s, data& d, const channel_write<gpu::render_pass_request> pass_out, const shared_view<camera_latch::data> latch_s, const std::optional<shared_view<fluid::data>> fluid_s, const shared_view<asset::data> assets_s, const shared_view<atmosphere::data> atm_state) -> async::task<> {
	if (!gpu_s.render_graph->frame_in_progress() || !fluid_s || (!fluid_s->basin_view && !fluid_s->particle_view)) {
		co_return;
	}
	if (!d.scene_color.handle() || !d.packed.valid()) {
		co_return;
	}
	refresh_optics(d, *gpu_s.device, assets_s, *fluid_s);

	const auto ext = gpu_s.render_graph->extent();
	const auto allocated = gpu_s.render_graph->allocated_extent();
	const auto frame_index = gpu_s.render_graph->current_frame();
	const vec3f sun_color = atm_state.sun_color * atm_state.sun_transmittance * atm_state.sun_intensity.as<watts_per_square_meter>();

	{
		auto rec = co_await gpu::pass<copy_pass>(pass_out)
			.pipeline(d.copy_pipeline)
			.after<^^camera_latch::frame, ^^forward::frame, ^^sky::frame>();
		rec.dispatch<copy_entry>(
			{ .extent = ext, .stride = allocated.x() },
			{
				.hdr_in = d.hdr_view,
				.depth_in = d.depth_view,
				.color_out = d.scene_color,
				.depth_out = d.scene_depth,
			},
			gpu::group_count<copy_entry>(ext)
		);
	}

	if (fluid_s->basin_view) {
		const fluid::basin_render_view& basin = *fluid_s->basin_view;
		const auto metres = [](const auto value) {
			return quantity_cast<length>(value);
		};
		auto rec = co_await gpu::pass<surface_pass>(pass_out)
			.pipeline(d.surface_pipeline)
			.color(gpu::load_color(gpu_s.render_graph->framebuffer_image<targets::hdr_color>()))
			.depth(gpu::clear_depth(gpu::depth_clear{ 0.0f }, d.sheet_depth))
			.after<^^copy_pass, ^^fluid::heightfield_step_stage, ^^fluid::exchange_step_stage>()
			.extends<^^sky::frame>();
		rec.set_viewport(ext);
		rec.set_scissor(ext);
		rec.push_bindings<surface_entry>(
			{
				.origin = vec3<position>(
					metres(basin.min.x() - position_t<double>{}),
					metres(basin.min.y() - position_t<double>{}),
					metres(basin.min.z() - position_t<double>{})
				),
				.cell = metres(basin.cell),
				.sun_direction = atm_state.sun_direction,
				.depth_unit = metres(fluid::depth_unit()),
				.sun_color = sun_color,
				.film_depth = limits.film_depth,
				.extent = ext,
				.grid_x = basin.x,
				.grid_z = basin.z,
				.foam_speed = limits.foam_speed,
				.ice_opaque = limits.ice_opaque,
				.stride = allocated.x(),
				.snow_per_water = surface_cover::limits.snow_per_water,
				.ceiling = metres(basin.ceiling),
				.region_i0 = basin.region.i0,
				.region_i1 = basin.region.i1,
				.region_k0 = basin.region.k0,
				.region_k1 = basin.region.k1,
				.reflection_steps = static_cast<std::uint32_t>(d.reflection_steps),
				.body_count = basin.buffers.body_count,
			},
			{
				.camera_ubo = latch_s.camera_buffers[frame_index],
				.depth = basin.buffers.depth,
				.discharge = basin.buffers.discharge,
				.bed = basin.buffers.bed,
				.lift = basin.buffers.lift,
				.slots = basin.buffers.slots,
				.gate = basin.buffers.gate,
				.ice = basin.buffers.ice,
				.snow = basin.buffers.snow,
				.optics = d.optics,
				.scene_color_in = d.scene_color,
				.scene_depth_in = d.scene_depth,
				.sky_view_in = atm_state.sky_view_lut,
				.sky_view_sampler = atm_state.sky_view_sampler_bindless,
				.atmosphere_ubo = atm_state.atmosphere_ubo_buffer,
			}
		);
		rec.draw((basin.x - 1) * (basin.z - 1) * 6);
	}

	if (!fluid_s->particle_view || !fluid_s->particles_live) {
		co_return;
	}

	const fluid::particle_render_view& particles = *fluid_s->particle_view;
	const length_t<double> particle_radius = particles.spacing * 0.5;
	const double splat_volume_ratio = fluid::particle_volume(particles.spacing) / (particle_radius * particle_radius * particle_radius * (4.0 / 3.0 * std::numbers::pi));
	const length radius = quantity_cast<length>(particle_radius);
	const auto point = [](const vec3<position_t<double>>& at) {
		return vec3<position>(
			quantity_cast<position>(at.x()),
			quantity_cast<position>(at.y()),
			quantity_cast<position>(at.z())
		);
	};
	particle_push_constants pc{
		.radius = radius,
		.stride = allocated.x(),
		.extent = ext,
		.sun_direction = atm_state.sun_direction,
		.budget = fluid::pbf.particle_budget,
		.sun_color = sun_color,
		.thickness_scale = limits.thickness_scale,
		.smooth_depth = std::max(
			quantity_cast<length>(particles.spacing * 2.0),
			limits.smooth_depth_floor
		),
		.optic_base = limits.particle_optic_base,
		.mode = 0,
		.sheet = 0,
		.thickness_gain = static_cast<float>(splat_volume_ratio),
		.smooth_reach = std::max(
			quantity_cast<length>(
				particles.spacing * static_cast<double>(limits.smooth_reach_spacings)
			),
			limits.smooth_reach_floor
		),
		.smooth_taps = limits.smooth_taps,
		.region_min = point(particles.min),
		.depth_unit = quantity_cast<length>(fluid::depth_unit()),
		.region_max = point(particles.max),
		.film_depth = limits.film_depth,
		.reflection_steps = static_cast<std::uint32_t>(d.reflection_steps),
		.foam_speed = limits.foam_speed,
		.streak_time = limits.streak_time,
	};
	fluid::heightfield_render_view pool;
	if (fluid_s->basin_view) {
		const fluid::basin_render_view& basin = *fluid_s->basin_view;
		pool = basin.buffers;
		pc.sheet = 1;
		pc.grid_x = basin.x;
		pc.origin = point(basin.min);
		pc.cell = quantity_cast<length>(basin.cell);
		pc.grid_z = basin.z;
		pc.body_count = basin.buffers.body_count;
		pc.region_i0 = basin.region.i0;
		pc.region_i1 = basin.region.i1;
		pc.region_k0 = basin.region.k0;
		pc.region_k1 = basin.region.k1;
	}

	{
		auto rec = co_await gpu::pass<particle_splat_pass>(pass_out)
			.pipeline(d.bounds_pipeline)
			.after<^^camera_latch::frame, ^^copy_pass, ^^fluid::pbf_step_stage, ^^fluid::exchange_step_stage>();
		rec.dispatch<bounds_entry>(
			{
				.tank_min = point(particles.min),
				.reach = radius * 2.f * limits.splat_scale,
				.tank_max = point(particles.max),
				.margin = limits.rect_margin,
				.extent = ext,
				.tile = limits.rect_tile,
			},
			{ .camera_ubo = latch_s.camera_buffers[frame_index], .rect = d.particle_rect },
			gpu::group_count<bounds_entry>(1u)
		);
		const gpu::entry_binding_args<splat_entry> binned{
			.camera_ubo = latch_s.camera_buffers[frame_index],
			.positions = particles.buffers.positions,
			.velocities = particles.buffers.velocities,
			.liquid_slots = particles.buffers.liquid_slots,
			.control = particles.buffers.control,
			.packed = d.packed,
			.thickness = d.thickness,
			.foam = d.foam,
			.scene_depth_in = d.scene_depth,
			.rect = d.particle_rect,
			.bin_counts = d.bin_counts,
			.bin_ends = d.bin_ends,
			.bin_list = d.bin_list,
		};
		rec.fill_buffer(d.bin_counts, 0, d.bin_counts.size_bytes());
		rec.bind(d.bin_count_pipeline);
		rec.dispatch<bin_count_entry>(
			pc,
			binned,
			gpu::group_count<bin_count_entry>(fluid::pbf.particle_budget)
		);
		rec.bind(d.bin_scan_pipeline);
		rec.dispatch<bin_scan_entry>(
			pc,
			{ .rect = d.particle_rect, .bin_counts = d.bin_counts, .bin_ends = d.bin_ends },
			gpu::group_count<bin_scan_entry>(bins.bin_scan_threads)
		);
		rec.bind(d.bin_fill_pipeline);
		rec.dispatch<bin_fill_entry>(
			pc,
			binned,
			gpu::group_count<bin_fill_entry>(fluid::pbf.particle_budget)
		);
		rec.bind(d.splat_pipeline);
		rec.push_bindings<splat_entry>(pc, binned);
		rec.dispatch_indirect(d.particle_rect, bins.rect_bin_word * sizeof(std::uint32_t));
	}
	{
		auto rec = co_await gpu::pass<particle_smooth_pass>(pass_out)
			.pipeline(d.smooth_pipeline)
			.after<^^particle_splat_pass, ^^surface_pass>();
		for (std::uint32_t pass = 0; pass < 1 + 2 * limits.smoothing_passes; ++pass) {
			const bool to_front = pass % 2 == 0;
			auto step = pc;
			step.mode = pass;
			rec.push_bindings<smooth_entry>(
				step,
				{
					.camera_ubo = latch_s.camera_buffers[frame_index],
					.packed = d.packed,
					.smooth_in = to_front ? d.smooth_back : d.smooth_front,
					.smooth_out = to_front ? d.smooth_front : d.smooth_back,
					.rect = d.particle_rect,
					.sheet_in = d.sheet_depth,
				}
			);
			rec.dispatch_indirect(d.particle_rect);
		}
	}

	auto rec = co_await gpu::pass<particle_composite_pass>(pass_out)
		.pipeline(d.composite_pipeline)
		.color(gpu::load_color(gpu_s.render_graph->framebuffer_image<targets::hdr_color>()))
		.after<^^particle_smooth_pass, ^^surface_pass>()
		.extends<^^sky::frame>();
	rec.set_viewport(ext);
	rec.set_scissor(ext);
	rec.push_bindings<composite_entry>(
		pc,
		{
			.camera_ubo = latch_s.camera_buffers[frame_index],
			.packed = d.packed,
			.thickness = d.thickness,
			.foam = d.foam,
			.smooth_in = d.smooth_front,
			.optics = d.optics,
			.scene_color_in = d.scene_color,
			.scene_depth_in = d.scene_depth,
			.rect = d.particle_rect,
			.depth = pool.depth,
			.bed = pool.bed,
			.slots = pool.slots,
			.gate = pool.gate,
			.lift = pool.lift,
			.sheet_in = d.sheet_depth,
			.sky_view_in = atm_state.sky_view_lut,
			.sky_view_sampler = atm_state.sky_view_sampler_bindless,
			.atmosphere_ubo = atm_state.atmosphere_ubo_buffer,
		}
	);
	rec.draw(3);
}
