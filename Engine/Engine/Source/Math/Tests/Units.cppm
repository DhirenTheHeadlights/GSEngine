export module gse.tests.units;

import std;

import gse.math;
import gse.test;

export namespace gse::tests::units {
	[[= test::unit{ .tags = "units" }]]
	auto conversions_round_trip(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "units" }]]
	auto dimension_products_hold_at_runtime(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "units" }]]
	auto sqrt_of_area_is_length(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "units" }]]
	auto cbrt_of_volume_rate_is_velocity(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "units" }]]
	auto mixed_unit_multiply_lands_at_the_right_scale(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "units" }]]
	auto temperatures_are_absolute_and_differences_relative(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "units" }]]
	auto weather_units_convert(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "units" }]]
	auto temperature_products_hold_at_runtime(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "units" }]]
	auto format_selects_a_unit_named_with_digits(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "units" }]]
	auto heat_units_hold_at_runtime(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "units" }]]
	auto liquid_units_hold_at_runtime(
		test::context& ctx
	) -> void;
}

auto gse::tests::units::conversions_round_trip(test::context& ctx) -> void {
	const length tolerance = millimeters(1e-3f);
	ctx.expect_near(kilometers(1.f), meters(1000.f), tolerance);
	ctx.expect_near(centimeters(250.f), meters(2.5f), tolerance);
	ctx.expect_near(millimeters(1500.f), meters(1.5f), tolerance);

	const angle angular_tolerance = radians(1e-6f);
	ctx.expect_near(degrees(180.f), radians(std::numbers::pi_v<float>), angular_tolerance);
}

auto gse::tests::units::dimension_products_hold_at_runtime(test::context& ctx) -> void {
	ctx.expect_near(meters(3.f) * meters(4.f), square_meters(12.f), square_meters(1e-5f));
	ctx.expect_near(meters(10.f) / seconds(2.f), meters_per_second(5.f), meters_per_second(1e-5f));
	ctx.expect_near(newtons(4.f) * meters(3.f), joules(12.f), joules(1e-5f));
	ctx.expect_near(meters_per_second(6.f) / seconds(3.f), meters_per_second_squared(2.f), meters_per_second_squared(1e-5f));
}

auto gse::tests::units::sqrt_of_area_is_length(test::context& ctx) -> void {
	const area square = meters(3.f) * meters(3.f);
	if (!ctx.expect(square > area{})) {
		return;
	}
	ctx.expect_near(sqrt(square), meters(3.f), millimeters(1e-3f));
}

auto gse::tests::units::cbrt_of_volume_rate_is_velocity(test::context& ctx) -> void {
	const auto cubed = meters_per_second(2.f) * meters_per_second(2.f) * meters_per_second(2.f);
	const velocity root = cbrt(cubed);
	ctx.expect_near(root, meters_per_second(2.f), meters_per_second(1e-5f));
	ctx.expect_near(cbrt(meters(1000.f) * meters(1.f) * meters(1.f)), meters(10.f), millimeters(1e-2f));
}

auto gse::tests::units::mixed_unit_multiply_lands_at_the_right_scale(test::context& ctx) -> void {
	ctx.expect_near(centimeters(50.f) * meters(2.f), square_meters(1.f), square_meters(1e-5f));
	ctx.expect_near(kilometers(2.f) / hours(1.f), kilometers_per_hour(2.f), kilometers_per_hour(1e-3f));
}

auto gse::tests::units::temperatures_are_absolute_and_differences_relative(test::context& ctx) -> void {
	const temperature_difference tolerance = kelvins(1e-3f);
	const temperature freezing = celsius(0.f);
	const temperature mild = celsius(15.f);

	ctx.expect_near(freezing, temperature(kelvins(273.15f)), tolerance);
	ctx.expect_near(mild - freezing, kelvins(15.f), tolerance);
	ctx.expect_near(freezing + kelvins(15.f), mild, tolerance);
	ctx.expect_near(mild - kelvins(15.f), freezing, tolerance);
	ctx.expect(mild > freezing);
	ctx.expect_near(mild / freezing, 288.15f / 273.15f, 1e-6f);
}

