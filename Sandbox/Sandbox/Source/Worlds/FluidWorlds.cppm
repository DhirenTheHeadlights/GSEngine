export module sandbox:fluid_worlds;

import gse;
import std;

import :archetypes;
import :spawn_params;
import :worlds;

export namespace sandbox {
	auto fluid_seam_scene_setup(
		gse::scene& s
	) -> void;

	auto glycerol() -> gse::id;

	auto fluid_tank_scene_setup(
		gse::scene& s
	) -> void;

	auto fluid_sweep_scene_setup(
		gse::scene& s
	) -> void;

	auto spawn_fluid_sweep(
		gse::scene& s,
		const fluid_sweep_params& params
	) -> void;

	auto fluid_dam_scene_setup(
		gse::scene& s
	) -> void;

	auto fluid_viscous_dam_scene_setup(
		gse::scene& s
	) -> void;

	auto fluid_obstacle_scene_setup(
		gse::scene& s
	) -> void;

	auto test_liquid_900() -> gse::id;

	auto test_liquid_tinted() -> gse::id;

	auto goldberg_water() -> gse::id;

	auto fluid_crate_water_scene_setup(
		gse::scene& s
	) -> void;

	auto fluid_crate_l900_scene_setup(
		gse::scene& s
	) -> void;

	auto fluid_wake_scene_setup(
		gse::scene& s
	) -> void;

	auto fluid_bump_scene_setup(
		gse::scene& s
	) -> void;

	auto fluid_spill_scene_setup(
		gse::scene& s
	) -> void;

	auto fluid_ceiling_scene_setup(
		gse::scene& s
	) -> void;

	auto fluid_missing_liquid_scene_setup(
		gse::scene& s
	) -> void;

	auto fluid_slosh_scene_setup(
		gse::scene& s
	) -> void;

	auto fluid_rest_scene_setup(
		gse::scene& s
	) -> void;

	auto fluid_exchange_scene_setup(
		gse::scene& s
	) -> void;

	auto fluid_two_liquids_scene_setup(
		gse::scene& s
	) -> void;

	auto fluid_two_liquids_rain_scene_setup(
		gse::scene& s
	) -> void;

	auto fluid_render_two_liquids_scene_setup(
		gse::scene& s
	) -> void;

	auto fluid_shore_water_scene_setup(
		gse::scene& s
	) -> void;

	auto fluid_shore_glycerol_scene_setup(
		gse::scene& s
	) -> void;

	auto fluid_pool_scene_setup(
		gse::scene& s
	) -> void;

	auto fluid_rain_basin_scene_setup(
		gse::scene& s
	) -> void;

	auto fluid_cold_glycerol_scene_setup(
		gse::scene& s
	) -> void;

	auto fluid_shelter_scene_setup(
		gse::scene& s
	) -> void;

	auto fluid_cost_scene_setup(
		gse::scene& s
	) -> void;

	auto fluid_game_dam_scene_setup(
		gse::scene& s
	) -> void;

	auto fluid_game_crate_scene_setup(
		gse::scene& s
	) -> void;

	auto fluid_game_exchange_scene_setup(
		gse::scene& s
	) -> void;

	auto fluid_game_rain_scene_setup(
		gse::scene& s
	) -> void;

	auto fluid_game_cost_scene_setup(
		gse::scene& s
	) -> void;

	auto spawn_fluid_game_dam(
		gse::scene& s,
		const fluid_sweep_params& params
	) -> void;

	auto spawn_fluid_game_crate(
		gse::scene& s,
		const fluid_sweep_params& params
	) -> void;

	auto spawn_fluid_game_exchange(
		gse::scene& s,
		const fluid_sweep_params& params
	) -> void;

	auto spawn_fluid_game_cost(
		gse::scene& s,
		const fluid_sweep_params& params
	) -> void;

	auto fluid_showcase_scene_setup(
		gse::scene& s
	) -> void;

	auto fluid_player_splash_scene_setup(
		gse::scene& s
	) -> void;

	auto fluid_player_drop_scene_setup(
		gse::scene& s
	) -> void;

	auto fluid_deep_border_scene_setup(
		gse::scene& s
	) -> void;

	auto fluid_exchange_ceiling_scene_setup(
		gse::scene& s
	) -> void;

	auto fluid_absorb_ceiling_scene_setup(
		gse::scene& s
	) -> void;

	auto fluid_dry_region_scene_setup(
		gse::scene& s
	) -> void;

	auto fluid_flood_scene_setup(
		gse::scene& s
	) -> void;

	auto fluid_flood_channel() -> gse::vec3<gse::position>;

	auto fluid_goldberg_scene_setup(
		gse::scene& s
	) -> void;

	struct goldberg_places {
		gse::vec3<gse::position> pour;
		gse::vec3<gse::position> dominoes;
		gse::vec3<gse::position> overflow;
		gse::vec3<gse::position> flume;
		gse::vec3<gse::position> ramps;
		gse::vec3<gse::position> pool;
		gse::vec3<gse::position> plug;
		gse::vec3<gse::position> plug_open;
	};

	auto fluid_goldberg_places() -> goldberg_places;

	auto goldberg_plug_name() -> std::string_view;

	struct goldberg_bounds {
		gse::vec3<gse::position> min;
		gse::vec3<gse::position> max;
	};

	auto goldberg_perch() -> goldberg_bounds;

	auto goldberg_pool() -> goldberg_bounds;

	auto goldberg_deck() -> goldberg_bounds;

	struct goldberg_lever_rig {
		std::string_view label;
		gse::vec3f axis;
		gse::vec3<gse::position> pivot;
		gse::vec3<gse::position> center;
		gse::vec3<gse::length> size;
		gse::vec3<gse::displacement> tip;
		gse::vec3f push;
	};

	auto goldberg_lever_rigs() -> std::array<goldberg_lever_rig, 4>;

	auto goldberg_lever_rig_name(
		const goldberg_lever_rig& probe
	) -> std::string;

	auto goldberg_lever_probe_scene_setup(
		gse::scene& s
	) -> void;

	struct showcase_places {
		gse::vec3<gse::position> pond;
		gse::vec3<gse::position> pit;
		gse::vec3<gse::position> lane;
		gse::vec3<gse::position> deep_end;
	};

	auto fluid_showcase_places() -> showcase_places;

	auto shelter_min() -> gse::vec3<gse::position>;

	auto shelter_max() -> gse::vec3<gse::position>;

	struct fluid_crate {
		gse::density density;
		gse::vec3<gse::length> size;
		gse::vec3<gse::position> center;
		gse::quat orientation = gse::quat(1.f, 0.f, 0.f, 0.f);
		std::optional<gse::vec3<gse::velocity>> tow;
		bool immersed = false;
	};

	auto fluid_goldberg_float() -> fluid_crate;

	auto crate_mass(
		const fluid_crate& crate
	) -> gse::mass;

	auto flood_crates() -> std::array<fluid_crate, 3>;

	auto particle_scale(
		gse::length_t<double> spacing
	) -> double;

	auto dropped_crate(
		gse::density density,
		gse::length_t<double> spacing
	) -> fluid_crate;

	auto towed_crate() -> fluid_crate;

	auto exchange_crate(
		gse::length_t<double> spacing
	) -> fluid_crate;

	auto exchange_wall_crate(
		gse::length_t<double> spacing
	) -> fluid_crate;

	auto floating_crate(
		gse::length_t<double> spacing
	) -> fluid_crate;

	auto resting_crate(
		gse::length_t<double> spacing
	) -> fluid_crate;

	auto joining_crate(
		gse::length_t<double> spacing
	) -> fluid_crate;

	auto crossing_crate(
		gse::length_t<double> spacing
	) -> fluid_crate;

	auto stacking_crate(
		gse::length_t<double> spacing
	) -> fluid_crate;

	auto paired_crate(
		gse::length_t<double> spacing
	) -> fluid_crate;

	auto pairing_crate(
		gse::length_t<double> spacing
	) -> fluid_crate;

	auto interface_crate() -> fluid_crate;

	auto cost_crate() -> fluid_crate;

	auto deep_border_crate() -> fluid_crate;

	auto exchange_ceiling_crate() -> fluid_crate;

	auto absorb_ceiling_crate() -> fluid_crate;

	auto dry_region_crate() -> fluid_crate;

	auto pool_surface(
		const gse::fluid::fluid_basin& basin
	) -> gse::position;

	auto pool_crate(
		const gse::fluid::fluid_tank& region,
		const gse::fluid::fluid_basin& basin
	) -> fluid_crate;

	auto berthed_crate(
		const fluid_crate& crate,
		const gse::fluid::fluid_tank& region
	) -> fluid_crate;

	auto cost_centre() -> gse::vec3<gse::position>;

	auto spawn_fluid_crate(
		gse::scene& s,
		const fluid_crate& crate,
		std::size_t ordinal
	) -> gse::id;
}

namespace sandbox {
	struct particle_level {
		gse::length_t<double> spacing = gse::fluid::fluid_tank{}.spacing;
		std::optional<std::uint32_t> substeps;
		std::optional<std::uint32_t> iterations;
	};

	auto level_of(
		const fluid_sweep_params& params
	) -> particle_level;

	auto scaled_point(
		gse::length_t<double> x,
		gse::length_t<double> y,
		gse::length_t<double> z,
		double scale
	) -> gse::vec3<gse::position_t<double>>;

	struct fluid_box {
		std::string_view name;
		gse::id liquid;
		gse::vec3<gse::position_t<double>> tank_max;
		gse::vec3<gse::position_t<double>> column_max;
		gse::fluid::depth_boundary depth = gse::fluid::depth_boundary::wall;
		bool held = false;
		particle_level particles;
	};

	auto spawn_fluid_ground(
		gse::scene& s,
		std::string_view name
	) -> void;

	auto hold_fluid_loading(
		gse::scene& s,
		std::string_view name
	) -> void;

	auto spawn_fluid_column(
		gse::scene& s,
		const fluid_box& box
	) -> void;

	auto spawn_fluid_box(
		gse::scene& s,
		const fluid_box& box
	) -> void;

	auto spawn_dam(
		gse::scene& s,
		std::string_view name,
		const particle_level& particles
	) -> void;

	auto crate_tank_max(
		gse::length_t<double> spacing
	) -> gse::vec3<gse::position_t<double>>;

	auto crate_water_max(
		gse::length_t<double> spacing
	) -> gse::vec3<gse::position_t<double>>;

	auto crate_size(
		gse::length_t<double> spacing
	) -> gse::vec3<gse::length>;

	auto crate_clearance(
		gse::length_t<double> spacing
	) -> gse::length;

	auto pair_gap(
		gse::length_t<double> spacing
	) -> gse::length;

	auto spawn_crate_walls(
		gse::scene& s,
		std::string_view name,
		gse::length_t<double> spacing
	) -> void;

	auto spawn_crate_tank(
		gse::scene& s,
		std::string_view name,
		gse::id liquid,
		const particle_level& particles
	) -> void;

	auto exchange_region_min(
		double scale
	) -> gse::vec3<gse::position_t<double>>;

	auto exchange_region_max(
		double scale
	) -> gse::vec3<gse::position_t<double>>;

	struct exchange_pool_layout {
		std::string_view name;
		particle_level particles;
		gse::fluid::region_border border = gse::fluid::region_border::walled;
		bool weathered = false;
	};

	auto spawn_exchange_pool(
		gse::scene& s,
		const exchange_pool_layout& layout
	) -> void;

	struct basin_layout {
		std::string_view name;
		gse::vec3<gse::position_t<double>> max;
		std::optional<gse::position_t<double>> level;
		gse::fluid::unit_discharge discharge;
	};

	auto spawn_basin(
		gse::scene& s,
		const basin_layout& layout
	) -> void;

	struct shore_layout {
		std::string_view name;
		gse::id liquid;
		std::optional<gse::position_t<double>> level;
		bool weathered = false;
	};

	struct shore_shape {
		gse::length width = gse::meters(3.f);
		gse::length thickness = gse::meters(0.4f);
		gse::length run = gse::meters(20.f);
		gse::length drop = gse::meters(2.2f);
		gse::length flat = gse::meters(4.f);
	};

	struct ramp_shape {
		gse::vec3<gse::position> middle;
		gse::length width;
		gse::length thickness;
		gse::length run;
		gse::length drop;
	};

	auto ramp_box(
		const ramp_shape& shape
	) -> box_archetype;

	auto spawn_shore_bed(
		gse::scene& s,
		std::string_view name,
		const shore_shape& shape
	) -> void;

	auto spawn_shore(
		gse::scene& s,
		const shore_layout& layout
	) -> void;

	auto spawn_block(
		gse::scene& s,
		std::string_view name,
		std::string_view part,
		const gse::vec3<gse::position>& min,
		const gse::vec3<gse::position>& max
	) -> void;

	auto spawn_pit_walls(
		gse::scene& s,
		std::string_view name,
		const gse::vec3<gse::position>& min,
		const gse::vec3<gse::position>& max
	) -> void;

	struct goldberg_body {
		std::string_view part;
		gse::vec3<gse::position> center;
		gse::vec3<gse::length> size;
		gse::density density;
		gse::quat orientation = gse::quat(1.f, 0.f, 0.f, 0.f);
	};

	auto spawn_goldberg_body(
		gse::scene& s,
		std::string_view name,
		const goldberg_body& body
	) -> gse::id;

	struct domino_lane {
		gse::vec3<gse::position> start;
		gse::vec3f heading;
		gse::length run;
	};

	auto spawn_domino_row(
		gse::scene& s,
		std::string_view name,
		std::span<const domino_lane> lanes,
		gse::length spacing
	) -> void;

	auto spawn_slosh_basin(
		gse::scene& s,
		std::string_view name,
		gse::fluid::unit_discharge discharge,
		gse::length crest
	) -> void;

	struct two_liquids_layout {
		std::string_view name;
		gse::id second;
		bool weathered = false;
	};

