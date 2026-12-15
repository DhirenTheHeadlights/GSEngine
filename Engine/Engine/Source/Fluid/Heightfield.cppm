export module gse.fluid:heightfield;

import std;

import gse.concurrency;
import gse.containers;
import gse.core;
import gse.ecs;
import gse.gpu;
import gse.gpu_record;
import gse.math;

import :sdf;
import :trace;

export namespace gse::fluid {
	struct fluid_basin {
		id liquid;
		vec3<position_t<double>> min;
		vec3<position_t<double>> max;
		length_t<double> cell;
		std::optional<position_t<double>> level;
		unit_discharge discharge;
		bool weathered = false;
	};

	struct heightfield_limits {
		std::uint32_t cell_budget = 262144;
		std::uint32_t line_budget = 1024;
		std::uint32_t source_slots = 8;
		std::uint32_t liquid_slots = 4;
		std::uint32_t ring_ticks = 256;
		std::uint32_t profile_ring = 8;
		std::uint32_t profile_ticks = 60;
		std::uint32_t substeps = 8;
		std::uint32_t body_slots = 4;
		std::uint32_t lift_taper = 2;
	};

	constexpr heightfield_limits heightfield = {};

	enum class edge_kind : std::uint32_t {
		wall = 0,
		inflow = 1,
		level = 2,
	};

	enum class basin_side : std::uint8_t {
		west,
		east,
		south,
		north,
	};

	struct basin_edge {
		edge_kind kind = edge_kind::wall;
		std::int32_t inflow_units = 0;
		position_t<double> level;
	};

	struct basin_source {
		std::uint32_t cell = 0;
		std::uint32_t slot = 0;
		std::int32_t units = 0;
		std::uint64_t until_tick = std::numeric_limits<std::uint64_t>::max();
	};

	struct basin_region {
		std::uint32_t i0 = 0;
		std::uint32_t i1 = 0;
		std::uint32_t k0 = 0;
		std::uint32_t k1 = 0;
	};

	struct heightfield_scene {
		fluid_basin basin;
		basin_region region;
		std::uint32_t x = 0;
		std::uint32_t z = 0;
		std::vector<position_t<double>> bed;
		std::vector<std::int32_t> depth;
		std::array<basin_edge, 4> edges;
		std::vector<basin_source> sources;
		std::vector<id> liquids;
		std::vector<id> claimed;
		std::vector<std::uint32_t> open;
		std::uint32_t water_slot = heightfield.liquid_slots;
	};

	constexpr std::uint32_t unowned_slot = heightfield.liquid_slots;

	struct basin_forcing {
		std::int32_t rain = 0;
		std::int32_t snow = 0;
		std::int32_t melt = 0;
		std::int32_t evaporation = 0;
		std::int32_t infiltration = 0;
		std::array<std::int32_t, heightfield.liquid_slots> freeze{};
	};

	auto basin_liquids(
		const fluid_basin& basin,
		std::span<const id> fed
	) -> std::vector<id>;

	auto depth_unit() -> length_t<double>;

	auto dry_depth() -> length_t<double>;

	auto heightfield_substep() -> time_t<double>;

	auto basin_cells(
		const fluid_basin& basin
	) -> std::array<std::uint32_t, 2>;

	auto rasterise_bed(
		const fluid_basin& basin,
		std::span<const static_obstacle> obstacles
	) -> std::vector<position_t<double>>;

	auto first_surface(
		const fluid_tank& open,
		std::span<const static_obstacle> obstacles,
		const vec3<position_t<double>>& from
	) -> position_t<double>;

	auto sky_reach() -> length_t<double>;

	struct sky_map {
		position_t<double> min_x;
		position_t<double> min_z;
		length_t<double> cell;
		std::uint32_t x = 0;
		std::uint32_t z = 0;
		std::vector<position_t<double>> top;
	};

	auto sky_region(
		const vec3<position_t<double>>& center,
		length_t<double> span
	) -> fluid_tank;

