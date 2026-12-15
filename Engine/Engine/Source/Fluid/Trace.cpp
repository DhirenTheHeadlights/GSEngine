module gse.fluid:trace_impl;

import gse.config;
import gse.core;
import gse.math;
import gse.meta;
import std;

import :trace;

auto gse::fluid::neighbour_tally::operator+=(const neighbour_tally& other) -> neighbour_tally& {
	builds += other.builds;
	overflowed += other.overflowed;
	listed_peak = std::max(listed_peak, other.listed_peak);
	drift_peak = std::max(drift_peak, other.drift_peak);
	return *this;
}

auto gse::fluid::in_span(const trace_sink& sink, const std::uint64_t tick) -> bool {
	return !sink.particle_span || tick <= *sink.particle_span;
}

auto gse::fluid::write_trace_text(std::filesystem::path path, const std::string& text) -> std::expected<written_trace, std::string> {
	std::error_code ec;
	std::filesystem::create_directories(path.parent_path(), ec);
	if (ec) {
		return std::unexpected(ec.message());
	}

	std::ofstream file(path, std::ios::binary | std::ios::trunc);
	if (!file.is_open()) {
		return std::unexpected(std::string("could not open the file for writing"));
	}
	file.write(text.data(), static_cast<std::streamsize>(text.size()));
	if (!file.good()) {
		return std::unexpected(std::string("the write failed part way through"));
	}

	return written_trace{ .path = std::move(path), .hash = stable_id(text) };
}

auto gse::fluid::write_book_trace(const trace_sink& sink) -> std::expected<written_trace, std::string> {
	std::string text =
		"time_s,step_s,liquid,sources,drains,rain_mm_h,air_temperature_k,extent_m2,"
		"held_m3,emitted_m3,drained_m3,precipitated_m3,evaporated_m3,infiltrated_m3,refused_m3,overflowed_m3\n";
	for (const book_row& row : sink.books) {
		std::format_to(
			std::back_inserter(text),
			"{:.9f:s!},{:.12f:s!},{},{},{},{:.9f:mm/h!},{:.4f:K!},{:.6f:m^2!},{:.12e:m^3!},{:.12e:m^3!},{:.12e:m^3!},{:.12e:m^3!},{:.12e:m^3!},{:.12e:m^3!},{:.12e:m^3!},{:.12e:m^3!}\n",
			row.at,
			row.step,
			row.liquid.tag(),
			row.sources,
			row.drains,
			row.rain,
			row.air_temperature,
			row.extent,
			row.held,
			row.emitted,
			row.drained,
			row.precipitated,
			row.evaporated,
			row.infiltrated,
			row.refused,
			row.overflowed
		);
	}

	std::filesystem::path path = sink.stem;
	path += ".book.csv";
	return write_trace_text(std::move(path), text);
}

auto gse::fluid::write_particle_trace(const trace_sink& sink) -> std::expected<written_trace, std::string> {
	std::string text = "tick,time_s,liquid,radius_m,particles,interior,mean_density_ratio,max_density_ratio,escaped,front_m,surface_top_m,surface_relief_m,wall_surface_relief_m,penetration_m,free_level_m,free_relief_m,free_columns,foreign_close,foreign_gap_m,foreign_band_m,body_penetration_m,body_penetration_floor_m,body_penetration_side_m,body_penetration_lid_m,body_penetration_clear_m,leaving,wall_held,lid_held\n";
	for (const particle_row& row : sink.particles) {
		std::format_to(
			std::back_inserter(text),
			"{},{:.9f:s!},{},{:.6e:m!},{},{},{:.6f},{:.6f},{},{:.6e:m!},{:.6e:m!},{:.6e:m!},{:.6e:m!},{:.6e:m!},{:.6e:m!},{:.6e:m!},{},{},{},{:.6e:m!},{:.6e:m!},{:.6e:m!},{:.6e:m!},{:.6e:m!},{:.6e:m!},{},{},{}\n",
			row.tick,
			row.at,
			row.liquid.tag(),
			row.radius,
			row.particles,
			row.interior,
			row.mean_density_ratio,
			row.max_density_ratio,
			row.escaped,
			row.front,
			row.surface_top,
			row.surface_relief,
			row.wall_surface_relief,
			row.penetration,
			row.free_level,
			row.free_relief,
			row.free_columns,
			row.foreign_close,
			row.foreign_gap ? std::format("{:.6e:m!}", *row.foreign_gap) : std::string{},
			row.foreign_band,
			row.body_penetration,
			row.body_penetration_floor,
			row.body_penetration_side,
			row.body_penetration_lid,
			row.body_penetration_clear,
			row.leaving,
			row.wall_held,
			row.lid_held
		);
	}

	std::filesystem::path path = sink.stem;
	path += ".particles.csv";
	return write_trace_text(std::move(path), text);
}

