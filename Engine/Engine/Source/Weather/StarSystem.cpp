module gse.weather:star_system_impl;

import std;

import gse.math;

import :star_system;

auto gse::weather::full_turn() -> angle_t<double> {
	return radians(2.0 * std::numbers::pi);
}

auto gse::weather::newtonian_constant() -> gravitational_constant_t<double> {
	return cubic_meters_per_kilogram_second_squared(6.67430e-11);
}

auto gse::weather::orbital_period(const length_t<double> semi_major_axis, const gravitational_parameter attraction) -> time_t<double> {
	const time_t<double> time_per_radian(sqrt(semi_major_axis * semi_major_axis * semi_major_axis / attraction));
	return time_per_radian * (2.0 * std::numbers::pi);
}

auto gse::weather::eccentric_anomaly(const angle_t<double> mean_anomaly, const double eccentricity) -> angle_t<double> {
	constexpr int refinements = 12;

	const angle_t<double> mean = wrap_angle(mean_anomaly);
	angle_t<double> eccentric = mean + radians(eccentricity * sin(mean));
	for (int refinement = 0; refinement < refinements; ++refinement) {
		const angle_t<double> excess = eccentric - radians(eccentricity * sin(eccentric)) - mean;
		eccentric -= excess / (1.0 - eccentricity * cos(eccentric));
	}
	return eccentric;
}

auto gse::weather::orbit_position(const kepler_orbit& orbit, const gravitational_parameter attraction, const time_t<double> since_epoch) -> vec3<length_t<double>> {
	const double eccentricity = orbit.eccentricity;
	const angle_t<double> mean = orbit.mean_anomaly_at_epoch + full_turn() * (since_epoch / orbital_period(orbit.semi_major_axis, attraction));
	const angle_t<double> eccentric = eccentric_anomaly(mean, eccentricity);
	const angle_t<double> true_anomaly = atan2(std::sqrt(1.0 - eccentricity * eccentricity) * sin(eccentric), cos(eccentric) - eccentricity);
	const length_t<double> radius = orbit.semi_major_axis * (1.0 - eccentricity * cos(eccentric));

	const angle_t<double> along = orbit.periapsis_argument + true_anomaly;
	const double cos_along = cos(along);
	const double sin_along = sin(along);
	const double cos_node = cos(orbit.ascending_node);
	const double sin_node = sin(orbit.ascending_node);
	const double cos_inclination = cos(orbit.inclination);
	const double sin_inclination = sin(orbit.inclination);

	return vec3<length_t<double>>(
		radius * (cos_node * cos_along - sin_node * sin_along * cos_inclination),
		radius * (sin_node * cos_along + cos_node * sin_along * cos_inclination),
		radius * (sin_along * sin_inclination)
	);
}

auto gse::weather::sight_of(const star& source, const vec3<length_t<double>>& from_planet) -> star_sight {
	const length_t<double> distance = magnitude(from_planet);
	return {
		.toward = normalize(from_planet),
		.distance = distance,
		.normal_irradiance = source.luminosity / (distance * distance * (4.0 * std::numbers::pi)),
	};
}

auto gse::weather::stars_mass(const planetary_system& system) -> mass_t<double> {
	return system.companion ? system.primary.mass + system.companion->body.mass : system.primary.mass;
}

auto gse::weather::orbit_attraction(const planetary_system& system) -> gravitational_parameter {
	return newtonian_constant() * (stars_mass(system) + system.mass);
}

auto gse::weather::year_of(const planetary_system& system) -> time_t<double> {
	return orbital_period(system.orbit.semi_major_axis, orbit_attraction(system));
}

