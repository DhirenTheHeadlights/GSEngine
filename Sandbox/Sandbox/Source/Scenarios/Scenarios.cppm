export module sandbox:scenarios;

import gse;
import gse.gpu_backend;
import gse.scenario;
import std;

import :dev_spawn_system;
import :spawn_params;

namespace sandbox::scenario_settings {
	using window = gse::window::data;
	using gui = gse::gui::data;
	using physics_debug = gse::renderer::physics_debug::data;
	using forward = gse::renderer::forward::data;
	using tonemap = gse::renderer::tonemap::data;
	using clouds = gse::renderer::cloud::data;
	using grid = gse::renderer::sdf_grid::data;
	using atmosphere = gse::renderer::atmosphere::data;
	using physics = gse::physics::data;
	using dev_spawn = sandbox::dev_spawn::data;
	using weather = gse::weather::data;
	using weather_trace = gse::weather::trace_settings;
	using weather_profile = gse::weather::profile_settings;
}

namespace ss = sandbox::scenario_settings;

namespace sandbox::scenarios {
	constexpr double weather_sun_probe_time_scale = 3600.0;
	constexpr double weather_sun_view_time_scale = 3600.0;
	constexpr double weather_held_suarez_time_scale = 432'000.0;
	constexpr double weather_resting_mountain_time_scale = 216'000.0;
	constexpr int fluid_game_columns = 40;
	constexpr int fluid_game_layers = 24;
	constexpr int fluid_game_shallow_layers = 4;
	constexpr int fluid_clock_allowance_frames = 10;
	constexpr int fluid_trace_tail_frames = 10;
	constexpr int fluid_clock_frames = fluid_clock_allowance_frames + fluid_trace_tail_frames;
	constexpr std::uint64_t fluid_weather_start_tick = 120;
	constexpr std::uint64_t fluid_rain_ticks = 5000;
	constexpr std::uint64_t fluid_dry_ticks = 1200;
	constexpr std::uint64_t fluid_cold_ticks = 1200;
	constexpr std::uint64_t player_spawn_tick = 600;
	constexpr std::uint64_t player_spawn_frames = 2;
	constexpr std::uint64_t player_settle_frames = 60;
	constexpr std::uint64_t player_wade_frames = 720;
	constexpr std::uint64_t player_float_frames = 600;
	constexpr std::uint64_t player_displace_frames = 600;
	constexpr std::uint64_t splash_run_frames = 150;
	constexpr std::uint64_t drop_run_frames = 45;
	constexpr std::uint64_t dive_stand_frames = 900;
	constexpr std::uint64_t rain_basin_player_tick = fluid_weather_start_tick + fluid_rain_ticks + fluid_dry_ticks + fluid_cold_ticks;

	constexpr auto player_entered_tick(
		std::uint64_t spawn_tick
	) -> std::uint64_t;

	constexpr auto player_frames(
		std::uint64_t last_tick
	) -> int;

	constexpr auto weather_sun_view_opening() -> gse::time_t<double>;

	auto press_key(
		gse::scenario::context& ctx,
		gse::key key
	) -> void;

	auto release_key(
		gse::scenario::context& ctx,
		gse::key key
	) -> void;

	auto find_proxy_owner(
		gse::scenario::context& ctx
	) -> std::optional<gse::id>;
}

constexpr auto sandbox::scenarios::player_entered_tick(const std::uint64_t spawn_tick) -> std::uint64_t {
	return spawn_tick + player_spawn_frames + player_settle_frames;
}

constexpr auto sandbox::scenarios::player_frames(const std::uint64_t last_tick) -> int {
	return static_cast<int>(last_tick) + fluid_clock_frames;
}

constexpr auto sandbox::scenarios::weather_sun_view_opening() -> gse::time_t<double> {
	return gse::hours(5.5);
}

