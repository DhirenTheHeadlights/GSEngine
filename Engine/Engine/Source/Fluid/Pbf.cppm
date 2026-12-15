export module gse.fluid:pbf;

import gse.concurrency;
import gse.containers;
import gse.core;
import gse.ecs;
import gse.gpu;
import gse.gpu_record;
import gse.math;
import std;

import :sdf;
import :trace;

export namespace gse::fluid {
	struct fluid_block {
		id liquid;
		vec3<position_t<double>> min;
		vec3<position_t<double>> max;
	};

	struct pbf_liquid_slot {
		id liquid;
		density_t<double> rest_density;
		dynamic_viscosity_t<double> viscosity;
	};

	struct pbf_scene {
		fluid_tank tank;
		boundary_field boundary;
		std::vector<pbf_liquid_slot> liquids;
		std::vector<vec4f> positions;
		std::vector<std::uint32_t> slots;
		bool exchange = false;
	};

	struct pbf_limits {
		std::uint32_t particle_budget = 131072;
		std::uint32_t cell_budget = 524288;
		std::uint32_t liquid_slots = 4;
		std::uint32_t body_slots = 8;
		std::uint32_t ring_ticks = 256;
	};

	constexpr pbf_limits pbf = {};

	enum class fluid_quality : int {
		reference = 0,
		balanced = 1,
		fast = 2,
	};

	struct pbf_steps {
		std::uint32_t substeps = 32;
		std::uint32_t iterations = 8;
	};

	auto steps_of(
		fluid_quality quality
	) -> pbf_steps;

	auto smoothing_radius(
		length_t<double> spacing
	) -> length_t<double>;

	auto boundary_cell(
		length_t<double> spacing
	) -> length_t<double>;

	auto particle_volume(
		length_t<double> spacing
	) -> volume_t<double>;

	auto boundary_calibration() -> double;

	auto substep(
		const pbf_steps& steps
	) -> time_t<double>;

	auto viscosity_smoothing(
		dynamic_viscosity_t<double> viscosity,
		density_t<double> rest_density,
		length_t<double> spacing,
		const pbf_steps& steps
	) -> double;

	auto stable_viscosity(
		density_t<double> rest_density
	) -> dynamic_viscosity_t<double>;

	auto seed_lattice(
		pbf_scene& scene,
		const fluid_block& block,
		std::uint32_t slot
	) -> std::uint32_t;

	struct [[= shaders::shader_struct]] pbf_liquid {
		density_t<float> rest_density;
		mass_t<float> particle_mass;
		float viscosity_smoothing;
	};

	struct [[= shaders::shader_struct]] pbf_stats_row {
		std::uint32_t tick;
		std::uint32_t particles;
		std::uint32_t interior;
		std::uint32_t density_sum;
		std::uint32_t density_max;
		std::uint32_t escaped;
		std::uint32_t front;
		std::uint32_t top_max;
		std::uint32_t top_min;
		std::uint32_t wall_top_max;
		std::uint32_t wall_top_min;
		std::uint32_t penetration;
		std::uint32_t free_level_sum;
		std::uint32_t free_columns;
		std::uint32_t free_top_max;
		std::uint32_t free_top_min;
		std::uint32_t foreign_close;
		std::uint32_t foreign_gap;
		std::uint32_t foreign_x_min;
		std::uint32_t foreign_x_max;
		std::uint32_t builds;
		std::uint32_t overflowed;
		std::uint32_t listed_peak;
		std::uint32_t drift_peak;
		std::uint32_t body_penetration;
		std::uint32_t body_penetration_floor;
		std::uint32_t body_penetration_side;
		std::uint32_t body_penetration_lid;
		std::uint32_t body_penetration_clear;
		std::uint32_t leaving;
		std::uint32_t wall_held;
		std::uint32_t lid_held;
	};

	enum class body_role : std::uint32_t {
		empty = 0,
		prescribed = 1,
		owned = 2,
	};

	enum class body_shape : std::uint32_t {
		box = 0,
		capsule = 1,
	};

	struct moving_body {
		id owner;
		std::uint32_t slot = 0;
		body_role role = body_role::prescribed;
		bool adopt = true;
		bool immersed = false;
		vec3<position> center;
		quat orientation;
		vec3<length> half_extents;
		std::optional<length> capsule_radius;
		vec3<velocity> linear_velocity;
		vec3<angular_velocity> spin;
		mass mass;
		vec3<inverse_inertia> inverse_inertia;
		bool affected_by_gravity = true;
	};

	struct [[= shaders::shader_struct]] pbf_body_state {
		std::uint32_t role;
		std::uint32_t gravity;
		std::uint32_t immersed;
		vec3<position> center;
		quat orientation;
		vec3<position> previous_center;
		quat previous_orientation;
		vec3<length> half_extents;
		vec3<velocity> linear_velocity;
		vec3<angular_velocity> spin;
		mass mass;
		vec3<inverse_inertia> inverse_inertia;
		vec3<impulse> linear_impulse;
		vec3<angular_impulse> angular_impulse;
		std::uint32_t shape;
		length radius;
	};

	struct pbf_grid {
		std::uint32_t x = 0;
		std::uint32_t y = 0;
		std::uint32_t z = 0;
	};

	struct pbf_step_stage {};

	struct pbf_tick_work {
		bool solve = true;
		bool stats = false;
	};

	struct pbf_exchange_view {
		const gpu::buffer& positions;
		const gpu::buffer& velocities;
		const gpu::buffer& liquid_slots;
		const gpu::buffer& control;
		const gpu::buffer& body_state;
		std::uint32_t body_count = 0;
	};

