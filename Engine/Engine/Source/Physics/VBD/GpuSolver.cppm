export module gse.physics:vbd_gpu_solver;

import gse.assert;
import gse.assets;
import gse.concurrency;
import gse.containers;
import gse.core;
import gse.diag;
import gse.ecs;
import gse.gpu;
import gse.gpu_record;
import gse.os;
import gse.time;
import std;

import :vbd_constraints;
import :vbd_solver;

export namespace gse::vbd {
	struct [[= shaders::shader_struct]] dispatch_args {
		std::uint32_t x;
		std::uint32_t y;
		std::uint32_t z;
	};

	using shader_types = type_pack<
		vbd_limits,
		muscle_curves,
		joint_type,
		vbd_capacities,
		solver_config,
		body_state,
		contact_constraint,
		velocity_motor_constraint,
		joint_constraint,
		joint_drive_input,
		muscle_constraint,
		muscle_path_point,
		impulse_constraint,
		frozen_jacobian,
		dispatch_args,
		body_collision_filter
	>;

	struct vbd_solve_chain {};

	struct vbd_apply_body_inputs_stage {};
	struct vbd_external_body_inputs_stage {};
	struct vbd_apply_joint_inputs_stage {};
	struct vbd_apply_joint_drive_inputs_stage {};
	struct vbd_external_force_stage {};
	struct vbd_render_mirror_stage {};
	struct vbd_clear_state_buffers_stage {};
	struct vbd_collision_reset_stage {};
	struct vbd_grid_build_stage {};
	struct vbd_broad_phase_stage {};
	struct vbd_prepare_indirect_stage {};
	struct vbd_narrow_phase_stage {};
	struct vbd_prepare_contact_indirect_stage {};
	struct vbd_build_adjacency_stage {};
	struct vbd_build_coloring_stage {};
	struct vbd_apply_impulses_stage {};
	struct vbd_predict_stage {};
	struct vbd_freeze_jacobians_stage {};
	struct vbd_solve_iterations_stage {};
	struct vbd_derive_velocities_stage {};
	struct vbd_apply_restitution_stage {};
	struct vbd_update_sticking_stage {};
	struct vbd_prepare_color_indirect_stage {};
	struct vbd_post_stabilize_stage {};
	struct vbd_finalize_stage {};
	struct vbd_build_active_stage {};
	struct vbd_state_copy_stage {};
	struct vbd_gather_snapshot_stage {};
	struct vbd_ring_copy_stage {};
	struct vbd_ring_restore_stage {};
	struct vbd_seed_warm_starts_stage {};
	struct vbd_hash_state_stage {};

	struct solver_diagnostics {
		std::uint32_t attempted_contacts = 0;
		std::uint32_t max_used_color = 0;
		std::uint32_t coloring_rounds_used = 0;
		std::uint32_t coloring_fallbacks = 0;
		std::uint32_t coloring_conflicts = 0;
		std::uint32_t contact_duplicates = 0;
		std::uint32_t warm_start_hits = 0;
		std::uint32_t stale_reads = 0;
		std::uint32_t stale_checks = 0;
		std::uint32_t sweep_bails = 0;
		std::array<std::uint32_t, limits.max_colors> color_populations = {};
		std::uint32_t broad_nodes_walked = 0;
		std::uint32_t broad_aabb_tests = 0;
		std::uint32_t broad_pairs = 0;
		std::uint32_t broad_walk_overruns = 0;
		force joint_lambda_max{};
		stiffness joint_penalty_max{};
		gap joint_c_max{};
		gap joint_c0_max{};

		auto operator==(
			const solver_diagnostics&
		) const -> bool = default;
	};

