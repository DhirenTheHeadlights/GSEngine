module gse.weather:climate_impl;

import std;

import gse.assets;
import gse.concurrency;
import gse.config;
import gse.containers;
import gse.core;
import gse.log;
import gse.math;
import gse.time;

import :benchmarks;
import :calendar;
import :climate;
import :column;
import :dynamics;
import :global_physics;
import :planet;
import :star_system;
import :surface;
import :trace;
import :transport;

gse::weather::climate::climate(const std::filesystem::path& filepath) : identifiable(config::asset_tag(filepath)), m_path(filepath) {}

auto gse::weather::climate::load(asset::load_ctx&) -> async::task<asset_result> {
	auto loaded = load_baked<baked>(m_path);
	if (!loaded) {
		co_return std::unexpected(std::move(loaded.error()));
	}
	m_baked = std::move(*loaded);
	co_return asset_result{};
}

auto gse::weather::climate::stored() const -> const baked& {
	return m_baked;
}

auto gse::weather::serialize(binary_writer& archive, climate_state& state) -> void {
	archive & state.at & state.air & state.water & state.ground;
}

auto gse::weather::serialize(binary_reader& archive, climate_state& state) -> void {
	archive & state.at & state.air & state.water & state.ground;
}

auto gse::weather::description_fingerprint(const planetary_system& system) -> std::uint64_t {
	std::ostringstream out(std::ios::binary);
	binary_writer writer(out);
	writer & system;
	return stable_id(out.view());
}

auto gse::weather::model_fingerprint_of(const model_constants& column, const dynamics_constants& dynamics, const spin_up_constants& spin, const std::uint32_t version) -> std::uint64_t {
	climate_state layout{
		.ground = {
			column_base{
				.ground = soil_ground{
					.snow = snowpack{},
				},
			},
			column_base{
				.ground = open_water_ground{
					.ice = sea_ice{
						.snow = snowpack{},
					},
				},
			},
		},
	};
	std::ostringstream out(std::ios::binary);
	binary_writer writer(out);
	writer & column & dynamics & spin & version & layout;
	return stable_id(out.view());
}

auto gse::weather::model_fingerprint() -> std::uint64_t {
	return model_fingerprint_of(model_constants{}, dynamics_constants{}, spin_up_constants{}, climate_model_version);
}

auto gse::weather::climate_is_current(const climate::baked& stored, const planetary_system& system) -> bool {
	return stored.description == description_fingerprint(system) && stored.model == model_fingerprint();
}

auto gse::weather::climate_path_of(const std::filesystem::path& planet_path) -> std::filesystem::path {
	constexpr auto planets = format_of<planet::baked>();
	constexpr auto climates = format_of<climate::baked>();
	const std::filesystem::path& root = config::baked_root_of(planet_path);
	std::filesystem::path relative = planet_path.lexically_relative(root / planets.baked_dir);
	relative.replace_extension(std::string(climates.baked_ext));
	return root / climates.baked_dir / relative;
}

auto gse::weather::climate_id_of(const planet& description) -> id {
	return find_or_generate_id(config::asset_tag(climate_path_of(description.baked_path())));
}

auto gse::weather::continued_at(const instant settled_at, const planetary_system& system, const time_t<double> start) -> instant {
	const time_t<double> year = year_of(system);
	const time_t<double> step = dynamics_constants{}.step;
	const time_t<double> settled = since_epoch(settled_at);
	const time_t<double> shifted = settled + year * std::floor((start - settled + step) / year);
	return quantity_cast<instant>(step * std::floor(shifted / step));
}

auto gse::weather::water_shares_of(const stored_water& water) -> water_shares {
	water_shares shares;
	share_of(shares, water_kind::vapour) = water.vapour;
	share_of(shares, water_kind::cloud_water) = water.cloud_water;
	share_of(shares, water_kind::cloud_ice) = water.cloud_ice;
	share_of(shares, water_kind::cloud_fraction) = water.cloud_fraction;
	return shares;
}

auto gse::weather::stored_water_of(const water_shares& water) -> stored_water {
	return {
		.vapour = share_of(water, water_kind::vapour),
		.cloud_water = share_of(water, water_kind::cloud_water),
		.cloud_ice = share_of(water, water_kind::cloud_ice),
		.cloud_fraction = share_of(water, water_kind::cloud_fraction),
	};
}

