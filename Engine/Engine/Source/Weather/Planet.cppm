export module gse.weather:planet;

import gse.assets;
import gse.concurrency;
import gse.core;
import gse.math;
import std;

import :star_system;

export namespace gse::weather {
	class planet : public identifiable {
	public:
		struct [[
			= asset_format::baked_ext<".gplanet">{},
			= asset_format::baked_dir<"Planets">{},
			= asset_format::source_dir<"Planets">{},
			= asset_format::source_exts<".planet">{},
			= asset_format::magic<0x47504C4E>{},
			= asset_format::version<6>{}
		]]
		baked {
			planetary_system system;
		};

		explicit planet(
			const std::filesystem::path& filepath
		);

		auto load(
			asset::load_ctx& ctx
		) -> async::task<asset_result>;

		auto system() const -> const planetary_system&;

		auto baked_path() const -> const std::filesystem::path&;

	private:
		std::filesystem::path m_path;
		planetary_system m_system;
	};

	auto bake(
		const std::filesystem::path& src,
		planet::baked& out
	) -> bool;

	enum class site_surface : std::uint8_t {
		land,
		sea,
	};

	struct site_component {
		site_location location;
		site_surface surface = site_surface::land;
	};

	struct planet_component {
		id description;
		id site;
		bool continues_climate = false;
	};
}

namespace gse::weather {
	constexpr double solvable_eccentricity = 0.9;

	struct planet_body_source {
		mass_t<double> mass;
		length_t<double> radius;
	};

	struct planet_air_source {
		mass_t<double> mass;
	};

	auto describes_a_star(
		const star& source
	) -> bool;

	auto describes_an_orbit(
		const kepler_orbit& orbit
	) -> bool;

	auto describes_a_body(
		const planet_body_source& body
	) -> bool;

	auto describes_an_atmosphere(
		const atmosphere_description& atmosphere,
		const planet_air_source& air
	) -> bool;

	auto describes_an_ocean(
		const ocean_description& ocean
	) -> bool;

	auto describes_surface(
		const planet_surface& surface
	) -> bool;

	auto describes_patch(
		const land_patch& land
	) -> bool;

	auto describes_map(
		const surface_map& map
	) -> bool;
}
