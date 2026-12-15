export module gse.weather:large_scale;

import std;

import gse.math;

import :column;
import :thermodynamics;

export namespace gse::weather {
	using pressure_rate = quotient_t<pressure_t<double>, time_t<double>>;

	struct large_scale_level {
		double pressure_share = 1.0;
		temperature_t<double> temperature;
		double specific_humidity = 0.0;
		wind_vector wind;
		heating_rate_t<double> temperature_rate;
		inverse_time_t<double> humidity_rate;
		vec2<acceleration_t<double>> wind_rate;
	};

	struct large_scale_state {
		pressure_t<double> surface_pressure;
		pressure_rate surface_pressure_rate;
		std::vector<large_scale_level> levels;
	};

	auto describes_a_profile(
		const large_scale_state& state
	) -> bool;

	auto large_scale_at(
		const large_scale_state& state,
		double pressure_share
	) -> large_scale_level;

	auto rest_column(
		column& c,
		const large_scale_state& state
	) -> void;

	auto apply_large_scale(
		column& c,
		const large_scale_state& state,
		const column_world& world,
		angular_velocity_t<double> vertical_turning,
		const model_constants& constants,
		time_t<double> step
	) -> void;

	auto steer_wind(
		column& c,
		const large_scale_state& state,
		angular_velocity_t<double> vertical_turning,
		const model_constants& constants,
		time_t<double> step
	) -> void;
}

namespace gse::weather {
	auto pull_weight(
		const air_column& air,
		std::size_t layer,
		const large_scale_constants& pulling,
		time_t<double> step
	) -> double;
}
