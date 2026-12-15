module sandbox:fluid_scenarios_impl;

import gse;
import gse.scenario;
import std;

import :dev_spawn_system;
import :fluid_crate_spawner;
import :fluid_worlds;
import :scenario_camera;
import :scenarios;

namespace sandbox::scenarios {
	constexpr int fluid_seam_frames = 600;
	constexpr int fluid_tank_ticks = 610;
	constexpr std::uint64_t fluid_sweep_spawn_frames = 4;
	constexpr int fluid_dam_ticks = 50;
	constexpr int fluid_viscous_dam_ticks = 610;
	constexpr int fluid_obstacle_ticks = 610;
	constexpr int fluid_crate_settle_ticks = 120;
	constexpr int fluid_crate_ticks = 610;
	constexpr int fluid_wake_ticks = 60;
	constexpr std::size_t fluid_wake_blocks = 5;
	constexpr int fluid_bump_ticks = 7200;
	constexpr int fluid_spill_ticks = 7200;
	constexpr int fluid_missing_liquid_ticks = 60;
	constexpr int fluid_slosh_ticks = 36000;
	constexpr int fluid_rest_ticks = 600;
	constexpr int fluid_exchange_drop_tick = 30;
	constexpr int fluid_exchange_ticks = 600;
	constexpr std::uint32_t fluid_poisoned_particles = 64;
	constexpr std::uint32_t fluid_absorb_poisoned_particles = 19200;
	constexpr int fluid_two_liquids_drop_tick = 1500;
	constexpr int fluid_two_liquids_ticks = 2100;
	constexpr std::uint64_t fluid_snow_ticks = 1200;
	constexpr std::uint64_t fluid_melt_ticks = 1200;
	constexpr std::uint64_t fluid_cost_drop_tick = 150;
	constexpr std::uint64_t fluid_cost_frames = 880;
	constexpr std::uint64_t fluid_cost_trace_ticks = 600;
	constexpr std::uint64_t fluid_cost_open_ticks = 230;
	constexpr std::uint64_t fluid_cost_closed_ticks = 190;
	constexpr std::uint64_t fluid_cost_exit_margin = 5;
	constexpr int fluid_game_dam_ticks = 100;
	constexpr std::uint64_t fluid_release_second_tick = 700;
	constexpr std::uint64_t fluid_release_cross_tick = 120;
	constexpr std::uint64_t fluid_release_ticks = 1500;
	constexpr std::uint64_t fluid_game_cost_still_frame = 200;
	constexpr std::uint64_t fluid_game_cost_open_still_frame = 160;

	struct cost_still {
		std::string_view folder;
		std::uint64_t frame = 0;
	};

	struct cost_script {
		std::optional<std::uint64_t> drop_tick;
		std::uint64_t frames = 0;
		std::uint64_t trace_ticks = 0;
		std::optional<cost_still> still;
	};

	struct cost_view {
		fluid_crate crate;
		gse::vec3<gse::position> target;
		gse::length distance;
		gse::length height;
	};

	auto cost_run(
		gse::scenario::context& ctx,
		cost_script script,
		cost_view view
	) -> gse::async::task<>;

	auto lab_cost_view() -> cost_view;

	auto pool_cost_view(
		gse::scenario::context& ctx
	) -> std::optional<cost_view>;

	auto game_cost_run(
		gse::scenario::context& ctx,
		cost_script script
	) -> gse::async::task<>;

	auto game_cost_open(
		gse::scenario::context& ctx,
		std::string_view stills
	) -> gse::async::task<>;

	auto tank_spacing(
		gse::scenario::context& ctx
	) -> std::optional<gse::length_t<double>>;

	auto scaled_ticks(
		int ticks,
		gse::length_t<double> spacing
	) -> std::uint64_t;

