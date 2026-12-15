module gse.weather:convection_impl;

import std;

import gse.core;
import gse.diag;
import gse.math;

import :column;
import :convection;
import :thermodynamics;

auto gse::weather::conserved_of(const plume_air& air) -> conserved_air {
	return {
		.energy = air.static_energy - latent_heat_of_vaporisation() * air.liquid - latent_heat_of_sublimation() * air.ice,
		.water = air.vapour + air.liquid + air.ice,
	};
}

auto gse::weather::mixture(const conserved_air& first, const double first_weight, const conserved_air& second, const double second_weight) -> conserved_air {
	const double whole = first_weight + second_weight;
	return {
		.energy = (first.energy * first_weight + second.energy * second_weight) / whole,
		.water = (first.water * first_weight + second.water * second_weight) / whole,
	};
}

auto gse::weather::environment_at(const column& c, const column_world& world, const std::size_t layer) -> plume_air {
	const air_column& air = c.air;
	return {
		.static_energy = world.air.specific_heat * air.temperature[layer] + world.gravity * c.work.height[layer],
		.temperature = air.temperature[layer],
		.vapour = air.vapour[layer],
		.liquid = air.cloud_water[layer],
		.ice = air.cloud_ice[layer],
	};
}

auto gse::weather::warm_start(const parcel_neighbour& near, const conserved_air& held, const temperature_t<double> dry, const pressure_t<double> pressure, const column_world& world) -> std::optional<temperature_t<double>> {
	const double condensate = near.air.liquid + near.air.ice;
	if (condensate <= 0.0) {
		return std::nullopt;
	}
	const specific_heat_capacity_t<double> heat = world.air.specific_heat;
	const specific_energy latent = latent_heat_of_vaporisation() + latent_heat_of_fusion() * (near.air.ice / condensate);
	const specific_energy vapour_energy = water_vapour_gas_constant() * near.air.temperature;
	const double saturation = near.air.vapour * (near.pressure / pressure);
	const humidity_per_kelvin slope = saturation * latent / (vapour_energy * near.air.temperature);
	const temperature_difference_t<double> change = (latent * (held.water - saturation) - heat * (near.air.temperature - dry)) / (heat + latent * slope);
	return near.air.temperature + change;
}

auto gse::weather::step_within(const temperature_t<double> from, const temperature_t<double> stepped, const tabulated_range& table) -> temperature_t<double> {
	if (stepped >= table.warmest) {
		return from + (table.warmest - from) * 0.5;
	}
	if (stepped < table.coldest) {
		return from + (table.coldest - from) * 0.5;
	}
	return stepped;
}

auto gse::weather::settle_parcel(const conserved_air& held, const length_t<double> height, const pressure_t<double> pressure, const column_world& world, const phase_range& phases, const std::optional<parcel_neighbour>& near) -> plume_air {
	const specific_heat_capacity_t<double> heat = world.air.specific_heat;
	const specific_energy vaporisation = latent_heat_of_vaporisation();
	const specific_energy fusion = latent_heat_of_fusion();
	const double share = vapour_share(world.air);
	const temperature_t<double> dry = (held.energy - world.gravity * height) / heat;
	const tabulated_range table = tabulated_temperatures();
	const temperature_t<double> lowest = std::max(dry, table.coldest);

	temperature_t<double> temperature = lowest;
	saturation_point saturation;
	if (const std::optional<temperature_t<double>> start = near ? warm_start(*near, held, dry, pressure, world) : std::nullopt; start && *start > lowest && *start < table.warmest) {
		temperature = *start;
		saturation = saturation_over_mixed_phase(temperature, pressure, share, phases);
	}
	if (temperature == lowest || held.water <= saturation.humidity) {
		temperature = lowest;
		saturation = saturation_over_mixed_phase(temperature, pressure, share, phases);
	}
	if (held.water > saturation.humidity) {
		for (int refinement = 0; refinement < newton_refinements; ++refinement) {
			const specific_energy latent = vaporisation + fusion * (1.0 - saturation.liquid_share);
			const specific_energy miss = heat * (temperature - dry) - latent * std::max(held.water - saturation.humidity, 0.0);
			const temperature_difference_t<double> change = miss / (heat + latent * saturation.slope);
			temperature = step_within(temperature, temperature - change, table);
			saturation = saturation_over_mixed_phase(temperature, pressure, share, phases);
			if (abs(change) < settled_change()) {
				break;
			}
		}
	}

	const double condensate = std::max(held.water - saturation.humidity, 0.0);
	const double liquid = condensate * saturation.liquid_share;
	const double ice = condensate - liquid;
	const specific_energy static_energy = held.energy + vaporisation * liquid + latent_heat_of_sublimation() * ice;
	return {
		.static_energy = static_energy,
		.temperature = (static_energy - world.gravity * height) / heat,
		.vapour = held.water - condensate,
		.liquid = liquid,
		.ice = ice,
	};
}

