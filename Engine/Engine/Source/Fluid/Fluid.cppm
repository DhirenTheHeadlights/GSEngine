export module gse.fluid;

import gse.assets;
import gse.concurrency;
import gse.containers;
import gse.core;
import gse.ecs;
import gse.gpu;
import gse.gpu_record;
import gse.math;
import gse.meta;
import gse.physics;
import gse.surface_weather;
import gse.time;
import std;

export import :exchange;
export import :heightfield;
export import :immersion;
export import :liquid;
export import :pbf;
export import :sdf;
export import :trace;

export namespace gse::fluid {
	using asset_types = type_pack<liquid>;
	using volume_rate = quotient_t<volume_t<double>, time_t<double>>;
	using body_request_write = channel_write<physics::set_request<^^physics::motion_component::body>, physics::set_request<^^physics::motion_component::current_velocity>, physics::set_request<^^physics::motion_component::angular_velocity>>;

	auto water() -> id;

	auto loading() -> content_loading;

	struct fluid_source {
		id liquid;
		vec3<position_t<double>> position;
		volume_rate rate;
		std::optional<time_t<double>> lifetime;
	};

	struct fluid_drain {
		vec3<position_t<double>> position;
		length_t<double> radius;
		volume_rate capacity;
		std::optional<position_t<double>> level;
	};

	struct fluid_release_request {};

	struct fluid_poison_request {
		std::uint32_t particles = 0;
	};

	struct liquid_book {
		id liquid;
		volume_t<double> held;
		volume_t<double> emitted;
		volume_t<double> drained;
		volume_t<double> precipitated;
		volume_t<double> evaporated;
		volume_t<double> infiltrated;
		volume_t<double> refused;
		volume_t<double> overflowed;
	};

	struct owned_body {
		id owner;
		std::uint32_t slot = 0;
		vec3<length> half_extents;
		physics::dynamic_body body;
		bool immersed = false;
		std::uint64_t adopted = 0;
	};

	struct admitted_body {
		id owner;
		std::uint64_t tick = 0;
	};

	struct handed_body {
		id owner;
		physics::dynamic_body body;
		vec3<position> center;
		quat orientation;
		vec3<velocity> linear_velocity;
		std::uint64_t tick = 0;
	};

	struct immersed_draft {
		id owner;
		std::uint64_t tick = 0;
		position bottom;
	};

	struct source_age {
		id owner;
		time_t<double> elapsed;
	};

	struct forcing_carry {
		double rain = 0.0;
		double snow = 0.0;
		double melt = 0.0;
		double evaporation = 0.0;
		double infiltration = 0.0;
		std::array<double, heightfield.liquid_slots> freeze{};
	};

	struct basin_weather {
		std::optional<surface_weather::published> latest;
		forcing_carry carry;
		std::vector<basin_forcing> pending;
		std::int64_t reported_evaporated = 0;
		std::int64_t reported_infiltrated = 0;
		std::int64_t reported_outflow = 0;
		std::int64_t reported_refused = 0;
		std::int64_t reported_overflowed = 0;
	};

	struct allocation_tally {
		std::uint64_t update = 0;
		std::uint64_t frame = 0;
		std::uint64_t record = 0;
		std::uint64_t traced = 0;
	};

	struct basin_render_view {
		heightfield_render_view buffers;
		vec3<position_t<double>> min;
		length_t<double> ceiling;
		length_t<double> cell;
		std::uint32_t x = 0;
		std::uint32_t z = 0;
		basin_region region;
		std::array<id, heightfield.liquid_slots> liquids{};
		std::uint32_t liquid_count = 0;
	};

	struct particle_render_view {
		pbf_render_view buffers;
		vec3<position_t<double>> min;
		vec3<position_t<double>> max;
		length_t<double> spacing;
		std::array<id, pbf.liquid_slots> liquids{};
		std::uint32_t liquid_count = 0;
	};

	struct immersed_shape {
		position bottom;
		length height;
		basin_plan plan;
	};

	auto immersed_shape_of(
		const physics::collision_shape& shape,
		const quat& orientation,
		position center,
		length width
	) -> std::optional<immersed_shape>;

	struct basin_bake {
		std::vector<position_t<double>> bed;
		std::vector<std::int32_t> depth;
		std::vector<std::uint32_t> open;
	};

