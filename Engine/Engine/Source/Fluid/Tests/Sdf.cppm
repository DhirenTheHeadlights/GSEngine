export module gse.tests.fluid_boundary;

import gse.concurrency;
import gse.fluid;
import gse.math;
import gse.physics;
import gse.test;
import std;

export namespace gse::tests::fluid_boundary {
	[[= test::unit{ .tags = "fluid" }]]
	auto flat_wall_fraction_matches_the_half_space_integral(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "fluid" }]]
	auto edge_and_corner_fractions_are_the_solid_share(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "fluid" }]]
	auto rotated_box_distance_is_measured_in_its_frame(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "fluid" }]]
	auto body_fraction_matches_the_baked_box_face(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "fluid" }]]
	auto boundary_and_particle_volume_follow_the_tank_spacing(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "fluid" }]]
	auto baked_field_matches_the_per_sample_bake_bit_for_bit(
		test::context& ctx
	) -> void;
}

namespace gse::tests::fluid_boundary {
	constexpr double quadrature_tolerance = 1e-2;
	constexpr double scale_tolerance = 1e-6;

	auto cube_tank() -> fluid::fluid_tank;

	auto cluttered_tank() -> fluid::fluid_tank;

	auto clutter() -> std::vector<fluid::static_obstacle>;

	auto baked(
		const fluid::fluid_tank& tank,
		std::span<const fluid::static_obstacle> obstacles
	) -> fluid::boundary_field;

	auto per_sample_bake(
		const fluid::fluid_tank& tank,
		std::span<const fluid::static_obstacle> obstacles
	) -> fluid::boundary_field;

	auto expect_same_bits(
		test::context& ctx,
		const fluid::boundary_field& actual,
		const fluid::boundary_field& expected
	) -> void;

	auto fraction_at(
		const fluid::boundary_field& field,
		std::uint32_t i,
		std::uint32_t j,
		std::uint32_t k
	) -> double;
}

auto gse::tests::fluid_boundary::cube_tank() -> fluid::fluid_tank {
	return {
		.min = vec3<position_t<double>>(meters(0.0), meters(0.0), meters(0.0)),
		.max = vec3<position_t<double>>(meters(0.1), meters(0.1), meters(0.1)),
	};
}

auto gse::tests::fluid_boundary::fraction_at(const fluid::boundary_field& field, const std::uint32_t i, const std::uint32_t j, const std::uint32_t k) -> double {
	return field.fraction[i + static_cast<std::size_t>(field.grid.x) * (j + static_cast<std::size_t>(field.grid.y) * k)];
}

auto gse::tests::fluid_boundary::baked(const fluid::fluid_tank& tank, const std::span<const fluid::static_obstacle> obstacles) -> fluid::boundary_field {
	return task::start(
		[&] {
			return fluid::bake_boundary(tank, obstacles, fluid::boundary_cell(tank.spacing), fluid::smoothing_radius(tank.spacing));
		},
		std::thread::hardware_concurrency()
	);
}

auto gse::tests::fluid_boundary::flat_wall_fraction_matches_the_half_space_integral(test::context& ctx) -> void {
	const fluid::fluid_tank tank = cube_tank();
	const fluid::boundary_field field = baked(tank, {});
	const std::uint32_t middle = field.grid.y / 2;
	for (std::uint32_t i = 0; i <= 5; ++i) {
		const length_t<double> distance = field.cell * static_cast<double>(i);
		ctx.expect_near(
			fraction_at(field, i, middle, middle),
			fluid::half_space_fraction(distance, fluid::smoothing_radius(tank.spacing)),
			quadrature_tolerance
		);
	}
}

auto gse::tests::fluid_boundary::edge_and_corner_fractions_are_the_solid_share(test::context& ctx) -> void {
	const fluid::boundary_field field = baked(cube_tank(), {});
	const std::uint32_t middle = field.grid.z / 2;
	ctx.expect_near(fraction_at(field, 0, 0, middle), 0.75, quadrature_tolerance);
	ctx.expect_near(fraction_at(field, 0, 0, 0), 0.875, quadrature_tolerance);
}

auto gse::tests::fluid_boundary::rotated_box_distance_is_measured_in_its_frame(test::context& ctx) -> void {
	const physics::transform_component transform{
		.position = vec3<position>(meters(0.05f), meters(0.05f), meters(0.05f)),
		.orientation = from_axis_angle(vec3f(0.f, 0.f, 1.f), degrees(45.f)),
	};
	const fluid::static_obstacle obstacle = fluid::obstacle_of(
		transform,
		physics::box_shape{
			.size = vec3<displacement>(meters(0.02f), meters(0.02f), meters(0.02f)),
		}
	);
	const std::array obstacles{ obstacle };
	const vec3<position_t<double>> above(meters(0.05), meters(0.05) + meters(0.02), meters(0.05));
	const length_t<double> expected = meters(0.02) - meters(0.01) * std::numbers::sqrt2;
	ctx.expect_near(fluid::signed_distance(cube_tank(), obstacles, above), expected, meters(1e-6));
}

