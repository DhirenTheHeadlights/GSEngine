module gse.fluid;

import gse.assert;
import gse.assets;
import gse.concurrency;
import gse.config;
import gse.core;
import gse.diag;
import gse.ecs;
import gse.gpu;
import gse.gpu_record;
import gse.log;
import gse.math;
import gse.meta;
import gse.physics;
import gse.surface_weather;
import gse.time;
import std;

import :exchange;
import :heightfield;
import :immersion;
import :liquid;
import :pbf;
import :sdf;
import :trace;

auto gse::fluid::water() -> id {
	static const id resolved = find_or_generate_id(
		std::string(config::engine_asset_prefix) + "Liquids/water"
	);
	return resolved;
}

auto gse::fluid::loading() -> content_loading {
	static const id holder = find_or_generate_id("Fluid");
	return { .holder = holder };
}

auto gse::fluid::mark_allocations(const data& d) -> allocation_mark {
	return { .counted = alloc::thread_allocation_count(), .traced = d.allocations.traced };
}

auto gse::fluid::allocations_since(const data& d, const allocation_mark& mark) -> std::uint64_t {
	return alloc::thread_allocation_count() - mark.counted - (d.allocations.traced - mark.traced);
}

template <typename F>
auto gse::fluid::append_traced(data& d, F&& append) -> void {
	if (!d.sink) {
		return;
	}
	const std::uint64_t before = alloc::thread_allocation_count();
	append(*d.sink);
	d.allocations.traced += alloc::thread_allocation_count() - before;
}

auto gse::fluid::trace_decision(data& d, const decision_row& row) -> void {
	append_traced(
		d,
		[&](trace_sink& sink) {
			if (in_span(sink, row.tick)) {
				sink.decisions.push_back(row);
			}
		}
	);
}

auto gse::fluid::newest_exchange_tick(const data& d) -> std::uint64_t {
	return d.exchange_rows.empty() ? 0 : d.exchange_rows.back().tick;
}

auto gse::fluid::seen_tick(const data& d) -> std::uint64_t {
	const std::uint64_t queued = d.basin ? d.basin_ticks + d.basin_pending : d.ticks + d.pending_ticks;
	return queued > readback_ticks ? queued - readback_ticks : 0;
}

auto gse::fluid::exchange_at(const data& d, const std::uint64_t seen) -> const exchange_row* {
	return row_at(std::span<const exchange_row>(d.exchange_rows), seen);
}

auto gse::fluid::landed_row(const data& d, const id owner, const std::uint64_t from, const std::uint64_t seen) -> const body_row* {
	const auto read = std::ranges::find_last_if(
		d.landed,
		[&](const body_row& row) {
			return row.owner == owner && row.tick >= from && row.tick <= seen;
		}
	);
	return read.empty() ? nullptr : &read.front();
}

auto gse::fluid::note_absorbed(data& d, const std::uint64_t seen) -> void {
	const exchange_row* read = exchange_at(d, seen);
	if (!read) {
		return;
	}
	std::uint64_t absorbed = 0;
	for (const exchange_row& row : d.exchange_rows) {
		if (row.tick == read->tick) {
			absorbed += row.absorbed;
		}
	}
	if (absorbed == d.absorbed_seen) {
		return;
	}
	d.absorbed_seen = absorbed;
	d.exchange_absorbed = true;
	trace_decision(
		d,
		{
			.tick = d.basin_ticks + d.basin_pending,
			.kind = decision_kind::absorbed,
			.read_tick = read->tick,
			.newest_tick = newest_exchange_tick(d),
		}
	);
}

auto gse::fluid::book_of(data& d, const id liquid) -> liquid_book& {
	const auto found = std::ranges::find(d.books, liquid, &liquid_book::liquid);
	if (found != d.books.end()) {
		return *found;
	}
	return d.books.emplace_back(liquid_book{ .liquid = liquid });
}

auto gse::fluid::emit_sources(data& d, const read<fluid_source>& sources, const time_t<double> step) -> void {
	for (std::size_t index = 0; index < sources.size(); ++index) {
		const id owner = sources.owner_id_at(index);
		const fluid_source& source = sources[index];
		if (claimed(d, owner)) {
			continue;
		}

		auto age = std::ranges::find(d.ages, owner, &source_age::owner);
		if (age == d.ages.end()) {
			age = d.ages.insert(d.ages.end(), source_age{ .owner = owner });
		}

		time_t<double> flowing = step;
		if (source.lifetime) {
			flowing = std::clamp(*source.lifetime - age->elapsed, time_t<double>{}, step);
		}
		age->elapsed += step;

		const volume_t<double> volume = source.rate * flowing;
		liquid_book& book = book_of(d, source.liquid);
		book.emitted += volume;
		book.held += volume;
	}
}

auto gse::fluid::apply_weather(data& d, const surface_weather::published& weather, const time_t<double> step) -> surface_weather::water_report {
	liquid_book& book = book_of(d, water());

	const velocity_t<double> falling = weather.rain + weather.snow + weather.ice_pellets + weather.freezing_rain;
	const volume_t<double> fallen = falling * weather.extent * step;
	book.precipitated += fallen;
	book.held += fallen;

	const volume_t<double> evaporated = std::min(
		weather.evaporation_potential * weather.extent * step,
		book.held
	);
	book.evaporated += evaporated;
	book.held -= evaporated;

	const volume_t<double> infiltrated = std::min(
		weather.infiltration * weather.extent * step,
		book.held
	);
	book.infiltrated += infiltrated;
	book.held -= infiltrated;

	return {
		.site = weather.site,
		.span = step,
		.liquid_depth = book.held / weather.extent,
		.evaporated = evaporated,
		.infiltrated = infiltrated,
	};
}

auto gse::fluid::apply_drains(data& d, const read<fluid_drain>& drains, const time_t<double> step) -> void {
	for (std::size_t index = 0; index < drains.size(); ++index) {
		if (claimed(d, drains.owner_id_at(index))) {
			continue;
		}
		for (liquid_book& book : d.books) {
			const volume_t<double> drained = std::min(drains[index].capacity * step, book.held);
			book.drained += drained;
			book.held -= drained;
		}
	}
}

auto gse::fluid::claimed(const data& d, const id owner) -> bool {
	return d.basin && std::ranges::contains(d.basin->claimed, owner);
}

auto gse::fluid::start_basin_bake(data& d, const shared_view<asset::data> assets_s, const read<fluid_basin>& basins, const read<fluid_source>& sources, const read<physics::collision_component>& colliders, const read<physics::motion_component>& motions, const read<physics::transform_component>& transforms) -> void {
	assert(
		basins.size() == 1,
		"a fluid scene with a basin needs exactly one fluid_basin, found {}",
		basins.size()
	);
	const fluid_basin& basin = basins[0];
	for (const id basin_liquid : held_liquids(basin, sources)) {
		std::ignore = asset::try_get<liquid>(assets_s, basin_liquid);
	}

	std::vector<static_obstacle> ground = static_obstacles(
		{ .min = basin.min, .max = basin.max },
		colliders,
		motions,
		transforms
	);
	std::vector<static_obstacle> roofs;
	if (basin.weathered) {
		const fluid_tank sky{
			.min = basin.min,
			.max = vec3<position_t<double>>(
				basin.max.x(),
				basin.max.y() + sky_reach(),
				basin.max.z()
			),
		};
		roofs = static_obstacles(sky, colliders, motions, transforms);
	}
	d.basin_baking.start(
		[basin, ground = std::move(ground), roofs = std::move(roofs)] {
			const clock baking;
			basin_bake baked{ .bed = rasterise_bed(basin, ground) };
			baked.depth = still_depths(basin, baked.bed);
			if (basin.weathered) {
				baked.open = sky_open(basin, roofs, baked.bed);
			}
			else {
				baked.open.assign(baked.bed.size(), 1u);
			}
			log::println(
				log::category::general,
				"fluid: basin bake of {} columns against {} obstacles took {:.1f:ms}",
				baked.bed.size(),
				ground.size() + roofs.size(),
				baking.elapsed<double>()
			);
			return baked;
		},
		trace_id<"fluid::basin_bake">(),
		task::lane::background
	);
}

auto gse::fluid::basin_liquids_loaded(const shared_view<asset::data> assets_s, const read<fluid_basin>& basins, const read<fluid_source>& sources) -> bool {
	return std::ranges::all_of(
		held_liquids(basins[0], sources),
		[&](const id held) {
			return asset::try_get<liquid>(assets_s, held).valid();
		}
	);
}

auto gse::fluid::needs_scene_bake(const read<fluid_tank>& tanks, const read<fluid_block>& blocks, const read<fluid_basin>& basins) -> bool {
	return !blocks.empty() || (!tanks.empty() && !basins.empty());
}

auto gse::fluid::needs_basin_bake(const read<fluid_basin>& basins) -> bool {
	return !basins.empty();
}

auto gse::fluid::weathered_basin(const read<fluid_basin>& basins) -> const fluid_basin* {
	const auto found = std::ranges::find_if(basins, &fluid_basin::weathered);
	return found != basins.end() ? &*found : nullptr;
}

auto gse::fluid::content_landed(const data& d, const read<fluid_tank>& tanks, const read<fluid_block>& blocks, const read<fluid_basin>& basins) -> bool {
	const bool scene = needs_scene_bake(tanks, blocks, basins);
	const bool basin = needs_basin_bake(basins);
	return (scene || basin) && (!scene || d.scene) && (!basin || d.basin) && (!weathered_basin(basins) || d.sky);
}

