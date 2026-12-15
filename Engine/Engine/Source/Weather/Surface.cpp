module gse.weather:surface_impl;

import std;

import gse.core;
import gse.diag;
import gse.math;

import :column;
import :radiation;
import :star_system;
import :surface;
import :thermodynamics;

auto gse::weather::albedo_of(const surface_tiles& tiles) -> double {
	return std::ranges::fold_left(tiles, 0.0, [](const double sum, const surface_tile& tile) {
		return sum + tile.cover * tile.albedo;
	});
}

auto gse::weather::bare_albedo_of(const ground_state& ground, const model_constants& constants) -> double {
	if (std::holds_alternative<soil_ground>(ground)) {
		return constants.soil.albedo;
	}
	return std::get<open_water_ground>(ground).ice ? constants.sea_ice.albedo : constants.open_water.albedo;
}

auto gse::weather::bare_drawn_enthalpy(const ground_state& ground) -> specific_energy {
	if (bare_surface_of(ground) == skin_surface::frozen) {
		return -latent_heat_of_fusion();
	}
	return {};
}

auto gse::weather::sea_roughness_of(const velocity_t<double> friction, const density_t<double> density, const acceleration_t<double> gravity, const model_constants& constants) -> surface_roughness {
	const open_water_constants& sea = constants.open_water;
	const auto smooth = (constants.mixing.air_viscosity / density) / friction;
	return {
		.momentum = smooth * sea.smooth_momentum + friction * friction * sea.charnock / gravity,
		.heat = smooth * sea.smooth_heat,
		.moisture = smooth * sea.smooth_moisture,
	};
}

auto gse::weather::surface_wetness_of(const ground_state& ground, const tile_kind kind, const model_constants& constants) -> surface_wetness {
	if (kind == tile_kind::snow) {
		const snowpack pack = concentrated(*snow_of(ground), snow_cover_of(ground, constants.snow));
		return {
			{ .cover = 1.0, .held = pack.water },
		};
	}
	if (const soil_ground* soil = std::get_if<soil_ground>(&ground)) {
		const soil_constants& rules = constants.soil;
		const vegetation_constants& vegetation = constants.vegetation;
		const mass_per_area store = soil->surface.liquid + soil->surface.ice;
		const double wetted = std::min(store / interception_capacity(constants), 1.0);
		const std::array<mass_per_area, soil_layers> available = available_water(*soil, rules);
		const std::array<double, soil_layers> roots = model_root_shares(constants);
		const double deepest = deepest_root(available, roots);
		const mass_per_area rooted_top = deepest > 0.0 ? available.front() * (roots.front() / deepest) : mass_per_area{};
		return {
			{
				.source = water_source::store,
				.cover = wetted,
				.held = store,
			},
			{
				.source = water_source::canopy,
				.cover = (1.0 - wetted) * vegetation.cover,
				.ease = root_zone_ease(available, roots, rules),
				.least = vegetation.least_resistance / vegetation.leaf_area,
				.held = root_supply(available, roots, deepest),
			},
			{
				.source = water_source::soil,
				.cover = (1.0 - wetted) * (1.0 - vegetation.cover),
				.ease = ease_of(moisture_of(available.front(), rules.top_layer), rules),
				.least = rules.least_resistance,
				.held = available.front() - rooted_top,
			},
		};
	}
	if (const std::optional<sea_ice>& ice = std::get<open_water_ground>(ground).ice) {
		return {
			{ .cover = 1.0, .held = ice->mass },
		};
	}
	return {
		{ .cover = 1.0 },
	};
}

auto gse::weather::share_of(const water_supplies& supplies) -> double {
	return std::ranges::fold_left(supplies, 0.0, [](const double sum, const water_supply& supply) {
		return sum + supply.share;
	});
}

auto gse::weather::supplies_of(const surface_wetness& wetness, const mass_flux vapour_exchange, const density_t<double> density, const irradiance_t<double> sunlight, const vegetation_constants& vegetation) -> water_supplies {
	water_supplies supplies;
	for (const water_part& part : wetness) {
		const double ease = part.source == water_source::canopy ? part.ease * light_ease(sunlight, vegetation) : part.ease;
		const double resisted = vapour_exchange * part.least / density;
		supplies.push_back({
			.share = ease > 0.0 ? part.cover * ease / (ease + resisted) : 0.0,
			.held = part.held,
		});
	}
	return supplies;
}

auto gse::weather::soil_wetness_of(const soil_ground& soil, const model_constants& constants) -> double {
	return root_zone_ease(available_water(soil, constants.soil), model_root_shares(constants), constants.soil);
}

auto gse::weather::root_zone_ease(const std::array<mass_per_area, soil_layers>& available, const std::array<double, soil_layers>& roots, const soil_constants& constants) -> double {
	const std::array<length_t<double>, soil_layers> thickness = soil_thickness(constants);
	double above_wilting = 0.0;
	for (std::size_t layer = 0; layer < soil_layers; ++layer) {
		above_wilting += roots[layer] * moisture_of(available[layer], thickness[layer]);
	}
	return ease_of(above_wilting, constants);
}

auto gse::weather::root_shares(const std::span<const length_t<double>> thickness, const vegetation_constants& vegetation, const std::span<double> shares) -> void {
	const auto reached = [&](const length_t<double> depth) {
		return 1.0 - 0.5 * (std::exp(-(vegetation.root_decay_fast * depth)) + std::exp(-(vegetation.root_decay_slow * depth)));
	};
	length_t<double> bottom;
	double above = 0.0;
	for (std::size_t layer = 0; layer < thickness.size(); ++layer) {
		bottom += thickness[layer];
		const double below = layer + 1 == thickness.size() ? 1.0 : reached(bottom);
		shares[layer] = below - above;
		above = below;
	}
}

auto gse::weather::model_root_shares(const model_constants& constants) -> std::array<double, soil_layers> {
	const std::array<length_t<double>, soil_layers> thickness = soil_thickness(constants.soil);
	std::array<double, soil_layers> shares;
	root_shares(thickness, constants.vegetation, shares);
	return shares;
}

auto gse::weather::soil_water_of(const soil_ground& soil) -> mass_per_area {
	return std::ranges::fold_left(soil.water, mass_per_area{}, std::plus{});
}

auto gse::weather::interception_capacity(const model_constants& constants) -> mass_per_area {
	const vegetation_constants& vegetation = constants.vegetation;
	return constants.soil.reservoir * (1.0 - vegetation.cover + vegetation.cover * vegetation.leaf_area);
}

auto gse::weather::frozen_share(const temperature_t<double> temperature, const soil_constants& constants) -> double {
	const temperature_t<double> thawed = melting_point() + constants.thawed_above;
	const temperature_t<double> frozen = melting_point() - constants.frozen_below;
	if (temperature >= thawed) {
		return 0.0;
	}
	if (temperature <= frozen) {
		return 1.0;
	}
	const temperature_difference_t<double> span = thawed - frozen;
	return 0.5 * (1.0 - std::sin(std::numbers::pi * ((temperature - frozen) / span - 0.5)));
}