	struct pbf_render_view {
		gpu::bindless_slot positions;
		gpu::bindless_slot velocities;
		gpu::bindless_slot liquid_slots;
		gpu::bindless_slot control;
	};

	struct [[= shaders::shader_constant_block]] fluid_control_words {
		std::uint32_t fluid_control_groups = 0;
		std::uint32_t fluid_control_groups_y = 1;
		std::uint32_t fluid_control_groups_z = 2;
		std::uint32_t fluid_control_count = 3;
		std::uint32_t fluid_control_peak = 4;
		std::uint32_t fluid_control_state = 5;
		std::uint32_t fluid_control_quiet = 6;
		std::uint32_t fluid_control_pending = 7;
		std::uint32_t fluid_control_speed_sum = 10;
		std::uint32_t fluid_control_pool = 12;
		std::uint32_t fluid_control_size = 16;
	};

	constexpr fluid_control_words control_words{};

	constexpr std::size_t control_bytes = control_words.fluid_control_size * sizeof(std::uint32_t);
	constexpr std::size_t control_groups_offset = control_words.fluid_control_groups * sizeof(std::uint32_t);

	class pbf_solver {
	public:
		auto seed(
			shared_view<gpu::context::data> gpu_s,
			const pbf_scene& scene,
			fluid_quality quality,
			float friction
		) -> void;

		auto seeded() const -> bool;

		auto step(
			channel_write<gpu::render_pass_request> pass_out,
			std::uint64_t first_tick,
			std::uint32_t ticks,
			bool record,
			std::span<const moving_body> bodies
		) -> async::task<>;

		auto prepare(
			std::uint64_t first_tick,
			std::uint32_t ticks,
			std::span<const moving_body> bodies
		) -> void;

		auto begin(
			gpu::recording_context& rec
		) -> void;

		auto record_tick(
			gpu::recording_context& rec,
			std::uint64_t tick,
			std::uint32_t offset,
			pbf_tick_work work
		) -> void;

		auto finish(
			gpu::recording_context& rec,
			bool record
		) -> void;

		auto exchange_view() const -> pbf_exchange_view;

		auto render_view() const -> pbf_render_view;

		auto collect(
			std::vector<particle_row>& rows,
			std::optional<std::uint64_t> span
		) -> neighbour_tally;

		auto collect_bodies(
			std::vector<body_row>& rows
		) -> void;

	private:
		struct programs {
			gpu::shader_program predict;
			gpu::shader_program scan;
			gpu::shader_program scan_blocks;
			gpu::shader_program offset;
			gpu::shader_program scatter;
			gpu::shader_program sort;
			gpu::shader_program gather;
			gpu::shader_program neighbours;
			gpu::shader_program lambda;
			gpu::shader_program delta;
			gpu::shader_program apply;
			gpu::shader_program velocity;
			gpu::shader_program viscosity;
			gpu::shader_program stats_clear;
			gpu::shader_program stats;
			gpu::shader_program stats_columns;
			gpu::shader_program body_predict;
			gpu::shader_program body_solve;
			gpu::shader_program body_pairs;
			gpu::shader_program body_commit;
			gpu::shader_program speed;
			gpu::shader_program body_speed;
		};

		struct buffers {
			gpu::buffer positions;
			gpu::buffer predicted;
			gpu::buffer velocities;
			gpu::buffer sorted_predicted;
			gpu::buffer sorted_velocities;
			gpu::buffer deltas;
			gpu::buffer liquid_slots;
			gpu::buffer lambdas;
			gpu::buffer cell_of;
			gpu::buffer cell_counts;
			gpu::buffer cell_offsets;
			gpu::buffer cell_particles;
			gpu::buffer column_tops;
			gpu::buffer stats;
			gpu::buffer liquids;
			gpu::buffer boundary_distance;
			gpu::buffer boundary_fraction;
			gpu::buffer body_deltas;
			gpu::buffer body_push;
			gpu::buffer body_loads;
			gpu::buffer body_state;
			gpu::buffer control;
			gpu::buffer fraction_gradients;
			gpu::buffer block_sums;
			gpu::buffer neighbours;
			gpu::buffer listed;
			gpu::buffer listing;
		};

		struct seed_upload {
			gpu::buffer positions;
			gpu::buffer liquid_slots;
			gpu::buffer liquids;
			gpu::buffer boundary_distance;
			gpu::buffer boundary_fraction;
			gpu::buffer control;
		};

		struct step_marks {
			id listing;
			id solve;
			id speed;
			id stats;
			id finish;
		};

		struct live {
			programs shaders;
			buffers storage;
			step_marks marks;
			std::optional<seed_upload> upload;
			gpu::readback_channel readback;
			gpu::upload_channel body_upload;
			gpu::readback_channel load_readback;
			std::vector<std::array<id, pbf.body_slots>> load_owners;
			fluid_tank tank;
			std::vector<pbf_liquid_slot> liquids;
			pbf_grid grid;
			boundary_grid field;
			length_t<double> field_cell;
			pbf_steps steps;
			bool exchange = false;
			float friction = 0.f;
			std::uint32_t body_count = 0;
			const gpu::buffer* body_target = nullptr;
			std::uint64_t generation = 0;
			std::uint64_t load_generation = 0;
		};

		std::optional<live> m_live;
		std::optional<std::uint64_t> m_collected_tick;
		std::uint64_t m_loaded_tick = 0;
		bool m_bodies_present = false;
	};
}