auto gse::weather::settle_at_edge(const conserved_air& held, const column& c, const column_world& world, const model_constants& constants, const std::size_t edge, const std::optional<parcel_neighbour>& near) -> plume_air {
	return settle_parcel(held, c.work.edge_height[edge], edge_pressure(c.air, edge), world, constants.clouds.phases, near);
}

auto gse::weather::neighbour_at_edge(const plume_air& air, const column& c, const std::size_t edge) -> parcel_neighbour {
	return {
		.air = air,
		.pressure = edge_pressure(c.air, edge),
	};
}

auto gse::weather::buoyancy_at_edge(const plume_air& parcel, const column& c, const column_world& world, const std::size_t edge) -> double {
	const air_column& air = c.air;
	const double share = vapour_share(world.air);
	const temperature_t<double> below = virtual_temperature(air.temperature[edge - 1], air.vapour[edge - 1], air.cloud_water[edge - 1] + air.cloud_ice[edge - 1], share);
	const temperature_t<double> above = virtual_temperature(air.temperature[edge], air.vapour[edge], air.cloud_water[edge] + air.cloud_ice[edge], share);
	const temperature_t<double> around = below + (above - below) * 0.5;
	const temperature_t<double> lifted = virtual_temperature(parcel.temperature, parcel.vapour, parcel.liquid + parcel.ice, share);
	return (lifted - around) / around;
}

auto gse::weather::saturation_at_layer(const column& c, const column_world& world, const model_constants& constants, const std::size_t layer) -> double {
	return saturation_over_mixed_phase(c.air.temperature[layer], layer_pressure(c.air, layer), vapour_share(world.air), constants.clouds.phases).humidity;
}

auto gse::weather::entrainment_rate(const column& c, const column_world& world, const model_constants& constants, const std::size_t layer, const double base_saturation, const convection_kind kind) -> inverse_length {
	const convection_constants& rules = constants.convection;
	const double saturation = saturation_at_layer(c, world, constants, layer);
	const double humidity = c.air.vapour[layer] / saturation;
	const double thinning = saturation / base_saturation;
	const double gain = kind == convection_kind::shallow ? rules.shallow_entrainment_gain : 1.0;
	return rules.deep_entrainment * (gain * std::max(rules.entrainment_humidity - humidity, 0.0) * thinning * thinning * thinning);
}

auto gse::weather::find_cloud(const column& c, const column_world& world, const model_constants& constants) -> std::expected<cloud_extent, cloud_absence> {
	const convection_constants& rules = constants.convection;
	const std::size_t layers = c.air.temperature.size();
	const conserved_air ground = conserved_of(environment_at(c, world, 0));

	conserved_air parcel{
		.energy = ground.energy + world.air.specific_heat * rules.test_warmth,
		.water = ground.water + rules.test_moisture,
	};
	std::optional<std::size_t> base;
	double base_saturation = 0.0;
	std::size_t top = 0;
	conserved_air at_base;
	std::optional<parcel_neighbour> below;
	std::optional<ascent_stop> stop;
	for (std::size_t edge = 1; edge < layers; ++edge) {
		if (base) {
			const std::size_t layer = edge - 1;
			const double mixed = -std::expm1(-(entrainment_rate(c, world, constants, layer, base_saturation, convection_kind::deep) * (c.work.edge_height[edge] - c.work.edge_height[layer])));
			parcel = mixture(parcel, 1.0 - mixed, conserved_of(environment_at(c, world, layer)), mixed);
		}

		const plume_air lifted = settle_at_edge(parcel, c, world, constants, edge, below);
		below = neighbour_at_edge(lifted, c, edge);
		if (!base) {
			if (lifted.liquid + lifted.ice <= 0.0) {
				continue;
			}
			base = edge;
			base_saturation = saturation_at_layer(c, world, constants, edge);
			at_base = parcel;
		}
		if (buoyancy_at_edge(lifted, c, world, edge) <= 0.0) {
			if (c.work.convection.probing) {
				stop = stop_of(lifted, at_base, c, world, constants, edge);
			}
			break;
		}
		top = edge;
	}

	if (!base) {
		return std::unexpected(cloud_absence::no_base);
	}
	if (top <= *base) {
		return std::unexpected(cloud_absence::no_buoyancy_above_base);
	}
	const pressure_t<double> depth = edge_pressure(c.air, *base) - edge_pressure(c.air, top);
	return cloud_extent{
		.base = *base,
		.top = top,
		.depth = depth,
		.kind = depth > c.air.surface_pressure * rules.deep_depth ? convection_kind::deep : convection_kind::shallow,
		.stop = c.work.convection.probing ? std::optional(stop.value_or(ascent_stop::still_buoyant)) : std::nullopt,
	};
}

