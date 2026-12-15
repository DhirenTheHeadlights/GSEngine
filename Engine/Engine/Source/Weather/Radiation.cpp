module gse.weather:radiation_impl;

import gse.assert;
import gse.core;
import gse.diag;
import gse.math;
import std;

import :clouds;
import :column;
import :radiation;
import :star_system;
import :surface;
import :thermodynamics;

auto gse::weather::stefan_boltzmann() -> stefan_boltzmann_constant_t<double> {
	return watts_per_square_meter_kelvin_fourth(5.670374419e-8);
}

auto gse::weather::absorbing_only(const longwave_constants& constants, const longwave_absorbers absorbers) -> longwave_constants {
	longwave_constants kept = constants;
	if (absorbers != longwave_absorbers::all && absorbers != longwave_absorbers::lines) {
		kept.rotation = {};
		kept.vibration_rotation = {};
	}
	if (absorbers != longwave_absorbers::all && absorbers != longwave_absorbers::continuum) {
		kept.continuum = {};
		kept.far_continuum = {};
		kept.foreign_continuum = {};
	}
	if (absorbers != longwave_absorbers::all && absorbers != longwave_absorbers::carbon_dioxide) {
		kept.carbon_dioxide = {};
		kept.carbon_dioxide_wing = {};
	}
	if (absorbers != longwave_absorbers::all && absorbers != longwave_absorbers::trace) {
		kept.ozone = {};
		kept.methane = {};
	}
	return kept;
}

auto gse::weather::ice_effective_radius(const ice_radius_table& table, const temperature_t<double> temperature) -> length_t<double> {
	const double position = std::clamp(
		(temperature - table.coldest) / table.spacing,
		0.0,
		static_cast<double>(table.radii.size() - 1)
	);
	const std::size_t node = std::min(static_cast<std::size_t>(position), table.radii.size() - 2);
	const double along = position - static_cast<double>(node);
	return table.radii[node] + (table.radii[node + 1] - table.radii[node]) * along;
}

auto gse::weather::ice_longwave_absorption(const radiation_constants& constants, const temperature_t<double> temperature) -> mass_absorption {
	return (constants.ice_longwave_base + constants.ice_longwave_size / ice_effective_radius(constants.ice_radius, temperature)) * constants.longwave_diffusivity;
}

auto gse::weather::ice_backscatter(const radiation_constants& constants, const temperature_t<double> temperature) -> double {
	const double asymmetry = constants.ice_asymmetry_base + constants.ice_asymmetry_slope * ice_effective_radius(
		constants.ice_radius,
		temperature
	);
	return 0.5 * (1.0 - asymmetry);
}

auto gse::weather::in_cloud_depth(const air_column& air, const column_workspace& work, const radiation_constants& constants, const std::size_t layer) -> cloud_depth {
	const double fraction = air.cloud_fraction[layer];
	if (fraction <= 0.0) {
		return {};
	}
	const mass_absorption liquid_extinction = 1.5 / (liquid_water_density() * constants.cloud_drop_radius);
	const mass_absorption ice_extinction = constants.ice_extinction_base + constants.ice_extinction_size / ice_effective_radius(
		constants.ice_radius,
		air.temperature[layer]
	);
	return {
		.liquid = liquid_extinction * (work.mass[layer] * std::max(air.cloud_water[layer], 0.0)) / fraction,
		.ice = ice_extinction * (work.mass[layer] * std::max(air.cloud_ice[layer], 0.0)) / fraction,
	};
}

auto gse::weather::planck_above(const double reduced_wavenumber) -> double {
	constexpr double negligible_exponent = 50.0;
	const double x = reduced_wavenumber;
	double above = 0.0;
	for (double term = 1.0;; term += 1.0) {
		const double exponent = term * x;
		above += std::exp(-exponent) * (x * x * x / term + 3.0 * x * x / (term * term) + 6.0 * x / (term * term * term) + 6.0 / (term * term * term * term));
		if (exponent >= negligible_exponent) {
			break;
		}
	}
	const double pi_squared = std::numbers::pi * std::numbers::pi;
	return above * 15.0 / (pi_squared * pi_squared);
}

auto gse::weather::passed_through(const double depth) -> double {
	constexpr double opaque_depth = 40.0;
	constexpr double rounding = 6'755'399'441'055'744.0;
	constexpr std::array<double, 13> series{
		1.0,
		1.0,
		1.0 / 2.0,
		1.0 / 6.0,
		1.0 / 24.0,
		1.0 / 120.0,
		1.0 / 720.0,
		1.0 / 5'040.0,
		1.0 / 40'320.0,
		1.0 / 362'880.0,
		1.0 / 3'628'800.0,
		1.0 / 39'916'800.0,
		1.0 / 479'001'600.0,
	};
	const double halvings = -std::min(depth, opaque_depth) * std::numbers::log2e;
	const bool opaque = depth >= opaque_depth;
	const double shifted = halvings + rounding;
	const double whole = shifted - rounding;
	const double remainder = (halvings - whole) * std::numbers::ln2;
	double power_series = series.back();
	for (std::size_t term = series.size() - 1; term-- > 0;) {
		power_series = power_series * remainder + series[term];
	}
	const std::int64_t exponent = std::bit_cast<std::int64_t>(shifted) - std::bit_cast<std::int64_t>(rounding);
	const double scale = std::bit_cast<double>((exponent + 1023) << 52);
	return opaque ? 0.0 : power_series * scale;
}

auto gse::weather::bin_wavenumber(const longwave_constants& constants, const std::size_t bin) -> inverse_length {
	return constants.lowest + (constants.highest - constants.lowest) * (static_cast<double>(bin) / static_cast<double>(
		constants.bins - 1
	));
}

auto gse::weather::reference_lines(const longwave_constants& constants, const inverse_length wavenumber) -> mass_absorption {
	if (wavenumber <= constants.rotation_flat_end) {
		return constants.rotation;
	}
	if (wavenumber <= constants.rotation_end) {
		return constants.rotation * std::exp(
			-((wavenumber - constants.rotation_flat_end) / constants.rotation_decay)
		);
	}
	if (wavenumber <= constants.vibration_rotation_peak) {
		return constants.vibration_rotation * std::exp(
			-((constants.vibration_rotation_peak - wavenumber) / constants.vibration_rotation_rise)
		);
	}
	if (wavenumber <= constants.vibration_rotation_flat_end) {
		return constants.vibration_rotation;
	}
	return constants.vibration_rotation * std::exp(
		-((wavenumber - constants.vibration_rotation_flat_end) / constants.vibration_rotation_fall)
	);
}

auto gse::weather::reference_continuum(const longwave_constants& constants, const inverse_length wavenumber) -> mass_absorption {
	return wavenumber < constants.continuum_split ? constants.continuum : constants.far_continuum;
}

