module gse.weather:benchmarks_impl;

import gse.core;
import gse.diag;
import gse.log;
import gse.math;
import gse.meta;
import std;

import :benchmarks;
import :column;
import :convection;
import :dynamics;
import :global_physics;
import :large_scale;
import :radiation;
import :star_system;
import :surface;
import :thermodynamics;
import :transport;

auto gse::weather::benchmark_world(const benchmark& test, const global_world& planet) -> global_world {
	global_world world = planet;
	if (std::holds_alternative<resting_mountain>(test) || std::holds_alternative<resting_air>(test)) {
		world.rotation = {};
	}
	return world;
}

auto gse::weather::start_benchmark(const benchmark& test, global_model& model, const planetary_system& system, const row_schedule schedule) -> global_forcing {
	if (const held_suarez* forced = std::get_if<held_suarez>(&test)) {
		start_held_suarez(*forced, model);
		return *forced;
	}
	if (const resting_mountain* resting = std::get_if<resting_mountain>(&test)) {
		start_resting_mountain(*resting, model);
		return *resting;
	}
	if (const resting_air* resting = std::get_if<resting_air>(&test)) {
		rest_over_heights(*resting, model);
		return *resting;
	}
	if (const ape_control* control = std::get_if<ape_control>(&test)) {
		return start_ape_control(*control, model, system, schedule);
	}
	return start_moist_planet(std::get<moist_planet>(test), model, system, schedule);
}

auto gse::weather::mean_top_sunlight(const planetary_system& system, const sphere_grid& grid, const row_schedule schedule) -> std::vector<irradiance_t<double>> {
	const time_t<double> year = year_of(system);
	const auto samples = static_cast<std::size_t>(std::ceil(year / sunlight_sample_step(system)));
	const time_t<double> spacing = year / static_cast<double>(samples);

	std::vector<std::inplace_vector<star_sight, star_capacity>> sights;
	sights.reserve(samples);
	for (std::size_t sample = 0; sample < samples; ++sample) {
		sights.push_back(star_sights(system, spacing * (static_cast<double>(sample) + 0.5)));
	}

	const std::size_t sampled_columns = solar_days_per_year(system) >= least_solar_days_for_zonal_sunlight ? 1 : grid.columns;
	std::vector<irradiance_t<double>> mean(grid.rows * grid.columns);
	for_each_row(
		grid.rows,
		schedule,
		[&](const std::size_t row) {
			for (std::size_t column = 0; column < sampled_columns; ++column) {
				const site_location location{
					.latitude = grid.cell_latitude[row],
					.longitude = cell_longitude(grid, column),
				};
				irradiance_t<double> arriving;
				for (std::size_t sample = 0; sample < samples; ++sample) {
					for (const star_light& light : starlight_at(system, sights[sample], location, spacing * static_cast<double>(sample), spacing)) {
						arriving += light.normal_irradiance * light.zenith_cosine;
					}
				}
				mean[cell_at(grid, row, column)] = arriving / static_cast<double>(samples);
			}
			for (std::size_t column = sampled_columns; column < grid.columns; ++column) {
				mean[cell_at(grid, row, column)] = mean[cell_at(grid, row, 0)];
			}
		}
	);
	return mean;
}

auto gse::weather::force_benchmark(global_forcing& forcing, global_model& model, const time_t<double> from, const time_t<double> step, const row_schedule schedule) -> void {
	if (const held_suarez* forced = std::get_if<held_suarez>(&forcing)) {
		force_held_suarez(*forced, model, step, schedule);
	}
	else if (moist_physics* physics = std::get_if<moist_physics>(&forcing)) {
		step_moist_physics(*physics, model, from, step, schedule);
	}
}

auto gse::weather::sunlight_sample_step(const planetary_system& system) -> time_t<double> {
	return std::min(
		system.rotation.rotation_period / sunlight_samples_per_turn,
		year_of(system) / least_sunlight_samples_per_year
	);
}

auto gse::weather::solar_days_per_year(const planetary_system& system) -> double {
	return std::abs(year_of(system) / system.rotation.rotation_period - 1.0);
}

