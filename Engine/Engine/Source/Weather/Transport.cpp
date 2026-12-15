module gse.weather:transport_impl;

import std;

import gse.assert;
import gse.core;
import gse.diag;
import gse.math;

import :dynamics;
import :transport;

auto gse::weather::make_water_shares(const sphere_grid& grid) -> water_shares {
	water_shares water;
	for (std::vector<double>& share : water) {
		share.resize(grid.layers * grid.rows * grid.columns);
	}
	return water;
}

auto gse::weather::make_transport_workspace(const sphere_grid& grid) -> transport_workspace {
	const std::size_t cell_levels = grid.layers * grid.rows * grid.columns;
	const std::size_t cell_edges = (grid.layers + 1) * grid.rows * grid.columns;
	transport_workspace work{
		.air = std::vector<air_load>(cell_levels),
		.sweeps = std::vector<double>(grid.rows),
	};
	for (std::size_t kind = 0; kind < water_kinds; ++kind) {
		work.carried_east[kind].resize(cell_levels);
		work.carried_north[kind].resize(cell_levels);
		work.carried_up[kind].resize(cell_edges);
	}
	return work;
}

auto gse::weather::share_of(water_shares& water, const water_kind kind) -> std::vector<double>& {
	return water[std::to_underlying(kind)];
}

auto gse::weather::share_of(const water_shares& water, const water_kind kind) -> const std::vector<double>& {
	return water[std::to_underlying(kind)];
}

auto gse::weather::layer_air(const sphere_grid& grid, const pressure_t<double> surface_pressure, const std::size_t layer, const std::size_t row) -> air_load {
	return surface_pressure * (grid.levels.edge_share[layer] - grid.levels.edge_share[layer + 1]) * grid.cell_area[row];
}

auto gse::weather::cell_flow_of(const global_model& model, const std::size_t layer, const std::size_t row, const std::size_t column) -> cell_flow {
	const sphere_grid& grid = model.grid;
	const mass_transfer& transferred = model.work.transferred;
	const std::size_t at = cell_level_at(grid, layer, row, column);
	const std::size_t cell = cell_at(grid, row, column);
	const air_load south = row > 0 ? transferred.north[cell_level_at(grid, layer, row - 1, column)] : air_load{};
	const air_load north = row + 1 < grid.rows ? transferred.north[at] : air_load{};
	const air_load below = layer > 0 ? transferred.upward[cell_edge_at(grid, layer, row, column)] : air_load{};
	const air_load above = layer + 1 < grid.layers ? transferred.upward[cell_edge_at(grid, layer + 1, row, column)] : air_load{};
	return {
		.opening = layer_air(grid, transferred.opening_pressure[cell], layer, row),
		.east = transferred.east[at],
		.west = transferred.east[cell_level_at(grid, layer, row, west_of(grid, column))],
		.north = north,
		.south = south,
		.above = above,
		.below = below,
		.closing = layer_air(grid, model.state.surface_pressure[cell], layer, row),
	};
}

auto gse::weather::net_outflow(const cell_flow& flow) -> air_load {
	return flow.east - flow.west + flow.north - flow.south + flow.above - flow.below;
}

auto gse::weather::outflow(const cell_flow& flow) -> air_load {
	const air_load none{};
	return std::max(flow.east, none) + std::max(-flow.west, none) + std::max(flow.north, none) + std::max(-flow.south, none) + std::max(flow.above, none) + std::max(-flow.below, none);
}

auto gse::weather::report_emptied_cell(const cell_flow& flow, const std::size_t layer, const std::size_t row, const std::size_t column) -> void {
	const air_load net = net_outflow(flow);
	assert(
		false,
		"the step's air fluxes empty row {} layer {} column {}; over the step, as shares of its opening air: zonal outflow {:.6f}, meridional outflow {:.6f}, vertical outflow {:.6f}, net {:.6f}; the dynamics closed the cell at {:.6f}, against {:.6f} from the fluxes",
		row,
		layer,
		column,
		(flow.east - flow.west) / flow.opening,
		(flow.north - flow.south) / flow.opening,
		(flow.above - flow.below) / flow.opening,
		net / flow.opening,
		flow.closing / flow.opening,
		1.0 - net / flow.opening
	);
}

