module gse.tests.weather_column;

import gse.math;
import gse.test;
import gse.weather;
import std;

namespace gse::tests::weather_column {
	struct swing {
		temperature_t<double> coldest;
		temperature_t<double> warmest;
	};

	auto earth_world() -> gse::weather::column_world;

	auto resting_state(
		const gse::weather::column_world& world
	) -> gse::weather::large_scale_state;

	auto standing_column(
		std::size_t layers,
		const gse::weather::column_world& world,
		const gse::weather::large_scale_state& state,
		const gse::weather::model_constants& constants
	) -> gse::weather::column;

	auto daylight(
		time_t<double> from,
		time_t<double> step
	) -> std::inplace_vector<gse::weather::star_light, 1>;

	auto column_step() -> time_t<double>;

	auto layer_at_share(
		const gse::weather::column& c,
		double share
	) -> std::size_t;

	auto saturate(
		gse::weather::column& c,
		const gse::weather::column_world& world,
		const gse::weather::model_constants& constants
	) -> void;

	auto stormy_column(
		std::size_t layers,
		const gse::weather::column_world& world,
		const gse::weather::model_constants& constants
	) -> gse::weather::column;

	auto standing_convection(
		std::size_t base,
		std::size_t top
	) -> gse::weather::convection_decision;

	auto run_column(
		gse::weather::column& c,
		const gse::weather::column_world& world,
		const gse::weather::large_scale_state& state,
		const gse::weather::model_constants& constants,
		time_t<double> from,
		time_t<double> until
	) -> swing;

	auto chilled_state(
		const gse::weather::column_world& world,
		temperature_difference_t<double> chill
	) -> gse::weather::large_scale_state;

	auto humid_state(
		const gse::weather::column_world& world,
		temperature_difference_t<double> chill
	) -> gse::weather::large_scale_state;

	auto column_transmittance(
		const gse::weather::column& c,
		std::size_t bins,
		std::size_t bin
	) -> double;

	auto bin_nearest(
		const gse::weather::longwave_spectrum& spectrum,
		inverse_length wavenumber
	) -> std::size_t;

	auto expect_budgets_close(
		test::context& ctx,
		const gse::weather::column& c,
		const gse::weather::column_world& world,
		const gse::weather::model_constants& constants,
		time_t<double> span
	) -> void;

	auto layer_energy(
		const gse::weather::column& c,
		const gse::weather::column_world& world,
		std::size_t layer
	) -> gse::weather::energy_per_area;

	auto cold_pack(
		gse::weather::mass_per_area water,
		temperature_t<double> temperature,
		const gse::weather::model_constants& constants
	) -> gse::weather::snowpack;

	auto covered_soil(
		temperature_t<double> temperature,
		std::optional<gse::weather::snowpack> snow
	) -> gse::weather::ground_state;

	auto surface_inputs(
		const gse::weather::column_world& world,
		irradiance_t<double> absorbed,
		temperature_t<double> skin,
		temperature_t<double> air
	) -> gse::weather::skin_inputs;

	auto frozen_sea(
		gse::weather::mass_per_area ice,
		std::optional<gse::weather::snowpack> snow,
		const gse::weather::model_constants& constants
	) -> gse::weather::ground_state;

	auto weather_the_ice(
		test::context& ctx,
		gse::weather::ground_state& sea,
		const gse::weather::skin_inputs& weather,
		const gse::weather::model_constants& constants,
		time_t<double> span
	) -> void;

	auto netting(
		const gse::weather::column& c,
		const gse::weather::model_constants& constants,
		irradiance_t<double> absorbed
	) -> gse::weather::surface_light;

	auto balance_alone(
		gse::weather::ground_state& ground,
		const gse::weather::skin_inputs& inputs,
		const gse::weather::model_constants& constants
	) -> gse::weather::surface_balance;

	auto surface_density() -> density_t<double>;

	auto bare_share(
		const gse::weather::ground_state& ground,
		const gse::weather::model_constants& constants
	) -> double;

	auto bare_supplies(
		const gse::weather::ground_state& ground,
		const gse::weather::skin_inputs& inputs,
		irradiance_t<double> sunlight,
		const gse::weather::model_constants& constants
	) -> gse::weather::water_supplies;

	auto saturation_at(
		const gse::weather::column& c,
		const gse::weather::column_world& world,
		const gse::weather::model_constants& constants,
		std::size_t layer
	) -> gse::weather::saturation_point;

	auto lifting(
		double pascals_per_second
	) -> pressure_t<double>;

	auto forced_saturation_change(
		const gse::weather::column& c,
		const gse::weather::column_world& world,
		const gse::weather::model_constants& constants,
		std::size_t layer
	) -> double;

	auto held_in_layer(
		const gse::weather::column& c,
		std::size_t layer
	) -> double;

	auto expect_cloud_stage_closes(
		test::context& ctx,
		const gse::weather::air_content& before,
		const gse::weather::column& c,
		const gse::weather::column_world& world,
		gse::weather::mass_per_area reached
	) -> void;
}

auto gse::tests::weather_column::earth_world() -> gse::weather::column_world {
	return gse::weather::column_world_of({
		.mass = kilograms(5.97217e24),
		.radius = kilometers(6371.0088),
		.atmosphere = {
			.specific_gas_constant = joules_per_kilogram_kelvin(287.05287),
			.specific_heat = joules_per_kilogram_kelvin(1004.685),
		},
	});
}

auto gse::tests::weather_column::resting_state(const gse::weather::column_world& world) -> gse::weather::large_scale_state {
	const double share = gse::weather::vapour_share(world.air);
	const pressure_t<double> surface_pressure = hectopascals(1000.0);

	gse::weather::large_scale_state state{ .surface_pressure = surface_pressure };
	for (const double pressure_share : { 1.0, 0.9, 0.8, 0.7, 0.6, 0.5, 0.4, 0.3, 0.2, 0.1, 0.05, 0.01 }) {
		const temperature_t<double> temperature = std::max(
			kelvins(288.15) * std::pow(pressure_share, 0.19),
			kelvins(216.65)
		);
		const double wetness = std::max(0.7 * (pressure_share - 0.02) / 0.98, 0.0);
		const double humidity = gse::weather::saturation_specific_humidity(temperature, surface_pressure * pressure_share, share) * wetness;
		state.levels.push_back({
			.pressure_share = pressure_share,
			.temperature = temperature,
			.specific_humidity = std::max(humidity, 3.0e-6),
			.wind = gse::weather::wind_vector(meters_per_second(8.0), meters_per_second(0.0)),
		});
	}
	return state;
}

auto gse::tests::weather_column::standing_column(const std::size_t layers, const gse::weather::column_world& world, const gse::weather::large_scale_state& state, const gse::weather::model_constants& constants) -> gse::weather::column {
	gse::weather::column standing = gse::weather::make_column(
		gse::weather::make_sigma_levels(layers, constants.grid_stretch),
		constants
	);
	gse::weather::rest_column(standing, state);
	gse::weather::measure_layers(standing, world);
	gse::weather::open_interval(standing, world, constants);
	return standing;
}

auto gse::tests::weather_column::daylight(const time_t<double> from, const time_t<double> step) -> std::inplace_vector<gse::weather::star_light, 1> {
	constexpr double highest_cosine = 0.75;
	const angle_t<double> hour_angle = radians(2.0 * std::numbers::pi) * ((from + step * 0.5) / days(1.0)) - radians(
		std::numbers::pi
	);

	std::inplace_vector<gse::weather::star_light, 1> lights;
	if (const double cosine = highest_cosine * cos(hour_angle); cosine > 0.0) {
		lights.push_back({
			.zenith_cosine = cosine,
			.normal_irradiance = watts_per_square_meter(1361.0),
		});
	}
	return lights;
}

auto gse::tests::weather_column::column_step() -> time_t<double> {
	return minutes(10.0);
}

auto gse::tests::weather_column::layer_at_share(const gse::weather::column& c, const double share) -> std::size_t {
	std::size_t layer = 0;
	while (gse::weather::layer_share(c.air, layer) > share) {
		++layer;
	}
	return layer;
}

auto gse::tests::weather_column::saturate(gse::weather::column& c, const gse::weather::column_world& world, const gse::weather::model_constants& constants) -> void {
	const double share = gse::weather::vapour_share(world.air);
	for (std::size_t layer = 0; layer < c.air.temperature.size(); ++layer) {
		c.air.vapour[layer] = gse::weather::saturation_over_mixed_phase(c.air.temperature[layer], gse::weather::layer_pressure(c.air, layer), share, constants.clouds.phases).humidity;
	}
}

auto gse::tests::weather_column::standing_convection(const std::size_t base, const std::size_t top) -> gse::weather::convection_decision {
	return gse::weather::closed_convection{
		.cloud = { .base = base, .top = top },
		.updraft = { .top = top },
		.closed = kilograms(0.01) / square_meters(1.0) / seconds(1.0),
		.capped = kilograms(0.01) / square_meters(1.0) / seconds(1.0),
	};
}

auto gse::tests::weather_column::stormy_column(const std::size_t layers, const gse::weather::column_world& world, const gse::weather::model_constants& constants) -> gse::weather::column {
	const double share = gse::weather::vapour_share(world.air);
	const double heat_ratio = world.air.specific_gas_constant / world.air.specific_heat;
	gse::weather::column storm = standing_column(layers, world, resting_state(world), constants);

	for (std::size_t layer = 0; gse::weather::layer_share(storm.air, layer) > 0.9; ++layer) {
		const pressure_t<double> pressure = gse::weather::layer_pressure(storm.air, layer);
		storm.air.temperature[layer] = kelvins(303.0) * std::pow(
			gse::weather::layer_share(storm.air, layer),
			heat_ratio
		);
		storm.air.vapour[layer] = gse::weather::saturation_specific_humidity(storm.air.temperature[layer], pressure, share) * 0.9;
	}
	gse::weather::set_skins(storm.base, storm.air.temperature[0]);
	gse::weather::measure_layers(storm, world);
	storm.work.premix_temperature = storm.air.temperature;
	storm.work.premix_vapour = storm.air.vapour;
	gse::weather::open_interval(storm, world, constants);
	return storm;
}

auto gse::tests::weather_column::run_column(gse::weather::column& c, const gse::weather::column_world& world, const gse::weather::large_scale_state& state, const gse::weather::model_constants& constants, const time_t<double> from, const time_t<double> until) -> swing {
	const time_t<double> step = column_step();
	const angular_velocity_t<double> turning = radians_per_second(7.2921e-5 * 0.5);

	swing seen{
		.coldest = gse::weather::radiating_skin(c.base, constants),
		.warmest = gse::weather::radiating_skin(c.base, constants),
	};
	for (time_t<double> at = from; at < until; at += step) {
		const auto lights = daylight(at, step);
		gse::weather::apply_large_scale(c, state, world, turning, constants, step);
		gse::weather::step_column(c, world, lights, constants, at, step);
		const temperature_t<double> skin = gse::weather::radiating_skin(c.base, constants);
		seen.coldest = std::min(seen.coldest, skin);
		seen.warmest = std::max(seen.warmest, skin);
	}
	return seen;
}

auto gse::tests::weather_column::chilled_state(const gse::weather::column_world& world, const temperature_difference_t<double> chill) -> gse::weather::large_scale_state {
	const double share = gse::weather::vapour_share(world.air);
	gse::weather::large_scale_state state = resting_state(world);
	for (gse::weather::large_scale_level& level : state.levels) {
		const pressure_t<double> pressure = state.surface_pressure * level.pressure_share;
		const double wetness = std::max(0.7 * (level.pressure_share - 0.02) / 0.98, 0.0);
		level.temperature -= chill;
		level.specific_humidity = std::max(
			gse::weather::saturation_specific_humidity(level.temperature, pressure, share) * wetness,
			3.0e-6
		);
	}
	return state;
}

auto gse::tests::weather_column::humid_state(const gse::weather::column_world& world, const temperature_difference_t<double> chill) -> gse::weather::large_scale_state {
	const double share = gse::weather::vapour_share(world.air);
	gse::weather::large_scale_state state = resting_state(world);
	for (gse::weather::large_scale_level& level : state.levels) {
		level.temperature -= chill;
		level.specific_humidity = gse::weather::saturation_specific_humidity(level.temperature, state.surface_pressure * level.pressure_share, share) * 0.8;
	}
	return state;
}

auto gse::tests::weather_column::column_transmittance(const gse::weather::column& c, const std::size_t bins, const std::size_t bin) -> double {
	double passed = 1.0;
	for (std::size_t layer = 0; layer < c.air.temperature.size(); ++layer) {
		passed *= c.base.radiation.gas_transmittance[layer * bins + bin];
	}
	return passed;
}

auto gse::tests::weather_column::bin_nearest(const gse::weather::longwave_spectrum& spectrum, const inverse_length wavenumber) -> std::size_t {
	return static_cast<std::size_t>(std::ranges::min_element(
		spectrum.wavenumbers,
		{},
		[&](const inverse_length at) {
			return abs(at - wavenumber);
		}
	) - spectrum.wavenumbers.begin());
}

auto gse::tests::weather_column::layer_energy(const gse::weather::column& c, const gse::weather::column_world& world, const std::size_t layer) -> gse::weather::energy_per_area {
	const gse::weather::air_column& air = c.air;
	return c.work.mass[layer] * (world.air.specific_heat * air.temperature[layer] + gse::weather::latent_heat_of_vaporisation() * air.vapour[layer] - gse::weather::latent_heat_of_fusion() * air.cloud_ice[layer]);
}

auto gse::tests::weather_column::cold_pack(const gse::weather::mass_per_area water, const temperature_t<double> temperature, const gse::weather::model_constants& constants) -> gse::weather::snowpack {
	gse::weather::snowpack pack{
		.water = water,
		.enthalpy = -gse::weather::latent_heat_of_fusion() * water,
		.density = constants.snow.fresh_density,
		.albedo = constants.snow.fresh_albedo,
		.skin = temperature,
	};
	pack.enthalpy += gse::weather::pack_capacity(pack, constants.snow) * (temperature - gse::weather::melting_point());
	return pack;
}

auto gse::tests::weather_column::covered_soil(const temperature_t<double> temperature, std::optional<gse::weather::snowpack> snow) -> gse::weather::ground_state {
	gse::weather::soil_ground soil = gse::weather::starting_soil(gse::weather::soil_constants{});
	soil.snow = std::move(snow);
	soil.temperature.fill(temperature);
	return soil;
}

auto gse::tests::weather_column::surface_inputs(const gse::weather::column_world& world, const irradiance_t<double> absorbed, const temperature_t<double> skin, const temperature_t<double> air) -> gse::weather::skin_inputs {
	const pressure_t<double> surface_pressure = hectopascals(1000.0);
	return {
		.absorbed = absorbed,
		.skin = skin,
		.emission_slope = gse::weather::emission_slope(skin),
		.heat_exchange = kilograms(0.02) / square_meters(1.0) / seconds(1.0),
		.vapour_exchange = kilograms(0.02) / square_meters(1.0) / seconds(1.0),
		.supplies = {
			{ .share = 1.0 },
		},
		.latent_heat = gse::weather::latent_heat_of_vaporisation(),
		.air_energy = world.air.specific_heat * air + world.gravity * meters(12.0),
		.air_vapour = gse::weather::saturation_specific_humidity_over_ice(air, surface_pressure, gse::weather::vapour_share(world.air)) * 0.8,
		.air_capacity = kilograms(30.0) / square_meters(1.0),
		.surface_pressure = surface_pressure,
		.air = world.air,
		.step = column_step(),
	};
}

auto gse::tests::weather_column::frozen_sea(const gse::weather::mass_per_area ice, std::optional<gse::weather::snowpack> snow, const gse::weather::model_constants& constants) -> gse::weather::ground_state {
	return gse::weather::open_water_ground{
		.temperature = constants.sea_ice.freezing_point,
		.depth = meters(10.0),
		.ice = gse::weather::sea_ice{ .mass = ice, .snow = std::move(snow) },
	};
}

auto gse::tests::weather_column::weather_the_ice(test::context& ctx, gse::weather::ground_state& sea, const gse::weather::skin_inputs& weather, const gse::weather::model_constants& constants, const time_t<double> span) -> void {
	const gse::weather::energy_per_area energy_slack = joules(1e-2) / square_meters(1.0);
	gse::weather::skin_inputs inputs = weather;
	for (time_t<double> at = hours(0.0); at < span; at += inputs.step) {
		const gse::weather::energy_per_area before = gse::weather::ground_heat(sea, constants);
		const gse::weather::skin_balance balance = balance_alone(sea, inputs, constants).cell;
		ctx.expect(balance.skin <= gse::weather::melting_point());
		ctx.expect_near(
			gse::weather::ground_heat(sea, constants) - before,
			balance.ground * inputs.step,
			energy_slack
		);
		inputs.skin = balance.skin;
	}
}

auto gse::tests::weather_column::netting(const gse::weather::column& c, const gse::weather::model_constants& constants, const irradiance_t<double> absorbed) -> gse::weather::surface_light {
	const temperature_t<double> skin = gse::weather::radiating_skin(c.base, constants);
	return { .longwave = absorbed + gse::weather::stefan_boltzmann() * skin * skin * skin * skin };
}

auto gse::tests::weather_column::balance_alone(gse::weather::ground_state& ground, const gse::weather::skin_inputs& inputs, const gse::weather::model_constants& constants) -> gse::weather::surface_balance {
	gse::weather::column_base base{ .ground = std::move(ground) };
	gse::weather::set_skins(base, inputs.skin);
	std::inplace_vector<gse::weather::coupled_tile, gse::weather::tile_kinds> coupled;
	for (const gse::weather::surface_tile& tile : gse::weather::tiles_of(base, constants)) {
		coupled.push_back({
			.tile = tile,
			.exchange = { .heat = inputs.heat_exchange, .vapour = inputs.vapour_exchange },
		});
	}
	const gse::weather::surface_balance balance = gse::weather::balance_surface(
		base,
		coupled,
		{
			.light = {
				.longwave = inputs.absorbed + gse::weather::stefan_boltzmann() * inputs.skin * inputs.skin * inputs.skin * inputs.skin,
			},
			.air_energy = inputs.air_energy,
			.air_vapour = inputs.air_vapour,
			.air_capacity = inputs.air_capacity,
			.density = surface_density(),
			.surface_pressure = inputs.surface_pressure,
			.air = inputs.air,
			.step = inputs.step,
		},
		constants
	);
	ground = std::move(base.ground);
	return balance;
}

auto gse::tests::weather_column::surface_density() -> density_t<double> {
	return kilograms_per_cubic_meter(1.2);
}

auto gse::tests::weather_column::bare_share(const gse::weather::ground_state& ground, const gse::weather::model_constants& constants) -> double {
	const gse::weather::surface_wetness wetness = gse::weather::surface_wetness_of(
		ground,
		gse::weather::tile_kind::bare,
		constants
	);
	return gse::weather::share_of(
		gse::weather::supplies_of(
			wetness,
			kilograms(0.02) / square_meters(1.0) / seconds(1.0),
			surface_density(),
			watts_per_square_meter(600.0),
			constants.vegetation
		)
	);
}

auto gse::tests::weather_column::bare_supplies(const gse::weather::ground_state& ground, const gse::weather::skin_inputs& inputs, const irradiance_t<double> sunlight, const gse::weather::model_constants& constants) -> gse::weather::water_supplies {
	return gse::weather::supplies_of(
		gse::weather::surface_wetness_of(ground, gse::weather::tile_kind::bare, constants),
		inputs.vapour_exchange,
		surface_density(),
		sunlight,
		constants.vegetation
	);
}

auto gse::tests::weather_column::saturation_at(const gse::weather::column& c, const gse::weather::column_world& world, const gse::weather::model_constants& constants, const std::size_t layer) -> gse::weather::saturation_point {
	return gse::weather::saturation_over_mixed_phase(
		c.air.temperature[layer],
		gse::weather::layer_pressure(c.air, layer),
		gse::weather::vapour_share(world.air),
		constants.clouds.phases
	);
}

auto gse::tests::weather_column::lifting(const double pascals_per_second) -> pressure_t<double> {
	return pascals(pascals_per_second) * (column_step() / seconds(1.0));
}

auto gse::tests::weather_column::forced_saturation_change(const gse::weather::column& c, const gse::weather::column_world& world, const gse::weather::model_constants& constants, const std::size_t layer) -> double {
	const temperature_t<double> temperature = c.air.temperature[layer];
	const pressure_t<double> pressure = gse::weather::layer_pressure(c.air, layer);
	const temperature_difference_t<double> compressed = c.air.sinking[layer] / (gse::weather::layer_density(c.air, world, layer) * world.air.specific_heat);
	const double share = gse::weather::vapour_share(world.air);
	return gse::weather::saturation_over_mixed_phase(temperature, pressure, share, constants.clouds.phases).humidity - gse::weather::saturation_over_mixed_phase(temperature - compressed, pressure, share, constants.clouds.phases).humidity;
}

auto gse::tests::weather_column::held_in_layer(const gse::weather::column& c, const std::size_t layer) -> double {
	return c.air.cloud_water[layer] + c.air.cloud_ice[layer] + (c.work.stratiform_rain[layer] + c.work.stratiform_snow[layer]) / c.work.mass[layer];
}

auto gse::tests::weather_column::expect_cloud_stage_closes(test::context& ctx, const gse::weather::air_content& before, const gse::weather::column& c, const gse::weather::column_world& world, const gse::weather::mass_per_area reached) -> void {
	const gse::weather::air_content after = gse::weather::content_of(c.air, world);
	const gse::weather::mass_per_area rain = std::ranges::fold_left(
		c.work.stratiform_rain,
		gse::weather::mass_per_area{},
		std::plus{}
	);
	const gse::weather::mass_per_area snow = std::ranges::fold_left(
		c.work.stratiform_snow,
		gse::weather::mass_per_area{},
		std::plus{}
	);
	ctx.expect_near((after.water + reached + rain + snow) / before.water, 1.0, 1e-12);
	ctx.expect_near(
		(after.energy - gse::weather::latent_heat_of_fusion() * (reached + snow)) / before.energy,
		1.0,
		1e-12
	);
	ctx.expect(std::ranges::all_of(
		c.air.vapour,
		[](const double held) {
			return held >= 0.0;
		}
	));
	ctx.expect(std::ranges::all_of(
		c.air.cloud_fraction,
		[](const double fraction) {
			return fraction >= 0.0 && fraction <= 1.0;
		}
	));
}

auto gse::tests::weather_column::expect_budgets_close(test::context& ctx, const gse::weather::column& c, const gse::weather::column_world& world, const gse::weather::model_constants& constants, const time_t<double> span) -> void {
	const gse::weather::energy_per_area energy_slack = watts_per_square_meter(1e-6) * span;
	const gse::weather::mass_per_area water_slack = kilograms(1e-9) / square_meters(1.0);
	const gse::weather::column_budget& budget = c.base.budget;
	const gse::weather::column_stores closing = gse::weather::stores_of(c, world, constants);
	const gse::weather::energy_per_area surface_radiation = budget.surface_sunlight + budget.surface_longwave_down - budget.surface_longwave_up;
	const gse::weather::energy_per_area top_radiation = budget.sunlight_in - budget.sunlight_out - budget.longwave_out;
	const gse::weather::mass_per_area precipitation = gse::weather::total_of(budget.precipitation);

	ctx.expect(gse::weather::holds_finite_values(c));
	ctx.expect_near(budget.span, span, seconds(1e-3));
	ctx.expect_near(
		surface_radiation - budget.sensible - budget.latent - budget.fallen_ice,
		closing.ground_heat - budget.opening.ground_heat,
		energy_slack
	);
	ctx.expect_near(
		top_radiation - surface_radiation + budget.sensible + budget.latent + budget.large_scale_energy + budget.fallen_ice + budget.dissipation,
		closing.air.energy - budget.opening.air.energy,
		energy_slack
	);
	ctx.expect_near(
		budget.evaporation - precipitation + budget.large_scale_water,
		closing.air.water - budget.opening.air.water,
		water_slack
	);
	ctx.expect_near(
		precipitation - budget.evaporation - budget.runoff,
		closing.ground_water - budget.opening.ground_water,
		water_slack
	);
	ctx.expect(budget.sunlight_in > gse::weather::energy_per_area{});
}

auto gse::tests::weather_column::grid_runs_from_the_surface_to_the_top(test::context& ctx) -> void {
	const gse::weather::column_world world = earth_world();
	const gse::weather::large_scale_state state = resting_state(world);
	const gse::weather::model_constants constants{};

	for (const std::size_t layers : { std::size_t{ 10 }, std::size_t{ 40 } }) {
		const gse::weather::column standing = standing_column(layers, world, state, constants);
		const std::vector<double>& edges = standing.air.levels.edge_share;

		ctx.expect_eq(edges.size(), layers + 1);
		ctx.expect_eq(edges.front(), 1.0);
		ctx.expect_eq(edges.back(), 0.0);
		ctx.expect(std::ranges::adjacent_find(edges, std::ranges::less_equal{}) == edges.end());

		gse::weather::mass_per_area total;
		for (const gse::weather::mass_per_area mass : standing.work.mass) {
			total += mass;
		}
		ctx.expect_near(total / (standing.air.surface_pressure / world.gravity), 1.0, 1e-12);
		ctx.expect(standing.work.height.front() > meters(0.0));
		ctx.expect(std::ranges::adjacent_find(
			standing.work.height,
			[](const length_t<double> lower, const length_t<double> upper) {
				return lower >= upper;
			}
		) == standing.work.height.end());
	}

	const gse::weather::column fine = standing_column(40, world, state, constants);
	ctx.expect(fine.work.edge_height[1] > meters(20.0));
	ctx.expect(fine.work.edge_height[1] < meters(30.0));
}

auto gse::tests::weather_column::supersaturated_clear_layer_rains_its_excess(test::context& ctx) -> void {
	const gse::weather::column_world world = earth_world();
	const gse::weather::model_constants constants{};
	const double share = gse::weather::vapour_share(world.air);
	gse::weather::column standing = standing_column(40, world, resting_state(world), constants);

	const std::size_t soaked = 8;
	const pressure_t<double> pressure = gse::weather::layer_pressure(standing.air, soaked);
	standing.air.vapour[soaked] = gse::weather::saturation_specific_humidity(standing.air.temperature[soaked], pressure, share) * 1.3;
	const temperature_t<double> before_temperature = standing.air.temperature[soaked];
	const gse::weather::air_content before = gse::weather::content_of(standing.air, world);

	gse::weather::form_cloud(standing, world, constants, column_step());
	const gse::weather::air_content after = gse::weather::content_of(standing.air, world);
	const gse::weather::mass_per_area rain = std::ranges::fold_left(
		standing.work.stratiform_rain,
		gse::weather::mass_per_area{},
		std::plus{}
	);
	const auto change = [&](const gse::weather::cloud_process process) {
		return standing.work.cloud_steps[soaked][std::to_underlying(process)];
	};

	ctx.expect(standing.air.temperature[soaked] > gse::weather::melting_point());
	ctx.expect(standing.work.stratiform_rain[soaked] > gse::weather::mass_per_area{});
	ctx.expect_eq(
		std::ranges::fold_left(
			standing.work.stratiform_snow,
			gse::weather::mass_per_area{},
			std::plus{}
		),
		gse::weather::mass_per_area{}
	);
	ctx.expect_near(after.energy / before.energy, 1.0, 1e-12);
	ctx.expect_near((after.water + rain) / before.water, 1.0, 1e-12);
	ctx.expect(standing.air.temperature[soaked] > before_temperature);
	ctx.expect_eq(standing.air.cloud_water[soaked], 0.0);
	ctx.expect_eq(standing.air.cloud_fraction[soaked], 0.0);
	ctx.expect_near(
		gse::weather::relative_humidity(
			standing.air.vapour[soaked],
			standing.air.temperature[soaked],
			pressure,
			share
		),
		1.0,
		1e-9
	);
	ctx.expect_eq(gse::weather::cloud_cover(standing.air.cloud_fraction), 0.0);
	ctx.expect(change(gse::weather::cloud_process::clipped).condensate > 0.0);
	ctx.expect_eq(change(gse::weather::cloud_process::clipped).fraction, 0.0);
	ctx.expect_eq(
		change(gse::weather::cloud_process::adjusted).condensate,
		-change(gse::weather::cloud_process::clipped).condensate
	);
	ctx.expect_near(
		standing.work.stratiform_rain[soaked] / standing.work.mass[soaked] / change(gse::weather::cloud_process::clipped).condensate,
		1.0,
		1e-12
	);
}

auto gse::tests::weather_column::cooled_saturated_layer_goes_overcast(test::context& ctx) -> void {
	const gse::weather::column_world world = earth_world();
	gse::weather::model_constants constants{};
	constants.clouds.erosion_rate = per_second(0.0);
	gse::weather::column c = standing_column(40, world, resting_state(world), constants);
	const std::size_t layer = layer_at_share(c, 0.85);
	ctx.expect(c.air.temperature[layer] > constants.clouds.phases.water_only_above);
	c.air.vapour[layer] = saturation_at(c, world, constants, layer).humidity * 1.01;
	c.air.sinking[layer] = lifting(-1.0);
	const gse::weather::air_content before = gse::weather::content_of(c.air, world);

	const gse::weather::mass_per_area reached = gse::weather::form_cloud(
		c,
		world,
		constants,
		column_step()
	);
	expect_cloud_stage_closes(ctx, before, c, world, reached);
	const gse::weather::cloud_split& split = c.work.cloud_steps[layer];
	ctx.expect_eq(c.air.cloud_fraction[layer], 1.0);
	ctx.expect_eq(split[std::to_underlying(gse::weather::cloud_process::formed)].fraction, 1.0);
	ctx.expect_eq(split[std::to_underlying(gse::weather::cloud_process::clipped)].fraction, 0.0);
	ctx.expect_eq(split[std::to_underlying(gse::weather::cloud_process::adjusted)].condensate, 0.0);
	ctx.expect(held_in_layer(c, layer) > 0.0);
	ctx.expect(
		gse::weather::relative_humidity(c.air.vapour[layer], c.air.temperature[layer], gse::weather::layer_pressure(c.air, layer), gse::weather::vapour_share(world.air)) <= 1.0 + 1e-9
	);
}

auto gse::tests::weather_column::cooling_condenses_into_cloud_and_warming_evaporates_it(test::context& ctx) -> void {
	const gse::weather::column_world world = earth_world();
	gse::weather::model_constants constants{};
	constants.clouds.erosion_rate = per_second(0.0);
	const gse::weather::column standing = standing_column(
		40,
		world,
		resting_state(world),
		constants
	);
	const std::size_t layer = layer_at_share(standing, 0.85);
	ctx.expect(standing.air.temperature[layer] > constants.clouds.phases.water_only_above);

	const auto stepped = [&](const double sinking) {
		gse::weather::column c = standing;
		c.air.vapour[layer] = saturation_at(c, world, constants, layer).humidity * 0.7;
		c.air.cloud_water[layer] = 2.0e-4;
		c.air.cloud_fraction[layer] = 0.5;
		c.air.sinking[layer] = lifting(sinking);
		const gse::weather::air_content before = gse::weather::content_of(c.air, world);
		const gse::weather::column opened = c;
		const gse::weather::mass_per_area reached = gse::weather::form_cloud(
			c,
			world,
			constants,
			column_step()
		);
		expect_cloud_stage_closes(ctx, before, c, world, reached);
		return std::pair{ opened, c };
	};
	const auto expected_change = [&](const gse::weather::column& opened) {
		const gse::weather::saturation_point saturation = saturation_at(
			opened,
			world,
			constants,
			layer
		);
		const double feedback = gse::weather::latent_heat_of_vaporisation() / world.air.specific_heat * saturation.slope;
		return -0.5 * forced_saturation_change(opened, world, constants, layer) / (1.0 + 0.5 * feedback);
	};

	const auto [resting_opened, resting] = stepped(0.0);
	const auto [lifted_opened, lifted] = stepped(-0.2);
	const auto [sunk_opened, sunk] = stepped(0.2);
	const double resting_held = held_in_layer(resting, layer);

	ctx.expect_near(
		(held_in_layer(lifted, layer) - resting_held) / expected_change(lifted_opened),
		1.0,
		1e-2
	);
	ctx.expect_near(
		(held_in_layer(sunk, layer) - resting_held) / expected_change(sunk_opened),
		1.0,
		1e-2
	);
	ctx.expect_eq(lifted.air.cloud_fraction[layer], 0.5);
	ctx.expect_eq(sunk.air.cloud_fraction[layer], 0.5);

	const auto [dried_opened, dried] = stepped(100.0);
	ctx.expect_eq(dried.air.cloud_water[layer], 0.0);
	ctx.expect_eq(dried.air.cloud_fraction[layer], 0.0);
	ctx.expect(
		dried.work.cloud_steps[layer][std::to_underlying(gse::weather::cloud_process::warmed)].fraction < 0.0
	);
}