auto gse::tests::fluid_boundary::body_fraction_matches_the_baked_box_face(test::context& ctx) -> void {
	const physics::transform_component transform{
		.position = vec3<position>(meters(0.05f), meters(0.05f), meters(0.05f)),
	};
	const fluid::static_obstacle obstacle = fluid::obstacle_of(
		transform,
		physics::box_shape{
			.size = vec3<displacement>(meters(0.04f), meters(0.04f), meters(0.04f)),
		}
	);
	const std::array obstacles{ obstacle };
	const fluid::fluid_tank tank = cube_tank();
	const fluid::boundary_field field = baked(tank, obstacles);
	const std::uint32_t middle = field.grid.y / 2;
	const std::uint32_t face = static_cast<std::uint32_t>(std::round(meters(0.07) / field.cell));
	for (std::uint32_t i = face - 5; i <= face + 5; ++i) {
		const vec3<position_t<double>> node(
			field.cell * static_cast<double>(i),
			meters(0.05),
			meters(0.05)
		);
		const length_t<double> distance = fluid::signed_distance(tank, obstacles, node);
		ctx.expect_near(
			fraction_at(field, i, middle, middle),
			fluid::body_fraction(distance, fluid::smoothing_radius(tank.spacing)),
			quadrature_tolerance
		);
	}
}

auto gse::tests::fluid_boundary::boundary_and_particle_volume_follow_the_tank_spacing(test::context& ctx) -> void {
	const fluid::fluid_tank fine = cube_tank();
	fluid::fluid_tank coarse = fine;
	coarse.max = vec3<position_t<double>>(meters(0.2), meters(0.2), meters(0.2));
	coarse.spacing = fine.spacing * 2.0;

	const fluid::boundary_field fine_field = baked(fine, {});
	const fluid::boundary_field coarse_field = baked(coarse, {});
	ctx.expect_near(coarse_field.cell, fine_field.cell * 2.0, meters(1e-12));
	if (!ctx.expect_eq(coarse_field.fraction.size(), fine_field.fraction.size())) {
		return;
	}
	const double widest = std::ranges::max(std::views::zip_transform(
		[](const float a, const float b) {
			return std::abs(static_cast<double>(a) - static_cast<double>(b));
		},
		fine_field.fraction,
		coarse_field.fraction
	));
	ctx.expect_near(widest, 0.0, scale_tolerance);
	ctx.expect_near(
		fluid::particle_volume(coarse.spacing) / fluid::particle_volume(fine.spacing),
		8.0,
		scale_tolerance
	);
}

auto gse::tests::fluid_boundary::cluttered_tank() -> fluid::fluid_tank {
	return {
		.min = vec3<position_t<double>>(meters(0.0), meters(0.0), meters(0.0)),
		.max = vec3<position_t<double>>(meters(0.32), meters(0.08), meters(0.08)),
		.spacing = millimeters(10.0),
	};
}

auto gse::tests::fluid_boundary::clutter() -> std::vector<fluid::static_obstacle> {
	const auto placed = [](const vec3<position>& at, const quat& orientation, const fluid::obstacle_shape& shape) {
		return fluid::obstacle_of({ .position = at, .orientation = orientation }, shape);
	};
	return {
		placed(
			meters(0.09f, 0.04f, 0.04f),
			quat{},
			physics::box_shape{
				.size = vec3<displacement>(meters(0.14f), meters(0.12f), meters(0.12f)),
			}
		),
		placed(
			meters(0.2f, 0.03f, 0.03f),
			from_axis_angle(vec3f(0.f, 0.f, 1.f), degrees(45.f)),
			physics::box_shape{
				.size = vec3<displacement>(meters(0.03f), meters(0.02f), meters(0.05f)),
			}
		),
		placed(
			meters(0.29f, 0.06f, 0.06f),
			quat{},
			physics::sphere_shape{ .radius = meters(0.025f) }
		),
		placed(
			meters(0.25f, 0.07f, 0.03f),
			from_axis_angle(vec3f(1.f, 0.f, 0.f), degrees(60.f)),
			physics::capsule_shape{ .radius = meters(0.012f), .half_height = meters(0.02f) }
		),
	};
}

