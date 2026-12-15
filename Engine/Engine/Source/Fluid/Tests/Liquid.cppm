export module gse.tests.fluid_liquid;

import std;

import gse.fluid;
import gse.math;
import gse.test;

export namespace gse::tests::fluid_liquid {
	[[= test::unit{ .tags = "fluid" }]]
	auto water_parses_with_its_units(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "fluid" }]]
	auto negative_viscosity_is_refused(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "fluid" }]]
	auto missing_field_is_refused(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "fluid" }]]
	auto missing_latent_heat_is_refused(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "fluid" }]]
	auto viscosity_beyond_the_stable_range_is_refused(
		test::context& ctx
	) -> void;
}

namespace gse::tests::fluid_liquid {
	constexpr std::string_view optics =
		"[Optics]\n"
		"absorption_red = 0.340 1/m\n"
		"absorption_green = 0.0565 1/m\n"
		"absorption_blue = 0.0092 1/m\n"
		"scattering_red = 0.0007 1/m\n"
		"scattering_green = 0.0019 1/m\n"
		"scattering_blue = 0.0049 1/m\n"
		"refractive_index = 1.333\n"
		"foam = 1.0\n";

	auto liquid_text(
		std::string_view mechanics
	) -> std::string;
}

auto gse::tests::fluid_liquid::liquid_text(const std::string_view mechanics) -> std::string {
	return std::format("[Mechanics]\n{}\n{}", mechanics, optics);
}

auto gse::tests::fluid_liquid::water_parses_with_its_units(test::context& ctx) -> void {
	const auto parsed = fluid::parse_liquid(liquid_text(
		"rest_density = 998.2 kg/m^3\n"
		"viscosity = 1.002 mPa-s\n"
		"surface_tension = 72.75 mN/m\n"
		"freezing_point = 273.15 K\n"
		"latent_heat = 333.55 kJ/kg"
	));
	if (!ctx.expect(parsed.has_value())) {
		return;
	}
	const fluid::liquid_mechanics& mechanics = parsed->mechanics;
	ctx.expect_near(mechanics.rest_density, kilograms_per_cubic_meter(998.2), kilograms_per_cubic_meter(1e-9));
	ctx.expect_near(mechanics.viscosity, pascal_seconds(1.002e-3), pascal_seconds(1e-12));
	ctx.expect_near(mechanics.surface_tension, newtons_per_meter(0.07275), newtons_per_meter(1e-12));
	ctx.expect_near(mechanics.freezing_point, temperature_t<double>(kelvins(273.15)), kelvins(1e-9));
	ctx.expect_near(mechanics.latent_heat, joules_per_kilogram(333550.0), joules_per_kilogram(1e-6));
	ctx.expect_near(parsed->optics.absorption_red, per_meter(0.34), per_meter(1e-12));
	ctx.expect_near(parsed->optics.refractive_index, 1.333, 1e-12);
}

auto gse::tests::fluid_liquid::negative_viscosity_is_refused(test::context& ctx) -> void {
	ctx.expect(!fluid::parse_liquid(liquid_text(
		"rest_density = 998.2 kg/m^3\n"
		"viscosity = -1.0 mPa-s\n"
		"surface_tension = 72.75 mN/m\n"
		"freezing_point = 273.15 K\n"
		"latent_heat = 333.55 kJ/kg"
	)).has_value());
}

auto gse::tests::fluid_liquid::missing_field_is_refused(test::context& ctx) -> void {
	ctx.expect(!fluid::parse_liquid(liquid_text(
		"rest_density = 998.2 kg/m^3\n"
		"viscosity = 1.002 mPa-s\n"
		"freezing_point = 273.15 K\n"
		"latent_heat = 333.55 kJ/kg"
	)).has_value());
}

auto gse::tests::fluid_liquid::missing_latent_heat_is_refused(test::context& ctx) -> void {
	ctx.expect(!fluid::parse_liquid(liquid_text(
		"rest_density = 998.2 kg/m^3\n"
		"viscosity = 1.002 mPa-s\n"
		"surface_tension = 72.75 mN/m\n"
		"freezing_point = 273.15 K"
	)).has_value());
}

auto gse::tests::fluid_liquid::viscosity_beyond_the_stable_range_is_refused(test::context& ctx) -> void {
	const dynamic_viscosity_t<double> limit = fluid::stable_viscosity(kilograms_per_cubic_meter(1261.0));
	const auto mechanics = [](const dynamic_viscosity_t<double> viscosity) {
		return std::format(
			"rest_density = 1261 kg/m^3\n"
			"viscosity = {} Pa-s\n"
			"surface_tension = 63.4 mN/m\n"
			"freezing_point = 291.0 K\n"
			"latent_heat = 199.0 kJ/kg",
			viscosity.as<pascal_seconds>()
		);
	};
	ctx.expect(fluid::parse_liquid(liquid_text(mechanics(limit * 0.9))).has_value());
	ctx.expect(!fluid::parse_liquid(liquid_text(mechanics(limit * 1.1))).has_value());
}
