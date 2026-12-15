module gse.weather:trace_impl;

import gse.core;
import gse.math;
import gse.meta;
import std;

import :calendar;
import :clouds;
import :column;
import :dynamics;
import :large_scale;
import :radiation;
import :star_system;
import :surface;
import :thermodynamics;
import :trace;
import :visibility;

auto gse::weather::layers_below(const air_column& air, const double share) -> std::size_t {
	std::size_t layers = 0;
	while (layers < air.cloud_fraction.size() && layer_share(air, layers) > share) {
		++layers;
	}
	return layers;
}

auto gse::weather::level_cover_of(const air_column& air) -> level_cover {
	const std::span<const double> fractions = air.cloud_fraction;
	const std::size_t low_top = layers_below(air, low_cloud_top_share);
	const std::size_t high_base = layers_below(air, high_cloud_base_share);
	return {
		.total = cloud_cover(fractions),
		.low = cloud_cover(fractions.first(low_top)),
		.middle = cloud_cover(fractions.subspan(low_top, high_base - low_top)),
		.high = cloud_cover(fractions.subspan(high_base)),
	};
}

auto gse::weather::lying_snow_of(const column& c) -> std::optional<lying_snow> {
	return snow_of(c.base.ground).transform(
		[&](const snowpack& pack) {
			return lying_snow{
				.water = pack.water / liquid_water_density(),
				.depth = depth_of(pack),
				.density = pack.density,
				.surface_temperature = pack.skin,
			};
		}
	);
}

auto gse::weather::sea_row_of(const column& c) -> std::optional<sea_row> {
	const open_water_ground* water = std::get_if<open_water_ground>(&c.base.ground);
	if (water == nullptr) {
		return std::nullopt;
	}
	const mass_per_area ice = sea_ice_of(c.base.ground);
	const column_budget& budget = c.base.budget;
	return sea_row{
		.temperature = water->temperature,
		.ice = ice / liquid_water_density(),
		.ice_thickness = ice / ice_density(),
		.ice_growth = budget.sea_ice_grown / liquid_water_density() / budget.span,
		.ice_melt = budget.sea_ice_melted / liquid_water_density() / budget.span,
	};
}

auto gse::weather::freezing_layer_depth_of(const column& c) -> length_t<double> {
	const air_column& air = c.air;
	const column_workspace& work = c.work;
	const std::size_t layers = air.temperature.size();

	length_t<double> depth;
	for (std::size_t layer = 0; layer < layers && air.temperature[layer] < melting_point(); ++layer) {
		depth = layer + 1 < layers ? work.edge_height[layer + 1] : work.height[layer];
	}
	return depth;
}

auto gse::weather::warmest_wet_bulb_aloft(const column& c, const column_world& world) -> temperature_t<double> {
	const air_column& air = c.air;

	temperature_t<double> warmest = wet_bulb_temperature(
		air.temperature[1],
		air.vapour[1],
		layer_pressure(air, 1),
		world.air
	);
	for (std::size_t layer = 2; layer < air.temperature.size() && layer_share(air, layer) >= warm_layer_lowest_share; ++layer) {
		warmest = std::max(
			warmest,
			wet_bulb_temperature(
				air.temperature[layer],
				air.vapour[layer],
				layer_pressure(air, layer),
				world.air
			)
		);
	}
	return warmest;
}

auto gse::weather::row_of(const column& c, const column_world& world, const model_constants& constants, const instant at, const id site) -> column_row {
	const air_column& air = c.air;
	const column_budget& budget = c.base.budget;
	const column_stores closing = stores_of(c, world, constants);
	const density_t<double> water = liquid_water_density();
	const ground_precipitation& fallen = budget.precipitation;
	const std::span<const double> fractions = air.cloud_fraction;
	const level_cover cover = level_cover_of(air);
	const surface_water store = surface_water_of(c.base.ground);

	mass_per_area vapour;
	mass_per_area cloud_water;
	mass_per_area cloud_ice;
	for (std::size_t layer = 0; layer < air.temperature.size(); ++layer) {
		const mass_per_area mass = layer_mass(air, world, layer);
		vapour += mass * air.vapour[layer];
		cloud_water += mass * air.cloud_water[layer];
		cloud_ice += mass * air.cloud_ice[layer];
	}

	return {
		.at = at,
		.site = site,
		.span = budget.span,
		.skin_temperature = radiating_skin(c.base, constants),
		.screen_temperature = c.base.screen_temperature,
		.air_temperature = air.temperature[0],
		.specific_humidity = air.vapour[0],
		.wind = air.wind[0],
		.vapour = vapour / water,
		.cloud_water = cloud_water / water,
		.cloud_ice = cloud_ice / water,
		.cloud_cover = cover.total,
		.low_cloud_cover = cover.low,
		.middle_cloud_cover = cover.middle,
		.high_cloud_cover = cover.high,
		.convective_cloud_top = convective_cloud_of(c.work).transform([](const convective_cloud& cloud) { return cloud.top; }).value_or(
			length_t<double>{}
		),
		.ground_water = closing.ground_water / water,
		.sunlight_in = budget.sunlight_in / budget.span,
		.sunlight_out = budget.sunlight_out / budget.span,
		.longwave_out = budget.longwave_out / budget.span,
		.surface_sunlight = budget.surface_sunlight / budget.span,
		.surface_longwave_down = budget.surface_longwave_down / budget.span,
		.surface_longwave_up = budget.surface_longwave_up / budget.span,
		.sensible = budget.sensible / budget.span,
		.latent = budget.latent / budget.span,
		.large_scale_heating = budget.large_scale_energy / budget.span,
		.air_energy_change = (closing.air.energy - budget.opening.air.energy) / budget.span,
		.ground_heat_change = (closing.ground_heat - budget.opening.ground_heat) / budget.span,
		.fallen_ice = budget.fallen_ice / budget.span,
		.dissipation = budget.dissipation / budget.span,
		.evaporation = budget.evaporation / water / budget.span,
		.precipitation = total_of(fallen) / water / budget.span,
		.rain = fallen.rain / water / budget.span,
		.snow = fallen.snow / water / budget.span,
		.ice_pellets = fallen.ice_pellets / water / budget.span,
		.freezing_rain = fallen.freezing_rain / water / budget.span,
		.freezing_drizzle = fallen.freezing_drizzle / water / budget.span,
		.convective_precipitation = fallen.convective / water / budget.span,
		.precipitation_type = prevailing_kind(fallen),
		.screen_wet_bulb = wet_bulb_temperature(
			c.base.screen_temperature,
			air.vapour[0],
			air.surface_pressure,
			world.air
		),
		.freezing_layer_depth = freezing_layer_depth_of(c),
		.warm_layer_wet_bulb = warmest_wet_bulb_aloft(c, world),
		.runoff = budget.runoff / water / budget.span,
		.large_scale_moistening = budget.large_scale_water / water / budget.span,
		.air_water_change = (closing.air.water - budget.opening.air.water) / water / budget.span,
		.ground_water_change = (closing.ground_water - budget.opening.ground_water) / water / budget.span,
		.screen_visibility = screen_visibility(c, world, constants),
		.cover_aloft = cloud_cover(fractions.subspan(1)),
		.surface_liquid = store.liquid / water,
		.surface_ice = store.ice / water,
		.dew_deposited = budget.deposited.dew / water / budget.span,
		.frost_deposited = budget.deposited.frost / water / budget.span,
		.surface_drawn = budget.surface_drawn / water / budget.span,
		.surface_freezing = budget.surface_frozen / water / budget.span,
		.surface_frozen_cold = budget.surface_frozen_cold / water / budget.span,
		.surface_frozen_warm = budget.surface_frozen_warm / water / budget.span,
		.lying = lying_snow_of(c),
		.sea = sea_row_of(c),
		.finite = holds_finite_values(c),
	};
}

