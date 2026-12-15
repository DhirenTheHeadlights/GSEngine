module gse.weather;

import gse.assert;
import gse.assets;
import gse.concurrency;
import gse.core;
import gse.diag;
import gse.ecs;
import gse.graphics;
import gse.log;
import gse.math;
import gse.time;
import std;

auto gse::weather::column_step_of(const column_resolution resolution) -> time_t<double, seconds> {
	if (resolution == column_resolution::global) {
		return dynamics_constants{}.step;
	}
	return minutes(10.0);
}

auto gse::weather::column_levels_of(const column_resolution resolution, const model_constants& constants) -> sigma_levels {
	if (resolution == column_resolution::global) {
		const dynamics_constants global{};
		return make_sigma_levels(global.layers, global.level_stretch);
	}
	return make_sigma_levels(local_column_layers, constants.grid_stretch);
}

auto gse::weather::place_simulation(const data& d, const id owner, const planet_component& placed, const shared_view<asset::data> assets_s) -> simulation {
	const time_t<double, seconds> shortest_interval = seconds(1.0);
	const time_t<double, seconds> interval = std::max(d.trace.interval, shortest_interval);

	log::println(
		log::category::general,
		"weather: the planet {} is placed at {:.3f:s} after its epoch",
		placed.description,
		d.start
	);
	return {
		.owner = owner,
		.description = asset::try_get<planet>(assets_s, placed.description),
		.now = quantity_cast<instant>(d.start),
		.next_sample = first_sample(d.start, interval),
		.sample_interval = quantity_cast<instant>(interval),
		.opening = d.start,
	};
}

auto gse::weather::report_unusable(simulation& sim, const std::string_view statement) -> void {
	if (sim.reported_unusable) {
		return;
	}
	sim.reported_unusable = true;
	log::println(
		log::level::error,
		log::category::general,
		"weather: the planet on entity {} {}",
		sim.owner,
		statement
	);
}

auto gse::weather::record_samples(trace_sink& sink, simulation& sim, const planetary_system& system, const read<site_component>& sites) -> void {
	for (; sim.next_sample <= sim.now; sim.next_sample += sim.sample_interval) {
		const time_t<double> at = since_epoch(sim.next_sample);
		const auto sights = star_sights(system, at);
		for (std::size_t index = 0; index < sites.size(); ++index) {
			const site_location& location = sites[index].location;
			const local_frame frame = local_frame_of(system.rotation, location, at);
			for (std::uint32_t star = 0; const star_sight& sight : sights) {
				const sky_position sky = sky_position_in(frame, sight.toward);
				sink.stars.push_back({
					.at = sim.next_sample,
					.site = sites.owner_id_at(index),
					.location = location,
					.star = star,
					.sky = sky,
					.distance = sight.distance,
					.normal_irradiance = sight.normal_irradiance,
					.horizontal_irradiance = horizontal_irradiance(
						sight.normal_irradiance,
						sky.elevation
					),
				});
				++star;
			}
		}
	}
}

