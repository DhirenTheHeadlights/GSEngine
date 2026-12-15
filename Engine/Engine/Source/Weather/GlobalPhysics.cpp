module gse.weather:global_physics_impl;

import gse.core;
import gse.diag;
import gse.math;
import gse.meta;
import std;

import :calendar;
import :clouds;
import :column;
import :dynamics;
import :global_physics;
import :radiation;
import :star_system;
import :surface;
import :thermodynamics;
import :trace;
import :transport;

auto gse::weather::cell_wind(const global_model& model, const std::size_t layer, const std::size_t row, const std::size_t column) -> wind_vector {
	const sphere_grid& grid = model.grid;
	const global_state& state = model.state;
	velocity_t<double> east;
	velocity_t<double> north;
	double corners = 0.0;
	const auto add = [&](const std::size_t corner_row) {
		for (const std::size_t corner_column : { west_of(grid, column), column }) {
			const std::size_t at = corner_level_at(grid, layer, corner_row, corner_column);
			east += state.east[at];
			north += state.north[at];
			corners += 1.0;
		}
	};
	if (row > 0) {
		add(row - 1);
	}
	if (row < corner_rows(grid)) {
		add(row);
	}
	return wind_vector(east / corners, north / corners);
}

auto gse::weather::gather_cell(const global_model& model, const water_shares& water, const std::size_t row, const std::size_t column, air_column& air) -> void {
	const sphere_grid& grid = model.grid;
	air.surface_pressure = model.state.surface_pressure[cell_at(grid, row, column)];
	for (std::size_t layer = 0; layer < grid.layers; ++layer) {
		const std::size_t at = cell_level_at(grid, layer, row, column);
		air.temperature[layer] = model.state.temperature[at];
		air.vapour[layer] = share_of(water, water_kind::vapour)[at];
		air.cloud_water[layer] = share_of(water, water_kind::cloud_water)[at];
		air.cloud_ice[layer] = share_of(water, water_kind::cloud_ice)[at];
		air.cloud_fraction[layer] = share_of(water, water_kind::cloud_fraction)[at];
		air.wind[layer] = cell_wind(model, layer, row, column);
	}
}

auto gse::weather::gather_sinking(const sphere_grid& grid, const std::span<const pressure_t<double>> sinking, const std::size_t row, const std::size_t column, air_column& air) -> void {
	for (std::size_t layer = 0; layer < grid.layers; ++layer) {
		air.sinking[layer] = sinking[cell_level_at(grid, layer, row, column)];
	}
}

auto gse::weather::scatter_cell(moist_physics& physics, global_model& model, const column& stepped, const std::span<const wind_vector> opening_wind, const std::size_t row, const std::size_t column) -> void {
	const sphere_grid& grid = model.grid;
	const air_column& air = stepped.air;
	for (std::size_t layer = 0; layer < grid.layers; ++layer) {
		const std::size_t at = cell_level_at(grid, layer, row, column);
		model.state.temperature[at] = air.temperature[layer];
		share_of(physics.water, water_kind::vapour)[at] = air.vapour[layer];
		share_of(physics.water, water_kind::cloud_water)[at] = air.cloud_water[layer];
		share_of(physics.water, water_kind::cloud_ice)[at] = air.cloud_ice[layer];
		share_of(physics.water, water_kind::cloud_fraction)[at] = air.cloud_fraction[layer];
		physics.east_change[at] = air.wind[layer].x() - opening_wind[layer].x();
		physics.north_change[at] = air.wind[layer].y() - opening_wind[layer].y();
	}
}

auto gse::weather::tall_convective_top() -> length_t<double> {
	return kilometers(9.0);
}

auto gse::weather::sample_cell(const column& stepped, const column_world& world, const model_constants& constants) -> cell_sample {
	return {
		.skin = radiating_skin(stepped.base, constants),
		.air_vapour_pressure = lowest_vapour_pressure(stepped.air, world),
		.cloud_cover = cloud_cover(stepped.air.cloud_fraction),
	};
}

auto gse::weather::tally_cell(climate_tally& tally, const column& stepped, const cell_sample& sample, const column_world& world) -> void {
	const column_base& base = stepped.base;
	const air_column& air = stepped.air;
	const level_cover cover = level_cover_of(air);
	const mass_per_area ice = sea_ice_of(base.ground);

	tally.samples += 1.0;
	if (const open_water_ground* sea = std::get_if<open_water_ground>(&base.ground)) {
		tally.sea_samples += 1.0;
		tally.sea_warmth += sea->temperature - melting_point();
	}
	tally.skin_warmth += sample.skin - melting_point();
	tally.screen_warmth += base.screen_temperature - melting_point();
	tally.air_warmth += air.temperature.front() - melting_point();
	tally.surface_warmth += surface_temperature_of(base) - melting_point();
	tally.cloud_cover += cover.total;
	tally.low_cloud_cover += cover.low;
	tally.middle_cloud_cover += cover.middle;
	tally.high_cloud_cover += cover.high;
	tally.sea_ice += ice;
	tally.sea_ice_cover += ice > mass_per_area{} ? 1.0 : 0.0;
	for (std::size_t layer = 0; layer < air.vapour.size(); ++layer) {
		tally.vapour += layer_mass(air, world, layer) * air.vapour[layer];
	}
	if (const std::optional<convective_cloud> cloud = convective_cloud_of(stepped.work)) {
		tally.highest_convective_top = std::max(tally.highest_convective_top, cloud->top);
		tally.deep_convection += cloud->top > tall_convective_top() ? 1.0 : 0.0;
	}
	tally.finite = tally.finite && holds_finite_values(stepped);
	tally.clear_surface_longwave_down += stepped.work.longwave_down.clear;
	tally.dry_surface_longwave_down += stepped.work.longwave_down.dry;
	tally.air_vapour_pressure += sample.air_vapour_pressure;
	if (const std::optional<cloud_longwave_split>& phases = stepped.work.cloud_phases) {
		tally.cloud_phases.ice_top += phases->ice_top;
		tally.cloud_phases.liquid_top += phases->liquid_top;
		tally.cloud_phases.ice_surface += phases->ice_surface;
		tally.cloud_phases.liquid_surface += phases->liquid_surface;
		tally.phase_samples += 1.0;
	}
}

auto gse::weather::lowest_vapour_pressure(const air_column& air, const column_world& world) -> pressure_t<double> {
	return vapour_pressure(air.vapour.front(), layer_pressure(air, 0), vapour_share(world.air));
}

auto gse::weather::budget_mark_of(const column_base& base) -> budget_mark {
	const column_budget& budget = base.budget;
	return {
		.sunlight = budget.sunlight_in,
		.precipitation = total_of(budget.precipitation),
		.evaporation = budget.evaporation,
		.surface_sunlight = budget.surface_sunlight,
		.surface_longwave_down = budget.surface_longwave_down,
		.surface_longwave_up = budget.surface_longwave_up,
		.sensible = budget.sensible,
		.latent = budget.latent,
		.snowfall = ice_of(budget.precipitation),
		.snow_frozen = snow_of(base.ground).transform(frozen_of).value_or(mass_per_area{}),
		.runoff = budget.runoff,
		.convective = budget.precipitation.convective,
	};
}

auto gse::weather::tally_map_cell(map_tally& tally, const column& stepped, const cell_sample& sample, const budget_mark& opened, const std::span<const star_light> lights, const model_constants& constants, const time_t<double> step) -> void {
	const column_base& base = stepped.base;
	const budget_mark closed = budget_mark_of(base);
	const temperature_t<double> skin = sample.skin;
	const bool star_up = std::ranges::any_of(
		lights,
		[](const star_light& light) {
			return light.zenith_cosine > 0.0;
		}
	);

	tally.span += step;
	tally.star_up += star_up ? step : time_t<double>{};
	tally.sunlight += closed.sunlight - opened.sunlight;
	tally.precipitation += closed.precipitation - opened.precipitation;
	tally.evaporation += closed.evaporation - opened.evaporation;
	tally.skin_warmth += (skin - melting_point()) * step;
	tally.screen_warmth += (base.screen_temperature - melting_point()) * step;
	tally.surface_warmth += (surface_temperature_of(base) - melting_point()) * step;
	tally.surface_pressure += stepped.air.surface_pressure * step;
	tally.cloud_cover += step * sample.cloud_cover;
	tally.sea_ice_cover += sea_ice_of(base.ground) > mass_per_area{} ? step : time_t<double>{};
	tally.surface_sunlight += closed.surface_sunlight - opened.surface_sunlight;
	tally.surface_longwave_down += closed.surface_longwave_down - opened.surface_longwave_down;
	tally.surface_longwave_up += closed.surface_longwave_up - opened.surface_longwave_up;
	tally.sensible += closed.sensible - opened.sensible;
	tally.latent += closed.latent - opened.latent;
	tally.clear_surface_longwave_down += stepped.work.longwave_down.clear * step;
	tally.dry_surface_longwave_down += stepped.work.longwave_down.dry * step;
	tally.air_vapour_pressure += sample.air_vapour_pressure * step;
	const mass_per_area fresh = closed.snowfall - opened.snowfall;
	tally.snowfall += fresh;
	tally.snow_lost += opened.snow_frozen + fresh - closed.snow_frozen;
	tally.runoff += closed.runoff - opened.runoff;
	tally.convective += closed.convective - opened.convective;
	tally.potential += stepped.work.surface.potential * step;
	tally.transpired += stepped.work.surface.drawn.transpired;
	if (const soil_ground* soil = std::get_if<soil_ground>(&base.ground)) {
		tally.soil_water += soil_water_of(*soil) * step;
	}
	if (const std::optional<snowpack> lying = snow_of(base.ground)) {
		tally.snow_span += step;
		tally.skin_over_pack += (lying->skin - temperature_of(*lying, constants.snow)) * step;
		tally.snow_water += lying->water * step;
		tally.snow_ripe += phase_of(*lying) == pack_phase::ripe ? step : time_t<double>{};
		tally.snow_albedo += lying->albedo * step;
	}
	if (tally.day_span > time_t<double>{}) {
		tally.day_highest = std::max(tally.day_highest, skin);
		tally.day_lowest = std::min(tally.day_lowest, skin);
	}
	else {
		tally.day_highest = skin;
		tally.day_lowest = skin;
	}
	tally.day_span += step;
}

