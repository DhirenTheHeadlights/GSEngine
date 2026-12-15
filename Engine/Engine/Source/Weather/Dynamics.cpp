module gse.weather:dynamics_impl;

import std;

import gse.assert;
import gse.concurrency;
import gse.core;
import gse.diag;
import gse.math;

import :column;
import :dynamics;
import :fourier;
import :large_scale;
import :star_system;
import :thermodynamics;

namespace gse::weather {
	using geopotential = product_t<velocity_t<double>, velocity_t<double>>;

	struct corner_box {
		product_t<pressure_t<double>, area_t<double>> mass;
		pressure_t<double> pressure;
	};

	struct pressure_reach {
		inverse_length_t<double> east;
		inverse_length_t<double> north;
	};

	struct slow_wind_terms {
		acceleration_t<double> east_across;
		acceleration_t<double> north_across;
		acceleration_t<double> east_lifted;
		acceleration_t<double> north_lifted;
		acceleration_t<double> east_diffused;
		acceleration_t<double> north_diffused;
		inverse_time_t<double> planetary;
		inverse_time_t<double> metric;
	};

	struct fast_wind_terms {
		acceleration_t<double> east_spreading;
		acceleration_t<double> north_spreading;
		acceleration_t<double> east_pressure;
		acceleration_t<double> north_pressure;
	};

	struct slow_heating_terms {
		pressure_t<double> thickness;
		heating_rate_t<double> across;
		weighted_heating across_faces;
		heating_rate_t<double> left_behind;
		heating_rate_t<double> diffused;
	};

	struct fast_heating_terms {
		pressure_rate omega;
		heating_rate_t<double> lifted;
		heating_rate_t<double> compressed;
	};

	struct wind_term_rows {
		std::vector<acceleration_t<double>> east;
		std::vector<acceleration_t<double>> north;
	};

	struct wind_terms_of_row {
		wind_term_rows across;
		wind_term_rows lifted;
		wind_term_rows planetary;
		wind_term_rows metric;
		wind_term_rows diffused;
		wind_term_rows pressure;
		wind_term_rows spreading;
	};

	struct heat_terms_of_row {
		std::vector<heating_rate_t<double>> across;
		std::vector<heating_rate_t<double>> lifted;
		std::vector<heating_rate_t<double>> compressed;
		std::vector<heating_rate_t<double>> diffused;
	};

	template <typename Value>
	auto smooth_layers(
		const sphere_grid& grid,
		const row_filter& filter,
		std::span<const Value> source,
		std::span<Value> filtered,
		strided_rows rows,
		std::span<std::complex<double>> scratch
	) -> void;

	template <typename Sink>
	auto measure_slow_wind(
		const global_model& model,
		std::size_t row,
		time_t<double> damping_time,
		Sink&& sink
	) -> void;

	template <typename Sink>
	auto measure_fast_wind(
		const global_model& model,
		std::size_t row,
		double divergence_damping,
		time_t<double> step,
		Sink&& sink
	) -> void;

	template <typename Sink>
	auto measure_slow_heating(
		const global_model& model,
		std::size_t row,
		time_t<double> damping_time,
		Sink&& sink
	) -> void;

	template <typename Sink>
	auto measure_fast_heating(
		const global_model& model,
		std::size_t row,
		Sink&& sink
	) -> void;

	template <typename Lhs, typename Rhs>
	auto eddy_covariance(
		std::span<const Lhs> lhs,
		std::span<const Rhs> rhs
	) -> decltype((std::declval<Lhs>() - std::declval<Lhs>()) * (std::declval<Rhs>() - std::declval<Rhs>()));

	auto cell_thickness(
		const global_model& model,
		std::size_t layer,
		std::size_t row,
		std::size_t column
	) -> pressure_t<double>;

	auto filter_face_heating(
		global_model& model,
		std::size_t row
	) -> void;

	auto face_heating_rate(
		const global_model& model,
		std::size_t layer,
		std::size_t row,
		std::size_t column
	) -> heating_rate_t<double>;

	auto corner_box_of(
		const global_model& model,
		std::size_t row,
		std::size_t column
	) -> corner_box;

	auto corner_reach(
		const sphere_grid& grid,
		std::size_t row,
		const corner_box& box
	) -> pressure_reach;

	auto log_pressure_step(
		std::span<const pressure_t<double>> surface_pressure,
		std::size_t from,
		std::size_t to
	) -> double;

	auto face_push(
		const global_model& model,
		std::size_t from,
		std::size_t to,
		double log_step
	) -> geopotential;

	auto local_rows(
		const sphere_grid& grid
	) -> strided_rows;

	template <typename Value>
	auto layer_of(
		const sphere_grid& grid,
		std::span<const Value> values,
		std::size_t layer
	) -> std::span<const Value>;

	auto wind_balances_of(
		const sphere_grid& grid,
		const row_filter& filter,
		std::span<const velocity_t<double>> east,
		std::span<const velocity_t<double>> north,
		const wind_term_rows& term,
		std::span<std::complex<double>> scratch
	) -> std::vector<wind_balance>;

	auto heat_balances_of(
		const sphere_grid& grid,
		std::span<const temperature_t<double>> temperature,
		std::span<const heating_rate_t<double>> raw,
		std::span<const heating_rate_t<double>> applied,
		std::span<std::complex<double>> scratch
	) -> std::vector<heat_balance>;

	auto refresh_workspace(
		global_model& model
	) -> void;

	auto add_dynamics_wind_rows(
		std::vector<dynamics_wind_row>& rows,
		const global_model& model,
		const dynamics_constants& constants,
		instant at,
		std::size_t row
	) -> void;

	auto add_dynamics_heat_rows(
		std::vector<dynamics_heat_row>& rows,
		const global_model& model,
		const dynamics_constants& constants,
		instant at,
		std::size_t row
	) -> void;
}

template <typename Value>
auto gse::weather::smooth_layers(const sphere_grid& grid, const row_filter& filter, const std::span<const Value> source, const std::span<Value> filtered, const strided_rows rows, const std::span<std::complex<double>> scratch) -> void {
	trace::scope_guard _{ trace_id<"weather::dynamics_filter">() };
	if (filter) {
		filter_rows(grid.fourier, std::span<const double>(*filter), source, filtered, rows, scratch);
		return;
	}
	for (std::size_t layer = 0; layer < rows.count; ++layer) {
		const std::size_t first = rows.first + layer * rows.stride;
		std::ranges::copy(source.subspan(first, grid.columns), filtered.subspan(first, grid.columns).begin());
	}
}

template <typename Sink>
auto gse::weather::measure_slow_wind(const global_model& model, const std::size_t row, const time_t<double> damping_time, Sink&& sink) -> void {
	const sphere_grid& grid = model.grid;
	const global_world& world = model.world;
	const global_state& state = model.state;
	const dynamics_workspace& work = model.work;
	const time_t<double> damping = damping_time * 16.0;
	const angle_t<double> latitude = grid.corner_latitude[row];
	const inverse_time_t<double> planetary = world.rotation * (2.0 * sin(latitude));
	const double slope = tan(latitude);
	const std::size_t rows = corner_rows(grid);

	for (std::size_t layer = 0; layer < grid.layers; ++layer) {
		for (std::size_t column = 0; column < grid.columns; ++column) {
			const std::size_t at = corner_level_at(grid, layer, row, column);
			const std::size_t east = corner_level_at(grid, layer, row, east_of(grid, column));
			const std::size_t west = corner_level_at(grid, layer, row, west_of(grid, column));
			const std::size_t north = row + 1 < rows ? corner_level_at(grid, layer, row + 1, column) : at;
			const std::size_t south = row > 0 ? corner_level_at(grid, layer, row - 1, column) : at;
			const std::size_t below = layer > 0 ? corner_level_at(grid, layer - 1, row, column) : at;
			const std::size_t over = layer + 1 < grid.layers ? corner_level_at(grid, layer + 1, row, column) : at;

			const auto mass = corner_mass(model, layer, row, column);
			const layer_flux out_east = corner_east_flux(model, layer, row, column);
			const layer_flux in_west = corner_east_flux(model, layer, row, west_of(grid, column));
			const layer_flux out_north = corner_south_flux(model, layer, row + 1, column);
			const layer_flux in_south = corner_south_flux(model, layer, row, column);
			const layer_flux rising_in = corner_rising(model, layer, row, column);
			const layer_flux rising_out = corner_rising(model, layer + 1, row, column);

			const auto across = [&](const std::vector<velocity_t<double>>& wind) -> acceleration_t<double> {
				const velocity_t<double> here = wind[at];
				const auto carried = out_east * (wind[east] - here) - in_west * (wind[west] - here) + out_north * (wind[north] - here) - in_south * (wind[south] - here);
				return -carried * 0.5 / mass;
			};
			const auto lifted = [&](const std::vector<velocity_t<double>>& wind) -> acceleration_t<double> {
				const velocity_t<double> here = wind[at];
				return (rising_in * (wind[below] - here) - rising_out * (wind[over] - here)) * 0.5 / mass;
			};
			const auto diffused = [&](const std::vector<velocity_t<double>>& curvature) -> acceleration_t<double> {
				const velocity_t<double> bent = (curvature[east] - curvature[at]) + (curvature[west] - curvature[at]) + (curvature[north] - curvature[at]) + (curvature[south] - curvature[at]);
				return -bent / damping;
			};

			sink(at, slow_wind_terms{
				.east_across = across(state.east),
				.north_across = across(state.north),
				.east_lifted = lifted(state.east),
				.north_lifted = lifted(state.north),
				.east_diffused = diffused(work.east_curvature),
				.north_diffused = diffused(work.north_curvature),
				.planetary = planetary,
				.metric = state.east[at] * slope / world.radius,
			});
		}
	}
}