auto gse::tests::weather_column::cooled_overcast_layer_condenses_its_isobaric_adjustment(test::context& ctx) -> void {
	const gse::weather::column_world world = earth_world();
	gse::weather::model_constants constants{};
	constants.clouds.erosion_rate = per_second(0.0);
	gse::weather::column c = standing_column(40, world, resting_state(world), constants);
	const std::size_t layer = layer_at_share(c, 0.85);
	const double share = gse::weather::vapour_share(world.air);
	const pressure_t<double> pressure = gse::weather::layer_pressure(c.air, layer);
	const temperature_t<double> cooled = c.air.temperature[layer];
	ctx.expect(cooled > constants.clouds.phases.water_only_above);

	c.air.sinking[layer] = lifting(-0.5);
	const temperature_difference_t<double> cooling = -c.air.sinking[layer] / (gse::weather::layer_density(c.air, world, layer) * world.air.specific_heat);
	const double opening_vapour = gse::weather::saturation_specific_humidity(
		cooled + cooling,
		pressure,
		share
	);
	const double opening_condensate = 2.0e-4;
	c.air.vapour[layer] = opening_vapour;
	c.air.cloud_water[layer] = opening_condensate;
	c.air.cloud_fraction[layer] = 1.0;

	const auto unbalance = [&](const double condensed) {
		return opening_vapour - condensed - gse::weather::saturation_specific_humidity(
			cooled + gse::weather::latent_heat_of_vaporisation() * condensed / world.air.specific_heat,
			pressure,
			share
		);
	};
	const double unheated = opening_vapour - gse::weather::saturation_specific_humidity(
		cooled,
		pressure,
		share
	);
	double low = 0.0;
	double high = unheated;
	for (int halving = 0; halving < 80; ++halving) {
		const double middle = 0.5 * (low + high);
		if (unbalance(middle) > 0.0) {
			low = middle;
		}
		else {
			high = middle;
		}
	}
	const double adjusted = 0.5 * (low + high);

	gse::weather::form_cloud(c, world, constants, column_step());
	const double gained = held_in_layer(c, layer) - opening_condensate;
	ctx.expect(gained > 0.0);
	ctx.expect_near(gained / adjusted, 1.0, 1e-2);
	ctx.expect(std::abs(gained / unheated - 1.0) > 0.1);
}

auto gse::tests::weather_column::new_cloud_forms_only_above_the_critical_humidity_under_cooling(test::context& ctx) -> void {
	const gse::weather::column_world world = earth_world();
	gse::weather::model_constants constants{};
	constants.clouds.erosion_rate = per_second(0.0);
	const gse::weather::column standing = standing_column(
		40,
		world,
		resting_state(world),
		constants
	);
	const std::size_t layer = layer_at_share(standing, 0.85);
	const double critical = gse::weather::critical_humidity_at(
		gse::weather::layer_share(standing.air, layer),
		gse::weather::tropopause_share(standing.air, constants.clouds),
		constants.clouds
	);
	ctx.expect(critical > constants.clouds.critical_humidity);
	ctx.expect(critical < 1.0);

	const auto stepped = [&](const double humidity, const double sinking) {
		gse::weather::column c = standing;
		c.air.vapour[layer] = saturation_at(c, world, constants, layer).humidity * humidity;
		c.air.sinking[layer] = lifting(sinking);
		const gse::weather::air_content before = gse::weather::content_of(c.air, world);
		const gse::weather::column opened = c;
		const gse::weather::mass_per_area reached = gse::weather::form_cloud(
			c,
			world,
			constants,
			column_step()
		);
		expect_cloud_stage_closes(ctx, before, c, world, reached);
		return std::pair{ opened, c };
	};

	ctx.expect_eq(stepped(critical - 0.02, -1.0).second.air.cloud_fraction[layer], 0.0);
	const double humid = 0.5 * (1.0 + critical);
	ctx.expect_eq(stepped(humid, 0.0).second.air.cloud_fraction[layer], 0.0);
	ctx.expect_eq(stepped(humid, 1.0).second.air.cloud_fraction[layer], 0.0);

	const auto [opened, formed] = stepped(humid, -1.0);
	const gse::weather::saturation_point saturation = saturation_at(
		opened,
		world,
		constants,
		layer
	);
	const double feedback = gse::weather::latent_heat_of_vaporisation() / world.air.specific_heat * saturation.slope;
	const double adjusted = forced_saturation_change(opened, world, constants, layer) / (1.0 + 0.5 * feedback);
	const double grown = std::min(
		-adjusted / (2.0 * (saturation.humidity - opened.air.vapour[layer])),
		1.0
	);
	ctx.expect(grown > 0.0);
	ctx.expect(grown < 1.0);
	ctx.expect_near(formed.air.cloud_fraction[layer] / grown, 1.0, 1e-9);
	ctx.expect_near(held_in_layer(formed, layer) / (-0.5 * grown * adjusted), 1.0, 1e-9);
}

auto gse::tests::weather_column::critical_humidity_follows_the_ifs_profile(test::context& ctx) -> void {
	const gse::weather::column_world world = earth_world();
	const gse::weather::model_constants constants{};
	const gse::weather::cloud_constants& clouds = constants.clouds;

	ctx.expect_near(gse::weather::critical_humidity_at(1.0, 0.1, clouds), 1.0, 1e-12);
	ctx.expect_near(gse::weather::critical_humidity_at(0.9, 0.1, clouds), 0.85, 1e-12);
	ctx.expect_near(gse::weather::critical_humidity_at(0.8, 0.1, clouds), 0.8, 1e-12);
	ctx.expect_near(gse::weather::critical_humidity_at(0.6, 0.1, clouds), 0.8, 1e-12);
	ctx.expect_near(gse::weather::critical_humidity_at(0.4, 0.2, clouds), 0.8, 1e-12);
	ctx.expect_near(gse::weather::critical_humidity_at(0.3, 0.2, clouds), 0.85, 1e-12);
	ctx.expect_near(gse::weather::critical_humidity_at(0.2, 0.2, clouds), 1.0, 1e-12);
	ctx.expect_near(gse::weather::critical_humidity_at(0.15, 0.2, clouds), 1.0, 1e-12);

	const gse::weather::column standing = standing_column(
		40,
		world,
		resting_state(world),
		constants
	);
	ctx.expect_eq(
		gse::weather::tropopause_share(standing.air, clouds),
		clouds.tropopause_least_share
	);

	const auto inverted = [&](const std::initializer_list<double> shares) {
		gse::weather::air_column air = standing.air;
		for (const double share : shares) {
			const std::size_t layer = layer_at_share(standing, share);
			air.temperature[layer] = air.temperature[layer - 1] + kelvins(2.0);
		}
		return air;
	};
	const std::size_t high = layer_at_share(standing, 0.25);
	const std::size_t higher = layer_at_share(standing, 0.15);
	const std::size_t low = layer_at_share(standing, 0.35);
	ctx.expect_eq(
		gse::weather::tropopause_share(inverted({ 0.5 }), clouds),
		clouds.tropopause_least_share
	);
	ctx.expect_eq(
		gse::weather::tropopause_share(inverted({ 0.5, 0.25 }), clouds),
		gse::weather::layer_share(standing.air, high)
	);
	ctx.expect_eq(
		gse::weather::tropopause_share(inverted({ 0.15, 0.35 }), clouds),
		gse::weather::layer_share(standing.air, low)
	);
	ctx.expect(gse::weather::layer_share(standing.air, higher) > clouds.tropopause_least_share);
}

auto gse::tests::weather_column::erosion_shrinks_cloud_at_its_in_cloud_condensate(test::context& ctx) -> void {
	const gse::weather::column_world world = earth_world();
	const gse::weather::model_constants constants{};
	gse::weather::column standing = standing_column(40, world, resting_state(world), constants);
	const std::size_t layer = layer_at_share(standing, 0.85);
	const double saturated = saturation_at(standing, world, constants, layer).humidity;
	const double in_cloud = 4.0e-5;
	standing.air.vapour[layer] = saturated * 0.6;
	standing.air.cloud_water[layer] = in_cloud * 0.5;
	standing.air.cloud_fraction[layer] = 0.5;
	const gse::weather::air_content before = gse::weather::content_of(standing.air, world);

	const gse::weather::mass_per_area reached = gse::weather::form_cloud(
		standing,
		world,
		constants,
		column_step()
	);
	expect_cloud_stage_closes(ctx, before, standing, world, reached);
	const double expected = 0.5 * std::exp(
		-(constants.clouds.erosion_rate * column_step()) * (saturated * 0.4) / in_cloud
	);
	ctx.expect(expected < 0.5);
	ctx.expect_near(standing.air.cloud_fraction[layer] / expected, 1.0, 1e-9);
	ctx.expect_near(
		held_in_layer(standing, layer) / standing.air.cloud_fraction[layer] / in_cloud,
		1.0,
		1e-9
	);

	double previous = standing.air.cloud_fraction[layer];
	for (int taken = 0; taken < 2000; ++taken) {
		gse::weather::form_cloud(standing, world, constants, column_step());
		ctx.expect(standing.air.cloud_fraction[layer] >= 0.0);
		ctx.expect(standing.air.cloud_fraction[layer] <= previous);
		ctx.expect(standing.air.cloud_water[layer] >= 0.0);
		previous = standing.air.cloud_fraction[layer];
	}
}

auto gse::tests::weather_column::detrained_cloud_outlives_a_stage_without_forcing(test::context& ctx) -> void {
	const gse::weather::column_world world = earth_world();
	const gse::weather::model_constants constants{};
	gse::weather::column standing = standing_column(40, world, resting_state(world), constants);
	const std::size_t layer = layer_at_share(standing, 0.85);
	const double saturated = saturation_at(standing, world, constants, layer).humidity;
	const double detrained = 5.0e-5;
	standing.air.vapour[layer] = saturated * 0.78;
	standing.air.cloud_water[layer] = detrained;
	standing.air.cloud_fraction[layer] = 0.3;
	ctx.expect((standing.air.vapour[layer] + detrained) / saturated < 0.85);
	const gse::weather::air_content before = gse::weather::content_of(standing.air, world);

	const gse::weather::mass_per_area reached = gse::weather::form_cloud(
		standing,
		world,
		constants,
		column_step()
	);
	expect_cloud_stage_closes(ctx, before, standing, world, reached);
	ctx.expect(standing.air.cloud_fraction[layer] > 0.29);
	ctx.expect(held_in_layer(standing, layer) > detrained * 0.98);
}

auto gse::tests::weather_column::cloud_stage_closes_with_every_process_active(test::context& ctx) -> void {
	const gse::weather::column_world world = earth_world();
	const gse::weather::model_constants constants{};
	gse::weather::column standing = standing_column(40, world, resting_state(world), constants);
	const std::size_t lifted = layer_at_share(standing, 0.95);
	const std::size_t forming = layer_at_share(standing, 0.9);
	const std::size_t eroding = layer_at_share(standing, 0.85);
	const std::size_t sinking = layer_at_share(standing, 0.82);
	const std::size_t soaked = layer_at_share(standing, 0.78);
	ctx.expect(lifted < forming && forming < eroding && eroding < sinking && sinking < soaked);

	const auto set = [&](const std::size_t layer, const double humidity, const double condensate, const double fraction, const double sinking_rate) {
		standing.air.vapour[layer] = saturation_at(standing, world, constants, layer).humidity * humidity;
		standing.air.cloud_water[layer] = condensate;
		standing.air.cloud_fraction[layer] = fraction;
		standing.air.sinking[layer] = lifting(sinking_rate);
	};
	set(lifted, 0.7, 2.0e-5, 0.5, -2.0);
	set(forming, 0.95, 0.0, 0.0, -2.0);
	set(eroding, 0.6, 3.0e-5, 0.4, 0.0);
	set(sinking, 0.7, 2.0e-5, 0.5, 2.0);
	set(soaked, 1.2, 0.0, 0.0, 0.0);
	const gse::weather::air_content before = gse::weather::content_of(standing.air, world);

	const gse::weather::mass_per_area reached = gse::weather::form_cloud(
		standing,
		world,
		constants,
		column_step()
	);
	expect_cloud_stage_closes(ctx, before, standing, world, reached);
	const auto change = [&](const std::size_t layer, const gse::weather::cloud_process process) {
		return standing.work.cloud_steps[layer][std::to_underlying(process)];
	};
	ctx.expect(change(lifted, gse::weather::cloud_process::condensed).condensate > 0.0);
	ctx.expect(change(forming, gse::weather::cloud_process::formed).fraction > 0.0);
	ctx.expect(change(forming, gse::weather::cloud_process::formed).condensate > 0.0);
	ctx.expect(change(eroding, gse::weather::cloud_process::eroded).fraction < 0.0);
	ctx.expect(change(sinking, gse::weather::cloud_process::warmed).condensate < 0.0);
	ctx.expect(change(soaked, gse::weather::cloud_process::clipped).condensate > 0.0);
	ctx.expect(change(soaked, gse::weather::cloud_process::adjusted).condensate < 0.0);
	ctx.expect_eq(standing.air.cloud_fraction[soaked], 0.0);
}

auto gse::tests::weather_column::stage_warmings_add_up_to_the_step(test::context& ctx) -> void {
	const gse::weather::column_world world = earth_world();
	const gse::weather::model_constants constants{};
	const time_t<double> step = column_step();
	const time_t<double> noon = days(0.5);
	gse::weather::column storm = stormy_column(40, world, constants);
	gse::weather::set_ground_temperature(storm.base.ground, storm.base.bare_skin);
	const std::vector<temperature_t<double>> before = storm.air.temperature;

	gse::weather::step_column(storm, world, daylight(noon, step), constants, noon, step);

	temperature_difference_t<double> sunlight;
	temperature_difference_t<double> convection;
	for (std::size_t layer = 0; layer < before.size(); ++layer) {
		temperature_difference_t<double> summed;
		for (std::size_t stage = 0; stage < gse::weather::heating_stages; ++stage) {
			summed += gse::weather::changes_of(storm.work, static_cast<gse::weather::heating_stage>(stage))[layer].temperature;
		}
		ctx.expect_near(
			summed / kelvins(1.0),
			(storm.air.temperature[layer] - before[layer]) / kelvins(1.0),
			1e-9
		);
		sunlight += gse::weather::changes_of(storm.work, gse::weather::heating_stage::sunlight)[layer].temperature;
		convection += abs(
			gse::weather::changes_of(storm.work, gse::weather::heating_stage::convection)[layer].temperature
		);
	}
	ctx.expect(sunlight > kelvins(0.0));
	ctx.expect(convection > kelvins(0.0));
}

auto gse::tests::weather_column::stage_water_changes_add_up_to_the_step(test::context& ctx) -> void {
	const gse::weather::column_world world = earth_world();
	const gse::weather::model_constants constants{};
	const time_t<double> step = column_step();
	const time_t<double> noon = days(0.5);
	gse::weather::column storm = stormy_column(40, world, constants);
	gse::weather::set_ground_temperature(storm.base.ground, storm.base.bare_skin);
	std::vector<gse::weather::layer_snapshot> before;
	for (std::size_t layer = 0; layer < storm.air.temperature.size(); ++layer) {
		before.push_back(gse::weather::snapshot_of(storm.air, layer));
	}

	gse::weather::step_column(storm, world, daylight(noon, step), constants, noon, step);

	double convected_vapour = 0.0;
	double cloud_condensate = 0.0;
	for (std::size_t layer = 0; layer < before.size(); ++layer) {
		gse::weather::layer_change summed;
		for (std::size_t stage = 0; stage < gse::weather::heating_stages; ++stage) {
			gse::weather::add_to(
				summed,
				gse::weather::changes_of(storm.work, static_cast<gse::weather::heating_stage>(stage))[layer]
			);
		}
		const gse::weather::layer_change whole = gse::weather::change_between(
			before[layer],
			gse::weather::snapshot_of(storm.air, layer)
		);
		ctx.expect_near(summed.vapour, whole.vapour, 1e-15);
		ctx.expect_near(summed.cloud_water, whole.cloud_water, 1e-15);
		ctx.expect_near(summed.cloud_ice, whole.cloud_ice, 1e-15);
		ctx.expect_near(summed.cloud_fraction, whole.cloud_fraction, 1e-12);
		const gse::weather::layer_change convected = gse::weather::changes_of(storm.work, gse::weather::heating_stage::convection)[layer];
		const gse::weather::layer_change clouded = gse::weather::changes_of(storm.work, gse::weather::heating_stage::clouds)[layer];
		convected_vapour += std::abs(convected.vapour);
		cloud_condensate += std::abs(clouded.cloud_water + clouded.cloud_ice);
		ctx.expect_eq(
			gse::weather::changes_of(storm.work, gse::weather::heating_stage::sunlight)[layer].vapour,
			0.0
		);
	}
	ctx.expect(convected_vapour > 0.0);
	ctx.expect(cloud_condensate > 0.0);
}

auto gse::tests::weather_column::convection_conserves_what_it_carries_and_rains(test::context& ctx) -> void {
	const gse::weather::column_world world = earth_world();
	const gse::weather::model_constants constants{};
	const gse::weather::specific_energy fusion = gse::weather::latent_heat_of_fusion();

	for (const std::size_t layers : { std::size_t{ 10 }, std::size_t{ 40 } }) {
		gse::weather::column storm = stormy_column(layers, world, constants);
		const gse::weather::air_content before = gse::weather::content_of(storm.air, world);

		gse::weather::convect(storm, world, constants, column_step());
		const gse::weather::air_content after = gse::weather::content_of(storm.air, world);
		const gse::weather::mass_per_area rain = std::ranges::fold_left(
			storm.work.convective_rain,
			gse::weather::mass_per_area{},
			std::plus{}
		);
		const gse::weather::mass_per_area snow = std::ranges::fold_left(
			storm.work.convective_snow,
			gse::weather::mass_per_area{},
			std::plus{}
		);

		const gse::weather::mass_per_area drawn = std::ranges::fold_left(
			storm.work.downdraft_evaporation,
			gse::weather::mass_per_area{},
			std::plus{}
		);
		const std::optional<gse::weather::convective_cloud> cloud = gse::weather::convective_cloud_of(
			storm.work
		);
		ctx.expect(cloud.has_value());
		ctx.expect(
			cloud.transform(&gse::weather::convective_cloud::top).value_or(meters(0.0)) > kilometers(5.0)
		);
		ctx.expect(rain + snow - drawn > gse::weather::mass_per_area{});
		ctx.expect_near((after.energy - fusion * snow) / before.energy, 1.0, 1e-12);
		ctx.expect_near((after.water + rain + snow - drawn) / before.water, 1.0, 1e-12);
		ctx.expect(gse::weather::holds_finite_values(storm));
		ctx.expect(std::ranges::all_of(
			storm.air.vapour,
			[](const double held) {
				return held >= 0.0;
			}
		));
		ctx.expect(std::ranges::all_of(
			storm.air.cloud_water,
			[](const double held) {
				return held >= 0.0;
			}
		));
	}
}

auto gse::tests::weather_column::convection_records_the_decision_it_closes(test::context& ctx) -> void {
	const gse::weather::column_world world = earth_world();
	const gse::weather::model_constants constants{};
	gse::weather::column storm = stormy_column(40, world, constants);

	gse::weather::convect(storm, world, constants, column_step());
	const gse::weather::convection_workspace& convection = storm.work.convection;
	ctx.expect(std::holds_alternative<gse::weather::closed_convection>(convection.decision));
	const gse::weather::closed_convection& closing = std::get<gse::weather::closed_convection>(
		convection.decision
	);
	ctx.expect(closing.cloud.kind == gse::weather::convection_kind::deep);
	ctx.expect(closing.cloud.depth > storm.air.surface_pressure * constants.convection.deep_depth);
	ctx.expect(std::holds_alternative<gse::weather::deep_closure>(closing.closure));
	const gse::weather::deep_closure& terms = std::get<gse::weather::deep_closure>(closing.closure);
	ctx.expect(terms.available > gse::weather::specific_energy{});
	ctx.expect_eq(terms.boundary, gse::weather::specific_energy{});
	ctx.expect(closing.closed > gse::weather::mass_flux{});
	ctx.expect(closing.capped <= closing.closed);
	const std::optional<gse::weather::convective_cloud> cloud = gse::weather::convective_cloud_of(
		storm.work
	);
	ctx.expect_eq(
		cloud.transform(&gse::weather::convective_cloud::base_flux).value_or(
			gse::weather::mass_flux{}
		),
		closing.capped
	);

	gse::weather::column resting = standing_column(40, world, resting_state(world), constants);
	gse::weather::measure_layers(resting, world);
	std::ranges::fill(resting.air.vapour, 0.0);
	gse::weather::convect(resting, world, constants, column_step());
	ctx.expect(
		std::holds_alternative<gse::weather::cloud_absence>(resting.work.convection.decision)
	);
	ctx.expect(!gse::weather::convective_cloud_of(resting.work).has_value());
}

auto gse::tests::weather_column::ascent_probe_finds_free_convection_above_a_capping_layer(test::context& ctx) -> void {
	const gse::weather::column_world world = earth_world();
	const gse::weather::model_constants constants{};
	const temperature_difference_t<double> capping = kelvins(4.0);

	const auto convected = [&](gse::weather::column storm, const bool probing) {
		storm.work.convection.probing = probing;
		gse::weather::convect(storm, world, constants, column_step());
		return storm;
	};

	const gse::weather::column storm = stormy_column(40, world, constants);
	const gse::weather::column quiet = convected(storm, false);
	const gse::weather::column probed = convected(storm, true);
	ctx.expect(!quiet.work.convection.probe.has_value());
	ctx.expect(probed.air.temperature == quiet.air.temperature);
	ctx.expect(probed.air.vapour == quiet.air.vapour);
	ctx.expect(probed.air.cloud_water == quiet.air.cloud_water);
	ctx.expect(
		std::holds_alternative<gse::weather::closed_convection>(probed.work.convection.decision)
	);

	ctx.expect(probed.work.convection.probe.has_value());
	const gse::weather::ascent_probe open = probed.work.convection.probe.value_or(
		gse::weather::ascent_probe{}
	);
	ctx.expect(open.condensation.has_value());
	ctx.expect(!open.stalled.has_value());
	ctx.expect(open.free_convection == open.condensation);
	ctx.expect(open.mixed_layer > meters(0.0));

	const auto base = std::ranges::find(
		storm.work.edge_height,
		open.condensation.value_or(meters(0.0))
	);
	ctx.expect(base != storm.work.edge_height.end());
	const auto base_edge = static_cast<std::size_t>(base - storm.work.edge_height.begin());
	gse::weather::column capped = storm;
	for (const std::size_t layer : { base_edge, base_edge + 1 }) {
		capped.air.temperature[layer] += capping;
	}
	capped.work.premix_temperature = capped.air.temperature;
	gse::weather::measure_layers(capped, world);
	const gse::weather::column held = convected(capped, true);
	const gse::weather::cloud_absence* absent = std::get_if<gse::weather::cloud_absence>(
		&held.work.convection.decision
	);
	ctx.expect(absent != nullptr && *absent == gse::weather::cloud_absence::no_buoyancy_above_base);
	const gse::weather::ascent_probe stalled = held.work.convection.probe.value_or(
		gse::weather::ascent_probe{}
	);
	ctx.expect(stalled.condensation == open.condensation);
	ctx.expect(stalled.stalled == open.condensation);
	ctx.expect(stalled.free_convection.has_value());
	ctx.expect(
		stalled.free_convection.value_or(meters(0.0)) > stalled.stalled.value_or(meters(0.0))
	);
	ctx.expect(stalled.inhibition > open.inhibition);
}

auto gse::tests::weather_column::boundary_layer_time_follows_the_wind_over_water(test::context& ctx) -> void {
	const gse::weather::column_world world = earth_world();
	const gse::weather::model_constants constants{};
	const temperature_difference_t<double> warmed = kelvins(0.5);
	const gse::weather::ground_state sea = gse::weather::open_water_ground{
		.temperature = kelvins(303.0),
		.depth = meters(50.0),
	};

	const auto closing_over = [&](const std::optional<gse::weather::ground_state>& ground, const gse::weather::wind_vector wind) {
		gse::weather::column storm = stormy_column(40, world, constants);
		if (ground) {
			storm.base.ground = *ground;
		}
		std::ranges::fill(storm.air.wind, wind);
		for (temperature_t<double>& premix : storm.work.premix_temperature) {
			premix -= warmed;
		}
		gse::weather::convect(storm, world, constants, column_step());
		ctx.expect(
			std::holds_alternative<gse::weather::closed_convection>(storm.work.convection.decision)
		);
		const gse::weather::closed_convection closing = std::get<gse::weather::closed_convection>(
			storm.work.convection.decision
		);
		ctx.expect(std::holds_alternative<gse::weather::deep_closure>(closing.closure));
		return std::tuple{ std::get<gse::weather::deep_closure>(closing.closure).boundary, storm.work.edge_height[closing.cloud.base], closing.updraft.turnover };
	};

	const gse::weather::wind_vector brisk(meters_per_second(3.0), meters_per_second(4.0));
	const gse::weather::wind_vector calm(meters_per_second(0.3), meters_per_second(0.4));
	const auto [land, base_height, turnover] = closing_over(std::nullopt, brisk);
	const auto [windy_sea, windy_base, _] = closing_over(sea, brisk);
	const auto [calm_sea, calm_base, _] = closing_over(sea, calm);

	ctx.expect(land > gse::weather::specific_energy{});
	ctx.expect(turnover > seconds(0.0));
	ctx.expect_eq(windy_base, base_height);
	ctx.expect_eq(calm_base, base_height);
	ctx.expect_near(windy_sea / land, base_height / meters_per_second(5.0) / turnover, 1e-12);
	ctx.expect_near(
		calm_sea / land,
		base_height / constants.convection.least_boundary_wind / turnover,
		1e-12
	);
}

auto gse::tests::weather_column::convection_warms_aloft_and_drains_the_boundary_layer(test::context& ctx) -> void {
	const gse::weather::column_world world = earth_world();
	const gse::weather::model_constants constants{};
	const gse::weather::specific_energy vaporisation = gse::weather::latent_heat_of_vaporisation();

	for (const std::size_t layers : { std::size_t{ 10 }, std::size_t{ 40 } }) {
		gse::weather::column storm = stormy_column(layers, world, constants);
		const gse::weather::column before = storm;
		gse::weather::convect(storm, world, constants, column_step());

		gse::weather::energy_per_area moist_energy_change;
		temperature_difference_t<double> warming_aloft;
		for (std::size_t layer = 0; layer < layers; ++layer) {
			const double share = gse::weather::layer_share(storm.air, layer);
			if (share > 0.9) {
				moist_energy_change += storm.work.mass[layer] * (world.air.specific_heat * (storm.air.temperature[layer] - before.air.temperature[layer]) + vaporisation * (storm.air.vapour[layer] - before.air.vapour[layer]));
			}
			else if (share > 0.3 && share < 0.7) {
				warming_aloft += storm.air.temperature[layer] - before.air.temperature[layer];
			}
		}
		ctx.expect(moist_energy_change < gse::weather::energy_per_area{});
		ctx.expect(warming_aloft > kelvins(0.0));
	}
}

auto gse::tests::weather_column::updraft_gains_no_air_it_does_not_entrain_under_supersaturated_air(test::context& ctx) -> void {
	const gse::weather::column_world world = earth_world();
	const gse::weather::model_constants constants{};
	const double share = gse::weather::vapour_share(world.air);
	const double supersaturation = 2.75;

	gse::weather::column storm = stormy_column(40, world, constants);
	for (std::size_t layer = 0; layer < storm.air.temperature.size(); ++layer) {
		if (gse::weather::layer_share(storm.air, layer) < 0.5) {
			storm.air.vapour[layer] = supersaturation * gse::weather::saturation_over_mixed_phase(storm.air.temperature[layer], gse::weather::layer_pressure(storm.air, layer), share, constants.clouds.phases).humidity;
		}
	}
	storm.work.premix_vapour = storm.air.vapour;

	gse::weather::convect(storm, world, constants, column_step());
	ctx.expect(
		std::holds_alternative<gse::weather::closed_convection>(storm.work.convection.decision)
	);
	const gse::weather::closed_convection& closing = std::get<gse::weather::closed_convection>(
		storm.work.convection.decision
	);
	ctx.expect(closing.cloud.kind == gse::weather::convection_kind::deep);
	ctx.expect(closing.capped > gse::weather::mass_flux{});

	const gse::weather::plume& up = storm.work.convection.updraft;
	for (std::size_t layer = 0; layer < storm.air.temperature.size(); ++layer) {
		ctx.expect(up.detrained[layer] >= 0.0);
		ctx.expect(up.rise[layer + 1] <= (up.rise[layer] + up.entrained[layer]) * (1.0 + 1e-12));
	}
	const auto held = [](const double amount) {
		return amount >= 0.0;
	};
	ctx.expect(std::ranges::all_of(storm.air.vapour, held));
	ctx.expect(std::ranges::all_of(storm.air.cloud_water, held));
	ctx.expect(std::ranges::all_of(storm.air.cloud_ice, held));
}

auto gse::tests::weather_column::snow_through_a_warm_layer_melts_and_cools_it(test::context& ctx) -> void {
	const gse::weather::column_world world = earth_world();
	const gse::weather::model_constants constants{};
	const time_t<double> step = column_step();
	gse::weather::column standing = standing_column(40, world, resting_state(world), constants);
	saturate(standing, world, constants);

	const std::size_t aloft = layer_at_share(standing, 0.5);
	const gse::weather::mass_per_area snowing = kilograms(2.0) / square_meters(1.0) / hours(1.0) * step;
	standing.air.cloud_fraction[aloft] = 1.0;
	standing.work.stratiform_snow[aloft] = snowing;
	ctx.expect(standing.air.temperature[aloft] < gse::weather::melting_point());
	ctx.expect(standing.air.temperature[0] > gse::weather::melting_point());

	const gse::weather::air_content before = gse::weather::content_of(standing.air, world);
	const gse::weather::ground_precipitation fallen = gse::weather::fall(
		standing,
		world,
		constants,
		step
	);
	const gse::weather::air_content after = gse::weather::content_of(standing.air, world);

	ctx.expect(fallen.rain > snowing * 0.5);
	ctx.expect(fallen.snow < snowing);
	ctx.expect_eq(fallen.ice_pellets, gse::weather::mass_per_area{});
	ctx.expect_near(gse::weather::total_of(fallen) / snowing, 1.0, 1e-12);
	ctx.expect_near(
		(after.energy - before.energy) / (-gse::weather::latent_heat_of_fusion() * fallen.rain),
		1.0,
		1e-9
	);
	ctx.expect_near(after.water, before.water, kilograms(1e-12) / square_meters(1.0));
}

auto gse::tests::weather_column::rain_into_freezing_air_becomes_ice_pellets(test::context& ctx) -> void {
	const gse::weather::column_world world = earth_world();
	const gse::weather::model_constants constants{};
	const time_t<double> step = column_step();
	gse::weather::column standing = standing_column(40, world, resting_state(world), constants);

	const std::size_t warm = layer_at_share(standing, 0.85);
	for (std::size_t layer = 0; layer < warm; ++layer) {
		standing.air.temperature[layer] = celsius(-8.0);
	}
	standing.air.temperature[warm] = celsius(4.0);
	gse::weather::set_skins(standing.base, celsius(-8.0));
	saturate(standing, world, constants);
	gse::weather::measure_layers(standing, world);

	const gse::weather::mass_per_area raining = kilograms(2.0) / square_meters(1.0) / hours(1.0) * step;
	standing.air.cloud_fraction[warm] = 1.0;
	standing.work.stratiform_rain[warm] = raining;

	const gse::weather::air_content before = gse::weather::content_of(standing.air, world);
	const gse::weather::ground_precipitation fallen = gse::weather::fall(
		standing,
		world,
		constants,
		step
	);
	const gse::weather::air_content after = gse::weather::content_of(standing.air, world);

	ctx.expect(fallen.ice_pellets > raining * 0.5);
	ctx.expect_eq(fallen.rain, gse::weather::mass_per_area{});
	ctx.expect_eq(fallen.freezing_rain, gse::weather::mass_per_area{});
	ctx.expect_near(gse::weather::total_of(fallen) / raining, 1.0, 1e-12);
	ctx.expect_near(
		(after.energy - before.energy) / (gse::weather::latent_heat_of_fusion() * fallen.ice_pellets),
		1.0,
		1e-9
	);
}

