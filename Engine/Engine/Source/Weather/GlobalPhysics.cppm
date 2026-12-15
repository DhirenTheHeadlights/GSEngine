export module gse.weather:global_physics;

import gse.core;
import gse.math;
import std;

import :calendar;
import :column;
import :dynamics;
import :large_scale;
import :star_system;
import :thermodynamics;
import :trace;
import :transport;

export namespace gse::weather {
	struct moist_planet {
		temperature_t<double> start_temperature = kelvins(300.0);
		temperature_difference_t<double> start_disturbance = kelvins(0.1);
		std::uint64_t seed = 1994;
		fixed_humidity humidity;
	};

	struct climate_tally {
		double samples = 0.0;
		double sea_samples = 0.0;
		temperature_difference_t<double> sea_warmth;
		temperature_difference_t<double> skin_warmth;
		temperature_difference_t<double> screen_warmth;
		temperature_difference_t<double> air_warmth;
		temperature_difference_t<double> surface_warmth;
		double cloud_cover = 0.0;
		double low_cloud_cover = 0.0;
		double middle_cloud_cover = 0.0;
		double high_cloud_cover = 0.0;
		double sea_ice_cover = 0.0;
		mass_per_area sea_ice;
		mass_per_area vapour;
		double deep_convection = 0.0;
		length_t<double> highest_convective_top;
		irradiance_t<double> sea_spreading;
		bool finite = true;
		irradiance_t<double> clear_surface_longwave_down;
		irradiance_t<double> dry_surface_longwave_down;
		pressure_t<double> air_vapour_pressure;
		cloud_longwave_split cloud_phases;
		double phase_samples = 0.0;
	};

	using warmth_time = product_t<temperature_difference_t<double>, time_t<double>>;

	struct map_tally {
		time_t<double> span;
		time_t<double> star_up;
		energy_per_area sunlight;
		mass_per_area precipitation;
		mass_per_area evaporation;
		warmth_time skin_warmth;
		warmth_time screen_warmth;
		warmth_time surface_warmth;
		product_t<pressure_t<double>, time_t<double>> surface_pressure;
		time_t<double> cloud_cover;
		time_t<double> sea_ice_cover;
		time_t<double> day_span;
		temperature_t<double> day_highest;
		temperature_t<double> day_lowest;
		time_t<double> ranged_span;
		warmth_time day_ranges;
		energy_per_area surface_sunlight;
		energy_per_area surface_longwave_down;
		energy_per_area surface_longwave_up;
		energy_per_area sensible;
		energy_per_area latent;
		time_t<double> snow_span;
		warmth_time skin_over_pack;
		energy_per_area clear_surface_longwave_down;
		energy_per_area dry_surface_longwave_down;
		product_t<pressure_t<double>, time_t<double>> air_vapour_pressure;
		product_t<mass_per_area, time_t<double>> snow_water;
		mass_per_area snowfall;
		mass_per_area snow_lost;
		time_t<double> snow_ripe;
		time_t<double> snow_albedo;
		product_t<mass_per_area, time_t<double>> soil_water;
		mass_per_area runoff;
		mass_per_area potential;
		mass_per_area convective;
		mass_per_area transpired;
	};

	struct budget_mark {
		energy_per_area sunlight;
		mass_per_area precipitation;
		mass_per_area evaporation;
		energy_per_area surface_sunlight;
		energy_per_area surface_longwave_down;
		energy_per_area surface_longwave_up;
		energy_per_area sensible;
		energy_per_area latent;
		mass_per_area snowfall;
		mass_per_area snow_frozen;
		mass_per_area runoff;
		mass_per_area convective;
	};

	struct cell_sample {
		temperature_t<double> skin;
		pressure_t<double> air_vapour_pressure;
		double cloud_cover = 0.0;
	};

	constexpr std::size_t cell_grounds = std::meta::enumerators_of(^^cell_ground).size();