	struct player_pool_layout {
		std::string_view name;
		std::optional<gse::length> ledge;
		gse::length_t<double> region_along;
	};

	auto spawn_player_pool(
		gse::scene& s,
		const player_pool_layout& layout
	) -> void;

	auto spawn_two_liquids(
		gse::scene& s,
		const two_liquids_layout& layout
	) -> void;

	struct plinth_pool {
		std::string_view name;
		gse::length_t<double> side;
		gse::length_t<double> height;
		gse::length_t<double> plinth;
		gse::length_t<double> top;
		gse::length_t<double> level;
		gse::length_t<double> cell;
		particle_level particles;
		gse::fluid::region_border border = gse::fluid::region_border::walled;
		std::optional<gse::length_t<double>> region_top;
		gse::fluid::volume_rate spring;
	};

	auto deep_border_pool() -> plinth_pool;

	auto exchange_ceiling_pool() -> plinth_pool;

	auto absorb_ceiling_pool() -> plinth_pool;

	auto dry_region_pool() -> plinth_pool;

	auto spawn_plinth_pool(
		gse::scene& s,
		const plinth_pool& pool
	) -> void;

	struct plinth_drop {
		gse::density density;
		gse::length side;
		gse::length_t<double> bottom;
		bool immersed = false;
	};

	auto plinth_crate(
		const plinth_pool& pool,
		const plinth_drop& drop
	) -> fluid_crate;
}

auto sandbox::fluid_seam_scene_setup(gse::scene& s) -> void {
	spawn_outdoor_ground(
		s,
		{
			.prefix = "FluidSeam",
			.floor_size = gse::vec3<gse::length>(
				gse::meters(100.f),
				gse::meters(1.f),
				gse::meters(100.f)
			),
			.mountains = false,
		}
	);

	s.build("FluidSeam Spring")
		.with<gse::fluid::fluid_source>({
			.liquid = gse::fluid::water(),
			.position = gse::vec3<gse::position_t<double>>(
				gse::meters(0.0),
				gse::meters(0.0),
				gse::meters(0.0)
			),
			.rate = gse::cubic_meters(0.002) / gse::seconds(1.0),
		});

	s.build("FluidSeam Drain")
		.with<gse::fluid::fluid_drain>({
			.position = gse::vec3<gse::position_t<double>>(
				gse::meters(5.0),
				gse::meters(0.0),
				gse::meters(0.0)
			),
			.radius = gse::meters(0.5),
			.capacity = gse::cubic_meters(0.001) / gse::seconds(1.0),
		});
}

auto sandbox::glycerol() -> gse::id {
	return gse::find_or_generate_id("Liquids/glycerol");
}

auto sandbox::spawn_fluid_ground(gse::scene& s, const std::string_view name) -> void {
	spawn_outdoor_ground(
		s,
		{
			.prefix = name,
			.floor_size = gse::vec3<gse::length>(
				gse::meters(10.f),
				gse::meters(1.f),
				gse::meters(10.f)
			),
			.mountains = false,
		}
	);
}

auto sandbox::hold_fluid_loading(gse::scene& s, const std::string_view name) -> void {
	s.build(std::format("{} Fluid Loading", name))
		.with<gse::content_loading>(gse::fluid::loading());
}

auto sandbox::spawn_fluid_column(gse::scene& s, const fluid_box& box) -> void {
	const gse::vec3<gse::position_t<double>> origin(
		gse::meters(0.0),
		gse::meters(0.0),
		gse::meters(0.0)
	);

	s.build(std::format("{} Tank", box.name))
		.with<gse::fluid::fluid_tank>({
			.min = origin,
			.max = box.tank_max,
			.depth = box.depth,
			.held = box.held,
			.spacing = box.particles.spacing,
			.substeps = box.particles.substeps,
			.iterations = box.particles.iterations,
		});

	s.build(std::format("{} Column", box.name))
		.with<gse::fluid::fluid_block>({
			.liquid = box.liquid,
			.min = origin,
			.max = box.column_max,
		})
		.with<gse::content_loading>(gse::fluid::loading());
}

auto sandbox::spawn_fluid_box(gse::scene& s, const fluid_box& box) -> void {
	spawn_fluid_ground(s, box.name);
	spawn_fluid_column(s, box);
}

auto sandbox::particle_scale(const gse::length_t<double> spacing) -> double {
	return spacing / gse::fluid::fluid_tank{}.spacing;
}

auto sandbox::level_of(const fluid_sweep_params& params) -> particle_level {
	return {
		.spacing = params.spacing,
		.substeps = static_cast<std::uint32_t>(params.substeps),
		.iterations = static_cast<std::uint32_t>(params.iterations),
	};
}

auto sandbox::scaled_point(const gse::length_t<double> x, const gse::length_t<double> y, const gse::length_t<double> z, const double scale) -> gse::vec3<gse::position_t<double>> {
	const gse::position_t<double> origin = gse::meters(0.0);
	return gse::vec3<gse::position_t<double>>(
		origin + x * scale,
		origin + y * scale,
		origin + z * scale
	);
}

auto sandbox::fluid_sweep_scene_setup(gse::scene& s) -> void {
	spawn_fluid_ground(s, "FluidSweep");
	hold_fluid_loading(s, "FluidSweep");
}

auto sandbox::spawn_fluid_sweep(gse::scene& s, const fluid_sweep_params& params) -> void {
	const gse::position_t<double> floor = gse::meters(0.0);
	const gse::length_t<double> side = params.spacing * static_cast<double>(params.columns);
	const gse::length_t<double> depth = params.spacing * static_cast<double>(params.layers);
	spawn_fluid_column(
		s,
		{
			.name = "FluidSweep",
			.liquid = gse::fluid::water(),
			.tank_max = gse::vec3<gse::position_t<double>>(
				floor + side,
				floor + depth * 1.5,
				floor + side
			),
			.column_max = gse::vec3<gse::position_t<double>>(
				floor + side,
				floor + depth,
				floor + side
			),
			.particles = level_of(params),
		}
	);
}

auto sandbox::fluid_tank_scene_setup(gse::scene& s) -> void {
	spawn_fluid_box(
		s,
		{
			.name = "FluidTank",
			.liquid = gse::fluid::water(),
			.tank_max = gse::vec3<gse::position_t<double>>(
				gse::meters(0.1),
				gse::meters(0.12),
				gse::meters(0.1)
			),
			.column_max = gse::vec3<gse::position_t<double>>(
				gse::meters(0.1),
				gse::meters(0.08),
				gse::meters(0.1)
			),
		}
	);
}

auto sandbox::spawn_dam(gse::scene& s, const std::string_view name, const particle_level& particles) -> void {
	const double scale = particle_scale(particles.spacing);
	spawn_fluid_column(
		s,
		{
			.name = name,
			.liquid = gse::fluid::water(),
			.tank_max = scaled_point(gse::meters(0.8), gse::meters(0.35), gse::meters(0.03), scale),
			.column_max = scaled_point(
				gse::meters(0.146),
				gse::meters(0.292),
				gse::meters(0.03),
				scale
			),
			.depth = gse::fluid::depth_boundary::periodic,
			.particles = particles,
		}
	);
}

auto sandbox::fluid_dam_scene_setup(gse::scene& s) -> void {
	const std::string_view name = "FluidDam";
	spawn_fluid_ground(s, name);
	spawn_dam(s, name, {});
}

auto sandbox::fluid_game_dam_scene_setup(gse::scene& s) -> void {
	spawn_fluid_ground(s, "FluidGameDam");
	hold_fluid_loading(s, "FluidGameDam");
}

auto sandbox::spawn_fluid_game_dam(gse::scene& s, const fluid_sweep_params& params) -> void {
	spawn_dam(s, "FluidGameDam", level_of(params));
}

auto sandbox::fluid_viscous_dam_scene_setup(gse::scene& s) -> void {
	spawn_fluid_box(
		s,
		{
			.name = "FluidViscousDam",
			.liquid = glycerol(),
			.tank_max = gse::vec3<gse::position_t<double>>(
				gse::meters(2.0),
				gse::meters(0.3),
				gse::meters(0.03)
			),
			.column_max = gse::vec3<gse::position_t<double>>(
				gse::meters(0.2),
				gse::meters(0.2),
				gse::meters(0.03)
			),
			.depth = gse::fluid::depth_boundary::periodic,
		}
	);
}

auto sandbox::fluid_obstacle_scene_setup(gse::scene& s) -> void {
	spawn_fluid_box(
		s,
		{
			.name = "FluidObstacle",
			.liquid = gse::fluid::water(),
			.tank_max = gse::vec3<gse::position_t<double>>(
				gse::meters(0.3),
				gse::meters(0.15),
				gse::meters(0.1)
			),
			.column_max = gse::vec3<gse::position_t<double>>(
				gse::meters(0.1),
				gse::meters(0.1),
				gse::meters(0.1)
			),
		}
	);

	s.spawn(
		"FluidObstacle Ramp",
		static_box(
			gse::vec3<gse::position>(gse::meters(0.17f), gse::meters(0.01f), gse::meters(0.05f)),
			gse::vec3<gse::length>(gse::meters(0.1f), gse::meters(0.02f), gse::meters(0.1f)),
			gse::from_axis_angle(gse::vec3f(0.f, 0.f, 1.f), gse::degrees(20.f))
		)
	);

	s.spawn(
		"FluidObstacle Block",
		static_box(
			gse::vec3<gse::position>(gse::meters(0.26f), gse::meters(0.025f), gse::meters(0.05f)),
			gse::vec3<gse::length>(gse::meters(0.02f), gse::meters(0.05f), gse::meters(0.1f))
		)
	);
}

auto sandbox::test_liquid_900() -> gse::id {
	return gse::find_or_generate_id("Liquids/test_900");
}

auto sandbox::test_liquid_tinted() -> gse::id {
	return gse::find_or_generate_id("Liquids/test_tinted");
}

auto sandbox::goldberg_water() -> gse::id {
	return gse::find_or_generate_id("Liquids/goldberg_water");
}

auto sandbox::crate_tank_max(const gse::length_t<double> spacing) -> gse::vec3<gse::position_t<double>> {
	return scaled_point(
		gse::meters(0.3),
		gse::meters(0.12),
		gse::meters(0.2),
		particle_scale(spacing)
	);
}

auto sandbox::crate_water_max(const gse::length_t<double> spacing) -> gse::vec3<gse::position_t<double>> {
	return scaled_point(
		gse::meters(0.3),
		gse::meters(0.06),
		gse::meters(0.2),
		particle_scale(spacing)
	);
}

auto sandbox::crate_size(const gse::length_t<double> spacing) -> gse::vec3<gse::length> {
	return gse::vec3<gse::length>(gse::meters(0.08f), gse::meters(0.04f), gse::meters(0.08f)) * static_cast<float>(
		particle_scale(spacing)
	);
}

auto sandbox::crate_clearance(const gse::length_t<double> spacing) -> gse::length {
	return gse::meters(0.03f) * static_cast<float>(particle_scale(spacing));
}

auto sandbox::spawn_crate_walls(gse::scene& s, const std::string_view name, const gse::length_t<double> spacing) -> void {
	const auto scale = static_cast<float>(particle_scale(spacing));
	const gse::length thickness = gse::meters(0.01f) * scale;
	const gse::length height = gse::meters(0.15f) * scale;
	const gse::length length_x = gse::meters(0.3f) * scale;
	const gse::length length_z = gse::meters(0.2f) * scale;
	const gse::length y = height * 0.5f;

	s.spawn(
		std::format("{} Wall West", name),
		static_collider(
			gse::vec3<gse::position>(-thickness * 0.5f, y, length_z * 0.5f),
			gse::vec3<gse::length>(thickness, height, length_z + thickness * 2.f)
		)
	);
	s.spawn(
		std::format("{} Wall East", name),
		static_collider(
			gse::vec3<gse::position>(length_x + thickness * 0.5f, y, length_z * 0.5f),
			gse::vec3<gse::length>(thickness, height, length_z + thickness * 2.f)
		)
	);
	s.spawn(
		std::format("{} Wall South", name),
		static_collider(
			gse::vec3<gse::position>(length_x * 0.5f, y, -thickness * 0.5f),
			gse::vec3<gse::length>(length_x, height, thickness)
		)
	);
	s.spawn(
		std::format("{} Wall North", name),
		static_collider(
			gse::vec3<gse::position>(length_x * 0.5f, y, length_z + thickness * 0.5f),
			gse::vec3<gse::length>(length_x, height, thickness)
		)
	);
}

auto sandbox::spawn_crate_tank(gse::scene& s, const std::string_view name, const gse::id liquid, const particle_level& particles) -> void {
	spawn_fluid_column(
		s,
		{
			.name = name,
			.liquid = liquid,
			.tank_max = crate_tank_max(particles.spacing),
			.column_max = crate_water_max(particles.spacing),
			.held = true,
			.particles = particles,
		}
	);
	spawn_crate_walls(s, name, particles.spacing);
}

auto sandbox::fluid_crate_water_scene_setup(gse::scene& s) -> void {
	const std::string_view name = "FluidCrateWater";
	spawn_fluid_ground(s, name);
	spawn_crate_tank(s, name, gse::fluid::water(), {});
}

auto sandbox::fluid_crate_l900_scene_setup(gse::scene& s) -> void {
	const std::string_view name = "FluidCrateL900";
	spawn_fluid_ground(s, name);
	spawn_crate_tank(s, name, test_liquid_900(), {});
}

auto sandbox::fluid_game_crate_scene_setup(gse::scene& s) -> void {
	spawn_fluid_ground(s, "FluidGameCrate");
	hold_fluid_loading(s, "FluidGameCrate");
}

auto sandbox::spawn_fluid_game_crate(gse::scene& s, const fluid_sweep_params& params) -> void {
	spawn_crate_tank(s, "FluidGameCrate", gse::fluid::water(), level_of(params));
}