auto gse::tests::weather_column::melted_snow_on_a_freezing_skin_is_freezing_rain(test::context& ctx) -> void {
	const gse::weather::column_world world = earth_world();
	const gse::weather::model_constants constants{};
	const time_t<double> step = column_step();
	gse::weather::column standing = standing_column(40, world, resting_state(world), constants);

	const std::size_t aloft = layer_at_share(standing, 0.5);
	for (std::size_t layer = 1; layer < aloft; ++layer) {
		standing.air.temperature[layer] = celsius(5.0);
	}
	standing.air.temperature[0] = celsius(-1.0);
	gse::weather::set_skins(standing.base, celsius(-2.0));
	saturate(standing, world, constants);
	gse::weather::measure_layers(standing, world);

	const gse::weather::mass_per_area snowing = kilograms(1.0) / square_meters(1.0) / hours(1.0) * step;
	standing.air.cloud_fraction[aloft] = 1.0;
	standing.work.stratiform_snow[aloft] = snowing;
	const gse::weather::ground_precipitation fallen = gse::weather::fall(
		standing,
		world,
		constants,
		step
	);

	ctx.expect(fallen.freezing_rain > snowing * 0.5);
	ctx.expect_eq(fallen.snow, gse::weather::mass_per_area{});
	ctx.expect_eq(fallen.rain, gse::weather::mass_per_area{});
	ctx.expect(
		gse::weather::prevailing_kind(fallen) == gse::weather::precipitation_kind::freezing_rain
	);
	ctx.expect_near(gse::weather::total_of(fallen) / snowing, 1.0, 1e-12);
}

auto gse::tests::weather_column::rain_evaporating_below_cloud_conserves_energy(test::context& ctx) -> void {
	const gse::weather::column_world world = earth_world();
	const gse::weather::model_constants constants{};
	const time_t<double> step = column_step();
	gse::weather::column standing = standing_column(40, world, resting_state(world), constants);

	const std::size_t source = layer_at_share(standing, 0.8);
	const gse::weather::mass_per_area raining = kilograms(1.0) / square_meters(1.0) / hours(1.0) * step;
	standing.air.cloud_fraction[source] = 0.5;
	standing.work.stratiform_rain[source] = raining;
	standing.work.convective_rain[source] = raining;
	standing.work.convection.decision = standing_convection(source + 1, source + 4);
	ctx.expect(standing.air.temperature[source] > gse::weather::melting_point());

	const gse::weather::air_content before = gse::weather::content_of(standing.air, world);
	const gse::weather::ground_precipitation fallen = gse::weather::fall(
		standing,
		world,
		constants,
		step
	);
	const gse::weather::air_content after = gse::weather::content_of(standing.air, world);

	ctx.expect(fallen.rain < raining * 2.0);
	ctx.expect(fallen.rain > gse::weather::mass_per_area{});
	ctx.expect(fallen.convective < raining);
	ctx.expect_near(after.energy / before.energy, 1.0, 1e-12);
	ctx.expect_near((after.water + fallen.rain) / (before.water + raining * 2.0), 1.0, 1e-12);
}

auto gse::tests::weather_column::rain_evaporates_no_further_than_its_threshold(test::context& ctx) -> void {
	const gse::weather::column_world world = earth_world();
	const gse::weather::model_constants constants{};
	const time_t<double> step = column_step();
	const double share = gse::weather::vapour_share(world.air);
	const double threshold = constants.precipitation.convective_evaporation_humidity;
	gse::weather::column standing = standing_column(40, world, resting_state(world), constants);

	const std::size_t source = layer_at_share(standing, 0.7);
	const auto saturated = [&](const std::size_t layer) {
		return gse::weather::saturation_over_mixed_phase(standing.air.temperature[layer], gse::weather::layer_pressure(standing.air, layer), share, constants.clouds.phases).humidity;
	};
	for (std::size_t layer = 0; layer < source; ++layer) {
		standing.air.vapour[layer] = saturated(layer) * (layer % 2 == 0 ? threshold + 0.05 : threshold - 0.3);
	}
	standing.work.convective_rain[source] = kilograms(20.0) / square_meters(1.0) / hours(1.0) * step;
	standing.work.convection.decision = standing_convection(source + 1, source + 4);
	const std::vector<double> vapour = standing.air.vapour;

	gse::weather::fall(standing, world, constants, step);

	for (std::size_t layer = 0; layer < source; ++layer) {
		if (layer % 2 == 0) {
			ctx.expect_eq(standing.air.vapour[layer], vapour[layer]);
			continue;
		}
		ctx.expect(standing.air.vapour[layer] > vapour[layer]);
		ctx.expect(standing.air.vapour[layer] / saturated(layer) <= threshold + 1e-3);
	}
}

auto gse::tests::weather_column::layer_rain_evaporates_up_to_the_clear_share_threshold(test::context& ctx) -> void {
	const gse::weather::column_world world = earth_world();
	const gse::weather::model_constants constants{};
	const gse::weather::precipitation_constants& rules = constants.precipitation;
	const time_t<double> step = column_step();
	gse::weather::column standing = standing_column(40, world, resting_state(world), constants);

	const std::size_t source = layer_at_share(standing, 0.85);
	const double raining_area = 0.8;
	standing.air.cloud_fraction[source] = raining_area;
	standing.work.stratiform_rain[source] = kilograms(20.0) / square_meters(1.0) / hours(1.0) * step;
	const auto fraction_of = [](const std::size_t layer) {
		return layer % 2 == 0 ? 0.2 : 0.5;
	};
	const auto threshold_of = [&](const std::size_t layer) {
		const double fraction = fraction_of(layer);
		return rules.evaporation_humidity + rules.evaporation_humidity_span * (raining_area - fraction) / (1.0 - fraction);
	};
	const double starting = 0.9;
	for (std::size_t layer = 0; layer < source; ++layer) {
		ctx.expect(standing.air.temperature[layer] > gse::weather::melting_point());
		standing.air.cloud_fraction[layer] = fraction_of(layer);
		standing.air.vapour[layer] = saturation_at(standing, world, constants, layer).humidity * starting;
	}
	ctx.expect(threshold_of(0) > starting);
	ctx.expect(threshold_of(1) < starting);
	const std::vector<double> vapour = standing.air.vapour;

	gse::weather::fall(standing, world, constants, step);

	for (std::size_t layer = 0; layer < source; ++layer) {
		if (threshold_of(layer) < starting) {
			ctx.expect_eq(standing.air.vapour[layer], vapour[layer]);
			continue;
		}
		ctx.expect(standing.air.vapour[layer] > vapour[layer]);
		ctx.expect(
			standing.air.vapour[layer] / saturation_at(standing, world, constants, layer).humidity <= threshold_of(layer) + 1e-3
		);
	}
}

auto gse::tests::weather_column::freezing_never_warms_a_layer_past_melting(test::context& ctx) -> void {
	const gse::weather::column_world world = earth_world();
	const gse::weather::model_constants constants{};
	const time_t<double> step = column_step();
	gse::weather::column standing = standing_column(40, world, resting_state(world), constants);

	const std::size_t aloft = layer_at_share(standing, 0.5);
	for (std::size_t layer = 1; layer < aloft; ++layer) {
		standing.air.temperature[layer] = celsius(2.0);
	}
	standing.air.temperature[0] = celsius(-1.0);
	saturate(standing, world, constants);
	gse::weather::measure_layers(standing, world);

	const gse::weather::mass_per_area snowing = kilograms(20.0) / square_meters(1.0) / hours(1.0) * step;
	standing.air.cloud_fraction[aloft] = 1.0;
	standing.work.stratiform_snow[aloft] = snowing;
	standing.work.convective_rain[aloft - 1] = snowing;

	const gse::weather::air_content before = gse::weather::content_of(standing.air, world);
	const gse::weather::ground_precipitation fallen = gse::weather::fall(
		standing,
		world,
		constants,
		step
	);
	const gse::weather::air_content after = gse::weather::content_of(standing.air, world);

	ctx.expect(fallen.ice_pellets > gse::weather::mass_per_area{});
	ctx.expect(fallen.snow > gse::weather::mass_per_area{});
	ctx.expect(standing.air.temperature[0] <= gse::weather::melting_point() + kelvins(1e-9));
	ctx.expect(standing.air.temperature[0] > celsius(-1.0));
	ctx.expect_near(gse::weather::total_of(fallen) / (snowing * 2.0), 1.0, 1e-12);
	ctx.expect_near(after.water, before.water, kilograms(1e-12) / square_meters(1.0));
}

auto gse::tests::weather_column::convective_rain_evaporates_only_below_its_cloud(test::context& ctx) -> void {
	const gse::weather::column_world world = earth_world();
	const gse::weather::model_constants constants{};
	const time_t<double> step = column_step();

	for (const std::size_t layers : { std::size_t{ 10 }, std::size_t{ 40 } }) {
		gse::weather::column storm = stormy_column(layers, world, constants);
		gse::weather::convect(storm, world, constants, step);
		const std::optional<gse::weather::convective_cloud> cloud = gse::weather::convective_cloud_of(
			storm.work
		);
		ctx.expect(cloud.has_value());
		const std::size_t base = cloud.transform(&gse::weather::convective_cloud::base).value_or(0);

		const gse::weather::mass_per_area produced = std::ranges::fold_left(storm.work.convective_rain, gse::weather::mass_per_area{}, std::plus{}) + std::ranges::fold_left(
			storm.work.convective_snow,
			gse::weather::mass_per_area{},
			std::plus{}
		);
		const gse::weather::mass_per_area drawn = std::ranges::fold_left(
			storm.work.downdraft_evaporation,
			gse::weather::mass_per_area{},
			std::plus{}
		);
		const std::vector<double> vapour = storm.air.vapour;
		const gse::weather::air_content before = gse::weather::content_of(storm.air, world);
		const gse::weather::ground_precipitation fallen = gse::weather::fall(
			storm,
			world,
			constants,
			step
		);
		const gse::weather::air_content after = gse::weather::content_of(storm.air, world);

		ctx.expect(fallen.convective > gse::weather::mass_per_area{});
		ctx.expect(fallen.rain >= gse::weather::mass_per_area{});
		ctx.expect(fallen.snow >= gse::weather::mass_per_area{});
		ctx.expect_near(
			(after.water + gse::weather::total_of(fallen)) / (before.water + produced - drawn),
			1.0,
			1e-12
		);
		for (std::size_t layer = base; layer < layers; ++layer) {
			ctx.expect_eq(storm.air.vapour[layer], vapour[layer]);
		}
	}

	gse::weather::column drained = standing_column(40, world, resting_state(world), constants);
	const std::size_t base = layer_at_share(drained, 0.85);
	const gse::weather::mass_per_area raining = kilograms(5.0) / square_meters(1.0) / hours(1.0) * step;
	drained.work.convection.decision = standing_convection(base, base + 12);
	drained.work.convective_rain[base + 6] = raining;
	drained.work.downdraft_evaporation[base + 2] = raining * 0.5;
	drained.work.downdraft_evaporation[base - 4] = raining * 0.5;
	const std::vector<double> vapour = drained.air.vapour;
	const gse::weather::air_content before = gse::weather::content_of(drained.air, world);
	const gse::weather::ground_precipitation fallen = gse::weather::fall(
		drained,
		world,
		constants,
		step
	);
	const gse::weather::air_content after = gse::weather::content_of(drained.air, world);

	ctx.expect(fallen.convective >= gse::weather::mass_per_area{});
	ctx.expect(fallen.convective < raining * 1e-9);
	ctx.expect(fallen.rain >= gse::weather::mass_per_area{});
	ctx.expect_near(after.water, before.water, kilograms(1e-9) / square_meters(1.0));
	for (std::size_t layer = 0; layer < 40; ++layer) {
		ctx.expect_eq(drained.air.vapour[layer], vapour[layer]);
	}
}

auto gse::tests::weather_column::arriving_ice_lies_on_soil_and_chills_the_sea(test::context& ctx) -> void {
	const gse::weather::model_constants constants{};
	const gse::weather::mass_per_area snowfall = kilograms(3.0) / square_meters(1.0);
	const gse::weather::energy_per_area melting = gse::weather::latent_heat_of_fusion() * snowfall;
	const gse::weather::ground_precipitation fallen{ .snow = snowfall };

	gse::weather::ground_state soil = gse::weather::soil_ground{};
	gse::weather::set_ground_temperature(soil, celsius(4.0));
	gse::weather::ground_state sea = gse::weather::open_water_ground{
		.temperature = celsius(4.0),
		.depth = meters(50.0),
	};
	for (gse::weather::ground_state* ground : { &soil, &sea }) {
		const gse::weather::energy_per_area before = gse::weather::ground_heat(*ground, constants);
		const gse::weather::mass_per_area held = gse::weather::ground_water(*ground);
		const gse::weather::mass_per_area runoff = gse::weather::receive_precipitation(
			*ground,
			fallen,
			constants,
			column_step()
		);
		ctx.expect_near(
			(before - gse::weather::ground_heat(*ground, constants)) / melting,
			1.0,
			1e-9
		);
		ctx.expect_near(
			gse::weather::ground_water(*ground) - held + runoff,
			snowfall,
			kilograms(1e-12) / square_meters(1.0)
		);
	}

	const std::optional<gse::weather::snowpack> lying = gse::weather::snow_of(soil);
	ctx.expect(lying.has_value());
	if (lying) {
		ctx.expect_eq(lying->water, snowfall);
		ctx.expect_eq(gse::weather::frozen_of(*lying), snowfall);
		ctx.expect_eq(
			gse::weather::temperature_of(*lying, constants.snow),
			gse::weather::melting_point()
		);
	}
	ctx.expect_eq(std::get<gse::weather::soil_ground>(soil).temperature.front(), celsius(4.0));
	ctx.expect(std::get<gse::weather::open_water_ground>(sea).temperature < celsius(4.0));
	ctx.expect(!gse::weather::snow_of(sea).has_value());
}

auto gse::tests::weather_column::mixing_turns_the_motion_it_removes_into_heat(test::context& ctx) -> void {
	const gse::weather::column_world world = earth_world();
	const gse::weather::model_constants constants{};
	const time_t<double> step = column_step();
	gse::weather::column standing = standing_column(40, world, resting_state(world), constants);
	standing.base.ground = gse::weather::open_water_ground{
		.temperature = kelvins(288.15),
		.depth = meters(50.0),
	};
	standing.air.wind[5] = gse::weather::wind_vector(
		meters_per_second(20.0),
		meters_per_second(-6.0)
	);

	const auto motion = [&] {
		gse::weather::energy_per_area held;
		for (std::size_t layer = 0; layer < standing.air.wind.size(); ++layer) {
			const gse::weather::wind_vector& wind = standing.air.wind[layer];
			held += gse::weather::layer_mass(standing.air, world, layer) * (wind.x() * wind.x() + wind.y() * wind.y()) * 0.5;
		}
		return held;
	};
	const gse::weather::energy_per_area moving = motion();
	const gse::weather::surface_exchange carried = gse::weather::mix(
		standing,
		world,
		constants,
		netting(standing, constants, watts_per_square_meter(0.0)),
		step
	);
	const gse::weather::energy_per_area lost = moving - motion();

	ctx.expect(lost > gse::weather::energy_per_area{});
	ctx.expect(carried.dissipation > watts_per_square_meter(0.0));
	ctx.expect_near(carried.dissipation * step / lost, 1.0, 1e-9);
}

auto gse::tests::weather_column::mixing_conserves_what_it_carries(test::context& ctx) -> void {
	const gse::weather::column_world world = earth_world();
	const gse::weather::model_constants constants{};
	const time_t<double> step = column_step();
	gse::weather::column standing = standing_column(40, world, resting_state(world), constants);

	gse::weather::set_skins(standing.base, standing.base.bare_skin + kelvins(6.0));
	standing.air.cloud_water[3] = 2.0e-4;
	const gse::weather::air_content before = gse::weather::content_of(standing.air, world);

	const gse::weather::surface_exchange carried = gse::weather::mix(
		standing,
		world,
		constants,
		netting(standing, constants, watts_per_square_meter(150.0)),
		step
	);
	const gse::weather::air_content after = gse::weather::content_of(standing.air, world);

	const gse::weather::energy_per_area gained = (carried.sensible + carried.latent + carried.dissipation) * step;
	const gse::weather::mass_per_area moistened = carried.evaporation * step;
	ctx.expect(carried.sensible > watts_per_square_meter(0.0));
	ctx.expect(carried.evaporation > gse::weather::mass_flux{});
	ctx.expect_near((after.energy - before.energy) / gained, 1.0, 1e-6);
	ctx.expect_near((after.water - before.water) / moistened, 1.0, 1e-6);
	ctx.expect_near(
		carried.latent,
		gse::weather::latent_heat_of_vaporisation() * carried.evaporation,
		watts_per_square_meter(1e-9)
	);
	ctx.expect(std::ranges::all_of(
		standing.air.cloud_water,
		[](const double held) {
			return held >= 0.0;
		}
	));
}

auto gse::tests::weather_column::mixing_brings_unstable_air_to_the_adiabat(test::context& ctx) -> void {
	const gse::weather::column_world world = earth_world();
	const gse::weather::model_constants constants{};
	const time_t<double> step = column_step();
	gse::weather::column standing = standing_column(40, world, resting_state(world), constants);

	for (std::size_t layer = 0; layer < 3; ++layer) {
		standing.air.temperature[layer] += kelvins(5.0);
	}
	gse::weather::open_water_ground sea{
		.temperature = standing.air.temperature[0],
		.depth = meters(50.0),
	};
	standing.base.ground = sea;
	gse::weather::set_skins(standing.base, sea.temperature);

	for (int repeat = 0; repeat < 12; ++repeat) {
		gse::weather::measure_layers(standing, world);
		gse::weather::mix(
			standing,
			world,
			constants,
			netting(standing, constants, watts_per_square_meter(0.0)),
			step
		);
	}

	const gse::weather::specific_energy slack = world.air.specific_heat * kelvins(0.5);
	for (std::size_t layer = 0; layer < 5; ++layer) {
		ctx.expect(
			standing.work.static_energy[layer + 1] - standing.work.static_energy[layer] > -slack
		);
	}
}

auto gse::tests::weather_column::radiation_heats_by_what_it_keeps(test::context& ctx) -> void {
	const gse::weather::column_world world = earth_world();
	const gse::weather::model_constants constants{};
	const time_t<double> step = column_step();
	gse::weather::column standing = standing_column(40, world, resting_state(world), constants);
	standing.air.cloud_water[12] = 3.0e-4;
	standing.air.cloud_ice[20] = 1.0e-4;
	standing.air.cloud_fraction[12] = 0.6;
	standing.air.cloud_fraction[20] = 0.3;

	const std::array lights{
		gse::weather::star_light{
			.zenith_cosine = 0.6,
			.normal_irradiance = watts_per_square_meter(1361.0),
		},
	};
	const gse::weather::air_content before = gse::weather::content_of(standing.air, world);
	const gse::weather::radiative_exchange lit = gse::weather::radiate(
		standing,
		world,
		lights,
		constants,
		hours(0.0),
		step
	);
	const gse::weather::air_content after = gse::weather::content_of(standing.air, world);

	const irradiance_t<double> kept = (lit.sunlight_in - lit.sunlight_out - lit.longwave_out) - (lit.surface_sunlight + lit.surface_longwave_down - lit.surface_longwave_up);
	ctx.expect_near((after.energy - before.energy) / (kept * step), 1.0, 1e-9);
	ctx.expect_near(lit.sunlight_in, watts_per_square_meter(816.6), watts_per_square_meter(1e-9));
	ctx.expect(lit.sunlight_out > watts_per_square_meter(0.0));
	ctx.expect(lit.sunlight_out < lit.sunlight_in);
	ctx.expect(lit.surface_sunlight < lit.sunlight_in - lit.sunlight_out);
	ctx.expect(lit.longwave_out < lit.surface_longwave_up);
	ctx.expect(lit.surface_longwave_down > watts_per_square_meter(200.0));
	ctx.expect_near(
		lit.surface_longwave_up,
		gse::weather::stefan_boltzmann() * standing.base.bare_skin * standing.base.bare_skin * standing.base.bare_skin * standing.base.bare_skin,
		watts_per_square_meter(1e-9)
	);

	gse::weather::column dark = standing_column(40, world, resting_state(world), constants);
	const gse::weather::radiative_exchange night = gse::weather::radiate(
		dark,
		world,
		{},
		constants,
		hours(0.0),
		step
	);
	ctx.expect_eq(night.sunlight_in, watts_per_square_meter(0.0));
	ctx.expect(night.longwave_out > watts_per_square_meter(150.0));
	ctx.expect(night.longwave_out < watts_per_square_meter(350.0));
}

auto gse::tests::weather_column::skin_balance_sums_to_zero(test::context& ctx) -> void {
	const gse::weather::column_world world = earth_world();
	const double share = gse::weather::vapour_share(world.air);
	const temperature_t<double> skin = celsius(20.0);
	const pressure_t<double> surface_pressure = hectopascals(1000.0);

	gse::weather::skin_inputs inputs{
		.absorbed = watts_per_square_meter(420.0),
		.skin = skin,
		.emission_slope = gse::weather::emission_slope(skin),
		.heat_exchange = kilograms(0.02) / square_meters(1.0) / seconds(1.0),
		.vapour_exchange = kilograms(0.02) / square_meters(1.0) / seconds(1.0),
		.supplies = {
			{ .share = 0.6 },
		},
		.latent_heat = gse::weather::latent_heat_of_vaporisation(),
		.air_energy = world.air.specific_heat * celsius(17.0) + world.gravity * meters(12.0),
		.air_vapour = gse::weather::saturation_specific_humidity(celsius(17.0), surface_pressure, share) * 0.5,
		.air_capacity = kilograms(30.0) / square_meters(1.0),
		.ground = {
			.anchor = celsius(19.0),
			.conductance = watts_per_square_meter(40.0) / kelvins(1.0),
		},
		.surface_pressure = surface_pressure,
		.air = world.air,
		.step = column_step(),
	};

	const gse::weather::skin_balance moist = gse::weather::balance_skin(inputs);
	ctx.expect_near(
		moist.emitted + moist.sensible + moist.latent + moist.ground,
		inputs.absorbed,
		watts_per_square_meter(1e-9)
	);
	ctx.expect_near(
		moist.emitted,
		inputs.emission_slope * (moist.skin - skin),
		watts_per_square_meter(1e-9)
	);
	ctx.expect(moist.emitted > watts_per_square_meter(0.0));
	ctx.expect(moist.evaporation > gse::weather::mass_flux{});
	ctx.expect(moist.skin > skin);
	ctx.expect_near(
		moist.latent,
		gse::weather::latent_heat_of_vaporisation() * moist.evaporation,
		watts_per_square_meter(1e-9)
	);

	inputs.supplies.clear();
	const gse::weather::skin_balance dry = gse::weather::balance_skin(inputs);
	ctx.expect_eq(dry.evaporation, gse::weather::mass_flux{});
	ctx.expect_near(
		dry.emitted + dry.sensible + dry.ground,
		inputs.absorbed,
		watts_per_square_meter(1e-9)
	);
	ctx.expect(dry.skin > moist.skin);

	inputs.absorbed = watts_per_square_meter(-150.0);
	inputs.air_energy = world.air.specific_heat * celsius(25.0) + world.gravity * meters(12.0);
	inputs.air_vapour = gse::weather::saturation_specific_humidity(celsius(25.0), surface_pressure, share) * 0.95;
	inputs.ground.anchor = celsius(15.0);
	const gse::weather::skin_balance dewy = gse::weather::balance_skin(inputs);
	ctx.expect(dewy.skin < celsius(25.0));
	ctx.expect(dewy.evaporation < gse::weather::mass_flux{});
	ctx.expect_near(
		dewy.emitted + dewy.sensible + dewy.latent + dewy.ground,
		inputs.absorbed,
		watts_per_square_meter(1e-9)
	);
}

auto gse::tests::weather_column::wet_surface_gives_no_more_than_it_holds(test::context& ctx) -> void {
	const gse::weather::column_world world = earth_world();
	const gse::weather::model_constants constants{};
	const gse::weather::mass_per_area water_slack = kilograms(1e-12) / square_meters(1.0);
	gse::weather::ground_state ground = covered_soil(celsius(30.0), std::nullopt);
	gse::weather::soil_ground& soil = std::get<gse::weather::soil_ground>(ground);
	soil.water = {};
	soil.surface.liquid = constants.soil.reservoir;

	gse::weather::skin_inputs inputs = surface_inputs(
		world,
		watts_per_square_meter(700.0),
		celsius(30.0),
		celsius(28.0)
	);
	inputs.air_vapour = gse::weather::saturation_specific_humidity(celsius(28.0), inputs.surface_pressure, gse::weather::vapour_share(world.air)) * 0.5;
	inputs.air_capacity = kilograms(300.0) / square_meters(1.0);
	inputs.step = seconds(1800.0);
	inputs.supplies = bare_supplies(ground, inputs, watts_per_square_meter(700.0), constants);

	gse::weather::skin_inputs unbounded = inputs;
	for (gse::weather::water_supply& supply : unbounded.supplies) {
		supply.held.reset();
	}
	const gse::weather::skin_balance drained = gse::weather::balance_skin(unbounded);
	ctx.expect(drained.evaporation * inputs.step > constants.soil.reservoir);

	const gse::weather::skin_balance held = gse::weather::balance_skin(inputs);
	ctx.expect_near(held.evaporation * inputs.step, constants.soil.reservoir, water_slack);
	ctx.expect_near(
		held.emitted + held.sensible + held.latent + held.ground,
		inputs.absorbed,
		watts_per_square_meter(1e-9)
	);
	ctx.expect_near(
		held.latent,
		gse::weather::latent_heat_of_vaporisation() * held.evaporation,
		watts_per_square_meter(1e-9)
	);
	ctx.expect(held.skin > drained.skin);
	if (!ctx.expect(held.drawn.size() == gse::weather::water_sources)) {
		return;
	}

	const gse::weather::mass_per_area water_before = gse::weather::ground_water(ground);
	gse::weather::settle_deposit(
		soil,
		{
			.store = held.drawn[0] * inputs.step,
			.transpired = held.drawn[1] * inputs.step,
			.soil = held.drawn[2] * inputs.step,
		},
		held.skin,
		constants
	);
	ctx.expect(soil.surface.liquid > -water_slack);
	ctx.expect(std::ranges::all_of(
		soil.water,
		[&](const gse::weather::mass_per_area water) {
			return water > -water_slack;
		}
	));
	ctx.expect_near(
		water_before - gse::weather::ground_water(ground),
		held.evaporation * inputs.step,
		water_slack
	);
}

auto gse::tests::weather_column::drying_soil_gives_no_more_than_it_holds(test::context& ctx) -> void {
	const gse::weather::column_world world = earth_world();
	const gse::weather::mass_per_area water_slack = kilograms(1e-12) / square_meters(1.0);
	const gse::weather::mass_per_area in_soil = kilograms(0.05) / square_meters(1.0);
	const gse::weather::mass_per_area on_surface = kilograms(0.02) / square_meters(1.0);

	gse::weather::skin_inputs inputs = surface_inputs(
		world,
		watts_per_square_meter(700.0),
		celsius(30.0),
		celsius(28.0)
	);
	inputs.air_vapour = gse::weather::saturation_specific_humidity(celsius(28.0), inputs.surface_pressure, gse::weather::vapour_share(world.air)) * 0.5;
	inputs.air_capacity = kilograms(300.0) / square_meters(1.0);
	inputs.step = seconds(1800.0);
	inputs.supplies = {
		{ .share = 1.0, .held = in_soil },
	};

	gse::weather::skin_inputs unbounded = inputs;
	unbounded.supplies.front().held.reset();
	const gse::weather::skin_balance drained = gse::weather::balance_skin(unbounded);
	ctx.expect(drained.evaporation * inputs.step > in_soil);

	const gse::weather::skin_balance held = gse::weather::balance_skin(inputs);
	ctx.expect_near(held.evaporation * inputs.step, in_soil, water_slack);
	ctx.expect_near(
		held.emitted + held.sensible + held.latent + held.ground,
		inputs.absorbed,
		watts_per_square_meter(1e-9)
	);
	ctx.expect(held.skin > drained.skin);

	inputs.supplies = {
		{ .share = 0.5, .held = on_surface },
		{ .share = 0.3, .held = in_soil },
		{ .share = 0.2 },
	};
	unbounded = inputs;
	for (gse::weather::water_supply& supply : unbounded.supplies) {
		supply.held.reset();
	}
	const gse::weather::skin_balance all_drained = gse::weather::balance_skin(unbounded);
	ctx.expect(all_drained.evaporation * inputs.step * 0.3 > in_soil);

	const gse::weather::skin_balance all_held = gse::weather::balance_skin(inputs);
	ctx.expect_near(
		all_held.emitted + all_held.sensible + all_held.latent + all_held.ground,
		inputs.absorbed,
		watts_per_square_meter(1e-9)
	);
	if (!ctx.expect(all_held.drawn.size() == 3)) {
		return;
	}
	ctx.expect_near(all_held.drawn[0] * inputs.step, on_surface, water_slack);
	ctx.expect_near(all_held.drawn[1] * inputs.step, in_soil, water_slack);
	ctx.expect(all_held.drawn[2] > gse::weather::mass_flux{});
	ctx.expect_near(
		(all_held.drawn[0] + all_held.drawn[1] + all_held.drawn[2]) * inputs.step,
		all_held.evaporation * inputs.step,
		water_slack
	);
}

auto gse::tests::weather_column::roots_follow_the_zeng_profile_on_the_source_layers(test::context& ctx) -> void {
	const std::array<length_t<double>, 4> thickness{ meters(0.07), meters(0.21), meters(0.72), meters(1.89) };
	const std::array<double, 4> table{ 0.24, 0.41, 0.31, 0.04 };
	const auto shares_for = [&](const gse::weather::vegetation_constants& vegetation) {
		std::array<double, 4> shares;
		gse::weather::root_shares(thickness, vegetation, shares);
		return shares;
	};
	const auto off_by = [&](const std::array<double, 4>& shares) {
		return std::ranges::max(std::views::zip_transform(
			[](const double share, const double listed) {
				return std::abs(share - listed);
			},
			shares,
			table
		));
	};

	const std::array<double, 4> crops = shares_for(gse::weather::vegetation_constants{});
	ctx.expect(off_by(crops) < 0.01);
	ctx.expect_near(std::ranges::fold_left(crops, 0.0, std::plus{}), 1.0, 1e-12);

	gse::weather::vegetation_constants tundra{};
	tundra.root_decay_fast = 8.992 / meters(1.0);
	tundra.root_decay_slow = 8.992 / meters(1.0);
	ctx.expect(off_by(shares_for(tundra)) > 0.01);
}