auto gse::fluid::write_body_trace(const trace_sink& sink) -> std::expected<written_trace, std::string> {
	std::string text =
		"tick,time_s,body,center_x_m,center_y_m,center_z_m,orientation_w,orientation_x,orientation_y,orientation_z,"
		"velocity_x_m_s,velocity_y_m_s,velocity_z_m_s,impulse_x_n_s,impulse_y_n_s,impulse_z_n_s,"
		"angular_impulse_x_n_m_s,angular_impulse_y_n_m_s,angular_impulse_z_n_m_s\n";
	for (const body_row& row : sink.bodies) {
		std::format_to(
			std::back_inserter(text),
			"{},{:.9f:s!},{},{:.9e:m!},{:.9e:m!},{:.9e:m!},{:.9e},{:.9e},{:.9e},{:.9e},{:.9e:m/s!},{:.9e:m/s!},{:.9e:m/s!},{:.9e},{:.9e},{:.9e},{:.9e},{:.9e},{:.9e}\n",
			row.tick,
			row.at,
			row.owner.tag(),
			row.center.x(),
			row.center.y(),
			row.center.z(),
			row.orientation.s(),
			row.orientation.x(),
			row.orientation.y(),
			row.orientation.z(),
			row.linear_velocity.x(),
			row.linear_velocity.y(),
			row.linear_velocity.z(),
			row.linear_impulse.x().as<newton_seconds>(),
			row.linear_impulse.y().as<newton_seconds>(),
			row.linear_impulse.z().as<newton_seconds>(),
			row.angular_impulse.x().as<newton_meter_seconds>(),
			row.angular_impulse.y().as<newton_meter_seconds>(),
			row.angular_impulse.z().as<newton_meter_seconds>()
		);
	}

	std::filesystem::path path = sink.stem;
	path += ".bodies.csv";
	return write_trace_text(std::move(path), text);
}

auto gse::fluid::write_heightfield_trace(const trace_sink& sink) -> std::expected<written_trace, std::string> {
	std::string text = "tick,time_s,liquid,volume_units,inflow_units,outflow_units,volume_m3,inflow_m3,outflow_m3,courant,negative_cells,wet_cells,crossed_cells,orphan_cells,precipitated_units,snowfall_units,evaporated_units,infiltrated_units,ice_units,snow_units,open_cells,forced_rain,forced_snow,forced_melt,forced_evaporation,forced_freeze,refused_units,overflowed_units\n";
	for (const heightfield_row& row : sink.heightfield) {
		std::format_to(
			std::back_inserter(text),
			"{},{:.9f:s!},{},{},{},{},{:.12e:m^3!},{:.12e:m^3!},{:.12e:m^3!},{:.6f},{},{},{},{},{},{},{},{},{},{},{},{},{},{},{},{},{},{}\n",
			row.tick,
			row.at,
			row.liquid.tag(),
			row.volume_units,
			row.inflow_units,
			row.outflow_units,
			row.volume,
			row.inflow,
			row.outflow,
			row.courant,
			row.negative,
			row.wet_cells,
			row.crossed,
			row.orphans,
			row.precipitated_units,
			row.snowfall_units,
			row.evaporated_units,
			row.infiltrated_units,
			row.ice_units,
			row.snow_units,
			row.open_cells,
			row.forced_rain,
			row.forced_snow,
			row.forced_melt,
			row.forced_evaporation,
			row.forced_freeze,
			row.refused_units,
			row.overflowed_units
		);
	}

	std::filesystem::path path = sink.stem;
	path += ".heightfield.csv";
	return write_trace_text(std::move(path), text);
}

auto gse::fluid::write_profile_trace(const trace_sink& sink) -> std::expected<written_trace, std::string> {
	std::string text = "tick,time_s,index,x_m,bed_m,depth_m,discharge_m2_s\n";
	for (const profile_row& row : sink.profiles) {
		std::format_to(
			std::back_inserter(text),
			"{},{:.9f:s!},{},{:.6f:m!},{:.9e:m!},{:.9e:m!},{:.9e:m^2!}\n",
			row.tick,
			row.at,
			row.index,
			row.x,
			row.bed,
			row.depth,
			row.discharge * seconds(1.0)
		);
	}

	std::filesystem::path path = sink.stem;
	path += ".profile.csv";
	return write_trace_text(std::move(path), text);
}

