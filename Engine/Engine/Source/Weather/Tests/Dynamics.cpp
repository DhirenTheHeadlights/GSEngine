module gse.tests.weather_dynamics;

import gse.math;
import gse.test;
import gse.weather;
import std;

namespace gse::tests::weather_dynamics {
	auto earth_world() -> gse::weather::global_world;

	auto earth_model() -> gse::weather::global_model;

	auto run_steps(
		gse::weather::global_model& model,
		std::size_t steps
	) -> void;

	auto disturbed_pressure(
		angle_t<double> latitude,
		angle_t<double> longitude
	) -> pressure_t<double>;

	auto disturbed_temperature(
		angle_t<double> latitude,
		angle_t<double> longitude,
		double share
	) -> temperature_t<double>;

	auto disturbed_east(
		angle_t<double> latitude,
		angle_t<double> longitude
	) -> velocity_t<double>;

	auto disturbed_north(
		angle_t<double> latitude,
		angle_t<double> longitude
	) -> velocity_t<double>;

	auto disturb(
		gse::weather::global_model& model
	) -> void;

	auto shear(
		gse::weather::global_model& model
	) -> void;

	auto wave_row(
		std::size_t columns,
		std::size_t wave
	) -> std::vector<double>;

	auto filter_one_row(
		std::span<const double> response,
		std::span<const double> row
	) -> std::vector<double>;

	auto filtered_by_direct_sum(
		std::span<const double> response,
		std::span<const double> row
	) -> std::vector<double>;

	auto patchy_share(
		angle_t<double> latitude,
		angle_t<double> longitude,
		double share
	) -> double;

	auto water_mass(
		const gse::weather::global_model& model,
		std::span<const pressure_t<double>> surface_pressure,
		std::span<const double> share
	) -> gse::weather::air_load;

	auto carry_one_step(
		gse::weather::global_model& model,
		gse::weather::water_shares& water,
		gse::weather::transport_workspace& work
	) -> void;

	auto open_sea(
		temperature_t<double> temperature,
		length_t<double> depth
	) -> gse::weather::column_base;

	auto sea_temperature(
		const gse::weather::column_base& base
	) -> temperature_t<double>;

	auto sea_heat(
		const gse::weather::sphere_grid& grid,
		std::span<const gse::weather::column_base> bases
	) -> energy_t<double>;

	auto spread_for(
		const gse::weather::global_model& model,
		std::vector<gse::weather::column_base>& bases,
		std::vector<gse::weather::climate_tally>& tallies,
		length_t<double> depth,
		std::size_t steps
	) -> void;
}

auto gse::tests::weather_dynamics::earth_world() -> gse::weather::global_world {
	return {
		.radius = kilometers(6371.0088),
		.gravity = meters_per_second_squared(9.8203),
		.rotation = per_second(7.2921159e-5),
		.air = {
			.specific_gas_constant = joules_per_kilogram_kelvin(287.05287),
			.specific_heat = joules_per_kilogram_kelvin(1004.685),
		},
	};
}

auto gse::tests::weather_dynamics::earth_model() -> gse::weather::global_model {
	return gse::weather::make_global_model(gse::weather::dynamics_constants{}, earth_world());
}

auto gse::tests::weather_dynamics::run_steps(gse::weather::global_model& model, const std::size_t steps) -> void {
	for (std::size_t step = 0; step < steps; ++step) {
		gse::weather::step_dynamics(
			model,
			gse::weather::dynamics_constants{},
			gse::weather::row_schedule::in_turn
		);
	}
}

auto gse::tests::weather_dynamics::disturbed_pressure(const angle_t<double> latitude, const angle_t<double> longitude) -> pressure_t<double> {
	return hectopascals(1000.0) + hectopascals(8.0) * (sin(latitude) * cos(longitude)) + hectopascals(3.0) * (cos(latitude) * cos(
		longitude * 2.0
	));
}

auto gse::tests::weather_dynamics::disturbed_temperature(const angle_t<double> latitude, const angle_t<double> longitude, const double share) -> temperature_t<double> {
	return kelvins(290.0) - kelvins(30.0) * (sin(latitude) * sin(latitude)) - kelvins(60.0) * (1.0 - share) + kelvins(5.0) * (sin(latitude) * sin(longitude) * share);
}

auto gse::tests::weather_dynamics::disturbed_east(const angle_t<double> latitude, const angle_t<double> longitude) -> velocity_t<double> {
	return meters_per_second(15.0) * cos(latitude) + meters_per_second(5.0) * (sin(latitude) * cos(longitude));
}

auto gse::tests::weather_dynamics::disturbed_north(const angle_t<double> latitude, const angle_t<double> longitude) -> velocity_t<double> {
	return meters_per_second(4.0) * (cos(latitude) * sin(longitude * 3.0)) + meters_per_second(2.0) * (sin(latitude) * cos(latitude));
}

auto gse::tests::weather_dynamics::disturb(gse::weather::global_model& model) -> void {
	const gse::weather::sphere_grid& grid = model.grid;
	gse::weather::global_state& state = model.state;
	for (std::size_t row = 0; row < grid.rows; ++row) {
		for (std::size_t column = 0; column < grid.columns; ++column) {
			const angle_t<double> latitude = grid.cell_latitude[row];
			const angle_t<double> longitude = gse::weather::cell_longitude(grid, column);
			state.surface_pressure[gse::weather::cell_at(grid, row, column)] = disturbed_pressure(
				latitude,
				longitude
			);
			for (std::size_t layer = 0; layer < grid.layers; ++layer) {
				state.temperature[gse::weather::cell_level_at(grid, layer, row, column)] = disturbed_temperature(
					latitude,
					longitude,
					grid.levels.layer_share[layer]
				);
			}
		}
	}
	for (std::size_t row = 0; row < gse::weather::corner_rows(grid); ++row) {
		for (std::size_t column = 0; column < grid.columns; ++column) {
			const angle_t<double> latitude = grid.corner_latitude[row];
			const angle_t<double> longitude = grid.zonal_step * (static_cast<double>(column) + 1.0);
			for (std::size_t layer = 0; layer < grid.layers; ++layer) {
				const std::size_t at = gse::weather::corner_level_at(grid, layer, row, column);
				state.east[at] = disturbed_east(latitude, longitude);
				state.north[at] = disturbed_north(latitude, longitude);
			}
		}
	}
}