auto gse::weather::add_to_year(year_tally& tally, const budget_row& budget) -> void {
	tally.span += budget.span;
	tally.top += budget.top_net * budget.span;
	tally.ground += budget.ground_storage * budget.span;
	tally.skin_warmth += (budget.skin_temperature - melting_point()) * budget.span;
}

auto gse::weather::note_coldest_air(year_tally& tally, const global_model& model, const instant at) -> void {
	const std::vector<temperature_t<double>>& temperature = model.state.temperature;
	const auto coldest = std::ranges::min_element(temperature);
	if (tally.coldest && tally.coldest->temperature <= *coldest) {
		return;
	}
	const sphere_grid& grid = model.grid;
	const std::size_t at_level = static_cast<std::size_t>(coldest - temperature.begin());
	tally.coldest = coldest_air{
		.temperature = *coldest,
		.latitude = grid.cell_latitude[at_level / grid.columns % grid.rows],
		.layer = at_level / (grid.rows * grid.columns),
		.at = at,
	};
}

auto gse::weather::balance_of(const year_tally& tally) -> year_balance {
	return {
		.top = tally.top / tally.span,
		.ground = tally.ground / tally.span,
	};
}

auto gse::weather::balanced(const year_balance& year, const spin_up_constants& constants) -> bool {
	return abs(year.top) <= constants.settled && abs(year.ground) <= constants.settled;
}

auto gse::weather::settled_by(const std::span<const year_balance> years, const spin_up_constants& constants) -> bool {
	return years.size() >= constants.settled_years && std::ranges::all_of(years.last(constants.settled_years), [&](const year_balance& year) {
		return balanced(year, constants);
	});
}

auto gse::weather::verdict_of(const std::span<const year_balance> years, const climate_run& run, const spin_up_constants& constants) -> spin_up_verdict {
	if (const for_years* fixed = std::get_if<for_years>(&run)) {
		return years.size() >= fixed->years ? spin_up_verdict::ran_its_years : spin_up_verdict::going;
	}
	if (settled_by(years, constants)) {
		return spin_up_verdict::settled;
	}
	return years.size() >= constants.years ? spin_up_verdict::out_of_years : spin_up_verdict::going;
}

auto gse::weather::land_ice_cells_of(const global_model& model) -> std::vector<std::size_t> {
	const std::vector<cell_surface> cells = cell_surfaces_of(model.grid, model.world.surface, model_constants{}.surface);
	return std::views::iota(std::size_t{ 0 }, cells.size()) | std::views::filter([&](const std::size_t cell) {
		return cells[cell].ground == cell_ground::land_ice;
	}) | std::ranges::to<std::vector>();
}

auto gse::weather::run_folder(const climate_run& run) -> std::string_view {
	return std::holds_alternative<for_years>(run) ? "climate_run" : "climate_bake";
}

