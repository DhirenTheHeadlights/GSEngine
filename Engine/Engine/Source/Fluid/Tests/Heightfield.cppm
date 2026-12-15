export module gse.tests.fluid_heightfield;

import std;

import gse.concurrency;
import gse.fluid;
import gse.math;
import gse.physics;
import gse.test;

export namespace gse::tests::fluid_heightfield {
	[[= test::unit{ .tags = "fluid" }]]
	auto bed_rasterises_a_box_top_under_its_columns(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "fluid" }]]
	auto still_level_fills_each_column_to_the_surface(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "fluid" }]]
	auto edge_points_resolve_to_their_side(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "fluid" }]]
	auto a_turned_box_covers_its_diamond_and_not_the_cells_beside_it(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "fluid" }]]
	auto a_body_spreads_its_lift_by_the_taper_its_plan_allows(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "fluid" }]]
	auto a_box_on_any_face_stands_on_its_upright_side(
		test::context& ctx
	) -> void;
}

namespace gse::tests::fluid_heightfield {
	constexpr double bed_tolerance = 1e-6;
	constexpr double cover_tolerance = 1e-5;

	auto square_basin() -> fluid::fluid_basin;

	auto wide_basin() -> fluid::fluid_basin;
}

auto gse::tests::fluid_heightfield::square_basin() -> fluid::fluid_basin {
	return {
		.min = vec3<position_t<double>>(meters(0.0), meters(0.0), meters(0.0)),
		.max = vec3<position_t<double>>(meters(1.0), meters(1.0), meters(1.0)),
		.cell = meters(0.1),
		.level = meters(0.5),
	};
}

auto gse::tests::fluid_heightfield::wide_basin() -> fluid::fluid_basin {
	return {
		.min = vec3<position_t<double>>(meters(0.0), meters(0.0), meters(0.0)),
		.max = vec3<position_t<double>>(meters(2.0), meters(1.0), meters(2.0)),
		.cell = meters(0.1),
		.level = meters(0.5),
	};
}

auto gse::tests::fluid_heightfield::bed_rasterises_a_box_top_under_its_columns(test::context& ctx) -> void {
	const physics::transform_component transform{
		.position = vec3<position>(meters(0.5f), meters(0.1f), meters(0.5f)),
	};
	const std::array obstacles{
		fluid::obstacle_of(transform, physics::box_shape{ .size = vec3<displacement>(meters(0.4f), meters(0.2f), meters(0.4f)) }),
	};
	const fluid::fluid_basin basin = square_basin();
	const std::vector<position_t<double>> bed = task::start(
		[&] {
			return fluid::rasterise_bed(basin, obstacles);
		},
		std::thread::hardware_concurrency()
	);

	ctx.expect_eq(bed.size(), std::size_t{ 100 });
	ctx.expect_near(length_t<double>(bed[5 + 10 * 5] - basin.min.y()).as<meters>(), 0.2, bed_tolerance);
	ctx.expect_near(length_t<double>(bed[0] - basin.min.y()).as<meters>(), 0.0, bed_tolerance);
	ctx.expect_near(length_t<double>(bed[2 + 10 * 5] - basin.min.y()).as<meters>(), 0.0, bed_tolerance);
}

auto gse::tests::fluid_heightfield::still_level_fills_each_column_to_the_surface(test::context& ctx) -> void {
	const fluid::fluid_basin basin = square_basin();
	const std::vector<position_t<double>> bed{ basin.min.y(), basin.min.y() + meters(0.2), basin.min.y() + meters(0.7) };
	const std::vector<std::int32_t> depth = fluid::still_depths(basin, bed);

	ctx.expect_eq(depth[0], fluid::depth_units(meters(0.5)));
	ctx.expect_eq(depth[1], fluid::depth_units(meters(0.3)));
	ctx.expect_eq(depth[2], 0);
}

