export module gse.graphics:precipitation_renderer;

import std;

import gse.concurrency;
import gse.core;
import gse.ecs;
import gse.fluid;
import gse.gpu;
import gse.gpu_record;
import gse.math;
import gse.surface_weather;

import :atmosphere_renderer;
import :camera_latch_renderer;

export namespace gse::renderer::precipitation {
	struct precipitation_limits {
		std::uint32_t capacity = 65536;
		vec3<length> box = vec3<length>(meters(24.f), meters(12.f), meters(24.f));
		double visual_fraction = 0.125;
		velocity snow_fall = meters_per_second(1.f);
		length rain_length = meters(0.35f);
		length rain_width = meters(0.004f);
		length flake_size = meters(0.02f);
		length splash_size = meters(0.05f);
		time splash_time = seconds(0.12f);
	};

	constexpr precipitation_limits limits = {};

	struct stats_pass {};

	struct [[= system_state<"Precipitation">{}]] data {
		gpu::shader_program draw_pipeline;
		gpu::shader_program stats_pipeline;
		gpu::buffer sky_top;
		gpu::buffer stats;
		std::optional<gpu::readback_channel> readback;
		const fluid::sky_map* uploaded = nullptr;
		std::optional<surface_weather::published> weather;
		std::optional<fluid::precipitation_probe_request> shelter;
		time elapsed;
		std::uint64_t frames = 0;
		std::uint64_t generation = 0;
		std::uint64_t collected = 0;
		std::vector<fluid::precipitation_row> rows;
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
		channel_read<surface_weather::published, fluid::precipitation_probe_request> weather_in,
		channel_write<fluid::precipitation_row> rows_out
	) -> async::task<>;

	[[= system_frame{}]]
	auto frame(
		const context& ctx,
		shared_view<gpu::context::data> gpu_s,
		data& d,
		channel_write<gpu::render_pass_request> pass_out,
		shared_view<camera_latch::data> latch_s,
		std::optional<shared_view<fluid::data>> fluid_s,
		shared_view<atmosphere::data> atm_state
	) -> async::task<>;
}