auto gse::weather::probe_reach() -> pressure_t<double> {
	return hectopascals(350.0);
}

auto gse::weather::mixed_layer_top(const column& c, const column_world& world) -> length_t<double> {
	const air_column& air = c.air;
	const double share = vapour_share(world.air);
	const auto virtual_energy = [&](const std::size_t layer) -> specific_energy {
		return world.air.specific_heat * virtual_temperature(air.temperature[layer], air.vapour[layer], air.cloud_water[layer] + air.cloud_ice[layer], share) + world.gravity * c.work.height[layer];
	};
	const specific_energy surface = virtual_energy(0);
	std::size_t layer = 1;
	while (layer < air.temperature.size() && virtual_energy(layer) <= surface) {
		++layer;
	}
	return c.work.edge_height[layer];
}

auto gse::weather::probe_ascent(const column& c, const column_world& world, const model_constants& constants) -> ascent_probe {
	const convection_constants& rules = constants.convection;
	const column_workspace& work = c.work;
	const std::size_t layers = c.air.temperature.size();
	const pressure_t<double> highest = c.air.surface_pressure - probe_reach();
	const conserved_air ground = conserved_of(environment_at(c, world, 0));

	conserved_air parcel{
		.energy = ground.energy + world.air.specific_heat * rules.test_warmth,
		.water = ground.water + rules.test_moisture,
	};
	ascent_probe probe{
		.mixed_layer = mixed_layer_top(c, world),
	};
	std::optional<std::size_t> base;
	double base_saturation = 0.0;
	std::optional<parcel_neighbour> below;
	for (std::size_t edge = 1; edge < layers && edge_pressure(c.air, edge) >= highest; ++edge) {
		const std::size_t layer = edge - 1;
		const length_t<double> depth = work.edge_height[edge] - work.edge_height[layer];
		if (base) {
			const double mixed = -std::expm1(-(entrainment_rate(c, world, constants, layer, base_saturation, convection_kind::deep) * depth));
			parcel = mixture(parcel, 1.0 - mixed, conserved_of(environment_at(c, world, layer)), mixed);
		}

		const plume_air lifted = settle_at_edge(parcel, c, world, constants, edge, below);
		below = neighbour_at_edge(lifted, c, edge);
		if (!base && lifted.liquid + lifted.ice > 0.0) {
			base = edge;
			base_saturation = saturation_at_layer(c, world, constants, edge);
			probe.condensation = work.edge_height[edge];
		}
		const double buoyancy = buoyancy_at_edge(lifted, c, world, edge);
		if (base && buoyancy > 0.0) {
			probe.free_convection = work.edge_height[edge];
			break;
		}
		if (base && !probe.stalled) {
			probe.stalled = work.edge_height[edge];
		}
		probe.inhibition += world.gravity * depth * std::max(-buoyancy, 0.0);
	}
	return probe;
}

auto gse::weather::stop_of(const plume_air& parcel, const conserved_air& at_base, const column& c, const column_world& world, const model_constants& constants, const std::size_t edge) -> ascent_stop {
	const auto bare_of = [](plume_air air) {
		air.liquid = 0.0;
		air.ice = 0.0;
		return air;
	};
	const auto rises = [&](const plume_air& air) {
		return buoyancy_at_edge(air, c, world, edge) > 0.0;
	};
	if (rises(parcel)) {
		return ascent_stop::still_buoyant;
	}

	const bool settles = (at_base.energy - world.gravity * c.work.edge_height[edge]) / world.air.specific_heat > water_saturation_table().coldest;
	const plume_air undiluted = settles ? settle_at_edge(at_base, c, world, constants, edge, std::nullopt) : parcel;
	const bool unloaded = rises(bare_of(parcel));
	const bool unmixed = rises(undiluted);
	if (unloaded && unmixed) {
		return ascent_stop::either;
	}
	if (unloaded) {
		return ascent_stop::loading;
	}
	if (unmixed) {
		return ascent_stop::dilution;
	}
	if (rises(bare_of(undiluted))) {
		return ascent_stop::both;
	}
	return ascent_stop::environment;
}

