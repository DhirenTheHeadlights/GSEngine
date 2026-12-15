module gse.weather:clouds_impl;

import gse.core;
import gse.diag;
import gse.math;
import std;

import :clouds;
import :column;
import :thermodynamics;

auto gse::weather::water_of(const air_column& air, const column_world& world, const cloud_constants& constants, const std::size_t layer) -> layer_water {
	const double condensate = air.cloud_water[layer] + air.cloud_ice[layer];
	return {
		.liquid_temperature = air.temperature[layer] - (latent_heat_of_vaporisation() * air.cloud_water[layer] + latent_heat_of_sublimation() * air.cloud_ice[layer]) / world.air.specific_heat,
		.total = air.vapour[layer] + condensate,
		.condensate = condensate,
		.fraction = std::clamp(air.cloud_fraction[layer], 0.0, 1.0),
		.liquid = liquid_share(air.temperature[layer], constants.phases),
	};
}

auto gse::weather::temperature_of(const layer_water& water, const column_world& world) -> temperature_t<double> {
	const specific_energy latent = latent_heat_of_vaporisation() + latent_heat_of_fusion() * (1.0 - water.liquid);
	return water.liquid_temperature + latent * water.condensate / world.air.specific_heat;
}

auto gse::weather::store(air_column& air, const column_world& world, const layer_water& water, const std::size_t layer) -> void {
	air.cloud_water[layer] = water.condensate * water.liquid;
	air.cloud_ice[layer] = water.condensate - air.cloud_water[layer];
	air.vapour[layer] = water.total - water.condensate;
	air.cloud_fraction[layer] = water.fraction;
	air.temperature[layer] = temperature_of(water, world);
}

auto gse::weather::forcing_of(const column& c, const column_world& world, const double tropopause, const std::size_t layer, const time_t<double> step) -> layer_forcing {
	const air_column& air = c.air;
	const column_workspace& work = c.work;
	pressure_t<double> sinking = air.sinking[layer];
	if (const std::optional<convective_cloud> cloud = convective_cloud_of(work)) {
		const plume& up = work.convection.updraft;
		const plume& down = work.convection.downdraft;
		const double rise = (up.rise[layer] - down.rise[layer] + up.rise[layer + 1] - down.rise[layer + 1]) * 0.5;
		sinking += world.gravity * (cloud->base_flux * rise * step);
	}
	temperature_difference_t<double> diabatic;
	for (const heating_stage stage : { heating_stage::sunlight, heating_stage::longwave, heating_stage::mixing }) {
		diabatic += changes_of(work, stage)[layer].temperature;
	}
	const temperature_difference_t<double> compressed = sinking / (layer_density(air, world, layer) * world.air.specific_heat);
	return {
		.pressure = layer_pressure(air, layer),
		.share = layer_share(air, layer),
		.tropopause = tropopause,
		.warming = compressed + diabatic,
	};
}

auto gse::weather::nucleation_humidity(const temperature_t<double> temperature, const pressure_t<double> pressure, const double share, const double ice_saturation, const cloud_constants& constants) -> double {
	const double homogeneous = constants.nucleation_humidity - temperature / constants.nucleation_cooling;
	return std::min(
		homogeneous,
		saturation_specific_humidity(temperature, pressure, share) / ice_saturation
	);
}

auto gse::weather::clear_air_saturation(const temperature_t<double> temperature, const pressure_t<double> pressure, const double share, const double saturation, const cloud_constants& constants) -> double {
	if (temperature > constants.phases.ice_only_below) {
		return 1.0;
	}
	return nucleation_humidity(temperature, pressure, share, saturation, constants);
}

auto gse::weather::tropopause_share(const air_column& air, const cloud_constants& constants) -> double {
	for (std::size_t layer = 1; layer < air.temperature.size(); ++layer) {
		const double share = layer_share(air, layer);
		if (share > constants.tropopause_least_share && share < constants.tropopause_most_share && air.temperature[layer] > air.temperature[layer - 1]) {
			return share;
		}
	}
	return constants.tropopause_least_share;
}

auto gse::weather::critical_humidity_at(const double share, const double tropopause, const cloud_constants& constants) -> double {
	const double base = constants.critical_humidity;
	if (share > constants.critical_profile_share) {
		const double reach = (share - constants.critical_profile_share) / (1.0 - constants.critical_profile_share);
		return base + (1.0 - base) * reach * reach;
	}
	if (share <= tropopause) {
		return 1.0;
	}
	const double bottom = tropopause + constants.tropopause_span;
	if (share < bottom) {
		const double reach = (bottom - share) / constants.tropopause_span;
		return base + (1.0 - base) * reach * reach;
	}
	return base;
}