auto gse::weather::start_sea_temperature(const moist_planet& test, const irradiance_t<double> sunlight, const irradiance_t<double> brightest) -> temperature_t<double> {
	const temperature_t<double> radiative = kelvins(0.0) + (test.start_temperature - kelvins(0.0)) * std::pow(
		sunlight / brightest,
		0.25
	);
	return std::max(radiative, melting_point());
}

auto gse::weather::open_sea_base(const temperature_t<double> temperature, const length_t<double> depth) -> column_base {
	return {
		.bare_skin = temperature,
		.screen_temperature = temperature,
		.ground = open_water_ground{ .temperature = temperature, .depth = depth },
	};
}

auto gse::weather::land_base(const temperature_t<double> temperature, const soil_constants& soil) -> column_base {
	column_base base{
		.bare_skin = temperature,
		.screen_temperature = temperature,
		.ground = starting_soil(soil),
	};
	set_ground_temperature(base.ground, temperature);
	return base;
}

auto gse::weather::land_ice_base(const temperature_t<double> temperature, const model_constants& constants) -> column_base {
	const temperature_t<double> frozen = std::min(temperature, melting_point());
	const mass_per_area water = constants.surface.land_ice_snow;
	soil_ground soil = starting_soil(constants.soil);
	soil.temperature.fill(frozen);
	snowpack pack{
		.water = water,
		.enthalpy = -latent_heat_of_fusion() * water,
		.density = constants.snow.settled_density,
		.albedo = constants.snow.fresh_albedo,
		.skin = frozen,
	};
	pack.enthalpy += pack_capacity(pack, constants.snow) * (frozen - melting_point());
	soil.snow = pack;
	return { .bare_skin = frozen, .screen_temperature = frozen, .ground = std::move(soil) };
}

auto gse::weather::sea_level_share(const length_t<double> height, const temperature_t<double> temperature, const column_world& world) -> double {
	return std::exp(-(world.gravity * height) / (world.air.specific_gas_constant * temperature));
}

auto gse::weather::lay_surface_pressure(global_model& model, const std::span<const temperature_t<double>> seas, const column_world& world, const pressure_t<double> mean) -> void {
	const sphere_grid& grid = model.grid;
	std::vector<double> shares(seas.size());
	area_t<double> whole;
	area_t<double> weighted;
	for (std::size_t row = 0; row < grid.rows; ++row) {
		for (std::size_t column = 0; column < grid.columns; ++column) {
			const std::size_t cell = cell_at(grid, row, column);
			shares[cell] = sea_level_share(model.surface_height[cell], seas[cell], world);
			whole += grid.cell_area[row];
			weighted += grid.cell_area[row] * shares[cell];
		}
	}
	const pressure_t<double> sea_level = mean * (whole / weighted);
	for (std::size_t cell = 0; cell < shares.size(); ++cell) {
		model.state.surface_pressure[cell] = sea_level * shares[cell];
	}
}

auto gse::weather::disturbance_share(const std::uint64_t seed, const std::size_t at) -> double {
	const std::uint64_t mixed = hash_combine(
		0,
		seed + 0x9E3779B97F4A7C15ull * static_cast<std::uint64_t>(at)
	);
	return static_cast<double>(mixed >> 11) * 0x1.0p-52 - 1.0;
}

auto gse::weather::ring_mountain_height(const resting_mountain& test, const angle_t<double> latitude, const angle_t<double> longitude) -> length_t<double> {
	const double cosine = sin(test.centre.latitude) * sin(latitude) + cos(test.centre.latitude) * cos(latitude) * cos(
		longitude - test.centre.longitude
	);
	const angle_t<double> distance = radians(std::acos(std::clamp(cosine, -1.0, 1.0)));
	if (distance >= test.reach) {
		return {};
	}
	const double ring = std::cos(std::numbers::pi * (distance / test.ring_width));
	return test.peak * 0.5 * (1.0 + std::cos(std::numbers::pi * (distance / test.reach))) * ring * ring;
}