	struct solver_upload {
		std::span<const body_state> bodies;
		std::span<const body_scan_entry> body_scan;
		std::span<const velocity_motor_constraint> motors;
		std::span<const joint_constraint> joints;
		std::span<const std::pair<std::uint32_t, std::uint32_t>> non_colliding_pairs;
		std::span<const body_collision_filter> body_filters;
		std::span<const joint_drive_input> joint_inputs;
		std::span<const std::uint32_t> joint_input_slots;
		std::span<const muscle_constraint> muscles;
		std::span<const muscle_path_point> muscle_points;
		std::span<const float> muscle_excitations;
		std::span<const std::uint32_t> hull_data;
		std::uint64_t hull_generation = 0;
		std::span<const std::uint32_t> curve_data;
		std::span<const impulse_constraint> impulses;
		solver_config solver_cfg;
		time_step dt{};
		int steps = 1;
		int ticks = 1;
		bool refresh_joints = false;
		bool force_reseed = false;
		bool bodies_complete = true;
		std::uint64_t first_tick = 0;
		std::optional<std::uint64_t> restore_tick;
		std::uint32_t motors_per_tick = 0;
		std::uint32_t motor_sources = 0;
		std::uint32_t island_pack_min_islands = 0;
		std::vector<std::uint32_t> impulse_counts;
		std::vector<contact_constraint> seed_contacts;
	};

	struct readback_options {
		bool sync = false;
		bool full_snapshot = false;
		bool joint_snapshot = false;
		bool contact_snapshot = false;
		bool debug_dumps = false;
	};

	struct snapshot_generations {
		std::uint64_t bodies = 0;
		std::uint64_t states = 0;
		std::uint64_t joints = 0;
		std::uint64_t muscles = 0;
		std::uint64_t contacts = 0;
	};

	class gpu_solver {
	public:
		auto initialize_compute(
			context& ctx,
			shared_view<gpu::context::data> gpu_s,
			const readback_options& readback = {}
		) -> async::task<>;

		auto measure_scene(
			const solver_upload& payload
		) -> void;

		auto ensure_capacity(
			shared_view<gpu::context::data> gpu_s
		) -> void;

		auto capacities() const -> const vbd_capacities&;

		auto regrow_pending() const -> bool;

		auto wait_for_latest_dispatch() const -> void;

		auto dispatch_compute(
			context& ctx,
			channel_write<gpu::render_pass_request> pass_out,
			bool render_mirror
		) -> async::task<>;

		auto compute_initialized() const -> bool;

		auto buffers_created() const -> bool;

		auto upload(
			const solver_upload& payload
		) -> void;

		auto commit_upload() -> void;

		auto ensure_ring(
			gpu::device& device,
			std::uint32_t history
		) -> void;

		auto ring_history() const -> std::uint32_t;

		auto set_preserve_warm_starts(
			bool preserve
		) -> void;

		auto refresh_launch_hints(
		) -> void;

		auto read_grounded() const -> std::span<const std::uint32_t>;

		auto read_narrow_phase_debug() const -> std::span<const std::uint32_t>;

		auto read_contact_dump() const -> std::span<const contact_constraint>;

		auto read_adjacency_meta() const -> std::span<const std::uint32_t>;

		auto read_contact_adjacency_dump() const -> std::span<const std::uint32_t>;

		auto read_body_states() const -> std::span<const body_state>;

		auto sync_body_snapshots() -> void;

		auto read_body_snapshots() const -> std::span<const body_snapshot>;

		auto changed_bodies() const -> std::span<const std::uint32_t>;

		auto read_joint_states() const -> std::span<const joint_constraint>;

		auto read_muscle_states() const -> std::span<const muscle_constraint>;

		auto read_contact_states() const -> std::span<const contact_constraint>;

		auto read_snapshot_generations() const -> snapshot_generations;

		auto diagnostics() const -> solver_diagnostics;

		auto query_body_snapshot(
			std::uint32_t body_index
		) const -> std::optional<body_snapshot>;

		auto pending_dispatch() const -> bool;

		auto body_count() const -> std::uint32_t;

		auto reseeding() const -> bool;

		auto accepts_sparse_bodies(
			std::uint32_t body_count
		) const -> bool;

		auto motor_count() const -> std::uint32_t;

		auto joint_count() const -> std::uint32_t;

		auto solver_cfg() const -> const solver_config&;

		auto dt() const -> time_step;

		auto render_body_buffer() const -> const gpu::buffer&;

		auto external_force_accumulator(
			std::uint32_t frame_index
		) const -> const gpu::buffer&;

