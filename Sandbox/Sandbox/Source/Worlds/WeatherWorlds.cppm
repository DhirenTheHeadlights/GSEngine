export module sandbox:weather_worlds;

import std;
import gse;

import :worlds;

export namespace sandbox {
	constexpr std::size_t weather_earth_stations = 12;
	constexpr std::size_t weather_sea_columns = 2;

	auto weather_earth_scene_setup(
		gse::scene& s
	) -> void;

	auto weather_twin_scene_setup(
		gse::scene& s
	) -> void;

	struct sea_world_spec {
		std::string_view prefix;
		std::string_view planet;
		std::string_view description;
		bool continues_climate = false;
	};

	[[nodiscard]] auto sea_world(
		const sea_world_spec& spec
	) -> gse::scene::setup_fn;
}

namespace sandbox {
	struct weather_station {
		std::string_view name;
		gse::weather::site_location location;
		gse::weather::site_surface surface = gse::weather::site_surface::land;
	};

	auto earth_stations() -> std::array<weather_station, weather_earth_stations>;

	auto sea_columns() -> std::array<weather_station, weather_sea_columns>;

	auto spawn_weather_surroundings(
		gse::scene& s,
		std::string_view prefix
	) -> void;

	auto spawn_weather_station(
		gse::scene& s,
		const weather_station& station
	) -> gse::id;

	auto spawn_planet(
		gse::scene& s,
		std::string_view name,
		std::string_view description,
		gse::id home,
		bool continues_climate = false
	) -> void;
}

auto sandbox::earth_stations() -> std::array<weather_station, weather_earth_stations> {
	const auto at = [](const std::string_view name, const gse::angle_t<double> latitude, const gse::angle_t<double> longitude) {
		return weather_station{
			.name = name,
			.location = {
				.latitude = latitude,
				.longitude = longitude,
			},
		};
	};
	return {
		at("London", gse::degrees(51.479167), gse::degrees(-0.450556)),
		at("Singapore", gse::degrees(1.368056), gse::degrees(103.982500)),
		at("Mumbai", gse::degrees(19.116667), gse::degrees(72.850000)),
		at("Darwin", gse::degrees(-12.423889), gse::degrees(130.892500)),
		at("Cairo", gse::degrees(30.133333), gse::degrees(31.400000)),
		at("Denver", gse::degrees(39.832778), gse::degrees(-104.657500)),
		at("Athens", gse::degrees(37.900000), gse::degrees(23.750000)),
		at("Oklahoma City", gse::degrees(35.388889), gse::degrees(-97.600556)),
		at("Miami", gse::degrees(25.790556), gse::degrees(-80.316389)),
		at("Moscow", gse::degrees(55.833333), gse::degrees(37.616667)),
		at("Yakutsk", gse::degrees(62.016667), gse::degrees(129.716667)),
		at("Vostok", gse::degrees(-78.500000), gse::degrees(106.900000)),
	};
}

auto sandbox::sea_columns() -> std::array<weather_station, weather_sea_columns> {
	const auto at = [](const std::string_view name, const gse::angle_t<double> latitude, const gse::angle_t<double> longitude) {
		return weather_station{
			.name = name,
			.location = {
				.latitude = latitude,
				.longitude = longitude,
			},
			.surface = gse::weather::site_surface::sea,
		};
	};
	return {
		at("Equatorial Pacific", gse::degrees(0.0), gse::degrees(165.0)),
		at("Sea of Okhotsk", gse::degrees(53.0), gse::degrees(150.0)),
	};
}

auto sandbox::spawn_weather_surroundings(gse::scene& s, const std::string_view prefix) -> void {
	spawn_outdoor_ground(
		s,
		{
			.prefix = prefix,
			.floor_size = gse::vec3<gse::length>(gse::kilometers(40.f), gse::meters(1.f), gse::kilometers(40.f)),
			.mountain_outer_radius = gse::meters(6000.f),
			.mountain_peak_height = gse::meters(1030.f),
			.mountain_color = gse::vec3f(0.19f, 0.21f, 0.26f),
			.mountain_seed = 8821u,
		}
	);

	s.build(std::format("{} Camera", prefix))
		.with<gse::free_camera::component>({
			.initial_position = gse::vec3<gse::position>(gse::meters(0.f), gse::meters(4.f), gse::meters(70.f)),
			.priority = 60,
			.speed = gse::meters_per_second(30.f),
			.yaw = gse::degrees(0.f),
			.pitch = gse::degrees(0.f),
			.collide_with_geometry = false,
		});
}

auto sandbox::spawn_weather_station(gse::scene& s, const weather_station& station) -> gse::id {
	return s.build(std::string(station.name))
		.with<gse::weather::site_component>({
			.location = station.location,
			.surface = station.surface,
		})
		.identify();
}

auto sandbox::spawn_planet(gse::scene& s, const std::string_view name, const std::string_view description, const gse::id home, const bool continues_climate) -> void {
	s.build(std::string(name))
		.with<gse::weather::planet_component>({
			.description = gse::find_or_generate_id(description),
			.site = home,
			.continues_climate = continues_climate,
		});
}

auto sandbox::weather_earth_scene_setup(gse::scene& s) -> void {
	spawn_weather_surroundings(s, "WeatherEarth");

	const auto stations = earth_stations();
	const gse::id home = spawn_weather_station(s, stations.front());
	for (const weather_station& station : stations | std::views::drop(1)) {
		spawn_weather_station(s, station);
	}
	spawn_planet(s, "Earth", "Planets/earth", home);
}

auto sandbox::weather_twin_scene_setup(gse::scene& s) -> void {
	spawn_weather_surroundings(s, "WeatherTwin");

	const gse::id home = spawn_weather_station(
		s,
		{
			.name = "Twin Station",
			.location = {
				.latitude = gse::degrees(35.0),
				.longitude = gse::degrees(0.0),
			},
		}
	);
	spawn_planet(s, "Twin Planet", "Planets/twin_suns", home);
}

auto sandbox::sea_world(const sea_world_spec& spec) -> gse::scene::setup_fn {
	return [spec](gse::scene& s) -> void {
		spawn_weather_surroundings(s, spec.prefix);

		const auto columns = sea_columns();
		const gse::id home = spawn_weather_station(s, columns.front());
		for (const weather_station& column : columns | std::views::drop(1)) {
			spawn_weather_station(s, column);
		}
		spawn_planet(s, spec.planet, spec.description, home, spec.continues_climate);
	};
}
