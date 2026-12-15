module gse.weather:thermodynamics_impl;

import std;

import gse.assert;
import gse.math;

import :star_system;
import :thermodynamics;

auto gse::weather::water_vapour_gas_constant() -> specific_gas_constant_t<double> {
	return joules_per_kilogram_kelvin(461.52);
}

auto gse::weather::latent_heat_of_vaporisation() -> specific_energy {
	return joules(2.501e6) / kilograms(1.0);
}

auto gse::weather::latent_heat_of_fusion() -> specific_energy {
	return joules(3.337e5) / kilograms(1.0);
}

auto gse::weather::latent_heat_of_sublimation() -> specific_energy {
	return latent_heat_of_vaporisation() + latent_heat_of_fusion();
}

auto gse::weather::melting_point() -> temperature_t<double> {
	return celsius(0.0);
}

auto gse::weather::settled_change() -> temperature_difference_t<double> {
	return kelvins(1.0e-9);
}

auto gse::weather::liquid_water_density() -> density_t<double> {
	return kilograms_per_cubic_meter(1000.0);
}

auto gse::weather::ice_density() -> density_t<double> {
	return kilograms_per_cubic_meter(920.0);
}

auto gse::weather::specific_heat_of_ice() -> specific_heat_capacity_t<double> {
	return joules_per_cubic_meter_kelvin(2.05e6) / ice_density();
}

auto gse::weather::vapour_share(const atmosphere_description& air) -> double {
	return air.specific_gas_constant / water_vapour_gas_constant();
}

auto gse::weather::water_fit_base() -> pressure_t<double> {
	return hectopascals(6.112);
}

auto gse::weather::water_fit_span() -> temperature_difference_t<double> {
	return kelvins(243.5);
}

auto gse::weather::water_fit_pole() -> temperature_t<double> {
	return celsius(0.0) - water_fit_span();
}

auto gse::weather::fitted_water_curve(const temperature_t<double> temperature) -> saturation_curve {
	const temperature_difference_t<double> above_pole = temperature - water_fit_pole();
	const pressure_t<double> pressure = water_fit_base() * std::exp(water_fit_rate * ((temperature - celsius(0.0)) / above_pole));
	return {
		.pressure = pressure,
		.slope = pressure * (water_fit_span() * water_fit_rate / (above_pole * above_pole)),
	};
}

auto gse::weather::fitted_ice_curve(const temperature_t<double> temperature) -> saturation_curve {
	const double kelvin = temperature / kelvins(1.0);
	const pressure_t<double> pressure = pascals(std::exp(9.550426 - 5723.265 / kelvin + 3.53068 * std::log(kelvin) - 0.00728332 * kelvin));
	return {
		.pressure = pressure,
		.slope = pressure * (5723.265 / (kelvin * kelvin) + 3.53068 / kelvin - 0.00728332) / kelvins(1.0),
	};
}

auto gse::weather::tabulate(const saturation_fit fit) -> saturation_table {
	saturation_table table{
		.coldest = kelvins(100.0),
		.spacing = kelvins(0.5),
	};
	for (std::size_t node = 0; node < saturation_nodes; ++node) {
		table.nodes[node] = fit(table.coldest + table.spacing * static_cast<double>(node));
	}
	return table;
}

auto gse::weather::interpolate(const saturation_table& table, const temperature_t<double> temperature) -> saturation_curve {
	const double position = (temperature - table.coldest) / table.spacing;
	assert(position >= 0.0 && position < static_cast<double>(saturation_nodes - 1), "a saturation was asked for at {}, outside the tabulated {} to {}", temperature, table.coldest, table.coldest + table.spacing * static_cast<double>(saturation_nodes - 1));
	const auto node = static_cast<std::size_t>(position);
	const double along = position - static_cast<double>(node);
	const double along_squared = along * along;
	const double along_cubed = along_squared * along;
	const saturation_curve& below = table.nodes[node];
	const saturation_curve& above = table.nodes[node + 1];
	const temperature_difference_t<double> spacing = table.spacing;
	return {
		.pressure = below.pressure * (2.0 * along_cubed - 3.0 * along_squared + 1.0) + below.slope * spacing * (along_cubed - 2.0 * along_squared + along) + above.pressure * (3.0 * along_squared - 2.0 * along_cubed) + above.slope * spacing * (along_cubed - along_squared),
		.slope = (below.pressure - above.pressure) * (6.0 * along_squared - 6.0 * along) / spacing + below.slope * (3.0 * along_squared - 4.0 * along + 1.0) + above.slope * (3.0 * along_squared - 2.0 * along),
	};
}