auto gse::weather::rise_energy(const specific_energy below, const double buoyancy_below, const double buoyancy_above, const double mixing, const length_t<double> depth, const column_world& world, const convection_constants& rules) -> specific_energy {
	const double drag = mixing * (1.0 + rules.drag_gain * rules.drag) * 2.0;
	const specific_energy lift = world.gravity * depth * ((buoyancy_below + buoyancy_above) * 0.5 / (rules.turbulence_factor * (1.0 + rules.virtual_mass)));
	if (drag <= 0.0) {
		return below + lift;
	}
	const double lost = -std::expm1(-drag);
	return below * (1.0 - lost) + lift * (lost / drag);
}

auto gse::weather::converted_share(const plume_air& parcel, const specific_energy kinetic, const length_t<double> depth, const bool over_water, const convection_constants& rules) -> double {
	const double condensate = parcel.liquid + parcel.ice;
	if (condensate <= (over_water ? rules.water_conversion_threshold : rules.land_conversion_threshold)) {
		return 0.0;
	}
	const temperature_difference_t<double> below_seeding = std::min(rules.conversion_seeding_temperature - parcel.temperature, rules.conversion_seeding_temperature - rules.conversion_ice_temperature);
	const double seeding = below_seeding > temperature_difference_t<double>{} ? 1.0 + std::sqrt(below_seeding / rules.conversion_seeding_span) : 1.0;
	const velocity_t<double> speed = std::min(velocity_t<double>(sqrt(kinetic * 2.0)), rules.fastest_conversion_speed);
	const double held = condensate * seeding / rules.critical_condensate;
	const inverse_length rate = rules.conversion_rate * seeding / (speed * rules.conversion_speed_share) * -std::expm1(-(held * held));
	return -std::expm1(-(rate * depth));
}

auto gse::weather::subcloud_mass(const column& c, const std::size_t base) -> mass_per_area {
	mass_per_area beneath;
	for (std::size_t layer = 0; layer < base; ++layer) {
		beneath += c.work.mass[layer];
	}
	return beneath;
}

auto gse::weather::lift_updraft(column& c, const column_world& world, const model_constants& constants, const cloud_extent& cloud) -> updraft_end {
	const convection_constants& rules = constants.convection;
	column_workspace& work = c.work;
	convection_workspace& convection = work.convection;
	plume& up = convection.updraft;
	const std::size_t layers = c.air.temperature.size();
	const mass_per_area beneath = subcloud_mass(c, cloud.base);

	conserved_air carried;
	for (std::size_t layer = 0; layer < cloud.base; ++layer) {
		up.entrained[layer] = work.mass[layer] / beneath;
		up.rise[layer + 1] = up.rise[layer] + up.entrained[layer];
		carried = mixture(carried, up.rise[layer], conserved_of(environment_at(c, world, layer)), up.entrained[layer]);
		up.air[layer + 1] = settle_at_edge(carried, c, world, constants, layer + 1, neighbour_at_edge(up.air[layer], c, layer));
	}

	const double base_saturation = saturation_at_layer(c, world, constants, cloud.base);
	specific_energy kinetic = rules.base_updraft_speed * rules.base_updraft_speed * 0.5;
	double buoyancy_below = buoyancy_at_edge(up.air[cloud.base], c, world, cloud.base);
	length_t<double> climbed;
	product_t<velocity_t<double>, length_t<double>> swept;
	for (std::size_t layer = cloud.base;; ++layer) {
		const std::size_t edge = layer + 1;
		const length_t<double> depth = work.edge_height[edge] - work.edge_height[layer];
		const double rise = up.rise[layer];
		const conserved_air entering = conserved_of(environment_at(c, world, layer));
		const inverse_length entraining = buoyancy_below > 0.0 ? entrainment_rate(c, world, constants, layer, base_saturation, cloud.kind) : inverse_length{};
		up.entrained[layer] = rise * -std::expm1(-(entraining * depth));
		up.detrained[layer] = rise * -std::expm1(-(rules.detrainment * depth));
		up.detrained_air[layer] = up.air[layer];

		const double kept = rise - up.detrained[layer];
		double onward = kept + up.entrained[layer];
		const parcel_neighbour below = neighbour_at_edge(up.air[layer], c, layer);
		plume_air parcel = settle_at_edge(mixture(conserved_of(up.air[layer]), kept, entering, up.entrained[layer]), c, world, constants, edge, below);
		const double buoyancy = buoyancy_at_edge(parcel, c, world, edge);
		const specific_energy rising = rise_energy(kinetic, buoyancy_below, buoyancy, std::max(entraining, rules.detrainment) * depth, depth, world, rules);

		if (edge + 1 == layers || rising <= specific_energy{}) {
			up.detrained[layer] = rise + up.entrained[layer];
			up.detrained_air[layer] = settle_parcel(mixture(conserved_of(up.air[layer]), rise, entering, up.entrained[layer]), work.height[layer], layer_pressure(c.air, layer), world, constants.clouds.phases, below);
			up.rise[edge] = 0.0;
			return {
				.top = layer,
				.stop = convection.probing ? std::optional(stop_of(parcel, conserved_of(up.air[cloud.base]), c, world, constants, edge)) : std::nullopt,
				.turnover = swept > product_t<velocity_t<double>, length_t<double>>{} ? climbed * climbed / swept : time_t<double>{},
			};
		}
		climbed += depth;
		swept += velocity_t<double>(sqrt(rising * 2.0)) * depth;

		if (rising < kinetic) {
			const double humidity = c.air.vapour[layer] / saturation_at_layer(c, world, constants, layer);
			const double organized = std::max(onward * -std::expm1((rules.detrainment_humidity - humidity) * std::log(rising / kinetic)), 0.0);
			up.detrained_air[layer] = settle_parcel(mixture(conserved_of(up.air[layer]), up.detrained[layer], conserved_of(parcel), organized), work.height[layer], layer_pressure(c.air, layer), world, constants.clouds.phases, below);
			up.detrained[layer] += organized;
			onward -= organized;
		}
		kinetic = rising;
		buoyancy_below = buoyancy;

		if (const double share = converted_share(parcel, rising, depth, std::holds_alternative<open_water_ground>(c.base.ground), rules); share > 0.0) {
			const double liquid = parcel.liquid * share;
			const double ice = parcel.ice * share;
			parcel.liquid -= liquid;
			parcel.ice -= ice;
			if (parcel.temperature < melting_point()) {
				convection.snow[layer] = (liquid + ice) * onward;
				parcel.static_energy += latent_heat_of_fusion() * liquid;
				parcel.temperature += latent_heat_of_fusion() * liquid / world.air.specific_heat;
			}
			else {
				convection.rain[layer] = liquid * onward;
				convection.snow[layer] = ice * onward;
			}
		}

		up.rise[edge] = onward;
		up.air[edge] = parcel;
	}
}