auto gse::fluid::release_holds(context& ctx, const read<content_loading>& holds) -> void {
	for (std::size_t index = 0; index < holds.size(); ++index) {
		if (holds[index].holder == loading().holder) {
			ctx.remove_component<content_loading>(holds.owner_id_at(index));
		}
	}
}

auto gse::fluid::note_unheld_content(data& d, const read<content_loading>& holds) -> void {
	if (d.reported_unheld || std::ranges::contains(holds, loading().holder, &content_loading::holder)) {
		return;
	}
	log::println(
		log::level::warning,
		log::category::general,
		"fluid: a fluid_basin or fluid_block is waiting on its bake or liquid, but no entity carries the content_loading hold from fluid::loading(), so a scenario can start before the fluid does; add the hold beside the component in the scene builder"
	);
	d.reported_unheld = true;
}

auto gse::fluid::note_unloaded_liquids(data& d, const shared_view<asset::data> assets_s, const read<fluid_block>& blocks, const read<fluid_basin>& basins, const read<fluid_source>& sources) -> void {
	if (!d.liquid_wait) {
		d.liquid_wait.emplace();
	}
	std::vector<id> wanted = basins.empty() ? std::vector<id>{} : held_liquids(basins[0], sources);
	for (const fluid_block& block : blocks) {
		wanted.push_back(block.liquid);
	}
	for (const id liquid_id : wanted) {
		if (std::ranges::contains(d.reported_liquids, liquid_id) || asset::try_get<liquid>(assets_s, liquid_id).valid()) {
			continue;
		}
		const resource::state state = asset::resource_state<liquid>(assets_s, liquid_id);
		if (state == resource::state::unloaded || state == resource::state::failed) {
			log::println(
				log::level::error,
				log::category::general,
				"fluid: liquid {} is {}, so the fluid that holds it never starts",
				liquid_id,
				state == resource::state::unloaded ? "not a registered liquid asset" : "an asset that failed to load"
			);
		}
		else if (d.liquid_wait->elapsed() >= liquid_wait_warning) {
			log::println(
				log::level::warning,
				log::category::general,
				"fluid: liquid {} is still {} after {::s}, and the fluid that holds it waits for it",
				liquid_id,
				state,
				liquid_wait_warning
			);
		}
		else {
			continue;
		}
		d.reported_liquids.push_back(liquid_id);
	}
}

auto gse::fluid::sky_center(const read<fluid_basin>& basins, const std::optional<surface_weather::published>& latest) -> std::optional<vec3<position_t<double>>> {
	if (const fluid_basin* basin = weathered_basin(basins)) {
		return basin->min + (basin->max - basin->min) * 0.5;
	}
	return latest.transform(&surface_weather::published::origin);
}

auto gse::fluid::start_sky_bake(data& d, const vec3<position_t<double>>& center, const read<physics::collision_component>& colliders, const read<physics::motion_component>& motions, const read<physics::transform_component>& transforms) -> void {
	const length_t<double> span = meters(32.0);
	d.sky_baking.start(
		[center, span, obstacles = static_obstacles(sky_region(center, span), colliders, motions, transforms)] {
			const clock baking;
			auto sky = std::make_shared<const sky_map>(
				bake_sky(center, span, meters(0.25), obstacles)
			);
			log::println(
				log::category::general,
				"fluid: sky bake of {} columns against {} obstacles took {:.1f:ms}",
				sky->top.size(),
				obstacles.size(),
				baking.elapsed<double>()
			);
			return sky;
		},
		trace_id<"fluid::sky_bake">(),
		task::lane::background
	);
}

auto gse::fluid::build_basin(data& d, const read<fluid_basin>& basins, const read<fluid_tank>& tanks, const read<fluid_source>& sources, const read<fluid_drain>& drains, basin_bake baked) -> heightfield_scene {
	const fluid_basin& basin = basins[0];
	const auto [x, z] = basin_cells(basin);

	heightfield_scene scene{ .basin = basin, .x = x, .z = z, .bed = std::move(baked.bed) };
	scene.depth = std::move(baked.depth);
	scene.liquids = held_liquids(basin, sources);
	if (basin.weathered) {
		scene.water_slot = static_cast<std::uint32_t>(
			std::ranges::find(scene.liquids, water()) - scene.liquids.begin()
		);
	}
	scene.open = std::move(baked.open);
	if (!tanks.empty()) {
		assert(
			tanks.size() == 1,
			"a fluid basin exchanges with exactly one fluid_tank, found {}",
			tanks.size()
		);
		scene.region = region_of(basin, tanks[0]);
	}

	const time_t<double> substep = heightfield_substep();
	const auto span_of = [&](const basin_side side) -> length_t<double> {
		if (side == basin_side::west || side == basin_side::east) {
			return length_t<double>(basin.max.z() - basin.min.z());
		}
		return length_t<double>(basin.max.x() - basin.min.x());
	};

	for (std::size_t index = 0; index < sources.size(); ++index) {
		const fluid_source& source = sources[index];
		const std::optional<basin_side> side = side_of(basin, source.position);
		if (!side && !inside_basin(basin, source.position)) {
			continue;
		}
		if (side) {
			assert(
				source.liquid == basin.liquid,
				"a fluid source on a basin edge must carry the basin's own liquid"
			);
			assert(!source.lifetime, "a fluid source on a basin edge must flow without a lifetime");
			basin_edge& edge = scene.edges[std::to_underlying(*side)];
			edge.kind = edge_kind::inflow;
			edge.inflow_units = depth_units(source.rate * substep / span_of(*side) / basin.cell);
		}
		else {
			const auto i = static_cast<std::uint32_t>(
				std::floor((source.position.x() - basin.min.x()) / basin.cell)
			);
			const auto k = static_cast<std::uint32_t>(
				std::floor((source.position.z() - basin.min.z()) / basin.cell)
			);
			const std::uint32_t cell = std::min(i, x - 1) + x * std::min(k, z - 1);
			assert(
				source.liquid == basin.liquid || scene.depth[cell] == 0,
				"a fluid source of a second liquid must stand on a dry cell of its basin"
			);
			scene.sources.push_back({
				.cell = cell,
				.slot = static_cast<std::uint32_t>(
					std::ranges::find(scene.liquids, source.liquid) - scene.liquids.begin()
				),
				.units = depth_units(source.rate * substep / (basin.cell * basin.cell)),
				.until_tick = source.lifetime ? static_cast<std::uint64_t>(std::round(*source.lifetime / system_clock::fixed_dt<time_t<double>>())) + 1 : std::numeric_limits<std::uint64_t>::max(),
			});
		}
		scene.claimed.push_back(sources.owner_id_at(index));
	}

	for (std::size_t index = 0; index < drains.size(); ++index) {
		const fluid_drain& drain = drains[index];
		const std::optional<basin_side> side = side_of(basin, drain.position);
		assert(
			side || !inside_basin(basin, drain.position),
			"a fluid drain inside a basin is not supported; place it beyond an edge"
		);
		if (!side) {
			continue;
		}
		assert(drain.level.has_value(), "a fluid drain on a basin edge needs a held level");
		basin_edge& edge = scene.edges[std::to_underlying(*side)];
		edge.kind = edge_kind::level;
		edge.level = *drain.level;
		scene.claimed.push_back(drains.owner_id_at(index));
	}

	const std::int64_t units = std::ranges::fold_left(
		scene.depth,
		std::int64_t{ 0 },
		[](const std::int64_t sum, const std::int32_t depth) {
			return sum + depth;
		}
	);
	liquid_book& book = book_of(d, basin.liquid);
	book.emitted += held_volume(scene, units);
	book.held += held_volume(scene, units);
	return scene;
}

auto gse::fluid::fed_liquids(const fluid_basin& basin, const read<fluid_source>& sources) -> std::vector<id> {
	std::vector<id> fed;
	for (std::size_t index = 0; index < sources.size(); ++index) {
		if (side_of(basin, sources[index].position) || inside_basin(basin, sources[index].position)) {
			fed.push_back(sources[index].liquid);
		}
	}
	return fed;
}

auto gse::fluid::held_liquids(const fluid_basin& basin, const read<fluid_source>& sources) -> std::vector<id> {
	std::vector<id> fed = fed_liquids(basin, sources);
	if (basin.weathered) {
		fed.push_back(water());
	}
	return basin_liquids(basin, fed);
}