auto gse::weather::close_map_day(map_tally& tally) -> void {
	tally.day_ranges += (tally.day_highest - tally.day_lowest) * tally.day_span;
	tally.ranged_span += tally.day_span;
	tally.day_span = {};
}

auto gse::weather::map_row_of(const map_tally& tally, const column_base& base, const instant at, const std::size_t row, const std::size_t column, const site_location& place, const cell_surface& surface) -> map_row {
	const time_t<double> span = tally.span;
	const density_t<double> water = liquid_water_density();
	const irradiance_t<double> surface_sunlight = tally.surface_sunlight / span;
	const irradiance_t<double> surface_longwave_down = tally.surface_longwave_down / span;
	const irradiance_t<double> surface_longwave_up = tally.surface_longwave_up / span;
	const irradiance_t<double> sensible = tally.sensible / span;
	const irradiance_t<double> latent = tally.latent / span;
	map_row out{
		.at = at,
		.row = row,
		.column = column,
		.latitude = place.latitude,
		.longitude = place.longitude,
		.span = span,
		.land = std::holds_alternative<soil_ground>(base.ground),
		.sunlight_in = tally.sunlight / span,
		.star_up = tally.star_up / span,
		.precipitation = tally.precipitation / water / span,
		.evaporation = tally.evaporation / water / span,
		.skin_temperature = melting_point() + tally.skin_warmth / span,
		.screen_temperature = melting_point() + tally.screen_warmth / span,
		.cloud_cover = tally.cloud_cover / span,
		.sea_ice_cover = tally.sea_ice_cover / span,
		.daily_skin_range = tally.day_ranges / tally.ranged_span,
		.height = surface.height,
		.surface_pressure = tally.surface_pressure / span,
		.surface_temperature = melting_point() + tally.surface_warmth / span,
		.land_ice = surface.ground == cell_ground::land_ice,
		.surface_sunlight = surface_sunlight,
		.surface_longwave_down = surface_longwave_down,
		.surface_longwave_up = surface_longwave_up,
		.sensible = sensible,
		.latent = latent,
		.ground = surface_sunlight + surface_longwave_down - surface_longwave_up - sensible - latent,
		.snow_lying = tally.snow_span / span,
		.skin_over_pack = tally.snow_span > time_t<double>{} ? tally.skin_over_pack / tally.snow_span : temperature_difference_t<double>{},
		.clear_surface_longwave_down = tally.clear_surface_longwave_down / span,
		.dry_surface_longwave_down = tally.dry_surface_longwave_down / span,
		.air_vapour_pressure = tally.air_vapour_pressure / span,
		.snow_water = tally.snow_water / water / span,
		.snowfall = tally.snowfall / water / span,
		.snow_lost = tally.snow_lost / water / span,
		.snow_ripe = tally.snow_ripe / span,
		.snow_albedo = tally.snow_span > time_t<double>{} ? tally.snow_albedo / tally.snow_span : 0.0,
		.soil_water = tally.soil_water / water / span,
		.runoff = tally.runoff / water / span,
		.potential_evaporation = tally.potential / water / span,
		.convective_precipitation = tally.convective / water / span,
		.transpiration = tally.transpired / water / span,
	};
	out.finite = isfinite(out.sunlight_in) && isfinite(out.precipitation) && isfinite(out.evaporation) && isfinite(out.skin_temperature) && isfinite(out.screen_temperature) && std::isfinite(out.cloud_cover) && isfinite(out.daily_skin_range) && isfinite(out.surface_pressure) && isfinite(out.surface_temperature) && isfinite(out.ground) && isfinite(out.skin_over_pack);
	return out;
}

auto gse::weather::close_map(moist_physics& physics, const global_model& model, const instant at, climate_trace& record) -> void {
	trace::scope_guard _{ trace_id<"weather::physics_climate">() };
	const sphere_grid& grid = model.grid;
	const std::vector<cell_surface> surfaces = cell_surfaces_of(
		grid,
		model.world.surface,
		model_constants{}.surface
	);
	if (physics.heating && physics.heating->closes == heating_close::with_map) {
		close_heating(*physics.heating, model, at, physics.map.front().span, record);
	}
	for (std::size_t row = 0; row < grid.rows; ++row) {
		for (std::size_t column = 0; column < grid.columns; ++column) {
			const std::size_t cell = cell_at(grid, row, column);
			map_tally& tally = physics.map[cell];
			close_map_day(tally);
			const site_location place{
				.latitude = grid.cell_latitude[row],
				.longitude = cell_longitude(grid, column),
			};
			record.map.push_back(
				map_row_of(tally, physics.bases[cell], at, row, column, place, surfaces[cell])
			);
			tally = {};
		}
	}
}

auto gse::weather::zonal_conductance(const global_model& model, const std::size_t row) -> volume_rate {
	const sphere_grid& grid = model.grid;
	const length_t<double> between = model.world.radius * (cos(grid.cell_latitude[row]) * (grid.zonal_step / radians(1.0)));
	return model_constants{}.open_water.lateral_mixing * grid.meridional_spacing / between;
}

auto gse::weather::meridional_conductance(const global_model& model, const std::size_t boundary) -> volume_rate {
	const sphere_grid& grid = model.grid;
	return model_constants{}.open_water.lateral_mixing * grid.corner_spacing[boundary] / grid.meridional_spacing;
}

auto gse::weather::row_conductance(const global_model& model, const std::size_t row) -> volume_rate {
	volume_rate total = zonal_conductance(model, row) * 2.0;
	if (row > 0) {
		total += meridional_conductance(model, row - 1);
	}
	if (row + 1 < model.grid.rows) {
		total += meridional_conductance(model, row);
	}
	return total;
}

auto gse::weather::make_sea_spreading(const sphere_grid& grid) -> sea_spreading {
	return {
		.opening = std::vector<std::optional<temperature_t<double>>>(grid.rows * grid.columns),
	};
}

auto gse::weather::spreading_steps(const global_model& model, const length_t<double> depth, const time_t<double> step) -> std::size_t {
	const sphere_grid& grid = model.grid;
	double reach = 0.0;
	for (std::size_t row = 0; row < grid.rows; ++row) {
		reach = std::max(reach, row_conductance(model, row) * step / (depth * grid.cell_area[row]));
	}
	return static_cast<std::size_t>(std::max(std::ceil(reach), 1.0));
}

auto gse::weather::snapshot_sea_row(sea_spreading& spreading, const std::span<const column_base> bases, const sphere_grid& grid, const std::size_t row) -> void {
	trace::scope_guard _{ trace_id<"weather::sea_spreading">() };
	for (std::size_t column = 0; column < grid.columns; ++column) {
		const std::size_t cell = cell_at(grid, row, column);
		const open_water_ground* water = std::get_if<open_water_ground>(&bases[cell].ground);
		spreading.opening[cell] = water ? std::optional(water->temperature) : std::nullopt;
	}
}

auto gse::weather::spread_sea_row(const sea_spreading& spreading, const std::span<column_base> bases, climate_tally& tally, const global_model& model, const time_t<double> sub_step, const time_t<double> step, const std::size_t row) -> void {
	trace::scope_guard _{ trace_id<"weather::sea_spreading">() };
	const sphere_grid& grid = model.grid;
	const model_constants constants{};
	const volumetric_heat_capacity_t<double> capacity = constants.open_water.heat_capacity;
	const std::vector<std::optional<temperature_t<double>>>& opening = spreading.opening;
	const volume_rate zonal = zonal_conductance(model, row);

	for (std::size_t column = 0; column < grid.columns; ++column) {
		const std::size_t cell = cell_at(grid, row, column);
		const std::optional<temperature_t<double>>& here = opening[cell];
		if (!here) {
			continue;
		}
		const auto drawn = [&](const std::size_t from, const volume_rate conductance) -> energy_t<double> {
			const std::optional<temperature_t<double>>& there = opening[from];
			if (!there) {
				return {};
			}
			return capacity * conductance * (*there - *here) * sub_step;
		};
		energy_t<double> received = drawn(cell_at(grid, row, east_of(grid, column)), zonal) + drawn(
			cell_at(grid, row, west_of(grid, column)),
			zonal
		);
		if (row > 0) {
			received += drawn(
				cell_at(grid, row - 1, column),
				meridional_conductance(model, row - 1)
			);
		}
		if (row + 1 < grid.rows) {
			received += drawn(cell_at(grid, row + 1, column), meridional_conductance(model, row));
		}
		const energy_per_area gained = received / grid.cell_area[row];
		column_base& base = bases[cell];
		base.budget.runoff += exchange_with_sea(
			std::get<open_water_ground>(base.ground),
			gained,
			constants
		);
		tally.sea_spreading += gained / step;
	}
}

