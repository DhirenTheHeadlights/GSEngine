export module gse.weather:radiation;

import gse.math;
import std;

import :column;
import :thermodynamics;

export namespace gse::weather {
	struct radiative_exchange {
		irradiance_t<double> sunlight_in;
		irradiance_t<double> sunlight_out;
		irradiance_t<double> longwave_out;
		irradiance_t<double> surface_sunlight;
		irradiance_t<double> surface_sunlight_down;
		irradiance_t<double> surface_longwave_down;
		irradiance_t<double> surface_longwave_up;
		irradiance_t<double> surface_emission_escaping;
		irradiance_t<double> clear_sunlight_out;
		irradiance_t<double> clear_longwave_out;
		irradiance_t<double> clear_surface_emission_escaping;
		irradiance_t<double> clear_surface_longwave_down;
		irradiance_t<double> dry_surface_longwave_down;
		std::optional<cloud_longwave_split> cloud_phases;
	};

	struct cloud_depth {
		double liquid = 0.0;
		double ice = 0.0;
	};

	struct planck_rows {
		std::span<const double> below;
		std::span<const double> above;
		double along = 0.0;
	};

	struct absorber_paths {
		mass_per_area lines;
		mass_per_area continuum;
		mass_per_area carbon_dioxide;
		mass_per_area ozone;
		mass_per_area trace;
	};

	enum class longwave_absorbers : std::uint8_t {
		all,
		lines,
		continuum,
		carbon_dioxide,
		trace,
	};

	auto stefan_boltzmann() -> stefan_boltzmann_constant_t<double>;

	auto absorbing_only(
		const longwave_constants& constants,
		longwave_absorbers absorbers
	) -> longwave_constants;

	auto layer_source(
		irradiance_t<double> leaving,
		irradiance_t<double> entering,
		double depth,
		double passed
	) -> irradiance_t<double>;

	auto emission_slope(
		temperature_t<double> temperature
	) -> heat_transfer;

	auto make_longwave_spectrum(
		const longwave_constants& constants
	) -> longwave_spectrum;

	auto longwave_spectrum_for(
		const longwave_constants& constants
	) -> std::shared_ptr<const longwave_spectrum>;

	auto planck_rows_of(
		const longwave_spectrum& spectrum,
		temperature_t<double> temperature
	) -> planck_rows;

	auto planck_share(
		const planck_rows& rows,
		std::size_t bin
	) -> double;

	auto bin_emission(
		const longwave_spectrum& spectrum,
		temperature_t<double> temperature,
		std::span<irradiance_t<double>> into
	) -> void;

	auto absorber_paths_of(
		const column& c,
		const column_world& world,
		const longwave_spectrum& spectrum,
		std::size_t layer
	) -> absorber_paths;

	auto ice_effective_radius(
		const ice_radius_table& table,
		temperature_t<double> temperature
	) -> length_t<double>;

	auto ice_longwave_absorption(
		const radiation_constants& constants,
		temperature_t<double> temperature
	) -> mass_absorption;

	auto ice_backscatter(
		const radiation_constants& constants,
		temperature_t<double> temperature
	) -> double;

	auto in_cloud_depth(
		const air_column& air,
		const column_workspace& work,
		const radiation_constants& constants,
		std::size_t layer
	) -> cloud_depth;

	auto longwave_depths_of(
		const column& c,
		const column_world& world,
		const radiation_constants& constants,
		std::size_t layer
	) -> longwave_depths;

	auto ozone_absorbed(
		const ozone_shortwave_fit& fit,
		length_t<double> path
	) -> double;

	auto ozone_above_height(
		const ozone_shortwave_fit& fit,
		length_t<double> column_amount,
		length_t<double> height
	) -> length_t<double>;

	auto ozone_magnification(
		const ozone_shortwave_fit& fit,
		double cosine
	) -> double;

	auto ozone_transmittance(
		const column& c,
		const radiation_constants& constants,
		std::size_t layer,
		double cosine
	) -> double;

	auto reflected_ozone_transmittance(
		const column& c,
		const radiation_constants& constants,
		std::size_t layer,
		double cosine
	) -> double;