template <typename Sink>
auto gse::weather::measure_fast_wind(const global_model& model, const std::size_t row, const double divergence_damping, const time_t<double> step, Sink&& sink) -> void {
	const sphere_grid& grid = model.grid;
	const dynamics_workspace& work = model.work;
	const length_t<double> zonal = grid.corner_spacing[row];
	const length_t<double> narrowest = std::min(zonal, grid.meridional_spacing);
	const auto spreading_reach = narrowest * narrowest * (divergence_damping / step);
	const std::vector<inverse_time_t<double>>& spreading = work.spreading;

	for (std::size_t column = 0; column < grid.columns; ++column) {
		const std::size_t east = east_of(grid, column);
		const pressure_reach reach = corner_reach(grid, row, corner_box_of(model, row, column));
		const double south_step = work.east_log_steps[cell_at(grid, row, column)];
		const double north_step = work.east_log_steps[cell_at(grid, row + 1, column)];
		const double west_step = work.north_log_steps[cell_at(grid, row, column)];
		const double east_step = work.north_log_steps[cell_at(grid, row, east)];

		for (std::size_t layer = 0; layer < grid.layers; ++layer) {
			const std::size_t south_west = cell_level_at(grid, layer, row, column);
			const std::size_t south_east = cell_level_at(grid, layer, row, east);
			const std::size_t north_west = cell_level_at(grid, layer, row + 1, column);
			const std::size_t north_east = cell_level_at(grid, layer, row + 1, east);

			const inverse_time_t<double> spread_east = ((spreading[south_east] + spreading[north_east]) - (spreading[south_west] + spreading[north_west])) * 0.5;
			const inverse_time_t<double> spread_north = ((spreading[north_west] + spreading[north_east]) - (spreading[south_west] + spreading[south_east])) * 0.5;
			const geopotential push_east = (face_push(model, south_west, south_east, south_step) + face_push(model, north_west, north_east, north_step)) * 0.5;
			const geopotential push_north = (face_push(model, south_west, north_west, west_step) + face_push(model, south_east, north_east, east_step)) * 0.5;

			sink(corner_level_at(grid, layer, row, column), fast_wind_terms{
				.east_spreading = spreading_reach * spread_east / zonal,
				.north_spreading = spreading_reach * spread_north / grid.meridional_spacing,
				.east_pressure = -push_east * reach.east,
				.north_pressure = -push_north * reach.north,
			});
		}
	}
}

template <typename Sink>
auto gse::weather::measure_slow_heating(const global_model& model, const std::size_t row, const time_t<double> damping_time, Sink&& sink) -> void {
	const sphere_grid& grid = model.grid;
	const global_state& state = model.state;
	const dynamics_workspace& work = model.work;
	const std::vector<temperature_t<double>>& temperature = state.temperature;
	const std::vector<temperature_difference_t<double>>& curvature = work.temperature_curvature;
	const std::vector<double>& pressure_curvature = work.log_pressure_curvature;
	const time_t<double> damping = damping_time * 16.0;

	for (std::size_t layer = 0; layer < grid.layers; ++layer) {
		for (std::size_t column = 0; column < grid.columns; ++column) {
			const std::size_t at = cell_level_at(grid, layer, row, column);
			const std::size_t east = cell_level_at(grid, layer, row, east_of(grid, column));
			const std::size_t west = cell_level_at(grid, layer, row, west_of(grid, column));
			const std::size_t north = row + 1 < grid.rows ? cell_level_at(grid, layer, row + 1, column) : at;
			const std::size_t south = row > 0 ? cell_level_at(grid, layer, row - 1, column) : at;
			const auto warmth_at = [&](const std::size_t level) -> temperature_difference_t<double> {
				return temperature[level] - temperature_t<double>{};
			};
			const temperature_difference_t<double> warmth = warmth_at(at);

			const pressure_t<double> thickness = cell_thickness(model, layer, row, column);
			const layer_flux carried_east = carried_east_flux(model, layer, row, column);
			const layer_flux carried_west = carried_east_flux(model, layer, row, west_of(grid, column));
			const layer_flux raw_east = east_face_flux(model, layer, row, column);
			const layer_flux raw_west = east_face_flux(model, layer, row, west_of(grid, column));
			const layer_flux north_flux = north_face_flux(model, layer, row, column);
			const layer_flux south_flux = row > 0 ? north_face_flux(model, layer, row - 1, column) : layer_flux{};
			const auto carried = carried_east * (warmth_at(east) - warmth) - carried_west * (warmth_at(west) - warmth) + north_flux * (warmth_at(north) - warmth) - south_flux * (warmth_at(south) - warmth);
			const auto faces = raw_east * (warmth_at(east) + warmth) - raw_west * (warmth_at(west) + warmth) + north_flux * (warmth_at(north) + warmth) - south_flux * (warmth_at(south) + warmth);
			const layer_flux outflow = carried_east - carried_west + north_flux - south_flux;

			const temperature_difference_t<double> bent = (curvature[east] - curvature[at]) + (curvature[west] - curvature[at]) + (curvature[north] - curvature[at]) + (curvature[south] - curvature[at]);
			const std::size_t cell = cell_at(grid, row, column);
			const std::size_t east_cell = cell_at(grid, row, east_of(grid, column));
			const std::size_t west_cell = cell_at(grid, row, west_of(grid, column));
			const std::size_t north_cell = row + 1 < grid.rows ? cell_at(grid, row + 1, column) : cell;
			const std::size_t south_cell = row > 0 ? cell_at(grid, row - 1, column) : cell;
			const double bent_pressure = (pressure_curvature[east_cell] - pressure_curvature[cell]) + (pressure_curvature[west_cell] - pressure_curvature[cell]) + (pressure_curvature[north_cell] - pressure_curvature[cell]) + (pressure_curvature[south_cell] - pressure_curvature[cell]);
			sink(at, slow_heating_terms{
				.thickness = thickness,
				.across = -carried * 0.5 / (thickness * grid.cell_area[row]),
				.across_faces = -faces * 0.5 / grid.cell_area[row],
				.left_behind = warmth * outflow / (thickness * grid.cell_area[row]),
				.diffused = -(bent - work.layer_lapse[layer] * bent_pressure) / damping,
			});
		}
	}
}

template <typename Sink>
auto gse::weather::measure_fast_heating(const global_model& model, const std::size_t row, Sink&& sink) -> void {
	const sphere_grid& grid = model.grid;
	const global_state& state = model.state;
	const dynamics_workspace& work = model.work;
	const sigma_levels& levels = grid.levels;
	const double heat_share = model.world.air.specific_gas_constant / model.world.air.specific_heat;

	for (std::size_t column = 0; column < grid.columns; ++column) {
		const pressure_t<double> surface = state.surface_pressure[cell_at(grid, row, column)];
		pressure_rate above;
		for (std::size_t layer = grid.layers; layer-- > 0;) {
			const std::size_t at = cell_level_at(grid, layer, row, column);
			const pressure_rate divergence = work.divergence[at];
			const pressure_t<double> thickness = surface * (levels.edge_share[layer] - levels.edge_share[layer + 1]);
			const pressure_rate climbed = layer + 1 < grid.layers ? above * levels.layer_climb[layer] : pressure_rate{};
			const inverse_time_t<double> relative_omega = (work.log_pressure_advection[at] - climbed - divergence * levels.middle_climb[layer]) / thickness;
			above += divergence;

			const temperature_t<double> temperature = state.temperature[at];
			const temperature_t<double> below = layer > 0 ? state.temperature[cell_level_at(grid, layer - 1, row, column)] : temperature;
			const temperature_t<double> over = layer + 1 < grid.layers ? state.temperature[cell_level_at(grid, layer + 1, row, column)] : temperature;
			const pressure_rate rising_in = work.upward[cell_edge_at(grid, layer, row, column)];
			const pressure_rate rising_out = work.upward[cell_edge_at(grid, layer + 1, row, column)];
			sink(at, fast_heating_terms{
				.omega = relative_omega * (surface * levels.layer_share[layer]),
				.lifted = (rising_in * (below - temperature) - rising_out * (over - temperature)) * 0.5 / thickness,
				.compressed = relative_omega * heat_share * temperature,
			});
		}
	}
}

template <typename Lhs, typename Rhs>
auto gse::weather::eddy_covariance(const std::span<const Lhs> lhs, const std::span<const Rhs> rhs) -> decltype((std::declval<Lhs>() - std::declval<Lhs>()) * (std::declval<Rhs>() - std::declval<Rhs>())) {
	using left_spread = decltype(std::declval<Lhs>() - std::declval<Lhs>());
	using right_spread = decltype(std::declval<Rhs>() - std::declval<Rhs>());
	const double count = static_cast<double>(lhs.size());
	left_spread left_mean;
	right_spread right_mean;
	decltype(left_spread{} * right_spread{}) product;
	for (std::size_t column = 0; column < lhs.size(); ++column) {
		const left_spread left = lhs[column] - lhs[0];
		const right_spread right = rhs[column] - rhs[0];
		left_mean += left;
		right_mean += right;
		product += left * right;
	}
	return product / count - (left_mean / count) * (right_mean / count);
}

template <typename Value>
auto gse::weather::layer_of(const sphere_grid& grid, const std::span<const Value> values, const std::size_t layer) -> std::span<const Value> {
	return values.subspan(layer * grid.columns, grid.columns);
}

auto gse::weather::global_world_of(const planetary_system& system) -> global_world {
	return {
		.radius = system.radius,
		.gravity = surface_gravity(system),
		.rotation = rotation_rate(system.rotation) / radians(1.0),
		.air = system.atmosphere,
		.surface = system.surface,
	};
}

auto gse::weather::mean_surface_pressure(const planetary_system& system) -> pressure_t<double> {
	return system.atmosphere_mass * surface_gravity(system) / (system.radius * system.radius * (4.0 * std::numbers::pi));
}