		auto external_force_stamp_word() const -> std::uint32_t;

		auto solve_body_buffer() const -> const gpu::buffer&;

		auto solve_joint_buffer() const -> const gpu::buffer&;

		auto solve_muscle_buffer() const -> const gpu::buffer&;

		auto muscle_excitation_buffer() const -> const gpu::buffer&;

		auto solve_muscle_path_buffer() const -> const gpu::buffer&;

		auto solve_hull_buffer() const -> const gpu::buffer&;

		auto dispatch_generation() const -> std::uint64_t;

		auto retired_generation() const -> std::uint64_t;

		auto readback_age_steps() const -> int;

		auto readback_tick() const -> std::optional<std::uint64_t>;

		auto dispatched_tick() const -> std::uint64_t;

		auto latest_dispatch_complete() const -> bool;

	private:
		struct solve_plan;
		struct per_frame_data;

		auto latest_diagnostics(
		) const -> std::optional<solver_diagnostics>;

		static constexpr std::uint32_t ring_max_history = 64;
		static constexpr std::uint32_t max_seed_contacts = 16384;

		using pass_channel = channel_write<gpu::render_pass_request>;

		auto build_compute(
			shared_view<gpu::context::data> gpu_s
		) -> void;

		auto create_buffers(
			shared_view<gpu::context::data> ctx
		) -> void;

		auto build_sized_resources(
			shared_view<gpu::context::data> gpu_s
		) -> void;

		auto regrow(
			shared_view<gpu::context::data> gpu_s
		) -> void;

		auto stage_ring_copy(
			per_frame_data& f,
			std::uint64_t tick,
			std::uint32_t chain_index,
			pass_channel pass_out
		) -> async::task<>;

		auto stage_ring_restore(
			per_frame_data& f,
			per_frame_data& other,
			std::uint64_t tick,
			std::uint32_t chain_index,
			pass_channel pass_out
		) -> async::task<>;

		auto stage_seed_warm_starts(
			const solve_plan& p,
			std::uint32_t chain_index,
			pass_channel pass_out
		) -> async::task<>;

		auto build_solve_plan(
			solve_plan& out
		) -> void;

		auto stage_seed_state(
			const solve_plan& p,
			std::uint32_t chain_index,
			pass_channel pass_out
		) -> async::task<>;

		auto stage_apply_body_inputs(
			const solve_plan& p,
			std::uint32_t chain_index,
			pass_channel pass_out
		) -> async::task<>;

		auto stage_apply_joint_inputs(
			const solve_plan& p,
			std::uint32_t chain_index,
			pass_channel pass_out
		) -> async::task<>;

		auto stage_apply_joint_drive_inputs(
			const solve_plan& p,
			std::uint32_t chain_index,
			pass_channel pass_out
		) -> async::task<>;

		auto stage_external_force(
			const solve_plan& p,
			std::uint32_t chain_index,
			pass_channel pass_out
		) -> async::task<>;

		auto stage_render_mirror(
			const solve_plan& p,
			std::uint32_t chain_index,
			pass_channel pass_out
		) -> async::task<>;

		auto stage_clear_state_buffers(
			const solve_plan& p,
			std::uint32_t chain_index,
			pass_channel pass_out
		) -> async::task<>;

		auto stage_collision_reset(
			const solve_plan& p,
			std::uint32_t sub,
			std::uint32_t chain_index,
			pass_channel pass_out
		) -> async::task<>;

		auto stage_grid_build(
			const solve_plan& p,
			std::uint32_t sub,
			std::uint32_t chain_index,
			pass_channel pass_out
		) -> async::task<>;

		auto stage_broad_phase(
			const solve_plan& p,
			std::uint32_t sub,
			std::uint32_t chain_index,
			pass_channel pass_out
		) -> async::task<>;

		auto stage_prepare_indirect(
			const solve_plan& p,
			std::uint32_t sub,
			std::uint32_t chain_index,
			pass_channel pass_out
		) -> async::task<>;

		auto stage_narrow_phase(
			const solve_plan& p,
			std::uint32_t sub,
			std::uint32_t chain_index,
			pass_channel pass_out
		) -> async::task<>;

