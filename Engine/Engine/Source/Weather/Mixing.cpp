module gse.weather:mixing_impl;

import std;

import gse.core;
import gse.diag;
import gse.math;

import :column;
import :mixing;
import :radiation;
import :surface;
import :thermodynamics;

auto gse::weather::stability_factor(const double stability, const double shape, const mixing_constants& constants) -> double {
	if (stability >= 0.0) {
		const double damped = 1.0 + constants.stable_damping * stability;
		return 1.0 / (damped * damped);
	}
	return 1.0 - constants.unstable_gain * stability / (1.0 + shape * constants.unstable_gain * std::sqrt(-stability));
}

auto gse::weather::exchange_between_layers(column& c, const column_world& world, const mixing_constants& constants, const time_t<double> step) -> void {
	const air_column& air = c.air;
	column_workspace& work = c.work;
	const specific_heat_capacity_t<double> heat = world.air.specific_heat;
	const auto least_shear_squared = constants.least_shear * constants.least_shear;

	for (std::size_t edge = 1; edge < air.temperature.size(); ++edge) {
		const std::size_t below = edge - 1;
		const length_t<double> lower = work.height[below];
		const length_t<double> depth = work.height[edge] - lower;
		const temperature_t<double> temperature = air.temperature[below] + (air.temperature[edge] - air.temperature[below]) * 0.5;
		const density_t<double> density = edge_pressure(air, edge) / (world.air.specific_gas_constant * temperature);

		const velocity_t<double> eastward = air.wind[edge].x() - air.wind[below].x();
		const velocity_t<double> northward = air.wind[edge].y() - air.wind[below].y();
		const auto shear_squared = std::max(eastward * eastward + northward * northward, least_shear_squared);
		const double stability = (world.gravity * depth) * (work.static_energy[edge] - work.static_energy[below]) / ((heat * temperature) * shear_squared);

		const length_t<double> reach = work.edge_height[edge] * constants.von_karman;
		const length_t<double> mixing_length = reach / (1.0 + reach / constants.asymptotic_length);
		const area_t<double> mixing_area = mixing_length * mixing_length;
		const double curvature = mixing_area / sqrt(lower * depth * depth * depth) * std::pow(std::cbrt((lower + depth) / lower) - 1.0, 1.5);

		const mass_per_area carried = density * (mixing_area * (sqrt(shear_squared) / depth)) * step / depth;
		work.heat_exchange[edge] = carried * (stability_factor(stability, constants.unstable_heat_shape * curvature, constants) / constants.neutral_heat_ratio);
		work.momentum_exchange[edge] = carried * stability_factor(stability, constants.unstable_momentum_shape * curvature, constants);
	}
}

auto gse::weather::momentum_shift(const double stability, const mixing_constants& constants) -> double {
	if (stability < 0.0) {
		const double x = std::sqrt(std::sqrt(1.0 - constants.unstable_profile_gain * stability));
		return std::numbers::pi / 2.0 - 2.0 * std::atan(x) + std::log((1.0 + x) * (1.0 + x) * (1.0 + x * x) / 8.0);
	}
	const stable_profile_fit& fit = constants.stable_profile;
	return -fit.b * (stability - fit.c / fit.d) * std::exp(-fit.d * stability) - fit.a * stability - fit.b * fit.c / fit.d;
}

auto gse::weather::heat_shift(const double stability, const mixing_constants& constants) -> double {
	if (stability < 0.0) {
		const double x = std::sqrt(std::sqrt(1.0 - constants.unstable_profile_gain * stability));
		return 2.0 * std::log((1.0 + x * x) / 2.0);
	}
	const stable_profile_fit& fit = constants.stable_profile;
	return -fit.b * (stability - fit.c / fit.d) * std::exp(-fit.d * stability) - std::pow(1.0 + 2.0 * fit.a * stability / 3.0, 1.5) - fit.b * fit.c / fit.d + 1.0;
}

