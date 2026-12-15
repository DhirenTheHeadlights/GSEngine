export module gse.graphics:physics_transform_renderer;

import gse.assets;
import gse.concurrency;
import gse.containers;
import gse.core;
import gse.diag;
import gse.ecs;
import gse.gpu;
import gse.gpu_record;
import gse.os;
import gse.physics;
import gse.time;
import std;

import :geometry_collector;

export namespace gse::renderer::physics_transform {
	struct [[= system_state<"PhysicsTransform">{}, = gpu::requires_capability<^^gpu::backend_capabilities::shader_int64>{}]]
	data {
		gpu::shader_program pipeline;
		bool initialized = false;

		per_frame_resource<gpu::buffer> mapping_buffers;
		std::size_t mapping_buffer_size = 0;
		std::uint32_t cached_mapping_count = 0;

		per_frame_resource<gpu::bindless_handle> body_views;
	};

	[[= system_init{}]]
	auto init(
		context& ctx,
		shared_view<gpu::context::data> gpu_s,
		shared_view<asset::data> assets_s,
		data& d
	) -> async::task<>;

	[[= system_frame{}]]
	auto frame(
		context& ctx,
		shared_view<gpu::context::data> gpu_s,
		data& d,
		channel_write<gpu::render_pass_request> pass_out,
		channel_read<physics::gpu_solver_frame_info, geometry_collector::render_data, physics::interpolation_state> frame_in,
		shared_view<geometry_collector::data> gc_r
	) -> async::task<>;
}