auto gse::weather::record_longwave_probe(trace_sink& sink, const planetary_system& system) -> void {
	const model_constants constants{};
	const column_world world = column_world_of(system);
	const std::array grids{
		longwave_probe_grid{
			.name = "global",
			.levels = column_levels_of(column_resolution::global, constants),
		},
		longwave_probe_grid{
			.name = "local",
			.levels = column_levels_of(column_resolution::local, constants),
		},
		longwave_probe_grid{
			.name = "fine",
			.levels = make_sigma_levels(longwave_probe_fine_layers, 1.0),
		},
	};
	for (const longwave_probe_result& result : probe_longwave(world, grids)) {
		const std::size_t layers = result.air.temperature.size();
		sink.longwave.push_back({
			.profile = result.profile,
			.grid = result.grid,
			.absorbers = result.absorbers,
			.bins = result.bins,
			.layers = layers,
			.surface_pressure = result.air.surface_pressure,
			.skin = result.skin,
			.gravity = world.gravity,
			.vapour_share = vapour_share(world.air),
			.carbon_dioxide_share = constants.radiation.longwave.carbon_dioxide_share * world.air.greenhouse,
			.greenhouse = world.air.greenhouse,
			.outgoing = result.outgoing,
			.surface_down = result.surface_down,
		});
		if (result.absorbers != longwave_absorbers::all || result.bins != constants.radiation.longwave.bins) {
			continue;
		}
		for (std::size_t layer = 0; layer < layers; ++layer) {
			sink.longwave_layers.push_back({
				.profile = result.profile,
				.grid = result.grid,
				.layer = layer,
				.bottom = edge_pressure(result.air, layer),
				.top = edge_pressure(result.air, layer + 1),
				.temperature = result.air.temperature[layer],
				.specific_humidity = result.air.vapour[layer],
			});
		}
	}
	for (const shortwave_probe_result& result : probe_shortwave(world, grids)) {
		sink.shortwave.push_back({
			.profile = result.profile,
			.grid = result.grid,
			.cosine = result.cosine,
			.albedo = result.albedo,
			.normal_irradiance = result.normal_irradiance,
			.reflected = result.clear.reflected,
			.surface_down = result.clear.surface_down,
		});
		if (result.cosine != shortwave_probe_cosines.front()) {
			continue;
		}
		const bool lit_by_ozone = !result.ozone_above.empty();
		const bool hazed = !result.aerosol_depth.empty();
		for (std::size_t layer = 0; layer < result.mass.size(); ++layer) {
			sink.shortwave_layers.push_back({
				.profile = result.profile,
				.grid = result.grid,
				.layer = layer,
				.mass = result.mass[layer],
				.specific_humidity = result.air.vapour[layer],
				.ozone_above_bottom = lit_by_ozone ? result.ozone_above[layer] : length_t<double>{},
				.ozone_above_top = lit_by_ozone ? result.ozone_above[layer + 1] : length_t<double>{},
				.aerosol_depth = hazed ? result.aerosol_depth[layer] : 0.0,
			});
		}
	}
}

auto gse::weather::leading_star(const planetary_system& system, const site_location& site, const time_t<double> at) -> sky_position {
	const local_frame frame = local_frame_of(system.rotation, site, at);

	std::inplace_vector<seen_star, star_capacity> seen;
	for (const star_sight& sight : star_sights(system, at)) {
		seen.push_back({
			.sky = sky_position_in(frame, sight.toward),
			.normal_irradiance = sight.normal_irradiance,
		});
	}

	const auto dimmer = [](const seen_star& lhs, const seen_star& rhs) {
		const bool lhs_up = lhs.sky.elevation > angle_t<double>{};
		const bool rhs_up = rhs.sky.elevation > angle_t<double>{};
		return lhs_up != rhs_up ? rhs_up : lhs.normal_irradiance < rhs.normal_irradiance;
	};
	return std::ranges::max_element(seen, dimmer)->sky;
}

auto gse::weather::raise_column(const large_scale_state& start, const sigma_levels& levels, const site_surface surface, const column_world& world, const model_constants& constants) -> column {
	column raised = make_column(levels, constants);
	if (surface == site_surface::sea) {
		raised.base.ground = open_water_ground{ .depth = world.ocean.surface_layer_depth };
	}
	rest_column(raised, start);
	open_interval(raised, world, constants);
	return raised;
}