auto gse::weather::reference_carbon_dioxide(const longwave_constants& constants, const inverse_length wavenumber) -> mass_absorption {
	const mass_absorption wing = constants.carbon_dioxide_wing * std::exp(
		-(abs(wavenumber - constants.carbon_dioxide_centre) / constants.carbon_dioxide_wing_width)
	);
	if (wavenumber < constants.carbon_dioxide_lowest || wavenumber > constants.carbon_dioxide_highest) {
		return wing;
	}
	return constants.carbon_dioxide * std::exp(
		-(abs(wavenumber - constants.carbon_dioxide_centre) / constants.carbon_dioxide_width)
	) + wing;
}

auto gse::weather::foreign_continuum_at(const longwave_constants& constants, const inverse_length wavenumber) -> mass_absorption {
	if (wavenumber < constants.foreign_continuum_lowest || wavenumber >= constants.foreign_continuum_highest) {
		return {};
	}
	return constants.foreign_continuum;
}

auto gse::weather::ozone_at(const longwave_constants& constants, const inverse_length wavenumber) -> mass_absorption {
	if (wavenumber < constants.ozone_lowest || wavenumber >= constants.ozone_highest) {
		return {};
	}
	return constants.ozone;
}

auto gse::weather::trace_gases_at(const longwave_constants& constants, const inverse_length wavenumber) -> mass_absorption {
	if (wavenumber < constants.methane_lowest || wavenumber >= constants.methane_highest) {
		return {};
	}
	return constants.methane;
}

auto gse::weather::dry_gas_depth(const longwave_spectrum& spectrum, const absorber_paths& paths, const std::size_t bin) -> double {
	return spectrum.carbon_dioxide[bin] * paths.carbon_dioxide + spectrum.ozone[bin] * paths.ozone + spectrum.trace[bin] * paths.trace;
}

auto gse::weather::make_longwave_spectrum(const longwave_constants& constants) -> longwave_spectrum {
	const std::size_t bins = constants.bins;
	assert(
		bins >= 2,
		"a longwave spectrum needs at least two wavenumbers, and {} were asked for",
		bins
	);
	longwave_spectrum spectrum{
		.constants = constants,
		.reference_vapour_pressure = saturation_pressure_over_water(
			constants.reference_temperature
		),
	};
	for (std::size_t bin = 0; bin < bins; ++bin) {
		const inverse_length wavenumber = bin_wavenumber(constants, bin);
		spectrum.wavenumbers.push_back(wavenumber);
		spectrum.lines.push_back(
			reference_lines(constants, wavenumber) + foreign_continuum_at(constants, wavenumber)
		);
		spectrum.continuum.push_back(reference_continuum(constants, wavenumber));
		spectrum.carbon_dioxide.push_back(reference_carbon_dioxide(constants, wavenumber));
		spectrum.ozone.push_back(ozone_at(constants, wavenumber));
		spectrum.trace.push_back(trace_gases_at(constants, wavenumber));
	}
	const auto dry_gas = [&](const std::size_t bin) {
		return spectrum.carbon_dioxide[bin] > mass_absorption{} || spectrum.ozone[bin] > mass_absorption{} || spectrum.trace[bin] > mass_absorption{};
	};
	std::vector<std::size_t> absorbing;
	std::ranges::copy_if(
		std::views::iota(std::size_t{ 0 }, bins),
		std::back_inserter(absorbing),
		dry_gas
	);
	spectrum.first_dry_gas = absorbing.empty() ? 0 : absorbing.front();
	spectrum.past_dry_gas = absorbing.empty() ? 0 : absorbing.back() + 1;

	std::vector<inverse_length> edges;
	for (std::size_t bin = 0; bin + 1 < bins; ++bin) {
		edges.push_back((spectrum.wavenumbers[bin] + spectrum.wavenumbers[bin + 1]) * 0.5);
	}
	const tabulated_range range = tabulated_temperatures();
	const second_radiation_constant second_radiation = meters(1.438776877e-2) * kelvins(1.0);
	const temperature_t<double> absolute_zero(kelvins(0.0));
	spectrum.coldest = range.coldest;
	spectrum.nodes = static_cast<std::size_t>(std::round((range.warmest - range.coldest) / constants.table_spacing)) + 1;
	spectrum.shares.resize(spectrum.nodes * bins);
	for (std::size_t node = 0; node < spectrum.nodes; ++node) {
		const temperature_difference_t<double> warmth = range.coldest + constants.table_spacing * static_cast<double>(node) - absolute_zero;
		const std::span<double> row = std::span(spectrum.shares).subspan(node * bins, bins);
		double beyond = 1.0;
		for (std::size_t bin = 0; bin + 1 < bins; ++bin) {
			const double above = planck_above(second_radiation * edges[bin] / warmth);
			row[bin] = beyond - above;
			beyond = above;
		}
		row[bins - 1] = beyond;
	}
	return spectrum;
}

auto gse::weather::longwave_spectrum_for(const longwave_constants& constants) -> std::shared_ptr<const longwave_spectrum> {
	static const std::shared_ptr<const longwave_spectrum> standard = std::make_shared<const longwave_spectrum>(
		make_longwave_spectrum(longwave_constants{})
	);
	if (constants == standard->constants) {
		return standard;
	}
	return std::make_shared<const longwave_spectrum>(make_longwave_spectrum(constants));
}

auto gse::weather::planck_rows_of(const longwave_spectrum& spectrum, const temperature_t<double> temperature) -> planck_rows {
	const std::size_t bins = spectrum.wavenumbers.size();
	const temperature_difference_t<double> spacing = spectrum.constants.table_spacing;
	const double position = (temperature - spectrum.coldest) / spacing;
	assert(
		position >= 0.0 && position < static_cast<double>(spectrum.nodes - 1),
		"longwave emission was asked for at {}, outside the tabulated {} to {}",
		temperature,
		spectrum.coldest,
		spectrum.coldest + spacing * static_cast<double>(spectrum.nodes - 1)
	);
	const auto node = static_cast<std::size_t>(position);
	const std::span<const double> shares = spectrum.shares;
	return {
		.below = shares.subspan(node * bins, bins),
		.above = shares.subspan((node + 1) * bins, bins),
		.along = position - static_cast<double>(node),
	};
}

auto gse::weather::planck_share(const planck_rows& rows, const std::size_t bin) -> double {
	return rows.below[bin] + (rows.above[bin] - rows.below[bin]) * rows.along;
}

auto gse::weather::bin_emission(const longwave_spectrum& spectrum, const temperature_t<double> temperature, const std::span<irradiance_t<double>> into) -> void {
	static_assert(sizeof(irradiance_t<double>) == sizeof(double));
	const planck_rows rows = planck_rows_of(spectrum, temperature);
	const irradiance_t<double> black = band_emission(temperature, 1.0);
	simd::lerp_scale(
		rows.below,
		rows.above,
		rows.along,
		black.as<watts_per_square_meter>(),
		std::span<double>(reinterpret_cast<double*>(into.data()), into.size())
	);
}