auto gse::tests::weather_dynamics::shear(gse::weather::global_model& model) -> void {
	const gse::weather::sphere_grid& grid = model.grid;
	for (std::size_t layer = 0; layer < grid.layers; ++layer) {
		const double share = grid.levels.layer_share[layer];
		for (std::size_t row = 0; row < gse::weather::corner_rows(grid); ++row) {
			for (std::size_t column = 0; column < grid.columns; ++column) {
				const std::size_t at = gse::weather::corner_level_at(grid, layer, row, column);
				model.state.east[at] = model.state.east[at] * (1.5 - share) + meters_per_second(6.0) * (share * share);
				model.state.north[at] = model.state.north[at] * (0.5 + share) - meters_per_second(3.0) * share;
			}
		}
	}
}

auto gse::tests::weather_dynamics::wave_row(const std::size_t columns, const std::size_t wave) -> std::vector<double> {
	std::vector<double> row(columns);
	for (std::size_t column = 0; column < columns; ++column) {
		row[column] = std::cos(
			2.0 * std::numbers::pi * static_cast<double>(wave * column) / static_cast<double>(columns)
		);
	}
	return row;
}

auto gse::tests::weather_dynamics::filter_one_row(const std::span<const double> response, const std::span<const double> row) -> std::vector<double> {
	const gse::weather::fourier_plan plan = gse::weather::make_fourier_plan(row.size());
	std::vector<std::complex<double>> scratch(2 * row.size());
	std::vector<double> filtered(row.size());
	gse::weather::filter_rows(
		plan,
		response,
		row,
		std::span(filtered),
		{ .first = 0, .stride = row.size(), .count = 1 },
		std::span(scratch)
	);
	return filtered;
}

auto gse::tests::weather_dynamics::filtered_by_direct_sum(const std::span<const double> response, const std::span<const double> row) -> std::vector<double> {
	const std::size_t columns = row.size();
	const double count = static_cast<double>(columns);
	std::vector<double> filtered(columns);
	for (std::size_t wave = 0; wave < columns; ++wave) {
		std::complex<double> amplitude;
		for (std::size_t column = 0; column < columns; ++column) {
			amplitude += row[column] * std::polar(
				1.0,
				-2.0 * std::numbers::pi * static_cast<double>(wave * column % columns) / count
			);
		}
		for (std::size_t column = 0; column < columns; ++column) {
			filtered[column] += (response[wave] * amplitude * std::polar(1.0, 2.0 * std::numbers::pi * static_cast<double>(wave * column % columns) / count)).real() / count;
		}
	}
	return filtered;
}

auto gse::tests::weather_dynamics::patchy_share(const angle_t<double> latitude, const angle_t<double> longitude, const double share) -> double {
	const double patch = std::max(0.0, cos(longitude * 3.0) * cos(latitude));
	return 0.01 * share * share * patch + (sin(latitude) > 0.5 ? 1e-3 : 0.0);
}

auto gse::tests::weather_dynamics::water_mass(const gse::weather::global_model& model, const std::span<const pressure_t<double>> surface_pressure, const std::span<const double> share) -> gse::weather::air_load {
	const gse::weather::sphere_grid& grid = model.grid;
	gse::weather::air_load total;
	for (std::size_t layer = 0; layer < grid.layers; ++layer) {
		for (std::size_t row = 0; row < grid.rows; ++row) {
			for (std::size_t column = 0; column < grid.columns; ++column) {
				const std::size_t at = gse::weather::cell_level_at(grid, layer, row, column);
				total += gse::weather::layer_air(grid, surface_pressure[gse::weather::cell_at(grid, row, column)], layer, row) * share[at];
			}
		}
	}
	return total;
}

auto gse::tests::weather_dynamics::carry_one_step(gse::weather::global_model& model, gse::weather::water_shares& water, gse::weather::transport_workspace& work) -> void {
	run_steps(model, 1);
	gse::weather::carry_water(model, water, work, gse::weather::row_schedule::in_turn);
}

auto gse::tests::weather_dynamics::open_sea(const temperature_t<double> temperature, const length_t<double> depth) -> gse::weather::column_base {
	return {
		.ground = gse::weather::open_water_ground{ .temperature = temperature, .depth = depth },
	};
}

auto gse::tests::weather_dynamics::sea_temperature(const gse::weather::column_base& base) -> temperature_t<double> {
	return std::get<gse::weather::open_water_ground>(base.ground).temperature;
}

auto gse::tests::weather_dynamics::sea_heat(const gse::weather::sphere_grid& grid, const std::span<const gse::weather::column_base> bases) -> energy_t<double> {
	const gse::weather::model_constants constants{};
	energy_t<double> total;
	for (std::size_t row = 0; row < grid.rows; ++row) {
		for (std::size_t column = 0; column < grid.columns; ++column) {
			total += gse::weather::ground_heat(bases[gse::weather::cell_at(grid, row, column)].ground, constants) * grid.cell_area[row];
		}
	}
	return total;
}

auto gse::tests::weather_dynamics::spread_for(const gse::weather::global_model& model, std::vector<gse::weather::column_base>& bases, std::vector<gse::weather::climate_tally>& tallies, const length_t<double> depth, const std::size_t steps) -> void {
	gse::weather::sea_spreading spreading = gse::weather::make_sea_spreading(model.grid);
	for (std::size_t step = 0; step < steps; ++step) {
		gse::weather::spread_sea(
			spreading,
			bases,
			tallies,
			model,
			depth,
			gse::weather::dynamics_constants{}.step,
			gse::weather::row_schedule::in_turn
		);
	}
}