auto gse::weather::make_sphere_grid(const dynamics_constants& constants, const length_t<double> radius) -> sphere_grid {
	const std::size_t columns = constants.columns;
	const std::size_t rows = constants.rows;
	const std::size_t layers = constants.layers;

	sphere_grid grid{
		.columns = columns,
		.rows = rows,
		.layers = layers,
		.levels = make_sigma_levels(layers, constants.level_stretch),
		.zonal_step = full_turn() / static_cast<double>(columns),
		.meridional_step = full_turn() * 0.5 / static_cast<double>(rows),
		.fourier = make_fourier_plan(columns),
	};

	const double zonal_radians = grid.zonal_step / radians(1.0);
	const double meridional_radians = grid.meridional_step / radians(1.0);
	grid.meridional_spacing = radius * meridional_radians;
	grid.narrowest_spacing = std::min(grid.meridional_spacing, radius * (cos(constants.filter_latitude) * zonal_radians));

	const auto latitude_at = [&](const double steps) {
		return grid.meridional_step * (steps - static_cast<double>(rows) * 0.5);
	};
	for (std::size_t row = 0; row < rows; ++row) {
		const angle_t<double> latitude = latitude_at(static_cast<double>(row) + 0.5);
		const double band = sin(latitude_at(static_cast<double>(row + 1))) - sin(latitude_at(static_cast<double>(row)));
		grid.cell_latitude.push_back(latitude);
		grid.cell_area.push_back(radius * radius * (zonal_radians * band));
		grid.cell_filter.push_back(polar_filter(latitude, columns, constants.filter_latitude));
	}
	for (std::size_t row = 0; row + 1 < rows; ++row) {
		const angle_t<double> latitude = latitude_at(static_cast<double>(row + 1));
		grid.corner_latitude.push_back(latitude);
		grid.corner_spacing.push_back(radius * (cos(latitude) * zonal_radians));
		grid.corner_filter.push_back(polar_filter(latitude, columns, constants.filter_latitude));
	}
	return grid;
}

auto gse::weather::make_global_model(const dynamics_constants& constants, const global_world& world) -> global_model {
	global_model model{
		.grid = make_sphere_grid(constants, world.radius),
		.world = world,
	};
	const sphere_grid& grid = model.grid;
	const std::size_t cells = grid.rows * grid.columns;
	const std::size_t cell_levels = grid.layers * cells;
	const std::size_t corners = corner_rows(grid) * grid.columns;
	const std::size_t corner_levels = grid.layers * corners;

	model.surface_height = cell_surfaces_of(grid, world.surface, model_constants{}.surface) | std::views::transform(&cell_surface::height) | std::ranges::to<std::vector>();
	model.state = global_state{
		.surface_pressure = std::vector<pressure_t<double>>(cells),
		.temperature = std::vector<temperature_t<double>>(cell_levels),
		.east = std::vector<velocity_t<double>>(corner_levels),
		.north = std::vector<velocity_t<double>>(corner_levels),
	};

	dynamics_workspace& work = model.work;
	work.opening = model.state;
	work.next_surface_pressure.resize(cells);
	work.east_flux.resize(corner_levels);
	work.north_flux.resize(corner_levels);
	work.east_log_steps.resize(cells);
	work.north_log_steps.resize(cells);
	work.east_faces.resize(cell_levels);
	work.carried_east_faces.resize(cell_levels);
	work.north_faces.resize(cell_levels);
	work.east_face_winds.resize(cell_levels);
	work.north_face_winds.resize(cell_levels);
	work.raw_log_pressure_advection.resize(cell_levels);
	work.log_pressure_advection.resize(cell_levels);
	work.raw_divergence.resize(cell_levels);
	work.divergence.resize(cell_levels);
	work.spreading.resize(cell_levels);
	work.upward.resize((grid.layers + 1) * cells);
	work.omega.resize(cell_levels);
	work.raw_face_heating.resize(cell_levels);
	work.face_heating.resize(cell_levels);
	work.fast_heating.resize(cell_levels);
	work.slow_heating.resize(cell_levels);
	work.raw_east.resize(corner_levels);
	work.raw_north.resize(corner_levels);
	work.fast_east.resize(corner_levels);
	work.fast_north.resize(corner_levels);
	work.slow_east.resize(corner_levels);
	work.slow_north.resize(corner_levels);
	work.height.resize(cell_levels);
	work.temperature_curvature.resize(cell_levels);
	work.log_pressure_curvature.resize(cells);
	work.layer_warmth.resize(grid.layers);
	work.layer_lapse.resize(grid.layers);
	work.east_curvature.resize(corner_levels);
	work.north_curvature.resize(corner_levels);
	work.fourier_scratch.resize(2 * cells);

	mass_transfer& transferred = work.transferred;
	transferred.opening_pressure.resize(cells);
	transferred.east.resize(cell_levels);
	transferred.north.resize(cell_levels);
	transferred.upward.resize((grid.layers + 1) * cells);
	transferred.sunk.resize(cell_levels);
	return model;
}

auto gse::weather::cell_surfaces_of(const sphere_grid& grid, const planet_surface& surface, const surface_rules& rules) -> std::vector<cell_surface> {
	std::vector<cell_surface> cells(grid.rows * grid.columns);
	if (const land_patch* land = std::get_if<land_patch>(&surface)) {
		for (std::size_t row = 0; row < grid.rows; ++row) {
			for (std::size_t column = 0; column < grid.columns; ++column) {
				const site_location place{
					.latitude = grid.cell_latitude[row],
					.longitude = cell_longitude(grid, column),
				};
				cells[cell_at(grid, row, column)].ground = lies_on_land(*land, place) ? cell_ground::land : cell_ground::sea;
			}
		}
	}
	else if (const surface_map* map = std::get_if<surface_map>(&surface)) {
		assert(map->columns == grid.columns && map->rows == grid.rows, "the planet's surface map is {} by {} cells and the global grid {} by {}; write it again with weather_probe.py planet-surface", map->columns, map->rows, grid.columns, grid.rows);
		for (std::size_t cell = 0; cell < cells.size(); ++cell) {
			const double land_share = map->land[cell];
			if (land_share < rules.land_share) {
				continue;
			}
			cells[cell] = {
				.ground = map->ice[cell] >= rules.ice_share * land_share ? cell_ground::land_ice : cell_ground::land,
				.height = map->height[cell],
			};
		}
	}
	return cells;
}

auto gse::weather::corner_rows(const sphere_grid& grid) -> std::size_t {
	return grid.rows - 1;
}

auto gse::weather::cell_at(const sphere_grid& grid, const std::size_t row, const std::size_t column) -> std::size_t {
	return row * grid.columns + column;
}

auto gse::weather::cell_level_at(const sphere_grid& grid, const std::size_t layer, const std::size_t row, const std::size_t column) -> std::size_t {
	return (layer * grid.rows + row) * grid.columns + column;
}

auto gse::weather::row_helpers(const row_schedule schedule, const task::lane lane) -> std::size_t {
	if (schedule == row_schedule::in_turn) {
		return 0;
	}
	const std::size_t background = task::background_thread_count() - 1;
	if (schedule == row_schedule::background_workers) {
		return lane == task::lane::background ? background : 0;
	}
	const std::size_t others = std::max<std::size_t>(std::thread::hardware_concurrency(), 2) - 1;
	const std::size_t workers = std::min(task::thread_count(), others);
	return lane == task::lane::worker ? workers : std::min(background, others - workers);
}

auto gse::weather::row_threads(const row_schedule schedule) -> std::size_t {
	return 1 + row_helpers(schedule, task::lane::background) + row_helpers(schedule, task::lane::worker);
}

auto gse::weather::equator_outward(const std::size_t rows, const std::size_t taken) -> std::size_t {
	const std::size_t middle = (rows - 1) / 2;
	return taken % 2 == 0 ? middle - taken / 2 : middle + 1 + taken / 2;
}

auto gse::weather::cell_layers(const sphere_grid& grid, const std::size_t row) -> strided_rows {
	return {
		.first = cell_level_at(grid, 0, row, 0),
		.stride = grid.rows * grid.columns,
		.count = grid.layers,
	};
}

auto gse::weather::corner_layers(const sphere_grid& grid, const std::size_t row) -> strided_rows {
	return {
		.first = corner_level_at(grid, 0, row, 0),
		.stride = corner_rows(grid) * grid.columns,
		.count = grid.layers,
	};
}

auto gse::weather::fourier_scratch_of(dynamics_workspace& work, const sphere_grid& grid, const std::size_t row) -> std::span<std::complex<double>> {
	return std::span(work.fourier_scratch).subspan(2 * row * grid.columns, 2 * grid.columns);
}

auto gse::weather::cell_edge_at(const sphere_grid& grid, const std::size_t edge, const std::size_t row, const std::size_t column) -> std::size_t {
	return (edge * grid.rows + row) * grid.columns + column;
}

auto gse::weather::corner_at(const sphere_grid& grid, const std::size_t row, const std::size_t column) -> std::size_t {
	return row * grid.columns + column;
}

auto gse::weather::corner_level_at(const sphere_grid& grid, const std::size_t layer, const std::size_t row, const std::size_t column) -> std::size_t {
	return (layer * corner_rows(grid) + row) * grid.columns + column;
}

auto gse::weather::east_of(const sphere_grid& grid, const std::size_t column) -> std::size_t {
	return column + 1 == grid.columns ? 0 : column + 1;
}

auto gse::weather::west_of(const sphere_grid& grid, const std::size_t column) -> std::size_t {
	return column == 0 ? grid.columns - 1 : column - 1;
}

auto gse::weather::cell_longitude(const sphere_grid& grid, const std::size_t column) -> angle_t<double> {
	return grid.zonal_step * (static_cast<double>(column) + 0.5);
}

auto gse::weather::centre_of(const temperature_t<double> south_west, const temperature_t<double> south_east, const temperature_t<double> north_west, const temperature_t<double> north_east) -> temperature_t<double> {
	return south_west + ((south_east - south_west) + (north_west - south_west) + (north_east - south_west)) * 0.25;
}