auto gse::weather::advance_columns(data& d, simulation& sim, const planetary_system& system, const read<site_component>& sites, const instant advanced) -> void {
	const model_constants constants{};
	const large_scale_state& start = d.harness->start;
	const column_world world = column_world_of(system);
	const time_t<double> step = column_step_of(d.harness->resolution);
	const instant whole_step = quantity_cast<instant>(step);
	const angular_velocity_t<double> turning = rotation_rate(system.rotation);
	const std::int64_t allowed = std::max(
		catch_up_pace * static_cast<std::int64_t>(
			std::ceil(quantity_cast<time_t<double>>(advanced) / step)
		),
		std::int64_t{ 1 }
	);

	const profile_settings& profiling = d.trace.profile;
	if (!sim.columns) {
		const instant first_step = first_sample(sim.opening, step);
		sim.columns = column_run{
			.stepped_to = first_step,
			.next_sample = first_sample_after(
				first_step,
				quantity_cast<time_t<double>>(sim.sample_interval)
			),
			.next_profile = profiling.interval > seconds(0.0) ? std::optional(first_sample(profiling.from, profiling.interval)) : std::nullopt,
		};
	}
	column_run& run = *sim.columns;

	for (std::int64_t taken = 0; taken < allowed && run.stepped_to + whole_step <= sim.now; ++taken) {
		watchdog::heartbeat();
		const instant reached = run.stepped_to + whole_step;
		const bool sampled = reached >= run.next_sample;
		const bool profiled = sampled && run.next_profile && reached >= *run.next_profile;
		const time_t<double> from = since_epoch(run.stepped_to);
		const auto sights = star_sights(system, from + step * 0.5);

		for (std::size_t index = 0; index < sites.size(); ++index) {
			const id site = sites.owner_id_at(index);
			if (std::ranges::contains(run.halted, site)) {
				continue;
			}
			const site_location& location = sites[index].location;
			column* standing = run.columns.try_get(site);
			if (standing == nullptr) {
				standing = run.columns.add(
					site,
					raise_column(
						start,
						column_levels_of(d.harness->resolution, constants),
						sites[index].surface,
						world,
						constants
					)
				);
			}

			steer_wind(*standing, start, turning * sin(location.latitude), constants, step);
			step_column(
				*standing,
				world,
				starlight_at(system, sights, location, from, step),
				constants,
				from,
				step
			);
			if (const temperature_t<double> skin = radiating_skin(standing->base, constants); skin > harness_skin_limit) {
				run.halted.push_back(site);
				log::println(
					log::category::general,
					"weather: the column harness halts the site on entity {} at {:.3f:s} after its epoch (day {:.2f:d}): its skin reached {:.2f:K}, over the harness limit of {:.2f:K}; a closed column cannot export heat",
					site,
					since_epoch(reached),
					since_epoch(reached),
					skin,
					harness_skin_limit
				);
				continue;
			}
			if (!sampled) {
				continue;
			}
			if (d.sink) {
				d.sink->columns.push_back(row_of(*standing, world, constants, reached, site));
				if (profiled) {
					add_profile_rows(
						d.sink->profiles,
						*standing,
						world,
						constants,
						reached,
						site,
						step
					);
				}
			}
			open_interval(*standing, world, constants);
		}

		while (run.next_sample <= reached) {
			run.next_sample += sim.sample_interval;
		}
		if (profiled) {
			run.next_profile = first_sample_after(reached, profiling.interval);
		}
		run.stepped_to = reached;
	}
}

auto gse::weather::start_global(const row_schedule schedule, const benchmark& test, const planetary_system& system, const instant opening, const instant sample_interval, const std::optional<dynamics_window> recording) -> std::unique_ptr<global_slice> {
	global_model model = make_global_model(
		dynamics_constants{},
		benchmark_world(test, global_world_of(system))
	);
	global_forcing forcing = start_benchmark(test, model, system, schedule);
	return open_slice(
		schedule,
		std::move(model),
		std::move(forcing),
		opening,
		sample_interval,
		recording
	);
}

auto gse::weather::continue_global(const row_schedule schedule, const climate::baked& stored, const planetary_system& system, const time_t<double> start, const instant sample_interval, const std::optional<dynamics_window> recording) -> std::unique_ptr<global_slice> {
	global_model model = make_global_model(dynamics_constants{}, global_world_of(system));
	model.state = stored.state.air;
	global_forcing forcing = moist_physics_of(
		system,
		model,
		water_shares_of(stored.state.water),
		stored.state.ground,
		sea_motion::spreading
	);
	const instant opening = continued_at(stored.state.at, system, start);
	log::println(
		log::category::general,
		"weather: the global model continues the climate settled at {:.0f:s} after its epoch from {:.3f:s}, a whole number of planet years away",
		since_epoch(stored.state.at),
		since_epoch(opening)
	);
	return open_slice(
		schedule,
		std::move(model),
		std::move(forcing),
		opening,
		sample_interval,
		recording
	);
}