auto sandbox::dropped_crate(const gse::density density, const gse::length_t<double> spacing) -> fluid_crate {
	const auto scale = static_cast<float>(particle_scale(spacing));
	const gse::vec3<gse::length> size = crate_size(spacing);
	return {
		.density = density,
		.size = size,
		.center = gse::vec3<gse::position>(
			gse::meters(0.15f) * scale,
			gse::meters(0.07f) * scale + size.y() * 0.5f,
			gse::meters(0.1f) * scale
		),
	};
}

auto sandbox::towed_crate() -> fluid_crate {
	return {
		.density = gse::kilograms_per_cubic_meter(500.f),
		.size = crate_size(gse::fluid::fluid_tank{}.spacing),
		.center = gse::vec3<gse::position>(
			gse::meters(0.07f),
			gse::meters(0.06f),
			gse::meters(0.1f)
		),
		.tow = gse::vec3<gse::velocity>(
			gse::meters_per_second(0.1f),
			gse::meters_per_second(0.f),
			gse::meters_per_second(0.f)
		),
	};
}

auto sandbox::exchange_crate(const gse::length_t<double> spacing) -> fluid_crate {
	const auto scale = static_cast<float>(particle_scale(spacing));
	return {
		.density = gse::kilograms_per_cubic_meter(2000.f),
		.size = crate_size(spacing),
		.center = gse::vec3<gse::position>(
			gse::meters(0.5f) * scale,
			gse::meters(0.1f) * scale,
			gse::meters(0.5f) * scale
		),
	};
}

auto sandbox::exchange_wall_crate(const gse::length_t<double> spacing) -> fluid_crate {
	const fluid_crate centred = exchange_crate(spacing);
	const gse::position west = gse::quantity_cast<gse::position>(
		exchange_region_min(particle_scale(spacing)).x()
	);
	return {
		.density = centred.density,
		.size = centred.size,
		.center = gse::vec3<gse::position>(
			west + gse::quantity_cast<gse::length>(spacing) + centred.size.x() * 0.5f,
			centred.center.y(),
			centred.center.z()
		),
	};
}

auto sandbox::floating_crate(const gse::length_t<double> spacing) -> fluid_crate {
	fluid_crate crate = exchange_crate(spacing);
	crate.density = gse::kilograms_per_cubic_meter(500.f);
	crate.immersed = true;
	return crate;
}

auto sandbox::resting_crate(const gse::length_t<double> spacing) -> fluid_crate {
	const auto scale = static_cast<float>(particle_scale(spacing));
	fluid_crate crate = exchange_crate(spacing);
	crate.center = gse::vec3<gse::position>(
		gse::meters(0.47f) * scale,
		crate.center.y(),
		crate.center.z()
	);
	crate.immersed = true;
	return crate;
}

auto sandbox::joining_crate(const gse::length_t<double> spacing) -> fluid_crate {
	const auto scale = static_cast<float>(particle_scale(spacing));
	const fluid_crate first = resting_crate(spacing);
	const gse::length side = gse::meters(0.03f) * scale;
	return {
		.density = first.density,
		.size = gse::vec3<gse::length>(side, side, side),
		.center = gse::vec3<gse::position>(
			gse::meters(0.5625f) * scale,
			first.center.y(),
			first.center.z()
		),
		.immersed = true,
	};
}

auto sandbox::crossing_crate(const gse::length_t<double> spacing) -> fluid_crate {
	const auto scale = static_cast<float>(particle_scale(spacing));
	fluid_crate crate = resting_crate(spacing);
	crate.center = gse::vec3<gse::position>(
		gse::meters(0.48f) * scale,
		crate.center.y(),
		crate.center.z()
	);
	crate.orientation = gse::from_axis_angle(gse::vec3f(0.f, 1.f, 0.f), gse::degrees(45.f));
	return crate;
}

auto sandbox::stacking_crate(const gse::length_t<double> spacing) -> fluid_crate {
	const fluid_crate below = resting_crate(spacing);
	fluid_crate crate = joining_crate(spacing);
	crate.center = gse::vec3<gse::position>(below.center.x(), crate.center.y(), below.center.z());
	return crate;
}

auto sandbox::pair_gap(const gse::length_t<double> spacing) -> gse::length {
	return gse::quantity_cast<gse::length>(spacing) * 0.5f;
}

auto sandbox::paired_crate(const gse::length_t<double> spacing) -> fluid_crate {
	const auto scale = static_cast<float>(particle_scale(spacing));
	fluid_crate crate = floating_crate(spacing);
	crate.size = gse::vec3<gse::length>(gse::meters(0.06f), gse::meters(0.04f), gse::meters(0.06f)) * scale;
	crate.center = gse::vec3<gse::position>(
		crate.center.x() - (crate.size.x() + pair_gap(spacing)) * 0.5f,
		crate.center.y(),
		crate.center.z()
	);
	return crate;
}

auto sandbox::pairing_crate(const gse::length_t<double> spacing) -> fluid_crate {
	fluid_crate crate = paired_crate(spacing);
	crate.center = gse::vec3<gse::position>(
		crate.center.x() + crate.size.x() + pair_gap(spacing),
		crate.center.y(),
		crate.center.z()
	);
	return crate;
}

auto sandbox::crate_mass(const fluid_crate& crate) -> gse::mass {
	return crate.density * crate.size.x() * crate.size.y() * crate.size.z();
}

auto sandbox::interface_crate() -> fluid_crate {
	return {
		.density = gse::kilograms_per_cubic_meter(2000.f),
		.size = crate_size(gse::fluid::fluid_tank{}.spacing),
		.center = gse::vec3<gse::position>(
			gse::meters(0.5f),
			gse::meters(0.08f),
			gse::meters(0.5f)
		),
	};
}

auto sandbox::pool_surface(const gse::fluid::fluid_basin& basin) -> gse::position {
	return gse::quantity_cast<gse::position>(basin.level.value_or(basin.min.y()));
}

auto sandbox::pool_crate(const gse::fluid::fluid_tank& region, const gse::fluid::fluid_basin& basin) -> fluid_crate {
	const gse::vec3<gse::length> size = crate_size(region.spacing);
	return {
		.density = gse::kilograms_per_cubic_meter(2000.f),
		.size = size,
		.center = gse::vec3<gse::position>(
			gse::quantity_cast<gse::position>(
				region.min.x() + (region.max.x() - region.min.x()) * 0.5
			),
			pool_surface(basin) + crate_clearance(region.spacing) + size.y() * 0.5f,
			gse::quantity_cast<gse::position>(
				region.min.z() + (region.max.z() - region.min.z()) * 0.5
			)
		),
	};
}

auto sandbox::cost_centre() -> gse::vec3<gse::position> {
	return gse::vec3<gse::position>(gse::meters(5.2f), gse::meters(0.05f), gse::meters(5.2f));
}

auto sandbox::cost_crate() -> fluid_crate {
	const gse::vec3<gse::position> centre = cost_centre();
	return {
		.density = gse::kilograms_per_cubic_meter(2000.f),
		.size = crate_size(gse::fluid::fluid_tank{}.spacing),
		.center = gse::vec3<gse::position>(centre.x(), gse::meters(0.1f), centre.z()),
	};
}

auto sandbox::fluid_cost_scene_setup(gse::scene& s) -> void {
	const std::string_view name = "FluidCost";
	spawn_outdoor_ground(
		s,
		{
			.prefix = name,
			.floor_size = gse::vec3<gse::length>(
				gse::meters(20.f),
				gse::meters(1.f),
				gse::meters(20.f)
			),
			.mountains = false,
		}
	);

	s.build(std::format("{} Basin", name))
		.with<gse::fluid::fluid_basin>({
			.liquid = gse::fluid::water(),
			.min = gse::vec3<gse::position_t<double>>(
				gse::meters(0.0),
				gse::meters(0.0),
				gse::meters(0.0)
			),
			.max = gse::vec3<gse::position_t<double>>(
				gse::meters(10.24),
				gse::meters(0.3),
				gse::meters(10.24)
			),
			.cell = gse::meters(0.02),
			.level = gse::meters(0.05),
			.weathered = true,
		})
		.with<gse::content_loading>(gse::fluid::loading());

	s.build(std::format("{} Region", name))
		.with<gse::fluid::fluid_tank>({
			.min = gse::vec3<gse::position_t<double>>(
				gse::meters(5.0),
				gse::meters(0.0),
				gse::meters(5.0)
			),
			.max = gse::vec3<gse::position_t<double>>(
				gse::meters(5.4),
				gse::meters(0.15),
				gse::meters(5.4)
			),
		});
}

auto sandbox::fluid_game_cost_scene_setup(gse::scene& s) -> void {
	spawn_outdoor_ground(
		s,
		{
			.prefix = "FluidGameCost",
			.floor_size = gse::vec3<gse::length>(
				gse::meters(20.f),
				gse::meters(1.f),
				gse::meters(20.f)
			),
			.mountains = false,
		}
	);
	hold_fluid_loading(s, "FluidGameCost");
}

auto sandbox::spawn_fluid_game_cost(gse::scene& s, const fluid_sweep_params& params) -> void {
	const std::string_view name = "FluidGameCost";
	const gse::length_t<double> cell = gse::meters(0.02);
	const std::optional<std::uint32_t> across = gse::fluid::particles_across_cell(
		cell,
		params.spacing
	);
	if (!across) {
		gse::log::println(
			gse::log::level::error,
			"fluid_worlds: the Fluid Game Cost scene was not built, because a particle spacing of {} does not divide its basin cell of {}",
			params.spacing,
			cell
		);
		return;
	}

	const gse::position_t<double> floor = gse::meters(0.0);
	const gse::length_t<double> span = gse::meters(10.24);
	const gse::position_t<double> centre = floor + span * 0.5;
	const std::uint32_t side = std::max(
		1u,
		(static_cast<std::uint32_t>(params.columns) + *across / 2) / *across
	);
	const double below = std::ceil(static_cast<double>(side) * 0.5);
	const gse::position_t<double> region_min = centre - cell * below;
	const gse::position_t<double> region_max = centre + cell * (static_cast<double>(side) - below);
	const gse::length_t<double> depth = params.spacing * static_cast<double>(params.layers);
	const gse::position_t<double> ceiling = floor + depth + gse::meters(0.1) * particle_scale(
		params.spacing
	);
	const particle_level particles = level_of(params);

	s.build(std::format("{} Basin", name))
		.with<gse::fluid::fluid_basin>({
			.liquid = gse::fluid::water(),
			.min = gse::vec3<gse::position_t<double>>(floor, floor, floor),
			.max = gse::vec3<gse::position_t<double>>(floor + span, ceiling, floor + span),
			.cell = cell,
			.level = floor + depth,
			.weathered = true,
		})
		.with<gse::content_loading>(gse::fluid::loading());

	s.build(std::format("{} Region", name))
		.with<gse::fluid::fluid_tank>({
			.min = gse::vec3<gse::position_t<double>>(region_min, floor, region_min),
			.max = gse::vec3<gse::position_t<double>>(region_max, ceiling, region_max),
			.spacing = particles.spacing,
			.substeps = particles.substeps,
			.iterations = particles.iterations,
			.border = params.border,
		});
}

auto sandbox::spawn_fluid_crate(gse::scene& s, const fluid_crate& crate, const std::size_t ordinal) -> gse::id {
	box_archetype archetype = box(crate.center, crate.size, crate_mass(crate), crate.orientation);
	if (crate.tow) {
		archetype.motion = {
			.current_velocity = *crate.tow,
			.body = gse::physics::kinematic_body{},
		};
	}
	const gse::id owner = s.spawn(
		ordinal == 0 ? std::string("Fluid Crate") : std::format("Fluid Crate {}", ordinal + 1),
		archetype
	);
	if (crate.tow) {
		s.build(owner).with<gse::physics::kinematic_target_component>({
			.position = crate.center,
			.orientation = archetype.transform.orientation,
		});
	}
	if (crate.immersed) {
		s.build(owner)
			.with<gse::fluid::immersed_body>({
				.body_density = crate.density,
				.width = crate.size.x(),
			})
			.with<gse::fluid::immersion>();
	}
	return owner;
}

auto sandbox::spawn_basin(gse::scene& s, const basin_layout& layout) -> void {
	spawn_outdoor_ground(
		s,
		{
			.prefix = layout.name,
			.floor_size = gse::vec3<gse::length>(
				gse::meters(60.f),
				gse::meters(1.f),
				gse::meters(60.f)
			),
			.mountains = false,
		}
	);

	s.build(std::format("{} Basin", layout.name))
		.with<gse::fluid::fluid_basin>({
			.liquid = gse::fluid::water(),
			.min = gse::vec3<gse::position_t<double>>(
				gse::meters(0.0),
				gse::meters(0.0),
				gse::meters(0.0)
			),
			.max = layout.max,
			.cell = gse::meters(0.1),
			.level = layout.level,
			.discharge = layout.discharge,
		})
		.with<gse::content_loading>(gse::fluid::loading());
}

auto sandbox::fluid_bump_scene_setup(gse::scene& s) -> void {
	const std::string_view name = "FluidBump";
	const gse::fluid::unit_discharge discharge = gse::meters(4.42) * gse::meters(1.0) / gse::seconds(1.0);
	const gse::length width = gse::meters(0.4f);
	const gse::length cell = gse::meters(0.1f);

	spawn_basin(
		s,
		{
			.name = name,
			.max = gse::vec3<gse::position_t<double>>(
				gse::meters(25.0),
				gse::meters(3.0),
				gse::meters(0.4)
			),
			.level = gse::meters(2.0),
			.discharge = discharge,
		}
	);

	for (int i = 80; i < 120; ++i) {
		const float center = (static_cast<float>(i) + 0.5f) * 0.1f;
		const gse::length height = gse::meters(0.2f - 0.05f * (center - 10.f) * (center - 10.f));
		s.spawn(
			std::format("{} Bed {}", name, i),
			static_box(
				gse::vec3<gse::position>(gse::meters(center), height * 0.5f, width * 0.5f),
				gse::vec3<gse::length>(cell, height, width)
			)
		);
	}

	s.build(std::format("{} Inflow", name))
		.with<gse::fluid::fluid_source>({
			.liquid = gse::fluid::water(),
			.position = gse::vec3<gse::position_t<double>>(
				gse::meters(-0.05),
				gse::meters(0.0),
				gse::meters(0.2)
			),
			.rate = discharge * gse::meters(0.4),
		});

	s.build(std::format("{} Outflow", name))
		.with<gse::fluid::fluid_drain>({
			.position = gse::vec3<gse::position_t<double>>(
				gse::meters(25.05),
				gse::meters(0.0),
				gse::meters(0.2)
			),
			.radius = gse::meters(0.05),
			.capacity = gse::cubic_meters(10.0) / gse::seconds(1.0),
			.level = gse::meters(2.0),
		});
}