auto gse::tests::weather_dynamics::air_mass_is_kept_over_mountains(test::context& ctx) -> void {
	gse::weather::global_model model = earth_model();
	gse::weather::start_benchmark(
		gse::weather::resting_mountain{},
		model,
		{},
		gse::weather::row_schedule::in_turn
	);
	const gse::weather::sphere_grid& grid = model.grid;
	for (std::size_t row = 0; row < gse::weather::corner_rows(grid); ++row) {
		for (std::size_t column = 0; column < grid.columns; ++column) {
			const angle_t<double> longitude = grid.zonal_step * (static_cast<double>(column) + 1.0);
			for (std::size_t layer = 0; layer < grid.layers; ++layer) {
				const std::size_t at = gse::weather::corner_level_at(grid, layer, row, column);
				model.state.east[at] = disturbed_east(grid.corner_latitude[row], longitude);
				model.state.north[at] = disturbed_north(grid.corner_latitude[row], longitude);
			}
		}
	}

	const mass_t<double> opening = gse::weather::total_air_mass(model);
	run_steps(model, 12);
	const mass_t<double> closing = gse::weather::total_air_mass(model);

	ctx.expect(gse::weather::fastest_wind(model) < meters_per_second(150.0));
	ctx.expect_near(closing / opening, 1.0, 1e-12);
}

auto gse::tests::weather_dynamics::isothermal_air_over_mountains_stays_at_rest(test::context& ctx) -> void {
	gse::weather::global_model model = earth_model();
	gse::weather::start_benchmark(
		gse::weather::resting_mountain{},
		model,
		{},
		gse::weather::row_schedule::in_turn
	);
	const gse::weather::global_world& world = model.world;
	const temperature_t<double> uniform = kelvins(250.0);
	for (std::size_t cell = 0; cell < model.surface_height.size(); ++cell) {
		model.state.surface_pressure[cell] = hectopascals(1000.0) * std::exp(
			-(world.gravity * model.surface_height[cell]) / (world.air.specific_gas_constant * uniform)
		);
	}
	std::ranges::fill(model.state.temperature, uniform);
	const std::vector<pressure_t<double>> opening = model.state.surface_pressure;

	run_steps(model, 48);

	pressure_t<double> moved;
	for (std::size_t cell = 0; cell < opening.size(); ++cell) {
		moved = std::max(moved, abs(model.state.surface_pressure[cell] - opening[cell]));
	}
	temperature_difference_t<double> warmed;
	for (const temperature_t<double> temperature : model.state.temperature) {
		warmed = std::max(warmed, abs(temperature - uniform));
	}
	ctx.expect(gse::weather::fastest_wind(model) < meters_per_second(1e-8));
	ctx.expect(moved < pascals(1e-6));
	ctx.expect(warmed < kelvins(1e-9));
}

auto gse::tests::weather_dynamics::mirrored_start_gives_mirrored_state(test::context& ctx) -> void {
	gse::weather::global_model model = earth_model();
	disturb(model);
	gse::weather::global_model mirrored = earth_model();
	const gse::weather::sphere_grid& grid = model.grid;
	const std::size_t corners = gse::weather::corner_rows(grid);

	for (std::size_t row = 0; row < grid.rows; ++row) {
		const std::size_t across = grid.rows - 1 - row;
		for (std::size_t column = 0; column < grid.columns; ++column) {
			mirrored.state.surface_pressure[gse::weather::cell_at(grid, row, column)] = model.state.surface_pressure[gse::weather::cell_at(grid, across, column)];
			for (std::size_t layer = 0; layer < grid.layers; ++layer) {
				mirrored.state.temperature[gse::weather::cell_level_at(grid, layer, row, column)] = model.state.temperature[gse::weather::cell_level_at(grid, layer, across, column)];
			}
		}
	}
	for (std::size_t row = 0; row < corners; ++row) {
		const std::size_t across = corners - 1 - row;
		for (std::size_t layer = 0; layer < grid.layers; ++layer) {
			for (std::size_t column = 0; column < grid.columns; ++column) {
				const std::size_t at = gse::weather::corner_level_at(grid, layer, row, column);
				const std::size_t from = gse::weather::corner_level_at(grid, layer, across, column);
				mirrored.state.east[at] = model.state.east[from];
				mirrored.state.north[at] = -model.state.north[from];
			}
		}
	}

	run_steps(model, 6);
	run_steps(mirrored, 6);

	pressure_t<double> pressure_gap;
	temperature_difference_t<double> temperature_gap;
	velocity_t<double> wind_gap;
	for (std::size_t row = 0; row < grid.rows; ++row) {
		const std::size_t across = grid.rows - 1 - row;
		for (std::size_t column = 0; column < grid.columns; ++column) {
			pressure_gap = std::max(
				pressure_gap,
				abs(
					mirrored.state.surface_pressure[gse::weather::cell_at(grid, row, column)] - model.state.surface_pressure[gse::weather::cell_at(grid, across, column)]
				)
			);
			for (std::size_t layer = 0; layer < grid.layers; ++layer) {
				temperature_gap = std::max(
					temperature_gap,
					abs(
						mirrored.state.temperature[gse::weather::cell_level_at(grid, layer, row, column)] - model.state.temperature[gse::weather::cell_level_at(grid, layer, across, column)]
					)
				);
			}
		}
	}
	for (std::size_t row = 0; row < corners; ++row) {
		const std::size_t across = corners - 1 - row;
		for (std::size_t layer = 0; layer < grid.layers; ++layer) {
			for (std::size_t column = 0; column < grid.columns; ++column) {
				const std::size_t at = gse::weather::corner_level_at(grid, layer, row, column);
				const std::size_t from = gse::weather::corner_level_at(grid, layer, across, column);
				wind_gap = std::max(
					{ wind_gap, abs(mirrored.state.east[at] - model.state.east[from]), abs(mirrored.state.north[at] + model.state.north[from]) }
				);
			}
		}
	}

	ctx.expect(gse::weather::fastest_wind(model) < meters_per_second(150.0));
	ctx.expect(pressure_gap < pascals(1e-7));
	ctx.expect(temperature_gap < kelvins(1e-9));
	ctx.expect(wind_gap < meters_per_second(1e-9));
}