auto gse::weather::star_sights(const planetary_system& system, const time_t<double> since_epoch) -> std::inplace_vector<star_sight, star_capacity> {
	const mass_t<double> star_mass = stars_mass(system);
	const vec3<length_t<double>> planet = orbit_position(system.orbit, orbit_attraction(system), since_epoch);

	std::inplace_vector<star_sight, star_capacity> sights;
	if (!system.companion) {
		sights.push_back(sight_of(system.primary, -planet));
		return sights;
	}

	const auto& [companion, mutual_orbit] = *system.companion;
	const vec3<length_t<double>> separation = orbit_position(mutual_orbit, newtonian_constant() * star_mass, since_epoch);
	const vec3<length_t<double>> primary_place = separation * -(companion.mass / star_mass);
	const vec3<length_t<double>> companion_place = separation * (system.primary.mass / star_mass);
	sights.push_back(sight_of(system.primary, primary_place - planet));
	sights.push_back(sight_of(companion, companion_place - planet));
	return sights;
}

auto gse::weather::pole_of(const spin& rotation) -> vec3d {
	const double sin_tilt = sin(rotation.tilt);
	return vec3d(sin_tilt * cos(rotation.pole_longitude), sin_tilt * sin(rotation.pole_longitude), cos(rotation.tilt));
}

auto gse::weather::local_frame_of(const spin& rotation, const site_location& site, const time_t<double> since_epoch) -> local_frame {
	const double cos_pole = cos(rotation.pole_longitude);
	const double sin_pole = sin(rotation.pole_longitude);

	const vec3d pole = pole_of(rotation);
	const vec3d rising_node(sin_pole, -cos_pole, 0.0);
	const vec3d quarter_turn = cross(pole, rising_node);

	const angle_t<double> meridian = rotation.meridian_at_epoch + full_turn() * (since_epoch / rotation.rotation_period) + site.longitude;
	const vec3d equator_at_meridian = rising_node * cos(meridian) + quarter_turn * sin(meridian);

	return {
		.east = quarter_turn * cos(meridian) - rising_node * sin(meridian),
		.north = pole * cos(site.latitude) - equator_at_meridian * sin(site.latitude),
		.up = equator_at_meridian * cos(site.latitude) + pole * sin(site.latitude),
	};
}

auto gse::weather::sky_position_in(const local_frame& frame, const vec3d& toward) -> sky_position {
	const angle_t<double> bearing = atan2(dot(toward, frame.east), dot(toward, frame.north));
	return {
		.elevation = asin(std::clamp(dot(toward, frame.up), -1.0, 1.0)),
		.azimuth = bearing < angle_t<double>{} ? bearing + full_turn() : bearing,
	};
}

auto gse::weather::hour_angle_in(const local_frame& frame, const site_location& site, const vec3d& toward) -> angle_t<double> {
	const vec3d meridian = frame.up * cos(site.latitude) - frame.north * sin(site.latitude);
	return atan2(-dot(toward, frame.east), dot(toward, meridian));
}

auto gse::weather::starlight_at(const planetary_system& system, const std::span<const star_sight> sights, const site_location& location, const time_t<double> from, const time_t<double> step) -> std::inplace_vector<star_light, star_capacity> {
	const local_frame middle = local_frame_of(system.rotation, location, from + step * 0.5);

	std::inplace_vector<star_light, star_capacity> lights;
	for (const star_sight& sight : sights) {
		lights.push_back({
			.zenith_cosine = std::max(dot(sight.toward, middle.up), 0.0),
			.normal_irradiance = sight.normal_irradiance,
		});
	}
	return lights;
}

auto gse::weather::horizontal_irradiance(const irradiance_t<double> normal_irradiance, const angle_t<double> elevation) -> irradiance_t<double> {
	return normal_irradiance * std::max(sin(elevation), 0.0);
}

auto gse::weather::surface_gravity(const planetary_system& system) -> acceleration_t<double> {
	return newtonian_constant() * system.mass / (system.radius * system.radius);
}

auto gse::weather::rotation_rate(const spin& rotation) -> angular_velocity_t<double> {
	return full_turn() / rotation.rotation_period;
}

auto gse::weather::lies_on_land(const land_patch& land, const site_location& place) -> bool {
	const double cosine = sin(land.centre_latitude) * sin(place.latitude) + cos(land.centre_latitude) * cos(place.latitude) * cos(place.longitude - land.centre_longitude);
	return cosine >= cos(land.radius);
}