auto gse::fluid::book_basin(data& d, const std::span<const heightfield_row> rows) -> void {
	for (std::size_t slot = 0; slot < d.basin->liquids.size(); ++slot) {
		const id liquid = d.basin->liquids[slot];
		const auto newest = std::ranges::find_last(rows, liquid, &heightfield_row::liquid);
		if (newest.empty()) {
			continue;
		}
		const heightfield_row& row = newest.front();
		const std::int64_t fallen = row.precipitated_units + row.snowfall_units;
		const volume_t<double> inflow = held_volume(
			*d.basin,
			row.inflow_units - d.basin_inflow[slot]
		);
		const volume_t<double> outflow = held_volume(
			*d.basin,
			row.outflow_units - d.basin_outflow[slot]
		);
		const volume_t<double> precipitated = held_volume(
			*d.basin,
			fallen - d.basin_precipitated[slot]
		);
		const volume_t<double> evaporated = held_volume(
			*d.basin,
			row.evaporated_units - d.basin_evaporated[slot]
		);
		const volume_t<double> infiltrated = held_volume(
			*d.basin,
			row.infiltrated_units - d.basin_infiltrated[slot]
		);
		const volume_t<double> refused = held_volume(
			*d.basin,
			row.refused_units - d.basin_refused[slot]
		);
		d.basin_inflow[slot] = row.inflow_units;
		d.basin_outflow[slot] = row.outflow_units;
		d.basin_precipitated[slot] = fallen;
		d.basin_evaporated[slot] = row.evaporated_units;
		d.basin_infiltrated[slot] = row.infiltrated_units;
		d.basin_refused[slot] = row.refused_units;

		liquid_book& book = book_of(d, liquid);
		book.emitted += inflow;
		book.drained += outflow;
		book.precipitated += precipitated;
		book.evaporated += evaporated;
		book.infiltrated += infiltrated;
		book.refused += refused;
		book.held += inflow - outflow + precipitated - evaporated - infiltrated - refused;
		book_overflow(
			d,
			slot,
			row.overflowed_units - std::exchange(d.basin_overflowed[slot], row.overflowed_units)
		);
		if (slot == d.basin->water_slot) {
			d.basin_water = row;
		}
	}
}

auto gse::fluid::book_exchange(data& d, const std::span<const exchange_row> rows) -> void {
	for (std::size_t slot = 0; slot < d.basin->liquids.size(); ++slot) {
		const auto newest = std::ranges::find_last(
			rows,
			d.basin->liquids[slot],
			&exchange_row::liquid
		);
		if (newest.empty()) {
			continue;
		}
		const std::int64_t units = newest.front().overflowed_units;
		book_overflow(d, slot, units - std::exchange(d.exchange_overflowed[slot], units));
	}
}

auto gse::fluid::book_overflow(data& d, const std::size_t slot, const std::int64_t units) -> void {
	if (units == 0) {
		return;
	}
	const volume_t<double> overflowed = held_volume(*d.basin, units);
	liquid_book& book = book_of(d, d.basin->liquids[slot]);
	book.overflowed += overflowed;
	book.held -= overflowed;
}

auto gse::fluid::weathered(const data& d) -> bool {
	return d.basin && d.basin->water_slot != unowned_slot;
}

auto gse::fluid::freeze_rate(const liquid_mechanics& mechanics, const temperature_t<double> air) -> velocity_t<double> {
	const heat_transfer_coefficient_t<double> surface = watts_per_square_meter_kelvin(20.0);
	return surface * (mechanics.freezing_point - air) / (mechanics.rest_density * mechanics.latent_heat);
}

auto gse::fluid::force_basin(data& d, const shared_view<asset::data> assets_s, const std::uint32_t ticks) -> void {
	const time_t<double> dt = system_clock::fixed_dt<time_t<double>>();
	const auto units = [&](const velocity_t<double> rate, double& carry) -> std::int32_t {
		const double exact = carry + rate * dt / depth_unit();
		const double whole = std::floor(exact);
		carry = exact - whole;
		return static_cast<std::int32_t>(whole);
	};

	std::array<velocity_t<double>, heightfield.liquid_slots> freezing{};
	bool loaded = d.weather.latest.has_value();
	for (std::size_t slot = 0; loaded && slot < d.basin->liquids.size(); ++slot) {
		const auto handle = asset::try_get<liquid>(assets_s, d.basin->liquids[slot]);
		loaded = handle.valid();
		if (loaded) {
			freezing[slot] = freeze_rate(
				handle.resolve()->properties().mechanics,
				d.weather.latest->air_temperature
			);
		}
	}

	for (std::uint32_t t = 0; t < ticks; ++t) {
		basin_forcing forcing;
		if (loaded) {
			const surface_weather::published& w = *d.weather.latest;
			forcing_carry& carry = d.weather.carry;
			forcing.rain = units(w.rain + w.freezing_rain, carry.rain);
			forcing.snow = units(w.snow + w.ice_pellets, carry.snow);
			forcing.melt = units(w.melt, carry.melt);
			forcing.evaporation = units(w.evaporation_potential, carry.evaporation);
			forcing.infiltration = units(w.infiltration, carry.infiltration);
			for (std::size_t slot = 0; slot < d.basin->liquids.size(); ++slot) {
				forcing.freeze[slot] = units(freezing[slot], carry.freeze[slot]);
			}
		}
		d.weather.pending.push_back(forcing);
	}
}

auto gse::fluid::report_basin(data& d, const time_t<double> step) -> surface_weather::water_report {
	const heightfield_scene& basin = *d.basin;
	const area_t<double> extent = (basin.basin.max.x() - basin.basin.min.x()) * (basin.basin.max.z() - basin.basin.min.z());
	surface_weather::water_report report{ .span = step };
	if (d.weather.latest) {
		report.site = d.weather.latest->site;
	}
	if (!d.basin_water) {
		return report;
	}
	const heightfield_row& row = *d.basin_water;
	report.liquid_depth = held_volume(basin, row.volume_units) / extent;
	report.ice_depth = held_volume(basin, row.ice_units) / extent;
	report.evaporated = held_volume(
		basin,
		row.evaporated_units - std::exchange(d.weather.reported_evaporated, row.evaporated_units)
	);
	report.infiltrated = held_volume(
		basin,
		row.infiltrated_units - std::exchange(d.weather.reported_infiltrated, row.infiltrated_units)
	);
	report.run_off = held_volume(
		basin,
		row.outflow_units - std::exchange(d.weather.reported_outflow, row.outflow_units)
	);
	report.refused = held_volume(
		basin,
		row.refused_units - std::exchange(d.weather.reported_refused, row.refused_units)
	);
	const std::int64_t overflowed = d.basin_overflowed[basin.water_slot] + d.exchange_overflowed[basin.water_slot];
	report.overflowed = held_volume(
		basin,
		overflowed - std::exchange(d.weather.reported_overflowed, overflowed)
	);
	return report;
}

auto gse::fluid::publish_views(data& d) -> void {
	if (d.basin && d.basin_solver.seeded() && !d.basin_view) {
		basin_render_view view{
			.buffers = d.basin_solver.render_view(),
			.min = d.basin->basin.min,
			.ceiling = surface_ceiling(d.basin->basin),
			.cell = d.basin->basin.cell,
			.x = d.basin->x,
			.z = d.basin->z,
			.region = d.basin->region,
			.liquid_count = static_cast<std::uint32_t>(
				std::min<std::size_t>(d.basin->liquids.size(), heightfield.liquid_slots)
			),
		};
		std::ranges::copy_n(d.basin->liquids.begin(), view.liquid_count, view.liquids.begin());
		d.basin_view = view;
	}
	if (d.scene && d.solver.seeded() && !d.particle_view) {
		particle_render_view view{
			.buffers = d.solver.render_view(),
			.min = d.scene->tank.min,
			.max = d.scene->tank.max,
			.spacing = d.scene->tank.spacing,
			.liquid_count = static_cast<std::uint32_t>(
				std::min<std::size_t>(d.scene->liquids.size(), pbf.liquid_slots)
			),
		};
		for (std::uint32_t slot = 0; slot < view.liquid_count; ++slot) {
			view.liquids[slot] = d.scene->liquids[slot].liquid;
		}
		d.particle_view = view;
	}
}

auto gse::fluid::place_basin(data& d, const std::uint32_t ticks) -> void {
	d.basin_solver.place(d.basin_ticks + 1, ticks, d.footprints);
	d.basin_solver.force(d.weather.pending);
	d.weather.pending.clear();
	d.basin_view->buffers = d.basin_solver.render_view();
}

auto gse::fluid::near_tank(const fluid_tank& tank, const vec3<position_t<double>>& center, const length_t<double> reach) -> bool {
	const length_t<double> margin = smoothing_radius(tank.spacing);
	const auto outside = [&](const position_t<double> c, const position_t<double> lo, const position_t<double> hi) {
		return c + reach + margin < lo || c - reach - margin > hi;
	};
	return !outside(center.x(), tank.min.x(), tank.max.x()) && !outside(center.y(), tank.min.y(), tank.max.y()) && !outside(center.z(), tank.min.z(), tank.max.z());
}

