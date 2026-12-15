export module gse.weather:star_system;

import gse.math;
import std;

export namespace gse::weather {
	constexpr std::size_t star_capacity = 2;

	using gravitational_parameter = product_t<gravitational_constant_t<double>, mass_t<double>>;

	struct kepler_orbit {
		length_t<double> semi_major_axis;
		double eccentricity = 0.0;
		angle_t<double> inclination;
		angle_t<double> ascending_node;
		angle_t<double> periapsis_argument;
		angle_t<double> mean_anomaly_at_epoch;
	};

	struct star {
		mass_t<double> mass;
		power_t<double> luminosity;
	};

	struct companion_star {
		star body;
		kepler_orbit orbit;
	};

	struct spin {
		angle_t<double> tilt;
		angle_t<double> pole_longitude;
		time_t<double> rotation_period;
		angle_t<double> meridian_at_epoch;
	};

	struct atmosphere_description {
		specific_gas_constant_t<double> specific_gas_constant;
		specific_heat_capacity_t<double> specific_heat;
		double greenhouse = 1.0;
		length_t<double> ozone_column;
		double aerosol_depth = 0.0;
	};

	struct ocean_description {
		length_t<double> surface_layer_depth;
	};

	struct open_ocean {};

	struct land_patch {
		angle_t<double> centre_latitude;
		angle_t<double> centre_longitude;
		angle_t<double> radius;
	};

	struct surface_map {
		std::size_t columns = 0;
		std::size_t rows = 0;
		std::vector<double> land;
		std::vector<double> ice;
		std::vector<length_t<double>> height;
	};

	using planet_surface = std::variant<open_ocean, land_patch, surface_map>;

	struct planetary_system {
		star primary;
		std::optional<companion_star> companion;
		kepler_orbit orbit;
		spin rotation;
		mass_t<double> mass;
		length_t<double> radius;
		atmosphere_description atmosphere;
		mass_t<double> atmosphere_mass;
		ocean_description ocean;
		planet_surface surface;
	};

	struct site_location {
		angle_t<double> latitude;
		angle_t<double> longitude;
	};

	struct star_sight {
		vec3d toward;
		length_t<double> distance;
		irradiance_t<double> normal_irradiance;
	};

	struct local_frame {
		vec3d east;
		vec3d north;
		vec3d up;
	};

	struct star_light {
		double zenith_cosine = 0.0;
		irradiance_t<double> normal_irradiance;
	};

	struct sky_position {
		angle_t<double> elevation;
		angle_t<double> azimuth;
	};

	auto newtonian_constant() -> gravitational_constant_t<double>;

	auto orbital_period(
		length_t<double> semi_major_axis,
		gravitational_parameter attraction
	) -> time_t<double>;

	auto eccentric_anomaly(
		angle_t<double> mean_anomaly,
		double eccentricity
	) -> angle_t<double>;

	auto orbit_position(
		const kepler_orbit& orbit,
		gravitational_parameter attraction,
		time_t<double> since_epoch
	) -> vec3<length_t<double>>;

	auto star_sights(
		const planetary_system& system,
		time_t<double> since_epoch
	) -> std::inplace_vector<star_sight, star_capacity>;

	auto local_frame_of(
		const spin& rotation,
		const site_location& site,
		time_t<double> since_epoch
	) -> local_frame;

	auto sky_position_in(
		const local_frame& frame,
		const vec3d& toward
	) -> sky_position;

	auto hour_angle_in(
		const local_frame& frame,
		const site_location& site,
		const vec3d& toward
	) -> angle_t<double>;

	auto starlight_at(
		const planetary_system& system,
		std::span<const star_sight> sights,
		const site_location& location,
		time_t<double> from,
		time_t<double> step
	) -> std::inplace_vector<star_light, star_capacity>;

	auto horizontal_irradiance(
		irradiance_t<double> normal_irradiance,
		angle_t<double> elevation
	) -> irradiance_t<double>;

	auto surface_gravity(
		const planetary_system& system
	) -> acceleration_t<double>;

	auto rotation_rate(
		const spin& rotation
	) -> angular_velocity_t<double>;

	auto year_of(
		const planetary_system& system
	) -> time_t<double>;

	auto lies_on_land(
		const land_patch& land,
		const site_location& place
	) -> bool;
}

namespace gse::weather {
	auto full_turn() -> angle_t<double>;

	auto stars_mass(
		const planetary_system& system
	) -> mass_t<double>;

	auto orbit_attraction(
		const planetary_system& system
	) -> gravitational_parameter;

	auto sight_of(
		const star& source,
		const vec3<length_t<double>>& from_planet
	) -> star_sight;

	auto pole_of(
		const spin& rotation
	) -> vec3d;
}