auto gse::weather::open_slice(const row_schedule schedule, global_model model, global_forcing forcing, const instant opening, const instant sample_interval, const std::optional<dynamics_window> recording) -> std::unique_ptr<global_slice> {
	log::println(
		log::category::general,
		"weather: the global model steps its rows with Weather.global_schedule={} on {} threads",
		schedule,
		row_threads(schedule)
	);
	auto slice = std::make_unique<global_slice>();
	slice->model = std::move(model);
	slice->forcing = std::move(forcing);
	slice->schedule = schedule;
	slice->stepped_to = opening;
	slice->promised_to = opening;
	slice->next_sample = first_sample(
		since_epoch(opening),
		quantity_cast<time_t<double>>(sample_interval)
	);
	slice->next_climate = first_sample(since_epoch(opening), climate_interval());
	if (const moist_physics* physics = std::get_if<moist_physics>(&slice->forcing)) {
		slice->next_map = first_sample_after(opening, map_interval(physics->system));
	}
	slice->recording = recording;
	return slice;
}

auto gse::weather::dynamics_window_of(const data& d) -> std::optional<dynamics_window> {
	const dynamics_trace_settings& recorded = d.trace.dynamics;
	if (!d.sink || recorded.span <= seconds(0.0)) {
		return std::nullopt;
	}
	return dynamics_window{
		.from = quantity_cast<instant>(recorded.from),
		.until = quantity_cast<instant>(recorded.from + recorded.span),
		.poleward_of = recorded.poleward_of,
	};
}

auto gse::weather::watch_physics(const data& d, global_slice& slice) -> void {
	moist_physics* physics = std::get_if<moist_physics>(&slice.forcing);
	if (!d.sink || physics == nullptr) {
		return;
	}
	if (d.trace.heating) {
		record_heating(*physics, slice.model, heating_close::with_climate);
	}
	const cloud_cell_trace_settings& cell = d.trace.cloud_cell;
	if (cell.span > seconds(0.0)) {
		watch_cloud_cell(
			*physics,
			slice.model,
			{ .latitude = cell.latitude, .longitude = cell.longitude },
			cell.up_to_share,
			cell.from,
			cell.from + cell.span
		);
		const cloud_cell_watch& watched = *physics->cell;
		log::println(
			log::category::general,
			"weather: the cloud cell trace records row {} column {} ({:.3f:deg}, {:.3f:deg}), its ground and its lowest {} layers, from {:.0f:s} to {:.0f:s}",
			watched.row,
			watched.column,
			slice.model.grid.cell_latitude[watched.row],
			cell_longitude(slice.model.grid, watched.column),
			watched.layers,
			watched.from,
			watched.until
		);
	}
}

auto gse::weather::run_global_slice(global_slice& slice, const std::int64_t steps, const std::optional<instant> sample_interval) -> void {
	const dynamics_constants constants{};
	const instant whole_step = quantity_cast<instant>(constants.step);
	const instant climate_step = quantity_cast<instant>(climate_interval());
	for (std::int64_t taken = 0;; ++taken) {
		if (slice.next_climate <= slice.stepped_to) {
			if (moist_physics* physics = std::get_if<moist_physics>(&slice.forcing)) {
				close_climate(*physics, slice.model, slice.stepped_to, slice.climate);
			}
			while (slice.next_climate <= slice.stepped_to) {
				slice.next_climate += climate_step;
			}
		}
		if (moist_physics* physics = std::get_if<moist_physics>(&slice.forcing); physics && slice.next_map <= slice.stepped_to) {
			close_map(*physics, slice.model, slice.stepped_to, slice.climate);
			slice.next_map = first_sample_after(slice.stepped_to, map_interval(physics->system));
		}
		if (sample_interval && slice.next_sample <= slice.stepped_to) {
			add_zonal_rows(slice.zonal, slice.model, slice.stepped_to);
			slice.globe.push_back(globe_row_of(slice.model, slice.stepped_to));
			log::println(
				log::category::general,
				"weather: the global model reached {:.3f:s} after its epoch",
				since_epoch(slice.stepped_to)
			);
			while (slice.next_sample <= slice.stepped_to) {
				slice.next_sample += *sample_interval;
			}
		}
		if (taken == steps) {
			return;
		}
		watchdog::heartbeat();
		step_dynamics(slice.model, constants, slice.schedule);
		force_benchmark(
			slice.forcing,
			slice.model,
			since_epoch(slice.stepped_to),
			constants.step,
			slice.schedule
		);
		slice.stepped_to += whole_step;
		if (slice.recording && slice.recording->from <= slice.stepped_to && slice.stepped_to < slice.recording->until) {
			add_dynamics_rows(
				slice.dynamics,
				slice.model,
				constants,
				slice.stepped_to,
				slice.recording->poleward_of
			);
		}
	}
}

