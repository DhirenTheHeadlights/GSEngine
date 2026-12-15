export module gse.weather:thermodynamics;

import std;

import gse.math;

import :star_system;

export namespace gse::weather {
	using specific_energy = product_t<specific_heat_capacity_t<double>, temperature_difference_t<double>>;
	using pressure_per_kelvin = quotient_t<pressure_t<double>, temperature_difference_t<double>>;
	using humidity_per_kelvin = quotient_t<double, temperature_difference_t<double>>;

	struct condensation_level {
		temperature_t<double> temperature;
		pressure_t<double> pressure;
		length_t<double> height;
	};

	struct phase_range {
		temperature_t<double> ice_only_below;
		temperature_t<double> water_only_above;
	};

	struct saturation_point {
		double humidity = 0.0;
		humidity_per_kelvin slope;
		double liquid_share = 1.0;
	};

	struct fixed_humidity {
		double surface = 0.77;
		double dry_share = 0.02;
		double least_mixing_ratio = 3.0e-6;
	};

	auto water_vapour_gas_constant() -> specific_gas_constant_t<double>;

	auto latent_heat_of_vaporisation() -> specific_energy;

	auto latent_heat_of_fusion() -> specific_energy;

	auto latent_heat_of_sublimation() -> specific_energy;

	auto melting_point() -> temperature_t<double>;

	auto liquid_water_density() -> density_t<double>;

	auto ice_density() -> density_t<double>;

	auto specific_heat_of_ice() -> specific_heat_capacity_t<double>;

	auto vapour_share(
		const atmosphere_description& air
	) -> double;

	auto saturation_pressure_over_water(
		temperature_t<double> temperature
	) -> pressure_t<double>;

	auto saturation_pressure_slope_over_water(
		temperature_t<double> temperature
	) -> pressure_per_kelvin;

	auto saturation_pressure_over_ice(
		temperature_t<double> temperature
	) -> pressure_t<double>;

	auto saturation_pressure_slope_over_ice(
		temperature_t<double> temperature
	) -> pressure_per_kelvin;

	auto boiling_point(
		pressure_t<double> pressure
	) -> temperature_t<double>;

	auto below_boiling(
		temperature_t<double> temperature,
		pressure_t<double> pressure
	) -> temperature_t<double>;

	auto dew_point(
		pressure_t<double> vapour_pressure
	) -> temperature_t<double>;

	auto mixing_ratio(
		double specific_humidity
	) -> double;

	auto specific_humidity(
		pressure_t<double> vapour_pressure,
		pressure_t<double> pressure,
		double vapour_share
	) -> double;

	auto vapour_pressure(
		double specific_humidity,
		pressure_t<double> pressure,
		double vapour_share
	) -> pressure_t<double>;

	auto saturation_specific_humidity(
		temperature_t<double> temperature,
		pressure_t<double> pressure,
		double vapour_share
	) -> double;

	auto saturation_specific_humidity_slope(
		temperature_t<double> temperature,
		pressure_t<double> pressure,
		double vapour_share
	) -> humidity_per_kelvin;

	auto saturation_specific_humidity_over_ice(
		temperature_t<double> temperature,
		pressure_t<double> pressure,
		double vapour_share
	) -> double;

	auto saturation_specific_humidity_slope_over_ice(
		temperature_t<double> temperature,
		pressure_t<double> pressure,
		double vapour_share
	) -> humidity_per_kelvin;

	auto liquid_share(
		temperature_t<double> temperature,
		const phase_range& phases
	) -> double;

	auto saturation_over_mixed_phase(
		temperature_t<double> temperature,
		pressure_t<double> pressure,
		double vapour_share,
		const phase_range& phases
	) -> saturation_point;

	auto saturation_line(
		temperature_t<double> temperature,
		pressure_t<double> pressure,
		double vapour_share,
		const phase_range& phases
	) -> saturation_point;

	auto virtual_temperature(
		temperature_t<double> temperature,
		double vapour,
		double condensate,
		double vapour_share
	) -> temperature_t<double>;

	auto relative_humidity(
		double specific_humidity,
		temperature_t<double> temperature,
		pressure_t<double> pressure,
		double vapour_share
	) -> double;

	auto relative_humidity_at(
		const fixed_humidity& rule,
		double pressure_share
	) -> double;

	auto least_specific_humidity(
		const fixed_humidity& rule
	) -> double;

	auto potential_temperature(
		temperature_t<double> temperature,
		pressure_t<double> pressure,
		pressure_t<double> reference,
		const atmosphere_description& air
	) -> temperature_t<double>;

	auto dry_adiabatic_lapse_rate(
		acceleration_t<double> gravity,
		const atmosphere_description& air
	) -> lapse_rate_t<double>;

	auto moist_adiabatic_lapse_rate(
		temperature_t<double> temperature,
		pressure_t<double> pressure,
		acceleration_t<double> gravity,
		const atmosphere_description& air
	) -> lapse_rate_t<double>;

	auto lifted_condensation_level(
		temperature_t<double> temperature,
		double specific_humidity,
		pressure_t<double> pressure,
		acceleration_t<double> gravity,
		const atmosphere_description& air
	) -> condensation_level;

	auto equivalent_potential_temperature(
		temperature_t<double> temperature,
		double specific_humidity,
		pressure_t<double> pressure,
		pressure_t<double> reference,
		acceleration_t<double> gravity,
		const atmosphere_description& air
	) -> temperature_t<double>;

	auto wet_bulb_temperature(
		temperature_t<double> temperature,
		double specific_humidity,
		pressure_t<double> pressure,
		const atmosphere_description& air
	) -> temperature_t<double>;
}

namespace gse::weather {
	constexpr double water_fit_rate = 17.67;
	constexpr int newton_refinements = 8;

	auto water_fit_base() -> pressure_t<double>;

	auto water_fit_span() -> temperature_difference_t<double>;

	auto water_fit_pole() -> temperature_t<double>;

	auto settled_change() -> temperature_difference_t<double>;

	constexpr std::size_t saturation_nodes = 601;

	struct saturation_curve {
		pressure_t<double> pressure;
		pressure_per_kelvin slope;
	};

	struct saturation_table {
		temperature_t<double> coldest;
		temperature_difference_t<double> spacing;
		std::array<saturation_curve, saturation_nodes> nodes;
	};

	struct tabulated_range {
		temperature_t<double> coldest;
		temperature_t<double> warmest;
	};

	using saturation_fit = auto (*)(temperature_t<double>) -> saturation_curve;

	auto fitted_water_curve(
		temperature_t<double> temperature
	) -> saturation_curve;

	auto fitted_ice_curve(
		temperature_t<double> temperature
	) -> saturation_curve;

	auto tabulate(
		saturation_fit fit
	) -> saturation_table;

	auto interpolate(
		const saturation_table& table,
		temperature_t<double> temperature
	) -> saturation_curve;

	auto water_saturation_table() -> const saturation_table&;

	auto ice_saturation_table() -> const saturation_table&;

	auto tabulated_temperatures() -> tabulated_range;

	auto water_saturation_curve(
		temperature_t<double> temperature
	) -> saturation_curve;

	auto ice_saturation_curve(
		temperature_t<double> temperature
	) -> saturation_curve;

	auto humidity_slope_at_saturation(
		pressure_t<double> saturation,
		pressure_per_kelvin saturation_slope,
		pressure_t<double> pressure,
		double vapour_share
	) -> humidity_per_kelvin;
}
