export module gse.surface_weather;

import gse.core;
import gse.math;
import std;

export namespace gse::surface_weather {
	enum class precipitation : std::uint8_t {
		none,
		rain,
		snow,
		ice_pellets,
		freezing_rain,
	};

	struct published {
		id site;
		vec3<position_t<double>> origin;
		area_t<double> extent;
		velocity_t<double> rain;
		velocity_t<double> snow;
		velocity_t<double> ice_pellets;
		velocity_t<double> freezing_rain;
		velocity_t<double> evaporation_potential;
		velocity_t<double> infiltration;
		velocity_t<double> melt;
		length_t<double> drop_size;
		precipitation kind = precipitation::none;
		temperature_t<double> air_temperature;
		temperature_t<double> skin_temperature;
		vec2<velocity_t<double>> wind;
		velocity_t<double> gust;
		length_t<double> visibility;
	};

	struct water_report {
		id site;
		time_t<double> span;
		length_t<double> liquid_depth;
		length_t<double> ice_depth;
		volume_t<double> evaporated;
		volume_t<double> infiltrated;
		volume_t<double> run_off;
		volume_t<double> refused;
		volume_t<double> overflowed;
	};
}
