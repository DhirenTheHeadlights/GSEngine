module sandbox:weather_scenarios_impl;

import gse;
import gse.scenario;
import std;

import :scenarios;
import :weather_worlds;

namespace sandbox::scenarios {
	auto run_weather_probe(
		gse::scenario::context& ctx,
		std::size_t stations
	) -> gse::async::task<>;

	struct weather_view_still {
		std::string_view name;
		gse::time_t<double> since_midnight;
	};

	auto weather_view_target(
		gse::time_t<double> since_midnight
	) -> gse::camera::target;

	struct standard_atmosphere_layer {
		gse::pressure_t<double> base_pressure;
		gse::temperature_t<double> base_temperature;
		gse::lapse_rate_t<double> warming;
	};

	auto standard_dry_air() -> gse::specific_gas_constant_t<double>;

	auto standard_temperature(
		gse::pressure_t<double> pressure
	) -> gse::temperature_t<double>;

	auto resting_large_scale() -> gse::weather::large_scale_state;
}

auto sandbox::scenarios::run_weather_probe(gse::scenario::context& ctx, const std::size_t stations) -> gse::async::task<> {
	co_await gse::scenario::wait_settled(ctx);

	ctx.expect_eq(ctx.owners<gse::weather::planet_component>().size(), std::size_t{ 1 });
	ctx.expect_eq(ctx.owners<gse::weather::site_component>().size(), stations);
}

auto sandbox::scenarios::weather_sun_probe_feb(gse::scenario::context& ctx) -> gse::async::task<> {
	co_await run_weather_probe(ctx, weather_earth_stations);
}

auto sandbox::scenarios::weather_sun_probe_jun(gse::scenario::context& ctx) -> gse::async::task<> {
	co_await run_weather_probe(ctx, weather_earth_stations);
}

auto sandbox::scenarios::weather_sun_probe_nov(gse::scenario::context& ctx) -> gse::async::task<> {
	co_await run_weather_probe(ctx, weather_earth_stations);
}

auto sandbox::scenarios::weather_sun_probe_dec(gse::scenario::context& ctx) -> gse::async::task<> {
	co_await run_weather_probe(ctx, weather_earth_stations);
}

auto sandbox::scenarios::weather_twin_year_probe(gse::scenario::context& ctx) -> gse::async::task<> {
	co_await run_weather_probe(ctx, 1);
}

auto sandbox::scenarios::standard_dry_air() -> gse::specific_gas_constant_t<double> {
	return gse::joules_per_kilogram_kelvin(287.05287);
}

auto sandbox::scenarios::standard_temperature(const gse::pressure_t<double> pressure) -> gse::temperature_t<double> {
	const gse::acceleration_t<double> standard_gravity = gse::meters_per_second_squared(9.80665);
	const std::array layers{
		standard_atmosphere_layer{
			.base_pressure = gse::hectopascals(1013.25),
			.base_temperature = gse::kelvins(288.15),
			.warming = gse::kelvins_per_kilometer(-6.5),
		},
		standard_atmosphere_layer{
			.base_pressure = gse::hectopascals(226.3206),
			.base_temperature = gse::kelvins(216.65),
			.warming = gse::kelvins_per_kilometer(0.0),
		},
		standard_atmosphere_layer{
			.base_pressure = gse::hectopascals(54.74889),
			.base_temperature = gse::kelvins(216.65),
			.warming = gse::kelvins_per_kilometer(1.0),
		},
		standard_atmosphere_layer{
			.base_pressure = gse::hectopascals(8.680187),
			.base_temperature = gse::kelvins(228.65),
			.warming = gse::kelvins_per_kilometer(2.8),
		},
		standard_atmosphere_layer{
			.base_pressure = gse::hectopascals(1.109063),
			.base_temperature = gse::kelvins(270.65),
			.warming = gse::kelvins_per_kilometer(0.0),
		},
	};

	const standard_atmosphere_layer& layer = *std::ranges::find_last_if(
		layers,
		[&](const standard_atmosphere_layer& candidate) {
			return candidate.base_pressure >= pressure;
		}
	).begin();
	return layer.base_temperature * std::pow(
		pressure / layer.base_pressure,
		-(layer.warming * standard_dry_air() / standard_gravity)
	);
}

