export module gse.weather:dynamics;

import std;

import gse.concurrency;
import gse.core;
import gse.diag;
import gse.math;

import :calendar;
import :column;
import :fourier;
import :large_scale;
import :star_system;
import :thermodynamics;

export namespace gse::weather {
	using layer_flux = product_t<pressure_t<double>, velocity_t<double>, length_t<double>>;
	using area_rate = product_t<velocity_t<double>, length_t<double>>;
	using wind_power = product_t<velocity_t<double>, acceleration_t<double>>;
	using warmth_power = product_t<temperature_difference_t<double>, heating_rate_t<double>>;
	using air_load = product_t<pressure_t<double>, area_t<double>>;
	using weighted_heating = product_t<pressure_t<double>, heating_rate_t<double>>;

	template <typename Rate, typename Power>
	struct term_balance {
		Rate raw;
		Rate applied;
		Power power;
	};

	using wind_balance = term_balance<acceleration_t<double>, wind_power>;
	using heat_balance = term_balance<heating_rate_t<double>, warmth_power>;

	struct dynamics_wind_row {
		instant at;
		std::size_t row = 0;
		angle_t<double> latitude;
		std::size_t layer = 0;
		double share = 0.0;
		zonal_spectrum<velocity_t<double>> east;
		zonal_spectrum<velocity_t<double>> north;
		wind_balance across;
		wind_balance lifted;
		wind_balance planetary;
		wind_balance metric;
		wind_balance diffused;
		wind_balance pressure;
		wind_balance spreading;
	};

	struct dynamics_heat_row {
		instant at;
		std::size_t row = 0;
		angle_t<double> latitude;
		std::size_t layer = 0;
		double share = 0.0;
		zonal_spectrum<temperature_t<double>> temperature;
		zonal_spectrum<inverse_time_t<double>> divergence;
		heat_balance across;
		heat_balance lifted;
		heat_balance compressed;
		heat_balance diffused;
	};

	struct dynamics_record {
		std::vector<dynamics_wind_row> winds;
		std::vector<dynamics_heat_row> heats;
	};

	template <typename Rate>
	struct budget_balance {
		Rate created;
		Rate exchanged;
	};

	using energy_balance = budget_balance<power_t<double>>;
	using spread_rate = product_t<layer_flux, temperature_difference_t<double>, temperature_difference_t<double>>;

	struct heat_advection_balance {
		energy_balance heat;
		budget_balance<spread_rate> spread;
		energy_balance filtered;
	};

	enum class row_schedule : std::uint8_t {
		in_turn,
		background_workers,
		every_worker,
	};

	struct dynamics_constants {
		std::size_t columns = 96;
		std::size_t rows = 48;
		std::size_t layers = 20;
		double level_stretch = 1.0;
		time_t<double> step = minutes(30.0);
		double gravity_courant = 0.7;
		double advection_courant = 1.0;
		double divergence_damping = 0.1;
		angle_t<double> filter_latitude = degrees(45.0);
		time_t<double> damping_time = days(0.3);
	};

	struct global_world {
		length_t<double> radius;
		acceleration_t<double> gravity;
		inverse_time_t<double> rotation;
		atmosphere_description air;
		planet_surface surface;
	};

	enum class cell_ground : std::uint8_t {
		sea,
		land,
		land_ice,
	};

	struct cell_surface {
		cell_ground ground = cell_ground::sea;
		length_t<double> height;
	};

	using row_filter = std::optional<std::vector<double>>;

	struct sphere_grid {
		std::size_t columns = 0;
		std::size_t rows = 0;
		std::size_t layers = 0;
		sigma_levels levels;
		angle_t<double> zonal_step;
		angle_t<double> meridional_step;
		length_t<double> meridional_spacing;
		length_t<double> narrowest_spacing;
		std::vector<angle_t<double>> cell_latitude;
		std::vector<angle_t<double>> corner_latitude;
		std::vector<length_t<double>> corner_spacing;
		std::vector<area_t<double>> cell_area;
		std::vector<row_filter> cell_filter;
		std::vector<row_filter> corner_filter;
		fourier_plan fourier;
	};