auto gse::weather::add_profile_rows(std::vector<profile_row>& rows, const column& c, const column_world& world, const model_constants& constants, const instant at, const id site, const time_t<double> step) -> void {
	const air_column& air = c.air;
	const column_workspace& work = c.work;
	const plume& up = work.convection.updraft;
	const std::optional<convective_cloud> cloud = convective_cloud_of(work);
	const mass_flux base = cloud.transform(&convective_cloud::base_flux).value_or(mass_flux{});
	const double share = vapour_share(world.air);

	for (std::size_t layer = 0; layer < air.temperature.size(); ++layer) {
		const pressure_t<double> pressure = layer_pressure(air, layer);
		const double saturation = saturation_over_mixed_phase(air.temperature[layer], pressure, share, constants.clouds.phases).humidity;
		const cloud_depth depth = in_cloud_depth(air, work, constants.radiation, layer);
		rows.push_back({
			.at = at,
			.site = site,
			.layer = layer,
			.pressure = pressure,
			.height = work.height[layer],
			.temperature = air.temperature[layer],
			.specific_humidity = air.vapour[layer],
			.saturation_ratio = (air.vapour[layer] + air.cloud_water[layer] + air.cloud_ice[layer]) / saturation,
			.cloud_fraction = air.cloud_fraction[layer],
			.cloud_water = air.cloud_water[layer],
			.cloud_ice = air.cloud_ice[layer],
			.optical_depth = depth.liquid + depth.ice,
			.turbulent_exchange = work.heat_exchange[layer] / step,
			.convection = cloud.transform(&convective_cloud::kind),
			.updraft = base * up.rise[layer],
			.detrained = base * up.detrained[layer],
			.radiative_heating = (work.net_downward[layer + 1] - work.net_downward[layer]) / (work.mass[layer] * world.air.specific_heat),
			.stratiform_production = (work.stratiform_rain[layer] + work.stratiform_snow[layer]) / (work.mass[layer] * step),
			.cloud = cloud_rates_of(work.cloud_steps[layer], step),
		});
	}
}

auto gse::weather::cloud_rates_of(const cloud_split& split, const time_t<double> span) -> cloud_rates {
	cloud_rates rates;
	for (std::size_t process = 0; process < cloud_processes; ++process) {
		rates[process] = {
			.condensate = split[process].condensate / span,
			.fraction = split[process].fraction / span,
		};
	}
	return rates;
}

auto gse::weather::cloud_rates_header() -> std::string {
	std::string header;
	for (const cloud_process process : enum_values<cloud_process>()) {
		std::format_to(std::back_inserter(header), ",{0}_condensate_1_s,{0}_fraction_1_s", process);
	}
	return header;
}

auto gse::weather::ascent_stops_header() -> std::string {
	std::string header = ",near_deep_threshold";
	for (const std::string_view ascent : { "deep_test", "deep_updraft", "shallow_test", "shallow_updraft" }) {
		for (const ascent_stop stop : enum_values<ascent_stop>()) {
			std::format_to(std::back_inserter(header), ",{}_{}", ascent, stop);
		}
	}
	return header;
}

auto gse::weather::cloud_cell_header() -> std::string {
	std::string header = "time_s,row,latitude_deg,longitude_deg,layer,sigma,pressure_hpa,"
		"opening_temperature_k,opening_vapour,opening_cloud_water,opening_cloud_ice,opening_cloud_fraction,"
		"saturation,saturation_slope_1_k,saturation_liquid_share,clear_limit,forcing_warming_k";
	const auto add_change = [&](const std::string_view source) {
		std::format_to(
			std::back_inserter(header),
			",{0}_temperature_k,{0}_vapour,{0}_cloud_water,{0}_cloud_ice,{0}_cloud_fraction",
			source
		);
	};
	add_change("carried");
	for (const heating_stage stage : enum_values<heating_stage>()) {
		add_change(std::format("{}", stage));
	}
	for (const cloud_process process : enum_values<cloud_process>()) {
		std::format_to(std::back_inserter(header), ",{0}_condensate,{0}_fraction", process);
	}
	header += ",closing_temperature_k,closing_vapour,closing_cloud_water,closing_cloud_ice,closing_cloud_fraction,stratiform_formed\n";
	return header;
}

auto gse::weather::land_sea_header() -> std::string {
	std::string header = "time_s,row,latitude_deg,ground,cells,span_s,"
		"precipitation_mm_day,convective_precipitation_mm_day,snowfall_mm_day,evaporation_mm_day,store_evaporation_mm_day,transpiration_mm_day,soil_evaporation_mm_day,snow_evaporation_mm_day,potential_evaporation_mm_day,runoff_mm_day,air_water_change_mm_day,"
		"air_water_mm,soil_water_mm,surface_store_mm,soil_wetness,snow_water_mm,"
		"skin_temperature_k,screen_temperature_k,air_vapour_pressure_hpa,relative_humidity,cloud_cover,"
		"sensible_w_m2,latent_w_m2,surface_sunlight_w_m2,surface_longwave_down_w_m2";
	for (const convection_outcome outcome : enum_values<convection_outcome>()) {
		std::format_to(std::back_inserter(header), ",{}", outcome);
	}
	header += ",cloud_base_m,deep_available_j_kg\n";
	return header;
}

auto gse::weather::diurnal_header() -> std::string {
	std::string header = "time_s,row,latitude_deg,ground,solar_hour,steps";
	for (const convection_outcome outcome : enum_values<convection_outcome>()) {
		std::format_to(std::back_inserter(header), ",{}", outcome);
	}
	header += ",deep_flowing,deep_held_by_boundary,capped,deep_available_j_kg,deep_boundary_j_kg,base_flux_kg_m2_s,"
		"condensed,stalled,freed,condensation_m,stalled_m,free_convection_m,inhibition_j_kg,mixed_layer_m,"
		"sensible_w_m2,latent_w_m2,screen_temperature_k,relative_humidity,precipitation_mm_day\n";
	return header;
}

auto gse::weather::append_snapshot(std::string& text, const layer_snapshot& snapshot) -> void {
	std::format_to(
		std::back_inserter(text),
		",{:.6f:K!},{:.10e},{:.10e},{:.10e},{:.10e}",
		snapshot.temperature,
		snapshot.vapour,
		snapshot.cloud_water,
		snapshot.cloud_ice,
		snapshot.cloud_fraction
	);
}

auto gse::weather::append_change(std::string& text, const layer_change& change) -> void {
	std::format_to(
		std::back_inserter(text),
		",{:.6e:K!},{:.6e},{:.6e},{:.6e},{:.6e}",
		change.temperature,
		change.vapour,
		change.cloud_water,
		change.cloud_ice,
		change.cloud_fraction
	);
}

auto gse::weather::append_row(std::string& text, const cloud_cell_row& row) -> void {
	std::format_to(
		std::back_inserter(text),
		"{:.3f:s!},{},{:.4f:deg!},{:.4f:deg!},{},{:.6f},{:.4f:hPa!}",
		row.at,
		row.row,
		row.latitude,
		row.longitude,
		row.layer,
		row.share,
		row.pressure
	);
	append_snapshot(text, row.opening);
	std::format_to(
		std::back_inserter(text),
		",{:.10e},{:.6e:1/K!},{:.6f},{:.8f},{:.6e:K!}",
		row.saturation.humidity,
		row.saturation.slope,
		row.saturation.liquid_share,
		row.clear_limit,
		row.warming
	);
	append_change(text, row.carried);
	for (const layer_change& change : row.stages) {
		append_change(text, change);
	}
	for (const cloud_change& change : row.cloud) {
		std::format_to(
			std::back_inserter(text),
			",{:.6e},{:.6e}",
			change.condensate,
			change.fraction
		);
	}
	append_snapshot(text, row.closing);
	std::format_to(std::back_inserter(text), ",{:.6e}\n", row.stratiform_formed);
}

auto gse::weather::append_ground(std::string& text, const ground_snapshot& ground) -> void {
	const density_t<double> water = liquid_water_density();
	const std::string sea = ground.sea ? std::format("{:.6f:K!}", *ground.sea) : std::string();
	const std::string snow_skin = ground.snow_skin ? std::format("{:.6f:K!}", *ground.snow_skin) : std::string();
	std::format_to(
		std::back_inserter(text),
		",{},{:.6f:mm!},{},{:.6f:mm!},{:.6f:mm!},{:.6f:K!},{},{:.6f:K!},{:.6f:mm!},{:.6f},{:.6f:K!},{},{:.6f:mm!},{:.6f:mm!},{:.6f:mm!},{:.6f}",
		ground.iced ? 1 : 0,
		ground.ice / water,
		ground.snowed ? 1 : 0,
		ground.snow_water / water,
		ground.snow_frozen / water,
		ground.snow_temperature,
		sea,
		ground.skin,
		ground.runoff / water,
		ground.snow_cover,
		ground.bare_skin,
		snow_skin,
		ground.soil_water / water,
		ground.surface.liquid / water,
		ground.surface.ice / water,
		ground.soil_wetness
	);
}

