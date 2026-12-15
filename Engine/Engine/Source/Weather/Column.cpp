module gse.weather:column_impl;

import gse.math;
import std;

import :clouds;
import :column;
import :convection;
import :mixing;
import :precipitation;
import :radiation;
import :star_system;
import :surface;
import :thermodynamics;

auto gse::weather::column_world_of(const planetary_system& system) -> column_world {
	return { .gravity = surface_gravity(system), .air = system.atmosphere, .ocean = system.ocean };
}

auto gse::weather::make_sigma_levels(const std::size_t layers, const double stretch) -> sigma_levels {
	sigma_levels levels;
	for (std::size_t edge = 0; edge <= layers; ++edge) {
		levels.edge_share.push_back(
			1.0 - std::pow(static_cast<double>(edge) / static_cast<double>(layers), stretch)
		);
	}
	for (std::size_t layer = 0; layer < layers; ++layer) {
		const double lower = levels.edge_share[layer];
		const double upper = levels.edge_share[layer + 1];
		levels.layer_share.push_back(0.5 * (lower + upper));
		if (upper > 0.0) {
			const double climb = std::log(lower / upper);
			levels.layer_climb.push_back(climb);
			levels.middle_climb.push_back(1.0 - upper / (lower - upper) * climb);
		}
		else {
			levels.middle_climb.push_back(std::numbers::ln2);
		}
	}
	levels.edge_weight.resize(layers, 0.0);
	for (std::size_t edge = 1; edge < layers; ++edge) {
		const double lower = std::log(levels.layer_share[edge - 1]);
		levels.edge_weight[edge] = (lower - std::log(levels.edge_share[edge])) / (lower - std::log(
			levels.layer_share[edge]
		));
	}
	return levels;
}

auto gse::weather::scale_height(const temperature_t<double> temperature, const acceleration_t<double> gravity, const atmosphere_description& air) -> length_t<double> {
	return air.specific_gas_constant * temperature / gravity;
}

auto gse::weather::make_column(const sigma_levels& levels, const model_constants& constants) -> column {
	column made;
	const std::size_t layers = levels.layer_share.size();

	air_column& air = made.air;
	air.levels = levels;
	air.temperature.resize(layers);
	air.vapour.resize(layers);
	air.cloud_water.resize(layers);
	air.cloud_ice.resize(layers);
	air.cloud_fraction.resize(layers);
	air.wind.resize(layers);
	air.sinking.resize(layers);

	made.base.ground = starting_soil(constants.soil);

	column_workspace& work = made.work;
	work.mass.resize(layers);
	work.height.resize(layers);
	work.edge_height.resize(layers);
	work.heat_exchange.resize(layers);
	work.momentum_exchange.resize(layers);
	work.slope.resize(layers);
	work.static_energy.resize(layers);
	work.energy_intercept.resize(layers);
	work.scalar_intercept.resize(layers);
	work.wind_component.resize(layers);
	work.wind_intercept.resize(layers);
	work.premix_wind.resize(layers);
	work.region_area.resize(layers);
	work.overlap.resize(layers);
	work.reflectance.resize(layers);
	work.transmittance.resize(layers);
	work.albedo_below.resize(layers);
	work.albedo_above.resize(layers);
	work.net_downward.resize(layers + 1);
	work.sunlight_net_downward.resize(layers + 1);
	work.upward.resize(layers + 1);
	work.downward.resize(layers + 1);
	work.surface_emission_absorbed.resize(layers);
	spectral_fluxes& spectral = work.spectral;
	spectral.spectrum = longwave_spectrum_for(constants.radiation.longwave);
	const std::size_t bins = spectral.spectrum->wavenumbers.size();
	spectral.edge_temperature.resize(layers + 1);
	spectral.edge_emission.resize((layers + 1) * bins);
	spectral.skin.resize(bins);
	for (std::size_t region = 0; region < cloud_regions; ++region) {
		spectral.stream[region].resize(bins);
		spectral.from_surface[region].resize(bins);
	}
	spectral.cloud_depth.resize(layers);
	spectral.cloud_passed.resize(layers);
	spectral.phase_depth.resize(layers);
	spectral.phase_passed.resize(layers);
	spectral.phase_downward.resize(layers + 1);
	spectral.phase_upward.resize(layers + 1);
	spectral.phase_absorbed.resize(layers);
	work.premix_temperature.resize(layers);
	work.premix_vapour.resize(layers);
	work.convective_rain.resize(layers);
	work.convective_snow.resize(layers);
	work.downdraft_evaporation.resize(layers);
	work.stratiform_rain.resize(layers);
	work.stratiform_snow.resize(layers);
	work.cloud_steps.resize(layers);
	work.cloud_warming.resize(layers);
	work.stage_start.resize(layers);
	for (std::vector<layer_change>& changes : work.changes) {
		changes.resize(layers);
	}

	convection_workspace& convection = work.convection;
	for (plume* draft : { &convection.updraft, &convection.downdraft }) {
		draft->rise.resize(layers + 1);
		draft->entrained.resize(layers);
		draft->detrained.resize(layers);
		draft->air.resize(layers + 1);
		draft->detrained_air.resize(layers);
	}
	convection.rain.resize(layers);
	convection.snow.resize(layers);
	convection.evaporated.resize(layers);
	return made;
}

