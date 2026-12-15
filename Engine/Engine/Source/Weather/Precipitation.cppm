export module gse.weather:precipitation;

import std;

import gse.math;

import :column;
import :thermodynamics;

export namespace gse::weather {
	auto fall(
		column& c,
		const column_world& world,
		const model_constants& constants,
		time_t<double> step
	) -> ground_precipitation;
}

namespace gse::weather {
	struct falling_streams {
		mass_flux rain;
		mass_flux melt;
		mass_flux snow;
		mass_flux pellets;
		mass_flux promised;
		double area = 0.0;
	};

	struct freezing {
		mass_flux from_melt;
		mass_flux from_rain;
	};

	auto liquid_of(
		const falling_streams& streams
	) -> mass_flux;

	auto spare_liquid_of(
		const falling_streams& streams
	) -> mass_flux;

	auto freezing_of(
		const falling_streams& streams,
		double frozen_share
	) -> freezing;

	auto freeze(
		falling_streams& streams,
		const freezing& frozen,
		double scale
	) -> mass_flux;

	auto solid_of(
		const falling_streams& streams
	) -> mass_flux;

	auto take_liquid(
		falling_streams& streams,
		mass_flux taken
	) -> void;

	auto take_solid(
		falling_streams& streams,
		mass_flux taken
	) -> void;

	auto evaporate_below_cloud(
		column& c,
		const column_world& world,
		const model_constants& constants,
		std::size_t layer,
		bool below_convective_base,
		falling_streams& convective,
		falling_streams& stratiform,
		time_t<double> step
	) -> void;

	auto melt_in_layer(
		column& c,
		const column_world& world,
		const model_constants& constants,
		std::size_t layer,
		falling_streams& convective,
		falling_streams& stratiform,
		time_t<double> step
	) -> void;

	auto freeze_in_layer(
		column& c,
		const column_world& world,
		const model_constants& constants,
		std::size_t layer,
		falling_streams& convective,
		falling_streams& stratiform,
		time_t<double> step
	) -> void;

	auto land(
		const falling_streams& streams,
		bool freezing_ground,
		time_t<double> step,
		ground_precipitation& fallen
	) -> void;
}
