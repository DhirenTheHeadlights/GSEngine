export module gse.tests.weather_dynamics;

import gse.test;
import std;

export namespace gse::tests::weather_dynamics {
	[[= test::unit{ .tags = "weather" }]]
	auto air_mass_is_kept_over_mountains(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto isothermal_air_over_mountains_stays_at_rest(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto mirrored_start_gives_mirrored_state(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto zonally_uniform_start_stays_uniform(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto polar_filter_keeps_the_zonal_mean_and_long_waves(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto fourier_filter_matches_the_direct_sum(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto fourier_filter_keeps_a_uniform_row_exactly(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto momentum_advection_keeps_kinetic_energy(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto filtered_momentum_advection_keeps_kinetic_energy(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto filtered_heat_advection_keeps_heat_and_its_spread(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto filtered_horizontal_heating_keeps_each_row_heat(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto pressure_work_balances_compression(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto carried_air_matches_the_dynamics(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto uniform_water_stays_uniform(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto carried_water_is_conserved_and_positive(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto water_circling_through_a_cap_cell_keeps_it_filled(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto spreading_sea_keeps_its_heat_and_leaves_land_alone(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto uniform_sea_stays_uniform(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto spreading_sea_stays_within_its_opening_range(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto heat_spreading_under_ice_melts_it(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto snow_on_ice_that_spreading_melts_goes_to_the_sea(
		test::context& ctx
	) -> void;
}
