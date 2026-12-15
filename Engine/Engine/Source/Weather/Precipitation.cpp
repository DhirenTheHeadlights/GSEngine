module gse.weather:precipitation_impl;

import gse.core;
import gse.diag;
import gse.math;
import std;

import :column;
import :precipitation;
import :surface;
import :thermodynamics;

auto gse::weather::liquid_of(const falling_streams& streams) -> mass_flux {
	return streams.rain + streams.melt;
}

auto gse::weather::solid_of(const falling_streams& streams) -> mass_flux {
	return streams.snow + streams.pellets;
}

auto gse::weather::spare_liquid_of(const falling_streams& streams) -> mass_flux {
	return std::max(liquid_of(streams) - streams.promised, mass_flux{});
}

auto gse::weather::take_liquid(falling_streams& streams, const mass_flux taken) -> void {
	if (taken <= mass_flux{}) {
		return;
	}
	const double kept = std::max(1.0 - taken / liquid_of(streams), 0.0);
	streams.rain *= kept;
	streams.melt *= kept;
}

auto gse::weather::take_solid(falling_streams& streams, const mass_flux taken) -> void {
	if (taken <= mass_flux{}) {
		return;
	}
	const double kept = std::max(1.0 - taken / solid_of(streams), 0.0);
	streams.snow *= kept;
	streams.pellets *= kept;
}

auto gse::weather::freezing_of(const falling_streams& streams, const double frozen_share) -> freezing {
	freezing frozen{
		.from_melt = solid_of(streams) > mass_flux{} ? streams.melt : streams.melt * frozen_share,
		.from_rain = streams.rain * frozen_share,
	};
	const mass_flux wanted = frozen.from_melt + frozen.from_rain;
	const mass_flux spare = spare_liquid_of(streams);
	if (wanted > spare) {
		const double limit = spare / wanted;
		frozen.from_melt *= limit;
		frozen.from_rain *= limit;
	}
	return frozen;
}

auto gse::weather::freeze(falling_streams& streams, const freezing& frozen, const double scale) -> mass_flux {
	const mass_flux from_melt = frozen.from_melt * scale;
	const mass_flux from_rain = frozen.from_rain * scale;
	streams.melt -= from_melt;
	streams.rain -= from_rain;
	streams.pellets += from_melt + from_rain;
	return from_melt + from_rain;
}