auto gse::weather::spread_sea(sea_spreading& spreading, const std::span<column_base> bases, const std::span<climate_tally> tallies, const global_model& model, const length_t<double> depth, const time_t<double> step, const row_schedule schedule) -> void {
	const sphere_grid& grid = model.grid;
	const std::size_t steps = spreading_steps(model, depth, step);
	const time_t<double> sub_step = step / static_cast<double>(steps);
	for (std::size_t taken = 0; taken < steps; ++taken) {
		for_each_row(
			grid.rows,
			schedule,
			[&](const std::size_t row) {
				snapshot_sea_row(spreading, bases, grid, row);
			}
		);
		for_each_row(
			grid.rows,
			schedule,
			[&](const std::size_t row) {
				spread_sea_row(spreading, bases, tallies[row], model, sub_step, step, row);
			}
		);
	}
}

auto gse::weather::step_physics_row(moist_physics& physics, global_model& model, const std::span<const star_sight> sights, const time_t<double> from, const time_t<double> step, const std::size_t row) -> void {
	trace::scope_guard _{ trace_id<"weather::physics_coupling">() };
	const sphere_grid& grid = model.grid;
	const model_constants constants{};
	column& stepped = physics.scratch[row];
	std::vector<wind_vector>& opening_wind = physics.opening_wind[row];

	for (std::size_t column = 0; column < grid.columns; ++column) {
		const std::size_t cell = cell_at(grid, row, column);
		gather_cell(model, physics.water, row, column, stepped.air);
		gather_sinking(grid, physics.sinking, row, column, stepped.air);
		std::ranges::copy(stepped.air.wind, opening_wind.begin());
		stepped.base = std::move(physics.bases[cell]);
		const site_location location{
			.latitude = grid.cell_latitude[row],
			.longitude = cell_longitude(grid, column),
		};
		if (physics.heating) {
			tally_carried_heating(*physics.heating, stepped.air, row, cell);
		}
		cloud_cell_watch* watched = physics.cell && physics.cell->row == row && physics.cell->column == column ? &*physics.cell : nullptr;
		if (watched) {
			open_cell(*watched, stepped.air, stepped.base, constants);
		}
		const auto lights = starlight_at(physics.system, sights, location, from, step);
		const budget_mark opened = budget_mark_of(stepped.base);
		step_column(stepped, physics.world, lights, constants, from, step);
		const cell_sample sample = sample_cell(stepped, physics.world, constants);
		tally_cell(physics.tallies[row], stepped, sample, physics.world);
		tally_map_cell(physics.map[cell], stepped, sample, opened, lights, constants, step);
		tally_ground_class(
			physics.classes[row * cell_grounds + std::to_underlying(physics.grounds[cell])],
			stepped,
			sample,
			physics.world,
			constants,
			step
		);
		if (physics.heating) {
			tally_heating(*physics.heating, stepped, model, physics.world, constants, row, column);
			if (abs(location.latitude) <= diurnal_band()) {
				const std::size_t hour = solar_hour_of(
					physics.system,
					sights.front(),
					location,
					from + step * 0.5
				);
				const mass_per_area fallen = budget_mark_of(stepped.base).precipitation - opened.precipitation;
				tally_diurnal(
					physics.heating->diurnal[diurnal_at(row, physics.grounds[cell], hour)],
					stepped,
					physics.world,
					constants,
					fallen,
					step
				);
			}
		}
		if (watched) {
			close_cell(*watched, stepped, model, physics.world, constants, opened, from, step);
		}
		scatter_cell(physics, model, stepped, opening_wind, row, column);
		physics.bases[cell] = std::move(stepped.base);
	}
}

auto gse::weather::finish_corner_row(moist_physics& physics, global_model& model, const std::size_t row) -> void {
	trace::scope_guard _{ trace_id<"weather::physics_coupling">() };
	const sphere_grid& grid = model.grid;
	global_state& state = model.state;

	for (std::size_t layer = 0; layer < grid.layers; ++layer) {
		for (std::size_t column = 0; column < grid.columns; ++column) {
			air_load weight;
			product_t<air_load, velocity_t<double>> east_change;
			product_t<air_load, velocity_t<double>> north_change;
			for (const std::size_t cell_row : { row, row + 1 }) {
				for (const std::size_t cell_column : { column, east_of(grid, column) }) {
					const std::size_t at = cell_level_at(grid, layer, cell_row, cell_column);
					const air_load mass = state.surface_pressure[cell_at(grid, cell_row, cell_column)] * (cell_share(grid, cell_row) * grid.cell_area[cell_row]);
					weight += mass;
					east_change += mass * physics.east_change[at];
					north_change += mass * physics.north_change[at];
				}
			}
			const std::size_t corner = corner_level_at(grid, layer, row, column);
			state.east[corner] += east_change / weight;
			state.north[corner] += north_change / weight;
		}
	}
}

auto gse::weather::tally_crossings(moist_physics& physics, const global_model& model, const std::size_t row) -> void {
	trace::scope_guard _{ trace_id<"weather::physics_coupling">() };
	const sphere_grid& grid = model.grid;
	const std::vector<air_load>& crossed = model.work.transferred.north;
	const std::vector<double>& vapour = share_of(physics.water, water_kind::vapour);
	const specific_heat_capacity_t<double> heat = physics.world.air.specific_heat;
	const specific_energy condensing = latent_heat_of_vaporisation();
	const acceleration_t<double> gravity = model.world.gravity;
	const double columns = static_cast<double>(grid.columns);
	const auto static_energy = [&](const std::size_t at) -> specific_energy {
		return heat * (model.state.temperature[at] - temperature_t<double>{}) + gravity * model.work.height[at];
	};

	for (std::size_t layer = 0; layer < grid.layers; ++layer) {
		crossing_tally& tally = physics.crossings[row * grid.layers + layer];
		air_load air;
		specific_energy dry_static;
		specific_energy latent;
		for (std::size_t column = 0; column < grid.columns; ++column) {
			const std::size_t south = cell_level_at(grid, layer, row, column);
			const std::size_t north = cell_level_at(grid, layer, row + 1, column);
			const specific_energy face_dry = (static_energy(south) + static_energy(north)) * 0.5;
			const specific_energy face_latent = condensing * ((vapour[south] + vapour[north]) * 0.5);
			const air_load crossing = crossed[south];
			tally.dry_static += crossing * face_dry;
			tally.latent += crossing * face_latent;
			air += crossing;
			dry_static += face_dry;
			latent += face_latent;
		}
		tally.steps += 1.0;
		tally.air += air;
		tally.mean_dry_static += air * (dry_static / columns);
		tally.mean_latent += air * (latent / columns);
		tally.zonal_dry_static += dry_static / columns;
		tally.zonal_latent += latent / columns;
	}
}

auto gse::weather::overturning_row_of(const crossing_tally& tally, const global_model& model, const instant at, const std::size_t row, const std::size_t layer, const time_t<double> span) -> overturning_row {
	const sphere_grid& grid = model.grid;
	const auto rate = [&](const carried_energy energy) -> power_t<double> {
		return energy / model.world.gravity / span;
	};
	return {
		.at = at,
		.row = row,
		.latitude = grid.corner_latitude[row],
		.layer = layer,
		.share = grid.levels.layer_share[layer],
		.northward = tally.air / span / model.world.gravity,
		.dry_static = rate(tally.dry_static),
		.latent = rate(tally.latent),
		.mean_dry_static = rate(tally.mean_dry_static),
		.mean_latent = rate(tally.mean_latent),
		.zonal_dry_static = tally.zonal_dry_static / tally.steps,
		.zonal_latent = tally.zonal_latent / tally.steps,
	};
}

auto gse::weather::motion_of_row(const global_model& model, const std::size_t row) -> energy_t<double> {
	const sphere_grid& grid = model.grid;
	const global_state& state = model.state;
	energy_t<double> motion;
	for (std::size_t layer = 0; layer < grid.layers; ++layer) {
		for (std::size_t column = 0; column < grid.columns; ++column) {
			const std::size_t at = corner_level_at(grid, layer, row, column);
			motion += corner_mass(model, layer, row, column) * (state.east[at] * state.east[at] + state.north[at] * state.north[at]) * 0.5 / model.world.gravity;
		}
	}
	return motion;
}

auto gse::weather::surface_potential_of(const global_model& model, const std::size_t cell) -> energy_per_area {
	return model.surface_height[cell] * model.state.surface_pressure[cell];
}

auto gse::weather::surface_potential(const global_model& model) -> energy_t<double> {
	const sphere_grid& grid = model.grid;
	energy_t<double> held;
	for (std::size_t row = 0; row < grid.rows; ++row) {
		energy_per_area row_held;
		for (std::size_t column = 0; column < grid.columns; ++column) {
			row_held += surface_potential_of(model, cell_at(grid, row, column));
		}
		held += row_held * grid.cell_area[row];
	}
	return held;
}

auto gse::weather::air_heat_of_row(const moist_physics& physics, const global_model& model, const std::size_t row) -> energy_t<double> {
	const sphere_grid& grid = model.grid;
	const global_state& state = model.state;
	const specific_heat_capacity_t<double> heat = physics.world.air.specific_heat;
	const specific_energy latent = latent_heat_of_vaporisation();
	const specific_energy fusion = latent_heat_of_fusion();
	const std::vector<double>& vapour = share_of(physics.water, water_kind::vapour);
	const std::vector<double>& ice = share_of(physics.water, water_kind::cloud_ice);

	energy_per_area held;
	for (std::size_t column = 0; column < grid.columns; ++column) {
		const std::size_t cell = cell_at(grid, row, column);
		const pressure_t<double> surface = state.surface_pressure[cell];
		held += surface_potential_of(model, cell);
		for (std::size_t layer = 0; layer < grid.layers; ++layer) {
			const std::size_t at = cell_level_at(grid, layer, row, column);
			const mass_per_area mass = surface * (grid.levels.edge_share[layer] - grid.levels.edge_share[layer + 1]) / physics.world.gravity;
			held += mass * (heat * state.temperature[at] + latent * vapour[at] - fusion * ice[at]);
		}
	}
	return held * grid.cell_area[row];
}