auto gse::weather::liquid_share(const temperature_t<double> temperature, const soil_constants& constants) -> double {
	return 1.0 - frozen_share(temperature, constants);
}

auto gse::weather::moisture_of(const mass_per_area water, const length_t<double> thickness) -> double {
	return water / (liquid_water_density() * thickness);
}

auto gse::weather::ease_of(const double above_wilting, const soil_constants& constants) -> double {
	return std::clamp(above_wilting / (constants.field_capacity - constants.wilting_point), 0.0, 1.0);
}

auto gse::weather::light_ease(const irradiance_t<double> sunlight, const vegetation_constants& vegetation) -> double {
	const double lit = vegetation.light_gain * sunlight;
	return std::min(1.0, (lit + vegetation.dark_ease) / (vegetation.light_saturation * (lit + 1.0)));
}

auto gse::weather::available_water(const soil_ground& soil, const soil_constants& constants) -> std::array<mass_per_area, soil_layers> {
	const std::array<length_t<double>, soil_layers> thickness = soil_thickness(constants);
	std::array<mass_per_area, soil_layers> available;
	for (std::size_t layer = 0; layer < soil_layers; ++layer) {
		const mass_per_area wilted = liquid_water_density() * thickness[layer] * constants.wilting_point;
		available[layer] = std::max(soil.water[layer] * liquid_share(soil.temperature[layer], constants) - wilted, mass_per_area{});
	}
	return available;
}

auto gse::weather::deepest_root(const std::array<mass_per_area, soil_layers>& available, const std::array<double, soil_layers>& roots) -> double {
	double deepest = 0.0;
	for (std::size_t layer = 0; layer < soil_layers; ++layer) {
		if (available[layer] > mass_per_area{}) {
			deepest = std::max(deepest, roots[layer]);
		}
	}
	return deepest;
}

auto gse::weather::root_supply(const std::array<mass_per_area, soil_layers>& available, const std::array<double, soil_layers>& roots, const double deepest) -> mass_per_area {
	if (deepest <= 0.0) {
		return {};
	}
	mass_per_area weighted;
	for (std::size_t layer = 0; layer < soil_layers; ++layer) {
		weighted += available[layer] * roots[layer];
	}
	return weighted / deepest;
}

auto gse::weather::draw_roots(soil_ground& soil, const mass_per_area transpired, const model_constants& constants) -> void {
	if (transpired == mass_per_area{}) {
		return;
	}
	const std::array<mass_per_area, soil_layers> available = available_water(soil, constants.soil);
	const std::array<double, soil_layers> roots = model_root_shares(constants);
	mass_per_area weighted;
	for (std::size_t layer = 0; layer < soil_layers; ++layer) {
		weighted += available[layer] * roots[layer];
	}
	for (std::size_t layer = 0; layer < soil_layers; ++layer) {
		soil.water[layer] -= transpired * (available[layer] * roots[layer] / weighted);
	}
}

auto gse::weather::conductivity_of(const double moisture, const soil_constants& constants) -> velocity_t<double> {
	return constants.saturated_conductivity * std::pow(std::min(moisture, constants.saturated_moisture) / constants.saturated_moisture, 2.0 * constants.pore_exponent + 3.0);
}

auto gse::weather::diffusivity_of(const double moisture, const soil_constants& constants) -> quotient_t<area_t<double>, time_t<double>> {
	const double held = std::clamp(moisture, constants.wilting_point, constants.saturated_moisture);
	return constants.saturated_conductivity * constants.saturated_suction * (constants.pore_exponent / constants.saturated_moisture) * std::pow(held / constants.saturated_moisture, constants.pore_exponent + 2.0);
}

auto gse::weather::most_infiltration(const soil_ground& soil, const soil_constants& constants) -> mass_flux {
	const double frozen = frozen_share(soil.temperature.front(), constants);
	const double top = moisture_of(soil.water.front(), constants.top_layer);
	const auto diffusivity = diffusivity_of(constants.wilting_point, constants) * frozen + diffusivity_of(constants.saturated_moisture, constants) * (1.0 - frozen);
	const velocity_t<double> conductivity = conductivity_of(constants.wilting_point, constants) * frozen + constants.saturated_conductivity * (1.0 - frozen);
	return liquid_water_density() * (diffusivity * std::max(constants.saturated_moisture - top, 0.0) / (constants.top_layer * 0.5) + conductivity);
}

auto gse::weather::bare_surface_of(const ground_state& ground) -> skin_surface {
	if (std::holds_alternative<soil_ground>(ground)) {
		return skin_surface::soil;
	}
	return std::get<open_water_ground>(ground).ice ? skin_surface::frozen : skin_surface::open_water;
}

auto gse::weather::snow_of(const ground_state& ground) -> std::optional<snowpack> {
	if (const soil_ground* soil = std::get_if<soil_ground>(&ground)) {
		return soil->snow;
	}
	return std::get<open_water_ground>(ground).ice.and_then(&sea_ice::snow);
}

auto gse::weather::lying_pack(ground_state& ground) -> snowpack& {
	if (soil_ground* soil = std::get_if<soil_ground>(&ground)) {
		return *soil->snow;
	}
	return *std::get<open_water_ground>(ground).ice->snow;
}

auto gse::weather::snow_cover_of(const ground_state& ground, const snow_constants& constants) -> double {
	return snow_of(ground).transform([&](const snowpack& pack) {
		return snow_cover(pack, constants);
	}).value_or(0.0);
}

auto gse::weather::tiles_of(const column_base& base, const model_constants& constants) -> surface_tiles {
	const ground_state& ground = base.ground;
	const double snowed = snow_cover_of(ground, constants.snow);
	surface_tiles tiles;
	if (snowed < 1.0) {
		tiles.push_back({
			.kind = tile_kind::bare,
			.cover = 1.0 - snowed,
			.albedo = bare_albedo_of(ground, constants),
			.surface = bare_surface_of(ground),
			.skin = base.bare_skin,
			.wetness = surface_wetness_of(ground, tile_kind::bare, constants),
			.drawn_enthalpy = bare_drawn_enthalpy(ground),
		});
	}
	if (snowed > 0.0) {
		const snowpack pack = concentrated(*snow_of(ground), snowed);
		tiles.push_back({
			.kind = tile_kind::snow,
			.cover = snowed,
			.albedo = pack.albedo,
			.surface = skin_surface::frozen,
			.skin = pack.skin,
			.wetness = surface_wetness_of(ground, tile_kind::snow, constants),
			.drawn_enthalpy = marginal_enthalpy(pack, constants.snow),
		});
	}
	return tiles;
}