auto gse::weather::limited_slope(const double behind, const double here, const double ahead) -> double {
	const double rise = here - behind;
	const double climb = ahead - here;
	if (rise * climb <= 0.0) {
		return 0.0;
	}
	return 2.0 * rise * climb / (rise + climb);
}

auto gse::weather::sweeps_for(const air_load outflow, const air_load air) -> double {
	return std::max(1.0, std::ceil(outflow / (air * outflow_per_sweep)));
}

auto gse::weather::face_share(const double donor_share, const double donor_slope, const air_load flux, const air_load donor_air, const bool forward) -> double {
	const double leaving = abs(flux) / donor_air;
	return donor_share + (forward ? 0.5 : -0.5) * (1.0 - leaving) * donor_slope;
}

auto gse::weather::fill_air(const global_model& model, transport_workspace& work, const std::size_t row) -> void {
	const sphere_grid& grid = model.grid;
	const std::vector<pressure_t<double>>& opening = model.work.transferred.opening_pressure;
	for (std::size_t layer = 0; layer < grid.layers; ++layer) {
		for (std::size_t column = 0; column < grid.columns; ++column) {
			work.air[cell_level_at(grid, layer, row, column)] = layer_air(grid, opening[cell_at(grid, row, column)], layer, row);
		}
	}
}

auto gse::weather::row_sweeps(const global_model& model, const std::size_t row) -> double {
	const sphere_grid& grid = model.grid;
	double sweeps = 1.0;
	for (std::size_t layer = 0; layer < grid.layers; ++layer) {
		for (std::size_t column = 0; column < grid.columns; ++column) {
			const cell_flow flow = cell_flow_of(model, layer, row, column);
			const air_load least = std::min(flow.opening, flow.opening - net_outflow(flow));
			if (least <= air_load{}) {
				report_emptied_cell(flow, layer, row, column);
			}
			sweeps = std::max(sweeps, sweeps_for(outflow(flow), least));
		}
	}
	return sweeps;
}

auto gse::weather::carry_across_faces(const global_model& model, const water_shares& water, transport_workspace& work, const std::size_t row, const double sweeps) -> void {
	const sphere_grid& grid = model.grid;
	const mass_transfer& transferred = model.work.transferred;
	const bool has_north = row + 1 < grid.rows;
	for (std::size_t layer = 0; layer < grid.layers; ++layer) {
		const auto at = [&](const std::size_t r, const std::size_t column) {
			return cell_level_at(grid, layer, r, column);
		};
		for (std::size_t column = 0; column < grid.columns; ++column) {
			const std::size_t here = at(row, column);
			const air_load east = transferred.east[here] / sweeps;
			const bool eastward = east >= air_load{};
			const std::size_t zonal_donor = eastward ? column : east_of(grid, column);
			const air_load north = has_north ? transferred.north[here] / sweeps : air_load{};
			const bool northward = north >= air_load{};
			const std::size_t meridional_donor = northward ? row : row + 1;
			const bool inside = meridional_donor > 0 && meridional_donor + 1 < grid.rows;
			for (std::size_t kind = 0; kind < water_kinds; ++kind) {
				const std::vector<double>& share = water[kind];
				const double zonal_slope = limited_slope(share[at(row, west_of(grid, zonal_donor))], share[at(row, zonal_donor)], share[at(row, east_of(grid, zonal_donor))]);
				work.carried_east[kind][here] = east * face_share(share[at(row, zonal_donor)], zonal_slope, east, work.air[at(row, zonal_donor)], eastward);
				if (has_north) {
					const std::size_t from = at(meridional_donor, column);
					const double meridional_slope = inside ? limited_slope(share[at(meridional_donor - 1, column)], share[from], share[at(meridional_donor + 1, column)]) : 0.0;
					work.carried_north[kind][here] = north * face_share(share[from], meridional_slope, north, work.air[from], northward);
				}
			}
		}
	}

	for (std::size_t column = 0; column < grid.columns; ++column) {
		const auto at = [&](const std::size_t layer) {
			return cell_level_at(grid, layer, row, column);
		};
		for (std::size_t edge = 1; edge < grid.layers; ++edge) {
			const std::size_t crossing = cell_edge_at(grid, edge, row, column);
			const air_load rising = transferred.upward[crossing] / sweeps;
			const bool upward = rising >= air_load{};
			const std::size_t donor = upward ? edge - 1 : edge;
			const bool inside = donor > 0 && donor + 1 < grid.layers;
			for (std::size_t kind = 0; kind < water_kinds; ++kind) {
				const std::vector<double>& share = water[kind];
				const double slope = inside ? limited_slope(share[at(donor - 1)], share[at(donor)], share[at(donor + 1)]) : 0.0;
				work.carried_up[kind][crossing] = rising * face_share(share[at(donor)], slope, rising, work.air[at(donor)], upward);
			}
		}
	}
}