auto gse::tests::weather_dynamics::zonally_uniform_start_stays_uniform(test::context& ctx) -> void {
	gse::weather::global_model model = earth_model();
	const gse::weather::sphere_grid& grid = model.grid;
	gse::weather::global_state& state = model.state;
	for (std::size_t row = 0; row < grid.rows; ++row) {
		const angle_t<double> latitude = grid.cell_latitude[row];
		for (std::size_t column = 0; column < grid.columns; ++column) {
			state.surface_pressure[gse::weather::cell_at(grid, row, column)] = hectopascals(1000.0) + hectopascals(6.0) * sin(latitude);
			for (std::size_t layer = 0; layer < grid.layers; ++layer) {
				state.temperature[gse::weather::cell_level_at(grid, layer, row, column)] = disturbed_temperature(
					latitude,
					degrees(0.0),
					grid.levels.layer_share[layer]
				);
			}
		}
	}
	for (std::size_t row = 0; row < gse::weather::corner_rows(grid); ++row) {
		for (std::size_t layer = 0; layer < grid.layers; ++layer) {
			for (std::size_t column = 0; column < grid.columns; ++column) {
				const std::size_t at = gse::weather::corner_level_at(grid, layer, row, column);
				state.east[at] = disturbed_east(grid.corner_latitude[row], degrees(90.0));
				state.north[at] = meters_per_second(1.0) * sin(grid.corner_latitude[row] * 2.0);
			}
		}
	}

	run_steps(model, 6);

	pressure_t<double> pressure_spread;
	temperature_difference_t<double> temperature_spread;
	velocity_t<double> wind_spread;
	for (std::size_t row = 0; row < grid.rows; ++row) {
		for (std::size_t column = 1; column < grid.columns; ++column) {
			pressure_spread = std::max(
				pressure_spread,
				abs(
					state.surface_pressure[gse::weather::cell_at(grid, row, column)] - state.surface_pressure[gse::weather::cell_at(grid, row, 0)]
				)
			);
			for (std::size_t layer = 0; layer < grid.layers; ++layer) {
				temperature_spread = std::max(
					temperature_spread,
					abs(
						state.temperature[gse::weather::cell_level_at(grid, layer, row, column)] - state.temperature[gse::weather::cell_level_at(grid, layer, row, 0)]
					)
				);
			}
		}
	}
	for (std::size_t row = 0; row < gse::weather::corner_rows(grid); ++row) {
		for (std::size_t layer = 0; layer < grid.layers; ++layer) {
			const std::size_t first = gse::weather::corner_level_at(grid, layer, row, 0);
			for (std::size_t column = 1; column < grid.columns; ++column) {
				const std::size_t at = gse::weather::corner_level_at(grid, layer, row, column);
				wind_spread = std::max(
					{ wind_spread, abs(state.east[at] - state.east[first]), abs(state.north[at] - state.north[first]) }
				);
			}
		}
	}

	ctx.expect(gse::weather::fastest_wind(model) < meters_per_second(150.0));
	ctx.expect_eq(pressure_spread, pressure_t<double>{});
	ctx.expect_eq(temperature_spread, temperature_difference_t<double>{});
	ctx.expect_eq(wind_spread, velocity_t<double>{});
}

auto gse::tests::weather_dynamics::polar_filter_keeps_the_zonal_mean_and_long_waves(test::context& ctx) -> void {
	constexpr std::size_t columns = 96;
	const angle_t<double> reference = degrees(45.0);
	ctx.expect(!gse::weather::polar_filter(degrees(30.0), columns, reference).has_value());

	const gse::weather::row_filter response = gse::weather::polar_filter(
		degrees(80.0),
		columns,
		reference
	);
	if (!ctx.expect(response.has_value())) {
		return;
	}
	const std::span<const double> weights(*response);

	const std::vector<double> long_wave = wave_row(columns, 3);
	const std::vector<double> kept = filter_one_row(weights, long_wave);
	for (std::size_t column = 0; column < columns; ++column) {
		ctx.expect_near(kept[column], long_wave[column], 1e-12);
	}

	constexpr std::size_t short_wave_number = 47;
	const std::vector<double> short_wave = wave_row(columns, short_wave_number);
	const std::vector<double> damped = filter_one_row(weights, short_wave);
	const double ratio = (cos(degrees(80.0)) / cos(reference)) / std::sin(
		std::numbers::pi * static_cast<double>(short_wave_number) / static_cast<double>(columns)
	);
	for (std::size_t column = 0; column < columns; ++column) {
		ctx.expect_near(damped[column], short_wave[column] * ratio * ratio, 1e-12);
	}

	std::vector<double> mixed(columns);
	for (std::size_t column = 0; column < columns; ++column) {
		mixed[column] = 2.0 + long_wave[column] + 0.5 * short_wave[column];
	}
	const std::vector<double> mixed_filtered = filter_one_row(weights, mixed);
	ctx.expect_near(
		std::ranges::fold_left(mixed_filtered, 0.0, std::plus{}),
		std::ranges::fold_left(mixed, 0.0, std::plus{}),
		1e-11
	);
}