auto gse::weather::starting_soil(const soil_constants& soil) -> soil_ground {
	const double moisture = soil.wilting_point + soil.starting_wetness * (soil.field_capacity - soil.wilting_point);
	const std::array<length_t<double>, soil_layers> thickness = soil_thickness(soil);
	soil_ground started;
	for (std::size_t layer = 0; layer < soil_layers; ++layer) {
		started.water[layer] = liquid_water_density() * thickness[layer] * moisture;
	}
	return started;
}

auto gse::weather::layer_share(const air_column& air, const std::size_t layer) -> double {
	return air.levels.layer_share[layer];
}

auto gse::weather::layer_pressure(const air_column& air, const std::size_t layer) -> pressure_t<double> {
	return air.surface_pressure * layer_share(air, layer);
}

auto gse::weather::edge_pressure(const air_column& air, const std::size_t edge) -> pressure_t<double> {
	return air.surface_pressure * air.levels.edge_share[edge];
}

auto gse::weather::layer_mass(const air_column& air, const column_world& world, const std::size_t layer) -> mass_per_area {
	return air.surface_pressure * (air.levels.edge_share[layer] - air.levels.edge_share[layer + 1]) / world.gravity;
}

auto gse::weather::layer_density(const air_column& air, const column_world& world, const std::size_t layer) -> density_t<double> {
	return layer_pressure(air, layer) / (world.air.specific_gas_constant * air.temperature[layer]);
}

auto gse::weather::measure_layers(column& c, const column_world& world) -> void {
	const air_column& air = c.air;
	column_workspace& work = c.work;

	for (std::size_t layer = 0; layer < air.temperature.size(); ++layer) {
		work.mass[layer] = layer_mass(air, world, layer);
	}
	climb_layers(
		air.levels,
		length_t<double>{},
		world.gravity,
		world.air,
		[&](const std::size_t layer) {
			return air.temperature[layer];
		},
		[&](const std::size_t layer, const length_t<double> edge, const length_t<double> middle) {
			work.edge_height[layer] = edge;
			work.height[layer] = middle;
		}
	);
}

auto gse::weather::layer_depth(const column_workspace& work, const std::size_t layer) -> length_t<double> {
	if (layer + 1 < work.edge_height.size()) {
		return work.edge_height[layer + 1] - work.edge_height[layer];
	}
	return (work.height[layer] - work.edge_height[layer]) * 2.0;
}

auto gse::weather::convective_cloud_of(const column_workspace& work) -> std::optional<convective_cloud> {
	const closed_convection* closing = std::get_if<closed_convection>(&work.convection.decision);
	if (!closing || closing->capped <= mass_flux{}) {
		return std::nullopt;
	}
	return convective_cloud{
		.base = closing->cloud.base,
		.top = work.height[closing->updraft.top],
		.base_flux = closing->capped,
		.kind = closing->cloud.kind,
	};
}

auto gse::weather::content_of(const air_column& air, const column_world& world) -> air_content {
	const specific_energy latent = latent_heat_of_vaporisation();
	const specific_energy fusion = latent_heat_of_fusion();

	air_content content;
	for (std::size_t layer = 0; layer < air.temperature.size(); ++layer) {
		const mass_per_area mass = layer_mass(air, world, layer);
		content.energy += mass * (world.air.specific_heat * air.temperature[layer] + latent * air.vapour[layer] - fusion * air.cloud_ice[layer]);
		content.water += mass * (air.vapour[layer] + air.cloud_water[layer] + air.cloud_ice[layer]);
	}
	return content;
}

auto gse::weather::stores_of(const column& c, const column_world& world, const model_constants& constants) -> column_stores {
	return {
		.air = content_of(c.air, world),
		.ground_heat = ground_heat(c.base.ground, constants),
		.ground_water = ground_water(c.base.ground),
	};
}

