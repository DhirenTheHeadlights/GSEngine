export module gse.tests.weather_column;

import gse.test;
import std;

export namespace gse::tests::weather_column {
	[[= test::unit{ .tags = "weather" }]]
	auto grid_runs_from_the_surface_to_the_top(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto supersaturated_clear_layer_rains_its_excess(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto cooled_saturated_layer_goes_overcast(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto cooling_condenses_into_cloud_and_warming_evaporates_it(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto cooled_overcast_layer_condenses_its_isobaric_adjustment(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto new_cloud_forms_only_above_the_critical_humidity_under_cooling(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto critical_humidity_follows_the_ifs_profile(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto erosion_shrinks_cloud_at_its_in_cloud_condensate(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto detrained_cloud_outlives_a_stage_without_forcing(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto cloud_stage_closes_with_every_process_active(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto stage_warmings_add_up_to_the_step(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto stage_water_changes_add_up_to_the_step(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto convection_conserves_what_it_carries_and_rains(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto convection_records_the_decision_it_closes(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto ascent_probe_finds_free_convection_above_a_capping_layer(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto boundary_layer_time_follows_the_wind_over_water(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto convection_warms_aloft_and_drains_the_boundary_layer(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto updraft_gains_no_air_it_does_not_entrain_under_supersaturated_air(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto snow_through_a_warm_layer_melts_and_cools_it(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto rain_into_freezing_air_becomes_ice_pellets(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto melted_snow_on_a_freezing_skin_is_freezing_rain(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto rain_evaporating_below_cloud_conserves_energy(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto rain_evaporates_no_further_than_its_threshold(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto layer_rain_evaporates_up_to_the_clear_share_threshold(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto freezing_never_warms_a_layer_past_melting(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto convective_rain_evaporates_only_below_its_cloud(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto arriving_ice_lies_on_soil_and_chills_the_sea(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto mixing_conserves_what_it_carries(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto mixing_turns_the_motion_it_removes_into_heat(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto mixing_brings_unstable_air_to_the_adiabat(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto radiation_heats_by_what_it_keeps(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto skin_balance_sums_to_zero(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto wet_surface_gives_no_more_than_it_holds(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto drying_soil_gives_no_more_than_it_holds(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto roots_follow_the_zeng_profile_on_the_source_layers(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto canopy_takes_its_resistance_in_series_with_the_air(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto soil_stress_runs_from_wilting_point_to_field_capacity(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto soil_water_moves_down_without_losing_any(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto roots_draw_no_layer_below_wilting(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto roots_draw_before_the_store_ice_cools_the_top_layer(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto potential_evaporation_is_what_a_wet_surface_gives(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto evaporation_split_adds_up_to_what_each_store_lost(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto newly_frozen_skin_takes_its_fluxes_at_melting(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto ground_keeps_the_heat_it_is_given(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto dry_soil_gives_up_no_water(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto dry_soil_above_boiling_keeps_its_skin_near_where_it_was(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto wet_skin_above_boiling_gives_up_no_more_than_it_holds(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto rain_into_air_past_boiling_cools_it_no_further_than_saturation(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto clear_layer_far_past_saturation_settles_below_boiling(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto cooling_condenses_no_more_than_its_own_heat_releases(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto large_scale_rates_are_booked(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto large_scale_drying_stops_at_no_vapour(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto large_scale_profile_is_read_between_levels(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto column_closes_its_budgets_over_a_month(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto column_closes_its_budgets_with_lying_snow(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto column_repeats_itself(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto open_water_swings_less_than_soil(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto thin_ice_over_dry_air_is_gone_within_hours(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto ice_falling_into_clear_air_passes_on_as_snow(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto ice_settles_at_one_speed_whatever_its_content(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto ice_settling_conserves_at_long_steps(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto snowpack_closes_its_budgets_through_accumulation_and_melt(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto snow_on_a_freezing_skin_accumulates(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto rain_on_a_cold_pack_refreezes_and_warms_it(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto meltwater_beyond_what_the_pack_holds_reaches_the_soil(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto sublimation_leaves_its_pack_at_its_temperature(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto patchy_snow_warms_its_bare_ground_alone(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto bare_sea_ice_sublimates_its_own_mass(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto thin_stores_give_no_more_than_they_hold(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto radiation_sees_the_tiles_it_lights(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto soil_under_snow_cools_less_than_bare_soil(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto snow_skin_holds_to_its_pack_at_any_depth(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto deep_pack_warms_through_its_thermal_depth(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto fresh_snow_at_night_cools_with_its_ground(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto snow_in_sunshine_melts_at_its_surface(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto clear_cold_air_holds_ice_supersaturation_until_nucleation(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto detrained_ice_stays_where_the_air_is_ice_saturated(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto mixed_ice_carries_its_cloud(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto settling_ice_joins_cloud_below_without_spreading_it(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto visibility_follows_kunkel_and_clears_to_the_molecular_limit(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto dew_forms_above_freezing_and_frost_below(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto deposit_changes_phase_no_further_than_melting(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto evaporation_takes_from_the_deposit_first(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto snow_buries_the_deposit(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto open_water_freezes_at_its_freezing_point(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto snow_on_ice_melted_from_below_goes_to_the_sea(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto sea_ice_grows_in_the_cold_and_melts_in_the_sun(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto snow_on_sea_ice_slows_its_growth(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto open_water_evaporates_over_liquid_below_freezing(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto sea_column_closes_its_budgets_through_a_freeze(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto rain_wets_the_surface_spills_and_evaporates_first(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto freezing_rain_glazes_a_frozen_surface(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto one_partly_cloudy_layer_radiates_as_its_clear_and_cloudy_columns(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto black_cloud_hides_the_sun_from_the_cover_it_reports(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto sunlight_follows_the_star_through_the_held_clear_path(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto full_radiation_returns_at_the_next_interval(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto longwave_within_an_interval_carries_a_warming_skin_and_closes(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto cloud_formed_within_an_interval_shades_the_surface_at_once(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto frost_takes_no_more_vapour_than_the_air_holds(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto surface_emission_is_shared_between_the_air_and_space(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto longwave_down_splits_into_dry_gas_vapour_and_cloud(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto traced_longwave_depths_are_the_depths_radiation_passes_through(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto cloud_phase_split_leaves_the_column_as_it_heats(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto ice_radius_follows_the_tabulated_temperature_rule(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto longwave_bins_share_out_the_whole_black_body(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto carbon_dioxide_band_is_opaque_at_its_centre_in_dry_air(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto carbon_dioxide_wings_reach_beyond_the_published_band(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto foreign_continuum_warms_the_window_in_moist_air(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto trace_gases_absorb_their_bands_with_the_greenhouse_number(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto ozone_absorbs_as_lacis_and_hansen_tabulate(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto ozone_layers_pass_the_whole_column_absorption_and_only_with_ozone(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto reflected_light_rises_through_ozone_on_the_lacis_and_hansen_path(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto aerosol_layers_hold_the_whole_depth_and_only_with_aerosol(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto aerosol_scatters_and_absorbs_by_its_single_scattering_albedo(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto water_rotation_lines_stay_opaque_in_cold_dry_air(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto longwave_bins_converge_on_a_fine_spectrum(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto layer_source_holds_its_isothermal_opaque_and_thin_limits(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto global_grid_longwave_converges_on_a_fine_grid(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto held_gas_transmittance_is_the_exponential_of_its_depth(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto skin_on_sea_ice_in_polar_night_cools_without_swinging(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto neutral_sea_drag_at_ten_meters_is_the_published_size(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto profile_shifts_vanish_at_neutral_and_match_their_forms(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto stability_solved_from_richardson_returns_the_stability(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto gust_blows_only_over_a_heated_surface(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "weather" }]]
	auto screen_share_runs_from_the_surface_to_the_lowest_layer(
		test::context& ctx
	) -> void;
}