auto gse::weather::run_climate(const planetary_system& system, const climate_run& run, const row_schedule schedule, const std::filesystem::path& trace_stem) -> std::expected<std::optional<climate::baked>, std::string> {
	const dynamics_constants constants{};
	const spin_up_constants spin{};
	const instant step = quantity_cast<instant>(constants.step);
	const instant day = quantity_cast<instant>(climate_interval());
	const time_t<double> year = year_of(system);
	const time_t<double, seconds> wall_start = system_clock::now<time_t<double, seconds>>();

	global_model model = make_global_model(constants, global_world_of(system));
	moist_physics physics = start_moist_planet(moist_planet{}, model, system, schedule);
	const std::vector<std::size_t> land_ice = land_ice_cells_of(model);
	spin_up progress;
	trace_sink sink = make_trace_sink(trace_stem);
	const trace_files& files = sink.files;
	if (const for_years* fixed = std::get_if<for_years>(&run)) {
		if (fixed->heating) {
			record_heating(physics, model, heating_close::with_map);
		}
		log::println(
			log::category::general,
			"climate run: the sea is {:.1f:m} deep; the planet runs {} planet years from its start and nothing is stored, with Weather.global_schedule={} on {} threads; each day's climate goes to {} and {}, and {}",
			system.ocean.surface_layer_depth,
			fixed->years,
			schedule,
			row_threads(schedule),
			files.climate.path.generic_display_string(),
			files.budgets.path.generic_display_string(),
			fixed->heating ? std::format("each part of the year's heating by layer to {}", files.heating.path.generic_display_string()) : std::string("no heating by layer is recorded")
		);
	}
	else {
		log::println(
			log::category::general,
			"climate bake: the sea is {:.1f:m} deep; it settles when the means of {} planet years in a row are each within {:.1f:W/m^2} at the top of the atmosphere and into the sea, within {} planet years, with Weather.global_schedule={} on {} threads; each day's climate goes to {} and {}",
			system.ocean.surface_layer_depth,
			spin.settled_years,
			spin.settled,
			spin.years,
			schedule,
			row_threads(schedule),
			files.climate.path.generic_display_string(),
			files.budgets.path.generic_display_string()
		);
	}

	instant at{};
	instant next_close = day;
	instant next_map = first_sample_after(at, map_interval(system));
	instant year_end = quantity_cast<instant>(year);
	for (;;) {
		step_dynamics(model, constants, schedule);
		step_moist_physics(physics, model, since_epoch(at), constants.step, schedule);
		at += step;
		note_coldest_air(progress.tally, model, at);
		const bool closes_day = at >= next_close;
		const bool closes_year = at >= year_end;
		const bool closes_map = at >= next_map;
		if (closes_day || closes_year) {
			if (closes_day) {
				next_close += day;
			}
			close_climate(physics, model, at, sink.climate);
			add_to_year(progress.tally, sink.climate.budgets.back());
		}
		if (closes_map) {
			close_map(physics, model, at, sink.climate);
			next_map = first_sample_after(at, map_interval(system));
		}
		if (!closes_day && !closes_year && !closes_map) {
			continue;
		}
		sink.climate.overturning.clear();
		flush_trace(sink);
		if (!closes_year) {
			continue;
		}

		const year_tally& tally = progress.tally;
		const year_balance balance = balance_of(tally);
		progress.years.push_back(balance);
		year_end = quantity_cast<instant>(year * static_cast<double>(progress.years.size() + 1));
		const bool settled = settled_by(progress.years, spin);
		log::println(
			log::category::general,
			"climate bake: year {} ending at {:.0f:s}: top of the atmosphere {:.3f:W/m^2}, into the sea {:.3f:W/m^2}, mean surface {:.3f:K}, coldest air {:.2f:K} at {:.2f:deg} in layer {} on day {:.2f:d}; {} of {} land-ice cells have lost their snow; {}, {}; {:.0f:s} of wall time so far",
			progress.years.size(),
			since_epoch(at),
			balance.top,
			balance.ground,
			melting_point() + tally.skin_warmth / tally.span,
			tally.coldest->temperature,
			tally.coldest->latitude,
			tally.coldest->layer,
			since_epoch(tally.coldest->at),
			std::ranges::count_if(land_ice, [&](const std::size_t cell) {
				return !snow_of(physics.bases[cell].ground);
			}),
			land_ice.size(),
			balanced(balance, spin) ? "balanced" : "not balanced",
			settled ? "settled" : "not settled",
			system_clock::now<time_t<double, seconds>>() - wall_start
		);
		log::flush();

		switch (verdict_of(progress.years, run, spin)) {
			case spin_up_verdict::going:
				progress.tally = {};
				break;
			case spin_up_verdict::settled: {
				std::vector<column_base> ground = physics.bases;
				for (column_base& base : ground) {
					base.radiation = {};
				}
				return climate::baked{
					.description = description_fingerprint(system),
					.model = model_fingerprint(),
					.state = {
						.at = at,
						.air = model.state,
						.water = stored_water_of(physics.water),
						.ground = std::move(ground),
					},
				};
			}
			case spin_up_verdict::out_of_years:
				return std::unexpected(std::format(
					"the climate did not settle within {} planet years; its last year ended with {:.3f:W/m^2} at the top of the atmosphere and {:.3f:W/m^2} into the sea; its days are in {} and {}",
					spin.years,
					balance.top,
					balance.ground,
					files.climate.path.generic_display_string(),
					files.budgets.path.generic_display_string()
				));
			case spin_up_verdict::ran_its_years:
				log::println(
					log::category::general,
					"climate run: ran {} planet years in {:.0f:s} of wall time and stores nothing; its days are in {} and {}, its yearly maps in {}",
					progress.years.size(),
					system_clock::now<time_t<double, seconds>>() - wall_start,
					files.climate.path.generic_display_string(),
					files.budgets.path.generic_display_string(),
					files.map.path.generic_display_string()
				);
				log::flush();
				return std::nullopt;
		}
	}
}