auto gse::weather::absorber_paths_of(const column& c, const column_world& world, const longwave_spectrum& spectrum, const std::size_t layer) -> absorber_paths {
	const longwave_constants& constants = spectrum.constants;
	const pressure_t<double> pressure = layer_pressure(c.air, layer);
	const double vapour = std::max(c.air.vapour[layer], 0.0);
	const mass_per_area mass = c.work.mass[layer] * constants.diffusivity;
	const double broadening = pressure / constants.reference_pressure;
	const double self_broadening = vapour_pressure(vapour, pressure, vapour_share(world.air)) / spectrum.reference_vapour_pressure;
	const double warming = std::exp(
		constants.continuum_cooling * (constants.reference_temperature - c.air.temperature[layer])
	);
	return {
		.lines = mass * (vapour * broadening),
		.continuum = mass * (vapour * self_broadening * warming),
		.carbon_dioxide = mass * (constants.carbon_dioxide_share * world.air.greenhouse * broadening),
		.ozone = pressure <= constants.ozone_ceiling ? mass * world.air.greenhouse : mass_per_area{},
		.trace = mass * (world.air.greenhouse * broadening),
	};
}

auto gse::weather::band_emission(const temperature_t<double> temperature, const double planck_share) -> irradiance_t<double> {
	return stefan_boltzmann() * temperature * temperature * temperature * temperature * planck_share;
}

auto gse::weather::emission_slope(const temperature_t<double> temperature) -> heat_transfer {
	return stefan_boltzmann() * temperature * temperature * temperature * 4.0;
}

auto gse::weather::clear_the_sunlight_path(column& c, const radiation_constants& constants) -> void {
	const shortwave_vapour_fit& fit = constants.shortwave_vapour;
	std::vector<double>& clear_transmittance = c.base.radiation.clear_transmittance;
	clear_transmittance.resize(c.air.temperature.size());

	double depth_above = 0.0;
	for (std::size_t layer = c.air.temperature.size(); layer-- > 0;) {
		const double far_reach = depth_above + fit.far_offset;
		const double vapour_gain = std::exp(
			fit.near / (depth_above + fit.near_offset) + fit.far / (far_reach * far_reach)
		);
		const double depth = (constants.shortwave_dry_depth + vapour_gain * c.air.vapour[layer]) * (c.work.mass[layer] / constants.reference_column);
		clear_transmittance[layer] = std::exp(-depth);
		depth_above += depth;
	}
}

auto gse::weather::ozone_absorbed(const ozone_shortwave_fit& fit, const length_t<double> path) -> double {
	const double visible = fit.visible * (path / centimeters(1.0)) / (1.0 + fit.visible_linear * path + fit.visible_quadratic * (path * path));
	const double ultraviolet = fit.ultraviolet * (path / centimeters(1.0)) / std::pow(
		1.0 + fit.ultraviolet_saturation * path,
		fit.ultraviolet_power
	);
	const double tail_reach = fit.ultraviolet_tail_saturation * path;
	const double tail = fit.ultraviolet_tail * (path / centimeters(1.0)) / (1.0 + tail_reach * tail_reach * tail_reach);
	return visible + ultraviolet + tail;
}

auto gse::weather::ozone_above_height(const ozone_shortwave_fit& fit, const length_t<double> column_amount, const length_t<double> height) -> length_t<double> {
	return column_amount * (1.0 + std::exp(-(fit.peak_height / fit.peak_width))) / (1.0 + std::exp(
		(height - fit.peak_height) / fit.peak_width
	));
}

auto gse::weather::ozone_magnification(const ozone_shortwave_fit& fit, const double cosine) -> double {
	return fit.magnification / std::sqrt(fit.magnification_slant * cosine * cosine + 1.0);
}

auto gse::weather::hold_ozone_paths(column& c, const column_world& world, const radiation_constants& constants) -> void {
	std::vector<length_t<double>>& above = c.base.radiation.ozone_above;
	if (world.air.ozone_column <= length_t<double>{}) {
		above.clear();
		return;
	}
	const std::size_t layers = c.air.temperature.size();
	above.resize(layers + 1);
	for (std::size_t edge = 0; edge < layers; ++edge) {
		above[edge] = ozone_above_height(
			constants.ozone_shortwave,
			world.air.ozone_column,
			c.work.edge_height[edge]
		);
	}
	above[layers] = length_t<double>{};
}

auto gse::weather::ozone_transmittance(const column& c, const radiation_constants& constants, const std::size_t layer, const double cosine) -> double {
	const std::vector<length_t<double>>& above = c.base.radiation.ozone_above;
	if (above.empty()) {
		return 1.0;
	}
	const double magnification = ozone_magnification(constants.ozone_shortwave, cosine);
	const double reaching_top = 1.0 - ozone_absorbed(
		constants.ozone_shortwave,
		above[layer + 1] * magnification
	);
	const double reaching_bottom = 1.0 - ozone_absorbed(
		constants.ozone_shortwave,
		above[layer] * magnification
	);
	return reaching_bottom / reaching_top;
}

auto gse::weather::reflected_ozone_transmittance(const column& c, const radiation_constants& constants, const std::size_t layer, const double cosine) -> double {
	const std::vector<length_t<double>>& above = c.base.radiation.ozone_above;
	if (above.empty()) {
		return 1.0;
	}
	const ozone_shortwave_fit& fit = constants.ozone_shortwave;
	const length_t<double> total = above.front();
	const length_t<double> falling = total * ozone_magnification(fit, cosine);
	const double leaving_top = 1.0 - ozone_absorbed(
		fit,
		falling + (total - above[layer + 1]) * fit.reflected_magnification
	);
	const double entering_bottom = 1.0 - ozone_absorbed(
		fit,
		falling + (total - above[layer]) * fit.reflected_magnification
	);
	return leaving_top / entering_bottom;
}

auto gse::weather::aerosol_share_below(const aerosol_optics& optics, const length_t<double> height) -> double {
	return -std::expm1(-(height / optics.scale_height));
}

auto gse::weather::aerosol_upscatter(const aerosol_optics& optics) -> double {
	return 0.5 * (1.0 - optics.asymmetry);
}