auto gse::weather::air_heat(moist_physics& physics, const global_model& model, const row_schedule schedule) -> energy_t<double> {
	return sum_rows(
		physics.row_energy,
		model.grid.rows,
		schedule,
		[&](const std::size_t row) {
			return air_heat_of_row(physics, model, row);
		}
	);
}

auto gse::weather::motion_energy(moist_physics& physics, const global_model& model, const row_schedule schedule) -> energy_t<double> {
	return sum_rows(
		physics.row_energy,
		corner_rows(model.grid),
		schedule,
		[&](const std::size_t row) {
			return motion_of_row(model, row);
		}
	);
}

auto gse::weather::restore_energy(const moist_physics& physics, global_model& model, const energy_t<double> lost) -> temperature_difference_t<double> {
	const temperature_difference_t<double> warming = lost / (physics.world.air.specific_heat * total_air_mass(model));
	for (temperature_t<double>& temperature : model.state.temperature) {
		temperature += warming;
	}
	return warming;
}

auto gse::weather::record_heating(moist_physics& physics, const global_model& model, const heating_close closes) -> void {
	const sphere_grid& grid = model.grid;
	heating_tally heating{
		.scattered = std::vector<layer_snapshot>(grid.rows * grid.columns * grid.layers),
		.layers = std::vector<layer_heating>(grid.rows * grid.layers),
		.convection = std::vector<convection_tally>(grid.rows),
		.surface = std::vector<surface_tally>(grid.rows),
		.diurnal = std::vector<diurnal_tally>(grid.rows * cell_grounds * solar_hours),
		.closes = closes,
	};
	column& gathered = physics.scratch.front();
	for (std::size_t row = 0; row < grid.rows; ++row) {
		for (std::size_t column = 0; column < grid.columns; ++column) {
			gather_cell(model, physics.water, row, column, gathered.air);
			for (std::size_t layer = 0; layer < grid.layers; ++layer) {
				heating.scattered[cell_at(grid, row, column) * grid.layers + layer] = snapshot_of(
					gathered.air,
					layer
				);
			}
		}
	}
	physics.heating = std::move(heating);
	for (column& stepped : physics.scratch) {
		stepped.work.convection.probing = true;
		stepped.work.spectral.splitting_phases = true;
	}
}

auto gse::weather::tally_carried_heating(heating_tally& heating, const air_column& gathered, const std::size_t row, const std::size_t cell) -> void {
	const std::size_t layers = gathered.temperature.size();
	for (std::size_t layer = 0; layer < layers; ++layer) {
		layer_heating& held = heating.layers[row * layers + layer];
		layer_change carried = change_between(
			heating.scattered[cell * layers + layer],
			snapshot_of(gathered, layer)
		);
		carried.temperature -= heating.fixer;
		add_to(held.carried, carried);
		held.fixer += heating.fixer;
	}
}

auto gse::weather::tally_heating(heating_tally& heating, const column& stepped, const global_model& model, const column_world& world, const model_constants& constants, const std::size_t row, const std::size_t column) -> void {
	const sphere_grid& grid = model.grid;
	const air_column& air = stepped.air;
	const column_workspace& work = stepped.work;
	const std::size_t layers = air.temperature.size();
	const std::size_t cell = cell_at(grid, row, column);
	const double share = vapour_share(world.air);
	const closed_convection* closing = std::get_if<closed_convection>(&work.convection.decision);
	const bool shallow = closing && closing->cloud.kind == convection_kind::shallow;
	for (std::size_t layer = 0; layer < layers; ++layer) {
		layer_heating& held = heating.layers[row * layers + layer];
		held.samples += 1.0;
		held.warmth += air.temperature[layer] - melting_point();
		for (std::size_t stage = 0; stage < heating_stages; ++stage) {
			add_to(held.stages[stage], changes_of(work, static_cast<heating_stage>(stage))[layer]);
		}
		if (shallow) {
			add_to(held.shallow_convection, changes_of(work, heating_stage::convection)[layer]);
		}
		held.stratiform_formed += (work.stratiform_rain[layer] + work.stratiform_snow[layer]) / work.mass[layer];
		held.convective_formed += (work.convective_rain[layer] + work.convective_snow[layer]) / work.mass[layer];
		const double saturated = saturation_over_mixed_phase(air.temperature[layer], layer_pressure(air, layer), share, constants.clouds.phases).humidity;
		held.vapour += air.vapour[layer];
		held.saturation_ratio += air.vapour[layer] / saturated;
		held.total_water_ratio += (air.vapour[layer] + air.cloud_water[layer] + air.cloud_ice[layer]) / saturated;
		held.cloud_water += air.cloud_water[layer];
		held.cloud_ice += air.cloud_ice[layer];
		held.cloud_fraction += air.cloud_fraction[layer];
		held.sunk += air.sinking[layer];
		const cloud_split& steps = work.cloud_steps[layer];
		held.clipped_overcast += steps[std::to_underlying(cloud_process::clipped)].fraction >= fraction_jump ? 1.0 : 0.0;
		held.warmed_clear += steps[std::to_underlying(cloud_process::warmed)].fraction <= -fraction_jump ? 1.0 : 0.0;
		add_to(held.cloud, steps);
		add_to(held.depths, longwave_depths_of(stepped, world, constants.radiation, layer));
		held.ice_radius += ice_effective_radius(
			constants.radiation.ice_radius,
			air.temperature[layer]
		);
		heating.scattered[cell * layers + layer] = snapshot_of(air, layer);
	}
	tally_convection(heating.convection[row], stepped, constants);
	tally_surface(heating.surface[row], stepped, constants);
}

auto gse::weather::watch_cloud_cell(moist_physics& physics, const global_model& model, const site_location& place, const double up_to_share, const time_t<double> from, const time_t<double> until) -> void {
	const sphere_grid& grid = model.grid;
	const std::size_t row = *std::ranges::min_element(
		std::views::iota(std::size_t{ 0 }, grid.rows),
		{},
		[&](const std::size_t index) {
			return abs(grid.cell_latitude[index] - place.latitude);
		}
	);
	const std::size_t column = nearest_column(grid, place.longitude);
	std::size_t layers = 0;
	while (layers < grid.layers && grid.levels.layer_share[layers] >= up_to_share) {
		++layers;
	}
	physics.cell = cloud_cell_watch{
		.row = row,
		.column = column,
		.layers = layers,
		.from = from,
		.until = until,
		.opened = std::vector<layer_snapshot>(layers),
	};
}

auto gse::weather::nearest_column(const sphere_grid& grid, const angle_t<double> longitude) -> std::size_t {
	return *std::ranges::min_element(
		std::views::iota(std::size_t{ 0 }, grid.columns),
		{},
		[&](const std::size_t index) {
			return abs(wrap_angle(cell_longitude(grid, index) - longitude));
		}
	);
}

auto gse::weather::ground_snapshot_of(const column_base& base, const model_constants& constants) -> ground_snapshot {
	const std::optional<snowpack> lying = snow_of(base.ground);
	const open_water_ground* sea = std::get_if<open_water_ground>(&base.ground);
	const soil_ground* soil = std::get_if<soil_ground>(&base.ground);
	return {
		.iced = sea != nullptr && sea->ice.has_value(),
		.ice = sea_ice_of(base.ground),
		.snowed = lying.has_value(),
		.snow_water = lying.transform(&snowpack::water).value_or(mass_per_area{}),
		.snow_frozen = lying.transform(
			[](const snowpack& pack) {
				return frozen_of(pack);
			}
		).value_or(mass_per_area{}),
		.snow_temperature = lying.transform(
			[&](const snowpack& pack) {
				return temperature_of(pack, constants.snow);
			}
		).value_or(melting_point()),
		.sea = sea != nullptr ? std::optional(sea->temperature) : std::nullopt,
		.skin = radiating_skin(base, constants),
		.runoff = base.budget.runoff,
		.snow_cover = snow_cover_of(base.ground, constants.snow),
		.bare_skin = base.bare_skin,
		.snow_skin = lying.transform(&snowpack::skin),
		.soil_water = soil != nullptr ? soil_water_of(*soil) : mass_per_area{},
		.surface = surface_water_of(base.ground),
		.soil_wetness = soil != nullptr ? soil_wetness_of(*soil, constants) : 0.0,
	};
}

auto gse::weather::open_cell(cloud_cell_watch& watch, const air_column& gathered, const column_base& base, const model_constants& constants) -> void {
	for (std::size_t layer = 0; layer < watch.layers; ++layer) {
		watch.opened[layer] = snapshot_of(gathered, layer);
	}
	watch.ground_opened = ground_snapshot_of(base, constants);
}

auto gse::weather::snapshot_after(const layer_snapshot& from, const layer_change& change) -> layer_snapshot {
	return {
		.temperature = from.temperature + change.temperature,
		.vapour = from.vapour + change.vapour,
		.cloud_water = from.cloud_water + change.cloud_water,
		.cloud_ice = from.cloud_ice + change.cloud_ice,
		.cloud_fraction = from.cloud_fraction + change.cloud_fraction,
	};
}