auto gse::weather::start_held_suarez(const held_suarez& test, global_model& model) -> void {
	global_state& state = model.state;
	std::ranges::fill(model.surface_height, length_t<double>{});
	std::ranges::fill(state.surface_pressure, test.reference_pressure);
	for (std::size_t at = 0; at < state.temperature.size(); ++at) {
		state.temperature[at] = test.start_temperature + test.start_disturbance * disturbance_share(
			test.seed,
			at
		);
	}
	std::ranges::fill(state.east, velocity_t<double>{});
	std::ranges::fill(state.north, velocity_t<double>{});
}

auto gse::weather::start_resting_mountain(const resting_mountain& test, global_model& model) -> void {
	const sphere_grid& grid = model.grid;
	for (std::size_t row = 0; row < grid.rows; ++row) {
		for (std::size_t column = 0; column < grid.columns; ++column) {
			model.surface_height[cell_at(grid, row, column)] = ring_mountain_height(
				test,
				grid.cell_latitude[row],
				cell_longitude(grid, column)
			);
		}
	}
	rest_over_heights(test.rest, model);
}

auto gse::weather::rest_over_heights(const resting_air& rest, global_model& model) -> void {
	const sphere_grid& grid = model.grid;
	global_state& state = model.state;
	const double exponent = model.world.gravity / (model.world.air.specific_gas_constant * rest.lapse_rate);

	for (std::size_t row = 0; row < grid.rows; ++row) {
		for (std::size_t column = 0; column < grid.columns; ++column) {
			const std::size_t cell = cell_at(grid, row, column);
			const pressure_t<double> surface = rest.reference_pressure * std::pow(
				1.0 - rest.lapse_rate * model.surface_height[cell] / rest.surface_temperature,
				exponent
			);
			state.surface_pressure[cell] = surface;
			for (std::size_t layer = 0; layer < grid.layers; ++layer) {
				const pressure_t<double> pressure = surface * grid.levels.layer_share[layer];
				state.temperature[cell_level_at(grid, layer, row, column)] = rest.surface_temperature * std::pow(
					pressure / rest.reference_pressure,
					1.0 / exponent
				);
			}
		}
	}
	std::ranges::fill(state.east, velocity_t<double>{});
	std::ranges::fill(state.north, velocity_t<double>{});
}

auto gse::weather::settle_moist_planet(const moist_planet& test, global_model& model, const planetary_system& system) -> void {
	global_state& state = model.state;
	std::ranges::fill(state.surface_pressure, mean_surface_pressure(system));
	for (std::size_t at = 0; at < state.temperature.size(); ++at) {
		state.temperature[at] = test.start_temperature + test.start_disturbance * disturbance_share(
			test.seed,
			at
		);
	}
	std::ranges::fill(state.east, velocity_t<double>{});
	std::ranges::fill(state.north, velocity_t<double>{});
}

auto gse::weather::start_moist_planet(const moist_planet& test, global_model& model, const planetary_system& system, const row_schedule schedule) -> moist_physics {
	const sphere_grid& grid = model.grid;
	const column_world world = column_world_of(system);
	const model_constants constants{};
	const temperature_t<double> cap = gray_skin_temperature(system, constants.open_water.albedo);
	const length_t<double> depth = system.ocean.surface_layer_depth;
	const std::vector<irradiance_t<double>> sunlight = mean_top_sunlight(system, grid, schedule);
	const auto [faintest, brightest] = std::ranges::minmax(sunlight);
	const std::vector<cell_surface> cells = cell_surfaces_of(
		grid,
		model.world.surface,
		constants.surface
	);
	settle_moist_planet(test, model, system);
	const std::vector<temperature_t<double>> seas = sunlight | std::views::transform(
		[&](const irradiance_t<double> arriving) {
			return start_sea_temperature(test, arriving, brightest);
		}
	) | std::ranges::to<std::vector>();
	lay_surface_pressure(model, seas, world, mean_surface_pressure(system));

	water_shares water = make_water_shares(grid);
	std::vector<column_base> bases(grid.rows * grid.columns);
	for_each_row(
		grid.rows,
		schedule,
		[&](const std::size_t row) {
			for (std::size_t column = 0; column < grid.columns; ++column) {
				const std::size_t cell = cell_at(grid, row, column);
				const temperature_t<double> sea = seas[cell];
				const temperature_t<double> surface = lay_moist_adiabat(
					model,
					water,
					world,
					test,
					sea,
					cap,
					row,
					column
				);
				switch (cells[cell].ground) {
					case cell_ground::sea:
						bases[cell] = open_sea_base(sea, depth);
						break;
					case cell_ground::land:
						bases[cell] = land_base(surface, constants.soil);
						break;
					case cell_ground::land_ice:
						bases[cell] = land_ice_base(surface, constants);
						break;
				}
			}
		}
	);
	log::println(
		log::category::general,
		"weather: a planet year is {:.0f:s}; the moist planet starts at rest over a {:.1f:m} sea laid from each cell's mean sunlight over a planet year, {:.2f:K} under {:.2f:W/m^2} to {:.2f:K} under {:.2f:W/m^2}",
		year_of(system),
		depth,
		start_sea_temperature(test, faintest, brightest),
		faintest,
		start_sea_temperature(test, brightest, brightest),
		brightest
	);
	return moist_physics_of(
		system,
		model,
		std::move(water),
		std::move(bases),
		sea_motion::spreading
	);
}