auto gse::weather::corner_box_of(const global_model& model, const std::size_t row, const std::size_t column) -> corner_box {
	const sphere_grid& grid = model.grid;
	const std::vector<pressure_t<double>>& surface = model.state.surface_pressure;
	const std::size_t east = east_of(grid, column);
	corner_box box;
	for (const std::size_t cell_row : { row, row + 1 }) {
		const pressure_t<double> west_pressure = surface[cell_at(grid, cell_row, column)];
		const pressure_t<double> east_pressure = surface[cell_at(grid, cell_row, east)];
		box.mass += (west_pressure + east_pressure) * (cell_share(grid, cell_row) * grid.cell_area[cell_row]);
		box.pressure += (west_pressure + east_pressure) * 0.25;
	}
	return box;
}

auto gse::weather::corner_reach(const sphere_grid& grid, const std::size_t row, const corner_box& box) -> pressure_reach {
	return {
		.east = box.pressure * grid.meridional_spacing / box.mass,
		.north = box.pressure * grid.corner_spacing[row] / box.mass,
	};
}

auto gse::weather::log_pressure_step(const std::span<const pressure_t<double>> surface_pressure, const std::size_t from, const std::size_t to) -> double {
	return std::log(surface_pressure[to] / surface_pressure[from]);
}

auto gse::weather::face_push(const global_model& model, const std::size_t from, const std::size_t to, const double log_step) -> geopotential {
	const temperature_t<double> start = model.state.temperature[from];
	const temperature_t<double> face = start + (model.state.temperature[to] - start) * 0.5;
	return model.world.gravity * (model.work.height[to] - model.work.height[from]) + model.world.air.specific_gas_constant * face * log_step;
}

auto gse::weather::polar_filter(const angle_t<double> latitude, const std::size_t columns, const angle_t<double> reference) -> row_filter {
	const double reach = cos(latitude) / cos(reference);
	if (reach >= 1.0) {
		return std::nullopt;
	}

	std::vector<double> response(columns);
	for (std::size_t index = 0; index < columns; ++index) {
		const std::size_t wave = std::min(index, columns - index);
		const double ratio = wave == 0 ? 1.0 : std::min(1.0, reach / std::sin(std::numbers::pi * static_cast<double>(wave) / static_cast<double>(columns)));
		response[index] = ratio * ratio;
	}
	return response;
}

auto gse::weather::total_air_mass(const global_model& model) -> mass_t<double> {
	const sphere_grid& grid = model.grid;
	mass_t<double> total;
	for (std::size_t row = 0; row < grid.rows; ++row) {
		for (std::size_t column = 0; column < grid.columns; ++column) {
			total += model.state.surface_pressure[cell_at(grid, row, column)] * grid.cell_area[row] / model.world.gravity;
		}
	}
	return total;
}

auto gse::weather::wind_speed_at(const global_model& model, const std::size_t at) -> velocity_t<double> {
	return hypot(model.state.east[at], model.state.north[at]);
}

auto gse::weather::fastest_corner(const global_model& model) -> std::size_t {
	trace::scope_guard _{ trace_id<"weather::dynamics_serial">() };
	const global_state& state = model.state;
	const auto squared_speed = [&](const std::size_t at) {
		return state.east[at] * state.east[at] + state.north[at] * state.north[at];
	};
	std::size_t fastest = 0;
	auto fastest_squared = squared_speed(0);
	for (std::size_t at = 1; at < state.east.size(); ++at) {
		if (const auto squared = squared_speed(at); squared > fastest_squared) {
			fastest = at;
			fastest_squared = squared;
		}
	}
	return fastest;
}

auto gse::weather::fastest_wind(const global_model& model) -> velocity_t<double> {
	return wind_speed_at(model, fastest_corner(model));
}

auto gse::weather::gravity_wave_speed(const global_model& model) -> velocity_t<double> {
	trace::scope_guard _{ trace_id<"weather::dynamics_serial">() };
	const atmosphere_description& air = model.world.air;
	const temperature_t<double> warmest = std::ranges::max(model.state.temperature);
	const double heat_ratio = air.specific_heat / (air.specific_heat - air.specific_gas_constant);
	return velocity_t<double>(sqrt(air.specific_gas_constant * warmest * heat_ratio));
}

auto gse::weather::east_face_flux(const global_model& model, const std::size_t layer, const std::size_t row, const std::size_t column) -> layer_flux {
	return model.work.east_faces[cell_level_at(model.grid, layer, row, column)];
}

auto gse::weather::north_face_flux(const global_model& model, const std::size_t layer, const std::size_t row, const std::size_t column) -> layer_flux {
	if (row >= corner_rows(model.grid)) {
		return {};
	}
	return model.work.north_faces[cell_level_at(model.grid, layer, row, column)];
}

auto gse::weather::carried_east_flux(const global_model& model, const std::size_t layer, const std::size_t row, const std::size_t column) -> layer_flux {
	return model.work.carried_east_faces[cell_level_at(model.grid, layer, row, column)];
}

auto gse::weather::east_face_wind(const global_model& model, const std::size_t layer, const std::size_t row, const std::size_t column) -> area_rate {
	return model.work.east_face_winds[cell_level_at(model.grid, layer, row, column)];
}

auto gse::weather::north_face_wind(const global_model& model, const std::size_t layer, const std::size_t row, const std::size_t column) -> area_rate {
	if (row >= corner_rows(model.grid)) {
		return {};
	}
	return model.work.north_face_winds[cell_level_at(model.grid, layer, row, column)];
}

auto gse::weather::measure_east_steps(const sphere_grid& grid, const std::span<const pressure_t<double>> surface_pressure, const std::size_t row, const std::span<double> steps) -> void {
	trace::scope_guard _{ trace_id<"weather::dynamics_faces">() };
	for (std::size_t column = 0; column < grid.columns; ++column) {
		const std::size_t cell = cell_at(grid, row, column);
		steps[cell] = log_pressure_step(surface_pressure, cell, cell_at(grid, row, east_of(grid, column)));
	}
}

auto gse::weather::measure_north_steps(global_model& model, const std::size_t row) -> void {
	trace::scope_guard _{ trace_id<"weather::dynamics_faces">() };
	const sphere_grid& grid = model.grid;
	for (std::size_t column = 0; column < grid.columns; ++column) {
		const std::size_t cell = cell_at(grid, row, column);
		model.work.north_log_steps[cell] = log_pressure_step(model.state.surface_pressure, cell, cell_at(grid, row + 1, column));
	}
}

auto gse::weather::measure_east_faces(global_model& model, const std::size_t row) -> void {
	const sphere_grid& grid = model.grid;
	const global_state& state = model.state;
	dynamics_workspace& work = model.work;
	for (std::size_t layer = 0; layer < grid.layers; ++layer) {
		for (std::size_t column = 0; column < grid.columns; ++column) {
			layer_flux flux;
			velocity_t<double> wind;
			if (row > 0) {
				const std::size_t south = corner_level_at(grid, layer, row - 1, column);
				flux += work.east_flux[south];
				wind += state.east[south];
			}
			if (row < corner_rows(grid)) {
				const std::size_t north = corner_level_at(grid, layer, row, column);
				flux += work.east_flux[north];
				wind += state.east[north];
			}
			const std::size_t at = cell_level_at(grid, layer, row, column);
			work.east_faces[at] = flux * 0.5;
			work.east_face_winds[at] = wind * 0.5 * grid.meridional_spacing;
		}
	}
}

auto gse::weather::measure_north_faces(global_model& model, const std::size_t row) -> void {
	trace::scope_guard _{ trace_id<"weather::dynamics_faces">() };
	const sphere_grid& grid = model.grid;
	const global_state& state = model.state;
	dynamics_workspace& work = model.work;
	for (std::size_t layer = 0; layer < grid.layers; ++layer) {
		for (std::size_t column = 0; column < grid.columns; ++column) {
			const std::size_t west = corner_level_at(grid, layer, row, west_of(grid, column));
			const std::size_t here = corner_level_at(grid, layer, row, column);
			const std::size_t at = cell_level_at(grid, layer, row, column);
			work.north_faces[at] = (work.north_flux[west] + work.north_flux[here]) * 0.5;
			work.north_face_winds[at] = (state.north[west] + state.north[here]) * 0.5 * grid.corner_spacing[row];
		}
	}
}

auto gse::weather::measure_faces(global_model& model, const std::size_t row) -> void {
	const sphere_grid& grid = model.grid;
	measure_east_steps(grid, model.state.surface_pressure, row, model.work.east_log_steps);
	if (row < corner_rows(grid)) {
		measure_north_steps(model, row);
		measure_corner_fluxes(model, row);
		measure_north_faces(model, row);
	}
}

auto gse::weather::cell_share(const sphere_grid& grid, const std::size_t row) -> double {
	return row == 0 || row + 1 == grid.rows ? 0.5 : 0.25;
}

auto gse::weather::cell_thickness(const global_model& model, const std::size_t layer, const std::size_t row, const std::size_t column) -> pressure_t<double> {
	const sigma_levels& levels = model.grid.levels;
	return model.state.surface_pressure[cell_at(model.grid, row, column)] * (levels.edge_share[layer] - levels.edge_share[layer + 1]);
}

auto gse::weather::filter_face_heating(global_model& model, const std::size_t row) -> void {
	const sphere_grid& grid = model.grid;
	dynamics_workspace& work = model.work;
	smooth_layers(grid, grid.cell_filter[row], std::span<const weighted_heating>(work.raw_face_heating), std::span(work.face_heating), cell_layers(grid, row), fourier_scratch_of(work, grid, row));
}

auto gse::weather::face_heating_rate(const global_model& model, const std::size_t layer, const std::size_t row, const std::size_t column) -> heating_rate_t<double> {
	return model.work.face_heating[cell_level_at(model.grid, layer, row, column)] / cell_thickness(model, layer, row, column);
}

auto gse::weather::corner_mass(const global_model& model, const std::size_t layer, const std::size_t row, const std::size_t column) -> product_t<pressure_t<double>, area_t<double>> {
	const sigma_levels& levels = model.grid.levels;
	return corner_box_of(model, row, column).mass * (levels.edge_share[layer] - levels.edge_share[layer + 1]);
}

