module sandbox:fluid_crate_spawner_impl;

import gse;
import std;

import :fluid_crate_spawner;
import :fluid_worlds;

auto sandbox::fluid_crate_spawner::run(gse::context& ctx, data& d, const gse::channel_read<spawn_fluid_crate_request, immerse_body_request, uncouple_body_request, release_plug_request, pin_weather_request, kick_body_request> requests_in, const gse::channel_write<gse::surface_weather::published> weather_out, const gse::channel_write<gse::physics::impulse_request> impulse_out, gse::write<gse::physics::kinematic_target_component> targets, const gse::read<gse::fluid::fluid_tank> tanks, const gse::read<gse::fluid::fluid_basin> basins, gse::write<fluid_clock_running> clocks, const gse::shared_view<gse::fluid::data> fluid_d, const gse::shared_view<gse::world_system::data> world_d) -> gse::async::task<> {
	for (const spawn_fluid_crate_request& request : requests_in.of<spawn_fluid_crate_request>()) {
		d.pending.push_back(request);
	}
	for (const pin_weather_request& request : requests_in.of<pin_weather_request>()) {
		d.weather.push_back(request);
	}
	std::uint64_t phase_start = d.weather.empty() ? 0 : d.weather.front().from_tick;
	for (const pin_weather_request& phase : d.weather) {
		const std::uint64_t clock = fluid_d.basin_clock;
		if (clock >= phase_start && clock < phase_start + phase.ticks) {
			weather_out.push<gse::surface_weather::published>(phase.weather);
			break;
		}
		phase_start += phase.ticks;
	}
	for (const immerse_body_request& request : requests_in.of<immerse_body_request>()) {
		ctx.add_component<gse::fluid::immersed_body>(request.target, request.body);
		ctx.add_component<gse::fluid::immersion>(request.target, {});
		for (const gse::id part : request.passthrough) {
			ctx.add_component<gse::fluid::fluid_passthrough>(part, {});
		}
	}
	for (const uncouple_body_request& request : requests_in.of<uncouple_body_request>()) {
		ctx.remove_component<gse::fluid::fluid_coupled>(request.target);
	}
	for (const release_plug_request& request : requests_in.of<release_plug_request>()) {
		if (auto* target = targets.find(request.target)) {
			target->position = request.position;
		}
		ctx.add_component<gse::fluid::fluid_passthrough>(request.target, {});
	}

	const gse::time step = gse::system_clock::fixed_dt<gse::time>() * static_cast<float>(
		gse::system_clock::fixed_steps_this_frame()
	);
	for (const tow& towed : d.tows) {
		if (auto* target = targets.find(towed.owner)) {
			target->position += towed.velocity * step;
		}
	}

	const std::optional<std::uint64_t> ticks = fluid_d.released_ticks;
	const auto mark_running = [&](const std::span<const gse::id> owners, const std::uint64_t tick) {
		for (const gse::id owner : owners) {
			if (auto* clock = clocks.find(owner)) {
				clock->tick = tick;
			}
			else {
				ctx.add_component<fluid_clock_running>(owner, { .tick = tick });
			}
		}
	};
	if (ticks) {
		mark_running(tanks.owner_ids(), *ticks);
	}
	if (fluid_d.basin_clock > 0) {
		mark_running(basins.owner_ids(), fluid_d.basin_clock);
	}
	d.kicks.append_range(requests_in.of<kick_body_request>());
	std::erase_if(
		d.kicks,
		[&](const kick_body_request& kick) {
			if (!ticks || *ticks < kick.at_tick) {
				return false;
			}
			impulse_out.push<gse::physics::impulse_request>({
				.target = kick.target,
				.impulse = kick.impulse,
			});
			return true;
		}
	);
	auto* scene = world_d.active_scene_ptr;
	if (d.pending.empty() || !ticks || scene == nullptr) {
		return {};
	}

	const gse::scene::mutation_scope _(ctx);
	std::erase_if(
		d.pending,
		[&](const spawn_fluid_crate_request& request) {
			if (*ticks < request.at_tick) {
				return false;
			}
			const gse::id owner = spawn_fluid_crate(*scene, request.crate, d.spawned++);
			if (request.crate.tow) {
				d.tows.push_back({ .owner = owner, .velocity = *request.crate.tow });
			}
			return true;
		}
	);
	return {};
}