		auto stage_prepare_contact_indirect(
			const solve_plan& p,
			std::uint32_t sub,
			std::uint32_t chain_index,
			pass_channel pass_out
		) -> async::task<>;

		auto stage_build_adjacency(
			const solve_plan& p,
			std::uint32_t sub,
			std::uint32_t chain_index,
			pass_channel pass_out
		) -> async::task<>;

		auto stage_build_coloring(
			const solve_plan& p,
			std::uint32_t sub,
			std::uint32_t chain_index,
			pass_channel pass_out
		) -> async::task<>;

		auto stage_apply_impulses(
			const solve_plan& p,
			std::uint32_t sub,
			std::uint32_t chain_index,
			pass_channel pass_out
		) -> async::task<>;

		auto stage_build_active(
			const solve_plan& p,
			std::uint32_t sub,
			std::uint32_t chain_index,
			pass_channel pass_out
		) -> async::task<>;

		auto stage_predict(
			const solve_plan& p,
			std::uint32_t sub,
			std::uint32_t chain_index,
			pass_channel pass_out
		) -> async::task<>;

		auto stage_freeze_jacobians(
			const solve_plan& p,
			std::uint32_t sub,
			std::uint32_t chain_index,
			pass_channel pass_out
		) -> async::task<>;

		auto stage_solve_iterations(
			const solve_plan& p,
			std::uint32_t sub,
			std::uint32_t it_begin,
			std::uint32_t it_end,
			std::uint32_t chain_index,
			pass_channel pass_out
		) -> async::task<>;

		auto stage_derive_velocities(
			const solve_plan& p,
			std::uint32_t sub,
			std::uint32_t chain_index,
			pass_channel pass_out
		) -> async::task<>;

		auto stage_apply_restitution(
			const solve_plan& p,
			std::uint32_t sub,
			std::uint32_t chain_index,
			pass_channel pass_out
		) -> async::task<>;

		auto stage_prepare_color_indirect(
			const solve_plan& p,
			std::uint32_t sub,
			std::uint32_t chain_index,
			pass_channel pass_out
		) -> async::task<>;

		auto stage_post_stabilize(
			const solve_plan& p,
			std::uint32_t sub,
			std::uint32_t chain_index,
			pass_channel pass_out
		) -> async::task<>;

		auto stage_finalize(
			const solve_plan& p,
			std::uint32_t sub,
			std::uint32_t chain_index,
			pass_channel pass_out
		) -> async::task<>;

		auto stage_update_sticking(
			const solve_plan& p,
			std::uint32_t sub,
			std::uint32_t chain_index,
			pass_channel pass_out
		) -> async::task<>;

		auto stage_hash_state(
			const solve_plan& p,
			std::uint32_t substep,
			std::uint32_t slot,
			std::uint32_t chain_index,
			pass_channel pass_out
		) -> async::task<>;

		auto stage_hash_state_alt_body(
			const solve_plan& p,
			std::uint32_t substep,
			std::uint32_t slot,
			std::uint32_t chain_index,
			pass_channel pass_out
		) -> async::task<>;

		auto stage_hash_bodies(
			const solve_plan& p,
			std::uint32_t substep,
			std::uint32_t slot,
			std::uint32_t chain_index,
			pass_channel pass_out
		) -> async::task<>;

		auto stage_hash_bodies_other(
			const solve_plan& p,
			std::uint32_t substep,
			std::uint32_t slot,
			std::uint32_t chain_index,
			pass_channel pass_out
		) -> async::task<>;

		auto stage_hash_adjacency(
			const solve_plan& p,
			std::uint32_t substep,
			std::uint32_t slot,
			std::uint32_t chain_index,
			pass_channel pass_out
		) -> async::task<>;

		auto stage_hash_colors(
			const solve_plan& p,
			std::uint32_t substep,
			std::uint32_t slot,
			std::uint32_t chain_index,
			pass_channel pass_out
		) -> async::task<>;

		auto stage_hash_warm_inputs(
			const solve_plan& p,
			std::uint32_t sub,
			std::uint32_t substep,
			std::uint32_t slot,
			std::uint32_t chain_index,
			pass_channel pass_out
		) -> async::task<>;