	struct global_state {
		std::vector<pressure_t<double>> surface_pressure;
		std::vector<temperature_t<double>> temperature;
		std::vector<velocity_t<double>> east;
		std::vector<velocity_t<double>> north;
	};

	struct mass_transfer {
		std::vector<pressure_t<double>> opening_pressure;
		std::vector<air_load> east;
		std::vector<air_load> north;
		std::vector<air_load> upward;
		std::vector<pressure_t<double>> sunk;
	};

	struct dynamics_workspace {
		global_state opening;
		mass_transfer transferred;
		std::vector<pressure_t<double>> next_surface_pressure;
		std::vector<layer_flux> east_flux;
		std::vector<layer_flux> north_flux;
		std::vector<double> east_log_steps;
		std::vector<double> north_log_steps;
		std::vector<layer_flux> east_faces;
		std::vector<layer_flux> carried_east_faces;
		std::vector<layer_flux> north_faces;
		std::vector<area_rate> east_face_winds;
		std::vector<area_rate> north_face_winds;
		std::vector<pressure_rate> raw_log_pressure_advection;
		std::vector<pressure_rate> log_pressure_advection;
		std::vector<pressure_rate> raw_divergence;
		std::vector<pressure_rate> divergence;
		std::vector<inverse_time_t<double>> spreading;
		std::vector<pressure_rate> upward;
		std::vector<pressure_rate> omega;
		std::vector<weighted_heating> raw_face_heating;
		std::vector<weighted_heating> face_heating;
		std::vector<heating_rate_t<double>> fast_heating;
		std::vector<heating_rate_t<double>> slow_heating;
		std::vector<acceleration_t<double>> raw_east;
		std::vector<acceleration_t<double>> raw_north;
		std::vector<acceleration_t<double>> fast_east;
		std::vector<acceleration_t<double>> fast_north;
		std::vector<acceleration_t<double>> slow_east;
		std::vector<acceleration_t<double>> slow_north;
		std::vector<length_t<double>> height;
		std::vector<temperature_difference_t<double>> temperature_curvature;
		std::vector<double> log_pressure_curvature;
		std::vector<temperature_difference_t<double>> layer_warmth;
		std::vector<temperature_difference_t<double>> layer_lapse;
		std::vector<velocity_t<double>> east_curvature;
		std::vector<velocity_t<double>> north_curvature;
		std::vector<std::complex<double>> fourier_scratch;
	};

	struct global_model {
		sphere_grid grid;
		global_world world;
		std::vector<length_t<double>> surface_height;
		global_state state;
		dynamics_workspace work;
	};

	auto global_world_of(
		const planetary_system& system
	) -> global_world;

	auto mean_surface_pressure(
		const planetary_system& system
	) -> pressure_t<double>;

	auto make_sphere_grid(
		const dynamics_constants& constants,
		length_t<double> radius
	) -> sphere_grid;

	auto make_global_model(
		const dynamics_constants& constants,
		const global_world& world
	) -> global_model;

	auto cell_surfaces_of(
		const sphere_grid& grid,
		const planet_surface& surface,
		const surface_rules& rules
	) -> std::vector<cell_surface>;

	auto corner_rows(
		const sphere_grid& grid
	) -> std::size_t;

	auto cell_at(
		const sphere_grid& grid,
		std::size_t row,
		std::size_t column
	) -> std::size_t;

	auto cell_level_at(
		const sphere_grid& grid,
		std::size_t layer,
		std::size_t row,
		std::size_t column
	) -> std::size_t;

	auto corner_at(
		const sphere_grid& grid,
		std::size_t row,
		std::size_t column
	) -> std::size_t;

	auto corner_level_at(
		const sphere_grid& grid,
		std::size_t layer,
		std::size_t row,
		std::size_t column
	) -> std::size_t;

	auto east_of(
		const sphere_grid& grid,
		std::size_t column
	) -> std::size_t;

	auto west_of(
		const sphere_grid& grid,
		std::size_t column
	) -> std::size_t;