auto sandbox::fluid_spill_scene_setup(gse::scene& s) -> void {
	const std::string_view name = "FluidSpill";
	spawn_basin(
		s,
		{
			.name = name,
			.max = gse::vec3<gse::position_t<double>>(
				gse::meters(3.0),
				gse::meters(1.0),
				gse::meters(1.0)
			),
		}
	);

	s.spawn(
		std::format("{} Rim", name),
		static_box(
			gse::vec3<gse::position>(gse::meters(2.1f), gse::meters(0.15f), gse::meters(0.5f)),
			gse::vec3<gse::length>(gse::meters(0.2f), gse::meters(0.3f), gse::meters(1.f))
		)
	);

	s.build(std::format("{} Spring", name))
		.with<gse::fluid::fluid_source>({
			.liquid = gse::fluid::water(),
			.position = gse::vec3<gse::position_t<double>>(
				gse::meters(0.55),
				gse::meters(0.0),
				gse::meters(0.55)
			),
			.rate = gse::cubic_meters(0.01) / gse::seconds(1.0),
		});

	s.build(std::format("{} Outfall", name))
		.with<gse::fluid::fluid_drain>({
			.position = gse::vec3<gse::position_t<double>>(
				gse::meters(3.05),
				gse::meters(0.0),
				gse::meters(0.55)
			),
			.radius = gse::meters(0.05),
			.capacity = gse::cubic_meters(10.0) / gse::seconds(1.0),
			.level = gse::meters(0.0),
		});
}

auto sandbox::fluid_ceiling_scene_setup(gse::scene& s) -> void {
	const std::string_view name = "FluidCeiling";
	spawn_outdoor_ground(
		s,
		{
			.prefix = name,
			.floor_size = gse::vec3<gse::length>(
				gse::meters(60.f),
				gse::meters(1.f),
				gse::meters(60.f)
			),
			.mountains = false,
		}
	);

	s.build(std::format("{} Basin", name))
		.with<gse::fluid::fluid_basin>({
			.liquid = gse::fluid::water(),
			.min = gse::vec3<gse::position_t<double>>(
				gse::meters(0.0),
				gse::meters(0.0),
				gse::meters(0.0)
			),
			.max = gse::vec3<gse::position_t<double>>(
				gse::meters(0.4),
				gse::meters(23.0),
				gse::meters(0.4)
			),
			.cell = gse::meters(0.1),
			.level = gse::meters(21.4),
			.weathered = true,
		})
		.with<gse::content_loading>(gse::fluid::loading());

	s.build(std::format("{} Spring", name))
		.with<gse::fluid::fluid_source>({
			.liquid = gse::fluid::water(),
			.position = gse::vec3<gse::position_t<double>>(
				gse::meters(0.15),
				gse::meters(0.0),
				gse::meters(0.15)
			),
			.rate = gse::cubic_meters(0.01) / gse::seconds(1.0),
		});
}

auto sandbox::fluid_missing_liquid_scene_setup(gse::scene& s) -> void {
	const std::string_view name = "FluidMissingLiquid";
	spawn_basin(
		s,
		{
			.name = name,
			.max = gse::vec3<gse::position_t<double>>(
				gse::meters(1.0),
				gse::meters(0.5),
				gse::meters(1.0)
			),
		}
	);

	s.build(std::format("{} Spring", name))
		.with<gse::fluid::fluid_source>({
			.liquid = gse::find_or_generate_id("Liquids/missing"),
			.position = gse::vec3<gse::position_t<double>>(
				gse::meters(0.55),
				gse::meters(0.0),
				gse::meters(0.55)
			),
			.rate = gse::cubic_meters(0.001) / gse::seconds(1.0),
		});
}

auto sandbox::spawn_slosh_basin(gse::scene& s, const std::string_view name, const gse::fluid::unit_discharge discharge, const gse::length crest) -> void {
	spawn_basin(
		s,
		{
			.name = name,
			.max = gse::vec3<gse::position_t<double>>(
				gse::meters(2.0),
				gse::meters(1.0),
				gse::meters(1.0)
			),
			.level = gse::meters(0.5),
			.discharge = discharge,
		}
	);

	s.spawn(
		std::format("{} Shoal", name),
		static_box(
			gse::vec3<gse::position>(gse::meters(1.f), crest * 0.5f, gse::meters(0.5f)),
			gse::vec3<gse::length>(gse::meters(0.4f), crest, gse::meters(0.6f))
		)
	);
}

auto sandbox::fluid_slosh_scene_setup(gse::scene& s) -> void {
	spawn_slosh_basin(
		s,
		"FluidSlosh",
		gse::meters(0.5) * gse::meters(1.0) / gse::seconds(1.0),
		gse::meters(0.2f)
	);
}

auto sandbox::fluid_rest_scene_setup(gse::scene& s) -> void {
	spawn_slosh_basin(s, "FluidRest", gse::fluid::unit_discharge{}, gse::meters(0.6f));
}

auto sandbox::exchange_region_min(const double scale) -> gse::vec3<gse::position_t<double>> {
	return scaled_point(gse::meters(0.4), gse::meters(0.0), gse::meters(0.4), scale);
}

auto sandbox::exchange_region_max(const double scale) -> gse::vec3<gse::position_t<double>> {
	return scaled_point(gse::meters(0.6), gse::meters(0.15), gse::meters(0.6), scale);
}

auto sandbox::berthed_crate(const fluid_crate& crate, const gse::fluid::fluid_tank& region) -> fluid_crate {
	const double scale = particle_scale(region.spacing);
	const gse::vec3<gse::position_t<double>> lab_min = exchange_region_min(scale);
	const gse::vec3<gse::position_t<double>> lab_max = exchange_region_max(scale);
	const gse::length across = gse::quantity_cast<gse::length>(
		gse::length_t<double>((region.min.x() - lab_min.x()) + (region.max.x() - lab_max.x())) * 0.5
	);
	const gse::length up = gse::quantity_cast<gse::length>(
		gse::length_t<double>(region.min.y() - lab_min.y())
	);
	const gse::length along = gse::quantity_cast<gse::length>(
		gse::length_t<double>((region.min.z() - lab_min.z()) + (region.max.z() - lab_max.z())) * 0.5
	);
	fluid_crate berthed = crate;
	berthed.center = gse::vec3<gse::position>(
		crate.center.x() + across,
		crate.center.y() + up,
		crate.center.z() + along
	);
	return berthed;
}

auto sandbox::spawn_exchange_pool(gse::scene& s, const exchange_pool_layout& layout) -> void {
	const std::string_view name = layout.name;
	const particle_level& particles = layout.particles;
	const double scale = particle_scale(particles.spacing);
	const gse::position_t<double> floor = gse::meters(0.0);

	s.build(std::format("{} Basin", name))
		.with<gse::fluid::fluid_basin>({
			.liquid = gse::fluid::water(),
			.min = scaled_point(gse::meters(0.0), gse::meters(0.0), gse::meters(0.0), scale),
			.max = scaled_point(gse::meters(1.0), gse::meters(0.3), gse::meters(1.0), scale),
			.cell = gse::meters(0.01) * scale,
			.level = floor + gse::meters(0.05) * scale,
			.weathered = layout.weathered,
		})
		.with<gse::content_loading>(gse::fluid::loading());

	s.build(std::format("{} Region", name))
		.with<gse::fluid::fluid_tank>({
			.min = exchange_region_min(scale),
			.max = exchange_region_max(scale),
			.spacing = particles.spacing,
			.substeps = particles.substeps,
			.iterations = particles.iterations,
			.border = layout.border,
		});
}

auto sandbox::fluid_exchange_scene_setup(gse::scene& s) -> void {
	const std::string_view name = "FluidExchange";
	spawn_fluid_ground(s, name);
	spawn_exchange_pool(s, { .name = name });
}

auto sandbox::fluid_game_exchange_scene_setup(gse::scene& s) -> void {
	spawn_fluid_ground(s, "FluidGameExchange");
	hold_fluid_loading(s, "FluidGameExchange");
}

auto sandbox::spawn_fluid_game_exchange(gse::scene& s, const fluid_sweep_params& params) -> void {
	spawn_exchange_pool(
		s,
		{ .name = "FluidGameExchange", .particles = level_of(params), .border = params.border }
	);
}

auto sandbox::fluid_game_rain_scene_setup(gse::scene& s) -> void {
	const std::string_view name = "FluidGameRain";
	spawn_fluid_ground(s, name);
	spawn_exchange_pool(
		s,
		{
			.name = name,
			.particles = {
				.spacing = fluid_game_spacing(),
				.substeps = static_cast<std::uint32_t>(fluid_game_substeps),
				.iterations = static_cast<std::uint32_t>(fluid_game_iterations),
			},
			.border = gse::fluid::region_border::exchanging,
			.weathered = true,
		}
	);
}

auto sandbox::fluid_two_liquids_scene_setup(gse::scene& s) -> void {
	spawn_two_liquids(s, { .name = "FluidTwoLiquids", .second = test_liquid_900() });
}

auto sandbox::fluid_two_liquids_rain_scene_setup(gse::scene& s) -> void {
	spawn_two_liquids(
		s,
		{ .name = "FluidTwoLiquidsRain", .second = test_liquid_900(), .weathered = true }
	);
}

auto sandbox::fluid_render_two_liquids_scene_setup(gse::scene& s) -> void {
	spawn_two_liquids(s, { .name = "FluidRenderTwoLiquids", .second = test_liquid_tinted() });
}

auto sandbox::spawn_two_liquids(gse::scene& s, const two_liquids_layout& layout) -> void {
	const std::string_view name = layout.name;
	spawn_outdoor_ground(
		s,
		{
			.prefix = name,
			.floor_size = gse::vec3<gse::length>(
				gse::meters(10.f),
				gse::meters(1.f),
				gse::meters(10.f)
			),
			.mountains = false,
		}
	);

	s.build(std::format("{} Basin", name))
		.with<gse::fluid::fluid_basin>({
			.liquid = gse::fluid::water(),
			.min = gse::vec3<gse::position_t<double>>(
				gse::meters(0.0),
				gse::meters(0.0),
				gse::meters(0.0)
			),
			.max = gse::vec3<gse::position_t<double>>(
				gse::meters(1.0),
				gse::meters(0.3),
				gse::meters(1.0)
			),
			.cell = gse::meters(0.01),
			.weathered = layout.weathered,
		})
		.with<gse::content_loading>(gse::fluid::loading());

	s.build(std::format("{} Region", name))
		.with<gse::fluid::fluid_tank>({
			.min = gse::vec3<gse::position_t<double>>(
				gse::meters(0.4),
				gse::meters(0.0),
				gse::meters(0.4)
			),
			.max = gse::vec3<gse::position_t<double>>(
				gse::meters(0.6),
				gse::meters(0.15),
				gse::meters(0.6)
			),
		});

	const gse::fluid::volume_rate rate = gse::cubic_meters(7.5e-4) / gse::seconds(1.0);
	const gse::time_t<double> lifetime = gse::seconds(20.0);
	s.build(std::format("{} Water Spring", name))
		.with<gse::fluid::fluid_source>({
			.liquid = gse::fluid::water(),
			.position = gse::vec3<gse::position_t<double>>(
				gse::meters(0.105),
				gse::meters(0.0),
				gse::meters(0.505)
			),
			.rate = rate,
			.lifetime = lifetime,
		});
	s.build(std::format("{} Test 900 Spring", name))
		.with<gse::fluid::fluid_source>({
			.liquid = layout.second,
			.position = gse::vec3<gse::position_t<double>>(
				gse::meters(0.895),
				gse::meters(0.0),
				gse::meters(0.505)
			),
			.rate = rate,
			.lifetime = lifetime,
		});
}

auto sandbox::fluid_wake_scene_setup(gse::scene& s) -> void {
	const std::string_view name = "FluidWake";
	const gse::vec3<gse::position_t<double>> origin(
		gse::meters(0.0),
		gse::meters(0.0),
		gse::meters(0.0)
	);

	spawn_outdoor_ground(
		s,
		{
			.prefix = name,
			.floor_size = gse::vec3<gse::length>(
				gse::meters(10.f),
				gse::meters(1.f),
				gse::meters(10.f)
			),
			.mountains = false,
		}
	);
	const gse::length_t<double> spacing = gse::fluid::fluid_tank{}.spacing;
	spawn_crate_walls(s, name, spacing);

	s.build(std::format("{} Tank", name))
		.with<gse::fluid::fluid_tank>({
			.min = origin,
			.max = crate_tank_max(spacing),
			.held = true,
		});

	using point = gse::vec3<gse::position_t<double>>;
	const point water = crate_water_max(spacing);
	const point hole_min(gse::meters(0.03), gse::meters(0.04), gse::meters(0.06));
	const point hole_max(gse::meters(0.11), water.y(), gse::meters(0.14));
	const std::array blocks{
		gse::fluid::fluid_block{
			.liquid = gse::fluid::water(),
			.min = origin,
			.max = point(water.x(), hole_min.y(), water.z()),
		},
		gse::fluid::fluid_block{
			.liquid = gse::fluid::water(),
			.min = point(origin.x(), hole_min.y(), origin.z()),
			.max = point(hole_min.x(), water.y(), water.z()),
		},
		gse::fluid::fluid_block{
			.liquid = gse::fluid::water(),
			.min = point(hole_max.x(), hole_min.y(), origin.z()),
			.max = water,
		},
		gse::fluid::fluid_block{
			.liquid = gse::fluid::water(),
			.min = point(hole_min.x(), hole_min.y(), origin.z()),
			.max = point(hole_max.x(), water.y(), hole_min.z()),
		},
		gse::fluid::fluid_block{
			.liquid = gse::fluid::water(),
			.min = point(hole_min.x(), hole_min.y(), hole_max.z()),
			.max = point(hole_max.x(), water.y(), water.z()),
		},
	};
	for (std::size_t index = 0; index < blocks.size(); ++index) {
		s.build(std::format("{} Water {}", name, index))
			.with<gse::fluid::fluid_block>(blocks[index])
			.with<gse::content_loading>(gse::fluid::loading());
	}
}