	struct ground_class_tally {
		double samples = 0.0;
		double cells = 0.0;
		mass_per_area potential;
		evaporated_from drawn;
		temperature_difference_t<double> skin_warmth;
		temperature_difference_t<double> screen_warmth;
		pressure_t<double> air_vapour_pressure;
		double relative_humidity = 0.0;
		double cloud_cover = 0.0;
		outcome_shares outcomes{};
		length_t<double> cloud_base;
		specific_energy deep_available;
		mass_per_area precipitation;
		mass_per_area convective;
		mass_per_area snowfall;
		mass_per_area evaporation;
		mass_per_area runoff;
		mass_per_area air_water_change;
		mass_per_area air_water;
		energy_per_area sensible;
		energy_per_area latent;
		energy_per_area surface_sunlight;
		energy_per_area surface_longwave_down;
		mass_per_area soil_water;
		mass_per_area surface_store;
		double soil_wetness = 0.0;
		mass_per_area snow_water;
	};

	enum class sea_motion : std::uint8_t {
		held,
		spreading,
	};

	struct sea_spreading {
		std::vector<std::optional<temperature_t<double>>> opening;
	};

	using carried_energy = product_t<air_load, specific_energy>;

	struct crossing_tally {
		double steps = 0.0;
		air_load air;
		carried_energy dry_static;
		carried_energy latent;
		carried_energy mean_dry_static;
		carried_energy mean_latent;
		specific_energy zonal_dry_static;
		specific_energy zonal_latent;
	};

	struct energy_split {
		energy_t<double> dynamics;
		energy_t<double> transport;
		energy_t<double> fixer;
		energy_t<double> physics_motion;
	};

	struct layer_heating {
		double samples = 0.0;
		temperature_difference_t<double> warmth;
		std::array<layer_change, heating_stages> stages;
		layer_change carried;
		temperature_difference_t<double> fixer;
		layer_change shallow_convection;
		double stratiform_formed = 0.0;
		double convective_formed = 0.0;
		double vapour = 0.0;
		double saturation_ratio = 0.0;
		double total_water_ratio = 0.0;
		double cloud_water = 0.0;
		double cloud_ice = 0.0;
		double cloud_fraction = 0.0;
		pressure_t<double> sunk;
		double clipped_overcast = 0.0;
		double warmed_clear = 0.0;
		cloud_split cloud;
		longwave_depths depths;
		length_t<double> ice_radius;
	};

	struct convection_tally {
		double samples = 0.0;
		double no_base = 0.0;
		double no_buoyancy = 0.0;
		double shallow = 0.0;
		double shallow_flowing = 0.0;
		double deep = 0.0;
		double deep_flowing = 0.0;
		double deep_held_by_boundary = 0.0;
		double capped = 0.0;
		specific_energy deep_available;
		specific_energy deep_boundary;
		pressure_t<double> deep_depth;
		pressure_t<double> shallow_depth;
		length_t<double> deep_test_top;
		length_t<double> deep_updraft_top;
		double deep_tall = 0.0;
		length_t<double> shallow_test_top;
		length_t<double> shallow_updraft_top;
		length_t<double> cloud_base;
		double near_deep_threshold = 0.0;
		stop_shares deep_test_stops{};
		stop_shares deep_updraft_stops{};
		stop_shares shallow_test_stops{};
		stop_shares shallow_updraft_stops{};
	};

	struct surface_tally {
		double samples = 0.0;
		double open_water = 0.0;
		length_t<double> height;
		velocity_t<double> east;
		velocity_t<double> north;
		velocity_t<double> resolved;
		velocity_t<double> speed;
		double calm = 0.0;
		double unstable = 0.0;
		double bulk_richardson = 0.0;
		surface_roughness roughness;
		surface_coefficients coefficients;
		surface_coefficients neutral;
		velocity_t<double> heat_velocity;
		velocity_t<double> moisture_velocity;
		temperature_difference_t<double> static_gap;
		double humidity_gap = 0.0;
		temperature_difference_t<double> screen_gap;
		irradiance_t<double> sensible;
		irradiance_t<double> latent;
	};