auto gse::weather::append_row(std::string& text, const cell_ground_row& row) -> void {
	const density_t<double> water = liquid_water_density();
	std::format_to(
		std::back_inserter(text),
		"{:.3f:s!},{},{:.4f:deg!},{:.4f:deg!}",
		row.at,
		row.row,
		row.latitude,
		row.longitude
	);
	append_ground(text, row.opening);
	append_ground(text, row.closing);
	const std::string cloud_base = row.cloud_base ? std::format("{:.1f:m!}", *row.cloud_base) : std::string();
	std::format_to(
		std::back_inserter(text),
		",{:.6f:mm!},{:.6f:mm!},{:.6f:mm!},{:.6f:mm!},{:.6f:mm!},{:.6f:mm!},{:.6f:mm!},{:.6f:mm!},{:.6f:mm!},{},{}",
		row.rain / water,
		row.snow / water,
		row.convective / water,
		row.evaporation / water,
		row.potential / water,
		row.drawn.store / water,
		row.drawn.transpired / water,
		row.drawn.soil / water,
		row.drawn.snow / water,
		row.outcome,
		cloud_base
	);
	append_ascent(text, row.ascent);
	text += '\n';
}

auto gse::weather::append_row(std::string& text, const land_sea_row& row) -> void {
	std::format_to(
		std::back_inserter(text),
		"{:.3f:s!},{},{:.4f:deg!},{},{},{:.3f:s!},"
		"{:.6f:mm/day!},{:.6f:mm/day!},{:.6f:mm/day!},{:.6f:mm/day!},{:.6f:mm/day!},{:.6f:mm/day!},{:.6f:mm/day!},{:.6f:mm/day!},{:.6f:mm/day!},{:.6f:mm/day!},{:.6f:mm/day!},"
		"{:.4f:mm!},{:.4f:mm!},{:.6f:mm!},{:.6f},{:.4f:mm!},"
		"{:.4f:K!},{:.4f:K!},{:.6f:hPa!},{:.6f},{:.6f},"
		"{:.6f:W/m^2!},{:.6f:W/m^2!},{:.6f:W/m^2!},{:.6f:W/m^2!}",
		since_epoch(row.at),
		row.row,
		row.latitude,
		row.ground,
		row.cells,
		row.span,
		row.precipitation,
		row.convective_precipitation,
		row.snowfall,
		row.evaporation,
		row.store_evaporation,
		row.transpiration,
		row.soil_evaporation,
		row.snow_evaporation,
		row.potential_evaporation,
		row.runoff,
		row.air_water_change,
		row.air_water,
		row.soil_water,
		row.surface_store,
		row.soil_wetness,
		row.snow_water,
		row.skin_temperature,
		row.screen_temperature,
		row.air_vapour_pressure,
		row.relative_humidity,
		row.cloud_cover,
		row.sensible,
		row.latent,
		row.surface_sunlight,
		row.surface_longwave_down
	);
	for (const double share : row.outcomes) {
		std::format_to(std::back_inserter(text), ",{:.6f}", share);
	}
	std::format_to(
		std::back_inserter(text),
		",{:.1f:m!},{:.3f:J/kg!}\n",
		row.cloud_base,
		row.deep_available
	);
}

auto gse::weather::append_row(std::string& text, const diurnal_row& row) -> void {
	std::format_to(
		std::back_inserter(text),
		"{:.3f:s!},{},{:.4f:deg!},{},{},{}",
		since_epoch(row.at),
		row.row,
		row.latitude,
		row.ground,
		row.hour,
		row.steps
	);
	for (const double share : row.outcomes) {
		std::format_to(std::back_inserter(text), ",{:.6f}", share);
	}
	std::format_to(
		std::back_inserter(text),
		",{:.6f},{:.6f},{:.6f},{:.3f:J/kg!},{:.3f:J/kg!},{:.6e},"
		"{:.6f},{:.6f},{:.6f},{:.1f:m!},{:.1f:m!},{:.1f:m!},{:.3f:J/kg!},{:.1f:m!},"
		"{:.4f:W/m^2!},{:.4f:W/m^2!},{:.4f:K!},{:.6f},{:.6f:mm/day!}\n",
		row.deep_flowing,
		row.deep_held_by_boundary,
		row.capped,
		row.deep_available,
		row.deep_boundary,
		row.base_flux,
		row.condensed,
		row.stalled,
		row.freed,
		row.condensation,
		row.stalled_height,
		row.free_convection,
		row.inhibition,
		row.mixed_layer,
		row.sensible,
		row.latent,
		row.screen_temperature,
		row.relative_humidity,
		row.precipitation
	);
}

auto gse::weather::append_ascent(std::string& text, const std::optional<ascent_probe>& ascent) -> void {
	if (!ascent) {
		text += ",,,,,";
		return;
	}
	const auto height = [](const std::optional<length_t<double>>& at) {
		return at ? std::format("{:.1f:m!}", *at) : std::string();
	};
	std::format_to(
		std::back_inserter(text),
		",{},{},{},{:.3f:J/kg!},{:.1f:m!}",
		height(ascent->condensation),
		height(ascent->stalled),
		height(ascent->free_convection),
		ascent->inhibition,
		ascent->mixed_layer
	);
}

auto gse::weather::stream_beside(const std::filesystem::path& stem, const std::string_view kind, const std::string_view suffix, std::string header) -> trace_stream {
	std::filesystem::path path = stem;
	path += suffix;
	return { .kind = kind, .path = std::move(path), .header = std::move(header) };
}

auto gse::weather::write_text(trace_stream& stream, const std::size_t rows) -> void {
	if (!stream.opened) {
		std::error_code ec;
		std::filesystem::create_directories(stream.path.parent_path(), ec);
		if (ec) {
			stream.opened = std::unexpected(ec.message());
			return;
		}
		open_trace opened{
			.file = std::ofstream(stream.path, std::ios::binary | std::ios::trunc),
			.hash = hash_units(std::string_view(stream.header)),
		};
		if (!opened.file.is_open()) {
			stream.opened = std::unexpected(std::string("could not open the file for writing"));
			return;
		}
		opened.file.write(stream.header.data(), static_cast<std::streamsize>(stream.header.size()));
		stream.opened = std::move(opened);
	}
	if (!*stream.opened) {
		return;
	}

	open_trace& open = **stream.opened;
	open.file.write(stream.text.data(), static_cast<std::streamsize>(stream.text.size()));
	open.file.flush();
	if (!open.file.good()) {
		stream.opened = std::unexpected(std::string("the write failed part way through"));
		return;
	}
	open.hash = hash_units(open.hash, std::string_view(stream.text));
	open.rows += rows;
}