auto gse::tests::weather_column::canopy_takes_its_resistance_in_series_with_the_air(test::context& ctx) -> void {
	const gse::weather::model_constants constants{};
	const gse::weather::vegetation_constants& vegetation = constants.vegetation;
	const gse::weather::mass_flux exchange = kilograms(0.02) / square_meters(1.0) / seconds(1.0);
	const gse::weather::mass_flux slack = kilograms(1e-15) / square_meters(1.0) / seconds(1.0);
	const density_t<double> density = surface_density();
	const gse::weather::surface_resistance canopy = vegetation.least_resistance / vegetation.leaf_area;
	const gse::weather::surface_resistance aerodynamic = density / exchange;
	const gse::weather::surface_wetness wetness{
		{
			.source = gse::weather::water_source::canopy,
			.cover = 1.0,
			.ease = 1.0,
			.least = canopy,
		},
		{ .source = gse::weather::water_source::store, .cover = 1.0 },
	};

	const gse::weather::water_supplies bright = gse::weather::supplies_of(
		wetness,
		exchange,
		density,
		watts_per_square_meter(2000.0),
		vegetation
	);
	ctx.expect_near(exchange * bright[0].share, density / (aerodynamic + canopy), slack);
	ctx.expect_eq(bright[1].share, 1.0);

	const gse::weather::water_supplies dark = gse::weather::supplies_of(
		wetness,
		exchange,
		density,
		watts_per_square_meter(0.0),
		vegetation
	);
	const double dark_ease = vegetation.dark_ease / vegetation.light_saturation;
	ctx.expect_near(exchange * dark[0].share, density / (aerodynamic + canopy / dark_ease), slack);
	ctx.expect(dark[0].share < bright[0].share);
	ctx.expect(gse::weather::share_of(dark) < gse::weather::share_of(bright));

	const gse::weather::column_world world = earth_world();
	for (const gse::weather::water_supplies& supplies : { bright, dark }) {
		gse::weather::skin_inputs inputs = surface_inputs(
			world,
			watts_per_square_meter(500.0),
			celsius(25.0),
			celsius(22.0)
		);
		inputs.air_vapour = gse::weather::saturation_specific_humidity(celsius(22.0), inputs.surface_pressure, gse::weather::vapour_share(world.air)) * 0.5;
		inputs.vapour_exchange = exchange;
		inputs.supplies = supplies;
		const gse::weather::skin_balance parted = gse::weather::balance_skin(inputs);
		inputs.supplies = { { .share = gse::weather::share_of(supplies) } };
		const gse::weather::skin_balance whole = gse::weather::balance_skin(inputs);
		ctx.expect_eq(parted.evaporation, whole.evaporation);
	}

	ctx.expect_near(
		gse::weather::interception_capacity(constants),
		kilograms(0.56) / square_meters(1.0),
		kilograms(1e-12) / square_meters(1.0)
	);
}

auto gse::tests::weather_column::soil_stress_runs_from_wilting_point_to_field_capacity(test::context& ctx) -> void {
	const gse::weather::model_constants constants{};
	const gse::weather::soil_constants& soil = constants.soil;
	const double started = soil.wilting_point + soil.starting_wetness * (soil.field_capacity - soil.wilting_point);
	const auto at_moisture = [&](const double moisture, const temperature_t<double> temperature) {
		gse::weather::soil_ground ground = gse::weather::starting_soil(soil);
		for (gse::weather::mass_per_area& water : ground.water) {
			water *= moisture / started;
		}
		ground.temperature.fill(temperature);
		return ground;
	};

	ctx.expect_near(
		gse::weather::soil_wetness_of(at_moisture(soil.wilting_point, celsius(15.0)), constants),
		0.0,
		1e-12
	);
	ctx.expect_near(
		gse::weather::soil_wetness_of(at_moisture(soil.field_capacity, celsius(15.0)), constants),
		1.0,
		1e-12
	);
	ctx.expect_near(
		gse::weather::soil_wetness_of(
			at_moisture(0.5 * (soil.wilting_point + soil.field_capacity), celsius(15.0)),
			constants
		),
		0.5,
		1e-12
	);
	ctx.expect_near(
		gse::weather::soil_wetness_of(at_moisture(soil.field_capacity, celsius(-10.0)), constants),
		0.0,
		1e-12
	);

	const gse::weather::surface_wetness wilted = gse::weather::surface_wetness_of(
		at_moisture(soil.wilting_point, celsius(15.0)),
		gse::weather::tile_kind::bare,
		constants
	);
	for (const gse::weather::water_part& part : wilted) {
		if (part.source != gse::weather::water_source::store) {
			ctx.expect_near(part.ease, 0.0, 1e-12);
			ctx.expect(part.held && *part.held <= kilograms(1e-12) / square_meters(1.0));
		}
	}
}

auto gse::tests::weather_column::soil_water_moves_down_without_losing_any(test::context& ctx) -> void {
	const gse::weather::model_constants constants{};
	const gse::weather::mass_per_area slack = kilograms(1e-9) / square_meters(1.0);
	const time_t<double> step = column_step();
	gse::weather::soil_ground soil = std::get<gse::weather::soil_ground>(
		covered_soil(celsius(15.0), std::nullopt)
	);
	const std::array<gse::weather::mass_per_area, gse::weather::soil_layers> opened = soil.water;

	const gse::weather::mass_per_area rain = kilograms(3.0) / square_meters(1.0);
	const gse::weather::mass_per_area runoff = gse::weather::settle_water(
		soil,
		rain,
		constants,
		step
	);
	ctx.expect(runoff >= gse::weather::mass_per_area{});
	ctx.expect_near(
		gse::weather::soil_water_of(soil) - std::ranges::fold_left(opened, gse::weather::mass_per_area{}, std::plus{}) + runoff,
		rain,
		slack
	);
	ctx.expect(soil.water[0] > opened[0]);
	ctx.expect(soil.water[1] > opened[1]);

	for (int settling = 0; settling < 48; ++settling) {
		const gse::weather::mass_per_area held = gse::weather::soil_water_of(soil);
		const gse::weather::mass_per_area drained = gse::weather::settle_water(
			soil,
			{},
			constants,
			step
		);
		ctx.expect(drained >= gse::weather::mass_per_area{});
		ctx.expect_near(held - gse::weather::soil_water_of(soil), drained, slack);
	}
	ctx.expect(std::ranges::all_of(
		soil.water,
		[](const gse::weather::mass_per_area water) {
			return water > gse::weather::mass_per_area{};
		}
	));

	const gse::weather::mass_per_area deluge = kilograms(1000.0) / square_meters(1.0);
	ctx.expect(gse::weather::settle_water(soil, deluge, constants, step) > deluge * 0.5);

	gse::weather::soil_ground dry{};
	dry.temperature.fill(celsius(15.0));
	ctx.expect_eq(
		gse::weather::settle_water(dry, {}, constants, step),
		gse::weather::mass_per_area{}
	);
	ctx.expect_eq(gse::weather::soil_water_of(dry), gse::weather::mass_per_area{});
}

auto gse::tests::weather_column::roots_draw_no_layer_below_wilting(test::context& ctx) -> void {
	const gse::weather::model_constants constants{};
	const gse::weather::soil_constants& rules = constants.soil;
	const gse::weather::mass_per_area slack = kilograms(1e-12) / square_meters(1.0);
	const double started = rules.wilting_point + rules.starting_wetness * (rules.field_capacity - rules.wilting_point);
	gse::weather::soil_ground soil = std::get<gse::weather::soil_ground>(
		covered_soil(celsius(20.0), std::nullopt)
	);
	std::array<gse::weather::mass_per_area, gse::weather::soil_layers> least;
	for (std::size_t layer = 0; layer < gse::weather::soil_layers; ++layer) {
		const gse::weather::mass_per_area wilted = soil.water[layer] * (rules.wilting_point / started);
		soil.water[layer] = wilted * (layer == 1 ? 1.01 : layer == 3 ? 1.3 : 0.9);
		least[layer] = std::min(wilted, soil.water[layer]);
	}

	const gse::weather::surface_wetness wetness = gse::weather::surface_wetness_of(
		soil,
		gse::weather::tile_kind::bare,
		constants
	);
	const auto canopy = std::ranges::find(
		wetness,
		gse::weather::water_source::canopy,
		&gse::weather::water_part::source
	);
	if (!ctx.expect(canopy != wetness.end() && canopy->held.has_value())) {
		return;
	}
	const gse::weather::mass_per_area supply = *canopy->held;
	ctx.expect(supply > gse::weather::mass_per_area{});

	const auto drawn_down = [&](const gse::weather::mass_per_area transpired) {
		gse::weather::soil_ground drawn = soil;
		gse::weather::settle_deposit(drawn, { .transpired = transpired }, celsius(20.0), constants);
		return std::ranges::min(std::views::zip_transform(
			[](const gse::weather::mass_per_area water, const gse::weather::mass_per_area floor) {
				return water - floor;
			},
			drawn.water,
			least
		));
	};
	ctx.expect(drawn_down(supply) > -slack);
	ctx.expect(drawn_down(supply) < slack);
	ctx.expect(drawn_down(supply * 1.5) < -slack);

	gse::weather::soil_ground wet = std::get<gse::weather::soil_ground>(
		covered_soil(celsius(20.0), std::nullopt)
	);
	const gse::weather::mass_per_area top_wilted = wet.water.front() * (rules.wilting_point / started);
	const gse::weather::surface_wetness both = gse::weather::surface_wetness_of(
		wet,
		gse::weather::tile_kind::bare,
		constants
	);
	const auto held_by = [&](const gse::weather::water_source source) {
		return *std::ranges::find(both, source, &gse::weather::water_part::source)->held;
	};
	const gse::weather::mass_per_area bare_held = held_by(gse::weather::water_source::soil);
	ctx.expect(bare_held > gse::weather::mass_per_area{});
	gse::weather::settle_deposit(
		wet,
		{ .transpired = held_by(gse::weather::water_source::canopy), .soil = bare_held },
		celsius(20.0),
		constants
	);
	ctx.expect(wet.water.front() - top_wilted > -slack);
}

auto gse::tests::weather_column::roots_draw_before_the_store_ice_cools_the_top_layer(test::context& ctx) -> void {
	const gse::weather::model_constants constants{};
	const gse::weather::soil_constants& rules = constants.soil;
	const gse::weather::mass_per_area slack = kilograms(1e-12) / square_meters(1.0);
	const double started = rules.wilting_point + rules.starting_wetness * (rules.field_capacity - rules.wilting_point);
	gse::weather::soil_ground soil = std::get<gse::weather::soil_ground>(
		covered_soil(gse::weather::melting_point() + rules.thawed_above, std::nullopt)
	);
	for (std::size_t layer = 1; layer < gse::weather::soil_layers; ++layer) {
		soil.water[layer] *= 0.9 * rules.wilting_point / started;
	}
	soil.water.front() *= 0.3 / started;
	soil.surface.ice = kilograms(0.3) / square_meters(1.0);

	const gse::weather::surface_wetness wetness = gse::weather::surface_wetness_of(
		soil,
		gse::weather::tile_kind::bare,
		constants
	);
	const auto canopy = std::ranges::find(
		wetness,
		gse::weather::water_source::canopy,
		&gse::weather::water_part::source
	);
	if (!ctx.expect(canopy != wetness.end() && canopy->held && *canopy->held > gse::weather::mass_per_area{})) {
		return;
	}
	const gse::weather::mass_per_area transpired = *canopy->held;
	const gse::weather::mass_per_area before = gse::weather::ground_water(soil);
	gse::weather::settle_deposit(
		soil,
		{ .store = soil.surface.ice, .transpired = transpired },
		celsius(-1.0),
		constants
	);
	ctx.expect(soil.temperature.front() < gse::weather::melting_point() + rules.thawed_above);
	ctx.expect(std::ranges::all_of(
		soil.water,
		[&](const gse::weather::mass_per_area water) {
			return isfinite(water) && water > -slack;
		}
	));
	ctx.expect_near(
		before - gse::weather::ground_water(soil),
		kilograms(0.3) / square_meters(1.0) + transpired,
		slack
	);
}

auto gse::tests::weather_column::potential_evaporation_is_what_a_wet_surface_gives(test::context& ctx) -> void {
	const gse::weather::column_world world = earth_world();
	const gse::weather::model_constants constants{};
	const gse::weather::ground_state ground = covered_soil(celsius(25.0), std::nullopt);

	gse::weather::skin_inputs inputs = surface_inputs(
		world,
		watts_per_square_meter(600.0),
		celsius(25.0),
		celsius(22.0)
	);
	inputs.air_vapour = gse::weather::saturation_specific_humidity(celsius(22.0), inputs.surface_pressure, gse::weather::vapour_share(world.air)) * 0.5;
	inputs.supplies = bare_supplies(ground, inputs, watts_per_square_meter(600.0), constants);
	const gse::weather::skin_balance drying = gse::weather::balance_skin(inputs);

	gse::weather::skin_inputs soaked = inputs;
	soaked.supplies = {
		{ .share = 1.0 },
	};
	const gse::weather::skin_balance wet = gse::weather::balance_skin(soaked);

	ctx.expect(drying.evaporation > gse::weather::mass_flux{});
	ctx.expect(drying.potential > drying.evaporation);
	ctx.expect_eq(drying.potential, wet.evaporation);
	ctx.expect_eq(wet.potential, wet.evaporation);
}

auto gse::tests::weather_column::evaporation_split_adds_up_to_what_each_store_lost(test::context& ctx) -> void {
	const gse::weather::column_world world = earth_world();
	const gse::weather::model_constants constants{};
	const gse::weather::mass_per_area water_slack = kilograms(1e-12) / square_meters(1.0);

	gse::weather::ground_state ground = covered_soil(
		celsius(4.0),
		cold_pack(kilograms(2.0) / square_meters(1.0), celsius(-1.0), constants)
	);
	std::get<gse::weather::soil_ground>(ground).surface.liquid = kilograms(0.002) / square_meters(1.0);
	const double snowed = gse::weather::snow_cover_of(ground, constants.snow);
	ctx.expect(snowed > 0.0 && snowed < 1.0);

	gse::weather::skin_inputs inputs = surface_inputs(
		world,
		watts_per_square_meter(300.0),
		celsius(2.0),
		celsius(-2.0)
	);
	inputs.air_vapour = gse::weather::saturation_specific_humidity_over_ice(celsius(-2.0), inputs.surface_pressure, gse::weather::vapour_share(world.air)) * 0.3;

	const gse::weather::soil_ground before = std::get<gse::weather::soil_ground>(ground);
	const gse::weather::surface_balance balance = balance_alone(ground, inputs, constants);
	const gse::weather::soil_ground& after = std::get<gse::weather::soil_ground>(ground);
	const gse::weather::evaporated_from& drawn = balance.drawn;

	ctx.expect(drawn.store > gse::weather::mass_per_area{});
	ctx.expect(drawn.transpired > gse::weather::mass_per_area{});
	ctx.expect(drawn.soil > gse::weather::mass_per_area{});
	ctx.expect(drawn.snow > gse::weather::mass_per_area{});
	ctx.expect_near(
		drawn.store + drawn.transpired + drawn.soil + drawn.snow,
		balance.cell.evaporation * inputs.step,
		water_slack
	);
	ctx.expect_near(
		gse::weather::soil_water_of(before) - gse::weather::soil_water_of(after),
		drawn.transpired + drawn.soil,
		water_slack
	);
	ctx.expect_near(
		before.surface.liquid + before.surface.ice - after.surface.liquid - after.surface.ice,
		drawn.store,
		water_slack
	);
	ctx.expect_near(before.snow->water - after.snow->water, drawn.snow, water_slack);
}

auto gse::tests::weather_column::newly_frozen_skin_takes_its_fluxes_at_melting(test::context& ctx) -> void {
	const gse::weather::column_world world = earth_world();
	const double share = gse::weather::vapour_share(world.air);
	const pressure_t<double> surface_pressure = hectopascals(1000.0);
	const double saturated_at_melting = gse::weather::saturation_specific_humidity_over_ice(
		gse::weather::melting_point(),
		surface_pressure,
		share
	);

	gse::weather::skin_inputs inputs{
		.absorbed = watts_per_square_meter(250.0),
		.skin = celsius(26.0),
		.emission_slope = gse::weather::emission_slope(celsius(26.0)),
		.heat_exchange = kilograms(0.02) / square_meters(1.0) / seconds(1.0),
		.vapour_exchange = kilograms(0.02) / square_meters(1.0) / seconds(1.0),
		.supplies = {
			{ .share = 1.0 },
		},
		.surface = gse::weather::skin_surface::frozen,
		.latent_heat = gse::weather::latent_heat_of_vaporisation(),
		.air_energy = world.air.specific_heat * celsius(-0.5) + world.gravity * meters(12.0),
		.air_vapour = saturated_at_melting * 0.9,
		.air_capacity = kilograms(30.0) / square_meters(1.0),
		.ground = {
			.anchor = gse::weather::melting_point(),
			.conductance = watts_per_square_meter(20.0) / kelvins(1.0),
		},
		.surface_pressure = surface_pressure,
		.air = world.air,
		.step = minutes(30.0),
	};

	const gse::weather::skin_balance warm_start = gse::weather::balance_skin(inputs);
	ctx.expect_eq(warm_start.skin, gse::weather::melting_point());
	ctx.expect(warm_start.evaporation > gse::weather::mass_flux{});
	ctx.expect_near(
		warm_start.emitted + warm_start.sensible + warm_start.latent + warm_start.ground,
		inputs.absorbed,
		watts_per_square_meter(1e-9)
	);
	const auto emission = [](const temperature_t<double> temperature) {
		return gse::weather::emission_slope(temperature) * (temperature - kelvins(0.0)) / 4.0;
	};
	ctx.expect_near(
		warm_start.emitted,
		emission(gse::weather::melting_point()) - emission(celsius(26.0)),
		watts_per_square_meter(1e-9)
	);

	const double vapour_after = inputs.air_vapour + warm_start.evaporation * inputs.step / inputs.air_capacity;
	ctx.expect(vapour_after > inputs.air_vapour);
	ctx.expect(vapour_after <= saturated_at_melting);

	inputs.skin = gse::weather::melting_point();
	const gse::weather::skin_balance melting_start = gse::weather::balance_skin(inputs);
	ctx.expect_eq(warm_start.evaporation, melting_start.evaporation);
	ctx.expect_eq(warm_start.sensible, melting_start.sensible);
}

auto gse::tests::weather_column::ground_keeps_the_heat_it_is_given(test::context& ctx) -> void {
	const gse::weather::model_constants constants{};
	const time_t<double> step = column_step();
	const irradiance_t<double> flux = watts_per_square_meter(100.0);

	gse::weather::ground_state soil = gse::weather::soil_ground{};
	gse::weather::set_ground_temperature(soil, celsius(12.0));
	const gse::weather::ground_response response = gse::weather::respond(
		soil,
		gse::weather::tile_kind::bare,
		constants,
		step
	);
	ctx.expect_near(response.anchor, celsius(12.0), kelvins(1e-9));

	const gse::weather::energy_per_area before = gse::weather::ground_heat(soil, constants);
	gse::weather::heat_ground(soil, flux, constants, step);
	ctx.expect_near(
		(gse::weather::ground_heat(soil, constants) - before) / (flux * step),
		1.0,
		1e-7
	);

	const gse::weather::soil_ground& warmed = std::get<gse::weather::soil_ground>(soil);
	ctx.expect(warmed.temperature.front() > celsius(12.0));
	ctx.expect(std::ranges::adjacent_find(
		warmed.temperature,
		[](const temperature_t<double> shallower, const temperature_t<double> deeper) {
			return shallower < deeper;
		}
	) == warmed.temperature.end());

	gse::weather::ground_state sea = gse::weather::open_water_ground{
		.temperature = celsius(12.0),
		.depth = meters(50.0),
	};
	const gse::weather::energy_per_area sea_before = gse::weather::ground_heat(sea, constants);
	gse::weather::heat_ground(sea, flux, constants, step);
	ctx.expect_near(
		(gse::weather::ground_heat(sea, constants) - sea_before) / (flux * step),
		1.0,
		1e-7
	);
	ctx.expect_eq(gse::weather::ground_water(sea), gse::weather::mass_per_area{});
	ctx.expect_eq(bare_share(sea, constants), 1.0);
}

auto gse::tests::weather_column::dry_soil_gives_up_no_water(test::context& ctx) -> void {
	const gse::weather::column_world world = earth_world();
	const gse::weather::large_scale_state state = resting_state(world);
	const gse::weather::model_constants constants{};
	gse::weather::column standing = standing_column(40, world, state, constants);

	std::get<gse::weather::soil_ground>(standing.base.ground).water = {};
	gse::weather::open_interval(standing, world, constants);
	run_column(standing, world, state, constants, hours(6.0), hours(18.0));

	ctx.expect(
		standing.base.budget.evaporation <= gse::weather::total_of(
			standing.base.budget.precipitation
		)
	);
	ctx.expect(gse::weather::ground_water(standing.base.ground) >= gse::weather::mass_per_area{});
	ctx.expect(standing.base.budget.sensible > gse::weather::energy_per_area{});

	gse::weather::ground_state soaked = covered_soil(celsius(15.0), std::nullopt);
	const gse::weather::mass_per_area before = gse::weather::ground_water(soaked);
	const gse::weather::mass_per_area shower = kilograms(4.0) / square_meters(1.0);
	const gse::weather::mass_per_area runoff = gse::weather::receive_precipitation(
		soaked,
		{ .rain = shower },
		constants,
		column_step()
	);
	ctx.expect(runoff >= gse::weather::mass_per_area{});
	ctx.expect_near(
		gse::weather::ground_water(soaked) - before + runoff,
		shower,
		kilograms(1e-12) / square_meters(1.0)
	);
	ctx.expect_near(
		gse::weather::surface_water_of(soaked).liquid,
		gse::weather::interception_capacity(constants),
		kilograms(1e-12) / square_meters(1.0)
	);
}

auto gse::tests::weather_column::dry_soil_above_boiling_keeps_its_skin_near_where_it_was(test::context& ctx) -> void {
	const gse::weather::column_world world = earth_world();
	const gse::weather::model_constants constants{};
	const temperature_difference_t<double> overheat = kelvins(5.0);
	const temperature_difference_t<double> reach = kelvins(20.0);

	for (const pressure_t<double> surface_pressure : { hectopascals(1000.0), hectopascals(100.0) }) {
		const temperature_t<double> skin = gse::weather::boiling_point(surface_pressure) + overheat;
		gse::weather::ground_state soil = gse::weather::soil_ground{};
		gse::weather::set_ground_temperature(soil, skin);
		gse::weather::skin_inputs inputs = surface_inputs(
			world,
			watts_per_square_meter(500.0),
			skin,
			skin - kelvins(10.0)
		);
		inputs.surface_pressure = surface_pressure;
		inputs.air_vapour = 0.01;

		const gse::weather::energy_per_area before = gse::weather::ground_heat(soil, constants);
		const gse::weather::skin_balance balance = balance_alone(soil, inputs, constants).cell;
		ctx.expect(isfinite(balance.skin));
		ctx.expect(abs(balance.skin - skin) < reach);
		ctx.expect_eq(balance.evaporation, gse::weather::mass_flux{});
		ctx.expect_near(
			(gse::weather::ground_heat(soil, constants) - before) / (balance.ground * inputs.step),
			1.0,
			1e-7
		);
	}
}

auto gse::tests::weather_column::wet_skin_above_boiling_gives_up_no_more_than_it_holds(test::context& ctx) -> void {
	const gse::weather::column_world world = earth_world();
	const gse::weather::model_constants constants{};
	const pressure_t<double> surface_pressure = hectopascals(1000.0);
	const temperature_t<double> skin = gse::weather::boiling_point(surface_pressure) + kelvins(5.0);
	const gse::weather::mass_per_area held = constants.soil.reservoir * 0.1;

	gse::weather::soil_ground wetted{ .surface = { .liquid = held } };
	wetted.temperature.fill(skin);
	gse::weather::ground_state soil = wetted;
	gse::weather::skin_inputs inputs = surface_inputs(
		world,
		watts_per_square_meter(500.0),
		skin,
		skin - kelvins(10.0)
	);
	inputs.surface_pressure = surface_pressure;
	inputs.air_vapour = 0.01;

	const gse::weather::skin_balance balance = balance_alone(soil, inputs, constants).cell;
	ctx.expect(isfinite(balance.skin));
	ctx.expect(abs(balance.skin - skin) < kelvins(20.0));
	ctx.expect(balance.evaporation > gse::weather::mass_flux{});
	ctx.expect(balance.evaporation * inputs.step <= held * (1.0 + 1e-12));
}

auto gse::tests::weather_column::rain_into_air_past_boiling_cools_it_no_further_than_saturation(test::context& ctx) -> void {
	const gse::weather::column_world world = earth_world();
	const gse::weather::model_constants constants{};
	const double share = gse::weather::vapour_share(world.air);
	gse::weather::large_scale_state thin = resting_state(world);
	thin.surface_pressure = hectopascals(100.0);
	gse::weather::column c = standing_column(40, world, thin, constants);
	const pressure_t<double> pressure = gse::weather::layer_pressure(c.air, 0);
	const double opening_vapour = 0.17;
	c.air.temperature[0] = gse::weather::boiling_point(pressure) + kelvins(3.0);
	c.air.vapour[0] = opening_vapour;
	c.air.cloud_fraction[1] = 1.0;
	c.work.stratiform_rain[1] = c.work.mass[0];
	const gse::weather::air_content before = gse::weather::content_of(c.air, world);

	const gse::weather::ground_precipitation fallen = gse::weather::fall(
		c,
		world,
		constants,
		column_step()
	);
	const gse::weather::air_content after = gse::weather::content_of(c.air, world);
	ctx.expect(isfinite(c.air.temperature[0]));
	ctx.expect(c.air.vapour[0] > opening_vapour);
	ctx.expect(
		c.air.vapour[0] <= gse::weather::saturation_over_mixed_phase(c.air.temperature[0], pressure, share, constants.clouds.phases).humidity
	);
	ctx.expect_near(
		(after.water + gse::weather::total_of(fallen)) / (before.water + c.work.stratiform_rain[1]),
		1.0,
		1e-12
	);
}

auto gse::tests::weather_column::clear_layer_far_past_saturation_settles_below_boiling(test::context& ctx) -> void {
	const gse::weather::column_world world = earth_world();
	gse::weather::model_constants constants{};
	constants.clouds.erosion_rate = per_second(0.0);
	const double share = gse::weather::vapour_share(world.air);
	gse::weather::column c = standing_column(40, world, resting_state(world), constants);
	const std::size_t layer = layer_at_share(c, 0.05);
	const pressure_t<double> pressure = gse::weather::layer_pressure(c.air, layer);
	c.air.temperature[layer] = kelvins(240.0);
	c.air.vapour[layer] = 0.3;
	const gse::weather::air_content before = gse::weather::content_of(c.air, world);

	const gse::weather::mass_per_area reached = gse::weather::form_cloud(
		c,
		world,
		constants,
		column_step()
	);
	expect_cloud_stage_closes(ctx, before, c, world, reached);
	ctx.expect(c.air.temperature[layer] < gse::weather::boiling_point(pressure));
	ctx.expect_near(
		gse::weather::relative_humidity(
			c.air.vapour[layer],
			c.air.temperature[layer],
			pressure,
			share
		),
		1.0,
		1e-9
	);
	ctx.expect(c.work.stratiform_rain[layer] > gse::weather::mass_per_area{});
}

auto gse::tests::weather_column::cooling_condenses_no_more_than_its_own_heat_releases(test::context& ctx) -> void {
	const gse::weather::column_world world = earth_world();
	gse::weather::model_constants constants{};
	constants.clouds.erosion_rate = per_second(0.0);
	const double share = gse::weather::vapour_share(world.air);
	gse::weather::large_scale_state thin = resting_state(world);
	thin.surface_pressure = hectopascals(100.0);
	gse::weather::column c = standing_column(40, world, thin, constants);
	const std::size_t layer = layer_at_share(c, 0.85);
	const pressure_t<double> pressure = gse::weather::layer_pressure(c.air, layer);
	const temperature_difference_t<double> cooling = kelvins(30.0);
	c.air.temperature[layer] = kelvins(280.0);
	c.air.vapour[layer] = gse::weather::saturation_specific_humidity(
		c.air.temperature[layer] + cooling,
		pressure,
		share
	);
	c.air.cloud_water[layer] = 1.0e-4;
	c.air.cloud_fraction[layer] = 1.0;
	c.air.sinking[layer] = -cooling * gse::weather::layer_density(c.air, world, layer) * world.air.specific_heat;
	ctx.expect(c.air.temperature[layer] + cooling < gse::weather::boiling_point(pressure));

	gse::weather::form_cloud(c, world, constants, column_step());
	const gse::weather::cloud_split& split = c.work.cloud_steps[layer];
	const double condensed = split[std::to_underlying(gse::weather::cloud_process::condensed)].condensate + split[std::to_underlying(gse::weather::cloud_process::formed)].condensate;
	ctx.expect(condensed > 0.0);
	ctx.expect(
		gse::weather::latent_heat_of_vaporisation() * condensed / world.air.specific_heat <= cooling * (1.0 + 1e-12)
	);
}

auto gse::tests::weather_column::large_scale_rates_are_booked(test::context& ctx) -> void {
	const gse::weather::column_world world = earth_world();
	gse::weather::large_scale_state state = resting_state(world);
	gse::weather::model_constants constants{};
	constants.large_scale.pull_time = days(1.0e9);
	const time_t<double> step = column_step();

	const heating_rate_t<double> warming = kelvins_per_day(2.0);
	const inverse_time_t<double> moistening = per_second(1.0e-9);
	for (gse::weather::large_scale_level& level : state.levels) {
		level.temperature_rate = warming;
		level.humidity_rate = moistening;
	}

	gse::weather::column standing = standing_column(40, world, state, constants);
	const temperature_t<double> before = standing.air.temperature[20];
	gse::weather::apply_large_scale(
		standing,
		state,
		world,
		radians_per_second(5.0e-5),
		constants,
		step
	);

	const gse::weather::mass_per_area whole = standing.air.surface_pressure / world.gravity;
	const gse::weather::energy_per_area expected_energy = whole * (world.air.specific_heat * (warming * step) + gse::weather::latent_heat_of_vaporisation() * (moistening * step));
	ctx.expect_near(standing.air.temperature[20] - before, warming * step, kelvins(1e-9));
	ctx.expect_near(standing.base.budget.large_scale_energy / expected_energy, 1.0, 1e-6);
	ctx.expect_near(
		standing.base.budget.large_scale_water / (whole * (moistening * step)),
		1.0,
		1e-6
	);

	constants.large_scale.pull_time = hours(6.0);
	gse::weather::column pulled = standing_column(40, world, state, constants);
	pulled.air.temperature[30] += kelvins(10.0);
	pulled.air.temperature[0] += kelvins(10.0);
	const temperature_t<double> aloft = pulled.air.temperature[30];
	const temperature_t<double> near_ground = pulled.air.temperature[0];
	for (gse::weather::large_scale_level& level : state.levels) {
		level.temperature_rate = {};
		level.humidity_rate = {};
	}
	gse::weather::apply_large_scale(
		pulled,
		state,
		world,
		radians_per_second(5.0e-5),
		constants,
		step
	);
	ctx.expect(pulled.air.temperature[30] < aloft);
	ctx.expect_eq(pulled.air.temperature[0], near_ground);
	ctx.expect(pulled.base.budget.large_scale_energy < gse::weather::energy_per_area{});
}

auto gse::tests::weather_column::large_scale_drying_stops_at_no_vapour(test::context& ctx) -> void {
	const gse::weather::column_world world = earth_world();
	gse::weather::large_scale_state state = resting_state(world);
	gse::weather::model_constants constants{};
	constants.large_scale.pull_time = days(1.0e9);
	const time_t<double> step = column_step();

	for (gse::weather::large_scale_level& level : state.levels) {
		level.humidity_rate = per_second(-1.0);
	}
	gse::weather::column standing = standing_column(40, world, state, constants);
	const gse::weather::air_content before = gse::weather::content_of(standing.air, world);
	gse::weather::apply_large_scale(
		standing,
		state,
		world,
		radians_per_second(5.0e-5),
		constants,
		step
	);

	ctx.expect(std::ranges::all_of(
		standing.air.vapour,
		[](const double held) {
			return held >= 0.0;
		}
	));
	ctx.expect(std::ranges::any_of(
		standing.air.vapour,
		[](const double held) {
			return held == 0.0;
		}
	));
	ctx.expect_near(standing.base.budget.large_scale_water / -before.water, 1.0, 1e-6);
}

auto gse::tests::weather_column::large_scale_profile_is_read_between_levels(test::context& ctx) -> void {
	const gse::weather::column_world world = earth_world();
	gse::weather::large_scale_state state = resting_state(world);

	ctx.expect(gse::weather::describes_a_profile(state));
	const gse::weather::large_scale_level between = gse::weather::large_scale_at(state, 0.85);
	ctx.expect_near(
		between.temperature,
		state.levels[1].temperature + (state.levels[2].temperature - state.levels[1].temperature) * 0.5,
		kelvins(1e-9)
	);
	ctx.expect_near(between.wind.x(), meters_per_second(8.0), meters_per_second(1e-12));
	ctx.expect_eq(
		gse::weather::large_scale_at(state, 1.2).temperature,
		state.levels.front().temperature
	);
	ctx.expect_near(
		gse::weather::large_scale_at(state, 0.001).temperature,
		state.levels.back().temperature,
		kelvins(1e-9)
	);

	std::ranges::reverse(state.levels);
	ctx.expect(!gse::weather::describes_a_profile(state));
	state.levels.resize(1);
	ctx.expect(!gse::weather::describes_a_profile(state));
}

