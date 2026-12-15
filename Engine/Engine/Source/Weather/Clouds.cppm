export module gse.weather:clouds;

import gse.math;
import std;

import :column;
import :thermodynamics;

export namespace gse::weather {
	auto form_cloud(
		column& c,
		const column_world& world,
		const model_constants& constants,
		time_t<double> step
	) -> mass_per_area;

	auto tropopause_share(
		const air_column& air,
		const cloud_constants& constants
	) -> double;

	auto critical_humidity_at(
		double share,
		double tropopause,
		const cloud_constants& constants
	) -> double;

	auto cloud_cover(
		std::span<const double> fractions
	) -> double;

	auto region_areas(
		double fraction
	) -> region_shares;

	auto overlap_of(
		double upper,
		double lower
	) -> region_overlap;
}

namespace gse::weather {
	constexpr int condensation_refinements = 6;
	constexpr int bracketed_refinements = 60;

	struct layer_water {
		temperature_t<double> liquid_temperature;
		double total = 0.0;
		double condensate = 0.0;
		double fraction = 0.0;
		double liquid = 1.0;
	};

	struct layer_forcing {
		pressure_t<double> pressure;
		double share = 0.0;
		double tropopause = 0.0;
		temperature_difference_t<double> warming;
	};

	auto water_of(
		const air_column& air,
		const column_world& world,
		const cloud_constants& constants,
		std::size_t layer
	) -> layer_water;

	auto temperature_of(
		const layer_water& water,
		const column_world& world
	) -> temperature_t<double>;

	auto store(
		air_column& air,
		const column_world& world,
		const layer_water& water,
		std::size_t layer
	) -> void;

	auto forcing_of(
		const column& c,
		const column_world& world,
		double tropopause,
		std::size_t layer,
		time_t<double> step
	) -> layer_forcing;

	auto nucleation_humidity(
		temperature_t<double> temperature,
		pressure_t<double> pressure,
		double share,
		double ice_saturation,
		const cloud_constants& constants
	) -> double;

	auto clear_air_saturation(
		temperature_t<double> temperature,
		pressure_t<double> pressure,
		double share,
		double saturation,
		const cloud_constants& constants
	) -> double;

	auto force_cloud(
		layer_water& water,
		const layer_forcing& forcing,
		const column_world& world,
		const cloud_constants& constants,
		cloud_split& split
	) -> void;

	auto erode_cloud(
		layer_water& water,
		const layer_forcing& forcing,
		const column_world& world,
		const cloud_constants& constants,
		time_t<double> step,
		cloud_split& split
	) -> void;

	auto clip_supersaturation(
		layer_water& water,
		const layer_forcing& forcing,
		const column_world& world,
		const cloud_constants& constants,
		cloud_split& split
	) -> double;

	auto tidy_cloud(
		layer_water& water,
		const cloud_constants& constants,
		cloud_split& split
	) -> void;

	auto converted_share(
		double in_cloud,
		inverse_time_t<double> rate,
		double threshold,
		time_t<double> step
	) -> double;

	auto rained_share(
		double in_cloud,
		mass_flux falling_from_above,
		temperature_t<double> temperature,
		const cloud_constants& constants,
		time_t<double> step
	) -> double;

	auto snowed_share(
		double in_cloud,
		temperature_t<double> temperature,
		const cloud_constants& constants,
		time_t<double> step
	) -> double;

	auto cloudy_landing_share(
		double from,
		double into
	) -> double;

	auto settle_ice(
		air_column& air,
		const column_workspace& work,
		const cloud_constants& constants,
		std::size_t layer,
		time_t<double> step
	) -> mass_per_area;
}