auto gse::weather::make_trace_sink(const std::filesystem::path& stem) -> trace_sink {
	std::string dynamics_wind_header = "time_s,row,latitude_deg,layer,sigma,east_eddy_m_s,east_wave,east_amplitude_m_s,north_eddy_m_s,north_wave,north_amplitude_m_s";
	for (const std::string_view term : { "across", "lifted", "planetary", "metric", "diffused", "pressure", "spreading" }) {
		std::format_to(
			std::back_inserter(dynamics_wind_header),
			",{0}_raw_m_s2,{0}_applied_m_s2,{0}_power_m2_s3",
			term
		);
	}
	dynamics_wind_header += '\n';

	std::string dynamics_heat_header = "time_s,row,latitude_deg,layer,sigma,temperature_eddy_k,temperature_wave,temperature_amplitude_k,divergence_eddy_per_s,divergence_wave,divergence_amplitude_per_s";
	for (const std::string_view term : { "across", "lifted", "compressed", "diffused" }) {
		std::format_to(
			std::back_inserter(dynamics_heat_header),
			",{0}_raw_k_s,{0}_applied_k_s,{0}_power_k2_s",
			term
		);
	}
	dynamics_heat_header += '\n';

	return {
		.stem = stem,
		.files = {
			.stars = stream_beside(
				stem,
				"star",
				".stars.csv",
				"time_s,site,latitude_deg,longitude_deg,star,elevation_deg,azimuth_deg,distance_km,normal_irradiance_w_m2,horizontal_irradiance_w_m2\n"
			),
			.columns = stream_beside(
				stem,
				"column",
				".column.csv",
				"time_s,site,span_s,skin_temperature_k,screen_temperature_k,air_temperature_k,specific_humidity,wind_east_m_s,wind_north_m_s,"
				"vapour_mm,cloud_water_mm,cloud_ice_mm,cloud_cover,low_cloud_cover,middle_cloud_cover,high_cloud_cover,convective_cloud_top_m,ground_water_mm,"
				"sunlight_in_w_m2,sunlight_out_w_m2,longwave_out_w_m2,surface_sunlight_w_m2,surface_longwave_down_w_m2,surface_longwave_up_w_m2,"
				"sensible_w_m2,latent_w_m2,large_scale_heating_w_m2,air_energy_change_w_m2,ground_heat_change_w_m2,fallen_ice_w_m2,dissipation_w_m2,"
				"evaporation_mm_h,precipitation_mm_h,rain_mm_h,snow_mm_h,ice_pellets_mm_h,freezing_rain_mm_h,freezing_drizzle_mm_h,convective_precipitation_mm_h,"
				"precipitation_type,screen_wet_bulb_k,freezing_layer_depth_m,warm_layer_wet_bulb_k,"
				"runoff_mm_h,large_scale_moistening_mm_h,air_water_change_mm_h,ground_water_change_mm_h,"
				"screen_visibility_m,cover_aloft,surface_liquid_mm,surface_ice_mm,dew_mm_h,frost_mm_h,surface_evaporation_mm_h,surface_freezing_mm_h,surface_frozen_cold_mm_h,surface_frozen_warm_mm_h,finite,"
				"snow_water_mm,snow_depth_m,snow_density_kg_m3,snow_temperature_k,"
				"sea_temperature_k,sea_ice_mm,sea_ice_thickness_m,sea_ice_growth_mm_h,sea_ice_melt_mm_h\n"
			),
			.profiles = stream_beside(
				stem,
				"profile",
				".profile.csv",
				"time_s,site,layer,pressure_hpa,height_m,temperature_k,specific_humidity,saturation_ratio,cloud_fraction,cloud_water,cloud_ice,in_cloud_optical_depth,"
				"turbulent_exchange_kg_m2_s,convection,updraft_kg_m2_s,detrained_kg_m2_s,radiative_heating_k_d,stratiform_production_1_s" + cloud_rates_header() + "\n"
			),
			.zonal = stream_beside(
				stem,
				"zonal",
				".zonal.csv",
				"time_s,row,latitude_deg,layer,sigma,east_m_s,north_m_s,temperature_k,eddy_momentum_flux_m2_s2,eddy_heat_flux_k_m_s,eddy_temperature_variance_k2\n"
			),
			.globe = stream_beside(
				stem,
				"globe",
				".globe.csv",
				"time_s,air_mass_kg,fastest_wind_m_s,fastest_wind_latitude_deg,fastest_wind_layer,fastest_omega_pa_s,mean_temperature_k\n"
			),
			.climate = stream_beside(
				stem,
				"climate",
				".climate.csv",
				"time_s,row,latitude_deg,span_s,sunlight_in_w_m2,sunlight_out_w_m2,longwave_out_w_m2,clear_sunlight_out_w_m2,clear_longwave_out_w_m2,surface_sunlight_w_m2,surface_longwave_down_w_m2,surface_longwave_up_w_m2,"
				"sensible_w_m2,latent_w_m2,precipitation_mm_day,convective_precipitation_mm_day,snow_mm_day,evaporation_mm_day,"
				"sea_temperature_k,skin_temperature_k,screen_temperature_k,air_temperature_k,cloud_cover,low_cloud_cover,middle_cloud_cover,high_cloud_cover,"
				"sea_ice_cover,sea_ice_mm,vapour_mm,highest_convective_top_m,deep_convection_share,finite,sea_spreading_w_m2,surface_temperature_k,"
				"clear_surface_longwave_down_w_m2,dry_surface_longwave_down_w_m2,air_vapour_pressure_hpa,"
				"ice_longwave_effect_w_m2,liquid_longwave_effect_w_m2,ice_surface_longwave_effect_w_m2,liquid_surface_longwave_effect_w_m2\n"
			),
			.map = stream_beside(
				stem,
				"map",
				".map.csv",
				"time_s,row,column,latitude_deg,longitude_deg,span_s,land,sunlight_in_w_m2,star_up,precipitation_mm_day,evaporation_mm_day,"
				"skin_temperature_k,screen_temperature_k,cloud_cover,sea_ice_cover,daily_skin_range_k,finite,height_m,surface_pressure_hpa,surface_temperature_k,"
				"land_ice,surface_sunlight_w_m2,surface_longwave_down_w_m2,surface_longwave_up_w_m2,sensible_w_m2,latent_w_m2,ground_w_m2,snow_lying,skin_over_pack_k,"
				"clear_surface_longwave_down_w_m2,dry_surface_longwave_down_w_m2,air_vapour_pressure_hpa,snow_water_mm,snowfall_mm_day,snow_lost_mm_day,snow_ripe_share,snow_albedo,"
				"soil_water_mm,runoff_mm_day,potential_evaporation_mm_day,convective_precipitation_mm_day,transpiration_mm_day\n"
			),
			.overturning = stream_beside(
				stem,
				"overturning",
				".overturning.csv",
				"time_s,row,latitude_deg,layer,sigma,northward_kg_s,dry_static_w,latent_w,mean_dry_static_w,mean_latent_w,zonal_dry_static_j_kg,zonal_latent_j_kg\n"
			),
			.budgets = stream_beside(
				stem,
				"budget",
				".budget.csv",
				"time_s,span_s,top_net_w_m2,air_storage_w_m2,ground_storage_w_m2,motion_storage_w_m2,residual_w_m2,"
				"precipitation_mm_day,evaporation_mm_day,water_change_mm_day,water_residual_mm_day,air_water_kg,skin_temperature_k,"
				"dynamics_w_m2,transport_w_m2,fixer_w_m2,physics_motion_w_m2,dissipation_w_m2,coupling_w_m2\n"
			),
			.heating = stream_beside(
				stem,
				"heating",
				".heating.csv",
				"time_s,row,latitude_deg,layer,sigma,temperature_k,sunlight_k_d,longwave_k_d,mixing_k_d,convection_k_d,clouds_k_d,fall_k_d,dynamics_k_d,fixer_k_d,total_k_d,"
				"specific_humidity,saturation_ratio,cloud_water,cloud_ice,cloud_fraction,"
				"sunlight_vapour_1_s,sunlight_cloud_water_1_s,sunlight_cloud_ice_1_s,sunlight_cloud_fraction_1_s,"
				"longwave_vapour_1_s,longwave_cloud_water_1_s,longwave_cloud_ice_1_s,longwave_cloud_fraction_1_s,"
				"mixing_vapour_1_s,mixing_cloud_water_1_s,mixing_cloud_ice_1_s,mixing_cloud_fraction_1_s,"
				"convection_vapour_1_s,convection_cloud_water_1_s,convection_cloud_ice_1_s,convection_cloud_fraction_1_s,"
				"clouds_vapour_1_s,clouds_cloud_water_1_s,clouds_cloud_ice_1_s,clouds_cloud_fraction_1_s,"
				"fall_vapour_1_s,fall_cloud_water_1_s,fall_cloud_ice_1_s,fall_cloud_fraction_1_s,"
				"dynamics_vapour_1_s,dynamics_cloud_water_1_s,dynamics_cloud_ice_1_s,dynamics_cloud_fraction_1_s,"
				"shallow_convection_k_d,shallow_convection_vapour_1_s,shallow_convection_cloud_water_1_s,shallow_convection_cloud_ice_1_s,shallow_convection_cloud_fraction_1_s,"
				"stratiform_formed_1_s,convective_formed_1_s,total_water_ratio,omega_pa_s,clipped_overcast_share,warmed_clear_share" + cloud_rates_header() + ",dry_depth,lines_depth,continuum_depth,cloud_longwave_depth,ice_radius_um\n"
			),
			.convection = stream_beside(
				stem,
				"convection",
				".convection.csv",
				"time_s,row,latitude_deg,no_base,no_buoyancy,shallow,shallow_flowing,deep,deep_flowing,deep_held_by_boundary,capped,"
				"deep_available_j_kg,deep_boundary_j_kg,deep_depth_hpa,shallow_depth_hpa,deep_test_top_m,deep_updraft_top_m,deep_tall,shallow_test_top_m,shallow_updraft_top_m,cloud_base_m" + ascent_stops_header() + "\n"
			),
			.surface = stream_beside(
				stem,
				"surface",
				".surface.csv",
				"time_s,row,latitude_deg,open_water,height_m,east_m_s,north_m_s,resolved_m_s,speed_m_s,calm,unstable,bulk_richardson,"
				"momentum_roughness_m,heat_roughness_m,moisture_roughness_m,momentum_coefficient,heat_coefficient,moisture_coefficient,"
				"neutral_momentum_10m,neutral_heat_10m,neutral_moisture_10m,heat_velocity_m_s,moisture_velocity_m_s,"
				"static_gap_k,humidity_gap,screen_gap_k,sensible_w_m2,latent_w_m2\n"
			),
			.cloud_cells = stream_beside(stem, "cloud cell", ".cloudcell.csv", cloud_cell_header()),
			.ground_cells = stream_beside(
				stem,
				"ground cell",
				".groundcell.csv",
				"time_s,row,latitude_deg,longitude_deg,"
				"opening_iced,opening_ice_mm,opening_snowed,opening_snow_water_mm,opening_snow_frozen_mm,opening_snow_temperature_k,opening_sea_k,opening_skin_k,opening_runoff_mm,opening_snow_cover,opening_bare_skin_k,opening_snow_skin_k,"
				"opening_soil_water_mm,opening_surface_liquid_mm,opening_surface_ice_mm,opening_soil_wetness,"
				"closing_iced,closing_ice_mm,closing_snowed,closing_snow_water_mm,closing_snow_frozen_mm,closing_snow_temperature_k,closing_sea_k,closing_skin_k,closing_runoff_mm,closing_snow_cover,closing_bare_skin_k,closing_snow_skin_k,"
				"closing_soil_water_mm,closing_surface_liquid_mm,closing_surface_ice_mm,closing_soil_wetness,"
				"rain_mm,snow_mm,convective_mm,evaporation_mm,potential_evaporation_mm,store_evaporation_mm,transpiration_mm,soil_evaporation_mm,snow_evaporation_mm,convection,cloud_base_m,"
				"condensation_m,stalled_m,free_convection_m,inhibition_j_kg,mixed_layer_m\n"
			),
			.land_sea = stream_beside(stem, "land and sea", ".landsea.csv", land_sea_header()),
			.diurnal = stream_beside(stem, "diurnal", ".diurnal.csv", diurnal_header()),
			.dynamics_winds = stream_beside(
				stem,
				"dynamics wind",
				".dynamics_wind.csv",
				std::move(dynamics_wind_header)
			),
			.dynamics_heats = stream_beside(
				stem,
				"dynamics heat",
				".dynamics_heat.csv",
				std::move(dynamics_heat_header)
			),
			.longwave = stream_beside(
				stem,
				"longwave probe",
				".longwave.csv",
				"profile,grid,absorbers,bins,layers,surface_pressure_pa,skin_temperature_k,gravity_m_s2,vapour_share,carbon_dioxide_share,greenhouse,"
				"clear_longwave_out_w_m2,clear_surface_longwave_down_w_m2\n"
			),
			.longwave_layers = stream_beside(
				stem,
				"longwave probe layer",
				".longwave_layers.csv",
				"profile,grid,layer,bottom_pressure_pa,top_pressure_pa,temperature_k,specific_humidity\n"
			),
			.shortwave = stream_beside(
				stem,
				"shortwave probe",
				".shortwave.csv",
				"profile,grid,zenith_cosine,albedo,normal_irradiance_w_m2,clear_reflected_w_m2,clear_surface_down_w_m2\n"
			),
			.shortwave_layers = stream_beside(
				stem,
				"shortwave probe layer",
				".shortwave_layers.csv",
				"profile,grid,layer,mass_kg_m2,specific_humidity,ozone_above_bottom_cm,ozone_above_top_cm,aerosol_depth\n"
			),
		},
	};
}