auto gse::weather::hold_aerosol_depths(column& c, const column_world& world, const radiation_constants& constants) -> void {
	std::vector<double>& depths = c.base.radiation.aerosol_depth;
	if (world.air.aerosol_depth <= 0.0) {
		depths.clear();
		return;
	}
	const std::size_t layers = c.air.temperature.size();
	depths.resize(layers);
	for (std::size_t layer = 0; layer + 1 < layers; ++layer) {
		depths[layer] = world.air.aerosol_depth * (aerosol_share_below(constants.aerosol, c.work.edge_height[layer + 1]) - aerosol_share_below(
			constants.aerosol,
			c.work.edge_height[layer]
		));
	}
	depths[layers - 1] = world.air.aerosol_depth * (1.0 - aerosol_share_below(
		constants.aerosol,
		c.work.edge_height[layers - 1]
	));
}

auto gse::weather::clear_optics(const column& c, const radiation_constants& constants, const std::size_t layer, const double cosine) -> layer_optics {
	const std::vector<double>& aerosol = c.base.radiation.aerosol_depth;
	const double aerosol_depth = aerosol.empty() ? 0.0 : aerosol[layer];
	const double scattering = constants.aerosol.single_scattering_albedo * aerosol_depth;
	const double absorbing = aerosol_depth - scattering;
	const double scattered = constants.rayleigh_backscatter * (c.work.mass[layer] / constants.reference_column) / cosine + aerosol_upscatter(constants.aerosol) * scattering / cosine;
	const double reflectance = scattered / (1.0 + scattered);
	const double vapour = c.base.radiation.clear_transmittance[layer];
	const double falling_aerosol = std::exp(-(absorbing / cosine));
	const double rising_aerosol = std::exp(
		-(absorbing * constants.ozone_shortwave.reflected_magnification)
	);
	const double gas = falling_aerosol * vapour * ozone_transmittance(
		c,
		constants,
		layer,
		cosine
	);
	const double rising_gas = rising_aerosol * vapour * reflected_ozone_transmittance(
		c,
		constants,
		layer,
		cosine
	);
	return {
		.scattered = scattered,
		.reflectance = reflectance,
		.gas = gas,
		.rising_gas = rising_gas,
		.transmittance = (1.0 - reflectance) * gas,
		.rising_transmittance = (1.0 - reflectance) * rising_gas,
	};
}

auto gse::weather::seen_through(const double reflectance, const double falling, const double rising, const double below) -> double {
	return reflectance + falling * rising * below / (1.0 - reflectance * below);
}

auto gse::weather::arrange_regions(column& c) -> void {
	const std::vector<double>& fractions = c.air.cloud_fraction;
	column_workspace& work = c.work;
	for (std::size_t layer = 0; layer < fractions.size(); ++layer) {
		work.region_area[layer] = region_areas(fractions[layer]);
		if (layer > 0) {
			work.overlap[layer] = overlap_of(fractions[layer], fractions[layer - 1]);
		}
	}
}

auto gse::weather::split(const irradiance_t<double> flux, const region_shares& area) -> region_irradiance {
	region_irradiance parts;
	for (std::size_t region = 0; region < cloud_regions; ++region) {
		parts[region] = flux * area[region];
	}
	return parts;
}

auto gse::weather::summed(const region_irradiance& flux) -> irradiance_t<double> {
	return std::ranges::fold_left(flux, irradiance_t<double>{}, std::plus{});
}

auto gse::weather::summed(const std::span<const irradiance_t<double>> flux) -> irradiance_t<double> {
	constexpr std::size_t lanes = 8;
	std::array<irradiance_t<double>, lanes> partial{};
	const std::size_t whole = flux.size() - flux.size() % lanes;
	for (std::size_t bin = 0; bin < whole; bin += lanes) {
		for (std::size_t lane = 0; lane < lanes; ++lane) {
			partial[lane] += flux[bin + lane];
		}
	}
	for (std::size_t bin = whole; bin < flux.size(); ++bin) {
		partial[bin - whole] += flux[bin];
	}
	return std::ranges::fold_left(partial, irradiance_t<double>{}, std::plus{});
}

auto gse::weather::reflected_by(const region_irradiance& flux, const region_shares& albedo) -> irradiance_t<double> {
	irradiance_t<double> reflected;
	for (std::size_t region = 0; region < cloud_regions; ++region) {
		reflected += flux[region] * albedo[region];
	}
	return reflected;
}

auto gse::weather::downward_shares(const region_overlap& joint, const region_shares& upper_area) -> region_overlap {
	region_overlap shares{};
	for (std::size_t upper = 0; upper < cloud_regions; ++upper) {
		if (upper_area[upper] <= 0.0) {
			continue;
		}
		for (std::size_t lower = 0; lower < cloud_regions; ++lower) {
			shares[upper][lower] = joint[upper][lower] / upper_area[upper];
		}
	}
	return shares;
}

auto gse::weather::upward_shares(const region_overlap& joint, const region_shares& lower_area) -> region_overlap {
	region_overlap shares{};
	for (std::size_t lower = 0; lower < cloud_regions; ++lower) {
		if (lower_area[lower] <= 0.0) {
			continue;
		}
		for (std::size_t upper = 0; upper < cloud_regions; ++upper) {
			shares[lower][upper] = joint[upper][lower] / lower_area[lower];
		}
	}
	return shares;
}

auto gse::weather::passed_down(const region_overlap& joint, const region_shares& upper_area, const region_irradiance& leaving) -> region_irradiance {
	const region_overlap shares = downward_shares(joint, upper_area);
	region_irradiance entering{};
	for (std::size_t upper = 0; upper < cloud_regions; ++upper) {
		for (std::size_t lower = 0; lower < cloud_regions; ++lower) {
			entering[lower] += leaving[upper] * shares[upper][lower];
		}
	}
	return entering;
}

auto gse::weather::seen_below(const region_overlap& joint, const region_shares& upper_area, const region_shares& albedo) -> region_shares {
	const region_overlap shares = downward_shares(joint, upper_area);
	region_shares seen{};
	for (std::size_t upper = 0; upper < cloud_regions; ++upper) {
		for (std::size_t lower = 0; lower < cloud_regions; ++lower) {
			seen[upper] += shares[upper][lower] * albedo[lower];
		}
	}
	return seen;
}