	struct diurnal_tally {
		double samples = 0.0;
		outcome_shares outcomes{};
		double deep_flowing = 0.0;
		double deep_held_by_boundary = 0.0;
		double capped = 0.0;
		specific_energy deep_available;
		specific_energy deep_boundary;
		mass_flux base_flux;
		double condensed = 0.0;
		double stalled = 0.0;
		double freed = 0.0;
		length_t<double> condensation;
		length_t<double> stalled_height;
		length_t<double> free_convection;
		specific_energy inhibition;
		length_t<double> mixed_layer;
		irradiance_t<double> sensible;
		irradiance_t<double> latent;
		temperature_difference_t<double> screen_warmth;
		double relative_humidity = 0.0;
		mass_per_area precipitation;
		time_t<double> span;
	};

	enum class heating_close : std::uint8_t {
		with_climate,
		with_map,
	};

	struct heating_tally {
		std::vector<layer_snapshot> scattered;
		std::vector<layer_heating> layers;
		std::vector<convection_tally> convection;
		std::vector<surface_tally> surface;
		std::vector<diurnal_tally> diurnal;
		temperature_difference_t<double> fixer;
		heating_close closes = heating_close::with_climate;
	};

	struct cloud_cell_watch {
		std::size_t row = 0;
		std::size_t column = 0;
		std::size_t layers = 0;
		time_t<double> from;
		time_t<double> until;
		std::vector<layer_snapshot> opened;
		std::optional<std::vector<layer_snapshot>> left;
		std::vector<cloud_cell_row> rows;
		ground_snapshot ground_opened;
		std::vector<cell_ground_row> grounds;
	};

	struct moist_physics {
		planetary_system system;
		column_world world;
		water_shares water;
		transport_workspace transport;
		std::vector<column_base> bases;
		std::optional<sea_spreading> spreading;
		std::vector<column> scratch;
		std::vector<std::vector<wind_vector>> opening_wind;
		std::vector<velocity_t<double>> east_change;
		std::vector<velocity_t<double>> north_change;
		std::vector<climate_tally> tallies;
		std::vector<map_tally> map;
		std::vector<cell_ground> grounds;
		std::vector<ground_class_tally> classes;
		std::vector<crossing_tally> crossings;
		std::vector<energy_t<double>> row_energy;
		energy_t<double> opening_motion;
		energy_t<double> opening_surface;
		energy_t<double> stepped_energy;
		energy_split split;
		std::optional<heating_tally> heating;
		std::optional<cloud_cell_watch> cell;
		std::size_t carried_steps = 0;
		std::vector<pressure_t<double>> sinking;
	};

	auto moist_physics_of(
		const planetary_system& system,
		const global_model& model,
		water_shares water,
		std::vector<column_base> bases,
		sea_motion sea
	) -> moist_physics;

	auto make_sea_spreading(
		const sphere_grid& grid
	) -> sea_spreading;

	auto spreading_steps(
		const global_model& model,
		length_t<double> depth,
		time_t<double> step
	) -> std::size_t;

	auto spread_sea(
		sea_spreading& spreading,
		std::span<column_base> bases,
		std::span<climate_tally> tallies,
		const global_model& model,
		length_t<double> depth,
		time_t<double> step,
		row_schedule schedule
	) -> void;

	auto record_heating(
		moist_physics& physics,
		const global_model& model,
		heating_close closes
	) -> void;

	auto nearest_column(
		const sphere_grid& grid,
		angle_t<double> longitude
	) -> std::size_t;

	auto watch_cloud_cell(
		moist_physics& physics,
		const global_model& model,
		const site_location& place,
		double up_to_share,
		time_t<double> from,
		time_t<double> until
	) -> void;

	auto climate_interval() -> time_t<double>;

	auto map_interval(
		const planetary_system& system
	) -> time_t<double>;

	auto step_moist_physics(
		moist_physics& physics,
		global_model& model,
		time_t<double> from,
		time_t<double> step,
		row_schedule schedule
	) -> void;

	auto close_climate(
		moist_physics& physics,
		const global_model& model,
		instant at,
		climate_trace& record
	) -> void;

	auto close_map(
		moist_physics& physics,
		const global_model& model,
		instant at,
		climate_trace& record
	) -> void;

	auto budget_mark_of(
		const column_base& base
	) -> budget_mark;

	auto sample_cell(
		const column& stepped,
		const column_world& world,
		const model_constants& constants
	) -> cell_sample;