auto gse::weather::control_sea_temperature(const ape_control& test, const angle_t<double> latitude) -> temperature_t<double> {
	if (abs(latitude) >= test.warm_reach) {
		return melting_point() + test.sea_offset;
	}
	const double shaped = sin(degrees(90.0) * (latitude / test.warm_reach));
	return melting_point() + test.sea_offset + test.peak_warmth * (1.0 - shaped * shaped);
}

auto gse::weather::gray_skin_temperature(const planetary_system& system, const double albedo) -> temperature_t<double> {
	irradiance_t<double> arriving;
	for (const star_sight& sight : star_sights(system, seconds(0.0))) {
		arriving += sight.normal_irradiance;
	}
	const irradiance_t<double> emitted = arriving * (1.0 - albedo) * 0.125;
	const temperature_t<double> reference = melting_point();
	return kelvins(0.0) + (reference - kelvins(0.0)) * std::pow(
		emitted / band_emission(reference, 1.0),
		0.25
	);
}

auto gse::weather::lay_moist_adiabat(global_model& model, water_shares& water, const column_world& world, const moist_planet& test, const temperature_t<double> sea, const temperature_t<double> cap, const std::size_t row, const std::size_t column) -> temperature_t<double> {
	const sphere_grid& grid = model.grid;
	global_state& state = model.state;
	const phase_range phases = model_constants{}.clouds.phases;
	const double share = vapour_share(world.air);
	const std::size_t cell = cell_at(grid, row, column);
	const pressure_t<double> surface = state.surface_pressure[cell];
	const pressure_t<double> sea_level = surface / sea_level_share(
		model.surface_height[cell],
		sea,
		world
	);
	const conserved_air held{
		.energy = world.air.specific_heat * sea,
		.water = saturation_over_mixed_phase(sea, sea_level, share, phases).humidity * test.humidity.surface,
	};
	std::vector<double>& vapour = share_of(water, water_kind::vapour);

	length_t<double> height;
	pressure_t<double> pressure_below = sea_level;
	temperature_t<double> below = sea;
	std::optional<parcel_neighbour> near;
	for (std::size_t layer = 0; layer < grid.layers; ++layer) {
		const double pressure_share = grid.levels.layer_share[layer];
		const pressure_t<double> pressure = surface * pressure_share;
		height += world.air.specific_gas_constant * below / world.gravity * std::log(
			pressure_below / pressure
		);
		temperature_t<double> lifted = cap;
		if (below > cap) {
			const plume_air parcel = settle_parcel(held, height, pressure, world, phases, near);
			near = parcel_neighbour{ .air = parcel, .pressure = pressure };
			lifted = std::max(parcel.temperature, cap);
		}
		const std::size_t at = cell_level_at(grid, layer, row, column);
		state.temperature[at] = lifted + test.start_disturbance * disturbance_share(test.seed, at);
		const double saturated = saturation_over_mixed_phase(lifted, pressure, share, phases).humidity;
		vapour[at] = std::max(
			saturated * relative_humidity_at(test.humidity, pressure_share),
			least_specific_humidity(test.humidity)
		);
		pressure_below = pressure;
		below = lifted;
	}
	return std::max(
		settle_parcel(held, model.surface_height[cell], surface, world, phases, std::nullopt).temperature,
		cap
	);
}