auto gse::weather::force_cloud(layer_water& water, const layer_forcing& forcing, const column_world& world, const cloud_constants& constants, cloud_split& split) -> void {
	const double share = vapour_share(world.air);
	const temperature_t<double> temperature = temperature_of(water, world);
	const saturation_point saturation = saturation_over_mixed_phase(
		temperature,
		forcing.pressure,
		share,
		constants.phases
	);
	const double change = saturation.humidity - saturation_over_mixed_phase(temperature - forcing.warming, forcing.pressure, share, constants.phases).humidity;
	const specific_energy latent = latent_heat_of_vaporisation() + latent_heat_of_fusion() * (1.0 - saturation.liquid_share);
	const double feedback = latent / world.air.specific_heat * saturation.slope;
	const double vapour = water.total - water.condensate;
	const double area = water.fraction;

	if (change > 0.0) {
		const double warmed = std::min(area * change / (1.0 + area * feedback), water.condensate);
		water.condensate -= warmed;
		split[std::to_underlying(cloud_process::warmed)].condensate -= warmed;
		if (water.condensate <= 0.0) {
			water.condensate = 0.0;
			split[std::to_underlying(cloud_process::warmed)].fraction -= water.fraction;
			water.fraction = 0.0;
		}
		return;
	}
	if (change == 0.0) {
		return;
	}

	const double clear = clear_air_saturation(temperature, forcing.pressure, share, saturation.humidity, constants) * saturation.humidity;
	const double humidity = std::min(vapour / clear, 1.0);
	double grown = 0.0;
	double adjusted = change / (1.0 + area * feedback);
	if (humidity >= critical_humidity_at(forcing.share, forcing.tropopause, constants) && area < 1.0) {
		adjusted = change / (1.0 + 0.5 * (1.0 + area) * feedback);
		const double gap = clear - vapour;
		if (gap > 0.0) {
			grown = std::min((1.0 - area) * (1.0 - area) * -adjusted / (2.0 * gap), 1.0 - area);
		}
		else {
			grown = 1.0 - area;
		}
	}
	double in_cloud = std::min(-area * adjusted, vapour);
	double new_cloud = std::min(-0.5 * grown * adjusted, vapour - in_cloud);
	if (const double room = -forcing.warming * world.air.specific_heat / latent; in_cloud + new_cloud > room) {
		const double kept = room / (in_cloud + new_cloud);
		in_cloud *= kept;
		new_cloud *= kept;
	}
	water.condensate += in_cloud + new_cloud;
	water.fraction = std::min(water.fraction + grown, 1.0);
	split[std::to_underlying(cloud_process::condensed)].condensate += in_cloud;
	split[std::to_underlying(cloud_process::formed)].condensate += new_cloud;
	split[std::to_underlying(cloud_process::formed)].fraction += grown;
}

auto gse::weather::erode_cloud(layer_water& water, const layer_forcing& forcing, const column_world& world, const cloud_constants& constants, const time_t<double> step, cloud_split& split) -> void {
	if (water.condensate <= 0.0 || water.fraction <= 0.0) {
		return;
	}
	const temperature_t<double> temperature = temperature_of(water, world);
	const double deficit = saturation_over_mixed_phase(temperature, forcing.pressure, vapour_share(world.air), constants.phases).humidity - (water.total - water.condensate);
	if (deficit <= 0.0) {
		return;
	}
	const double in_cloud = water.condensate / water.fraction;
	const double kept = std::exp(-(constants.erosion_rate * step) * deficit / in_cloud);
	cloud_change& eroded = split[std::to_underlying(cloud_process::eroded)];
	eroded.condensate -= water.condensate * (1.0 - kept);
	eroded.fraction -= water.fraction * (1.0 - kept);
	water.condensate *= kept;
	water.fraction *= kept;
}

