module gse.fluid:liquid_impl;

import std;

import gse.assets;
import gse.concurrency;
import gse.config;
import gse.core;
import gse.fs;
import gse.log;
import gse.math;
import gse.meta;

import :liquid;
import :pbf;

gse::fluid::liquid::liquid(const std::filesystem::path& filepath) : identifiable(config::asset_tag(filepath)), m_path(filepath) {}

auto gse::fluid::liquid::load(asset::load_ctx&) -> async::task<asset_result> {
	auto loaded = load_baked<baked>(m_path);
	if (!loaded) {
		co_return std::unexpected(std::move(loaded.error()));
	}
	m_properties = loaded->properties;
	co_return asset_result{};
}

auto gse::fluid::liquid::properties() const -> const liquid_properties& {
	return m_properties;
}

auto gse::fluid::describes_a_liquid(const liquid_properties& properties) -> bool {
	const liquid_mechanics& mechanics = properties.mechanics;
	const liquid_optics& optics = properties.optics;
	const bool absorbing = optics.absorption_red >= inverse_length_t<double>{} && optics.absorption_green >= inverse_length_t<double>{} && optics.absorption_blue >= inverse_length_t<double>{};
	const bool scattering = optics.scattering_red >= inverse_length_t<double>{} && optics.scattering_green >= inverse_length_t<double>{} && optics.scattering_blue >= inverse_length_t<double>{};
	return mechanics.rest_density > density_t<double>{}
		&& mechanics.viscosity > dynamic_viscosity_t<double>{}
		&& mechanics.surface_tension > surface_tension_t<double>{}
		&& mechanics.freezing_point > temperature_t<double>{}
		&& mechanics.latent_heat > specific_energy_t<double>{}
		&& absorbing
		&& scattering
		&& optics.refractive_index >= 1.0
		&& optics.foam >= 0.0
		&& std::isfinite(mechanics.rest_density.as<kilograms_per_cubic_meter>())
		&& std::isfinite(mechanics.viscosity.as<pascal_seconds>())
		&& std::isfinite(mechanics.surface_tension.as<newtons_per_meter>())
		&& std::isfinite(mechanics.latent_heat.as<joules_per_kilogram>())
		&& std::isfinite(optics.refractive_index)
		&& mechanics.viscosity <= stable_viscosity(mechanics.rest_density);
}

auto gse::fluid::parse_liquid(const std::string_view text) -> std::optional<liquid_properties> {
	liquid_properties properties;
	for (const auto& section : layout_store::parse_sections(text)) {
		if (section.name == "Mechanics") {
			meta::read_fields(section.values, properties.mechanics);
		}
		else if (section.name == "Optics") {
			meta::read_fields(section.values, properties.optics);
		}
	}
	if (!describes_a_liquid(properties)) {
		return std::nullopt;
	}
	return properties;
}

auto gse::fluid::bake(const std::filesystem::path& src, liquid::baked& out) -> bool {
	std::ifstream file(src, std::ios::binary);
	if (!file.is_open()) {
		log::println(log::level::warning, log::category::assets, "Failed to open liquid source: {}", src.generic_display_string());
		return false;
	}
	const std::string text(std::istreambuf_iterator<char>(file), {});

	const std::optional<liquid_properties> properties = parse_liquid(text);
	if (!properties) {
		log::println(
			log::level::warning,
			log::category::assets,
			"Liquid {} needs a [Mechanics] section with a positive, finite rest_density, viscosity, surface_tension, freezing_point and latent_heat, and an [Optics] section with absorption and scattering of 0 or more in red, green and blue, a refractive_index of 1 or more and a foam of 0 or more, each quantity with its unit; the particle solver is stable only up to a viscosity of {} for each 1000 kg/m^3 of rest density",
			src.generic_display_string(),
			stable_viscosity(kilograms_per_cubic_meter(1000.0))
		);
		return false;
	}

	out.properties = *properties;
	return true;
}