auto sandbox::spawn_pit_walls(gse::scene& s, const std::string_view name, const gse::vec3<gse::position>& min, const gse::vec3<gse::position>& max) -> void {
	const gse::length thickness = gse::meters(0.2f);
	const gse::length height = max.y() - min.y();
	const gse::position y = min.y() + height * 0.5f;
	const gse::length span_x = max.x() - min.x();
	const gse::length span_z = max.z() - min.z();
	const gse::position mid_x = min.x() + span_x * 0.5f;
	const gse::position mid_z = min.z() + span_z * 0.5f;

	s.spawn(
		std::format("{} Wall West", name),
		static_box(
			gse::vec3<gse::position>(min.x() - thickness * 0.5f, y, mid_z),
			gse::vec3<gse::length>(thickness, height, span_z + thickness * 2.f)
		)
	);
	s.spawn(
		std::format("{} Wall East", name),
		static_box(
			gse::vec3<gse::position>(max.x() + thickness * 0.5f, y, mid_z),
			gse::vec3<gse::length>(thickness, height, span_z + thickness * 2.f)
		)
	);
	s.spawn(
		std::format("{} Wall South", name),
		static_box(
			gse::vec3<gse::position>(mid_x, y, min.z() - thickness * 0.5f),
			gse::vec3<gse::length>(span_x, height, thickness)
		)
	);
}

auto sandbox::ramp_box(const ramp_shape& shape) -> box_archetype {
	const gse::angle slope = gse::radians(
		std::atan2(shape.drop.as<gse::meters>(), shape.run.as<gse::meters>())
	);
	const gse::vec3f normal(
		0.f,
		std::cos(slope.as<gse::radians>()),
		-std::sin(slope.as<gse::radians>())
	);
	return static_box(
		shape.middle - normal * (shape.thickness * 0.5f),
		gse::vec3<gse::length>(
			shape.width,
			shape.thickness,
			gse::meters(std::hypot(shape.run.as<gse::meters>(), shape.drop.as<gse::meters>()))
		),
		gse::from_axis_angle(gse::vec3f(1.f, 0.f, 0.f), -slope)
	);
}

auto sandbox::spawn_shore_bed(gse::scene& s, const std::string_view name, const shore_shape& shape) -> void {
	s.spawn(
		std::format("{} Shore", name),
		static_box(
			gse::vec3<gse::position>(gse::meters(0.f), -shape.thickness * 0.5f, gse::meters(1.5f)),
			gse::vec3<gse::length>(
				shape.width + gse::meters(2.f),
				shape.thickness,
				gse::meters(3.f)
			)
		)
	);
	s.spawn(
		std::format("{} Ramp", name),
		ramp_box({
			.middle = gse::vec3<gse::position>(
				gse::meters(0.f),
				-shape.drop * 0.5f,
				-shape.run * 0.5f
			),
			.width = shape.width,
			.thickness = shape.thickness,
			.run = shape.run,
			.drop = shape.drop,
		})
	);
	s.spawn(
		std::format("{} Floor", name),
		static_box(
			gse::vec3<gse::position>(
				gse::meters(0.f),
				-shape.drop - shape.thickness * 0.5f,
				-shape.run - shape.flat * 0.5f
			),
			gse::vec3<gse::length>(shape.width, shape.thickness, shape.flat)
		)
	);
}

auto sandbox::spawn_shore(gse::scene& s, const shore_layout& layout) -> void {
	const std::string_view name = layout.name;
	const shore_shape shape;

	spawn_shore_bed(s, name, shape);
	spawn_pit_walls(
		s,
		name,
		gse::vec3<gse::position>(
			-shape.width * 0.5f,
			-shape.drop - shape.thickness,
			-shape.run - shape.flat
		),
		gse::vec3<gse::position>(shape.width * 0.5f, gse::meters(0.5f), gse::meters(0.f))
	);

	s.build(std::format("{} Basin", name))
		.with<gse::fluid::fluid_basin>({
			.liquid = layout.liquid,
			.min = gse::vec3<gse::position_t<double>>(
				gse::meters(-1.5),
				gse::meters(-2.5),
				gse::meters(-24.0)
			),
			.max = gse::vec3<gse::position_t<double>>(
				gse::meters(1.5),
				gse::meters(0.5),
				gse::meters(0.0)
			),
			.cell = gse::meters(0.1),
			.level = layout.level,
			.weathered = layout.weathered,
		})
		.with<gse::content_loading>(gse::fluid::loading());
}

auto sandbox::fluid_shore_water_scene_setup(gse::scene& s) -> void {
	spawn_shore(
		s,
		{ .name = "FluidShoreWater", .liquid = gse::fluid::water(), .level = gse::meters(-0.05) }
	);
}

auto sandbox::fluid_shore_glycerol_scene_setup(gse::scene& s) -> void {
	spawn_shore(
		s,
		{ .name = "FluidShoreGlycerol", .liquid = glycerol(), .level = gse::meters(-0.05) }
	);
}

auto sandbox::fluid_rain_basin_scene_setup(gse::scene& s) -> void {
	const std::string_view name = "FluidRainBasin";
	spawn_shore(
		s,
		{ .name = name, .liquid = gse::fluid::water(), .weathered = true }
	);
	s.spawn(
		std::format("{} Roof", name),
		static_box(
			gse::vec3<gse::position>(gse::meters(0.f), gse::meters(2.f), gse::meters(-6.f)),
			gse::vec3<gse::length>(gse::meters(3.6f), gse::meters(0.2f), gse::meters(4.f))
		)
	);
}

auto sandbox::fluid_cold_glycerol_scene_setup(gse::scene& s) -> void {
	spawn_shore(
		s,
		{
			.name = "FluidColdGlycerol",
			.liquid = glycerol(),
			.level = gse::meters(-0.05),
			.weathered = true,
		}
	);
}

auto sandbox::fluid_pool_scene_setup(gse::scene& s) -> void {
	const std::string_view name = "FluidPool";
	const gse::length side = gse::meters(4.f);
	const gse::length depth = gse::meters(1.f);
	const gse::length thickness = gse::meters(0.4f);

	s.spawn(
		std::format("{} Floor", name),
		static_box(
			gse::vec3<gse::position>(gse::meters(0.f), -depth - thickness * 0.5f, gse::meters(0.f)),
			gse::vec3<gse::length>(side, thickness, side)
		)
	);
	spawn_pit_walls(
		s,
		name,
		gse::vec3<gse::position>(-side * 0.5f, -depth - thickness, -side * 0.5f),
		gse::vec3<gse::position>(side * 0.5f, gse::meters(0.5f), side * 0.5f)
	);
	s.spawn(
		std::format("{} Wall North", name),
		static_box(
			gse::vec3<gse::position>(
				gse::meters(0.f),
				-depth * 0.5f,
				side * 0.5f + gse::meters(0.1f)
			),
			gse::vec3<gse::length>(
				side + gse::meters(0.4f),
				depth + thickness + gse::meters(1.f),
				gse::meters(0.2f)
			)
		)
	);

	s.build(std::format("{} Basin", name))
		.with<gse::fluid::fluid_basin>({
			.liquid = gse::fluid::water(),
			.min = gse::vec3<gse::position_t<double>>(
				gse::meters(-2.0),
				gse::meters(-1.0),
				gse::meters(-2.0)
			),
			.max = gse::vec3<gse::position_t<double>>(
				gse::meters(2.0),
				gse::meters(1.0),
				gse::meters(2.0)
			),
			.cell = gse::meters(0.1),
			.level = gse::meters(0.0),
		})
		.with<gse::content_loading>(gse::fluid::loading());
}

auto sandbox::shelter_min() -> gse::vec3<gse::position> {
	return gse::vec3<gse::position>(gse::meters(-1.8f), gse::meters(0.f), gse::meters(-1.8f));
}

auto sandbox::shelter_max() -> gse::vec3<gse::position> {
	return gse::vec3<gse::position>(gse::meters(1.8f), gse::meters(2.9f), gse::meters(1.8f));
}

auto sandbox::fluid_shelter_scene_setup(gse::scene& s) -> void {
	const std::string_view name = "FluidShelter";
	spawn_outdoor_ground(
		s,
		{
			.prefix = name,
			.floor_size = gse::vec3<gse::length>(
				gse::meters(60.f),
				gse::meters(1.f),
				gse::meters(60.f)
			),
			.mountains = false,
		}
	);
	s.spawn(
		std::format("{} Roof", name),
		static_box(
			gse::vec3<gse::position>(gse::meters(0.f), gse::meters(3.f), gse::meters(0.f)),
			gse::vec3<gse::length>(gse::meters(4.f), gse::meters(0.2f), gse::meters(4.f))
		)
	);
	for (const auto [x, z] : std::array{ std::pair{ -1.9f, -1.9f }, std::pair{ 1.9f, -1.9f }, std::pair{ -1.9f, 1.9f }, std::pair{ 1.9f, 1.9f } }) {
		s.spawn(
			std::format("{} Post {} {}", name, x, z),
			static_box(
				gse::vec3<gse::position>(gse::meters(x), gse::meters(1.45f), gse::meters(z)),
				gse::vec3<gse::length>(gse::meters(0.2f), gse::meters(2.9f), gse::meters(0.2f))
			)
		);
	}
}

auto sandbox::spawn_block(gse::scene& s, const std::string_view name, const std::string_view part, const gse::vec3<gse::position>& min, const gse::vec3<gse::position>& max) -> void {
	const gse::vec3<gse::length> size(max.x() - min.x(), max.y() - min.y(), max.z() - min.z());
	s.spawn(
		std::format("{} {}", name, part),
		static_box(
			gse::vec3<gse::position>(
				min.x() + size.x() * 0.5f,
				min.y() + size.y() * 0.5f,
				min.z() + size.z() * 0.5f
			),
			size
		)
	);
}

auto sandbox::fluid_showcase_places() -> showcase_places {
	return {
		.pond = gse::vec3<gse::position>(gse::meters(3.1f, 0.2f, -12.f)),
		.pit = gse::vec3<gse::position>(gse::meters(3.1f, 0.5f, -14.f)),
		.lane = gse::vec3<gse::position>(gse::meters(0.f, -0.6f, -6.f)),
		.deep_end = gse::vec3<gse::position>(gse::meters(0.f, -0.15f, -21.f)),
	};
}

auto sandbox::fluid_showcase_scene_setup(gse::scene& s) -> void {
	const std::string_view name = "FluidShowcase";
	const shore_shape shore;
	const showcase_places places = fluid_showcase_places();
	const auto at = [](const float x, const float y, const float z) {
		return gse::vec3<gse::position>(gse::meters(x, y, z));
	};

	spawn_shore_bed(s, name, shore);
	spawn_pit_walls(
		s,
		name,
		gse::vec3<gse::position>(
			-shore.width * 0.5f,
			-shore.drop - shore.thickness,
			-shore.run - shore.flat
		),
		at(4.5f, 1.f, 0.f)
	);

	spawn_block(s, name, "Terrace Base", at(1.5f, -2.6f, -24.f), at(4.5f, 0.f, 0.f));
	spawn_block(s, name, "Kerb North", at(1.5f, 0.f, -11.8f), at(1.7f, 0.9f, 0.f));
	spawn_block(s, name, "Kerb South", at(1.5f, 0.f, -24.f), at(1.7f, 0.9f, -12.2f));
	spawn_block(s, name, "Weir", at(1.5f, 0.f, -12.2f), at(2.3f, 0.2f, -11.8f));
	spawn_block(s, name, "Rim North West", at(1.7f, 0.f, -11.8f), at(2.3f, 0.6f, -11.2f));
	spawn_block(s, name, "Rim South West", at(1.7f, 0.f, -12.8f), at(2.3f, 0.6f, -12.2f));
	spawn_block(s, name, "Rim East", at(3.9f, 0.f, -12.8f), at(4.5f, 0.6f, -11.2f));
	spawn_block(s, name, "Rim South", at(1.7f, 0.f, -13.f), at(4.5f, 0.6f, -12.8f));
	spawn_block(s, name, "Terrace South", at(1.7f, 0.f, -24.f), at(4.5f, 0.5f, -13.f));
	spawn_block(s, name, "Pit North", at(2.38f, 0.5f, -13.4f), at(3.82f, 0.7f, -13.28f));
	spawn_block(s, name, "Pit South", at(2.38f, 0.5f, -14.72f), at(3.82f, 0.7f, -14.6f));
	spawn_block(s, name, "Pit West", at(2.38f, 0.5f, -14.6f), at(2.5f, 0.7f, -13.4f));
	spawn_block(s, name, "Pit East", at(3.7f, 0.5f, -14.6f), at(3.82f, 0.7f, -13.4f));

	const gse::length slab_run = gse::meters(11.2f);
	const gse::length slab_drop = gse::meters(0.448f);
	const gse::position slab_foot = gse::meters(0.3f);
	s.spawn(
		std::format("{} Slab", name),
		ramp_box({
			.middle = gse::vec3<gse::position>(
				places.pond.x(),
				slab_foot + slab_drop * 0.5f,
				-slab_run * 0.5f
			),
			.width = gse::meters(2.8f),
			.thickness = gse::meters(0.6f),
			.run = slab_run,
			.drop = slab_drop,
		})
	);

	s.build(std::format("{} Basin", name))
		.with<gse::fluid::fluid_basin>({
			.liquid = gse::fluid::water(),
			.min = gse::vec3<gse::position_t<double>>(
				gse::meters(-1.5),
				gse::meters(-2.5),
				gse::meters(-24.0)
			),
			.max = gse::vec3<gse::position_t<double>>(
				gse::meters(4.5),
				gse::meters(1.0),
				gse::meters(0.0)
			),
			.cell = gse::meters(0.04),
			.level = gse::meters(-0.15),
			.weathered = true,
		})
		.with<gse::content_loading>(gse::fluid::loading());

	s.build(std::format("{} Region", name))
		.with<gse::fluid::fluid_tank>({
			.min = gse::vec3<gse::position_t<double>>(
				gse::meters(2.7),
				gse::meters(0.0),
				gse::meters(-12.4)
			),
			.max = gse::vec3<gse::position_t<double>>(
				gse::meters(3.5),
				gse::meters(0.8),
				gse::meters(-11.6)
			),
			.spacing = fluid_game_spacing(),
			.substeps = static_cast<std::uint32_t>(fluid_game_substeps),
			.iterations = static_cast<std::uint32_t>(fluid_game_iterations),
			.border = gse::fluid::region_border::exchanging,
		});

	s.build(std::format("{} Spring", name))
		.with<gse::fluid::fluid_source>({
			.liquid = gse::fluid::water(),
			.position = gse::vec3<gse::position_t<double>>(
				gse::meters(3.1),
				gse::meters(0.7),
				gse::meters(-0.5)
			),
			.rate = gse::cubic_meters(1.0e-3) / gse::seconds(1.0),
		});

	s.build(std::format("{} Tinted Spring", name))
		.with<gse::fluid::fluid_source>({
			.liquid = test_liquid_tinted(),
			.position = gse::vec3<gse::position_t<double>>(
				gse::meters(3.1),
				gse::meters(0.5),
				gse::meters(-14.0)
			),
			.rate = gse::cubic_meters(5.0e-3) / gse::seconds(1.0),
			.lifetime = gse::seconds(8.0),
		});
}

