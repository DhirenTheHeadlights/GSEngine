export module gse.graphics:primitive_resolver;

import gse.assets;
import gse.concurrency;
import gse.ecs;
import gse.gpu;
import gse.physics;

import :primitive_specs;
import :primitives;
import :render_component;

export namespace gse::primitive_resolver {
	struct [[= namespace_gates{}, = requires_setting<^^launch::data::render, true>{}, = gpu::requires_capability<^^gpu::backend_capabilities::shader_target>{}]]
	gates {};

	struct [[= system_state<"PrimitiveResolver">{}]] data {};

	[[= system_run<>{}]]
	auto ensure_renders(
		context& ctx,
		write<primitive_box_spec> boxes,
		write<primitive_sphere_spec> spheres,
		write<primitive_cylinder_spec> cylinders,
		write<primitive_mountain_ring_spec> mountain_rings,
		write<primitive_hull_spec> hulls
	) -> async::task<>;

	[[= system_run<1>{}]]
	auto populate(
		context& ctx,
		const primitives::data& prims,
		shared_view<asset::data> assets,
		write<primitive_box_spec> boxes,
		write<primitive_sphere_spec> spheres,
		write<primitive_cylinder_spec> cylinders,
		write<primitive_mountain_ring_spec> mountain_rings,
		write<primitive_hull_spec> hulls,
		read<physics::hull_definition> hull_definitions,
		write<render_component> renders
	) -> async::task<>;
}