	struct [[
		= system_state<"Fluid">{},
		= requires_setting<^^launch::data::simulate_world, true>{},
		= settings::category<"Fluid">{}
	]]
	data {
		[[
			= settings::describe<"Particle fluid solver fidelity: reference=32 substeps and 8 density iterations per tick, balanced=16 and 4, fast=8 and 2. Read when a fluid scene is seeded.">{}
		]]
		fluid_quality quality = fluid_quality::reference;
		time_t<double> elapsed;
		std::vector<liquid_book> books;
		std::vector<source_age> ages;
		std::optional<trace_sink> sink;
		std::optional<pbf_scene> scene;
		task::pending<pbf_scene> scene_baking;
		task::pending<basin_bake> basin_baking;
		task::pending<std::shared_ptr<const sky_map>> sky_baking;
		std::uint64_t ticks = 0;
		std::uint32_t pending_ticks = 0;
		bool released = false;
		std::uint32_t poisoned = 0;
		[[= shared]] std::optional<std::uint64_t> released_ticks;
		std::vector<moving_body> bodies;
		std::vector<moving_body> gathered;
		std::vector<moving_body> body_ends;
		std::vector<moving_body> next_ends;
		std::vector<owned_body> owned;
		std::vector<admitted_body> admitted;
		std::vector<handed_body> handed;
		std::vector<body_row> landed;
		std::uint64_t coupled_tick = 0;
		pbf_solver solver;
		std::optional<heightfield_scene> basin;
		heightfield_solver basin_solver;
		std::uint32_t basin_pending = 0;
		std::uint64_t basin_ticks = 0;
		[[= shared]] std::uint64_t basin_clock = 0;
		[[= shared]] std::shared_ptr<const sky_map> sky;
		std::array<std::int64_t, heightfield.liquid_slots> basin_inflow{};
		std::array<std::int64_t, heightfield.liquid_slots> basin_outflow{};
		std::array<std::int64_t, heightfield.liquid_slots> basin_precipitated{};
		std::array<std::int64_t, heightfield.liquid_slots> basin_evaporated{};
		std::array<std::int64_t, heightfield.liquid_slots> basin_infiltrated{};
		std::array<std::int64_t, heightfield.liquid_slots> basin_refused{};
		std::array<std::int64_t, heightfield.liquid_slots> basin_overflowed{};
		std::array<std::int64_t, heightfield.liquid_slots> exchange_overflowed{};
		std::optional<heightfield_row> basin_water;
		basin_weather weather;
		std::vector<heightfield_row> basin_rows;
		std::vector<profile_row> basin_profiles;
		exchange_solver exchanger;
		std::vector<exchange_row> exchange_rows;
		std::vector<border_row> border_rows;
		std::optional<std::uint64_t> last_body_tick;
		bool exchange_absorbed = false;
		std::uint64_t absorbed_seen = 0;
		std::uint64_t late_rows = 0;
		neighbour_tally neighbours;
		neighbour_tally neighbours_total;
		std::vector<id> settled;
		std::vector<basin_footprint> footprints;
		std::vector<immersed_draft> drafts;
		std::vector<body_sample> samples;
		std::optional<clock> liquid_wait;
		std::vector<id> reported_liquids;
		bool reported_unheld = false;
		allocation_tally allocations;
		[[= shared]] std::optional<basin_render_view> basin_view;
		[[= shared]] std::optional<particle_render_view> particle_view;
		[[= shared]] bool particles_live = false;
	};

	[[= system_run<>{}]]
	auto run(
		context& ctx,
		data& d,
		shared_view<asset::data> assets_s,
		channel_read<trace_sink_request, trace_span_request, fluid_release_request, fluid_poison_request, surface_weather::published, precipitation_row> requests_in,
		channel_write<surface_weather::water_report> report_out,
		channel_write<physics::set_request<^^physics::motion_component::body>,
		physics::set_request<^^physics::motion_component::current_velocity>,
		physics::set_request<^^physics::motion_component::angular_velocity>> physics_out,
		channel_write<physics::impulse_request> impulse_out,
		write<physics::kinematic_target_component> targets,
		write<immersion> immersions,
		read<fluid_source> sources,
		read<fluid_drain> drains,
		read<fluid_tank> tanks,
		read<fluid_block> blocks,
		read<fluid_basin> basins,
		read<immersed_body> immersed,
		read<fluid_passthrough> passthrough,
		read<fluid_coupled> coupled,
		read<physics::collision_component> colliders,
		read<physics::motion_component> motions,
		read<physics::transform_component> transforms,
		read<physics::motor_component> motors,
		read<content_loading> holds
	) -> async::task<>;