auto gse::fluid::moving_bodies(const fluid_tank& tank, const read<physics::collision_component>& colliders, const read<physics::motion_component>& motions, const read<physics::transform_component>& transforms, const read<immersed_body>& immersed, const read<fluid_passthrough>& passthrough, const read<fluid_coupled>& coupled, std::vector<moving_body>& found) -> void {
	found.clear();
	for (std::size_t index = 0; index < colliders.size(); ++index) {
		const id owner = colliders.owner_id_at(index);
		const physics::motion_component* motion = motions.find(owner);
		const physics::transform_component* transform = transforms.find(owner);
		if (!motion || !transform || physics::is_static(*motion) || passthrough.find(owner)) {
			continue;
		}

		const vec3<position_t<double>> center(
			quantity_cast<position_t<double>>(transform->position.x()),
			quantity_cast<position_t<double>>(transform->position.y()),
			quantity_cast<position_t<double>>(transform->position.z())
		);
		const bool is_immersed = immersed.find(owner) != nullptr;
		std::optional<vec3<length>> half_extents;
		std::optional<length> capsule_radius;
		length_t<double> reach;
		match(colliders[index].shape)
			.if_is(
				[&](const physics::box_shape& s) {
					half_extents = s.size * 0.5f;
					reach = quantity_cast<length_t<double>>(magnitude(s.size)) * 0.5;
				}
			)
			.else_if_is(
				[&](const physics::capsule_shape& s) {
					if (!is_immersed) {
						assert(
							!near_tank(tank, center, length_t<double>{}),
							"a moving capsule without an immersed_body stands in the fluid tank, and fluid coupling takes a capsule only as an immersed body"
						);
						return;
					}
					half_extents = vec3<length>(s.radius, s.half_height + s.radius, s.radius);
					capsule_radius = s.radius;
					reach = quantity_cast<length_t<double>>(s.radius + s.half_height);
				}
			)
			.otherwise(
				[&] {
					assert(
						!near_tank(tank, center, length_t<double>{}),
						"a moving body that is neither a box nor an immersed capsule stands in the fluid tank, and fluid coupling handles only those"
					);
				}
			);
		if (!half_extents || !near_tank(tank, center, reach)) {
			continue;
		}
		moving_body body{
			.owner = owner,
			.role = physics::is_kinematic(*motion) || capsule_radius || coupled.find(owner) ? body_role::prescribed : body_role::owned,
			.immersed = is_immersed,
			.center = transform->position,
			.orientation = transform->orientation,
			.half_extents = *half_extents,
			.capsule_radius = capsule_radius,
			.linear_velocity = motion->current_velocity,
			.spin = motion->angular_velocity,
		};
		if (const auto* dynamic = std::get_if<physics::dynamic_body>(&motion->body)) {
			const mat3<inverse_inertia> inverse = physics::mass_properties_of(colliders[index].shape, dynamic->mass, nullptr).inv_inertia_body;
			body.mass = dynamic->mass;
			body.inverse_inertia = vec3<inverse_inertia>(
				inverse[0][0],
				inverse[1][1],
				inverse[2][2]
			);
			body.affected_by_gravity = dynamic->affected_by_gravity;
		}
		found.push_back(body);
	}
	std::ranges::sort(found, {}, &moving_body::owner);
	assert(
		found.size() <= pbf.body_slots,
		"{} moving bodies stand in the fluid tank, over the {} body slots",
		found.size(),
		pbf.body_slots
	);
}

auto gse::fluid::push_coupled(data& d, const read<fluid_coupled>& coupled, const channel_write<physics::impulse_request>& impulse_out) -> void {
	for (const body_row& row : d.landed) {
		if (row.tick <= d.coupled_tick || !coupled.find(row.owner)) {
			continue;
		}
		impulse_out.push<physics::impulse_request>({
			.target = row.owner,
			.impulse = row.linear_impulse,
			.angular_impulse = row.angular_impulse,
		});
	}
	if (!d.landed.empty()) {
		d.coupled_tick = std::max(d.coupled_tick, d.landed.back().tick);
	}
}

auto gse::fluid::free_slot(const data& d, const std::span<const moving_body> taken) -> std::uint32_t {
	for (std::uint32_t slot = 0; slot < pbf.body_slots; ++slot) {
		if (!std::ranges::contains(d.owned, slot, &owned_body::slot) && !std::ranges::contains(taken, slot, &moving_body::slot)) {
			return slot;
		}
	}
	assert(false, "every one of the {} fluid body slots is taken", pbf.body_slots);
	return 0;
}

auto gse::fluid::release_owned(data& d, const fluid_tank& tank, const body_request_write& physics_out, write<physics::kinematic_target_component>& targets, const bool settled, const std::uint64_t seen) -> void {
	for (auto owned = d.owned.begin(); owned != d.owned.end();) {
		const body_row* landed = landed_row(d, owned->owner, owned->adopted, seen);
		if (!landed) {
			++owned;
			continue;
		}
		const body_row& row = *landed;
		if (auto* target = targets.find(owned->owner)) {
			target->position = row.center;
			target->orientation = row.orientation;
		}

		const vec3<position_t<double>> center(
			quantity_cast<position_t<double>>(row.center.x()),
			quantity_cast<position_t<double>>(row.center.y()),
			quantity_cast<position_t<double>>(row.center.z())
		);
		const bool unopened = owned->immersed && region_idle_after(d, owned->adopted, seen);
		if (!settled && !unopened && near_tank(tank, center, quantity_cast<length_t<double>>(magnitude(owned->half_extents)))) {
			++owned;
			continue;
		}
		trace_decision(
			d,
			{
				.tick = d.basin_ticks + d.basin_pending,
				.kind = settled ? decision_kind::hand_back_settled : unopened ? decision_kind::hand_back_unopened : decision_kind::hand_back_left,
				.owner = owned->owner,
				.slot = owned->slot,
				.read_tick = row.tick,
				.newest_tick = newest_exchange_tick(d),
			}
		);
		if (owned->immersed) {
			d.handed.push_back({
				.owner = owned->owner,
				.body = owned->body,
				.center = row.center,
				.orientation = row.orientation,
				.linear_velocity = row.linear_velocity,
				.tick = d.basin_ticks + d.basin_pending,
			});
		}
		else if (settled) {
			d.settled.push_back(owned->owner);
		}
		physics_out.push<physics::set_request<^^physics::motion_component::body>>({
			.target = owned->owner,
			.value = owned->body,
		});
		physics_out.push<physics::set_request<^^physics::motion_component::current_velocity>>({
			.target = owned->owner,
			.value = row.linear_velocity,
		});
		physics_out.push<physics::set_request<^^physics::motion_component::angular_velocity>>({
			.target = owned->owner,
			.value = owned->immersed ? vec3<angular_velocity>{} : row.spin,
		});
		owned = d.owned.erase(owned);
	}
}

auto gse::fluid::track_body(const moving_body& body, const std::span<const moving_body> ends, const time span) -> tracked_body {
	const vec3<position> target = body.center + body.linear_velocity * span;
	const quat target_orientation = normalize(
		from_axis_angle_vector(body.spin * span) * body.orientation
	);

	tracked_body tracked{ .start = body, .end = body };
	tracked.end.center = target;
	tracked.end.orientation = target_orientation;
	if (const auto previous = std::ranges::find(ends, body.owner, &moving_body::owner); previous != ends.end()) {
		tracked.start.center = previous->center;
		tracked.start.orientation = previous->orientation;
		tracked.start.linear_velocity = (target - previous->center) / span;
		tracked.start.spin = difference_axis_angle(previous->orientation, target_orientation) / span;
	}
	return tracked;
}

auto gse::fluid::static_obstacles(const fluid_tank& tank, const read<physics::collision_component>& colliders, const read<physics::motion_component>& motions, const read<physics::transform_component>& transforms) -> std::vector<static_obstacle> {
	std::vector<static_obstacle> obstacles;
	for (std::size_t index = 0; index < colliders.size(); ++index) {
		const id owner = colliders.owner_id_at(index);
		const physics::motion_component* motion = motions.find(owner);
		const physics::transform_component* transform = transforms.find(owner);
		if (!motion || !transform || !physics::is_static(*motion)) {
			continue;
		}

		const physics::collision_shape& shape = colliders[index].shape;
		std::optional<static_obstacle> obstacle;
		length_t<double> reach;
		match(shape)
			.if_is(
				[&](const physics::box_shape& s) {
					obstacle = obstacle_of(*transform, s);
					reach = quantity_cast<length_t<double>>(magnitude(s.size)) * 0.5;
				}
			)
			.else_if_is(
				[&](const physics::sphere_shape& s) {
					obstacle = obstacle_of(*transform, s);
					reach = quantity_cast<length_t<double>>(s.radius);
				}
			)
			.else_if_is(
				[&](const physics::capsule_shape& s) {
					obstacle = obstacle_of(*transform, s);
					reach = quantity_cast<length_t<double>>(s.radius + s.half_height);
				}
			)
			.else_if_is(
				[&](const physics::hull_shape&) {
					const vec3<position_t<double>> center = obstacle_of(*transform, physics::sphere_shape{}).center;
					assert(
						!near_tank(tank, center, length_t<double>{}),
						"a static hull stands in the fluid tank, and the fluid boundary bakes only boxes, spheres and capsules"
					);
				}
			);
		if (obstacle && near_tank(tank, obstacle->center, reach)) {
			obstacles.push_back(*obstacle);
		}
	}
	return obstacles;
}