auto gse::weather::momentum_shift_slope(const double stability, const mixing_constants& constants) -> double {
	if (stability < 0.0) {
		const double x = std::sqrt(std::sqrt(1.0 - constants.unstable_profile_gain * stability));
		return -constants.unstable_profile_gain / (4.0 * x * x * x) * (2.0 / (1.0 + x) + 2.0 * (x - 1.0) / (1.0 + x * x));
	}
	const stable_profile_fit& fit = constants.stable_profile;
	return -fit.b * std::exp(-fit.d * stability) * (1.0 + fit.c - fit.d * stability) - fit.a;
}

auto gse::weather::heat_shift_slope(const double stability, const mixing_constants& constants) -> double {
	if (stability < 0.0) {
		const double x = std::sqrt(std::sqrt(1.0 - constants.unstable_profile_gain * stability));
		return -constants.unstable_profile_gain / (4.0 * x * x * x) * (4.0 * x / (1.0 + x * x));
	}
	const stable_profile_fit& fit = constants.stable_profile;
	return -fit.b * std::exp(-fit.d * stability) * (1.0 + fit.c - fit.d * stability) - fit.a * std::sqrt(1.0 + 2.0 * fit.a * stability / 3.0);
}

auto gse::weather::momentum_profile(const length_t<double> height, const surface_roughness& roughness, const inverse_length obukhov, const mixing_constants& constants) -> double {
	const length_t<double> reach = height + roughness.momentum;
	return std::log(reach / roughness.momentum) - momentum_shift(reach * obukhov, constants) + momentum_shift(roughness.momentum * obukhov, constants);
}

auto gse::weather::scalar_profile(const length_t<double> height, const length_t<double> momentum_roughness, const length_t<double> scalar_roughness, const inverse_length obukhov, const mixing_constants& constants) -> double {
	const length_t<double> reach = height + momentum_roughness;
	return std::log(reach / scalar_roughness) - heat_shift(reach * obukhov, constants) + heat_shift(scalar_roughness * obukhov, constants);
}

auto gse::weather::coefficients_at(const length_t<double> height, const surface_roughness& roughness, const inverse_length obukhov, const mixing_constants& constants) -> surface_coefficients {
	const double squared = constants.von_karman * constants.von_karman;
	const double momentum = momentum_profile(height, roughness, obukhov, constants);
	return {
		.momentum = squared / (momentum * momentum),
		.heat = squared / (momentum * scalar_profile(height, roughness.momentum, roughness.heat, obukhov, constants)),
		.moisture = squared / (momentum * scalar_profile(height, roughness.momentum, roughness.moisture, obukhov, constants)),
	};
}

auto gse::weather::richardson_of_stability(const double stability, const length_t<double> height, const surface_roughness& roughness, const mixing_constants& constants) -> richardson_fit {
	const length_t<double> reach = height + roughness.momentum;
	const inverse_length obukhov = stability / reach;
	const double momentum_share = roughness.momentum / reach;
	const double heat_share = roughness.heat / reach;
	const double momentum = momentum_profile(height, roughness, obukhov, constants);
	const double heat = scalar_profile(height, roughness.momentum, roughness.heat, obukhov, constants);
	const double momentum_slope = -momentum_shift_slope(stability, constants) + momentum_share * momentum_shift_slope(stability * momentum_share, constants);
	const double heat_slope = -heat_shift_slope(stability, constants) + heat_share * heat_shift_slope(stability * heat_share, constants);
	const double squared = momentum * momentum;
	return {
		.richardson = stability * heat / squared,
		.slope = heat / squared + stability * heat_slope / squared - 2.0 * stability * heat * momentum_slope / (squared * momentum),
	};
}