auto gse::weather::start_ape_control(const ape_control& test, global_model& model, const planetary_system& system, const row_schedule schedule) -> moist_physics {
	const sphere_grid& grid = model.grid;
	const column_world world = column_world_of(system);
	const temperature_t<double> cap = gray_skin_temperature(
		system,
		model_constants{}.open_water.albedo
	);
	settle_moist_planet(test.planet, model, system);

	water_shares water = make_water_shares(grid);
	std::vector<column_base> bases(grid.rows * grid.columns);
	for_each_row(
		grid.rows,
		schedule,
		[&](const std::size_t row) {
			const temperature_t<double> sea = control_sea_temperature(
				test,
				grid.cell_latitude[row]
			);
			for (std::size_t column = 0; column < grid.columns; ++column) {
				if (test.start == moist_start::moist_adiabat) {
					lay_moist_adiabat(model, water, world, test.planet, sea, cap, row, column);
				}
				bases[cell_at(grid, row, column)] = open_sea_base(sea, test.held_sea_depth);
			}
		}
	);
	return moist_physics_of(system, model, std::move(water), std::move(bases), sea_motion::held);
}

auto gse::weather::force_held_suarez(const held_suarez& test, global_model& model, const time_t<double> step, const row_schedule schedule) -> void {
	for_each_row(
		model.grid.rows,
		schedule,
		[&](const std::size_t row) {
			force_held_suarez_row(test, model, row, step);
		}
	);
}

auto gse::weather::boundary_lift(const held_suarez& test, const double share) -> double {
	return std::max(0.0, (share - test.boundary_share) / (1.0 - test.boundary_share));
}

auto gse::weather::force_held_suarez_row(const held_suarez& test, global_model& model, const std::size_t row, const time_t<double> step) -> void {
	trace::scope_guard _{ trace_id<"weather::held_suarez_forcing">() };
	const sphere_grid& grid = model.grid;
	global_state& state = model.state;
	const double heat_share = model.world.air.specific_gas_constant / model.world.air.specific_heat;
	const double free_relaxation = step / test.free_relaxation_time;
	const double surface_relaxation = step / test.surface_relaxation_time;
	const double friction = step / test.friction_time;

	const double sine = sin(grid.cell_latitude[row]);
	const double cosine = cos(grid.cell_latitude[row]);
	const double sine_squared = sine * sine;
	const double cosine_squared = cosine * cosine;
	for (std::size_t layer = 0; layer < grid.layers; ++layer) {
		const double share = grid.levels.layer_share[layer];
		const double relaxation = free_relaxation + (surface_relaxation - free_relaxation) * boundary_lift(test, share) * cosine_squared * cosine_squared;
		for (std::size_t column = 0; column < grid.columns; ++column) {
			const double ratio = state.surface_pressure[cell_at(grid, row, column)] * share / test.reference_pressure;
			const temperature_t<double> radiative = (test.equator_temperature - test.equator_to_pole * sine_squared - test.stratification * (std::log(ratio) * cosine_squared)) * std::pow(
				ratio,
				heat_share
			);
			const temperature_t<double> settled = std::max(test.coldest, radiative);
			temperature_t<double>& temperature = state.temperature[cell_level_at(grid, layer, row, column)];
			temperature = settled + (temperature - settled) / (1.0 + relaxation);
		}
	}

	if (row >= corner_rows(grid)) {
		return;
	}
	for (std::size_t layer = 0; layer < grid.layers; ++layer) {
		const double kept = 1.0 / (1.0 + friction * boundary_lift(
			test,
			grid.levels.layer_share[layer]
		));
		for (std::size_t column = 0; column < grid.columns; ++column) {
			const std::size_t at = corner_level_at(grid, layer, row, column);
			state.east[at] = state.east[at] * kept;
			state.north[at] = state.north[at] * kept;
		}
	}
}