auto gse::fluid::start_scene_bake(data& d, const shared_view<asset::data> assets_s, const read<fluid_tank>& tanks, const read<fluid_block>& blocks, const read<fluid_basin>& basins, const read<fluid_source>& sources, const read<physics::collision_component>& colliders, const read<physics::motion_component>& motions, const read<physics::transform_component>& transforms) -> void {
	assert(
		tanks.size() == 1,
		"a fluid scene with blocks or a basin needs exactly one fluid_tank, found {}",
		tanks.size()
	);
	assert(
		blocks.empty() || basins.empty(),
		"a fluid tank inside a basin fills from the basin, not from fluid blocks"
	);

	pbf_scene scene{ .tank = tanks[0], .exchange = !basins.empty() };
	const length_t<double> spacing = scene.tank.spacing;
	assert(
		spacing > length_t<double>{},
		"a fluid tank needs a particle spacing above zero, and holds {}",
		spacing
	);
	std::vector<id> wanted;
	for (const fluid_block& block : blocks) {
		wanted.push_back(block.liquid);
	}
	for (const fluid_basin& basin : basins) {
		wanted.append_range(basin_liquids(basin, fed_liquids(basin, sources)));
	}
	for (const id wanted_liquid : wanted) {
		if (std::ranges::contains(scene.liquids, wanted_liquid, &pbf_liquid_slot::liquid)) {
			continue;
		}
		const auto loaded = asset::try_get<liquid>(assets_s, wanted_liquid);
		if (!loaded.valid()) {
			return;
		}
		const liquid_mechanics& mechanics = loaded.resolve()->properties().mechanics;
		scene.liquids.push_back({
			.liquid = wanted_liquid,
			.rest_density = mechanics.rest_density,
			.viscosity = mechanics.viscosity,
		});
	}

	std::vector<static_obstacle> obstacles = static_obstacles(
		scene.tank,
		colliders,
		motions,
		transforms
	);
	d.scene_baking.start(
		[scene = std::move(scene), obstacles = std::move(obstacles)]() mutable {
			const clock baking;
			scene.boundary = bake_boundary(
				scene.tank,
				obstacles,
				boundary_cell(scene.tank.spacing),
				smoothing_radius(scene.tank.spacing)
			);
			log::println(
				log::category::general,
				"fluid: boundary bake of {} nodes against {} obstacles took {:.1f:ms}",
				scene.boundary.fraction.size(),
				obstacles.size(),
				baking.elapsed<double>()
			);
			return std::move(scene);
		},
		trace_id<"fluid::scene_bake">(),
		task::lane::background
	);
}

auto gse::fluid::seed_scene(data& d, pbf_scene scene, const read<fluid_block>& blocks) -> pbf_scene {
	const volume_t<double> volume = particle_volume(scene.tank.spacing);
	for (const fluid_block& block : blocks) {
		const auto slot = static_cast<std::uint32_t>(
			std::ranges::find(scene.liquids, block.liquid, &pbf_liquid_slot::liquid) - scene.liquids.begin()
		);
		const std::uint32_t seeded = seed_lattice(scene, block, slot);
		liquid_book& book = book_of(d, block.liquid);
		book.emitted += volume * static_cast<double>(seeded);
		book.held += volume * static_cast<double>(seeded);
	}
	return scene;
}

auto gse::fluid::immersed_shape_of(const physics::collision_shape& shape, const quat& orientation, const position center, const length width) -> std::optional<immersed_shape> {
	std::optional<immersed_shape> found;
	match(shape)
		.if_is(
			[&](const physics::capsule_shape& s) {
				found = immersed_shape{
					.bottom = center - s.half_height - s.radius,
					.height = (s.half_height + s.radius) * 2.f,
					.plan = { .size = vec2<length>(width, width) },
				};
			}
		)
		.else_if_is(
			[&](const physics::box_shape& s) {
				const std::array axes{
					rotate_vector(orientation, vec3f(1.f, 0.f, 0.f)),
					rotate_vector(orientation, vec3f(0.f, 1.f, 0.f)),
					rotate_vector(orientation, vec3f(0.f, 0.f, 1.f)),
				};
				const std::array sides{ s.size.x(), s.size.y(), s.size.z() };
				std::size_t up = 1;
				for (const std::size_t k : { std::size_t{ 0 }, std::size_t{ 2 } }) {
					if (std::abs(axes[k].y()) > std::abs(axes[up].y())) {
						up = k;
					}
				}
				const std::size_t first = up == 0 ? 1 : 0;
				const std::size_t second = up == 2 ? 1 : 2;
				const vec2d flat(axes[first].x(), axes[first].z());
				found = immersed_shape{
					.bottom = center - sides[up] * 0.5f,
					.height = sides[up],
					.plan = {
						.size = vec2<length>(sides[first], sides[second]),
						.axis = flat / magnitude(flat),
					},
				};
			}
		)
		.otherwise([] {});
	return found;
}

auto gse::fluid::immerse(data& d, const shared_view<asset::data> assets_s, const channel_write<physics::impulse_request>& impulse_out, write<immersion>& immersions, const read<immersed_body>& immersed, const read<physics::collision_component>& colliders, const read<physics::motion_component>& motions, const read<physics::transform_component>& transforms, const read<physics::motor_component>& motors, const std::uint64_t tick, const std::uint32_t ticks) -> void {
	d.footprints.clear();
	const fluid_basin& basin = d.basin->basin;
	const time tick_time = system_clock::fixed_dt<time>();
	const time step = tick_time * static_cast<float>(ticks);
	const std::uint64_t pose_ticks = 2;
	const std::uint64_t rise_ticks = 2;
	for (std::size_t index = 0; index < immersed.size(); ++index) {
		const id owner = immersed.owner_id_at(index);
		const immersed_body& body = immersed[index];
		const physics::transform_component* transform = transforms.find(owner);
		const physics::motion_component* motion = motions.find(owner);
		const physics::collision_component* collider = colliders.find(owner);
		immersion* state = immersions.find(owner);
		assert(
			transform && motion && collider && state,
			"an immersed body needs transform, motion, collision and immersion components"
		);
		const auto in_particles = std::ranges::find(d.owned, owner, &owned_body::owner);
		const auto returned = std::ranges::find(d.handed, owner, &handed_body::owner);
		const bool solved_by_particles = in_particles != d.owned.end();
		const bool handed = returned != d.handed.end();
		const physics::dynamic_body* dynamic = solved_by_particles ? &in_particles->body : handed ? &returned->body : std::get_if<physics::dynamic_body>(&motion->body);
		const vec3<position> placed = handed ? returned->center : vec3<position>(transform->position);
		const quat& turned = handed ? returned->orientation : transform->orientation;
		const vec3<velocity>& body_velocity = handed ? returned->linear_velocity : motion->current_velocity;
		const std::optional<immersed_shape> shaped = immersed_shape_of(
			collider->shape,
			turned,
			placed.y(),
			body.width
		);
		assert(
			dynamic && shaped,
			"an immersed body must be a capsule or box that is dynamic, held by the particle fluid or just handed back by it"
		);
		const auto& [bottom, height, plan] = *shaped;

		const vec3<position_t<double>> center(
			quantity_cast<position_t<double>>(placed.x()),
			quantity_cast<position_t<double>>(placed.y()),
			quantity_cast<position_t<double>>(placed.z())
		);
		const std::optional<basin_cover> cover = footprint_of(basin, center, plan);
		*state = immersion{};
		if (!cover) {
			continue;
		}

		const auto before = std::ranges::find(d.drafts, owner, &immersed_draft::owner);
		const bool tracked = before != d.drafts.end() && before->tick + ticks == tick;
		const std::optional<velocity> rise = handed ? std::optional<velocity>(body_velocity.y()) : tracked ? std::optional<velocity>((bottom - before->bottom) / step) : std::nullopt;
		const velocity heave = rise.value_or(velocity{});
		const vec3<velocity> moving(
			body_velocity.x(),
			rise.value_or(body_velocity.y()),
			body_velocity.z()
		);
		if (before == d.drafts.end()) {
			d.drafts.push_back({ .owner = owner, .tick = tick, .bottom = bottom });
		}
		else {
			before->tick = tick;
			before->bottom = bottom;
		}

		basin_footprint& footprint = d.footprints.emplace_back(basin_footprint{
			.owner = owner,
			.cover = *cover,
		});
		const basin_region& cells = cover->cells;
		const area_t<double> footprint_area = basin.cell * basin.cell * static_cast<double>(
			(cells.i1 - cells.i0) * (cells.k1 - cells.k0)
		);
		const auto sample = std::ranges::find(d.samples, owner, &body_sample::owner);
		const bool sampled_wet = sample != d.samples.end() && sample->slot < d.basin->liquids.size();
		const id liquid_id = sampled_wet ? d.basin->liquids[sample->slot] : id{};
		const resource::handle<liquid> loaded = sampled_wet ? asset::try_get<liquid>(assets_s, liquid_id) : resource::handle<liquid>{};
		immersion_load load;
		vec3<velocity> flow;
		if (sampled_wet && loaded.valid()) {
			const liquid_mechanics& mechanics = loaded.resolve()->properties().mechanics;
			flow = vec3<velocity>(
				quantity_cast<velocity>(sample->flow_x),
				meters_per_second(0.f),
				quantity_cast<velocity>(sample->flow_z)
			);
			*state = immersion{
				.liquid = liquid_id,
				.depth = quantity_cast<length>(sample->depth),
				.surface = quantity_cast<position>(sample->surface),
				.flow = flow,
			};
			load = immersion_load_of({
				.body_mass = dynamic->mass,
				.body_density = body.body_density,
				.width = body.width,
				.bottom = bottom,
				.height = height,
				.surface = state->surface,
				.body_velocity = moving,
				.heave = heave,
				.latency = tick_time * static_cast<float>(
					pose_ticks + (tick - sample->tick) + rise_ticks
				),
				.flow = flow,
				.liquid_density = quantity_cast<density>(mechanics.rest_density),
				.liquid_viscosity = quantity_cast<dynamic_viscosity>(mechanics.viscosity),
			});
			state->submerged = load.submerged;
			state->in_liquid = load.submerged > 0.f;
			if (!solved_by_particles) {
				const vec3<impulse> lead(
					newton_seconds(0.f),
					opposing_impulse(load.lead, step, dynamic->mass, heave),
					newton_seconds(0.f)
				);
				impulse_out.push<physics::impulse_request>({
					.target = owner,
					.impulse = load.buoyancy * step + lead + drag_impulse(
						load.drag,
						step,
						dynamic->mass,
						moving - flow
					),
					.resumed_at = handed && returned->tick + ticks == tick ? std::optional(returned->linear_velocity) : std::nullopt,
				});
			}
			footprint.lift = quantity_cast<volume_t<double>>(load.displaced) / quantity_cast<area_t<double>>(
				plan.size.x() * plan.size.y()
			);
		}

		if (!d.sink || !in_span(*d.sink, tick)) {
			continue;
		}
		const physics::motor_component* motor = motors.find(owner);
		append_traced(
			d,
			[&](trace_sink& sink) {
				sink.immersions.push_back({
					.tick = tick,
					.at = system_clock::fixed_dt<time_t<double>>() * static_cast<double>(tick),
					.owner = owner,
					.liquid = state->liquid,
					.sampled_tick = sample != d.samples.end() ? sample->tick : 0,
					.depth = state->depth,
					.surface = state->surface,
					.bottom = bottom,
					.submerged = state->submerged,
					.flow = flow,
					.center = placed,
					.body_velocity = body_velocity,
					.buoyancy = load.buoyancy,
					.lead = load.lead,
					.drag = load.drag,
					.displaced = load.displaced,
					.footprint = footprint_area,
					.swimming = motor && !motor->requires_ground_contact,
					.lifted = sample != d.samples.end() ? quantity_cast<volume>(sample->lifted) : volume{},
					.plan = quantity_cast<area_t<double>>(plan.size.x() * plan.size.y()),
					.footprint_inside = cover->inside,
				});
			}
		);
	}
}