auto gse::weather::shine(column& c, const radiation_constants& constants, const star_light& star, const double albedo, radiative_exchange& exchange) -> void {
	const air_column& air = c.air;
	column_workspace& work = c.work;
	const std::size_t layers = air.temperature.size();
	const double cosine = star.zenith_cosine;

	for (std::size_t layer = 0; layer < layers; ++layer) {
		const layer_optics clear = clear_optics(c, constants, layer, cosine);
		region_shares& reflectance = work.reflectance[layer];
		region_shares& transmittance = work.transmittance[layer];
		reflectance = { clear.reflectance, clear.reflectance };
		transmittance = { clear.transmittance, clear.transmittance };
		region_shares rising = { clear.rising_transmittance, clear.rising_transmittance };

		if (air.cloud_fraction[layer] > 0.0) {
			const cloud_depth depth = in_cloud_depth(air, work, constants, layer);
			const double scattered = clear.scattered + (constants.cloud_backscatter * depth.liquid + ice_backscatter(constants, air.temperature[layer]) * depth.ice) / cosine;
			reflectance[cloudy_region] = scattered / (1.0 + scattered);
			const double cloud_passed = (1.0 - reflectance[cloudy_region]) * std::exp(
				-constants.cloud_shortwave_absorption * (depth.liquid + depth.ice) / cosine
			);
			transmittance[cloudy_region] = cloud_passed * clear.gas;
			rising[cloudy_region] = cloud_passed * clear.rising_gas;
		}

		if (layer == 0) {
			work.albedo_below[layer] = region_shares{ albedo, albedo };
		}
		else {
			work.albedo_below[layer] = seen_below(
				work.overlap[layer],
				work.region_area[layer],
				work.albedo_above[layer - 1]
			);
		}
		for (std::size_t region = 0; region < cloud_regions; ++region) {
			work.albedo_above[layer][region] = seen_through(
				reflectance[region],
				transmittance[region],
				rising[region],
				work.albedo_below[layer][region]
			);
		}
	}

	const irradiance_t<double> arriving = star.normal_irradiance * cosine;
	region_irradiance entering = split(arriving, work.region_area[layers - 1]);
	exchange.sunlight_in += arriving;
	exchange.sunlight_out += reflected_by(entering, work.albedo_above[layers - 1]);
	for (std::size_t layer = layers; layer-- > 0;) {
		const irradiance_t<double> net = summed(entering) - reflected_by(
			entering,
			work.albedo_above[layer]
		);
		work.net_downward[layer + 1] += net;
		work.sunlight_net_downward[layer + 1] += net;
		region_irradiance leaving;
		for (std::size_t region = 0; region < cloud_regions; ++region) {
			leaving[region] = entering[region] * work.transmittance[layer][region] / (1.0 - work.reflectance[layer][region] * work.albedo_below[layer][region]);
		}
		if (layer > 0) {
			entering = passed_down(work.overlap[layer], work.region_area[layer], leaving);
		}
		else {
			entering = leaving;
		}
	}

	const irradiance_t<double> reaching = summed(entering);
	work.net_downward[0] += reaching * (1.0 - albedo);
	work.sunlight_net_downward[0] += reaching * (1.0 - albedo);
	exchange.surface_sunlight += reaching * (1.0 - albedo);
	exchange.surface_sunlight_down += reaching;
}

auto gse::weather::shine_clear(const column& c, const radiation_constants& constants, const star_light& star, const double albedo, radiative_exchange& exchange) -> void {
	double seen = albedo;
	for (std::size_t layer = 0; layer < c.air.temperature.size(); ++layer) {
		const layer_optics clear = clear_optics(c, constants, layer, star.zenith_cosine);
		seen = seen_through(
			clear.reflectance,
			clear.transmittance,
			clear.rising_transmittance,
			seen
		);
	}
	exchange.clear_sunlight_out += star.normal_irradiance * star.zenith_cosine * seen;
}

auto gse::weather::clear_sunlight_of(const column& c, const radiation_constants& constants, const star_light& star, const double albedo) -> clear_sunlight {
	const std::size_t layers = c.air.temperature.size();
	std::vector<layer_optics> optics;
	std::vector<double> below;
	optics.reserve(layers);
	below.reserve(layers);
	double seen = albedo;
	for (std::size_t layer = 0; layer < layers; ++layer) {
		optics.push_back(clear_optics(c, constants, layer, star.zenith_cosine));
		below.push_back(seen);
		seen = seen_through(
			optics.back().reflectance,
			optics.back().transmittance,
			optics.back().rising_transmittance,
			seen
		);
	}
	const irradiance_t<double> arriving = star.normal_irradiance * star.zenith_cosine;
	irradiance_t<double> entering = arriving;
	for (std::size_t layer = layers; layer-- > 0;) {
		entering = entering * optics[layer].transmittance / (1.0 - optics[layer].reflectance * below[layer]);
	}
	return { .reflected = arriving * seen, .surface_down = entering };
}

auto gse::weather::in_cloud_longwave_depth(const air_column& air, const column_workspace& work, const radiation_constants& constants, const std::size_t layer) -> double {
	const mass_absorption ice_absorption = ice_longwave_absorption(
		constants,
		air.temperature[layer]
	);
	return (constants.cloud_longwave_absorption * std::max(air.cloud_water[layer], 0.0) + ice_absorption * std::max(air.cloud_ice[layer], 0.0)) * work.mass[layer] / air.cloud_fraction[layer];
}

auto gse::weather::phase_longwave_depth(const air_column& air, const column_workspace& work, const radiation_constants& constants, const std::size_t layer, const cloud_phase phase) -> double {
	const mass_absorption absorption = phase == cloud_phase::ice ? ice_longwave_absorption(constants, air.temperature[layer]) : constants.cloud_longwave_absorption;
	const double condensate = phase == cloud_phase::ice ? air.cloud_ice[layer] : air.cloud_water[layer];
	return absorption * std::max(condensate, 0.0) * work.mass[layer] / air.cloud_fraction[layer];
}

auto gse::weather::longwave_depths_of(const column& c, const column_world& world, const radiation_constants& constants, const std::size_t layer) -> longwave_depths {
	const longwave_spectrum& spectrum = *c.work.spectral.spectrum;
	const absorber_paths paths = absorber_paths_of(c, world, spectrum, layer);
	const planck_rows rows = planck_rows_of(spectrum, c.air.temperature[layer]);
	double dry = 0.0;
	double lines = 0.0;
	double continuum = 0.0;
	for (std::size_t bin = 0; bin < spectrum.wavenumbers.size(); ++bin) {
		const double share = planck_share(rows, bin);
		dry += share * std::exp(-dry_gas_depth(spectrum, paths, bin));
		lines += share * std::exp(-(spectrum.lines[bin] * paths.lines));
		continuum += share * std::exp(-(spectrum.continuum[bin] * paths.continuum));
	}
	const double fraction = c.air.cloud_fraction[layer];
	return {
		.dry = -std::log(dry),
		.lines = -std::log(lines),
		.continuum = -std::log(continuum),
		.cloud = fraction > 0.0 ? in_cloud_longwave_depth(c.air, c.work, constants, layer) * fraction : 0.0,
	};
}

auto gse::weather::add_to(longwave_depths& into, const longwave_depths& depths) -> void {
	into.dry += depths.dry;
	into.lines += depths.lines;
	into.continuum += depths.continuum;
	into.cloud += depths.cloud;
}

auto gse::weather::gradient_weight(const double depth, const double passed) -> double {
	if (depth < thin_layer_depth) {
		return 0.5 * (1.0 - passed);
	}
	return (1.0 - passed) / depth - passed;
}

