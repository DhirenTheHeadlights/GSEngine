module gse.graphics:surface_cover_renderer_impl;

import std;

import gse.concurrency;
import gse.containers;
import gse.core;
import gse.ecs;
import gse.fluid;
import gse.gpu;
import gse.gpu_record;
import gse.math;
import gse.meta;
import gse.surface_weather;
import gse.time;

import :shared_shaders;
import :surface_cover_renderer;

namespace gse::renderer::surface_cover {
	struct [[= shaders::shader_struct]] cover_push_constants {
		std::uint32_t grid_x;
		std::uint32_t grid_z;
		length depth_unit;
		length dry_depth;
		float dry_step;
		float snow_per_water;
		std::uint32_t raining;
		std::uint32_t region_i0;
		std::uint32_t region_i1;
		std::uint32_t region_k0;
		std::uint32_t region_k1;
		std::uint32_t body_count;
	};

	struct cover_bindings {
		shaders::ssbo_readonly<std::uint32_t> depth;
		shaders::ssbo_readonly<float> bed;
		shaders::ssbo_readonly<float> lift;
		shaders::ssbo_readonly<std::uint32_t> slots;
		shaders::ssbo_readonly<std::uint32_t> snow;
		shaders::ssbo_readonly<std::uint32_t> open;
		shaders::ssbo_readonly<std::uint32_t> gate;
		shaders::ssbo_readwrite<cover_cell> cover_out;
	};

	using cover_entry = gpu::compute_entry<
		gpu::body_path<"Fluid/surface_cover">,
		gpu::types<type_pack<cover_cell>>,
		gpu::bindings<cover_bindings>,
		gpu::helpers<"Fluid/heightfield_region", "Fluid/heightfield_floor">,
		gpu::threads<8, 8, 1>,
		gpu::push_constant<cover_push_constants>
	>;
}

auto gse::renderer::surface_cover::init(context& ctx, const shared_view<gpu::context::data> gpu_s, data& d) -> async::task<> {
	d.pipeline = gpu::build_compute_program(*gpu_s.device, cover_entry::pod);
	return {};
}

auto gse::renderer::surface_cover::run(context& ctx, data& d, const channel_read<surface_weather::published> weather_in) -> async::task<> {
	for (const surface_weather::published& weather : weather_in.of<surface_weather::published>()) {
		d.weather = weather;
	}
	return {};
}

auto gse::renderer::surface_cover::frame(const context& ctx, const shared_view<gpu::context::data> gpu_s, data& d, const channel_write<gpu::render_pass_request> pass_out, const std::optional<shared_view<fluid::data>> fluid_s) -> async::task<> {
	if (!gpu_s.render_graph->frame_in_progress() || !fluid_s || !fluid_s->basin_view) {
		co_return;
	}
	const fluid::basin_render_view& basin = *fluid_s->basin_view;
	const auto metres = [](const auto value) {
		return quantity_cast<length>(value);
	};

	if (!d.cover.valid()) {
		d.cover = gpu_s.device->create_buffer<cover_cell>(
			static_cast<std::size_t>(basin.x) * basin.z,
			{
				.usage = { gpu::buffer_flag::storage, gpu::buffer_flag::transfer_dst },
				.device_local = true,
			},
			"surface_cover.cover"
		);
		d.cells = vec2u{ basin.x, basin.z };
		d.min = vec2<position>(metres(basin.min.x() - position_t<double>{}) + position{}, metres(basin.min.z() - position_t<double>{}) + position{});
		d.size = vec2<length>(metres(basin.cell) * static_cast<float>(basin.x), metres(basin.cell) * static_cast<float>(basin.z));
	}

	const bool raining = d.weather && d.weather->rain + d.weather->freezing_rain > velocity_t<double>{};
	auto rec = co_await gpu::pass<cover_pass>(pass_out)
		.pipeline(d.pipeline)
		.after<^^fluid::heightfield_step_stage, ^^fluid::exchange_step_stage>();
	if (!d.active) {
		rec.fill_buffer(d.cover, 0, d.cover.size_bytes());
	}
	rec.dispatch<cover_entry>(
		{
			.grid_x = basin.x,
			.grid_z = basin.z,
			.depth_unit = metres(fluid::depth_unit()),
			.dry_depth = metres(fluid::dry_depth()),
			.dry_step = system_clock::dt<time>() / limits.drying,
			.snow_per_water = limits.snow_per_water,
			.raining = raining ? 1u : 0u,
			.region_i0 = basin.region.i0,
			.region_i1 = basin.region.i1,
			.region_k0 = basin.region.k0,
			.region_k1 = basin.region.k1,
			.body_count = basin.buffers.body_count,
		},
		{
			.depth = basin.buffers.depth,
			.bed = basin.buffers.bed,
			.lift = basin.buffers.lift,
			.slots = basin.buffers.slots,
			.snow = basin.buffers.snow,
			.open = basin.buffers.open,
			.gate = basin.buffers.gate,
			.cover_out = d.cover,
		},
		gpu::group_count<cover_entry>(d.cells)
	);
	d.active = true;
}