auto gse::weather::close_cell(cloud_cell_watch& watch, const column& stepped, const global_model& model, const column_world& world, const model_constants& constants, const budget_mark& opened, const time_t<double> from, const time_t<double> step) -> void {
	const sphere_grid& grid = model.grid;
	const air_column& air = stepped.air;
	const column_workspace& work = stepped.work;
	const double share = vapour_share(world.air);
	const bool inside = watch.from <= from && from < watch.until;

	if (inside) {
		const budget_mark closed = budget_mark_of(stepped.base);
		const closed_convection* closing = std::get_if<closed_convection>(
			&work.convection.decision
		);
		const mass_per_area snowfall = closed.snowfall - opened.snowfall;
		watch.grounds.push_back({
			.at = from,
			.row = watch.row,
			.latitude = grid.cell_latitude[watch.row],
			.longitude = cell_longitude(grid, watch.column),
			.opening = watch.ground_opened,
			.closing = ground_snapshot_of(stepped.base, constants),
			.rain = closed.precipitation - opened.precipitation - snowfall,
			.snow = snowfall,
			.convective = closed.convective - opened.convective,
			.evaporation = closed.evaporation - opened.evaporation,
			.potential = work.surface.potential * step,
			.drawn = work.surface.drawn,
			.outcome = outcome_of(work.convection.decision),
			.cloud_base = closing ? std::optional(work.edge_height[closing->cloud.base]) : std::nullopt,
			.ascent = work.convection.probe,
		});
	}

	if (watch.left && inside) {
		for (std::size_t layer = 0; layer < watch.layers; ++layer) {
			const layer_snapshot& opened = watch.opened[layer];
			layer_snapshot opening = opened;
			for (const heating_stage stage : { heating_stage::sunlight, heating_stage::longwave, heating_stage::mixing, heating_stage::convection }) {
				opening = snapshot_after(opening, changes_of(work, stage)[layer]);
			}
			const pressure_t<double> pressure = layer_pressure(air, layer);
			const saturation_point saturation = saturation_over_mixed_phase(
				opening.temperature,
				pressure,
				share,
				constants.clouds.phases
			);
			cloud_cell_row out{
				.at = from,
				.row = watch.row,
				.latitude = grid.cell_latitude[watch.row],
				.longitude = cell_longitude(grid, watch.column),
				.layer = layer,
				.share = grid.levels.layer_share[layer],
				.pressure = pressure,
				.opening = opening,
				.saturation = saturation,
				.clear_limit = clear_air_saturation(
					opening.temperature,
					pressure,
					share,
					saturation.humidity,
					constants.clouds
				),
				.warming = work.cloud_warming[layer],
				.carried = change_between((*watch.left)[layer], opened),
				.cloud = work.cloud_steps[layer],
				.closing = snapshot_of(air, layer),
				.stratiform_formed = (work.stratiform_rain[layer] + work.stratiform_snow[layer]) / work.mass[layer],
			};
			for (std::size_t stage = 0; stage < heating_stages; ++stage) {
				out.stages[stage] = changes_of(work, static_cast<heating_stage>(stage))[layer];
			}
			watch.rows.push_back(out);
		}
	}

	std::vector<layer_snapshot>& left = watch.left ? *watch.left : watch.left.emplace(watch.layers);
	for (std::size_t layer = 0; layer < watch.layers; ++layer) {
		left[layer] = snapshot_of(air, layer);
	}
}

auto gse::weather::tally_surface(surface_tally& tally, const column& stepped, const model_constants& constants) -> void {
	const surface_record& record = stepped.work.surface;
	const surface_layer& layer = record.layer;
	const velocity_t<double> resolved = hypot(layer.wind.x(), layer.wind.y());
	tally.samples += 1.0;
	tally.open_water += bare_surface_of(stepped.base.ground) == skin_surface::open_water ? 1.0 : 0.0;
	tally.height += layer.height;
	tally.east += layer.wind.x();
	tally.north += layer.wind.y();
	tally.resolved += resolved;
	tally.speed += layer.speed;
	tally.calm += resolved < constants.mixing.calm_wind ? 1.0 : 0.0;
	tally.unstable += layer.bulk_richardson < 0.0 ? 1.0 : 0.0;
	tally.bulk_richardson += layer.bulk_richardson;
	tally.roughness.momentum += layer.roughness.momentum;
	tally.roughness.heat += layer.roughness.heat;
	tally.roughness.moisture += layer.roughness.moisture;
	tally.coefficients.momentum += layer.coefficients.momentum;
	tally.coefficients.heat += layer.coefficients.heat;
	tally.coefficients.moisture += layer.coefficients.moisture;
	tally.neutral.momentum += layer.neutral.momentum;
	tally.neutral.heat += layer.neutral.heat;
	tally.neutral.moisture += layer.neutral.moisture;
	tally.heat_velocity += layer.speed * layer.coefficients.heat;
	tally.moisture_velocity += layer.speed * layer.coefficients.moisture;
	tally.static_gap += record.static_gap;
	tally.humidity_gap += record.humidity_gap;
	tally.screen_gap += radiating_skin(stepped.base, constants) - stepped.base.screen_temperature;
	tally.sensible += record.sensible;
	tally.latent += record.latent;
}

auto gse::weather::surface_row_of(const surface_tally& tally, const instant at, const std::size_t row, const angle_t<double> latitude) -> surface_row {
	const double samples = tally.samples;
	return {
		.at = at,
		.row = row,
		.latitude = latitude,
		.open_water = tally.open_water / samples,
		.height = tally.height / samples,
		.east = tally.east / samples,
		.north = tally.north / samples,
		.resolved = tally.resolved / samples,
		.speed = tally.speed / samples,
		.calm = tally.calm / samples,
		.unstable = tally.unstable / samples,
		.bulk_richardson = tally.bulk_richardson / samples,
		.roughness = {
			.momentum = tally.roughness.momentum / samples,
			.heat = tally.roughness.heat / samples,
			.moisture = tally.roughness.moisture / samples,
		},
		.coefficients = {
			.momentum = tally.coefficients.momentum / samples,
			.heat = tally.coefficients.heat / samples,
			.moisture = tally.coefficients.moisture / samples,
		},
		.neutral = {
			.momentum = tally.neutral.momentum / samples,
			.heat = tally.neutral.heat / samples,
			.moisture = tally.neutral.moisture / samples,
		},
		.heat_velocity = tally.heat_velocity / samples,
		.moisture_velocity = tally.moisture_velocity / samples,
		.static_gap = tally.static_gap / samples,
		.humidity_gap = tally.humidity_gap / samples,
		.screen_gap = tally.screen_gap / samples,
		.sensible = tally.sensible / samples,
		.latent = tally.latent / samples,
	};
}

auto gse::weather::diurnal_band() -> angle_t<double> {
	return degrees(12.0);
}

auto gse::weather::diurnal_at(const std::size_t row, const cell_ground ground, const std::size_t hour) -> std::size_t {
	return (row * cell_grounds + std::to_underlying(ground)) * solar_hours + hour;
}

auto gse::weather::solar_hour_of(const planetary_system& system, const star_sight& primary, const site_location& location, const time_t<double> at) -> std::size_t {
	const angle_t<double> hour_angle = hour_angle_in(
		local_frame_of(system.rotation, location, at),
		location,
		primary.toward
	);
	const double turns = hour_angle / full_turn() + 0.5;
	return static_cast<std::size_t>((turns - std::floor(turns)) * static_cast<double>(solar_hours)) % solar_hours;
}

auto gse::weather::tally_diurnal(diurnal_tally& tally, const column& stepped, const column_world& world, const model_constants& constants, const mass_per_area fallen, const time_t<double> step) -> void {
	const column_workspace& work = stepped.work;
	const air_column& air = stepped.air;
	const convection_decision& decision = work.convection.decision;
	tally.samples += 1.0;
	tally.outcomes[std::to_underlying(outcome_of(decision))] += 1.0;
	if (const closed_convection* closing = std::get_if<closed_convection>(&decision)) {
		tally.capped += closing->capped < closing->closed ? 1.0 : 0.0;
		tally.base_flux += closing->capped;
		if (const deep_closure* deep = std::get_if<deep_closure>(&closing->closure)) {
			tally.deep_flowing += closing->closed > mass_flux{} ? 1.0 : 0.0;
			tally.deep_held_by_boundary += deep->available > specific_energy{} && deep->available <= deep->boundary ? 1.0 : 0.0;
			tally.deep_available += deep->available;
			tally.deep_boundary += deep->boundary;
		}
	}
	const ascent_probe& probe = *work.convection.probe;
	if (probe.condensation) {
		tally.condensed += 1.0;
		tally.condensation += *probe.condensation;
	}
	if (probe.stalled) {
		tally.stalled += 1.0;
		tally.stalled_height += *probe.stalled;
	}
	if (probe.free_convection) {
		tally.freed += 1.0;
		tally.free_convection += *probe.free_convection;
		tally.inhibition += probe.inhibition;
	}
	tally.mixed_layer += probe.mixed_layer;
	tally.sensible += work.surface.sensible;
	tally.latent += work.surface.latent;
	tally.screen_warmth += stepped.base.screen_temperature - melting_point();
	tally.relative_humidity += air.vapour.front() / saturation_over_mixed_phase(air.temperature.front(), layer_pressure(air, 0), vapour_share(world.air), constants.clouds.phases).humidity;
	tally.precipitation += fallen;
	tally.span += step;
}