auto gse::weather::find_free_sinking(const column& c, const column_world& world, const model_constants& constants, const cloud_extent& cloud, const std::size_t top) -> std::optional<std::size_t> {
	const air_column& air = c.air;
	const double share = vapour_share(world.air);
	const pressure_t<double> base_pressure = edge_pressure(air, cloud.base);
	const pressure_t<double> highest = base_pressure - (base_pressure - edge_pressure(air, top + 1)) * constants.convection.downdraft_reach;

	for (std::size_t layer = top + 1; layer-- > cloud.base;) {
		const pressure_t<double> pressure = layer_pressure(air, layer);
		if (pressure < highest) {
			continue;
		}
		const plume_air& rising = c.work.convection.updraft.air[layer];
		const temperature_t<double> wet = wet_bulb_temperature(air.temperature[layer], air.vapour[layer], pressure, world.air);
		const temperature_t<double> mixed = rising.temperature + (wet - rising.temperature) * 0.5;
		const double mixed_vapour = 0.5 * (rising.vapour + saturation_specific_humidity(wet, pressure, share));
		const temperature_t<double> sinking = virtual_temperature(mixed, mixed_vapour, 0.5 * (rising.liquid + rising.ice), share);
		if (sinking < virtual_temperature(air.temperature[layer], air.vapour[layer], air.cloud_water[layer] + air.cloud_ice[layer], share)) {
			return layer;
		}
	}
	return std::nullopt;
}