auto gse::weather::stability_of(const double richardson, const length_t<double> height, const surface_roughness& roughness, const std::optional<double> start, const mixing_constants& constants) -> double {
	if (richardson > 0.0 && richardson >= richardson_of_stability(constants.most_stable, height, roughness, constants).richardson) {
		return constants.most_stable;
	}
	const auto neutral_guess = [&] {
		const length_t<double> reach = height + roughness.momentum;
		const double neutral_momentum = std::log(reach / roughness.momentum);
		return std::min(richardson * neutral_momentum * neutral_momentum / std::log(reach / roughness.heat), constants.most_stable);
	};
	double stability = std::min(start.value_or(neutral_guess()), constants.most_stable);
	if (stability * richardson <= 0.0) {
		stability = neutral_guess();
	}
	for (std::size_t pass = 0; pass < constants.stability_passes && stability != 0.0; ++pass) {
		const richardson_fit fit = richardson_of_stability(stability, height, roughness, constants);
		double next = stability - (fit.richardson - richardson) / fit.slope;
		if (next * richardson <= 0.0) {
			next = stability / 2.0;
		}
		if (next > constants.most_stable) {
			next = (stability + constants.most_stable) / 2.0;
		}
		const bool settled = std::abs(next - stability) <= constants.settled_stability * std::max(1.0, std::abs(stability));
		stability = next;
		if (settled) {
			break;
		}
	}
	return stability;
}

auto gse::weather::surface_layer_of(const column& c, const column_world& world, const model_constants& constants, const surface_tile& tile, const irradiance_t<double> sunlight) -> surface_layer {
	const air_column& air = c.air;
	const length_t<double> height = c.work.height[0];
	const specific_energy surface_energy = world.air.specific_heat * tile.skin;
	const specific_energy lowest_energy = c.work.static_energy[0];
	const double share = vapour_share(world.air);
	const surface_forcing forcing{
		.height = height,
		.density = layer_density(air, world, 0),
		.resolved = hypot(air.wind[0].x(), air.wind[0].y()),
		.heat_contrast = 2.0 * (lowest_energy - surface_energy) / (lowest_energy + surface_energy - world.gravity * height),
		.moisture = {
			.air = air.vapour[0],
			.saturated = saturation_of(skin_curve_of(tile.surface, tile.skin, air.surface_pressure), tile.skin, air.surface_pressure, share),
			.buoyancy_scale = 1.0 / share - 1.0,
			.wetness = tile.wetness,
			.sunlight = sunlight,
		},
	};
	surface_layer layer{
		.height = height,
		.wind = air.wind[0],
		.density = forcing.density,
	};
	const ground_state& ground = c.base.ground;
	if (tile.surface == skin_surface::open_water) {
		similarity_layer(layer, forcing, world, constants);
	}
	else {
		louis_layer(layer, forcing, std::holds_alternative<soil_ground>(ground) ? constants.soil.roughness : constants.sea_ice.roughness, world, constants.mixing, constants.vegetation);
	}
	return layer;
}

auto gse::weather::moist_contrast_at(const surface_forcing& forcing, const surface_coefficients& coefficients, const velocity_t<double> speed, const vegetation_constants& vegetation) -> double {
	const surface_moisture& moisture = forcing.moisture;
	const mass_flux exchange = forcing.density * speed * coefficients.moisture;
	const double share = share_of(supplies_of(moisture.wetness, exchange, forcing.density, moisture.sunlight, vegetation));
	return moisture.buoyancy_scale * (moisture.air - (moisture.air + share * (moisture.saturated - moisture.air)));
}

auto gse::weather::gusting_speed(const surface_forcing& forcing, const surface_coefficients& coefficients, const velocity_t<double> speed, const column_world& world, const mixing_constants& constants, const vegetation_constants& vegetation) -> velocity_t<double> {
	const velocity_t<double> buoyancy = -speed * (coefficients.heat * forcing.heat_contrast + coefficients.moisture * moist_contrast_at(forcing, coefficients, speed, vegetation));
	return std::max(hypot(forcing.resolved, gust_of(buoyancy, world, constants)), constants.calm_wind);
}