	auto aerosol_share_below(
		const aerosol_optics& optics,
		length_t<double> height
	) -> double;

	auto aerosol_upscatter(
		const aerosol_optics& optics
	) -> double;

	struct layer_optics {
		double scattered = 0.0;
		double reflectance = 0.0;
		double gas = 0.0;
		double rising_gas = 0.0;
		double transmittance = 0.0;
		double rising_transmittance = 0.0;
	};

	auto clear_optics(
		const column& c,
		const radiation_constants& constants,
		std::size_t layer,
		double cosine
	) -> layer_optics;

	auto radiate(
		column& c,
		const column_world& world,
		std::span<const star_light> stars,
		const model_constants& constants,
		time_t<double> start,
		time_t<double> step
	) -> radiative_exchange;
}

namespace gse::weather {
	using region_irradiance = std::array<irradiance_t<double>, cloud_regions>;
	using second_radiation_constant = product_t<length_t<double>, temperature_difference_t<double>>;

	constexpr double thin_layer_depth = 1.0e-3;

	struct clear_sunlight {
		irradiance_t<double> reflected;
		irradiance_t<double> surface_down;
	};

	enum class cloud_phase : std::uint8_t {
		liquid,
		ice,
	};

	struct cloud_longwave_path {
		std::span<const double> depth;
		std::span<const double> passed;
	};

	struct longwave_streams {
		std::span<irradiance_t<double>> downward;
		std::span<irradiance_t<double>> upward;
		std::span<irradiance_t<double>> surface_emission_absorbed;
		irradiance_t<double> surface_emission_escaping;
	};

	struct layer_crossing {
		std::span<const irradiance_t<double>> leaving_edge;
		std::span<const irradiance_t<double>> entering_edge;
		std::span<const double> gas_depth;
		std::span<const double> gas_passed;
		std::span<const double> gas_gradient_weight;
		region_shares area;
		double cloud_depth = 0.0;
		double cloud_passed = 1.0;
		bool clouded = false;
	};

	auto gradient_weight(
		double depth,
		double passed
	) -> double;

	auto lay_edge_temperatures(
		column& c,
		temperature_t<double> skin
	) -> void;

	auto edge_row(
		std::span<const irradiance_t<double>> edges,
		std::size_t edge,
		std::size_t bins
	) -> std::span<const irradiance_t<double>>;

	auto crossing_of(
		const column& c,
		const cloud_longwave_path& cloud,
		std::size_t layer,
		bool rising
	) -> layer_crossing;

	auto planck_above(
		double reduced_wavenumber
	) -> double;

	auto passed_through(
		double depth
	) -> double;

	auto bin_wavenumber(
		const longwave_constants& constants,
		std::size_t bin
	) -> inverse_length;

	auto reference_lines(
		const longwave_constants& constants,
		inverse_length wavenumber
	) -> mass_absorption;

	auto reference_continuum(
		const longwave_constants& constants,
		inverse_length wavenumber
	) -> mass_absorption;

	auto reference_carbon_dioxide(
		const longwave_constants& constants,
		inverse_length wavenumber
	) -> mass_absorption;

	auto foreign_continuum_at(
		const longwave_constants& constants,
		inverse_length wavenumber
	) -> mass_absorption;

	auto ozone_at(
		const longwave_constants& constants,
		inverse_length wavenumber
	) -> mass_absorption;

	auto trace_gases_at(
		const longwave_constants& constants,
		inverse_length wavenumber
	) -> mass_absorption;

	auto dry_gas_depth(
		const longwave_spectrum& spectrum,
		const absorber_paths& paths,
		std::size_t bin
	) -> double;

	auto seen_through(
		double reflectance,
		double falling,
		double rising,
		double below
	) -> double;

	auto arrange_regions(
		column& c
	) -> void;

	auto split(
		irradiance_t<double> flux,
		const region_shares& area
	) -> region_irradiance;

	auto summed(
		const region_irradiance& flux
	) -> irradiance_t<double>;

	auto summed(
		std::span<const irradiance_t<double>> flux
	) -> irradiance_t<double>;