auto gse::tests::weather_column::column_closes_its_budgets_over_a_month(test::context& ctx) -> void {
	const gse::weather::column_world world = earth_world();
	const gse::weather::large_scale_state state = resting_state(world);
	const gse::weather::model_constants constants{};

	for (const std::size_t layers : { std::size_t{ 10 }, std::size_t{ 40 } }) {
		gse::weather::column standing = standing_column(layers, world, state, constants);
		run_column(standing, world, state, constants, hours(0.0), days(30.0));
		expect_budgets_close(ctx, standing, world, constants, days(30.0));
		ctx.expect(gse::weather::radiating_skin(standing.base, constants) > celsius(-60.0));
		ctx.expect(gse::weather::radiating_skin(standing.base, constants) < celsius(70.0));
	}
}

auto gse::tests::weather_column::column_closes_its_budgets_with_lying_snow(test::context& ctx) -> void {
	const gse::weather::column_world world = earth_world();
	const gse::weather::large_scale_state state = chilled_state(world, kelvins(28.0));
	const gse::weather::model_constants constants{};
	const time_t<double> step = column_step();
	const angular_velocity_t<double> turning = radians_per_second(7.2921e-5 * 0.5);

	gse::weather::column standing = standing_column(40, world, state, constants);
	gse::weather::mass_per_area deepest;
	bool ripened = false;
	for (time_t<double> at = hours(0.0); at < days(30.0); at += step) {
		gse::weather::apply_large_scale(standing, state, world, turning, constants, step);
		gse::weather::step_column(standing, world, daylight(at, step), constants, at, step);
		if (const std::optional<gse::weather::snowpack> lying = gse::weather::snow_of(standing.base.ground)) {
			ctx.expect(lying->water > gse::weather::mass_per_area{});
			ctx.expect(gse::weather::frozen_of(*lying) > gse::weather::mass_per_area{});
			deepest = std::max(deepest, lying->water);
			ripened = ripened || gse::weather::temperature_of(*lying, constants.snow) == gse::weather::melting_point();
		}
	}

	ctx.expect(deepest > gse::weather::mass_per_area{});
	ctx.expect(ripened);
	ctx.expect(standing.base.budget.fallen_ice > gse::weather::energy_per_area{});
	expect_budgets_close(ctx, standing, world, constants, days(30.0));
}

auto gse::tests::weather_column::column_repeats_itself(test::context& ctx) -> void {
	const gse::weather::column_world world = earth_world();
	const gse::weather::large_scale_state state = resting_state(world);
	const gse::weather::model_constants constants{};

	gse::weather::column first = standing_column(40, world, state, constants);
	gse::weather::column second = standing_column(40, world, state, constants);
	run_column(first, world, state, constants, hours(0.0), days(2.0));
	run_column(second, world, state, constants, hours(0.0), days(2.0));

	ctx.expect_eq(first.base.bare_skin, second.base.bare_skin);
	ctx.expect_eq(first.base.screen_temperature, second.base.screen_temperature);
	ctx.expect(std::ranges::equal(
		first.air.temperature,
		second.air.temperature,
		[](const temperature_t<double> one, const temperature_t<double> other) {
			return one == other;
		}
	));
	ctx.expect(std::ranges::equal(first.air.vapour, second.air.vapour));
	ctx.expect(std::ranges::equal(first.air.cloud_water, second.air.cloud_water));
	ctx.expect(std::ranges::equal(first.air.cloud_ice, second.air.cloud_ice));
	ctx.expect(std::ranges::equal(first.air.cloud_fraction, second.air.cloud_fraction));
	ctx.expect_eq(
		gse::weather::total_of(first.base.budget.precipitation),
		gse::weather::total_of(second.base.budget.precipitation)
	);
}

auto gse::tests::weather_column::open_water_swings_less_than_soil(test::context& ctx) -> void {
	const gse::weather::column_world world = earth_world();
	const gse::weather::large_scale_state state = resting_state(world);
	const gse::weather::model_constants constants{};

	gse::weather::column land = standing_column(40, world, state, constants);
	std::get<gse::weather::soil_ground>(land.base.ground).water = {};
	gse::weather::column sea = standing_column(40, world, state, constants);
	sea.base.ground = gse::weather::open_water_ground{
		.temperature = sea.base.bare_skin,
		.depth = meters(50.0),
	};

	run_column(land, world, state, constants, hours(0.0), days(3.0));
	run_column(sea, world, state, constants, hours(0.0), days(3.0));
	const swing on_land = run_column(land, world, state, constants, days(3.0), days(4.0));
	const swing at_sea = run_column(sea, world, state, constants, days(3.0), days(4.0));

	ctx.expect(on_land.warmest - on_land.coldest > kelvins(5.0));
	ctx.expect(at_sea.warmest - at_sea.coldest < kelvins(1.0));
	ctx.expect(land.base.screen_temperature > celsius(-40.0));
	ctx.expect(land.base.screen_temperature < celsius(60.0));
}

auto gse::tests::weather_column::thin_ice_over_dry_air_is_gone_within_hours(test::context& ctx) -> void {
	const gse::weather::column_world world = earth_world();
	const gse::weather::model_constants constants{};
	const double share = gse::weather::vapour_share(world.air);
	const time_t<double> step = column_step();
	gse::weather::column standing = standing_column(40, world, resting_state(world), constants);

	const std::size_t aloft = layer_at_share(standing, 0.4);
	const pressure_t<double> pressure = gse::weather::layer_pressure(standing.air, aloft);
	ctx.expect(standing.air.temperature[aloft] < constants.clouds.phases.ice_only_below);
	standing.air.vapour[aloft] = gse::weather::saturation_over_mixed_phase(standing.air.temperature[aloft], pressure, share, constants.clouds.phases).humidity;
	standing.air.cloud_ice[aloft] = 2.0e-5;
	standing.air.cloud_fraction[aloft] = 1.0;
	const gse::weather::air_content before = gse::weather::content_of(standing.air, world);

	gse::weather::mass_per_area reached;
	gse::weather::mass_per_area precipitated;
	gse::weather::mass_per_area snowed;
	double first_held = 0.0;
	for (time_t<double> at = hours(0.0); at < hours(6.0); at += step) {
		reached += gse::weather::form_cloud(standing, world, constants, step);
		precipitated += std::ranges::fold_left(
			standing.work.stratiform_rain,
			gse::weather::mass_per_area{},
			std::plus{}
		);
		snowed += std::ranges::fold_left(
			standing.work.stratiform_snow,
			gse::weather::mass_per_area{},
			std::plus{}
		);
		if (at == hours(0.0)) {
			first_held = standing.air.cloud_ice[aloft] + standing.air.cloud_water[aloft];
		}
		ctx.expect(std::ranges::all_of(
			standing.air.cloud_ice,
			[](const double held) {
				return held >= 0.0;
			}
		));
	}
	const gse::weather::air_content after = gse::weather::content_of(standing.air, world);

	ctx.expect(first_held > 0.0);
	ctx.expect(standing.air.cloud_ice[aloft] + standing.air.cloud_water[aloft] < first_held * 0.1);
	ctx.expect(reached < standing.work.mass[aloft] * 2.0e-5 * 0.01);
	ctx.expect_near((after.water + reached + precipitated + snowed) / before.water, 1.0, 1e-12);
	ctx.expect_near(
		(after.energy - gse::weather::latent_heat_of_fusion() * (reached + snowed)) / before.energy,
		1.0,
		1e-12
	);
}

auto gse::tests::weather_column::ice_falling_into_clear_air_passes_on_as_snow(test::context& ctx) -> void {
	const gse::weather::column_world world = earth_world();
	const gse::weather::model_constants constants{};
	const double share = gse::weather::vapour_share(world.air);
	gse::weather::column standing = standing_column(40, world, resting_state(world), constants);

	const std::size_t warm = layer_at_share(standing, 0.9);
	const std::size_t cold = warm + 1;
	standing.air.temperature[cold] = kelvins(240.0);
	standing.air.vapour[cold] = gse::weather::saturation_over_mixed_phase(standing.air.temperature[cold], gse::weather::layer_pressure(standing.air, cold), share, constants.clouds.phases).humidity;
	standing.air.cloud_ice[cold] = 1.0e-4;
	standing.air.cloud_fraction[cold] = 1.0;
	standing.air.vapour[warm] = gse::weather::saturation_specific_humidity(
		standing.air.temperature[warm],
		gse::weather::layer_pressure(standing.air, warm),
		share
	);
	gse::weather::measure_layers(standing, world);
	ctx.expect(standing.air.temperature[warm] > constants.clouds.phases.water_only_above);

	const auto water_of = [&](const std::size_t layer) {
		return standing.work.mass[layer] * (standing.air.vapour[layer] + standing.air.cloud_water[layer] + standing.air.cloud_ice[layer]);
	};
	const gse::weather::energy_per_area energy_before = layer_energy(standing, world, warm);
	const gse::weather::mass_per_area water_before = water_of(warm);

	const gse::weather::mass_per_area cold_before = water_of(cold);

	gse::weather::form_cloud(standing, world, constants, column_step());
	const gse::weather::mass_per_area left = cold_before - water_of(cold) - standing.work.stratiform_snow[cold];

	ctx.expect(left > gse::weather::mass_per_area{});
	ctx.expect_eq(standing.air.cloud_ice[warm], 0.0);
	ctx.expect_eq(standing.air.cloud_fraction[warm], 0.0);
	ctx.expect_near(standing.work.stratiform_snow[warm] / left, 1.0, 1e-9);
	ctx.expect_near(water_of(warm) / water_before, 1.0, 1e-12);
	ctx.expect_near(layer_energy(standing, world, warm) / energy_before, 1.0, 1e-12);
}

auto gse::tests::weather_column::ice_settles_at_one_speed_whatever_its_content(test::context& ctx) -> void {
	const gse::weather::column_world world = earth_world();
	const gse::weather::model_constants constants{};
	gse::weather::column standing = standing_column(40, world, resting_state(world), constants);
	gse::weather::measure_layers(standing, world);
	const std::size_t layer = layer_at_share(standing, 0.3);
	const time_t<double> step = column_step();
	const double crossed = constants.clouds.ice_fall_speed * step / gse::weather::layer_depth(
		standing.work,
		layer
	);

	for (const double ice : { 1.0e-6, 1.0e-4 }) {
		gse::weather::column held = standing;
		held.air.cloud_ice[layer] = ice;
		held.air.cloud_fraction[layer] = 0.2;
		gse::weather::form_cloud(held, world, constants, step);
		const double settled = -held.work.cloud_steps[layer][std::to_underlying(gse::weather::cloud_process::settled)].condensate;
		ctx.expect(held.air.cloud_ice[layer] > 0.0);
		ctx.expect_near(settled / held.air.cloud_ice[layer], crossed, 1e-9);
	}
}

auto gse::tests::weather_column::ice_settling_conserves_at_long_steps(test::context& ctx) -> void {
	const gse::weather::column_world world = earth_world();
	const gse::weather::model_constants constants{};

	for (const time_t<double> step : { minutes(10.0), minutes(40.0) }) {
		gse::weather::column frozen = standing_column(
			40,
			world,
			chilled_state(world, kelvins(40.0)),
			constants
		);
		saturate(frozen, world, constants);
		for (std::size_t layer = 0; layer < 40; ++layer) {
			if (frozen.air.temperature[layer] < constants.clouds.phases.ice_only_below) {
				frozen.air.cloud_ice[layer] = 5.0e-5;
				frozen.air.cloud_fraction[layer] = 1.0;
			}
		}
		const gse::weather::air_content before = gse::weather::content_of(frozen.air, world);

		const gse::weather::mass_per_area reached = gse::weather::form_cloud(
			frozen,
			world,
			constants,
			step
		);
		const gse::weather::mass_per_area rain = std::ranges::fold_left(
			frozen.work.stratiform_rain,
			gse::weather::mass_per_area{},
			std::plus{}
		);
		const gse::weather::mass_per_area snow = std::ranges::fold_left(
			frozen.work.stratiform_snow,
			gse::weather::mass_per_area{},
			std::plus{}
		);
		const gse::weather::air_content after = gse::weather::content_of(frozen.air, world);

		ctx.expect(reached > gse::weather::mass_per_area{});
		ctx.expect(std::ranges::all_of(
			frozen.air.cloud_ice,
			[](const double held) {
				return held >= 0.0;
			}
		));
		ctx.expect(gse::weather::holds_finite_values(frozen));
		ctx.expect_near((after.water + reached + rain + snow) / before.water, 1.0, 1e-12);
		ctx.expect_near(
			(after.energy - gse::weather::latent_heat_of_fusion() * (reached + snow)) / before.energy,
			1.0,
			1e-12
		);
	}
}

auto gse::tests::weather_column::snowpack_closes_its_budgets_through_accumulation_and_melt(test::context& ctx) -> void {
	const gse::weather::model_constants constants{};
	const time_t<double> step = column_step();
	const time_t<double> span = days(20.0);
	const gse::weather::mass_per_area snowing = kilograms(0.5) / square_meters(1.0);
	gse::weather::ground_state ground = covered_soil(celsius(-3.0), std::nullopt);
	const gse::weather::energy_per_area heat_before = gse::weather::ground_heat(ground, constants);
	const gse::weather::mass_per_area water_before = gse::weather::ground_water(ground);

	gse::weather::energy_per_area supplied;
	gse::weather::mass_per_area fallen;
	gse::weather::mass_per_area runoff;
	bool was_cold = false;
	bool was_ripe = false;
	for (time_t<double> at = hours(0.0); at < span; at += step) {
		const irradiance_t<double> flux = at < days(3.0) ? watts_per_square_meter(-25.0) : watts_per_square_meter(120.0);
		const gse::weather::mass_per_area snow = at < days(1.0) ? snowing : gse::weather::mass_per_area{};
		gse::weather::heat_ground(ground, flux, constants, step);
		runoff += gse::weather::receive_precipitation(ground, { .snow = snow }, constants, step);
		supplied += flux * step;
		fallen += snow;

		if (const std::optional<gse::weather::snowpack> lying = gse::weather::snow_of(ground)) {
			ctx.expect(lying->water > gse::weather::mass_per_area{});
			ctx.expect(gse::weather::frozen_of(*lying) > gse::weather::mass_per_area{});
			ctx.expect(gse::weather::frozen_of(*lying) <= lying->water);
			was_cold = was_cold || gse::weather::temperature_of(*lying, constants.snow) < gse::weather::melting_point();
			was_ripe = was_ripe || gse::weather::frozen_of(*lying) < lying->water;
		}
	}

	ctx.expect(was_cold);
	ctx.expect(was_ripe);
	ctx.expect(!gse::weather::snow_of(ground).has_value());
	ctx.expect(gse::weather::holds_finite_values(ground));
	ctx.expect_near(
		gse::weather::ground_heat(ground, constants) - heat_before,
		supplied - gse::weather::latent_heat_of_fusion() * fallen,
		watts_per_square_meter(1e-6) * span
	);
	ctx.expect_near(
		gse::weather::ground_water(ground) - water_before,
		fallen - runoff,
		kilograms(1e-9) / square_meters(1.0)
	);
}

auto gse::tests::weather_column::snow_on_a_freezing_skin_accumulates(test::context& ctx) -> void {
	const gse::weather::model_constants constants{};
	const time_t<double> step = column_step();
	const gse::weather::mass_per_area snowing = kilograms(1.0) / square_meters(1.0);
	gse::weather::ground_state ground = covered_soil(celsius(-5.0), std::nullopt);

	for (int fall = 0; fall < 12; ++fall) {
		gse::weather::heat_ground(ground, watts_per_square_meter(-10.0), constants, step);
		gse::weather::receive_precipitation(ground, { .snow = snowing }, constants, step);
	}

	const std::optional<gse::weather::snowpack> lying = gse::weather::snow_of(ground);
	ctx.expect(lying.has_value());
	if (lying) {
		ctx.expect_near(lying->water, snowing * 12.0, kilograms(1e-12) / square_meters(1.0));
		ctx.expect_eq(gse::weather::frozen_of(*lying), lying->water);
		ctx.expect(
			gse::weather::temperature_of(*lying, constants.snow) < gse::weather::melting_point()
		);
		ctx.expect(gse::weather::depth_of(*lying) > meters(0.1));
	}
	ctx.expect(std::get<gse::weather::soil_ground>(ground).temperature.front() > celsius(-6.0));
}

auto gse::tests::weather_column::rain_on_a_cold_pack_refreezes_and_warms_it(test::context& ctx) -> void {
	const gse::weather::model_constants constants{};
	const gse::weather::mass_per_area water = kilograms(10.0) / square_meters(1.0);
	const gse::weather::mass_per_area rain = kilograms(0.2) / square_meters(1.0);
	gse::weather::ground_state ground = covered_soil(
		celsius(-5.0),
		cold_pack(water, celsius(-5.0), constants)
	);
	const gse::weather::energy_per_area heat_before = gse::weather::ground_heat(ground, constants);
	const gse::weather::mass_per_area soil_before = gse::weather::soil_water_of(
		std::get<gse::weather::soil_ground>(ground)
	);

	const gse::weather::mass_per_area runoff = gse::weather::receive_precipitation(
		ground,
		{ .rain = rain },
		constants,
		column_step()
	);
	const std::optional<gse::weather::snowpack> lying = gse::weather::snow_of(ground);

	ctx.expect_near(
		gse::weather::soil_water_of(std::get<gse::weather::soil_ground>(ground)) + runoff,
		soil_before,
		kilograms(1e-12) / square_meters(1.0)
	);
	ctx.expect(lying.has_value());
	if (lying) {
		const gse::weather::areal_heat_capacity capacity = gse::weather::specific_heat_of_ice() * (water + rain);
		const temperature_t<double> warmed = gse::weather::melting_point() + (gse::weather::specific_heat_of_ice() * water * kelvins(-5.0) + gse::weather::latent_heat_of_fusion() * rain) / capacity;
		ctx.expect_near(lying->water, water + rain, kilograms(1e-12) / square_meters(1.0));
		ctx.expect_eq(gse::weather::frozen_of(*lying), lying->water);
		ctx.expect_near(
			gse::weather::temperature_of(*lying, constants.snow),
			warmed,
			kelvins(1e-9)
		);
		ctx.expect(gse::weather::temperature_of(*lying, constants.snow) > celsius(-5.0));
	}
	ctx.expect_near(gse::weather::ground_heat(ground, constants) / heat_before, 1.0, 1e-12);
}

auto gse::tests::weather_column::meltwater_beyond_what_the_pack_holds_reaches_the_soil(test::context& ctx) -> void {
	const gse::weather::model_constants constants{};
	const gse::weather::mass_per_area water = kilograms(10.0) / square_meters(1.0);
	const gse::weather::mass_per_area frozen = kilograms(8.0) / square_meters(1.0);
	const gse::weather::snowpack ripe{
		.water = water,
		.enthalpy = -gse::weather::latent_heat_of_fusion() * frozen,
		.density = kilograms_per_cubic_meter(100.0),
		.albedo = 0.7,
	};
	gse::weather::ground_state ground = covered_soil(celsius(0.5), ripe);
	const gse::weather::mass_per_area soil_before = gse::weather::soil_water_of(
		std::get<gse::weather::soil_ground>(ground)
	);
	const gse::weather::mass_per_area held = water * (0.03 + (0.1 - 0.03) * 0.5);

	const gse::weather::mass_per_area runoff = gse::weather::receive_precipitation(
		ground,
		{},
		constants,
		column_step()
	);
	const std::optional<gse::weather::snowpack> lying = gse::weather::snow_of(ground);

	ctx.expect(runoff >= gse::weather::mass_per_area{});
	ctx.expect(lying.has_value());
	if (lying) {
		ctx.expect_near(lying->water, frozen + held, kilograms(1e-12) / square_meters(1.0));
		ctx.expect_near(
			gse::weather::frozen_of(*lying),
			frozen,
			kilograms(1e-12) / square_meters(1.0)
		);
	}
	ctx.expect_near(
		gse::weather::soil_water_of(std::get<gse::weather::soil_ground>(ground)) - soil_before + runoff,
		water - frozen - held,
		kilograms(1e-12) / square_meters(1.0)
	);
}

auto gse::tests::weather_column::sublimation_leaves_its_pack_at_its_temperature(test::context& ctx) -> void {
	const gse::weather::column_world world = earth_world();
	const gse::weather::model_constants constants{};
	const gse::weather::mass_per_area water = kilograms(15.0) / square_meters(1.0);
	const temperature_t<double> cold = celsius(-10.0);

	const gse::weather::snowpack pack = cold_pack(water, cold, constants);
	const gse::weather::mass_per_area taken = water * 0.9;
	gse::weather::snowpack kept = pack;
	kept.water -= taken;
	kept.enthalpy -= gse::weather::marginal_enthalpy(pack, constants.snow) * taken;
	ctx.expect_near(gse::weather::temperature_of(kept, constants.snow), cold, kelvins(1e-9));
	gse::weather::snowpack careless = pack;
	careless.water -= taken;
	ctx.expect(gse::weather::temperature_of(careless, constants.snow) < celsius(-100.0));

	for (const temperature_t<double> lying : { cold, gse::weather::melting_point() }) {
		const gse::weather::snowpack before = cold_pack(water, lying, constants);
		gse::weather::ground_state ground = covered_soil(lying, before);
		gse::weather::skin_inputs inputs = surface_inputs(
			world,
			watts_per_square_meter(0.0),
			lying,
			lying + kelvins(5.0)
		);
		inputs.air_vapour = 0.0;
		const gse::weather::energy_per_area heat_before = gse::weather::ground_heat(
			ground,
			constants
		);
		const gse::weather::mass_per_area water_before = gse::weather::ground_water(ground);

		const gse::weather::surface_balance balance = balance_alone(ground, inputs, constants);
		if (!ctx.expect(balance.tiles.size() == 1)) {
			continue;
		}
		const gse::weather::skin_balance& snow = balance.tiles.front();
		const gse::weather::specific_energy paid = gse::weather::latent_heat_of_vaporisation() - gse::weather::marginal_enthalpy(
			before,
			constants.snow
		);
		ctx.expect(snow.evaporation > gse::weather::mass_flux{});
		ctx.expect_near(snow.latent, paid * snow.evaporation, watts_per_square_meter(1e-9));
		ctx.expect_near(
			balance.cell.latent,
			gse::weather::latent_heat_of_vaporisation() * balance.cell.evaporation,
			watts_per_square_meter(1e-9)
		);
		ctx.expect_near(
			water_before - gse::weather::ground_water(ground),
			balance.cell.evaporation * inputs.step,
			kilograms(1e-12) / square_meters(1.0)
		);
		ctx.expect_near(
			gse::weather::ground_heat(ground, constants) - heat_before,
			balance.cell.ground * inputs.step,
			joules(1e-2) / square_meters(1.0)
		);
		if (lying == gse::weather::melting_point()) {
			ctx.expect_near(
				paid,
				gse::weather::latent_heat_of_vaporisation() + gse::weather::latent_heat_of_fusion(),
				joules(1e-6) / kilograms(1.0)
			);
		}
	}
}

auto gse::tests::weather_column::patchy_snow_warms_its_bare_ground_alone(test::context& ctx) -> void {
	const gse::weather::column_world world = earth_world();
	const gse::weather::model_constants constants{};
	const gse::weather::energy_per_area energy_slack = joules(1e-2) / square_meters(1.0);
	gse::weather::ground_state ground = covered_soil(
		celsius(2.0),
		cold_pack(kilograms(0.1) / square_meters(1.0), celsius(-1.0), constants)
	);
	gse::weather::ground_state uncovered = covered_soil(celsius(2.0), std::nullopt);
	const gse::weather::skin_inputs inputs = surface_inputs(
		world,
		watts_per_square_meter(700.0),
		celsius(2.0),
		celsius(15.0)
	);
	const double snowed = gse::weather::snow_cover_of(ground, constants.snow);
	const temperature_t<double> top_before = std::get<gse::weather::soil_ground>(ground).temperature.front();
	const gse::weather::energy_per_area heat_before = gse::weather::ground_heat(ground, constants);

	const gse::weather::surface_balance balance = balance_alone(ground, inputs, constants);
	balance_alone(uncovered, inputs, constants);
	ctx.expect(snowed > 0.0 && snowed < 0.05);
	if (!ctx.expect(balance.tiles.size() == 2)) {
		return;
	}
	const gse::weather::skin_balance& bare = balance.tiles[0];
	const gse::weather::skin_balance& snow = balance.tiles[1];
	ctx.expect(snow.skin <= gse::weather::melting_point());
	ctx.expect(bare.skin > celsius(10.0));
	const temperature_difference_t<double> warmed = std::get<gse::weather::soil_ground>(ground).temperature.front() - top_before;
	const temperature_difference_t<double> warmed_bare = std::get<gse::weather::soil_ground>(uncovered).temperature.front() - top_before;
	ctx.expect(warmed > kelvins(0.0));
	ctx.expect(warmed <= warmed_bare);
	ctx.expect(warmed > warmed_bare * 0.9);

	const auto weighted = [&](auto field) {
		return bare.*field * (1.0 - snowed) + snow.*field * snowed;
	};
	ctx.expect_near(
		balance.cell.sensible,
		weighted(&gse::weather::skin_balance::sensible),
		watts_per_square_meter(1e-9)
	);
	ctx.expect_near(
		balance.cell.emitted,
		weighted(&gse::weather::skin_balance::emitted),
		watts_per_square_meter(1e-9)
	);
	ctx.expect_near(
		balance.cell.evaporation,
		weighted(&gse::weather::skin_balance::evaporation),
		kilograms(1e-15) / square_meters(1.0) / seconds(1.0)
	);
	ctx.expect_near(
		gse::weather::ground_heat(ground, constants) - heat_before,
		balance.cell.ground * inputs.step,
		energy_slack
	);
}

auto gse::tests::weather_column::bare_sea_ice_sublimates_its_own_mass(test::context& ctx) -> void {
	const gse::weather::column_world world = earth_world();
	const gse::weather::model_constants constants{};
	const gse::weather::mass_per_area ice = kilograms(500.0) / square_meters(1.0);
	gse::weather::ground_state sea = frozen_sea(ice, std::nullopt, constants);
	gse::weather::skin_inputs inputs = surface_inputs(
		world,
		watts_per_square_meter(0.0),
		celsius(-5.0),
		celsius(-2.0)
	);
	inputs.air_vapour = 0.0;
	const gse::weather::energy_per_area heat_before = gse::weather::ground_heat(sea, constants);

	const gse::weather::surface_balance balance = balance_alone(sea, inputs, constants);
	const gse::weather::mass_per_area drawn = balance.cell.evaporation * inputs.step;
	ctx.expect(drawn > gse::weather::mass_per_area{});
	ctx.expect_near(
		balance.tiles.front().latent,
		(gse::weather::latent_heat_of_vaporisation() + gse::weather::latent_heat_of_fusion()) * balance.cell.evaporation,
		watts_per_square_meter(1e-9)
	);
	ctx.expect_near(balance.shed, -drawn, kilograms(1e-12) / square_meters(1.0));
	ctx.expect_near(
		gse::weather::ground_heat(sea, constants) - heat_before,
		balance.cell.ground * inputs.step,
		joules(1e-2) / square_meters(1.0)
	);
	const gse::weather::mass_per_area frozen_on = -balance.tiles.front().ground * inputs.step / gse::weather::latent_heat_of_fusion();
	ctx.expect_near(
		gse::weather::sea_ice_of(sea) - ice,
		frozen_on - drawn,
		kilograms(1e-9) / square_meters(1.0)
	);
}

auto gse::tests::weather_column::thin_stores_give_no_more_than_they_hold(test::context& ctx) -> void {
	const gse::weather::column_world world = earth_world();
	const gse::weather::model_constants constants{};
	const gse::weather::mass_per_area slack = kilograms(1e-12) / square_meters(1.0);
	gse::weather::skin_inputs inputs = surface_inputs(
		world,
		watts_per_square_meter(700.0),
		celsius(-1.0),
		celsius(10.0)
	);
	inputs.air_vapour = 0.0;
	inputs.vapour_exchange = kilograms(5.0) / square_meters(1.0) / seconds(1.0);
	inputs.air_capacity = kilograms(3000.0) / square_meters(1.0);

	gse::weather::ground_state soil = covered_soil(
		celsius(-1.0),
		cold_pack(kilograms(0.05) / square_meters(1.0), celsius(-1.0), constants)
	);
	std::get<gse::weather::soil_ground>(soil).water = {};
	const gse::weather::mass_per_area soil_before = gse::weather::ground_water(soil);
	const gse::weather::surface_balance on_land = balance_alone(soil, inputs, constants);
	const gse::weather::soil_ground& dried = std::get<gse::weather::soil_ground>(soil);
	ctx.expect(std::ranges::all_of(
		dried.water,
		[&](const gse::weather::mass_per_area water) {
			return water > -slack;
		}
	));
	ctx.expect(dried.surface.liquid > -slack && dried.surface.ice > -slack);
	ctx.expect(!dried.snow || dried.snow->water > -slack);
	ctx.expect(on_land.cell.evaporation * inputs.step <= soil_before + slack);
	ctx.expect_near(
		soil_before - gse::weather::ground_water(soil),
		on_land.cell.evaporation * inputs.step,
		slack
	);

	gse::weather::ground_state sea = frozen_sea(
		kilograms(0.05) / square_meters(1.0),
		std::nullopt,
		constants
	);
	const gse::weather::surface_balance at_sea = balance_alone(sea, inputs, constants);
	ctx.expect(
		at_sea.cell.evaporation * inputs.step <= kilograms(0.05) / square_meters(1.0) + slack
	);
	ctx.expect(gse::weather::sea_ice_of(sea) >= gse::weather::mass_per_area{});
}

auto gse::tests::weather_column::radiation_sees_the_tiles_it_lights(test::context& ctx) -> void {
	const gse::weather::column_world world = earth_world();
	const gse::weather::model_constants constants{};
	const time_t<double> step = column_step();
	gse::weather::column standing = standing_column(40, world, resting_state(world), constants);
	std::get<gse::weather::soil_ground>(standing.base.ground).snow = cold_pack(
		kilograms(3.0) / square_meters(1.0),
		celsius(-6.0),
		constants
	);
	standing.base.bare_skin = celsius(14.0);

	const std::array lights{
		gse::weather::star_light{
			.zenith_cosine = 0.5,
			.normal_irradiance = watts_per_square_meter(1361.0),
		},
	};
	const gse::weather::surface_tiles tiles = gse::weather::tiles_of(standing.base, constants);
	const gse::weather::radiative_exchange lit = gse::weather::radiate(
		standing,
		world,
		lights,
		constants,
		hours(0.0),
		step
	);

	if (!ctx.expect(tiles.size() == 2)) {
		return;
	}
	irradiance_t<double> emitted;
	irradiance_t<double> absorbed;
	for (const gse::weather::surface_tile& tile : tiles) {
		emitted += gse::weather::stefan_boltzmann() * tile.skin * tile.skin * tile.skin * tile.skin * tile.cover;
		absorbed += lit.surface_sunlight_down * (1.0 - tile.albedo) * tile.cover;
	}
	ctx.expect_near(lit.surface_longwave_up, emitted, watts_per_square_meter(1e-9));
	ctx.expect_near(lit.surface_sunlight, absorbed, watts_per_square_meter(1e-9));
	ctx.expect(lit.surface_sunlight > watts_per_square_meter(0.0));
}

auto gse::tests::weather_column::soil_under_snow_cools_less_than_bare_soil(test::context& ctx) -> void {
	const gse::weather::model_constants constants{};
	const time_t<double> step = column_step();
	gse::weather::ground_state bare = covered_soil(celsius(-1.0), std::nullopt);
	gse::weather::ground_state covered = covered_soil(
		celsius(-1.0),
		cold_pack(kilograms(30.0) / square_meters(1.0), celsius(-1.0), constants)
	);

	for (time_t<double> at = hours(0.0); at < days(7.0); at += step) {
		for (gse::weather::ground_state* ground : { &bare, &covered }) {
			gse::weather::heat_ground(*ground, watts_per_square_meter(-20.0), constants, step);
		}
	}

	const gse::weather::soil_ground& bare_soil = std::get<gse::weather::soil_ground>(bare);
	const gse::weather::soil_ground& covered_ground = std::get<gse::weather::soil_ground>(covered);
	ctx.expect(covered_ground.temperature[0] > bare_soil.temperature[0]);
	ctx.expect(covered_ground.temperature[2] > bare_soil.temperature[2]);
	ctx.expect(covered_ground.snow.has_value());
	if (covered_ground.snow) {
		ctx.expect(
			gse::weather::temperature_of(*covered_ground.snow, constants.snow) < celsius(-1.0)
		);
	}
}