auto gse::weather::radiating_skin(const surface_tiles& tiles) -> temperature_t<double> {
	const temperature_t<double> zero(kelvins(0.0));
	const temperature_difference_t<double> warmest = std::ranges::max(tiles | std::views::transform([&](const surface_tile& tile) {
		return tile.skin - zero;
	}));
	const double fourth = std::ranges::fold_left(tiles, 0.0, [&](const double sum, const surface_tile& tile) {
		const double reach = (tile.skin - zero) / warmest;
		return sum + tile.cover * reach * reach * reach * reach;
	});
	return zero + warmest * std::sqrt(std::sqrt(fourth));
}

auto gse::weather::radiating_skin(const column_base& base, const model_constants& constants) -> temperature_t<double> {
	return radiating_skin(tiles_of(base, constants));
}

auto gse::weather::set_skins(column_base& base, const temperature_t<double> skin) -> void {
	base.bare_skin = skin;
	if (snow_of(base.ground)) {
		lying_pack(base.ground).skin = skin;
	}
}

auto gse::weather::surface_water_of(const ground_state& ground) -> surface_water {
	if (const soil_ground* soil = std::get_if<soil_ground>(&ground)) {
		return soil->surface;
	}
	return {};
}

auto gse::weather::sea_ice_of(const ground_state& ground) -> mass_per_area {
	if (const open_water_ground* water = std::get_if<open_water_ground>(&ground)) {
		return water->ice.transform(&sea_ice::mass).value_or(mass_per_area{});
	}
	return {};
}

auto gse::weather::surface_temperature_of(const column_base& base) -> temperature_t<double> {
	if (const open_water_ground* water = std::get_if<open_water_ground>(&base.ground); water && !water->ice) {
		return water->temperature;
	}
	return base.screen_temperature;
}

auto gse::weather::frozen_of(const snowpack& pack) -> mass_per_area {
	if (pack.enthalpy <= -latent_heat_of_fusion() * pack.water) {
		return pack.water;
	}
	return std::max(-pack.enthalpy / latent_heat_of_fusion(), mass_per_area{});
}

auto gse::weather::temperature_of(const snowpack& pack, const snow_constants& constants) -> temperature_t<double> {
	const energy_per_area cold = pack.enthalpy + latent_heat_of_fusion() * pack.water;
	if (cold >= energy_per_area{}) {
		return melting_point();
	}
	return melting_point() + cold / pack_capacity(pack, constants);
}

auto gse::weather::depth_of(const snowpack& pack) -> length_t<double> {
	return pack.water / pack.density;
}

auto gse::weather::phase_of(const snowpack& pack) -> pack_phase {
	return frozen_of(pack) < pack.water ? pack_phase::ripe : pack_phase::cold;
}

auto gse::weather::marginal_enthalpy(const snowpack& pack, const snow_constants& constants) -> specific_energy {
	if (pack.water > pack.density * constants.thermal_depth) {
		return -latent_heat_of_fusion();
	}
	return specific_heat_of_ice() * (temperature_of(pack, constants) - melting_point()) - latent_heat_of_fusion();
}

auto gse::weather::concentrated(const snowpack& pack, const double cover) -> snowpack {
	snowpack within = pack;
	within.water /= cover;
	within.enthalpy /= cover;
	return within;
}

auto gse::weather::snow_cover(const snowpack& pack, const snow_constants& constants) -> double {
	return std::min(depth_of(pack) / constants.covering_depth, 1.0);
}

auto gse::weather::snow_conductivity(const snowpack& pack, const snow_constants& constants) -> thermal_conductivity_t<double> {
	return constants.ice_conductivity * std::pow(pack.density / ice_density(), constants.conductivity_exponent);
}

auto gse::weather::pack_capacity(const snowpack& pack, const snow_constants& constants) -> areal_heat_capacity {
	return specific_heat_of_ice() * std::min(pack.water, pack.density * constants.thermal_depth);
}

auto gse::weather::gained(const pack_outlook& outlook, const irradiance_t<double> flux, const time_t<double> step) -> energy_per_area {
	return outlook.unforced + outlook.forced_share * (flux * step);
}

auto gse::weather::soil_thickness(const soil_constants& constants) -> std::array<length_t<double>, soil_layers> {
	std::array<length_t<double>, soil_layers> thickness;
	length_t<double> next = constants.top_layer;
	for (length_t<double>& layer : thickness) {
		layer = next;
		next *= constants.layer_growth;
	}
	return thickness;
}

auto gse::weather::soil_stack(const soil_ground& soil, const soil_constants& constants, const time_t<double> step) -> conduction_stack {
	const std::array<length_t<double>, soil_layers> thickness = soil_thickness(constants);

	conduction_stack stack;
	for (std::size_t layer = 0; layer < soil_layers; ++layer) {
		stack.capacity.push_back(constants.heat_capacity * thickness[layer]);
		stack.exchanged.push_back(layer == 0 ? areal_heat_capacity{} : constants.conductivity / ((thickness[layer - 1] + thickness[layer]) * 0.5) * step);
		stack.temperature.push_back(soil.temperature[layer]);
	}
	return stack;
}

auto gse::weather::conduct(const conduction_stack& stack, const temperature_t<double> reference, const areal_heat_capacity boundary_sink) -> conduction_solution {
	std::inplace_vector<temperature_difference_t<double>, ground_layers> departure;
	for (const temperature_t<double> temperature : stack.temperature) {
		departure.push_back(temperature - reference);
	}

	conduction_solution solution{
		.intercept = std::inplace_vector<temperature_difference_t<double>, ground_layers>(departure.size()),
		.slope = std::inplace_vector<double, ground_layers>(departure.size()),
		.reference = reference,
	};
	solution.top = eliminate_toward_boundary<temperature_difference_t<double>, areal_heat_capacity>(stack.capacity, stack.exchanged, departure, solution.intercept, solution.slope, boundary_sink);
	return solution;
}

auto gse::weather::conducted(const conduction_solution& solution, const temperature_difference_t<double> top) -> std::inplace_vector<temperature_difference_t<double>, ground_layers> {
	std::inplace_vector<temperature_difference_t<double>, ground_layers> departure(solution.intercept.size());
	substitute_from_boundary<temperature_difference_t<double>>(top, solution.intercept, solution.slope, departure);
	return departure;
}

auto gse::weather::respond_bare(const soil_ground& soil, const model_constants& constants, const time_t<double> step) -> ground_response {
	const soil_constants& rules = constants.soil;
	const heat_transfer coupling = rules.conductivity / (rules.top_layer * 0.5);
	const conduction_solution solved = conduct(soil_stack(soil, rules, step), soil.temperature[0], areal_heat_capacity{});
	return {
		.anchor = solved.reference + solved.top.held,
		.conductance = coupling / (1.0 + coupling * step / solved.top.capacity),
	};
}