auto gse::fluid::write_exchange_trace(const trace_sink& sink) -> std::expected<written_trace, std::string> {
	std::string text = "tick,time_s,liquid,heightfield_units,particles,particle_units,inflow_units,outflow_units,emitted,absorbed,active,peak_body_speed_m_s,mean_particle_speed_m_s,foreign_absorbed,deposit_relief_m,deposit_clear_relief_m,deposit_level_m,deposit_band_cells,deposit_region_mean_m,deposit_band_mean_m,spilled,overflowed_units,nonfinite\n";
	for (const exchange_row& row : sink.exchange) {
		const auto basin = std::ranges::find_if(
			sink.heightfield,
			[&](const heightfield_row& candidate) {
				return candidate.tick == row.tick && candidate.liquid == row.liquid;
			}
		);
		if (basin == sink.heightfield.end()) {
			continue;
		}
		std::format_to(
			std::back_inserter(text),
			"{},{:.9f:s!},{},{},{},{},{},{},{},{},{},{:.6f:m/s!},{:.3f:m/s!},{},{:.9e:m!},{:.9e:m!},{:.9e:m!},{},{:.9e:m!},{:.9e:m!},{},{},{}\n",
			row.tick,
			row.at,
			row.liquid.tag(),
			basin->volume_units,
			row.particles,
			static_cast<std::int64_t>(row.particles) * row.quantum,
			basin->inflow_units,
			basin->outflow_units,
			row.emitted,
			row.absorbed,
			row.active ? 1 : 0,
			row.peak_speed,
			row.mean_speed,
			row.foreign,
			row.deposit_relief,
			row.deposit_clear_relief,
			row.deposit_level,
			row.deposit_band_cells,
			row.deposit_region_mean,
			row.deposit_band_mean,
			row.spilled,
			row.overflowed_units,
			row.nonfinite
		);
	}

	std::filesystem::path path = sink.stem;
	path += ".exchange.csv";
	return write_trace_text(std::move(path), text);
}

auto gse::fluid::write_border_trace(const trace_sink& sink) -> std::expected<written_trace, std::string> {
	std::string text = "tick,time_s,liquid,crossed_in,crossed_out,pairs,skipped,inside_m,outside_m,worst_gap_m,rim_top_m,inner_top_m,followed_in,followed_out,region_gap_m,corner_top_m\n";
	for (const border_row& row : sink.borders) {
		std::format_to(
			std::back_inserter(text),
			"{},{:.9f:s!},{},{},{},{},{},{:.9e:m!},{:.9e:m!},{:.9e:m!},{:.9e:m!},{:.9e:m!},{},{},{:.9e:m!},{:.9e:m!}\n",
			row.tick,
			row.at,
			row.liquid.tag(),
			row.crossed_in,
			row.crossed_out,
			row.pairs,
			row.skipped,
			row.inside,
			row.outside,
			row.worst_gap,
			row.rim_top,
			row.inner_top,
			row.followed_in,
			row.followed_out,
			row.region_gap,
			row.corner_top
		);
	}

	std::filesystem::path path = sink.stem;
	path += ".border.csv";
	return write_trace_text(std::move(path), text);
}

auto gse::fluid::write_immersion_trace(const trace_sink& sink) -> std::expected<written_trace, std::string> {
	std::string text =
		"tick,time_s,body,liquid,sampled_tick,depth_m,surface_m,bottom_m,submerged,flow_x_m_s,flow_z_m_s,"
		"center_x_m,center_y_m,center_z_m,velocity_x_m_s,velocity_y_m_s,velocity_z_m_s,"
		"buoyancy_n,drag_x_n,drag_y_n,drag_z_n,displaced_m3,footprint_m2,swimming,lead_n,lifted_m3,plan_m2,footprint_inside\n";
	for (const immersion_row& row : sink.immersions) {
		std::format_to(
			std::back_inserter(text),
			"{},{:.9f:s!},{},{},{},{:.6e:m!},{:.6e:m!},{:.6e:m!},{:.6f},{:.6e:m/s!},{:.6e:m/s!},{:.6e:m!},{:.6e:m!},{:.6e:m!},{:.6e:m/s!},{:.6e:m/s!},{:.6e:m/s!},{:.6e},{:.6e},{:.6e},{:.6e},{:.6e:m^3!},{:.6e:m^2!},{},{:.6e:N!},{:.6e:m^3!},{:.6e:m^2!},{}\n",
			row.tick,
			row.at,
			row.owner.tag(),
			row.liquid.exists() ? row.liquid.tag() : std::string_view("none"),
			row.sampled_tick,
			row.depth,
			row.surface,
			row.bottom,
			row.submerged,
			row.flow.x(),
			row.flow.z(),
			row.center.x(),
			row.center.y(),
			row.center.z(),
			row.body_velocity.x(),
			row.body_velocity.y(),
			row.body_velocity.z(),
			row.buoyancy.y().as<newtons>(),
			row.drag.x().as<newtons>(),
			row.drag.y().as<newtons>(),
			row.drag.z().as<newtons>(),
			row.displaced,
			row.footprint,
			row.swimming ? 1 : 0,
			row.lead,
			row.lifted,
			row.plan,
			row.footprint_inside ? 1 : 0
		);
	}

	std::filesystem::path path = sink.stem;
	path += ".immersion.csv";
	return write_trace_text(std::move(path), text);
}