auto gse::weather::water_saturation_table() -> const saturation_table& {
	static const saturation_table table = tabulate(fitted_water_curve);
	return table;
}

auto gse::weather::ice_saturation_table() -> const saturation_table& {
	static const saturation_table table = tabulate(fitted_ice_curve);
	return table;
}

auto gse::weather::tabulated_temperatures() -> tabulated_range {
	const saturation_table& table = water_saturation_table();
	return {
		.coldest = table.coldest,
		.warmest = table.coldest + table.spacing * static_cast<double>(saturation_nodes - 1),
	};
}

auto gse::weather::saturation_pressure_over_water(const temperature_t<double> temperature) -> pressure_t<double> {
	return water_saturation_curve(temperature).pressure;
}

auto gse::weather::water_saturation_curve(const temperature_t<double> temperature) -> saturation_curve {
	return interpolate(water_saturation_table(), temperature);
}

auto gse::weather::saturation_pressure_slope_over_water(const temperature_t<double> temperature) -> pressure_per_kelvin {
	return water_saturation_curve(temperature).slope;
}

auto gse::weather::saturation_pressure_over_ice(const temperature_t<double> temperature) -> pressure_t<double> {
	return ice_saturation_curve(temperature).pressure;
}

auto gse::weather::ice_saturation_curve(const temperature_t<double> temperature) -> saturation_curve {
	return interpolate(ice_saturation_table(), temperature);
}

auto gse::weather::saturation_pressure_slope_over_ice(const temperature_t<double> temperature) -> pressure_per_kelvin {
	return ice_saturation_curve(temperature).slope;
}

auto gse::weather::boiling_point(const pressure_t<double> pressure) -> temperature_t<double> {
	const saturation_table& table = water_saturation_table();
	const tabulated_range range = tabulated_temperatures();
	temperature_t<double> below = range.coldest;
	temperature_t<double> above = range.warmest;
	assert(table.nodes.front().pressure < pressure && pressure <= table.nodes.back().pressure, "a boiling point was asked for at {}, outside the tabulated {} to {}", pressure, table.nodes.front().pressure, table.nodes.back().pressure);
	while (above - below > settled_change()) {
		const temperature_t<double> middle = below + (above - below) * 0.5;
		if (interpolate(table, middle).pressure < pressure) {
			below = middle;
		}
		else {
			above = middle;
		}
	}
	return below;
}

auto gse::weather::below_boiling(const temperature_t<double> temperature, const pressure_t<double> pressure) -> temperature_t<double> {
	return saturation_pressure_over_water(temperature) < pressure ? temperature : boiling_point(pressure);
}

auto gse::weather::dew_point(const pressure_t<double> vapour_pressure) -> temperature_t<double> {
	const double logarithm = std::log(vapour_pressure / water_fit_base());
	return celsius(0.0) + water_fit_span() * (logarithm / (water_fit_rate - logarithm));
}

auto gse::weather::mixing_ratio(const double specific_humidity) -> double {
	return specific_humidity / (1.0 - specific_humidity);
}

auto gse::weather::specific_humidity(const pressure_t<double> vapour_pressure, const pressure_t<double> pressure, const double vapour_share) -> double {
	if (vapour_pressure >= pressure) {
		return 1.0;
	}
	return vapour_share * (vapour_pressure / (pressure - vapour_pressure * (1.0 - vapour_share)));
}

auto gse::weather::vapour_pressure(const double specific_humidity, const pressure_t<double> pressure, const double vapour_share) -> pressure_t<double> {
	return pressure * (specific_humidity / (vapour_share + (1.0 - vapour_share) * specific_humidity));
}

