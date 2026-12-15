export module gse.weather:mixing;

import std;

import gse.math;

import :column;
import :surface;
import :thermodynamics;

export namespace gse::weather {
	struct surface_exchange {
		irradiance_t<double> emitted;
		irradiance_t<double> sensible;
		irradiance_t<double> latent;
		mass_flux evaporation;
		irradiance_t<double> dissipation;
		mass_per_area shed;
		deposition settled;
	};

	auto mix(
		column& c,
		const column_world& world,
		const model_constants& constants,
		const surface_light& light,
		time_t<double> step
	) -> surface_exchange;

	auto momentum_shift(
		double stability,
		const mixing_constants& constants
	) -> double;

	auto heat_shift(
		double stability,
		const mixing_constants& constants
	) -> double;

	auto momentum_shift_slope(
		double stability,
		const mixing_constants& constants
	) -> double;

	auto heat_shift_slope(
		double stability,
		const mixing_constants& constants
	) -> double;

	struct richardson_fit {
		double richardson = 0.0;
		double slope = 0.0;
	};

	auto coefficients_at(
		length_t<double> height,
		const surface_roughness& roughness,
		inverse_length obukhov,
		const mixing_constants& constants
	) -> surface_coefficients;

	auto richardson_of_stability(
		double stability,
		length_t<double> height,
		const surface_roughness& roughness,
		const mixing_constants& constants
	) -> richardson_fit;

	auto stability_of(
		double richardson,
		length_t<double> height,
		const surface_roughness& roughness,
		std::optional<double> start,
		const mixing_constants& constants
	) -> double;

	auto gust_of(
		velocity_t<double> buoyancy,
		const column_world& world,
		const mixing_constants& constants
	) -> velocity_t<double>;

	auto screen_share(
		const surface_layer& layer,
		length_t<double> screen,
		const mixing_constants& constants
	) -> double;
}

namespace gse::weather {
	struct surface_moisture {
		double air = 0.0;
		double saturated = 0.0;
		double buoyancy_scale = 0.0;
		surface_wetness wetness;
		irradiance_t<double> sunlight;
	};

	struct surface_forcing {
		length_t<double> height;
		density_t<double> density;
		velocity_t<double> resolved;
		double heat_contrast = 0.0;
		surface_moisture moisture;
	};

	auto bulk_reference_height(
	) -> length_t<double>;

	auto moist_contrast_at(
		const surface_forcing& forcing,
		const surface_coefficients& coefficients,
		velocity_t<double> speed,
		const vegetation_constants& vegetation
	) -> double;

	auto gusting_speed(
		const surface_forcing& forcing,
		const surface_coefficients& coefficients,
		velocity_t<double> speed,
		const column_world& world,
		const mixing_constants& constants,
		const vegetation_constants& vegetation
	) -> velocity_t<double>;

	auto similarity_layer(
		surface_layer& layer,
		const surface_forcing& forcing,
		const column_world& world,
		const model_constants& constants
	) -> void;

	auto louis_layer(
		surface_layer& layer,
		const surface_forcing& forcing,
		length_t<double> roughness,
		const column_world& world,
		const mixing_constants& constants,
		const vegetation_constants& vegetation
	) -> void;

	auto screen_weight(
		double height_share,
		double neutral_drag,
		double momentum_drag,
		double heat_drag,
		bool stable,
		const mixing_constants& constants
	) -> double;

	auto momentum_profile(
		length_t<double> height,
		const surface_roughness& roughness,
		inverse_length obukhov,
		const mixing_constants& constants
	) -> double;

	auto scalar_profile(
		length_t<double> height,
		length_t<double> momentum_roughness,
		length_t<double> scalar_roughness,
		inverse_length obukhov,
		const mixing_constants& constants
	) -> double;

	auto surface_layer_of(
		const column& c,
		const column_world& world,
		const model_constants& constants,
		const surface_tile& tile,
		irradiance_t<double> sunlight
	) -> surface_layer;

	auto stability_factor(
		double stability,
		double shape,
		const mixing_constants& constants
	) -> double;

	auto exchange_between_layers(
		column& c,
		const column_world& world,
		const mixing_constants& constants,
		time_t<double> step
	) -> void;

	auto mix_wind(
		column& c,
		mass_per_area drag
	) -> void;
}