		auto stage_gather_snapshot(
			const solve_plan& p,
			std::uint32_t chain_index,
			pass_channel pass_out
		) -> async::task<>;

		auto stage_publish(
			const solve_plan& p,
			std::uint32_t chain_index,
			pass_channel pass_out
		) -> async::task<>;

		struct compute_shaders {
			gpu::shader_program predict_pipeline;
			gpu::shader_program mark_active_pipeline;
			gpu::shader_program compact_active_pipeline;
			gpu::shader_program prepare_active_indirect_pipeline;
			gpu::shader_program solve_color_pipeline;
			gpu::shader_program solve_sweep_pipeline;
			gpu::shader_program solve_islands_pipeline;
			gpu::shader_program build_island_levels_pipeline;
			gpu::shader_program update_lambda_pipeline;
			gpu::shader_program derive_velocities_pipeline;
			gpu::shader_program finalize_pipeline;
			gpu::shader_program collision_reset_pipeline;
			gpu::shader_program collision_grid_build_pipeline;
			gpu::shader_program collision_broad_phase_pipeline;
			gpu::shader_program collision_narrow_phase_pipeline;
			gpu::shader_program collision_narrow_phase_poly_pipeline;
			gpu::shader_program collision_clear_adjacency_pipeline;
			gpu::shader_program collision_count_adjacency_pipeline;
			gpu::shader_program collision_scan_adjacency_pipeline;
			gpu::shader_program collision_scatter_adjacency_pipeline;
			gpu::shader_program collision_sort_adjacency_pipeline;
			gpu::shader_program collision_build_coloring_pipeline;
			gpu::shader_program collision_color_round_pipeline;
			gpu::shader_program collision_color_commit_pipeline;
			gpu::shader_program update_joint_lambda_pipeline;
			gpu::shader_program prepare_indirect_pipeline;
			gpu::shader_program prepare_contact_indirect_pipeline;
			gpu::shader_program prepare_color_indirect_pipeline;
			gpu::shader_program convergence_check_pipeline;
			gpu::shader_program freeze_jacobians_pipeline;
			gpu::shader_program apply_jacobi_pipeline;
			gpu::shader_program apply_restitution_pipeline;
			gpu::shader_program update_sticking_pipeline;
			gpu::shader_program apply_impulses_pipeline;
			gpu::shader_program apply_body_inputs_pipeline;
			gpu::shader_program apply_joint_inputs_pipeline;
			gpu::shader_program apply_joint_drive_inputs_pipeline;
			gpu::shader_program hash_state_pipeline;
			gpu::shader_program hash_warm_inputs_pipeline;
			gpu::shader_program hash_adjacency_pipeline;
			gpu::shader_program hash_colors_pipeline;
			gpu::shader_program hash_bodies_pipeline;
			gpu::shader_program gather_snapshot_pipeline;

			bool initialized = false;
			bool device_local_seeded = false;
		} m_compute;

		struct solve_marks {
			std::array<id, limits.max_colors> color{};
			id sweep;
			id island;
			id island_levels;
			id jacobi;
			id apply_jacobi;
			id update_lambda;
			id joint_lambda;
			id convergence;
		} m_solve_marks;

		struct per_frame_data {
			gpu::buffer contact_buffer;
			gpu::buffer color_buffer;
			gpu::buffer jointless_color_buffer;
			gpu::buffer contact_offsets_buffer;
			gpu::buffer contact_counts_buffer;
			gpu::buffer contact_adjacency_buffer;
			gpu::buffer joint_offsets_buffer;
			gpu::buffer joint_counts_buffer;
			gpu::buffer joint_adjacency_buffer;
			gpu::buffer solve_state_buffer;
			gpu::buffer collision_pair_buffer;
			gpu::buffer collision_state_buffer;
			gpu::buffer warm_start_buffer;
			gpu::buffer grid_buffer;
			gpu::buffer indirect_dispatch_buffer;
			gpu::buffer jointless_indirect_dispatch_buffer;
			gpu::buffer frozen_jacobian_buffer;
			gpu::buffer solve_deltas_buffer;
			gpu::buffer unowned_contact_buffer;
			gpu::buffer grounded_buffer;
			gpu::buffer coloring_scratch_buffer;
			gpu::buffer render_body_buffer;
			gpu::buffer snapshot_buffer;
			gpu::buffer snapshot_index_buffer;
			gpu::buffer snapshot_count_buffer;
		};

