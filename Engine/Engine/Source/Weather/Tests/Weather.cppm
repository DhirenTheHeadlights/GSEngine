export module gse.tests.weather;

import std;

import gse.config;
import gse.core;
import gse.math;
import gse.meta;
import gse.test;
import gse.weather;

export namespace gse::tests::weather {
	[[= test::unit{ .tags = "weather" }]]
	auto kepler_equation_is_solved(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto orbit_returns_after_one_period(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto eccentric_orbit_spans_periapsis_to_apoapsis(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto irradiance_follows_the_inverse_square(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto twin_stars_balance_about_their_centre(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto star_crosses_the_sky_from_east_to_west(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto tilt_moves_the_overhead_star_off_the_equator(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto clock_steps_agree_across_time_scales(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto trace_samples_fall_on_multiples_of_the_interval(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto hash_units_continues_the_stable_id(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto climate_fingerprints_follow_the_description_and_the_model(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto climate_goes_stale_when_either_fingerprint_moves(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto climate_continues_a_whole_number_of_years_back(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto bake_settles_only_on_balanced_years_in_a_row(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto climate_run_stops_by_its_own_rule(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto scene_finds_the_climate_the_bake_writes(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto mean_sunlight_spreads_each_star_over_the_sphere(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto moist_start_lays_a_neutral_subsaturated_column_over_its_own_sea(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto land_section_is_read_and_a_bad_patch_is_refused(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto land_covers_the_cells_inside_its_cap(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto land_planet_starts_soil_inside_its_patch_and_sea_outside(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto locked_planet_starts_finite_with_its_night_sea_at_melting(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto thin_land_planet_starts_finite_with_its_water_rich_air(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto land_planet_closes_its_energy_and_water_budgets(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto columns_feel_the_sinking_of_every_dynamics_step(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto map_averages_each_day_skin_range_over_its_days(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto surface_section_is_read_and_a_bad_map_is_refused(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto map_cells_take_their_ground_by_the_larger_part(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto all_sea_map_starts_exactly_as_the_open_ocean(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto terrain_start_keeps_the_air_mass_and_lays_ice_and_mountains(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto terrain_planet_closes_its_energy_and_water_budgets(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto west_longitudes_find_their_own_column(
		test::context& ctx
	) -> void;
}

namespace gse::tests::weather {
	auto sun_like_star() -> gse::weather::star;

	auto circular_orbit(
		length_t<double> radius
	) -> gse::weather::kepler_orbit;

	auto upright_spin() -> gse::weather::spin;

	auto earth_like_system() -> gse::weather::planetary_system;

	auto sunlit_model(
		const gse::weather::planetary_system& system
	) -> gse::weather::global_model;

	auto mean_over_sphere(
		const gse::weather::planetary_system& system
	) -> irradiance_t<double>;

	auto equatorial_patch() -> gse::weather::land_patch;

	auto planet_source_text(
		std::string_view land
	) -> std::string;

	auto baked_from_text(
		const std::string& text
	) -> std::optional<gse::weather::planetary_system>;

	auto lands_of(
		const gse::weather::moist_physics& physics
	) -> std::size_t;

	auto stepped_skin(
		gse::weather::map_tally& tally,
		gse::weather::column& c,
		temperature_t<double> skin,
		time_t<double> step
	) -> void;

	auto small_grid_constants() -> gse::weather::dynamics_constants;

	auto empty_map(
		const gse::weather::sphere_grid& grid
	) -> gse::weather::surface_map;

	auto terrain_system() -> gse::weather::planetary_system;
}

auto gse::tests::weather::sun_like_star() -> gse::weather::star {
	return {
		.mass = kilograms(1.98841e30),
		.luminosity = watts(3.828e26),
	};
}

auto gse::tests::weather::circular_orbit(const length_t<double> radius) -> gse::weather::kepler_orbit {
	return {
		.semi_major_axis = radius,
	};
}

auto gse::tests::weather::upright_spin() -> gse::weather::spin {
	return {
		.tilt = degrees(0.0),
		.pole_longitude = degrees(90.0),
		.rotation_period = hours(24.0),
		.meridian_at_epoch = degrees(180.0),
	};
}

auto gse::tests::weather::earth_like_system() -> gse::weather::planetary_system {
	return {
		.primary = sun_like_star(),
		.orbit = circular_orbit(astronomical_units(1.0)),
		.rotation = upright_spin(),
		.mass = kilograms(5.9722e24),
		.radius = kilometers(6371.0),
		.atmosphere = {
			.specific_gas_constant = joules_per_kilogram_kelvin(287.05),
			.specific_heat = joules_per_kilogram_kelvin(1004.7),
			.greenhouse = 1.0,
		},
		.atmosphere_mass = kilograms(5.148e18),
		.ocean = {
			.surface_layer_depth = meters(50.0),
		},
	};
}

auto gse::tests::weather::sunlit_model(const gse::weather::planetary_system& system) -> gse::weather::global_model {
	return gse::weather::make_global_model(small_grid_constants(), gse::weather::global_world_of(system));
}

auto gse::tests::weather::mean_over_sphere(const gse::weather::planetary_system& system) -> irradiance_t<double> {
	const gse::weather::global_model model = sunlit_model(system);
	const gse::weather::sphere_grid& grid = model.grid;
	const std::vector<irradiance_t<double>> sunlight = gse::weather::mean_top_sunlight(system, grid, gse::weather::row_schedule::in_turn);
	power_t<double> arriving;
	area_t<double> area;
	for (std::size_t row = 0; row < grid.rows; ++row) {
		for (std::size_t column = 0; column < grid.columns; ++column) {
			arriving += sunlight[gse::weather::cell_at(grid, row, column)] * grid.cell_area[row];
			area += grid.cell_area[row];
		}
	}
	return arriving / area;
}

auto gse::tests::weather::equatorial_patch() -> gse::weather::land_patch {
	return {
		.centre_latitude = degrees(0.0),
		.centre_longitude = degrees(0.0),
		.radius = degrees(20.0),
	};
}

auto gse::tests::weather::planet_source_text(const std::string_view land) -> std::string {
	return std::format(
		"[Star]\nmass = 1.98840987e30 kg\nluminosity = 3.828e26 W\n"
		"[Orbit]\nsemi_major_axis = 1 au\neccentricity = 0.0167\ninclination = 0 deg\nascending_node = 0 deg\nperiapsis_argument = 103 deg\nmean_anomaly_at_epoch = 357 deg\n"
		"[Spin]\ntilt = 23.44 deg\npole_longitude = 90 deg\nrotation_period = 86164 s\nmeridian_at_epoch = 100 deg\n"
		"[Planet]\nmass = 5.97217e24 kg\nradius = 6371 km\n"
		"[Atmosphere]\nspecific_gas_constant = 287.05 J/(kg-K)\nspecific_heat = 1004.7 J/(kg-K)\ngreenhouse = 1\nmass = 5.148e18 kg\n"
		"[Ocean]\nsurface_layer_depth = 50 m\n"
		"{}",
		land
	);
}

auto gse::tests::weather::baked_from_text(const std::string& text) -> std::optional<gse::weather::planetary_system> {
	const std::filesystem::path path = std::filesystem::temp_directory_path() / "gse_weather_land_test.planet";
	{
		std::ofstream file(path, std::ios::binary | std::ios::trunc);
		file << text;
	}
	gse::weather::planet::baked out;
	const bool baked = gse::weather::bake(path, out);
	std::filesystem::remove(path);
	return baked ? std::optional(out.system) : std::nullopt;
}

auto gse::tests::weather::lands_of(const gse::weather::moist_physics& physics) -> std::size_t {
	return static_cast<std::size_t>(std::ranges::count_if(physics.bases, [](const gse::weather::column_base& base) {
		return std::holds_alternative<gse::weather::soil_ground>(base.ground);
	}));
}

auto gse::tests::weather::stepped_skin(gse::weather::map_tally& tally, gse::weather::column& c, const temperature_t<double> skin, const time_t<double> step) -> void {
	gse::weather::set_skins(c.base, skin);
	c.base.screen_temperature = skin;
	const gse::weather::budget_mark opened = gse::weather::budget_mark_of(c.base);
	const gse::weather::model_constants constants{};
	const gse::weather::cell_sample sample = gse::weather::sample_cell(c, gse::weather::column_world_of(earth_like_system()), constants);
	gse::weather::tally_map_cell(tally, c, sample, opened, {}, constants, step);
}

auto gse::tests::weather::small_grid_constants() -> gse::weather::dynamics_constants {
	return {
		.columns = 24,
		.rows = 48,
	};
}

auto gse::tests::weather::empty_map(const gse::weather::sphere_grid& grid) -> gse::weather::surface_map {
	const std::size_t cells = grid.rows * grid.columns;
	return {
		.columns = grid.columns,
		.rows = grid.rows,
		.land = std::vector<double>(cells),
		.ice = std::vector<double>(cells),
		.height = std::vector<length_t<double>>(cells),
	};
}

auto gse::tests::weather::terrain_system() -> gse::weather::planetary_system {
	gse::weather::planetary_system system = earth_like_system();
	const gse::weather::sphere_grid grid = gse::weather::make_sphere_grid(small_grid_constants(), system.radius);
	gse::weather::surface_map map = empty_map(grid);
	for (std::size_t row = 0; row < grid.rows; ++row) {
		for (std::size_t column = 0; column < grid.columns; ++column) {
			const std::size_t cell = gse::weather::cell_at(grid, row, column);
			if (row < 3) {
				map.land[cell] = 1.0;
				map.ice[cell] = 1.0;
				map.height[cell] = meters(2500.0);
			}
			else if (row >= 30 && row < 34 && column >= 2 && column < 6) {
				map.land[cell] = 1.0;
				map.height[cell] = meters(3000.0);
			}
			else if (row == 26) {
				map.land[cell] = 0.3;
				map.height[cell] = meters(500.0);
			}
		}
	}
	system.surface = std::move(map);
	return system;
}

auto gse::tests::weather::kepler_equation_is_solved(test::context& ctx) -> void {
	const angle_t<double> tolerance = radians(1e-12);
	for (const double eccentricity : { 0.0, 0.0167, 0.1, 0.4, 0.85 }) {
		for (const double mean_degrees : { -170.0, -90.0, -1.0, 0.0, 0.5, 45.0, 120.0, 179.0 }) {
			const angle_t<double> mean = degrees(mean_degrees);
			const angle_t<double> eccentric = gse::weather::eccentric_anomaly(mean, eccentricity);
			ctx.expect_near(eccentric - radians(eccentricity * sin(eccentric)), mean, tolerance);
		}
	}
}

auto gse::tests::weather::orbit_returns_after_one_period(test::context& ctx) -> void {
	const auto attraction = gse::weather::newtonian_constant() * sun_like_star().mass;
	const length_t<double> radius = astronomical_units(1.0);
	const time_t<double> period = gse::weather::orbital_period(radius, attraction);
	ctx.expect_near(period, days(365.2569), days(0.001));

	const auto orbit = circular_orbit(radius);
	const length_t<double> tolerance = meters(10.0);
	const auto start = gse::weather::orbit_position(orbit, attraction, seconds(0.0));
	const auto quarter = gse::weather::orbit_position(orbit, attraction, period * 0.25);
	const auto whole = gse::weather::orbit_position(orbit, attraction, period);

	ctx.expect_near(start.x(), radius, tolerance);
	ctx.expect_near(start.y(), meters(0.0), tolerance);
	ctx.expect_near(quarter.x(), meters(0.0), tolerance);
	ctx.expect_near(quarter.y(), radius, tolerance);
	ctx.expect_near(magnitude(whole - start), meters(0.0), tolerance);
}

auto gse::tests::weather::eccentric_orbit_spans_periapsis_to_apoapsis(test::context& ctx) -> void {
	const auto attraction = gse::weather::newtonian_constant() * sun_like_star().mass;
	const angle_t<double> right_angle = radians(std::numbers::pi / 2.0);
	const gse::weather::kepler_orbit orbit{
		.semi_major_axis = astronomical_units(1.0),
		.eccentricity = 0.4,
		.inclination = right_angle,
		.ascending_node = right_angle,
	};
	const time_t<double> period = gse::weather::orbital_period(orbit.semi_major_axis, attraction);
	const length_t<double> tolerance = meters(10.0);

	const auto nearest = gse::weather::orbit_position(orbit, attraction, seconds(0.0));
	const auto farthest = gse::weather::orbit_position(orbit, attraction, period * 0.5);
	const auto rising = gse::weather::orbit_position(orbit, attraction, period * 0.2);

	ctx.expect_near(nearest.y(), astronomical_units(0.6), tolerance);
	ctx.expect_near(farthest.y(), astronomical_units(-1.4), tolerance);
	ctx.expect_near(rising.x(), meters(0.0), tolerance);
	ctx.expect(rising.z() > meters(0.0));
}

auto gse::tests::weather::irradiance_follows_the_inverse_square(test::context& ctx) -> void {
	const irradiance_t<double> tolerance = watts_per_square_meter(0.1);
	const auto at = [](const length_t<double> radius) {
		const gse::weather::planetary_system system{
			.primary = sun_like_star(),
			.orbit = circular_orbit(radius),
			.rotation = upright_spin(),
			.mass = kilograms(5.9722e24),
		};
		return gse::weather::star_sights(system, days(40.0));
	};

	const auto near = at(astronomical_units(1.0));
	const auto far = at(astronomical_units(2.0));
	if (!ctx.expect_eq(near.size(), std::size_t{ 1 }) || !ctx.expect_eq(far.size(), std::size_t{ 1 })) {
		return;
	}
	ctx.expect_near(near[0].normal_irradiance, watts_per_square_meter(1361.17), tolerance);
	ctx.expect_near(far[0].normal_irradiance, near[0].normal_irradiance * 0.25, tolerance);
	ctx.expect_near(near[0].distance, astronomical_units(1.0), meters(10.0));
}

auto gse::tests::weather::twin_stars_balance_about_their_centre(test::context& ctx) -> void {
	const gse::weather::star heavy{
		.mass = kilograms(1.6e30),
		.luminosity = watts(2.4e26),
	};
	const gse::weather::star light{
		.mass = kilograms(0.4e30),
		.luminosity = watts(0.6e26),
	};
	const gse::weather::planetary_system system{
		.primary = heavy,
		.companion = gse::weather::companion_star{
			.body = light,
			.orbit = circular_orbit(astronomical_units(0.1)),
		},
		.orbit = circular_orbit(astronomical_units(1.0)),
		.rotation = upright_spin(),
		.mass = kilograms(5.9722e24),
	};

	const auto sights = gse::weather::star_sights(system, seconds(0.0));
	if (!ctx.expect_eq(sights.size(), std::size_t{ 2 })) {
		return;
	}
	const length_t<double> tolerance = meters(10.0);
	ctx.expect_near(sights[0].distance, astronomical_units(1.02), tolerance);
	ctx.expect_near(sights[1].distance, astronomical_units(0.92), tolerance);
	ctx.expect_near(sights[0].toward.x(), -1.0, 1e-12);
	ctx.expect_near(sights[1].toward.x(), -1.0, 1e-12);
	ctx.expect_near(sights[1].normal_irradiance / sights[0].normal_irradiance, 0.25 * (1.02 * 1.02) / (0.92 * 0.92), 1e-9);
}

auto gse::tests::weather::star_crosses_the_sky_from_east_to_west(test::context& ctx) -> void {
	const angle_t<double> tolerance = degrees(1e-3);
	const gse::weather::spin rotation = upright_spin();
	const vec3d toward(-1.0, 0.0, 0.0);
	const auto seen_from = [&](const angle_t<double> latitude, const angle_t<double> longitude, const time_t<double> at) {
		const gse::weather::site_location site{
			.latitude = latitude,
			.longitude = longitude,
		};
		return gse::weather::sky_position_in(gse::weather::local_frame_of(rotation, site, at), toward);
	};

	ctx.expect_near(seen_from(degrees(0.0), degrees(0.0), seconds(0.0)).elevation, degrees(90.0), tolerance);

	const auto morning = seen_from(degrees(0.0), degrees(-90.0), seconds(0.0));
	ctx.expect_near(morning.elevation, degrees(0.0), tolerance);
	ctx.expect_near(morning.azimuth, degrees(90.0), tolerance);

	const auto evening = seen_from(degrees(0.0), degrees(0.0), hours(6.0));
	ctx.expect_near(evening.elevation, degrees(0.0), tolerance);
	ctx.expect_near(evening.azimuth, degrees(270.0), tolerance);

	const auto northern_noon = seen_from(degrees(45.0), degrees(0.0), seconds(0.0));
	ctx.expect_near(northern_noon.elevation, degrees(45.0), tolerance);
	ctx.expect_near(northern_noon.azimuth, degrees(180.0), tolerance);

	ctx.expect_near(seen_from(degrees(0.0), degrees(0.0), hours(12.0)).elevation, degrees(-90.0), tolerance);
}

auto gse::tests::weather::tilt_moves_the_overhead_star_off_the_equator(test::context& ctx) -> void {
	const angle_t<double> tolerance = degrees(1e-3);
	const gse::weather::spin rotation{
		.tilt = degrees(30.0),
		.pole_longitude = degrees(180.0),
		.rotation_period = hours(24.0),
		.meridian_at_epoch = degrees(90.0),
	};
	const vec3d toward(-1.0, 0.0, 0.0);
	const auto seen_from = [&](const angle_t<double> latitude) {
		const gse::weather::site_location site{
			.latitude = latitude,
		};
		return gse::weather::sky_position_in(gse::weather::local_frame_of(rotation, site, seconds(0.0)), toward);
	};

	ctx.expect_near(seen_from(degrees(30.0)).elevation, degrees(90.0), tolerance);

	const auto farther_north = seen_from(degrees(60.0));
	ctx.expect_near(farther_north.elevation, degrees(60.0), tolerance);
	ctx.expect_near(farther_north.azimuth, degrees(180.0), tolerance);

	ctx.expect_near(seen_from(degrees(-60.0)).elevation, degrees(0.0), tolerance);
	ctx.expect_near(gse::weather::horizontal_irradiance(watts_per_square_meter(1000.0), seen_from(degrees(60.0)).elevation), watts_per_square_meter(866.025), watts_per_square_meter(0.01));
	ctx.expect_near(gse::weather::horizontal_irradiance(watts_per_square_meter(1000.0), degrees(-10.0)), watts_per_square_meter(0.0), watts_per_square_meter(1e-9));
}

auto gse::tests::weather::clock_steps_agree_across_time_scales(test::context& ctx) -> void {
	const gse::weather::instant real_time = gse::weather::simulated_step(1.0);
	ctx.expect_eq(real_time, gse::weather::instant(nanoseconds(std::int64_t{ 16'666'700 })));
	ctx.expect_eq(gse::weather::simulated_step(3600.0), gse::weather::simulated_step(36.0) * 100);
	ctx.expect_eq(gse::weather::simulated_step(518'400.0), real_time * 518'400);
	ctx.expect_eq(gse::weather::simulated_step(0.0), gse::weather::instant{});
	ctx.expect_near(gse::weather::since_epoch(real_time * 60), seconds(1.000002), nanoseconds(0.5));
}

auto gse::tests::weather::trace_samples_fall_on_multiples_of_the_interval(test::context& ctx) -> void {
	const auto whole_seconds = [](const std::int64_t count) {
		return gse::weather::instant(seconds(count));
	};
	const time_t<double, seconds> minute = seconds(60.0);

	ctx.expect_eq(gse::weather::first_sample(seconds(90.0), minute), whole_seconds(120));
	ctx.expect_eq(gse::weather::first_sample(seconds(120.0), minute), whole_seconds(120));
	ctx.expect_eq(gse::weather::first_sample(seconds(0.0), minute), whole_seconds(0));
	ctx.expect_eq(gse::weather::first_sample(seconds(-90.0), minute), whole_seconds(-60));
	ctx.expect_eq(gse::weather::first_sample(days(171.0) - minutes(30.0), minute), whole_seconds(171 * 86'400 - 1'800));

	const time_t<double, seconds> hour = hours(1.0);
	ctx.expect_eq(gse::weather::first_sample_after(whole_seconds(0), hour), whole_seconds(3'600));
	ctx.expect_eq(gse::weather::first_sample_after(whole_seconds(1'200), hour), whole_seconds(3'600));
	ctx.expect_eq(gse::weather::first_sample_after(whole_seconds(3'600), hour), whole_seconds(7'200));
	ctx.expect_eq(gse::weather::first_sample_after(whole_seconds(-600), hour), whole_seconds(0));
}

auto gse::tests::weather::hash_units_continues_the_stable_id(test::context& ctx) -> void {
	const std::string_view header = "time_s,site\n";
	const std::string_view rows = "0.000,London\n3600.000,London\n";
	const std::string whole = std::string(header) + std::string(rows);
	ctx.expect_eq(hash_units(stable_id(header), rows), stable_id(whole));
	ctx.expect_eq(hash_units(stable_id(whole), std::string_view{}), stable_id(whole));
}

auto gse::tests::weather::climate_fingerprints_follow_the_description_and_the_model(test::context& ctx) -> void {
	const gse::weather::planetary_system earth = earth_like_system();
	const std::uint64_t described = gse::weather::description_fingerprint(earth);
	ctx.expect_eq(gse::weather::description_fingerprint(earth_like_system()), described);

	gse::weather::planetary_system farther = earth;
	farther.orbit.semi_major_axis = astronomical_units(1.01);
	gse::weather::planetary_system warmer = earth;
	warmer.atmosphere.greenhouse = 1.1;
	gse::weather::planetary_system shallower = earth;
	shallower.ocean.surface_layer_depth = meters(40.0);
	for (const gse::weather::planetary_system& changed : { farther, warmer, shallower }) {
		ctx.expect(gse::weather::description_fingerprint(changed) != described);
	}

	const gse::weather::model_constants column{};
	const gse::weather::dynamics_constants dynamics{};
	const gse::weather::spin_up_constants spin{};
	const std::uint64_t modelled = gse::weather::model_fingerprint_of(column, dynamics, spin, gse::weather::climate_model_version);
	ctx.expect_eq(gse::weather::model_fingerprint(), modelled);
	ctx.expect(gse::weather::model_fingerprint_of(column, dynamics, spin, gse::weather::climate_model_version + 1) != modelled);

	gse::weather::dynamics_constants stepped = dynamics;
	stepped.step = minutes(20.0);
	ctx.expect(gse::weather::model_fingerprint_of(column, stepped, spin, gse::weather::climate_model_version) != modelled);

	gse::weather::model_constants stretched = column;
	stretched.grid_stretch = 1.5;
	ctx.expect(gse::weather::model_fingerprint_of(stretched, dynamics, spin, gse::weather::climate_model_version) != modelled);

	gse::weather::spin_up_constants longer = spin;
	longer.years += 1;
	ctx.expect(gse::weather::model_fingerprint_of(column, dynamics, longer, gse::weather::climate_model_version) != modelled);
}

auto gse::tests::weather::climate_goes_stale_when_either_fingerprint_moves(test::context& ctx) -> void {
	const gse::weather::planetary_system earth = earth_like_system();
	gse::weather::climate::baked stored{
		.description = gse::weather::description_fingerprint(earth),
		.model = gse::weather::model_fingerprint(),
	};
	ctx.expect(gse::weather::climate_is_current(stored, earth));

	gse::weather::planetary_system spun = earth;
	spun.rotation.rotation_period = hours(12.0);
	ctx.expect(!gse::weather::climate_is_current(stored, spun));

	stored.model += 1;
	ctx.expect(!gse::weather::climate_is_current(stored, earth));
}

auto gse::tests::weather::climate_continues_a_whole_number_of_years_back(test::context& ctx) -> void {
	const gse::weather::planetary_system earth = earth_like_system();
	const time_t<double> year = gse::weather::year_of(earth);
	const time_t<double> step = gse::weather::dynamics_constants{}.step;
	const gse::weather::instant settled_at = quantity_cast<gse::weather::instant>(step * std::ceil(year * 6.0 / step));

	for (const time_t<double> start : { seconds(0.0), year * 3.0, year * 9.0 }) {
		ctx.expect_near(gse::weather::since_epoch(gse::weather::continued_at(settled_at, earth, start)), start, step);
	}
	for (const time_t<double> start : { seconds(0.0), days(100.0), days(4000.0), days(-30.0) }) {
		const time_t<double> at = gse::weather::since_epoch(gse::weather::continued_at(settled_at, earth, start));
		ctx.expect(at <= start + step);
		ctx.expect(at > start - year);
		const double years = (gse::weather::since_epoch(settled_at) - at) / year;
		ctx.expect_near((gse::weather::since_epoch(settled_at) - at) - year * std::round(years), seconds(0.0), step);
		ctx.expect_near(at / step, std::round(at / step), 1e-9);
	}
}

auto gse::tests::weather::bake_settles_only_on_balanced_years_in_a_row(test::context& ctx) -> void {
	const gse::weather::spin_up_constants spin{};
	const auto year = [](const double top, const double ground) {
		return gse::weather::year_balance{
			.top = watts_per_square_meter(top),
			.ground = watts_per_square_meter(ground),
		};
	};
	const std::vector noisy{ year(-12.0, -11.4), year(-1.2, -0.8), year(-14.1, -13.5) };
	const std::vector quiet_last{ year(-12.0, -11.4), year(-14.1, -13.5), year(-1.2, -0.8) };
	const std::vector warm_sea{ year(-1.5, -2.6), year(-1.2, -0.8) };
	const std::vector settled{ year(-12.0, -11.4), year(1.9, 1.7), year(-1.2, -0.8) };

	ctx.expect(!gse::weather::settled_by(std::span(noisy).first(2), spin));
	ctx.expect(!gse::weather::settled_by(noisy, spin));
	ctx.expect(!gse::weather::settled_by(quiet_last, spin));
	ctx.expect(!gse::weather::settled_by(warm_sea, spin));
	ctx.expect(!gse::weather::settled_by(std::span(settled).first(2), spin));
	ctx.expect(gse::weather::settled_by(settled, spin));
	ctx.expect(!gse::weather::settled_by(std::span(settled).last(1), spin));
}

auto gse::tests::weather::climate_run_stops_by_its_own_rule(test::context& ctx) -> void {
	const gse::weather::spin_up_constants spin{};
	const gse::weather::year_balance balanced{
		.top = watts_per_square_meter(0.5),
		.ground = watts_per_square_meter(0.4),
	};
	const gse::weather::year_balance drifting{
		.top = watts_per_square_meter(-4.8),
		.ground = watts_per_square_meter(-4.9),
	};
	const std::vector quiet(spin.years + 2, balanced);
	const std::vector cooling(spin.years + 2, drifting);
	const gse::weather::climate_run bake = gse::weather::until_settled{};
	const gse::weather::climate_run decade = gse::weather::for_years{ .years = spin.years + 2 };
	const auto verdict = [&](const std::vector<gse::weather::year_balance>& years, const std::size_t count, const gse::weather::climate_run& run) {
		return gse::weather::verdict_of(std::span(years).first(count), run, spin);
	};

	ctx.expect_eq(verdict(quiet, spin.settled_years - 1, bake), gse::weather::spin_up_verdict::going);
	ctx.expect_eq(verdict(quiet, spin.settled_years, bake), gse::weather::spin_up_verdict::settled);
	ctx.expect_eq(verdict(cooling, spin.years - 1, bake), gse::weather::spin_up_verdict::going);
	ctx.expect_eq(verdict(cooling, spin.years, bake), gse::weather::spin_up_verdict::out_of_years);
	ctx.expect_eq(verdict(quiet, spin.settled_years, decade), gse::weather::spin_up_verdict::going);
	ctx.expect_eq(verdict(cooling, spin.years, decade), gse::weather::spin_up_verdict::going);
	ctx.expect_eq(verdict(cooling, spin.years + 1, decade), gse::weather::spin_up_verdict::going);
	ctx.expect_eq(verdict(cooling, spin.years + 2, decade), gse::weather::spin_up_verdict::ran_its_years);
	ctx.expect_eq(verdict(quiet, spin.years + 2, decade), gse::weather::spin_up_verdict::ran_its_years);
	ctx.expect_eq(gse::weather::run_folder(bake), std::string_view("climate_bake"));
	ctx.expect_eq(gse::weather::run_folder(decade), std::string_view("climate_run"));
}

auto gse::tests::weather::scene_finds_the_climate_the_bake_writes(test::context& ctx) -> void {
	const std::filesystem::path planet_path = config::baked_resource_path() / "Planets" / "Worlds" / "aquaplanet.gplanet";
	const gse::weather::planet description(planet_path);
	const gse::weather::climate written(gse::weather::climate_path_of(planet_path));

	ctx.expect(gse::weather::climate_id_of(description) == written.id());
	std::string expected(description.id().tag());
	expected.replace(expected.find("Planets/"), std::string_view("Planets/").size(), "Climates/");
	ctx.expect_eq(written.id().tag(), std::string_view(expected));
}

auto gse::tests::weather::mean_sunlight_spreads_each_star_over_the_sphere(test::context& ctx) -> void {
	gse::weather::planetary_system eccentric = earth_like_system();
	eccentric.orbit.eccentricity = 0.2;
	eccentric.rotation.tilt = degrees(23.44);
	const length_t<double> axis = eccentric.orbit.semi_major_axis;
	const double eccentricity = eccentric.orbit.eccentricity;
	const irradiance_t<double> kepler = eccentric.primary.luminosity / (axis * axis) / (16.0 * std::numbers::pi * std::sqrt(1.0 - eccentricity * eccentricity));
	ctx.expect_near(mean_over_sphere(eccentric) / kepler, 1.0, 0.005);

	gse::weather::planetary_system locked = earth_like_system();
	locked.rotation.rotation_period = gse::weather::year_of(locked);
	const length_t<double> distance = locked.orbit.semi_major_axis;
	ctx.expect_near(mean_over_sphere(locked) / (locked.primary.luminosity / (distance * distance) / (16.0 * std::numbers::pi)), 1.0, 0.01);
	const gse::weather::global_model locked_model = sunlit_model(locked);
	const std::vector<irradiance_t<double>> locked_sunlight = gse::weather::mean_top_sunlight(locked, locked_model.grid, gse::weather::row_schedule::in_turn);
	ctx.expect_eq(std::ranges::min(locked_sunlight), irradiance_t<double>{});

	gse::weather::planetary_system twin = earth_like_system();
	twin.primary = {
		.mass = kilograms(1.6e30),
		.luminosity = watts(2.4e26),
	};
	twin.companion = gse::weather::companion_star{
		.body = {
			.mass = kilograms(0.4e30),
			.luminosity = watts(0.6e26),
		},
		.orbit = circular_orbit(astronomical_units(0.1)),
	};
	constexpr std::size_t samples = 4000;
	const time_t<double> year = gse::weather::year_of(twin);
	irradiance_t<double> arriving;
	for (std::size_t sample = 0; sample < samples; ++sample) {
		for (const gse::weather::star_sight& sight : gse::weather::star_sights(twin, year * ((static_cast<double>(sample) + 0.5) / static_cast<double>(samples)))) {
			arriving += sight.normal_irradiance;
		}
	}
	const irradiance_t<double> spread = arriving / static_cast<double>(samples) * 0.25;
	ctx.expect_near(mean_over_sphere(twin) / spread, 1.0, 0.005);
}

auto gse::tests::weather::moist_start_lays_a_neutral_subsaturated_column_over_its_own_sea(test::context& ctx) -> void {
	const gse::weather::planetary_system earth = earth_like_system();
	const gse::weather::moist_planet test;
	gse::weather::global_model model = sunlit_model(earth);
	const gse::weather::global_forcing forcing = gse::weather::start_benchmark(test, model, earth, gse::weather::row_schedule::in_turn);
	const gse::weather::moist_physics& physics = std::get<gse::weather::moist_physics>(forcing);
	const gse::weather::sphere_grid& grid = model.grid;
	const gse::weather::phase_range phases = gse::weather::model_constants{}.clouds.phases;
	const double share = gse::weather::vapour_share(physics.world.air);
	const specific_heat_capacity_t<double> heat = physics.world.air.specific_heat;
	const std::vector<double>& vapour = gse::weather::share_of(physics.water, gse::weather::water_kind::vapour);

	temperature_t<double> warmest = gse::weather::melting_point();
	energy_t<double> sensible;
	energy_t<double> latent;
	for (std::size_t row = 0; row < grid.rows; ++row) {
		for (std::size_t column = 0; column < grid.columns; ++column) {
			const std::size_t cell = gse::weather::cell_at(grid, row, column);
			const temperature_t<double> sea = physics.bases[cell].bare_skin;
			ctx.expect(sea >= gse::weather::melting_point());
			ctx.expect(sea <= test.start_temperature);
			warmest = std::max(warmest, sea);

			const pressure_t<double> surface = model.state.surface_pressure[cell];
			const length_t<double> lowest = physics.world.air.specific_gas_constant * sea / physics.world.gravity * std::log(1.0 / grid.levels.layer_share[0]);
			const temperature_t<double> bottom = model.state.temperature[gse::weather::cell_level_at(grid, 0, row, column)];
			ctx.expect_near(heat * (bottom - sea) + physics.world.gravity * lowest, gse::weather::specific_energy{}, heat * test.start_disturbance);

			for (std::size_t layer = 0; layer < grid.layers; ++layer) {
				const std::size_t at = gse::weather::cell_level_at(grid, layer, row, column);
				const pressure_t<double> pressure = surface * grid.levels.layer_share[layer];
				const double saturated = gse::weather::saturation_over_mixed_phase(model.state.temperature[at], pressure, share, phases).humidity;
				ctx.expect(vapour[at] > 0.0);
				ctx.expect(vapour[at] <= saturated * test.humidity.surface);
				const gse::weather::mass_per_area mass = surface * (grid.levels.edge_share[layer] - grid.levels.edge_share[layer + 1]) / physics.world.gravity;
				sensible += mass * (heat * model.state.temperature[at]) * grid.cell_area[row];
				latent += mass * (gse::weather::latent_heat_of_vaporisation() * vapour[at]) * grid.cell_area[row];
			}
		}
	}
	ctx.expect_near(warmest, test.start_temperature, kelvins(1e-9));
	ctx.expect_eq(physics.bases[gse::weather::cell_at(grid, 0, 0)].bare_skin, gse::weather::melting_point());
	ctx.expect(latent > energy_t<double>{});
	ctx.expect_near((sensible + latent) / physics.stepped_energy, 1.0, 1e-12);
}

auto gse::tests::weather::land_section_is_read_and_a_bad_patch_is_refused(test::context& ctx) -> void {
	const std::optional<gse::weather::planetary_system> sea = baked_from_text(planet_source_text(""));
	if (!ctx.expect(sea.has_value())) {
		return;
	}
	ctx.expect(std::holds_alternative<gse::weather::open_ocean>(sea->surface));

	const std::optional<gse::weather::planetary_system> landed = baked_from_text(planet_source_text("[Land]\ncentre_latitude = 10 deg\ncentre_longitude = 30 deg\nradius = 20 deg\n"));
	if (!ctx.expect(landed.has_value()) || !ctx.expect(std::holds_alternative<gse::weather::land_patch>(landed->surface))) {
		return;
	}
	const gse::weather::land_patch& patch = std::get<gse::weather::land_patch>(landed->surface);
	ctx.expect_near(patch.centre_latitude, degrees(10.0), degrees(1e-12));
	ctx.expect_near(patch.centre_longitude, degrees(30.0), degrees(1e-12));
	ctx.expect_near(patch.radius, degrees(20.0), degrees(1e-12));
	ctx.expect(gse::weather::description_fingerprint(*landed) != gse::weather::description_fingerprint(*sea));

	ctx.expect(!baked_from_text(planet_source_text("[Land]\ncentre_latitude = 10 deg\ncentre_longitude = 30 deg\nradius = 200 deg\n")).has_value());
	ctx.expect(!baked_from_text(planet_source_text("[Land]\ncentre_latitude = 10 deg\ncentre_longitude = 30 deg\n")).has_value());
	ctx.expect(!baked_from_text(planet_source_text("[Land]\ncentre_latitude = 95 deg\ncentre_longitude = 30 deg\nradius = 20 deg\n")).has_value());
}

auto gse::tests::weather::land_covers_the_cells_inside_its_cap(test::context& ctx) -> void {
	gse::weather::planetary_system land = earth_like_system();
	const gse::weather::land_patch patch = equatorial_patch();
	land.surface = patch;
	const auto at = [](const double latitude, const double longitude) {
		return gse::weather::site_location{
			.latitude = degrees(latitude),
			.longitude = degrees(longitude),
		};
	};
	ctx.expect(gse::weather::lies_on_land(patch, at(0.0, 0.0)));
	ctx.expect(gse::weather::lies_on_land(patch, at(19.9, 0.0)));
	ctx.expect(gse::weather::lies_on_land(patch, at(0.0, -19.9)));
	ctx.expect(gse::weather::lies_on_land(patch, at(0.0, 340.1)));
	ctx.expect(!gse::weather::lies_on_land(patch, at(20.1, 0.0)));
	ctx.expect(!gse::weather::lies_on_land(patch, at(0.0, 180.0)));
	ctx.expect(!gse::weather::lies_on_land(patch, at(15.0, 15.0)));

	const gse::weather::planetary_system sea = earth_like_system();
	const gse::weather::global_model model = gse::weather::make_global_model(gse::weather::dynamics_constants{}, gse::weather::global_world_of(land));
	const gse::weather::sphere_grid& grid = model.grid;
	const gse::weather::surface_rules rules = gse::weather::model_constants{}.surface;
	const std::vector<gse::weather::cell_surface> landed = gse::weather::cell_surfaces_of(grid, land.surface, rules);
	const std::vector<gse::weather::cell_surface> sunk = gse::weather::cell_surfaces_of(grid, sea.surface, rules);
	area_t<double> covered;
	area_t<double> whole;
	std::size_t sea_cells_on_land = 0;
	for (std::size_t row = 0; row < grid.rows; ++row) {
		for (std::size_t column = 0; column < grid.columns; ++column) {
			const std::size_t cell = gse::weather::cell_at(grid, row, column);
			const gse::weather::site_location place{
				.latitude = grid.cell_latitude[row],
				.longitude = gse::weather::cell_longitude(grid, column),
			};
			const bool inside = gse::weather::lies_on_land(patch, place);
			ctx.expect_eq(landed[cell].ground == gse::weather::cell_ground::land, inside);
			ctx.expect_eq(model.surface_height[cell], length_t<double>{});
			covered += inside ? grid.cell_area[row] : area_t<double>{};
			whole += grid.cell_area[row];
			sea_cells_on_land += sunk[cell].ground == gse::weather::cell_ground::sea ? 0 : 1;
		}
	}
	ctx.expect_near(covered / whole, (1.0 - cos(degrees(20.0))) * 0.5, 0.003);
	ctx.expect_eq(sea_cells_on_land, std::size_t{ 0 });
}

auto gse::tests::weather::land_planet_starts_soil_inside_its_patch_and_sea_outside(test::context& ctx) -> void {
	gse::weather::planetary_system land = earth_like_system();
	land.surface = equatorial_patch();
	const gse::weather::soil_constants soil = gse::weather::model_constants{}.soil;

	gse::weather::global_model model = sunlit_model(land);
	const gse::weather::global_forcing forcing = gse::weather::start_benchmark(gse::weather::moist_planet{}, model, land, gse::weather::row_schedule::in_turn);
	const gse::weather::moist_physics& physics = std::get<gse::weather::moist_physics>(forcing);
	const gse::weather::sphere_grid& grid = model.grid;
	for (std::size_t row = 0; row < grid.rows; ++row) {
		for (std::size_t column = 0; column < grid.columns; ++column) {
			const gse::weather::column_base& base = physics.bases[gse::weather::cell_at(grid, row, column)];
			const gse::weather::site_location place{
				.latitude = grid.cell_latitude[row],
				.longitude = gse::weather::cell_longitude(grid, column),
			};
			ctx.expect(isfinite(base.bare_skin) && gse::weather::holds_finite_values(base.ground));
			const gse::weather::soil_ground* ground = std::get_if<gse::weather::soil_ground>(&base.ground);
			ctx.expect_eq(ground != nullptr, gse::weather::lies_on_land(equatorial_patch(), place));
			if (ground == nullptr) {
				continue;
			}
			ctx.expect(ground->water == gse::weather::starting_soil(soil).water);
			for (const temperature_t<double> layer : ground->temperature) {
				ctx.expect_eq(layer, base.bare_skin);
			}
		}
	}
	ctx.expect(lands_of(physics) > 0);

	const gse::weather::planetary_system sea = earth_like_system();
	gse::weather::global_model sea_model = sunlit_model(sea);
	const gse::weather::global_forcing sea_forcing = gse::weather::start_benchmark(gse::weather::moist_planet{}, sea_model, sea, gse::weather::row_schedule::in_turn);
	ctx.expect_eq(lands_of(std::get<gse::weather::moist_physics>(sea_forcing)), std::size_t{ 0 });
}

auto gse::tests::weather::locked_planet_starts_finite_with_its_night_sea_at_melting(test::context& ctx) -> void {
	gse::weather::planetary_system locked = earth_like_system();
	locked.rotation.rotation_period = gse::weather::year_of(locked);
	ctx.expect_near(gse::weather::year_of(locked) / locked.rotation.rotation_period, 1.0, 1e-15);

	gse::weather::global_model model = sunlit_model(locked);
	const std::vector<irradiance_t<double>> sunlight = gse::weather::mean_top_sunlight(locked, model.grid, gse::weather::row_schedule::in_turn);
	const gse::weather::global_forcing forcing = gse::weather::start_benchmark(gse::weather::moist_planet{}, model, locked, gse::weather::row_schedule::in_turn);
	const gse::weather::moist_physics& physics = std::get<gse::weather::moist_physics>(forcing);

	std::size_t night = 0;
	std::size_t day = 0;
	for (std::size_t cell = 0; cell < physics.bases.size(); ++cell) {
		const temperature_t<double> sea = physics.bases[cell].bare_skin;
		ctx.expect(isfinite(sea));
		const bool dark = sunlight[cell] == irradiance_t<double>{};
		ctx.expect(!dark || sea == gse::weather::melting_point());
		night += dark ? 1 : 0;
		day += sea > gse::weather::melting_point() ? 1 : 0;
	}
	ctx.expect(night > 0);
	ctx.expect(day > 0);
	ctx.expect(std::ranges::all_of(model.state.temperature, [](const temperature_t<double> temperature) {
		return isfinite(temperature);
	}));
}

auto gse::tests::weather::thin_land_planet_starts_finite_with_its_water_rich_air(test::context& ctx) -> void {
	gse::weather::planetary_system thin = earth_like_system();
	thin.surface = equatorial_patch();
	thin.atmosphere_mass = thin.atmosphere_mass * 0.1;

	gse::weather::global_model model = sunlit_model(thin);
	const gse::weather::global_forcing forcing = gse::weather::start_benchmark(gse::weather::moist_planet{}, model, thin, gse::weather::row_schedule::in_turn);
	const gse::weather::moist_physics& physics = std::get<gse::weather::moist_physics>(forcing);
	const std::vector<double>& vapour = gse::weather::share_of(physics.water, gse::weather::water_kind::vapour);

	ctx.expect(std::ranges::all_of(model.state.temperature, [](const temperature_t<double> temperature) {
		return isfinite(temperature);
	}));
	ctx.expect(std::ranges::all_of(vapour, [](const double share) {
		return std::isfinite(share) && share >= 0.0 && share < 1.0;
	}));
	ctx.expect(std::ranges::max(vapour) > 0.1);
}

auto gse::tests::weather::land_planet_closes_its_energy_and_water_budgets(test::context& ctx) -> void {
	gse::weather::planetary_system land = earth_like_system();
	land.surface = equatorial_patch();
	const gse::weather::dynamics_constants constants{ .columns = 24, .rows = 48 };
	const gse::weather::row_schedule schedule = gse::weather::row_schedule::in_turn;

	gse::weather::global_model model = gse::weather::make_global_model(constants, gse::weather::global_world_of(land));
	gse::weather::global_forcing forcing = gse::weather::start_benchmark(gse::weather::moist_planet{}, model, land, schedule);
	gse::weather::moist_physics& physics = std::get<gse::weather::moist_physics>(forcing);
	if (!ctx.expect(lands_of(physics) > 0)) {
		return;
	}

	constexpr std::size_t steps = 12;
	const gse::weather::instant step = quantity_cast<gse::weather::instant>(constants.step);
	gse::weather::instant at{};
	for (std::size_t taken = 0; taken < steps; ++taken) {
		gse::weather::step_dynamics(model, constants, schedule);
		gse::weather::step_moist_physics(physics, model, gse::weather::since_epoch(at), constants.step, schedule);
		at += step;
	}

	gse::weather::climate_trace record;
	gse::weather::close_climate(physics, model, at, record);
	gse::weather::close_map(physics, model, at, record);
	if (!ctx.expect_eq(record.budgets.size(), std::size_t{ 1 })) {
		return;
	}
	const gse::weather::budget_row& budget = record.budgets.front();
	ctx.expect_near(budget.residual, watts_per_square_meter(0.0), watts_per_square_meter(0.01));
	ctx.expect_near(budget.water_residual, meters_per_second(0.0), meters_per_second(1e-15));
	ctx.expect(budget.evaporation > velocity_t<double>{});

	ctx.expect_eq(record.map.size(), physics.bases.size());
	ctx.expect_eq(static_cast<std::size_t>(std::ranges::count_if(record.map, &gse::weather::map_row::land)), lands_of(physics));
	for (const gse::weather::map_row& mapped : record.map) {
		ctx.expect(mapped.finite);
		ctx.expect_near(mapped.span, constants.step * static_cast<double>(steps), seconds(1e-6));
	}
}

auto gse::tests::weather::columns_feel_the_sinking_of_every_dynamics_step(test::context& ctx) -> void {
	const gse::weather::planetary_system planet = earth_like_system();
	const gse::weather::dynamics_constants constants{ .columns = 24, .rows = 48 };
	const gse::weather::row_schedule schedule = gse::weather::row_schedule::in_turn;

	gse::weather::global_model model = gse::weather::make_global_model(constants, gse::weather::global_world_of(planet));
	gse::weather::global_forcing forcing = gse::weather::start_benchmark(gse::weather::moist_planet{}, model, planet, schedule);
	gse::weather::moist_physics& physics = std::get<gse::weather::moist_physics>(forcing);
	gse::weather::record_heating(physics, model, gse::weather::heating_close::with_climate);
	const gse::weather::sphere_grid& grid = model.grid;

	std::vector<pressure_t<double>> carried(model.work.transferred.sunk.size());
	pressure_t<double> first_step;
	const gse::weather::instant step = quantity_cast<gse::weather::instant>(constants.step);
	gse::weather::instant at{};
	for (std::size_t taken = 0; taken < 2; ++taken) {
		gse::weather::step_dynamics(model, constants, schedule);
		std::ranges::transform(carried, model.work.transferred.sunk, carried.begin(), std::plus{});
		if (taken == 0) {
			for (const pressure_t<double> sunk : model.work.transferred.sunk) {
				first_step += abs(sunk);
			}
		}
		gse::weather::step_moist_physics(physics, model, gse::weather::since_epoch(at), constants.step, schedule);
		at += step;
	}

	ctx.expect(first_step > pressure_t<double>{});
	ctx.expect_eq(physics.carried_steps, std::size_t{ 0 });
	ctx.expect(std::ranges::all_of(physics.sinking, [](const pressure_t<double> sinking) {
		return sinking == pressure_t<double>{};
	}));
	for (std::size_t row = 0; row < grid.rows; ++row) {
		for (std::size_t layer = 0; layer < grid.layers; ++layer) {
			pressure_t<double> felt;
			for (std::size_t column = 0; column < grid.columns; ++column) {
				felt += carried[gse::weather::cell_level_at(grid, layer, row, column)];
			}
			ctx.expect(physics.heating->layers[row * grid.layers + layer].sunk == felt);
		}
	}
}

auto gse::tests::weather::map_averages_each_day_skin_range_over_its_days(test::context& ctx) -> void {
	gse::weather::column c = gse::weather::make_column(gse::weather::make_sigma_levels(4, 1.0), gse::weather::model_constants{});
	const time_t<double> hour = hours(1.0);
	const std::array skins{ kelvins(280.0), kelvins(290.0), kelvins(285.0), kelvins(270.0), kelvins(300.0) };

	gse::weather::map_tally daily;
	gse::weather::map_tally unbroken;
	for (std::size_t index = 0; index < skins.size(); ++index) {
		if (index == 3) {
			gse::weather::close_map_day(daily);
		}
		stepped_skin(daily, c, skins[index], hour);
		stepped_skin(unbroken, c, skins[index], hour);
	}
	gse::weather::close_map_day(daily);
	gse::weather::close_map_day(unbroken);

	const gse::weather::map_row two_days = gse::weather::map_row_of(daily, c.base, gse::weather::instant{}, 0, 0, {}, {});
	const gse::weather::map_row one_day = gse::weather::map_row_of(unbroken, c.base, gse::weather::instant{}, 0, 0, {}, {});
	ctx.expect_near(two_days.daily_skin_range, kelvins(18.0), kelvins(1e-9));
	ctx.expect_near(one_day.daily_skin_range, kelvins(30.0), kelvins(1e-9));
	ctx.expect_near(two_days.skin_temperature, temperature_t<double>(kelvins(285.0)), kelvins(1e-9));
	ctx.expect_near(two_days.span, hours(5.0), seconds(1e-9));
	ctx.expect_eq(two_days.star_up, 0.0);
	ctx.expect(two_days.land);
	ctx.expect(two_days.finite);
}

auto gse::tests::weather::surface_section_is_read_and_a_bad_map_is_refused(test::context& ctx) -> void {
	const std::optional<gse::weather::planetary_system> sea = baked_from_text(planet_source_text(""));
	const std::optional<gse::weather::planetary_system> mapped = baked_from_text(planet_source_text("[Surface]\ncolumns = 2\nrows = 1\nland = 1,0.25\nice = 0.75,0\nheight = 1500 m,-20 m\n"));
	if (!ctx.expect(sea.has_value()) || !ctx.expect(mapped.has_value()) || !ctx.expect(std::holds_alternative<gse::weather::surface_map>(mapped->surface))) {
		return;
	}
	const gse::weather::surface_map& map = std::get<gse::weather::surface_map>(mapped->surface);
	ctx.expect_eq(map.columns, std::size_t{ 2 });
	ctx.expect_eq(map.rows, std::size_t{ 1 });
	if (!ctx.expect_eq(map.land.size(), std::size_t{ 2 }) || !ctx.expect_eq(map.ice.size(), std::size_t{ 2 }) || !ctx.expect_eq(map.height.size(), std::size_t{ 2 })) {
		return;
	}
	ctx.expect_eq(map.land[0], 1.0);
	ctx.expect_eq(map.land[1], 0.25);
	ctx.expect_eq(map.ice[0], 0.75);
	ctx.expect_eq(map.ice[1], 0.0);
	ctx.expect_near(map.height[0], meters(1500.0), meters(1e-9));
	ctx.expect_near(map.height[1], meters(-20.0), meters(1e-9));
	ctx.expect(gse::weather::description_fingerprint(*mapped) != gse::weather::description_fingerprint(*sea));

	ctx.expect(!baked_from_text(planet_source_text("[Surface]\ncolumns = 2\nrows = 1\nland = 1\nice = 0.75,0\nheight = 1500 m,-20 m\n")).has_value());
	ctx.expect(!baked_from_text(planet_source_text("[Surface]\ncolumns = 2\nrows = 1\nland = 1.5,0.25\nice = 0.75,0\nheight = 1500 m,-20 m\n")).has_value());
	ctx.expect(!baked_from_text(planet_source_text("[Surface]\ncolumns = 2\nrows = 1\nland = 1,0.25\nice = 0.75,0.5\nheight = 1500 m,-20 m\n")).has_value());
	ctx.expect(!baked_from_text(planet_source_text("[Surface]\ncolumns = 2\nrows = 1\nland = 1,0.25\nice = 0.75,0\nheight = 1500,-20\n")).has_value());
	ctx.expect(!baked_from_text(planet_source_text("[Land]\ncentre_latitude = 10 deg\ncentre_longitude = 30 deg\nradius = 20 deg\n[Surface]\ncolumns = 2\nrows = 1\nland = 1,0.25\nice = 0.75,0\nheight = 1500 m,-20 m\n")).has_value());
}

auto gse::tests::weather::map_cells_take_their_ground_by_the_larger_part(test::context& ctx) -> void {
	const gse::weather::sphere_grid grid = gse::weather::make_sphere_grid(small_grid_constants(), kilometers(6371.0));
	gse::weather::surface_map map = empty_map(grid);
	const auto place = [&](const std::size_t cell, const double land, const double ice, const length_t<double> height) {
		map.land[cell] = land;
		map.ice[cell] = ice;
		map.height[cell] = height;
	};
	place(0, 0.5, 0.25, meters(1000.0));
	place(1, 0.5, 0.24, meters(1000.0));
	place(2, 0.4999, 0.4999, meters(800.0));
	place(3, 1.0, 1.0, meters(-30.0));
	const std::vector<gse::weather::cell_surface> cells = gse::weather::cell_surfaces_of(grid, map, gse::weather::model_constants{}.surface);
	if (!ctx.expect_eq(cells.size(), grid.rows * grid.columns)) {
		return;
	}
	ctx.expect(cells[0].ground == gse::weather::cell_ground::land_ice);
	ctx.expect_eq(cells[0].height, meters(1000.0));
	ctx.expect(cells[1].ground == gse::weather::cell_ground::land);
	ctx.expect_eq(cells[1].height, meters(1000.0));
	ctx.expect(cells[2].ground == gse::weather::cell_ground::sea);
	ctx.expect_eq(cells[2].height, length_t<double>{});
	ctx.expect(cells[3].ground == gse::weather::cell_ground::land_ice);
	ctx.expect_eq(cells[3].height, meters(-30.0));
	ctx.expect(std::ranges::all_of(cells | std::views::drop(4), [](const gse::weather::cell_surface& cell) {
		return cell.ground == gse::weather::cell_ground::sea && cell.height == length_t<double>{};
	}));
}

auto gse::tests::weather::all_sea_map_starts_exactly_as_the_open_ocean(test::context& ctx) -> void {
	const gse::weather::planetary_system ocean = earth_like_system();
	gse::weather::planetary_system mapped = earth_like_system();
	const gse::weather::sphere_grid grid = gse::weather::make_sphere_grid(small_grid_constants(), mapped.radius);
	gse::weather::surface_map map = empty_map(grid);
	for (std::size_t column = 0; column < grid.columns; ++column) {
		const std::size_t cell = gse::weather::cell_at(grid, 26, column);
		map.land[cell] = 0.3;
		map.height[cell] = meters(500.0);
	}
	mapped.surface = std::move(map);

	gse::weather::global_model ocean_model = sunlit_model(ocean);
	gse::weather::global_model mapped_model = sunlit_model(mapped);
	const gse::weather::global_forcing ocean_forcing = gse::weather::start_benchmark(gse::weather::moist_planet{}, ocean_model, ocean, gse::weather::row_schedule::in_turn);
	const gse::weather::global_forcing mapped_forcing = gse::weather::start_benchmark(gse::weather::moist_planet{}, mapped_model, mapped, gse::weather::row_schedule::in_turn);
	const gse::weather::moist_physics& ocean_physics = std::get<gse::weather::moist_physics>(ocean_forcing);
	const gse::weather::moist_physics& mapped_physics = std::get<gse::weather::moist_physics>(mapped_forcing);

	ctx.expect(mapped_model.surface_height == ocean_model.surface_height);
	ctx.expect(mapped_model.state.surface_pressure == ocean_model.state.surface_pressure);
	ctx.expect(mapped_model.state.temperature == ocean_model.state.temperature);
	ctx.expect(gse::weather::share_of(mapped_physics.water, gse::weather::water_kind::vapour) == gse::weather::share_of(ocean_physics.water, gse::weather::water_kind::vapour));
	ctx.expect_eq(lands_of(mapped_physics), std::size_t{ 0 });
	ctx.expect(std::ranges::equal(mapped_physics.bases, ocean_physics.bases, [](const gse::weather::column_base& first, const gse::weather::column_base& second) {
		return first.bare_skin == second.bare_skin;
	}));
}

auto gse::tests::weather::terrain_start_keeps_the_air_mass_and_lays_ice_and_mountains(test::context& ctx) -> void {
	const gse::weather::planetary_system system = terrain_system();
	gse::weather::global_model model = sunlit_model(system);
	const gse::weather::global_forcing forcing = gse::weather::start_benchmark(gse::weather::moist_planet{}, model, system, gse::weather::row_schedule::in_turn);
	const gse::weather::moist_physics& physics = std::get<gse::weather::moist_physics>(forcing);
	const gse::weather::sphere_grid& grid = model.grid;
	const gse::weather::model_constants constants{};
	const std::vector<gse::weather::cell_surface> cells = gse::weather::cell_surfaces_of(grid, system.surface, constants.surface);
	const pressure_t<double> mean = gse::weather::mean_surface_pressure(system);

	gse::weather::air_load held;
	gse::weather::air_load expected;
	std::size_t lands = 0;
	std::size_t ices = 0;
	for (std::size_t row = 0; row < grid.rows; ++row) {
		for (std::size_t column = 0; column < grid.columns; ++column) {
			const std::size_t cell = gse::weather::cell_at(grid, row, column);
			const gse::weather::column_base& base = physics.bases[cell];
			held += model.state.surface_pressure[cell] * grid.cell_area[row];
			expected += mean * grid.cell_area[row];
			ctx.expect(isfinite(base.bare_skin) && gse::weather::holds_finite_values(base.ground));
			ctx.expect_eq(model.surface_height[cell], cells[cell].height);
			const std::optional<gse::weather::snowpack> snow = gse::weather::snow_of(base.ground);
			switch (cells[cell].ground) {
				case gse::weather::cell_ground::sea:
					ctx.expect(std::holds_alternative<gse::weather::open_water_ground>(base.ground));
					break;
				case gse::weather::cell_ground::land:
					++lands;
					ctx.expect(std::holds_alternative<gse::weather::soil_ground>(base.ground) && !snow.has_value());
					break;
				case gse::weather::cell_ground::land_ice:
					++ices;
					ctx.expect(std::holds_alternative<gse::weather::soil_ground>(base.ground));
					if (ctx.expect(snow.has_value())) {
						ctx.expect_eq(snow->water, constants.surface.land_ice_snow);
						ctx.expect(gse::weather::temperature_of(*snow, constants.snow) <= gse::weather::melting_point());
						ctx.expect_near(gse::weather::temperature_of(*snow, constants.snow), snow->skin, kelvins(1e-6));
						ctx.expect_near(gse::weather::radiating_skin(base, constants), snow->skin, kelvins(1e-6));
					}
					break;
			}
		}
	}
	ctx.expect_eq(lands, std::size_t{ 16 });
	ctx.expect_eq(ices, std::size_t{ 3 } * grid.columns);
	ctx.expect_near(held / expected, 1.0, 1e-12);

	const std::size_t mountain = gse::weather::cell_at(grid, 31, 3);
	const std::size_t sea = gse::weather::cell_at(grid, 31, 15);
	const double share = model.state.surface_pressure[mountain] / model.state.surface_pressure[sea];
	ctx.expect(share > 0.6 && share < 0.75);
	ctx.expect(model.state.temperature[gse::weather::cell_level_at(grid, 0, 31, 3)] < model.state.temperature[gse::weather::cell_level_at(grid, 0, 31, 15)] - kelvins(10.0));
	ctx.expect(physics.bases[mountain].bare_skin < physics.bases[sea].bare_skin - kelvins(10.0));
}

auto gse::tests::weather::terrain_planet_closes_its_energy_and_water_budgets(test::context& ctx) -> void {
	const gse::weather::planetary_system system = terrain_system();
	const gse::weather::dynamics_constants constants = small_grid_constants();
	const gse::weather::row_schedule schedule = gse::weather::row_schedule::in_turn;

	gse::weather::global_model model = gse::weather::make_global_model(constants, gse::weather::global_world_of(system));
	gse::weather::global_forcing forcing = gse::weather::start_benchmark(gse::weather::moist_planet{}, model, system, schedule);
	gse::weather::moist_physics& physics = std::get<gse::weather::moist_physics>(forcing);
	const std::vector<pressure_t<double>> opening_pressure = model.state.surface_pressure;

	constexpr std::size_t steps = 12;
	const gse::weather::instant step = quantity_cast<gse::weather::instant>(constants.step);
	gse::weather::instant at{};
	for (std::size_t taken = 0; taken < steps; ++taken) {
		gse::weather::step_dynamics(model, constants, schedule);
		gse::weather::step_moist_physics(physics, model, gse::weather::since_epoch(at), constants.step, schedule);
		at += step;
	}
	ctx.expect(model.state.surface_pressure != opening_pressure);

	gse::weather::climate_trace record;
	gse::weather::close_climate(physics, model, at, record);
	gse::weather::close_map(physics, model, at, record);
	if (!ctx.expect_eq(record.budgets.size(), std::size_t{ 1 })) {
		return;
	}
	const gse::weather::budget_row& budget = record.budgets.front();
	ctx.expect_near(budget.residual, watts_per_square_meter(0.0), watts_per_square_meter(0.01));
	ctx.expect_near(budget.water_residual, meters_per_second(0.0), meters_per_second(1e-15));

	const std::vector<gse::weather::cell_surface> cells = gse::weather::cell_surfaces_of(model.grid, system.surface, gse::weather::model_constants{}.surface);
	for (std::size_t cell = 0; cell < cells.size(); ++cell) {
		const gse::weather::column_base& base = physics.bases[cell];
		ctx.expect(gse::weather::holds_finite_values(base.ground));
		if (cells[cell].ground == gse::weather::cell_ground::land_ice) {
			ctx.expect(gse::weather::snow_of(base.ground).has_value());
		}
	}
	for (const gse::weather::map_row& mapped : record.map) {
		ctx.expect(mapped.finite);
		ctx.expect_eq(mapped.height, model.surface_height[gse::weather::cell_at(model.grid, mapped.row, mapped.column)]);
	}
}

auto gse::tests::weather::west_longitudes_find_their_own_column(test::context& ctx) -> void {
	const gse::weather::sphere_grid grid = gse::weather::make_sphere_grid(small_grid_constants(), kilometers(6371.0));
	const angle_t<double> west = degrees(-52.5);
	const std::size_t column = gse::weather::nearest_column(grid, west);
	ctx.expect_near(gse::weather::cell_longitude(grid, column), degrees(307.5), degrees(1e-3));
	ctx.expect_eq(gse::weather::nearest_column(grid, degrees(307.5)), column);
	ctx.expect_eq(gse::weather::nearest_column(grid, degrees(7.5)), std::size_t{ 0 });
	ctx.expect_eq(gse::weather::nearest_column(grid, degrees(-7.5)), grid.columns - 1);

	const angle_t<double> turn = degrees(360.0);
	const std::size_t unwrapped = *std::ranges::min_element(std::views::iota(std::size_t{ 0 }, grid.columns), {}, [&](const std::size_t index) {
		const angle_t<double> apart = abs(gse::weather::cell_longitude(grid, index) - west);
		return std::min(apart, turn - apart);
	});
	ctx.expect(unwrapped != column);
}
