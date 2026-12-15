export module gse.graphics:liquid_renderer;

import gse.assets;
import gse.concurrency;
import gse.core;
import gse.ecs;
import gse.fluid;
import gse.gpu;
import gse.gpu_record;
import gse.math;
import std;

import :atmosphere_renderer;
import :camera_latch_renderer;

export namespace gse::renderer::liquid {
	struct [[= shaders::shader_struct]] liquid_optic {
		vec3<inverse_length> absorption;
		float refractive_index;
		vec3<inverse_length> scattering;
		float foam;
	};

	struct liquid_limits {
		std::uint32_t optic_slots = fluid::heightfield.liquid_slots + fluid::pbf.liquid_slots;
		std::uint32_t particle_optic_base = fluid::heightfield.liquid_slots;
		velocity foam_speed = meters_per_second(1.6f);
		length ice_opaque = meters(0.01f);
		length film_depth = meters(0.001f);
		std::uint32_t smoothing_passes = 4;
		float smooth_reach_spacings = 3.f;
		length smooth_reach_floor = meters(0.05f);
		length smooth_depth_floor = meters(0.03f);
		float splat_scale = 1.85f;
		time streak_time = seconds(1.f / 60.f);
		std::uint32_t smooth_taps = 24;
		float thickness_scale = 100000.f;
		std::uint32_t rect_words = 11;
		std::uint32_t rect_tile = 8;
		std::uint32_t rect_margin = 2;
	};

	constexpr liquid_limits limits = {};

	struct copy_pass {};
	struct surface_pass {};
	struct particle_splat_pass {};
	struct particle_smooth_pass {};
	struct particle_composite_pass {};

	struct [[= system_state<"Liquid">{}, = settings::category<"Liquid">{}]] data {
		[[
			= settings::describe<
				"Steps each liquid pixel marches through the screen looking for a reflected "
				"object before it falls back to the sky. 24 is the reference look. The march "
				"is about half the cost of the liquid surface pass and scales with the step "
				"count; fewer steps miss thin reflected objects and band the edges of the ones "
				"they find."
			>{},
			= settings::range<4, 24>{},
			= settings::hot_reloadable
		]]
		int reflection_steps = 24;

		gpu::shader_program copy_pipeline;
		gpu::shader_program surface_pipeline;
		gpu::shader_program bounds_pipeline;
		gpu::shader_program bin_count_pipeline;
		gpu::shader_program bin_scan_pipeline;
		gpu::shader_program bin_fill_pipeline;
		gpu::shader_program splat_pipeline;
		gpu::shader_program smooth_pipeline;
		gpu::shader_program composite_pipeline;

		gpu::image scene_color;
		gpu::image sheet_depth;
		gpu::bindless_handle hdr_view;
		gpu::bindless_handle depth_view;

		gpu::buffer scene_depth;
		gpu::buffer packed;
		gpu::buffer thickness;
		gpu::buffer foam;
		gpu::buffer smooth_front;
		gpu::buffer smooth_back;
		gpu::buffer particle_rect;
		gpu::buffer bin_counts;
		gpu::buffer bin_ends;
		gpu::buffer bin_list;
		gpu::buffer optics;

		std::array<id, limits.optic_slots> optic_ids{};
		std::array<bool, limits.optic_slots> optic_loaded{};
	};

	[[= system_init{}]]
	auto init(
		context& ctx,
		shared_view<gpu::context::data> gpu_s,
		data& d
	) -> async::task<>;

	[[= system_frame{}]]
	auto frame(
		const context& ctx,
		shared_view<gpu::context::data> gpu_s,
		data& d,
		channel_write<gpu::render_pass_request> pass_out,
		shared_view<camera_latch::data> latch_s,
		std::optional<shared_view<fluid::data>> fluid_s,
		shared_view<asset::data> assets_s,
		shared_view<atmosphere::data> atm_state
	) -> async::task<>;
}