auto gse::weather::flush_trace(trace_sink& sink) -> void {
	trace_files& files = sink.files;
	flush_rows(files.stars, sink.stars);
	flush_rows(files.columns, sink.columns);
	flush_rows(files.profiles, sink.profiles);
	flush_rows(files.zonal, sink.zonal);
	flush_rows(files.globe, sink.globe);
	flush_rows(files.climate, sink.climate.rows);
	flush_rows(files.map, sink.climate.map);
	flush_rows(files.overturning, sink.climate.overturning);
	flush_rows(files.budgets, sink.climate.budgets);
	flush_rows(files.heating, sink.climate.heating);
	flush_rows(files.convection, sink.climate.convection);
	flush_rows(files.surface, sink.climate.surface);
	flush_rows(files.cloud_cells, sink.climate.cells);
	flush_rows(files.ground_cells, sink.climate.grounds);
	flush_rows(files.land_sea, sink.climate.land_sea);
	flush_rows(files.diurnal, sink.climate.diurnal);
	flush_rows(files.dynamics_winds, sink.dynamics.winds);
	flush_rows(files.dynamics_heats, sink.dynamics.heats);
	flush_rows(files.longwave, sink.longwave);
	flush_rows(files.longwave_layers, sink.longwave_layers);
	flush_rows(files.shortwave, sink.shortwave);
	flush_rows(files.shortwave_layers, sink.shortwave_layers);
}

auto gse::weather::append_row(std::string& text, const profile_row& row) -> void {
	std::format_to(
		std::back_inserter(text),
		"{:.3f:s!},{},{},{:.3f:hPa!},{:.2f:m!},{:.4f:K!},{:.8e},{:.6f},{:.6f},{:.8e},{:.8e},{:.6e},{:.6e},{},{:.6e},{:.6e},{:.6f:K/d!},{:.6e:1/s!}",
		since_epoch(row.at),
		row.site.tag(),
		row.layer,
		row.pressure,
		row.height,
		row.temperature,
		row.specific_humidity,
		row.saturation_ratio,
		row.cloud_fraction,
		row.cloud_water,
		row.cloud_ice,
		row.optical_depth,
		row.turbulent_exchange,
		row.convection.transform(
			[](const convection_kind kind) {
				return std::format("{}", kind);
			}
		).value_or("none"),
		row.updraft,
		row.detrained,
		row.radiative_heating,
		row.stratiform_production
	);
	append_cloud_rates(text, row.cloud);
	text += '\n';
}

auto gse::weather::append_row(std::string& text, const longwave_probe_row& row) -> void {
	std::format_to(
		std::back_inserter(text),
		"{},{},{},{},{},{:.6f:Pa!},{:.6f:K!},{:.9f:m/s^2!},{:.12f},{:.12e},{:.12f},{:.9f:W/m^2!},{:.9f:W/m^2!}\n",
		row.profile,
		row.grid,
		row.absorbers,
		row.bins,
		row.layers,
		row.surface_pressure,
		row.skin,
		row.gravity,
		row.vapour_share,
		row.carbon_dioxide_share,
		row.greenhouse,
		row.outgoing,
		row.surface_down
	);
}

auto gse::weather::append_row(std::string& text, const longwave_layer_row& row) -> void {
	std::format_to(
		std::back_inserter(text),
		"{},{},{},{:.9f:Pa!},{:.9f:Pa!},{:.9f:K!},{:.12e}\n",
		row.profile,
		row.grid,
		row.layer,
		row.bottom,
		row.top,
		row.temperature,
		row.specific_humidity
	);
}

auto gse::weather::append_row(std::string& text, const shortwave_probe_row& row) -> void {
	std::format_to(
		std::back_inserter(text),
		"{},{},{:.12f},{:.12f},{:.9f:W/m^2!},{:.12f:W/m^2!},{:.12f:W/m^2!}\n",
		row.profile,
		row.grid,
		row.cosine,
		row.albedo,
		row.normal_irradiance,
		row.reflected,
		row.surface_down
	);
}