	auto bake_sky(
		const vec3<position_t<double>>& center,
		length_t<double> span,
		length_t<double> cell,
		std::span<const static_obstacle> obstacles
	) -> sky_map;

	auto sky_open(
		const fluid_basin& basin,
		std::span<const static_obstacle> obstacles,
		std::span<const position_t<double>> bed
	) -> std::vector<std::uint32_t>;

	auto side_of(
		const fluid_basin& basin,
		const vec3<position_t<double>>& point
	) -> std::optional<basin_side>;

	auto inside_basin(
		const fluid_basin& basin,
		const vec3<position_t<double>>& point
	) -> bool;

	auto depth_units(
		length_t<double> depth
	) -> std::int32_t;

	auto surface_ceiling(
		const fluid_basin& basin
	) -> length_t<double>;

	auto still_depths(
		const fluid_basin& basin,
		std::span<const position_t<double>> bed
	) -> std::vector<std::int32_t>;

	auto held_volume(
		const heightfield_scene& scene,
		std::int64_t units
	) -> volume_t<double>;

	struct basin_plan {
		vec2<length> size;
		vec2d axis = vec2d(1.0, 0.0);
	};

	struct basin_cover {
		basin_region cells;
		std::array<float, 2> x{};
		std::array<float, 2> z{};
		std::array<float, 2> center{};
		std::array<float, 2> axis{};
		std::array<float, 2> half{};
		float taper = 0.f;
		bool inside = false;
	};

	struct basin_footprint {
		id owner;
		basin_cover cover;
		length_t<double> lift;
	};

	struct body_sample {
		id owner;
		std::uint64_t tick = 0;
		std::uint32_t slot = unowned_slot;
		position_t<double> surface;
		length_t<double> depth;
		velocity_t<double> flow_x;
		velocity_t<double> flow_z;
		volume_t<double> lifted;
	};

	auto footprint_of(
		const fluid_basin& basin,
		const vec3<position_t<double>>& center,
		const basin_plan& plan
	) -> std::optional<basin_cover>;

	struct [[= shaders::shader_struct]] heightfield_body {
		std::uint32_t i0;
		std::uint32_t i1;
		std::uint32_t k0;
		std::uint32_t k1;
		float x0;
		float x1;
		float z0;
		float z1;
		float center_x;
		float center_z;
		float axis_x;
		float axis_z;
		float half_x;
		float half_z;
		float taper;
		length_t<float, meters> lift;
	};

	struct [[= shaders::shader_struct]] heightfield_probe {
		std::uint32_t tick;
		std::uint32_t slot;
		length_t<float, meters> surface;
		length_t<float, meters> depth;
		velocity_t<float, meters_per_second> flow_x;
		velocity_t<float, meters_per_second> flow_z;
		volume_t<float, cubic_meters> lifted;
	};

	auto probe_row_base(
		std::uint64_t tick
	) -> std::uint32_t;

	struct heightfield_step_stage {};

	struct heightfield_exchange_view {
		const gpu::buffer& depth;
		const gpu::buffer& discharge;
		const gpu::buffer& bed;
		const gpu::buffer& slots;
		const gpu::buffer& gate;
		const gpu::buffer& bodies;
		const gpu::buffer& probes;
		const gpu::buffer& lift;
		const gpu::buffer& lifted;
		std::uint32_t body_count = 0;
	};

	struct heightfield_render_view {
		gpu::bindless_slot depth;
		gpu::bindless_slot discharge;
		gpu::bindless_slot bed;
		gpu::bindless_slot slots;
		gpu::bindless_slot ice;
		gpu::bindless_slot snow;
		gpu::bindless_slot open;
		gpu::bindless_slot gate;
		gpu::bindless_slot lift;
		std::uint32_t body_count = 0;
	};

	class heightfield_solver {
	public:
		auto seed(
			shared_view<gpu::context::data> gpu_s,
			const heightfield_scene& scene
		) -> void;

		auto seeded() const -> bool;

		auto place(
			std::uint64_t first_tick,
			std::uint32_t ticks,
			std::span<const basin_footprint> footprints
		) -> void;