auto gse::weather::receive_through_faces(const global_model& model, water_shares& water, transport_workspace& work, const std::size_t row, const double sweeps) -> void {
	const sphere_grid& grid = model.grid;
	const mass_transfer& transferred = model.work.transferred;
	const bool has_north = row + 1 < grid.rows;
	const bool has_south = row > 0;
	for (std::size_t layer = 0; layer < grid.layers; ++layer) {
		const bool has_below = layer > 0;
		const bool has_above = layer + 1 < grid.layers;
		for (std::size_t column = 0; column < grid.columns; ++column) {
			const std::size_t here = cell_level_at(grid, layer, row, column);
			const std::size_t west = cell_level_at(grid, layer, row, west_of(grid, column));
			const std::size_t south = has_south ? cell_level_at(grid, layer, row - 1, column) : here;
			const std::size_t top = cell_edge_at(grid, layer + 1, row, column);
			const std::size_t bottom = cell_edge_at(grid, layer, row, column);
			const air_load leaving = transferred.east[here] - transferred.east[west]
				+ (has_north ? transferred.north[here] : air_load{}) - (has_south ? transferred.north[south] : air_load{})
				+ (has_above ? transferred.upward[top] : air_load{}) - (has_below ? transferred.upward[bottom] : air_load{});
			const air_load kept = work.air[here] - leaving / sweeps;
			for (std::size_t kind = 0; kind < water_kinds; ++kind) {
				const air_load carried_out = work.carried_east[kind][here] - work.carried_east[kind][west]
					+ (has_north ? work.carried_north[kind][here] : air_load{}) - (has_south ? work.carried_north[kind][south] : air_load{})
					+ (has_above ? work.carried_up[kind][top] : air_load{}) - (has_below ? work.carried_up[kind][bottom] : air_load{});
				water[kind][here] = (work.air[here] * water[kind][here] - carried_out) / kept;
			}
			work.air[here] = kept;
		}
	}
}

auto gse::weather::carry_water(const global_model& model, water_shares& water, transport_workspace& work, const row_schedule schedule) -> void {
	trace::scope_guard _{ trace_id<"weather::water_transport">() };
	const sphere_grid& grid = model.grid;

	for_each_row(grid.rows, schedule, [&](const std::size_t row) {
		fill_air(model, work, row);
		work.sweeps[row] = row_sweeps(model, row);
	});

	const double sweeps = std::ranges::max(work.sweeps);
	for (double swept = 0.0; swept < sweeps; swept += 1.0) {
		for_each_row(grid.rows, schedule, [&](const std::size_t row) {
			carry_across_faces(model, water, work, row, sweeps);
		});
		for_each_row(grid.rows, schedule, [&](const std::size_t row) {
			receive_through_faces(model, water, work, row, sweeps);
		});
	}
}
