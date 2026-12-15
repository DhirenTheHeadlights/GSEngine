export module gse.weather:benchmarks;

import gse.math;
import std;

import :column;
import :dynamics;
import :global_physics;
import :large_scale;
import :radiation;
import :star_system;
import :transport;

export namespace gse::weather {
	struct held_suarez {
		double boundary_share = 0.7;
		time_t<double> friction_time = days(1.0);
		time_t<double> free_relaxation_time = days(40.0);
		time_t<double> surface_relaxation_time = days(4.0);
		temperature_t<double> equator_temperature = kelvins(315.0);
		temperature_difference_t<double> equator_to_pole = kelvins(60.0);
		temperature_difference_t<double> stratification = kelvins(10.0);
		temperature_t<double> coldest = kelvins(200.0);
		pressure_t<double> reference_pressure = hectopascals(1000.0);
		temperature_t<double> start_temperature = kelvins(300.0);
		temperature_difference_t<double> start_disturbance = kelvins(0.1);
		std::uint64_t seed = 1994;
	};

	struct resting_air {
		temperature_t<double> surface_temperature = kelvins(300.0);
		lapse_rate_t<double> lapse_rate = kelvins_per_kilometer(6.5);
		pressure_t<double> reference_pressure = hectopascals(1000.0);
	};

	struct resting_mountain {
		resting_air rest;
		length_t<double> peak = meters(2000.0);
		angle_t<double> reach = radians(std::numbers::pi * 0.75);
		angle_t<double> ring_width = radians(std::numbers::pi / 16.0);
		site_location centre{ .latitude = degrees(0.0), .longitude = degrees(270.0) };
	};

	enum class moist_start : std::uint8_t {
		isothermal,
		moist_adiabat,
	};

	struct ape_control {
		moist_planet planet;
		moist_start start = moist_start::isothermal;
		temperature_difference_t<double> peak_warmth = kelvins(27.0);
		temperature_difference_t<double> sea_offset = kelvins(0.0);
		angle_t<double> warm_reach = degrees(60.0);
		length_t<double> held_sea_depth = kilometers(1000.0);
	};

	struct longwave_probe_grid {
		std::string_view name;
		sigma_levels levels;
	};

	struct longwave_probe_result {
		std::string_view profile;
		std::string_view grid;
		longwave_absorbers absorbers = longwave_absorbers::all;
		std::size_t bins = 0;
		air_column air;
		temperature_t<double> skin;
		irradiance_t<double> outgoing;
		irradiance_t<double> surface_down;
	};

	struct shortwave_probe_result {
		std::string_view profile;
		std::string_view grid;
		double cosine = 0.0;
		double albedo = 0.0;
		air_column air;
		std::vector<mass_per_area> mass;
		std::vector<length_t<double>> ozone_above;
		std::vector<double> aerosol_depth;
		irradiance_t<double> normal_irradiance;
		clear_sunlight clear;
	};

	using benchmark = std::variant<
		held_suarez,
		resting_mountain,
		resting_air,
		moist_planet,
		ape_control
	>;

	using global_forcing = std::variant<held_suarez, resting_mountain, resting_air, moist_physics>;

	auto benchmark_world(
		const benchmark& test,
		const global_world& planet
	) -> global_world;

	auto start_benchmark(
		const benchmark& test,
		global_model& model,
		const planetary_system& system,
		row_schedule schedule
	) -> global_forcing;

	auto mean_top_sunlight(
		const planetary_system& system,
		const sphere_grid& grid,
		row_schedule schedule
	) -> std::vector<irradiance_t<double>>;

	auto force_benchmark(
		global_forcing& forcing,
		global_model& model,
		time_t<double> from,
		time_t<double> step,
		row_schedule schedule
	) -> void;

	auto probe_longwave(
		const column_world& world,
		std::span<const longwave_probe_grid> grids
	) -> std::vector<longwave_probe_result>;

	auto probe_shortwave(
		const column_world& world,
		std::span<const longwave_probe_grid> grids
	) -> std::vector<shortwave_probe_result>;
}

namespace gse::weather {
	constexpr double sunlight_samples_per_turn = 24.0;
	constexpr double least_sunlight_samples_per_year = 365.0;
	constexpr double least_solar_days_for_zonal_sunlight = 1.0;
	constexpr std::size_t longwave_probe_fine_levels = 4000;
	constexpr std::size_t longwave_probe_fine_bins = 400;
	constexpr double longwave_probe_humidity = 0.8;
	constexpr std::array longwave_probe_absorbers{
		longwave_absorbers::all,
		longwave_absorbers::lines,
		longwave_absorbers::continuum,
		longwave_absorbers::carbon_dioxide,
		longwave_absorbers::trace,
	};
	constexpr std::array shortwave_probe_cosines{ 1.0, 0.5, 0.2 };
	constexpr double shortwave_probe_albedo = 0.07;