auto gse::weather::corner_east_flux(const global_model& model, const std::size_t layer, const std::size_t row, const std::size_t column) -> layer_flux {
	const std::size_t east = east_of(model.grid, column);
	layer_flux flux;
	for (const std::size_t cell_row : { row, row + 1 }) {
		flux += (carried_east_flux(model, layer, cell_row, column) + carried_east_flux(model, layer, cell_row, east)) * cell_share(model.grid, cell_row);
	}
	return flux;
}

auto gse::weather::corner_south_flux(const global_model& model, const std::size_t layer, const std::size_t cell_row, const std::size_t column) -> layer_flux {
	const sphere_grid& grid = model.grid;
	if (cell_row == 0 || cell_row + 1 == grid.rows) {
		return {};
	}
	const std::size_t east = east_of(grid, column);
	return (north_face_flux(model, layer, cell_row - 1, column) + north_face_flux(model, layer, cell_row - 1, east) + north_face_flux(model, layer, cell_row, column) + north_face_flux(model, layer, cell_row, east)) * 0.25;
}

auto gse::weather::corner_rising(const global_model& model, const std::size_t edge, const std::size_t row, const std::size_t column) -> layer_flux {
	const sphere_grid& grid = model.grid;
	const std::vector<pressure_rate>& upward = model.work.upward;
	const std::size_t east = east_of(grid, column);
	layer_flux flux;
	for (const std::size_t cell_row : { row, row + 1 }) {
		flux += (upward[cell_edge_at(grid, edge, cell_row, column)] + upward[cell_edge_at(grid, edge, cell_row, east)]) * (cell_share(grid, cell_row) * grid.cell_area[cell_row]);
	}
	return flux;
}

auto gse::weather::cell_mass_change(const global_model& model, const std::size_t layer, const std::size_t row, const std::size_t column) -> layer_flux {
	const sphere_grid& grid = model.grid;
	const dynamics_workspace& work = model.work;
	return (work.upward[cell_edge_at(grid, layer, row, column)] - work.upward[cell_edge_at(grid, layer + 1, row, column)] - work.divergence[cell_level_at(grid, layer, row, column)]) * grid.cell_area[row];
}

auto gse::weather::corner_mass_change(const global_model& model, const std::size_t layer, const std::size_t row, const std::size_t column) -> layer_flux {
	const std::size_t east = east_of(model.grid, column);
	layer_flux change;
	for (const std::size_t cell_row : { row, row + 1 }) {
		change += (cell_mass_change(model, layer, cell_row, column) + cell_mass_change(model, layer, cell_row, east)) * cell_share(model.grid, cell_row);
	}
	return change;
}

auto gse::weather::advection_energy_of(global_model& model, const dynamics_constants& constants) -> energy_balance {
	refresh_workspace(model);
	const sphere_grid& grid = model.grid;
	const global_state& state = model.state;
	const acceleration_t<double> gravity = model.world.gravity;
	energy_balance energy;
	for (std::size_t row = 0; row < corner_rows(grid); ++row) {
		measure_slow_wind(model, row, constants.damping_time, [&](const std::size_t at, const slow_wind_terms& terms) {
			const std::size_t layer = at / (corner_rows(grid) * grid.columns);
			const std::size_t column = at % grid.columns;
			const velocity_t<double> east = state.east[at];
			const velocity_t<double> north = state.north[at];
			const auto worked = corner_mass(model, layer, row, column) * (east * (terms.east_across + terms.east_lifted) + north * (terms.north_across + terms.north_lifted)) / gravity;
			const auto carried = corner_mass_change(model, layer, row, column) * (east * east + north * north) * 0.5 / gravity;
			energy.created += worked + carried;
			energy.exchanged += abs(worked) + abs(carried);
		});
	}
	return energy;
}

auto gse::weather::conversion_energy_of(global_model& model, const dynamics_constants& constants) -> energy_balance {
	refresh_workspace(model);
	const sphere_grid& grid = model.grid;
	const global_state& state = model.state;
	const sigma_levels& levels = grid.levels;
	const acceleration_t<double> gravity = model.world.gravity;
	energy_balance energy;
	const auto add = [&](const power_t<double> part) {
		energy.created += part;
		energy.exchanged += abs(part);
	};

	for (std::size_t row = 0; row < corner_rows(grid); ++row) {
		measure_fast_wind(model, row, constants.divergence_damping, constants.step, [&](const std::size_t at, const fast_wind_terms& terms) {
			const std::size_t layer = at / (corner_rows(grid) * grid.columns);
			const std::size_t column = at % grid.columns;
			add(corner_mass(model, layer, row, column) * (state.east[at] * terms.east_pressure + state.north[at] * terms.north_pressure) / gravity);
		});
	}
	for (std::size_t row = 0; row < grid.rows; ++row) {
		measure_fast_heating(model, row, [&](const std::size_t at, const fast_heating_terms& terms) {
			const std::size_t layer = at / (grid.rows * grid.columns);
			const std::size_t column = at % grid.columns;
			const pressure_t<double> thickness = state.surface_pressure[cell_at(grid, row, column)] * (levels.edge_share[layer] - levels.edge_share[layer + 1]);
			add(thickness * grid.cell_area[row] / gravity * model.world.air.specific_heat * terms.compressed);
		});
		for (std::size_t column = 0; column < grid.columns; ++column) {
			pressure_rate tendency;
			for (std::size_t layer = 0; layer < grid.layers; ++layer) {
				tendency -= model.work.divergence[cell_level_at(grid, layer, row, column)];
			}
			add(model.surface_height[cell_at(grid, row, column)] * tendency * grid.cell_area[row]);
		}
	}
	return energy;
}

auto gse::weather::heat_advection_of(global_model& model, const dynamics_constants& constants) -> heat_advection_balance {
	refresh_workspace(model);
	const sphere_grid& grid = model.grid;
	const global_state& state = model.state;
	const sigma_levels& levels = grid.levels;
	const temperature_t<double> reference = state.temperature.front();
	const auto heat = model.world.air.specific_heat / model.world.gravity;

	std::vector<heating_rate_t<double>> lifted(state.temperature.size());
	for (std::size_t row = 0; row < grid.rows; ++row) {
		measure_fast_heating(model, row, [&](const std::size_t at, const fast_heating_terms& terms) {
			lifted[at] = terms.lifted;
		});
	}

	heat_advection_balance balance;
	std::vector<heating_rate_t<double>> across(state.temperature.size());
	std::vector<heating_rate_t<double>> left_behind(state.temperature.size());
	for (std::size_t row = 0; row < grid.rows; ++row) {
		measure_slow_heating(model, row, constants.damping_time, [&](const std::size_t at, const slow_heating_terms& terms) {
			const std::size_t layer = at / (grid.rows * grid.columns);
			const std::size_t column = at % grid.columns;
			const air_load mass = state.surface_pressure[cell_at(grid, row, column)] * (levels.edge_share[layer] - levels.edge_share[layer + 1]) * grid.cell_area[row];
			across[at] = terms.across;
			left_behind[at] = terms.left_behind;
			model.work.raw_face_heating[at] = terms.across_faces;
			const heating_rate_t<double> moved = across[at] + lifted[at];
			const temperature_difference_t<double> warmth = state.temperature[at] - reference;
			const layer_flux change = cell_mass_change(model, layer, row, column);

			const auto worked = heat * (mass * moved);
			const auto carried = heat * (change * warmth);
			balance.heat.created += worked + carried;
			balance.heat.exchanged += abs(worked) + abs(carried);

			const auto spread_worked = mass * moved * warmth * 2.0;
			const auto spread_carried = change * warmth * warmth;
			balance.spread.created += spread_worked + spread_carried;
			balance.spread.exchanged += abs(spread_worked) + abs(spread_carried);
		});

		filter_face_heating(model, row);
		for (std::size_t layer = 0; layer < grid.layers; ++layer) {
			power_t<double> misplaced;
			for (std::size_t column = 0; column < grid.columns; ++column) {
				const std::size_t at = cell_level_at(grid, layer, row, column);
				const air_load mass = cell_thickness(model, layer, row, column) * grid.cell_area[row];
				const heating_rate_t<double> applied = face_heating_rate(model, layer, row, column) + left_behind[at];
				misplaced += heat * (mass * (applied - across[at]));
				balance.filtered.exchanged += abs(heat * (mass * across[at]));
			}
			balance.filtered.created += abs(misplaced);
		}
	}
	return balance;
}

auto gse::weather::measure_corner_fluxes(global_model& model, const std::size_t row) -> void {
	trace::scope_guard _{ trace_id<"weather::dynamics_fluxes">() };
	const sphere_grid& grid = model.grid;
	const global_state& state = model.state;
	dynamics_workspace& work = model.work;
	const length_t<double> zonal = grid.corner_spacing[row];

	for (std::size_t column = 0; column < grid.columns; ++column) {
		const pressure_t<double> corner = corner_box_of(model, row, column).pressure;
		for (std::size_t layer = 0; layer < grid.layers; ++layer) {
			const std::size_t at = corner_level_at(grid, layer, row, column);
			const pressure_t<double> thickness = corner * (grid.levels.edge_share[layer] - grid.levels.edge_share[layer + 1]);
			work.east_flux[at] = thickness * state.east[at] * grid.meridional_spacing;
			work.north_flux[at] = thickness * state.north[at] * zonal;
		}
	}
}