auto gse::tests::weather_dynamics::fourier_filter_matches_the_direct_sum(test::context& ctx) -> void {
	constexpr std::size_t columns = 96;
	const angle_t<double> reference = degrees(45.0);
	std::mt19937_64 random(1994);
	std::uniform_real_distribution<double> share(-1.0, 1.0);

	for (const angle_t<double> latitude : { degrees(46.875), degrees(61.875), degrees(76.875), degrees(88.125) }) {
		const gse::weather::row_filter response = gse::weather::polar_filter(
			latitude,
			columns,
			reference
		);
		if (!ctx.expect(response.has_value())) {
			continue;
		}

		std::vector<double> rows(3 * columns);
		for (double& value : rows) {
			value = 250.0 + 10.0 * share(random);
		}
		const gse::weather::fourier_plan plan = gse::weather::make_fourier_plan(columns);
		std::vector<std::complex<double>> scratch(2 * columns);
		std::vector<double> filtered(rows.size());
		gse::weather::filter_rows(
			plan,
			std::span<const double>(*response),
			std::span<const double>(rows),
			std::span(filtered),
			{ .first = 0, .stride = columns, .count = 3 },
			std::span(scratch)
		);

		for (std::size_t row = 0; row < 3; ++row) {
			const std::span<const double> source = std::span<const double>(rows).subspan(
				row * columns,
				columns
			);
			const std::vector<double> expected = filtered_by_direct_sum(*response, source);
			for (std::size_t column = 0; column < columns; ++column) {
				ctx.expect_near(filtered[row * columns + column], expected[column], 1e-10);
			}
		}
	}
}

auto gse::tests::weather_dynamics::fourier_filter_keeps_a_uniform_row_exactly(test::context& ctx) -> void {
	constexpr std::size_t columns = 96;
	const gse::weather::row_filter response = gse::weather::polar_filter(
		degrees(86.25),
		columns,
		degrees(45.0)
	);
	if (!ctx.expect(response.has_value())) {
		return;
	}

	const std::vector<double> uniform(columns, 287.123456789);
	const std::vector<double> filtered = filter_one_row(*response, uniform);
	for (const double value : filtered) {
		ctx.expect_eq(value, uniform.front());
	}
}

auto gse::tests::weather_dynamics::momentum_advection_keeps_kinetic_energy(test::context& ctx) -> void {
	const gse::weather::dynamics_constants unfiltered{ .filter_latitude = degrees(89.0) };
	gse::weather::global_model model = gse::weather::make_global_model(unfiltered, earth_world());
	ctx.expect(
		std::ranges::none_of(
			model.grid.cell_filter,
			[](const gse::weather::row_filter& filter) { return filter.has_value(); }
		)
	);
	disturb(model);
	shear(model);

	const gse::weather::energy_balance energy = gse::weather::advection_energy_of(
		model,
		unfiltered
	);
	ctx.expect(energy.exchanged > watts(0.0));
	ctx.expect_near(energy.created / energy.exchanged, 0.0, 1e-12);
}

auto gse::tests::weather_dynamics::filtered_momentum_advection_keeps_kinetic_energy(test::context& ctx) -> void {
	const gse::weather::dynamics_constants constants{};
	gse::weather::global_model model = gse::weather::make_global_model(constants, earth_world());
	ctx.expect(
		std::ranges::any_of(
			model.grid.corner_filter,
			[](const gse::weather::row_filter& filter) { return filter.has_value(); }
		)
	);
	disturb(model);
	shear(model);

	const gse::weather::energy_balance energy = gse::weather::advection_energy_of(model, constants);
	ctx.expect(energy.exchanged > watts(0.0));
	ctx.expect_near(energy.created / energy.exchanged, 0.0, 1e-12);
}

auto gse::tests::weather_dynamics::filtered_heat_advection_keeps_heat_and_its_spread(test::context& ctx) -> void {
	const gse::weather::dynamics_constants constants{};
	gse::weather::global_model model = gse::weather::make_global_model(constants, earth_world());
	ctx.expect(
		std::ranges::any_of(
			model.grid.cell_filter,
			[](const gse::weather::row_filter& filter) { return filter.has_value(); }
		)
	);
	disturb(model);
	shear(model);

	const gse::weather::heat_advection_balance balance = gse::weather::heat_advection_of(
		model,
		constants
	);
	ctx.expect(balance.heat.exchanged > watts(0.0));
	ctx.expect_near(balance.heat.created / balance.heat.exchanged, 0.0, 1e-12);
	ctx.expect(balance.spread.exchanged > gse::weather::spread_rate{});
	ctx.expect_near(balance.spread.created / balance.spread.exchanged, 0.0, 1e-12);
}

auto gse::tests::weather_dynamics::filtered_horizontal_heating_keeps_each_row_heat(test::context& ctx) -> void {
	const gse::weather::dynamics_constants constants{};
	gse::weather::global_model model = gse::weather::make_global_model(constants, earth_world());
	ctx.expect(
		std::ranges::any_of(
			model.grid.cell_filter,
			[](const gse::weather::row_filter& filter) { return filter.has_value(); }
		)
	);
	disturb(model);
	shear(model);
	ctx.expect(
		std::ranges::max(model.state.surface_pressure) - std::ranges::min(model.state.surface_pressure) > hectopascals(5.0)
	);

	const gse::weather::heat_advection_balance balance = gse::weather::heat_advection_of(
		model,
		constants
	);
	ctx.expect(balance.filtered.exchanged > watts(0.0));
	ctx.expect_near(balance.filtered.created / balance.filtered.exchanged, 0.0, 1e-12);
}

auto gse::tests::weather_dynamics::pressure_work_balances_compression(test::context& ctx) -> void {
	const gse::weather::dynamics_constants unfiltered{ .filter_latitude = degrees(89.0) };
	gse::weather::global_model model = gse::weather::make_global_model(unfiltered, earth_world());
	ctx.expect(
		std::ranges::none_of(
			model.grid.cell_filter,
			[](const gse::weather::row_filter& filter) { return filter.has_value(); }
		)
	);
	gse::weather::start_benchmark(
		gse::weather::resting_mountain{},
		model,
		{},
		gse::weather::row_schedule::in_turn
	);
	ctx.expect(std::ranges::max(model.surface_height) > meters(1000.0));
	disturb(model);
	shear(model);

	const gse::weather::energy_balance energy = gse::weather::conversion_energy_of(
		model,
		unfiltered
	);
	ctx.expect(energy.exchanged > watts(0.0));
	ctx.expect_near(energy.created / energy.exchanged, 0.0, 1e-12);
}