auto gse::weather::similarity_layer(surface_layer& layer, const surface_forcing& forcing, const column_world& world, const model_constants& constants) -> void {
	const mixing_constants& mixing = constants.mixing;
	velocity_t<double> speed = std::max(forcing.resolved, mixing.calm_wind);
	velocity_t<double> friction = speed * mixing.starting_friction_share;
	std::optional<double> stability;
	inverse_length obukhov;
	for (std::size_t pass = 0;; ++pass) {
		layer.roughness = sea_roughness_of(friction, forcing.density, world.gravity, constants);
		layer.bulk_richardson = (world.gravity * forcing.height) / (speed * speed) * (forcing.heat_contrast + moist_contrast_at(forcing, layer.coefficients, speed, constants.vegetation));
		stability = stability_of(layer.bulk_richardson, forcing.height, layer.roughness, stability, mixing);
		obukhov = *stability / (forcing.height + layer.roughness.momentum);
		layer.coefficients = coefficients_at(forcing.height, layer.roughness, obukhov, mixing);
		layer.speed = speed;
		if (pass + 1 == mixing.surface_passes) {
			break;
		}
		const velocity_t<double> next_friction = speed * std::sqrt(layer.coefficients.momentum);
		const velocity_t<double> next_speed = gusting_speed(forcing, layer.coefficients, speed, world, mixing, constants.vegetation);
		const bool settled = abs(next_friction - friction) <= friction * mixing.settled_surface && abs(next_speed - speed) <= speed * mixing.settled_surface;
		friction = next_friction;
		speed = next_speed;
		if (settled) {
			break;
		}
	}
	layer.profile = similarity_profile{ .obukhov = obukhov };
	layer.neutral = coefficients_at(bulk_reference_height(), layer.roughness, inverse_length{}, mixing);
}

auto gse::weather::louis_layer(surface_layer& layer, const surface_forcing& forcing, const length_t<double> roughness, const column_world& world, const mixing_constants& constants, const vegetation_constants& vegetation) -> void {
	const double height_ratio = forcing.height / roughness;
	const double neutral_root = constants.von_karman / std::log(height_ratio);
	const double neutral = neutral_root * neutral_root;
	const double curvature = neutral * std::sqrt(height_ratio);
	velocity_t<double> speed = std::max(forcing.resolved, constants.calm_wind);
	for (std::size_t pass = 0;; ++pass) {
		layer.bulk_richardson = (world.gravity * forcing.height) / (speed * speed) * forcing.heat_contrast;
		const double heat = neutral * stability_factor(layer.bulk_richardson, constants.unstable_heat_shape * curvature, constants) / constants.neutral_heat_ratio;
		layer.coefficients = {
			.momentum = neutral * stability_factor(layer.bulk_richardson, constants.unstable_momentum_shape * curvature, constants),
			.heat = heat,
			.moisture = heat,
		};
		layer.speed = speed;
		if (pass + 1 == constants.surface_passes) {
			break;
		}
		speed = gusting_speed(forcing, layer.coefficients, speed, world, constants, vegetation);
	}
	const double reference_root = constants.von_karman / std::log(bulk_reference_height() / roughness);
	const double reference = reference_root * reference_root;
	layer.profile = louis_profile{ .neutral = neutral };
	layer.roughness = {
		.momentum = roughness,
		.heat = roughness,
		.moisture = roughness,
	};
	layer.neutral = {
		.momentum = reference,
		.heat = reference / constants.neutral_heat_ratio,
		.moisture = reference / constants.neutral_heat_ratio,
	};
}