auto gse::weather::layer_source(const irradiance_t<double> leaving, const irradiance_t<double> entering, const double depth, const double passed) -> irradiance_t<double> {
	return leaving * (1.0 - passed) + (entering - leaving) * gradient_weight(depth, passed);
}

auto gse::weather::lay_edge_temperatures(column& c, const temperature_t<double> skin) -> void {
	const air_column& air = c.air;
	const sigma_levels& levels = air.levels;
	std::vector<temperature_t<double>>& edges = c.work.spectral.edge_temperature;
	const std::size_t layers = air.temperature.size();
	for (std::size_t edge = 1; edge < layers; ++edge) {
		edges[edge] = air.temperature[edge - 1] + (air.temperature[edge] - air.temperature[edge - 1]) * levels.edge_weight[edge];
	}
	edges[layers] = air.temperature[layers - 1];
	edges[0] = air.temperature[0] + (skin - edges[1]) * 0.5;
}

auto gse::weather::edge_row(const std::span<const irradiance_t<double>> edges, const std::size_t edge, const std::size_t bins) -> std::span<const irradiance_t<double>> {
	return edges.subspan(edge * bins, bins);
}

auto gse::weather::crossing_of(const column& c, const cloud_longwave_path& cloud, const std::size_t layer, const bool rising) -> layer_crossing {
	const spectral_fluxes& spectral = c.work.spectral;
	const held_radiation& held = c.base.radiation;
	const std::size_t bins = spectral.skin.size();
	const std::span<const irradiance_t<double>> edges = spectral.edge_emission;
	return {
		.leaving_edge = edge_row(edges, rising ? layer + 1 : layer, bins),
		.entering_edge = edge_row(edges, rising ? layer : layer + 1, bins),
		.gas_depth = std::span(held.gas_depth).subspan(layer * bins, bins),
		.gas_passed = std::span(held.gas_transmittance).subspan(layer * bins, bins),
		.gas_gradient_weight = std::span(held.gas_gradient_weight).subspan(layer * bins, bins),
		.area = c.work.region_area[layer],
		.cloud_depth = cloud.depth[layer],
		.cloud_passed = cloud.passed[layer],
		.clouded = clouded(c.work, layer),
	};
}

auto gse::weather::emit(column& c, const longwave_spectrum& spectrum, const temperature_t<double> skin) -> void {
	spectral_fluxes& spectral = c.work.spectral;
	const std::size_t bins = spectral.skin.size();
	lay_edge_temperatures(c, skin);
	for (std::size_t edge = 0; edge < spectral.edge_temperature.size(); ++edge) {
		bin_emission(
			spectrum,
			spectral.edge_temperature[edge],
			std::span(spectral.edge_emission).subspan(edge * bins, bins)
		);
	}
	bin_emission(spectrum, skin, spectral.skin);
}

auto gse::weather::cross_layer(const std::span<irradiance_t<double>> clear, const std::span<irradiance_t<double>> cloudy, const layer_crossing& crossing) -> void {
	static_assert(sizeof(irradiance_t<double>) == sizeof(double));
	const std::size_t bins = crossing.gas_passed.size();
	const std::span<const double> leaving(reinterpret_cast<const double*>(crossing.leaving_edge.data()), bins);
	const std::span<const double> entering(reinterpret_cast<const double*>(crossing.entering_edge.data()), bins);
	simd::propagate_linear_source(
		std::span<double>(reinterpret_cast<double*>(clear.data()), bins),
		crossing.gas_passed,
		crossing.gas_gradient_weight,
		leaving,
		entering,
		crossing.area[clear_region]
	);
	if (!crossing.clouded) {
		return;
	}
	simd::propagate_linear_source_shifted(
		std::span<double>(reinterpret_cast<double*>(cloudy.data()), bins),
		crossing.gas_passed,
		crossing.gas_depth,
		crossing.cloud_passed,
		crossing.cloud_depth,
		thin_layer_depth,
		leaving,
		entering,
		crossing.area[cloudy_region]
	);
}

auto gse::weather::carry_surface_emission(const std::span<irradiance_t<double>> clear, const std::span<irradiance_t<double>> cloudy, const std::span<const double> gas, const double cloud_passed, const bool clouded) -> void {
	static_assert(sizeof(irradiance_t<double>) == sizeof(double));
	const std::size_t bins = gas.size();
	simd::scale(std::span<double>(reinterpret_cast<double*>(clear.data()), bins), gas);
	if (!clouded) {
		return;
	}
	simd::scale_s(std::span<double>(reinterpret_cast<double*>(cloudy.data()), bins), gas, cloud_passed);
}

auto gse::weather::share_between_regions(const std::span<irradiance_t<double>> clear, const std::span<irradiance_t<double>> cloudy, const region_overlap& onward, const bool from_clouded, const bool to_clouded) -> void {
	if (!from_clouded && !to_clouded) {
		return;
	}
	static_assert(sizeof(irradiance_t<double>) == sizeof(double));
	const std::size_t bins = clear.size();
	const std::span<double> clear_raw(reinterpret_cast<double*>(clear.data()), bins);
	const std::span<double> cloudy_raw(reinterpret_cast<double*>(cloudy.data()), bins);
	const double stays_clear = onward[clear_region][clear_region];
	const double clear_to_cloudy = onward[clear_region][cloudy_region];
	if (!from_clouded) {
		simd::split_scale(clear_raw, cloudy_raw, stays_clear, clear_to_cloudy);
		return;
	}
	simd::mix2(
		clear_raw,
		cloudy_raw,
		stays_clear,
		onward[cloudy_region][clear_region],
		clear_to_cloudy,
		onward[cloudy_region][cloudy_region]
	);
}

auto gse::weather::clouded(const column_workspace& work, const std::size_t layer) -> bool {
	return work.region_area[layer][cloudy_region] > 0.0;
}

