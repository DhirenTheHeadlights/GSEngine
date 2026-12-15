export module gse.graphics:mountain_ring;

import gse.math;
import std;

import :mesh;
import :primitive_specs;

export namespace gse {
	auto build_mountain_ring_meshes(
		const mountain_ring_shape& shape
	) -> std::vector<mesh_data>;
}