auto sandbox::scenarios::resting_large_scale() -> gse::weather::large_scale_state {
	const gse::weather::fixed_humidity humidity_rule;
	const gse::pressure_t<double> surface_pressure = gse::hectopascals(1000.0);
	const double vapour_share = standard_dry_air() / gse::weather::water_vapour_gas_constant();

	gse::weather::large_scale_state state{ .surface_pressure = surface_pressure };
	const auto place = [&](const double pressure_share) {
		const gse::pressure_t<double> pressure = surface_pressure * pressure_share;
		const gse::temperature_t<double> temperature = standard_temperature(pressure);
		const double humidity = gse::weather::relative_humidity_at(humidity_rule, pressure_share);
		const gse::pressure_t<double> vapour = gse::weather::saturation_pressure_over_water(temperature) * humidity;
		state.levels.push_back({
			.pressure_share = pressure_share,
			.temperature = temperature,
			.specific_humidity = std::max(
				gse::weather::specific_humidity(vapour, pressure, vapour_share),
				gse::weather::least_specific_humidity(humidity_rule)
			),
			.wind = gse::weather::wind_vector(
				gse::meters_per_second(8.0),
				gse::meters_per_second(0.0)
			),
		});
	};

	for (int twentieth = 20; twentieth > 0; --twentieth) {
		place(twentieth / 20.0);
	}
	for (const double pressure_share : { 0.03, 0.02, 0.01, 0.003 }) {
		place(pressure_share);
	}
	return state;
}

auto sandbox::scenarios::weather_column_probe(gse::scenario::context& ctx) -> gse::async::task<> {
	ctx.channels().push<gse::weather::column_harness_request>({ .start = resting_large_scale() });

	co_await run_weather_probe(ctx, weather_earth_stations);
}

auto sandbox::scenarios::weather_longwave_columns_probe(gse::scenario::context& ctx) -> gse::async::task<> {
	co_await run_weather_probe(ctx, weather_earth_stations);
	ctx.channels().push<gse::weather::longwave_probe_request>({});
}

auto sandbox::scenarios::weather_column_profile_probe(gse::scenario::context& ctx) -> gse::async::task<> {
	co_await weather_column_probe(ctx);
}

auto sandbox::scenarios::weather_sea_column_probe(gse::scenario::context& ctx) -> gse::async::task<> {
	ctx.channels().push<gse::weather::column_harness_request>({ .start = resting_large_scale() });

	co_await run_weather_probe(ctx, weather_sea_columns);
}

auto sandbox::scenarios::weather_held_suarez_probe(gse::scenario::context& ctx) -> gse::async::task<> {
	ctx.channels().push<gse::weather::global_harness_request>({
		.test = gse::weather::held_suarez{},
	});

	co_await run_weather_probe(ctx, weather_sea_columns);
}

auto sandbox::scenarios::weather_held_suarez_margin_probe(gse::scenario::context& ctx) -> gse::async::task<> {
	co_await weather_held_suarez_probe(ctx);
}

auto sandbox::scenarios::weather_resting_mountain_probe(gse::scenario::context& ctx) -> gse::async::task<> {
	ctx.channels().push<gse::weather::global_harness_request>({
		.test = gse::weather::resting_mountain{},
	});

	co_await run_weather_probe(ctx, weather_sea_columns);
}

auto sandbox::scenarios::weather_dynamics_cost_probe(gse::scenario::context& ctx) -> gse::async::task<> {
	co_await weather_held_suarez_probe(ctx);
}

auto sandbox::scenarios::weather_global_column_probe(gse::scenario::context& ctx) -> gse::async::task<> {
	ctx.channels().push<gse::weather::column_harness_request>({
		.start = resting_large_scale(),
		.resolution = gse::weather::column_resolution::global,
	});

	co_await run_weather_probe(ctx, weather_earth_stations);
}

auto sandbox::scenarios::weather_aquaplanet_cost_probe(gse::scenario::context& ctx) -> gse::async::task<> {
	ctx.channels().push<gse::weather::global_harness_request>({
		.test = gse::weather::moist_planet{},
	});

	co_await run_weather_probe(ctx, weather_sea_columns);
}

auto sandbox::scenarios::weather_aquaplanet_schedule_probe(gse::scenario::context& ctx) -> gse::async::task<> {
	co_await weather_aquaplanet_cost_probe(ctx);
}

auto sandbox::scenarios::weather_aquaplanet_year_probe(gse::scenario::context& ctx) -> gse::async::task<> {
	co_await weather_aquaplanet_cost_probe(ctx);
}

auto sandbox::scenarios::weather_aquaplanet_climate_probe(gse::scenario::context& ctx) -> gse::async::task<> {
	co_await run_weather_probe(ctx, weather_sea_columns);
}

auto sandbox::scenarios::weather_aquaplanet_bake(gse::scenario::context&) -> gse::async::task<> {
	co_return;
}