auto gse::weather::clip_supersaturation(layer_water& water, const layer_forcing& forcing, const column_world& world, const cloud_constants& constants, cloud_split& split) -> double {
	const double share = vapour_share(world.air);
	const specific_heat_capacity_t<double> heat = world.air.specific_heat;
	cloud_change& clipped = split[std::to_underlying(cloud_process::clipped)];

	temperature_t<double> guess = temperature_of(water, world);
	const saturation_point opening = saturation_over_mixed_phase(
		guess,
		forcing.pressure,
		share,
		constants.phases
	);
	const double clear = clear_air_saturation(
		guess,
		forcing.pressure,
		share,
		opening.humidity,
		constants
	);
	const double vapour = water.total - water.condensate;
	if (vapour <= opening.humidity * (water.fraction + (1.0 - water.fraction) * clear)) {
		return 0.0;
	}

	const double opened = water.condensate;
	const tabulated_range table = tabulated_temperatures();
	temperature_t<double> cold = guess;
	temperature_t<double> hot = std::min(
		water.liquid_temperature + latent_heat_of_sublimation() * water.total / heat,
		table.warmest
	);
	bool bracketed = false;
	for (int refinement = 0; refinement < (bracketed ? bracketed_refinements : condensation_refinements); ++refinement) {
		const saturation_point saturation = saturation_over_mixed_phase(
			guess,
			forcing.pressure,
			share,
			constants.phases
		);
		const double held = water.fraction + (1.0 - water.fraction) * clear_air_saturation(
			guess,
			forcing.pressure,
			share,
			saturation.humidity,
			constants
		);
		const specific_energy latent = latent_heat_of_vaporisation() + latent_heat_of_fusion() * (1.0 - saturation.liquid_share);
		const humidity_per_kelvin slope = held * saturation.slope;
		if (water.liquid_temperature + latent * std::max(water.total - held * saturation.humidity, opened) / heat > guess) {
			cold = guess;
		}
		else {
			hot = guess;
		}
		water.liquid = saturation.liquid_share;
		water.condensate = std::max(
			(water.total - held * saturation.humidity - slope * (water.liquid_temperature - guess)) / (1.0 + latent / heat * slope),
			opened
		);
		const temperature_t<double> next = temperature_of(water, world);
		const temperature_difference_t<double> moved = next - guess;
		if (abs(moved) < settled_change()) {
			guess = next;
			break;
		}
		if (next >= table.warmest || next < table.coldest || (bracketed && (next <= cold || next >= hot))) {
			guess = cold + (hot - cold) * 0.5;
			bracketed = true;
			continue;
		}
		guess = next;
	}
	const double condensed = water.condensate - opened;
	clipped.condensate += condensed;
	if (water.fraction > 0.0) {
		return 0.0;
	}

	const specific_energy latent = latent_heat_of_vaporisation() + latent_heat_of_fusion() * (1.0 - water.liquid);
	water.total -= condensed;
	water.condensate -= condensed;
	water.liquid_temperature += latent * condensed / heat;
	split[std::to_underlying(cloud_process::adjusted)].condensate -= condensed;
	return condensed;
}

auto gse::weather::tidy_cloud(layer_water& water, const cloud_constants& constants, cloud_split& split) -> void {
	if (water.condensate > 0.0 && water.fraction >= constants.least_fraction) {
		return;
	}
	cloud_change& tidied = split[std::to_underlying(cloud_process::tidied)];
	tidied.condensate -= water.condensate;
	tidied.fraction -= water.fraction;
	water.condensate = 0.0;
	water.fraction = 0.0;
}

auto gse::weather::converted_share(const double in_cloud, const inverse_time_t<double> rate, const double threshold, const time_t<double> step) -> double {
	const double loading = in_cloud / threshold;
	return -std::expm1(-(rate * step) * -std::expm1(-loading * loading));
}

auto gse::weather::rained_share(const double in_cloud, const mass_flux falling_from_above, const temperature_t<double> temperature, const cloud_constants& constants, const time_t<double> step) -> double {
	const double collection = 1.0 + std::sqrt(falling_from_above / constants.collection_flux);
	const bool seeded = temperature < constants.bergeron_temperature && temperature > constants.phases.ice_only_below;
	const double seeding = seeded ? 1.0 + std::sqrt((constants.bergeron_temperature - temperature) / constants.bergeron_span) : 1.0;
	const double hastened = collection * seeding;
	return converted_share(
		in_cloud,
		constants.rain_rate * hastened,
		constants.rain_threshold / hastened,
		step
	);
}

auto gse::weather::snowed_share(const double in_cloud, const temperature_t<double> temperature, const cloud_constants& constants, const time_t<double> step) -> double {
	const inverse_time_t<double> rate = constants.snow_rate * std::exp(
		(temperature - melting_point()) / constants.snow_rate_warming
	);
	return converted_share(in_cloud, rate, constants.snow_threshold, step);
}

auto gse::weather::cloudy_landing_share(const double from, const double into) -> double {
	return std::min(from, into) / from;
}

auto gse::weather::settle_ice(air_column& air, const column_workspace& work, const cloud_constants& constants, const std::size_t layer, const time_t<double> step) -> mass_per_area {
	const double crossed = constants.ice_fall_speed * step / layer_depth(work, layer);
	const double leaving = air.cloud_ice[layer] * crossed / (1.0 + crossed);
	air.cloud_ice[layer] -= leaving;
	return work.mass[layer] * leaving;
}