auto gse::weather::respond_bare(const open_water_ground& water, const model_constants& constants, const time_t<double> step) -> ground_response {
	if (!water.ice) {
		return {
			.anchor = water.temperature,
			.conductance = constants.open_water.heat_capacity * water.depth / step,
		};
	}
	return {
		.anchor = water.temperature,
		.conductance = constants.sea_ice.conductivity * ice_density() / water.ice->mass,
	};
}

auto gse::weather::respond(const ground_state& ground, const tile_kind kind, const model_constants& constants, const time_t<double> step) -> ground_response {
	if (kind == tile_kind::snow) {
		const snowpack pack = concentrated(*snow_of(ground), snow_cover_of(ground, constants.snow));
		return respond_covered(ground, pack, phase_of(pack), constants, step);
	}
	return std::visit([&](const auto& below) {
		return respond_bare(below, constants, step);
	}, ground);
}

auto gse::weather::contact_of(const snowpack& pack, const thermal_resistance below, const model_constants& constants, const time_t<double> step) -> pack_contact {
	const thermal_conductivity_t<double> conductivity = snow_conductivity(pack, constants.snow);
	const length_t<double> half_depth = depth_of(pack) * 0.5;
	return {
		.coupling = constants.snow.skin_conductivity,
		.contact = step / (half_depth / conductivity + below),
	};
}

auto gse::weather::respond_covered(const soil_ground& soil, const snowpack& pack, const pack_phase phase, const model_constants& constants, const time_t<double> step) -> ground_response {
	const pack_contact joined = contact_of(pack, constants.soil.top_layer * 0.5 / constants.soil.conductivity, constants, step);

	if (phase == pack_phase::ripe) {
		const conduction_solution solved = conduct(soil_stack(soil, constants.soil, step), melting_point(), joined.contact);
		return {
			.anchor = melting_point(),
			.conductance = joined.coupling,
			.outlook = pack_outlook{
				.unforced = joined.contact * solved.top.held,
				.forced_share = 1.0,
			},
		};
	}

	const areal_heat_capacity capacity = pack_capacity(pack, constants.snow);
	const temperature_t<double> pack_temperature = temperature_of(pack, constants.snow);
	conduction_stack stack = soil_stack(soil, constants.soil, step);
	stack.exchanged.front() = joined.contact;
	stack.capacity.insert(stack.capacity.begin(), capacity);
	stack.exchanged.insert(stack.exchanged.begin(), areal_heat_capacity{});
	stack.temperature.insert(stack.temperature.begin(), pack_temperature);
	const conduction_solution solved = conduct(stack, pack_temperature, areal_heat_capacity{});
	return {
		.anchor = solved.reference + solved.top.held,
		.conductance = joined.coupling / (1.0 + joined.coupling * step / solved.top.capacity),
		.outlook = pack_outlook{
			.unforced = capacity * solved.top.held,
			.forced_share = capacity / solved.top.capacity,
		},
	};
}

auto gse::weather::respond_covered(const open_water_ground& water, const snowpack& pack, const pack_phase phase, const model_constants& constants, const time_t<double> step) -> ground_response {
	const pack_contact joined = contact_of(pack, water.ice->mass / (ice_density() * constants.sea_ice.conductivity), constants, step);

	if (phase == pack_phase::ripe) {
		return {
			.anchor = melting_point(),
			.conductance = joined.coupling,
			.outlook = pack_outlook{
				.unforced = joined.contact * (water.temperature - melting_point()),
				.forced_share = 1.0,
			},
		};
	}

	const areal_heat_capacity capacity = pack_capacity(pack, constants.snow);
	const temperature_t<double> pack_temperature = temperature_of(pack, constants.snow);
	conduction_stack stack;
	stack.capacity.push_back(capacity);
	stack.exchanged.push_back(areal_heat_capacity{});
	stack.temperature.push_back(pack_temperature);
	const conduction_solution solved = conduct(stack, water.temperature, joined.contact);
	return {
		.anchor = solved.reference + solved.top.held,
		.conductance = joined.coupling / (1.0 + joined.coupling * step / solved.top.capacity),
		.outlook = pack_outlook{
			.unforced = capacity * (solved.top.held - (pack_temperature - solved.reference)),
			.forced_share = capacity / solved.top.capacity,
		},
	};
}

auto gse::weather::respond_covered(const ground_state& ground, const snowpack& pack, const pack_phase phase, const model_constants& constants, const time_t<double> step) -> ground_response {
	return std::visit([&](const auto& below) {
		return respond_covered(below, pack, phase, constants, step);
	}, ground);
}

auto gse::weather::recast(const ground_state& ground, const ground_response& response, const irradiance_t<double> flux, const model_constants& constants, const time_t<double> step) -> std::optional<ground_response> {
	if (!response.outlook) {
		return std::nullopt;
	}
	const snowpack pack = concentrated(*snow_of(ground), snow_cover_of(ground, constants.snow));
	const energy_per_area all_frozen = -latent_heat_of_fusion() * pack.water;
	const energy_per_area after = pack.enthalpy + gained(*response.outlook, flux, step);

	const pack_phase phase = phase_of(pack);
	if (phase == pack_phase::ripe && after < all_frozen) {
		return respond_covered(ground, pack, pack_phase::cold, constants, step);
	}
	if (phase == pack_phase::cold && after > all_frozen) {
		return respond_covered(ground, pack, pack_phase::ripe, constants, step);
	}
	return std::nullopt;
}

auto gse::weather::heat_tiles(ground_state& ground, const std::span<const tile_heating> heated, const model_constants& constants, const time_t<double> step) -> mass_per_area {
	energy_per_area below;
	for (const tile_heating& tile : heated) {
		const energy_per_area arriving = tile.flux * step;
		if (const std::optional<pack_outlook>& outlook = tile.response.outlook) {
			const energy_per_area kept = gained(*outlook, tile.flux, step);
			lying_pack(ground).enthalpy += kept * tile.cover;
			below += (arriving - kept) * tile.cover;
		}
		else {
			below += arriving * tile.cover;
		}
	}
	if (soil_ground* soil = std::get_if<soil_ground>(&ground)) {
		warm_soil(*soil, below, constants, step);
		return {};
	}
	return exchange_with_sea(std::get<open_water_ground>(ground), below, constants);
}

auto gse::weather::warm_soil(soil_ground& soil, const energy_per_area heat, const model_constants& constants, const time_t<double> step) -> void {
	const conduction_solution solved = conduct(soil_stack(soil, constants.soil, step), soil.temperature[0], areal_heat_capacity{});
	const auto departure = conducted(solved, solved.top.held + heat / solved.top.capacity);
	for (std::size_t layer = 0; layer < soil_layers; ++layer) {
		soil.temperature[layer] = solved.reference + departure[layer];
	}
}