auto gse::weather::screen_weight(const double height_share, const double neutral_drag, const double momentum_drag, const double heat_drag, const bool stable, const mixing_constants& constants) -> double {
	const double neutral_profile = constants.von_karman / std::sqrt(neutral_drag);
	const double heat_profile = constants.von_karman * std::sqrt(momentum_drag) / heat_drag;
	const double reach = std::log1p(height_share * std::expm1(neutral_profile));
	if (stable) {
		return (reach - height_share * (neutral_profile - heat_profile)) / heat_profile;
	}
	return (reach - std::log1p(height_share * std::expm1(neutral_profile - heat_profile))) / heat_profile;
}

auto gse::weather::bulk_reference_height() -> length_t<double> {
	return meters(10.0);
}

auto gse::weather::gust_of(const velocity_t<double> buoyancy, const column_world& world, const mixing_constants& constants) -> velocity_t<double> {
	if (buoyancy <= velocity_t<double>{}) {
		return {};
	}
	return cbrt(constants.gust_height * world.gravity * buoyancy);
}

auto gse::weather::screen_share(const surface_layer& layer, const length_t<double> screen, const mixing_constants& constants) -> double {
	if (const similarity_profile* similar = std::get_if<similarity_profile>(&layer.profile)) {
		const auto profile = [&](const length_t<double> height) {
			return scalar_profile(height, layer.roughness.momentum, layer.roughness.heat, similar->obukhov, constants);
		};
		return profile(screen) / profile(layer.height);
	}
	const louis_profile& louis = std::get<louis_profile>(layer.profile);
	return screen_weight(screen / layer.height, louis.neutral, layer.coefficients.momentum, layer.coefficients.heat, layer.bulk_richardson >= 0.0, constants);
}

auto gse::weather::mix_wind(column& c, const mass_per_area drag) -> void {
	air_column& air = c.air;
	column_workspace& work = c.work;

	for (std::size_t axis = 0; axis < 2; ++axis) {
		for (std::size_t layer = 0; layer < air.wind.size(); ++layer) {
			work.wind_component[layer] = air.wind[layer][axis];
		}
		const auto relation = eliminate_toward_boundary<velocity_t<double>, mass_per_area>(work.mass, work.momentum_exchange, work.wind_component, work.wind_intercept, work.slope, drag);
		substitute_from_boundary<velocity_t<double>>(relation.held, work.wind_intercept, work.slope, work.wind_component);
		for (std::size_t layer = 0; layer < air.wind.size(); ++layer) {
			air.wind[layer][axis] = work.wind_component[layer];
		}
	}
}