auto gse::weather::diurnal_row_of(const diurnal_tally& tally, const instant at, const std::size_t row, const angle_t<double> latitude, const cell_ground ground, const std::size_t hour) -> diurnal_row {
	const double samples = tally.samples;
	const double deep = std::max(tally.outcomes[std::to_underlying(convection_outcome::deep)], 1.0);
	const double closed = std::max(
		tally.outcomes[std::to_underlying(convection_outcome::shallow)] + tally.outcomes[std::to_underlying(convection_outcome::deep)],
		1.0
	);
	diurnal_row out{
		.at = at,
		.row = row,
		.latitude = latitude,
		.ground = ground,
		.hour = hour,
		.steps = static_cast<std::size_t>(samples),
		.deep_flowing = tally.deep_flowing / deep,
		.deep_held_by_boundary = tally.deep_held_by_boundary / deep,
		.capped = tally.capped / closed,
		.deep_available = tally.deep_available / deep,
		.deep_boundary = tally.deep_boundary / deep,
		.base_flux = tally.base_flux / samples,
		.condensed = tally.condensed / samples,
		.stalled = tally.stalled / samples,
		.freed = tally.freed / samples,
		.condensation = tally.condensation / std::max(tally.condensed, 1.0),
		.stalled_height = tally.stalled_height / std::max(tally.stalled, 1.0),
		.free_convection = tally.free_convection / std::max(tally.freed, 1.0),
		.inhibition = tally.inhibition / std::max(tally.freed, 1.0),
		.mixed_layer = tally.mixed_layer / samples,
		.sensible = tally.sensible / samples,
		.latent = tally.latent / samples,
		.screen_temperature = melting_point() + tally.screen_warmth / samples,
		.relative_humidity = tally.relative_humidity / samples,
		.precipitation = tally.precipitation / liquid_water_density() / tally.span,
	};
	std::ranges::transform(
		tally.outcomes,
		out.outcomes.begin(),
		[&](const double count) {
			return count / samples;
		}
	);
	return out;
}

auto gse::weather::deep_threshold_margin() -> pressure_t<double> {
	return hectopascals(50.0);
}

auto gse::weather::tally_convection(convection_tally& tally, const column& stepped, const model_constants& constants) -> void {
	tally.samples += 1.0;
	const convection_decision& decision = stepped.work.convection.decision;
	if (const cloud_absence* absent = std::get_if<cloud_absence>(&decision)) {
		(*absent == cloud_absence::no_base ? tally.no_base : tally.no_buoyancy) += 1.0;
		return;
	}

	const closed_convection& closing = std::get<closed_convection>(decision);
	const length_t<double> test_top = stepped.work.edge_height[closing.cloud.top];
	const length_t<double> updraft_top = stepped.work.height[closing.updraft.top];
	const bool flowing = closing.closed > mass_flux{};
	const bool deep_kind = closing.cloud.kind == convection_kind::deep;
	tally.cloud_base += stepped.work.edge_height[closing.cloud.base];
	tally.capped += closing.capped < closing.closed ? 1.0 : 0.0;
	tally.near_deep_threshold += abs(closing.cloud.depth - stepped.air.surface_pressure * constants.convection.deep_depth) <= deep_threshold_margin() ? 1.0 : 0.0;
	(deep_kind ? tally.deep_test_stops : tally.shallow_test_stops)[std::to_underlying(*closing.cloud.stop)] += 1.0;
	(deep_kind ? tally.deep_updraft_stops : tally.shallow_updraft_stops)[std::to_underlying(*closing.updraft.stop)] += 1.0;
	if (const deep_closure* deep = std::get_if<deep_closure>(&closing.closure)) {
		tally.deep += 1.0;
		tally.deep_flowing += flowing ? 1.0 : 0.0;
		tally.deep_held_by_boundary += deep->available > specific_energy{} && deep->available <= deep->boundary ? 1.0 : 0.0;
		tally.deep_available += deep->available;
		tally.deep_boundary += deep->boundary;
		tally.deep_depth += closing.cloud.depth;
		tally.deep_test_top += test_top;
		tally.deep_updraft_top += updraft_top;
		tally.deep_tall += updraft_top > tall_convective_top() ? 1.0 : 0.0;
		return;
	}
	tally.shallow += 1.0;
	tally.shallow_flowing += flowing ? 1.0 : 0.0;
	tally.shallow_depth += closing.cloud.depth;
	tally.shallow_test_top += test_top;
	tally.shallow_updraft_top += updraft_top;
}

auto gse::weather::convection_row_of(const convection_tally& tally, const instant at, const std::size_t row, const angle_t<double> latitude) -> convection_row {
	const double samples = tally.samples;
	const double deep = std::max(tally.deep, 1.0);
	const double shallow = std::max(tally.shallow, 1.0);
	return {
		.at = at,
		.row = row,
		.latitude = latitude,
		.no_base = tally.no_base / samples,
		.no_buoyancy = tally.no_buoyancy / samples,
		.shallow = tally.shallow / samples,
		.shallow_flowing = tally.shallow_flowing / samples,
		.deep = tally.deep / samples,
		.deep_flowing = tally.deep_flowing / samples,
		.deep_held_by_boundary = tally.deep_held_by_boundary / samples,
		.capped = tally.capped / samples,
		.deep_available = tally.deep_available / deep,
		.deep_boundary = tally.deep_boundary / deep,
		.deep_depth = tally.deep_depth / deep,
		.shallow_depth = tally.shallow_depth / shallow,
		.deep_test_top = tally.deep_test_top / deep,
		.deep_updraft_top = tally.deep_updraft_top / deep,
		.deep_tall = tally.deep_tall / deep,
		.shallow_test_top = tally.shallow_test_top / shallow,
		.shallow_updraft_top = tally.shallow_updraft_top / shallow,
		.cloud_base = tally.cloud_base / std::max(tally.deep + tally.shallow, 1.0),
		.near_deep_threshold = tally.near_deep_threshold / std::max(
			tally.deep + tally.shallow,
			1.0
		),
		.deep_test_stops = shares_of(tally.deep_test_stops, deep),
		.deep_updraft_stops = shares_of(tally.deep_updraft_stops, deep),
		.shallow_test_stops = shares_of(tally.shallow_test_stops, shallow),
		.shallow_updraft_stops = shares_of(tally.shallow_updraft_stops, shallow),
	};
}

auto gse::weather::outcome_of(const convection_decision& decision) -> convection_outcome {
	if (const cloud_absence* absent = std::get_if<cloud_absence>(&decision)) {
		if (*absent == cloud_absence::no_base) {
			return convection_outcome::no_base;
		}
		return convection_outcome::no_buoyancy;
	}
	if (std::holds_alternative<deep_closure>(std::get<closed_convection>(decision).closure)) {
		return convection_outcome::deep;
	}
	return convection_outcome::shallow;
}

auto gse::weather::tally_ground_class(ground_class_tally& tally, const column& stepped, const cell_sample& sample, const column_world& world, const model_constants& constants, const time_t<double> step) -> void {
	const column_base& base = stepped.base;
	const air_column& air = stepped.air;
	const column_workspace& work = stepped.work;
	const surface_record& surface = work.surface;
	const saturation_point saturated = saturation_over_mixed_phase(
		air.temperature.front(),
		layer_pressure(air, 0),
		vapour_share(world.air),
		constants.clouds.phases
	);

	tally.samples += 1.0;
	tally.potential += surface.potential * step;
	tally.drawn.store += surface.drawn.store;
	tally.drawn.transpired += surface.drawn.transpired;
	tally.drawn.soil += surface.drawn.soil;
	tally.drawn.snow += surface.drawn.snow;
	tally.skin_warmth += sample.skin - melting_point();
	tally.screen_warmth += base.screen_temperature - melting_point();
	tally.air_vapour_pressure += sample.air_vapour_pressure;
	tally.relative_humidity += air.vapour.front() / saturated.humidity;
	tally.cloud_cover += sample.cloud_cover;
	tally.outcomes[std::to_underlying(outcome_of(work.convection.decision))] += 1.0;
	if (const closed_convection* closing = std::get_if<closed_convection>(&work.convection.decision)) {
		tally.cloud_base += work.edge_height[closing->cloud.base];
		if (const deep_closure* deep = std::get_if<deep_closure>(&closing->closure)) {
			tally.deep_available += deep->available;
		}
	}
}

auto gse::weather::close_ground_class(ground_class_tally& tally, const column_base& base, const column_stores& stores, const model_constants& constants) -> void {
	const column_budget& budget = base.budget;
	tally.cells += 1.0;
	tally.precipitation += total_of(budget.precipitation);
	tally.convective += budget.precipitation.convective;
	tally.snowfall += ice_of(budget.precipitation);
	tally.evaporation += budget.evaporation;
	tally.runoff += budget.runoff;
	tally.air_water_change += stores.air.water - budget.opening.air.water;
	tally.air_water += stores.air.water;
	tally.sensible += budget.sensible;
	tally.latent += budget.latent;
	tally.surface_sunlight += budget.surface_sunlight;
	tally.surface_longwave_down += budget.surface_longwave_down;
	const std::optional<snowpack> lying = snow_of(base.ground);
	tally.snow_water += lying.transform(&snowpack::water).value_or(mass_per_area{});
	if (const soil_ground* soil = std::get_if<soil_ground>(&base.ground)) {
		const surface_water held = soil->surface;
		tally.soil_water += soil_water_of(*soil);
		tally.surface_store += held.liquid + held.ice;
		tally.soil_wetness += soil_wetness_of(*soil, constants);
	}
}