auto gse::weather::collect_global(std::optional<trace_sink>& sink, global_slice& slice) -> void {
	if (sink) {
		sink->zonal.append_range(slice.zonal);
		sink->globe.append_range(slice.globe);
		sink->climate.rows.append_range(slice.climate.rows);
		sink->climate.map.append_range(slice.climate.map);
		sink->climate.overturning.append_range(slice.climate.overturning);
		sink->climate.budgets.append_range(slice.climate.budgets);
		sink->climate.heating.append_range(slice.climate.heating);
		sink->climate.convection.append_range(slice.climate.convection);
		sink->climate.surface.append_range(slice.climate.surface);
		sink->climate.cells.append_range(slice.climate.cells);
		sink->climate.grounds.append_range(slice.climate.grounds);
		sink->climate.land_sea.append_range(slice.climate.land_sea);
		sink->climate.diurnal.append_range(slice.climate.diurnal);
		sink->dynamics.winds.append_range(slice.dynamics.winds);
		sink->dynamics.heats.append_range(slice.dynamics.heats);
	}
	slice.zonal.clear();
	slice.globe.clear();
	slice.climate = {};
	slice.dynamics.winds.clear();
	slice.dynamics.heats.clear();
}

auto gse::weather::finish_global(std::optional<trace_sink>& sink, global_slice& slice, const instant now, const instant sample_interval) -> void {
	const instant whole_step = quantity_cast<instant>(dynamics_constants{}.step);
	slice.stepping.wait();
	const std::int64_t due = (now - slice.promised_to) / whole_step;
	slice.promised_to += whole_step * due;
	run_global_slice(slice, due, sample_interval);
	collect_global(sink, slice);
}

auto gse::weather::refuse_scene(const simulation& sim, const std::string_view statement) -> void {
	log::println(
		log::level::error,
		log::category::general,
		"weather: the planet on entity {} {}",
		sim.owner,
		statement
	);
	log::flush();
	fatal_exit(1);
}

auto gse::weather::settled_climate(const simulation& sim, const planet& description, const shared_view<asset::data> assets_s, const bool accepts_stale) -> std::shared_ptr<const climate> {
	const resource::handle<climate> stored = asset::try_get<climate>(
		assets_s,
		climate_id_of(description)
	);
	if (!stored.valid()) {
		if (!stored.id().exists()) {
			refuse_scene(
				sim,
				std::format(
					"stops the scene because its climate has not been baked; run the game with --engine-bake-climate {} to bake it",
					description.id().tag()
				)
			);
		}
		if (stored.state() == resource::state::failed) {
			refuse_scene(
				sim,
				std::format(
					"stops the scene because its climate {} could not be read; run the game with --engine-bake-climate {} to bake it again",
					stored.id().tag(),
					description.id().tag()
				)
			);
		}
		return nullptr;
	}

	std::shared_ptr<const climate> resolved = stored.resolve();
	const climate::baked& baked = resolved->stored();
	if (!climate_is_current(baked, description.system())) {
		if (!accepts_stale) {
			refuse_scene(
				sim,
				std::format(
					"stops the scene because its climate {} is stale: it was baked from description {:#018x} by model {:#018x}, and this build reads description {:#018x} from the planet and is model {:#018x}; run the game with --engine-bake-climate {} to bake it again",
					stored.id().tag(),
					baked.description,
					baked.model,
					description_fingerprint(description.system()),
					model_fingerprint(),
					description.id().tag()
				)
			);
		}
		log::println(
			log::level::warning,
			log::category::general,
			"weather: the planet on entity {} continues its stale climate {}, baked from description {:#018x} by model {:#018x}, under description {:#018x} and model {:#018x}, because a scenario asked to continue a stored state",
			sim.owner,
			stored.id().tag(),
			baked.description,
			baked.model,
			description_fingerprint(description.system()),
			model_fingerprint()
		);
	}
	return resolved;
}