auto gse::weather::append_row(std::string& text, const shortwave_layer_row& row) -> void {
	std::format_to(
		std::back_inserter(text),
		"{},{},{},{:.15e},{:.15e},{:.15e:cm!},{:.15e:cm!},{:.15e}\n",
		row.profile,
		row.grid,
		row.layer,
		row.mass / (kilograms(1.0) / (meters(1.0) * meters(1.0))),
		row.specific_humidity,
		row.ozone_above_bottom,
		row.ozone_above_top,
		row.aerosol_depth
	);
}

auto gse::weather::append_row(std::string& text, const star_row& row) -> void {
	std::format_to(
		std::back_inserter(text),
		"{:.3f:s!},{},{:.6f:deg!},{:.6f:deg!},{},{:.7f:deg!},{:.7f:deg!},{:.3f:km!},{:.6f:W/m^2!},{:.6f:W/m^2!}\n",
		since_epoch(row.at),
		row.site.tag(),
		row.location.latitude,
		row.location.longitude,
		row.star,
		row.sky.elevation,
		row.sky.azimuth,
		row.distance,
		row.normal_irradiance,
		row.horizontal_irradiance
	);
}

auto gse::weather::append_row(std::string& text, const column_row& row) -> void {
	std::format_to(
		std::back_inserter(text),
		"{:.3f:s!},{},{:.3f:s!},{:.4f:K!},{:.4f:K!},{:.4f:K!},{:.8f},{:.4f:m/s!},{:.4f:m/s!},"
		"{:.6f:mm!},{:.6f:mm!},{:.6f:mm!},{:.6f},{:.6f},{:.6f},{:.6f},{:.1f:m!},{:.6f:mm!},"
		"{:.6f:W/m^2!},{:.6f:W/m^2!},{:.6f:W/m^2!},{:.6f:W/m^2!},{:.6f:W/m^2!},{:.6f:W/m^2!},"
		"{:.6f:W/m^2!},{:.6f:W/m^2!},{:.6f:W/m^2!},{:.6f:W/m^2!},{:.6f:W/m^2!},{:.6f:W/m^2!},{:.6f:W/m^2!},"
		"{:.9f:mm/h!},{:.9f:mm/h!},{:.9f:mm/h!},{:.9f:mm/h!},{:.9f:mm/h!},{:.9f:mm/h!},{:.9f:mm/h!},{:.9f:mm/h!},"
		"{},{:.4f:K!},{:.1f:m!},{:.4f:K!},"
		"{:.9f:mm/h!},{:.9f:mm/h!},{:.9f:mm/h!},{:.9f:mm/h!},"
		"{:.1f:m!},{:.6f},{:.6f:mm!},{:.6f:mm!},{:.9f:mm/h!},{:.9f:mm/h!},{:.9f:mm/h!},{:.9f:mm/h!},{:.9f:mm/h!},{:.9f:mm/h!},{:d},",
		since_epoch(row.at),
		row.site.tag(),
		row.span,
		row.skin_temperature,
		row.screen_temperature,
		row.air_temperature,
		row.specific_humidity,
		row.wind.x(),
		row.wind.y(),
		row.vapour,
		row.cloud_water,
		row.cloud_ice,
		row.cloud_cover,
		row.low_cloud_cover,
		row.middle_cloud_cover,
		row.high_cloud_cover,
		row.convective_cloud_top,
		row.ground_water,
		row.sunlight_in,
		row.sunlight_out,
		row.longwave_out,
		row.surface_sunlight,
		row.surface_longwave_down,
		row.surface_longwave_up,
		row.sensible,
		row.latent,
		row.large_scale_heating,
		row.air_energy_change,
		row.ground_heat_change,
		row.fallen_ice,
		row.dissipation,
		row.evaporation,
		row.precipitation,
		row.rain,
		row.snow,
		row.ice_pellets,
		row.freezing_rain,
		row.freezing_drizzle,
		row.convective_precipitation,
		row.precipitation_type,
		row.screen_wet_bulb,
		row.freezing_layer_depth,
		row.warm_layer_wet_bulb,
		row.runoff,
		row.large_scale_moistening,
		row.air_water_change,
		row.ground_water_change,
		row.screen_visibility,
		row.cover_aloft,
		row.surface_liquid,
		row.surface_ice,
		row.dew_deposited,
		row.frost_deposited,
		row.surface_drawn,
		row.surface_freezing,
		row.surface_frozen_cold,
		row.surface_frozen_warm,
		row.finite
	);
	if (row.lying) {
		std::format_to(
			std::back_inserter(text),
			"{:.6f:mm!},{:.4f:m!},{:.2f:kg/m^3!},{:.4f:K!},",
			row.lying->water,
			row.lying->depth,
			row.lying->density,
			row.lying->surface_temperature
		);
	}
	else {
		std::format_to(std::back_inserter(text), "{:.6f:mm!},,,,", length_t<double>{});
	}
	if (row.sea) {
		std::format_to(
			std::back_inserter(text),
			"{:.4f:K!},{:.6f:mm!},{:.6f:m!},{:.9f:mm/h!},{:.9f:mm/h!}\n",
			row.sea->temperature,
			row.sea->ice,
			row.sea->ice_thickness,
			row.sea->ice_growth,
			row.sea->ice_melt
		);
	}
	else {
		text += ",,,,\n";
	}
}

auto gse::weather::corner_temperature(const global_model& model, const std::size_t layer, const std::size_t row, const std::size_t column) -> temperature_t<double> {
	const sphere_grid& grid = model.grid;
	const std::vector<temperature_t<double>>& temperature = model.state.temperature;
	const std::size_t east = east_of(grid, column);
	return centre_of(
		temperature[cell_level_at(grid, layer, row, column)],
		temperature[cell_level_at(grid, layer, row, east)],
		temperature[cell_level_at(grid, layer, row + 1, column)],
		temperature[cell_level_at(grid, layer, row + 1, east)]
	);
}

auto gse::weather::add_zonal_rows(std::vector<zonal_row>& rows, const global_model& model, const instant at) -> void {
	const sphere_grid& grid = model.grid;
	const global_state& state = model.state;
	const double count = static_cast<double>(grid.columns);

	for (std::size_t row = 0; row < corner_rows(grid); ++row) {
		for (std::size_t layer = 0; layer < grid.layers; ++layer) {
			const temperature_t<double> reference = corner_temperature(model, layer, row, 0);
			velocity_t<double> east;
			velocity_t<double> north;
			temperature_difference_t<double> warmth;
			for (std::size_t column = 0; column < grid.columns; ++column) {
				const std::size_t corner = corner_level_at(grid, layer, row, column);
				east += state.east[corner];
				north += state.north[corner];
				warmth += corner_temperature(model, layer, row, column) - reference;
			}
			east = east / count;
			north = north / count;
			const temperature_t<double> mean = reference + warmth / count;

			eddy_momentum_flux momentum;
			eddy_heat_flux heat;
			temperature_variance variance;
			for (std::size_t column = 0; column < grid.columns; ++column) {
				const std::size_t corner = corner_level_at(grid, layer, row, column);
				const velocity_t<double> east_eddy = state.east[corner] - east;
				const velocity_t<double> north_eddy = state.north[corner] - north;
				const temperature_difference_t<double> warm_eddy = corner_temperature(model, layer, row, column) - mean;
				momentum += east_eddy * north_eddy;
				heat += north_eddy * warm_eddy;
				variance += warm_eddy * warm_eddy;
			}

			rows.push_back({
				.at = at,
				.row = row,
				.latitude = grid.corner_latitude[row],
				.layer = layer,
				.share = grid.levels.layer_share[layer],
				.east = east,
				.north = north,
				.temperature = mean,
				.momentum_flux = momentum / count,
				.heat_flux = heat / count,
				.variance = variance / count,
			});
		}
	}
}