auto gse::weather::form_cloud(column& c, const column_world& world, const model_constants& constants, const time_t<double> step) -> mass_per_area {
	trace::scope_guard _{ trace_id<"weather::column_clouds">() };
	air_column& air = c.air;
	column_workspace& work = c.work;
	const temperature_difference_t<double> freezing_warmth = latent_heat_of_fusion() / world.air.specific_heat;
	const double tropopause = tropopause_share(air, constants.clouds);

	mass_flux falling;
	mass_per_area settling;
	for (std::size_t layer = air.temperature.size(); layer-- > 0;) {
		cloud_split& split = work.cloud_steps[layer];
		split = {};
		double passed = 0.0;
		if (settling > mass_per_area{}) {
			const double arriving = settling / work.mass[layer];
			const double into_cloud = arriving * cloudy_landing_share(
				air.cloud_fraction[layer + 1],
				air.cloud_fraction[layer]
			);
			air.cloud_ice[layer] += into_cloud;
			split[std::to_underlying(cloud_process::landed)].condensate += into_cloud;
			passed = arriving - into_cloud;
		}

		const layer_forcing forcing = forcing_of(c, world, tropopause, layer, step);
		work.cloud_warming[layer] = forcing.warming;
		layer_water water = water_of(air, world, constants.clouds, layer);
		force_cloud(water, forcing, world, constants.clouds, split);
		erode_cloud(water, forcing, world, constants.clouds, step, split);
		tidy_cloud(water, constants.clouds, split);
		const double adjusted = clip_supersaturation(
			water,
			forcing,
			world,
			constants.clouds,
			split
		);
		store(air, world, water, layer);

		double rain = 0.0;
		double snow = 0.0;
		const auto precipitate = [&](const double liquid, const double ice) {
			if (air.temperature[layer] < melting_point()) {
				snow += liquid + ice;
				air.temperature[layer] += freezing_warmth * liquid;
			}
			else {
				rain += liquid;
				snow += ice;
			}
		};
		if (air.cloud_water[layer] + air.cloud_ice[layer] > 0.0) {
			const double fraction = air.cloud_fraction[layer];
			const double liquid_fallen = air.cloud_water[layer] * rained_share(
				air.cloud_water[layer] / fraction,
				falling,
				air.temperature[layer],
				constants.clouds,
				step
			);
			const double ice_fallen = air.cloud_ice[layer] * snowed_share(
				air.cloud_ice[layer] / fraction,
				air.temperature[layer],
				constants.clouds,
				step
			);
			air.cloud_water[layer] -= liquid_fallen;
			air.cloud_ice[layer] -= ice_fallen;
			split[std::to_underlying(cloud_process::rained)].condensate -= liquid_fallen;
			split[std::to_underlying(cloud_process::snowed)].condensate -= ice_fallen;
			precipitate(liquid_fallen, ice_fallen);
		}
		if (adjusted > 0.0) {
			const double liquid_adjusted = adjusted * water.liquid;
			precipitate(liquid_adjusted, adjusted - liquid_adjusted);
		}

		work.stratiform_rain[layer] = work.mass[layer] * rain;
		work.stratiform_snow[layer] = work.mass[layer] * (snow + passed);
		falling += (work.stratiform_rain[layer] + work.stratiform_snow[layer]) / step;
		if (air.cloud_ice[layer] > 0.0) {
			settling = settle_ice(air, work, constants.clouds, layer, step);
		}
		else {
			settling = mass_per_area{};
		}
		split[std::to_underlying(cloud_process::settled)].condensate -= settling / work.mass[layer];
	}
	return settling;
}

auto gse::weather::cloud_cover(const std::span<const double> fractions) -> double {
	double clear = 1.0;
	double above = 0.0;
	for (std::size_t layer = fractions.size(); layer-- > 0;) {
		const double here = fractions[layer];
		if (above < 1.0) {
			clear = clear * overlap_of(above, here)[clear_region][clear_region] / (1.0 - above);
		}
		else {
			clear = 0.0;
		}
		above = here;
	}
	return 1.0 - clear;
}

auto gse::weather::region_areas(const double fraction) -> region_shares {
	return { 1.0 - fraction, fraction };
}

auto gse::weather::overlap_of(const double upper, const double lower) -> region_overlap {
	const double both = std::min(upper, lower);
	region_overlap joint;
	joint[clear_region][clear_region] = 1.0 - std::max(upper, lower);
	joint[clear_region][cloudy_region] = lower - both;
	joint[cloudy_region][clear_region] = upper - both;
	joint[cloudy_region][cloudy_region] = both;
	return joint;
}