	auto cell_longitude(
		const sphere_grid& grid,
		std::size_t column
	) -> angle_t<double>;

	auto centre_of(
		temperature_t<double> south_west,
		temperature_t<double> south_east,
		temperature_t<double> north_west,
		temperature_t<double> north_east
	) -> temperature_t<double>;

	auto polar_filter(
		angle_t<double> latitude,
		std::size_t columns,
		angle_t<double> reference
	) -> row_filter;

	auto step_dynamics(
		global_model& model,
		const dynamics_constants& constants,
		row_schedule schedule
	) -> void;

	auto total_air_mass(
		const global_model& model
	) -> mass_t<double>;

	auto wind_speed_at(
		const global_model& model,
		std::size_t at
	) -> velocity_t<double>;

	auto fastest_corner(
		const global_model& model
	) -> std::size_t;

	auto fastest_wind(
		const global_model& model
	) -> velocity_t<double>;

	auto advection_energy_of(
		global_model& model,
		const dynamics_constants& constants
	) -> energy_balance;

	auto conversion_energy_of(
		global_model& model,
		const dynamics_constants& constants
	) -> energy_balance;

	auto heat_advection_of(
		global_model& model,
		const dynamics_constants& constants
	) -> heat_advection_balance;

	auto add_dynamics_rows(
		dynamics_record& record,
		global_model& model,
		const dynamics_constants& constants,
		instant at,
		angle_t<double> poleward_of
	) -> void;
}

namespace gse::weather {
	template <typename Body>
	auto for_each_row(
		std::size_t rows,
		row_schedule schedule,
		Body&& body
	) -> void;

	auto row_helpers(
		row_schedule schedule,
		task::lane lane
	) -> std::size_t;

	auto row_threads(
		row_schedule schedule
	) -> std::size_t;

	auto equator_outward(
		std::size_t rows,
		std::size_t taken
	) -> std::size_t;

	auto cell_layers(
		const sphere_grid& grid,
		std::size_t row
	) -> strided_rows;

	auto corner_layers(
		const sphere_grid& grid,
		std::size_t row
	) -> strided_rows;

	auto fourier_scratch_of(
		dynamics_workspace& work,
		const sphere_grid& grid,
		std::size_t row
	) -> std::span<std::complex<double>>;

	auto cell_edge_at(
		const sphere_grid& grid,
		std::size_t edge,
		std::size_t row,
		std::size_t column
	) -> std::size_t;

	auto gravity_wave_speed(
		const global_model& model
	) -> velocity_t<double>;

	auto east_face_flux(
		const global_model& model,
		std::size_t layer,
		std::size_t row,
		std::size_t column
	) -> layer_flux;

	auto north_face_flux(
		const global_model& model,
		std::size_t layer,
		std::size_t row,
		std::size_t column
	) -> layer_flux;

	auto carried_east_flux(
		const global_model& model,
		std::size_t layer,
		std::size_t row,
		std::size_t column
	) -> layer_flux;

	auto east_face_wind(
		const global_model& model,
		std::size_t layer,
		std::size_t row,
		std::size_t column
	) -> area_rate;

	auto north_face_wind(
		const global_model& model,
		std::size_t layer,
		std::size_t row,
		std::size_t column
	) -> area_rate;

	auto cell_share(
		const sphere_grid& grid,
		std::size_t row
	) -> double;

	auto corner_mass(
		const global_model& model,
		std::size_t layer,
		std::size_t row,
		std::size_t column
	) -> product_t<pressure_t<double>, area_t<double>>;

	auto corner_east_flux(
		const global_model& model,
		std::size_t layer,
		std::size_t row,
		std::size_t column
	) -> layer_flux;

	auto corner_south_flux(
		const global_model& model,
		std::size_t layer,
		std::size_t cell_row,
		std::size_t column
	) -> layer_flux;

	auto corner_rising(
		const global_model& model,
		std::size_t edge,
		std::size_t row,
		std::size_t column
	) -> layer_flux;