auto gse::weather::saturation_specific_humidity(const temperature_t<double> temperature, const pressure_t<double> pressure, const double vapour_share) -> double {
	return specific_humidity(saturation_pressure_over_water(temperature), pressure, vapour_share);
}

auto gse::weather::humidity_slope_at_saturation(const pressure_t<double> saturation, const pressure_per_kelvin saturation_slope, const pressure_t<double> pressure, const double vapour_share) -> humidity_per_kelvin {
	if (saturation >= pressure) {
		return {};
	}
	const pressure_t<double> dry_part = pressure - saturation * (1.0 - vapour_share);
	return saturation_slope * pressure * vapour_share / (dry_part * dry_part);
}

auto gse::weather::saturation_specific_humidity_slope(const temperature_t<double> temperature, const pressure_t<double> pressure, const double vapour_share) -> humidity_per_kelvin {
	const saturation_curve curve = water_saturation_curve(temperature);
	return humidity_slope_at_saturation(curve.pressure, curve.slope, pressure, vapour_share);
}

auto gse::weather::saturation_specific_humidity_over_ice(const temperature_t<double> temperature, const pressure_t<double> pressure, const double vapour_share) -> double {
	return specific_humidity(saturation_pressure_over_ice(temperature), pressure, vapour_share);
}

auto gse::weather::saturation_specific_humidity_slope_over_ice(const temperature_t<double> temperature, const pressure_t<double> pressure, const double vapour_share) -> humidity_per_kelvin {
	const saturation_curve curve = ice_saturation_curve(temperature);
	return humidity_slope_at_saturation(curve.pressure, curve.slope, pressure, vapour_share);
}

auto gse::weather::liquid_share(const temperature_t<double> temperature, const phase_range& phases) -> double {
	const double reach = std::clamp((temperature - phases.ice_only_below) / (phases.water_only_above - phases.ice_only_below), 0.0, 1.0);
	return reach * reach;
}

auto gse::weather::saturation_over_mixed_phase(const temperature_t<double> temperature, const pressure_t<double> pressure, const double vapour_share, const phase_range& phases) -> saturation_point {
	const auto point_on = [&](const saturation_curve& curve, const double liquid) {
		return saturation_point{
			.humidity = specific_humidity(curve.pressure, pressure, vapour_share),
			.slope = humidity_slope_at_saturation(curve.pressure, curve.slope, pressure, vapour_share),
			.liquid_share = liquid,
		};
	};
	if (temperature >= phases.water_only_above) {
		return point_on(water_saturation_curve(temperature), 1.0);
	}
	if (temperature <= phases.ice_only_below) {
		return point_on(ice_saturation_curve(temperature), 0.0);
	}

	const double liquid = liquid_share(temperature, phases);
	const saturation_point water = point_on(water_saturation_curve(temperature), 1.0);
	const saturation_point ice = point_on(ice_saturation_curve(temperature), 0.0);
	const temperature_difference_t<double> span = phases.water_only_above - phases.ice_only_below;
	const humidity_per_kelvin share_slope = 2.0 * ((temperature - phases.ice_only_below) / span) / span;
	return {
		.humidity = liquid * water.humidity + (1.0 - liquid) * ice.humidity,
		.slope = liquid * water.slope + (1.0 - liquid) * ice.slope + share_slope * (water.humidity - ice.humidity),
		.liquid_share = liquid,
	};
}

auto gse::weather::saturation_line(const temperature_t<double> temperature, const pressure_t<double> pressure, const double vapour_share, const phase_range& phases) -> saturation_point {
	const temperature_t<double> touching = below_boiling(temperature, pressure);
	const saturation_point tangent = saturation_over_mixed_phase(touching, pressure, vapour_share, phases);
	return {
		.humidity = tangent.humidity + tangent.slope * (temperature - touching),
		.slope = tangent.slope,
		.liquid_share = tangent.liquid_share,
	};
}

auto gse::weather::virtual_temperature(const temperature_t<double> temperature, const double vapour, const double condensate, const double vapour_share) -> temperature_t<double> {
	return temperature * (1.0 + vapour * (1.0 / vapour_share - 1.0) - condensate);
}