auto gse::weather::mix(column& c, const column_world& world, const model_constants& constants, const surface_light& light, const time_t<double> step) -> surface_exchange {
	trace::scope_guard _{ trace_id<"weather::column_mixing">() };
	air_column& air = c.air;
	column_workspace& work = c.work;
	const std::size_t layers = air.temperature.size();
	const specific_heat_capacity_t<double> heat = world.air.specific_heat;

	std::ranges::copy(air.temperature, work.premix_temperature.begin());
	std::ranges::copy(air.vapour, work.premix_vapour.begin());
	for (std::size_t layer = 0; layer < layers; ++layer) {
		work.static_energy[layer] = heat * air.temperature[layer] + world.gravity * work.height[layer];
	}
	exchange_between_layers(c, world, constants.mixing, step);
	std::inplace_vector<surface_layer, tile_kinds> boundaries;
	std::inplace_vector<coupled_tile, tile_kinds> coupled;
	mass_per_area drag;
	for (const surface_tile& tile : tiles_of(c.base, constants)) {
		const surface_layer& boundary = boundaries.push_back(surface_layer_of(c, world, constants, tile, light.sunlight));
		const mass_flux ventilation = boundary.density * boundary.speed;
		coupled.push_back({
			.tile = tile,
			.exchange = {
				.heat = ventilation * boundary.coefficients.heat,
				.vapour = ventilation * boundary.coefficients.moisture,
			},
		});
		drag += ventilation * boundary.coefficients.momentum * step * tile.cover;
	}

	const auto energy = eliminate_toward_boundary<specific_energy, mass_per_area>(work.mass, work.heat_exchange, work.static_energy, work.energy_intercept, work.slope, mass_per_area{});
	const auto vapour = eliminate_toward_boundary<double, mass_per_area>(work.mass, work.heat_exchange, air.vapour, work.scalar_intercept, work.slope, mass_per_area{});

	const surface_balance surface = balance_surface(c.base, coupled, {
		.light = light,
		.air_energy = energy.held,
		.air_vapour = vapour.held,
		.air_capacity = energy.capacity,
		.density = layer_density(air, world, 0),
		.surface_pressure = air.surface_pressure,
		.air = world.air,
		.step = step,
	}, constants);
	const skin_balance& skin = surface.cell;

	substitute_from_boundary<specific_energy>(energy.held + skin.sensible * step / energy.capacity, work.energy_intercept, work.slope, work.static_energy);
	for (std::size_t layer = 0; layer < layers; ++layer) {
		air.temperature[layer] = (work.static_energy[layer] - world.gravity * work.height[layer]) / heat;
	}
	substitute_from_boundary<double>(vapour.held + skin.evaporation * step / vapour.capacity, work.scalar_intercept, work.slope, air.vapour);
	const temperature_t<double> lowest_static = work.static_energy[0] / heat;
	const double share = vapour_share(world.air);
	work.surface = {
		.layer = boundaries[static_cast<std::size_t>(std::ranges::max_element(coupled, {}, [](const coupled_tile& each) { return each.tile.cover; }) - coupled.begin())],
		.sensible = skin.sensible,
		.latent = skin.latent,
		.potential = skin.potential,
		.drawn = surface.drawn,
	};
	for (std::size_t index = 0; index < coupled.size(); ++index) {
		const surface_tile& tile = coupled[index].tile;
		const temperature_t<double> settled = surface.tiles[index].skin;
		work.surface.static_gap += (settled - lowest_static) * tile.cover;
		work.surface.humidity_gap += (saturation_of(skin_curve_of(tile.surface, settled, air.surface_pressure), settled, air.surface_pressure, share) - air.vapour[0]) * tile.cover;
	}

	for (std::vector<double>* carried : { &air.cloud_water, &air.cloud_ice, &air.cloud_fraction }) {
		const auto cloud = eliminate_toward_boundary<double, mass_per_area>(work.mass, work.heat_exchange, *carried, work.scalar_intercept, work.slope, mass_per_area{});
		substitute_from_boundary<double>(cloud.held, work.scalar_intercept, work.slope, *carried);
	}

	std::ranges::copy(air.wind, work.premix_wind.begin());
	mix_wind(c, drag);
	energy_per_area dissipated;
	for (std::size_t layer = 0; layer < layers; ++layer) {
		const wind_vector& before = work.premix_wind[layer];
		const wind_vector& after = air.wind[layer];
		const specific_energy lost = (before.x() * before.x() + before.y() * before.y() - after.x() * after.x() - after.y() * after.y()) * 0.5;
		work.static_energy[layer] += lost;
		air.temperature[layer] += lost / heat;
		dissipated += work.mass[layer] * lost;
	}

	const length_t<double> screen = std::min(constants.mixing.screen_height, work.height[0]);
	specific_energy screen_energy;
	for (std::size_t index = 0; index < coupled.size(); ++index) {
		const specific_energy skin_energy = heat * surface.tiles[index].skin;
		screen_energy += (skin_energy + (work.static_energy[0] - skin_energy) * screen_share(boundaries[index], screen, constants.mixing)) * coupled[index].tile.cover;
	}
	c.base.screen_temperature = (screen_energy - world.gravity * screen) / heat;

	return {
		.emitted = skin.emitted,
		.sensible = skin.sensible,
		.latent = skin.latent,
		.evaporation = skin.evaporation,
		.dissipation = dissipated / step,
		.shed = surface.shed,
		.settled = surface.settled,
	};
}