	auto tally_map_cell(
		map_tally& tally,
		const column& stepped,
		const cell_sample& sample,
		const budget_mark& opened,
		std::span<const star_light> lights,
		const model_constants& constants,
		time_t<double> step
	) -> void;

	auto close_map_day(
		map_tally& tally
	) -> void;

	auto map_row_of(
		const map_tally& tally,
		const column_base& base,
		instant at,
		std::size_t row,
		std::size_t column,
		const site_location& place,
		const cell_surface& surface
	) -> map_row;
}

namespace gse::weather {
	constexpr double fraction_jump = 0.5;
	constexpr std::size_t dynamics_steps_per_physics = 2;
	constexpr double map_parts_per_year = 12.0;
	constexpr std::size_t solar_hours = 24;

	auto cell_wind(
		const global_model& model,
		std::size_t layer,
		std::size_t row,
		std::size_t column
	) -> wind_vector;

	auto gather_cell(
		const global_model& model,
		const water_shares& water,
		std::size_t row,
		std::size_t column,
		air_column& air
	) -> void;

	auto gather_sinking(
		const sphere_grid& grid,
		std::span<const pressure_t<double>> sinking,
		std::size_t row,
		std::size_t column,
		air_column& air
	) -> void;

	auto scatter_cell(
		moist_physics& physics,
		global_model& model,
		const column& stepped,
		std::span<const wind_vector> opening_wind,
		std::size_t row,
		std::size_t column
	) -> void;

	auto zonal_conductance(
		const global_model& model,
		std::size_t row
	) -> volume_rate;

	auto meridional_conductance(
		const global_model& model,
		std::size_t boundary
	) -> volume_rate;

	auto row_conductance(
		const global_model& model,
		std::size_t row
	) -> volume_rate;

	auto snapshot_sea_row(
		sea_spreading& spreading,
		std::span<const column_base> bases,
		const sphere_grid& grid,
		std::size_t row
	) -> void;

	auto spread_sea_row(
		const sea_spreading& spreading,
		std::span<column_base> bases,
		climate_tally& tally,
		const global_model& model,
		time_t<double> sub_step,
		time_t<double> step,
		std::size_t row
	) -> void;

	auto tall_convective_top(
	) -> length_t<double>;

	auto deep_threshold_margin(
	) -> pressure_t<double>;

	auto tally_cell(
		climate_tally& tally,
		const column& stepped,
		const cell_sample& sample,
		const column_world& world
	) -> void;

	auto lowest_vapour_pressure(
		const air_column& air,
		const column_world& world
	) -> pressure_t<double>;

	auto tally_carried_heating(
		heating_tally& heating,
		const air_column& gathered,
		std::size_t row,
		std::size_t cell
	) -> void;

	auto tally_heating(
		heating_tally& heating,
		const column& stepped,
		const global_model& model,
		const column_world& world,
		const model_constants& constants,
		std::size_t row,
		std::size_t column
	) -> void;

	auto ground_snapshot_of(
		const column_base& base,
		const model_constants& constants
	) -> ground_snapshot;

	auto open_cell(
		cloud_cell_watch& watch,
		const air_column& gathered,
		const column_base& base,
		const model_constants& constants
	) -> void;

	auto snapshot_after(
		const layer_snapshot& from,
		const layer_change& change
	) -> layer_snapshot;

	auto close_cell(
		cloud_cell_watch& watch,
		const column& stepped,
		const global_model& model,
		const column_world& world,
		const model_constants& constants,
		const budget_mark& opened,
		time_t<double> from,
		time_t<double> step
	) -> void;

	auto outcome_of(
		const convection_decision& decision
	) -> convection_outcome;

	auto tally_ground_class(
		ground_class_tally& tally,
		const column& stepped,
		const cell_sample& sample,
		const column_world& world,
		const model_constants& constants,
		time_t<double> step
	) -> void;

	auto close_ground_class(
		ground_class_tally& tally,
		const column_base& base,
		const column_stores& stores,
		const model_constants& constants
	) -> void;