auto sandbox::scenarios::weather_ape_control_probe(gse::scenario::context& ctx) -> gse::async::task<> {
	ctx.channels().push<gse::weather::global_harness_request>({
		.test = gse::weather::ape_control{},
	});

	co_await run_weather_probe(ctx, weather_sea_columns);
}

auto sandbox::scenarios::weather_ape_control_adiabat_probe(gse::scenario::context& ctx) -> gse::async::task<> {
	ctx.channels().push<gse::weather::global_harness_request>({
		.test = gse::weather::ape_control{ .start = gse::weather::moist_start::moist_adiabat },
	});

	co_await run_weather_probe(ctx, weather_sea_columns);
}

auto sandbox::scenarios::weather_ape_warm_probe(gse::scenario::context& ctx) -> gse::async::task<> {
	ctx.channels().push<gse::weather::global_harness_request>({
		.test = gse::weather::ape_control{ .sea_offset = gse::kelvins(4.0) },
	});

	co_await run_weather_probe(ctx, weather_sea_columns);
}

auto sandbox::scenarios::weather_aquaplanet_untilted_year_probe(gse::scenario::context& ctx) -> gse::async::task<> {
	co_await weather_aquaplanet_cost_probe(ctx);
}

auto sandbox::scenarios::weather_ape_tilted_probe(gse::scenario::context& ctx) -> gse::async::task<> {
	co_await weather_ape_control_probe(ctx);
}

auto sandbox::scenarios::weather_aquaplanet_stored_probe(gse::scenario::context& ctx) -> gse::async::task<> {
	ctx.channels().push<gse::weather::stale_climate_request>({});

	co_await run_weather_probe(ctx, weather_sea_columns);
}

auto sandbox::scenarios::weather_aquaplanet_cost_bench(gse::scenario::context& ctx) -> gse::async::task<> {
	co_await weather_aquaplanet_cost_probe(ctx);
}

auto sandbox::scenarios::weather_aquaplanet_untilted_bake(gse::scenario::context&) -> gse::async::task<> {
	co_return;
}

auto sandbox::scenarios::weather_aquaplanet_untilted_climate_probe(gse::scenario::context& ctx) -> gse::async::task<> {
	co_await weather_aquaplanet_climate_probe(ctx);
}

auto sandbox::scenarios::weather_aquaplanet_quarter_spin_bake(gse::scenario::context&) -> gse::async::task<> {
	co_return;
}

auto sandbox::scenarios::weather_aquaplanet_quarter_spin_climate_probe(gse::scenario::context& ctx) -> gse::async::task<> {
	co_await weather_aquaplanet_climate_probe(ctx);
}

auto sandbox::scenarios::weather_aquaplanet_quarter_spin_year_probe(gse::scenario::context& ctx) -> gse::async::task<> {
	co_await weather_aquaplanet_cost_probe(ctx);
}

auto sandbox::scenarios::weather_aquaplanet_weak_greenhouse_bake(gse::scenario::context&) -> gse::async::task<> {
	co_return;
}

auto sandbox::scenarios::weather_aquaplanet_weak_greenhouse_climate_probe(gse::scenario::context& ctx) -> gse::async::task<> {
	co_await weather_aquaplanet_climate_probe(ctx);
}

auto sandbox::scenarios::weather_aquaplanet_strong_greenhouse_bake(gse::scenario::context&) -> gse::async::task<> {
	co_return;
}

auto sandbox::scenarios::weather_aquaplanet_strong_greenhouse_climate_probe(gse::scenario::context& ctx) -> gse::async::task<> {
	co_await weather_aquaplanet_climate_probe(ctx);
}

auto sandbox::scenarios::weather_aquaplanet_near_bake(gse::scenario::context&) -> gse::async::task<> {
	co_return;
}

auto sandbox::scenarios::weather_aquaplanet_near_climate_probe(gse::scenario::context& ctx) -> gse::async::task<> {
	co_await weather_aquaplanet_climate_probe(ctx);
}

auto sandbox::scenarios::weather_aquaplanet_far_bake(gse::scenario::context&) -> gse::async::task<> {
	co_return;
}

auto sandbox::scenarios::weather_aquaplanet_far_climate_probe(gse::scenario::context& ctx) -> gse::async::task<> {
	co_await weather_aquaplanet_climate_probe(ctx);
}

auto sandbox::scenarios::weather_aquaplanet_locked_decade(gse::scenario::context&) -> gse::async::task<> {
	co_return;
}

auto sandbox::scenarios::weather_aquaplanet_year_run(gse::scenario::context&) -> gse::async::task<> {
	co_return;
}