auto gse::weather::evaporate_below_cloud(column& c, const column_world& world, const model_constants& constants, const std::size_t layer, const bool below_convective_base, falling_streams& convective, falling_streams& stratiform, const time_t<double> step) -> void {
	if (liquid_of(convective) + solid_of(convective) + liquid_of(stratiform) + solid_of(stratiform) <= mass_flux{}) {
		return;
	}
	const precipitation_constants& rules = constants.precipitation;
	air_column& air = c.air;
	const mass_per_area mass = c.work.mass[layer];
	const pressure_t<double> pressure = layer_pressure(air, layer);
	const specific_heat_capacity_t<double> heat = world.air.specific_heat;
	const saturation_point saturation = saturation_over_mixed_phase(
		air.temperature[layer],
		pressure,
		vapour_share(world.air),
		constants.clouds.phases
	);
	const double vapour = air.vapour[layer];
	if (saturation.humidity <= vapour) {
		return;
	}

	const saturation_point line = saturation_line(
		air.temperature[layer],
		pressure,
		vapour_share(world.air),
		constants.clouds.phases
	);
	const double pressure_root = std::sqrt(pressure / air.surface_pressure);
	const auto demand = [&](const mass_flux flux, const mass_flux spare, const double clear, const double area, const double deficit) -> mass_flux {
		if (spare <= mass_flux{} || clear <= 0.0) {
			return {};
		}
		const double reach = pressure_root * (flux / area) / rules.evaporation_flux;
		return std::min(
			mass * (rules.evaporation_rate * (clear * deficit * std::pow(
				reach,
				rules.evaporation_exponent
			))),
			spare
		);
	};
	const auto most_to = [&](const double threshold) -> mass_flux {
		return mass * (std::max(threshold * line.humidity - vapour, 0.0) / (1.0 + threshold * latent_heat_of_vaporisation() / heat * line.slope)) / step;
	};
	const auto cap = [](const mass_flux most, const std::initializer_list<mass_flux*> flows) {
		mass_flux wanted;
		for (const mass_flux* flow : flows) {
			wanted += *flow;
		}
		if (wanted <= most) {
			return;
		}
		const double limit = most / wanted;
		for (mass_flux* flow : flows) {
			*flow *= limit;
		}
	};

	const double convective_clear = below_convective_base ? convective.area : 0.0;
	const double stratiform_clear = std::max(stratiform.area - air.cloud_fraction[layer], 0.0);
	const double convective_threshold = rules.convective_evaporation_humidity;
	const double stratiform_threshold = rules.evaporation_humidity + rules.evaporation_humidity_span * (stratiform_clear > 0.0 ? stratiform_clear / (1.0 - air.cloud_fraction[layer]) : 0.0);
	const double convective_deficit = std::max(
		convective_threshold * saturation.humidity - vapour,
		0.0
	);
	const double stratiform_deficit = saturation.humidity - vapour;
	mass_flux convective_liquid = demand(
		liquid_of(convective),
		spare_liquid_of(convective),
		convective_clear,
		convective.area,
		convective_deficit
	);
	mass_flux convective_solid = demand(
		solid_of(convective),
		solid_of(convective),
		convective_clear,
		convective.area,
		convective_deficit
	);
	mass_flux stratiform_liquid = demand(
		liquid_of(stratiform),
		spare_liquid_of(stratiform),
		stratiform_clear,
		stratiform.area,
		stratiform_deficit
	);
	mass_flux stratiform_solid = demand(
		solid_of(stratiform),
		solid_of(stratiform),
		stratiform_clear,
		stratiform.area,
		stratiform_deficit
	);

	cap(most_to(convective_threshold), { &convective_liquid, &convective_solid });
	cap(most_to(stratiform_threshold), { &stratiform_liquid, &stratiform_solid });
	cap(
		most_to(std::max(convective_threshold, stratiform_threshold)),
		{ &convective_liquid, &convective_solid, &stratiform_liquid, &stratiform_solid }
	);
	if (convective_liquid + convective_solid + stratiform_liquid + stratiform_solid <= mass_flux{}) {
		return;
	}

	take_liquid(convective, convective_liquid);
	take_solid(convective, convective_solid);
	take_liquid(stratiform, stratiform_liquid);
	take_solid(stratiform, stratiform_solid);

	const mass_per_area liquid = (convective_liquid + stratiform_liquid) * step;
	const mass_per_area solid = (convective_solid + stratiform_solid) * step;
	air.vapour[layer] += (liquid + solid) / mass;
	air.temperature[layer] -= (latent_heat_of_vaporisation() * liquid + latent_heat_of_sublimation() * solid) / (mass * heat);
}

auto gse::weather::melt_in_layer(column& c, const column_world& world, const model_constants& constants, const std::size_t layer, falling_streams& convective, falling_streams& stratiform, const time_t<double> step) -> void {
	air_column& air = c.air;
	if (solid_of(convective) + solid_of(stratiform) <= mass_flux{}) {
		return;
	}
	const temperature_t<double> wet = wet_bulb_temperature(
		air.temperature[layer],
		air.vapour[layer],
		layer_pressure(air, layer),
		world.air
	);
	if (wet <= melting_point()) {
		return;
	}

	const mass_per_area mass = c.work.mass[layer];
	const specific_heat_capacity_t<double> heat = world.air.specific_heat;
	const specific_energy fusion = latent_heat_of_fusion();
	const mass_per_area meltable = mass * (heat * (wet - melting_point()) / fusion);
	const mass_flux convective_melt = std::min(solid_of(convective), meltable / step);
	const mass_flux stratiform_melt = std::min(
		{ solid_of(stratiform), meltable / std::max(constants.precipitation.melting_time, step), meltable / step - convective_melt }
	);

	take_solid(convective, convective_melt);
	take_solid(stratiform, stratiform_melt);
	convective.melt += convective_melt;
	stratiform.melt += stratiform_melt;
	air.temperature[layer] -= fusion * ((convective_melt + stratiform_melt) * step) / (mass * heat);
}