		gpu::buffer m_body_buffer;
		gpu::bindless_handle m_body_alt_view;
		gpu::buffer m_joint_buffer;
		gpu::buffer m_muscle_buffer;
		gpu::buffer m_muscle_path_buffer;
		gpu::buffer m_muscle_excitation_buffer;
		gpu::buffer m_hull_buffer;
		per_frame_resource<per_frame_data> m_frames{ per_frame_data{}, per_frame_data{} };
		const gpu::frame* m_frame = nullptr;
		std::uint32_t m_dispatch_slot = 0;
		std::uint64_t m_dispatch_generation = 0;
		std::uint32_t m_ticks = 1;
		std::uint64_t m_ticks_dispatched = 0;
		std::array<std::uint64_t, 16> m_generation_ticks{};
		std::array<std::uint64_t, 16> m_generation_end_tick{};
		std::uint32_t m_recorded_ring = 0;
		bool m_sync_readback = false;
		bool m_full_snapshot = false;
		bool m_joint_snapshot = false;
		bool m_contact_snapshot = false;
		bool m_debug_dumps = false;
		vbd_capacities m_capacities{};
		std::optional<vbd_capacities> m_grown_capacities;
		vbd_scene_counts m_scene_counts{};
		std::uint64_t m_recorded_frame = 0;

		gpu::upload_channel m_body_input_channel;
		gpu::upload_channel m_motor_channel;
		gpu::upload_channel m_motor_map_channel;
		gpu::upload_channel m_solver_config_channel;
		gpu::upload_channel m_impulse_channel;
		gpu::upload_channel m_jointed_pairs_channel;
		gpu::upload_channel m_island_channel;
		gpu::upload_channel m_body_env_channel;
		gpu::upload_channel m_body_filter_channel;
		gpu::upload_channel m_static_bodies_channel;
		gpu::upload_channel m_body_input_index_channel;
		gpu::upload_channel m_joint_upload_channel;
		gpu::upload_channel m_joint_drive_input_channel;
		gpu::upload_channel m_joint_drive_input_index_channel;
		gpu::upload_channel m_muscle_upload_channel;
		gpu::upload_channel m_muscle_path_upload_channel;
		gpu::upload_channel m_muscle_excitation_upload_channel;
		gpu::upload_channel m_hull_upload_channel;
		gpu::upload_channel m_seed_contact_channel;
		gpu::upload_channel m_seed_adjacency_channel;

		gpu::readback_channel m_snapshot_channel;
		gpu::readback_channel m_joint_snapshot_channel;
		gpu::readback_channel m_muscle_snapshot_channel;
		gpu::readback_channel m_contact_snapshot_channel;
		gpu::readback_channel m_body_snapshot_channel;
		gpu::buffer m_snapshot_linger_buffer;
		gpu::buffer m_active_list_buffer;
		gpu::buffer m_active_data_buffer;
		gpu::buffer m_active_args_buffer;
		gpu::buffer m_external_force_buffer;
		per_frame_resource<gpu::buffer> m_external_force_accumulators;
		std::uint32_t m_external_force_stamp_word = 0;
		bool m_external_force_fresh = false;
		std::vector<body_snapshot> m_snapshot_mirror;
		std::vector<std::uint32_t> m_changed_bodies;
		std::uint64_t m_mirror_generation = 0;
		std::uint32_t m_snapshot_bound = 0;
		std::uint32_t m_snapshot_full_dispatches = 0;
		gpu::readback_channel m_grounded_channel;
		gpu::readback_channel m_collision_state_channel;
		gpu::readback_channel m_contact_dump_channel;
		gpu::readback_channel m_adjacency_meta_channel;
		gpu::readback_channel m_contact_adjacency_channel;

