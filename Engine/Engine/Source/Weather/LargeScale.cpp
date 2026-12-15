module gse.weather:large_scale_impl;

import std;

import gse.math;

import :column;
import :large_scale;
import :surface;
import :thermodynamics;

auto gse::weather::describes_a_profile(const large_scale_state& state) -> bool {
	const bool descending = std::ranges::adjacent_find(state.levels, std::ranges::less_equal{}, &large_scale_level::pressure_share) == state.levels.end();
	return state.levels.size() >= 2 && descending && state.surface_pressure > pressure_t<double>{};
}

auto gse::weather::large_scale_at(const large_scale_state& state, const double pressure_share) -> large_scale_level {
	const auto first_above = std::ranges::upper_bound(state.levels, pressure_share, std::ranges::greater{}, &large_scale_level::pressure_share);
	const std::size_t above = std::clamp<std::size_t>(first_above - state.levels.begin(), 1, state.levels.size() - 1);
	const large_scale_level& lower = state.levels[above - 1];
	const large_scale_level& upper = state.levels[above];
	const double weight = std::clamp((lower.pressure_share - pressure_share) / (lower.pressure_share - upper.pressure_share), 0.0, 1.0);

	return {
		.pressure_share = pressure_share,
		.temperature = lower.temperature + (upper.temperature - lower.temperature) * weight,
		.specific_humidity = std::lerp(lower.specific_humidity, upper.specific_humidity, weight),
		.wind = lower.wind + (upper.wind - lower.wind) * weight,
		.temperature_rate = lower.temperature_rate + (upper.temperature_rate - lower.temperature_rate) * weight,
		.humidity_rate = lower.humidity_rate + (upper.humidity_rate - lower.humidity_rate) * weight,
		.wind_rate = lower.wind_rate + (upper.wind_rate - lower.wind_rate) * weight,
	};
}

auto gse::weather::rest_column(column& c, const large_scale_state& state) -> void {
	air_column& air = c.air;

	air.surface_pressure = state.surface_pressure;
	for (std::size_t layer = 0; layer < air.temperature.size(); ++layer) {
		const large_scale_level target = large_scale_at(state, layer_share(air, layer));
		air.temperature[layer] = target.temperature;
		air.vapour[layer] = target.specific_humidity;
		air.cloud_water[layer] = 0.0;
		air.cloud_ice[layer] = 0.0;
		air.cloud_fraction[layer] = 0.0;
		air.wind[layer] = target.wind;
	}

	set_skins(c.base, air.temperature[0]);
	c.base.screen_temperature = air.temperature[0];
	set_ground_temperature(c.base.ground, air.temperature[0]);
}

auto gse::weather::pull_weight(const air_column& air, const std::size_t layer, const large_scale_constants& pulling, const time_t<double> step) -> double {
	const double share = layer_share(air, layer);
	return -std::expm1(-(step / pulling.pull_time)) * std::clamp((pulling.boundary_share - share) / (pulling.boundary_share - pulling.free_air_share), 0.0, 1.0);
}

auto gse::weather::apply_large_scale(column& c, const large_scale_state& state, const column_world& world, const angular_velocity_t<double> vertical_turning, const model_constants& constants, const time_t<double> step) -> void {
	air_column& air = c.air;
	const air_content before = content_of(air, world);

	air.surface_pressure += state.surface_pressure_rate * step;
	for (std::size_t layer = 0; layer < air.temperature.size(); ++layer) {
		const large_scale_level target = large_scale_at(state, layer_share(air, layer));
		const double weight = pull_weight(air, layer, constants.large_scale, step);

		const temperature_t<double> driven_temperature = air.temperature[layer] + target.temperature_rate * step;
		const double driven_vapour = std::max(air.vapour[layer] + target.humidity_rate * step, 0.0);
		air.temperature[layer] = driven_temperature + (target.temperature - driven_temperature) * weight;
		air.vapour[layer] = std::lerp(driven_vapour, target.specific_humidity, weight);
	}
	steer_wind(c, state, vertical_turning, constants, step);

	const air_content after = content_of(air, world);
	c.base.budget.large_scale_energy += after.energy - before.energy;
	c.base.budget.large_scale_water += after.water - before.water;
}

auto gse::weather::steer_wind(column& c, const large_scale_state& state, const angular_velocity_t<double> vertical_turning, const model_constants& constants, const time_t<double> step) -> void {
	air_column& air = c.air;
	const angle_t<double> turned = vertical_turning * step * 2.0;
	const double cosine = cos(turned);
	const double sine = sin(turned);

	for (std::size_t layer = 0; layer < air.wind.size(); ++layer) {
		const large_scale_level target = large_scale_at(state, layer_share(air, layer));
		const double weight = pull_weight(air, layer, constants.large_scale, step);

		const velocity_t<double> east_gap = air.wind[layer].x() + target.wind_rate.x() * step - target.wind.x();
		const velocity_t<double> north_gap = air.wind[layer].y() + target.wind_rate.y() * step - target.wind.y();
		const velocity_t<double> turned_east = east_gap * cosine + north_gap * sine;
		const velocity_t<double> turned_north = north_gap * cosine - east_gap * sine;
		air.wind[layer] = wind_vector(target.wind.x() + turned_east * (1.0 - weight), target.wind.y() + turned_north * (1.0 - weight));
	}
}