auto gse::fluid::run(context& ctx, data& d, const shared_view<asset::data> assets_s, const channel_read<trace_sink_request, trace_span_request, fluid_release_request, fluid_poison_request, surface_weather::published, precipitation_row> requests_in, const channel_write<surface_weather::water_report> report_out, const body_request_write physics_out, const channel_write<physics::impulse_request> impulse_out, write<physics::kinematic_target_component> targets, write<immersion> immersions, const read<fluid_source> sources, const read<fluid_drain> drains, const read<fluid_tank> tanks, const read<fluid_block> blocks, const read<fluid_basin> basins, const read<immersed_body> immersed, const read<fluid_passthrough> passthrough, const read<fluid_coupled> coupled, const read<physics::collision_component> colliders, const read<physics::motion_component> motions, const read<physics::transform_component> transforms, const read<physics::motor_component> motors, const read<content_loading> holds) -> async::task<> {
	const auto tally = make_scope_exit(
		[&d, mark = mark_allocations(d)] {
			d.allocations.update += allocations_since(d, mark);
		}
	);
	for (const auto& request : requests_in.of<trace_sink_request>()) {
		d.sink = trace_sink{ .stem = request.stem };
	}
	for (const auto& request : requests_in.of<trace_span_request>()) {
		if (d.sink) {
			d.sink->particle_span = request.ticks;
		}
	}

	if (!d.scene && !d.scene_baking.active() && needs_scene_bake(tanks, blocks, basins)) {
		start_scene_bake(
			d,
			assets_s,
			tanks,
			blocks,
			basins,
			sources,
			colliders,
			motions,
			transforms
		);
	}
	if (!d.basin && !d.basin_baking.active() && needs_basin_bake(basins)) {
		start_basin_bake(d, assets_s, basins, sources, colliders, motions, transforms);
	}
	const auto published = requests_in.of<surface_weather::published>();
	d.weather.latest.reset();
	for (const surface_weather::published& weather : published) {
		d.weather.latest = weather;
	}
	if (!d.sky && !d.sky_baking.active()) {
		if (const std::optional<vec3<position_t<double>>> center = sky_center(basins, d.weather.latest)) {
			start_sky_bake(d, *center, colliders, motions, transforms);
		}
	}
	if (std::optional<std::shared_ptr<const sky_map>> sky = d.sky_baking.take()) {
		d.sky = std::move(*sky);
	}
	append_traced(
		d,
		[&](trace_sink& sink) {
			sink.precipitation.append_range(requests_in.of<precipitation_row>());
		}
	);
	if (d.basin_baking.active() && basin_liquids_loaded(assets_s, basins, sources)) {
		if (std::optional<basin_bake> baked = d.basin_baking.take()) {
			d.basin = build_basin(d, basins, tanks, sources, drains, std::move(*baked));
		}
	}
	if (basins.empty() || d.basin) {
		if (std::optional<pbf_scene> baked = d.scene_baking.take()) {
			d.scene = seed_scene(d, std::move(*baked), blocks);
		}
	}
	if (content_landed(d, tanks, blocks, basins)) {
		d.liquid_wait.reset();
		release_holds(ctx, holds);
	}
	else if (needs_scene_bake(tanks, blocks, basins) || needs_basin_bake(basins)) {
		note_unheld_content(d, holds);
		note_unloaded_liquids(d, assets_s, blocks, basins, sources);
	}
	if (!requests_in.of<fluid_release_request>().empty()) {
		d.released = true;
	}
	for (const fluid_poison_request& poison : requests_in.of<fluid_poison_request>()) {
		d.poisoned = poison.particles;
	}
	if (!basins.empty() && !d.basin) {
		return {};
	}
	const std::uint64_t seen = seen_tick(d);
	if (d.scene) {
		std::erase_if(
			d.handed,
			[&](const handed_body& handed) {
				const physics::motion_component* motion = motions.find(handed.owner);
				return !motion || !physics::is_kinematic(*motion);
			}
		);
		note_absorbed(d, seen);
		release_owned(d, d.scene->tank, physics_out, targets, d.exchange_absorbed, seen);
		if (d.owned.empty()) {
			d.exchange_absorbed = false;
		}
		push_coupled(d, coupled, impulse_out);
	}
	keep_readable(d.landed, seen);

	if (published.empty() && sources.empty() && !d.scene && !d.basin) {
		return {};
	}

	const int steps = system_clock::fixed_steps_this_frame();
	if (steps <= 0) {
		return {};
	}
	const time_t<double> step = system_clock::fixed_dt<time_t<double>>() * static_cast<double>(steps);
	d.elapsed += step;
	if (d.basin && (!exchanges(*d.basin) || d.scene)) {
		d.basin_pending += static_cast<std::uint32_t>(steps);
		d.basin_clock = d.basin_ticks + d.basin_pending;
		if (weathered(d)) {
			force_basin(d, assets_s, static_cast<std::uint32_t>(steps));
		}
	}
	if (d.scene && (d.released || !d.scene->tank.held)) {
		d.pending_ticks += static_cast<std::uint32_t>(steps);
		d.released_ticks = d.released_ticks.value_or(0) + static_cast<std::uint64_t>(steps);
		const auto unclaimed = [&](const moving_body& body) {
			return !std::ranges::contains(d.owned, body.owner, &owned_body::owner) && !std::ranges::contains(d.handed, body.owner, &handed_body::owner) && !std::ranges::contains(d.settled, body.owner);
		};
		moving_bodies(
			d.scene->tank,
			colliders,
			motions,
			transforms,
			immersed,
			passthrough,
			coupled,
			d.gathered
		);
		const exchange_row* read = exchange_at(d, seen);
		const bool open = read && read->active;
		const bool opening = std::ranges::any_of(
			d.gathered,
			[&](const moving_body& body) {
				return unclaimed(body) && opens_region(body.linear_velocity, d.scene->tank.spacing);
			}
		);
		d.bodies.clear();
		for (const moving_body& body : d.gathered) {
			if (body.role == body_role::prescribed || !unclaimed(body) || (body.immersed && !open && !opening)) {
				continue;
			}
			moving_body adopted = body;
			adopted.slot = free_slot(d, d.bodies);
			physics_out.push<physics::set_request<^^physics::motion_component::body>>({
				.target = body.owner,
				.value = physics::kinematic_body{},
			});
			if (auto* target = targets.find(body.owner)) {
				target->position = body.center;
				target->orientation = body.orientation;
			}
			else {
				ctx.add_component<physics::kinematic_target_component>(
					body.owner,
					{ .position = body.center, .orientation = body.orientation }
				);
			}
			d.owned.push_back({
				.owner = body.owner,
				.slot = adopted.slot,
				.half_extents = body.half_extents,
				.body = std::get<physics::dynamic_body>(motions.find(body.owner)->body),
				.immersed = body.immersed,
				.adopted = d.basin_ticks + d.basin_pending,
			});
			trace_decision(
				d,
				{
					.tick = d.basin_ticks + d.basin_pending,
					.kind = decision_kind::adopt,
					.owner = body.owner,
					.slot = adopted.slot,
					.read_tick = read ? read->tick : 0,
					.newest_tick = newest_exchange_tick(d),
				}
			);
			d.bodies.push_back(adopted);
		}
		std::ranges::sort(d.owned, {}, &owned_body::owner);
		for (const owned_body& owned : d.owned) {
			if (!std::ranges::contains(d.bodies, owned.owner, &moving_body::owner)) {
				d.bodies.push_back({
					.owner = owned.owner,
					.slot = owned.slot,
					.role = body_role::owned,
					.adopt = false,
					.immersed = owned.immersed,
				});
			}
		}
		const time span = system_clock::fixed_dt<time>() * static_cast<float>(steps);
		std::erase_if(
			d.admitted,
			[&](const admitted_body& admitted) {
				return !std::ranges::contains(d.gathered, admitted.owner, &moving_body::owner) || region_idle_after(d, admitted.tick, seen);
			}
		);
		d.next_ends.clear();
		for (const moving_body& body : d.gathered) {
			if (body.role != body_role::prescribed || !unclaimed(body)) {
				continue;
			}
			if (body.immersed && !std::ranges::contains(d.admitted, body.owner, &admitted_body::owner)) {
				if (!open && !opening) {
					continue;
				}
				d.admitted.push_back({
					.owner = body.owner,
					.tick = d.basin_ticks + d.basin_pending,
				});
			}
			tracked_body tracked = track_body(body, d.body_ends, span);
			tracked.start.slot = free_slot(d, d.bodies);
			d.bodies.push_back(tracked.start);
			d.next_ends.push_back(tracked.end);
		}
		std::swap(d.body_ends, d.next_ends);
	}
	if (d.basin) {
		immerse(
			d,
			assets_s,
			impulse_out,
			immersions,
			immersed,
			colliders,
			motions,
			transforms,
			motors,
			d.basin_ticks + d.basin_pending,
			static_cast<std::uint32_t>(steps)
		);
	}
	d.particles_live = particles_live(d, seen);

	emit_sources(d, sources, step);

	const std::optional<surface_weather::published>& latest = d.weather.latest;
	if (weathered(d)) {
		report_out.push<surface_weather::water_report>(report_basin(d, step));
	}
	else {
		for (const surface_weather::published& weather : published) {
			report_out.push<surface_weather::water_report>(apply_weather(d, weather, step));
		}
	}
	apply_drains(d, drains, step);

	append_traced(
		d,
		[&](trace_sink& sink) {
			for (const liquid_book& book : d.books) {
				sink.books.push_back({
					.at = d.elapsed,
					.step = step,
					.liquid = book.liquid,
					.sources = sources.size(),
					.drains = drains.size(),
					.rain = latest.transform(&surface_weather::published::rain).value_or(
						velocity_t<double>{}
					),
					.air_temperature = latest.transform(&surface_weather::published::air_temperature).value_or(
						temperature_t<double>{}
					),
					.extent = latest.transform(&surface_weather::published::extent).value_or(
						area_t<double>{}
					),
					.held = book.held,
					.emitted = book.emitted,
					.drained = book.drained,
					.precipitated = book.precipitated,
					.evaporated = book.evaporated,
					.infiltrated = book.infiltrated,
					.refused = book.refused,
					.overflowed = book.overflowed,
				});
			}
		}
	);
	return {};
}