auto gse::tests::units::weather_units_convert(test::context& ctx) -> void {
	ctx.expect_near(hectopascals(1013.25f), pascals(101325.f), pascals(0.5f));
	ctx.expect_near(millimeters_per_hour(36.f), meters_per_second(1e-5f), meters_per_second(1e-9f));
	ctx.expect_near(kelvins_per_kilometer(6.5f), kelvins_per_meter(0.0065f), kelvins_per_meter(1e-7f));
	ctx.expect_near(per_centimeter(2500.0) * centimeters(0.02), 50.0, 1e-12);
	ctx.expect_near(days(2.0), hours(48.0), nanoseconds(1.0));
	ctx.expect_near(astronomical_units(1.0), kilometers(149'597'870.7), millimeters(1.0));
}

auto gse::tests::units::temperature_products_hold_at_runtime(test::context& ctx) -> void {
	ctx.expect_near(kelvins_per_kilometer(9.8f) * kilometers(2.f), kelvins(19.6f), kelvins(1e-4f));
	ctx.expect_near(kelvins(13.f) / kilometers(2.f), kelvins_per_kilometer(6.5f), kelvins_per_kilometer(1e-4f));
	ctx.expect_near(joules_per_kilogram_kelvin(1004.f) * kelvins(10.f) * kilograms(2.f), joules(20080.f), joules(0.01f));

	const auto attraction = cubic_meters_per_kilogram_second_squared(6.6743e-11) * kilograms(5.972e24) * kilograms(1.0) / (meters(6.371e6) * meters(6.371e6));
	ctx.expect_near(attraction, newtons(9.820), newtons(0.005));
}

auto gse::tests::units::format_selects_a_unit_named_with_digits(test::context& ctx) -> void {
	const auto half_turn = radians_per_second_squared(std::numbers::pi);
	ctx.expect_eq(std::format("{:.1f:deg/s^2}", half_turn), std::string("180.0 deg/s^2"));
	ctx.expect_eq(std::format("{:.1f:deg/s^2!}", half_turn), std::string("180.0"));
	ctx.expect_eq(std::format("{:.2f:W/m^2!}", watts_per_square_meter(1361.0)), std::string("1361.00"));
}

auto gse::tests::units::heat_units_hold_at_runtime(test::context& ctx) -> void {
	ctx.expect_near(watts_per_meter_kelvin(1.2) * kelvins(5.0) / meters(0.1), watts_per_square_meter(60.0), watts_per_square_meter(1e-9));
	ctx.expect_near(joules_per_cubic_meter_kelvin(2.0e6) * cubic_meters(0.5) * kelvins(2.0), joules(2.0e6), joules(1e-6));
	ctx.expect_near(kelvins_per_day(2.0) * hours(12.0), kelvins(1.0), kelvins(1e-12));
	ctx.expect_near(kelvins(3.0) / hours(1.0), kelvins_per_day(72.0), kelvins_per_day(1e-9));

	const temperature_t<double> surface = kelvins(288.15);
	const auto emitted = watts_per_square_meter_kelvin_fourth(5.670374419e-8) * surface * surface * surface * surface;
	ctx.expect_near(emitted, watts_per_square_meter(390.9185), watts_per_square_meter(1e-3));

	const specific_gas_constant_t<double> dry_air = joules_per_kilogram_kelvin(287.05);
	ctx.expect_near(hectopascals(1000.0) / (dry_air * surface), kilograms_per_cubic_meter(1.20899), kilograms_per_cubic_meter(1e-4));
}

auto gse::tests::units::liquid_units_hold_at_runtime(test::context& ctx) -> void {
	ctx.expect_near(centipoise(1.002), millipascal_seconds(1.002), millipascal_seconds(1e-12));
	ctx.expect_near(millipascal_seconds(1000.0), pascal_seconds(1.0), pascal_seconds(1e-12));
	ctx.expect_near(pascal_seconds(2.0) / seconds(0.5), pascals(4.0), pascals(1e-12));
	ctx.expect_near(millinewtons_per_meter(72.75) / millimeters(1.0), pascals(72.75), pascals(1e-9));
	ctx.expect_near(millipascal_seconds(1.0) / kilograms_per_cubic_meter(1000.0) * seconds(1.0), square_meters(1e-6), square_meters(1e-15));
	ctx.expect_near(kilojoules_per_kilogram(334.0) * kilograms(2.0), kilojoules(668.0), joules(1e-9));
	ctx.expect_near(watts_per_square_meter_kelvin(20.0) * kelvins(10.0) / (kilograms_per_cubic_meter(1000.0) * kilojoules_per_kilogram(334.0)), meters_per_second(200.0 / 334.0e6), meters_per_second(1e-18));
}