	[[= system_frame{}]]
	auto frame(
		std::optional<shared_view<gpu::context::data>> gpu_s,
		shared_view<physics::data> physics_s,
		data& d,
		channel_write<gpu::render_pass_request> pass_out
	) -> async::task<>;

	[[= system_shutdown{}]]
	auto shutdown(
		data& d
	) -> void;
}

namespace gse::fluid {
	constexpr std::uint64_t readback_ticks = gpu::max_frames_in_flight;
	constexpr time liquid_wait_warning = seconds(30.f);

	struct allocation_mark {
		std::uint64_t counted = 0;
		std::uint64_t traced = 0;
	};

	auto mark_allocations(
		const data& d
	) -> allocation_mark;

	auto allocations_since(
		const data& d,
		const allocation_mark& mark
	) -> std::uint64_t;

	template <typename F>
	auto append_traced(
		data& d,
		F&& append
	) -> void;

	auto trace_decision(
		data& d,
		const decision_row& row
	) -> void;

	auto newest_exchange_tick(
		const data& d
	) -> std::uint64_t;

	auto seen_tick(
		const data& d
	) -> std::uint64_t;

	auto exchange_at(
		const data& d,
		std::uint64_t seen
	) -> const exchange_row*;

	auto landed_row(
		const data& d,
		id owner,
		std::uint64_t from,
		std::uint64_t seen
	) -> const body_row*;

	auto note_absorbed(
		data& d,
		std::uint64_t seen
	) -> void;

	auto book_of(
		data& d,
		id liquid
	) -> liquid_book&;

	auto emit_sources(
		data& d,
		const read<fluid_source>& sources,
		time_t<double> step
	) -> void;

	auto apply_weather(
		data& d,
		const surface_weather::published& weather,
		time_t<double> step
	) -> surface_weather::water_report;

	auto apply_drains(
		data& d,
		const read<fluid_drain>& drains,
		time_t<double> step
	) -> void;

	auto start_scene_bake(
		data& d,
		shared_view<asset::data> assets_s,
		const read<fluid_tank>& tanks,
		const read<fluid_block>& blocks,
		const read<fluid_basin>& basins,
		const read<fluid_source>& sources,
		const read<physics::collision_component>& colliders,
		const read<physics::motion_component>& motions,
		const read<physics::transform_component>& transforms
	) -> void;

	auto seed_scene(
		data& d,
		pbf_scene scene,
		const read<fluid_block>& blocks
	) -> pbf_scene;

	auto start_basin_bake(
		data& d,
		shared_view<asset::data> assets_s,
		const read<fluid_basin>& basins,
		const read<fluid_source>& sources,
		const read<physics::collision_component>& colliders,
		const read<physics::motion_component>& motions,
		const read<physics::transform_component>& transforms
	) -> void;

	auto basin_liquids_loaded(
		shared_view<asset::data> assets_s,
		const read<fluid_basin>& basins,
		const read<fluid_source>& sources
	) -> bool;

	auto needs_scene_bake(
		const read<fluid_tank>& tanks,
		const read<fluid_block>& blocks,
		const read<fluid_basin>& basins
	) -> bool;

	auto needs_basin_bake(
		const read<fluid_basin>& basins
	) -> bool;

	auto weathered_basin(
		const read<fluid_basin>& basins
	) -> const fluid_basin*;

	auto content_landed(
		const data& d,
		const read<fluid_tank>& tanks,
		const read<fluid_block>& blocks,
		const read<fluid_basin>& basins
	) -> bool;

	auto release_holds(
		context& ctx,
		const read<content_loading>& holds
	) -> void;

	auto note_unheld_content(
		data& d,
		const read<content_loading>& holds
	) -> void;

	auto note_unloaded_liquids(
		data& d,
		shared_view<asset::data> assets_s,
		const read<fluid_block>& blocks,
		const read<fluid_basin>& basins,
		const read<fluid_source>& sources
	) -> void;

	auto sky_center(
		const read<fluid_basin>& basins,
		const std::optional<surface_weather::published>& latest
	) -> std::optional<vec3<position_t<double>>>;