auto gse::weather::open_interval(column& c, const column_world& world, const model_constants& constants) -> void {
	c.base.budget = { .opening = stores_of(c, world, constants) };
}

auto gse::weather::step_column(column& c, const column_world& world, const std::span<const star_light> stars, const model_constants& constants, const time_t<double> start, const time_t<double> step) -> void {
	measure_layers(c, world);
	const mass_per_area ice_before = sea_ice_of(c.base.ground);
	open_stages(c);

	const radiative_exchange lit = radiate(c, world, stars, constants, start, step);
	c.work.longwave_down = {
		.clear = lit.clear_surface_longwave_down,
		.dry = lit.dry_surface_longwave_down,
	};
	c.work.cloud_phases = lit.cloud_phases;
	close_stage(c, heating_stage::longwave);
	split_off_sunlight(c, world, step);
	const surface_exchange mixed = mix(
		c,
		world,
		constants,
		{ .sunlight = lit.surface_sunlight_down, .longwave = lit.surface_longwave_down },
		step
	);
	close_stage(c, heating_stage::mixing);
	const irradiance_t<double> escaped = pass_surface_emission(c, world, lit, mixed.emitted, step);
	close_stage(c, heating_stage::longwave);
	convect(c, world, constants, step);
	close_stage(c, heating_stage::convection);
	const mass_per_area settled = form_cloud(c, world, constants, step);
	close_stage(c, heating_stage::clouds);
	ground_precipitation fallen = fall(c, world, constants, step);
	close_stage(c, heating_stage::fall);
	fallen.snow += settled;
	c.work.landing_solid = ice_of(fallen) / step;
	c.work.landing_liquid = total_of(fallen) / step - c.work.landing_solid;
	const mass_per_area evaporated = mixed.evaporation * step;
	const deposition& settled_deposit = mixed.settled;
	const mass_per_area runoff = receive_precipitation(c.base.ground, fallen, constants, step);

	column_budget& budget = c.base.budget;
	budget.span += step;
	budget.sunlight_in += lit.sunlight_in * step;
	budget.sunlight_out += lit.sunlight_out * step;
	budget.longwave_out += (lit.longwave_out + escaped) * step;
	budget.clear_sunlight_out += lit.clear_sunlight_out * step;
	budget.clear_longwave_out += (lit.clear_longwave_out + mixed.emitted * (lit.clear_surface_emission_escaping / lit.surface_longwave_up)) * step;
	budget.surface_sunlight += lit.surface_sunlight * step;
	budget.surface_longwave_down += lit.surface_longwave_down * step;
	budget.surface_longwave_up += (lit.surface_longwave_up + mixed.emitted) * step;
	budget.sensible += mixed.sensible * step;
	budget.latent += mixed.latent * step;
	budget.dissipation += mixed.dissipation * step;
	budget.fallen_ice += latent_heat_of_fusion() * ice_of(fallen);
	budget.evaporation += evaporated;
	budget.deposited.dew += settled_deposit.deposited.dew;
	budget.deposited.frost += settled_deposit.deposited.frost;
	budget.surface_drawn += settled_deposit.drawn;
	budget.surface_frozen += settled_deposit.frozen;
	(c.base.bare_skin < melting_point() ? budget.surface_frozen_cold : budget.surface_frozen_warm) += std::max(
		settled_deposit.frozen,
		mass_per_area{}
	);
	const mass_per_area ice_change = sea_ice_of(c.base.ground) - ice_before;
	budget.sea_ice_grown += std::max(ice_change, mass_per_area{});
	budget.sea_ice_melted += std::max(-ice_change, mass_per_area{});
	add_to(budget.precipitation, fallen);
	budget.runoff += runoff + mixed.shed;
}

auto gse::weather::open_stages(column& c) -> void {
	column_workspace& work = c.work;
	for (std::size_t layer = 0; layer < c.air.temperature.size(); ++layer) {
		work.stage_start[layer] = snapshot_of(c.air, layer);
	}
	for (std::vector<layer_change>& changes : work.changes) {
		std::ranges::fill(changes, layer_change{});
	}
}

auto gse::weather::close_stage(column& c, const heating_stage stage) -> void {
	column_workspace& work = c.work;
	std::vector<layer_change>& changes = work.changes[std::to_underlying(stage)];
	for (std::size_t layer = 0; layer < c.air.temperature.size(); ++layer) {
		const layer_snapshot now = snapshot_of(c.air, layer);
		add_to(changes[layer], change_between(work.stage_start[layer], now));
		work.stage_start[layer] = now;
	}
}