auto gse::tests::weather_dynamics::carried_air_matches_the_dynamics(test::context& ctx) -> void {
	gse::weather::global_model model = earth_model();
	disturb(model);
	shear(model);
	gse::weather::water_shares water = gse::weather::make_water_shares(model.grid);
	gse::weather::transport_workspace work = gse::weather::make_transport_workspace(model.grid);
	const gse::weather::sphere_grid& grid = model.grid;

	for (std::size_t step = 0; step < 6; ++step) {
		carry_one_step(model, water, work);
	}

	double worst = 0.0;
	for (std::size_t layer = 0; layer < grid.layers; ++layer) {
		for (std::size_t row = 0; row < grid.rows; ++row) {
			for (std::size_t column = 0; column < grid.columns; ++column) {
				const gse::weather::air_load expected = gse::weather::layer_air(
					grid,
					model.state.surface_pressure[gse::weather::cell_at(grid, row, column)],
					layer,
					row
				);
				worst = std::max(
					worst,
					std::abs(
						work.air[gse::weather::cell_level_at(grid, layer, row, column)] / expected - 1.0
					)
				);
			}
		}
	}
	ctx.expect(worst < 1e-12);
}

auto gse::tests::weather_dynamics::uniform_water_stays_uniform(test::context& ctx) -> void {
	gse::weather::global_model model = earth_model();
	disturb(model);
	shear(model);
	gse::weather::water_shares water = gse::weather::make_water_shares(model.grid);
	for (std::vector<double>& share : water) {
		std::ranges::fill(share, 4e-3);
	}
	gse::weather::transport_workspace work = gse::weather::make_transport_workspace(model.grid);

	for (std::size_t step = 0; step < 6; ++step) {
		carry_one_step(model, water, work);
	}

	double worst = 0.0;
	for (const std::vector<double>& share : water) {
		for (const double value : share) {
			worst = std::max(worst, std::abs(value / 4e-3 - 1.0));
		}
	}
	ctx.expect(worst < 1e-12);
}

auto gse::tests::weather_dynamics::carried_water_is_conserved_and_positive(test::context& ctx) -> void {
	gse::weather::global_model model = earth_model();
	disturb(model);
	shear(model);
	const gse::weather::sphere_grid& grid = model.grid;
	gse::weather::water_shares water = gse::weather::make_water_shares(grid);
	for (std::vector<double>& share : water) {
		for (std::size_t layer = 0; layer < grid.layers; ++layer) {
			for (std::size_t row = 0; row < grid.rows; ++row) {
				for (std::size_t column = 0; column < grid.columns; ++column) {
					share[gse::weather::cell_level_at(grid, layer, row, column)] = patchy_share(
						grid.cell_latitude[row],
						gse::weather::cell_longitude(grid, column),
						grid.levels.layer_share[layer]
					);
				}
			}
		}
	}
	const std::vector<double>& vapour = gse::weather::share_of(
		water,
		gse::weather::water_kind::vapour
	);
	const gse::weather::air_load opening = water_mass(model, model.state.surface_pressure, vapour);
	const double highest = std::ranges::max(vapour);
	gse::weather::transport_workspace work = gse::weather::make_transport_workspace(grid);

	for (std::size_t step = 0; step < 12; ++step) {
		carry_one_step(model, water, work);
	}

	const gse::weather::air_load closing = water_mass(model, model.state.surface_pressure, vapour);
	ctx.expect_near(closing / opening, 1.0, 1e-12);
	ctx.expect(std::ranges::min(vapour) >= 0.0);
	ctx.expect(std::ranges::max(vapour) <= highest * (1.0 + 1e-9));
}

auto gse::tests::weather_dynamics::water_circling_through_a_cap_cell_keeps_it_filled(test::context& ctx) -> void {
	gse::weather::global_model model = earth_model();
	disturb(model);
	const gse::weather::sphere_grid& grid = model.grid;
	gse::weather::mass_transfer& transferred = model.work.transferred;
	std::ranges::copy(model.state.surface_pressure, transferred.opening_pressure.begin());
	for (std::vector<gse::weather::air_load>* field : { &transferred.east, &transferred.north, &transferred.upward }) {
		std::ranges::fill(*field, gse::weather::air_load{});
	}

	const std::size_t layer = grid.layers - 1;
	const std::size_t west = 0;
	const std::size_t east = gse::weather::east_of(grid, west);
	const gse::weather::air_load circling = gse::weather::layer_air(grid, model.state.surface_pressure[gse::weather::cell_at(grid, 0, west)], layer, 0) * 1.5;
	transferred.east[gse::weather::cell_level_at(grid, layer, 0, west)] = circling;
	transferred.north[gse::weather::cell_level_at(grid, layer, 0, east)] = circling;
	transferred.east[gse::weather::cell_level_at(grid, layer, 1, west)] = -circling;
	transferred.north[gse::weather::cell_level_at(grid, layer, 0, west)] = -circling;

	gse::weather::water_shares water = gse::weather::make_water_shares(grid);
	std::vector<double>& vapour = gse::weather::share_of(water, gse::weather::water_kind::vapour);
	std::vector<double>& cloud_water = gse::weather::share_of(
		water,
		gse::weather::water_kind::cloud_water
	);
	for (std::size_t row = 0; row < grid.rows; ++row) {
		for (std::size_t column = 0; column < grid.columns; ++column) {
			vapour[gse::weather::cell_level_at(grid, layer, row, column)] = 1e-3 * static_cast<double>(
				1 + (row + column) % 3
			);
		}
	}
	std::ranges::fill(cloud_water, 4e-3);
	const gse::weather::air_load opening = water_mass(model, model.state.surface_pressure, vapour);
	gse::weather::transport_workspace work = gse::weather::make_transport_workspace(grid);

	gse::weather::carry_water(model, water, work, gse::weather::row_schedule::in_turn);

	ctx.expect_near(water_mass(model, model.state.surface_pressure, vapour) / opening, 1.0, 1e-12);
	ctx.expect(std::ranges::min(vapour) >= 0.0);
	ctx.expect(std::ranges::all_of(
		cloud_water,
		[](const double share) {
			return std::abs(share / 4e-3 - 1.0) < 1e-12;
		}
	));
}