auto gse::fluid::write_precipitation_trace(const trace_sink& sink) -> std::expected<written_trace, std::string> {
	std::string text = "frame,rain_m_s,snow_m_s,requested,drawn,splashes,sheltered,drift_x_m_s,drift_z_m_s,wind_x_m_s,wind_z_m_s\n";
	for (const precipitation_row& row : sink.precipitation) {
		std::format_to(
			std::back_inserter(text),
			"{},{:.6e:m/s!},{:.6e:m/s!},{},{},{},{},{:.6e:m/s!},{:.6e:m/s!},{:.6e:m/s!},{:.6e:m/s!}\n",
			row.frame,
			row.rain,
			row.snow,
			row.requested,
			row.drawn,
			row.splashes,
			row.sheltered,
			row.drift.x(),
			row.drift.y(),
			row.wind.x(),
			row.wind.y()
		);
	}

	std::filesystem::path path = sink.stem;
	path += ".precipitation.csv";
	return write_trace_text(std::move(path), text);
}

auto gse::fluid::write_step_trace(const trace_sink& sink) -> std::expected<written_trace, std::string> {
	std::string text = "first_tick,ticks,update_allocations,frame_allocations,record_allocations,late_rows,list_builds,overflowed,listed_peak,drift_peak_m\n";
	for (const step_row& row : sink.steps) {
		std::format_to(
			std::back_inserter(text),
			"{},{},{},{},{},{},{},{},{},{:.6e:m!}\n",
			row.first_tick,
			row.ticks,
			row.update_allocations,
			row.frame_allocations,
			row.record_allocations,
			row.late_rows,
			row.neighbours.builds,
			row.neighbours.overflowed,
			row.neighbours.listed_peak,
			row.neighbours.drift_peak
		);
	}

	std::filesystem::path path = sink.stem;
	path += ".steps.csv";
	return write_trace_text(std::move(path), text);
}

auto gse::fluid::write_decision_trace(const trace_sink& sink) -> std::expected<written_trace, std::string> {
	std::string text = "tick,kind,body,slot,role,adopt,read_tick,newest_tick\n";
	for (const decision_row& row : sink.decisions) {
		std::format_to(
			std::back_inserter(text),
			"{},{},{},{},{},{},{},{}\n",
			row.tick,
			row.kind,
			row.owner.exists() ? row.owner.tag() : std::string_view("none"),
			row.slot,
			row.role,
			row.adopt ? 1 : 0,
			row.read_tick,
			row.newest_tick
		);
	}

	std::filesystem::path path = sink.stem;
	path += ".decisions.csv";
	return write_trace_text(std::move(path), text);
}

auto gse::fluid::write_run_trace(const trace_sink& sink) -> std::expected<written_trace, std::string> {
	const std::filesystem::path& executable = config::executable_file();
	std::error_code ec;
	const std::uintmax_t bytes = std::filesystem::file_size(executable, ec);
	if (ec) {
		return std::unexpected(
			std::format(
				"could not read the size of {}: {}",
				executable.generic_display_string(),
				ec.message()
			)
		);
	}
	const std::filesystem::file_time_type written = std::filesystem::last_write_time(
		executable,
		ec
	);
	if (ec) {
		return std::unexpected(
			std::format(
				"could not read the write time of {}: {}",
				executable.generic_display_string(),
				ec.message()
			)
		);
	}

	const std::string text = std::format(
		"key,value\nexecutable,{}\nexecutable_bytes,{}\nexecutable_written,{}\nresource_root,{}\n",
		executable.generic_display_string(),
		bytes,
		written,
		config::root_dir().generic_display_string()
	);

	std::filesystem::path path = sink.stem;
	path += ".run.csv";
	return write_trace_text(std::move(path), text);
}
