export module gse.weather:visibility;

import std;

import gse.math;

import :column;

export namespace gse::weather {
	auto screen_visibility(
		const column& c,
		const column_world& world,
		const model_constants& constants
	) -> length_t<double>;

	auto extinction_of(
		density_t<double> content,
		const extinction_fit& fit,
		const visibility_constants& constants
	) -> inverse_length;

	auto falling_content(
		mass_flux flux,
		velocity_t<double> speed,
		density_t<double> content,
		double exponent
	) -> density_t<double>;
}