		auto force(
			std::span<const basin_forcing> forcing
		) -> void;

		auto step(
			channel_write<gpu::render_pass_request> pass_out,
			std::uint64_t first_tick,
			std::uint32_t ticks
		) -> async::task<>;

		auto program() const -> const gpu::shader_program&;

		auto begin(
			gpu::recording_context& rec
		) -> void;

		auto record_tick(
			gpu::recording_context& rec,
			std::uint64_t tick,
			std::uint32_t index
		) -> void;

		auto finish(
			gpu::recording_context& rec
		) -> void;

		auto exchange_view() const -> heightfield_exchange_view;

		auto render_view() const -> heightfield_render_view;

		auto collect(
			std::vector<heightfield_row>& rows,
			std::vector<profile_row>& profiles
		) -> void;

		auto sampled(
			std::vector<body_sample>& samples,
			std::uint64_t seen
		) const -> void;

	private:
		struct programs {
			gpu::shader_program flux;
			gpu::shader_program update;
			gpu::shader_program claim;
			gpu::shader_program clear;
			gpu::shader_program reduce;
			gpu::shader_program profile;
			gpu::shader_program probe;
			gpu::shader_program weather;
			gpu::shader_program lift;
			gpu::shader_program lifted;
		};

		struct buffers {
			gpu::buffer depth;
			gpu::buffer discharge;
			gpu::buffer bed;
			gpu::buffer slots;
			gpu::buffer next_slots;
			gpu::buffer faces_x;
			gpu::buffer faces_z;
			gpu::buffer sources;
			gpu::buffer stats;
			gpu::buffer profile;
			gpu::buffer gate;
			gpu::buffer probes;
			gpu::buffer ice;
			gpu::buffer snow;
			gpu::buffer open;
			gpu::buffer lift;
			gpu::buffer lifted;
		};

		struct seed_upload {
			gpu::buffer depth;
			gpu::buffer discharge;
			gpu::buffer bed;
			gpu::buffer slots;
			gpu::buffer sources;
			gpu::buffer open;
		};

		struct step_marks {
			id begin;
			id lift;
			id clear;
			id weather;
			id substeps;
			id reduce;
			id probe;
			id profile;
			id finish;
		};

		struct live {
			programs shaders;
			buffers storage;
			step_marks marks;
			std::optional<seed_upload> upload;
			gpu::readback_channel readback;
			gpu::readback_channel profile_readback;
			gpu::readback_channel probe_readback;
			gpu::upload_channel body_upload;
			std::uint32_t body_count = 0;
			std::vector<std::array<id, heightfield.body_slots>> probe_owners;
			fluid_basin basin;
			std::uint32_t x = 0;
			std::uint32_t z = 0;
			std::array<basin_edge, 4> edges;
			std::vector<basin_source> sources;
			std::vector<id> liquids;
			basin_region region;
			std::uint32_t water_slot = unowned_slot;
			std::uint32_t open_cells = 0;
			std::vector<basin_forcing> forcing;
			bool profiled = false;
			std::uint64_t generation = 0;
			std::uint64_t profile_generation = 0;
			std::uint64_t probe_generation = 0;
		};

		std::optional<live> m_live;
		std::uint64_t m_collected_tick = 0;
		std::uint64_t m_profiled_tick = 0;
		std::array<std::int64_t, heightfield.liquid_slots> m_inflow{};
		std::array<std::int64_t, heightfield.liquid_slots> m_outflow{};
		std::array<std::int64_t, heightfield.liquid_slots> m_precipitated{};
		std::array<std::int64_t, heightfield.liquid_slots> m_snowfall{};
		std::array<std::int64_t, heightfield.liquid_slots> m_evaporated{};
		std::array<std::int64_t, heightfield.liquid_slots> m_infiltrated{};
		std::array<std::int64_t, heightfield.liquid_slots> m_refused{};
		std::array<std::int64_t, heightfield.liquid_slots> m_overflowed{};
	};
}