	auto reflected_by(
		const region_irradiance& flux,
		const region_shares& albedo
	) -> irradiance_t<double>;

	auto passed_down(
		const region_overlap& joint,
		const region_shares& upper_area,
		const region_irradiance& leaving
	) -> region_irradiance;

	auto seen_below(
		const region_overlap& joint,
		const region_shares& upper_area,
		const region_shares& albedo
	) -> region_shares;

	auto downward_shares(
		const region_overlap& joint,
		const region_shares& upper_area
	) -> region_overlap;

	auto upward_shares(
		const region_overlap& joint,
		const region_shares& lower_area
	) -> region_overlap;

	auto band_emission(
		temperature_t<double> temperature,
		double planck_share
	) -> irradiance_t<double>;

	auto clear_the_sunlight_path(
		column& c,
		const radiation_constants& constants
	) -> void;

	auto hold_ozone_paths(
		column& c,
		const column_world& world,
		const radiation_constants& constants
	) -> void;

	auto hold_aerosol_depths(
		column& c,
		const column_world& world,
		const radiation_constants& constants
	) -> void;

	auto shine(
		column& c,
		const radiation_constants& constants,
		const star_light& star,
		double albedo,
		radiative_exchange& exchange
	) -> void;

	auto clear_sunlight_of(
		const column& c,
		const radiation_constants& constants,
		const star_light& star,
		double albedo
	) -> clear_sunlight;

	auto shine_clear(
		const column& c,
		const radiation_constants& constants,
		const star_light& star,
		double albedo,
		radiative_exchange& exchange
	) -> void;

	auto in_cloud_longwave_depth(
		const air_column& air,
		const column_workspace& work,
		const radiation_constants& constants,
		std::size_t layer
	) -> double;

	auto phase_longwave_depth(
		const air_column& air,
		const column_workspace& work,
		const radiation_constants& constants,
		std::size_t layer,
		cloud_phase phase
	) -> double;

	auto add_to(
		longwave_depths& into,
		const longwave_depths& depths
	) -> void;

	auto emit(
		column& c,
		const longwave_spectrum& spectrum,
		temperature_t<double> skin
	) -> void;

	auto cross_layer(
		std::span<irradiance_t<double>> clear,
		std::span<irradiance_t<double>> cloudy,
		const layer_crossing& crossing
	) -> void;

	auto carry_surface_emission(
		std::span<irradiance_t<double>> clear,
		std::span<irradiance_t<double>> cloudy,
		std::span<const double> gas,
		double cloud_passed,
		bool clouded
	) -> void;

	auto share_between_regions(
		std::span<irradiance_t<double>> clear,
		std::span<irradiance_t<double>> cloudy,
		const region_overlap& onward,
		bool from_clouded,
		bool to_clouded
	) -> void;

	auto clouded(
		const column_workspace& work,
		std::size_t layer
	) -> bool;

	auto stream_longwave(
		column& c,
		const cloud_longwave_path& cloud,
		longwave_streams& into
	) -> void;

	auto glow(
		column& c,
		const radiation_constants& constants,
		radiative_exchange& exchange
	) -> void;

	auto longwave_without(
		column& c,
		const radiation_constants& constants,
		cloud_phase kept
	) -> longwave_streams;

	auto split_cloud_longwave(
		column& c,
		const radiation_constants& constants
	) -> cloud_longwave_split;

	auto hold_clear_sky(
		column& c,
		const column_world& world,
		const longwave_spectrum& spectrum
	) -> void;

	auto measure_gas_paths(
		column& c,
		const column_world& world,
		const radiation_constants& constants,
		const longwave_spectrum& spectrum
	) -> void;

	auto heat_by_radiation(
		column& c,
		const column_world& world,
		time_t<double> step
	) -> void;

	auto radiation_interval(
		time_t<double> start,
		const radiation_constants& constants
	) -> std::int64_t;

	auto pass_surface_emission(
		column& c,
		const column_world& world,
		const radiative_exchange& lit,
		irradiance_t<double> emitted,
		time_t<double> step
	) -> irradiance_t<double>;
}