auto gse::tests::weather_dynamics::spreading_sea_keeps_its_heat_and_leaves_land_alone(test::context& ctx) -> void {
	const gse::weather::global_model model = earth_model();
	const gse::weather::sphere_grid& grid = model.grid;
	const gse::weather::model_constants constants{};
	const length_t<double> depth = meters(50.0);

	std::vector<gse::weather::column_base> bases;
	for (std::size_t row = 0; row < grid.rows; ++row) {
		const angle_t<double> latitude = grid.cell_latitude[row];
		for (std::size_t column = 0; column < grid.columns; ++column) {
			if (abs(latitude) > degrees(60.0)) {
				bases.push_back({
					.ground = gse::weather::open_water_ground{
						.temperature = constants.sea_ice.freezing_point,
						.depth = depth,
						.ice = gse::weather::sea_ice{
							.mass = kilograms(300.0) / square_meters(1.0),
						},
					},
				});
				continue;
			}
			const angle_t<double> longitude = gse::weather::cell_longitude(grid, column);
			bases.push_back(
				open_sea(
					kelvins(300.0) - kelvins(25.0) * (sin(latitude) * sin(latitude)) + kelvins(3.0) * (cos(latitude) * sin(
						longitude * 2.0
					)),
					depth
				)
			);
		}
	}
	gse::weather::soil_ground soil{ .water = kilograms(100.0) / square_meters(1.0) };
	soil.temperature.fill(kelvins(300.0));
	const std::size_t land = gse::weather::cell_at(grid, grid.rows / 3, 7);
	bases[land] = { .ground = soil };
	const energy_t<double> opening = sea_heat(grid, bases);
	const temperature_t<double> warmest = sea_temperature(
		bases[gse::weather::cell_at(grid, grid.rows / 2, 12)]
	);

	std::vector<gse::weather::climate_tally> tallies(grid.rows);
	spread_for(model, bases, tallies, depth, 48);

	ctx.expect_near(sea_heat(grid, bases) / opening, 1.0, 1e-12);
	ctx.expect(sea_temperature(bases[gse::weather::cell_at(grid, grid.rows / 2, 12)]) < warmest);

	const gse::weather::soil_ground& left = std::get<gse::weather::soil_ground>(bases[land].ground);
	ctx.expect(std::ranges::equal(left.temperature, soil.temperature));
	ctx.expect(left.water == soil.water);

	irradiance_t<double> net;
	irradiance_t<double> spread;
	for (std::size_t row = 0; row < grid.rows; ++row) {
		net += tallies[row].sea_spreading * (grid.cell_area[row] / grid.cell_area[grid.rows / 2]);
		spread += abs(tallies[row].sea_spreading) * (grid.cell_area[row] / grid.cell_area[grid.rows / 2]);
	}
	ctx.expect(spread > irradiance_t<double>{});
	ctx.expect(abs(net) < spread * 1e-9);
}

auto gse::tests::weather_dynamics::uniform_sea_stays_uniform(test::context& ctx) -> void {
	const gse::weather::global_model model = earth_model();
	const gse::weather::sphere_grid& grid = model.grid;
	const length_t<double> depth = meters(50.0);
	std::vector<gse::weather::column_base> bases(
		grid.rows * grid.columns,
		open_sea(kelvins(285.0), depth)
	);
	gse::weather::soil_ground soil{ .water = kilograms(100.0) / square_meters(1.0) };
	soil.temperature.fill(kelvins(300.0));
	const std::size_t land = gse::weather::cell_at(grid, grid.rows - 1, 0);
	bases[land] = { .ground = soil };

	std::vector<gse::weather::climate_tally> tallies(grid.rows);
	spread_for(model, bases, tallies, depth, 12);

	for (std::size_t cell = 0; cell < bases.size(); ++cell) {
		if (cell != land) {
			ctx.expect(sea_temperature(bases[cell]) == kelvins(285.0));
		}
	}
	ctx.expect(
		std::ranges::equal(
			std::get<gse::weather::soil_ground>(bases[land].ground).temperature,
			soil.temperature
		)
	);
	ctx.expect(std::ranges::all_of(
		tallies,
		[](const gse::weather::climate_tally& tally) {
			return tally.sea_spreading == irradiance_t<double>{};
		}
	));
}

auto gse::tests::weather_dynamics::spreading_sea_stays_within_its_opening_range(test::context& ctx) -> void {
	const gse::weather::global_model model = earth_model();
	const gse::weather::sphere_grid& grid = model.grid;
	const length_t<double> depth = meters(2.0);
	const temperature_t<double> coolest = kelvins(275.0);
	const temperature_t<double> warmest = kelvins(300.0);
	ctx.expect(
		gse::weather::spreading_steps(model, depth, gse::weather::dynamics_constants{}.step) > 1
	);

	std::vector<gse::weather::column_base> bases;
	for (std::size_t row = 0; row < grid.rows; ++row) {
		for (std::size_t column = 0; column < grid.columns; ++column) {
			bases.push_back(open_sea((row + column) % 2 == 0 ? coolest : warmest, depth));
		}
	}

	std::vector<gse::weather::climate_tally> tallies(grid.rows);
	spread_for(model, bases, tallies, depth, 1);

	ctx.expect(std::ranges::all_of(
		bases,
		[&](const gse::weather::column_base& base) {
			return sea_temperature(base) >= coolest && sea_temperature(base) <= warmest;
		}
	));
}