	auto cell_mass_change(
		const global_model& model,
		std::size_t layer,
		std::size_t row,
		std::size_t column
	) -> layer_flux;

	auto corner_mass_change(
		const global_model& model,
		std::size_t layer,
		std::size_t row,
		std::size_t column
	) -> layer_flux;

	auto measure_corner_fluxes(
		global_model& model,
		std::size_t row
	) -> void;

	auto measure_east_steps(
		const sphere_grid& grid,
		std::span<const pressure_t<double>> surface_pressure,
		std::size_t row,
		std::span<double> steps
	) -> void;

	auto measure_north_steps(
		global_model& model,
		std::size_t row
	) -> void;

	auto measure_east_faces(
		global_model& model,
		std::size_t row
	) -> void;

	auto measure_north_faces(
		global_model& model,
		std::size_t row
	) -> void;

	auto measure_faces(
		global_model& model,
		std::size_t row
	) -> void;

	auto measure_divergence(
		global_model& model,
		std::size_t row
	) -> void;

	auto measure_mean_lapse(
		global_model& model
	) -> void;

	auto measure_temperature_curvature(
		global_model& model,
		std::size_t row
	) -> void;

	auto measure_wind_curvature(
		global_model& model,
		std::size_t row
	) -> void;

	auto advance_mass_and_heat(
		global_model& model,
		std::size_t row,
		time_t<double> step
	) -> void;

	auto measure_heights(
		global_model& model,
		std::size_t row
	) -> void;

	auto advance_wind(
		global_model& model,
		std::size_t row,
		double divergence_damping,
		time_t<double> step
	) -> void;

	auto slow_heating_of(
		global_model& model,
		std::size_t row,
		time_t<double> damping_time
	) -> void;

	auto slow_wind_of(
		global_model& model,
		std::size_t row,
		time_t<double> damping_time
	) -> void;

	auto evaluate_slow(
		global_model& model,
		const dynamics_constants& constants,
		row_schedule schedule
	) -> void;

	auto transfer_mass(
		global_model& model,
		std::size_t row,
		time_t<double> step
	) -> void;

	auto transfer_sinking(
		global_model& model,
		std::size_t row,
		time_t<double> step
	) -> void;

	auto open_transfer(
		global_model& model
	) -> void;

	auto take_small_step(
		global_model& model,
		const dynamics_constants& constants,
		row_schedule schedule,
		time_t<double> step,
		bool transfers_mass
	) -> void;

	auto advance_pass(
		global_model& model,
		const dynamics_constants& constants,
		row_schedule schedule,
		time_t<double> pass,
		time_t<double> longest_small_step
	) -> void;

	auto longest_small_step_of(
		const global_model& model,
		const dynamics_constants& constants
	) -> time_t<double>;

	auto passes_of(
		const global_model& model,
		const dynamics_constants& constants
	) -> double;

	auto small_steps_in(
		time_t<double> stage,
		time_t<double> longest_small_step
	) -> double;
}

template <typename Body>
auto gse::weather::for_each_row(const std::size_t rows, const row_schedule schedule, Body&& body) -> void {
	std::atomic<std::size_t> claimed{ 0 };
	const auto claim_rows = [&] {
		for (std::size_t taken = claimed.fetch_add(1, std::memory_order_relaxed); taken < rows; taken = claimed.fetch_add(1, std::memory_order_relaxed)) {
			body(equator_outward(rows, taken));
		}
	};
	const auto post_helpers = [&](task::group& helpers, const task::lane lane) {
		const std::size_t count = row_helpers(schedule, lane);
		for (std::size_t helper = 0; helper < count; ++helper) {
			helpers.post(claim_rows, trace_id<"weather::dynamics_rows">());
		}
	};
	task::group background{ trace_id<"weather::dynamics_rows">(), task::lane::background };
	post_helpers(background, task::lane::background);
	task::group workers{ trace_id<"weather::dynamics_rows">(), task::lane::worker };
	post_helpers(workers, task::lane::worker);
	trace::scope_guard _{ trace_id<"weather::dynamics_rows">() };
	claim_rows();
}