auto gse::weather::globe_row_of(const global_model& model, const instant at) -> globe_row {
	const sphere_grid& grid = model.grid;
	const global_state& state = model.state;
	const temperature_t<double> reference = state.temperature.front();

	pressure_rate fastest_omega;
	for (const pressure_rate omega : model.work.omega) {
		fastest_omega = std::max(fastest_omega, abs(omega));
	}

	const std::size_t fastest_at = fastest_corner(model);
	const std::size_t corners_per_layer = corner_rows(grid) * grid.columns;

	product_t<temperature_difference_t<double>, pressure_t<double>, area_t<double>> warmth;
	product_t<pressure_t<double>, area_t<double>> weight;
	for (std::size_t row = 0; row < grid.rows; ++row) {
		for (std::size_t column = 0; column < grid.columns; ++column) {
			const pressure_t<double> surface = state.surface_pressure[cell_at(grid, row, column)];
			for (std::size_t layer = 0; layer < grid.layers; ++layer) {
				const product_t<pressure_t<double>, area_t<double>> layer_weight = surface * (grid.levels.edge_share[layer] - grid.levels.edge_share[layer + 1]) * grid.cell_area[row];
				warmth += (state.temperature[cell_level_at(grid, layer, row, column)] - reference) * layer_weight;
				weight += layer_weight;
			}
		}
	}

	return {
		.at = at,
		.air_mass = total_air_mass(model),
		.fastest_wind = wind_speed_at(model, fastest_at),
		.fastest_wind_latitude = grid.corner_latitude[fastest_at % corners_per_layer / grid.columns],
		.fastest_wind_layer = fastest_at / corners_per_layer,
		.fastest_omega = fastest_omega,
		.mean_temperature = reference + warmth / weight,
	};
}

auto gse::weather::append_row(std::string& text, const zonal_row& row) -> void {
	std::format_to(
		std::back_inserter(text),
		"{:.3f:s!},{},{:.4f:deg!},{},{:.6f},{:.5f:m/s!},{:.5f:m/s!},{:.4f:K!},{:.6e:J/kg!},{:.6e},{:.6e}\n",
		since_epoch(row.at),
		row.row,
		row.latitude,
		row.layer,
		row.share,
		row.east,
		row.north,
		row.temperature,
		row.momentum_flux,
		row.heat_flux,
		row.variance
	);
}

auto gse::weather::append_row(std::string& text, const globe_row& row) -> void {
	std::format_to(
		std::back_inserter(text),
		"{:.3f:s!},{:.12e:kg!},{:.6f:m/s!},{:.4f:deg!},{},{:.6e},{:.6f:K!}\n",
		since_epoch(row.at),
		row.air_mass,
		row.fastest_wind,
		row.fastest_wind_latitude,
		row.fastest_wind_layer,
		row.fastest_omega,
		row.mean_temperature
	);
}

auto gse::weather::append_wind_balance(std::string& text, const wind_balance& balance) -> void {
	std::format_to(
		std::back_inserter(text),
		",{:.6e:m/s^2!},{:.6e:m/s^2!},{:.6e}",
		balance.raw,
		balance.applied,
		balance.power
	);
}

auto gse::weather::append_heat_balance(std::string& text, const heat_balance& balance) -> void {
	std::format_to(
		std::back_inserter(text),
		",{:.6e:K/s!},{:.6e:K/s!},{:.6e}",
		balance.raw,
		balance.applied,
		balance.power
	);
}

auto gse::weather::append_row(std::string& text, const dynamics_wind_row& row) -> void {
	std::format_to(
		std::back_inserter(text),
		"{:.3f:s!},{},{:.4f:deg!},{},{:.6f},{:.6e:m/s!},{},{:.6e:m/s!},{:.6e:m/s!},{},{:.6e:m/s!}",
		since_epoch(row.at),
		row.row,
		row.latitude,
		row.layer,
		row.share,
		row.east.eddy,
		row.east.wave,
		row.east.amplitude,
		row.north.eddy,
		row.north.wave,
		row.north.amplitude
	);
	for (const wind_balance* balance : { &row.across, &row.lifted, &row.planetary, &row.metric, &row.diffused, &row.pressure, &row.spreading }) {
		append_wind_balance(text, *balance);
	}
	text += '\n';
}

auto gse::weather::append_row(std::string& text, const dynamics_heat_row& row) -> void {
	std::format_to(
		std::back_inserter(text),
		"{:.3f:s!},{},{:.4f:deg!},{},{:.6f},{:.6e:K!},{},{:.6e:K!},{:.6e:1/s!},{},{:.6e:1/s!}",
		since_epoch(row.at),
		row.row,
		row.latitude,
		row.layer,
		row.share,
		row.temperature.eddy,
		row.temperature.wave,
		row.temperature.amplitude,
		row.divergence.eddy,
		row.divergence.wave,
		row.divergence.amplitude
	);
	for (const heat_balance* balance : { &row.across, &row.lifted, &row.compressed, &row.diffused }) {
		append_heat_balance(text, *balance);
	}
	text += '\n';
}

auto gse::weather::append_row(std::string& text, const climate_row& row) -> void {
	const std::string sea = row.sea_temperature ? std::format("{:.4f:K!}", *row.sea_temperature) : std::string();
	const std::string phases = row.cloud_phases ? std::format("{:.6f:W/m^2!},{:.6f:W/m^2!},{:.6f:W/m^2!},{:.6f:W/m^2!}", row.cloud_phases->ice_top, row.cloud_phases->liquid_top, row.cloud_phases->ice_surface, row.cloud_phases->liquid_surface) : std::string(",,,");
	std::format_to(
		std::back_inserter(text),
		"{:.3f:s!},{},{:.4f:deg!},{:.3f:s!},{:.6f:W/m^2!},{:.6f:W/m^2!},{:.6f:W/m^2!},{:.6f:W/m^2!},{:.6f:W/m^2!},{:.6f:W/m^2!},{:.6f:W/m^2!},{:.6f:W/m^2!},"
		"{:.6f:W/m^2!},{:.6f:W/m^2!},{:.6f:mm/day!},{:.6f:mm/day!},{:.6f:mm/day!},{:.6f:mm/day!},"
		"{},{:.4f:K!},{:.4f:K!},{:.4f:K!},{:.6f},{:.6f},{:.6f},{:.6f},"
		"{:.6f},{:.6f:mm!},{:.6f:mm!},{:.1f:m!},{:.6f},{:d},{:.6f:W/m^2!},{:.4f:K!},"
		"{:.6f:W/m^2!},{:.6f:W/m^2!},{:.6f:hPa!},{}\n",
		since_epoch(row.at),
		row.row,
		row.latitude,
		row.span,
		row.sunlight_in,
		row.sunlight_out,
		row.longwave_out,
		row.clear_sunlight_out,
		row.clear_longwave_out,
		row.surface_sunlight,
		row.surface_longwave_down,
		row.surface_longwave_up,
		row.sensible,
		row.latent,
		row.precipitation,
		row.convective_precipitation,
		row.snow,
		row.evaporation,
		sea,
		row.skin_temperature,
		row.screen_temperature,
		row.air_temperature,
		row.cloud_cover,
		row.low_cloud_cover,
		row.middle_cloud_cover,
		row.high_cloud_cover,
		row.sea_ice_cover,
		row.sea_ice,
		row.vapour,
		row.highest_convective_top,
		row.deep_convection_share,
		row.finite,
		row.sea_spreading,
		row.surface_temperature,
		row.clear_surface_longwave_down,
		row.dry_surface_longwave_down,
		row.air_vapour_pressure,
		phases
	);
}

auto gse::weather::append_row(std::string& text, const map_row& row) -> void {
	std::format_to(
		std::back_inserter(text),
		"{:.3f:s!},{},{},{:.4f:deg!},{:.4f:deg!},{:.3f:s!},{:d},{:.6f:W/m^2!},{:.6f},{:.6f:mm/day!},{:.6f:mm/day!},{:.4f:K!},{:.4f:K!},{:.6f},{:.6f},{:.4f:K!},{:d},{:.1f:m!},{:.4f:hPa!},{:.4f:K!},{:d},{:.6f:W/m^2!},{:.6f:W/m^2!},{:.6f:W/m^2!},{:.6f:W/m^2!},{:.6f:W/m^2!},{:.6f:W/m^2!},{:.6f},{:.4f:K!},"
		"{:.6f:W/m^2!},{:.6f:W/m^2!},{:.6f:hPa!},{:.4f:mm!},{:.6f:mm/day!},{:.6f:mm/day!},{:.6f},{:.6f},"
		"{:.4f:mm!},{:.6f:mm/day!},{:.6f:mm/day!},{:.6f:mm/day!},{:.6f:mm/day!}\n",
		since_epoch(row.at),
		row.row,
		row.column,
		row.latitude,
		row.longitude,
		row.span,
		row.land,
		row.sunlight_in,
		row.star_up,
		row.precipitation,
		row.evaporation,
		row.skin_temperature,
		row.screen_temperature,
		row.cloud_cover,
		row.sea_ice_cover,
		row.daily_skin_range,
		row.finite,
		row.height,
		row.surface_pressure,
		row.surface_temperature,
		row.land_ice,
		row.surface_sunlight,
		row.surface_longwave_down,
		row.surface_longwave_up,
		row.sensible,
		row.latent,
		row.ground,
		row.snow_lying,
		row.skin_over_pack,
		row.clear_surface_longwave_down,
		row.dry_surface_longwave_down,
		row.air_vapour_pressure,
		row.snow_water,
		row.snowfall,
		row.snow_lost,
		row.snow_ripe,
		row.snow_albedo,
		row.soil_water,
		row.runoff,
		row.potential_evaporation,
		row.convective_precipitation,
		row.transpiration
	);
}