auto gse::tests::weather_column::snow_skin_holds_to_its_pack_at_any_depth(test::context& ctx) -> void {
	const gse::weather::model_constants constants{};
	const time_t<double> step = column_step();
	const gse::weather::heat_transfer skin = constants.snow.skin_conductivity;

	std::vector<gse::weather::heat_transfer> conductances;
	for (const length_t<double> depth : { meters(1.0), meters(10.0), meters(33.0) }) {
		gse::weather::snowpack pack{
			.water = constants.snow.settled_density * depth,
			.enthalpy = -gse::weather::latent_heat_of_fusion() * constants.snow.settled_density * depth,
			.density = constants.snow.settled_density,
			.albedo = constants.snow.fresh_albedo,
		};
		pack.enthalpy += gse::weather::pack_capacity(pack, constants.snow) * (celsius(-30.0) - gse::weather::melting_point());
		const gse::weather::ground_state ground = covered_soil(celsius(-30.0), pack);
		const gse::weather::ground_response response = gse::weather::respond(
			ground,
			gse::weather::tile_kind::snow,
			constants,
			step
		);
		ctx.expect(response.conductance > skin * 0.95);
		ctx.expect(response.conductance <= skin);
		ctx.expect_near(response.anchor, celsius(-30.0), kelvins(1e-9));
		conductances.push_back(response.conductance);
	}
	ctx.expect_near(conductances.front() / conductances.back(), 1.0, 1e-3);
}

auto gse::tests::weather_column::deep_pack_warms_through_its_thermal_depth(test::context& ctx) -> void {
	const gse::weather::model_constants constants{};
	const time_t<double> step = column_step();
	const time_t<double> span = days(1.0);
	const irradiance_t<double> flux = watts_per_square_meter(50.0);
	const temperature_t<double> start = celsius(-30.0);

	gse::weather::snowpack pack{
		.water = constants.surface.land_ice_snow,
		.enthalpy = -gse::weather::latent_heat_of_fusion() * constants.surface.land_ice_snow,
		.density = constants.snow.settled_density,
		.albedo = constants.snow.fresh_albedo,
	};
	pack.enthalpy += gse::weather::pack_capacity(pack, constants.snow) * (start - gse::weather::melting_point());
	gse::weather::ground_state ground = covered_soil(start, pack);
	ctx.expect_near(gse::weather::temperature_of(pack, constants.snow), start, kelvins(1e-9));
	const gse::weather::energy_per_area heat_before = gse::weather::ground_heat(ground, constants);

	for (time_t<double> at = hours(0.0); at < span; at += step) {
		gse::weather::heat_ground(ground, flux, constants, step);
	}

	const gse::weather::areal_heat_capacity thermal = gse::weather::specific_heat_of_ice() * constants.snow.settled_density * constants.snow.thermal_depth;
	const temperature_difference_t<double> expected = flux * span / thermal;
	const std::optional<gse::weather::snowpack> lying = gse::weather::snow_of(ground);
	if (ctx.expect(lying.has_value())) {
		const temperature_difference_t<double> warmed = gse::weather::temperature_of(*lying, constants.snow) - start;
		ctx.expect(warmed > expected * 0.95);
		ctx.expect(warmed <= expected);
	}
	ctx.expect_near(
		gse::weather::ground_heat(ground, constants) - heat_before,
		flux * span,
		watts_per_square_meter(1e-6) * span
	);
}

auto gse::tests::weather_column::fresh_snow_at_night_cools_with_its_ground(test::context& ctx) -> void {
	const gse::weather::column_world world = earth_world();
	const gse::weather::model_constants constants{};
	const time_t<double> step = column_step();
	gse::weather::ground_state ground = covered_soil(celsius(-20.0), std::nullopt);
	gse::weather::receive_precipitation(
		ground,
		{ .snow = kilograms(0.1) / square_meters(1.0) },
		constants,
		step
	);
	ctx.expect(gse::weather::snow_of(ground).has_value());
	const gse::weather::energy_per_area heat_before = gse::weather::ground_heat(ground, constants);

	const gse::weather::skin_balance skin = balance_alone(ground, surface_inputs(world, watts_per_square_meter(-100.0), celsius(-20.0), celsius(-20.0)), constants).cell;
	const std::optional<gse::weather::snowpack> lying = gse::weather::snow_of(ground);

	ctx.expect(skin.skin < celsius(-20.0));
	ctx.expect(lying.has_value());
	if (lying) {
		ctx.expect(
			gse::weather::temperature_of(*lying, constants.snow) < gse::weather::melting_point()
		);
		ctx.expect(gse::weather::temperature_of(*lying, constants.snow) > celsius(-25.0));
		ctx.expect_eq(gse::weather::frozen_of(*lying), lying->water);
	}
	ctx.expect_near(
		(gse::weather::ground_heat(ground, constants) - heat_before) / (skin.ground * step),
		1.0,
		1e-9
	);
}

auto gse::tests::weather_column::snow_in_sunshine_melts_at_its_surface(test::context& ctx) -> void {
	const gse::weather::column_world world = earth_world();
	const gse::weather::model_constants constants{};
	const time_t<double> step = column_step();
	gse::weather::ground_state ground = covered_soil(celsius(-1.0), std::nullopt);
	gse::weather::receive_precipitation(
		ground,
		{ .snow = constants.snow.fresh_density * constants.snow.covering_depth * 1.2 },
		constants,
		step
	);
	const gse::weather::energy_per_area heat_before = gse::weather::ground_heat(ground, constants);

	const gse::weather::skin_balance skin = balance_alone(ground, surface_inputs(world, watts_per_square_meter(400.0), gse::weather::melting_point(), celsius(5.0)), constants).cell;
	const std::optional<gse::weather::snowpack> lying = gse::weather::snow_of(ground);

	ctx.expect_eq(skin.skin, gse::weather::melting_point());
	ctx.expect(skin.ground > watts_per_square_meter(0.0));
	ctx.expect(lying.has_value());
	if (lying) {
		ctx.expect(gse::weather::frozen_of(*lying) < lying->water);
		ctx.expect_eq(
			gse::weather::temperature_of(*lying, constants.snow),
			gse::weather::melting_point()
		);
	}
	ctx.expect(
		std::get<gse::weather::soil_ground>(ground).temperature.front() < gse::weather::melting_point()
	);
	ctx.expect_near(
		(gse::weather::ground_heat(ground, constants) - heat_before) / (skin.ground * step),
		1.0,
		1e-9
	);
}

auto gse::tests::weather_column::clear_cold_air_holds_ice_supersaturation_until_nucleation(test::context& ctx) -> void {
	const gse::weather::column_world world = earth_world();
	const gse::weather::model_constants constants{};
	const double share = gse::weather::vapour_share(world.air);
	const gse::weather::column standing = standing_column(
		40,
		world,
		resting_state(world),
		constants
	);

	const std::size_t aloft = layer_at_share(standing, 0.3);
	const temperature_t<double> temperature = standing.air.temperature[aloft];
	const pressure_t<double> pressure = gse::weather::layer_pressure(standing.air, aloft);
	const double over_ice = gse::weather::saturation_specific_humidity_over_ice(
		temperature,
		pressure,
		share
	);
	const double threshold = std::min(
		constants.clouds.nucleation_humidity - temperature / constants.clouds.nucleation_cooling,
		gse::weather::saturation_specific_humidity(temperature, pressure, share) / over_ice
	);
	ctx.expect(temperature < constants.clouds.phases.ice_only_below);
	ctx.expect(threshold * 0.8 > 1.0);

	const double critical = gse::weather::critical_humidity_at(
		gse::weather::layer_share(standing.air, aloft),
		gse::weather::tropopause_share(standing.air, constants.clouds),
		constants.clouds
	);
	const auto formed = [&](const double humidity, const double carried, const double sinking) {
		gse::weather::column c = standing;
		c.air.vapour[aloft] = over_ice * humidity;
		c.air.cloud_fraction[aloft] = carried;
		c.air.cloud_ice[aloft] = carried > 0.0 ? 1.0e-7 : 0.0;
		c.air.sinking[aloft] = lifting(sinking);
		const gse::weather::air_content before = gse::weather::content_of(c.air, world);
		const gse::weather::mass_per_area reached = gse::weather::form_cloud(
			c,
			world,
			constants,
			column_step()
		);
		expect_cloud_stage_closes(ctx, before, c, world, reached);
		return c;
	};

	const gse::weather::air_column clear = formed(0.8 * threshold, 0.0, 0.0).air;
	ctx.expect_eq(clear.cloud_fraction[aloft], 0.0);
	ctx.expect_eq(clear.cloud_ice[aloft], 0.0);
	ctx.expect_near(clear.vapour[aloft] / over_ice, 0.8 * threshold, 1e-12);

	const gse::weather::air_column persisting = formed(0.8 * threshold, 1.0, 0.0).air;
	const double persisting_saturation = gse::weather::saturation_specific_humidity_over_ice(
		persisting.temperature[aloft],
		pressure,
		share
	);
	ctx.expect(persisting.cloud_fraction[aloft] > 0.99);
	ctx.expect(persisting.cloud_ice[aloft] > 0.0);
	ctx.expect_near(persisting.vapour[aloft] / persisting_saturation, 1.0, 1e-3);

	const gse::weather::column unforced = formed(1.1 * threshold, 0.0, 0.0);
	const double unforced_threshold = std::min(
		constants.clouds.nucleation_humidity - unforced.air.temperature[aloft] / constants.clouds.nucleation_cooling,
		gse::weather::saturation_specific_humidity(unforced.air.temperature[aloft], pressure, share) / gse::weather::saturation_specific_humidity_over_ice(
			unforced.air.temperature[aloft],
			pressure,
			share
		)
	);
	ctx.expect_eq(unforced.air.cloud_fraction[aloft], 0.0);
	ctx.expect_eq(unforced.air.cloud_ice[aloft], 0.0);
	ctx.expect(unforced.work.stratiform_snow[aloft] > gse::weather::mass_per_area{});
	ctx.expect_near(
		unforced.air.vapour[aloft] / gse::weather::saturation_specific_humidity_over_ice(
			unforced.air.temperature[aloft],
			pressure,
			share
		),
		unforced_threshold,
		1e-4
	);

	const gse::weather::air_column nucleated = formed(1.1 * threshold, 0.0, -1.0).air;
	ctx.expect_eq(nucleated.cloud_fraction[aloft], 1.0);
	ctx.expect(nucleated.cloud_ice[aloft] > 0.0);

	const double humid = 0.5 * (1.0 + critical) * threshold;
	ctx.expect(humid < threshold);
	ctx.expect_eq(formed(humid, 0.0, 0.0).air.cloud_fraction[aloft], 0.0);
	const gse::weather::air_column cooled = formed(humid, 0.0, -1.0).air;
	ctx.expect(cooled.cloud_fraction[aloft] > 0.0);
	ctx.expect(cooled.cloud_ice[aloft] > 0.0);
}

auto gse::tests::weather_column::detrained_ice_stays_where_the_air_is_ice_saturated(test::context& ctx) -> void {
	const gse::weather::column_world world = earth_world();
	const gse::weather::model_constants constants{};
	const double share = gse::weather::vapour_share(world.air);
	gse::weather::column storm = stormy_column(40, world, constants);

	for (std::size_t layer = 0; layer < storm.air.temperature.size(); ++layer) {
		if (storm.air.temperature[layer] <= constants.clouds.phases.ice_only_below) {
			storm.air.vapour[layer] = gse::weather::saturation_specific_humidity_over_ice(
				storm.air.temperature[layer],
				gse::weather::layer_pressure(storm.air, layer),
				share
			);
		}
	}
	const gse::weather::air_column before = storm.air;
	gse::weather::convect(storm, world, constants, column_step());

	const gse::weather::plume& up = storm.work.convection.updraft;
	std::optional<std::size_t> anvil;
	for (std::size_t layer = 0; layer < storm.air.temperature.size(); ++layer) {
		if (storm.air.temperature[layer] > constants.clouds.phases.ice_only_below) {
			continue;
		}
		if (storm.air.cloud_ice[layer] + storm.air.cloud_water[layer] > before.cloud_ice[layer] + before.cloud_water[layer]) {
			ctx.expect(storm.air.cloud_fraction[layer] > 0.0);
		}
		if (up.detrained_air[layer].ice > 0.0 && (!anvil || up.detrained[layer] > up.detrained[*anvil])) {
			anvil = layer;
		}
	}
	ctx.expect(anvil.has_value());
	if (!anvil) {
		return;
	}

	gse::weather::form_cloud(storm, world, constants, column_step());
	ctx.expect(storm.air.cloud_fraction[*anvil] > 0.0);
	ctx.expect(storm.air.cloud_ice[*anvil] + storm.air.cloud_water[*anvil] > 0.0);
}

auto gse::tests::weather_column::mixed_ice_carries_its_cloud(test::context& ctx) -> void {
	const gse::weather::column_world world = earth_world();
	const gse::weather::model_constants constants{};
	const double share = gse::weather::vapour_share(world.air);
	gse::weather::column standing = standing_column(40, world, resting_state(world), constants);

	const std::size_t aloft = layer_at_share(standing, 0.3);
	for (const std::size_t layer : { aloft - 1, aloft, aloft + 1 }) {
		standing.air.vapour[layer] = gse::weather::saturation_specific_humidity_over_ice(
			standing.air.temperature[layer],
			gse::weather::layer_pressure(standing.air, layer),
			share
		);
		ctx.expect(standing.air.temperature[layer] < constants.clouds.phases.ice_only_below);
	}
	standing.air.cloud_ice[aloft] = 2.0e-5;
	standing.air.cloud_fraction[aloft] = 1.0;
	standing.air.wind[aloft + 1] = gse::weather::wind_vector(
		meters_per_second(20.0),
		meters_per_second(0.0)
	);
	const gse::weather::air_column before = standing.air;

	gse::weather::mix(
		standing,
		world,
		constants,
		netting(standing, constants, watts_per_square_meter(0.0)),
		column_step()
	);
	bool spread = false;
	for (std::size_t layer = 0; layer < standing.air.temperature.size(); ++layer) {
		ctx.expect(standing.air.cloud_fraction[layer] >= 0.0);
		ctx.expect(standing.air.cloud_fraction[layer] <= 1.0);
		if (standing.air.cloud_ice[layer] > before.cloud_ice[layer]) {
			spread = true;
			ctx.expect(standing.air.cloud_fraction[layer] > 0.0);
		}
	}
	ctx.expect(spread);
}

auto gse::tests::weather_column::settling_ice_joins_cloud_below_without_spreading_it(test::context& ctx) -> void {
	const gse::weather::column_world world = earth_world();
	const gse::weather::model_constants constants{};
	const double share = gse::weather::vapour_share(world.air);
	gse::weather::column standing = standing_column(40, world, resting_state(world), constants);

	const std::size_t aloft = layer_at_share(standing, 0.3);
	const std::size_t below = aloft - 1;
	ctx.expect(standing.air.temperature[below] < constants.clouds.phases.ice_only_below);
	for (const std::size_t layer : { aloft, below }) {
		standing.air.vapour[layer] = gse::weather::saturation_specific_humidity_over_ice(
			standing.air.temperature[layer],
			gse::weather::layer_pressure(standing.air, layer),
			share
		);
	}
	standing.air.cloud_ice[aloft] = 2.0e-5;
	standing.air.cloud_fraction[aloft] = 1.0;
	standing.air.cloud_ice[below] = 1.0e-6;
	standing.air.cloud_fraction[below] = 0.5;

	gse::weather::form_cloud(standing, world, constants, column_step());
	ctx.expect(standing.air.cloud_ice[below] > 1.0e-6);
	ctx.expect_near(standing.air.cloud_fraction[below], 0.5, 1e-9);
	ctx.expect(standing.work.stratiform_snow[below] > gse::weather::mass_per_area{});
}

auto gse::tests::weather_column::visibility_follows_kunkel_and_clears_to_the_molecular_limit(test::context& ctx) -> void {
	const gse::weather::column_world world = earth_world();
	const gse::weather::model_constants constants{};
	const gse::weather::visibility_constants& rules = constants.visibility;
	gse::weather::column standing = standing_column(40, world, resting_state(world), constants);
	const density_t<double> density = gse::weather::layer_pressure(standing.air, 0) / (world.air.specific_gas_constant * standing.air.temperature[0]);
	const double contrast = -std::log(rules.contrast_threshold);

	const length_t<double> clear = gse::weather::screen_visibility(standing, world, constants);
	ctx.expect_near(
		clear,
		contrast / (rules.clear_air * (density / rules.clear_air_density)),
		meters(1e-6)
	);
	ctx.expect(clear > kilometers(250.0));

	const density_t<double> fog = kilograms_per_cubic_meter(1.65e-5);
	ctx.expect_near(
		contrast / gse::weather::extinction_of(fog, rules.cloud_water, rules),
		kilometers(1.0),
		meters(10.0)
	);
	standing.air.cloud_water[0] = fog / density;
	const length_t<double> foggy = gse::weather::screen_visibility(standing, world, constants);
	ctx.expect(foggy < kilometers(1.01));
	ctx.expect(foggy > kilometers(0.95));

	const density_t<double> raining = kilograms_per_cubic_meter(2.0e-4);
	const gse::weather::mass_flux flux = raining * rules.rain_fall_speed * std::pow(
		raining / rules.rain_fall_content,
		rules.rain_fall_exponent
	);
	ctx.expect_near(
		gse::weather::falling_content(flux, rules.rain_fall_speed, rules.rain_fall_content, rules.rain_fall_exponent) / raining,
		1.0,
		1e-12
	);
	standing.air.cloud_water[0] = 0.0;
	standing.work.landing_liquid = flux;
	ctx.expect(gse::weather::screen_visibility(standing, world, constants) < clear);
}

auto gse::tests::weather_column::dew_forms_above_freezing_and_frost_below(test::context& ctx) -> void {
	const gse::weather::column_world world = earth_world();
	const gse::weather::model_constants constants{};
	const double share = gse::weather::vapour_share(world.air);
	const gse::weather::mass_per_area condensed = kilograms(0.05) / square_meters(1.0);
	const gse::weather::mass_per_area water_slack = kilograms(1e-12) / square_meters(1.0);

	gse::weather::ground_state warm = covered_soil(celsius(10.0), std::nullopt);
	const gse::weather::energy_per_area warm_heat = gse::weather::ground_heat(warm, constants);
	const gse::weather::mass_per_area warm_water = gse::weather::ground_water(warm);
	const gse::weather::deposition dewy = gse::weather::settle_deposit(
		std::get<gse::weather::soil_ground>(warm),
		{ .store = -condensed },
		celsius(8.0),
		constants
	);
	ctx.expect_eq(dewy.deposited.dew, condensed);
	ctx.expect_eq(dewy.deposited.frost, gse::weather::mass_per_area{});
	ctx.expect_eq(gse::weather::surface_water_of(warm).liquid, condensed);
	ctx.expect_near(gse::weather::ground_water(warm) - warm_water, condensed, water_slack);
	ctx.expect_near(gse::weather::ground_heat(warm, constants) / warm_heat, 1.0, 1e-12);

	gse::weather::ground_state cold = covered_soil(celsius(-10.0), std::nullopt);
	const gse::weather::energy_per_area cold_heat = gse::weather::ground_heat(cold, constants);
	const double bare_wetness = bare_share(cold, constants);
	const gse::weather::deposition frosty = gse::weather::settle_deposit(
		std::get<gse::weather::soil_ground>(cold),
		{ .store = -condensed },
		celsius(-12.0),
		constants
	);
	ctx.expect_eq(frosty.deposited.frost, condensed);
	ctx.expect_eq(frosty.deposited.dew, gse::weather::mass_per_area{});
	ctx.expect_eq(gse::weather::surface_water_of(cold).ice, condensed);
	ctx.expect(std::get<gse::weather::soil_ground>(cold).temperature.front() > celsius(-10.0));
	ctx.expect_near(gse::weather::ground_heat(cold, constants) / cold_heat, 1.0, 1e-12);
	ctx.expect(bare_share(cold, constants) > bare_wetness);

	gse::weather::ground_state frosting = covered_soil(celsius(-10.0), std::nullopt);
	gse::weather::skin_inputs inputs = surface_inputs(
		world,
		watts_per_square_meter(0.0),
		celsius(-10.0),
		celsius(-10.0)
	);
	inputs.air_vapour = 0.5 * (gse::weather::saturation_specific_humidity_over_ice(celsius(-10.0), inputs.surface_pressure, share) + gse::weather::saturation_specific_humidity(
		celsius(-10.0),
		inputs.surface_pressure,
		share
	));
	ctx.expect(
		balance_alone(frosting, inputs, constants).cell.evaporation < gse::weather::mass_flux{}
	);
}

auto gse::tests::weather_column::deposit_changes_phase_no_further_than_melting(test::context& ctx) -> void {
	const gse::weather::model_constants constants{};
	const gse::weather::areal_heat_capacity top = constants.soil.heat_capacity * constants.soil.top_layer;
	const gse::weather::mass_per_area lying = kilograms(0.1) / square_meters(1.0);
	const gse::weather::mass_per_area water_slack = kilograms(1e-12) / square_meters(1.0);

	gse::weather::ground_state thawing = covered_soil(
		gse::weather::melting_point() + kelvins(0.01),
		std::nullopt
	);
	std::get<gse::weather::soil_ground>(thawing).surface.ice = lying;
	const gse::weather::energy_per_area thawing_heat = gse::weather::ground_heat(
		thawing,
		constants
	);
	const gse::weather::deposition thawed_deposit = gse::weather::settle_deposit(
		std::get<gse::weather::soil_ground>(thawing),
		{},
		celsius(2.0),
		constants
	);
	const gse::weather::soil_ground& thawed = std::get<gse::weather::soil_ground>(thawing);
	ctx.expect_near(thawed.temperature.front(), gse::weather::melting_point(), kelvins(1e-9));
	ctx.expect_near(
		thawed.surface.liquid,
		top * kelvins(0.01) / gse::weather::latent_heat_of_fusion(),
		water_slack
	);
	ctx.expect_near(thawed_deposit.frozen, -thawed.surface.liquid, water_slack);
	ctx.expect_near(thawed.surface.liquid + thawed.surface.ice, lying, water_slack);
	ctx.expect_near(gse::weather::ground_heat(thawing, constants) / thawing_heat, 1.0, 1e-12);

	gse::weather::ground_state freezing = covered_soil(
		gse::weather::melting_point() - kelvins(0.01),
		std::nullopt
	);
	std::get<gse::weather::soil_ground>(freezing).surface.liquid = lying;
	const gse::weather::energy_per_area freezing_heat = gse::weather::ground_heat(
		freezing,
		constants
	);
	const gse::weather::deposition frozen_deposit = gse::weather::settle_deposit(
		std::get<gse::weather::soil_ground>(freezing),
		{},
		celsius(-2.0),
		constants
	);
	const gse::weather::soil_ground& frozen = std::get<gse::weather::soil_ground>(freezing);
	ctx.expect_near(frozen.temperature.front(), gse::weather::melting_point(), kelvins(1e-9));
	ctx.expect_near(
		frozen.surface.ice,
		top * kelvins(0.01) / gse::weather::latent_heat_of_fusion(),
		water_slack
	);
	ctx.expect_near(frozen_deposit.frozen, frozen.surface.ice, water_slack);
	ctx.expect_near(frozen.surface.liquid + frozen.surface.ice, lying, water_slack);
	ctx.expect_near(gse::weather::ground_heat(freezing, constants) / freezing_heat, 1.0, 1e-12);
}

auto gse::tests::weather_column::evaporation_takes_from_the_deposit_first(test::context& ctx) -> void {
	const gse::weather::model_constants constants{};
	const gse::weather::mass_per_area water_slack = kilograms(1e-12) / square_meters(1.0);
	gse::weather::ground_state ground = covered_soil(celsius(-5.0), std::nullopt);
	gse::weather::soil_ground& soil = std::get<gse::weather::soil_ground>(ground);
	soil.surface = {
		.liquid = kilograms(0.03) / square_meters(1.0),
		.ice = kilograms(0.02) / square_meters(1.0),
	};
	const std::array<gse::weather::mass_per_area, gse::weather::soil_layers> soil_water = soil.water;
	const gse::weather::mass_per_area water_before = gse::weather::ground_water(ground);
	const gse::weather::energy_per_area heat_before = gse::weather::ground_heat(ground, constants);
	const temperature_t<double> top_before = soil.temperature.front();

	const gse::weather::deposition first = gse::weather::settle_deposit(
		soil,
		{ .store = kilograms(0.04) / square_meters(1.0) },
		celsius(-5.0),
		constants
	);
	ctx.expect_near(first.drawn, kilograms(0.04) / square_meters(1.0), water_slack);
	ctx.expect_eq(soil.surface.liquid, gse::weather::mass_per_area{});
	ctx.expect_near(soil.surface.ice, kilograms(0.01) / square_meters(1.0), water_slack);
	ctx.expect(soil.water == soil_water);
	ctx.expect(soil.temperature.front() < top_before);
	ctx.expect_near(
		water_before - gse::weather::ground_water(ground),
		kilograms(0.04) / square_meters(1.0),
		water_slack
	);
	ctx.expect_near(gse::weather::ground_heat(ground, constants) / heat_before, 1.0, 1e-12);

	const gse::weather::mass_per_area from_top = kilograms(0.04) / square_meters(1.0);
	const gse::weather::deposition second = gse::weather::settle_deposit(
		soil,
		{ .store = kilograms(0.01) / square_meters(1.0), .soil = from_top },
		celsius(-5.0),
		constants
	);
	ctx.expect_near(second.drawn, kilograms(0.01) / square_meters(1.0), water_slack);
	ctx.expect_eq(soil.surface.ice, gse::weather::mass_per_area{});
	ctx.expect_near(soil.water.front(), soil_water.front() - from_top, water_slack);
	ctx.expect(
		std::ranges::equal(soil.water | std::views::drop(1), soil_water | std::views::drop(1))
	);
}

auto gse::tests::weather_column::snow_buries_the_deposit(test::context& ctx) -> void {
	const gse::weather::model_constants constants{};
	const gse::weather::mass_per_area snowfall = kilograms(1.0) / square_meters(1.0);
	gse::weather::ground_state ground = covered_soil(celsius(-5.0), std::nullopt);
	std::get<gse::weather::soil_ground>(ground).surface = {
		.liquid = kilograms(0.02) / square_meters(1.0),
		.ice = kilograms(0.03) / square_meters(1.0),
	};
	const gse::weather::mass_per_area water_before = gse::weather::ground_water(ground);
	const gse::weather::energy_per_area heat_before = gse::weather::ground_heat(ground, constants);

	const gse::weather::mass_per_area runoff = gse::weather::receive_precipitation(
		ground,
		{ .snow = snowfall },
		constants,
		column_step()
	);
	const gse::weather::surface_water left = gse::weather::surface_water_of(ground);
	ctx.expect_eq(left.liquid, gse::weather::mass_per_area{});
	ctx.expect_eq(left.ice, gse::weather::mass_per_area{});
	ctx.expect(gse::weather::snow_of(ground).has_value());
	ctx.expect_near(
		gse::weather::ground_water(ground) - water_before + runoff,
		snowfall,
		kilograms(1e-12) / square_meters(1.0)
	);
	ctx.expect_near(
		gse::weather::ground_heat(ground, constants) - heat_before,
		-gse::weather::latent_heat_of_fusion() * snowfall,
		joules(1e-3) / square_meters(1.0)
	);
}

auto gse::tests::weather_column::open_water_freezes_at_its_freezing_point(test::context& ctx) -> void {
	const gse::weather::model_constants constants{};
	const time_t<double> step = column_step();
	const time_t<double> span = days(2.0);
	const irradiance_t<double> flux = watts_per_square_meter(-200.0);
	const length_t<double> depth = meters(10.0);
	const temperature_difference_t<double> warmth = kelvins(0.5);
	gse::weather::ground_state sea = gse::weather::open_water_ground{
		.temperature = constants.sea_ice.freezing_point + warmth,
		.depth = depth,
	};
	ctx.expect(gse::weather::bare_surface_of(sea) == gse::weather::skin_surface::open_water);
	const gse::weather::energy_per_area before = gse::weather::ground_heat(sea, constants);

	for (time_t<double> at = hours(0.0); at < span; at += step) {
		gse::weather::heat_ground(sea, flux, constants, step);
	}

	const gse::weather::mass_per_area expected = (-flux * span - constants.open_water.heat_capacity * depth * warmth) / gse::weather::latent_heat_of_fusion();
	ctx.expect(std::get<gse::weather::open_water_ground>(sea).ice.has_value());
	ctx.expect_eq(
		std::get<gse::weather::open_water_ground>(sea).temperature,
		constants.sea_ice.freezing_point
	);
	ctx.expect_near(gse::weather::sea_ice_of(sea) / expected, 1.0, 1e-9);
	ctx.expect_near(
		(gse::weather::ground_heat(sea, constants) - before) / (flux * span),
		1.0,
		1e-9
	);
	ctx.expect(gse::weather::bare_surface_of(sea) == gse::weather::skin_surface::frozen);
	ctx.expect_eq(gse::weather::ground_water(sea), gse::weather::mass_per_area{});
}

auto gse::tests::weather_column::snow_on_ice_melted_from_below_goes_to_the_sea(test::context& ctx) -> void {
	const gse::weather::model_constants constants{};
	const time_t<double> step = column_step();
	const irradiance_t<double> flux = watts_per_square_meter(600.0);
	const gse::weather::mass_per_area lying = kilograms(0.5) / square_meters(1.0);
	const gse::weather::snowpack ripe{
		.water = lying,
		.enthalpy = -gse::weather::latent_heat_of_fusion() * (kilograms(0.05) / square_meters(1.0)),
		.density = kilograms_per_cubic_meter(300.0),
		.albedo = 0.7,
	};
	gse::weather::ground_state sea = frozen_sea(
		kilograms(0.01) / square_meters(1.0),
		ripe,
		constants
	);
	ctx.expect(gse::weather::bare_surface_of(sea) == gse::weather::skin_surface::frozen);
	const gse::weather::energy_per_area heat_before = gse::weather::ground_heat(sea, constants);
	const gse::weather::mass_per_area water_before = gse::weather::ground_water(sea);

	const gse::weather::mass_per_area shed = gse::weather::heat_ground(sea, flux, constants, step);

	ctx.expect(gse::weather::bare_surface_of(sea) == gse::weather::skin_surface::open_water);
	ctx.expect(!gse::weather::snow_of(sea).has_value());
	ctx.expect_eq(gse::weather::sea_ice_of(sea), gse::weather::mass_per_area{});
	ctx.expect(
		std::get<gse::weather::open_water_ground>(sea).temperature > constants.sea_ice.freezing_point
	);
	ctx.expect_near(shed, lying, kilograms(1e-12) / square_meters(1.0));
	ctx.expect_near(
		water_before - gse::weather::ground_water(sea),
		shed,
		kilograms(1e-12) / square_meters(1.0)
	);
	ctx.expect_near(
		(gse::weather::ground_heat(sea, constants) - heat_before) / (flux * step),
		1.0,
		1e-9
	);
}

auto gse::tests::weather_column::sea_ice_grows_in_the_cold_and_melts_in_the_sun(test::context& ctx) -> void {
	const gse::weather::column_world world = earth_world();
	const gse::weather::model_constants constants{};
	const gse::weather::mass_per_area start = kilograms(300.0) / square_meters(1.0);
	gse::weather::ground_state sea = frozen_sea(start, std::nullopt, constants);

	weather_the_ice(
		ctx,
		sea,
		surface_inputs(
			world,
			watts_per_square_meter(-40.0),
			constants.sea_ice.freezing_point,
			celsius(-25.0)
		),
		constants,
		days(5.0)
	);
	const gse::weather::mass_per_area grown = gse::weather::sea_ice_of(sea);
	ctx.expect(grown > start);
	ctx.expect_eq(
		std::get<gse::weather::open_water_ground>(sea).temperature,
		constants.sea_ice.freezing_point
	);

	weather_the_ice(
		ctx,
		sea,
		surface_inputs(
			world,
			watts_per_square_meter(350.0),
			gse::weather::melting_point(),
			celsius(5.0)
		),
		constants,
		days(1.0)
	);
	ctx.expect(gse::weather::sea_ice_of(sea) < grown);
	ctx.expect(gse::weather::sea_ice_of(sea) > gse::weather::mass_per_area{});
}

