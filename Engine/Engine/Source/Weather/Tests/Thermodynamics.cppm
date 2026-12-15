export module gse.tests.weather_thermodynamics;

import std;

import gse.math;
import gse.test;
import gse.weather;

export namespace gse::tests::weather_thermodynamics {
	[[= test::unit{ .tags = "weather" }]]
	auto saturation_over_water_matches_the_tables(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto saturation_over_ice_matches_the_tables(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto saturation_slopes_match_the_curves(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto tabulated_saturation_follows_its_formulas(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto water_boils_where_its_vapour_pressure_reaches_the_air_pressure(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto dry_air_cools_at_gravity_over_specific_heat(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto condensation_level_matches_boltons_formula(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto humidity_measures_round_trip(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto wet_bulb_lies_between_dew_point_and_temperature(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto wet_bulb_of_air_past_boiling_stays_below_boiling(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto saturated_air_cools_more_slowly(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto condensing_vapour_raises_the_potential_temperature(
		test::context& ctx
	) -> void;
}

namespace gse::tests::weather_thermodynamics {
	struct tabulated_pressure {
		temperature_t<double> temperature;
		pressure_t<double> pressure;
	};

	struct lifted_parcel {
		temperature_t<double> temperature;
		double relative_humidity = 0.0;
	};

	auto earth_air() -> gse::weather::atmosphere_description;

	auto earth_gravity() -> acceleration_t<double>;
}

auto gse::tests::weather_thermodynamics::earth_air() -> gse::weather::atmosphere_description {
	return {
		.specific_gas_constant = joules_per_kilogram_kelvin(287.05287),
		.specific_heat = joules_per_kilogram_kelvin(1004.685),
	};
}

auto gse::tests::weather_thermodynamics::earth_gravity() -> acceleration_t<double> {
	return gse::weather::surface_gravity({
		.mass = kilograms(5.97217e24),
		.radius = kilometers(6371.0088),
	});
}

auto gse::tests::weather_thermodynamics::saturation_over_water_matches_the_tables(test::context& ctx) -> void {
	const std::array table{
		tabulated_pressure{ .temperature = celsius(-40.0), .pressure = hectopascals(0.1891) },
		tabulated_pressure{ .temperature = celsius(-30.0), .pressure = hectopascals(0.5088) },
		tabulated_pressure{ .temperature = celsius(-20.0), .pressure = hectopascals(1.2540) },
		tabulated_pressure{ .temperature = celsius(-10.0), .pressure = hectopascals(2.8627) },
		tabulated_pressure{ .temperature = celsius(0.0), .pressure = hectopascals(6.1078) },
		tabulated_pressure{ .temperature = celsius(10.0), .pressure = hectopascals(12.272) },
		tabulated_pressure{ .temperature = celsius(20.0), .pressure = hectopascals(23.373) },
		tabulated_pressure{ .temperature = celsius(30.0), .pressure = hectopascals(42.430) },
		tabulated_pressure{ .temperature = celsius(40.0), .pressure = hectopascals(73.777) },
	};
	for (const tabulated_pressure& row : table) {
		ctx.expect_near(gse::weather::saturation_pressure_over_water(row.temperature), row.pressure, row.pressure * 0.005);
	}
}

auto gse::tests::weather_thermodynamics::saturation_over_ice_matches_the_tables(test::context& ctx) -> void {
	const std::array table{
		tabulated_pressure{ .temperature = celsius(-40.0), .pressure = hectopascals(0.1283) },
		tabulated_pressure{ .temperature = celsius(-30.0), .pressure = hectopascals(0.3798) },
		tabulated_pressure{ .temperature = celsius(-20.0), .pressure = hectopascals(1.032) },
		tabulated_pressure{ .temperature = celsius(-10.0), .pressure = hectopascals(2.597) },
		tabulated_pressure{ .temperature = celsius(0.0), .pressure = hectopascals(6.107) },
	};
	for (const tabulated_pressure& row : table) {
		ctx.expect_near(gse::weather::saturation_pressure_over_ice(row.temperature), row.pressure, row.pressure * 0.005);
	}
	ctx.expect(gse::weather::saturation_pressure_over_ice(celsius(-20.0)) < gse::weather::saturation_pressure_over_water(celsius(-20.0)));
}

auto gse::tests::weather_thermodynamics::saturation_slopes_match_the_curves(test::context& ctx) -> void {
	const temperature_difference_t<double> nudge = kelvins(0.01);
	for (const double warmth : { -35.0, -10.0, 5.0, 25.0 }) {
		const temperature_t<double> temperature = celsius(warmth);
		const auto water_slope = (gse::weather::saturation_pressure_over_water(temperature + nudge) - gse::weather::saturation_pressure_over_water(temperature - nudge)) / (nudge * 2.0);
		ctx.expect_near(gse::weather::saturation_pressure_slope_over_water(temperature), water_slope, water_slope * 1e-5);
	}
	for (const double warmth : { -35.0, -10.0 }) {
		const temperature_t<double> temperature = celsius(warmth);
		const auto ice_slope = (gse::weather::saturation_pressure_over_ice(temperature + nudge) - gse::weather::saturation_pressure_over_ice(temperature - nudge)) / (nudge * 2.0);
		ctx.expect_near(gse::weather::saturation_pressure_slope_over_ice(temperature), ice_slope, ice_slope * 1e-5);
	}
}

auto gse::tests::weather_thermodynamics::tabulated_saturation_follows_its_formulas(test::context& ctx) -> void {
	for (temperature_t<double> temperature = kelvins(180.0); temperature < kelvins(330.0); temperature += kelvins(0.0137)) {
		const double celsius_degrees = (temperature - celsius(0.0)) / kelvins(1.0);
		const double kelvin = temperature / kelvins(1.0);
		const pressure_t<double> over_water = hectopascals(6.112 * std::exp(17.67 * celsius_degrees / (celsius_degrees + 243.5)));
		const auto water_slope = over_water * (17.67 * 243.5 / ((celsius_degrees + 243.5) * (celsius_degrees + 243.5))) / kelvins(1.0);
		const pressure_t<double> over_ice = pascals(std::exp(9.550426 - 5723.265 / kelvin + 3.53068 * std::log(kelvin) - 0.00728332 * kelvin));
		const auto ice_slope = over_ice * (5723.265 / (kelvin * kelvin) + 3.53068 / kelvin - 0.00728332) / kelvins(1.0);

		ctx.expect_near(gse::weather::saturation_pressure_over_water(temperature), over_water, over_water * 1e-6);
		ctx.expect_near(gse::weather::saturation_pressure_over_ice(temperature), over_ice, over_ice * 1e-6);
		ctx.expect_near(gse::weather::saturation_pressure_slope_over_water(temperature), water_slope, water_slope * 1e-4);
		ctx.expect_near(gse::weather::saturation_pressure_slope_over_ice(temperature), ice_slope, ice_slope * 1e-4);
	}
}

auto gse::tests::weather_thermodynamics::water_boils_where_its_vapour_pressure_reaches_the_air_pressure(test::context& ctx) -> void {
	for (const double hectopascal : { 100.0, 200.0, 500.0, 1000.0, 1500.0, 2500.0 }) {
		const pressure_t<double> pressure = hectopascals(hectopascal);
		const temperature_t<double> boiling = gse::weather::boiling_point(pressure);
		ctx.expect(gse::weather::saturation_pressure_over_water(boiling) < pressure);
		ctx.expect(gse::weather::saturation_pressure_over_water(boiling + kelvins(1e-6)) >= pressure);
		ctx.expect(gse::weather::saturation_pressure_slope_over_water(boiling) > gse::weather::pressure_per_kelvin{});
		ctx.expect_near(boiling, gse::weather::dew_point(pressure), kelvins(1e-3));
	}
}

auto gse::tests::weather_thermodynamics::dry_air_cools_at_gravity_over_specific_heat(test::context& ctx) -> void {
	ctx.expect_near(earth_gravity(), meters_per_second_squared(9.8203), meters_per_second_squared(0.0005));
	ctx.expect_near(gse::weather::dry_adiabatic_lapse_rate(earth_gravity(), earth_air()), kelvins_per_kilometer(9.8), kelvins_per_kilometer(0.098));

	const pressure_t<double> reference = hectopascals(1000.0);
	const temperature_t<double> aloft = gse::weather::potential_temperature(celsius(-10.0), hectopascals(700.0), reference, earth_air());
	ctx.expect_near(aloft, temperature_t<double>(kelvins(291.38)), kelvins(0.02));
	ctx.expect_near(gse::weather::potential_temperature(celsius(15.0), reference, reference, earth_air()), celsius(15.0), kelvins(1e-9));
}

auto gse::tests::weather_thermodynamics::condensation_level_matches_boltons_formula(test::context& ctx) -> void {
	const gse::weather::atmosphere_description air = earth_air();
	const acceleration_t<double> gravity = earth_gravity();
	const pressure_t<double> pressure = hectopascals(1000.0);
	const double share = gse::weather::vapour_share(air);

	const std::array parcels{
		lifted_parcel{ .temperature = celsius(30.0), .relative_humidity = 0.3 },
		lifted_parcel{ .temperature = celsius(30.0), .relative_humidity = 0.6 },
		lifted_parcel{ .temperature = celsius(30.0), .relative_humidity = 0.9 },
		lifted_parcel{ .temperature = celsius(20.0), .relative_humidity = 0.2 },
		lifted_parcel{ .temperature = celsius(20.0), .relative_humidity = 0.5 },
		lifted_parcel{ .temperature = celsius(20.0), .relative_humidity = 0.8 },
		lifted_parcel{ .temperature = celsius(10.0), .relative_humidity = 0.4 },
		lifted_parcel{ .temperature = celsius(10.0), .relative_humidity = 0.7 },
		lifted_parcel{ .temperature = celsius(0.0), .relative_humidity = 0.5 },
		lifted_parcel{ .temperature = celsius(-10.0), .relative_humidity = 0.6 },
	};
	for (const lifted_parcel& parcel : parcels) {
		const double above_fit = (parcel.temperature - kelvins(55.0)) / kelvins(1.0);
		const temperature_t<double> fitted = kelvins(1.0 / (1.0 / above_fit - std::log(parcel.relative_humidity) / 2840.0) + 55.0);
		const length_t<double> fitted_height = (parcel.temperature - fitted) * air.specific_heat / gravity;

		const pressure_t<double> vapour = gse::weather::saturation_pressure_over_water(parcel.temperature) * parcel.relative_humidity;
		const gse::weather::condensation_level level = gse::weather::lifted_condensation_level(parcel.temperature, gse::weather::specific_humidity(vapour, pressure, share), pressure, gravity, air);

		ctx.expect_near(level.height, fitted_height, meters(100.0));
		ctx.expect_near(gse::weather::saturation_pressure_over_water(level.temperature) / gse::weather::vapour_pressure(gse::weather::specific_humidity(vapour, pressure, share), level.pressure, share), 1.0, 1e-9);
	}
}

auto gse::tests::weather_thermodynamics::humidity_measures_round_trip(test::context& ctx) -> void {
	const double share = gse::weather::vapour_share(earth_air());
	const pressure_t<double> pressure = hectopascals(900.0);
	const temperature_t<double> temperature = celsius(18.0);
	ctx.expect_near(share, 0.62197, 1e-4);

	const pressure_t<double> saturation = gse::weather::saturation_pressure_over_water(temperature);
	const double humidity = gse::weather::specific_humidity(saturation * 0.6, pressure, share);
	ctx.expect_near(gse::weather::vapour_pressure(humidity, pressure, share), saturation * 0.6, pascals(1e-9));
	ctx.expect_near(gse::weather::relative_humidity(humidity, temperature, pressure, share), 0.6, 1e-12);
	ctx.expect_near(gse::weather::relative_humidity(gse::weather::saturation_specific_humidity(temperature, pressure, share), temperature, pressure, share), 1.0, 1e-12);
	ctx.expect_near(gse::weather::dew_point(saturation), temperature, kelvins(1e-6));
	ctx.expect_near(gse::weather::mixing_ratio(humidity), humidity / (1.0 - humidity), 1e-15);

	const temperature_difference_t<double> nudge = kelvins(0.01);
	const double rise = gse::weather::saturation_specific_humidity(temperature + nudge, pressure, share) - gse::weather::saturation_specific_humidity(temperature - nudge, pressure, share);
	ctx.expect_near(gse::weather::saturation_specific_humidity_slope(temperature, pressure, share) * (nudge * 2.0), rise, rise * 1e-5);
	ctx.expect_eq(gse::weather::saturation_specific_humidity(celsius(60.0), hectopascals(100.0), share), 1.0);
}

auto gse::tests::weather_thermodynamics::wet_bulb_lies_between_dew_point_and_temperature(test::context& ctx) -> void {
	const gse::weather::atmosphere_description air = earth_air();
	const double share = gse::weather::vapour_share(air);
	const pressure_t<double> pressure = hectopascals(1000.0);
	const temperature_t<double> temperature = celsius(25.0);

	const pressure_t<double> vapour = gse::weather::saturation_pressure_over_water(temperature) * 0.5;
	const temperature_t<double> wet = gse::weather::wet_bulb_temperature(temperature, gse::weather::specific_humidity(vapour, pressure, share), pressure, air);
	ctx.expect(wet < temperature);
	ctx.expect(wet > gse::weather::dew_point(vapour));
	ctx.expect_near(wet, celsius(17.83), kelvins(0.1));

	const double saturated = gse::weather::saturation_specific_humidity(temperature, pressure, share);
	ctx.expect_near(gse::weather::wet_bulb_temperature(temperature, saturated, pressure, air), temperature, kelvins(1e-9));
}

auto gse::tests::weather_thermodynamics::wet_bulb_of_air_past_boiling_stays_below_boiling(test::context& ctx) -> void {
	const gse::weather::atmosphere_description air = earth_air();
	const double share = gse::weather::vapour_share(air);
	const specific_energy latent = gse::weather::latent_heat_of_vaporisation();

	for (const pressure_t<double> pressure : { hectopascals(1000.0), hectopascals(500.0) }) {
		const temperature_t<double> boiling = gse::weather::boiling_point(pressure);
		for (const temperature_difference_t<double> past : { kelvins(0.5), kelvins(8.0) }) {
			const temperature_t<double> temperature = boiling + past;
			const double humidity = 0.02;
			const temperature_t<double> wet = gse::weather::wet_bulb_temperature(temperature, humidity, pressure, air);
			ctx.expect(wet < boiling);
			ctx.expect(wet > gse::weather::dew_point(gse::weather::vapour_pressure(humidity, pressure, share)));
			const specific_energy cooled = air.specific_heat * (temperature - wet);
			const specific_energy evaporated = latent * (gse::weather::saturation_specific_humidity(wet, pressure, share) - humidity);
			ctx.expect_near(cooled, evaporated, air.specific_heat * kelvins(0.1));
		}
	}
}

auto gse::tests::weather_thermodynamics::saturated_air_cools_more_slowly(test::context& ctx) -> void {
	const gse::weather::atmosphere_description air = earth_air();
	const acceleration_t<double> gravity = earth_gravity();

	const lapse_rate_t<double> warm = gse::weather::moist_adiabatic_lapse_rate(celsius(20.0), hectopascals(1000.0), gravity, air);
	ctx.expect_near(warm, kelvins_per_kilometer(4.23), kelvins_per_kilometer(0.05));

	const lapse_rate_t<double> cold = gse::weather::moist_adiabatic_lapse_rate(celsius(-40.0), hectopascals(300.0), gravity, air);
	const lapse_rate_t<double> dry = gse::weather::dry_adiabatic_lapse_rate(gravity, air);
	ctx.expect(warm < cold);
	ctx.expect(cold < dry);
	ctx.expect_near(cold, dry, kelvins_per_kilometer(1.0));
}

auto gse::tests::weather_thermodynamics::condensing_vapour_raises_the_potential_temperature(test::context& ctx) -> void {
	const gse::weather::atmosphere_description air = earth_air();
	const double share = gse::weather::vapour_share(air);
	const pressure_t<double> pressure = hectopascals(1000.0);
	const temperature_t<double> temperature = celsius(20.0);

	const double humidity = gse::weather::specific_humidity(gse::weather::saturation_pressure_over_water(temperature) * 0.5, pressure, share);
	const temperature_t<double> equivalent = gse::weather::equivalent_potential_temperature(temperature, humidity, pressure, pressure, earth_gravity(), air);
	ctx.expect_near(equivalent - temperature, kelvins(19.8), kelvins(0.3));
}