	auto start_sky_bake(
		data& d,
		const vec3<position_t<double>>& center,
		const read<physics::collision_component>& colliders,
		const read<physics::motion_component>& motions,
		const read<physics::transform_component>& transforms
	) -> void;

	auto build_basin(
		data& d,
		const read<fluid_basin>& basins,
		const read<fluid_tank>& tanks,
		const read<fluid_source>& sources,
		const read<fluid_drain>& drains,
		basin_bake baked
	) -> heightfield_scene;

	auto held_liquids(
		const fluid_basin& basin,
		const read<fluid_source>& sources
	) -> std::vector<id>;

	auto weathered(
		const data& d
	) -> bool;

	auto freeze_rate(
		const liquid_mechanics& mechanics,
		temperature_t<double> air
	) -> velocity_t<double>;

	auto force_basin(
		data& d,
		shared_view<asset::data> assets_s,
		std::uint32_t ticks
	) -> void;

	auto report_basin(
		data& d,
		time_t<double> step
	) -> surface_weather::water_report;

	auto claimed(
		const data& d,
		id owner
	) -> bool;

	auto fed_liquids(
		const fluid_basin& basin,
		const read<fluid_source>& sources
	) -> std::vector<id>;

	auto book_basin(
		data& d,
		std::span<const heightfield_row> rows
	) -> void;

	auto book_exchange(
		data& d,
		std::span<const exchange_row> rows
	) -> void;

	auto book_overflow(
		data& d,
		std::size_t slot,
		std::int64_t units
	) -> void;

	auto static_obstacles(
		const fluid_tank& tank,
		const read<physics::collision_component>& colliders,
		const read<physics::motion_component>& motions,
		const read<physics::transform_component>& transforms
	) -> std::vector<static_obstacle>;

	auto moving_bodies(
		const fluid_tank& tank,
		const read<physics::collision_component>& colliders,
		const read<physics::motion_component>& motions,
		const read<physics::transform_component>& transforms,
		const read<immersed_body>& immersed,
		const read<fluid_passthrough>& passthrough,
		const read<fluid_coupled>& coupled,
		std::vector<moving_body>& found
	) -> void;

	auto push_coupled(
		data& d,
		const read<fluid_coupled>& coupled,
		const channel_write<physics::impulse_request>& impulse_out
	) -> void;

	auto free_slot(
		const data& d,
		std::span<const moving_body> taken
	) -> std::uint32_t;

	auto release_owned(
		data& d,
		const fluid_tank& tank,
		const body_request_write& physics_out,
		write<physics::kinematic_target_component>& targets,
		bool settled,
		std::uint64_t seen
	) -> void;

	auto immerse(
		data& d,
		shared_view<asset::data> assets_s,
		const channel_write<physics::impulse_request>& impulse_out,
		write<immersion>& immersions,
		const read<immersed_body>& immersed,
		const read<physics::collision_component>& colliders,
		const read<physics::motion_component>& motions,
		const read<physics::transform_component>& transforms,
		const read<physics::motor_component>& motors,
		std::uint64_t tick,
		std::uint32_t ticks
	) -> void;

	auto sample_bodies(
		data& d,
		std::uint64_t seen
	) -> void;

	auto collect_particles(
		data& d,
		trace_sink& sink
	) -> void;

	auto exchanges(
		const heightfield_scene& basin
	) -> bool;

	auto coupled(
		const data& d
	) -> bool;

	auto region_idle_after(
		const data& d,
		std::uint64_t tick,
		std::uint64_t seen
	) -> bool;

	auto particles_idle(
		const data& d,
		std::uint64_t seen
	) -> bool;

	auto particles_live(
		const data& d,
		std::uint64_t seen
	) -> bool;

	auto step_coupled(
		data& d,
		channel_write<gpu::render_pass_request> pass_out,
		std::uint32_t ticks,
		bool record,
		std::uint64_t seen
	) -> async::task<>;

	struct tracked_body {
		moving_body start;
		moving_body end;
	};

	auto track_body(
		const moving_body& body,
		std::span<const moving_body> ends,
		time span
	) -> tracked_body;

	auto publish_views(
		data& d
	) -> void;

	auto place_basin(
		data& d,
		std::uint32_t ticks
	) -> void;

	auto near_tank(
		const fluid_tank& tank,
		const vec3<position_t<double>>& center,
		length_t<double> reach
	) -> bool;
}