auto gse::weather::split_off_sunlight(column& c, const column_world& world, const time_t<double> step) -> void {
	column_workspace& work = c.work;
	std::vector<layer_change>& sunlight = work.changes[std::to_underlying(heating_stage::sunlight)];
	std::vector<layer_change>& longwave = work.changes[std::to_underlying(heating_stage::longwave)];
	for (std::size_t layer = 0; layer < c.air.temperature.size(); ++layer) {
		sunlight[layer].temperature = (work.sunlight_net_downward[layer + 1] - work.sunlight_net_downward[layer]) * step / (work.mass[layer] * world.air.specific_heat);
		longwave[layer].temperature -= sunlight[layer].temperature;
	}
}

auto gse::weather::changes_of(const column_workspace& work, const heating_stage stage) -> std::span<const layer_change> {
	return work.changes[std::to_underlying(stage)];
}

auto gse::weather::snapshot_of(const air_column& air, const std::size_t layer) -> layer_snapshot {
	return {
		.temperature = air.temperature[layer],
		.vapour = air.vapour[layer],
		.cloud_water = air.cloud_water[layer],
		.cloud_ice = air.cloud_ice[layer],
		.cloud_fraction = air.cloud_fraction[layer],
	};
}

auto gse::weather::change_between(const layer_snapshot& from, const layer_snapshot& to) -> layer_change {
	return {
		.temperature = to.temperature - from.temperature,
		.vapour = to.vapour - from.vapour,
		.cloud_water = to.cloud_water - from.cloud_water,
		.cloud_ice = to.cloud_ice - from.cloud_ice,
		.cloud_fraction = to.cloud_fraction - from.cloud_fraction,
	};
}

auto gse::weather::add_to(layer_change& into, const layer_change& change) -> void {
	into.temperature += change.temperature;
	into.vapour += change.vapour;
	into.cloud_water += change.cloud_water;
	into.cloud_ice += change.cloud_ice;
	into.cloud_fraction += change.cloud_fraction;
}

auto gse::weather::add_to(cloud_split& into, const cloud_split& split) -> void {
	for (std::size_t process = 0; process < cloud_processes; ++process) {
		into[process].condensate += split[process].condensate;
		into[process].fraction += split[process].fraction;
	}
}

auto gse::weather::holds_finite_values(const column& c) -> bool {
	const air_column& air = c.air;
	const bool wind_finite = std::ranges::all_of(
		air.wind,
		[](const wind_vector& wind) {
			return isfinite(wind.x()) && isfinite(wind.y());
		}
	);
	const bool temperature_finite = std::ranges::all_of(
		air.temperature,
		[](const temperature_t<double> temperature) {
			return isfinite(temperature);
		}
	);
	const auto finite = [](const double share) {
		return std::isfinite(share);
	};
	const bool water_finite = std::ranges::all_of(air.vapour, finite) && std::ranges::all_of(air.cloud_water, finite) && std::ranges::all_of(air.cloud_ice, finite) && std::ranges::all_of(air.cloud_fraction, finite);
	return wind_finite && temperature_finite && water_finite && isfinite(c.base.bare_skin) && holds_finite_values(c.base.ground);
}

auto gse::weather::total_of(const ground_precipitation& fallen) -> mass_per_area {
	return fallen.rain + fallen.snow + fallen.ice_pellets + fallen.freezing_rain + fallen.freezing_drizzle;
}

auto gse::weather::ice_of(const ground_precipitation& fallen) -> mass_per_area {
	return fallen.snow + fallen.ice_pellets;
}

auto gse::weather::add_to(ground_precipitation& into, const ground_precipitation& fallen) -> void {
	into.rain += fallen.rain;
	into.snow += fallen.snow;
	into.ice_pellets += fallen.ice_pellets;
	into.freezing_rain += fallen.freezing_rain;
	into.freezing_drizzle += fallen.freezing_drizzle;
	into.convective += fallen.convective;
}

auto gse::weather::prevailing_kind(const ground_precipitation& fallen) -> precipitation_kind {
	const std::array amounts{
		std::pair{ precipitation_kind::rain, fallen.rain },
		std::pair{ precipitation_kind::snow, fallen.snow },
		std::pair{ precipitation_kind::ice_pellets, fallen.ice_pellets },
		std::pair{ precipitation_kind::freezing_rain, fallen.freezing_rain },
		std::pair{ precipitation_kind::freezing_drizzle, fallen.freezing_drizzle },
	};
	const auto& [kind, amount] = *std::ranges::max_element(
		amounts,
		std::ranges::less{},
		&decltype(amounts)::value_type::second
	);
	return amount > mass_per_area{} ? kind : precipitation_kind::none;
}