auto gse::weather::sink_downdraft(column& c, const column_world& world, const model_constants& constants, const cloud_extent& cloud, const std::size_t free_sinking) -> void {
	const convection_constants& rules = constants.convection;
	column_workspace& work = c.work;
	convection_workspace& convection = work.convection;
	plume& down = convection.downdraft;
	const specific_energy vaporisation = latent_heat_of_vaporisation();
	const double share = vapour_share(world.air);
	const mass_per_area beneath = subcloud_mass(c, cloud.base);
	const std::size_t layers = c.air.temperature.size();

	double available = 0.0;
	for (std::size_t layer = free_sinking; layer < layers; ++layer) {
		available += convection.rain[layer];
	}

	for (std::size_t layer = free_sinking; layer > 0; --layer) {
		if (layer < free_sinking) {
			available += convection.rain[layer];
		}

		const double arriving = down.rise[layer + 1];
		if (layer == free_sinking) {
			down.entrained[layer] = rules.downdraft_share;
		}
		else if (layer >= cloud.base) {
			down.entrained[layer] = arriving * -std::expm1(-(rules.downdraft_entrainment * (work.edge_height[layer + 1] - work.edge_height[layer])));
		}
		else {
			down.detrained[layer] = down.rise[cloud.base] * (work.mass[layer] / beneath);
		}
		if (down.detrained[layer] > 0.0) {
			down.detrained_air[layer] = down.air[layer + 1];
		}

		const double leaving = arriving + down.entrained[layer] - down.detrained[layer];
		const conserved_air entering = conserved_of(environment_at(c, world, layer));
		conserved_air mixed = layer == free_sinking ? entering : mixture(conserved_of(down.air[layer + 1]), arriving - down.detrained[layer], entering, down.entrained[layer]);
		const std::optional<parcel_neighbour> above = layer == free_sinking ? std::nullopt : std::optional(neighbour_at_edge(down.air[layer + 1], c, layer + 1));
		plume_air parcel = settle_at_edge(mixed, c, world, constants, layer, above);

		const saturation_point line = saturation_line(parcel.temperature, edge_pressure(c.air, layer), share, constants.clouds.phases);
		if (parcel.liquid + parcel.ice <= 0.0 && parcel.vapour < line.humidity) {
			const double wanted = (line.humidity - parcel.vapour) / (1.0 + vaporisation / world.air.specific_heat * line.slope);
			const double evaporated = std::min(wanted, available / leaving);
			mixed.water += evaporated;
			mixed.energy -= vaporisation * evaporated;
			parcel = settle_at_edge(mixed, c, world, constants, layer, std::nullopt);
			convection.evaporated[layer] = evaporated * leaving;
			available -= convection.evaporated[layer];
		}

		if (buoyancy_at_edge(parcel, c, world, layer) >= 0.0) {
			down.detrained_air[layer] = settle_parcel(down.detrained[layer] > 0.0 ? mixture(conserved_of(down.air[layer + 1]), down.detrained[layer], mixed, leaving) : mixed, work.height[layer], layer_pressure(c.air, layer), world, constants.clouds.phases, neighbour_at_edge(parcel, c, layer));
			down.detrained[layer] += leaving;
			return;
		}

		down.rise[layer] = leaving;
		down.air[layer] = parcel;
	}

	down.detrained[0] = down.rise[1];
	down.detrained_air[0] = down.air[1];
}

auto gse::weather::keep_downdraft_within_updraft(convection_workspace& convection) -> void {
	plume& down = convection.downdraft;
	const plume& up = convection.updraft;

	double scale = 1.0;
	for (std::size_t edge = 0; edge < down.rise.size(); ++edge) {
		if (down.rise[edge] > up.rise[edge]) {
			scale = std::min(scale, up.rise[edge] / down.rise[edge]);
		}
	}
	if (scale == 1.0) {
		return;
	}
	for (std::vector<double>* scaled : { &down.rise, &down.entrained, &down.detrained, &convection.evaporated }) {
		for (double& value : *scaled) {
			value *= scale;
		}
	}
}

auto gse::weather::convective_heating_per_flux(const column& c, const column_world& world, const std::size_t layer) -> quotient_t<temperature_difference_t<double>, mass_per_area> {
	const convection_workspace& convection = c.work.convection;
	const plume& up = convection.updraft;
	const plume& down = convection.downdraft;
	const specific_energy here = environment_at(c, world, layer).static_energy;
	const specific_energy over = environment_at(c, world, layer + 1).static_energy;

	const specific_energy detrained = (up.detrained_air[layer].static_energy - here) * up.detrained[layer] + (down.detrained_air[layer].static_energy - here) * down.detrained[layer];
	const specific_energy sinking = (over - here) * (up.rise[layer + 1] - down.rise[layer + 1]);
	return (detrained + sinking) / (c.work.mass[layer] * world.air.specific_heat);
}