auto gse::tests::fluid_boundary::per_sample_bake(const fluid::fluid_tank& tank, const std::span<const fluid::static_obstacle> obstacles) -> fluid::boundary_field {
	const length_t<double> cell = fluid::boundary_cell(tank.spacing);
	const length_t<double> smoothing = fluid::smoothing_radius(tank.spacing);
	const auto nodes = [&](const position_t<double> from, const position_t<double> to) {
		return static_cast<std::uint32_t>(std::ceil((to - from) / cell - 1e-9)) + 1;
	};
	fluid::boundary_field field{
		.grid = {
			.x = nodes(tank.min.x(), tank.max.x()),
			.y = nodes(tank.min.y(), tank.max.y()),
			.z = nodes(tank.min.z(), tank.max.z()),
		},
		.cell = cell,
	};
	const std::size_t count = static_cast<std::size_t>(field.grid.x) * field.grid.y * field.grid.z;
	field.distance.resize(count);
	field.fraction.resize(count);

	const length_t<double> step = cell * 0.5;
	const length_t<double> surface_tie = step * 1e-6;
	const auto reach = static_cast<int>(std::ceil(smoothing / step));
	std::vector<std::array<int, 3>> offsets;
	std::vector<double> weights;
	double total = 0.0;
	for (int k = -reach; k <= reach; ++k) {
		for (int j = -reach; j <= reach; ++j) {
			for (int i = -reach; i <= reach; ++i) {
				const double u2 = static_cast<double>(i * i + j * j + k * k) * (step / smoothing) * (step / smoothing);
				if (u2 >= 1.0) {
					continue;
				}
				const double weight = (1.0 - u2) * (1.0 - u2) * (1.0 - u2);
				offsets.push_back({ i, j, k });
				weights.push_back(weight);
				total += weight;
			}
		}
	}
	for (double& weight : weights) {
		weight /= total;
	}

	const auto node_at = [&](const double i, const double j, const double k) {
		return vec3<position_t<double>>(
			tank.min.x() + cell * i,
			tank.min.y() + cell * j,
			tank.min.z() + cell * k
		);
	};
	for (std::uint32_t k = 0; k < field.grid.z; ++k) {
		for (std::uint32_t j = 0; j < field.grid.y; ++j) {
			for (std::uint32_t i = 0; i < field.grid.x; ++i) {
				const std::size_t index = i + static_cast<std::size_t>(field.grid.x) * (j + static_cast<std::size_t>(field.grid.y) * k);
				const length_t<double> distance = fluid::signed_distance(
					tank,
					obstacles,
					node_at(i, j, k)
				);
				field.distance[index] = quantity_cast<length_t<float, meters>>(distance);
				if (distance >= smoothing) {
					field.fraction[index] = 0.f;
					continue;
				}
				if (distance <= -smoothing) {
					field.fraction[index] = 1.f;
					continue;
				}
				double fraction = 0.0;
				for (const auto [offset, weight] : std::views::zip(offsets, weights)) {
					const length_t<double> at = fluid::signed_distance(
						tank,
						obstacles,
						node_at(
							static_cast<double>(i) + 0.5 * offset[0],
							static_cast<double>(j) + 0.5 * offset[1],
							static_cast<double>(k) + 0.5 * offset[2]
						)
					);
					if (abs(at) <= surface_tie) {
						fraction += 0.5 * weight;
					}
					else if (at < length_t<double>{}) {
						fraction += weight;
					}
				}
				field.fraction[index] = static_cast<float>(fraction);
			}
		}
	}
	return field;
}

auto gse::tests::fluid_boundary::expect_same_bits(test::context& ctx, const fluid::boundary_field& actual, const fluid::boundary_field& expected) -> void {
	ctx.expect_eq(actual.grid.x, expected.grid.x);
	ctx.expect_eq(actual.grid.y, expected.grid.y);
	ctx.expect_eq(actual.grid.z, expected.grid.z);
	const auto distance_bits = [](const length_t<float, meters> distance) {
		return std::bit_cast<std::uint32_t>(distance.as<meters>());
	};
	const auto fraction_bits = [](const float fraction) {
		return std::bit_cast<std::uint32_t>(fraction);
	};
	ctx.expect(
		std::ranges::equal(actual.distance, expected.distance, {}, distance_bits, distance_bits)
	);
	ctx.expect(
		std::ranges::equal(actual.fraction, expected.fraction, {}, fraction_bits, fraction_bits)
	);
}

auto gse::tests::fluid_boundary::baked_field_matches_the_per_sample_bake_bit_for_bit(test::context& ctx) -> void {
	const fluid::fluid_tank tank = cluttered_tank();
	const std::vector<fluid::static_obstacle> obstacles = clutter();
	expect_same_bits(ctx, baked(tank, obstacles), per_sample_bake(tank, obstacles));
}