auto sandbox::fluid_flood_channel() -> gse::vec3<gse::position> {
	return gse::vec3<gse::position>(gse::meters(1.f, 1.f, 4.f));
}

auto sandbox::flood_crates() -> std::array<fluid_crate, 3> {
	const gse::vec3<gse::length> size(gse::meters(0.16f), gse::meters(0.08f), gse::meters(0.16f));
	const auto crate = [&](const float x, const float z) {
		return fluid_crate{
			.density = gse::kilograms_per_cubic_meter(500.f),
			.size = size,
			.center = gse::vec3<gse::position>(gse::meters(x), size.y() * 0.5f, gse::meters(z)),
		};
	};
	return { crate(0.3f, 0.9f), crate(0.7f, 1.2f), crate(0.45f, 1.5f) };
}

auto sandbox::fluid_flood_scene_setup(gse::scene& s) -> void {
	const std::string_view name = "FluidFlood";
	const gse::vec3<gse::position> channel = fluid_flood_channel();
	const gse::length wall = gse::meters(0.1f);
	const gse::position floor = gse::meters(0.f);
	const auto at = [](const float x, const float y, const float z) {
		return gse::vec3<gse::position>(gse::meters(x, y, z));
	};

	spawn_fluid_ground(s, name);
	spawn_block(
		s,
		name,
		"Wall West",
		gse::vec3<gse::position>(-wall, floor, -wall),
		gse::vec3<gse::position>(gse::meters(0.f), channel.y(), channel.z() + wall)
	);
	spawn_block(
		s,
		name,
		"Wall East",
		gse::vec3<gse::position>(channel.x(), floor, -wall),
		gse::vec3<gse::position>(channel.x() + wall, channel.y(), channel.z() + wall)
	);
	spawn_block(
		s,
		name,
		"Wall South",
		gse::vec3<gse::position>(gse::meters(0.f), floor, -wall),
		gse::vec3<gse::position>(channel.x(), channel.y(), gse::meters(0.f))
	);
	spawn_block(
		s,
		name,
		"Wall North",
		gse::vec3<gse::position>(gse::meters(0.f), floor, channel.z()),
		gse::vec3<gse::position>(channel.x(), channel.y(), channel.z() + wall)
	);
	spawn_block(s, name, "Pillar West", at(0.2f, 0.f, 1.9f), at(0.35f, 1.f, 2.05f));
	spawn_block(s, name, "Pillar East", at(0.65f, 0.f, 1.9f), at(0.8f, 1.f, 2.05f));
	spawn_block(s, name, "Pillar Middle", at(0.42f, 0.f, 2.5f), at(0.58f, 1.f, 2.65f));
	s.spawn(
		std::format("{} Ramp", name),
		ramp_box({
			.middle = at(0.5f, 0.15f, 3.4f),
			.width = gse::meters(1.f),
			.thickness = gse::meters(0.1f),
			.run = gse::meters(0.6f),
			.drop = gse::meters(0.3f),
		})
	);

	spawn_fluid_column(
		s,
		{
			.name = name,
			.liquid = gse::fluid::water(),
			.tank_max = gse::vec3<gse::position_t<double>>(
				gse::quantity_cast<gse::position_t<double>>(channel.x()),
				gse::quantity_cast<gse::position_t<double>>(channel.y()),
				gse::quantity_cast<gse::position_t<double>>(channel.z())
			),
			.column_max = gse::vec3<gse::position_t<double>>(
				gse::meters(1.0),
				gse::meters(0.7),
				gse::meters(0.6)
			),
			.particles = {
				.spacing = fluid_game_spacing(),
				.substeps = static_cast<std::uint32_t>(fluid_game_substeps),
				.iterations = static_cast<std::uint32_t>(fluid_game_iterations),
			},
		}
	);
}

auto sandbox::spawn_goldberg_body(gse::scene& s, const std::string_view name, const goldberg_body& body) -> gse::id {
	const gse::id owner = s.spawn(
		std::format("{} {}", name, body.part),
		box(
			body.center,
			body.size,
			body.density * body.size.x() * body.size.y() * body.size.z(),
			body.orientation
		)
	);
	s.build(owner).with<gse::fluid::fluid_coupled>({});
	return owner;
}

auto sandbox::spawn_domino_row(gse::scene& s, const std::string_view name, const std::span<const domino_lane> lanes, const gse::length spacing) -> void {
	const gse::vec3<gse::length> size(gse::meters(0.03f), gse::meters(0.2f), gse::meters(0.1f));
	const gse::length half_gap = spacing * 0.5f;
	std::size_t index = 0;
	gse::length along;
	for (std::size_t lane = 0; lane < lanes.size(); ++lane) {
		const domino_lane& at = lanes[lane];
		for (; along <= at.run + spacing * 0.01f; along += spacing) {
			gse::vec3f heading = at.heading;
			if (along < half_gap && lane > 0) {
				heading = gse::normalize(lanes[lane - 1].heading + at.heading);
			}
			else if (at.run - along < half_gap && lane + 1 < lanes.size()) {
				heading = gse::normalize(at.heading + lanes[lane + 1].heading);
			}
			const gse::vec3<gse::position> base = at.start + at.heading * along;
			const gse::id domino = s.spawn(
				std::format("{} Domino {}", name, index + 1),
				box(
					gse::vec3<gse::position>(
						base.x(),
						base.y() + size.y() * 0.5f + gse::meters(0.001f),
						base.z()
					),
					size,
					gse::kilograms_per_cubic_meter(600.f) * size.x() * size.y() * size.z(),
					gse::quat(
						gse::axis_y,
						gse::radians(std::atan2(-heading.z(), heading.x()))
					)
				)
			);
			s.build(domino).with<gse::fluid::fluid_passthrough>({});
			++index;
		}
		along -= at.run;
	}
}

auto sandbox::fluid_goldberg_float() -> fluid_crate {
	return {
		.density = gse::kilograms_per_cubic_meter(200.f),
		.size = gse::meters(0.12f, 0.08f, 0.1f),
		.center = gse::meters(0.3f, 0.785f, 1.19f),
	};
}

auto sandbox::fluid_goldberg_places() -> goldberg_places {
	return {
		.pour = gse::meters(0.35f, 1.0f, 0.35f),
		.dominoes = gse::meters(0.85f, 0.85f, 0.7f),
		.overflow = gse::meters(0.35f, 0.7f, 1.05f),
		.flume = gse::meters(0.4f, 0.68f, 1.75f),
		.ramps = gse::meters(0.95f, 0.4f, 2.1f),
		.pool = gse::meters(0.5f, 0.2f, 2.35f),
		.plug = gse::meters(0.4f, 1.235f, 0.35f),
		.plug_open = gse::meters(0.4f, 1.235f, 0.45f),
	};
}

auto sandbox::goldberg_plug_name() -> std::string_view {
	return "FluidGoldberg Reservoir Plug";
}

auto sandbox::goldberg_perch() -> goldberg_bounds {
	return { .min = gse::meters(0.86f, 0.f, 1.92f), .max = gse::meters(1.04f, 0.38f, 2.003f) };
}

auto sandbox::goldberg_pool() -> goldberg_bounds {
	return { .min = gse::meters(0.f, 0.f, 2.09f), .max = gse::meters(0.6f, 0.18f, 2.6f) };
}

auto sandbox::goldberg_deck() -> goldberg_bounds {
	return { .min = gse::meters(-0.19f, 0.f, -0.04f), .max = gse::meters(1.1f, 1.47f, 2.64f) };
}

auto sandbox::goldberg_lever_rigs() -> std::array<goldberg_lever_rig, 4> {
	const gse::vec3<gse::length> flat = gse::meters(0.87f, 0.38f, 0.03f);
	const gse::vec3<gse::length> hanging = gse::meters(0.03f, 0.87f, 0.38f);
	const gse::length outside = gse::meters(0.765f);
	const gse::length end = gse::meters(0.435f);
	const auto probe = [](const std::string_view label, const gse::vec3f& axis, const float z, const gse::vec3<gse::displacement>& reach, const gse::vec3<gse::length>& size, const gse::vec3<gse::displacement>& tip, const gse::vec3f& push) {
		const gse::vec3<gse::position> pivot = gse::meters(0.f, 1.5f, z);
		return goldberg_lever_rig{
			.label = label,
			.axis = axis,
			.pivot = pivot,
			.center = pivot + reach,
			.size = size,
			.tip = tip,
			.push = push,
		};
	};
	return {
		probe(
			"A",
			{ 0.f, 1.f, 0.f },
			0.f,
			gse::vec3<gse::displacement>(outside, gse::meters(0.f), gse::meters(0.f)),
			flat,
			gse::meters(0.435f, 0.f, 0.f),
			{ 0.f, 0.f, 1.f }
		),
		probe(
			"B",
			{ 0.f, 1.f, 0.f },
			3.f,
			gse::vec3<gse::displacement>(end, gse::meters(0.f), gse::meters(0.f)),
			flat,
			gse::meters(0.435f, 0.f, 0.f),
			{ 0.f, 0.f, 1.f }
		),
		probe(
			"C",
			{ 0.f, 0.f, 1.f },
			6.f,
			gse::vec3<gse::displacement>(gse::meters(0.f), -outside, gse::meters(0.f)),
			hanging,
			gse::meters(0.f, -0.435f, 0.f),
			{ 1.f, 0.f, 0.f }
		),
		probe(
			"D",
			{ 0.f, 0.f, 1.f },
			9.f,
			gse::vec3<gse::displacement>(gse::meters(0.f), -end, gse::meters(0.f)),
			hanging,
			gse::meters(0.f, -0.435f, 0.f),
			{ 1.f, 0.f, 0.f }
		),
	};
}

auto sandbox::goldberg_lever_rig_name(const goldberg_lever_rig& probe) -> std::string {
	return std::format("GoldbergLeverProbe Lever {}", probe.label);
}

auto sandbox::goldberg_lever_probe_scene_setup(gse::scene& s) -> void {
	for (const goldberg_lever_rig& probe : goldberg_lever_rigs()) {
		const gse::vec3<gse::position> post_center = probe.pivot - gse::meters(0.06f, 0.f, 0.f);
		const gse::id post = s.spawn(
			std::format("GoldbergLeverProbe Post {}", probe.label),
			static_box(post_center, gse::meters(0.04f, 0.04f, 0.04f))
		);
		const gse::id lever = s.spawn(
			goldberg_lever_rig_name(probe),
			box(
				probe.center,
				probe.size,
				gse::kilograms_per_cubic_meter(150.f) * probe.size.x() * probe.size.y() * probe.size.z()
			)
		);
		s.build(std::format("GoldbergLeverProbe Hinge {}", probe.label))
			.with<gse::physics::joint_spec>({
				.entity_a = post,
				.entity_b = lever,
				.config = gse::physics::hinge_joint{
					.anchor_a = probe.pivot - post_center,
					.anchor_b = probe.pivot - probe.center,
					.axis = probe.axis,
					.limits = std::pair{ gse::radians(-1.2f), gse::radians(1.2f) },
				},
			});
	}
}

