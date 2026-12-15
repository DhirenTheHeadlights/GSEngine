module gse.weather:planet_impl;

import gse.assets;
import gse.concurrency;
import gse.config;
import gse.core;
import gse.fs;
import gse.log;
import gse.math;
import gse.meta;
import std;

import :planet;
import :star_system;

gse::weather::planet::planet(const std::filesystem::path& filepath)
	: identifiable(config::asset_tag(filepath)), m_path(filepath) {}

auto gse::weather::planet::load(asset::load_ctx&) -> async::task<asset_result> {
	auto loaded = load_baked<baked>(m_path);
	if (!loaded) {
		co_return std::unexpected(std::move(loaded.error()));
	}
	m_system = std::move(loaded->system);
	co_return asset_result{};
}

auto gse::weather::planet::system() const -> const planetary_system& {
	return m_system;
}

auto gse::weather::planet::baked_path() const -> const std::filesystem::path& {
	return m_path;
}

auto gse::weather::describes_a_star(const star& source) -> bool {
	return source.mass > mass_t<double>{} && source.luminosity > power_t<double>{};
}

auto gse::weather::describes_an_orbit(const kepler_orbit& orbit) -> bool {
	return orbit.semi_major_axis > length_t<double>{} && orbit.eccentricity >= 0.0 && orbit.eccentricity < solvable_eccentricity;
}

auto gse::weather::describes_a_body(const planet_body_source& body) -> bool {
	return body.mass > mass_t<double>{} && body.radius > length_t<double>{};
}

auto gse::weather::describes_an_atmosphere(const atmosphere_description& atmosphere, const planet_air_source& air) -> bool {
	return atmosphere.specific_gas_constant > specific_gas_constant_t<double>{} && atmosphere.specific_heat > atmosphere.specific_gas_constant && atmosphere.greenhouse >= 0.0 && atmosphere.ozone_column >= length_t<double>{} && atmosphere.aerosol_depth >= 0.0 && air.mass > mass_t<double>{};
}

auto gse::weather::describes_an_ocean(const ocean_description& ocean) -> bool {
	return ocean.surface_layer_depth > length_t<double>{};
}

auto gse::weather::describes_surface(const planet_surface& surface) -> bool {
	if (const land_patch* land = std::get_if<land_patch>(&surface)) {
		return describes_patch(*land);
	}
	if (const surface_map* map = std::get_if<surface_map>(&surface)) {
		return describes_map(*map);
	}
	return true;
}

auto gse::weather::describes_patch(const land_patch& land) -> bool {
	return land.radius > degrees(0.0) && land.radius < degrees(180.0) && abs(land.centre_latitude) <= degrees(90.0);
}

auto gse::weather::describes_map(const surface_map& map) -> bool {
	const std::size_t cells = map.columns * map.rows;
	if (cells == 0 || map.land.size() != cells || map.ice.size() != cells || map.height.size() != cells) {
		return false;
	}
	for (std::size_t cell = 0; cell < cells; ++cell) {
		const double land = map.land[cell];
		const double ice = map.ice[cell];
		if (!(land >= 0.0 && land <= 1.0 && ice >= 0.0 && ice <= land && isfinite(map.height[cell]))) {
			return false;
		}
	}
	return true;
}

auto gse::weather::bake(const std::filesystem::path& src, planet::baked& out) -> bool {
	std::ifstream file(src, std::ios::binary);
	if (!file.is_open()) {
		log::println(
			log::level::warning,
			log::category::assets,
			"Failed to open planet source: {}",
			src.generic_display_string()
		);
		return false;
	}
	const std::string text(std::istreambuf_iterator<char>(file), {});

	planetary_system system;
	planet_body_source body;
	planet_air_source air;
	std::size_t surfaces = 0;
	for (const auto& section : layout_store::parse_sections(text)) {
		if (section.name == "Star") {
			meta::read_fields(section.values, system.primary);
		}
		else if (section.name == "Companion") {
			auto& companion = system.companion.emplace();
			meta::read_fields(section.values, companion.body);
			meta::read_fields(section.values, companion.orbit);
		}
		else if (section.name == "Orbit") {
			meta::read_fields(section.values, system.orbit);
		}
		else if (section.name == "Spin") {
			meta::read_fields(section.values, system.rotation);
		}
		else if (section.name == "Planet") {
			meta::read_fields(section.values, body);
		}
		else if (section.name == "Atmosphere") {
			meta::read_fields(section.values, system.atmosphere);
			meta::read_fields(section.values, air);
		}
		else if (section.name == "Ocean") {
			meta::read_fields(section.values, system.ocean);
		}
		else if (section.name == "Land") {
			meta::read_fields(section.values, system.surface.emplace<land_patch>());
			++surfaces;
		}
		else if (section.name == "Surface") {
			meta::read_fields(section.values, system.surface.emplace<surface_map>());
			++surfaces;
		}
	}
	system.mass = body.mass;
	system.radius = body.radius;
	system.atmosphere_mass = air.mass;

	const bool lit = describes_a_star(system.primary) && (!system.companion || (describes_a_star(system.companion->body) && describes_an_orbit(system.companion->orbit)));
	const bool orbiting = describes_an_orbit(system.orbit) && describes_a_body(body);
	const bool turning = system.rotation.rotation_period > time_t<double>{};
	if (!lit || !orbiting || !turning || !describes_an_atmosphere(system.atmosphere, air) || !describes_an_ocean(system.ocean) || surfaces > 1 || !describes_surface(system.surface)) {
		log::println(
			log::level::warning,
			log::category::assets,
			"Planet {} needs a [Star] section with a positive mass and luminosity, an [Orbit] section with a positive semi_major_axis and an eccentricity from 0 to below {}, a [Spin] section with a positive rotation_period, a [Planet] section with a positive mass and radius, an [Atmosphere] section with a positive specific_gas_constant, a specific_heat above it, a greenhouse of 0 or more, an ozone_column and aerosol_depth of 0 or more and a positive mass, and an [Ocean] section with a positive surface_layer_depth, each quantity with its unit; a [Land] section, when present, needs a centre_latitude within 90 deg, a centre_longitude and a radius between 0 and 180 deg; a [Surface] section, when present instead, needs columns and rows and as many land shares from 0 to 1, ice shares from 0 to the land share and finite heights with their unit as it has cells, written by weather_probe.py planet-surface; a [Companion] section, when present, needs the star's and the orbit's fields together",
			src.generic_display_string(),
			solvable_eccentricity
		);
		return false;
	}

	out.system = system;
	return true;
}