auto gse::tests::weather_dynamics::heat_spreading_under_ice_melts_it(test::context& ctx) -> void {
	const gse::weather::global_model model = earth_model();
	const gse::weather::sphere_grid& grid = model.grid;
	const gse::weather::model_constants constants{};
	const length_t<double> depth = meters(50.0);
	const gse::weather::mass_per_area frozen = kilograms(300.0) / square_meters(1.0);
	std::vector<gse::weather::column_base> bases(
		grid.rows * grid.columns,
		open_sea(kelvins(280.0), depth)
	);
	const std::size_t row = grid.rows / 2;
	const std::size_t iced = gse::weather::cell_at(grid, row, 10);
	bases[iced] = {
		.ground = gse::weather::open_water_ground{
			.temperature = constants.sea_ice.freezing_point,
			.depth = depth,
			.ice = gse::weather::sea_ice{ .mass = frozen },
		},
	};
	const std::vector<gse::weather::column_base> opening = bases;

	std::vector<gse::weather::climate_tally> tallies(grid.rows);
	spread_for(model, bases, tallies, depth, 1);

	energy_t<double> drawn;
	for (std::size_t from = 0; from < grid.rows; ++from) {
		for (std::size_t column = 0; column < grid.columns; ++column) {
			const std::size_t cell = gse::weather::cell_at(grid, from, column);
			if (cell != iced) {
				drawn += (gse::weather::ground_heat(opening[cell].ground, constants) - gse::weather::ground_heat(bases[cell].ground, constants)) * grid.cell_area[from];
			}
		}
	}
	const gse::weather::open_water_ground& water = std::get<gse::weather::open_water_ground>(
		bases[iced].ground
	);
	const gse::weather::mass_per_area left = water.ice.transform(&gse::weather::sea_ice::mass).value_or(
		gse::weather::mass_per_area{}
	);
	const energy_t<double> melted = gse::weather::latent_heat_of_fusion() * (frozen - left) * grid.cell_area[row];
	ctx.expect(water.temperature == constants.sea_ice.freezing_point);
	ctx.expect(left > gse::weather::mass_per_area{});
	ctx.expect(melted > energy_t<double>{});
	ctx.expect_near(drawn / melted, 1.0, 1e-9);
}

auto gse::tests::weather_dynamics::snow_on_ice_that_spreading_melts_goes_to_the_sea(test::context& ctx) -> void {
	const gse::weather::global_model model = earth_model();
	const gse::weather::sphere_grid& grid = model.grid;
	const gse::weather::model_constants constants{};
	const length_t<double> depth = meters(50.0);
	const gse::weather::mass_per_area lying = kilograms(0.3) / square_meters(1.0);
	const temperature_t<double> pack_temperature = celsius(-5.0);
	std::vector<gse::weather::column_base> bases(
		grid.rows * grid.columns,
		open_sea(kelvins(280.0), depth)
	);
	const std::size_t iced = gse::weather::cell_at(grid, grid.rows / 2, 10);
	bases[iced] = {
		.ground = gse::weather::open_water_ground{
			.temperature = constants.sea_ice.freezing_point,
			.depth = depth,
			.ice = gse::weather::sea_ice{
				.mass = kilograms(0.5) / square_meters(1.0),
				.snow = gse::weather::snowpack{
					.water = lying,
					.enthalpy = lying * (gse::weather::specific_heat_of_ice() * (pack_temperature - gse::weather::melting_point()) - gse::weather::latent_heat_of_fusion()),
					.density = constants.snow.fresh_density,
					.albedo = constants.snow.fresh_albedo,
					.skin = pack_temperature,
				},
			},
		},
	};
	const energy_t<double> opening = sea_heat(grid, bases);

	std::vector<gse::weather::climate_tally> tallies(grid.rows);
	spread_for(model, bases, tallies, depth, 1);

	gse::weather::column_base& base = bases[iced];
	ctx.expect_near(sea_heat(grid, bases) / opening, 1.0, 1e-12);
	ctx.expect(
		gse::weather::bare_surface_of(base.ground) == gse::weather::skin_surface::open_water
	);
	ctx.expect(!gse::weather::snow_of(base.ground).has_value());
	ctx.expect(sea_temperature(base) > constants.sea_ice.freezing_point);
	ctx.expect_near(base.budget.runoff, lying, kilograms(1e-12) / square_meters(1.0));

	const gse::weather::atmosphere_description air = earth_world().air;
	const temperature_t<double> cold = celsius(-15.0);
	const pressure_t<double> surface_pressure = hectopascals(1000.0);
	gse::weather::set_skins(base, cold);
	std::inplace_vector<gse::weather::coupled_tile, gse::weather::tile_kinds> coupled;
	for (const gse::weather::surface_tile& tile : gse::weather::tiles_of(base, constants)) {
		coupled.push_back({
			.tile = tile,
			.exchange = {
				.heat = kilograms(0.02) / square_meters(1.0) / seconds(1.0),
				.vapour = kilograms(0.02) / square_meters(1.0) / seconds(1.0),
			},
		});
	}
	const gse::weather::surface_balance skin = gse::weather::balance_surface(
		base,
		coupled,
		{
			.light = {
				.longwave = watts_per_square_meter(-60.0) + gse::weather::stefan_boltzmann() * cold * cold * cold * cold,
			},
			.air_energy = air.specific_heat * cold + earth_world().gravity * meters(12.0),
			.air_vapour = gse::weather::saturation_specific_humidity_over_ice(cold, surface_pressure, gse::weather::vapour_share(air)) * 0.8,
			.air_capacity = kilograms(30.0) / square_meters(1.0),
			.density = kilograms_per_cubic_meter(1.2),
			.surface_pressure = surface_pressure,
			.air = air,
			.step = gse::weather::dynamics_constants{}.step,
		},
		constants
	);
	ctx.expect_near(skin.cell.skin, sea_temperature(base), kelvins(0.05));
}