auto gse::fluid::exchanges(const heightfield_scene& basin) -> bool {
	return basin.region.i1 > basin.region.i0;
}

auto gse::fluid::coupled(const data& d) -> bool {
	return d.basin && d.scene && d.scene->exchange;
}

auto gse::fluid::region_idle_after(const data& d, const std::uint64_t tick, const std::uint64_t seen) -> bool {
	const exchange_row* read = exchange_at(d, seen);
	return read && !read->active && read->tick > tick + 1;
}

auto gse::fluid::particles_idle(const data& d, const std::uint64_t seen) -> bool {
	if (!d.bodies.empty()) {
		return false;
	}
	if (!d.last_body_tick) {
		return true;
	}
	return region_idle_after(d, *d.last_body_tick, seen);
}

auto gse::fluid::particles_live(const data& d, const std::uint64_t seen) -> bool {
	return d.scene && (!coupled(d) || !particles_idle(d, seen));
}

auto gse::fluid::step_coupled(data& d, const channel_write<gpu::render_pass_request> pass_out, const std::uint32_t ticks, const bool record, const std::uint64_t seen) -> async::task<> {
	allocation_mark mark = mark_allocations(d);
	d.solver.prepare(d.basin_ticks + 1, ticks, d.bodies);
	d.allocations.frame += allocations_since(d, mark);
	const auto tally = make_scope_exit(
		[&d, &mark] {
			d.allocations.record += allocations_since(d, mark);
		}
	);
	auto rec = co_await gpu::pass<exchange_step_stage>(pass_out).pipeline(d.basin_solver.program());
	mark = mark_allocations(d);
	d.basin_solver.begin(rec);
	d.solver.begin(rec);
	d.exchanger.begin(rec);
	const heightfield_exchange_view basin = d.basin_solver.exchange_view();
	const pbf_exchange_view particles = d.solver.exchange_view();
	const pbf_tick_work work{ .solve = !particles_idle(d, seen), .stats = record };
	for (const moving_body& body : d.bodies) {
		trace_decision(
			d,
			{
				.tick = d.basin_ticks + 1,
				.kind = decision_kind::table,
				.owner = body.owner,
				.slot = body.slot,
				.role = static_cast<std::uint32_t>(body.role),
				.adopt = body.adopt,
			}
		);
	}
	trace_decision(
		d,
		{
			.tick = d.basin_ticks + 1,
			.kind = work.solve ? decision_kind::solve : decision_kind::idle,
			.read_tick = seen,
			.newest_tick = newest_exchange_tick(d),
		}
	);
	if (!d.bodies.empty()) {
		d.last_body_tick = d.basin_ticks + ticks;
	}
	for (std::uint32_t t = 0; t < ticks; ++t) {
		const std::uint64_t tick = d.basin_ticks + 1 + t;
		d.basin_solver.record_tick(rec, tick, t);
		d.exchanger.record_tick(rec, tick, basin, particles, d.poisoned);
		d.solver.record_tick(rec, tick, t, work);
	}
	d.basin_solver.finish(rec);
	d.solver.finish(rec, record);
	d.exchanger.finish(rec);
}

auto gse::fluid::collect_particles(data& d, trace_sink& sink) -> void {
	const neighbour_tally collected = d.solver.collect(sink.particles, sink.particle_span);
	d.neighbours += collected;
	d.neighbours_total += collected;
}

auto gse::fluid::sample_bodies(data& d, const std::uint64_t seen) -> void {
	d.samples.clear();
	d.basin_solver.sampled(d.samples, seen);
	if (!d.footprints.empty() && !d.samples.empty() && d.samples.front().tick < seen) {
		++d.late_rows;
	}
}

auto gse::fluid::frame(const std::optional<shared_view<gpu::context::data>> gpu_s, const shared_view<physics::data> physics_s, data& d, const channel_write<gpu::render_pass_request> pass_out) -> async::task<> {
	if (!gpu_s) {
		co_return;
	}
	if (coupled(d)) {
		const allocation_mark mark = mark_allocations(d);
		if (!d.basin_solver.seeded()) {
			d.basin_solver.seed(*gpu_s, *d.basin);
		}
		if (!d.solver.seeded()) {
			d.solver.seed(*gpu_s, *d.scene, d.quality, physics_s.friction_coefficient);
		}
		if (!d.exchanger.seeded()) {
			d.exchanger.seed(*gpu_s, exchange_scene_of(*d.basin, d.scene->tank));
		}
		publish_views(d);
		d.basin_rows.clear();
		d.basin_profiles.clear();
		d.basin_solver.collect(d.basin_rows, d.basin_profiles);
		book_basin(d, d.basin_rows);
		const std::uint64_t seen = seen_tick(d);
		const std::size_t exchanged_from = d.exchange_rows.size();
		d.border_rows.clear();
		d.exchanger.collect(d.exchange_rows, d.border_rows);
		book_exchange(d, std::span(d.exchange_rows).subspan(exchanged_from));
		if (!d.exchange_rows.empty() && d.exchange_rows.back().tick < seen) {
			++d.late_rows;
		}
		append_traced(
			d,
			[&](trace_sink& sink) {
				const auto spanned = [&](const auto& row) {
					return in_span(sink, row.tick);
				};
				sink.heightfield.append_range(d.basin_rows | std::views::filter(spanned));
				sink.profiles.append_range(d.basin_profiles | std::views::filter(spanned));
				sink.exchange.append_range(
					std::span(d.exchange_rows).subspan(exchanged_from) | std::views::filter(spanned)
				);
				sink.borders.append_range(d.border_rows | std::views::filter(spanned));
				collect_particles(d, sink);
			}
		);
		keep_readable(d.exchange_rows, seen);
		const std::size_t landed_from = d.landed.size();
		d.solver.collect_bodies(d.landed);
		append_traced(
			d,
			[&](trace_sink& sink) {
				sink.bodies.append_range(std::span(d.landed).subspan(landed_from) | std::views::filter(
					[&](const body_row& row) {
						return in_span(sink, row.tick);
					}
				));
			}
		);
		assert(
			d.pending_ticks == d.basin_pending,
			"the fluid exchange steps its basin and its particles together, but {} particle ticks wait against {} basin ticks",
			d.pending_ticks,
			d.basin_pending
		);
		sample_bodies(d, seen);
		if (d.basin_pending == 0) {
			d.allocations.frame += allocations_since(d, mark);
			co_return;
		}
		const std::uint32_t ticks = std::exchange(d.basin_pending, 0u);
		d.pending_ticks = 0;
		place_basin(d, ticks);
		d.allocations.frame += allocations_since(d, mark);
		append_traced(
			d,
			[&](trace_sink& sink) {
				sink.steps.push_back({
					.first_tick = d.basin_ticks + 1,
					.ticks = ticks,
					.update_allocations = std::exchange(d.allocations.update, 0),
					.frame_allocations = std::exchange(d.allocations.frame, 0),
					.record_allocations = std::exchange(d.allocations.record, 0),
					.late_rows = std::exchange(d.late_rows, 0),
					.neighbours = std::exchange(d.neighbours, {}),
				});
			}
		);
		co_await step_coupled(d, pass_out, ticks, d.sink.has_value(), seen);
		d.basin_ticks += ticks;
		d.ticks += ticks;
		co_return;
	}
	if (d.basin && exchanges(*d.basin)) {
		co_return;
	}
	if (d.basin) {
		if (!d.basin_solver.seeded()) {
			d.basin_solver.seed(*gpu_s, *d.basin);
		}
		publish_views(d);
		d.basin_rows.clear();
		d.basin_profiles.clear();
		d.basin_solver.collect(d.basin_rows, d.basin_profiles);
		book_basin(d, d.basin_rows);
		if (d.sink) {
			const auto spanned = [&](const auto& row) {
				return in_span(*d.sink, row.tick);
			};
			d.sink->heightfield.append_range(d.basin_rows | std::views::filter(spanned));
			d.sink->profiles.append_range(d.basin_profiles | std::views::filter(spanned));
		}
		sample_bodies(d, seen_tick(d));
		if (d.basin_pending > 0) {
			const std::uint32_t ticks = std::exchange(d.basin_pending, 0u);
			place_basin(d, ticks);
			co_await d.basin_solver.step(pass_out, d.basin_ticks + 1, ticks);
			d.basin_ticks += ticks;
		}
	}
	if (!d.scene) {
		co_return;
	}
	if (!d.solver.seeded()) {
		d.solver.seed(*gpu_s, *d.scene, d.quality, physics_s.friction_coefficient);
	}
	publish_views(d);
	if (d.sink) {
		collect_particles(d, *d.sink);
	}
	const std::size_t landed_from = d.landed.size();
	d.solver.collect_bodies(d.landed);
	if (d.sink) {
		for (const body_row& row : std::span(d.landed).subspan(landed_from)) {
			if (in_span(*d.sink, row.tick)) {
				d.sink->bodies.push_back(row);
			}
		}
	}
	if (d.pending_ticks == 0) {
		co_return;
	}

	const std::uint32_t ticks = std::exchange(d.pending_ticks, 0u);
	co_await d.solver.step(
		pass_out,
		d.ticks + 1,
		ticks,
		d.sink && in_span(*d.sink, d.ticks + 1),
		d.bodies
	);
	d.ticks += ticks;
}