auto gse::weather::stream_longwave(column& c, const cloud_longwave_path& cloud, longwave_streams& into) -> void {
	const air_column& air = c.air;
	column_workspace& work = c.work;
	spectral_fluxes& spectral = work.spectral;
	const std::size_t layers = air.temperature.size();
	const std::size_t bins = spectral.skin.size();
	const std::span<const double> gas_transmittance = c.base.radiation.gas_transmittance;
	const std::span<irradiance_t<double>> clear = spectral.stream[clear_region];
	const std::span<irradiance_t<double>> cloudy = spectral.stream[cloudy_region];
	const std::span<irradiance_t<double>> clear_surface = spectral.from_surface[clear_region];
	const std::span<irradiance_t<double>> cloudy_surface = spectral.from_surface[cloudy_region];
	const auto streaming = [](const std::span<const irradiance_t<double>> clear_part, const std::span<const irradiance_t<double>> cloudy_part, const bool with_cloud) {
		return with_cloud ? summed(clear_part) + summed(cloudy_part) : summed(clear_part);
	};

	std::ranges::fill(clear, irradiance_t<double>{});
	std::ranges::fill(cloudy, irradiance_t<double>{});
	for (std::size_t layer = layers; layer-- > 0;) {
		const bool with_cloud = clouded(work, layer);
		into.downward[layer + 1] = streaming(clear, cloudy, with_cloud);
		cross_layer(clear, cloudy, crossing_of(c, cloud, layer, false));
		if (layer > 0) {
			share_between_regions(
				clear,
				cloudy,
				downward_shares(work.overlap[layer], work.region_area[layer]),
				with_cloud,
				clouded(work, layer - 1)
			);
		}
	}
	into.downward[0] = streaming(clear, cloudy, clouded(work, 0));

	const region_shares& ground_area = work.region_area[0];
	for (std::size_t bin = 0; bin < bins; ++bin) {
		clear[bin] = spectral.skin[bin] * ground_area[clear_region];
		cloudy[bin] = spectral.skin[bin] * ground_area[cloudy_region];
		clear_surface[bin] = clear[bin];
		cloudy_surface[bin] = cloudy[bin];
	}
	into.upward[0] = summed(spectral.skin);
	irradiance_t<double> from_surface = streaming(clear_surface, cloudy_surface, clouded(work, 0));
	for (std::size_t layer = 0; layer < layers; ++layer) {
		const bool with_cloud = clouded(work, layer);
		const std::span<const double> gas = gas_transmittance.subspan(layer * bins, bins);
		cross_layer(clear, cloudy, crossing_of(c, cloud, layer, true));
		carry_surface_emission(
			clear_surface,
			cloudy_surface,
			gas,
			cloud.passed[layer],
			with_cloud
		);
		into.upward[layer + 1] = streaming(clear, cloudy, with_cloud);
		const irradiance_t<double> surface_leaving = streaming(
			clear_surface,
			cloudy_surface,
			with_cloud
		);
		into.surface_emission_absorbed[layer] += from_surface - surface_leaving;
		from_surface = surface_leaving;
		if (layer + 1 < layers) {
			const region_overlap onward = upward_shares(
				work.overlap[layer + 1],
				work.region_area[layer]
			);
			const bool above_with_cloud = clouded(work, layer + 1);
			share_between_regions(clear, cloudy, onward, with_cloud, above_with_cloud);
			share_between_regions(
				clear_surface,
				cloudy_surface,
				onward,
				with_cloud,
				above_with_cloud
			);
		}
	}
	into.surface_emission_escaping = from_surface;
}

auto gse::weather::glow(column& c, const radiation_constants& constants, radiative_exchange& exchange) -> void {
	const air_column& air = c.air;
	column_workspace& work = c.work;
	spectral_fluxes& spectral = work.spectral;
	const std::size_t layers = air.temperature.size();

	for (std::size_t layer = 0; layer < layers; ++layer) {
		if (air.cloud_fraction[layer] > 0.0) {
			spectral.cloud_depth[layer] = in_cloud_longwave_depth(air, work, constants, layer);
		}
		else {
			spectral.cloud_depth[layer] = 0.0;
		}
		spectral.cloud_passed[layer] = passed_through(spectral.cloud_depth[layer]);
	}

	longwave_streams streams{
		.downward = work.downward,
		.upward = work.upward,
		.surface_emission_absorbed = work.surface_emission_absorbed,
	};
	stream_longwave(c, { .depth = spectral.cloud_depth, .passed = spectral.cloud_passed }, streams);
	exchange.surface_emission_escaping += streams.surface_emission_escaping;

	for (std::size_t edge = 0; edge <= layers; ++edge) {
		work.net_downward[edge] += work.downward[edge] - work.upward[edge];
	}
	exchange.longwave_out += work.upward[layers];
	exchange.surface_longwave_down += work.downward[0];
	exchange.surface_longwave_up += work.upward[0];
}

auto gse::weather::longwave_without(column& c, const radiation_constants& constants, const cloud_phase kept) -> longwave_streams {
	const air_column& air = c.air;
	spectral_fluxes& spectral = c.work.spectral;
	for (std::size_t layer = 0; layer < air.temperature.size(); ++layer) {
		if (air.cloud_fraction[layer] > 0.0) {
			spectral.phase_depth[layer] = phase_longwave_depth(air, c.work, constants, layer, kept);
		}
		else {
			spectral.phase_depth[layer] = 0.0;
		}
		spectral.phase_passed[layer] = passed_through(spectral.phase_depth[layer]);
	}
	std::ranges::fill(spectral.phase_absorbed, irradiance_t<double>{});
	longwave_streams streams{
		.downward = spectral.phase_downward,
		.upward = spectral.phase_upward,
		.surface_emission_absorbed = spectral.phase_absorbed,
	};
	stream_longwave(c, { .depth = spectral.phase_depth, .passed = spectral.phase_passed }, streams);
	return streams;
}

auto gse::weather::split_cloud_longwave(column& c, const radiation_constants& constants) -> cloud_longwave_split {
	const column_workspace& work = c.work;
	const std::size_t top = c.air.temperature.size();
	const irradiance_t<double> leaving = work.upward[top];
	const irradiance_t<double> arriving = work.downward[0];
	const longwave_streams without_ice = longwave_without(c, constants, cloud_phase::liquid);
	const irradiance_t<double> leaving_without_ice = without_ice.upward[top];
	const irradiance_t<double> arriving_without_ice = without_ice.downward[0];
	const longwave_streams without_liquid = longwave_without(c, constants, cloud_phase::ice);
	return {
		.ice_top = leaving_without_ice - leaving,
		.liquid_top = without_liquid.upward[top] - leaving,
		.ice_surface = arriving - arriving_without_ice,
		.liquid_surface = arriving - without_liquid.downward[0],
	};
}