auto gse::weather::balance_surface(column_base& base, const std::span<const coupled_tile> coupled, const skin_forcing& forcing, const model_constants& constants) -> surface_balance {
	ground_state& ground = base.ground;
	const time_t<double> step = forcing.step;
	surface_balance out;
	std::inplace_vector<tile_heating, tile_kinds> heated;
	surface_tiles solved;

	for (const coupled_tile& each : coupled) {
		const surface_tile& tile = each.tile;
		skin_inputs inputs{
			.absorbed = forcing.light.sunlight * (1.0 - tile.albedo) + forcing.light.longwave - band_emission(tile.skin, 1.0),
			.skin = tile.skin,
			.emission_slope = emission_slope(tile.skin),
			.heat_exchange = each.exchange.heat,
			.vapour_exchange = each.exchange.vapour,
			.supplies = supplies_of(tile.wetness, each.exchange.vapour, forcing.density, forcing.light.sunlight, constants.vegetation),
			.surface = tile.surface,
			.latent_heat = latent_heat_of_vaporisation() - tile.drawn_enthalpy,
			.air_energy = forcing.air_energy,
			.air_vapour = forcing.air_vapour,
			.air_capacity = forcing.air_capacity,
			.ground = respond(ground, tile.kind, constants, step),
			.surface_pressure = forcing.surface_pressure,
			.air = forcing.air,
			.step = step,
		};
		skin_balance balance = balance_skin(inputs);
		if (std::optional<ground_response> recast_response = recast(ground, inputs.ground, balance.ground, constants, step)) {
			inputs.ground = std::move(*recast_response);
			balance = balance_skin(inputs);
		}
		heated.push_back({
			.cover = tile.cover,
			.response = inputs.ground,
			.flux = balance.ground,
		});
		out.tiles.push_back(balance);

		surface_tile settled = tile;
		settled.skin = balance.skin;
		solved.push_back(settled);

		skin_balance& cell = out.cell;
		cell.emitted += balance.emitted * tile.cover;
		cell.sensible += balance.sensible * tile.cover;
		cell.evaporation += balance.evaporation * tile.cover;
		cell.potential += balance.potential * tile.cover;
		cell.ground += (balance.ground - tile.drawn_enthalpy * balance.evaporation) * tile.cover;
	}
	out.cell.latent = latent_heat_of_vaporisation() * out.cell.evaporation;
	out.cell.skin = radiating_skin(solved);

	base.bare_skin = out.cell.skin;
	std::optional<std::size_t> bare_soil;
	for (std::size_t index = 0; index < solved.size(); ++index) {
		const surface_tile& tile = solved[index];
		if (tile.kind == tile_kind::bare) {
			base.bare_skin = tile.skin;
		}
		else {
			lying_pack(ground).skin = tile.skin;
		}
		if (tile.kind == tile_kind::bare && std::holds_alternative<soil_ground>(ground)) {
			bare_soil = index;
		}
		else {
			release_water(ground, tile, out.tiles[index].evaporation * step * tile.cover, constants, out);
		}
	}
	if (snow_of(ground) && std::ranges::none_of(solved, [](const surface_tile& tile) { return tile.kind == tile_kind::snow; })) {
		lying_pack(ground).skin = out.cell.skin;
	}

	std::optional<deposition> land;
	if (bare_soil) {
		const surface_tile& tile = solved[*bare_soil];
		const evaporated_from drawn = drawn_from(tile, out.tiles[*bare_soil], step);
		land = draw_from_land(std::get<soil_ground>(ground), drawn, tile.skin, constants);
		out.drawn.store += drawn.store;
		out.drawn.transpired += drawn.transpired;
		out.drawn.soil += drawn.soil;
	}
	out.shed += heat_tiles(ground, heated, constants, step);
	if (land) {
		land->frozen = settle_store(std::get<soil_ground>(ground), solved[*bare_soil].skin, constants);
		add_to(out.settled, *land);
	}
	return out;
}

auto gse::weather::drawn_from(const surface_tile& tile, const skin_balance& balance, const time_t<double> step) -> evaporated_from {
	evaporated_from drawn;
	if (balance.drawn.empty()) {
		drawn.store = balance.evaporation * step * tile.cover;
		return drawn;
	}
	for (std::size_t index = 0; index < balance.drawn.size(); ++index) {
		const mass_per_area amount = balance.drawn[index] * step * tile.cover;
		switch (tile.wetness[index].source) {
			case water_source::store:
				drawn.store += amount;
				break;
			case water_source::canopy:
				drawn.transpired += amount;
				break;
			case water_source::soil:
				drawn.soil += amount;
				break;
		}
	}
	return drawn;
}

auto gse::weather::release_water(ground_state& ground, const surface_tile& tile, const mass_per_area drawn, const model_constants& constants, surface_balance& out) -> void {
	if (tile.surface == skin_surface::frozen) {
		add_to(out.settled, {
			.deposited = deposited_as(-drawn, tile.skin),
		});
	}
	if (tile.kind == tile_kind::snow) {
		snowpack& pack = lying_pack(ground);
		pack.water -= drawn;
		pack.enthalpy -= tile.drawn_enthalpy * drawn;
		out.drawn.snow += drawn;
		return;
	}
	out.shed -= drawn;
	open_water_ground& water = std::get<open_water_ground>(ground);
	if (tile.surface == skin_surface::frozen) {
		water.ice->mass -= drawn;
		if (water.ice->mass <= mass_per_area{}) {
			out.shed += exchange_with_sea(water, {}, constants);
		}
	}
}

auto gse::weather::heat_ground(ground_state& ground, const irradiance_t<double> flux, const model_constants& constants, const time_t<double> step) -> mass_per_area {
	const double snowed = snow_cover_of(ground, constants.snow);
	std::inplace_vector<tile_heating, tile_kinds> heated;
	const auto heat = [&](const tile_kind kind, const double cover) {
		const ground_response response = respond(ground, kind, constants, step);
		heated.push_back({
			.cover = cover,
			.response = recast(ground, response, flux, constants, step).value_or(response),
			.flux = flux,
		});
	};
	if (snowed < 1.0) {
		heat(tile_kind::bare, 1.0 - snowed);
	}
	if (snowed > 0.0) {
		heat(tile_kind::snow, snowed);
	}
	return heat_tiles(ground, heated, constants, step);
}

auto gse::weather::exchange_with_sea(open_water_ground& water, const energy_per_area heat, const model_constants& constants) -> mass_per_area {
	const areal_heat_capacity slab = constants.open_water.heat_capacity * water.depth;
	const specific_energy fusion = latent_heat_of_fusion();

	energy_per_area remaining = heat;
	mass_per_area shed;
	if (water.ice) {
		if (const mass_per_area melted = heat / fusion; melted < water.ice->mass) {
			water.ice->mass -= melted;
			return shed;
		}
		remaining -= fusion * water.ice->mass;
		if (const std::optional<snowpack>& lying = water.ice->snow) {
			remaining += lying->enthalpy;
			shed = lying->water;
		}
		water.ice.reset();
	}
	water.temperature += remaining / slab;

	const temperature_t<double> freezing = constants.sea_ice.freezing_point;
	if (water.temperature < freezing) {
		water.ice.emplace();
		water.ice->mass = slab * (freezing - water.temperature) / fusion;
		water.temperature = freezing;
	}
	return shed;
}