auto gse::tests::fluid_heightfield::edge_points_resolve_to_their_side(test::context& ctx) -> void {
	const fluid::fluid_basin basin = square_basin();
	const auto at = [](const double x, const double z) {
		return vec3<position_t<double>>(meters(x), meters(0.0), meters(z));
	};

	ctx.expect(fluid::side_of(basin, at(-0.05, 0.5)) == fluid::basin_side::west);
	ctx.expect(fluid::side_of(basin, at(1.05, 0.5)) == fluid::basin_side::east);
	ctx.expect(fluid::side_of(basin, at(0.5, -0.05)) == fluid::basin_side::south);
	ctx.expect(fluid::side_of(basin, at(0.5, 1.05)) == fluid::basin_side::north);
	ctx.expect(!fluid::side_of(basin, at(0.5, 0.5)).has_value());
	ctx.expect(!fluid::side_of(basin, at(-0.5, 0.5)).has_value());
	ctx.expect(fluid::inside_basin(basin, at(0.5, 0.5)));
}

auto gse::tests::fluid_heightfield::a_turned_box_covers_its_diamond_and_not_the_cells_beside_it(test::context& ctx) -> void {
	const fluid::fluid_basin basin = wide_basin();
	const vec3<position_t<double>> center(meters(1.0), meters(0.08), meters(1.0));
	const double diagonal = std::sqrt(0.5);
	const fluid::basin_plan plan{
		.size = vec2<length>(meters(0.32f), meters(0.32f)),
		.axis = vec2d(diagonal, -diagonal),
	};
	const std::optional<fluid::basin_cover> cover = fluid::footprint_of(basin, center, plan);
	if (!ctx.expect(cover.has_value())) {
		return;
	}

	const double taper = std::min(static_cast<double>(fluid::heightfield.lift_taper), 3.2);
	const double spread = 1.6 + 0.5 * taper;
	const double reach = spread * 2.0 * diagonal;
	ctx.expect_near(cover->taper, taper, cover_tolerance);
	ctx.expect_eq(cover->cells.i0, static_cast<std::uint32_t>(std::floor(10.0 - reach)));
	ctx.expect_eq(cover->cells.i1, static_cast<std::uint32_t>(std::ceil(10.0 + reach)));
	ctx.expect_eq(cover->cells.k0, static_cast<std::uint32_t>(std::floor(10.0 - reach)));
	ctx.expect_eq(cover->cells.k1, static_cast<std::uint32_t>(std::ceil(10.0 + reach)));
	ctx.expect_near(cover->center[0], 10.0, cover_tolerance);
	ctx.expect_near(cover->half[0], 1.6, cover_tolerance);
	ctx.expect_near(cover->half[1], 1.6, cover_tolerance);
	ctx.expect_near(4.0 * cover->half[0] * cover->half[1], 0.32 * 0.32 / (0.1 * 0.1), cover_tolerance);

	const auto separated = [&](const std::uint32_t i, const std::uint32_t k) {
		const std::array<vec2d, 2> axes{ vec2d(cover->axis[0], cover->axis[1]), vec2d(-cover->axis[1], cover->axis[0]) };
		for (std::size_t a = 0; a < axes.size(); ++a) {
			double low = std::numeric_limits<double>::max();
			double high = std::numeric_limits<double>::lowest();
			for (const auto [di, dk] : { std::pair{ 0.0, 0.0 }, std::pair{ 1.0, 0.0 }, std::pair{ 1.0, 1.0 }, std::pair{ 0.0, 1.0 } }) {
				const vec2d corner(i + di - cover->center[0], k + dk - cover->center[1]);
				const double along = dot(corner, axes[a]);
				low = std::min(low, along);
				high = std::max(high, along);
			}
			if (low >= cover->half[a] + 0.5 * cover->taper || high <= -cover->half[a] - 0.5 * cover->taper) {
				return true;
			}
		}
		return false;
	};
	const std::uint32_t mid_i = (cover->cells.i0 + cover->cells.i1) / 2;
	const std::uint32_t mid_k = (cover->cells.k0 + cover->cells.k1) / 2;
	ctx.expect(separated(cover->cells.i0 - 1, mid_k));
	ctx.expect(separated(cover->cells.i1, mid_k));
	ctx.expect(separated(mid_i, cover->cells.k0 - 1));
	ctx.expect(separated(mid_i, cover->cells.k1));
	ctx.expect(!separated(mid_i, mid_k));

	const std::optional<fluid::basin_cover> square = fluid::footprint_of(basin, center, { .size = plan.size });
	if (!ctx.expect(square.has_value())) {
		return;
	}
	ctx.expect_eq(square->cells.i0, static_cast<std::uint32_t>(std::floor(10.0 - spread)));
	ctx.expect_eq(square->cells.i1, static_cast<std::uint32_t>(std::ceil(10.0 + spread)));
	ctx.expect_near(square->x[0], 10.0 - spread, cover_tolerance);
	ctx.expect_near(square->x[1], 10.0 + spread, cover_tolerance);
}