auto gse::weather::land_sea_row_of(const ground_class_tally& tally, const instant at, const std::size_t row, const angle_t<double> latitude, const cell_ground ground, const time_t<double> span) -> land_sea_row {
	const density_t<double> water = liquid_water_density();
	const double cells = tally.cells;
	const double samples = tally.samples;
	const double closed = tally.outcomes[std::to_underlying(convection_outcome::shallow)] + tally.outcomes[std::to_underlying(convection_outcome::deep)];
	const auto rate = [&](const mass_per_area mass) -> velocity_t<double> {
		return mass / water / span / cells;
	};
	const auto flux = [&](const energy_per_area energy) -> irradiance_t<double> {
		return energy / span / cells;
	};
	land_sea_row out{
		.at = at,
		.row = row,
		.latitude = latitude,
		.ground = ground,
		.cells = static_cast<std::size_t>(cells),
		.span = span,
		.precipitation = rate(tally.precipitation),
		.convective_precipitation = rate(tally.convective),
		.snowfall = rate(tally.snowfall),
		.evaporation = rate(tally.evaporation),
		.store_evaporation = rate(tally.drawn.store),
		.transpiration = rate(tally.drawn.transpired),
		.soil_evaporation = rate(tally.drawn.soil),
		.snow_evaporation = rate(tally.drawn.snow),
		.potential_evaporation = rate(tally.potential),
		.runoff = rate(tally.runoff),
		.air_water_change = rate(tally.air_water_change),
		.air_water = tally.air_water / water / cells,
		.soil_water = tally.soil_water / water / cells,
		.surface_store = tally.surface_store / water / cells,
		.soil_wetness = tally.soil_wetness / cells,
		.snow_water = tally.snow_water / water / cells,
		.skin_temperature = melting_point() + tally.skin_warmth / samples,
		.screen_temperature = melting_point() + tally.screen_warmth / samples,
		.air_vapour_pressure = tally.air_vapour_pressure / samples,
		.relative_humidity = tally.relative_humidity / samples,
		.cloud_cover = tally.cloud_cover / samples,
		.sensible = flux(tally.sensible),
		.latent = flux(tally.latent),
		.surface_sunlight = flux(tally.surface_sunlight),
		.surface_longwave_down = flux(tally.surface_longwave_down),
		.cloud_base = tally.cloud_base / std::max(closed, 1.0),
		.deep_available = tally.deep_available / std::max(
			tally.outcomes[std::to_underlying(convection_outcome::deep)],
			1.0
		),
	};
	std::ranges::transform(
		tally.outcomes,
		out.outcomes.begin(),
		[&](const double count) {
			return count / samples;
		}
	);
	return out;
}

auto gse::weather::shares_of(const stop_shares& counts, const double samples) -> stop_shares {
	stop_shares shares;
	std::ranges::transform(
		counts,
		shares.begin(),
		[&](const double count) {
			return count / samples;
		}
	);
	return shares;
}

auto gse::weather::close_heating(heating_tally& heating, const global_model& model, const instant at, const time_t<double> span, climate_trace& record) -> void {
	const sphere_grid& grid = model.grid;
	const double columns = static_cast<double>(grid.columns);
	const auto rate = [&](const temperature_difference_t<double> warming) -> heating_rate_t<double> {
		return warming / columns / span;
	};
	const auto water_rate_of = [&](const layer_change& change) -> water_rate {
		return {
			.vapour = change.vapour / columns / span,
			.cloud_water = change.cloud_water / columns / span,
			.cloud_ice = change.cloud_ice / columns / span,
			.cloud_fraction = change.cloud_fraction / columns / span,
		};
	};
	for (std::size_t row = 0; row < grid.rows; ++row) {
		for (std::size_t layer = 0; layer < grid.layers; ++layer) {
			layer_heating& held = heating.layers[row * grid.layers + layer];
			heating_row out{
				.at = at,
				.row = row,
				.latitude = grid.cell_latitude[row],
				.layer = layer,
				.share = grid.levels.layer_share[layer],
				.temperature = melting_point() + held.warmth / held.samples,
				.dynamics = rate(held.carried.temperature),
				.fixer = rate(held.fixer),
				.vapour = held.vapour / held.samples,
				.saturation_ratio = held.saturation_ratio / held.samples,
				.cloud_water = held.cloud_water / held.samples,
				.cloud_ice = held.cloud_ice / held.samples,
				.cloud_fraction = held.cloud_fraction / held.samples,
				.carried_water = water_rate_of(held.carried),
				.shallow_convection = rate(held.shallow_convection.temperature),
				.shallow_convection_water = water_rate_of(held.shallow_convection),
				.stratiform_formed = held.stratiform_formed / columns / span,
				.convective_formed = held.convective_formed / columns / span,
				.total_water_ratio = held.total_water_ratio / held.samples,
				.omega = held.sunk / columns / span,
				.clipped_overcast = held.clipped_overcast / held.samples,
				.warmed_clear = held.warmed_clear / held.samples,
				.cloud = cloud_rates_of(held.cloud, columns * span),
				.depths = {
					.dry = held.depths.dry / held.samples,
					.lines = held.depths.lines / held.samples,
					.continuum = held.depths.continuum / held.samples,
					.cloud = held.depths.cloud / held.samples,
				},
				.ice_radius = held.ice_radius / held.samples,
			};
			temperature_difference_t<double> total = held.carried.temperature + held.fixer;
			for (std::size_t stage = 0; stage < heating_stages; ++stage) {
				out.stages[stage] = rate(held.stages[stage].temperature);
				out.stage_water[stage] = water_rate_of(held.stages[stage]);
				total += held.stages[stage].temperature;
			}
			out.total = rate(total);
			record.heating.push_back(out);
			held = {};
		}
		convection_tally& convection = heating.convection[row];
		record.convection.push_back(
			convection_row_of(convection, at, row, grid.cell_latitude[row])
		);
		convection = {};
		surface_tally& surface = heating.surface[row];
		record.surface.push_back(surface_row_of(surface, at, row, grid.cell_latitude[row]));
		surface = {};
		for (const cell_ground ground : enum_values<cell_ground>()) {
			for (std::size_t hour = 0; hour < solar_hours; ++hour) {
				diurnal_tally& diurnal = heating.diurnal[diurnal_at(row, ground, hour)];
				if (diurnal.samples > 0.0) {
					record.diurnal.push_back(
						diurnal_row_of(diurnal, at, row, grid.cell_latitude[row], ground, hour)
					);
				}
				diurnal = {};
			}
		}
	}
}

auto gse::weather::climate_interval() -> time_t<double> {
	return days(1.0);
}

auto gse::weather::map_interval(const planetary_system& system) -> time_t<double> {
	return year_of(system) / map_parts_per_year;
}

auto gse::weather::moist_physics_of(const planetary_system& system, const global_model& model, water_shares water, std::vector<column_base> bases, const sea_motion sea) -> moist_physics {
	const sphere_grid& grid = model.grid;
	const model_constants constants{};
	const std::size_t cell_levels = grid.layers * grid.rows * grid.columns;

	moist_physics physics{
		.system = system,
		.world = column_world_of(system),
		.water = std::move(water),
		.transport = make_transport_workspace(grid),
		.bases = std::move(bases),
		.spreading = sea == sea_motion::spreading ? std::optional(make_sea_spreading(grid)) : std::nullopt,
		.opening_wind = std::vector(grid.rows, std::vector<wind_vector>(grid.layers)),
		.east_change = std::vector<velocity_t<double>>(cell_levels),
		.north_change = std::vector<velocity_t<double>>(cell_levels),
		.tallies = std::vector<climate_tally>(grid.rows),
		.map = std::vector<map_tally>(grid.rows * grid.columns),
		.grounds = cell_surfaces_of(grid, model.world.surface, constants.surface) | std::views::transform(&cell_surface::ground) | std::ranges::to<std::vector>(),
		.classes = std::vector<ground_class_tally>(grid.rows * cell_grounds),
		.crossings = std::vector<crossing_tally>(corner_rows(grid) * grid.layers),
		.row_energy = std::vector<energy_t<double>>(grid.rows),
		.sinking = std::vector<pressure_t<double>>(cell_levels),
	};
	physics.opening_motion = motion_energy(physics, model, row_schedule::in_turn);
	physics.opening_surface = surface_potential(model);
	physics.stepped_energy = air_heat(physics, model, row_schedule::in_turn) + physics.opening_motion;
	for (std::size_t row = 0; row < grid.rows; ++row) {
		physics.scratch.push_back(make_column(grid.levels, constants));
	}
	reopen_intervals(physics, model);
	return physics;
}

auto gse::weather::reopen_intervals(moist_physics& physics, const global_model& model) -> void {
	const sphere_grid& grid = model.grid;
	const model_constants constants{};
	column& opened = physics.scratch.front();
	for (std::size_t row = 0; row < grid.rows; ++row) {
		for (std::size_t column = 0; column < grid.columns; ++column) {
			const std::size_t cell = cell_at(grid, row, column);
			gather_cell(model, physics.water, row, column, opened.air);
			opened.base = std::move(physics.bases[cell]);
			open_interval(opened, physics.world, constants);
			physics.bases[cell] = std::move(opened.base);
		}
	}
}