auto gse::weather::settle_water(soil_ground& soil, const mass_per_area arriving, const model_constants& constants, const time_t<double> step) -> mass_per_area {
	const soil_constants& rules = constants.soil;
	const std::array<length_t<double>, soil_layers> thickness = soil_thickness(rules);
	const density_t<double> water = liquid_water_density();
	const mass_per_area infiltrated = std::min(arriving, most_infiltration(soil, rules) * step);

	std::array<double, soil_layers> moisture;
	std::array<mass_per_area, soil_layers> capacity;
	std::array<double, soil_layers> frozen;
	for (std::size_t layer = 0; layer < soil_layers; ++layer) {
		moisture[layer] = moisture_of(soil.water[layer], thickness[layer]);
		capacity[layer] = water * thickness[layer];
		frozen[layer] = frozen_share(soil.temperature[layer], rules);
	}

	std::array<mass_per_area, soil_layers> drained;
	std::array<mass_per_area, soil_layers> exchanged{};
	for (std::size_t layer = 0; layer < soil_layers; ++layer) {
		const double locked = layer + 1 < soil_layers ? std::min(frozen[layer], frozen[layer + 1]) : frozen[layer];
		const velocity_t<double> conductivity = conductivity_of(moisture[layer], rules) * (1.0 - locked) + conductivity_of(std::min(moisture[layer], rules.wilting_point), rules) * locked;
		drained[layer] = water * conductivity * step;
		if (layer > 0) {
			const double shared = std::min(frozen[layer - 1], frozen[layer]);
			const auto diffusivity = std::max(diffusivity_of(moisture[layer - 1], rules), diffusivity_of(moisture[layer], rules)) * (1.0 - shared) + diffusivity_of(rules.wilting_point, rules) * shared;
			exchanged[layer] = water * diffusivity * step / ((thickness[layer - 1] + thickness[layer]) * 0.5);
		}
	}
	for (std::size_t layer = 0; layer < soil_layers; ++layer) {
		const mass_per_area arrived = layer > 0 ? drained[layer - 1] : mass_per_area{};
		moisture[layer] += (arrived - drained[layer]) / capacity[layer];
	}

	std::array<double, soil_layers> intercept;
	std::array<double, soil_layers> slope;
	const auto top = eliminate_toward_boundary<double, mass_per_area>(capacity, exchanged, moisture, intercept, slope, mass_per_area{});
	substitute_from_boundary<double>(top.held + infiltrated / top.capacity, intercept, slope, moisture);
	for (std::size_t layer = 0; layer < soil_layers; ++layer) {
		soil.water[layer] = capacity[layer] * moisture[layer];
	}
	return arriving - infiltrated + drained.back();
}

auto gse::weather::spill_surface(soil_ground& soil, const model_constants& constants) -> mass_per_area {
	surface_water& store = soil.surface;
	const mass_per_area spilled = std::clamp(store.liquid + store.ice - interception_capacity(constants), mass_per_area{}, store.liquid);
	store.liquid -= spilled;
	return spilled;
}

auto gse::weather::accumulate(snowpack& pack, const mass_per_area fresh, const mass_per_area liquid, const snow_constants& constants) -> mass_per_area {
	if (fresh > mass_per_area{}) {
		pack.density = (pack.water + fresh) / (pack.water / pack.density + fresh / constants.fresh_density);
	}
	pack.water += fresh + liquid;
	pack.enthalpy -= latent_heat_of_fusion() * fresh;
	return drain_snow(pack, constants);
}

auto gse::weather::melts_out(const snowpack& pack, const snow_constants& constants) -> bool {
	return frozen_of(pack) <= mass_per_area{} || (phase_of(pack) == pack_phase::ripe && pack.water < constants.melted_out);
}

auto gse::weather::drain_snow(snowpack& pack, const snow_constants& constants) -> mass_per_area {
	const double loose = std::max(constants.holding_density - pack.density, density_t<double>{}) / constants.holding_density;
	const mass_per_area held = pack.water * (constants.least_held_liquid + (constants.most_held_liquid - constants.least_held_liquid) * loose);
	const mass_per_area drained = std::max(pack.water - frozen_of(pack) - held, mass_per_area{});
	pack.water -= drained;
	return drained;
}

auto gse::weather::age_snow(snowpack& pack, const mass_per_area fresh, const snow_constants& constants, const time_t<double> step) -> void {
	const double days_passed = step / constants.ageing_time;
	const double relaxed = std::exp(-constants.relaxation * days_passed);
	if (temperature_of(pack, constants) >= melting_point() - constants.melting_margin) {
		pack.albedo = constants.aged_albedo + (pack.albedo - constants.aged_albedo) * relaxed;
	}
	else {
		pack.albedo = std::max(pack.albedo - constants.dry_ageing * days_passed, constants.aged_albedo);
	}
	pack.albedo += (constants.fresh_albedo - pack.albedo) * std::min(fresh / constants.renewing_fall, 1.0);
	pack.density = constants.settled_density + (pack.density - constants.settled_density) * relaxed;
}

auto gse::weather::top_soil_capacity(const soil_constants& constants) -> areal_heat_capacity {
	return constants.heat_capacity * constants.top_layer;
}

auto gse::weather::settle_deposit(soil_ground& soil, const evaporated_from& drawn, const temperature_t<double> skin, const model_constants& constants) -> deposition {
	deposition settled = draw_from_land(soil, drawn, skin, constants);
	settled.frozen = settle_store(soil, skin, constants);
	return settled;
}

auto gse::weather::draw_from_land(soil_ground& soil, const evaporated_from& drawn, const temperature_t<double> skin, const model_constants& constants) -> deposition {
	surface_water& store = soil.surface;
	const areal_heat_capacity top = top_soil_capacity(constants.soil);
	const specific_energy fusion = latent_heat_of_fusion();
	draw_roots(soil, drawn.transpired, constants);
	soil.water.front() -= drawn.soil;
	deposition settled;
	if (drawn.store < mass_per_area{}) {
		settled.deposited = deposited_as(-drawn.store, skin);
		store.liquid += settled.deposited.dew;
		store.ice += settled.deposited.frost;
		soil.temperature[0] += fusion * settled.deposited.frost / top;
	}
	else {
		const mass_per_area from_liquid = std::min(drawn.store, store.liquid);
		const mass_per_area from_ice = std::min(drawn.store - from_liquid, store.ice);
		store.liquid -= from_liquid;
		store.ice -= from_ice;
		soil.temperature[0] -= fusion * from_ice / top;
		settled.drawn = from_liquid + from_ice;
	}
	return settled;
}