auto gse::weather::measure_divergence(global_model& model, const std::size_t row) -> void {
	trace::scope_guard _{ trace_id<"weather::dynamics_divergence">() };
	const sphere_grid& grid = model.grid;
	dynamics_workspace& work = model.work;
	const area_t<double> area = grid.cell_area[row];
	measure_east_faces(model, row);

	for (std::size_t column = 0; column < grid.columns; ++column) {
		const std::size_t cell = cell_at(grid, row, column);
		const double east_step = work.east_log_steps[cell];
		const double west_step = work.east_log_steps[cell_at(grid, row, west_of(grid, column))];
		const double north_step = row + 1 < grid.rows ? work.north_log_steps[cell] : 0.0;
		const double south_step = row > 0 ? work.north_log_steps[cell_at(grid, row - 1, column)] : 0.0;

		for (std::size_t layer = 0; layer < grid.layers; ++layer) {
			const std::size_t at = cell_level_at(grid, layer, row, column);
			const layer_flux east = east_face_flux(model, layer, row, column);
			const layer_flux west = east_face_flux(model, layer, row, west_of(grid, column));
			const layer_flux north = north_face_flux(model, layer, row, column);
			const layer_flux south = row > 0 ? north_face_flux(model, layer, row - 1, column) : layer_flux{};
			work.raw_divergence[at] = (east - west + north - south) / area;
			work.raw_log_pressure_advection[at] = (east * east_step + west * west_step + north * north_step + south * south_step) * 0.5 / area;

			const area_rate south_wind = row > 0 ? north_face_wind(model, layer, row - 1, column) : area_rate{};
			const area_rate outflow = east_face_wind(model, layer, row, column) - east_face_wind(model, layer, row, west_of(grid, column)) + north_face_wind(model, layer, row, column) - south_wind;
			work.spreading[at] = outflow / area;
		}
	}
	smooth_layers(grid, grid.cell_filter[row], std::span<const pressure_rate>(work.raw_divergence), std::span(work.divergence), cell_layers(grid, row), fourier_scratch_of(work, grid, row));
	smooth_layers(grid, grid.cell_filter[row], std::span<const pressure_rate>(work.raw_log_pressure_advection), std::span(work.log_pressure_advection), cell_layers(grid, row), fourier_scratch_of(work, grid, row));

	for (std::size_t layer = 0; layer < grid.layers; ++layer) {
		layer_flux correction;
		layer_flux circulation;
		for (std::size_t column = 0; column < grid.columns; ++column) {
			const std::size_t at = cell_level_at(grid, layer, row, column);
			correction += (work.divergence[at] - work.raw_divergence[at]) * area;
			work.carried_east_faces[at] = correction;
			circulation += correction;
		}
		const layer_flux mean_circulation = circulation / static_cast<double>(grid.columns);
		for (std::size_t column = 0; column < grid.columns; ++column) {
			const std::size_t at = cell_level_at(grid, layer, row, column);
			work.carried_east_faces[at] += work.east_faces[at] - mean_circulation;
		}
	}

	for (std::size_t column = 0; column < grid.columns; ++column) {
		pressure_rate tendency;
		for (std::size_t layer = 0; layer < grid.layers; ++layer) {
			tendency -= work.divergence[cell_level_at(grid, layer, row, column)];
		}

		pressure_rate above;
		work.upward[cell_edge_at(grid, grid.layers, row, column)] = {};
		for (std::size_t edge = grid.layers - 1; edge > 0; --edge) {
			above += work.divergence[cell_level_at(grid, edge, row, column)];
			work.upward[cell_edge_at(grid, edge, row, column)] = tendency * grid.levels.edge_share[edge] + above;
		}
		work.upward[cell_edge_at(grid, 0, row, column)] = {};
	}
}

auto gse::weather::measure_mean_lapse(global_model& model) -> void {
	trace::scope_guard _{ trace_id<"weather::dynamics_serial">() };
	const sphere_grid& grid = model.grid;
	const std::vector<temperature_t<double>>& temperature = model.state.temperature;
	const temperature_t<double> reference = temperature.front();
	const double cells = static_cast<double>(grid.rows * grid.columns);

	std::vector<temperature_difference_t<double>>& lapse = model.work.layer_lapse;
	std::vector<temperature_difference_t<double>>& warmth = model.work.layer_warmth;
	for (std::size_t layer = 0; layer < grid.layers; ++layer) {
		temperature_difference_t<double> total;
		for (std::size_t row = 0; row < grid.rows; ++row) {
			for (std::size_t column = 0; column < grid.columns; ++column) {
				total += temperature[cell_level_at(grid, layer, row, column)] - reference;
			}
		}
		warmth[layer] = total / cells;
	}
	for (std::size_t layer = 0; layer < grid.layers; ++layer) {
		const std::size_t lower = layer > 0 ? layer - 1 : layer;
		const std::size_t upper = layer + 1 < grid.layers ? layer + 1 : layer;
		lapse[layer] = (warmth[upper] - warmth[lower]) / std::log(grid.levels.layer_share[upper] / grid.levels.layer_share[lower]);
	}
}

auto gse::weather::measure_temperature_curvature(global_model& model, const std::size_t row) -> void {
	trace::scope_guard _{ trace_id<"weather::dynamics_curvature">() };
	const sphere_grid& grid = model.grid;
	const std::vector<temperature_t<double>>& temperature = model.state.temperature;
	const std::vector<pressure_t<double>>& surface = model.state.surface_pressure;

	for (std::size_t column = 0; column < grid.columns; ++column) {
		const pressure_t<double> here = surface[cell_at(grid, row, column)];
		double curvature = std::log(surface[cell_at(grid, row, east_of(grid, column))] / here) + std::log(surface[cell_at(grid, row, west_of(grid, column))] / here);
		if (row + 1 < grid.rows) {
			curvature += std::log(surface[cell_at(grid, row + 1, column)] / here);
		}
		if (row > 0) {
			curvature += std::log(surface[cell_at(grid, row - 1, column)] / here);
		}
		model.work.log_pressure_curvature[cell_at(grid, row, column)] = curvature;
	}

	for (std::size_t layer = 0; layer < grid.layers; ++layer) {
		for (std::size_t column = 0; column < grid.columns; ++column) {
			const temperature_t<double> here = temperature[cell_level_at(grid, layer, row, column)];
			temperature_difference_t<double> curvature = (temperature[cell_level_at(grid, layer, row, east_of(grid, column))] - here) + (temperature[cell_level_at(grid, layer, row, west_of(grid, column))] - here);
			if (row + 1 < grid.rows) {
				curvature += temperature[cell_level_at(grid, layer, row + 1, column)] - here;
			}
			if (row > 0) {
				curvature += temperature[cell_level_at(grid, layer, row - 1, column)] - here;
			}
			model.work.temperature_curvature[cell_level_at(grid, layer, row, column)] = curvature;
		}
	}
}

auto gse::weather::measure_wind_curvature(global_model& model, const std::size_t row) -> void {
	trace::scope_guard _{ trace_id<"weather::dynamics_curvature">() };
	const sphere_grid& grid = model.grid;
	const global_state& state = model.state;
	dynamics_workspace& work = model.work;

	for (std::size_t layer = 0; layer < grid.layers; ++layer) {
		for (std::size_t column = 0; column < grid.columns; ++column) {
			const std::size_t at = corner_level_at(grid, layer, row, column);
			const std::size_t east = corner_level_at(grid, layer, row, east_of(grid, column));
			const std::size_t west = corner_level_at(grid, layer, row, west_of(grid, column));
			velocity_t<double> east_curvature = (state.east[east] - state.east[at]) + (state.east[west] - state.east[at]);
			velocity_t<double> north_curvature = (state.north[east] - state.north[at]) + (state.north[west] - state.north[at]);
			if (row + 1 < corner_rows(grid)) {
				const std::size_t north = corner_level_at(grid, layer, row + 1, column);
				east_curvature += state.east[north] - state.east[at];
				north_curvature += state.north[north] - state.north[at];
			}
			if (row > 0) {
				const std::size_t south = corner_level_at(grid, layer, row - 1, column);
				east_curvature += state.east[south] - state.east[at];
				north_curvature += state.north[south] - state.north[at];
			}
			work.east_curvature[at] = east_curvature;
			work.north_curvature[at] = north_curvature;
		}
	}
}

auto gse::weather::measure_heights(global_model& model, const std::size_t row) -> void {
	trace::scope_guard _{ trace_id<"weather::dynamics_heights">() };
	const sphere_grid& grid = model.grid;
	const global_world& world = model.world;
	dynamics_workspace& work = model.work;

	for (std::size_t column = 0; column < grid.columns; ++column) {
		const std::size_t cell = cell_at(grid, row, column);
		climb_layers(
			grid.levels,
			model.surface_height[cell],
			world.gravity,
			world.air,
			[&](const std::size_t layer) {
				return model.state.temperature[cell_level_at(grid, layer, row, column)];
			},
			[&](const std::size_t layer, length_t<double>, const length_t<double> middle) {
				work.height[cell_level_at(grid, layer, row, column)] = middle;
			}
		);
	}
}

auto gse::weather::advance_mass_and_heat(global_model& model, const std::size_t row, const time_t<double> step) -> void {
	trace::scope_guard _{ trace_id<"weather::dynamics_mass_heat">() };
	const sphere_grid& grid = model.grid;
	global_state& state = model.state;
	dynamics_workspace& work = model.work;
	measure_fast_heating(model, row, [&](const std::size_t at, const fast_heating_terms& terms) {
		work.omega[at] = terms.omega;
		work.fast_heating[at] = terms.lifted + terms.compressed;
	});

	for (std::size_t column = 0; column < grid.columns; ++column) {
		pressure_rate tendency;
		for (std::size_t layer = 0; layer < grid.layers; ++layer) {
			const std::size_t at = cell_level_at(grid, layer, row, column);
			tendency -= work.divergence[at];
			state.temperature[at] += (work.fast_heating[at] + work.slow_heating[at]) * step;
		}
		const std::size_t cell = cell_at(grid, row, column);
		work.next_surface_pressure[cell] = state.surface_pressure[cell] + tendency * step;
	}
	measure_east_steps(grid, work.next_surface_pressure, row, work.east_log_steps);
	measure_heights(model, row);
}