auto gse::tests::fluid_heightfield::a_body_spreads_its_lift_by_the_taper_its_plan_allows(test::context& ctx) -> void {
	const fluid::fluid_basin basin = wide_basin();
	const vec3<position_t<double>> center(meters(1.0), meters(0.08), meters(1.0));
	const auto taper_of = [&](const float x, const float z) {
		const std::optional<fluid::basin_cover> cover = fluid::footprint_of(basin, center, { .size = vec2<length>(meters(x), meters(z)) });
		return cover ? static_cast<double>(cover->taper) : -1.0;
	};

	ctx.expect_near(taper_of(1.6f, 1.8f), std::min(static_cast<double>(fluid::heightfield.lift_taper), 16.0), cover_tolerance);
	ctx.expect_near(taper_of(0.06f, 0.4f), std::min(static_cast<double>(fluid::heightfield.lift_taper), 0.6), cover_tolerance);
	ctx.expect_near(taper_of(0.4f, 0.06f), std::min(static_cast<double>(fluid::heightfield.lift_taper), 0.6), cover_tolerance);
}

auto gse::tests::fluid_heightfield::a_box_on_any_face_stands_on_its_upright_side(test::context& ctx) -> void {
	const physics::box_shape box{ .size = vec3<displacement>(meters(0.32f), meters(0.16f), meters(0.24f)) };
	const position center = meters(1.f);
	const length width = meters(0.32f);
	const auto shaped = [&](const quat& orientation) {
		return fluid::immersed_shape_of(box, orientation, center, width);
	};

	const std::optional<fluid::immersed_shape> upright = shaped(quat(1.f, 0.f, 0.f, 0.f));
	if (!ctx.expect(upright.has_value())) {
		return;
	}
	ctx.expect_near(upright->height.as<meters>(), 0.16f, 1e-6f);
	ctx.expect_near(upright->bottom.as<meters>(), 0.92f, 1e-6f);
	ctx.expect_near(upright->plan.size.x().as<meters>(), 0.32f, 1e-6f);
	ctx.expect_near(upright->plan.size.y().as<meters>(), 0.24f, 1e-6f);
	ctx.expect_eq(upright->plan.axis.x(), 1.0);
	ctx.expect_eq(upright->plan.axis.y(), 0.0);

	const std::optional<fluid::immersed_shape> on_end = shaped(from_axis_angle(vec3f(0.f, 0.f, 1.f), degrees(90.f)));
	if (!ctx.expect(on_end.has_value())) {
		return;
	}
	ctx.expect_near(on_end->height.as<meters>(), 0.32f, 1e-6f);
	ctx.expect_near(on_end->plan.size.x().as<meters>(), 0.16f, 1e-6f);
	ctx.expect_near(on_end->plan.size.y().as<meters>(), 0.24f, 1e-6f);
	ctx.expect_near(std::abs(on_end->plan.axis.x()), 1.0, 1e-6);

	const std::optional<fluid::immersed_shape> on_side = shaped(from_axis_angle(vec3f(1.f, 0.f, 0.f), degrees(90.f)));
	if (!ctx.expect(on_side.has_value())) {
		return;
	}
	ctx.expect_near(on_side->height.as<meters>(), 0.24f, 1e-6f);
	ctx.expect_near(on_side->plan.size.x().as<meters>(), 0.32f, 1e-6f);
	ctx.expect_near(on_side->plan.size.y().as<meters>(), 0.16f, 1e-6f);
	ctx.expect_near(std::abs(on_side->plan.axis.x()), 1.0, 1e-6);
}