auto gse::weather::settle_store(soil_ground& soil, const temperature_t<double> skin, const model_constants& constants) -> mass_per_area {
	const mass_per_area frozen = change_surface_phase(soil, skin, constants);
	soil.water.front() += spill_surface(soil, constants);
	return frozen;
}

auto gse::weather::deposited_as(const mass_per_area condensed, const temperature_t<double> skin) -> surface_deposit {
	if (condensed <= mass_per_area{}) {
		return {};
	}
	if (skin < melting_point()) {
		return {
			.frost = condensed,
		};
	}
	return {
		.dew = condensed,
	};
}

auto gse::weather::add_to(deposition& into, const deposition& settled) -> void {
	into.deposited.dew += settled.deposited.dew;
	into.deposited.frost += settled.deposited.frost;
	into.drawn += settled.drawn;
	into.frozen += settled.frozen;
}

auto gse::weather::change_surface_phase(soil_ground& soil, const temperature_t<double> skin, const model_constants& constants) -> mass_per_area {
	surface_water& store = soil.surface;
	const areal_heat_capacity top = top_soil_capacity(constants.soil);
	const specific_energy fusion = latent_heat_of_fusion();
	const temperature_difference_t<double> above_melting = soil.temperature[0] - melting_point();

	if (skin < melting_point() && above_melting < temperature_difference_t<double>{}) {
		const mass_per_area frozen = std::min(store.liquid, top * -above_melting / fusion);
		store.liquid -= frozen;
		store.ice += frozen;
		soil.temperature[0] += fusion * frozen / top;
		return frozen;
	}
	if (skin >= melting_point() && above_melting > temperature_difference_t<double>{}) {
		const mass_per_area melted = std::min(store.ice, top * above_melting / fusion);
		store.ice -= melted;
		store.liquid += melted;
		soil.temperature[0] -= fusion * melted / top;
		return -melted;
	}
	return {};
}

auto gse::weather::receive_precipitation(soil_ground& soil, const ground_precipitation& fallen, const model_constants& constants, const time_t<double> step) -> mass_per_area {
	const snow_constants& rules = constants.snow;
	const mass_per_area fresh = ice_of(fallen);
	const mass_per_area liquid = total_of(fallen) - fresh;
	if (!soil.snow && fresh <= mass_per_area{}) {
		soil.surface.liquid += liquid;
		return settle_water(soil, spill_surface(soil, constants), constants, step);
	}

	if (!soil.snow) {
		soil.snow = snowpack{
			.water = soil.surface.liquid + soil.surface.ice,
			.enthalpy = -latent_heat_of_fusion() * soil.surface.ice,
			.density = rules.fresh_density,
			.albedo = rules.fresh_albedo,
		};
		soil.snow->skin = temperature_of(*soil.snow, rules);
		soil.surface = {};
	}
	snowpack& pack = *soil.snow;
	const mass_per_area drained = accumulate(pack, fresh, liquid, rules);
	if (melts_out(pack, rules)) {
		soil.surface.liquid += drained + pack.water;
		soil.temperature[0] += pack.enthalpy / top_soil_capacity(constants.soil);
		soil.snow.reset();
		return settle_water(soil, spill_surface(soil, constants), constants, step);
	}

	age_snow(pack, fresh, rules, step);
	return settle_water(soil, drained, constants, step);
}

auto gse::weather::receive_precipitation(open_water_ground& water, const ground_precipitation& fallen, const model_constants& constants, const time_t<double> step) -> mass_per_area {
	const snow_constants& rules = constants.snow;
	const auto lying_water = [&] {
		const std::optional<snowpack> lying = water.ice.and_then(&sea_ice::snow);
		return lying.transform(&snowpack::water).value_or(mass_per_area{});
	};
	const mass_per_area held = lying_water();
	const mass_per_area fresh = ice_of(fallen);
	const mass_per_area liquid = total_of(fallen) - fresh;

	if (!water.ice) {
		exchange_with_sea(water, -latent_heat_of_fusion() * fresh, constants);
	}
	else if (water.ice->snow || fresh > mass_per_area{}) {
		std::optional<snowpack>& lying = water.ice->snow;
		if (!lying) {
			lying = snowpack{
				.density = rules.fresh_density,
				.albedo = rules.fresh_albedo,
			};
			lying->skin = temperature_of(*lying, rules);
		}
		accumulate(*lying, fresh, liquid, rules);
		if (melts_out(*lying, rules)) {
			const energy_per_area warmth = lying->enthalpy;
			lying.reset();
			exchange_with_sea(water, warmth, constants);
		}
		else {
			age_snow(*lying, fresh, rules, step);
		}
	}

	return held + total_of(fallen) - lying_water();
}

auto gse::weather::receive_precipitation(ground_state& ground, const ground_precipitation& fallen, const model_constants& constants, const time_t<double> step) -> mass_per_area {
	trace::scope_guard _{ trace_id<"weather::column_ground">() };
	return std::visit([&](auto& kind) {
		return receive_precipitation(kind, fallen, constants, step);
	}, ground);
}

auto gse::weather::ground_heat(const soil_ground& soil, const model_constants& constants) -> energy_per_area {
	const std::array<length_t<double>, soil_layers> thickness = soil_thickness(constants.soil);

	energy_per_area heat = soil.snow.transform(&snowpack::enthalpy).value_or(energy_per_area{}) - latent_heat_of_fusion() * soil.surface.ice;
	for (std::size_t layer = 0; layer < soil_layers; ++layer) {
		heat += constants.soil.heat_capacity * thickness[layer] * soil.temperature[layer];
	}
	return heat;
}

auto gse::weather::ground_heat(const open_water_ground& water, const model_constants& constants) -> energy_per_area {
	const energy_per_area slab = constants.open_water.heat_capacity * water.depth * water.temperature;
	if (!water.ice) {
		return slab;
	}
	return slab - latent_heat_of_fusion() * water.ice->mass + water.ice->snow.transform(&snowpack::enthalpy).value_or(energy_per_area{});
}

auto gse::weather::ground_heat(const ground_state& ground, const model_constants& constants) -> energy_per_area {
	return std::visit([&](const auto& kind) {
		return ground_heat(kind, constants);
	}, ground);
}

auto gse::weather::ground_water(const ground_state& ground) -> mass_per_area {
	const std::optional<snowpack> lying = snow_of(ground);
	const mass_per_area lying_water = lying.transform(&snowpack::water).value_or(mass_per_area{});
	if (const soil_ground* soil = std::get_if<soil_ground>(&ground)) {
		return lying_water + soil_water_of(*soil) + soil->surface.liquid + soil->surface.ice;
	}
	return lying_water;
}

auto gse::weather::set_ground_temperature(ground_state& ground, const temperature_t<double> temperature) -> void {
	if (soil_ground* soil = std::get_if<soil_ground>(&ground)) {
		soil->temperature.fill(temperature);
		return;
	}
	std::get<open_water_ground>(ground).temperature = temperature;
}