	auto land_sea_row_of(
		const ground_class_tally& tally,
		instant at,
		std::size_t row,
		angle_t<double> latitude,
		cell_ground ground,
		time_t<double> span
	) -> land_sea_row;

	auto tally_convection(
		convection_tally& tally,
		const column& stepped,
		const model_constants& constants
	) -> void;

	auto shares_of(
		const stop_shares& counts,
		double samples
	) -> stop_shares;

	auto convection_row_of(
		const convection_tally& tally,
		instant at,
		std::size_t row,
		angle_t<double> latitude
	) -> convection_row;

	auto tally_surface(
		surface_tally& tally,
		const column& stepped,
		const model_constants& constants
	) -> void;

	auto surface_row_of(
		const surface_tally& tally,
		instant at,
		std::size_t row,
		angle_t<double> latitude
	) -> surface_row;

	auto diurnal_band(
	) -> angle_t<double>;

	auto diurnal_at(
		std::size_t row,
		cell_ground ground,
		std::size_t hour
	) -> std::size_t;

	auto solar_hour_of(
		const planetary_system& system,
		const star_sight& primary,
		const site_location& location,
		time_t<double> at
	) -> std::size_t;

	auto tally_diurnal(
		diurnal_tally& tally,
		const column& stepped,
		const column_world& world,
		const model_constants& constants,
		mass_per_area fallen,
		time_t<double> step
	) -> void;

	auto diurnal_row_of(
		const diurnal_tally& tally,
		instant at,
		std::size_t row,
		angle_t<double> latitude,
		cell_ground ground,
		std::size_t hour
	) -> diurnal_row;

	auto close_heating(
		heating_tally& heating,
		const global_model& model,
		instant at,
		time_t<double> span,
		climate_trace& record
	) -> void;

	auto step_physics_row(
		moist_physics& physics,
		global_model& model,
		std::span<const star_sight> sights,
		time_t<double> from,
		time_t<double> step,
		std::size_t row
	) -> void;

	auto reopen_intervals(
		moist_physics& physics,
		const global_model& model
	) -> void;

	auto finish_corner_row(
		moist_physics& physics,
		global_model& model,
		std::size_t row
	) -> void;

	auto tally_crossings(
		moist_physics& physics,
		const global_model& model,
		std::size_t row
	) -> void;

	auto overturning_row_of(
		const crossing_tally& tally,
		const global_model& model,
		instant at,
		std::size_t row,
		std::size_t layer,
		time_t<double> span
	) -> overturning_row;

	auto motion_of_row(
		const global_model& model,
		std::size_t row
	) -> energy_t<double>;

	auto surface_potential_of(
		const global_model& model,
		std::size_t cell
	) -> energy_per_area;

	auto surface_potential(
		const global_model& model
	) -> energy_t<double>;

	auto air_heat_of_row(
		const moist_physics& physics,
		const global_model& model,
		std::size_t row
	) -> energy_t<double>;

	template <typename Body>
	auto sum_rows(
		std::vector<energy_t<double>>& partial,
		std::size_t rows,
		row_schedule schedule,
		Body&& body
	) -> energy_t<double>;

	auto air_heat(
		moist_physics& physics,
		const global_model& model,
		row_schedule schedule
	) -> energy_t<double>;

	auto motion_energy(
		moist_physics& physics,
		const global_model& model,
		row_schedule schedule
	) -> energy_t<double>;

	auto restore_energy(
		const moist_physics& physics,
		global_model& model,
		energy_t<double> lost
	) -> temperature_difference_t<double>;

	auto climate_row_of(
		const climate_tally& tally,
		instant at,
		std::size_t row,
		angle_t<double> latitude,
		time_t<double> span
	) -> climate_row;
}

template <typename Body>
auto gse::weather::sum_rows(std::vector<energy_t<double>>& partial, const std::size_t rows, const row_schedule schedule, Body&& body) -> energy_t<double> {
	for_each_row(
		rows,
		schedule,
		[&](const std::size_t row) {
			partial[row] = body(row);
		}
	);
	energy_t<double> total;
	for (std::size_t row = 0; row < rows; ++row) {
		total += partial[row];
	}
	return total;
}