export namespace sandbox::scenarios {
	[[= gse::scenario::info{
		.name = "physics_stress",
		.scene = "Sandbox",
		.headless = true,
		.bench = true,
	},
		= gse::scenario::pin<^^ss::dev_spawn::stress, ^^stress_scene_params::tumbler_radial_cubes>{ 6 },
		= gse::scenario::pin<^^ss::dev_spawn::stress, ^^stress_scene_params::tumbler_axial_cubes>{ 12 }
	]]
	auto physics_stress(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "physics_stress_via_input",
		.scene = "Sandbox",
		.headless = true,
	},
		= gse::scenario::pin<^^ss::dev_spawn::stress, ^^stress_scene_params::tumbler_radial_cubes>{ 6 },
		= gse::scenario::pin<^^ss::dev_spawn::stress, ^^stress_scene_params::tumbler_axial_cubes>{ 12 }
	]]
	auto physics_stress_via_input(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "physics_grow",
		.scene = "Sandbox",
		.headless = true,
		.gpu_solver = true,
		.bench = true,
	},
		= gse::scenario::pin<^^ss::dev_spawn::stress, ^^stress_scene_params::tumbler_radial_cubes>{ 8 },
		= gse::scenario::pin<^^ss::dev_spawn::stress, ^^stress_scene_params::tumbler_axial_cubes>{ 16 },
		= gse::scenario::pin<^^ss::dev_spawn::pyramid, ^^pyramid_scene_params::base_count>{ 70 }
	]]
	auto physics_grow(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "grass_sleep_bench",
		.scene = "Grass Rigid",
		.headless = true,
		.gpu_solver = true,
		.bench = true,
		.warmup_frames = 300,
		.frames = 600,
	}]]
	auto grass_sleep_bench(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[
		= gse::scenario::info{
			.name = "grass_render",
			.scene = "Grass",
			.gpu_solver = true,
			.bench = true,
			.pacing = gse::scenario::pacing::unpaced,
			.warmup_frames = 300,
			.frames = 600,
		},
		= gse::scenario::pin<^^ss::window::present_mode>{ gse::gpu::present_mode::immediate }
	]]
	auto grass_render(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "grass_walk",
		.scene = "Grass",
		.gpu_solver = true,
		.pacing = gse::scenario::pacing::unpaced,
		.warmup_frames = 300,
		.frames = 600,
	},
		= gse::scenario::pin<^^ss::window::present_mode>{ gse::gpu::present_mode::immediate },
		= gse::scenario::pin<^^ss::dev_spawn::characters, ^^character_spawn_params::origin_x>{ gse::meters(0.3f) },
		= gse::scenario::pin<^^ss::dev_spawn::characters, ^^character_spawn_params::origin_z>{ gse::meters(51.5f) }
	]]
	auto grass_walk(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[
		= gse::scenario::info{
			.name = "grass_rigid_render",
			.scene = "Grass Rigid",
			.gpu_solver = true,
			.bench = true,
			.pacing = gse::scenario::pacing::unpaced,
			.warmup_frames = 300,
			.frames = 600,
		},
		= gse::scenario::pin<^^ss::window::present_mode>{ gse::gpu::present_mode::immediate }
	]]
	auto grass_rigid_render(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{ .name = "grass_look", .scene = "Grass", .gpu_solver = true }]]
	auto grass_look(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{ .name = "grass_pan", .scene = "Grass", .gpu_solver = true }]]
	auto grass_pan(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{ .name = "grass_stride_look", .scene = "Grass", .gpu_solver = true },
		= gse::scenario::pin<^^ss::dev_spawn::characters, ^^character_spawn_params::origin_x>{ gse::meters(0.3f) },
		= gse::scenario::pin<^^ss::dev_spawn::characters, ^^character_spawn_params::origin_z>{ gse::meters(51.5f) }
	]]
	auto grass_stride_look(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{ .name = "render_stress", .scene = "Sandbox", .bench = true },
		= gse::scenario::pin<^^ss::window::present_mode>{ gse::gpu::present_mode::immediate },
		= gse::scenario::pin<^^ss::dev_spawn::stress, ^^stress_scene_params::tumbler_radial_cubes>{ 6 },
		= gse::scenario::pin<^^ss::dev_spawn::stress, ^^stress_scene_params::tumbler_axial_cubes>{ 12 }
	]]
	auto render_stress(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[
		= gse::scenario::info{
			.name = "sky_render_bench",
			.scene = "Sky",
			.bench = true,
			.warmup_frames = 0,
			.frames = 700,
		},
		= gse::scenario::pin<^^ss::window::present_mode>{ gse::gpu::present_mode::immediate },
		= gse::scenario::pin<^^ss::physics_debug::enabled>{ false },
		= gse::scenario::pin<^^ss::clouds::cloud_coverage>{ 0.45f },
		= gse::scenario::pin<^^ss::grid::fade_distance>{ gse::meters(14000.f) },
		= gse::scenario::pin<^^ss::grid::show_labels>{ false },
		= gse::scenario::pin<^^ss::grid::minor_spacing>{ gse::meters(50.f) },
		= gse::scenario::pin<^^ss::grid::major_spacing>{ gse::meters(500.f) }
	]]
	auto sky_render_bench(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "light_hall_bench",
		.scene = "LightHall",
		.bench = true,
		.warmup_frames = 0,
		.frames = 700,
	},
		= gse::scenario::pin<^^ss::window::present_mode>{ gse::gpu::present_mode::immediate },
		= gse::scenario::pin<^^ss::physics_debug::enabled>{ false },
		= gse::scenario::pin<^^ss::grid::enabled>{ false },
		= gse::scenario::pin<^^ss::dev_spawn::lights, ^^light_field_params::clusters>{ 26 },
		= gse::scenario::pin<^^ss::dev_spawn::lights, ^^light_field_params::lights_per_cluster>{ 14 },
		= gse::scenario::pin<^^ss::dev_spawn::lights, ^^light_field_params::cluster_radius>{ gse::meters(4.f) },
		= gse::scenario::pin<^^ss::dev_spawn::lights, ^^light_field_params::field_radius>{ gse::meters(52.f) },
		= gse::scenario::pin<^^ss::dev_spawn::lights, ^^light_field_params::field_height>{ gse::meters(9.f) },
		= gse::scenario::pin<^^ss::dev_spawn::lights, ^^light_field_params::intensity>{ gse::watts_per_square_meter(16.f) },
		= gse::scenario::pin<^^ss::dev_spawn::lights, ^^light_field_params::falloff_radius>{ gse::meters(36.f) },
		= gse::scenario::pin<^^ss::dev_spawn::lights, ^^light_field_params::drift>{ gse::meters(0.f) }
	]]
	auto light_hall_bench(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "carousel_bench",
		.scene = "Carousel",
		.headless = true,
		.bench = true,
		.warmup_frames = 0,
		.frames = 300,
	}]]
	auto carousel_bench(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "machines_bench",
		.scene = "Machines",
		.headless = true,
		.bench = true,
		.warmup_frames = 0,
		.frames = 400,
	}]]
	auto machines_bench(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "dominoes_bench",
		.scene = "Dominoes",
		.headless = true,
		.bench = true,
		.warmup_frames = 0,
		.frames = 300,
	}]]
	auto dominoes_bench(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "swings_bench",
		.scene = "Swings",
		.headless = true,
		.bench = true,
		.warmup_frames = 0,
		.frames = 400,
	}]]
	auto swings_bench(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[
		= gse::scenario::info{
			.name = "record_clip",
			.scene = "Sandbox",
			.video_encode = true,
			.warmup_frames = 0,
			.frames = 420,
		},
		= gse::scenario::pin<^^ss::window::present_mode>{ gse::gpu::present_mode::immediate },
		= gse::scenario::pin<^^ss::physics_debug::enabled>{ false }
	]]
	auto record_clip(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "solver_showcase",
		.scene = "Pyramid",
		.video_encode = true,
		.warmup_frames = 0,
		.frames = 780,
	},
		= gse::scenario::pin<^^ss::window::present_mode>{ gse::gpu::present_mode::immediate },
		= gse::scenario::pin<^^ss::dev_spawn::pyramid, ^^pyramid_scene_params::base_count>{ 60 },
		= gse::scenario::pin<^^ss::physics::velocity_sleep_threshold>{ gse::meters_per_second(0.f) },
		= gse::scenario::pin<^^ss::physics_debug::enabled>{ false }
	]]
	auto solver_showcase(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[
		= gse::scenario::info{
			.name = "atmosphere_showcase",
			.scene = "Sky",
			.video_encode = true,
			.warmup_frames = 0,
			.frames = 700,
		},
		= gse::scenario::pin<^^ss::window::present_mode>{ gse::gpu::present_mode::immediate },
		= gse::scenario::pin<^^ss::physics_debug::enabled>{ false },
		= gse::scenario::pin<^^ss::clouds::cloud_coverage>{ 0.45f },
		= gse::scenario::pin<^^ss::grid::fade_distance>{ gse::meters(14000.f) },
		= gse::scenario::pin<^^ss::grid::show_labels>{ false },
		= gse::scenario::pin<^^ss::grid::minor_spacing>{ gse::meters(50.f) },
		= gse::scenario::pin<^^ss::grid::major_spacing>{ gse::meters(500.f) }
	]]
	auto atmosphere_showcase(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[
		= gse::scenario::info{
			.name = "cloud_showcase",
			.scene = "Sky",
			.video_encode = true,
			.warmup_frames = 0,
			.frames = 1150,
		},
		= gse::scenario::pin<^^ss::window::present_mode>{ gse::gpu::present_mode::immediate },
		= gse::scenario::pin<^^ss::physics_debug::enabled>{ false },
		= gse::scenario::pin<^^ss::clouds::cloud_coverage>{ 0.50f },
		= gse::scenario::pin<^^ss::clouds::weather_contrast>{ 2.6f },
		= gse::scenario::pin<^^ss::clouds::cloud_type>{ 0.90f },
		= gse::scenario::pin<^^ss::clouds::shadow_strength>{ 1.0f },
		= gse::scenario::pin<^^ss::grid::show_labels>{ false },
		= gse::scenario::pin<^^ss::grid::fade_distance>{ gse::meters(1200.f) }
	]]
	auto cloud_showcase(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[
		= gse::scenario::info{
			.name = "tumbler_showcase",
			.scene = "Tumblers",
			.gpu_solver = true,
			.video_encode = true,
			.warmup_frames = 0,
			.frames = 1150,
		},
		= gse::scenario::pin<^^ss::window::present_mode>{ gse::gpu::present_mode::immediate },
		= gse::scenario::pin<^^ss::physics_debug::enabled>{ false },
		= gse::scenario::pin<^^ss::clouds::cloud_coverage>{ 0.40f },
		= gse::scenario::pin<^^ss::clouds::weather_contrast>{ 3.0f },
		= gse::scenario::pin<^^ss::clouds::shadow_strength>{ 1.0f },
		= gse::scenario::pin<^^ss::grid::show_labels>{ false },
		= gse::scenario::pin<^^ss::grid::fade_distance>{ gse::meters(400.f) }
	]]
	auto tumbler_showcase(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[
		= gse::scenario::info{
			.name = "sunset_showcase",
			.scene = "Sandbox",
			.video_encode = true,
			.warmup_frames = 0,
			.frames = 1700,
		},
		= gse::scenario::pin<^^ss::window::present_mode>{ gse::gpu::present_mode::immediate },
		= gse::scenario::pin<^^ss::physics_debug::enabled>{ false },
		= gse::scenario::pin<^^ss::clouds::cloud_coverage>{ 0.40f },
		= gse::scenario::pin<^^ss::clouds::weather_contrast>{ 3.0f },
		= gse::scenario::pin<^^ss::clouds::cloud_type>{ 0.85f },
		= gse::scenario::pin<^^ss::clouds::shadow_strength>{ 1.0f },
		= gse::scenario::pin<^^ss::grid::fade_distance>{ gse::meters(2000.f) },
		= gse::scenario::pin<^^ss::grid::show_labels>{ false }
	]]
	auto sunset_showcase(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "lighting_showcase",
		.scene = "Pyramid",
		.video_encode = true,
		.warmup_frames = 0,
		.frames = 660,
	},
		= gse::scenario::pin<^^ss::window::present_mode>{ gse::gpu::present_mode::immediate },
		= gse::scenario::pin<^^ss::dev_spawn::pyramid, ^^pyramid_scene_params::base_count>{ 34 },
		= gse::scenario::pin<^^ss::physics_debug::enabled>{ false },
		= gse::scenario::pin<^^ss::atmosphere::sun_elevation>{ gse::degrees(-8.f) }
	]]
	auto lighting_showcase(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "lighting_parity",
		.scene = "Pyramid",
		.warmup_frames = 0,
		.frames = 480,
	},
		= gse::scenario::pin<^^ss::window::present_mode>{ gse::gpu::present_mode::immediate },
		= gse::scenario::pin<^^ss::dev_spawn::pyramid, ^^pyramid_scene_params::base_count>{ 34 },
		= gse::scenario::pin<^^ss::physics_debug::enabled>{ false },
		= gse::scenario::pin<^^ss::atmosphere::sun_elevation>{ gse::degrees(25.f) }
	]]
	auto lighting_parity(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[
		= gse::scenario::info{
			.name = "resize_churn",
			.scene = "Pyramid",
			.warmup_frames = 0,
			.frames = 900,
		},
		= gse::scenario::pin<^^ss::physics_debug::enabled>{ false }
	]]
	auto resize_churn(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[
		= gse::scenario::info{
			.name = "textured_parity",
			.scene = "ParityTextured",
			.warmup_frames = 0,
			.frames = 480,
		},
		= gse::scenario::pin<^^ss::window::present_mode>{ gse::gpu::present_mode::immediate },
		= gse::scenario::pin<^^ss::physics_debug::enabled>{ false },
		= gse::scenario::pin<^^ss::atmosphere::sun_elevation>{ gse::degrees(25.f) }
	]]
	auto textured_parity(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "light_hall_showcase",
		.scene = "LightHall",
		.video_encode = true,
		.warmup_frames = 0,
		.frames = 900,
	},
		= gse::scenario::pin<^^ss::window::present_mode>{ gse::gpu::present_mode::immediate },
		= gse::scenario::pin<^^ss::physics_debug::enabled>{ false },
		= gse::scenario::pin<^^ss::grid::enabled>{ false },
		= gse::scenario::pin<^^ss::dev_spawn::lights, ^^light_field_params::clusters>{ 26 },
		= gse::scenario::pin<^^ss::dev_spawn::lights, ^^light_field_params::lights_per_cluster>{ 14 },
		= gse::scenario::pin<^^ss::dev_spawn::lights, ^^light_field_params::cluster_radius>{ gse::meters(4.f) },
		= gse::scenario::pin<^^ss::dev_spawn::lights, ^^light_field_params::field_radius>{ gse::meters(52.f) },
		= gse::scenario::pin<^^ss::dev_spawn::lights, ^^light_field_params::field_height>{ gse::meters(9.f) },
		= gse::scenario::pin<^^ss::dev_spawn::lights, ^^light_field_params::intensity>{ gse::watts_per_square_meter(16.f) },
		= gse::scenario::pin<^^ss::dev_spawn::lights, ^^light_field_params::falloff_radius>{ gse::meters(36.f) },
		= gse::scenario::pin<^^ss::dev_spawn::lights, ^^light_field_params::drift>{ gse::meters(5.f) }
	]]
	auto light_hall_showcase(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[
		= gse::scenario::info{
			.name = "carousel_showcase",
			.scene = "Carousel",
			.gpu_solver = true,
			.video_encode = true,
			.warmup_frames = 0,
			.frames = 1020,
		},
		= gse::scenario::pin<^^ss::window::present_mode>{ gse::gpu::present_mode::immediate },
		= gse::scenario::pin<^^ss::physics_debug::enabled>{ false },
		= gse::scenario::pin<^^ss::clouds::cloud_coverage>{ 0.40f },
		= gse::scenario::pin<^^ss::grid::show_labels>{ false },
		= gse::scenario::pin<^^ss::grid::fade_distance>{ gse::meters(400.f) }
	]]
	auto carousel_showcase(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[
		= gse::scenario::info{
			.name = "dominoes_showcase",
			.scene = "Dominoes",
			.video_encode = true,
			.warmup_frames = 0,
			.frames = 520,
		},
		= gse::scenario::pin<^^ss::window::present_mode>{ gse::gpu::present_mode::immediate },
		= gse::scenario::pin<^^ss::physics_debug::enabled>{ false },
		= gse::scenario::pin<^^ss::grid::show_labels>{ false },
		= gse::scenario::pin<^^ss::grid::fade_distance>{ gse::meters(400.f) }
	]]
	auto dominoes_showcase(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[
		= gse::scenario::info{
			.name = "sky_horizon_probe",
			.scene = "Sky",
			.warmup_frames = 0,
			.frames = 1080,
		},
		= gse::scenario::pin<^^ss::window::present_mode>{ gse::gpu::present_mode::immediate },
		= gse::scenario::pin<^^ss::physics_debug::enabled>{ false },
		= gse::scenario::pin<^^ss::grid::enabled>{ false },
		= gse::scenario::pin<^^ss::clouds::cloud_coverage>{ 0.45f },
		= gse::scenario::pin<^^ss::forward::reflection_quality>{ gse::renderer::forward::reflection_quality_level::high },
		= gse::scenario::pin<^^ss::tonemap::adaptation_time_bright>{ gse::seconds(0.05f) },
		= gse::scenario::pin<^^ss::tonemap::adaptation_time_dark>{ gse::seconds(0.05f) }
	]]
	auto sky_horizon_probe(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[
		= gse::scenario::info{
			.name = "cloud_quality_probe",
			.scene = "Sky",
			.warmup_frames = 0,
			.frames = 2600,
		},
		= gse::scenario::pin<^^ss::window::present_mode>{ gse::gpu::present_mode::immediate },
		= gse::scenario::pin<^^ss::gui::visible>{ false },
		= gse::scenario::pin<^^ss::physics_debug::enabled>{ false },
		= gse::scenario::pin<^^ss::grid::enabled>{ false },
		= gse::scenario::pin<^^ss::clouds::enabled>{ true },
		= gse::scenario::pin<^^ss::clouds::cloud_bottom>{ gse::kilometers(1.5f) },
		= gse::scenario::pin<^^ss::clouds::cloud_top>{ gse::kilometers(6.f) },
		= gse::scenario::pin<^^ss::clouds::cloud_coverage>{ 0.5f },
		= gse::scenario::pin<^^ss::clouds::cloud_type>{ 0.8f },
		= gse::scenario::pin<^^ss::clouds::extinction>{ gse::per_kilometer(40.f) },
		= gse::scenario::pin<^^ss::clouds::albedo>{ 0.99f },
		= gse::scenario::pin<^^ss::clouds::multi_scatter_strength>{ 0.5f },
		= gse::scenario::pin<^^ss::clouds::multi_scatter_extinction>{ 0.25f },
		= gse::scenario::pin<^^ss::clouds::powder_strength>{ 0.5f },
		= gse::scenario::pin<^^ss::clouds::shape_scale>{ gse::per_kilometer(0.3f) },
		= gse::scenario::pin<^^ss::clouds::detail_scale>{ gse::per_kilometer(0.6f) },
		= gse::scenario::pin<^^ss::clouds::detail_erosion>{ 0.35f },
		= gse::scenario::pin<^^ss::clouds::phase_g_forward>{ 0.8f },
		= gse::scenario::pin<^^ss::clouds::phase_g_back>{ -0.3f },
		= gse::scenario::pin<^^ss::clouds::phase_blend>{ 0.65f },
		= gse::scenario::pin<^^ss::clouds::ambient_strength>{ 1.f },
		= gse::scenario::pin<^^ss::clouds::max_distance>{ gse::kilometers(80.f) },
		= gse::scenario::pin<^^ss::clouds::wind_offset>{ { gse::kilometers(0.f), gse::kilometers(0.f), gse::kilometers(0.f) } },
		= gse::scenario::pin<^^ss::clouds::weather_scale>{ gse::per_kilometer(0.015f) },
		= gse::scenario::pin<^^ss::clouds::weather_phase>{ 0.f },
		= gse::scenario::pin<^^ss::clouds::weather_contrast>{ 2.2f },
		= gse::scenario::pin<^^ss::clouds::weather_type_influence>{ 0.6f },
		= gse::scenario::pin<^^ss::clouds::shadow_strength>{ 1.f },
		= gse::scenario::pin<^^ss::clouds::shadow_map_resolution>{ 512 },
		= gse::scenario::pin<^^ss::clouds::shadow_extent>{ gse::kilometers(40.f) },
		= gse::scenario::pin<^^ss::tonemap::adaptation_time_bright>{ gse::seconds(0.05f) },
		= gse::scenario::pin<^^ss::tonemap::adaptation_time_dark>{ gse::seconds(0.05f) }
	]]
	auto cloud_quality_probe(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "hall_horizon_probe",
		.scene = "LightHall",
		.warmup_frames = 0,
		.frames = 1080,
	},
		= gse::scenario::pin<^^ss::window::present_mode>{ gse::gpu::present_mode::immediate },
		= gse::scenario::pin<^^ss::physics_debug::enabled>{ false },
		= gse::scenario::pin<^^ss::grid::enabled>{ false },
		= gse::scenario::pin<^^ss::dev_spawn::lights, ^^light_field_params::clusters>{ 26 },
		= gse::scenario::pin<^^ss::dev_spawn::lights, ^^light_field_params::lights_per_cluster>{ 14 },
		= gse::scenario::pin<^^ss::dev_spawn::lights, ^^light_field_params::cluster_radius>{ gse::meters(4.f) },
		= gse::scenario::pin<^^ss::dev_spawn::lights, ^^light_field_params::field_radius>{ gse::meters(52.f) },
		= gse::scenario::pin<^^ss::dev_spawn::lights, ^^light_field_params::field_height>{ gse::meters(9.f) },
		= gse::scenario::pin<^^ss::dev_spawn::lights, ^^light_field_params::intensity>{ gse::watts_per_square_meter(16.f) },
		= gse::scenario::pin<^^ss::dev_spawn::lights, ^^light_field_params::falloff_radius>{ gse::meters(36.f) },
		= gse::scenario::pin<^^ss::dev_spawn::lights, ^^light_field_params::drift>{ gse::meters(0.f) },
		= gse::scenario::pin<^^ss::tonemap::adaptation_time_bright>{ gse::seconds(0.05f) },
		= gse::scenario::pin<^^ss::tonemap::adaptation_time_dark>{ gse::seconds(0.05f) }
	]]
	auto hall_horizon_probe(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "scene_reset",
		.scene = "Pyramid",
		.headless = true,
		.gpu_solver = true,
		.warmup_frames = 0,
		.frames = 240,
	},
		= gse::scenario::pin<^^ss::dev_spawn::pyramid, ^^pyramid_scene_params::base_count>{ 12 },
		= gse::scenario::pin<^^ss::dev_spawn::strike, ^^pyramid_strike_params::row_begin>{ 4 },
		= gse::scenario::pin<^^ss::dev_spawn::strike, ^^pyramid_strike_params::rows>{ 3 }
	]]
	auto scene_reset(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "scene_reset_cpu",
		.scene = "Pyramid",
		.headless = true,
		.warmup_frames = 0,
		.frames = 240,
	},
		= gse::scenario::pin<^^ss::dev_spawn::pyramid, ^^pyramid_scene_params::base_count>{ 12 },
		= gse::scenario::pin<^^ss::dev_spawn::strike, ^^pyramid_strike_params::row_begin>{ 4 },
		= gse::scenario::pin<^^ss::dev_spawn::strike, ^^pyramid_strike_params::rows>{ 3 }
	]]
	auto scene_reset_cpu(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "relaunch_probe",
		.headless = true,
		.warmup_frames = 0,
		.frames = 10,
	}]]
	auto relaunch_probe(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "web_host_probe",
		.pacing = gse::scenario::pacing::wall_clock,
		.warmup_frames = 0,
		.frames = 600,
	}]]
	auto web_host_probe(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "web_idle_probe",
		.pacing = gse::scenario::pacing::wall_clock,
		.warmup_frames = 0,
		.frames = 80,
	}]]
	auto web_idle_probe(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "web_pointer_probe",
		.pacing = gse::scenario::pacing::wall_clock,
		.warmup_frames = 0,
		.frames = 300,
	}]]
	auto web_pointer_probe(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "web_persist_write",
		.headless = true,
		.warmup_frames = 0,
		.frames = 10,
	}]]
	auto web_persist_write(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "web_persist_read",
		.headless = true,
		.warmup_frames = 0,
		.frames = 10,
	}]]
	auto web_persist_read(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{ .name = "locomotion", .scene = "Sandbox", .headless = true },
		= gse::scenario::pin<^^ss::dev_spawn::characters, ^^character_spawn_params::count>{ 8 }
	]]
	auto locomotion(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "mouse_latch_look",
		.scene = "Sandbox",
		.warmup_frames = 120,
		.frames = 240,
	}]]
	auto mouse_latch_look(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[
		= gse::scenario::info{
			.name = "character_gpu_bench",
			.scene = "Sandbox",
			.gpu_solver = true,
			.bench = true,
			.warmup_frames = 300,
			.frames = 600,
		},
		= gse::scenario::pin<^^ss::window::present_mode>{ gse::gpu::present_mode::immediate }
	]]
	auto character_gpu_bench(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "character_gpu_bench_headless",
		.scene = "Sandbox",
		.headless = true,
		.gpu_solver = true,
		.bench = true,
		.warmup_frames = 300,
		.frames = 600,
	}]]
	auto character_gpu_bench_headless(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "pyramid",
		.scene = "Pyramid",
		.headless = true,
		.backend_variants = true,
		.bench = true,
		.warmup_frames = 0,
	}]]
	auto pyramid(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "pyramid16k_cpu",
		.scene = "Pyramid",
		.headless = true,
		.bench = true,
		.warmup_frames = 0,
	},
		= gse::scenario::pin<^^ss::dev_spawn::pyramid, ^^pyramid_scene_params::base_count>{ 180 },
		= gse::scenario::pin<^^ss::physics::solver_iterations>{ 40 }
	]]
	auto pyramid16k_cpu(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "net_walk",
		.headless = false,
		.backend_variants = true,
		.pacing = gse::scenario::pacing::wall_clock,
		.warmup_frames = 0,
		.frames = 2400,
	}]]
	auto net_walk(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "rollback_reference",
		.scene = "Pyramid",
		.headless = true,
		.gpu_solver = false,
		.warmup_frames = 0,
		.frames = 120,
	},
		= gse::scenario::pin<^^ss::dev_spawn::pyramid, ^^pyramid_scene_params::base_count>{ 20 },
		= gse::scenario::pin<^^ss::physics::rollback_history_steps>{ 90 }
	]]
	auto rollback_reference(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "rollback_replay",
		.scene = "Pyramid",
		.headless = true,
		.gpu_solver = false,
		.warmup_frames = 0,
		.frames = 120,
	},
		= gse::scenario::pin<^^ss::dev_spawn::pyramid, ^^pyramid_scene_params::base_count>{ 20 },
		= gse::scenario::pin<^^ss::physics::rollback_history_steps>{ 90 }
	]]
	auto rollback_replay(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "rollback_reference_gpu",
		.scene = "Pyramid",
		.headless = true,
		.gpu_solver = true,
		.warmup_frames = 0,
		.frames = 120,
	},
		= gse::scenario::pin<^^ss::dev_spawn::pyramid, ^^pyramid_scene_params::base_count>{ 20 },
		= gse::scenario::pin<^^ss::physics::rollback_history_steps>{ 30 }
	]]
	auto rollback_reference_gpu(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "rollback_replay_gpu",
		.scene = "Pyramid",
		.headless = true,
		.gpu_solver = true,
		.warmup_frames = 0,
		.frames = 120,
	},
		= gse::scenario::pin<^^ss::dev_spawn::pyramid, ^^pyramid_scene_params::base_count>{ 20 },
		= gse::scenario::pin<^^ss::physics::rollback_history_steps>{ 30 }
	]]
	auto rollback_replay_gpu(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "rollback_impulse_reference",
		.scene = "Pyramid",
		.headless = true,
		.gpu_solver = false,
		.warmup_frames = 0,
		.frames = 120,
	},
		= gse::scenario::pin<^^ss::dev_spawn::pyramid, ^^pyramid_scene_params::base_count>{ 20 },
		= gse::scenario::pin<^^ss::physics::rollback_history_steps>{ 90 }
	]]
	auto rollback_impulse_reference(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "rollback_impulse_replay",
		.scene = "Pyramid",
		.headless = true,
		.gpu_solver = false,
		.warmup_frames = 0,
		.frames = 120,
	},
		= gse::scenario::pin<^^ss::dev_spawn::pyramid, ^^pyramid_scene_params::base_count>{ 20 },
		= gse::scenario::pin<^^ss::physics::rollback_history_steps>{ 90 }
	]]
	auto rollback_impulse_replay(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "rollback_impulse_reference_gpu",
		.scene = "Pyramid",
		.headless = true,
		.gpu_solver = true,
		.warmup_frames = 0,
		.frames = 120,
	},
		= gse::scenario::pin<^^ss::dev_spawn::pyramid, ^^pyramid_scene_params::base_count>{ 20 },
		= gse::scenario::pin<^^ss::physics::rollback_history_steps>{ 30 }
	]]
	auto rollback_impulse_reference_gpu(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "rollback_impulse_replay_gpu",
		.scene = "Pyramid",
		.headless = true,
		.gpu_solver = true,
		.warmup_frames = 0,
		.frames = 120,
	},
		= gse::scenario::pin<^^ss::dev_spawn::pyramid, ^^pyramid_scene_params::base_count>{ 20 },
		= gse::scenario::pin<^^ss::physics::rollback_history_steps>{ 30 }
	]]
	auto rollback_impulse_replay_gpu(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "rollback_reference_character",
		.scene = "Sandbox",
		.headless = true,
		.gpu_solver = false,
		.warmup_frames = 0,
		.frames = 600,
	},
		= gse::scenario::pin<^^ss::dev_spawn::characters, ^^character_spawn_params::count>{ 2 },
		= gse::scenario::pin<^^ss::physics::rollback_history_steps>{ 90 }
	]]
	auto rollback_reference_character(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "rollback_replay_character",
		.scene = "Sandbox",
		.headless = true,
		.gpu_solver = false,
		.warmup_frames = 0,
		.frames = 600,
	},
		= gse::scenario::pin<^^ss::dev_spawn::characters, ^^character_spawn_params::count>{ 2 },
		= gse::scenario::pin<^^ss::physics::rollback_history_steps>{ 90 }
	]]
	auto rollback_replay_character(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "rollback_reference_stress",
		.scene = "Sandbox",
		.headless = true,
		.gpu_solver = false,
		.warmup_frames = 0,
		.frames = 240,
	},
		= gse::scenario::pin<^^ss::dev_spawn::stress, ^^stress_scene_params::tumbler_radial_cubes>{ 6 },
		= gse::scenario::pin<^^ss::dev_spawn::stress, ^^stress_scene_params::tumbler_axial_cubes>{ 12 },
		= gse::scenario::pin<^^ss::physics::rollback_history_steps>{ 90 }
	]]
	auto rollback_reference_stress(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "rollback_replay_stress",
		.scene = "Sandbox",
		.headless = true,
		.gpu_solver = false,
		.warmup_frames = 0,
		.frames = 240,
	},
		= gse::scenario::pin<^^ss::dev_spawn::stress, ^^stress_scene_params::tumbler_radial_cubes>{ 6 },
		= gse::scenario::pin<^^ss::dev_spawn::stress, ^^stress_scene_params::tumbler_axial_cubes>{ 12 },
		= gse::scenario::pin<^^ss::physics::rollback_history_steps>{ 90 }
	]]
	auto rollback_replay_stress(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{ .name = "parity_stress_cpu", .scene = "Sandbox", .headless = true }]]
	auto parity_stress_cpu(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "parity_stress_gpu",
		.scene = "Sandbox",
		.headless = true,
		.gpu_solver = true,
	},
		= gse::scenario::pin<^^ss::dev_spawn::stress, ^^stress_scene_params::tumbler_radial_cubes>{ 6 },
		= gse::scenario::pin<^^ss::dev_spawn::stress, ^^stress_scene_params::tumbler_axial_cubes>{ 12 }
	]]
	auto parity_stress_gpu(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "parity_nojoints_gpu",
		.scene = "Sandbox",
		.headless = true,
		.gpu_solver = true,
		.warmup_frames = 0,
	}]]
	auto parity_nojoints_gpu(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "parity_empty_gpu",
		.scene = "Sandbox",
		.headless = true,
		.gpu_solver = true,
		.warmup_frames = 0,
	}]]
	auto parity_empty_gpu(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "parity_jointsonly",
		.scene = "Sandbox",
		.headless = true,
		.backend_variants = true,
		.warmup_frames = 0,
	}]]
	auto parity_jointsonly(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "parity_drop",
		.scene = "ParityDrop",
		.headless = true,
		.backend_variants = true,
		.warmup_frames = 0,
	}]]
	auto parity_drop(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "parity_pair",
		.scene = "ParityPair",
		.headless = true,
		.backend_variants = true,
		.warmup_frames = 0,
	}]]
	auto parity_pair(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "parity_stack",
		.scene = "ParityStack",
		.headless = true,
		.backend_variants = true,
		.warmup_frames = 0,
	}]]
	auto parity_stack(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "parity_cluster",
		.scene = "ParityCluster",
		.headless = true,
		.backend_variants = true,
		.warmup_frames = 0,
	}]]
	auto parity_cluster(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "parity_heap",
		.scene = "ParityHeap",
		.headless = true,
		.backend_variants = true,
		.warmup_frames = 0,
	}]]
	auto parity_heap(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "parity_mound",
		.scene = "ParityMound",
		.headless = true,
		.backend_variants = true,
		.warmup_frames = 0,
	}]]
	auto parity_mound(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "parity_pile",
		.scene = "ParityPile",
		.headless = true,
		.backend_variants = true,
		.warmup_frames = 0,
	}]]
	auto parity_pile(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "parity_hull_pile",
		.scene = "ParityHullPile",
		.headless = true,
		.backend_variants = true,
		.warmup_frames = 0,
	}]]
	auto parity_hull_pile(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "parity_overlap",
		.scene = "ParityOverlap",
		.headless = true,
		.backend_variants = true,
		.warmup_frames = 0,
	}]]
	auto parity_overlap(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "parity_shapes",
		.scene = "ParityShapes",
		.headless = true,
		.backend_variants = true,
		.warmup_frames = 0,
	}]]
	auto parity_shapes(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "parity_domino",
		.scene = "ParityDomino",
		.headless = true,
		.backend_variants = true,
		.warmup_frames = 0,
	}]]
	auto parity_domino(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "audio_stress",
		.scene = "Sandbox",
		.headless = true,
		.gpu_solver = false,
		.bench = true,
		.record_audio = true,
		.warmup_frames = 0,
		.frames = 600,
	}]]
	auto audio_stress(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "audio_stress_device",
		.scene = "Sandbox",
		.gpu_solver = false,
		.bench = true,
		.pacing = gse::scenario::pacing::wall_clock,
		.warmup_frames = 0,
		.frames = 480,
	}]]
	auto audio_stress_device(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "audio_spatial_probe",
		.scene = "AudioProbe",
		.headless = true,
		.gpu_solver = false,
		.record_audio = true,
		.warmup_frames = 0,
		.frames = 900,
	}]]
	auto audio_spatial_probe(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[
		= gse::scenario::info{
			.name = "audio_binaural_probe",
			.scene = "AudioProbe",
			.headless = true,
			.gpu_solver = false,
			.record_audio = true,
			.warmup_frames = 0,
			.frames = 900,
		},
		= gse::scenario::pin<^^gse::audio::data::listening>{ gse::audio::listening_mode::headphones }
	]]
	auto audio_binaural_probe(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "audio_occlusion_probe",
		.scene = "AudioOcclusion",
		.headless = true,
		.gpu_solver = false,
		.record_audio = true,
		.warmup_frames = 0,
		.frames = 960,
	}]]
	auto audio_occlusion_probe(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[
		= gse::scenario::info{
			.name = "audio_occlusion_probe_headphones",
			.scene = "AudioOcclusion",
			.headless = true,
			.gpu_solver = false,
			.record_audio = true,
			.warmup_frames = 0,
			.frames = 960,
		},
		= gse::scenario::pin<^^gse::audio::data::listening>{ gse::audio::listening_mode::headphones }
	]]
	auto audio_occlusion_probe_headphones(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "audio_occlusion_stress",
		.scene = "Sandbox",
		.headless = true,
		.gpu_solver = false,
		.bench = true,
		.warmup_frames = 0,
		.frames = 600,
	},
		= gse::scenario::pin<^^ss::dev_spawn::stress, ^^stress_scene_params::tumbler_radial_cubes>{ 6 },
		= gse::scenario::pin<^^ss::dev_spawn::stress, ^^stress_scene_params::tumbler_axial_cubes>{ 12 }
	]]
	auto audio_occlusion_stress(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "audio_yard_listen",
		.scene = "AudioYard",
		.gpu_solver = false,
		.record_audio = true,
		.warmup_frames = 0,
		.frames = 600,
	}]]
	auto audio_yard_listen(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "audio_yard_solo_open",
		.scene = "AudioYardSoloOpen",
		.headless = true,
		.gpu_solver = false,
		.record_audio = true,
		.warmup_frames = 0,
		.frames = 600,
	}]]
	auto audio_yard_solo_open(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "audio_yard_solo_wall",
		.scene = "AudioYardSoloWall",
		.headless = true,
		.gpu_solver = false,
		.record_audio = true,
		.warmup_frames = 0,
		.frames = 600,
	}]]
	auto audio_yard_solo_wall(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "audio_yard_solo_pillar",
		.scene = "AudioYardSoloPillar",
		.headless = true,
		.gpu_solver = false,
		.record_audio = true,
		.warmup_frames = 0,
		.frames = 600,
	}]]
	auto audio_yard_solo_pillar(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[
		= gse::scenario::info{
			.name = "audio_contact_probe",
			.scene = "AudioContact",
			.headless = true,
			.gpu_solver = false,
			.record_audio = true,
			.warmup_frames = 0,
			.frames = 1020,
		},
		= gse::scenario::pin<^^gse::audio::data::trace_contacts>{ true }
	]]
	auto audio_contact_probe(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[
		= gse::scenario::info{
			.name = "audio_contact_probe_gpu",
			.scene = "AudioContact",
			.headless = true,
			.gpu_solver = true,
			.record_audio = true,
			.warmup_frames = 0,
			.frames = 1020,
		},
		= gse::scenario::pin<^^gse::audio::data::trace_contacts>{ true },
		= gse::scenario::pin<^^ss::physics::gpu_contact_snapshot>{ true }
	]]
	auto audio_contact_probe_gpu(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "audio_contact_stress",
		.scene = "Sandbox",
		.headless = true,
		.gpu_solver = false,
		.bench = true,
		.warmup_frames = 0,
		.frames = 600,
	},
		= gse::scenario::pin<^^ss::dev_spawn::stress, ^^stress_scene_params::tumbler_radial_cubes>{ 6 },
		= gse::scenario::pin<^^ss::dev_spawn::stress, ^^stress_scene_params::tumbler_axial_cubes>{ 12 },
		= gse::scenario::pin<^^gse::audio::data::reverb, ^^gse::audio::reverb_settings::enabled>{ false }
	]]
	auto audio_contact_stress(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[
		= gse::scenario::info{
			.name = "audio_modal_probe",
			.scene = "AudioModal",
			.headless = true,
			.gpu_solver = false,
			.record_audio = true,
			.warmup_frames = 0,
			.frames = 2040,
		},
		= gse::scenario::pin<^^gse::audio::data::trace_contacts>{ true },
		= gse::scenario::pin<^^gse::audio::data::rub_sounds>{ false }
	]]
	auto audio_modal_probe(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[
		= gse::scenario::info{
			.name = "audio_modal_probe_wood",
			.scene = "AudioModal",
			.headless = true,
			.gpu_solver = false,
			.record_audio = true,
			.warmup_frames = 0,
			.frames = 2040,
		},
		= gse::scenario::pin<^^gse::audio::data::trace_contacts>{ true },
		= gse::scenario::pin<^^gse::audio::data::rub_sounds>{ false }
	]]
	auto audio_modal_probe_wood(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[
		= gse::scenario::info{
			.name = "audio_modal_probe_glass",
			.scene = "AudioModal",
			.headless = true,
			.gpu_solver = false,
			.record_audio = true,
			.warmup_frames = 0,
			.frames = 2040,
		},
		= gse::scenario::pin<^^gse::audio::data::trace_contacts>{ true },
		= gse::scenario::pin<^^gse::audio::data::rub_sounds>{ false }
	]]
	auto audio_modal_probe_glass(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "audio_modal_stress_device",
		.scene = "AudioModal",
		.gpu_solver = false,
		.bench = true,
		.pacing = gse::scenario::pacing::wall_clock,
		.warmup_frames = 0,
		.frames = 1000,
	}]]
	auto audio_modal_stress_device(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[
		= gse::scenario::info{
			.name = "audio_slide_probe",
			.scene = "AudioSlide",
			.headless = true,
			.gpu_solver = false,
			.record_audio = true,
			.warmup_frames = 0,
			.frames = 660,
		},
		= gse::scenario::pin<^^gse::audio::data::trace_contacts>{ true }
	]]
	auto audio_slide_probe(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[
		= gse::scenario::info{
			.name = "audio_roll_probe",
			.scene = "AudioRoll",
			.headless = true,
			.gpu_solver = false,
			.record_audio = true,
			.warmup_frames = 0,
			.frames = 1200,
		},
		= gse::scenario::pin<^^gse::audio::data::trace_contacts>{ true }
	]]
	auto audio_roll_probe(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "audio_reverb_probe",
		.scene = "AudioReverb",
		.headless = true,
		.gpu_solver = false,
		.record_audio = true,
		.warmup_frames = 0,
		.frames = 720,
	},
		= gse::scenario::pin<^^gse::audio::data::reverb, ^^gse::audio::reverb_settings::trace>{ true }
	]]
	auto audio_reverb_probe(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "audio_reverb_doorway_probe",
		.scene = "AudioReverbDoorway",
		.headless = true,
		.gpu_solver = false,
		.record_audio = true,
		.warmup_frames = 0,
		.frames = 1320,
	},
		= gse::scenario::pin<^^gse::audio::data::reverb, ^^gse::audio::reverb_settings::trace>{ true }
	]]
	auto audio_reverb_doorway_probe(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "audio_reverb_doorway_probe_dry",
		.scene = "AudioReverbDoorway",
		.headless = true,
		.gpu_solver = false,
		.record_audio = true,
		.warmup_frames = 0,
		.frames = 1320,
	},
		= gse::scenario::pin<^^gse::audio::data::reverb, ^^gse::audio::reverb_settings::enabled>{ false }
	]]
	auto audio_reverb_doorway_probe_dry(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "audio_reverb_stress_device",
		.scene = "AudioReverbHall",
		.gpu_solver = false,
		.bench = true,
		.pacing = gse::scenario::pacing::wall_clock,
		.warmup_frames = 0,
		.frames = 1000,
	},
		= gse::scenario::pin<^^gse::audio::data::reverb, ^^gse::audio::reverb_settings::trace>{ true }
	]]
	auto audio_reverb_stress_device(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "audio_device_boot",
		.scene = "AudioReverbHall",
		.gpu_solver = false,
		.pacing = gse::scenario::pacing::wall_clock,
		.warmup_frames = 0,
		.frames = 90,
	}]]
	auto audio_device_boot(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "audio_reverb_flight",
		.scene = "AudioReverbHall",
		.headless = true,
		.gpu_solver = false,
		.record_audio = true,
		.warmup_frames = 0,
		.frames = 600,
	}]]
	auto audio_reverb_flight(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "weather_sun_probe_feb",
		.scene = "WeatherEarth",
		.headless = true,
		.warmup_frames = 0,
		.frames = 3000,
	},
		= gse::scenario::pin<^^ss::weather::start>{ gse::days(41.0) - gse::minutes(30.0) },
		= gse::scenario::pin<^^ss::weather::time_scale>{ weather_sun_probe_time_scale },
		= gse::scenario::pin<^^ss::weather::trace, ^^ss::weather_trace::interval>{ gse::seconds(60.0) }
	]]
	auto weather_sun_probe_feb(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "weather_sun_probe_jun",
		.scene = "WeatherEarth",
		.headless = true,
		.warmup_frames = 0,
		.frames = 3000,
	},
		= gse::scenario::pin<^^ss::weather::start>{ gse::days(171.0) - gse::minutes(30.0) },
		= gse::scenario::pin<^^ss::weather::time_scale>{ weather_sun_probe_time_scale },
		= gse::scenario::pin<^^ss::weather::trace, ^^ss::weather_trace::interval>{ gse::seconds(60.0) }
	]]
	auto weather_sun_probe_jun(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "weather_sun_probe_nov",
		.scene = "WeatherEarth",
		.headless = true,
		.warmup_frames = 0,
		.frames = 3000,
	},
		= gse::scenario::pin<^^ss::weather::start>{ gse::days(306.0) - gse::minutes(30.0) },
		= gse::scenario::pin<^^ss::weather::time_scale>{ weather_sun_probe_time_scale },
		= gse::scenario::pin<^^ss::weather::trace, ^^ss::weather_trace::interval>{ gse::seconds(60.0) }
	]]
	auto weather_sun_probe_nov(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "weather_sun_probe_dec",
		.scene = "WeatherEarth",
		.headless = true,
		.warmup_frames = 0,
		.frames = 3000,
	},
		= gse::scenario::pin<^^ss::weather::start>{ gse::days(354.0) - gse::minutes(30.0) },
		= gse::scenario::pin<^^ss::weather::time_scale>{ weather_sun_probe_time_scale },
		= gse::scenario::pin<^^ss::weather::trace, ^^ss::weather_trace::interval>{ gse::seconds(60.0) }
	]]
	auto weather_sun_probe_dec(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "weather_twin_year_probe",
		.scene = "WeatherTwin",
		.headless = true,
		.warmup_frames = 0,
		.frames = 3000,
	},
		= gse::scenario::pin<^^ss::weather::start>{ gse::days(-1.0) },
		= gse::scenario::pin<^^ss::weather::time_scale>{ 518'400.0 },
		= gse::scenario::pin<^^ss::weather::trace, ^^ss::weather_trace::interval>{ gse::hours(6.0) }
	]]
	auto weather_twin_year_probe(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "weather_sun_view",
		.scene = "WeatherEarth",
		.warmup_frames = 0,
		.frames = 820,
	},
		= gse::scenario::pin<^^ss::window::present_mode>{ gse::gpu::present_mode::immediate },
		= gse::scenario::pin<^^ss::gui::visible>{ false },
		= gse::scenario::pin<^^ss::physics_debug::enabled>{ false },
		= gse::scenario::pin<^^ss::grid::enabled>{ false },
		= gse::scenario::pin<^^ss::tonemap::adaptation_time_bright>{ gse::seconds(0.05f) },
		= gse::scenario::pin<^^ss::tonemap::adaptation_time_dark>{ gse::seconds(0.05f) },
		= gse::scenario::pin<^^ss::weather::start>{ gse::days(78.0) + weather_sun_view_opening() },
		= gse::scenario::pin<^^ss::weather::time_scale>{ weather_sun_view_time_scale },
		= gse::scenario::pin<^^ss::weather::trace, ^^ss::weather_trace::interval>{ gse::seconds(60.0) },
		= gse::scenario::pin<^^ss::weather::trace, ^^ss::weather_trace::sun>{ true }
	]]
	auto weather_sun_view(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "weather_column_probe",
		.scene = "WeatherEarth",
		.headless = true,
		.warmup_frames = 0,
		.frames = 7400,
	},
		= gse::scenario::pin<^^ss::weather::start>{ gse::days(0.0) },
		= gse::scenario::pin<^^ss::weather::time_scale>{ 518'400.0 },
		= gse::scenario::pin<^^ss::weather::trace, ^^ss::weather_trace::interval>{ gse::hours(1.0) }
	]]
	auto weather_column_probe(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "weather_longwave_columns_probe",
		.scene = "WeatherEarth",
		.headless = true,
		.warmup_frames = 0,
		.frames = 600,
	},
		= gse::scenario::pin<^^ss::weather::start>{ gse::days(0.0) },
		= gse::scenario::pin<^^ss::weather::trace, ^^ss::weather_trace::interval>{ gse::seconds(1.0) }
	]]
	auto weather_longwave_columns_probe(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "weather_column_profile_probe",
		.scene = "WeatherEarth",
		.headless = true,
		.warmup_frames = 0,
		.frames = 7400,
	},
		= gse::scenario::pin<^^ss::weather::start>{ gse::days(0.0) },
		= gse::scenario::pin<^^ss::weather::time_scale>{ 518'400.0 },
		= gse::scenario::pin<^^ss::weather::trace, ^^ss::weather_trace::interval>{ gse::hours(1.0) },
		= gse::scenario::pin<^^ss::weather::trace, ^^ss::weather_trace::profile, ^^ss::weather_profile::interval>{ gse::hours(6.0) },
		= gse::scenario::pin<^^ss::weather::trace, ^^ss::weather_trace::profile, ^^ss::weather_profile::from>{ gse::days(370.0) }
	]]
	auto weather_column_profile_probe(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "fluid_seam_probe",
		.scene = "FluidSeam",
		.headless = true,
		.warmup_frames = 0,
		.frames = 600,
	}]]
	auto fluid_seam_probe(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "fluid_tank_probe",
		.scene = "FluidTank",
		.headless = true,
		.warmup_frames = 0,
		.frames = 610 + fluid_clock_frames,
	}]]
	auto fluid_tank_probe(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "fluid_sweep_tank_5mm",
		.scene = "FluidSweep",
		.headless = true,
		.bench = true,
		.warmup_frames = 0,
		.frames = 610 + fluid_clock_frames,
	}]]
	auto fluid_sweep_tank_5mm(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "fluid_sweep_tank_1cm",
		.scene = "FluidSweep",
		.headless = true,
		.bench = true,
		.warmup_frames = 0,
		.frames = 610 + fluid_clock_frames,
	},
		= gse::scenario::pin<^^ss::dev_spawn::fluid_sweep, ^^fluid_sweep_params::spacing>{ gse::centimeters(1.0) }
	]]
	auto fluid_sweep_tank_1cm(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "fluid_sweep_tank_2cm",
		.scene = "FluidSweep",
		.headless = true,
		.bench = true,
		.warmup_frames = 0,
		.frames = 610 + fluid_clock_frames,
	},
		= gse::scenario::pin<^^ss::dev_spawn::fluid_sweep, ^^fluid_sweep_params::spacing>{ gse::centimeters(2.0) }
	]]
	auto fluid_sweep_tank_2cm(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "fluid_sweep_tank_4cm",
		.scene = "FluidSweep",
		.headless = true,
		.bench = true,
		.warmup_frames = 0,
		.frames = 610 + fluid_clock_frames,
	},
		= gse::scenario::pin<^^ss::dev_spawn::fluid_sweep, ^^fluid_sweep_params::spacing>{ gse::centimeters(4.0) }
	]]
	auto fluid_sweep_tank_4cm(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "fluid_dam_break_probe",
		.scene = "FluidDam",
		.headless = true,
		.warmup_frames = 0,
		.frames = 50 + fluid_clock_frames,
	}]]
	auto fluid_dam_break_probe(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "fluid_viscous_dam_probe",
		.scene = "FluidViscousDam",
		.headless = true,
		.warmup_frames = 0,
		.frames = 610 + fluid_clock_frames,
	}]]
	auto fluid_viscous_dam_probe(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "fluid_obstacle_probe",
		.scene = "FluidObstacle",
		.headless = true,
		.warmup_frames = 0,
		.frames = 610 + fluid_clock_frames,
	}]]
	auto fluid_obstacle_probe(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "fluid_crate_still",
		.scene = "FluidCrateWater",
		.headless = true,
		.warmup_frames = 0,
		.frames = 730 + fluid_clock_frames,
	}]]
	auto fluid_crate_still(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "fluid_crate_water_500",
		.scene = "FluidCrateWater",
		.headless = true,
		.warmup_frames = 0,
		.frames = 730 + fluid_clock_frames,
	}]]
	auto fluid_crate_water_500(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "fluid_crate_water_2000",
		.scene = "FluidCrateWater",
		.headless = true,
		.warmup_frames = 0,
		.frames = 730 + fluid_clock_frames,
	}]]
	auto fluid_crate_water_2000(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "fluid_crate_l900_500",
		.scene = "FluidCrateL900",
		.headless = true,
		.warmup_frames = 0,
		.frames = 730 + fluid_clock_frames,
	}]]
	auto fluid_crate_l900_500(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "fluid_crate_l900_2000",
		.scene = "FluidCrateL900",
		.headless = true,
		.warmup_frames = 0,
		.frames = 730 + fluid_clock_frames,
	}]]
	auto fluid_crate_l900_2000(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "fluid_wake",
		.scene = "FluidWake",
		.headless = true,
		.warmup_frames = 0,
		.frames = 60 + fluid_clock_frames,
	}]]
	auto fluid_wake(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "fluid_hf_bump",
		.scene = "FluidBump",
		.headless = true,
		.warmup_frames = 0,
		.frames = 7200 + fluid_clock_frames,
	}]]
	auto fluid_hf_bump(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "fluid_hf_basin",
		.scene = "FluidSpill",
		.headless = true,
		.warmup_frames = 0,
		.frames = 7200 + fluid_clock_frames,
	}]]
	auto fluid_hf_basin(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "fluid_hf_ceiling",
		.scene = "FluidCeiling",
		.headless = true,
		.warmup_frames = 0,
		.frames = 900 + fluid_clock_frames,
	}]]
	auto fluid_hf_ceiling(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "fluid_missing_liquid",
		.scene = "FluidMissingLiquid",
		.headless = true,
		.warmup_frames = 0,
		.frames = 60 + fluid_clock_frames,
	}]]
	auto fluid_missing_liquid(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "fluid_hf_conserve",
		.scene = "FluidSlosh",
		.headless = true,
		.warmup_frames = 0,
		.frames = 36000 + fluid_clock_frames,
	}]]
	auto fluid_hf_conserve(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "fluid_hf_rest",
		.scene = "FluidRest",
		.headless = true,
		.warmup_frames = 0,
		.frames = 600 + fluid_clock_frames,
	}]]
	auto fluid_hf_rest(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "fluid_hf_exchange",
		.scene = "FluidExchange",
		.headless = true,
		.warmup_frames = 0,
		.frames = 600 + fluid_clock_frames,
	}]]
	auto fluid_hf_exchange(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "fluid_exchange_nonfinite",
		.scene = "FluidExchange",
		.headless = true,
		.warmup_frames = 0,
		.frames = 600 + fluid_clock_frames,
	}]]
	auto fluid_exchange_nonfinite(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "fluid_hf_two_liquids",
		.scene = "FluidTwoLiquids",
		.headless = true,
		.warmup_frames = 0,
		.frames = 2100 + fluid_clock_frames,
	}]]
	auto fluid_hf_two_liquids(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "fluid_hf_two_liquids_rain",
		.scene = "FluidTwoLiquidsRain",
		.headless = true,
		.warmup_frames = 0,
		.frames = 2100 + fluid_clock_frames,
	}]]
	auto fluid_hf_two_liquids_rain(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "fluid_render_two_liquids",
		.scene = "FluidRenderTwoLiquids",
		.warmup_frames = 0,
		.frames = 2100 + fluid_clock_frames,
	}]]
	auto fluid_render_two_liquids(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "fluid_render_cover",
		.scene = "FluidRainBasin",
		.warmup_frames = 0,
		.frames = 3420 + fluid_clock_frames,
	}]]
	auto fluid_render_cover(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "fluid_cost",
		.scene = "FluidCost",
		.warmup_frames = 0,
		.frames = 900,
	}]]
	auto fluid_cost(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "fluid_cost_open",
		.scene = "FluidCost",
		.warmup_frames = 170,
		.frames = 60,
	}]]
	auto fluid_cost_open(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "fluid_cost_closed",
		.scene = "FluidCost",
		.warmup_frames = 130,
		.frames = 60,
	}]]
	auto fluid_cost_closed(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "fluid_game_tank",
		.scene = "FluidSweep",
		.headless = true,
		.warmup_frames = 0,
		.frames = 610 + fluid_clock_frames,
	},
		= gse::scenario::pin<^^ss::dev_spawn::fluid_sweep, ^^fluid_sweep_params::spacing>{ fluid_game_spacing() },
		= gse::scenario::pin<^^ss::dev_spawn::fluid_sweep, ^^fluid_sweep_params::columns>{ fluid_game_columns },
		= gse::scenario::pin<^^ss::dev_spawn::fluid_sweep, ^^fluid_sweep_params::layers>{ fluid_game_layers },
		= gse::scenario::pin<^^ss::dev_spawn::fluid_sweep, ^^fluid_sweep_params::substeps>{ fluid_game_substeps },
		= gse::scenario::pin<^^ss::dev_spawn::fluid_sweep, ^^fluid_sweep_params::iterations>{ fluid_game_iterations }
	]]
	auto fluid_game_tank(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "fluid_game_dam",
		.scene = "FluidGameDam",
		.headless = true,
		.warmup_frames = 0,
		.frames = 100 + fluid_clock_frames,
	},
		= gse::scenario::pin<^^ss::dev_spawn::fluid_sweep, ^^fluid_sweep_params::spacing>{ fluid_game_spacing() },
		= gse::scenario::pin<^^ss::dev_spawn::fluid_sweep, ^^fluid_sweep_params::substeps>{ fluid_game_substeps },
		= gse::scenario::pin<^^ss::dev_spawn::fluid_sweep, ^^fluid_sweep_params::iterations>{ fluid_game_iterations }
	]]
	auto fluid_game_dam(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "fluid_game_crate_still",
		.scene = "FluidGameCrate",
		.headless = true,
		.warmup_frames = 0,
		.frames = 1460 + fluid_clock_frames,
	},
		= gse::scenario::pin<^^ss::dev_spawn::fluid_sweep, ^^fluid_sweep_params::spacing>{ fluid_game_spacing() },
		= gse::scenario::pin<^^ss::dev_spawn::fluid_sweep, ^^fluid_sweep_params::substeps>{ fluid_game_substeps },
		= gse::scenario::pin<^^ss::dev_spawn::fluid_sweep, ^^fluid_sweep_params::iterations>{ fluid_game_iterations }
	]]
	auto fluid_game_crate_still(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "fluid_game_crate_500",
		.scene = "FluidGameCrate",
		.headless = true,
		.warmup_frames = 0,
		.frames = 1460 + fluid_clock_frames,
	},
		= gse::scenario::pin<^^ss::dev_spawn::fluid_sweep, ^^fluid_sweep_params::spacing>{ fluid_game_spacing() },
		= gse::scenario::pin<^^ss::dev_spawn::fluid_sweep, ^^fluid_sweep_params::substeps>{ fluid_game_substeps },
		= gse::scenario::pin<^^ss::dev_spawn::fluid_sweep, ^^fluid_sweep_params::iterations>{ fluid_game_iterations }
	]]
	auto fluid_game_crate_500(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "fluid_game_exchange",
		.scene = "FluidGameExchange",
		.headless = true,
		.warmup_frames = 0,
		.frames = 1200 + fluid_clock_frames,
	},
		= gse::scenario::pin<^^ss::dev_spawn::fluid_sweep, ^^fluid_sweep_params::spacing>{ fluid_game_spacing() },
		= gse::scenario::pin<^^ss::dev_spawn::fluid_sweep, ^^fluid_sweep_params::substeps>{ fluid_game_substeps },
		= gse::scenario::pin<^^ss::dev_spawn::fluid_sweep, ^^fluid_sweep_params::iterations>{ fluid_game_iterations }
	]]
	auto fluid_game_exchange(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "fluid_game_exchange_open",
		.scene = "FluidGameExchange",
		.headless = true,
		.warmup_frames = 0,
		.frames = 1200 + fluid_clock_frames,
	},
		= gse::scenario::pin<^^ss::dev_spawn::fluid_sweep, ^^fluid_sweep_params::spacing>{ fluid_game_spacing() },
		= gse::scenario::pin<^^ss::dev_spawn::fluid_sweep, ^^fluid_sweep_params::substeps>{ fluid_game_substeps },
		= gse::scenario::pin<^^ss::dev_spawn::fluid_sweep, ^^fluid_sweep_params::iterations>{ fluid_game_iterations },
		= gse::scenario::pin<^^ss::dev_spawn::fluid_sweep, ^^fluid_sweep_params::border>{ gse::fluid::region_border::exchanging }
	]]
	auto fluid_game_exchange_open(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "fluid_game_exchange_wall",
		.scene = "FluidGameExchange",
		.headless = true,
		.warmup_frames = 0,
		.frames = 1200 + fluid_clock_frames,
	},
		= gse::scenario::pin<^^ss::dev_spawn::fluid_sweep, ^^fluid_sweep_params::spacing>{ fluid_game_spacing() },
		= gse::scenario::pin<^^ss::dev_spawn::fluid_sweep, ^^fluid_sweep_params::substeps>{ fluid_game_substeps },
		= gse::scenario::pin<^^ss::dev_spawn::fluid_sweep, ^^fluid_sweep_params::iterations>{ fluid_game_iterations },
		= gse::scenario::pin<^^ss::dev_spawn::fluid_sweep, ^^fluid_sweep_params::border>{ gse::fluid::region_border::exchanging }
	]]
	auto fluid_game_exchange_wall(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "fluid_game_release_500",
		.scene = "FluidGameExchange",
		.headless = true,
		.warmup_frames = 0,
		.frames = 1500 + fluid_clock_frames,
	},
		= gse::scenario::pin<^^ss::dev_spawn::fluid_sweep, ^^fluid_sweep_params::spacing>{ fluid_game_spacing() },
		= gse::scenario::pin<^^ss::dev_spawn::fluid_sweep, ^^fluid_sweep_params::substeps>{ fluid_game_substeps },
		= gse::scenario::pin<^^ss::dev_spawn::fluid_sweep, ^^fluid_sweep_params::iterations>{ fluid_game_iterations },
		= gse::scenario::pin<^^ss::dev_spawn::fluid_sweep, ^^fluid_sweep_params::border>{ gse::fluid::region_border::exchanging }
	]]
	auto fluid_game_release_500(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "fluid_game_release_2000",
		.scene = "FluidGameExchange",
		.headless = true,
		.warmup_frames = 0,
		.frames = 1500 + fluid_clock_frames,
	},
		= gse::scenario::pin<^^ss::dev_spawn::fluid_sweep, ^^fluid_sweep_params::spacing>{ fluid_game_spacing() },
		= gse::scenario::pin<^^ss::dev_spawn::fluid_sweep, ^^fluid_sweep_params::substeps>{ fluid_game_substeps },
		= gse::scenario::pin<^^ss::dev_spawn::fluid_sweep, ^^fluid_sweep_params::iterations>{ fluid_game_iterations },
		= gse::scenario::pin<^^ss::dev_spawn::fluid_sweep, ^^fluid_sweep_params::border>{ gse::fluid::region_border::exchanging }
	]]
	auto fluid_game_release_2000(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "fluid_game_release_cross",
		.scene = "FluidGameExchange",
		.headless = true,
		.warmup_frames = 0,
		.frames = 1500 + fluid_clock_frames,
	},
		= gse::scenario::pin<^^ss::dev_spawn::fluid_sweep, ^^fluid_sweep_params::spacing>{ fluid_game_spacing() },
		= gse::scenario::pin<^^ss::dev_spawn::fluid_sweep, ^^fluid_sweep_params::substeps>{ fluid_game_substeps },
		= gse::scenario::pin<^^ss::dev_spawn::fluid_sweep, ^^fluid_sweep_params::iterations>{ fluid_game_iterations },
		= gse::scenario::pin<^^ss::dev_spawn::fluid_sweep, ^^fluid_sweep_params::border>{ gse::fluid::region_border::exchanging }
	]]
	auto fluid_game_release_cross(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "fluid_game_release_pair",
		.scene = "FluidGameExchange",
		.headless = true,
		.warmup_frames = 0,
		.frames = 1500 + fluid_clock_frames,
	},
		= gse::scenario::pin<^^ss::dev_spawn::fluid_sweep, ^^fluid_sweep_params::spacing>{ fluid_game_spacing() },
		= gse::scenario::pin<^^ss::dev_spawn::fluid_sweep, ^^fluid_sweep_params::substeps>{ fluid_game_substeps },
		= gse::scenario::pin<^^ss::dev_spawn::fluid_sweep, ^^fluid_sweep_params::iterations>{ fluid_game_iterations },
		= gse::scenario::pin<^^ss::dev_spawn::fluid_sweep, ^^fluid_sweep_params::border>{ gse::fluid::region_border::exchanging }
	]]
	auto fluid_game_release_pair(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "fluid_game_release_stack",
		.scene = "FluidGameExchange",
		.headless = true,
		.warmup_frames = 0,
		.frames = 1500 + fluid_clock_frames,
	},
		= gse::scenario::pin<^^ss::dev_spawn::fluid_sweep, ^^fluid_sweep_params::spacing>{ fluid_game_spacing() },
		= gse::scenario::pin<^^ss::dev_spawn::fluid_sweep, ^^fluid_sweep_params::substeps>{ fluid_game_substeps },
		= gse::scenario::pin<^^ss::dev_spawn::fluid_sweep, ^^fluid_sweep_params::iterations>{ fluid_game_iterations },
		= gse::scenario::pin<^^ss::dev_spawn::fluid_sweep, ^^fluid_sweep_params::border>{ gse::fluid::region_border::exchanging }
	]]
	auto fluid_game_release_stack(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "fluid_game_rain",
		.scene = "FluidGameRain",
		.headless = true,
		.warmup_frames = 0,
		.frames = 1500 + fluid_clock_frames,
	}]]
	auto fluid_game_rain(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "fluid_deep_border",
		.scene = "FluidDeepBorder",
		.headless = true,
		.warmup_frames = 0,
		.frames = 600 + fluid_clock_frames,
	}]]
	auto fluid_deep_border(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "fluid_exchange_ceiling",
		.scene = "FluidExchangeCeiling",
		.headless = true,
		.warmup_frames = 0,
		.frames = 600 + fluid_clock_frames,
	}]]
	auto fluid_exchange_ceiling(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "fluid_absorb_ceiling",
		.scene = "FluidAbsorbCeiling",
		.headless = true,
		.warmup_frames = 0,
		.frames = 600 + fluid_clock_frames,
	}]]
	auto fluid_absorb_ceiling(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "fluid_dry_region",
		.scene = "FluidDryRegion",
		.headless = true,
		.warmup_frames = 0,
		.frames = 600 + fluid_clock_frames,
	}]]
	auto fluid_dry_region(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "fluid_render_region",
		.scene = "FluidGameExchange",
		.warmup_frames = 0,
		.frames = 1200 + fluid_clock_frames,
	},
		= gse::scenario::pin<^^ss::dev_spawn::fluid_sweep, ^^fluid_sweep_params::spacing>{ fluid_game_spacing() },
		= gse::scenario::pin<^^ss::dev_spawn::fluid_sweep, ^^fluid_sweep_params::substeps>{ fluid_game_substeps },
		= gse::scenario::pin<^^ss::dev_spawn::fluid_sweep, ^^fluid_sweep_params::iterations>{ fluid_game_iterations },
		= gse::scenario::pin<^^ss::dev_spawn::fluid_sweep, ^^fluid_sweep_params::border>{ gse::fluid::region_border::exchanging }
	]]
	auto fluid_render_region(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "fluid_render_region_sweep",
		.scene = "FluidGameExchange",
		.warmup_frames = 0,
		.frames = 1200 + fluid_clock_frames,
	},
		= gse::scenario::pin<^^ss::dev_spawn::fluid_sweep, ^^fluid_sweep_params::spacing>{ fluid_game_spacing() },
		= gse::scenario::pin<^^ss::dev_spawn::fluid_sweep, ^^fluid_sweep_params::substeps>{ fluid_game_substeps },
		= gse::scenario::pin<^^ss::dev_spawn::fluid_sweep, ^^fluid_sweep_params::iterations>{ fluid_game_iterations },
		= gse::scenario::pin<^^ss::dev_spawn::fluid_sweep, ^^fluid_sweep_params::border>{ gse::fluid::region_border::exchanging }
	]]
	auto fluid_render_region_sweep(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "fluid_game_cost",
		.scene = "FluidGameCost",
		.bench = true,
		.warmup_frames = 0,
		.frames = 900,
	},
		= gse::scenario::pin<^^ss::dev_spawn::fluid_sweep, ^^fluid_sweep_params::spacing>{ fluid_game_spacing() },
		= gse::scenario::pin<^^ss::dev_spawn::fluid_sweep, ^^fluid_sweep_params::columns>{ fluid_game_columns },
		= gse::scenario::pin<^^ss::dev_spawn::fluid_sweep, ^^fluid_sweep_params::layers>{ fluid_game_layers },
		= gse::scenario::pin<^^ss::dev_spawn::fluid_sweep, ^^fluid_sweep_params::substeps>{ fluid_game_substeps },
		= gse::scenario::pin<^^ss::dev_spawn::fluid_sweep, ^^fluid_sweep_params::iterations>{ fluid_game_iterations },
		= gse::scenario::pin<^^ss::window::present_mode>{ gse::gpu::present_mode::immediate }
	]]
	auto fluid_game_cost(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "fluid_game_cost_open",
		.scene = "FluidGameCost",
		.bench = true,
		.warmup_frames = 170,
		.frames = 60,
	},
		= gse::scenario::pin<^^ss::dev_spawn::fluid_sweep, ^^fluid_sweep_params::spacing>{ fluid_game_spacing() },
		= gse::scenario::pin<^^ss::dev_spawn::fluid_sweep, ^^fluid_sweep_params::columns>{ fluid_game_columns },
		= gse::scenario::pin<^^ss::dev_spawn::fluid_sweep, ^^fluid_sweep_params::layers>{ fluid_game_layers },
		= gse::scenario::pin<^^ss::dev_spawn::fluid_sweep, ^^fluid_sweep_params::substeps>{ fluid_game_substeps },
		= gse::scenario::pin<^^ss::dev_spawn::fluid_sweep, ^^fluid_sweep_params::iterations>{ fluid_game_iterations },
		= gse::scenario::pin<^^ss::window::present_mode>{ gse::gpu::present_mode::immediate }
	]]
	auto fluid_game_cost_open(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "fluid_game_cost_shallow_open",
		.scene = "FluidGameCost",
		.bench = true,
		.warmup_frames = 170,
		.frames = 60,
	},
		= gse::scenario::pin<^^ss::dev_spawn::fluid_sweep, ^^fluid_sweep_params::spacing>{ fluid_game_spacing() },
		= gse::scenario::pin<^^ss::dev_spawn::fluid_sweep, ^^fluid_sweep_params::columns>{ fluid_game_columns },
		= gse::scenario::pin<^^ss::dev_spawn::fluid_sweep, ^^fluid_sweep_params::layers>{ fluid_game_shallow_layers },
		= gse::scenario::pin<^^ss::dev_spawn::fluid_sweep, ^^fluid_sweep_params::substeps>{ fluid_game_substeps },
		= gse::scenario::pin<^^ss::dev_spawn::fluid_sweep, ^^fluid_sweep_params::iterations>{ fluid_game_iterations },
		= gse::scenario::pin<^^ss::window::present_mode>{ gse::gpu::present_mode::immediate }
	]]
	auto fluid_game_cost_shallow_open(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "fluid_game_cost_closed",
		.scene = "FluidGameCost",
		.bench = true,
		.warmup_frames = 130,
		.frames = 60,
	},
		= gse::scenario::pin<^^ss::dev_spawn::fluid_sweep, ^^fluid_sweep_params::spacing>{ fluid_game_spacing() },
		= gse::scenario::pin<^^ss::dev_spawn::fluid_sweep, ^^fluid_sweep_params::columns>{ fluid_game_columns },
		= gse::scenario::pin<^^ss::dev_spawn::fluid_sweep, ^^fluid_sweep_params::layers>{ fluid_game_layers },
		= gse::scenario::pin<^^ss::dev_spawn::fluid_sweep, ^^fluid_sweep_params::substeps>{ fluid_game_substeps },
		= gse::scenario::pin<^^ss::dev_spawn::fluid_sweep, ^^fluid_sweep_params::iterations>{ fluid_game_iterations },
		= gse::scenario::pin<^^ss::window::present_mode>{ gse::gpu::present_mode::immediate }
	]]
	auto fluid_game_cost_closed(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "fluid_player_wade_water",
		.scene = "FluidShoreWater",
		.headless = true,
		.warmup_frames = 0,
		.frames = player_frames(
			player_entered_tick(player_spawn_tick) + player_wade_frames + player_float_frames
		),
	},
		= gse::scenario::pin<^^ss::dev_spawn::characters, ^^character_spawn_params::origin_z>{ gse::meters(1.f) }
	]]
	auto fluid_player_wade_water(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "fluid_player_wade_glycerol",
		.scene = "FluidShoreGlycerol",
		.headless = true,
		.warmup_frames = 0,
		.frames = player_frames(
			player_entered_tick(player_spawn_tick) + player_wade_frames + player_float_frames
		),
	},
		= gse::scenario::pin<^^ss::dev_spawn::characters, ^^character_spawn_params::origin_z>{ gse::meters(1.f) }
	]]
	auto fluid_player_wade_glycerol(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "fluid_player_displace",
		.scene = "FluidPool",
		.headless = true,
		.warmup_frames = 0,
		.frames = player_frames(player_entered_tick(player_spawn_tick) + player_displace_frames),
	}]]
	auto fluid_player_displace(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "fluid_rain_basin",
		.scene = "FluidRainBasin",
		.headless = true,
		.warmup_frames = 0,
		.frames = player_frames(
			player_entered_tick(rain_basin_player_tick) + player_wade_frames + player_float_frames
		),
	},
		= gse::scenario::pin<^^ss::dev_spawn::characters, ^^character_spawn_params::origin_z>{ gse::meters(1.f) }
	]]
	auto fluid_rain_basin(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "fluid_rain_basin_snow",
		.scene = "FluidRainBasin",
		.headless = true,
		.warmup_frames = 0,
		.frames = 2760,
	}]]
	auto fluid_rain_basin_snow(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "fluid_cold_glycerol",
		.scene = "FluidColdGlycerol",
		.headless = true,
		.warmup_frames = 0,
		.frames = 1560,
	}]]
	auto fluid_cold_glycerol(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "fluid_precip_probe",
		.scene = "FluidShelter",
		.warmup_frames = 0,
		.frames = 1500,
	}]]
	auto fluid_precip_probe(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "fluid_showcase",
		.scene = "FluidShowcase",
		.warmup_frames = 0,
		.frames = 6000 + fluid_clock_frames,
	},
		= gse::scenario::pin<^^ss::gui::visible>{ false },
		= gse::scenario::pin<^^ss::dev_spawn::characters, ^^character_spawn_params::origin_z>{ gse::meters(1.f) }
	]]
	auto fluid_showcase(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "fluid_showcase_record",
		.scene = "FluidShowcase",
		.video_encode = true,
		.warmup_frames = 0,
		.frames = 6000 + fluid_clock_frames,
	},
		= gse::scenario::pin<^^ss::gui::visible>{ false },
		= gse::scenario::pin<^^ss::dev_spawn::characters, ^^character_spawn_params::origin_z>{ gse::meters(1.f) }
	]]
	auto fluid_showcase_record(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "fluid_showcase_drop",
		.scene = "FluidShowcase",
		.warmup_frames = 0,
		.frames = 3400 + fluid_clock_frames,
	},
		= gse::scenario::pin<^^ss::gui::visible>{ false },
		= gse::scenario::pin<^^ss::dev_spawn::characters, ^^character_spawn_params::origin_z>{ gse::meters(1.f) }
	]]
	auto fluid_showcase_drop(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[
		= gse::scenario::info{
			.name = "fluid_flood",
			.scene = "FluidFlood",
			.warmup_frames = 0,
			.frames = 1200 + fluid_clock_frames,
		},
		= gse::scenario::pin<^^ss::gui::visible>{ false },
		= gse::scenario::pin<^^ss::atmosphere::sun_elevation>{ gse::degrees(40.f) }
	]]
	auto fluid_flood(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[
		= gse::scenario::info{
			.name = "fluid_flood_record",
			.scene = "FluidFlood",
			.video_encode = true,
			.warmup_frames = 0,
			.frames = 1200 + fluid_clock_frames,
		},
		= gse::scenario::pin<^^ss::gui::visible>{ false },
		= gse::scenario::pin<^^ss::atmosphere::sun_elevation>{ gse::degrees(40.f) }
	]]
	auto fluid_flood_record(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[
		= gse::scenario::info{
			.name = "fluid_goldberg",
			.scene = "FluidGoldberg",
			.warmup_frames = 0,
			.frames = 1200 + fluid_clock_frames,
		},
		= gse::scenario::pin<^^ss::gui::visible>{ false },
		= gse::scenario::pin<^^ss::physics::velocity_sleep_threshold>{ gse::meters_per_second(0.f) },
		= gse::scenario::pin<^^ss::clouds::enabled>{ false }
	]]
	auto fluid_goldberg(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[
		= gse::scenario::info{
			.name = "fluid_goldberg_record",
			.scene = "FluidGoldberg",
			.video_encode = true,
			.bench = true,
			.warmup_frames = 0,
			.frames = 1200 + fluid_clock_frames,
		},
		= gse::scenario::pin<^^ss::gui::visible>{ false },
		= gse::scenario::pin<^^ss::physics::velocity_sleep_threshold>{ gse::meters_per_second(0.f) },
		= gse::scenario::pin<^^ss::clouds::enabled>{ false }
	]]
	auto fluid_goldberg_record(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[
		= gse::scenario::info{
			.name = "goldberg_lever_probe",
			.scene = "GoldbergLeverProbe",
			.headless = true,
			.warmup_frames = 0,
			.frames = 200,
		},
		= gse::scenario::pin<^^ss::physics::velocity_sleep_threshold>{ gse::meters_per_second(0.f) }
	]]
	auto goldberg_lever_probe(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "fluid_player_splash",
		.scene = "FluidPlayerSplash",
		.headless = true,
		.warmup_frames = 0,
		.frames = player_frames(
			player_entered_tick(player_spawn_tick) + splash_run_frames + dive_stand_frames
		),
	},
		= gse::scenario::pin<^^ss::dev_spawn::characters, ^^character_spawn_params::origin_z>{ gse::meters(1.f) }
	]]
	auto fluid_player_splash(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "fluid_player_drop",
		.scene = "FluidPlayerDrop",
		.headless = true,
		.warmup_frames = 0,
		.frames = player_frames(
			player_entered_tick(player_spawn_tick) + drop_run_frames + dive_stand_frames
		),
	},
		= gse::scenario::pin<^^ss::dev_spawn::characters, ^^character_spawn_params::origin_z>{ gse::meters(1.f) }
	]]
	auto fluid_player_drop(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "fluid_render_player_splash",
		.scene = "FluidPlayerSplash",
		.warmup_frames = 0,
		.frames = player_frames(
			player_entered_tick(player_spawn_tick) + splash_run_frames + dive_stand_frames
		),
	},
		= gse::scenario::pin<^^ss::gui::visible>{ false },
		= gse::scenario::pin<^^ss::dev_spawn::characters, ^^character_spawn_params::origin_z>{ gse::meters(1.f) }
	]]
	auto fluid_render_player_splash(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "fluid_render_player_drop",
		.scene = "FluidPlayerDrop",
		.warmup_frames = 0,
		.frames = player_frames(
			player_entered_tick(player_spawn_tick) + drop_run_frames + dive_stand_frames
		),
	},
		= gse::scenario::pin<^^ss::gui::visible>{ false },
		= gse::scenario::pin<^^ss::dev_spawn::characters, ^^character_spawn_params::origin_z>{ gse::meters(1.f) }
	]]
	auto fluid_render_player_drop(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "weather_sea_column_probe",
		.scene = "WeatherSea",
		.headless = true,
		.warmup_frames = 0,
		.frames = 7400,
	},
		= gse::scenario::pin<^^ss::weather::start>{ gse::days(0.0) },
		= gse::scenario::pin<^^ss::weather::time_scale>{ 518'400.0 },
		= gse::scenario::pin<^^ss::weather::trace, ^^ss::weather_trace::interval>{ gse::hours(1.0) }
	]]
	auto weather_sea_column_probe(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "weather_held_suarez_probe",
		.scene = "WeatherSea",
		.headless = true,
		.warmup_frames = 0,
		.frames = 14'600,
	},
		= gse::scenario::pin<^^ss::weather::start>{ gse::days(0.0) },
		= gse::scenario::pin<^^ss::weather::time_scale>{ weather_held_suarez_time_scale },
		= gse::scenario::pin<^^ss::weather::trace, ^^ss::weather_trace::interval>{ gse::days(1.0) },
		= gse::scenario::pin<^^ss::weather::global_schedule>{ gse::weather::row_schedule::every_worker }
	]]
	auto weather_held_suarez_probe(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "weather_held_suarez_margin_probe",
		.scene = "WeatherSea",
		.headless = true,
		.warmup_frames = 0,
		.frames = 29'200,
	},
		= gse::scenario::pin<^^ss::weather::start>{ gse::days(0.0) },
		= gse::scenario::pin<^^ss::weather::time_scale>{ weather_held_suarez_time_scale },
		= gse::scenario::pin<^^ss::weather::trace, ^^ss::weather_trace::interval>{ gse::days(1.0) },
		= gse::scenario::pin<^^ss::weather::global_schedule>{ gse::weather::row_schedule::every_worker }
	]]
	auto weather_held_suarez_margin_probe(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "weather_resting_mountain_probe",
		.scene = "WeatherSea",
		.headless = true,
		.warmup_frames = 0,
		.frames = 1200,
	},
		= gse::scenario::pin<^^ss::weather::start>{ gse::days(0.0) },
		= gse::scenario::pin<^^ss::weather::time_scale>{ weather_resting_mountain_time_scale },
		= gse::scenario::pin<^^ss::weather::trace, ^^ss::weather_trace::interval>{ gse::hours(1.0) },
		= gse::scenario::pin<^^ss::weather::global_schedule>{ gse::weather::row_schedule::every_worker }
	]]
	auto weather_resting_mountain_probe(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "weather_dynamics_cost_probe",
		.scene = "WeatherSea",
		.headless = true,
		.warmup_frames = 0,
		.frames = 360,
	},
		= gse::scenario::pin<^^ss::weather::start>{ gse::days(0.0) },
		= gse::scenario::pin<^^ss::weather::time_scale>{ weather_held_suarez_time_scale },
		= gse::scenario::pin<^^ss::weather::trace, ^^ss::weather_trace::interval>{ gse::days(1.0) },
		= gse::scenario::pin<^^ss::weather::global_schedule>{ gse::weather::row_schedule::every_worker }
	]]
	auto weather_dynamics_cost_probe(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "weather_global_column_probe",
		.scene = "WeatherEarth",
		.headless = true,
		.warmup_frames = 0,
		.frames = 7400,
	},
		= gse::scenario::pin<^^ss::weather::start>{ gse::days(0.0) },
		= gse::scenario::pin<^^ss::weather::time_scale>{ 518'400.0 },
		= gse::scenario::pin<^^ss::weather::trace, ^^ss::weather_trace::interval>{ gse::hours(1.0) }
	]]
	auto weather_global_column_probe(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "weather_aquaplanet_cost_probe",
		.scene = "WeatherAqua",
		.headless = true,
		.warmup_frames = 1080,
		.frames = 360,
	},
		= gse::scenario::pin<^^ss::weather::start>{ gse::days(0.0) },
		= gse::scenario::pin<^^ss::weather::time_scale>{ weather_held_suarez_time_scale },
		= gse::scenario::pin<^^ss::weather::trace, ^^ss::weather_trace::interval>{ gse::days(1.0) },
		= gse::scenario::pin<^^ss::weather::global_schedule>{ gse::weather::row_schedule::every_worker }
	]]
	auto weather_aquaplanet_cost_probe(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "weather_aquaplanet_schedule_probe",
		.scene = "WeatherAqua",
		.headless = true,
		.warmup_frames = 0,
		.frames = 240,
	},
		= gse::scenario::pin<^^ss::weather::start>{ gse::days(0.0) },
		= gse::scenario::pin<^^ss::weather::time_scale>{ weather_held_suarez_time_scale },
		= gse::scenario::pin<^^ss::weather::trace, ^^ss::weather_trace::interval>{ gse::days(1.0) }
	]]
	auto weather_aquaplanet_schedule_probe(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "weather_aquaplanet_climate_probe",
		.scene = "WeatherAquaClimate",
		.headless = true,
		.warmup_frames = 120,
		.frames = 4383,
	},
		= gse::scenario::pin<^^ss::weather::start>{ gse::days(0.0) },
		= gse::scenario::pin<^^ss::weather::time_scale>{ weather_held_suarez_time_scale },
		= gse::scenario::pin<^^ss::weather::trace, ^^ss::weather_trace::interval>{ gse::days(1.0) },
		= gse::scenario::pin<^^ss::weather::global_schedule>{ gse::weather::row_schedule::every_worker }
	]]
	auto weather_aquaplanet_climate_probe(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "weather_aquaplanet_bake",
		.bake_climate = "Planets/aquaplanet",
		.headless = true,
	}]]
	auto weather_aquaplanet_bake(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "weather_aquaplanet_year_probe",
		.scene = "WeatherAqua",
		.headless = true,
		.warmup_frames = 120,
		.frames = 4383,
	},
		= gse::scenario::pin<^^ss::weather::start>{ gse::days(0.0) },
		= gse::scenario::pin<^^ss::weather::time_scale>{ weather_held_suarez_time_scale },
		= gse::scenario::pin<^^ss::weather::trace, ^^ss::weather_trace::interval>{ gse::days(1.0) },
		= gse::scenario::pin<^^ss::weather::trace, ^^ss::weather_trace::heating>{ true },
		= gse::scenario::pin<^^ss::weather::global_schedule>{ gse::weather::row_schedule::every_worker }
	]]
	auto weather_aquaplanet_year_probe(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "weather_ape_control_probe",
		.scene = "WeatherApe",
		.headless = true,
		.warmup_frames = 120,
		.frames = 4680,
	},
		= gse::scenario::pin<^^ss::weather::start>{ gse::days(0.0) },
		= gse::scenario::pin<^^ss::weather::time_scale>{ weather_held_suarez_time_scale },
		= gse::scenario::pin<^^ss::weather::trace, ^^ss::weather_trace::interval>{ gse::days(1.0) },
		= gse::scenario::pin<^^ss::weather::trace, ^^ss::weather_trace::heating>{ true },
		= gse::scenario::pin<^^ss::weather::global_schedule>{ gse::weather::row_schedule::every_worker }
	]]
	auto weather_ape_control_probe(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "weather_ape_control_adiabat_probe",
		.scene = "WeatherApe",
		.headless = true,
		.warmup_frames = 120,
		.frames = 4680,
	},
		= gse::scenario::pin<^^ss::weather::start>{ gse::days(0.0) },
		= gse::scenario::pin<^^ss::weather::time_scale>{ weather_held_suarez_time_scale },
		= gse::scenario::pin<^^ss::weather::trace, ^^ss::weather_trace::interval>{ gse::days(1.0) },
		= gse::scenario::pin<^^ss::weather::trace, ^^ss::weather_trace::heating>{ true },
		= gse::scenario::pin<^^ss::weather::global_schedule>{ gse::weather::row_schedule::every_worker }
	]]
	auto weather_ape_control_adiabat_probe(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "weather_ape_warm_probe",
		.scene = "WeatherApe",
		.headless = true,
		.warmup_frames = 120,
		.frames = 4680,
	},
		= gse::scenario::pin<^^ss::weather::start>{ gse::days(0.0) },
		= gse::scenario::pin<^^ss::weather::time_scale>{ weather_held_suarez_time_scale },
		= gse::scenario::pin<^^ss::weather::trace, ^^ss::weather_trace::interval>{ gse::days(1.0) },
		= gse::scenario::pin<^^ss::weather::trace, ^^ss::weather_trace::heating>{ true },
		= gse::scenario::pin<^^ss::weather::global_schedule>{ gse::weather::row_schedule::every_worker }
	]]
	auto weather_ape_warm_probe(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "weather_aquaplanet_untilted_year_probe",
		.scene = "WeatherAquaUntilted",
		.headless = true,
		.warmup_frames = 120,
		.frames = 4383,
	},
		= gse::scenario::pin<^^ss::weather::start>{ gse::days(0.0) },
		= gse::scenario::pin<^^ss::weather::time_scale>{ weather_held_suarez_time_scale },
		= gse::scenario::pin<^^ss::weather::trace, ^^ss::weather_trace::interval>{ gse::days(1.0) },
		= gse::scenario::pin<^^ss::weather::trace, ^^ss::weather_trace::heating>{ true },
		= gse::scenario::pin<^^ss::weather::global_schedule>{ gse::weather::row_schedule::every_worker }
	]]
	auto weather_aquaplanet_untilted_year_probe(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "weather_ape_tilted_probe",
		.scene = "WeatherApeTilted",
		.headless = true,
		.warmup_frames = 120,
		.frames = 4680,
	},
		= gse::scenario::pin<^^ss::weather::start>{ gse::days(0.0) },
		= gse::scenario::pin<^^ss::weather::time_scale>{ weather_held_suarez_time_scale },
		= gse::scenario::pin<^^ss::weather::trace, ^^ss::weather_trace::interval>{ gse::days(1.0) },
		= gse::scenario::pin<^^ss::weather::trace, ^^ss::weather_trace::heating>{ true },
		= gse::scenario::pin<^^ss::weather::global_schedule>{ gse::weather::row_schedule::every_worker }
	]]
	auto weather_ape_tilted_probe(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "weather_aquaplanet_stored_probe",
		.scene = "WeatherAquaClimate",
		.headless = true,
		.warmup_frames = 120,
		.frames = 1320,
	},
		= gse::scenario::pin<^^ss::weather::start>{ gse::days(0.0) },
		= gse::scenario::pin<^^ss::weather::time_scale>{ weather_held_suarez_time_scale },
		= gse::scenario::pin<^^ss::weather::trace, ^^ss::weather_trace::interval>{ gse::days(1.0) },
		= gse::scenario::pin<^^ss::weather::trace, ^^ss::weather_trace::heating>{ true },
		= gse::scenario::pin<^^ss::weather::global_schedule>{ gse::weather::row_schedule::every_worker }
	]]
	auto weather_aquaplanet_stored_probe(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "weather_aquaplanet_cost_bench",
		.scene = "WeatherAqua",
		.headless = true,
		.bench = true,
		.warmup_frames = 360,
		.frames = 720,
	},
		= gse::scenario::pin<^^ss::weather::start>{ gse::days(0.0) },
		= gse::scenario::pin<^^ss::weather::time_scale>{ weather_held_suarez_time_scale },
		= gse::scenario::pin<^^ss::weather::trace, ^^ss::weather_trace::interval>{ gse::days(1.0) },
		= gse::scenario::pin<^^ss::weather::global_schedule>{ gse::weather::row_schedule::every_worker }
	]]
	auto weather_aquaplanet_cost_bench(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "weather_aquaplanet_untilted_bake",
		.bake_climate = "Planets/aquaplanet_untilted",
		.headless = true,
	}]]
	auto weather_aquaplanet_untilted_bake(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "weather_aquaplanet_untilted_climate_probe",
		.scene = "WeatherAquaUntiltedClimate",
		.headless = true,
		.warmup_frames = 120,
		.frames = 4383,
	},
		= gse::scenario::pin<^^ss::weather::start>{ gse::days(0.0) },
		= gse::scenario::pin<^^ss::weather::time_scale>{ weather_held_suarez_time_scale },
		= gse::scenario::pin<^^ss::weather::trace, ^^ss::weather_trace::interval>{ gse::days(1.0) },
		= gse::scenario::pin<^^ss::weather::global_schedule>{ gse::weather::row_schedule::every_worker }
	]]
	auto weather_aquaplanet_untilted_climate_probe(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "weather_aquaplanet_quarter_spin_bake",
		.bake_climate = "Planets/aquaplanet_quarter_spin",
		.headless = true,
	}]]
	auto weather_aquaplanet_quarter_spin_bake(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "weather_aquaplanet_quarter_spin_climate_probe",
		.scene = "WeatherAquaQuarterSpinClimate",
		.headless = true,
		.warmup_frames = 120,
		.frames = 4383,
	},
		= gse::scenario::pin<^^ss::weather::start>{ gse::days(0.0) },
		= gse::scenario::pin<^^ss::weather::time_scale>{ weather_held_suarez_time_scale },
		= gse::scenario::pin<^^ss::weather::trace, ^^ss::weather_trace::interval>{ gse::days(1.0) },
		= gse::scenario::pin<^^ss::weather::global_schedule>{ gse::weather::row_schedule::every_worker }
	]]
	auto weather_aquaplanet_quarter_spin_climate_probe(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "weather_aquaplanet_quarter_spin_year_probe",
		.scene = "WeatherAquaQuarterSpin",
		.headless = true,
		.warmup_frames = 120,
		.frames = 4383,
	},
		= gse::scenario::pin<^^ss::weather::start>{ gse::days(0.0) },
		= gse::scenario::pin<^^ss::weather::time_scale>{ weather_held_suarez_time_scale },
		= gse::scenario::pin<^^ss::weather::trace, ^^ss::weather_trace::interval>{ gse::days(1.0) },
		= gse::scenario::pin<^^ss::weather::trace, ^^ss::weather_trace::heating>{ true },
		= gse::scenario::pin<^^ss::weather::global_schedule>{ gse::weather::row_schedule::every_worker }
	]]
	auto weather_aquaplanet_quarter_spin_year_probe(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "weather_aquaplanet_weak_greenhouse_bake",
		.bake_climate = "Planets/aquaplanet_weak_greenhouse",
		.headless = true,
	}]]
	auto weather_aquaplanet_weak_greenhouse_bake(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "weather_aquaplanet_weak_greenhouse_climate_probe",
		.scene = "WeatherAquaWeakGreenhouseClimate",
		.headless = true,
		.warmup_frames = 120,
		.frames = 4383,
	},
		= gse::scenario::pin<^^ss::weather::start>{ gse::days(0.0) },
		= gse::scenario::pin<^^ss::weather::time_scale>{ weather_held_suarez_time_scale },
		= gse::scenario::pin<^^ss::weather::trace, ^^ss::weather_trace::interval>{ gse::days(1.0) },
		= gse::scenario::pin<^^ss::weather::global_schedule>{ gse::weather::row_schedule::every_worker }
	]]
	auto weather_aquaplanet_weak_greenhouse_climate_probe(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "weather_aquaplanet_strong_greenhouse_bake",
		.bake_climate = "Planets/aquaplanet_strong_greenhouse",
		.headless = true,
	}]]
	auto weather_aquaplanet_strong_greenhouse_bake(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "weather_aquaplanet_strong_greenhouse_climate_probe",
		.scene = "WeatherAquaStrongGreenhouseClimate",
		.headless = true,
		.warmup_frames = 120,
		.frames = 4383,
	},
		= gse::scenario::pin<^^ss::weather::start>{ gse::days(0.0) },
		= gse::scenario::pin<^^ss::weather::time_scale>{ weather_held_suarez_time_scale },
		= gse::scenario::pin<^^ss::weather::trace, ^^ss::weather_trace::interval>{ gse::days(1.0) },
		= gse::scenario::pin<^^ss::weather::global_schedule>{ gse::weather::row_schedule::every_worker }
	]]
	auto weather_aquaplanet_strong_greenhouse_climate_probe(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "weather_aquaplanet_near_bake",
		.bake_climate = "Planets/aquaplanet_near",
		.headless = true,
	}]]
	auto weather_aquaplanet_near_bake(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "weather_aquaplanet_near_climate_probe",
		.scene = "WeatherAquaNearClimate",
		.headless = true,
		.warmup_frames = 120,
		.frames = 4383,
	},
		= gse::scenario::pin<^^ss::weather::start>{ gse::days(0.0) },
		= gse::scenario::pin<^^ss::weather::time_scale>{ weather_held_suarez_time_scale },
		= gse::scenario::pin<^^ss::weather::trace, ^^ss::weather_trace::interval>{ gse::days(1.0) },
		= gse::scenario::pin<^^ss::weather::global_schedule>{ gse::weather::row_schedule::every_worker }
	]]
	auto weather_aquaplanet_near_climate_probe(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "weather_aquaplanet_far_bake",
		.bake_climate = "Planets/aquaplanet_far",
		.headless = true,
	}]]
	auto weather_aquaplanet_far_bake(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "weather_aquaplanet_far_climate_probe",
		.scene = "WeatherAquaFarClimate",
		.headless = true,
		.warmup_frames = 120,
		.frames = 4383,
	},
		= gse::scenario::pin<^^ss::weather::start>{ gse::days(0.0) },
		= gse::scenario::pin<^^ss::weather::time_scale>{ weather_held_suarez_time_scale },
		= gse::scenario::pin<^^ss::weather::trace, ^^ss::weather_trace::interval>{ gse::days(1.0) },
		= gse::scenario::pin<^^ss::weather::global_schedule>{ gse::weather::row_schedule::every_worker }
	]]
	auto weather_aquaplanet_far_climate_probe(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "weather_aquaplanet_locked_decade",
		.bake_climate = "Planets/aquaplanet_locked",
		.climate_years = 10,
		.headless = true,
	}]]
	auto weather_aquaplanet_locked_decade(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "weather_aquaplanet_year_run",
		.bake_climate = "Planets/aquaplanet",
		.climate_years = 1,
		.headless = true,
	}]]
	auto weather_aquaplanet_year_run(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "weather_aquaplanet_land_bake",
		.bake_climate = "Planets/aquaplanet_land",
		.headless = true,
	}]]
	auto weather_aquaplanet_land_bake(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "weather_aquaplanet_land_thin_bake",
		.bake_climate = "Planets/aquaplanet_land_thin",
		.headless = true,
	}]]
	auto weather_aquaplanet_land_thin_bake(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "weather_bake_assets",
		.bake_assets = true,
		.headless = true,
	}]]
	auto weather_bake_assets(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "weather_earth_bake",
		.bake_climate = "Planets/earth",
		.headless = true,
	}]]
	auto weather_earth_bake(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "weather_earth_year_run",
		.bake_climate = "Planets/earth",
		.climate_years = 1,
		.climate_heating = true,
		.headless = true,
	}]]
	auto weather_earth_year_run(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "weather_earth_three_year_run",
		.bake_climate = "Planets/earth",
		.climate_years = 3,
		.headless = true,
	}]]
	auto weather_earth_three_year_run(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "weather_earth_cost_bench",
		.scene = "WeatherSea",
		.headless = true,
		.bench = true,
		.warmup_frames = 360,
		.frames = 720,
	},
		= gse::scenario::pin<^^ss::weather::start>{ gse::days(0.0) },
		= gse::scenario::pin<^^ss::weather::time_scale>{ weather_held_suarez_time_scale },
		= gse::scenario::pin<^^ss::weather::trace, ^^ss::weather_trace::interval>{ gse::days(1.0) },
		= gse::scenario::pin<^^ss::weather::global_schedule>{ gse::weather::row_schedule::every_worker }
	]]
	auto weather_earth_cost_bench(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "weather_earth_climate_probe",
		.scene = "WeatherEarthClimate",
		.headless = true,
		.warmup_frames = 120,
		.frames = 4383,
	},
		= gse::scenario::pin<^^ss::weather::start>{ gse::days(0.0) },
		= gse::scenario::pin<^^ss::weather::time_scale>{ weather_held_suarez_time_scale },
		= gse::scenario::pin<^^ss::weather::trace, ^^ss::weather_trace::interval>{ gse::days(1.0) },
		= gse::scenario::pin<^^ss::weather::global_schedule>{ gse::weather::row_schedule::every_worker }
	]]
	auto weather_earth_climate_probe(
		gse::scenario::context& ctx
	) -> gse::async::task<>;

	[[= gse::scenario::info{
		.name = "weather_resting_earth_probe",
		.scene = "WeatherSea",
		.headless = true,
		.warmup_frames = 0,
		.frames = 1200,
	},
		= gse::scenario::pin<^^ss::weather::start>{ gse::days(0.0) },
		= gse::scenario::pin<^^ss::weather::time_scale>{ weather_resting_mountain_time_scale },
		= gse::scenario::pin<^^ss::weather::trace, ^^ss::weather_trace::interval>{ gse::hours(1.0) },
		= gse::scenario::pin<^^ss::weather::global_schedule>{ gse::weather::row_schedule::every_worker }
	]]
	auto weather_resting_earth_probe(
		gse::scenario::context& ctx
	) -> gse::async::task<>;
}

export namespace sandbox::scenario_table {
	auto entries(
	) -> std::span<const gse::scenario::entry>;
}

auto sandbox::scenario_table::entries() -> std::span<const gse::scenario::entry> {
	return gse::scenario::registry<^^sandbox::scenarios>();
}