auto gse::weather::holds_finite_values(const snowpack& pack) -> bool {
	return isfinite(pack.water) && isfinite(pack.enthalpy) && isfinite(pack.density) && std::isfinite(pack.albedo) && isfinite(pack.skin);
}

auto gse::weather::holds_finite_values(const ground_state& ground) -> bool {
	const std::optional<snowpack> lying = snow_of(ground);
	const bool snow_finite = !lying || holds_finite_values(*lying);
	if (const soil_ground* soil = std::get_if<soil_ground>(&ground)) {
		const bool water_finite = std::ranges::all_of(soil->water, [](const mass_per_area water) {
			return isfinite(water);
		});
		return snow_finite && water_finite && isfinite(soil->surface.liquid) && isfinite(soil->surface.ice) && std::ranges::all_of(soil->temperature, [](const temperature_t<double> temperature) {
			return isfinite(temperature);
		});
	}
	const open_water_ground& water = std::get<open_water_ground>(ground);
	return snow_finite && isfinite(water.temperature) && (!water.ice || isfinite(water.ice->mass));
}

auto gse::weather::balance_skin_at(const skin_inputs& inputs, const double wetness, const mass_flux supplied) -> skin_balance {
	const specific_energy latent_heat = inputs.latent_heat;
	const double share = vapour_share(inputs.air);
	const specific_heat_capacity_t<double> heat = inputs.air.specific_heat;

	const mass_flux heat_rate = inputs.heat_exchange / (1.0 + inputs.heat_exchange * inputs.step / inputs.air_capacity);
	const mass_flux vapour_rate = inputs.vapour_exchange * wetness / (1.0 + inputs.vapour_exchange * wetness * inputs.step / inputs.air_capacity);
	const double air_vapour = inputs.air_vapour + supplied * inputs.step / inputs.air_capacity;
	const bool frozen = inputs.surface == skin_surface::frozen;
	const skin_curve curve = skin_curve_of(inputs.surface, inputs.skin, inputs.surface_pressure);
	const temperature_t<double> start = curve.start;
	const double saturation = saturation_of(curve, start, inputs.surface_pressure, share);
	const humidity_per_kelvin saturation_slope = saturation_slope_of(curve, inputs.surface_pressure, share);
	const double reach = (start - kelvins(0.0)) / (inputs.skin - kelvins(0.0));
	const heat_transfer start_slope = inputs.emission_slope * (reach * reach * reach);
	const irradiance_t<double> start_emission = inputs.emission_slope * (inputs.skin - kelvins(0.0)) * ((reach * reach * reach * reach - 1.0) / 4.0);

	const irradiance_t<double> unmet = inputs.absorbed - start_emission - heat_rate * (heat * start - inputs.air_energy) - latent_heat * vapour_rate * (saturation - air_vapour) - latent_heat * supplied - inputs.ground.conductance * (start - inputs.ground.anchor);
	const heat_transfer stiffness = start_slope + heat_rate * heat + latent_heat * vapour_rate * saturation_slope + inputs.ground.conductance;
	const temperature_difference_t<double> balanced = unmet / stiffness;
	const temperature_difference_t<double> change = frozen ? std::min(balanced, melting_point() - start) : balanced;

	const temperature_t<double> skin = start + change;
	const double reached = saturation_of(curve, skin, inputs.surface_pressure, share);
	const mass_flux evaporation = vapour_rate * (reached - air_vapour) + supplied;
	const irradiance_t<double> sensible = heat_rate * (heat * skin - inputs.air_energy);
	const irradiance_t<double> latent = latent_heat * evaporation;
	const irradiance_t<double> emitted = start_emission + start_slope * (skin - start);
	return {
		.skin = skin,
		.emitted = emitted,
		.sensible = sensible,
		.latent = latent,
		.ground = inputs.absorbed - emitted - sensible - latent,
		.evaporation = evaporation,
	};
}

auto gse::weather::balance_skin(const skin_inputs& inputs) -> skin_balance {
	skin_balance unlimited = balance_skin_at(inputs, 1.0, {});
	unlimited.potential = unlimited.evaporation;
	if (unlimited.evaporation <= mass_flux{}) {
		return unlimited;
	}
	std::inplace_vector<water_draw, water_sources> draws;
	for (const water_supply& supply : inputs.supplies) {
		draws.push_back({ .supply = supply });
	}
	double drawing = share_of(inputs.supplies);
	mass_flux supplied;
	skin_balance balance = balance_skin_at(inputs, drawing, supplied);
	for (;;) {
		const mass_flux drawn = balance.evaporation - supplied;
		bool emptied = false;
		for (water_draw& draw : draws) {
			const std::optional<mass_per_area>& held = draw.supply.held;
			if (held && !draw.emptied && drawn * inputs.step * draw.supply.share > *held * drawing) {
				draw.emptied = true;
				emptied = true;
			}
		}
		if (!emptied) {
			break;
		}
		drawing = 0.0;
		supplied = {};
		for (const water_draw& draw : draws) {
			if (draw.emptied) {
				supplied += *draw.supply.held / inputs.step;
			}
			else {
				drawing += draw.supply.share;
			}
		}
		balance = balance_skin_at(inputs, drawing, supplied);
	}
	const mass_flux drawn = balance.evaporation - supplied;
	for (const water_draw& draw : draws) {
		if (draw.emptied) {
			balance.drawn.push_back(*draw.supply.held / inputs.step);
		}
		else {
			balance.drawn.push_back(drawing > 0.0 ? drawn * (draw.supply.share / drawing) : mass_flux{});
		}
	}
	balance.potential = unlimited.potential;
	return balance;
}

auto gse::weather::skin_curve_of(const skin_surface surface, const temperature_t<double> skin, const pressure_t<double> surface_pressure) -> skin_curve {
	if (surface == skin_surface::frozen) {
		return {
			.start = std::min(skin, melting_point()),
			.over_ice = true,
		};
	}
	const temperature_t<double> start = below_boiling(skin, surface_pressure);
	return {
		.start = start,
		.over_ice = surface == skin_surface::soil && start < melting_point(),
	};
}

auto gse::weather::saturation_of(const skin_curve& curve, const temperature_t<double> skin, const pressure_t<double> surface_pressure, const double vapour_share) -> double {
	return curve.over_ice ? saturation_specific_humidity_over_ice(skin, surface_pressure, vapour_share) : saturation_specific_humidity(skin, surface_pressure, vapour_share);
}

auto gse::weather::saturation_slope_of(const skin_curve& curve, const pressure_t<double> surface_pressure, const double vapour_share) -> humidity_per_kelvin {
	return curve.over_ice ? saturation_specific_humidity_slope_over_ice(curve.start, surface_pressure, vapour_share) : saturation_specific_humidity_slope(curve.start, surface_pressure, vapour_share);
}