auto sandbox::fluid_goldberg_scene_setup(gse::scene& s) -> void {
	const std::string_view name = "FluidGoldberg";
	const auto block = [&](const std::string_view part, const gse::vec3<gse::position>& min, const gse::vec3<gse::position>& max) {
		spawn_block(s, name, part, min, max);
	};
	const auto water = [&](const std::string_view part, const gse::vec3<gse::position_t<double>>& min, const gse::vec3<gse::position_t<double>>& max) {
		s.build(std::format("{} {}", name, part))
			.with<gse::fluid::fluid_block>({ .liquid = goldberg_water(), .min = min, .max = max })
			.with<gse::content_loading>(gse::fluid::loading());
	};
	const auto ramp = [&](const std::string_view part, const float x, const float z, const float top, const float run, const float drop) {
		const ramp_shape shape{
			.middle = gse::meters(x, top, z),
			.width = gse::meters(0.14f),
			.thickness = gse::meters(0.03f),
			.run = gse::meters(run),
			.drop = gse::meters(drop),
		};
		s.spawn(std::format("{} {}", name, part), ramp_box(shape));
		for (const float side : { -1.f, 1.f }) {
			s.spawn(
				std::format("{} {} Rail {}", name, part, side < 0.f ? "West" : "East"),
				ramp_box({
					.middle = shape.middle + gse::meters(0.08f * side, 0.03f, 0.f),
					.width = gse::meters(0.02f),
					.thickness = gse::meters(0.06f),
					.run = shape.run,
					.drop = shape.drop,
				})
			);
		}
	};

	spawn_fluid_ground(s, name);

	s.build(std::format("{} Fill", name))
		.with<gse::directional_light_component>({
			.color = { 1.f, 0.95f, 0.88f },
			.intensity = gse::watts_per_square_meter(2.5f),
			.direction = gse::normalize(gse::vec3f(0.5f, -0.6f, -0.6f)),
			.ambient_strength = 0.6f,
		});

	block("Trough West", gse::meters(-0.04f, 0.f, -0.04f), gse::meters(0.f, 0.18f, 2.64f));
	block("Trough East", gse::meters(0.6f, 0.f, -0.04f), gse::meters(0.64f, 0.18f, 2.64f));
	block("Trough South", gse::meters(0.f, 0.f, -0.04f), gse::meters(0.6f, 0.18f, 0.f));
	block("Trough North", gse::meters(0.f, 0.f, 2.6f), gse::meters(0.6f, 0.18f, 2.64f));
	block("Catch Divider", gse::meters(0.f, 0.f, 0.75f), gse::meters(0.6f, 0.18f, 0.79f));
	block("Pool Divider", gse::meters(0.f, 0.f, 2.05f), gse::meters(0.6f, 0.18f, 2.09f));

	block(
		"Reservoir Floor West",
		gse::meters(0.23f, 1.22f, 0.18f),
		gse::meters(0.37f, 1.25f, 0.52f)
	);
	block(
		"Reservoir Floor East",
		gse::meters(0.43f, 1.22f, 0.18f),
		gse::meters(0.57f, 1.25f, 0.52f)
	);
	block(
		"Reservoir Floor South",
		gse::meters(0.37f, 1.22f, 0.18f),
		gse::meters(0.43f, 1.25f, 0.32f)
	);
	block(
		"Reservoir Floor North",
		gse::meters(0.37f, 1.22f, 0.38f),
		gse::meters(0.43f, 1.25f, 0.52f)
	);
	const gse::vec3<gse::position> plug = fluid_goldberg_places().plug;
	box_archetype plug_box = box(plug, gse::meters(0.06f, 0.03f, 0.06f));
	plug_box.motion = { .body = gse::physics::kinematic_body{} };
	const gse::id plug_owner = s.spawn(std::string(goldberg_plug_name()), plug_box);
	s.build(plug_owner).with<gse::physics::kinematic_target_component>({
		.position = plug,
		.orientation = plug_box.transform.orientation,
	});
	block("Reservoir West", gse::meters(0.23f, 1.25f, 0.18f), gse::meters(0.25f, 1.47f, 0.52f));
	block("Reservoir East", gse::meters(0.55f, 1.25f, 0.18f), gse::meters(0.57f, 1.47f, 0.52f));
	block("Reservoir South", gse::meters(0.25f, 1.25f, 0.18f), gse::meters(0.55f, 1.47f, 0.2f));
	block("Reservoir North", gse::meters(0.25f, 1.25f, 0.5f), gse::meters(0.55f, 1.47f, 0.52f));

	block("Hopper Back", gse::meters(0.3f, 0.915f, 0.15f), gse::meters(0.32f, 1.12f, 0.55f));
	block("Hopper Front", gse::meters(0.49f, 0.86f, 0.17f), gse::meters(0.51f, 1.12f, 0.53f));
	block("Hopper South", gse::meters(0.3f, 0.8f, 0.15f), gse::meters(0.51f, 1.12f, 0.17f));
	block("Hopper North", gse::meters(0.3f, 0.8f, 0.53f), gse::meters(0.51f, 1.12f, 0.55f));

	const gse::vec3<gse::position> pivot = gse::meters(0.3f, 0.9f, 0.35f);
	const gse::vec3<gse::position> post_center = gse::meters(0.3f, 0.44f, 0.1f);
	const gse::id post = s.spawn(
		std::format("{} Tray Post", name),
		static_box(post_center, gse::meters(0.04f, 0.88f, 0.04f))
	);
	const gse::vec3<gse::position> tray_center = gse::meters(0.245f, 0.9f, 0.35f);
	const gse::id tray = spawn_goldberg_body(
		s,
		name,
		{
			.part = "Tray",
			.center = tray_center,
			.size = gse::meters(0.49f, 0.02f, 0.36f),
			.density = gse::kilograms_per_cubic_meter(800.f),
		}
	);
	s.build(std::format("{} Tray Hinge", name))
		.with<gse::physics::joint_spec>({
			.entity_a = post,
			.entity_b = tray,
			.config = gse::physics::hinge_joint{
				.anchor_a = pivot - post_center,
				.anchor_b = pivot - tray_center,
				.axis = { 0.f, 0.f, 1.f },
				.limits = std::pair{ gse::radians(-0.45f), gse::radians(0.05f) },
			},
		});

	const gse::vec3<gse::position> lip_center = gse::meters(0.55f, 0.785f, 0.35f);
	const gse::id lip = s.spawn(
		std::format("{} Deck Lip", name),
		static_box(lip_center, gse::meters(0.1f, 0.03f, 0.2f))
	);
	block("Deck", gse::meters(0.6f, 0.f, 0.25f), gse::meters(1.1f, 0.8f, 0.45f));
	block("Deck Run", gse::meters(0.9f, 0.f, 0.45f), gse::meters(1.1f, 0.8f, 1.15f));
	block("Ledge", gse::meters(0.6f, 0.f, 0.95f), gse::meters(0.9f, 0.8f, 1.15f));
	const gse::vec3<gse::position> ledge_lip_center = gse::meters(0.55f, 0.785f, 1.05f);
	const gse::id ledge_lip = s.spawn(
		std::format("{} Ledge Lip", name),
		static_box(ledge_lip_center, gse::meters(0.1f, 0.03f, 0.2f))
	);

	const gse::vec3<gse::position> flap_pivot = gse::meters(0.575f, 0.801f, 0.35f);
	const gse::angle flap_lean = gse::degrees(1.f);
	const gse::vec3<gse::displacement> flap_reach = gse::meters(-0.015f, 0.15f, 0.f);
	const gse::vec3<gse::position> flap_center = flap_pivot + gse::rotate_vector(
		gse::quat(gse::axis_z, flap_lean),
		flap_reach
	);
	const gse::id flap = spawn_goldberg_body(
		s,
		name,
		{
			.part = "Starter",
			.center = flap_center,
			.size = gse::meters(0.03f, 0.3f, 0.16f),
			.density = gse::kilograms_per_cubic_meter(300.f),
			.orientation = gse::quat(gse::axis_z, flap_lean),
		}
	);
	s.build(std::format("{} Starter Hinge", name))
		.with<gse::physics::joint_spec>({
			.entity_a = lip,
			.entity_b = flap,
			.config = gse::physics::hinge_joint{
				.anchor_a = flap_pivot - lip_center,
				.anchor_b = -flap_reach,
				.axis = { 0.f, 0.f, 1.f },
				.limits = std::pair{ gse::radians(-1.3f), gse::radians(0.f) },
			},
		});
	const auto bend = [](const gse::angle turn) {
		return gse::rotate_vector(gse::quat(gse::axis_y, -turn), gse::vec3f(1.f, 0.f, 0.f));
	};
	const std::array lanes{
		domino_lane{
			.start = gse::meters(0.82f, 0.8f, 0.35f),
			.heading = bend(gse::degrees(0.f)),
			.run = gse::meters(0.08f),
		},
		domino_lane{
			.start = gse::meters(0.9f, 0.8f, 0.35f),
			.heading = bend(gse::degrees(22.5f)),
			.run = gse::meters(0.06f),
		},
		domino_lane{
			.start = gse::meters(0.955f, 0.8f, 0.373f),
			.heading = bend(gse::degrees(45.f)),
			.run = gse::meters(0.06f),
		},
		domino_lane{
			.start = gse::meters(0.998f, 0.8f, 0.415f),
			.heading = bend(gse::degrees(67.5f)),
			.run = gse::meters(0.06f),
		},
		domino_lane{
			.start = gse::meters(1.021f, 0.8f, 0.471f),
			.heading = bend(gse::degrees(90.f)),
			.run = gse::meters(0.459f),
		},
		domino_lane{
			.start = gse::meters(1.021f, 0.8f, 0.93f),
			.heading = bend(gse::degrees(112.5f)),
			.run = gse::meters(0.06f),
		},
		domino_lane{
			.start = gse::meters(0.998f, 0.8f, 0.985f),
			.heading = bend(gse::degrees(135.f)),
			.run = gse::meters(0.06f),
		},
		domino_lane{
			.start = gse::meters(0.956f, 0.8f, 1.027f),
			.heading = bend(gse::degrees(157.5f)),
			.run = gse::meters(0.06f),
		},
		domino_lane{
			.start = gse::meters(0.9f, 0.8f, 1.05f),
			.heading = bend(gse::degrees(180.f)),
			.run = gse::meters(0.31f),
		},
	};
	spawn_domino_row(s, name, lanes, gse::meters(0.1095f));

	block("Overflow Floor", gse::meters(0.08f, 0.52f, 0.83f), gse::meters(0.52f, 0.55f, 1.27f));
	block("Overflow Stand", gse::meters(0.2f, 0.f, 0.95f), gse::meters(0.4f, 0.52f, 1.15f));
	block("Overflow West", gse::meters(0.08f, 0.55f, 0.83f), gse::meters(0.1f, 0.8f, 1.27f));
	block("Overflow East", gse::meters(0.5f, 0.55f, 0.83f), gse::meters(0.52f, 0.77f, 1.27f));
	block("Overflow South", gse::meters(0.1f, 0.55f, 0.83f), gse::meters(0.5f, 0.8f, 0.85f));
	block("Weir", gse::meters(0.1f, 0.55f, 1.25f), gse::meters(0.5f, 0.74f, 1.27f));
	const gse::vec3<gse::position> pillar_pivot = gse::meters(0.42f, 0.801f, 1.f);
	const gse::angle pillar_lean = gse::degrees(-0.25f);
	const gse::vec3<gse::displacement> pillar_reach = gse::meters(0.f, 0.15f, 0.f);
	const gse::vec3<gse::position> pillar_center = pillar_pivot + gse::rotate_vector(
		gse::quat(gse::axis_z, pillar_lean),
		pillar_reach
	);
	const gse::id pillar = spawn_goldberg_body(
		s,
		name,
		{
			.part = "Pillar",
			.center = pillar_center,
			.size = gse::meters(0.14f, 0.3f, 0.26f),
			.density = gse::kilograms_per_cubic_meter(2500.f),
			.orientation = gse::quat(gse::axis_z, pillar_lean),
		}
	);
	s.build(std::format("{} Pillar Hinge", name))
		.with<gse::physics::joint_spec>({
			.entity_a = ledge_lip,
			.entity_b = pillar,
			.config = gse::physics::hinge_joint{
				.anchor_a = pillar_pivot - ledge_lip_center,
				.anchor_b = -pillar_reach,
				.axis = { 0.f, 0.f, 1.f },
				.limits = std::pair{ gse::radians(0.f), gse::radians(2.5f) },
			},
		});

	s.spawn(
		std::format("{} Flume Bed", name),
		ramp_box({
			.middle = gse::meters(0.3f, 0.6645f, 1.485f),
			.width = gse::meters(0.34f),
			.thickness = gse::meters(0.03f),
			.run = gse::meters(0.43f),
			.drop = gse::meters(-0.071f),
		})
	);
	block("Flume Stand", gse::meters(0.2f, 0.f, 1.4f), gse::meters(0.4f, 0.35f, 1.87f));
	block("Flume West", gse::meters(0.11f, 0.56f, 1.27f), gse::meters(0.15f, 0.8f, 1.87f));
	block("Flume East", gse::meters(0.45f, 0.56f, 1.27f), gse::meters(0.49f, 0.8f, 1.87f));
	s.spawn(
		std::format("{} Chute", name),
		ramp_box({
			.middle = gse::meters(0.3f, 0.5005f, 1.79f),
			.width = gse::meters(0.34f),
			.thickness = gse::meters(0.03f),
			.run = gse::meters(0.18f),
			.drop = gse::meters(-0.257f),
		})
	);
	block("Flume End", gse::meters(0.13f, 0.55f, 2.06f), gse::meters(0.47f, 0.76f, 2.09f));
	const gse::vec3<gse::position> lever_pivot = gse::meters(-0.15f, 0.61f, 1.895f);
	const gse::vec3<gse::position> lever_post_center = gse::meters(-0.15f, 0.32f, 1.895f);
	const gse::id lever_post = s.spawn(
		std::format("{} Lever Post", name),
		static_box(lever_post_center, gse::meters(0.04f, 0.23f, 0.04f))
	);
	const gse::vec3<gse::position> lever_center = gse::meters(0.615f, 0.61f, 1.895f);
	const gse::id lever = spawn_goldberg_body(
		s,
		name,
		{
			.part = "Lever",
			.center = lever_center,
			.size = gse::meters(0.87f, 0.38f, 0.03f),
			.density = gse::kilograms_per_cubic_meter(150.f),
		}
	);
	s.build(std::format("{} Lever Hinge", name))
		.with<gse::physics::joint_spec>({
			.entity_a = lever_post,
			.entity_b = lever,
			.config = gse::physics::hinge_joint{
				.anchor_a = lever_pivot - lever_post_center,
				.anchor_b = lever_pivot - lever_center,
				.axis = { 0.f, 1.f, 0.f },
				.limits = std::pair{ gse::radians(-1.2f), gse::radians(1.2f) },
			},
		});

	const goldberg_bounds perch = goldberg_perch();
	block("Perch", perch.min, perch.max);
	const gse::length ball_radius = gse::meters(0.06f);
	sphere_archetype ball = sphere(gse::meters(0.95f, 0.441f, 2.f), ball_radius);
	std::get<gse::physics::dynamic_body>(ball.motion.body).mass = gse::kilograms_per_cubic_meter(500.f) * ball_radius * ball_radius * ball_radius * (4.f / 3.f * std::numbers::pi_v<float>);
	s.spawn(std::format("{} Ball", name), std::move(ball));
	ramp("Ramp Drop", 0.95f, 2.1225f, 0.295f, 0.245f, -0.15f);

	block("Crate Deck", gse::meters(0.6f, 0.f, 2.2f), gse::meters(0.72f, 0.2f, 2.55f));
	s.spawn(
		std::format("{} Ball Run", name),
		static_box(
			gse::meters(0.89f, 0.2f, 2.375f),
			gse::meters(0.342f, 0.03f, 0.35f),
			gse::quat(gse::axis_z, gse::degrees(5.f))
		)
	);
	s.spawn(
		std::format("{} Deflector", name),
		static_box(
			gse::meters(0.95f, 0.28f, 2.42f),
			gse::meters(0.25f, 0.12f, 0.03f),
			gse::quat(gse::axis_y, gse::degrees(45.f))
		)
	);
	spawn_goldberg_body(
		s,
		name,
		{
			.part = "Crate",
			.center = gse::meters(0.603f, 0.281f, 2.39f),
			.size = gse::vec3<gse::length>(gse::meters(0.16f)),
			.density = gse::kilograms_per_cubic_meter(120.f),
		}
	);

	s.build(std::format("{} Tank", name))
		.with<gse::fluid::fluid_tank>({
			.min = gse::meters(0.0, 0.0, 0.0),
			.max = gse::meters(0.6, 1.5, 2.6),
			.spacing = goldberg_spacing(),
			.substeps = static_cast<std::uint32_t>(fluid_game_substeps),
			.iterations = static_cast<std::uint32_t>(fluid_game_iterations),
		});
	water("Reservoir Water", gse::meters(0.25, 1.25, 0.2), gse::meters(0.55, 1.43, 0.5));
	water("Overflow Water", gse::meters(0.1, 0.55, 0.85), gse::meters(0.5, 0.735, 1.25));
	water("Pool Water", gse::meters(0.0, 0.0, 2.09), gse::meters(0.6, 0.1, 2.6));
}