auto gse::weather::probe_longwave(const column_world& world, const std::span<const longwave_probe_grid> grids) -> std::vector<longwave_probe_result> {
	const std::size_t model_bins = model_constants{}.radiation.longwave.bins;
	std::vector<longwave_probe_result> results;
	for (const longwave_profile& profile : longwave_probe_profiles(world)) {
		for (const longwave_probe_grid& grid : grids) {
			for (const std::size_t bins : { model_bins, longwave_probe_fine_bins }) {
				for (const longwave_absorbers absorbers : longwave_probe_absorbers) {
					results.push_back(radiate_probe(profile, grid, world, absorbers, bins));
				}
			}
		}
	}
	return results;
}

auto gse::weather::probe_shortwave(const column_world& world, const std::span<const longwave_probe_grid> grids) -> std::vector<shortwave_probe_result> {
	std::vector<shortwave_probe_result> results;
	for (const longwave_profile& profile : longwave_probe_profiles(world)) {
		for (const longwave_probe_grid& grid : grids) {
			for (const double cosine : shortwave_probe_cosines) {
				results.push_back(shine_probe(profile, grid, world, cosine));
			}
		}
	}
	return results;
}

auto gse::weather::longwave_probe_pressure() -> pressure_t<double> {
	return hectopascals(1000.0);
}

auto gse::weather::longwave_probe_cap() -> temperature_t<double> {
	return kelvins(200.0);
}

auto gse::weather::humid_level(const double share, const temperature_t<double> temperature, const column_world& world) -> large_scale_level {
	const saturation_point saturated = saturation_over_mixed_phase(
		temperature,
		longwave_probe_pressure() * share,
		vapour_share(world.air),
		model_constants{}.clouds.phases
	);
	return {
		.pressure_share = share,
		.temperature = temperature,
		.specific_humidity = saturated.humidity * longwave_probe_humidity,
	};
}

auto gse::weather::dried_upward(large_scale_state state) -> large_scale_state {
	for (std::size_t level = 1; level < state.levels.size(); ++level) {
		state.levels[level].specific_humidity = std::min(
			state.levels[level].specific_humidity,
			state.levels[level - 1].specific_humidity
		);
	}
	return state;
}

auto gse::weather::fine_share(const std::size_t level) -> double {
	return 1.0 - static_cast<double>(level) / static_cast<double>(longwave_probe_fine_levels);
}

auto gse::weather::moist_adiabat_profile(const std::string_view name, const temperature_t<double> surface, const column_world& world) -> longwave_profile {
	const phase_range phases = model_constants{}.clouds.phases;
	const temperature_t<double> cap = longwave_probe_cap();
	const conserved_air held{
		.energy = world.air.specific_heat * surface,
		.water = saturation_over_mixed_phase(surface, longwave_probe_pressure(), vapour_share(world.air), phases).humidity * longwave_probe_humidity,
	};
	large_scale_state state{ .surface_pressure = longwave_probe_pressure() };
	length_t<double> height;
	pressure_t<double> pressure_below = longwave_probe_pressure();
	temperature_t<double> below = surface;
	std::optional<parcel_neighbour> near;
	for (std::size_t level = 0; level < longwave_probe_fine_levels; ++level) {
		const double share = fine_share(level);
		const pressure_t<double> pressure = longwave_probe_pressure() * share;
		height += world.air.specific_gas_constant * below / world.gravity * std::log(
			pressure_below / pressure
		);
		temperature_t<double> lifted = cap;
		if (below > cap) {
			const plume_air parcel = settle_parcel(held, height, pressure, world, phases, near);
			near = parcel_neighbour{ .air = parcel, .pressure = pressure };
			lifted = std::max(parcel.temperature, cap);
		}
		state.levels.push_back(humid_level(share, lifted, world));
		pressure_below = pressure;
		below = lifted;
	}
	return { .name = name, .surface = surface, .state = dried_upward(std::move(state)) };
}

auto gse::weather::standard_humid_profile(const column_world& world) -> longwave_profile {
	const temperature_t<double> surface = kelvins(288.15);
	const temperature_t<double> stratosphere = kelvins(216.65);
	const temperature_t<double> absolute_zero = kelvins(0.0);
	large_scale_state state{ .surface_pressure = longwave_probe_pressure() };
	for (std::size_t level = 0; level < longwave_probe_fine_levels; ++level) {
		const double share = fine_share(level);
		const temperature_t<double> lapsed = absolute_zero + (surface - absolute_zero) * std::pow(share, 0.19);
		state.levels.push_back(humid_level(share, std::max(lapsed, stratosphere), world));
	}
	return { .name = "standard", .surface = surface, .state = dried_upward(std::move(state)) };
}