auto gse::weather::advance_global(data& d, simulation& sim, const instant advanced) -> void {
	const dynamics_constants constants{};
	global_slice& slice = *sim.global;
	const instant whole_step = quantity_cast<instant>(constants.step);
	if (slice.promised_to + whole_step > sim.now) {
		return;
	}

	slice.stepping.wait();
	collect_global(d.sink, slice);

	const std::int64_t due = (sim.now - slice.promised_to) / whole_step;
	const std::int64_t allowed = static_cast<std::int64_t>(std::ceil(quantity_cast<time_t<double>>(advanced) / constants.step)) + global_catch_up_steps;
	const std::int64_t steps = std::min(due, allowed);
	const std::optional<instant> interval = d.sink ? std::optional(sim.sample_interval) : std::nullopt;
	slice.promised_to += whole_step * steps;
	slice.stepping.post(
		[&slice, steps, interval] {
			run_global_slice(slice, steps, interval);
		},
		trace_id<"weather::global_steps">()
	);
}

auto gse::weather::run(data& d, const shared_view<asset::data> assets_s, const channel_read<trace_sink_request, column_harness_request, global_harness_request, stale_climate_request, longwave_probe_request> requests_in, const channel_write<renderer::atmosphere::sun_request> sun_out, write<planet_component> planets, read<site_component> sites) -> async::task<> {
	for (const auto& request : requests_in.of<trace_sink_request>()) {
		d.sink = make_trace_sink(request.stem);
	}
	for (const auto& request : requests_in.of<column_harness_request>()) {
		if (describes_a_profile(request.start)) {
			d.harness = request;
		}
		else {
			log::println(
				log::level::error,
				log::category::general,
				"weather: a column harness was refused because its starting state needs a positive surface pressure and at least two levels ordered from the surface upward"
			);
		}
	}
	for (const auto& request : requests_in.of<global_harness_request>()) {
		d.global_harness = request.test;
	}
	if (!requests_in.of<stale_climate_request>().empty()) {
		d.continues_stale_climate = true;
	}
	if (!requests_in.of<longwave_probe_request>().empty()) {
		d.longwave_probe_owed = true;
	}

	const bool replaced = !planets.drain(component_event::added).empty();
	if (planets.empty()) {
		d.running.reset();
		return {};
	}

	const id owner = planets.owner_id_at(0);
	const planet_component& placed = planets[0];
	if (replaced || !d.running || !(d.running->owner == owner)) {
		d.running = place_simulation(d, owner, placed, assets_s);
	}

	simulation& sim = *d.running;
	const instant advanced = simulated_step(std::clamp(d.time_scale, 0.0, fastest_time_scale)) * system_clock::fixed_steps_this_frame();
	sim.now += advanced;

	if (!sim.description.valid()) {
		if (!sim.description.id().exists()) {
			report_unusable(
				sim,
				"is not simulated because its description names no planet asset in a Planets resource folder"
			);
		}
		else if (sim.description.state() == resource::state::failed) {
			report_unusable(
				sim,
				"is not simulated because its description failed to load; run the game with --engine-bake-assets to bake it"
			);
		}
		return {};
	}

	const std::shared_ptr<const planet> description = sim.description.resolve();
	const planetary_system& system = description->system();
	if (d.sink) {
		record_samples(*d.sink, sim, system, sites);
	}
	if (d.longwave_probe_owed) {
		d.longwave_probe_owed = false;
		if (d.sink) {
			record_longwave_probe(*d.sink, system);
		}
		else {
			log::println(
				log::level::error,
				log::category::general,
				"weather: the longwave probe was asked for with no trace sink to write it to; pin Weather.trace in the scenario"
			);
		}
	}
	if (d.harness) {
		advance_columns(d, sim, system, sites, advanced);
	}
	if (d.global_harness) {
		if (!sim.global) {
			sim.global = start_global(
				d.global_schedule,
				*d.global_harness,
				system,
				first_sample(sim.opening, dynamics_constants{}.step),
				sim.sample_interval,
				dynamics_window_of(d)
			);
			watch_physics(d, *sim.global);
		}
		advance_global(d, sim, advanced);
	}
	else if (placed.continues_climate) {
		if (!sim.global) {
			if (const std::shared_ptr<const climate> stored = settled_climate(sim, *description, assets_s, d.continues_stale_climate)) {
				sim.global = continue_global(
					d.global_schedule,
					stored->stored(),
					system,
					sim.opening,
					sim.sample_interval,
					dynamics_window_of(d)
				);
				watch_physics(d, *sim.global);
			}
		}
		if (sim.global) {
			advance_global(d, sim, advanced);
		}
	}
	if (d.sink) {
		flush_trace(*d.sink);
	}

	const site_component* here = sites.find(placed.site);
	if (here == nullptr) {
		report_unusable(
			sim,
			"pushes no sun to the sky because its site names an entity with no site component; its trace is still recorded"
		);
		return {};
	}

	const sky_position sky = leading_star(system, here->location, since_epoch(sim.now));
	sun_out.push<renderer::atmosphere::sun_request>({
		.elevation = sky.elevation,
		.azimuth = sky.azimuth - degrees(90.0),
	});
	if (d.trace.sun) {
		log::println(
			log::category::general,
			"weather: sun at {:.3f:s} elevation {:.4f:deg} compass azimuth {:.4f:deg}",
			since_epoch(sim.now),
			sky.elevation,
			sky.azimuth
		);
	}

	return {};
}