auto gse::tests::weather_column::snow_on_sea_ice_slows_its_growth(test::context& ctx) -> void {
	const gse::weather::column_world world = earth_world();
	const gse::weather::model_constants constants{};
	const gse::weather::mass_per_area start = kilograms(300.0) / square_meters(1.0);
	const gse::weather::skin_inputs cold = surface_inputs(
		world,
		watts_per_square_meter(-40.0),
		celsius(-20.0),
		celsius(-25.0)
	);
	gse::weather::ground_state bare = frozen_sea(start, std::nullopt, constants);
	gse::weather::ground_state covered = frozen_sea(
		start,
		cold_pack(kilograms(30.0) / square_meters(1.0), celsius(-20.0), constants),
		constants
	);

	weather_the_ice(ctx, bare, cold, constants, days(3.0));
	weather_the_ice(ctx, covered, cold, constants, days(3.0));

	const gse::weather::mass_per_area bare_growth = gse::weather::sea_ice_of(bare) - start;
	const gse::weather::mass_per_area covered_growth = gse::weather::sea_ice_of(covered) - start;
	ctx.expect(covered_growth > gse::weather::mass_per_area{});
	ctx.expect(covered_growth < bare_growth);
	ctx.expect(gse::weather::snow_of(covered).has_value());
	if (const std::optional<gse::weather::snowpack> lying = gse::weather::snow_of(covered)) {
		ctx.expect(
			gse::weather::temperature_of(*lying, constants.snow) < constants.sea_ice.freezing_point
		);
	}
}

auto gse::tests::weather_column::open_water_evaporates_over_liquid_below_freezing(test::context& ctx) -> void {
	const gse::weather::column_world world = earth_world();
	gse::weather::skin_inputs inputs = surface_inputs(
		world,
		watts_per_square_meter(0.0),
		celsius(-5.0),
		celsius(-5.0)
	);
	inputs.ground = {
		.anchor = celsius(-5.0),
		.conductance = watts_per_square_meter(10.0) / kelvins(1.0),
	};

	inputs.surface = gse::weather::skin_surface::open_water;
	const gse::weather::skin_balance over_water = gse::weather::balance_skin(inputs);
	inputs.surface = gse::weather::skin_surface::soil;
	const gse::weather::skin_balance over_soil = gse::weather::balance_skin(inputs);
	inputs.surface = gse::weather::skin_surface::frozen;
	const gse::weather::skin_balance over_ice = gse::weather::balance_skin(inputs);

	ctx.expect(over_water.skin < gse::weather::melting_point());
	ctx.expect(over_water.evaporation > over_soil.evaporation);
	ctx.expect_near(
		over_soil.evaporation,
		over_ice.evaporation,
		kilograms(1e-15) / square_meters(1.0) / seconds(1.0)
	);
	ctx.expect_near(
		over_water.emitted + over_water.sensible + over_water.latent + over_water.ground,
		inputs.absorbed,
		watts_per_square_meter(1e-9)
	);
}

auto gse::tests::weather_column::sea_column_closes_its_budgets_through_a_freeze(test::context& ctx) -> void {
	const gse::weather::column_world world = earth_world();
	const gse::weather::large_scale_state state = chilled_state(world, kelvins(35.0));
	const gse::weather::model_constants constants{};
	const time_t<double> span = days(30.0);

	gse::weather::column sea = standing_column(40, world, state, constants);
	sea.base.ground = gse::weather::open_water_ground{
		.temperature = constants.sea_ice.freezing_point + kelvins(0.2),
		.depth = meters(10.0),
	};
	gse::weather::open_interval(sea, world, constants);
	run_column(sea, world, state, constants, hours(0.0), span);

	const gse::weather::mass_per_area ice = gse::weather::sea_ice_of(sea.base.ground);
	ctx.expect(ice > gse::weather::mass_per_area{});
	ctx.expect(sea.base.budget.sea_ice_grown > gse::weather::mass_per_area{});
	ctx.expect_near(
		sea.base.budget.sea_ice_grown - sea.base.budget.sea_ice_melted,
		ice,
		kilograms(1e-9) / square_meters(1.0)
	);
	expect_budgets_close(ctx, sea, world, constants, span);
}

auto gse::tests::weather_column::rain_wets_the_surface_spills_and_evaporates_first(test::context& ctx) -> void {
	const gse::weather::model_constants constants{};
	const gse::weather::mass_per_area water_slack = kilograms(1e-12) / square_meters(1.0);
	const gse::weather::mass_per_area rain = kilograms(1.0) / square_meters(1.0);
	const gse::weather::mass_per_area dried = kilograms(0.05) / square_meters(1.0);
	gse::weather::ground_state ground = covered_soil(celsius(10.0), std::nullopt);
	const gse::weather::soil_ground& soil = std::get<gse::weather::soil_ground>(ground);
	const gse::weather::mass_per_area capacity = gse::weather::interception_capacity(constants);
	const gse::weather::mass_per_area soil_before = gse::weather::soil_water_of(soil);
	const gse::weather::mass_per_area water_before = gse::weather::ground_water(ground);
	const double dry_wetness = bare_share(ground, constants);

	const gse::weather::mass_per_area runoff = gse::weather::receive_precipitation(
		ground,
		{ .rain = rain },
		constants,
		column_step()
	);
	ctx.expect(runoff >= gse::weather::mass_per_area{});
	ctx.expect_near(soil.surface.liquid, capacity, water_slack);
	ctx.expect_near(
		gse::weather::soil_water_of(soil) - soil_before + runoff,
		rain - capacity,
		water_slack
	);
	ctx.expect_near(gse::weather::ground_water(ground) - water_before + runoff, rain, water_slack);
	ctx.expect_near(bare_share(ground, constants), 1.0, 1e-12);
	ctx.expect(dry_wetness < 1.0);

	const std::array<gse::weather::mass_per_area, gse::weather::soil_layers> soil_wetted = soil.water;
	const gse::weather::deposition drying = gse::weather::settle_deposit(
		std::get<gse::weather::soil_ground>(ground),
		{ .store = dried },
		celsius(15.0),
		constants
	);
	ctx.expect_near(drying.drawn, dried, water_slack);
	ctx.expect_eq(drying.frozen, gse::weather::mass_per_area{});
	ctx.expect_near(soil.surface.liquid, capacity - dried, water_slack);
	ctx.expect(soil.water == soil_wetted);
}

auto gse::tests::weather_column::freezing_rain_glazes_a_frozen_surface(test::context& ctx) -> void {
	const gse::weather::model_constants constants{};
	const gse::weather::mass_per_area water_slack = kilograms(1e-12) / square_meters(1.0);
	const gse::weather::mass_per_area glaze = kilograms(0.1) / square_meters(1.0);
	gse::weather::ground_state ground = covered_soil(celsius(-5.0), std::nullopt);
	const gse::weather::soil_ground& soil = std::get<gse::weather::soil_ground>(ground);
	const gse::weather::energy_per_area heat_before = gse::weather::ground_heat(ground, constants);
	const gse::weather::mass_per_area water_before = gse::weather::ground_water(ground);

	const gse::weather::mass_per_area drained = gse::weather::receive_precipitation(
		ground,
		{ .freezing_rain = glaze },
		constants,
		column_step()
	);
	ctx.expect_near(soil.surface.liquid, glaze, water_slack);
	const gse::weather::deposition frozen = gse::weather::settle_deposit(
		std::get<gse::weather::soil_ground>(ground),
		{},
		celsius(-5.0),
		constants
	);

	ctx.expect_near(frozen.frozen, glaze, water_slack);
	ctx.expect_near(soil.surface.ice, glaze, water_slack);
	ctx.expect_eq(soil.surface.liquid, gse::weather::mass_per_area{});
	ctx.expect(soil.temperature.front() > celsius(-5.0));
	ctx.expect(soil.temperature.front() < gse::weather::melting_point());
	ctx.expect_near(gse::weather::ground_heat(ground, constants) / heat_before, 1.0, 1e-12);
	ctx.expect_near(
		gse::weather::ground_water(ground) - water_before + drained,
		glaze,
		water_slack
	);
}

auto gse::tests::weather_column::one_partly_cloudy_layer_radiates_as_its_clear_and_cloudy_columns(test::context& ctx) -> void {
	const gse::weather::column_world world = earth_world();
	gse::weather::model_constants constants{};
	constants.radiation.rayleigh_backscatter = 0.0;
	const time_t<double> step = column_step();
	const std::size_t cloudy = 12;
	const double fraction = 0.35;
	const double in_cloud = 4.0e-4;
	const std::array lights{
		gse::weather::star_light{
			.zenith_cosine = 0.6,
			.normal_irradiance = watts_per_square_meter(1361.0),
		},
	};

	const auto lit = [&](const double layer_fraction) {
		gse::weather::column standing = standing_column(40, world, resting_state(world), constants);
		standing.air.cloud_fraction[cloudy] = layer_fraction;
		standing.air.cloud_water[cloudy] = in_cloud * layer_fraction;
		return gse::weather::radiate(standing, world, lights, constants, hours(0.0), step);
	};
	const gse::weather::radiative_exchange partial = lit(fraction);
	const gse::weather::radiative_exchange clear = lit(0.0);
	const gse::weather::radiative_exchange overcast = lit(1.0);

	ctx.expect(overcast.surface_sunlight < clear.surface_sunlight * 0.8);
	for (const auto member : { &gse::weather::radiative_exchange::sunlight_out, &gse::weather::radiative_exchange::surface_sunlight, &gse::weather::radiative_exchange::longwave_out, &gse::weather::radiative_exchange::surface_longwave_down }) {
		ctx.expect_near(
			partial.*member,
			clear.*member * (1.0 - fraction) + overcast.*member * fraction,
			watts_per_square_meter(1e-9)
		);
	}
}

auto gse::tests::weather_column::black_cloud_hides_the_sun_from_the_cover_it_reports(test::context& ctx) -> void {
	const gse::weather::column_world world = earth_world();
	gse::weather::model_constants constants{};
	constants.radiation.rayleigh_backscatter = 0.0;
	constants.radiation.cloud_backscatter = 0.0;
	constants.radiation.ice_asymmetry_base = 1.0;
	constants.radiation.ice_asymmetry_slope = per_meter(0.0);
	constants.radiation.cloud_shortwave_absorption = 1.0e6;
	constants.soil.albedo = 0.0;
	const time_t<double> step = column_step();
	const std::array lights{
		gse::weather::star_light{
			.zenith_cosine = 0.7,
			.normal_irradiance = watts_per_square_meter(1361.0),
		},
	};

	gse::weather::column bare = standing_column(40, world, resting_state(world), constants);
	const gse::weather::radiative_exchange clear = gse::weather::radiate(
		bare,
		world,
		lights,
		constants,
		hours(0.0),
		step
	);

	gse::weather::column clouded = standing_column(40, world, resting_state(world), constants);
	for (const auto [layer, fraction] : { std::pair{ 5uz, 0.3 }, std::pair{ 6uz, 0.5 }, std::pair{ 7uz, 0.2 }, std::pair{ 15uz, 0.4 }, std::pair{ 25uz, 0.2 }, std::pair{ 26uz, 0.6 } }) {
		clouded.air.cloud_fraction[layer] = fraction;
		clouded.air.cloud_water[layer] = 1.0e-4 * fraction;
	}
	const gse::weather::radiative_exchange lit = gse::weather::radiate(
		clouded,
		world,
		lights,
		constants,
		hours(0.0),
		step
	);
	const double cover = gse::weather::cloud_cover(clouded.air.cloud_fraction);

	ctx.expect(cover > 0.6);
	ctx.expect(cover < 1.0);
	ctx.expect_near(
		lit.surface_sunlight,
		clear.surface_sunlight * (1.0 - cover),
		watts_per_square_meter(1e-9)
	);
	ctx.expect_near(lit.sunlight_out, watts_per_square_meter(0.0), watts_per_square_meter(1e-9));
}

auto gse::tests::weather_column::sunlight_follows_the_star_through_the_held_clear_path(test::context& ctx) -> void {
	const gse::weather::column_world world = earth_world();
	const gse::weather::model_constants constants{};
	const time_t<double> step = column_step();
	const auto shining = [](const double cosine) {
		return std::array{
			gse::weather::star_light{
				.zenith_cosine = cosine,
				.normal_irradiance = watts_per_square_meter(1361.0),
			},
		};
	};

	gse::weather::column standing = standing_column(40, world, resting_state(world), constants);
	gse::weather::radiate(standing, world, shining(0.6), constants, hours(0.0), step);
	gse::weather::column fresh = standing;
	fresh.base.radiation.interval.reset();
	for (double& vapour : standing.air.vapour) {
		vapour *= 2.0;
	}
	const gse::weather::radiative_exchange low = gse::weather::radiate(
		standing,
		world,
		shining(0.3),
		constants,
		step,
		step
	);
	const gse::weather::radiative_exchange measured = gse::weather::radiate(
		fresh,
		world,
		shining(0.3),
		constants,
		step,
		step
	);
	const gse::weather::radiative_exchange set = gse::weather::radiate(
		standing,
		world,
		shining(0.0),
		constants,
		step * 2.0,
		step
	);

	ctx.expect_near(low.sunlight_in, measured.sunlight_in, watts_per_square_meter(1e-9));
	ctx.expect_near(low.sunlight_out, measured.sunlight_out, watts_per_square_meter(1e-9));
	ctx.expect_near(low.surface_sunlight, measured.surface_sunlight, watts_per_square_meter(1e-9));
	ctx.expect_eq(set.sunlight_in, watts_per_square_meter(0.0));
	ctx.expect_eq(set.surface_sunlight, watts_per_square_meter(0.0));

	gse::weather::column risen = standing_column(40, world, resting_state(world), constants);
	gse::weather::radiate(risen, world, shining(0.0), constants, hours(0.0), step);
	const gse::weather::radiative_exchange sunrise = gse::weather::radiate(
		risen,
		world,
		shining(0.6),
		constants,
		step,
		step
	);
	ctx.expect_near(
		sunrise.sunlight_in,
		watts_per_square_meter(816.6),
		watts_per_square_meter(1e-9)
	);
	ctx.expect(sunrise.surface_sunlight > watts_per_square_meter(0.0));
}

auto gse::tests::weather_column::full_radiation_returns_at_the_next_interval(test::context& ctx) -> void {
	const gse::weather::column_world world = earth_world();
	const gse::weather::model_constants constants{};
	const time_t<double> step = column_step();
	const time_t<double> interval = constants.radiation.interval;

	gse::weather::column standing = standing_column(40, world, resting_state(world), constants);
	gse::weather::radiate(standing, world, {}, constants, hours(0.0), step);
	gse::weather::column undoubled = standing;
	for (double& vapour : standing.air.vapour) {
		vapour *= 2.0;
	}
	const gse::weather::radiative_exchange held = gse::weather::radiate(
		standing,
		world,
		{},
		constants,
		interval - step,
		step
	);
	const gse::weather::radiative_exchange reference = gse::weather::radiate(
		undoubled,
		world,
		{},
		constants,
		interval - step,
		step
	);
	const gse::weather::radiative_exchange renewed = gse::weather::radiate(
		standing,
		world,
		{},
		constants,
		interval,
		step
	);

	ctx.expect_eq(held.longwave_out, reference.longwave_out);
	ctx.expect_eq(held.surface_longwave_down, reference.surface_longwave_down);
	ctx.expect(renewed.surface_longwave_down > held.surface_longwave_down);
	ctx.expect(renewed.longwave_out < held.longwave_out);
}

auto gse::tests::weather_column::longwave_within_an_interval_carries_a_warming_skin_and_closes(test::context& ctx) -> void {
	const gse::weather::column_world world = earth_world();
	const gse::weather::model_constants constants{};
	const time_t<double> step = column_step();
	const std::array lights{
		gse::weather::star_light{
			.zenith_cosine = 0.6,
			.normal_irradiance = watts_per_square_meter(1361.0),
		},
	};

	gse::weather::column standing = standing_column(40, world, resting_state(world), constants);
	const gse::weather::radiative_exchange opening = gse::weather::radiate(
		standing,
		world,
		lights,
		constants,
		hours(0.0),
		step
	);
	gse::weather::set_skins(standing.base, standing.base.bare_skin + kelvins(5.0));

	const gse::weather::air_content before = gse::weather::content_of(standing.air, world);
	const gse::weather::radiative_exchange warmed = gse::weather::radiate(
		standing,
		world,
		lights,
		constants,
		step,
		step
	);
	const gse::weather::air_content after = gse::weather::content_of(standing.air, world);

	const temperature_t<double> skin = standing.base.bare_skin;
	const irradiance_t<double> kept = (warmed.sunlight_in - warmed.sunlight_out - warmed.longwave_out) - (warmed.surface_sunlight + warmed.surface_longwave_down - warmed.surface_longwave_up);
	ctx.expect_near((after.energy - before.energy) / (kept * step), 1.0, 1e-9);
	ctx.expect_near(
		warmed.surface_longwave_up,
		gse::weather::stefan_boltzmann() * skin * skin * skin * skin,
		watts_per_square_meter(1e-9)
	);
	ctx.expect(warmed.longwave_out > opening.longwave_out);
	ctx.expect(
		warmed.longwave_out - opening.longwave_out < warmed.surface_longwave_up - opening.surface_longwave_up
	);
}

auto gse::tests::weather_column::cloud_formed_within_an_interval_shades_the_surface_at_once(test::context& ctx) -> void {
	const gse::weather::column_world world = earth_world();
	const gse::weather::model_constants constants{};
	gse::weather::model_constants every_step = constants;
	const time_t<double> step = column_step();
	every_step.radiation.interval = step;
	const std::size_t cloudy = 12;
	const double fraction = 0.6;
	const std::array lights{
		gse::weather::star_light{
			.zenith_cosine = 0.6,
			.normal_irradiance = watts_per_square_meter(1361.0),
		},
	};

	gse::weather::column standing = standing_column(40, world, resting_state(world), constants);
	const gse::weather::radiative_exchange opening = gse::weather::radiate(
		standing,
		world,
		lights,
		constants,
		hours(0.0),
		step
	);
	standing.air.cloud_fraction[cloudy] = fraction;
	standing.air.cloud_water[cloudy] = 4.0e-4 * fraction;
	gse::weather::column reference = standing;

	const gse::weather::radiative_exchange within = gse::weather::radiate(
		standing,
		world,
		lights,
		constants,
		step,
		step
	);
	const gse::weather::radiative_exchange measured = gse::weather::radiate(
		reference,
		world,
		lights,
		every_step,
		step,
		step
	);

	ctx.expect(within.surface_sunlight < opening.surface_sunlight * 0.9);
	ctx.expect_near(
		within.surface_sunlight,
		measured.surface_sunlight,
		watts_per_square_meter(1e-9)
	);
	ctx.expect_near(within.sunlight_out, measured.sunlight_out, watts_per_square_meter(1e-9));
	ctx.expect(within.surface_longwave_down > opening.surface_longwave_down);
	ctx.expect_near(
		within.surface_longwave_down,
		measured.surface_longwave_down,
		watts_per_square_meter(1e-3)
	);
	ctx.expect_near(within.longwave_out, measured.longwave_out, watts_per_square_meter(1e-3));
}

auto gse::tests::weather_column::frost_takes_no_more_vapour_than_the_air_holds(test::context& ctx) -> void {
	const gse::weather::column_world world = earth_world();
	const gse::weather::model_constants constants{};
	const temperature_t<double> skin = kelvins(236.0);
	gse::weather::ground_state sea = frozen_sea(
		kilograms(2000.0) / square_meters(1.0),
		std::nullopt,
		constants
	);
	gse::weather::skin_inputs inputs = surface_inputs(
		world,
		watts_per_square_meter(-400.0),
		skin,
		kelvins(254.0)
	);
	inputs.step = minutes(30.0);

	const gse::weather::skin_balance balance = balance_alone(sea, inputs, constants).cell;
	ctx.expect(skin - balance.skin > kelvins(10.0));
	ctx.expect(balance.evaporation < gse::weather::mass_flux{});
	ctx.expect(inputs.air_vapour + balance.evaporation * inputs.step / inputs.air_capacity >= 0.0);
}

auto gse::tests::weather_column::surface_emission_is_shared_between_the_air_and_space(test::context& ctx) -> void {
	const gse::weather::column_world world = earth_world();
	const gse::weather::model_constants constants{};
	const time_t<double> step = column_step();

	gse::weather::column clear = standing_column(40, world, resting_state(world), constants);
	const gse::weather::radiative_exchange clear_lit = gse::weather::radiate(
		clear,
		world,
		{},
		constants,
		hours(0.0),
		step
	);
	const gse::weather::longwave_spectrum& spectrum = *clear.work.spectral.spectrum;
	const std::size_t bins = spectrum.wavenumbers.size();
	const gse::weather::planck_rows skin = gse::weather::planck_rows_of(
		spectrum,
		gse::weather::radiating_skin(clear.base, constants)
	);
	double escaping = 0.0;
	for (std::size_t bin = 0; bin < bins; ++bin) {
		escaping += gse::weather::planck_share(skin, bin) * column_transmittance(clear, bins, bin);
	}
	ctx.expect_near(
		clear_lit.surface_emission_escaping / clear_lit.surface_longwave_up,
		escaping,
		1e-12
	);

	gse::weather::column cloudy = standing_column(40, world, resting_state(world), constants);
	cloudy.air.cloud_water[6] = 3.0e-4;
	cloudy.air.cloud_fraction[6] = 0.6;
	cloudy.air.cloud_ice[20] = 1.0e-4;
	cloudy.air.cloud_fraction[20] = 0.3;
	const gse::weather::radiative_exchange cloudy_lit = gse::weather::radiate(
		cloudy,
		world,
		{},
		constants,
		hours(0.0),
		step
	);
	const irradiance_t<double> taken = std::ranges::fold_left(
		cloudy.work.surface_emission_absorbed,
		irradiance_t<double>{},
		std::plus{}
	);
	ctx.expect_near(
		(taken + cloudy_lit.surface_emission_escaping) / cloudy_lit.surface_longwave_up,
		1.0,
		1e-12
	);
	ctx.expect(std::ranges::all_of(
		cloudy.work.surface_emission_absorbed,
		[](const irradiance_t<double> absorbed) {
			return absorbed >= irradiance_t<double>{};
		}
	));
	ctx.expect(cloudy_lit.surface_emission_escaping < clear_lit.surface_emission_escaping);
}

auto gse::tests::weather_column::longwave_down_splits_into_dry_gas_vapour_and_cloud(test::context& ctx) -> void {
	const gse::weather::column_world world = earth_world();
	const gse::weather::model_constants constants{};
	const time_t<double> step = column_step();
	const irradiance_t<double> exact = watts_per_square_meter(1e-9);

	gse::weather::column dry = standing_column(40, world, resting_state(world), constants);
	std::ranges::fill(dry.air.vapour, 0.0);
	const gse::weather::radiative_exchange dry_lit = gse::weather::radiate(
		dry,
		world,
		{},
		constants,
		hours(0.0),
		step
	);
	ctx.expect(dry_lit.dry_surface_longwave_down > irradiance_t<double>{});
	ctx.expect_near(dry_lit.clear_surface_longwave_down, dry_lit.dry_surface_longwave_down, exact);
	ctx.expect_near(
		dry_lit.surface_longwave_down,
		dry_lit.clear_surface_longwave_down,
		watts_per_square_meter(1e-6)
	);

	gse::weather::column moist = standing_column(40, world, resting_state(world), constants);
	const gse::weather::radiative_exchange moist_lit = gse::weather::radiate(
		moist,
		world,
		{},
		constants,
		hours(0.0),
		step
	);
	ctx.expect(moist_lit.clear_surface_longwave_down > moist_lit.dry_surface_longwave_down);
	ctx.expect_near(
		moist_lit.surface_longwave_down,
		moist_lit.clear_surface_longwave_down,
		watts_per_square_meter(1e-6)
	);

	gse::weather::column cloudy = standing_column(40, world, resting_state(world), constants);
	cloudy.air.cloud_water[6] = 3.0e-4;
	cloudy.air.cloud_fraction[6] = 0.6;
	const gse::weather::radiative_exchange cloudy_lit = gse::weather::radiate(
		cloudy,
		world,
		{},
		constants,
		hours(0.0),
		step
	);
	ctx.expect(cloudy_lit.surface_longwave_down > cloudy_lit.clear_surface_longwave_down);
	ctx.expect_near(
		cloudy_lit.clear_surface_longwave_down,
		moist_lit.clear_surface_longwave_down,
		exact
	);
	ctx.expect_near(
		cloudy_lit.dry_surface_longwave_down,
		moist_lit.dry_surface_longwave_down,
		exact
	);
}

auto gse::tests::weather_column::cloud_phase_split_leaves_the_column_as_it_heats(test::context& ctx) -> void {
	const gse::weather::column_world world = earth_world();
	const gse::weather::model_constants constants{};
	const time_t<double> step = column_step();
	constexpr std::size_t liquid_layer = 6;
	constexpr std::size_t ice_layer = 30;
	const auto clouded = [&](const bool with_ice) {
		gse::weather::column c = standing_column(40, world, resting_state(world), constants);
		c.air.cloud_water[liquid_layer] = 3.0e-4;
		c.air.cloud_fraction[liquid_layer] = 0.6;
		if (with_ice) {
			c.air.cloud_ice[ice_layer] = 2.0e-5;
			c.air.cloud_fraction[ice_layer] = 0.4;
		}
		return c;
	};

	gse::weather::column plain = clouded(true);
	const gse::weather::radiative_exchange plain_lit = gse::weather::radiate(
		plain,
		world,
		{},
		constants,
		hours(0.0),
		step
	);
	gse::weather::column split = clouded(true);
	split.work.spectral.splitting_phases = true;
	const gse::weather::radiative_exchange split_lit = gse::weather::radiate(
		split,
		world,
		{},
		constants,
		hours(0.0),
		step
	);

	ctx.expect(!plain_lit.cloud_phases.has_value());
	ctx.expect(split_lit.cloud_phases.has_value());
	ctx.expect(std::ranges::equal(plain.air.temperature, split.air.temperature));
	ctx.expect(
		std::ranges::equal(
			plain.work.surface_emission_absorbed,
			split.work.surface_emission_absorbed
		)
	);
	ctx.expect(
		std::ranges::equal(plain.work.spectral.cloud_passed, split.work.spectral.cloud_passed)
	);
	ctx.expect(plain_lit.longwave_out == split_lit.longwave_out);
	ctx.expect(plain_lit.surface_longwave_down == split_lit.surface_longwave_down);
	ctx.expect(plain_lit.surface_emission_escaping == split_lit.surface_emission_escaping);
	if (!split_lit.cloud_phases) {
		return;
	}
	const gse::weather::cloud_longwave_split& phases = *split_lit.cloud_phases;
	ctx.expect(phases.ice_top > irradiance_t<double>{});
	ctx.expect(phases.liquid_top > irradiance_t<double>{});
	ctx.expect(phases.liquid_surface > phases.ice_surface);

	const gse::weather::radiative_exchange later = gse::weather::radiate(
		split,
		world,
		{},
		constants,
		hours(1.0),
		step
	);
	ctx.expect(!later.cloud_phases.has_value());

	gse::weather::column liquid_only = clouded(false);
	liquid_only.work.spectral.splitting_phases = true;
	const gse::weather::radiative_exchange liquid_lit = gse::weather::radiate(
		liquid_only,
		world,
		{},
		constants,
		hours(0.0),
		step
	);
	if (!liquid_lit.cloud_phases) {
		ctx.expect(false);
		return;
	}
	ctx.expect_near(
		liquid_lit.cloud_phases->ice_top,
		irradiance_t<double>{},
		watts_per_square_meter(1e-9)
	);
	ctx.expect_near(
		liquid_lit.cloud_phases->ice_surface,
		irradiance_t<double>{},
		watts_per_square_meter(1e-9)
	);
	ctx.expect_near(
		liquid_lit.cloud_phases->liquid_top,
		liquid_lit.clear_longwave_out - liquid_lit.longwave_out,
		watts_per_square_meter(1e-6)
	);
}

auto gse::tests::weather_column::ice_radius_follows_the_tabulated_temperature_rule(test::context& ctx) -> void {
	const gse::weather::radiation_constants constants{};
	const gse::weather::ice_radius_table& table = constants.ice_radius;
	const length_t<double> exact = micrometers(1e-9);

	ctx.expect_near(
		gse::weather::ice_effective_radius(table, kelvins(180.0)),
		micrometers(5.92779),
		exact
	);
	ctx.expect_near(
		gse::weather::ice_effective_radius(table, kelvins(200.0)),
		micrometers(17.6986),
		exact
	);
	ctx.expect_near(
		gse::weather::ice_effective_radius(table, kelvins(230.0)),
		micrometers(40.5552),
		exact
	);
	ctx.expect_near(
		gse::weather::ice_effective_radius(table, kelvins(274.0)),
		micrometers(250.639),
		exact
	);
	ctx.expect_near(
		gse::weather::ice_effective_radius(table, kelvins(200.5)),
		micrometers(0.5 * (17.6986 + 18.6744)),
		exact
	);
	ctx.expect_near(
		gse::weather::ice_effective_radius(table, kelvins(150.0)),
		micrometers(5.92779),
		exact
	);
	ctx.expect_near(
		gse::weather::ice_effective_radius(table, kelvins(290.0)),
		micrometers(250.639),
		exact
	);

	const auto per_gram = [](const gse::weather::mass_absorption absorption) {
		return absorption / (square_meters(1.0) / kilograms(0.001));
	};
	ctx.expect_near(
		per_gram(gse::weather::ice_longwave_absorption(constants, kelvins(200.0))),
		1.66 * (0.005 + 1.0 / 17.6986),
		1e-12
	);
	ctx.expect(
		gse::weather::ice_longwave_absorption(constants, kelvins(200.0)) > gse::weather::ice_longwave_absorption(
			constants,
			kelvins(240.0)
		)
	);
	ctx.expect_near(
		gse::weather::ice_backscatter(constants, kelvins(230.0)),
		0.5 * (1.0 - (0.7661 + 5.851e-4 * 40.5552)),
		1e-12
	);
	ctx.expect(
		gse::weather::ice_backscatter(constants, kelvins(200.0)) > gse::weather::ice_backscatter(
			constants,
			kelvins(260.0)
		)
	);
}

auto gse::tests::weather_column::traced_longwave_depths_are_the_depths_radiation_passes_through(test::context& ctx) -> void {
	const gse::weather::column_world world = earth_world();
	const gse::weather::model_constants constants{};
	constexpr std::size_t cloud_layer = 6;

	gse::weather::column c = standing_column(40, world, resting_state(world), constants);
	c.air.cloud_water[cloud_layer] = 3.0e-4;
	c.air.cloud_ice[cloud_layer] = 5.0e-5;
	c.air.cloud_fraction[cloud_layer] = 0.6;
	gse::weather::radiate(c, world, {}, constants, hours(0.0), column_step());
	gse::weather::column dry = standing_column(40, world, resting_state(world), constants);
	std::ranges::fill(dry.air.vapour, 0.0);
	gse::weather::radiate(dry, world, {}, constants, hours(0.0), column_step());
	const gse::weather::longwave_spectrum& spectrum = *dry.work.spectral.spectrum;
	const std::size_t bins = spectrum.wavenumbers.size();

	for (std::size_t layer = 0; layer < c.air.temperature.size(); ++layer) {
		const gse::weather::longwave_depths depths = gse::weather::longwave_depths_of(
			c,
			world,
			constants.radiation,
			layer
		);
		ctx.expect(depths.dry > 0.0);
		ctx.expect(depths.lines > 0.0);
		ctx.expect(depths.continuum > 0.0);
		ctx.expect_near(
			depths.cloud,
			-std::log(c.work.spectral.cloud_passed[layer]) * c.air.cloud_fraction[layer],
			1e-12
		);

		const gse::weather::longwave_depths dry_depths = gse::weather::longwave_depths_of(
			dry,
			world,
			constants.radiation,
			layer
		);
		const gse::weather::planck_rows rows = gse::weather::planck_rows_of(
			spectrum,
			dry.air.temperature[layer]
		);
		double passed = 0.0;
		for (std::size_t bin = 0; bin < bins; ++bin) {
			passed += gse::weather::planck_share(rows, bin) * dry.base.radiation.gas_transmittance[layer * bins + bin];
		}
		ctx.expect_near(dry_depths.dry, -std::log(passed), 1e-12);
		ctx.expect_near(dry_depths.dry, depths.dry, std::abs(depths.dry) * 1e-3);
		ctx.expect_near(dry_depths.lines, 0.0, 1e-12);
		ctx.expect_near(dry_depths.continuum, 0.0, 1e-12);
	}
	ctx.expect(
		gse::weather::longwave_depths_of(c, world, constants.radiation, cloud_layer).cloud > 0.0
	);
}

