export module gse.graphics:surface_cover_renderer;

import std;

import gse.concurrency;
import gse.core;
import gse.ecs;
import gse.fluid;
import gse.gpu;
import gse.gpu_record;
import gse.math;
import gse.surface_weather;

export namespace gse::renderer::surface_cover {
	struct cover_limits {
		time drying = seconds(120.f);
		float snow_per_water = 10.f;
	};

	constexpr cover_limits limits = {};

	struct [[= shaders::shader_struct]] cover_cell {
		length held;
		length lying;
		float wetness;
		length top;
		length bed;
	};

	struct cover_pass {};

	struct [[= system_state<"SurfaceCover">{}]] data {
		gpu::shader_program pipeline;
		[[= shared]] gpu::buffer cover;
		[[= shared]] vec2u cells{};
		[[= shared]] vec2<position> min;
		[[= shared]] vec2<length> size;
		[[= shared]] bool active = false;
		std::optional<surface_weather::published> weather;
	};

	[[= system_init{}]]
	auto init(
		context& ctx,
		shared_view<gpu::context::data> gpu_s,
		data& d
	) -> async::task<>;

	[[= system_run<>{}]]
	auto run(
		context& ctx,
		data& d,
		channel_read<surface_weather::published> weather_in
	) -> async::task<>;

	[[= system_frame{}]]
	auto frame(
		const context& ctx,
		shared_view<gpu::context::data> gpu_s,
		data& d,
		channel_write<gpu::render_pass_request> pass_out,
		std::optional<shared_view<fluid::data>> fluid_s
	) -> async::task<>;
}