auto gse::weather::advance_wind(global_model& model, const std::size_t row, const double divergence_damping, const time_t<double> step) -> void {
	trace::scope_guard _{ trace_id<"weather::dynamics_wind">() };
	const sphere_grid& grid = model.grid;
	global_state& state = model.state;
	dynamics_workspace& work = model.work;
	measure_fast_wind(model, row, divergence_damping, step, [&](const std::size_t at, const fast_wind_terms& terms) {
		work.raw_east[at] = terms.east_spreading + terms.east_pressure;
		work.raw_north[at] = terms.north_spreading + terms.north_pressure;
	});

	const strided_rows layers = corner_layers(grid, row);
	smooth_layers(grid, grid.corner_filter[row], std::span<const acceleration_t<double>>(work.raw_east), std::span(work.fast_east), layers, fourier_scratch_of(work, grid, row));
	smooth_layers(grid, grid.corner_filter[row], std::span<const acceleration_t<double>>(work.raw_north), std::span(work.fast_north), layers, fourier_scratch_of(work, grid, row));
	for (std::size_t layer = 0; layer < grid.layers; ++layer) {
		for (std::size_t column = 0; column < grid.columns; ++column) {
			const std::size_t at = corner_level_at(grid, layer, row, column);
			state.east[at] += (work.fast_east[at] + work.slow_east[at]) * step;
			state.north[at] += (work.fast_north[at] + work.slow_north[at]) * step;
		}
	}
}

auto gse::weather::slow_heating_of(global_model& model, const std::size_t row, const time_t<double> damping_time) -> void {
	trace::scope_guard _{ trace_id<"weather::dynamics_slow_heating">() };
	const sphere_grid& grid = model.grid;
	dynamics_workspace& work = model.work;
	measure_slow_heating(model, row, damping_time, [&](const std::size_t at, const slow_heating_terms& terms) {
		work.raw_face_heating[at] = terms.across_faces;
		work.slow_heating[at] = terms.left_behind + terms.diffused;
	});
	filter_face_heating(model, row);
	for (std::size_t layer = 0; layer < grid.layers; ++layer) {
		for (std::size_t column = 0; column < grid.columns; ++column) {
			work.slow_heating[cell_level_at(grid, layer, row, column)] += face_heating_rate(model, layer, row, column);
		}
	}
}

auto gse::weather::slow_wind_of(global_model& model, const std::size_t row, const time_t<double> damping_time) -> void {
	trace::scope_guard _{ trace_id<"weather::dynamics_slow_wind">() };
	const sphere_grid& grid = model.grid;
	const global_state& state = model.state;
	dynamics_workspace& work = model.work;
	measure_slow_wind(model, row, damping_time, [&](const std::size_t at, const slow_wind_terms& terms) {
		const inverse_time_t<double> turning = terms.planetary + terms.metric;
		work.raw_east[at] = (terms.east_across + terms.east_lifted) + turning * state.north[at] + terms.east_diffused;
		work.raw_north[at] = (terms.north_across + terms.north_lifted) - turning * state.east[at] + terms.north_diffused;
	});

	const strided_rows layers = corner_layers(grid, row);
	smooth_layers(grid, grid.corner_filter[row], std::span<const acceleration_t<double>>(work.raw_east), std::span(work.slow_east), layers, fourier_scratch_of(work, grid, row));
	smooth_layers(grid, grid.corner_filter[row], std::span<const acceleration_t<double>>(work.raw_north), std::span(work.slow_north), layers, fourier_scratch_of(work, grid, row));
}

auto gse::weather::evaluate_slow(global_model& model, const dynamics_constants& constants, const row_schedule schedule) -> void {
	const sphere_grid& grid = model.grid;
	for_each_row(grid.rows, schedule, [&](const std::size_t row) {
		measure_faces(model, row);
		if (row < corner_rows(grid)) {
			measure_wind_curvature(model, row);
		}
	});
	for_each_row(grid.rows, schedule, [&](const std::size_t row) {
		measure_divergence(model, row);
		measure_temperature_curvature(model, row);
	});
	measure_mean_lapse(model);
	for_each_row(grid.rows, schedule, [&](const std::size_t row) {
		slow_heating_of(model, row, constants.damping_time);
		if (row < corner_rows(grid)) {
			slow_wind_of(model, row, constants.damping_time);
		}
	});
}

auto gse::weather::transfer_mass(global_model& model, const std::size_t row, const time_t<double> step) -> void {
	trace::scope_guard _{ trace_id<"weather::dynamics_transfer">() };
	const sphere_grid& grid = model.grid;
	dynamics_workspace& work = model.work;
	mass_transfer& transferred = work.transferred;
	const area_t<double> area = grid.cell_area[row];

	for (std::size_t layer = 0; layer < grid.layers; ++layer) {
		for (std::size_t column = 0; column < grid.columns; ++column) {
			const std::size_t at = cell_level_at(grid, layer, row, column);
			transferred.east[at] += work.carried_east_faces[at] * step;
			transferred.north[at] += north_face_flux(model, layer, row, column) * step;
		}
	}
	for (std::size_t edge = 0; edge <= grid.layers; ++edge) {
		for (std::size_t column = 0; column < grid.columns; ++column) {
			const std::size_t at = cell_edge_at(grid, edge, row, column);
			transferred.upward[at] += work.upward[at] * area * step;
		}
	}
}

auto gse::weather::transfer_sinking(global_model& model, const std::size_t row, const time_t<double> step) -> void {
	const sphere_grid& grid = model.grid;
	dynamics_workspace& work = model.work;
	for (std::size_t layer = 0; layer < grid.layers; ++layer) {
		for (std::size_t column = 0; column < grid.columns; ++column) {
			const std::size_t at = cell_level_at(grid, layer, row, column);
			work.transferred.sunk[at] += work.omega[at] * step;
		}
	}
}

auto gse::weather::open_transfer(global_model& model) -> void {
	mass_transfer& transferred = model.work.transferred;
	std::ranges::copy(model.state.surface_pressure, transferred.opening_pressure.begin());
	for (std::vector<air_load>* field : { &transferred.east, &transferred.north, &transferred.upward }) {
		std::ranges::fill(*field, air_load{});
	}
	std::ranges::fill(transferred.sunk, pressure_t<double>{});
}

auto gse::weather::take_small_step(global_model& model, const dynamics_constants& constants, const row_schedule schedule, const time_t<double> step, const bool transfers_mass) -> void {
	const sphere_grid& grid = model.grid;
	for_each_row(grid.rows, schedule, [&](const std::size_t row) {
		measure_divergence(model, row);
		if (transfers_mass) {
			transfer_mass(model, row, step);
		}
		advance_mass_and_heat(model, row, step);
		if (transfers_mass) {
			transfer_sinking(model, row, step);
		}
	});
	std::swap(model.state.surface_pressure, model.work.next_surface_pressure);
	for_each_row(corner_rows(grid), schedule, [&](const std::size_t row) {
		measure_north_steps(model, row);
		advance_wind(model, row, constants.divergence_damping, step);
		measure_corner_fluxes(model, row);
		measure_north_faces(model, row);
	});
}

auto gse::weather::advance_pass(global_model& model, const dynamics_constants& constants, const row_schedule schedule, const time_t<double> pass, const time_t<double> longest_small_step) -> void {
	model.work.opening = model.state;
	for (const double share : { 1.0 / 3.0, 0.5, 1.0 }) {
		evaluate_slow(model, constants, schedule);
		model.state = model.work.opening;
		for_each_row(model.grid.rows, schedule, [&](const std::size_t row) {
			measure_faces(model, row);
		});

		const time_t<double> stage = pass * share;
		const double small_steps = small_steps_in(stage, longest_small_step);
		const time_t<double> small = stage / small_steps;
		for (double taken = 0.0; taken < small_steps; taken += 1.0) {
			take_small_step(model, constants, schedule, small, share == 1.0);
		}
	}
}

auto gse::weather::longest_small_step_of(const global_model& model, const dynamics_constants& constants) -> time_t<double> {
	return model.grid.narrowest_spacing * constants.gravity_courant / gravity_wave_speed(model);
}

auto gse::weather::passes_of(const global_model& model, const dynamics_constants& constants) -> double {
	const double crossings = fastest_wind(model) * constants.step / (model.grid.narrowest_spacing * constants.advection_courant);
	return std::max(1.0, std::ceil(crossings));
}

auto gse::weather::small_steps_in(const time_t<double> stage, const time_t<double> longest_small_step) -> double {
	return std::max(1.0, std::ceil(stage / longest_small_step));
}

auto gse::weather::step_dynamics(global_model& model, const dynamics_constants& constants, const row_schedule schedule) -> void {
	const time_t<double> longest_small_step = longest_small_step_of(model, constants);
	const double passes = passes_of(model, constants);
	const time_t<double> pass = constants.step / passes;
	open_transfer(model);
	for (double taken = 0.0; taken < passes; taken += 1.0) {
		advance_pass(model, constants, schedule, pass, longest_small_step);
	}
}

auto gse::weather::local_rows(const sphere_grid& grid) -> strided_rows {
	return {
		.first = 0,
		.stride = grid.columns,
		.count = grid.layers,
	};
}

auto gse::weather::wind_balances_of(const sphere_grid& grid, const row_filter& filter, const std::span<const velocity_t<double>> east, const std::span<const velocity_t<double>> north, const wind_term_rows& term, const std::span<std::complex<double>> scratch) -> std::vector<wind_balance> {
	std::vector<acceleration_t<double>> applied_east(term.east.size());
	std::vector<acceleration_t<double>> applied_north(term.north.size());
	smooth_layers(grid, filter, std::span<const acceleration_t<double>>(term.east), std::span(applied_east), local_rows(grid), scratch);
	smooth_layers(grid, filter, std::span<const acceleration_t<double>>(term.north), std::span(applied_north), local_rows(grid), scratch);

	std::vector<wind_balance> balances;
	for (std::size_t layer = 0; layer < grid.layers; ++layer) {
		const auto raw_east = layer_of(grid, std::span<const acceleration_t<double>>(term.east), layer);
		const auto raw_north = layer_of(grid, std::span<const acceleration_t<double>>(term.north), layer);
		const auto used_east = layer_of(grid, std::span<const acceleration_t<double>>(applied_east), layer);
		const auto used_north = layer_of(grid, std::span<const acceleration_t<double>>(applied_north), layer);
		balances.push_back({
			.raw = hypot(zonal_spectrum_of(grid.fourier, raw_east, scratch).eddy, zonal_spectrum_of(grid.fourier, raw_north, scratch).eddy),
			.applied = hypot(zonal_spectrum_of(grid.fourier, used_east, scratch).eddy, zonal_spectrum_of(grid.fourier, used_north, scratch).eddy),
			.power = eddy_covariance(layer_of(grid, east, layer), used_east) + eddy_covariance(layer_of(grid, north, layer), used_north),
		});
	}
	return balances;
}