auto gse::weather::step_moist_physics(moist_physics& physics, global_model& model, const time_t<double> from, const time_t<double> step, const row_schedule schedule) -> void {
	const sphere_grid& grid = model.grid;
	const energy_t<double> opening_motion = motion_energy(physics, model, schedule);
	const energy_t<double> opening_heat = air_heat(physics, model, schedule);
	physics.split.dynamics += opening_heat + opening_motion - physics.stepped_energy;

	carry_water(model, physics.water, physics.transport, schedule);
	for_each_row(
		corner_rows(grid),
		schedule,
		[&](const std::size_t row) {
			tally_crossings(physics, model, row);
		}
	);
	const energy_t<double> carried_heat = air_heat(physics, model, schedule);
	physics.split.transport += carried_heat - opening_heat;

	const temperature_difference_t<double> restored = restore_energy(
		physics,
		model,
		physics.stepped_energy - carried_heat - opening_motion
	);
	if (physics.heating) {
		physics.heating->fixer += restored;
	}
	physics.split.fixer += air_heat(physics, model, schedule) - carried_heat;
	std::ranges::transform(
		physics.sinking,
		model.work.transferred.sunk,
		physics.sinking.begin(),
		std::plus{}
	);

	if (++physics.carried_steps == dynamics_steps_per_physics) {
		physics.carried_steps = 0;
		const time_t<double> physics_step = step * static_cast<double>(dynamics_steps_per_physics);
		const time_t<double> physics_from = from + step - physics_step;
		const auto sights = star_sights(physics.system, physics_from + physics_step * 0.5);
		for_each_row(
			grid.rows,
			schedule,
			[&](const std::size_t row) {
				step_physics_row(physics, model, sights, physics_from, physics_step, row);
			}
		);
		if (physics.spreading) {
			spread_sea(
				*physics.spreading,
				physics.bases,
				physics.tallies,
				model,
				physics.world.ocean.surface_layer_depth,
				physics_step,
				schedule
			);
		}
		for_each_row(
			corner_rows(grid),
			schedule,
			[&](const std::size_t row) {
				finish_corner_row(physics, model, row);
			}
		);
		std::ranges::fill(physics.sinking, pressure_t<double>{});
		if (physics.heating) {
			physics.heating->fixer = {};
		}
	}

	const energy_t<double> closing_motion = motion_energy(physics, model, schedule);
	physics.split.physics_motion += closing_motion - opening_motion;
	physics.stepped_energy = air_heat(physics, model, schedule) + closing_motion;
}

auto gse::weather::climate_row_of(const climate_tally& tally, const instant at, const std::size_t row, const angle_t<double> latitude, const time_t<double> span) -> climate_row {
	const double samples = tally.samples;
	const density_t<double> water = liquid_water_density();
	return {
		.at = at,
		.row = row,
		.latitude = latitude,
		.span = span,
		.sea_temperature = tally.sea_samples > 0.0 ? std::optional(melting_point() + tally.sea_warmth / tally.sea_samples) : std::nullopt,
		.skin_temperature = melting_point() + tally.skin_warmth / samples,
		.screen_temperature = melting_point() + tally.screen_warmth / samples,
		.air_temperature = melting_point() + tally.air_warmth / samples,
		.cloud_cover = tally.cloud_cover / samples,
		.low_cloud_cover = tally.low_cloud_cover / samples,
		.middle_cloud_cover = tally.middle_cloud_cover / samples,
		.high_cloud_cover = tally.high_cloud_cover / samples,
		.sea_ice_cover = tally.sea_ice_cover / samples,
		.sea_ice = tally.sea_ice / samples / water,
		.vapour = tally.vapour / samples / water,
		.highest_convective_top = tally.highest_convective_top,
		.deep_convection_share = tally.deep_convection / samples,
		.sea_spreading = tally.sea_spreading / samples,
		.finite = tally.finite,
		.surface_temperature = melting_point() + tally.surface_warmth / samples,
		.clear_surface_longwave_down = tally.clear_surface_longwave_down / samples,
		.dry_surface_longwave_down = tally.dry_surface_longwave_down / samples,
		.air_vapour_pressure = tally.air_vapour_pressure / samples,
		.cloud_phases = tally.phase_samples > 0.0 ? std::optional(cloud_longwave_split{
			.ice_top = tally.cloud_phases.ice_top / tally.phase_samples,
			.liquid_top = tally.cloud_phases.liquid_top / tally.phase_samples,
			.ice_surface = tally.cloud_phases.ice_surface / tally.phase_samples,
			.liquid_surface = tally.cloud_phases.liquid_surface / tally.phase_samples,
		}) : std::nullopt,
	};
}

auto gse::weather::close_climate(moist_physics& physics, const global_model& model, const instant at, climate_trace& record) -> void {
	const time_t<double> span = physics.bases.front().budget.span;
	if (span <= time_t<double>{}) {
		return;
	}

	trace::scope_guard _{ trace_id<"weather::physics_climate">() };
	const sphere_grid& grid = model.grid;
	const model_constants constants{};
	const density_t<double> water = liquid_water_density();
	const double count = static_cast<double>(grid.columns);
	column& closing = physics.scratch.front();

	energy_t<double> top;
	energy_t<double> dissipation;
	energy_t<double> air_change;
	energy_t<double> ground_change;
	mass_t<double> precipitation;
	mass_t<double> evaporation;
	mass_t<double> water_change;
	mass_t<double> air_water;
	area_t<double> globe;
	product_t<temperature_difference_t<double>, area_t<double>> skin_warmth;

	for (std::size_t row = 0; row < grid.rows; ++row) {
		const climate_tally& tally = physics.tallies[row];
		const area_t<double> area = grid.cell_area[row];
		climate_row out = climate_row_of(tally, at, row, grid.cell_latitude[row], span);
		for (std::size_t column = 0; column < grid.columns; ++column) {
			const std::size_t cell = cell_at(grid, row, column);
			gather_cell(model, physics.water, row, column, closing.air);
			closing.base = std::move(physics.bases[cell]);
			const column_budget& budget = closing.base.budget;
			const column_stores stores = stores_of(closing, physics.world, constants);
			close_map_day(physics.map[cell]);

			out.sunlight_in += budget.sunlight_in / span / count;
			out.sunlight_out += budget.sunlight_out / span / count;
			out.longwave_out += budget.longwave_out / span / count;
			out.clear_sunlight_out += budget.clear_sunlight_out / span / count;
			out.clear_longwave_out += budget.clear_longwave_out / span / count;
			out.surface_sunlight += budget.surface_sunlight / span / count;
			out.surface_longwave_down += budget.surface_longwave_down / span / count;
			out.surface_longwave_up += budget.surface_longwave_up / span / count;
			out.sensible += budget.sensible / span / count;
			out.latent += budget.latent / span / count;
			out.precipitation += total_of(budget.precipitation) / water / span / count;
			out.convective_precipitation += budget.precipitation.convective / water / span / count;
			out.snow += ice_of(budget.precipitation) / water / span / count;
			out.evaporation += budget.evaporation / water / span / count;

			top += (budget.sunlight_in - budget.sunlight_out - budget.longwave_out) * area;
			dissipation += budget.dissipation * area;
			air_change += (stores.air.energy - budget.opening.air.energy) * area;
			ground_change += (stores.ground_heat - budget.opening.ground_heat) * area;
			precipitation += total_of(budget.precipitation) * area;
			evaporation += budget.evaporation * area;
			water_change += (stores.air.water - budget.opening.air.water) * area;
			air_water += stores.air.water * area;
			globe += area;
			close_ground_class(
				physics.classes[row * cell_grounds + std::to_underlying(physics.grounds[cell])],
				closing.base,
				stores,
				constants
			);

			open_interval(closing, physics.world, constants);
			physics.bases[cell] = std::move(closing.base);
		}
		skin_warmth += (out.skin_temperature - melting_point()) * (area * count);
		record.rows.push_back(out);
		physics.tallies[row] = {};
		for (const cell_ground ground : enum_values<cell_ground>()) {
			ground_class_tally& sorted = physics.classes[row * cell_grounds + std::to_underlying(ground)];
			if (sorted.cells > 0.0) {
				record.land_sea.push_back(
					land_sea_row_of(sorted, at, row, grid.cell_latitude[row], ground, span)
				);
			}
			sorted = {};
		}
	}

	for (std::size_t row = 0; row < corner_rows(grid); ++row) {
		for (std::size_t layer = 0; layer < grid.layers; ++layer) {
			crossing_tally& tally = physics.crossings[row * grid.layers + layer];
			record.overturning.push_back(overturning_row_of(tally, model, at, row, layer, span));
			tally = {};
		}
	}

	if (physics.heating && physics.heating->closes == heating_close::with_climate) {
		close_heating(*physics.heating, model, at, span, record);
	}
	if (physics.cell) {
		record.cells.append_range(physics.cell->rows);
		physics.cell->rows.clear();
		record.grounds.append_range(physics.cell->grounds);
		physics.cell->grounds.clear();
	}

	const energy_t<double> motion = motion_energy(physics, model, row_schedule::in_turn);
	const energy_t<double> surface = surface_potential(model);
	const auto rate = [&](const energy_t<double> energy) -> irradiance_t<double> {
		return energy / globe / span;
	};
	const auto fall = [&](const mass_t<double> mass) -> velocity_t<double> {
		return mass / globe / water / span;
	};
	const irradiance_t<double> top_net = rate(top);
	const irradiance_t<double> air_storage = rate(air_change + surface - physics.opening_surface);
	const irradiance_t<double> ground_storage = rate(ground_change);
	const irradiance_t<double> motion_storage = rate(motion - physics.opening_motion);
	const velocity_t<double> water_rate = fall(water_change);
	record.budgets.push_back({
		.at = at,
		.span = span,
		.top_net = top_net,
		.air_storage = air_storage,
		.ground_storage = ground_storage,
		.motion_storage = motion_storage,
		.residual = top_net - air_storage - ground_storage - motion_storage,
		.dynamics = rate(physics.split.dynamics),
		.transport = rate(physics.split.transport),
		.fixer = rate(physics.split.fixer),
		.physics_motion = rate(physics.split.physics_motion),
		.dissipation = rate(dissipation),
		.coupling = rate(physics.split.physics_motion + dissipation),
		.precipitation = fall(precipitation),
		.evaporation = fall(evaporation),
		.water_change = water_rate,
		.water_residual = water_rate - (fall(evaporation) - fall(precipitation)),
		.air_water = air_water,
		.skin_temperature = melting_point() + skin_warmth / globe,
	});
	physics.opening_motion = motion;
	physics.opening_surface = surface;
	physics.split = {};
}