	struct longwave_profile {
		std::string_view name;
		temperature_t<double> surface;
		large_scale_state state;
	};

	auto longwave_probe_pressure() -> pressure_t<double>;

	auto longwave_probe_cap() -> temperature_t<double>;

	auto humid_level(
		double share,
		temperature_t<double> temperature,
		const column_world& world
	) -> large_scale_level;

	auto dried_upward(
		large_scale_state state
	) -> large_scale_state;

	auto fine_share(
		std::size_t level
	) -> double;

	auto moist_adiabat_profile(
		std::string_view name,
		temperature_t<double> surface,
		const column_world& world
	) -> longwave_profile;

	auto standard_humid_profile(
		const column_world& world
	) -> longwave_profile;

	auto polar_winter_profile(
		const column_world& world
	) -> longwave_profile;

	auto longwave_probe_profiles(
		const column_world& world
	) -> std::vector<longwave_profile>;

	auto radiate_probe(
		const longwave_profile& profile,
		const longwave_probe_grid& grid,
		const column_world& world,
		longwave_absorbers absorbers,
		std::size_t bins
	) -> longwave_probe_result;

	auto lay_probe_column(
		const longwave_profile& profile,
		const longwave_probe_grid& grid,
		const column_world& world,
		const model_constants& constants
	) -> column;

	auto shine_probe(
		const longwave_profile& profile,
		const longwave_probe_grid& grid,
		const column_world& world,
		double cosine
	) -> shortwave_probe_result;

	auto sunlight_sample_step(
		const planetary_system& system
	) -> time_t<double>;

	auto solar_days_per_year(
		const planetary_system& system
	) -> double;

	auto start_sea_temperature(
		const moist_planet& test,
		irradiance_t<double> sunlight,
		irradiance_t<double> brightest
	) -> temperature_t<double>;

	auto open_sea_base(
		temperature_t<double> temperature,
		length_t<double> depth
	) -> column_base;

	auto land_base(
		temperature_t<double> temperature,
		const soil_constants& soil
	) -> column_base;

	auto land_ice_base(
		temperature_t<double> temperature,
		const model_constants& constants
	) -> column_base;

	auto sea_level_share(
		length_t<double> height,
		temperature_t<double> temperature,
		const column_world& world
	) -> double;

	auto lay_surface_pressure(
		global_model& model,
		std::span<const temperature_t<double>> seas,
		const column_world& world,
		pressure_t<double> mean
	) -> void;

	auto disturbance_share(
		std::uint64_t seed,
		std::size_t at
	) -> double;

	auto ring_mountain_height(
		const resting_mountain& test,
		angle_t<double> latitude,
		angle_t<double> longitude
	) -> length_t<double>;

	auto start_held_suarez(
		const held_suarez& test,
		global_model& model
	) -> void;

	auto start_resting_mountain(
		const resting_mountain& test,
		global_model& model
	) -> void;

	auto rest_over_heights(
		const resting_air& rest,
		global_model& model
	) -> void;

	auto settle_moist_planet(
		const moist_planet& test,
		global_model& model,
		const planetary_system& system
	) -> void;

	auto start_moist_planet(
		const moist_planet& test,
		global_model& model,
		const planetary_system& system,
		row_schedule schedule
	) -> moist_physics;

	auto control_sea_temperature(
		const ape_control& test,
		angle_t<double> latitude
	) -> temperature_t<double>;

	auto gray_skin_temperature(
		const planetary_system& system,
		double albedo
	) -> temperature_t<double>;

	auto lay_moist_adiabat(
		global_model& model,
		water_shares& water,
		const column_world& world,
		const moist_planet& test,
		temperature_t<double> sea,
		temperature_t<double> cap,
		std::size_t row,
		std::size_t column
	) -> temperature_t<double>;

	auto start_ape_control(
		const ape_control& test,
		global_model& model,
		const planetary_system& system,
		row_schedule schedule
	) -> moist_physics;

	auto force_held_suarez(
		const held_suarez& test,
		global_model& model,
		time_t<double> step,
		row_schedule schedule
	) -> void;

	auto boundary_lift(
		const held_suarez& test,
		double share
	) -> double;

	auto force_held_suarez_row(
		const held_suarez& test,
		global_model& model,
		std::size_t row,
		time_t<double> step
	) -> void;
}