auto gse::weather::heat_balances_of(const sphere_grid& grid, const std::span<const temperature_t<double>> temperature, const std::span<const heating_rate_t<double>> raw, const std::span<const heating_rate_t<double>> applied, const std::span<std::complex<double>> scratch) -> std::vector<heat_balance> {
	std::vector<heat_balance> balances;
	for (std::size_t layer = 0; layer < grid.layers; ++layer) {
		const auto used = layer_of(grid, applied, layer);
		balances.push_back({
			.raw = zonal_spectrum_of(grid.fourier, layer_of(grid, raw, layer), scratch).eddy,
			.applied = zonal_spectrum_of(grid.fourier, used, scratch).eddy,
			.power = eddy_covariance(layer_of(grid, temperature, layer), used),
		});
	}
	return balances;
}

auto gse::weather::refresh_workspace(global_model& model) -> void {
	const sphere_grid& grid = model.grid;
	for (std::size_t row = 0; row < grid.rows; ++row) {
		measure_faces(model, row);
		if (row < corner_rows(grid)) {
			measure_wind_curvature(model, row);
		}
	}
	for (std::size_t row = 0; row < grid.rows; ++row) {
		measure_divergence(model, row);
		measure_temperature_curvature(model, row);
		measure_heights(model, row);
	}
	measure_mean_lapse(model);
}

auto gse::weather::add_dynamics_wind_rows(std::vector<dynamics_wind_row>& rows, const global_model& model, const dynamics_constants& constants, const instant at, const std::size_t row) -> void {
	const sphere_grid& grid = model.grid;
	const global_state& state = model.state;
	const strided_rows layers = corner_layers(grid, row);
	const std::size_t size = grid.layers * grid.columns;
	const time_t<double> longest_small_step = longest_small_step_of(model, constants);
	const time_t<double> pass = constants.step / passes_of(model, constants);
	const time_t<double> small = pass / small_steps_in(pass, longest_small_step);

	std::vector<velocity_t<double>> east(size);
	std::vector<velocity_t<double>> north(size);
	wind_terms_of_row terms;
	for (wind_term_rows* term : { &terms.across, &terms.lifted, &terms.planetary, &terms.metric, &terms.diffused, &terms.pressure, &terms.spreading }) {
		term->east.resize(size);
		term->north.resize(size);
	}
	const auto local_of = [&](const std::size_t level) {
		const std::size_t offset = level - layers.first;
		return offset / layers.stride * grid.columns + offset % layers.stride;
	};

	measure_slow_wind(model, row, constants.damping_time, [&](const std::size_t level, const slow_wind_terms& slow) {
		const std::size_t local = local_of(level);
		east[local] = state.east[level];
		north[local] = state.north[level];
		terms.across.east[local] = slow.east_across;
		terms.across.north[local] = slow.north_across;
		terms.lifted.east[local] = slow.east_lifted;
		terms.lifted.north[local] = slow.north_lifted;
		terms.planetary.east[local] = slow.planetary * state.north[level];
		terms.planetary.north[local] = -slow.planetary * state.east[level];
		terms.metric.east[local] = slow.metric * state.north[level];
		terms.metric.north[local] = -slow.metric * state.east[level];
		terms.diffused.east[local] = slow.east_diffused;
		terms.diffused.north[local] = slow.north_diffused;
	});
	measure_fast_wind(model, row, constants.divergence_damping, small, [&](const std::size_t level, const fast_wind_terms& fast) {
		const std::size_t local = local_of(level);
		terms.pressure.east[local] = fast.east_pressure;
		terms.pressure.north[local] = fast.north_pressure;
		terms.spreading.east[local] = fast.east_spreading;
		terms.spreading.north[local] = fast.north_spreading;
	});

	std::vector<std::complex<double>> scratch(2 * grid.columns);
	const row_filter& filter = grid.corner_filter[row];
	const auto balances = [&](const wind_term_rows& term) {
		return wind_balances_of(grid, filter, east, north, term, scratch);
	};
	const std::vector<wind_balance> across = balances(terms.across);
	const std::vector<wind_balance> lifted = balances(terms.lifted);
	const std::vector<wind_balance> planetary = balances(terms.planetary);
	const std::vector<wind_balance> metric = balances(terms.metric);
	const std::vector<wind_balance> diffused = balances(terms.diffused);
	const std::vector<wind_balance> pressure = balances(terms.pressure);
	const std::vector<wind_balance> spreading = balances(terms.spreading);

	for (std::size_t layer = 0; layer < grid.layers; ++layer) {
		rows.push_back({
			.at = at,
			.row = row,
			.latitude = grid.corner_latitude[row],
			.layer = layer,
			.share = grid.levels.layer_share[layer],
			.east = zonal_spectrum_of(grid.fourier, layer_of(grid, std::span<const velocity_t<double>>(east), layer), scratch),
			.north = zonal_spectrum_of(grid.fourier, layer_of(grid, std::span<const velocity_t<double>>(north), layer), scratch),
			.across = across[layer],
			.lifted = lifted[layer],
			.planetary = planetary[layer],
			.metric = metric[layer],
			.diffused = diffused[layer],
			.pressure = pressure[layer],
			.spreading = spreading[layer],
		});
	}
}

auto gse::weather::add_dynamics_heat_rows(std::vector<dynamics_heat_row>& rows, const global_model& model, const dynamics_constants& constants, const instant at, const std::size_t row) -> void {
	const sphere_grid& grid = model.grid;
	const strided_rows layers = cell_layers(grid, row);
	const std::size_t size = grid.layers * grid.columns;

	std::vector<temperature_t<double>> temperature(size);
	std::vector<inverse_time_t<double>> divergence(size);
	heat_terms_of_row terms;
	for (std::vector<heating_rate_t<double>>* term : { &terms.across, &terms.lifted, &terms.compressed, &terms.diffused }) {
		term->resize(size);
	}
	std::vector<weighted_heating> faces(size);
	std::vector<pressure_t<double>> thickness(size);
	std::vector<heating_rate_t<double>> left_behind(size);
	const auto local_of = [&](const std::size_t level) {
		const std::size_t offset = level - layers.first;
		return offset / layers.stride * grid.columns + offset % layers.stride;
	};

	measure_slow_heating(model, row, constants.damping_time, [&](const std::size_t level, const slow_heating_terms& slow) {
		const std::size_t local = local_of(level);
		temperature[local] = model.state.temperature[level];
		divergence[local] = model.work.spreading[level];
		terms.across[local] = slow.across;
		terms.diffused[local] = slow.diffused;
		faces[local] = slow.across_faces;
		thickness[local] = slow.thickness;
		left_behind[local] = slow.left_behind;
	});
	measure_fast_heating(model, row, [&](const std::size_t level, const fast_heating_terms& fast) {
		const std::size_t local = local_of(level);
		terms.lifted[local] = fast.lifted;
		terms.compressed[local] = fast.compressed;
	});

	std::vector<std::complex<double>> scratch(2 * grid.columns);
	std::vector<weighted_heating> filtered_faces(size);
	smooth_layers(grid, grid.cell_filter[row], std::span<const weighted_heating>(faces), std::span(filtered_faces), local_rows(grid), scratch);
	std::vector<heating_rate_t<double>> applied_across(size);
	for (std::size_t local = 0; local < size; ++local) {
		applied_across[local] = filtered_faces[local] / thickness[local] + left_behind[local];
	}

	const auto balances = [&](const std::vector<heating_rate_t<double>>& raw, const std::vector<heating_rate_t<double>>& applied) {
		return heat_balances_of(grid, temperature, raw, applied, scratch);
	};
	const std::vector<heat_balance> across = balances(terms.across, applied_across);
	const std::vector<heat_balance> lifted = balances(terms.lifted, terms.lifted);
	const std::vector<heat_balance> compressed = balances(terms.compressed, terms.compressed);
	const std::vector<heat_balance> diffused = balances(terms.diffused, terms.diffused);

	for (std::size_t layer = 0; layer < grid.layers; ++layer) {
		rows.push_back({
			.at = at,
			.row = row,
			.latitude = grid.cell_latitude[row],
			.layer = layer,
			.share = grid.levels.layer_share[layer],
			.temperature = zonal_spectrum_of(grid.fourier, layer_of(grid, std::span<const temperature_t<double>>(temperature), layer), scratch),
			.divergence = zonal_spectrum_of(grid.fourier, layer_of(grid, std::span<const inverse_time_t<double>>(divergence), layer), scratch),
			.across = across[layer],
			.lifted = lifted[layer],
			.compressed = compressed[layer],
			.diffused = diffused[layer],
		});
	}
}

auto gse::weather::add_dynamics_rows(dynamics_record& record, global_model& model, const dynamics_constants& constants, const instant at, const angle_t<double> poleward_of) -> void {
	trace::scope_guard _{ trace_id<"weather::dynamics_record">() };
	refresh_workspace(model);
	const sphere_grid& grid = model.grid;
	for (std::size_t row = 0; row < corner_rows(grid); ++row) {
		if (abs(grid.corner_latitude[row]) >= poleward_of) {
			add_dynamics_wind_rows(record.winds, model, constants, at, row);
		}
	}
	for (std::size_t row = 0; row < grid.rows; ++row) {
		if (abs(grid.cell_latitude[row]) >= poleward_of) {
			add_dynamics_heat_rows(record.heats, model, constants, at, row);
		}
	}
}
