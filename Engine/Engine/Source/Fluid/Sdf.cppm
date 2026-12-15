export module gse.fluid:sdf;

import std;

import gse.math;
import gse.physics;

export namespace gse::fluid {
	enum class depth_boundary : std::uint8_t {
		wall,
		periodic
	};

	enum class region_border : std::uint8_t {
		walled,
		exchanging
	};

	struct fluid_tank {
		vec3<position_t<double>> min;
		vec3<position_t<double>> max;
		depth_boundary depth = depth_boundary::wall;
		bool held = false;
		length_t<double> spacing = millimeters(5.0);
		std::optional<std::uint32_t> substeps;
		std::optional<std::uint32_t> iterations;
		region_border border = region_border::walled;
	};

	using obstacle_shape = std::variant<physics::box_shape, physics::sphere_shape, physics::capsule_shape>;

	struct static_obstacle {
		vec3<position_t<double>> center;
		vec3d axis_x;
		vec3d axis_y;
		vec3d axis_z;
		obstacle_shape shape;
	};

	struct boundary_grid {
		std::uint32_t x = 0;
		std::uint32_t y = 0;
		std::uint32_t z = 0;
	};

	struct boundary_field {
		boundary_grid grid;
		length_t<double> cell;
		std::vector<length_t<float, meters>> distance;
		std::vector<float> fraction;
	};

	auto half_space_fraction(
		length_t<double> distance,
		length_t<double> smoothing
	) -> double;

	auto body_fraction(
		length_t<double> distance,
		length_t<double> smoothing
	) -> double;

	auto obstacle_of(
		const physics::transform_component& transform,
		const obstacle_shape& shape
	) -> static_obstacle;

	auto signed_distance(
		const fluid_tank& tank,
		std::span<const static_obstacle> obstacles,
		const vec3<position_t<double>>& p
	) -> length_t<double>;

	auto bake_boundary(
		const fluid_tank& tank,
		std::span<const static_obstacle> obstacles,
		length_t<double> cell,
		length_t<double> smoothing
	) -> boundary_field;
}