	auto spawned_fluid(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	using crate_layout = fluid_crate (*)(gse::length_t<double>);

	auto request_exchange_drop(
		gse::scenario::context& ctx,
		crate_layout crate
	) -> std::optional<std::uint64_t>;

	auto exchange_drop(
		gse::scenario::context& ctx,
		crate_layout crate
	) -> gse::async::task<>;

	auto request_release_drop(
		gse::scenario::context& ctx,
		crate_layout crate
	) -> std::optional<gse::length_t<double>>;

	auto rested_then_joined(
		gse::scenario::context& ctx,
		crate_layout second,
		std::uint64_t at_tick
	) -> gse::async::task<>;

	auto plinth_run(
		gse::scenario::context& ctx,
		fluid_crate crate
	) -> gse::async::task<>;

	struct basin_sky {
		gse::velocity_t<double> rain;
		gse::velocity_t<double> snow;
		gse::velocity_t<double> melt;
		gse::velocity_t<double> evaporation;
		gse::temperature_t<double> air;
	};

	struct pinned_phase {
		basin_sky sky;
		std::uint64_t ticks = 0;
	};

	struct weather_site {
		std::string_view name;
		gse::vec3<gse::position_t<double>> origin;
		gse::area_t<double> extent;
	};

	auto rain_basin_site() -> weather_site;

	auto showcase_site() -> weather_site;

	auto game_rain_site() -> weather_site;

	auto two_liquids_rain_site() -> weather_site;

	auto basin_weather(
		const weather_site& site,
		const basin_sky& sky
	) -> gse::surface_weather::published;

	auto pin_phases(
		gse::scenario::context& ctx,
		const weather_site& site,
		std::span<const pinned_phase> phases
	) -> std::uint64_t;

	auto weathered_basin(
		gse::scenario::context& ctx,
		const weather_site& site,
		std::span<const pinned_phase> phases
	) -> gse::async::task<>;

	auto ceiling_site() -> weather_site;

	const std::array ceiling_phases{
		pinned_phase{
			.sky = { .rain = gse::meters_per_second(1.0e-3), .air = gse::celsius(12.0) },
			.ticks = 600,
		},
	};

	struct shower {
		std::string_view name;
		basin_sky sky;
	};

	constexpr int fluid_shower_frames = 300;

	const std::array showers{
		shower{
			.name = "rain_1mm_h",
			.sky = { .rain = gse::millimeters_per_hour(1.0), .air = gse::celsius(12.0) },
		},
		shower{
			.name = "rain_2mm_h",
			.sky = { .rain = gse::millimeters_per_hour(2.0), .air = gse::celsius(12.0) },
		},
		shower{
			.name = "rain_4mm_h",
			.sky = { .rain = gse::millimeters_per_hour(4.0), .air = gse::celsius(12.0) },
		},
		shower{
			.name = "snow_1mm_h",
			.sky = { .snow = gse::millimeters_per_hour(1.0), .air = gse::celsius(-3.0) },
		},
	};

	auto shower_wind() -> gse::vec2<gse::velocity_t<double>>;

	struct render_still {
		std::string_view name;
		pinned_phase phase;
	};

	const std::array cover_stills{
		render_still{
			.name = "dry",
			.phase = { .sky = { .air = gse::celsius(12.0) }, .ticks = 300 },
		},
		render_still{
			.name = "wet",
			.phase = {
				.sky = { .rain = gse::millimeters_per_hour(4.0), .air = gse::celsius(12.0) },
				.ticks = 600,
			},
		},
		render_still{
			.name = "snow",
			.phase = {
				.sky = { .snow = gse::meters_per_second(2.0e-4), .air = gse::celsius(-2.0) },
				.ticks = 1200,
			},
		},
		render_still{
			.name = "puddle",
			.phase = {
				.sky = { .melt = gse::meters_per_second(2.0e-4), .air = gse::celsius(-0.5) },
				.ticks = 1200,
			},
		},
	};

	constexpr std::uint64_t render_still_lead = 5;

	const std::array two_liquid_stills{
		std::pair{ std::string_view("pools"), std::uint64_t{ 1450 } },
		std::pair{ std::string_view("particles"), std::uint64_t{ 1540 } },
		std::pair{ std::string_view("settled"), std::uint64_t{ 1800 } },
	};

	const std::array region_stills{
		std::pair{ std::string_view("splash"), std::uint64_t{ 110 } },
		std::pair{ std::string_view("calm"), std::uint64_t{ 200 } },
		std::pair{ std::string_view("closed"), std::uint64_t{ 400 } },
	};

	constexpr std::uint64_t region_sweep_first = 60;
	constexpr std::uint64_t region_sweep_last = 240;

	auto film_region(
		gse::scenario::context& ctx,
		std::string_view scenario,
		std::span<const std::pair<std::string_view, std::uint64_t>> stills
	) -> gse::async::task<>;

	auto render_camera(
		gse::scenario::context& ctx,
		const gse::vec3<gse::position>& target,
		gse::length distance,
		gse::length height
	) -> void;

	struct still_view {
		gse::vec3<gse::position> target;
		gse::length distance;
		gse::length height;
	};

	auto film_stills(
		gse::scenario::context& ctx,
		std::string_view scenario,
		still_view view,
		std::span<const std::pair<std::string_view, std::uint64_t>> stills,
		std::uint64_t frames
	) -> gse::async::task<>;

	auto basin_run(
		gse::scenario::context& ctx,
		int ticks
	) -> gse::async::task<>;

	auto seam_rain() -> gse::surface_weather::published;

	auto pinned_weather(
		gse::scenario::context& ctx,
		gse::surface_weather::published weather,
		int frames
	) -> gse::async::task<>;

	auto clock_running(
		const gse::scenario::context& ctx
	) -> bool;

	auto fluid_tick(
		const gse::scenario::context& ctx
	) -> std::uint64_t;

	auto until_tick(
		gse::scenario::context& ctx,
		std::uint64_t tick
	) -> gse::async::task<>;

	auto report_clock(
		gse::scenario::context& ctx,
		std::optional<std::uint64_t> waited
	) -> void;

	auto fluid_clock(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	auto resume_at(
		gse::scenario::context& ctx,
		std::uint64_t frame
	) -> gse::async::task<>;

	auto released_column(
		gse::scenario::context& ctx,
		int ticks
	) -> gse::async::task<>;

	auto swept_tank(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	auto crate_drop(
		gse::scenario::context& ctx,
		std::optional<gse::density> density
	) -> gse::async::task<>;

	auto immerse_player(
		gse::scenario::context& ctx
	) -> bool;

	auto immersed_player(
		gse::scenario::context& ctx,
		std::uint64_t spawn_tick,
		std::uint64_t last_tick
	) -> gse::async::task<>;

	auto player_wade(
		gse::scenario::context& ctx,
		std::uint64_t spawn_tick
	) -> gse::async::task<>;

	constexpr gse::fluid::immersed_body player_body{
		.body_density = gse::kilograms_per_cubic_meter(985.f),
		.width = gse::meters(0.4f),
	};

	struct player_dive {
		std::string_view scenario;
		std::uint64_t run_frames = 0;
		std::uint64_t stand_frames = 0;
		std::span<const std::pair<std::string_view, std::uint64_t>> stills;
		std::optional<std::string_view> impact_still;
		bool filmed = false;
	};

	auto dive_player(
		gse::scenario::context& ctx,
		player_dive dive
	) -> gse::async::task<>;

	const std::array splash_stills{
		std::pair{ std::string_view("entry"), std::uint64_t{ 54 } },
		std::pair{ std::string_view("crossing"), std::uint64_t{ 63 } },
		std::pair{ std::string_view("exit"), std::uint64_t{ 73 } },
		std::pair{ std::string_view("closed"), splash_run_frames + dive_stand_frames - 10 },
	};

	constexpr std::uint64_t drop_open_tick = 900;

	const std::array drop_stills{
		std::pair{ std::string_view("open"), drop_open_tick - player_entered_tick(player_spawn_tick) },
		std::pair{ std::string_view("settled"), std::uint64_t{ 300 } },
		std::pair{ std::string_view("c0400"), std::uint64_t{ 400 } },
		std::pair{ std::string_view("c0450"), std::uint64_t{ 450 } },
		std::pair{ std::string_view("c0500"), std::uint64_t{ 500 } },
		std::pair{ std::string_view("c0550"), std::uint64_t{ 550 } },
		std::pair{ std::string_view("c0600"), std::uint64_t{ 600 } },
		std::pair{ std::string_view("c0650"), std::uint64_t{ 650 } },
		std::pair{ std::string_view("c0700"), std::uint64_t{ 700 } },
		std::pair{ std::string_view("c0750"), std::uint64_t{ 750 } },
		std::pair{ std::string_view("c0800"), std::uint64_t{ 800 } },
		std::pair{ std::string_view("c0850"), std::uint64_t{ 850 } },
		std::pair{ std::string_view("c0900"), std::uint64_t{ 900 } },
		std::pair{ std::string_view("closed"), drop_run_frames + dive_stand_frames - 10 },
	};

	constexpr std::uint64_t showcase_drop_tick = 3000;
	constexpr std::uint64_t showcase_drop_span = 400;
	constexpr std::uint64_t showcase_player_tick = 3601;
	constexpr std::uint64_t showcase_still_frames = 30;

	const std::array showcase_phases{
		pinned_phase{ .sky = { .air = gse::celsius(12.0) }, .ticks = 480 },
		pinned_phase{
			.sky = {
				.rain = gse::meters_per_second(1.0e-3),
				.evaporation = gse::millimeters_per_hour(2.0),
				.air = gse::celsius(12.0),
			},
			.ticks = 1800,
		},
		pinned_phase{
			.sky = { .evaporation = gse::millimeters_per_hour(2.0), .air = gse::celsius(12.0) },
			.ticks = 2400,
		},
		pinned_phase{
			.sky = { .snow = gse::meters_per_second(2.0e-4), .air = gse::celsius(-2.0) },
			.ticks = 1200,
		},
	};

	const std::array game_rain_phases{
		pinned_phase{
			.sky = { .rain = gse::meters_per_second(4.0e-3), .air = gse::celsius(12.0) },
			.ticks = 480,
		},
		pinned_phase{ .sky = { .air = gse::celsius(12.0) }, .ticks = 100 },
		pinned_phase{
			.sky = {
				.rain = gse::meters_per_second(4.0e-3),
				.snow = gse::meters_per_second(2.0e-4),
				.melt = gse::meters_per_second(1.0e-4),
				.air = gse::celsius(12.0),
			},
			.ticks = 250,
		},
		pinned_phase{ .sky = { .air = gse::celsius(12.0) }, .ticks = 550 },
	};

	struct timed_drop {
		crate_layout crate;
		std::uint64_t at_tick = 0;
	};

	constexpr std::array game_rain_drops{
		timed_drop{ .crate = &resting_crate, .at_tick = 150 },
		timed_drop{ .crate = &joining_crate, .at_tick = 450 },
		timed_drop{ .crate = &stacking_crate, .at_tick = 750 },
	};

	const std::array two_liquids_rain_phases{
		pinned_phase{ .sky = { .air = gse::celsius(12.0) }, .ticks = 1320 },
		pinned_phase{
			.sky = { .rain = gse::meters_per_second(1.0e-3), .air = gse::celsius(12.0) },
			.ticks = 300,
		},
		pinned_phase{ .sky = { .air = gse::celsius(12.0) }, .ticks = 360 },
	};

	struct showcase_view {
		std::string_view name;
		gse::vec3<gse::position> target;
		gse::length distance;
		gse::length height;
		gse::angle bearing;
	};

	auto showcase_views() -> std::array<showcase_view, 5>;

	auto request_showcase(
		gse::scenario::context& ctx,
		std::uint64_t span
	) -> std::optional<std::uint64_t>;

	auto film_showcase(
		gse::scenario::context& ctx,
		std::string_view scenario,
		std::uint64_t span
	) -> gse::async::task<>;

	constexpr std::uint64_t flood_frames = 1200;
	constexpr std::uint64_t flood_dolly_frames = 240;
	constexpr std::uint64_t flood_crate_tick = 1;

	const std::array flood_stills{
		std::pair{ std::string_view("release"), std::uint64_t{ 30 } },
		std::pair{ std::string_view("pillars"), std::uint64_t{ 90 } },
		std::pair{ std::string_view("ramp"), std::uint64_t{ 180 } },
		std::pair{ std::string_view("slosh"), std::uint64_t{ 500 } },
		std::pair{ std::string_view("settled"), std::uint64_t{ 1150 } },
	};

	auto flood_camera(
		std::uint64_t frame
	) -> gse::camera::target;

	auto film_flood(
		gse::scenario::context& ctx,
		std::string_view scenario,
		std::span<const std::pair<std::string_view, std::uint64_t>> stills
	) -> gse::async::task<>;

	constexpr std::uint64_t goldberg_frames = 1200;
	constexpr std::uint64_t goldberg_pose_period = 30;
	constexpr std::uint64_t goldberg_link_period = 5;
	constexpr std::uint64_t goldberg_domino_trace_first = 120;
	constexpr std::uint64_t goldberg_domino_trace_last = 460;
	constexpr std::uint64_t goldberg_crate_trace_first = 430;
	constexpr std::uint64_t goldberg_crate_trace_last = 600;
	constexpr std::uint64_t goldberg_crate_handoff_frames = 3;
	constexpr gse::length goldberg_lever_half_thickness = gse::meters(0.015f);
	constexpr gse::length goldberg_float_half_depth = gse::meters(0.05f);
	constexpr gse::length goldberg_pillar_reach = gse::meters(0.28f);
	constexpr gse::angle goldberg_float_drop_tilt = gse::degrees(10.f);
	constexpr std::uint64_t goldberg_ready_cap_frames = 600;
	constexpr std::uint64_t goldberg_ready_margin_frames = 5;

	auto goldberg_meshes_ready(
		gse::scenario::context& ctx
	) -> bool;

	const std::array goldberg_stills{
		std::pair{ std::string_view("start"), std::uint64_t{ 0 } },
		std::pair{ std::string_view("pour"), std::uint64_t{ 60 } },
		std::pair{ std::string_view("tip"), std::uint64_t{ 140 } },
		std::pair{ std::string_view("dominoes"), std::uint64_t{ 240 } },
		std::pair{ std::string_view("overflow"), std::uint64_t{ 330 } },
		std::pair{ std::string_view("lever"), std::uint64_t{ 395 } },
		std::pair{ std::string_view("crate"), std::uint64_t{ 445 } },
		std::pair{ std::string_view("splash"), std::uint64_t{ 500 } },
	};

	struct goldberg_key {
		std::uint64_t frame = 0;
		gse::vec3<gse::position> target;
		gse::angle bearing;
	};

	auto goldberg_keys() -> std::array<goldberg_key, 8>;

	auto goldberg_camera(
		std::uint64_t frame
	) -> gse::camera::target;

	auto goldberg_sun(
	) -> gse::renderer::atmosphere::sun_request;

	auto film_goldberg(
		gse::scenario::context& ctx,
		std::string_view scenario,
		std::span<const std::pair<std::string_view, std::uint64_t>> stills,
		bool record
	) -> gse::async::task<>;

	constexpr gse::force lever_probe_force = gse::newtons(1.5f);

	struct lever_probe_body {
		goldberg_lever_rig probe;
		gse::id id;
		gse::quat rest;
		gse::torque torque;
		gse::inertia inertia;
		gse::angular_stiffness restoring;
	};

	auto lever_probe_body_of(
		const goldberg_lever_rig& probe,
		gse::id id,
		const gse::quat& rest
	) -> lever_probe_body;

	auto lever_probe_turned(
		const lever_probe_body& body,
		const gse::quat& now
	) -> gse::angle;

	auto lever_probe_predicted(
		const lever_probe_body& body,
		gse::time t
	) -> gse::angle;

	auto lever_probe_push(
		const lever_probe_body& body,
		const gse::quat& now,
		gse::time dt
	) -> gse::physics::impulse_request;
}

auto sandbox::scenarios::lever_probe_body_of(const goldberg_lever_rig& probe, const gse::id id, const gse::quat& rest) -> lever_probe_body {
	const gse::mass m = gse::kilograms_per_cubic_meter(150.f) * probe.size.x() * probe.size.y() * probe.size.z();
	const gse::length reach = gse::magnitude(probe.center - probe.pivot);
	const gse::length arm = reach + gse::magnitude(probe.tip);
	const gse::length span = gse::meters(0.87f);
	const gse::length thin = gse::meters(0.03f);
	const bool upright = probe.axis.y() > 0.5f;
	return {
		.probe = probe,
		.id = id,
		.rest = rest,
		.torque = gse::quantity_cast<gse::torque>(lever_probe_force * arm / gse::rad),
		.inertia = gse::quantity_cast<gse::inertia>(
			m * ((span * span + thin * thin) / 12.f + reach * reach) / (gse::rad * gse::rad)
		),
		.restoring = upright ? gse::angular_stiffness{} : gse::quantity_cast<gse::angular_stiffness>(m * gse::meters_per_second_squared(9.81f) * reach / (gse::rad * gse::rad)),
	};
}

auto sandbox::scenarios::lever_probe_turned(const lever_probe_body& body, const gse::quat& now) -> gse::angle {
	const gse::vec3<gse::angle> d = gse::difference_axis_angle(body.rest, now);
	return d.x() * body.probe.axis.x() + d.y() * body.probe.axis.y() + d.z() * body.probe.axis.z();
}

auto sandbox::scenarios::lever_probe_predicted(const lever_probe_body& body, const gse::time t) -> gse::angle {
	if (body.restoring == gse::angular_stiffness{}) {
		return body.torque / body.inertia * t * t * 0.5f;
	}
	const float phase = std::sqrt(body.restoring / body.inertia * t * t);
	return body.torque / body.restoring * (1.f - std::cos(phase));
}

auto sandbox::scenarios::lever_probe_push(const lever_probe_body& body, const gse::quat& now, const gse::time dt) -> gse::physics::impulse_request {
	const gse::vec3<gse::displacement> r = gse::rotate_vector(now, body.probe.tip);
	const gse::vec3<gse::impulse> j = gse::rotate_vector(now, body.probe.push) * (lever_probe_force * dt);
	return { .target = body.id, .impulse = j, .angular_impulse = gse::cross(r, j) / gse::rad };
}

auto sandbox::scenarios::seam_rain() -> gse::surface_weather::published {
	return {
		.site = gse::find_or_generate_id("FluidSeam Site"),
		.origin = gse::vec3<gse::position_t<double>>(
			gse::meters(0.0),
			gse::meters(0.0),
			gse::meters(0.0)
		),
		.extent = gse::meters(100.0) * gse::meters(100.0),
		.rain = gse::millimeters_per_hour(5.0),
		.evaporation_potential = gse::millimeters_per_hour(0.1),
		.infiltration = gse::millimeters_per_hour(1.0),
		.drop_size = gse::millimeters(1.0),
		.kind = gse::surface_weather::precipitation::rain,
		.air_temperature = gse::temperature_t<double>(gse::kelvins(285.0)),
		.skin_temperature = gse::temperature_t<double>(gse::kelvins(284.0)),
		.visibility = gse::kilometers(8.0),
	};
}

auto sandbox::scenarios::rain_basin_site() -> weather_site {
	return {
		.name = "FluidRainBasin Site",
		.origin = gse::vec3<gse::position_t<double>>(
			gse::meters(0.0),
			gse::meters(0.0),
			gse::meters(-12.0)
		),
		.extent = gse::meters(3.0) * gse::meters(24.0),
	};
}

auto sandbox::scenarios::ceiling_site() -> weather_site {
	return {
		.name = "FluidCeiling Site",
		.origin = gse::vec3<gse::position_t<double>>(
			gse::meters(0.2),
			gse::meters(0.0),
			gse::meters(0.2)
		),
		.extent = gse::meters(0.4) * gse::meters(0.4),
	};
}

auto sandbox::scenarios::showcase_site() -> weather_site {
	return {
		.name = "FluidShowcase Site",
		.origin = gse::vec3<gse::position_t<double>>(
			gse::meters(1.5),
			gse::meters(0.0),
			gse::meters(-12.0)
		),
		.extent = gse::meters(6.0) * gse::meters(24.0),
	};
}

auto sandbox::scenarios::game_rain_site() -> weather_site {
	return {
		.name = "FluidGameRain Site",
		.origin = gse::vec3<gse::position_t<double>>(
			gse::meters(2.0),
			gse::meters(0.0),
			gse::meters(2.0)
		),
		.extent = gse::meters(4.0) * gse::meters(4.0),
	};
}

auto sandbox::scenarios::two_liquids_rain_site() -> weather_site {
	return {
		.name = "FluidTwoLiquidsRain Site",
		.origin = gse::vec3<gse::position_t<double>>(
			gse::meters(0.5),
			gse::meters(0.0),
			gse::meters(0.5)
		),
		.extent = gse::meters(1.0) * gse::meters(1.0),
	};
}

auto sandbox::scenarios::basin_weather(const weather_site& site, const basin_sky& sky) -> gse::surface_weather::published {
	return {
		.site = gse::find_or_generate_id(site.name),
		.origin = site.origin,
		.extent = site.extent,
		.rain = sky.rain,
		.snow = sky.snow,
		.evaporation_potential = sky.evaporation,
		.melt = sky.melt,
		.drop_size = gse::millimeters(2.0),
		.kind = sky.snow > gse::velocity_t<double>{} ? gse::surface_weather::precipitation::snow : sky.rain > gse::velocity_t<double>{} ? gse::surface_weather::precipitation::rain : gse::surface_weather::precipitation::none,
		.air_temperature = sky.air,
		.skin_temperature = sky.air,
		.visibility = gse::kilometers(2.0),
	};
}

auto sandbox::scenarios::pinned_weather(gse::scenario::context& ctx, const gse::surface_weather::published weather, const int frames) -> gse::async::task<> {
	for (int frame = 0; frame < frames; ++frame) {
		ctx.channels().push<gse::surface_weather::published>(weather);
		co_await gse::scenario::wait_frames(ctx, 1);
	}
}

auto sandbox::scenarios::fluid_seam_probe(gse::scenario::context& ctx) -> gse::async::task<> {
	co_await gse::scenario::wait_settled(ctx);

	ctx.expect_eq(ctx.owners<gse::fluid::fluid_source>().size(), std::size_t{ 1 });
	ctx.expect_eq(ctx.owners<gse::fluid::fluid_drain>().size(), std::size_t{ 1 });

	co_await pinned_weather(ctx, seam_rain(), fluid_seam_frames);
}

auto sandbox::scenarios::clock_running(const gse::scenario::context& ctx) -> bool {
	return !ctx.owners<fluid_clock_running>().empty();
}

auto sandbox::scenarios::report_clock(gse::scenario::context& ctx, const std::optional<std::uint64_t> waited) -> void {
	if (ctx.expect(waited.has_value())) {
		gse::log::println(
			gse::log::category::general,
			"fluid_scenarios: the fluid clock started {} frames after the scenario began waiting for it",
			*waited
		);
	}
}

auto sandbox::scenarios::fluid_tick(const gse::scenario::context& ctx) -> std::uint64_t {
	const std::span<const gse::id> basins = ctx.owners<gse::fluid::fluid_basin>();
	if (basins.size() != 1) {
		return 0;
	}
	const auto* clock = ctx.try_component<fluid_clock_running>(basins.front());
	return clock ? clock->tick : 0;
}

auto sandbox::scenarios::until_tick(gse::scenario::context& ctx, const std::uint64_t tick) -> gse::async::task<> {
	co_await fluid_clock(ctx);
	const std::uint64_t now = fluid_tick(ctx);
	if (!ctx.expect(now <= tick)) {
		gse::log::println(
			gse::log::level::error,
			"fluid_scenarios: the scenario reached fluid tick {} after its schedule was due at tick {}, so everything it drives would run offset",
			now,
			tick
		);
		co_return;
	}
	if (now < tick) {
		co_await gse::scenario::wait_frames(ctx, tick - now);
	}
	ctx.expect_eq(fluid_tick(ctx), tick);
}

auto sandbox::scenarios::fluid_clock(gse::scenario::context& ctx) -> gse::async::task<> {
	std::uint64_t waited = 0;
	while (!clock_running(ctx) && waited < static_cast<std::uint64_t>(fluid_clock_allowance_frames)) {
		co_await gse::scenario::wait_frames(ctx, 1);
		++waited;
	}
	report_clock(ctx, clock_running(ctx) ? std::optional(waited) : std::nullopt);
}

auto sandbox::scenarios::resume_at(gse::scenario::context& ctx, const std::uint64_t frame) -> gse::async::task<> {
	if (ctx.frame() < frame) {
		co_await gse::scenario::wait_frames(ctx, frame - ctx.frame());
	}
}

auto sandbox::scenarios::released_column(gse::scenario::context& ctx, const int ticks) -> gse::async::task<> {
	co_await gse::scenario::wait_settled(ctx);

	ctx.expect_eq(ctx.owners<gse::fluid::fluid_tank>().size(), std::size_t{ 1 });
	ctx.expect_eq(ctx.owners<gse::fluid::fluid_block>().size(), std::size_t{ 1 });

	ctx.channels().push<gse::fluid::trace_span_request>({
		.ticks = static_cast<std::uint64_t>(ticks),
	});
	co_await fluid_clock(ctx);
	co_await gse::scenario::wait_frames(
		ctx,
		static_cast<std::uint64_t>(ticks + fluid_trace_tail_frames)
	);
}

auto sandbox::scenarios::tank_spacing(gse::scenario::context& ctx) -> std::optional<gse::length_t<double>> {
	const std::span<const gse::fluid::fluid_tank> tanks = ctx.components<gse::fluid::fluid_tank>();
	if (!ctx.expect(tanks.size() == 1)) {
		return std::nullopt;
	}
	return tanks.front().spacing;
}

auto sandbox::scenarios::scaled_ticks(const int ticks, const gse::length_t<double> spacing) -> std::uint64_t {
	return static_cast<std::uint64_t>(
		std::llround(static_cast<double>(ticks) * std::sqrt(particle_scale(spacing)))
	);
}

auto sandbox::scenarios::spawned_fluid(gse::scenario::context& ctx) -> gse::async::task<> {
	co_await gse::scenario::wait_settled(ctx);
	co_await gse::scenario::wait_frames(ctx, fluid_sweep_spawn_frames);
}

auto sandbox::scenarios::crate_drop(gse::scenario::context& ctx, const std::optional<gse::density> density) -> gse::async::task<> {
	co_await gse::scenario::wait_settled(ctx);

	ctx.expect_eq(ctx.owners<gse::fluid::fluid_block>().size(), std::size_t{ 1 });
	const std::optional<gse::length_t<double>> spacing = tank_spacing(ctx);
	if (!spacing) {
		co_return;
	}
	const std::uint64_t settle = scaled_ticks(fluid_crate_settle_ticks, *spacing);
	const std::uint64_t span = settle + scaled_ticks(fluid_crate_ticks, *spacing);

	ctx.channels().push<gse::fluid::fluid_release_request>({});
	ctx.channels().push<gse::fluid::trace_span_request>({ .ticks = span });
	if (density) {
		ctx.channels().push<spawn_fluid_crate_request>({
			.crate = dropped_crate(*density, *spacing),
			.at_tick = settle,
		});
	}
	co_await fluid_clock(ctx);
	co_await gse::scenario::wait_frames(ctx, span + fluid_trace_tail_frames);
}

auto sandbox::scenarios::fluid_game_crate_still(gse::scenario::context& ctx) -> gse::async::task<> {
	co_await spawned_fluid(ctx);
	co_await crate_drop(ctx, std::nullopt);
}

auto sandbox::scenarios::fluid_game_crate_500(gse::scenario::context& ctx) -> gse::async::task<> {
	co_await spawned_fluid(ctx);
	co_await crate_drop(ctx, gse::kilograms_per_cubic_meter(500.f));
}

auto sandbox::scenarios::fluid_crate_still(gse::scenario::context& ctx) -> gse::async::task<> {
	co_await crate_drop(ctx, std::nullopt);
}

auto sandbox::scenarios::fluid_crate_water_500(gse::scenario::context& ctx) -> gse::async::task<> {
	co_await crate_drop(ctx, gse::kilograms_per_cubic_meter(500.f));
}

auto sandbox::scenarios::fluid_crate_water_2000(gse::scenario::context& ctx) -> gse::async::task<> {
	co_await crate_drop(ctx, gse::kilograms_per_cubic_meter(2000.f));
}

auto sandbox::scenarios::fluid_crate_l900_500(gse::scenario::context& ctx) -> gse::async::task<> {
	co_await crate_drop(ctx, gse::kilograms_per_cubic_meter(500.f));
}

auto sandbox::scenarios::fluid_crate_l900_2000(gse::scenario::context& ctx) -> gse::async::task<> {
	co_await crate_drop(ctx, gse::kilograms_per_cubic_meter(2000.f));
}

auto sandbox::scenarios::fluid_wake(gse::scenario::context& ctx) -> gse::async::task<> {
	co_await gse::scenario::wait_settled(ctx);

	ctx.expect_eq(ctx.owners<gse::fluid::fluid_tank>().size(), std::size_t{ 1 });
	ctx.expect_eq(ctx.owners<gse::fluid::fluid_block>().size(), fluid_wake_blocks);

	ctx.channels().push<gse::fluid::fluid_release_request>({});
	ctx.channels().push<spawn_fluid_crate_request>({ .crate = towed_crate() });
	ctx.channels().push<gse::fluid::trace_span_request>({
		.ticks = static_cast<std::uint64_t>(fluid_wake_ticks),
	});
	co_await fluid_clock(ctx);
	co_await gse::scenario::wait_frames(
		ctx,
		static_cast<std::uint64_t>(fluid_wake_ticks + fluid_trace_tail_frames)
	);
}

auto sandbox::scenarios::basin_run(gse::scenario::context& ctx, const int ticks) -> gse::async::task<> {
	co_await gse::scenario::wait_settled(ctx);

	ctx.expect_eq(ctx.owners<gse::fluid::fluid_basin>().size(), std::size_t{ 1 });

	co_await fluid_clock(ctx);
	co_await gse::scenario::wait_frames(
		ctx,
		static_cast<std::uint64_t>(ticks + fluid_trace_tail_frames)
	);
}

auto sandbox::scenarios::fluid_hf_bump(gse::scenario::context& ctx) -> gse::async::task<> {
	co_await basin_run(ctx, fluid_bump_ticks);
}

auto sandbox::scenarios::fluid_hf_basin(gse::scenario::context& ctx) -> gse::async::task<> {
	co_await basin_run(ctx, fluid_spill_ticks);
}

auto sandbox::scenarios::fluid_hf_ceiling(gse::scenario::context& ctx) -> gse::async::task<> {
	co_await weathered_basin(ctx, ceiling_site(), ceiling_phases);
}

auto sandbox::scenarios::fluid_missing_liquid(gse::scenario::context& ctx) -> gse::async::task<> {
	co_await basin_run(ctx, fluid_missing_liquid_ticks);
}

auto sandbox::scenarios::fluid_hf_conserve(gse::scenario::context& ctx) -> gse::async::task<> {
	co_await basin_run(ctx, fluid_slosh_ticks);
}

auto sandbox::scenarios::fluid_hf_rest(gse::scenario::context& ctx) -> gse::async::task<> {
	co_await basin_run(ctx, fluid_rest_ticks);
}

auto sandbox::scenarios::request_exchange_drop(gse::scenario::context& ctx, const crate_layout crate) -> std::optional<std::uint64_t> {
	ctx.expect_eq(ctx.owners<gse::fluid::fluid_basin>().size(), std::size_t{ 1 });
	const std::optional<gse::length_t<double>> spacing = tank_spacing(ctx);
	if (!spacing) {
		return std::nullopt;
	}
	const std::uint64_t span = scaled_ticks(fluid_exchange_ticks, *spacing);

	ctx.channels().push<spawn_fluid_crate_request>({
		.crate = crate(*spacing),
		.at_tick = scaled_ticks(fluid_exchange_drop_tick, *spacing),
	});
	ctx.channels().push<gse::fluid::trace_span_request>({ .ticks = span });
	return span;
}

auto sandbox::scenarios::exchange_drop(gse::scenario::context& ctx, const crate_layout crate) -> gse::async::task<> {
	co_await gse::scenario::wait_settled(ctx);

	const std::optional<std::uint64_t> span = request_exchange_drop(ctx, crate);
	if (!span) {
		co_return;
	}
	co_await fluid_clock(ctx);
	co_await gse::scenario::wait_frames(ctx, *span + fluid_trace_tail_frames);
}

auto sandbox::scenarios::fluid_hf_exchange(gse::scenario::context& ctx) -> gse::async::task<> {
	co_await exchange_drop(ctx, &exchange_crate);
}

auto sandbox::scenarios::fluid_exchange_nonfinite(gse::scenario::context& ctx) -> gse::async::task<> {
	ctx.channels().push<gse::fluid::fluid_poison_request>({
		.particles = fluid_poisoned_particles,
	});
	co_await exchange_drop(ctx, &exchange_crate);
}

auto sandbox::scenarios::fluid_game_exchange(gse::scenario::context& ctx) -> gse::async::task<> {
	co_await spawned_fluid(ctx);
	co_await exchange_drop(ctx, &exchange_crate);
}

auto sandbox::scenarios::fluid_game_exchange_open(gse::scenario::context& ctx) -> gse::async::task<> {
	co_await spawned_fluid(ctx);
	co_await exchange_drop(ctx, &exchange_crate);
}

auto sandbox::scenarios::fluid_game_exchange_wall(gse::scenario::context& ctx) -> gse::async::task<> {
	co_await spawned_fluid(ctx);
	co_await exchange_drop(ctx, &exchange_wall_crate);
}

auto sandbox::scenarios::request_release_drop(gse::scenario::context& ctx, const crate_layout crate) -> std::optional<gse::length_t<double>> {
	ctx.expect_eq(ctx.owners<gse::fluid::fluid_basin>().size(), std::size_t{ 1 });
	const std::optional<gse::length_t<double>> spacing = tank_spacing(ctx);
	if (!spacing) {
		return std::nullopt;
	}
	ctx.channels().push<spawn_fluid_crate_request>({
		.crate = crate(*spacing),
		.at_tick = scaled_ticks(fluid_exchange_drop_tick, *spacing),
	});
	ctx.channels().push<gse::fluid::trace_span_request>({ .ticks = fluid_release_ticks });
	return spacing;
}

auto sandbox::scenarios::fluid_game_release_500(gse::scenario::context& ctx) -> gse::async::task<> {
	co_await spawned_fluid(ctx);
	co_await gse::scenario::wait_settled(ctx);

	const std::optional<gse::length_t<double>> spacing = request_release_drop(ctx, &floating_crate);
	if (!spacing) {
		co_return;
	}
	co_await fluid_clock(ctx);
	std::uint64_t afloat_frames = 0;
	while (ctx.owners<gse::fluid::immersed_body>().empty() && afloat_frames < fluid_release_second_tick) {
		co_await gse::scenario::wait_frames(ctx, 1);
		++afloat_frames;
	}

	const std::span<const gse::id> crates = ctx.owners<gse::fluid::immersed_body>();
	if (!ctx.expect(crates.size() == 1)) {
		co_return;
	}
	const gse::vec3<gse::velocity> plunge(
		gse::meters_per_second(0.f),
		gse::meters_per_second(-0.6f),
		gse::meters_per_second(0.f)
	);
	ctx.channels().push<kick_body_request>({
		.target = crates.front(),
		.impulse = plunge * crate_mass(floating_crate(*spacing)),
		.at_tick = fluid_release_second_tick,
	});
	co_await gse::scenario::wait_frames(
		ctx,
		fluid_release_ticks + fluid_trace_tail_frames - afloat_frames
	);
}

auto sandbox::scenarios::rested_then_joined(gse::scenario::context& ctx, const crate_layout second, const std::uint64_t at_tick) -> gse::async::task<> {
	co_await spawned_fluid(ctx);
	co_await gse::scenario::wait_settled(ctx);

	const std::optional<gse::length_t<double>> spacing = request_release_drop(ctx, &resting_crate);
	if (!spacing) {
		co_return;
	}
	ctx.channels().push<spawn_fluid_crate_request>({
		.crate = second(*spacing),
		.at_tick = at_tick,
	});
	co_await fluid_clock(ctx);
	co_await gse::scenario::wait_frames(ctx, fluid_release_ticks + fluid_trace_tail_frames);
}

auto sandbox::scenarios::fluid_game_release_2000(gse::scenario::context& ctx) -> gse::async::task<> {
	co_await rested_then_joined(ctx, &joining_crate, fluid_release_second_tick);
}

auto sandbox::scenarios::fluid_game_rain(gse::scenario::context& ctx) -> gse::async::task<> {
	co_await gse::scenario::wait_settled(ctx);
	ctx.expect_eq(ctx.owners<gse::fluid::fluid_basin>().size(), std::size_t{ 1 });
	const std::optional<gse::length_t<double>> spacing = tank_spacing(ctx);
	if (!spacing) {
		co_return;
	}

	pin_phases(ctx, game_rain_site(), game_rain_phases);
	for (const timed_drop& drop : game_rain_drops) {
		ctx.channels().push<spawn_fluid_crate_request>({
			.crate = drop.crate(*spacing),
			.at_tick = drop.at_tick,
		});
	}
	ctx.channels().push<gse::fluid::trace_span_request>({ .ticks = fluid_release_ticks });
	co_await fluid_clock(ctx);
	co_await gse::scenario::wait_frames(ctx, fluid_release_ticks + fluid_trace_tail_frames);
}

auto sandbox::scenarios::plinth_run(gse::scenario::context& ctx, const fluid_crate crate) -> gse::async::task<> {
	co_await gse::scenario::wait_settled(ctx);
	ctx.expect_eq(ctx.owners<gse::fluid::fluid_basin>().size(), std::size_t{ 1 });
	ctx.expect_eq(ctx.owners<gse::fluid::fluid_tank>().size(), std::size_t{ 1 });

	const auto span = static_cast<std::uint64_t>(fluid_exchange_ticks);
	ctx.channels().push<spawn_fluid_crate_request>({
		.crate = crate,
		.at_tick = static_cast<std::uint64_t>(fluid_exchange_drop_tick),
	});
	ctx.channels().push<gse::fluid::trace_span_request>({ .ticks = span });
	co_await fluid_clock(ctx);
	co_await gse::scenario::wait_frames(ctx, span + fluid_trace_tail_frames);
}

auto sandbox::scenarios::fluid_deep_border(gse::scenario::context& ctx) -> gse::async::task<> {
	co_await plinth_run(ctx, deep_border_crate());
}

auto sandbox::scenarios::fluid_exchange_ceiling(gse::scenario::context& ctx) -> gse::async::task<> {
	co_await plinth_run(ctx, exchange_ceiling_crate());
}

auto sandbox::scenarios::fluid_absorb_ceiling(gse::scenario::context& ctx) -> gse::async::task<> {
	ctx.channels().push<gse::fluid::fluid_poison_request>({
		.particles = fluid_absorb_poisoned_particles,
	});
	co_await plinth_run(ctx, absorb_ceiling_crate());
}

auto sandbox::scenarios::fluid_dry_region(gse::scenario::context& ctx) -> gse::async::task<> {
	co_await plinth_run(ctx, dry_region_crate());
}

auto sandbox::scenarios::fluid_game_release_cross(gse::scenario::context& ctx) -> gse::async::task<> {
	co_await rested_then_joined(ctx, &crossing_crate, fluid_release_cross_tick);
}

auto sandbox::scenarios::fluid_game_release_stack(gse::scenario::context& ctx) -> gse::async::task<> {
	co_await rested_then_joined(ctx, &stacking_crate, fluid_release_cross_tick);
}

auto sandbox::scenarios::fluid_game_release_pair(gse::scenario::context& ctx) -> gse::async::task<> {
	co_await spawned_fluid(ctx);
	co_await gse::scenario::wait_settled(ctx);

	const std::optional<gse::length_t<double>> spacing = request_release_drop(ctx, &paired_crate);
	if (!spacing) {
		co_return;
	}
	ctx.channels().push<spawn_fluid_crate_request>({
		.crate = pairing_crate(*spacing),
		.at_tick = scaled_ticks(fluid_exchange_drop_tick, *spacing),
	});
	co_await fluid_clock(ctx);
	co_await gse::scenario::wait_frames(ctx, fluid_release_ticks + fluid_trace_tail_frames);
}

auto sandbox::scenarios::fluid_hf_two_liquids(gse::scenario::context& ctx) -> gse::async::task<> {
	co_await gse::scenario::wait_settled(ctx);

	ctx.expect_eq(ctx.owners<gse::fluid::fluid_basin>().size(), std::size_t{ 1 });
	ctx.expect_eq(ctx.owners<gse::fluid::fluid_source>().size(), std::size_t{ 2 });

	ctx.channels().push<spawn_fluid_crate_request>({
		.crate = interface_crate(),
		.at_tick = static_cast<std::uint64_t>(fluid_two_liquids_drop_tick),
	});
	ctx.channels().push<gse::fluid::trace_span_request>({
		.ticks = static_cast<std::uint64_t>(fluid_two_liquids_ticks),
	});
	co_await fluid_clock(ctx);
	co_await gse::scenario::wait_frames(
		ctx,
		static_cast<std::uint64_t>(fluid_two_liquids_ticks + fluid_trace_tail_frames)
	);
}

auto sandbox::scenarios::fluid_hf_two_liquids_rain(gse::scenario::context& ctx) -> gse::async::task<> {
	co_await gse::scenario::wait_settled(ctx);
	pin_phases(ctx, two_liquids_rain_site(), two_liquids_rain_phases);
	co_await fluid_hf_two_liquids(ctx);
}

auto sandbox::scenarios::fluid_tank_probe(gse::scenario::context& ctx) -> gse::async::task<> {
	co_await released_column(ctx, fluid_tank_ticks);
}

auto sandbox::scenarios::swept_tank(gse::scenario::context& ctx) -> gse::async::task<> {
	co_await spawned_fluid(ctx);
	co_await released_column(ctx, fluid_tank_ticks);
}

auto sandbox::scenarios::fluid_game_tank(gse::scenario::context& ctx) -> gse::async::task<> {
	co_await swept_tank(ctx);
}

auto sandbox::scenarios::fluid_game_dam(gse::scenario::context& ctx) -> gse::async::task<> {
	co_await spawned_fluid(ctx);
	co_await released_column(ctx, fluid_game_dam_ticks);
}

auto sandbox::scenarios::fluid_sweep_tank_5mm(gse::scenario::context& ctx) -> gse::async::task<> {
	co_await swept_tank(ctx);
}

auto sandbox::scenarios::fluid_sweep_tank_1cm(gse::scenario::context& ctx) -> gse::async::task<> {
	co_await swept_tank(ctx);
}

auto sandbox::scenarios::fluid_sweep_tank_2cm(gse::scenario::context& ctx) -> gse::async::task<> {
	co_await swept_tank(ctx);
}

auto sandbox::scenarios::fluid_sweep_tank_4cm(gse::scenario::context& ctx) -> gse::async::task<> {
	co_await swept_tank(ctx);
}

auto sandbox::scenarios::fluid_dam_break_probe(gse::scenario::context& ctx) -> gse::async::task<> {
	co_await released_column(ctx, fluid_dam_ticks);
}

auto sandbox::scenarios::fluid_viscous_dam_probe(gse::scenario::context& ctx) -> gse::async::task<> {
	co_await released_column(ctx, fluid_viscous_dam_ticks);
}

auto sandbox::scenarios::fluid_obstacle_probe(gse::scenario::context& ctx) -> gse::async::task<> {
	co_await released_column(ctx, fluid_obstacle_ticks);
}

auto sandbox::scenarios::immerse_player(gse::scenario::context& ctx) -> bool {
	const std::optional<gse::id> proxy = find_proxy_owner(ctx);
	if (!ctx.expect(proxy.has_value())) {
		return false;
	}
	const std::span<const gse::skeleton_instance_component> skeletons = ctx.components<gse::skeleton_instance_component>();
	const auto rig = std::ranges::find(skeletons, *proxy, &gse::skeleton_instance_component::proxy);
	if (!ctx.expect(rig != skeletons.end())) {
		return false;
	}
	ctx.channels().push<immerse_body_request>({
		.target = *proxy,
		.body = player_body,
		.passthrough = std::vector(rig->bones.begin(), rig->bones.begin() + rig->bone_count),
	});
	return true;
}

auto sandbox::scenarios::immersed_player(gse::scenario::context& ctx, const std::uint64_t spawn_tick, const std::uint64_t last_tick) -> gse::async::task<> {
	co_await gse::scenario::wait_settled(ctx);
	ctx.expect_eq(ctx.owners<gse::fluid::fluid_basin>().size(), std::size_t{ 1 });

	ctx.channels().push<prefetch_character_request>({});
	ctx.channels().push<gse::fluid::trace_span_request>({ .ticks = last_tick });
	co_await until_tick(ctx, spawn_tick);
	ctx.channels().push<spawn_character_request>({});
	co_await gse::scenario::wait_frames(ctx, player_spawn_frames);
	if (!find_proxy_owner(ctx)) {
		gse::log::println(
			gse::log::level::error,
			"fluid_scenarios: the player was spawned at fluid tick {} but had no proxy {} frames later, so its character was not ready by its tick",
			spawn_tick,
			player_spawn_frames
		);
	}
	if (!immerse_player(ctx)) {
		co_return;
	}
	co_await gse::scenario::wait_frames(ctx, player_settle_frames);
}

auto sandbox::scenarios::player_wade(gse::scenario::context& ctx, const std::uint64_t spawn_tick) -> gse::async::task<> {
	co_await immersed_player(
		ctx,
		spawn_tick,
		player_entered_tick(spawn_tick) + player_wade_frames + player_float_frames
	);
	press_key(ctx, gse::key::w);
	co_await gse::scenario::wait_frames(ctx, player_wade_frames);
	release_key(ctx, gse::key::w);
	co_await gse::scenario::wait_frames(
		ctx,
		player_float_frames + static_cast<std::uint64_t>(fluid_trace_tail_frames)
	);
}

auto sandbox::scenarios::fluid_player_wade_water(gse::scenario::context& ctx) -> gse::async::task<> {
	co_await player_wade(ctx, player_spawn_tick);
}

auto sandbox::scenarios::fluid_player_wade_glycerol(gse::scenario::context& ctx) -> gse::async::task<> {
	co_await player_wade(ctx, player_spawn_tick);
}

auto sandbox::scenarios::fluid_player_displace(gse::scenario::context& ctx) -> gse::async::task<> {
	co_await immersed_player(
		ctx,
		player_spawn_tick,
		player_entered_tick(player_spawn_tick) + player_displace_frames
	);
	co_await gse::scenario::wait_frames(
		ctx,
		player_displace_frames + static_cast<std::uint64_t>(fluid_trace_tail_frames)
	);
}

auto sandbox::scenarios::dive_player(gse::scenario::context& ctx, const player_dive dive) -> gse::async::task<> {
	co_await immersed_player(
		ctx,
		player_spawn_tick,
		player_entered_tick(player_spawn_tick) + dive.run_frames + dive.stand_frames
	);
	const std::span<const gse::fluid::fluid_tank> tanks = ctx.components<gse::fluid::fluid_tank>();
	if (!ctx.expect(tanks.size() == 1)) {
		co_return;
	}
	const gse::fluid::fluid_tank& region = tanks.front();
	const auto middle = [](const gse::position_t<double> low, const gse::position_t<double> high) {
		return gse::quantity_cast<gse::position>(low + (high - low) * 0.5);
	};
	const gse::vec3<gse::position> target(
		middle(region.min.x(), region.max.x()),
		middle(region.min.y(), region.max.y()),
		middle(region.min.z(), region.max.z())
	);

	const std::filesystem::path run_dir = std::format(
		"{}_{}",
		dive.scenario,
		gse::system_clock::timestamp_filename()
	);
	const auto capture = [&](const std::string_view name) {
		ctx.channels().push<gse::renderer::capture::screenshot_request>({
			.path = run_dir / std::format("{}.png", name),
		});
	};
	const std::optional<gse::id> proxy = find_proxy_owner(ctx);
	std::optional<std::string_view> impact_still = dive.filmed && proxy ? dive.impact_still : std::nullopt;
	press_key(ctx, gse::key::w);
	for (std::uint64_t frame = 0; frame < dive.run_frames + dive.stand_frames; ++frame) {
		if (frame == dive.run_frames) {
			release_key(ctx, gse::key::w);
		}
		if (dive.filmed) {
			render_camera(ctx, target, gse::meters(3.f), gse::meters(1.6f));
			for (const auto& [name, at] : dive.stills) {
				if (frame == at) {
					capture(name);
				}
			}
		}
		if (impact_still) {
			const auto* immersed = ctx.try_component<gse::fluid::immersion>(*proxy);
			if (immersed && immersed->submerged > 0.f) {
				capture(*std::exchange(impact_still, std::nullopt));
			}
		}
		co_await gse::scenario::wait_frames(ctx, 1);
	}
	co_await gse::scenario::wait_frames(ctx, static_cast<std::uint64_t>(fluid_trace_tail_frames));
}

auto sandbox::scenarios::fluid_player_splash(gse::scenario::context& ctx) -> gse::async::task<> {
	co_await dive_player(
		ctx,
		{
			.scenario = "fluid_player_splash",
			.run_frames = splash_run_frames,
			.stand_frames = dive_stand_frames,
		}
	);
}

auto sandbox::scenarios::fluid_player_drop(gse::scenario::context& ctx) -> gse::async::task<> {
	co_await dive_player(
		ctx,
		{
			.scenario = "fluid_player_drop",
			.run_frames = drop_run_frames,
			.stand_frames = dive_stand_frames,
		}
	);
}

auto sandbox::scenarios::fluid_render_player_splash(gse::scenario::context& ctx) -> gse::async::task<> {
	co_await dive_player(
		ctx,
		{
			.scenario = "fluid_render_player_splash",
			.run_frames = splash_run_frames,
			.stand_frames = dive_stand_frames,
			.stills = splash_stills,
			.filmed = true,
		}
	);
}

auto sandbox::scenarios::fluid_render_player_drop(gse::scenario::context& ctx) -> gse::async::task<> {
	co_await dive_player(
		ctx,
		{
			.scenario = "fluid_render_player_drop",
			.run_frames = drop_run_frames,
			.stand_frames = dive_stand_frames,
			.stills = drop_stills,
			.impact_still = "landing",
			.filmed = true,
		}
	);
}

auto sandbox::scenarios::pin_phases(gse::scenario::context& ctx, const weather_site& site, const std::span<const pinned_phase> phases) -> std::uint64_t {
	std::uint64_t until = fluid_weather_start_tick;
	for (const pinned_phase& phase : phases) {
		ctx.channels().push<pin_weather_request>({
			.weather = basin_weather(site, phase.sky),
			.from_tick = fluid_weather_start_tick,
			.ticks = phase.ticks,
		});
		until += phase.ticks;
	}
	return until;
}

auto sandbox::scenarios::weathered_basin(gse::scenario::context& ctx, const weather_site& site, const std::span<const pinned_phase> phases) -> gse::async::task<> {
	co_await gse::scenario::wait_settled(ctx);
	const std::uint64_t settled = ctx.frame();
	ctx.expect_eq(ctx.owners<gse::fluid::fluid_basin>().size(), std::size_t{ 1 });
	const std::uint64_t until = pin_phases(ctx, site, phases);
	co_await fluid_clock(ctx);
	co_await resume_at(ctx, settled + until);
}

auto sandbox::scenarios::showcase_views() -> std::array<showcase_view, 5> {
	const showcase_places places = fluid_showcase_places();
	return {
		showcase_view{
			.name = "overview",
			.target = gse::vec3<gse::position>(gse::meters(1.5f, -0.3f, -12.f)),
			.distance = gse::meters(16.f),
			.height = gse::meters(11.f),
			.bearing = gse::degrees(250.f),
		},
		showcase_view{
			.name = "pond",
			.target = places.pond,
			.distance = gse::meters(2.6f),
			.height = gse::meters(1.7f),
			.bearing = gse::degrees(200.f),
		},
		showcase_view{
			.name = "pit",
			.target = places.pit,
			.distance = gse::meters(3.6f),
			.height = gse::meters(2.4f),
			.bearing = gse::degrees(200.f),
		},
		showcase_view{
			.name = "lane",
			.target = places.lane,
			.distance = gse::meters(7.f),
			.height = gse::meters(3.f),
			.bearing = gse::degrees(200.f),
		},
		showcase_view{
			.name = "deep_end",
			.target = places.deep_end,
			.distance = gse::meters(6.f),
			.height = gse::meters(3.5f),
			.bearing = gse::degrees(200.f),
		},
	};
}

auto sandbox::scenarios::request_showcase(gse::scenario::context& ctx, const std::uint64_t span) -> std::optional<std::uint64_t> {
	ctx.expect_eq(ctx.owners<gse::fluid::fluid_basin>().size(), std::size_t{ 1 });
	ctx.expect_eq(ctx.owners<gse::fluid::fluid_source>().size(), std::size_t{ 2 });
	const std::span<const gse::fluid::fluid_tank> tanks = ctx.components<gse::fluid::fluid_tank>();
	if (!ctx.expect(tanks.size() == 1)) {
		return std::nullopt;
	}
	const gse::fluid::fluid_tank region = tanks.front();

	const std::uint64_t ticks = pin_phases(ctx, showcase_site(), showcase_phases);
	for (const crate_layout layout : { &paired_crate, &pairing_crate }) {
		ctx.channels().push<spawn_fluid_crate_request>({
			.crate = berthed_crate(layout(region.spacing), region),
			.at_tick = showcase_drop_tick,
		});
	}
	ctx.channels().push<gse::fluid::trace_span_request>({ .ticks = std::min(span, ticks) });
	return std::min(span, ticks);
}

auto sandbox::scenarios::film_showcase(gse::scenario::context& ctx, const std::string_view scenario, const std::uint64_t span) -> gse::async::task<> {
	co_await gse::scenario::wait_settled(ctx);
	ctx.channels().push<prefetch_character_request>({});
	const std::optional<std::uint64_t> requested = request_showcase(ctx, span);
	if (!requested) {
		co_return;
	}
	const std::uint64_t ticks = *requested;
	co_await fluid_clock(ctx);

	const std::filesystem::path run_dir = std::format(
		"{}_{}",
		scenario,
		gse::system_clock::timestamp_filename()
	);
	const std::array views = showcase_views();
	using cue_action = void (*)(gse::scenario::context&);
	const std::uint64_t wade_tick = player_entered_tick(showcase_player_tick);
	const std::array<std::pair<std::uint64_t, cue_action>, 4> cues{ {
		{ showcase_player_tick, [](gse::scenario::context& c) { c.channels().push<spawn_character_request>({}); } },
		{ showcase_player_tick + player_spawn_frames, [](gse::scenario::context& c) { immerse_player(c); } },
		{ wade_tick, [](gse::scenario::context& c) { press_key(c, gse::key::w); } },
		{ wade_tick + player_wade_frames, [](gse::scenario::context& c) { release_key(c, gse::key::w); } },
	} };
	std::size_t cue = 0;
	for (std::uint64_t frame = 0; frame < ticks; ++frame) {
		const std::uint64_t tick = fluid_tick(ctx);
		while (cue < cues.size() && tick >= cues[cue].first) {
			ctx.expect_eq(tick, cues[cue].first);
			cues[cue].second(ctx);
			++cue;
		}
		const std::uint64_t shot = frame / showcase_still_frames;
		const showcase_view& view = views[shot % views.size()];
		ctx.channels().push<gse::camera::request>({
			.target = scenario_camera::orbit_at(
				view.target,
				view.distance,
				view.height,
				view.bearing
			),
			.priority = 100,
			.blend_duration = {},
		});
		if (frame % showcase_still_frames == showcase_still_frames - 1) {
			ctx.channels().push<gse::renderer::capture::screenshot_request>({
				.path = run_dir / std::format("{:04}_{}.png", frame + 1, view.name),
			});
		}
		co_await gse::scenario::wait_frames(ctx, 1);
	}
}

auto sandbox::scenarios::fluid_showcase_drop(gse::scenario::context& ctx) -> gse::async::task<> {
	co_await film_showcase(ctx, "fluid_showcase_drop", showcase_drop_tick + showcase_drop_span);
}

auto sandbox::scenarios::fluid_showcase(gse::scenario::context& ctx) -> gse::async::task<> {
	co_await film_showcase(ctx, "fluid_showcase", std::numeric_limits<std::uint64_t>::max());
}

auto sandbox::scenarios::fluid_showcase_record(gse::scenario::context& ctx) -> gse::async::task<> {
	ctx.channels().push<gse::renderer::capture::start_recording_request>({
		.path = std::format("fluid_showcase_{}.mp4", gse::system_clock::timestamp_filename()),
	});
	co_await film_showcase(ctx, "fluid_showcase_record", std::numeric_limits<std::uint64_t>::max());
	ctx.channels().push<gse::renderer::capture::stop_recording_request>({});
}

auto sandbox::scenarios::flood_camera(const std::uint64_t frame) -> gse::camera::target {
	const auto eased = [](const std::uint64_t at, const std::uint64_t span) {
		const float t = std::clamp(static_cast<float>(at) / static_cast<float>(span), 0.f, 1.f);
		return t * t * (3.f - 2.f * t);
	};
	const gse::vec3<gse::position> channel = fluid_flood_channel();
	const gse::position start = gse::meters(0.5f);
	const gse::position end = channel.z() - gse::meters(0.7f);
	const gse::vec3<gse::position> target(
		channel.x() * 0.5f,
		gse::meters(0.3f),
		start + (end - start) * eased(frame, flood_dolly_frames)
	);
	const gse::angle bearing = gse::degrees(125.f) - gse::degrees(40.f) * eased(
		frame,
		flood_frames
	);
	return scenario_camera::orbit_at(target, gse::meters(2.2f), gse::meters(3.f), bearing);
}

auto sandbox::scenarios::film_flood(gse::scenario::context& ctx, const std::string_view scenario, const std::span<const std::pair<std::string_view, std::uint64_t>> stills) -> gse::async::task<> {
	co_await gse::scenario::wait_settled(ctx);
	ctx.expect_eq(ctx.owners<gse::fluid::fluid_tank>().size(), std::size_t{ 1 });
	ctx.expect_eq(ctx.owners<gse::fluid::fluid_block>().size(), std::size_t{ 1 });
	for (const fluid_crate& crate : flood_crates()) {
		ctx.channels().push<spawn_fluid_crate_request>({
			.crate = crate,
			.at_tick = flood_crate_tick,
		});
	}
	ctx.channels().push<gse::fluid::trace_span_request>({ .ticks = flood_frames });
	co_await fluid_clock(ctx);

	const std::filesystem::path run_dir = std::format(
		"{}_{}",
		scenario,
		gse::system_clock::timestamp_filename()
	);
	std::size_t still = 0;
	for (std::uint64_t frame = 0; frame < flood_frames; ++frame) {
		ctx.channels().push<gse::camera::request>({
			.target = flood_camera(frame),
			.priority = 100,
			.blend_duration = {},
		});
		if (still < stills.size() && frame == stills[still].second) {
			ctx.channels().push<gse::renderer::capture::screenshot_request>({
				.path = run_dir / std::format("{:04}_{}.png", frame, stills[still].first),
			});
			++still;
		}
		co_await gse::scenario::wait_frames(ctx, 1);
	}
}

auto sandbox::scenarios::fluid_flood(gse::scenario::context& ctx) -> gse::async::task<> {
	co_await film_flood(ctx, "fluid_flood", flood_stills);
}

auto sandbox::scenarios::fluid_flood_record(gse::scenario::context& ctx) -> gse::async::task<> {
	ctx.channels().push<gse::renderer::capture::start_recording_request>({
		.path = std::format("fluid_flood_{}.mp4", gse::system_clock::timestamp_filename()),
	});
	co_await film_flood(ctx, "fluid_flood_record", {});
	ctx.channels().push<gse::renderer::capture::stop_recording_request>({});
}

auto sandbox::scenarios::goldberg_keys() -> std::array<goldberg_key, 8> {
	const goldberg_places places = fluid_goldberg_places();
	const gse::vec3<gse::position> opening = places.pour + (places.dominoes - places.pour) * 0.5f;
	return {
		goldberg_key{ .frame = 0, .target = opening, .bearing = gse::degrees(62.f) },
		goldberg_key{ .frame = 100, .target = opening, .bearing = gse::degrees(66.f) },
		goldberg_key{ .frame = 160, .target = places.dominoes, .bearing = gse::degrees(70.f) },
		goldberg_key{ .frame = 300, .target = places.dominoes, .bearing = gse::degrees(68.f) },
		goldberg_key{ .frame = 340, .target = places.overflow, .bearing = gse::degrees(66.f) },
		goldberg_key{ .frame = 390, .target = places.ramps, .bearing = gse::degrees(70.f) },
		goldberg_key{ .frame = 470, .target = places.pool, .bearing = gse::degrees(66.f) },
		goldberg_key{
			.frame = goldberg_frames,
			.target = places.pool,
			.bearing = gse::degrees(62.f),
		},
	};
}

auto sandbox::scenarios::goldberg_camera(const std::uint64_t frame) -> gse::camera::target {
	const std::array<goldberg_key, 8> keys = goldberg_keys();
	const auto next = std::ranges::find_if(
		keys,
		[&](const goldberg_key& key) {
			return key.frame > frame;
		}
	);
	const goldberg_key& to = next == keys.end() ? keys.back() : *next;
	const goldberg_key& from = next == keys.begin() || next == keys.end() ? to : *std::prev(next);
	const float span = static_cast<float>(to.frame - from.frame);
	const float t = span > 0.f ? std::clamp(static_cast<float>(frame - from.frame) / span, 0.f, 1.f) : 1.f;
	const float eased = t * t * (3.f - 2.f * t);
	const gse::vec3<gse::position> target = from.target + (to.target - from.target) * eased;
	return scenario_camera::orbit_at(
		target,
		gse::meters(1.5f),
		gse::meters(0.9f),
		from.bearing + (to.bearing - from.bearing) * eased
	);
}

auto sandbox::scenarios::goldberg_meshes_ready(gse::scenario::context& ctx) -> bool {
	return std::ranges::all_of(
		ctx.owners<gse::render_component>(),
		[&](const gse::id owner) {
			const auto* component = ctx.try_component<gse::render_component>(owner);
			if (!component->render) {
				return true;
			}
			return std::ranges::all_of(
				std::span(component->models).first(component->model_count),
				[](const gse::resource::handle<gse::model>& handle) {
					if (!handle.valid()) {
						return false;
					}
					const auto model = handle.resolve();
					return model != nullptr && model->uploads_ready();
				}
			);
		}
	);
}

auto sandbox::scenarios::goldberg_sun() -> gse::renderer::atmosphere::sun_request {
	return { .elevation = gse::degrees(35.f), .azimuth = gse::degrees(135.f) };
}

auto sandbox::scenarios::film_goldberg(gse::scenario::context& ctx, const std::string_view scenario, const std::span<const std::pair<std::string_view, std::uint64_t>> stills, const bool record) -> gse::async::task<> {
	co_await gse::scenario::wait_settled(ctx);
	ctx.expect_eq(ctx.owners<gse::fluid::fluid_tank>().size(), std::size_t{ 1 });
	ctx.expect_eq(ctx.owners<gse::fluid::fluid_block>().size(), std::size_t{ 3 });
	std::uint64_t waited = 0;
	while (!goldberg_meshes_ready(ctx) && waited < goldberg_ready_cap_frames) {
		co_await gse::scenario::wait_frames(ctx, 1);
		++waited;
	}
	gse::log::println(
		gse::log::category::general,
		"goldberg_ready: frame {} waited {}",
		ctx.frame(),
		waited
	);
	if (!ctx.expect(goldberg_meshes_ready(ctx))) {
		co_return;
	}
	for (std::uint64_t held = 0; held < goldberg_ready_margin_frames; ++held) {
		ctx.channels().push<gse::camera::request>({
			.target = goldberg_camera(0),
			.priority = 100,
			.blend_duration = {},
		});
		ctx.channels().push<gse::renderer::atmosphere::sun_request>(goldberg_sun());
		co_await gse::scenario::wait_frames(ctx, 1);
	}
	ctx.channels().push<gse::fluid::trace_span_request>({ .ticks = goldberg_frames });
	co_await fluid_clock(ctx);

	const std::filesystem::path run_dir = std::format(
		"{}_{}",
		scenario,
		gse::system_clock::timestamp_filename()
	);
	const std::span<const gse::id> bodies = ctx.owners<gse::physics::motion_component>();
	std::vector<gse::physics::transform_component> rest;
	for (const gse::id body : bodies) {
		const auto* transform = ctx.try_component<gse::physics::transform_component>(body);
		rest.push_back(transform != nullptr ? *transform : gse::physics::transform_component{});
	}
	const gse::vec3<gse::position> overflow = fluid_goldberg_places().overflow;
	const auto tipped_into_overflow = [&] {
		for (std::size_t i = 0; i < bodies.size(); ++i) {
			const auto* transform = ctx.try_component<gse::physics::transform_component>(bodies[i]);
			if (transform != nullptr && gse::magnitude(rest[i].position - overflow) < goldberg_pillar_reach && gse::magnitude(gse::difference_axis_angle(rest[i].orientation, transform->orientation)) > goldberg_float_drop_tilt) {
				return true;
			}
		}
		return false;
	};
	const gse::id lever = gse::find_or_generate_id("FluidGoldberg Lever");
	const gse::id ball = gse::find_or_generate_id("FluidGoldberg Ball");
	const gse::id floater = gse::find_or_generate_id("Fluid Crate");
	const gse::id crate = gse::find_or_generate_id("FluidGoldberg Crate");
	const auto* lever_rest = ctx.try_component<gse::physics::transform_component>(lever);
	const auto* crate_rest = ctx.try_component<gse::physics::transform_component>(crate);
	if (!ctx.expect(lever_rest != nullptr && crate_rest != nullptr && ctx.try_component<gse::physics::transform_component>(ball) != nullptr)) {
		co_return;
	}
	const gse::quat lever_rest_orientation = lever_rest->orientation;
	const gse::vec3<gse::position> crate_rest_position = crate_rest->position;
	gse::vec3<gse::length> crate_half;
	gse::match(ctx.try_component<gse::physics::collision_component>(crate)->shape)
		.if_is(
			[&](const gse::physics::box_shape& shape) {
				crate_half = shape.size * 0.5f;
			}
		);
	const goldberg_bounds perch = goldberg_perch();
	const goldberg_bounds pool = goldberg_pool();
	const goldberg_bounds deck = goldberg_deck();
	std::vector<gse::length> outside(bodies.size());
	std::vector<std::uint64_t> outside_frame(bodies.size(), 0);
	const gse::length plate_half_span = gse::meters(0.435f);
	const gse::length plate_half_height = gse::meters(0.19f);
	const auto log_link = [&](const std::uint64_t frame) {
		const auto* lever_now = ctx.try_component<gse::physics::transform_component>(lever);
		const auto* ball_now = ctx.try_component<gse::physics::transform_component>(ball);
		const gse::vec3<gse::angle> turn = gse::difference_axis_angle(
			lever_rest_orientation,
			lever_now->orientation
		);
		const auto* crate_now = ctx.try_component<gse::physics::transform_component>(crate);
		const bool off_perch = ball_now->position.z() > perch.max.z() || ball_now->position.y() < perch.max.y();
		const auto* float_now = ctx.try_component<gse::physics::transform_component>(floater);
		if (float_now == nullptr) {
			gse::log::println(
				gse::log::category::general,
				"goldberg_link: frame {} lever_deg {:.2f} float none ball {:.3f} ball_off_perch {} crate {:.3f}",
				frame,
				turn.y().as<gse::degrees>(),
				ball_now->position,
				off_perch,
				crate_now->position
			);
			return;
		}
		const gse::vec3<gse::displacement> local = gse::rotate_vector(
			gse::conjugate(lever_now->orientation),
			float_now->position - lever_now->position
		);
		const gse::length gap = gse::abs(local.z()) - goldberg_lever_half_thickness - goldberg_float_half_depth;
		const bool over_plate = gse::abs(local.x()) < plate_half_span && gse::abs(local.y()) < plate_half_height;
		gse::log::println(
			gse::log::category::general,
			"goldberg_link: frame {} lever_deg {:.2f} float {:.3f} float_vel {:.3f} gap {:.3f} over_plate {} ball {:.3f} ball_off_perch {} crate {:.3f}",
			frame,
			turn.y().as<gse::degrees>(),
			float_now->position,
			ctx.try_component<gse::physics::motion_component>(floater)->current_velocity,
			gap.as<gse::meters>(),
			over_plate,
			ball_now->position,
			off_perch,
			crate_now->position
		);
	};
	bool float_dropped = false;
	bool crate_hit = false;
	bool crate_uncoupled = false;
	gse::vec3<gse::velocity> crate_last_velocity;
	std::size_t still = 0;
	if (record) {
		ctx.channels().push<gse::renderer::capture::start_recording_request>({
			.path = std::format("{}_{}.mp4", scenario, gse::system_clock::timestamp_filename()),
		});
	}
	ctx.channels().push<release_plug_request>({
		.target = gse::find_or_generate_id(goldberg_plug_name()),
		.position = fluid_goldberg_places().plug_open,
	});
	for (std::uint64_t frame = 0; frame < goldberg_frames; ++frame) {
		if (frame % (float_dropped ? goldberg_link_period : goldberg_pose_period) == 0) {
			log_link(frame);
		}
		if (!float_dropped && tipped_into_overflow()) {
			ctx.channels().push<spawn_fluid_crate_request>({ .crate = fluid_goldberg_float() });
			gse::log::println(
				gse::log::category::general,
				"goldberg_float: dropped at frame {}",
				frame
			);
			float_dropped = true;
		}
		if (!crate_hit && gse::magnitude(ctx.try_component<gse::physics::transform_component>(crate)->position - crate_rest_position) > gse::centimeters(1.f)) {
			gse::log::println(
				gse::log::category::general,
				"goldberg_crate: hit at frame {}",
				frame
			);
			crate_hit = true;
		}
		const auto* crate_now = ctx.try_component<gse::physics::transform_component>(crate);
		const gse::vec3<gse::position> crate_position = crate_now->position;
		const auto turned = gse::mat3_cast(crate_now->orientation);
		const gse::length crate_reach = crate_half.x() * std::abs((turned * gse::axis_x).x()) + crate_half.y() * std::abs((turned * gse::axis_y).x()) + crate_half.z() * std::abs(
			(turned * gse::axis_z).x()
		);
		const gse::length crate_lead = ctx.try_component<gse::physics::motion_component>(crate)->current_velocity.x() * gse::system_clock::fixed_dt() * static_cast<float>(goldberg_crate_handoff_frames);
		if (!crate_uncoupled && crate_position.x() + crate_lead + crate_reach < pool.max.x()) {
			ctx.channels().push<uncouple_body_request>({ .target = crate });
			gse::log::println(
				gse::log::category::general,
				"goldberg_crate: handed to the fluid at frame {}",
				frame
			);
			crate_uncoupled = true;
		}
		const gse::vec3<gse::velocity> crate_velocity = ctx.try_component<gse::physics::motion_component>(crate)->current_velocity;
		if (frame >= goldberg_crate_trace_first && frame <= goldberg_crate_trace_last) {
			gse::log::println(
				gse::log::category::general,
				"goldberg_crate: frame {} pos {:.3f} target {} vel {:.3f} accel {:.2f}",
				frame,
				crate_position,
				ctx.try_component<gse::physics::kinematic_target_component>(crate) != nullptr,
				crate_velocity,
				(crate_velocity - crate_last_velocity) / gse::system_clock::fixed_dt()
			);
		}
		crate_last_velocity = crate_velocity;
		for (std::size_t i = 0; i < bodies.size(); ++i) {
			const auto* transform = ctx.try_component<gse::physics::transform_component>(bodies[i]);
			if (transform == nullptr) {
				continue;
			}
			const gse::length past_x = std::max<gse::length>(
				{ gse::meters(0.f), deck.min.x() - transform->position.x(), transform->position.x() - deck.max.x() }
			);
			const gse::length past_z = std::max<gse::length>(
				{ gse::meters(0.f), deck.min.z() - transform->position.z(), transform->position.z() - deck.max.z() }
			);
			const gse::length past = gse::magnitude(
				gse::vec3<gse::length>(past_x, gse::meters(0.f), past_z)
			);
			if (past > outside[i]) {
				outside[i] = past;
				outside_frame[i] = frame;
			}
		}
		const bool domino_window = frame >= goldberg_domino_trace_first && frame <= goldberg_domino_trace_last;
		if (frame % (domino_window ? goldberg_link_period : goldberg_pose_period) == 0) {
			for (std::size_t i = 0; i < bodies.size(); ++i) {
				const auto* transform = ctx.try_component<gse::physics::transform_component>(
					bodies[i]
				);
				if (transform == nullptr) {
					continue;
				}
				const gse::length moved = gse::magnitude(transform->position - rest[i].position);
				const gse::angle tilt = gse::magnitude(
					gse::difference_axis_angle(rest[i].orientation, transform->orientation)
				);
				if (moved > gse::centimeters(1.f) || tilt > gse::degrees(5.f)) {
					gse::log::println(
						gse::log::category::general,
						"goldberg_pose: frame {} body {} rest {:.3f} now {:.3f} tilt {:.1f}",
						frame,
						i,
						rest[i].position,
						transform->position,
						tilt.as<gse::degrees>()
					);
				}
			}
		}
		ctx.channels().push<gse::camera::request>({
			.target = goldberg_camera(frame),
			.priority = 100,
			.blend_duration = {},
		});
		ctx.channels().push<gse::renderer::atmosphere::sun_request>(goldberg_sun());
		if (still < stills.size() && frame == stills[still].second) {
			ctx.channels().push<gse::renderer::capture::screenshot_request>({
				.path = run_dir / std::format("{:04}_{}.png", frame, stills[still].first),
			});
			++still;
		}
		co_await gse::scenario::wait_frames(ctx, 1);
	}
	if (record) {
		ctx.channels().push<gse::renderer::capture::stop_recording_request>({});
	}
	const gse::vec3<gse::position> crate_end = ctx.try_component<gse::physics::transform_component>(crate)->position;
	const bool in_pool = crate_end.x() > pool.min.x() && crate_end.x() < pool.max.x() && crate_end.z() > pool.min.z() && crate_end.z() < pool.max.z() && crate_end.y() > pool.min.y() && crate_end.y() < pool.max.y();
	gse::log::println(
		gse::log::category::general,
		"goldberg_verdict: crate_in_pool {} crate {:.3f}",
		in_pool,
		crate_end
	);
	std::size_t worst = 0;
	for (std::size_t i = 0; i < bodies.size(); ++i) {
		if (outside[i] > gse::meters(0.f)) {
			gse::log::println(
				gse::log::category::general,
				"goldberg_eject: body {} max_outside {:.3f} at frame {}",
				i,
				outside[i].as<gse::meters>(),
				outside_frame[i]
			);
		}
		if (outside[i] > outside[worst]) {
			worst = i;
		}
	}
	gse::log::println(
		gse::log::category::general,
		"goldberg_verdict: deck {:.2f}..{:.2f} worst_body {} worst_outside {:.3f} no_ejection {}",
		deck.min,
		deck.max,
		worst,
		outside[worst].as<gse::meters>(),
		outside[worst] <= gse::meters(1.f)
	);
}

auto sandbox::scenarios::fluid_goldberg(gse::scenario::context& ctx) -> gse::async::task<> {
	co_await film_goldberg(ctx, "fluid_goldberg", goldberg_stills, false);
}

auto sandbox::scenarios::fluid_goldberg_record(gse::scenario::context& ctx) -> gse::async::task<> {
	co_await film_goldberg(ctx, "fluid_goldberg_record", goldberg_stills, true);
}

auto sandbox::scenarios::goldberg_lever_probe(gse::scenario::context& ctx) -> gse::async::task<> {
	constexpr std::uint64_t settle_frames = 30;
	constexpr std::uint64_t watch_frames = 120;
	constexpr std::uint64_t log_period = 6;
	const gse::time dt = gse::system_clock::fixed_dt();
	const auto push_frames = static_cast<std::uint64_t>(gse::seconds(0.5f) / dt);

	co_await gse::scenario::wait_frames(ctx, settle_frames);

	std::vector<lever_probe_body> levers;
	for (const goldberg_lever_rig& probe : goldberg_lever_rigs()) {
		const gse::id id = gse::find_or_generate_id(goldberg_lever_rig_name(probe));
		const auto* transform = ctx.try_component<gse::physics::transform_component>(id);
		if (!ctx.expect(transform != nullptr)) {
			co_return;
		}
		levers.push_back(lever_probe_body_of(probe, id, transform->orientation));
	}

	for (std::uint64_t frame = 0; frame < watch_frames; ++frame) {
		const gse::time t = dt * static_cast<float>(std::min(frame, push_frames));
		for (const lever_probe_body& body : levers) {
			const gse::quat now = ctx.try_component<gse::physics::transform_component>(body.id)->orientation;
			if (frame < push_frames) {
				ctx.channels().push<gse::physics::impulse_request>(lever_probe_push(body, now, dt));
			}
			if (frame % log_period == 0 || frame == push_frames) {
				gse::log::println(
					gse::log::category::general,
					"goldberg_probe: frame {} lever {} turned {:.2f} predicted {:.2f}",
					frame,
					body.probe.label,
					lever_probe_turned(body, now).as<gse::degrees>(),
					lever_probe_predicted(body, t).as<gse::degrees>()
				);
			}
		}
		co_await gse::scenario::wait_frames(ctx, 1);
	}
	for (const lever_probe_body& body : levers) {
		gse::log::println(
			gse::log::category::general,
			"goldberg_probe: lever {} pivot offset {:.3f} final {:.2f} deg",
			body.probe.label,
			gse::magnitude(body.probe.center - body.probe.pivot),
			lever_probe_turned(body, ctx.try_component<gse::physics::transform_component>(body.id)->orientation).as<gse::degrees>()
		);
	}
}

auto sandbox::scenarios::fluid_rain_basin(gse::scenario::context& ctx) -> gse::async::task<> {
	const gse::temperature_t<double> mild = gse::celsius(12.0);
	const std::array phases{
		pinned_phase{
			.sky = {
				.rain = gse::meters_per_second(1.0e-3),
				.evaporation = gse::millimeters_per_hour(2.0),
				.air = mild,
			},
			.ticks = fluid_rain_ticks,
		},
		pinned_phase{
			.sky = { .evaporation = gse::millimeters_per_hour(36.0), .air = mild },
			.ticks = fluid_dry_ticks,
		},
		pinned_phase{ .sky = { .air = gse::celsius(-10.0) }, .ticks = fluid_cold_ticks },
	};
	co_await gse::scenario::wait_settled(ctx);
	ctx.expect_eq(pin_phases(ctx, rain_basin_site(), phases), rain_basin_player_tick);
	co_await player_wade(ctx, rain_basin_player_tick);
}

auto sandbox::scenarios::fluid_rain_basin_snow(gse::scenario::context& ctx) -> gse::async::task<> {
	const std::array phases{
		pinned_phase{
			.sky = { .snow = gse::meters_per_second(2.0e-4), .air = gse::celsius(-2.0) },
			.ticks = fluid_snow_ticks,
		},
		pinned_phase{
			.sky = { .melt = gse::meters_per_second(1.0e-4), .air = gse::celsius(-0.5) },
			.ticks = fluid_melt_ticks,
		},
	};
	co_await weathered_basin(ctx, rain_basin_site(), phases);
}

auto sandbox::scenarios::fluid_cold_glycerol(gse::scenario::context& ctx) -> gse::async::task<> {
	const std::array phases{
		pinned_phase{ .sky = { .air = gse::celsius(10.0) }, .ticks = fluid_cold_ticks },
	};
	co_await weathered_basin(ctx, rain_basin_site(), phases);
}

auto sandbox::scenarios::render_camera(gse::scenario::context& ctx, const gse::vec3<gse::position>& target, const gse::length distance, const gse::length height) -> void {
	ctx.channels().push<gse::camera::request>({
		.target = scenario_camera::orbit_at(target, distance, height, gse::degrees(200.f)),
		.priority = 100,
		.blend_duration = {},
	});
}

auto sandbox::scenarios::fluid_render_two_liquids(gse::scenario::context& ctx) -> gse::async::task<> {
	co_await gse::scenario::wait_settled(ctx);
	ctx.channels().push<spawn_fluid_crate_request>({
		.crate = interface_crate(),
		.at_tick = static_cast<std::uint64_t>(fluid_two_liquids_drop_tick),
	});
	ctx.channels().push<gse::fluid::trace_span_request>({
		.ticks = static_cast<std::uint64_t>(fluid_two_liquids_ticks),
	});

	co_await film_stills(
		ctx,
		"fluid_render_two_liquids",
		{
			.target = gse::vec3<gse::position>(
				gse::meters(0.5f),
				gse::meters(0.02f),
				gse::meters(0.5f)
			),
			.distance = gse::meters(1.1f),
			.height = gse::meters(0.55f),
		},
		two_liquid_stills,
		static_cast<std::uint64_t>(fluid_two_liquids_ticks + fluid_trace_tail_frames)
	);
}

auto sandbox::scenarios::film_stills(gse::scenario::context& ctx, const std::string_view scenario, const still_view view, const std::span<const std::pair<std::string_view, std::uint64_t>> stills, const std::uint64_t frames) -> gse::async::task<> {
	co_await fluid_clock(ctx);
	const std::filesystem::path run_dir = std::format(
		"{}_{}",
		scenario,
		gse::system_clock::timestamp_filename()
	);
	for (std::uint64_t frame = 0; frame < frames; ++frame) {
		render_camera(ctx, view.target, view.distance, view.height);
		for (const auto& [name, at] : stills) {
			if (frame == at) {
				ctx.channels().push<gse::renderer::capture::screenshot_request>({
					.path = run_dir / std::format("{}.png", name),
				});
			}
		}
		co_await gse::scenario::wait_frames(ctx, 1);
	}
}

auto sandbox::scenarios::film_region(gse::scenario::context& ctx, const std::string_view scenario, const std::span<const std::pair<std::string_view, std::uint64_t>> stills) -> gse::async::task<> {
	co_await spawned_fluid(ctx);
	co_await gse::scenario::wait_settled(ctx);

	const std::optional<std::uint64_t> span = request_exchange_drop(ctx, &exchange_crate);
	const std::optional<cost_view> pool = pool_cost_view(ctx);
	if (!span || !pool) {
		co_return;
	}
	co_await film_stills(
		ctx,
		scenario,
		{ .target = pool->target, .distance = pool->distance, .height = pool->height },
		stills,
		*span + fluid_trace_tail_frames
	);
}

auto sandbox::scenarios::fluid_render_region(gse::scenario::context& ctx) -> gse::async::task<> {
	co_await film_region(ctx, "fluid_render_region", region_stills);
}

auto sandbox::scenarios::fluid_render_region_sweep(gse::scenario::context& ctx) -> gse::async::task<> {
	std::vector<std::string> names;
	std::vector<std::pair<std::string_view, std::uint64_t>> stills;
	names.reserve(region_sweep_last - region_sweep_first + 1);
	stills.reserve(region_sweep_last - region_sweep_first + 2);
	for (std::uint64_t frame = region_sweep_first; frame <= region_sweep_last; ++frame) {
		stills.emplace_back(names.emplace_back(std::format("f{:04}", frame)), frame);
	}
	stills.push_back(region_stills.back());
	co_await film_region(ctx, "fluid_render_region_sweep", stills);
}

auto sandbox::scenarios::fluid_render_cover(gse::scenario::context& ctx) -> gse::async::task<> {
	co_await gse::scenario::wait_settled(ctx);
	ctx.expect_eq(ctx.owners<gse::fluid::fluid_basin>().size(), std::size_t{ 1 });
	std::uint64_t until = fluid_weather_start_tick;
	std::vector<std::pair<std::string_view, std::uint64_t>> shots;
	for (const render_still& still : cover_stills) {
		ctx.channels().push<pin_weather_request>({
			.weather = basin_weather(rain_basin_site(), still.phase.sky),
			.from_tick = fluid_weather_start_tick,
			.ticks = still.phase.ticks,
		});
		until += still.phase.ticks;
		shots.emplace_back(still.name, until - render_still_lead);
	}

	co_await film_stills(
		ctx,
		"fluid_render_cover",
		{
			.target = gse::vec3<gse::position>(
				gse::meters(0.f),
				gse::meters(-1.2f),
				gse::meters(2.f)
			),
			.distance = gse::meters(7.f),
			.height = gse::meters(3.f),
		},
		shots,
		until + fluid_trace_tail_frames
	);
}

auto sandbox::scenarios::lab_cost_view() -> cost_view {
	return {
		.crate = cost_crate(),
		.target = cost_centre(),
		.distance = gse::meters(1.2f),
		.height = gse::meters(0.6f),
	};
}

auto sandbox::scenarios::pool_cost_view(gse::scenario::context& ctx) -> std::optional<cost_view> {
	const std::span<const gse::fluid::fluid_tank> tanks = ctx.components<gse::fluid::fluid_tank>();
	const std::span<const gse::fluid::fluid_basin> basins = ctx.components<gse::fluid::fluid_basin>();
	if (!ctx.expect(tanks.size() == 1 && basins.size() == 1)) {
		return std::nullopt;
	}
	const gse::fluid::fluid_tank& region = tanks.front();
	const fluid_crate crate = pool_crate(region, basins.front());
	const gse::length side = gse::quantity_cast<gse::length>(region.max.x() - region.min.x());
	return cost_view{
		.crate = crate,
		.target = gse::vec3<gse::position>(
			crate.center.x(),
			pool_surface(basins.front()),
			crate.center.z()
		),
		.distance = side * 3.f,
		.height = side * 1.5f,
	};
}

auto sandbox::scenarios::fluid_cost(gse::scenario::context& ctx) -> gse::async::task<> {
	co_await cost_run(
		ctx,
		{
			.drop_tick = fluid_cost_drop_tick,
			.frames = fluid_cost_frames,
			.trace_ticks = fluid_cost_trace_ticks,
		},
		lab_cost_view()
	);
}

auto sandbox::scenarios::fluid_cost_open(gse::scenario::context& ctx) -> gse::async::task<> {
	co_await cost_run(
		ctx,
		{
			.drop_tick = fluid_cost_drop_tick,
			.frames = fluid_cost_open_ticks - fluid_cost_exit_margin,
			.trace_ticks = fluid_cost_open_ticks,
		},
		lab_cost_view()
	);
}

auto sandbox::scenarios::fluid_cost_closed(gse::scenario::context& ctx) -> gse::async::task<> {
	co_await cost_run(
		ctx,
		{
			.frames = fluid_cost_closed_ticks - fluid_cost_exit_margin,
			.trace_ticks = fluid_cost_closed_ticks,
		},
		lab_cost_view()
	);
}

auto sandbox::scenarios::game_cost_run(gse::scenario::context& ctx, const cost_script script) -> gse::async::task<> {
	co_await spawned_fluid(ctx);
	const std::optional<cost_view> view = pool_cost_view(ctx);
	if (!view) {
		co_return;
	}
	co_await cost_run(ctx, script, *view);
}

auto sandbox::scenarios::fluid_game_cost(gse::scenario::context& ctx) -> gse::async::task<> {
	co_await game_cost_run(
		ctx,
		{
			.drop_tick = fluid_cost_drop_tick,
			.frames = fluid_cost_frames,
			.trace_ticks = fluid_cost_trace_ticks,
			.still = cost_still{
				.folder = "fluid_game_cost",
				.frame = fluid_game_cost_still_frame,
			},
		}
	);
}

auto sandbox::scenarios::game_cost_open(gse::scenario::context& ctx, const std::string_view stills) -> gse::async::task<> {
	co_await game_cost_run(
		ctx,
		{
			.drop_tick = fluid_cost_drop_tick,
			.frames = fluid_cost_open_ticks - fluid_cost_exit_margin,
			.trace_ticks = fluid_cost_open_ticks,
			.still = cost_still{ .folder = stills, .frame = fluid_game_cost_open_still_frame },
		}
	);
}

auto sandbox::scenarios::fluid_game_cost_open(gse::scenario::context& ctx) -> gse::async::task<> {
	co_await game_cost_open(ctx, "fluid_game_cost_open");
}

auto sandbox::scenarios::fluid_game_cost_shallow_open(gse::scenario::context& ctx) -> gse::async::task<> {
	co_await game_cost_open(ctx, "fluid_game_cost_shallow_open");
}

auto sandbox::scenarios::fluid_game_cost_closed(gse::scenario::context& ctx) -> gse::async::task<> {
	co_await game_cost_run(
		ctx,
		{
			.frames = fluid_cost_closed_ticks - fluid_cost_exit_margin,
			.trace_ticks = fluid_cost_closed_ticks,
		}
	);
}

auto sandbox::scenarios::cost_run(gse::scenario::context& ctx, const cost_script script, const cost_view view) -> gse::async::task<> {
	co_await gse::scenario::wait_settled(ctx);
	ctx.expect_eq(ctx.owners<gse::fluid::fluid_basin>().size(), std::size_t{ 1 });

	ctx.channels().push<pin_weather_request>({
		.weather = {
			.site = gse::find_or_generate_id("FluidCost Site"),
			.origin = gse::vec3<gse::position_t<double>>(
				gse::meters(5.12),
				gse::meters(0.0),
				gse::meters(5.12)
			),
			.extent = gse::meters(10.24) * gse::meters(10.24),
			.rain = gse::millimeters_per_hour(20.0),
			.drop_size = gse::millimeters(2.0),
			.kind = gse::surface_weather::precipitation::rain,
			.air_temperature = gse::celsius(12.0),
			.skin_temperature = gse::celsius(12.0),
			.visibility = gse::kilometers(2.0),
		},
		.from_tick = fluid_weather_start_tick,
		.ticks = fluid_cost_frames,
	});
	if (script.drop_tick) {
		ctx.channels().push<spawn_fluid_crate_request>({
			.crate = view.crate,
			.at_tick = *script.drop_tick,
		});
	}
	ctx.channels().push<gse::fluid::trace_span_request>({ .ticks = script.trace_ticks });
	std::optional<std::uint64_t> clock_frame;
	for (std::uint64_t frame = 0; frame < script.frames; ++frame) {
		if (!clock_frame && clock_running(ctx)) {
			clock_frame = frame;
		}
		render_camera(ctx, view.target, view.distance, view.height);
		if (clock_frame && script.still && frame == *clock_frame + script.still->frame) {
			ctx.channels().push<gse::renderer::capture::screenshot_request>({
				.path = std::filesystem::path(std::format("{}_{}", script.still->folder, gse::system_clock::timestamp_filename())) / "open.png",
			});
		}
		co_await gse::scenario::wait_frames(ctx, 1);
	}
	report_clock(ctx, clock_frame);
}

auto sandbox::scenarios::shower_wind() ->gse::vec2<gse::velocity_t<double>> {
	return gse::vec2<gse::velocity_t<double>>(
		gse::meters_per_second(3.0),
		gse::meters_per_second(1.0)
	);
}

auto sandbox::scenarios::fluid_precip_probe(gse::scenario::context& ctx) -> gse::async::task<> {
	co_await gse::scenario::wait_settled(ctx);
	ctx.channels().push<gse::fluid::precipitation_probe_request>({
		.min = shelter_min(),
		.max = shelter_max(),
	});

	const std::filesystem::path run_dir = std::format(
		"fluid_precip_probe_{}",
		gse::system_clock::timestamp_filename()
	);
	for (const shower& phase : showers) {
		gse::surface_weather::published weather = basin_weather(rain_basin_site(), phase.sky);
		weather.site = gse::find_or_generate_id("FluidShelter Site");
		weather.origin = gse::vec3<gse::position_t<double>>(
			gse::meters(0.0),
			gse::meters(0.0),
			gse::meters(0.0)
		);
		weather.wind = shower_wind();
		weather.gust = gse::meters_per_second(1.0);
		for (int frame = 0; frame < fluid_shower_frames; ++frame) {
			ctx.channels().push<gse::surface_weather::published>(weather);
			ctx.channels().push<gse::camera::request>({
				.target = scenario_camera::orbit_at(
					gse::vec3<gse::position>(gse::meters(0.f), gse::meters(1.2f), gse::meters(0.f)),
					gse::meters(7.f),
					gse::meters(1.6f),
					gse::degrees(200.f)
				),
				.priority = 100,
				.blend_duration = {},
			});
			if (frame == fluid_shower_frames / 2) {
				ctx.channels().push<gse::renderer::capture::screenshot_request>({
					.path = run_dir / std::format("{}.png", phase.name),
				});
			}
			co_await gse::scenario::wait_frames(ctx, 1);
		}
	}
}