auto gse::weather::freeze_in_layer(column& c, const column_world& world, const model_constants& constants, const std::size_t layer, falling_streams& convective, falling_streams& stratiform, const time_t<double> step) -> void {
	air_column& air = c.air;
	if (air.temperature[layer] >= melting_point() || liquid_of(convective) + liquid_of(stratiform) <= mass_flux{}) {
		return;
	}

	const mass_per_area mass = c.work.mass[layer];
	const specific_heat_capacity_t<double> heat = world.air.specific_heat;
	const specific_energy fusion = latent_heat_of_fusion();
	const temperature_difference_t<double> coldness = melting_point() - air.temperature[layer];
	const double frozen_share = -std::expm1(
		-(coldness * layer_depth(c.work, layer) / constants.precipitation.freezing_scale)
	);
	const freezing convective_frozen = freezing_of(convective, frozen_share);
	const freezing stratiform_frozen = freezing_of(stratiform, frozen_share);

	const mass_flux wanted = convective_frozen.from_melt + convective_frozen.from_rain + stratiform_frozen.from_melt + stratiform_frozen.from_rain;
	const mass_flux freezable = mass * (heat * coldness / fusion) / step;
	const double scale = wanted > freezable ? freezable / wanted : 1.0;
	const mass_flux frozen = freeze(convective, convective_frozen, scale) + freeze(
		stratiform,
		stratiform_frozen,
		scale
	);
	air.temperature[layer] += fusion * (frozen * step) / (mass * heat);
}

auto gse::weather::land(const falling_streams& streams, const bool freezing_ground, const time_t<double> step, ground_precipitation& fallen) -> void {
	fallen.snow += streams.snow * step;
	fallen.ice_pellets += streams.pellets * step;
	if (freezing_ground) {
		fallen.freezing_rain += streams.melt * step;
		fallen.freezing_drizzle += streams.rain * step;
		return;
	}
	fallen.rain += liquid_of(streams) * step;
}

auto gse::weather::fall(column& c, const column_world& world, const model_constants& constants, const time_t<double> step) -> ground_precipitation {
	trace::scope_guard _{ trace_id<"weather::column_fall">() };
	const air_column& air = c.air;
	const column_workspace& work = c.work;
	const std::optional<convective_cloud> cloud = convective_cloud_of(work);

	falling_streams convective{
		.promised = std::ranges::fold_left(work.downdraft_evaporation, mass_per_area{}, std::plus{}) / step,
		.area = constants.convection.precipitation_area,
	};
	falling_streams stratiform;
	for (std::size_t layer = air.temperature.size(); layer-- > 0;) {
		if (liquid_of(stratiform) + solid_of(stratiform) <= mass_flux{}) {
			stratiform.area = 0.0;
		}
		const mass_flux drawn = work.downdraft_evaporation[layer] / step;
		convective.rain += work.convective_rain[layer] / step;
		convective.snow += work.convective_snow[layer] / step;
		take_liquid(convective, drawn);
		convective.promised -= drawn;
		stratiform.rain += work.stratiform_rain[layer] / step;
		stratiform.snow += work.stratiform_snow[layer] / step;
		if (work.stratiform_rain[layer] + work.stratiform_snow[layer] > mass_per_area{}) {
			stratiform.area = std::max(stratiform.area, air.cloud_fraction[layer]);
		}

		evaporate_below_cloud(
			c,
			world,
			constants,
			layer,
			cloud && layer < cloud->base,
			convective,
			stratiform,
			step
		);
		melt_in_layer(c, world, constants, layer, convective, stratiform, step);
		freeze_in_layer(c, world, constants, layer, convective, stratiform, step);
	}

	const bool freezing_ground = radiating_skin(c.base, constants) < melting_point();
	ground_precipitation fallen{
		.convective = (liquid_of(convective) + solid_of(convective)) * step,
	};
	land(convective, freezing_ground, step, fallen);
	land(stratiform, freezing_ground, step, fallen);
	return fallen;
}