auto gse::weather::hold_clear_sky(column& c, const column_world& world, const longwave_spectrum& spectrum) -> void {
	held_radiation& held = c.base.radiation;
	spectral_fluxes& spectral = c.work.spectral;
	const std::size_t layers = c.air.temperature.size();
	const std::size_t bins = spectral.skin.size();
	const std::span<const double> gas_transmittance = held.gas_transmittance;
	const std::span<irradiance_t<double>> rising = spectral.stream[clear_region];
	const std::span<irradiance_t<double>> surface = spectral.from_surface[clear_region];
	const std::span<irradiance_t<double>> falling = spectral.stream[cloudy_region];
	const auto clear_crossing = [&](const std::size_t layer, const bool upward) {
		layer_crossing crossing = crossing_of(
			c,
			{ .depth = spectral.cloud_depth, .passed = spectral.cloud_passed },
			layer,
			upward
		);
		crossing.area = region_shares{ 1.0, 0.0 };
		crossing.clouded = false;
		return crossing;
	};

	std::ranges::copy(spectral.skin, rising.begin());
	std::ranges::copy(spectral.skin, surface.begin());
	for (std::size_t layer = 0; layer < layers; ++layer) {
		cross_layer(rising, falling, clear_crossing(layer, true));
		carry_surface_emission(
			surface,
			falling,
			gas_transmittance.subspan(layer * bins, bins),
			1.0,
			false
		);
	}
	held.clear_longwave_out = summed(rising);
	held.clear_surface_escaping_share = summed(surface) / summed(spectral.skin);

	std::ranges::fill(falling, irradiance_t<double>{});
	for (std::size_t layer = layers; layer-- > 0;) {
		cross_layer(falling, rising, clear_crossing(layer, false));
	}
	held.clear_surface_longwave_down = summed(falling);

	const std::size_t first = spectrum.first_dry_gas;
	const std::size_t dry_bins = spectrum.past_dry_gas - first;
	const std::span<irradiance_t<double>> dry_falling = falling.first(dry_bins);
	const std::span<const irradiance_t<double>> edges = spectral.edge_emission;
	std::ranges::fill(dry_falling, irradiance_t<double>{});
	for (std::size_t layer = layers; layer-- > 0;) {
		const absorber_paths paths = absorber_paths_of(c, world, spectrum, layer);
		const std::span<const irradiance_t<double>> leaving = edge_row(edges, layer, bins).subspan(
			first,
			dry_bins
		);
		const std::span<const irradiance_t<double>> entering = edge_row(edges, layer + 1, bins).subspan(
			first,
			dry_bins
		);
		for (std::size_t bin = 0; bin < dry_bins; ++bin) {
			const double depth = dry_gas_depth(spectrum, paths, first + bin);
			const double passed = passed_through(depth);
			dry_falling[bin] = dry_falling[bin] * passed + layer_source(
				leaving[bin],
				entering[bin],
				depth,
				passed
			);
		}
	}
	held.dry_surface_longwave_down = summed(dry_falling);
}

auto gse::weather::measure_gas_paths(column& c, const column_world& world, const radiation_constants& constants, const longwave_spectrum& spectrum) -> void {
	held_radiation& held = c.base.radiation;
	const std::size_t layers = c.air.temperature.size();
	const std::size_t bins = spectrum.wavenumbers.size();
	held.gas_depth.resize(layers * bins);
	held.gas_transmittance.resize(layers * bins);
	held.gas_gradient_weight.resize(layers * bins);
	for (std::size_t layer = 0; layer < layers; ++layer) {
		const absorber_paths paths = absorber_paths_of(c, world, spectrum, layer);
		const std::span<double> depth = std::span(held.gas_depth).subspan(layer * bins, bins);
		const std::span<double> gas = std::span(held.gas_transmittance).subspan(layer * bins, bins);
		const std::span<double> weights = std::span(held.gas_gradient_weight).subspan(layer * bins, bins);
		for (std::size_t bin = 0; bin < bins; ++bin) {
			depth[bin] = spectrum.lines[bin] * paths.lines + spectrum.continuum[bin] * paths.continuum + dry_gas_depth(
				spectrum,
				paths,
				bin
			);
			gas[bin] = passed_through(depth[bin]);
			weights[bin] = gradient_weight(depth[bin], gas[bin]);
		}
	}
	clear_the_sunlight_path(c, constants);
	hold_ozone_paths(c, world, constants);
	hold_aerosol_depths(c, world, constants);
}

auto gse::weather::heat_by_radiation(column& c, const column_world& world, const time_t<double> step) -> void {
	const column_workspace& work = c.work;
	for (std::size_t layer = 0; layer < c.air.temperature.size(); ++layer) {
		c.air.temperature[layer] += (work.net_downward[layer + 1] - work.net_downward[layer]) * step / (work.mass[layer] * world.air.specific_heat);
	}
}

auto gse::weather::radiation_interval(const time_t<double> start, const radiation_constants& constants) -> std::int64_t {
	return static_cast<std::int64_t>(std::floor(start / constants.interval));
}

auto gse::weather::radiate(column& c, const column_world& world, const std::span<const star_light> stars, const model_constants& constants, const time_t<double> start, const time_t<double> step) -> radiative_exchange {
	trace::scope_guard _{ trace_id<"weather::column_radiation">() };
	const radiation_constants& radiation = constants.radiation;
	const longwave_spectrum& spectrum = *c.work.spectral.spectrum;
	held_radiation& held = c.base.radiation;
	const std::int64_t interval = radiation_interval(start, radiation);
	const bool measuring = held.interval != interval;

	arrange_regions(c);
	std::ranges::fill(c.work.net_downward, irradiance_t<double>{});
	std::ranges::fill(c.work.sunlight_net_downward, irradiance_t<double>{});
	std::ranges::fill(c.work.surface_emission_absorbed, irradiance_t<double>{});
	radiative_exchange exchange;
	const surface_tiles tiles = tiles_of(c.base, constants);
	emit(c, spectrum, radiating_skin(tiles));
	if (measuring) {
		held.interval = interval;
		measure_gas_paths(c, world, radiation, spectrum);
		hold_clear_sky(c, world, spectrum);
	}
	glow(c, radiation, exchange);
	if (measuring && c.work.spectral.splitting_phases) {
		exchange.cloud_phases = split_cloud_longwave(c, radiation);
	}
	exchange.clear_longwave_out = held.clear_longwave_out;
	exchange.clear_surface_emission_escaping = exchange.surface_longwave_up * held.clear_surface_escaping_share;
	exchange.clear_surface_longwave_down = held.clear_surface_longwave_down;
	exchange.dry_surface_longwave_down = held.dry_surface_longwave_down;
	const double albedo = albedo_of(tiles);
	for (const star_light& star : stars) {
		if (star.zenith_cosine > 0.0) {
			shine(c, radiation, star, albedo, exchange);
			shine_clear(c, radiation, star, albedo, exchange);
		}
	}
	heat_by_radiation(c, world, step);
	return exchange;
}

auto gse::weather::pass_surface_emission(column& c, const column_world& world, const radiative_exchange& lit, const irradiance_t<double> emitted, const time_t<double> step) -> irradiance_t<double> {
	const column_workspace& work = c.work;
	for (std::size_t layer = 0; layer < c.air.temperature.size(); ++layer) {
		c.air.temperature[layer] += emitted * (work.surface_emission_absorbed[layer] / lit.surface_longwave_up) * step / (work.mass[layer] * world.air.specific_heat);
	}
	return emitted * (lit.surface_emission_escaping / lit.surface_longwave_up);
}