		bool m_buffers_created = false;
		bool m_pending_dispatch = false;
		bool m_body_buffers_seeded = false;
		std::uint32_t m_seeded_body_count = 0;
		bool m_joint_buffers_seeded = false;
		bool m_joint_inputs_applied = false;
		bool m_merge_joint_inputs = false;
		bool m_apply_all_body_inputs = false;
		bool m_preserve_warm_starts = false;
		bool m_force_active_full = false;

		std::uint32_t m_body_count = 0;
		std::uint32_t m_motor_count = 0;
		std::uint32_t m_joint_count = 0;
		std::uint32_t m_muscle_count = 0;
		std::optional<std::uint32_t> m_color_launch_hint;
		std::uint32_t m_coloring_round_bound = limits.coloring_rounds;
		std::uint32_t m_island_count = 0;
		std::uint32_t m_jointless_body_count = 0;
		std::uint32_t m_impulse_count = 0;

		std::uint32_t m_steps = 1;
		gap m_grid_cell_size = meters(2.0f);
		solver_config m_solver_cfg;
		std::uint32_t m_island_pack_min_islands = 0;
		time_step m_dt{};

		std::vector<velocity_motor_constraint> m_upload_motors;
		std::vector<joint_constraint> m_upload_joints;
		std::vector<joint_drive_input> m_upload_joint_inputs;
		std::vector<std::uint32_t> m_upload_joint_input_indices;
		std::vector<joint_drive_input> m_applied_joint_inputs;
		std::vector<std::vector<std::uint32_t>> m_joint_input_scan;
		std::vector<std::uint32_t> m_joint_slots;
		std::vector<muscle_constraint> m_upload_muscles;
		std::vector<muscle_path_point> m_upload_muscle_points;
		std::vector<float> m_upload_muscle_excitations;
		std::vector<std::uint32_t> m_upload_hull_data;
		std::uint64_t m_uploaded_hull_generation = 0;
		std::size_t m_uploaded_curve_count = 0;
		std::vector<impulse_constraint> m_upload_impulses;
		std::vector<std::uint32_t> m_upload_motor_map;
		std::vector<std::uint32_t> m_upload_jointed_pairs;
		std::vector<std::uint32_t> m_upload_islands;
		std::vector<std::uint32_t> m_upload_body_env;
		std::vector<body_collision_filter> m_upload_body_filters;
		std::vector<std::uint32_t> m_upload_static_bodies;
		std::vector<std::uint32_t> m_upload_body_input_indices;
		struct body_scan_chunk {
			std::vector<std::uint32_t> statics;
			std::vector<std::uint32_t> inputs;
			displacement max_extent;
		};
		std::vector<body_scan_chunk> m_body_scan;
		std::vector<std::uint8_t> m_jointed_body_mask;
		std::vector<std::uint64_t> m_topology_key;
		std::vector<std::uint64_t> m_topology_key_next;
		std::uint32_t m_topology_body_count = 0;
		std::uint32_t m_topology_island_count = 0;
		std::uint32_t m_topology_largest_island = 0;
		bool m_upload_joints_dirty = false;
		bool m_upload_joint_inputs_dirty = false;
		bool m_upload_muscles_dirty = false;
		bool m_upload_muscle_excitations_dirty = false;
		bool m_upload_hulls_dirty = false;
		std::vector<contact_constraint> m_upload_seed_contacts;
		std::vector<std::uint32_t> m_upload_seed_adjacency;
		bool m_seed_warm_starts_pending = false;

		struct ring_slot {
			gpu::buffer bodies;
			gpu::buffer joints;
			gpu::buffer muscles;
			gpu::buffer contacts;
			gpu::buffer contact_counts;
			gpu::buffer contact_offsets;
			gpu::buffer contact_adjacency;
			std::uint64_t tick = 0;
			bool valid = false;
		};

		std::vector<std::uint32_t> m_impulse_counts;
		std::vector<std::uint32_t> m_impulse_offsets;

		std::vector<ring_slot> m_ring;
		std::uint32_t m_ring_history = 0;
		std::uint64_t m_first_tick = 0;
		std::optional<std::uint64_t> m_restore_tick;
	};
}