auto sandbox::spawn_player_pool(gse::scene& s, const player_pool_layout& layout) -> void {
	const std::string_view name = layout.name;
	const gse::length_t<double> half_width = gse::meters(1.6);
	const gse::length_t<double> pool_length = gse::meters(6.0);
	const gse::length_t<double> half_region = gse::meters(0.4);
	const gse::length width = gse::quantity_cast<gse::length>(half_width * 2.0);
	const gse::length length = gse::quantity_cast<gse::length>(pool_length);
	const gse::length thickness = gse::meters(0.4f);
	const gse::length depth = gse::meters(0.32f);
	const gse::length below = layout.ledge.value_or(gse::meters(0.02f));
	const gse::length floor_drop = below + depth;
	const gse::length base_drop = floor_drop + thickness;

	if (layout.ledge) {
		spawn_block(
			s,
			name,
			"Ledge",
			gse::vec3<gse::position>(
				-width * 0.5f - gse::meters(1.f),
				-base_drop,
				gse::meters(0.f)
			),
			gse::vec3<gse::position>(
				width * 0.5f + gse::meters(1.f),
				gse::meters(0.f),
				gse::meters(3.f)
			)
		);
		spawn_block(
			s,
			name,
			"Floor",
			gse::vec3<gse::position>(-width * 0.5f, -base_drop, -length),
			gse::vec3<gse::position>(width * 0.5f, -floor_drop, gse::meters(0.f))
		);
	}
	else {
		const gse::length run = gse::meters(1.f);
		spawn_shore_bed(
			s,
			name,
			{
				.width = width,
				.thickness = thickness,
				.run = run,
				.drop = floor_drop,
				.flat = length - run,
			}
		);
	}
	spawn_pit_walls(
		s,
		name,
		gse::vec3<gse::position>(-width * 0.5f, -base_drop, -length),
		gse::vec3<gse::position>(width * 0.5f, gse::meters(0.5f), gse::meters(0.f))
	);

	const auto wide = [](const gse::length l) {
		return gse::quantity_cast<gse::length_t<double>>(l);
	};
	const gse::length_t<double> along = layout.region_along;
	s.build(std::format("{} Basin", name))
		.with<gse::fluid::fluid_basin>({
			.liquid = gse::fluid::water(),
			.min = gse::vec3<gse::position_t<double>>(-half_width, -wide(base_drop), -pool_length),
			.max = gse::vec3<gse::position_t<double>>(
				half_width,
				gse::meters(0.5),
				gse::meters(0.0)
			),
			.cell = gse::meters(0.04),
			.level = -wide(below),
		})
		.with<gse::content_loading>(gse::fluid::loading());

	s.build(std::format("{} Region", name))
		.with<gse::fluid::fluid_tank>({
			.min = gse::vec3<gse::position_t<double>>(
				-half_region,
				-wide(floor_drop),
				along - half_region
			),
			.max = gse::vec3<gse::position_t<double>>(
				half_region,
				half_region * 2.0 - wide(floor_drop),
				along + half_region
			),
			.spacing = fluid_game_spacing(),
			.substeps = static_cast<std::uint32_t>(fluid_game_substeps),
			.iterations = static_cast<std::uint32_t>(fluid_game_iterations),
			.border = gse::fluid::region_border::exchanging,
		});
}

auto sandbox::fluid_player_splash_scene_setup(gse::scene& s) -> void {
	spawn_player_pool(
		s,
		{ .name = "FluidPlayerSplash", .region_along = gse::meters(-2.4) }
	);
}

auto sandbox::fluid_player_drop_scene_setup(gse::scene& s) -> void {
	spawn_player_pool(
		s,
		{
			.name = "FluidPlayerDrop",
			.ledge = gse::meters(0.85f),
			.region_along = gse::meters(-3.2),
		}
	);
}

auto sandbox::deep_border_pool() -> plinth_pool {
	return {
		.name = "FluidDeepBorder",
		.side = gse::meters(2.4),
		.height = gse::meters(6.5),
		.plinth = gse::meters(0.72),
		.top = gse::meters(5.76),
		.level = gse::meters(6.0),
		.cell = gse::centimeters(4.0),
		.particles = {
			.spacing = fluid_game_spacing(),
			.substeps = static_cast<std::uint32_t>(fluid_game_substeps),
			.iterations = static_cast<std::uint32_t>(fluid_game_iterations),
		},
		.border = gse::fluid::region_border::exchanging,
	};
}

auto sandbox::exchange_ceiling_pool() -> plinth_pool {
	return {
		.name = "FluidExchangeCeiling",
		.side = gse::meters(1.2),
		.height = gse::meters(23.0),
		.plinth = gse::meters(0.4),
		.top = gse::meters(18.9),
		.level = gse::meters(21.4),
		.cell = gse::centimeters(8.0),
		.particles = {
			.spacing = fluid_game_spacing(),
			.substeps = static_cast<std::uint32_t>(fluid_game_substeps),
			.iterations = static_cast<std::uint32_t>(fluid_game_iterations),
		},
		.border = gse::fluid::region_border::exchanging,
		.region_top = gse::meters(19.25),
		.spring = gse::cubic_meters(0.02) / gse::seconds(1.0),
	};
}

auto sandbox::exchange_ceiling_crate() -> fluid_crate {
	const plinth_pool pool = exchange_ceiling_pool();
	return plinth_crate(
		pool,
		{
			.density = gse::kilograms_per_cubic_meter(2000.f),
			.side = gse::meters(0.16f),
			.bottom = pool.top + gse::meters(0.08),
		}
	);
}

auto sandbox::absorb_ceiling_pool() -> plinth_pool {
	return {
		.name = "FluidAbsorbCeiling",
		.side = gse::meters(0.4),
		.height = gse::meters(0.3),
		.plinth = gse::meters(0.2),
		.top = gse::meters(0.0),
		.level = gse::meters(0.06),
		.cell = gse::centimeters(1.0),
		.particles = {},
		.region_top = gse::meters(0.15),
	};
}

auto sandbox::absorb_ceiling_crate() -> fluid_crate {
	const plinth_pool pool = absorb_ceiling_pool();
	return plinth_crate(
		pool,
		{
			.density = gse::kilograms_per_cubic_meter(2000.f),
			.side = gse::meters(0.04f),
			.bottom = pool.level + gse::meters(0.02),
		}
	);
}

auto sandbox::dry_region_pool() -> plinth_pool {
	return {
		.name = "FluidDryRegion",
		.side = gse::meters(1.6),
		.height = gse::meters(0.8),
		.plinth = gse::meters(0.4),
		.top = gse::meters(0.3),
		.level = gse::meters(0.2),
		.cell = gse::centimeters(2.0),
		.particles = {
			.spacing = fluid_game_spacing(),
			.substeps = static_cast<std::uint32_t>(fluid_game_substeps),
			.iterations = static_cast<std::uint32_t>(fluid_game_iterations),
		},
	};
}

auto sandbox::spawn_plinth_pool(gse::scene& s, const plinth_pool& pool) -> void {
	spawn_fluid_ground(s, pool.name);

	const gse::position_t<double> floor = gse::meters(0.0);
	const gse::position_t<double> near = floor + (pool.side - pool.plinth) * 0.5;
	const gse::position_t<double> far = near + pool.plinth;
	if (pool.top > gse::length_t<double>{}) {
		spawn_block(
			s,
			pool.name,
			"Plinth",
			gse::vec3<gse::position>(
				gse::quantity_cast<gse::position>(near),
				gse::quantity_cast<gse::position>(floor),
				gse::quantity_cast<gse::position>(near)
			),
			gse::vec3<gse::position>(
				gse::quantity_cast<gse::position>(far),
				gse::quantity_cast<gse::position>(floor + pool.top),
				gse::quantity_cast<gse::position>(far)
			)
		);
	}

	s.build(std::format("{} Basin", pool.name))
		.with<gse::fluid::fluid_basin>({
			.liquid = gse::fluid::water(),
			.min = gse::vec3<gse::position_t<double>>(floor, floor, floor),
			.max = gse::vec3<gse::position_t<double>>(
				floor + pool.side,
				floor + pool.height,
				floor + pool.side
			),
			.cell = pool.cell,
			.level = floor + pool.level,
		})
		.with<gse::content_loading>(gse::fluid::loading());

	s.build(std::format("{} Region", pool.name))
		.with<gse::fluid::fluid_tank>({
			.min = gse::vec3<gse::position_t<double>>(near, floor, near),
			.max = gse::vec3<gse::position_t<double>>(
				far,
				floor + pool.region_top.value_or(pool.height),
				far
			),
			.spacing = pool.particles.spacing,
			.substeps = pool.particles.substeps,
			.iterations = pool.particles.iterations,
			.border = pool.border,
		});

	if (pool.spring > gse::fluid::volume_rate{}) {
		const gse::position_t<double> corner = floor + pool.cell * 1.5;
		s.build(std::format("{} Spring", pool.name))
			.with<gse::fluid::fluid_source>({
				.liquid = gse::fluid::water(),
				.position = gse::vec3<gse::position_t<double>>(corner, floor, corner),
				.rate = pool.spring,
			});
	}
}

auto sandbox::plinth_crate(const plinth_pool& pool, const plinth_drop& drop) -> fluid_crate {
	const gse::position_t<double> floor = gse::meters(0.0);
	const gse::position middle = gse::quantity_cast<gse::position>(floor + pool.side * 0.5);
	return {
		.density = drop.density,
		.size = gse::vec3<gse::length>(drop.side, drop.side, drop.side),
		.center = gse::vec3<gse::position>(
			middle,
			gse::quantity_cast<gse::position>(floor + drop.bottom) + drop.side * 0.5f,
			middle
		),
		.immersed = drop.immersed,
	};
}

auto sandbox::deep_border_crate() -> fluid_crate {
	const plinth_pool pool = deep_border_pool();
	return plinth_crate(
		pool,
		{
			.density = gse::kilograms_per_cubic_meter(2000.f),
			.side = gse::meters(0.24f),
			.bottom = pool.level + gse::meters(0.08),
		}
	);
}

auto sandbox::dry_region_crate() -> fluid_crate {
	const plinth_pool pool = dry_region_pool();
	return plinth_crate(
		pool,
		{
			.density = gse::kilograms_per_cubic_meter(500.f),
			.side = gse::meters(0.16f),
			.bottom = pool.top + gse::meters(0.3),
			.immersed = true,
		}
	);
}

auto sandbox::fluid_deep_border_scene_setup(gse::scene& s) -> void {
	spawn_plinth_pool(s, deep_border_pool());
}

auto sandbox::fluid_exchange_ceiling_scene_setup(gse::scene& s) -> void {
	spawn_plinth_pool(s, exchange_ceiling_pool());
}

auto sandbox::fluid_absorb_ceiling_scene_setup(gse::scene& s) -> void {
	spawn_plinth_pool(s, absorb_ceiling_pool());
}

auto sandbox::fluid_dry_region_scene_setup(gse::scene& s) -> void {
	spawn_plinth_pool(s, dry_region_pool());
}