auto gse::tests::weather_column::longwave_bins_share_out_the_whole_black_body(test::context& ctx) -> void {
	const std::shared_ptr<const gse::weather::longwave_spectrum> standard = gse::weather::longwave_spectrum_for(
		gse::weather::model_constants{}.radiation.longwave
	);
	const gse::weather::longwave_spectrum& spectrum = *standard;
	const inverse_length spacing = spectrum.wavenumbers[1] - spectrum.wavenumbers[0];
	std::vector<irradiance_t<double>> emitted(spectrum.wavenumbers.size());

	const temperature_t<double> coldest = kelvins(100.0);
	const temperature_t<double> warmest = kelvins(400.0);
	for (temperature_t<double> temperature = coldest; temperature < warmest; temperature += kelvins(3.7)) {
		gse::weather::bin_emission(spectrum, temperature, emitted);
		const irradiance_t<double> black = gse::weather::stefan_boltzmann() * temperature * temperature * temperature * temperature;
		ctx.expect_near(
			std::ranges::fold_left(emitted, irradiance_t<double>{}, std::plus{}) / black,
			1.0,
			1e-12
		);
		ctx.expect(std::ranges::all_of(
			emitted,
			[](const irradiance_t<double> bin) {
				return bin >= irradiance_t<double>{};
			}
		));
	}

	const temperature_t<double> absolute_zero(kelvins(0.0));
	const std::array<temperature_t<double>, 3> peaks{ kelvins(200.0), kelvins(255.0), kelvins(300.0) };
	for (const temperature_t<double> temperature : peaks) {
		gse::weather::bin_emission(spectrum, temperature, emitted);
		const auto brightest = static_cast<std::size_t>(
			std::ranges::max_element(emitted) - emitted.begin()
		);
		const inverse_length wien = per_centimeter(1.9609) * ((temperature - absolute_zero) / kelvins(1.0));
		ctx.expect(abs(spectrum.wavenumbers[brightest] - wien) <= spacing);
	}
}

auto gse::tests::weather_column::carbon_dioxide_band_is_opaque_at_its_centre_in_dry_air(test::context& ctx) -> void {
	const gse::weather::column_world world = earth_world();
	gse::weather::column_world bare = world;
	bare.air.greenhouse = 0.0;
	const gse::weather::model_constants constants{};
	const std::shared_ptr<const gse::weather::longwave_spectrum> standard = gse::weather::longwave_spectrum_for(
		constants.radiation.longwave
	);
	const gse::weather::longwave_spectrum& spectrum = *standard;
	const std::size_t bins = spectrum.wavenumbers.size();
	const std::size_t centre = bin_nearest(
		spectrum,
		constants.radiation.longwave.carbon_dioxide_centre
	);
	const std::size_t window = bin_nearest(spectrum, per_centimeter(1150.0));

	const auto dry_column = [&](const gse::weather::column_world& air) {
		gse::weather::column dry = standing_column(40, air, resting_state(air), constants);
		std::ranges::fill(dry.air.vapour, 0.0);
		gse::weather::radiate(dry, air, {}, constants, hours(0.0), column_step());
		return dry;
	};
	const gse::weather::column earthlike = dry_column(world);
	const gse::weather::column airless = dry_column(bare);

	ctx.expect(column_transmittance(earthlike, bins, centre) < 1.0e-6);
	ctx.expect(column_transmittance(earthlike, bins, window) > 0.999);
	ctx.expect_eq(column_transmittance(airless, bins, centre), 1.0);
}

auto gse::tests::weather_column::carbon_dioxide_wings_reach_beyond_the_published_band(test::context& ctx) -> void {
	const gse::weather::column_world world = earth_world();
	const gse::weather::model_constants constants{};
	gse::weather::model_constants wingless = constants;
	wingless.radiation.longwave.carbon_dioxide_wing = {};
	const std::size_t bins = constants.radiation.longwave.bins;
	const std::size_t beyond = bin_nearest(
		*gse::weather::longwave_spectrum_for(constants.radiation.longwave),
		per_centimeter(900.0)
	);

	const auto dry_column = [&](const gse::weather::model_constants& used) {
		gse::weather::column dry = standing_column(40, world, resting_state(world), used);
		std::ranges::fill(dry.air.vapour, 0.0);
		gse::weather::radiate(dry, world, {}, used, hours(0.0), column_step());
		return column_transmittance(dry, bins, beyond);
	};

	ctx.expect(constants.radiation.longwave.carbon_dioxide_highest < per_centimeter(900.0));
	ctx.expect(dry_column(constants) < 0.99);
	ctx.expect_eq(dry_column(wingless), 1.0);
}

auto gse::tests::weather_column::foreign_continuum_warms_the_window_in_moist_air(test::context& ctx) -> void {
	const gse::weather::column_world world = earth_world();
	const gse::weather::model_constants constants{};
	gse::weather::model_constants selfish = constants;
	selfish.radiation.longwave.foreign_continuum = {};

	const auto surface_down = [&](const gse::weather::model_constants& used) {
		gse::weather::column c = standing_column(40, world, humid_state(world, kelvins(0.0)), used);
		return gse::weather::radiate(c, world, {}, used, hours(0.0), column_step()).clear_surface_longwave_down;
	};

	ctx.expect(surface_down(constants) - surface_down(selfish) > watts_per_square_meter(2.0));
}

auto gse::tests::weather_column::trace_gases_absorb_their_bands_with_the_greenhouse_number(test::context& ctx) -> void {
	const gse::weather::column_world world = earth_world();
	gse::weather::column_world bare = world;
	bare.air.greenhouse = 0.0;
	const gse::weather::model_constants constants{};
	const gse::weather::longwave_constants& longwave = constants.radiation.longwave;
	const std::shared_ptr<const gse::weather::longwave_spectrum> spectrum = gse::weather::longwave_spectrum_for(longwave);
	const std::size_t bins = longwave.bins;
	const std::size_t ozone = bin_nearest(*spectrum, per_centimeter(1030.0));
	const std::size_t methane = bin_nearest(*spectrum, per_centimeter(1300.0));

	const auto dry_column = [&](const gse::weather::column_world& air) {
		gse::weather::column dry = standing_column(40, air, resting_state(air), constants);
		std::ranges::fill(dry.air.vapour, 0.0);
		gse::weather::radiate(dry, air, {}, constants, hours(0.0), column_step());
		return dry;
	};
	const gse::weather::column earthlike = dry_column(world);
	const gse::weather::column airless = dry_column(bare);

	ctx.expect(column_transmittance(earthlike, bins, ozone) < 0.99);
	ctx.expect(column_transmittance(earthlike, bins, methane) < 0.99);
	ctx.expect_eq(column_transmittance(airless, bins, ozone), 1.0);
	ctx.expect_eq(column_transmittance(airless, bins, methane), 1.0);
	for (std::size_t layer = 0; layer < earthlike.air.temperature.size(); ++layer) {
		const gse::weather::absorber_paths paths = gse::weather::absorber_paths_of(
			earthlike,
			world,
			*spectrum,
			layer
		);
		if (gse::weather::layer_pressure(earthlike.air, layer) > longwave.ozone_ceiling) {
			ctx.expect_eq(paths.ozone, gse::weather::mass_per_area{});
		}
		else {
			ctx.expect(paths.ozone > gse::weather::mass_per_area{});
		}
	}
}

auto gse::tests::weather_column::ozone_absorbs_as_lacis_and_hansen_tabulate(test::context& ctx) -> void {
	const gse::weather::ozone_shortwave_fit fit;
	ctx.expect(std::abs(gse::weather::ozone_absorbed(fit, centimeters(1.0)) - 0.04062) < 1.0e-4);
	ctx.expect(std::abs(gse::weather::ozone_absorbed(fit, centimeters(2.0)) - 0.06234) < 1.0e-4);
	ctx.expect_eq(gse::weather::ozone_absorbed(fit, length_t<double>{}), 0.0);
	ctx.expect(std::abs(gse::weather::ozone_magnification(fit, 1.0) - 1.0) < 1.0e-3);
	const length_t<double> column = centimeters(0.3);
	const double overhead = gse::weather::ozone_absorbed(
		fit,
		column * gse::weather::ozone_magnification(fit, 1.0)
	);
	const double slanted = gse::weather::ozone_absorbed(
		fit,
		column * gse::weather::ozone_magnification(fit, 0.3)
	);
	ctx.expect(slanted > overhead);
	ctx.expect(
		std::abs(gse::weather::ozone_above_height(fit, column, length_t<double>{}) / column - 1.0) < 1.0e-12
	);
	ctx.expect(gse::weather::ozone_above_height(fit, column, kilometers(60.0)) < column * 1.0e-3);
}

auto gse::tests::weather_column::ozone_layers_pass_the_whole_column_absorption_and_only_with_ozone(test::context& ctx) -> void {
	const gse::weather::model_constants constants{};
	const gse::weather::radiation_constants& radiation = constants.radiation;
	gse::weather::column_world without = earth_world();
	without.air.ozone_column = length_t<double>{};
	gse::weather::column_world with = without;
	with.air.ozone_column = centimeters(0.3);

	const auto measured = [&](const gse::weather::column_world& air) {
		gse::weather::column c = standing_column(40, air, resting_state(air), constants);
		gse::weather::radiate(c, air, {}, constants, hours(0.0), column_step());
		return c;
	};
	const gse::weather::column bare = measured(without);
	const gse::weather::column ozoned = measured(with);

	for (const double cosine : { 1.0, 0.5, 0.1 }) {
		double passed = 1.0;
		for (std::size_t layer = 0; layer < bare.air.temperature.size(); ++layer) {
			ctx.expect_eq(gse::weather::ozone_transmittance(bare, radiation, layer, cosine), 1.0);
			passed *= gse::weather::ozone_transmittance(ozoned, radiation, layer, cosine);
		}
		const double whole = 1.0 - gse::weather::ozone_absorbed(
			radiation.ozone_shortwave,
			with.air.ozone_column * gse::weather::ozone_magnification(
				radiation.ozone_shortwave,
				cosine
			)
		);
		ctx.expect(std::abs(passed - whole) < 1.0e-12);
		ctx.expect(passed < 1.0);
	}
}

auto gse::tests::weather_column::reflected_light_rises_through_ozone_on_the_lacis_and_hansen_path(test::context& ctx) -> void {
	const gse::weather::model_constants constants{};
	const gse::weather::radiation_constants& radiation = constants.radiation;
	const gse::weather::ozone_shortwave_fit& fit = radiation.ozone_shortwave;
	gse::weather::column_world without = earth_world();
	without.air.ozone_column = length_t<double>{};
	gse::weather::column_world with = without;
	with.air.ozone_column = centimeters(0.3);

	const auto measured = [&](const gse::weather::column_world& air) {
		gse::weather::column c = standing_column(40, air, resting_state(air), constants);
		gse::weather::radiate(c, air, {}, constants, hours(0.0), column_step());
		return c;
	};
	const gse::weather::column bare = measured(without);
	const gse::weather::column ozoned = measured(with);

	for (const double cosine : { 1.0, 0.5, 0.1 }) {
		double rising = 1.0;
		for (std::size_t layer = 0; layer < bare.air.temperature.size(); ++layer) {
			ctx.expect_eq(
				gse::weather::reflected_ozone_transmittance(bare, radiation, layer, cosine),
				1.0
			);
			rising *= gse::weather::reflected_ozone_transmittance(ozoned, radiation, layer, cosine);
		}
		const length_t<double> falling = with.air.ozone_column * gse::weather::ozone_magnification(
			fit,
			cosine
		);
		const double escaping = (1.0 - gse::weather::ozone_absorbed(fit, falling + with.air.ozone_column * fit.reflected_magnification)) / (1.0 - gse::weather::ozone_absorbed(
			fit,
			falling
		));
		ctx.expect(std::abs(rising - escaping) < 1.0e-12);
		ctx.expect(rising < 1.0);
	}
}

auto gse::tests::weather_column::aerosol_layers_hold_the_whole_depth_and_only_with_aerosol(test::context& ctx) -> void {
	const gse::weather::model_constants constants{};
	const gse::weather::aerosol_optics& optics = constants.radiation.aerosol;
	gse::weather::column_world without = earth_world();
	without.air.aerosol_depth = 0.0;
	gse::weather::column_world with = without;
	with.air.aerosol_depth = 0.135;

	const auto measured = [&](const gse::weather::column_world& air) {
		gse::weather::column c = standing_column(40, air, resting_state(air), constants);
		gse::weather::radiate(c, air, {}, constants, hours(0.0), column_step());
		return c;
	};
	const gse::weather::column bare = measured(without);
	const gse::weather::column hazy = measured(with);

	ctx.expect(bare.base.radiation.aerosol_depth.empty());
	const std::vector<double>& depths = hazy.base.radiation.aerosol_depth;
	ctx.expect_eq(depths.size(), hazy.air.temperature.size());
	const double whole = std::ranges::fold_left(depths, 0.0, std::plus{});
	ctx.expect(std::abs(whole / with.air.aerosol_depth - 1.0) < 1.0e-12);
	double below = 0.0;
	for (std::size_t layer = 0; layer < depths.size(); ++layer) {
		ctx.expect(depths[layer] >= 0.0);
		if (hazy.work.edge_height[layer] < optics.scale_height) {
			below += depths[layer];
		}
	}
	ctx.expect(below > 0.5 * with.air.aerosol_depth);
	ctx.expect(depths.back() < depths.front());
}

auto gse::tests::weather_column::aerosol_scatters_and_absorbs_by_its_single_scattering_albedo(test::context& ctx) -> void {
	gse::weather::model_constants constants{};
	gse::weather::column_world without = earth_world();
	without.air.aerosol_depth = 0.0;
	gse::weather::column_world with = without;
	with.air.aerosol_depth = 0.135;

	const auto measured = [&](const gse::weather::column_world& air, const gse::weather::model_constants& model) {
		gse::weather::column c = standing_column(40, air, resting_state(air), model);
		gse::weather::radiate(c, air, {}, model, hours(0.0), column_step());
		return c;
	};
	const gse::weather::column bare = measured(without, constants);
	const gse::weather::column hazy = measured(with, constants);
	const gse::weather::radiation_constants& radiation = constants.radiation;
	const gse::weather::aerosol_optics& optics = radiation.aerosol;
	const double absorbing_share = 1.0 - optics.single_scattering_albedo;
	const double upscatter = gse::weather::aerosol_upscatter(optics);

	for (const double cosine : { 1.0, 0.5, 0.1 }) {
		for (std::size_t layer = 0; layer < bare.air.temperature.size(); ++layer) {
			const gse::weather::layer_optics clear = gse::weather::clear_optics(
				bare,
				radiation,
				layer,
				cosine
			);
			const gse::weather::layer_optics hazed = gse::weather::clear_optics(
				hazy,
				radiation,
				layer,
				cosine
			);
			const double depth = hazy.base.radiation.aerosol_depth[layer];
			ctx.expect(
				std::abs(hazed.scattered - clear.scattered - upscatter * optics.single_scattering_albedo * depth / cosine) < 1.0e-12
			);
			ctx.expect(
				std::abs(hazed.gas / clear.gas - std::exp(-(absorbing_share * depth / cosine))) < 1.0e-12
			);
			ctx.expect(
				std::abs(hazed.rising_gas / clear.rising_gas - std::exp(-(absorbing_share * depth * radiation.ozone_shortwave.reflected_magnification))) < 1.0e-12
			);
			ctx.expect(hazed.reflectance > clear.reflectance);
			ctx.expect(hazed.transmittance < clear.transmittance);
		}
	}

	constants.radiation.aerosol.single_scattering_albedo = 1.0;
	const gse::weather::column white = measured(with, constants);
	for (std::size_t layer = 0; layer < bare.air.temperature.size(); ++layer) {
		ctx.expect_eq(
			gse::weather::clear_optics(white, constants.radiation, layer, 0.5).gas,
			gse::weather::clear_optics(bare, constants.radiation, layer, 0.5).gas
		);
	}
}

auto gse::tests::weather_column::water_rotation_lines_stay_opaque_in_cold_dry_air(test::context& ctx) -> void {
	const gse::weather::column_world world = earth_world();
	const gse::weather::model_constants constants{};
	const std::shared_ptr<const gse::weather::longwave_spectrum> standard = gse::weather::longwave_spectrum_for(
		constants.radiation.longwave
	);
	const gse::weather::longwave_spectrum& spectrum = *standard;
	const std::size_t bins = spectrum.wavenumbers.size();

	gse::weather::column cold = standing_column(
		40,
		world,
		chilled_state(world, kelvins(50.0)),
		constants
	);
	gse::weather::radiate(cold, world, {}, constants, hours(0.0), column_step());
	gse::weather::mass_per_area vapour_path{};
	for (std::size_t layer = 0; layer < cold.air.temperature.size(); ++layer) {
		vapour_path += cold.work.mass[layer] * cold.air.vapour[layer];
	}

	ctx.expect(vapour_path < kilograms(2.0) / square_meters(1.0));
	for (std::size_t bin = 0; spectrum.wavenumbers[bin] <= per_centimeter(300.0); ++bin) {
		ctx.expect(column_transmittance(cold, bins, bin) < std::exp(-1.0));
	}
	ctx.expect(
		column_transmittance(cold, bins, bin_nearest(spectrum, per_centimeter(1000.0))) > 0.9
	);
}

auto gse::tests::weather_column::longwave_bins_converge_on_a_fine_spectrum(test::context& ctx) -> void {
	const gse::weather::column_world world = earth_world();
	const gse::weather::model_constants chosen{};
	gse::weather::model_constants fine = chosen;
	fine.radiation.longwave.bins = 400;
	gse::weather::model_constants crude = chosen;
	crude.radiation.longwave.bins = 5;
	const irradiance_t<double> allowed = watts_per_square_meter(2.0);

	const auto clear_sky = [&](const temperature_difference_t<double> chill, const gse::weather::model_constants& constants) {
		gse::weather::column c = standing_column(40, world, humid_state(world, chill), constants);
		return gse::weather::radiate(c, world, {}, constants, hours(0.0), column_step());
	};
	bool crude_departs = false;
	for (const temperature_difference_t<double> chill : std::array{ kelvins(0.0), kelvins(50.0) }) {
		const gse::weather::radiative_exchange reference = clear_sky(chill, fine);
		const gse::weather::radiative_exchange tried = clear_sky(chill, chosen);
		const gse::weather::radiative_exchange coarse = clear_sky(chill, crude);
		ctx.expect_near(
			tried.clear_surface_longwave_down,
			reference.clear_surface_longwave_down,
			allowed
		);
		ctx.expect_near(tried.clear_longwave_out, reference.clear_longwave_out, allowed);
		crude_departs = crude_departs || abs(coarse.clear_surface_longwave_down - reference.clear_surface_longwave_down) > allowed || abs(coarse.clear_longwave_out - reference.clear_longwave_out) > allowed;
	}
	ctx.expect(crude_departs);
}

auto gse::tests::weather_column::layer_source_holds_its_isothermal_opaque_and_thin_limits(test::context& ctx) -> void {
	const irradiance_t<double> cool = watts_per_square_meter(3.0);
	const irradiance_t<double> warm = watts_per_square_meter(5.0);

	const double half = std::exp(-0.5);
	ctx.expect_near(
		gse::weather::layer_source(warm, warm, 0.5, half),
		warm * (1.0 - half),
		watts_per_square_meter(1e-12)
	);

	const double opaque = 1.0e6;
	ctx.expect_near(
		gse::weather::layer_source(cool, warm, opaque, 0.0),
		cool,
		(warm - cool) * 2.0 / opaque
	);

	const double thin = 1.0e-5;
	ctx.expect_near(
		gse::weather::layer_source(cool, warm, thin, std::exp(-thin)),
		(cool + warm) * (0.5 * thin),
		(cool + warm) * (thin * thin)
	);

	const double threshold = 1.0e-3;
	const irradiance_t<double> below = gse::weather::layer_source(
		cool,
		warm,
		threshold * (1.0 - 1e-9),
		std::exp(-threshold * (1.0 - 1e-9))
	);
	const irradiance_t<double> above = gse::weather::layer_source(
		cool,
		warm,
		threshold * (1.0 + 1e-9),
		std::exp(-threshold * (1.0 + 1e-9))
	);
	ctx.expect_near(below, above, (cool + warm) * (threshold * threshold));
}

auto gse::tests::weather_column::global_grid_longwave_converges_on_a_fine_grid(test::context& ctx) -> void {
	const gse::weather::dynamics_constants global{};
	const std::array grids{
		gse::weather::longwave_probe_grid{
			.name = "global",
			.levels = gse::weather::make_sigma_levels(global.layers, global.level_stretch),
		},
		gse::weather::longwave_probe_grid{
			.name = "fine",
			.levels = gse::weather::make_sigma_levels(200, 1.0),
		},
	};
	const std::size_t bins = gse::weather::model_constants{}.radiation.longwave.bins;
	const std::vector<gse::weather::longwave_probe_result> results = gse::weather::probe_longwave(
		earth_world(),
		grids
	);
	const irradiance_t<double> allowed = watts_per_square_meter(3.0);
	const auto measured = [&](const gse::weather::longwave_probe_result& result) {
		return result.bins == bins && result.absorbers == gse::weather::longwave_absorbers::all;
	};

	std::size_t compared = 0;
	for (const gse::weather::longwave_probe_result& coarse : results | std::views::filter(measured)) {
		if (coarse.grid != "global") {
			continue;
		}
		const auto fine = std::ranges::find_if(
			results,
			[&](const gse::weather::longwave_probe_result& result) {
				return measured(result) && result.grid == "fine" && result.profile == coarse.profile;
			}
		);
		ctx.expect_near(coarse.outgoing, fine->outgoing, allowed);
		ctx.expect_near(coarse.surface_down, fine->surface_down, allowed);
		++compared;
	}
	ctx.expect_eq(compared, std::size_t{ 7 });
}

auto gse::tests::weather_column::held_gas_transmittance_is_the_exponential_of_its_depth(test::context& ctx) -> void {
	const gse::weather::column_world world = earth_world();
	const gse::weather::model_constants constants{};
	const std::shared_ptr<const gse::weather::longwave_spectrum> standard = gse::weather::longwave_spectrum_for(
		constants.radiation.longwave
	);
	const gse::weather::longwave_spectrum& spectrum = *standard;
	const std::size_t bins = spectrum.wavenumbers.size();

	gse::weather::column c = stormy_column(40, world, constants);
	const gse::weather::column measured = c;
	gse::weather::radiate(c, world, {}, constants, hours(0.0), column_step());
	std::size_t opaque = 0;
	std::size_t clear = 0;
	for (std::size_t layer = 0; layer < c.air.temperature.size(); ++layer) {
		const gse::weather::absorber_paths paths = gse::weather::absorber_paths_of(
			measured,
			world,
			spectrum,
			layer
		);
		for (std::size_t bin = 0; bin < bins; ++bin) {
			const double depth = spectrum.lines[bin] * paths.lines + spectrum.continuum[bin] * paths.continuum + spectrum.carbon_dioxide[bin] * paths.carbon_dioxide + spectrum.ozone[bin] * paths.ozone + spectrum.trace[bin] * paths.trace;
			const double held = c.base.radiation.gas_transmittance[layer * bins + bin];
			ctx.expect_near(c.base.radiation.gas_depth[layer * bins + bin], depth, depth * 1e-14);
			if (depth >= 40.0) {
				ctx.expect_eq(held, 0.0);
				++opaque;
				continue;
			}
			ctx.expect_near(held / std::exp(-depth), 1.0, 1e-14);
			++clear;
		}
	}
	ctx.expect(opaque > 0);
	ctx.expect(clear > 0);
}

auto gse::tests::weather_column::skin_on_sea_ice_in_polar_night_cools_without_swinging(test::context& ctx) -> void {
	const gse::weather::column_world world = earth_world();
	const gse::weather::model_constants constants{};
	const temperature_t<double> air = kelvins(232.0);
	const irradiance_t<double> longwave_down = watts_per_square_meter(35.0);
	const temperature_difference_t<double> swing = kelvins(1.0);
	const temperature_difference_t<double> settled_change = kelvins(0.01);

	gse::weather::ground_state sea = frozen_sea(
		kilograms(1400.0) / square_meters(1.0),
		cold_pack(kilograms(0.015) / square_meters(1.0), air, constants),
		constants
	);
	gse::weather::skin_inputs inputs = surface_inputs(world, watts_per_square_meter(0.0), air, air);
	inputs.heat_exchange = kilograms(1e-5) / square_meters(1.0) / seconds(1.0);
	inputs.vapour_exchange = inputs.heat_exchange;
	inputs.step = minutes(30.0);

	temperature_difference_t<double> previous;
	bool steady = true;
	for (time_t<double> at = hours(0.0); at < days(2.0) && steady; at += inputs.step) {
		inputs.absorbed = longwave_down - gse::weather::stefan_boltzmann() * inputs.skin * inputs.skin * inputs.skin * inputs.skin;
		inputs.emission_slope = gse::weather::emission_slope(inputs.skin);
		const gse::weather::skin_balance balance = balance_alone(sea, inputs, constants).cell;
		const temperature_difference_t<double> change = balance.skin - inputs.skin;
		const bool swung = (change > swing && previous < -swing) || (change < -swing && previous > swing);
		steady = isfinite(balance.skin) && !swung;
		previous = change;
		inputs.skin = balance.skin;
	}

	ctx.expect(steady);
	ctx.expect(inputs.skin < air);
	ctx.expect(abs(previous) < settled_change);
}

auto gse::tests::weather_column::neutral_sea_drag_at_ten_meters_is_the_published_size(test::context& ctx) -> void {
	const gse::weather::column_world world = earth_world();
	const gse::weather::model_constants constants{};
	const length_t<double> height = meters(10.0);
	const velocity_t<double> wind = meters_per_second(8.0);

	velocity_t<double> friction = wind * constants.mixing.starting_friction_share;
	gse::weather::surface_coefficients neutral;
	gse::weather::surface_roughness roughness;
	for (int pass = 0; pass < 20; ++pass) {
		roughness = gse::weather::sea_roughness_of(
			friction,
			kilograms_per_cubic_meter(1.2),
			world.gravity,
			constants
		);
		neutral = gse::weather::coefficients_at(
			height,
			roughness,
			gse::weather::inverse_length{},
			constants.mixing
		);
		friction = wind * std::sqrt(neutral.momentum);
	}
	ctx.expect(neutral.momentum > 1.0e-3);
	ctx.expect(neutral.momentum < 1.5e-3);
	ctx.expect(neutral.moisture > 0.9e-3);
	ctx.expect(neutral.moisture < 1.4e-3);
	ctx.expect(roughness.heat < roughness.moisture);
	ctx.expect(roughness.moisture < roughness.momentum);
}

auto gse::tests::weather_column::profile_shifts_vanish_at_neutral_and_match_their_forms(test::context& ctx) -> void {
	const gse::weather::mixing_constants constants{};
	ctx.expect_near(gse::weather::momentum_shift(0.0, constants), 0.0, 1e-12);
	ctx.expect_near(gse::weather::heat_shift(0.0, constants), 0.0, 1e-12);
	ctx.expect_near(gse::weather::momentum_shift(-1.0, constants), 1.1162322497683264, 1e-12);
	ctx.expect_near(gse::weather::heat_shift(-1.0, constants), 1.881227284214417, 1e-12);
	ctx.expect_near(gse::weather::momentum_shift(1.0, constants), -4.282286443443776, 1e-12);
	ctx.expect_near(gse::weather::heat_shift(1.0, constants), -4.433943858003452, 1e-12);
	ctx.expect_near(
		gse::weather::momentum_shift(-1e-12, constants),
		gse::weather::momentum_shift(1e-12, constants),
		1e-10
	);
	ctx.expect_near(
		gse::weather::heat_shift(-1e-12, constants),
		gse::weather::heat_shift(1e-12, constants),
		1e-10
	);
}

auto gse::tests::weather_column::stability_solved_from_richardson_returns_the_stability(test::context& ctx) -> void {
	const gse::weather::mixing_constants constants{};
	const length_t<double> height = meters(200.0);
	const gse::weather::surface_roughness roughness{
		.momentum = meters(2.0e-4),
		.heat = meters(5.0e-5),
		.moisture = meters(8.0e-5),
	};
	for (const double stability : { -20.0, -3.0, -0.5, -0.01, 0.01, 0.2, 2.0, 4.5 }) {
		const gse::weather::richardson_fit fit = gse::weather::richardson_of_stability(
			stability,
			height,
			roughness,
			constants
		);
		const double step = 1e-6 * std::max(1.0, std::abs(stability));
		const double differenced = (gse::weather::richardson_of_stability(stability + step, height, roughness, constants).richardson - gse::weather::richardson_of_stability(stability - step, height, roughness, constants).richardson) / (2.0 * step);
		ctx.expect_near(fit.slope, differenced, 1e-6 * std::abs(differenced));
		ctx.expect_near(
			gse::weather::stability_of(fit.richardson, height, roughness, std::nullopt, constants),
			stability,
			1e-6 * std::max(1.0, std::abs(stability))
		);
		ctx.expect_near(
			gse::weather::stability_of(
				fit.richardson,
				height,
				roughness,
				stability * 1.3,
				constants
			),
			stability,
			1e-6 * std::max(1.0, std::abs(stability))
		);
	}
	const double beyond = gse::weather::richardson_of_stability(constants.most_stable, height, roughness, constants).richardson * 3.0;
	ctx.expect_eq(
		gse::weather::stability_of(beyond, height, roughness, std::nullopt, constants),
		constants.most_stable
	);
	ctx.expect_eq(gse::weather::stability_of(0.0, height, roughness, std::nullopt, constants), 0.0);
}

auto gse::tests::weather_column::gust_blows_only_over_a_heated_surface(test::context& ctx) -> void {
	const gse::weather::column_world world = earth_world();
	const gse::weather::mixing_constants constants{};
	ctx.expect_eq(
		gse::weather::gust_of(meters_per_second(-0.01), world, constants),
		velocity_t<double>{}
	);
	ctx.expect_eq(
		gse::weather::gust_of(velocity_t<double>{}, world, constants),
		velocity_t<double>{}
	);
	const velocity_t<double> buoyancy = meters_per_second(5.0e-5);
	const velocity_t<double> gust = gse::weather::gust_of(buoyancy, world, constants);
	ctx.expect_near(
		gust * gust * gust,
		constants.gust_height * world.gravity * buoyancy,
		gust * gust * gust * 1e-12
	);
	ctx.expect(gust > meters_per_second(0.5));
}

auto gse::tests::weather_column::screen_share_runs_from_the_surface_to_the_lowest_layer(test::context& ctx) -> void {
	const gse::weather::mixing_constants constants{};
	const length_t<double> height = meters(200.0);
	const auto expect_between_surface_and_layer = [&](const gse::weather::surface_layer& layer) {
		ctx.expect_near(gse::weather::screen_share(layer, height, constants), 1.0, 1e-12);
		const double screen = gse::weather::screen_share(layer, meters(2.0), constants);
		ctx.expect(screen > 0.0);
		ctx.expect(screen < 1.0);
	};
	for (const double stability : { -5.0, 0.0, 1.0 }) {
		expect_between_surface_and_layer({
			.height = height,
			.profile = gse::weather::similarity_profile{ .obukhov = stability / height },
			.roughness = {
				.momentum = meters(2.0e-4),
				.heat = meters(5.0e-5),
				.moisture = meters(8.0e-5),
			},
		});
	}
	for (const double richardson : { -1.0, 0.0, 0.5 }) {
		expect_between_surface_and_layer({
			.height = height,
			.bulk_richardson = richardson,
			.profile = gse::weather::louis_profile{ .neutral = 4.0e-3 },
			.coefficients = {
				.momentum = richardson < 0.0 ? 6.0e-3 : 2.0e-3,
				.heat = richardson < 0.0 ? 9.0e-3 : 2.5e-3,
				.moisture = richardson < 0.0 ? 9.0e-3 : 2.5e-3,
			},
		});
	}
}