auto gse::weather::close_deep(const column& c, const column_world& world, const model_constants& constants, const cloud_extent& cloud, const updraft_end& updraft, const time_t<double> step) -> deep_closure {
	const convection_constants& rules = constants.convection;
	const column_workspace& work = c.work;
	const air_column& air = c.air;
	const plume& up = work.convection.updraft;
	const double share = vapour_share(world.air);
	const std::size_t top = updraft.top;

	specific_energy available;
	for (std::size_t edge = cloud.base + 1; edge <= top; ++edge) {
		available += world.gravity * (work.edge_height[edge] - work.edge_height[edge - 1]) * std::max(buoyancy_at_edge(up.air[edge], c, world, edge), 0.0);
	}

	cape_per_flux consumed;
	for (std::size_t layer = cloud.base; layer <= top; ++layer) {
		consumed += world.gravity * (work.edge_height[layer + 1] - work.edge_height[layer]) * (convective_heating_per_flux(c, world, layer) / air.temperature[layer]);
	}

	specific_energy boundary;
	for (std::size_t layer = 0; layer < cloud.base; ++layer) {
		const temperature_difference_t<double> warmed = virtual_temperature(air.temperature[layer], air.vapour[layer], 0.0, share) - virtual_temperature(work.premix_temperature[layer], work.premix_vapour[layer], 0.0, share);
		boundary += world.gravity * (work.edge_height[layer + 1] - work.edge_height[layer]) * (warmed / rules.warming_scale);
	}

	return {
		.available = available,
		.boundary = std::max(boundary, specific_energy{}) * (boundary_layer_time(c, constants, cloud, updraft) / step),
		.consumed = consumed,
	};
}

auto gse::weather::boundary_layer_time(const column& c, const model_constants& constants, const cloud_extent& cloud, const updraft_end& updraft) -> time_t<double> {
	const convection_constants& rules = constants.convection;
	if (!std::holds_alternative<open_water_ground>(c.base.ground)) {
		return updraft.turnover;
	}
	const column_workspace& work = c.work;
	product_t<mass_per_area, velocity_t<double>> moving;
	for (std::size_t layer = 0; layer < cloud.base; ++layer) {
		moving += work.mass[layer] * hypot(c.air.wind[layer].x(), c.air.wind[layer].y());
	}
	return work.edge_height[cloud.base] / std::max(moving / subcloud_mass(c, cloud.base), rules.least_boundary_wind);
}

auto gse::weather::close_shallow(const column& c, const column_world& world, const cloud_extent& cloud) -> shallow_closure {
	const column_workspace& work = c.work;
	const air_column& air = c.air;
	const specific_heat_capacity_t<double> heat = world.air.specific_heat;
	const specific_energy vaporisation = latent_heat_of_vaporisation();

	energy_per_area gained;
	for (std::size_t layer = 0; layer < cloud.base; ++layer) {
		gained += work.mass[layer] * (heat * (air.temperature[layer] - work.premix_temperature[layer]) + vaporisation * (air.vapour[layer] - work.premix_vapour[layer]));
	}

	const plume_air& rising = work.convection.updraft.air[cloud.base];
	const plume_air below = environment_at(c, world, cloud.base - 1);
	const plume_air above = environment_at(c, world, cloud.base);
	const specific_energy lifted = rising.static_energy + vaporisation * rising.vapour;
	const specific_energy around = (below.static_energy + vaporisation * below.vapour + above.static_energy + vaporisation * above.vapour) * 0.5;
	return {
		.gained = gained,
		.excess = lifted - around,
	};
}

auto gse::weather::base_flux_of(const deep_closure& closure, const convection_constants& constants) -> mass_flux {
	const specific_energy driving = closure.available - closure.boundary;
	if (driving <= specific_energy{} || closure.consumed <= cape_per_flux{}) {
		return {};
	}
	return driving / (constants.adjustment_time * closure.consumed);
}

auto gse::weather::base_flux_of(const shallow_closure& closure, const time_t<double> step) -> mass_flux {
	if (closure.gained <= energy_per_area{} || closure.excess <= specific_energy{}) {
		return {};
	}
	return closure.gained / step / closure.excess;
}

auto gse::weather::steadiest_base_flux(const column& c, const time_t<double> step) -> mass_flux {
	const column_workspace& work = c.work;
	const convection_workspace& convection = work.convection;

	quotient_t<double, mass_per_area> strongest;
	for (std::size_t layer = 0; layer < work.mass.size(); ++layer) {
		strongest = std::max(strongest, (convection.updraft.entrained[layer] + convection.downdraft.entrained[layer]) / work.mass[layer]);
	}
	return 1.0 / (step * strongest);
}

