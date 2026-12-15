export module sandbox:fluid_crate_spawner;

import gse;
import std;

import :fluid_worlds;

export namespace sandbox {
	struct spawn_fluid_crate_request {
		fluid_crate crate;
		std::uint64_t at_tick = 0;
	};

	struct pin_weather_request {
		gse::surface_weather::published weather;
		std::uint64_t from_tick = 0;
		std::uint64_t ticks = 0;
	};

	struct immerse_body_request {
		gse::id target;
		gse::fluid::immersed_body body;
		std::vector<gse::id> passthrough;
	};

	struct uncouple_body_request {
		gse::id target;
	};

	struct release_plug_request {
		gse::id target;
		gse::vec3<gse::position> position;
	};

	struct kick_body_request {
		gse::id target;
		gse::vec3<gse::impulse> impulse;
		std::uint64_t at_tick = 0;
	};

	struct fluid_clock_running {
		std::uint64_t tick = 0;
	};
}

export namespace sandbox::fluid_crate_spawner {
	struct tow {
		gse::id owner;
		gse::vec3<gse::velocity> velocity;
	};

	struct [[= gse::system_state<"FluidCrateSpawner">{}]] data {
		std::vector<spawn_fluid_crate_request> pending;
		std::vector<tow> tows;
		std::vector<pin_weather_request> weather;
		std::vector<kick_body_request> kicks;
		std::size_t spawned = 0;
	};

	[[= gse::system_run<>{}]]
	auto run(
		gse::context& ctx,
		data& d,
		gse::channel_read<spawn_fluid_crate_request, immerse_body_request, uncouple_body_request, release_plug_request, pin_weather_request, kick_body_request> requests_in,
		gse::channel_write<gse::surface_weather::published> weather_out,
		gse::channel_write<gse::physics::impulse_request> impulse_out,
		gse::write<gse::physics::kinematic_target_component> targets,
		gse::read<gse::fluid::fluid_tank> tanks,
		gse::read<gse::fluid::fluid_basin> basins,
		gse::write<fluid_clock_running> clocks,
		gse::shared_view<gse::fluid::data> fluid_d,
		gse::shared_view<gse::world_system::data> world_d
	) -> gse::async::task<>;
}