auto gse::weather::shutdown(data& d) -> void {
	if (!d.sink) {
		return;
	}

	if (d.running && d.running->global) {
		finish_global(d.sink, *d.running->global, d.running->now, d.running->sample_interval);
	}

	trace_sink& sink = *d.sink;
	flush_trace(sink);
	const trace_files& files = sink.files;
	if (!files.stars.opened) {
		if (d.running) {
			log::println(
				log::level::error,
				log::category::general,
				"weather: a planet was placed but no trace row was sampled, so no weather trace was written"
			);
		}
		d.sink.reset();
		return;
	}

	for (const trace_stream* stream : { &files.stars, &files.columns, &files.profiles, &files.zonal, &files.globe, &files.climate, &files.overturning, &files.budgets, &files.heating, &files.convection, &files.cloud_cells, &files.ground_cells, &files.land_sea, &files.diurnal, &files.dynamics_winds, &files.dynamics_heats, &files.longwave, &files.longwave_layers }) {
		report_trace(*stream);
	}
	d.sink.reset();
}

auto gse::weather::report_trace(const trace_stream& stream) -> void {
	if (!stream.opened) {
		return;
	}
	if (!*stream.opened) {
		log::println(
			log::level::error,
			log::category::general,
			"weather: could not write the {} trace {}: {}",
			stream.kind,
			stream.path.generic_display_string(),
			stream.opened->error()
		);
		return;
	}
	const open_trace& open = **stream.opened;
	log::println(
		log::category::general,
		"weather: trace wrote {}, {} {} rows, hash {:#018x}",
		stream.path.generic_display_string(),
		open.rows,
		stream.kind,
		open.hash
	);
}
