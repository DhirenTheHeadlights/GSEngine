export module gse.fluid:liquid;

import std;

import gse.assets;
import gse.concurrency;
import gse.core;
import gse.math;

export namespace gse::fluid {
	struct liquid_mechanics {
		density_t<double> rest_density;
		dynamic_viscosity_t<double> viscosity;
		surface_tension_t<double> surface_tension;
		temperature_t<double> freezing_point;
		specific_energy_t<double> latent_heat;
	};

	struct liquid_optics {
		inverse_length_t<double> absorption_red;
		inverse_length_t<double> absorption_green;
		inverse_length_t<double> absorption_blue;
		inverse_length_t<double> scattering_red;
		inverse_length_t<double> scattering_green;
		inverse_length_t<double> scattering_blue;
		double refractive_index = 0.0;
		double foam = 0.0;
	};

	struct liquid_properties {
		liquid_mechanics mechanics;
		liquid_optics optics;
	};

	class liquid : public identifiable {
	public:
		struct [[
			= asset_format::baked_ext<".gliquid">{},
			= asset_format::baked_dir<"Liquids">{},
			= asset_format::source_dir<"Liquids">{},
			= asset_format::source_exts<".liquid">{},
			= asset_format::built_ins<"water.liquid">{},
			= asset_format::magic<0x474C4951>{},
			= asset_format::version<2>{}
		]]
		baked {
			liquid_properties properties;
		};

		explicit liquid(
			const std::filesystem::path& filepath
		);

		auto load(
			asset::load_ctx& ctx
		) -> async::task<asset_result>;

		auto properties() const -> const liquid_properties&;

	private:
		std::filesystem::path m_path;
		liquid_properties m_properties;
	};

	auto describes_a_liquid(
		const liquid_properties& properties
	) -> bool;

	auto parse_liquid(
		std::string_view text
	) -> std::optional<liquid_properties>;

	auto bake(
		const std::filesystem::path& src,
		liquid::baked& out
	) -> bool;
}