auto gse::weather::append_row(std::string& text, const overturning_row& row) -> void {
	std::format_to(
		std::back_inserter(text),
		"{:.3f:s!},{},{:.4f:deg!},{},{:.6f},{:.9e},{:.9e:W!},{:.9e:W!},{:.9e:W!},{:.9e:W!},{:.6f:J/kg!},{:.6f:J/kg!}\n",
		since_epoch(row.at),
		row.row,
		row.latitude,
		row.layer,
		row.share,
		row.northward,
		row.dry_static,
		row.latent,
		row.mean_dry_static,
		row.mean_latent,
		row.zonal_dry_static,
		row.zonal_latent
	);
}

auto gse::weather::append_row(std::string& text, const budget_row& row) -> void {
	std::format_to(
		std::back_inserter(text),
		"{:.3f:s!},{:.3f:s!},{:.6f:W/m^2!},{:.6f:W/m^2!},{:.6f:W/m^2!},{:.6f:W/m^2!},{:.6f:W/m^2!},"
		"{:.6f:mm/day!},{:.6f:mm/day!},{:.6f:mm/day!},{:.9f:mm/day!},{:.12e:kg!},{:.4f:K!},"
		"{:.6f:W/m^2!},{:.6f:W/m^2!},{:.6f:W/m^2!},{:.6f:W/m^2!},{:.6f:W/m^2!},{:.6f:W/m^2!}\n",
		since_epoch(row.at),
		row.span,
		row.top_net,
		row.air_storage,
		row.ground_storage,
		row.motion_storage,
		row.residual,
		row.precipitation,
		row.evaporation,
		row.water_change,
		row.water_residual,
		row.air_water,
		row.skin_temperature,
		row.dynamics,
		row.transport,
		row.fixer,
		row.physics_motion,
		row.dissipation,
		row.coupling
	);
}

auto gse::weather::append_row(std::string& text, const heating_row& row) -> void {
	std::format_to(
		std::back_inserter(text),
		"{:.3f:s!},{},{:.4f:deg!},{},{:.6f},{:.4f:K!},",
		since_epoch(row.at),
		row.row,
		row.latitude,
		row.layer,
		row.share,
		row.temperature
	);
	for (const heating_rate_t<double> rate : row.stages) {
		std::format_to(std::back_inserter(text), "{:.6f:K/d!},", rate);
	}
	std::format_to(
		std::back_inserter(text),
		"{:.6f:K/d!},{:.6f:K/d!},{:.6f:K/d!},{:.8e},{:.6f},{:.8e},{:.8e},{:.6f},",
		row.dynamics,
		row.fixer,
		row.total,
		row.vapour,
		row.saturation_ratio,
		row.cloud_water,
		row.cloud_ice,
		row.cloud_fraction
	);
	for (const water_rate& rate : row.stage_water) {
		append_water_rate(text, rate);
	}
	append_water_rate(text, row.carried_water);
	std::format_to(std::back_inserter(text), "{:.6f:K/d!},", row.shallow_convection);
	append_water_rate(text, row.shallow_convection_water);
	std::format_to(
		std::back_inserter(text),
		"{:.6e:1/s!},{:.6e:1/s!},{:.6f},{:.6e},{:.6e},{:.6e}",
		row.stratiform_formed,
		row.convective_formed,
		row.total_water_ratio,
		row.omega,
		row.clipped_overcast,
		row.warmed_clear
	);
	append_cloud_rates(text, row.cloud);
	const longwave_depths& depths = row.depths;
	std::format_to(
		std::back_inserter(text),
		",{:.8e},{:.8e},{:.8e},{:.8e},{:.4f:um!}\n",
		depths.dry,
		depths.lines,
		depths.continuum,
		depths.cloud,
		row.ice_radius
	);
}

auto gse::weather::append_water_rate(std::string& text, const water_rate& rate) -> void {
	std::format_to(
		std::back_inserter(text),
		"{:.6e:1/s!},{:.6e:1/s!},{:.6e:1/s!},{:.6e:1/s!},",
		rate.vapour,
		rate.cloud_water,
		rate.cloud_ice,
		rate.cloud_fraction
	);
}

auto gse::weather::append_cloud_rates(std::string& text, const cloud_rates& rates) -> void {
	for (const cloud_rate& rate : rates) {
		std::format_to(
			std::back_inserter(text),
			",{:.6e:1/s!},{:.6e:1/s!}",
			rate.condensate,
			rate.fraction
		);
	}
}

auto gse::weather::append_row(std::string& text, const convection_row& row) -> void {
	std::format_to(
		std::back_inserter(text),
		"{:.3f:s!},{},{:.4f:deg!},{:.6f},{:.6f},{:.6f},{:.6f},{:.6f},{:.6f},{:.6f},{:.6f},{:.4f:J/kg!},{:.4f:J/kg!},{:.3f:hPa!},{:.3f:hPa!},{:.2f:m!},{:.2f:m!},{:.6f},{:.2f:m!},{:.2f:m!},{:.2f:m!},{:.6f}",
		since_epoch(row.at),
		row.row,
		row.latitude,
		row.no_base,
		row.no_buoyancy,
		row.shallow,
		row.shallow_flowing,
		row.deep,
		row.deep_flowing,
		row.deep_held_by_boundary,
		row.capped,
		row.deep_available,
		row.deep_boundary,
		row.deep_depth,
		row.shallow_depth,
		row.deep_test_top,
		row.deep_updraft_top,
		row.deep_tall,
		row.shallow_test_top,
		row.shallow_updraft_top,
		row.cloud_base,
		row.near_deep_threshold
	);
	for (const stop_shares* shares : { &row.deep_test_stops, &row.deep_updraft_stops, &row.shallow_test_stops, &row.shallow_updraft_stops }) {
		for (const double share : *shares) {
			std::format_to(std::back_inserter(text), ",{:.6f}", share);
		}
	}
	text += '\n';
}

auto gse::weather::append_row(std::string& text, const surface_row& row) -> void {
	std::format_to(
		std::back_inserter(text),
		"{:.3f:s!},{},{:.4f:deg!},{:.6f},{:.3f:m!},{:.6f:m/s!},{:.6f:m/s!},{:.6f:m/s!},{:.6f:m/s!},{:.6f},{:.6f},{:.6f},"
		"{:.6e:m!},{:.6e:m!},{:.6e:m!},{:.6e},{:.6e},{:.6e},{:.6e},{:.6e},{:.6e},{:.6e:m/s!},{:.6e:m/s!},"
		"{:.6f:K!},{:.8e},{:.6f:K!},{:.6f:W/m^2!},{:.6f:W/m^2!}\n",
		since_epoch(row.at),
		row.row,
		row.latitude,
		row.open_water,
		row.height,
		row.east,
		row.north,
		row.resolved,
		row.speed,
		row.calm,
		row.unstable,
		row.bulk_richardson,
		row.roughness.momentum,
		row.roughness.heat,
		row.roughness.moisture,
		row.coefficients.momentum,
		row.coefficients.heat,
		row.coefficients.moisture,
		row.neutral.momentum,
		row.neutral.heat,
		row.neutral.moisture,
		row.heat_velocity,
		row.moisture_velocity,
		row.static_gap,
		row.humidity_gap,
		row.screen_gap,
		row.sensible,
		row.latent
	);
}