auto gse::weather::polar_winter_profile(const column_world& world) -> longwave_profile {
	const temperature_t<double> surface = kelvins(240.0);
	const temperature_t<double> inversion_top = kelvins(252.0);
	const temperature_t<double> stratosphere = kelvins(210.0);
	const temperature_t<double> absolute_zero = kelvins(0.0);
	const double inversion_share = 0.85;
	large_scale_state state{ .surface_pressure = longwave_probe_pressure() };
	for (std::size_t level = 0; level < longwave_probe_fine_levels; ++level) {
		const double share = fine_share(level);
		const temperature_t<double> temperature = share >= inversion_share ? surface + (inversion_top - surface) * (std::log(share) / std::log(inversion_share)) : std::max(absolute_zero + (inversion_top - absolute_zero) * std::pow(share / inversion_share, 0.19), stratosphere);
		state.levels.push_back(humid_level(share, temperature, world));
	}
	return { .name = "polar_winter", .surface = surface, .state = dried_upward(std::move(state)) };
}

auto gse::weather::longwave_probe_profiles(const column_world& world) -> std::vector<longwave_profile> {
	return {
		moist_adiabat_profile("adiabat_270", kelvins(270.0), world),
		moist_adiabat_profile("adiabat_280", kelvins(280.0), world),
		moist_adiabat_profile("adiabat_290", kelvins(290.0), world),
		moist_adiabat_profile("adiabat_300", kelvins(300.0), world),
		moist_adiabat_profile("adiabat_310", kelvins(310.0), world),
		standard_humid_profile(world),
		polar_winter_profile(world),
	};
}

auto gse::weather::radiate_probe(const longwave_profile& profile, const longwave_probe_grid& grid, const column_world& world, const longwave_absorbers absorbers, const std::size_t bins) -> longwave_probe_result {
	model_constants constants{};
	constants.radiation.longwave = absorbing_only(constants.radiation.longwave, absorbers);
	constants.radiation.longwave.bins = bins;
	column c = lay_probe_column(profile, grid, world, constants);
	const air_column laid = c.air;
	const radiative_exchange lit = radiate(c, world, {}, constants, seconds(0.0), minutes(30.0));
	return {
		.profile = profile.name,
		.grid = grid.name,
		.absorbers = absorbers,
		.bins = bins,
		.air = laid,
		.skin = profile.surface,
		.outgoing = lit.clear_longwave_out,
		.surface_down = lit.clear_surface_longwave_down,
	};
}

auto gse::weather::lay_probe_column(const longwave_profile& profile, const longwave_probe_grid& grid, const column_world& world, const model_constants& constants) -> column {
	column c = make_column(grid.levels, constants);
	rest_column(c, profile.state);
	set_skins(c.base, profile.surface);
	measure_layers(c, world);
	open_interval(c, world, constants);
	return c;
}

auto gse::weather::shine_probe(const longwave_profile& profile, const longwave_probe_grid& grid, const column_world& world, const double cosine) -> shortwave_probe_result {
	const model_constants constants{};
	column c = lay_probe_column(profile, grid, world, constants);
	const air_column laid = c.air;
	radiate(c, world, {}, constants, seconds(0.0), minutes(30.0));
	const star_light star{
		.zenith_cosine = cosine,
		.normal_irradiance = watts(1361.0) / (meters(1.0) * meters(1.0)),
	};
	return {
		.profile = profile.name,
		.grid = grid.name,
		.cosine = cosine,
		.albedo = shortwave_probe_albedo,
		.air = laid,
		.mass = c.work.mass,
		.ozone_above = c.base.radiation.ozone_above,
		.aerosol_depth = c.base.radiation.aerosol_depth,
		.normal_irradiance = star.normal_irradiance,
		.clear = clear_sunlight_of(c, constants.radiation, star, shortwave_probe_albedo),
	};
}