auto gse::fluid::shutdown(data& d) -> void {
	if (!d.sink) {
		return;
	}

	if (!d.sink->books.empty()) {
		const auto written = write_book_trace(*d.sink);
		if (!written) {
			log::println(
				log::level::error,
				log::category::general,
				"fluid: could not write the book trace beside {}: {}",
				d.sink->stem.generic_display_string(),
				written.error()
			);
		}
		else {
			log::println(
				log::category::general,
				"fluid: trace wrote {}, {} book rows, hash {:#018x}",
				written->path.generic_display_string(),
				d.sink->books.size(),
				written->hash
			);
		}
	}

	if (!d.sink->particles.empty()) {
		const auto written = write_particle_trace(*d.sink);
		if (!written) {
			log::println(
				log::level::error,
				log::category::general,
				"fluid: could not write the particle trace beside {}: {}",
				d.sink->stem.generic_display_string(),
				written.error()
			);
		}
		else {
			log::println(
				log::category::general,
				"fluid: trace wrote {}, {} particle rows, hash {:#018x}",
				written->path.generic_display_string(),
				d.sink->particles.size(),
				written->hash
			);
		}
		log::println(
			log::category::general,
			"fluid: neighbour lists built {} times, {} particle lists overflowed, longest list {}, peak drift {}",
			d.neighbours_total.builds,
			d.neighbours_total.overflowed,
			d.neighbours_total.listed_peak,
			d.neighbours_total.drift_peak
		);
	}

	if (!d.sink->bodies.empty()) {
		const auto written = write_body_trace(*d.sink);
		if (!written) {
			log::println(
				log::level::error,
				log::category::general,
				"fluid: could not write the body trace beside {}: {}",
				d.sink->stem.generic_display_string(),
				written.error()
			);
		}
		else {
			log::println(
				log::category::general,
				"fluid: trace wrote {}, {} body rows, hash {:#018x}",
				written->path.generic_display_string(),
				d.sink->bodies.size(),
				written->hash
			);
		}
	}

	if (!d.sink->heightfield.empty()) {
		const auto written = write_heightfield_trace(*d.sink);
		if (!written) {
			log::println(
				log::level::error,
				log::category::general,
				"fluid: could not write the heightfield trace beside {}: {}",
				d.sink->stem.generic_display_string(),
				written.error()
			);
		}
		else {
			log::println(
				log::category::general,
				"fluid: trace wrote {}, {} heightfield rows, hash {:#018x}",
				written->path.generic_display_string(),
				d.sink->heightfield.size(),
				written->hash
			);
		}
	}

	if (!d.sink->exchange.empty()) {
		const auto written = write_exchange_trace(*d.sink);
		if (!written) {
			log::println(
				log::level::error,
				log::category::general,
				"fluid: could not write the exchange trace beside {}: {}",
				d.sink->stem.generic_display_string(),
				written.error()
			);
		}
		else {
			log::println(
				log::category::general,
				"fluid: trace wrote {}, {} exchange rows, hash {:#018x}",
				written->path.generic_display_string(),
				d.sink->exchange.size(),
				written->hash
			);
		}
	}

	if (!d.sink->borders.empty()) {
		const auto written = write_border_trace(*d.sink);
		if (!written) {
			log::println(
				log::level::error,
				log::category::general,
				"fluid: could not write the border trace beside {}: {}",
				d.sink->stem.generic_display_string(),
				written.error()
			);
		}
		else {
			log::println(
				log::category::general,
				"fluid: trace wrote {}, {} border rows, hash {:#018x}",
				written->path.generic_display_string(),
				d.sink->borders.size(),
				written->hash
			);
		}
	}

	if (!d.sink->immersions.empty()) {
		const auto written = write_immersion_trace(*d.sink);
		if (!written) {
			log::println(
				log::level::error,
				log::category::general,
				"fluid: could not write the immersion trace beside {}: {}",
				d.sink->stem.generic_display_string(),
				written.error()
			);
		}
		else {
			log::println(
				log::category::general,
				"fluid: trace wrote {}, {} immersion rows, hash {:#018x}",
				written->path.generic_display_string(),
				d.sink->immersions.size(),
				written->hash
			);
		}
	}

	if (!d.sink->precipitation.empty()) {
		const auto written = write_precipitation_trace(*d.sink);
		if (!written) {
			log::println(
				log::level::error,
				log::category::general,
				"fluid: could not write the precipitation trace beside {}: {}",
				d.sink->stem.generic_display_string(),
				written.error()
			);
		}
		else {
			log::println(
				log::category::general,
				"fluid: trace wrote {}, {} precipitation rows, hash {:#018x}",
				written->path.generic_display_string(),
				d.sink->precipitation.size(),
				written->hash
			);
		}
	}

	if (!d.sink->decisions.empty()) {
		const auto written = write_decision_trace(*d.sink);
		if (!written) {
			log::println(
				log::level::error,
				log::category::general,
				"fluid: could not write the decision trace beside {}: {}",
				d.sink->stem.generic_display_string(),
				written.error()
			);
		}
		else {
			log::println(
				log::category::general,
				"fluid: trace wrote {}, {} decision rows, hash {:#018x}",
				written->path.generic_display_string(),
				d.sink->decisions.size(),
				written->hash
			);
		}
	}

	if (!d.sink->steps.empty()) {
		const auto written = write_step_trace(*d.sink);
		if (!written) {
			log::println(
				log::level::error,
				log::category::general,
				"fluid: could not write the step trace beside {}: {}",
				d.sink->stem.generic_display_string(),
				written.error()
			);
		}
		else {
			log::println(
				log::category::general,
				"fluid: trace wrote {}, {} step rows, hash {:#018x}",
				written->path.generic_display_string(),
				d.sink->steps.size(),
				written->hash
			);
		}
	}

	if (!d.sink->profiles.empty()) {
		const auto written = write_profile_trace(*d.sink);
		if (!written) {
			log::println(
				log::level::error,
				log::category::general,
				"fluid: could not write the profile trace beside {}: {}",
				d.sink->stem.generic_display_string(),
				written.error()
			);
		}
		else {
			log::println(
				log::category::general,
				"fluid: trace wrote {}, {} profile rows, hash {:#018x}",
				written->path.generic_display_string(),
				d.sink->profiles.size(),
				written->hash
			);
		}
	}

	if (!d.scene) {
		return;
	}

	const auto written = write_run_trace(*d.sink);
	if (!written) {
		log::println(
			log::level::error,
			log::category::general,
			"fluid: could not write the run record beside {}: {}",
			d.sink->stem.generic_display_string(),
			written.error()
		);
	}
	else {
		log::println(
			log::category::general,
			"fluid: trace wrote {}, run record, hash {:#018x}",
			written->path.generic_display_string(),
			written->hash
		);
	}
}