auto sandbox::scenarios::weather_aquaplanet_land_bake(gse::scenario::context&) -> gse::async::task<> {
	co_return;
}

auto sandbox::scenarios::weather_aquaplanet_land_thin_bake(gse::scenario::context&) -> gse::async::task<> {
	co_return;
}

auto sandbox::scenarios::weather_bake_assets(gse::scenario::context&) -> gse::async::task<> {
	co_return;
}

auto sandbox::scenarios::weather_earth_bake(gse::scenario::context&) -> gse::async::task<> {
	co_return;
}

auto sandbox::scenarios::weather_earth_year_run(gse::scenario::context&) -> gse::async::task<> {
	co_return;
}

auto sandbox::scenarios::weather_earth_three_year_run(gse::scenario::context&) -> gse::async::task<> {
	co_return;
}

auto sandbox::scenarios::weather_earth_cost_bench(gse::scenario::context& ctx) -> gse::async::task<> {
	co_await weather_aquaplanet_cost_probe(ctx);
}

auto sandbox::scenarios::weather_earth_climate_probe(gse::scenario::context& ctx) -> gse::async::task<> {
	co_await weather_aquaplanet_climate_probe(ctx);
}

auto sandbox::scenarios::weather_resting_earth_probe(gse::scenario::context& ctx) -> gse::async::task<> {
	ctx.channels().push<gse::weather::global_harness_request>({
		.test = gse::weather::resting_air{},
	});

	co_await run_weather_probe(ctx, weather_sea_columns);
}

auto sandbox::scenarios::weather_view_target(const gse::time_t<double> since_midnight) -> gse::camera::target {
	const gse::time_t<double> sunrise = gse::hours(6.0);
	const gse::time_t<double> daylight = gse::hours(12.0);
	const auto day_share = static_cast<float>(
		std::clamp((since_midnight - sunrise) / daylight, 0.0, 1.0)
	);
	const auto compass = gse::degrees(90.f) + gse::degrees(180.f) * day_share;

	return {
		.position = gse::vec3<gse::position>(gse::meters(0.f), gse::meters(4.f), gse::meters(70.f)),
		.orientation = gse::from_axis_angle(gse::axis_y, -compass) * gse::from_axis_angle(
			gse::axis_x,
			gse::degrees(18.f)
		),
		.fov = gse::degrees(90.f),
	};
}

auto sandbox::scenarios::weather_sun_view(gse::scenario::context& ctx) -> gse::async::task<> {
	constexpr std::uint64_t flush_frames = 10;
	const std::array stills{
		weather_view_still{ .name = "0630_low_in_the_east", .since_midnight = gse::hours(6.5) },
		weather_view_still{ .name = "0800_morning", .since_midnight = gse::hours(8.0) },
		weather_view_still{ .name = "1000_late_morning", .since_midnight = gse::hours(10.0) },
		weather_view_still{ .name = "1200_noon", .since_midnight = gse::hours(12.0) },
		weather_view_still{ .name = "1500_afternoon", .since_midnight = gse::hours(15.0) },
		weather_view_still{ .name = "1730_low_in_the_west", .since_midnight = gse::hours(17.5) },
	};
	const gse::time_t<double> closing = gse::hours(18.5);
	const gse::time_t<double> frame_span = gse::quantity_cast<gse::time_t<double>>(
		gse::weather::simulated_step(weather_sun_view_time_scale)
	);
	const std::filesystem::path run_dir = std::format(
		"weather_sun_view_{}",
		gse::system_clock::timestamp_filename()
	);

	co_await gse::scenario::wait_settled(ctx);

	if (!ctx.expect_eq(ctx.owners<gse::weather::planet_component>().size(), std::size_t{ 1 })) {
		co_return;
	}

	std::size_t next_still = 0;
	for (gse::time_t<double> since_midnight = weather_sun_view_opening(); since_midnight < closing; since_midnight += frame_span) {
		ctx.channels().push<gse::camera::request>({
			.target = weather_view_target(since_midnight),
			.priority = 100,
			.blend_duration = {},
		});
		if (next_still < stills.size() && since_midnight >= stills[next_still].since_midnight) {
			const std::filesystem::path file = run_dir / std::format(
				"{}.png",
				stills[next_still].name
			);
			ctx.channels().push<gse::renderer::capture::screenshot_request>({ .path = file });
			gse::log::println(
				"scenario: weather_sun_view capture {} frame {}",
				file.generic_display_string(),
				ctx.frame()
			);
			++next_still;
		}
		co_await gse::scenario::wait_frames(ctx, 1);
	}

	co_await gse::scenario::wait_frames(ctx, flush_frames);
}