auto gse::weather::relative_humidity(const double specific_humidity, const temperature_t<double> temperature, const pressure_t<double> pressure, const double vapour_share) -> double {
	return vapour_pressure(specific_humidity, pressure, vapour_share) / saturation_pressure_over_water(temperature);
}

auto gse::weather::relative_humidity_at(const fixed_humidity& rule, const double pressure_share) -> double {
	return std::max(rule.surface * (pressure_share - rule.dry_share) / (1.0 - rule.dry_share), 0.0);
}

auto gse::weather::least_specific_humidity(const fixed_humidity& rule) -> double {
	return rule.least_mixing_ratio / (1.0 + rule.least_mixing_ratio);
}

auto gse::weather::potential_temperature(const temperature_t<double> temperature, const pressure_t<double> pressure, const pressure_t<double> reference, const atmosphere_description& air) -> temperature_t<double> {
	return temperature * std::pow(reference / pressure, air.specific_gas_constant / air.specific_heat);
}

auto gse::weather::dry_adiabatic_lapse_rate(const acceleration_t<double> gravity, const atmosphere_description& air) -> lapse_rate_t<double> {
	return gravity / air.specific_heat;
}

auto gse::weather::moist_adiabatic_lapse_rate(const temperature_t<double> temperature, const pressure_t<double> pressure, const acceleration_t<double> gravity, const atmosphere_description& air) -> lapse_rate_t<double> {
	const double share = vapour_share(air);
	const double saturation = mixing_ratio(saturation_specific_humidity(temperature, pressure, share));
	const specific_energy latent = latent_heat_of_vaporisation();
	const specific_energy gas_energy = air.specific_gas_constant * temperature;

	const acceleration_t<double> lifted = gravity * (1.0 + latent * saturation / gas_energy);
	const specific_heat_capacity_t<double> held = air.specific_heat + latent * latent * (saturation * share) / (gas_energy * temperature);
	return lifted / held;
}

auto gse::weather::lifted_condensation_level(const temperature_t<double> temperature, const double specific_humidity, const pressure_t<double> pressure, const acceleration_t<double> gravity, const atmosphere_description& air) -> condensation_level {
	const pressure_t<double> vapour = vapour_pressure(specific_humidity, pressure, vapour_share(air));
	const double heat_ratio = air.specific_heat / air.specific_gas_constant;

	temperature_t<double> level = dew_point(vapour);
	for (int refinement = 0; refinement < newton_refinements; ++refinement) {
		const pressure_t<double> saturation = saturation_pressure_over_water(level);
		const double excess = std::log(saturation / vapour) - heat_ratio * std::log(level / temperature);
		const auto slope = saturation_pressure_slope_over_water(level) / saturation - heat_ratio / level;
		level -= excess / slope;
	}

	return {
		.temperature = level,
		.pressure = pressure * std::pow(level / temperature, heat_ratio),
		.height = (temperature - level) * air.specific_heat / gravity,
	};
}

auto gse::weather::equivalent_potential_temperature(const temperature_t<double> temperature, const double specific_humidity, const pressure_t<double> pressure, const pressure_t<double> reference, const acceleration_t<double> gravity, const atmosphere_description& air) -> temperature_t<double> {
	const condensation_level level = lifted_condensation_level(temperature, specific_humidity, pressure, gravity, air);
	const double released = latent_heat_of_vaporisation() * mixing_ratio(specific_humidity) / (air.specific_heat * level.temperature);
	return potential_temperature(temperature, pressure, reference, air) * std::exp(released);
}

auto gse::weather::wet_bulb_temperature(const temperature_t<double> temperature, const double specific_humidity, const pressure_t<double> pressure, const atmosphere_description& air) -> temperature_t<double> {
	const double share = vapour_share(air);
	const specific_energy latent = latent_heat_of_vaporisation();

	temperature_t<double> wet = below_boiling(temperature, pressure);
	for (int refinement = 0; refinement < newton_refinements; ++refinement) {
		const specific_energy excess = air.specific_heat * (temperature - wet) - latent * (saturation_specific_humidity(wet, pressure, share) - specific_humidity);
		const specific_heat_capacity_t<double> slope = air.specific_heat + latent * saturation_specific_humidity_slope(wet, pressure, share);
		wet += excess / slope;
	}
	return wet;
}
