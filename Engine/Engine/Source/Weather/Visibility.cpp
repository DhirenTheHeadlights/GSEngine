module gse.weather:visibility_impl;

import gse.math;
import std;

import :column;
import :visibility;

auto gse::weather::screen_visibility(const column& c, const column_world& world, const model_constants& constants) -> length_t<double> {
	const visibility_constants& rules = constants.visibility;
	const air_column& air = c.air;
	const density_t<double> density = layer_density(air, world, 0);

	const inverse_length extinction = extinction_of(density * air.cloud_water[0], rules.cloud_water, rules) + extinction_of(density * air.cloud_ice[0], rules.cloud_ice, rules) + extinction_of(
		falling_content(
			c.work.landing_liquid,
			rules.rain_fall_speed,
			rules.rain_fall_content,
			rules.rain_fall_exponent
			),
		rules.rain,
		rules
		) + extinction_of(
			falling_content(
				c.work.landing_solid,
				rules.snow_fall_speed,
				rules.snow_fall_content,
				rules.snow_fall_exponent
			),
			rules.snow,
			rules
		) + rules.clear_air * (density / rules.clear_air_density);
	return -std::log(rules.contrast_threshold) / extinction;
}

auto gse::weather::extinction_of(const density_t<double> content, const extinction_fit& fit, const visibility_constants& constants) -> inverse_length {
	return fit.per_content * std::pow(content / constants.reference_content, fit.exponent);
}

auto gse::weather::falling_content(const mass_flux flux, const velocity_t<double> speed, const density_t<double> content, const double exponent) -> density_t<double> {
	return content * std::pow(flux / (content * speed), 1.0 / (1.0 + exponent));
}