auto gse::weather::redistribute(column& c, const column_world& world, const mass_flux base, const time_t<double> step) -> void {
	air_column& air = c.air;
	column_workspace& work = c.work;
	const plume& up = work.convection.updraft;
	const plume& down = work.convection.downdraft;
	const std::size_t layers = air.temperature.size();
	const specific_heat_capacity_t<double> heat = world.air.specific_heat;

	for (std::size_t layer = 0; layer < layers; ++layer) {
		work.static_energy[layer] = heat * air.temperature[layer] + world.gravity * work.height[layer];
	}

	for (std::size_t layer = layers; layer-- > 0;) {
		const std::size_t over = std::min(layer + 1, layers - 1);
		const mass_per_area from_above = base * (up.rise[layer + 1] - down.rise[layer + 1]) * step;
		const mass_per_area to_below = base * (up.rise[layer] - down.rise[layer]) * step;
		const mass_per_area entrained = base * (up.entrained[layer] + down.entrained[layer]) * step;
		const mass_per_area rising_out = base * up.detrained[layer] * step;
		const mass_per_area sinking_out = base * down.detrained[layer] * step;
		const mass_per_area mass = work.mass[layer];
		const mass_per_area kept = mass + to_below;
		const plume_air& lifted = up.detrained_air[layer];
		const plume_air& sunk = down.detrained_air[layer];

		const auto exchanged = [&](const auto current, const auto from_up, const auto from_down, const auto upstream) {
			return (current * (mass - entrained) + from_up * rising_out + from_down * sinking_out + upstream * from_above) / kept;
		};
		work.static_energy[layer] = exchanged(work.static_energy[layer], lifted.static_energy, sunk.static_energy, work.static_energy[over]);
		air.vapour[layer] = exchanged(air.vapour[layer], lifted.vapour, sunk.vapour, air.vapour[over]);
		air.cloud_water[layer] = exchanged(air.cloud_water[layer], lifted.liquid, sunk.liquid, air.cloud_water[over]);
		air.cloud_ice[layer] = exchanged(air.cloud_ice[layer], lifted.ice, sunk.ice, air.cloud_ice[over]);
		air.cloud_fraction[layer] = exchanged(air.cloud_fraction[layer], cloudy_share(lifted), cloudy_share(sunk), air.cloud_fraction[over]);
		air.temperature[layer] = (work.static_energy[layer] - world.gravity * work.height[layer]) / heat;
	}
}

auto gse::weather::cloudy_share(const plume_air& air) -> double {
	return air.liquid + air.ice > 0.0 ? 1.0 : 0.0;
}

auto gse::weather::clear_plume(plume& draft) -> void {
	std::ranges::fill(draft.rise, 0.0);
	std::ranges::fill(draft.entrained, 0.0);
	std::ranges::fill(draft.detrained, 0.0);
	std::ranges::fill(draft.air, plume_air{});
	std::ranges::fill(draft.detrained_air, plume_air{});
}

auto gse::weather::convect(column& c, const column_world& world, const model_constants& constants, const time_t<double> step) -> void {
	trace::scope_guard _{ trace_id<"weather::column_convection">() };
	column_workspace& work = c.work;
	convection_workspace& convection = work.convection;
	clear_plume(convection.updraft);
	clear_plume(convection.downdraft);
	std::ranges::fill(convection.rain, 0.0);
	std::ranges::fill(convection.snow, 0.0);
	std::ranges::fill(convection.evaporated, 0.0);
	std::ranges::fill(work.convective_rain, mass_per_area{});
	std::ranges::fill(work.convective_snow, mass_per_area{});
	std::ranges::fill(work.downdraft_evaporation, mass_per_area{});
	convection.probe = convection.probing ? std::optional(probe_ascent(c, world, constants)) : std::nullopt;

	const std::expected<cloud_extent, cloud_absence> cloud = find_cloud(c, world, constants);
	if (!cloud) {
		convection.decision = cloud.error();
		return;
	}

	const updraft_end lifted = lift_updraft(c, world, constants, *cloud);
	const std::size_t top = lifted.top;
	closed_convection closing{
		.cloud = *cloud,
		.updraft = lifted,
	};
	if (cloud->kind == convection_kind::deep) {
		if (const std::optional<std::size_t> free_sinking = find_free_sinking(c, world, constants, *cloud, top)) {
			sink_downdraft(c, world, constants, *cloud, *free_sinking);
			keep_downdraft_within_updraft(convection);
		}
		const deep_closure terms = close_deep(c, world, constants, *cloud, lifted, step);
		closing.closure = terms;
		closing.closed = base_flux_of(terms, constants.convection);
	}
	else {
		const shallow_closure terms = close_shallow(c, world, *cloud);
		closing.closure = terms;
		closing.closed = base_flux_of(terms, step);
	}
	closing.capped = std::min(closing.closed, steadiest_base_flux(c, step));
	const mass_flux base = closing.capped;
	convection.decision = closing;
	if (base <= mass_flux{}) {
		return;
	}

	redistribute(c, world, base, step);
	for (std::size_t layer = 0; layer < work.mass.size(); ++layer) {
		work.convective_rain[layer] = base * step * convection.rain[layer];
		work.convective_snow[layer] = base * step * convection.snow[layer];
		work.downdraft_evaporation[layer] = base * step * convection.evaporated[layer];
	}
}
