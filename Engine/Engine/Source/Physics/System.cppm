export module gse.physics:system;

import gse.concurrency;
import gse.containers;
import gse.core;
import gse.diag;
import gse.ecs;
import gse.gpu;
import gse.gpu;
import gse.gpu_record;
import gse.log;
import gse.math;
import gse.meta;
import gse.save;
import gse.time;
import std;

import :body_requests;
import :bounding_box;
import :collision_component;
import :contact_events;
import :convex_hull;
import :joint_drive_component;
import :joint_spec;
import :kinematic_target_component;
import :motion_component;
import :motor_component;
import :muscle_component;
import :transform_component;
import :vbd_constraints;
import :vbd_contact_cache;
import :vbd_gpu_solver;
import :vbd_solver;

export namespace gse::physics {
	struct joint_definition {
		id entity_a;
		id entity_b;
		vbd::joint_type type = vbd::joint_type::distance;
		vec3<lever_arm> local_anchor_a;
		vec3<lever_arm> local_anchor_b;
		vec3f local_axis_a = { 0.f, 1.f, 0.f };
		vec3f local_axis_b = { 0.f, 1.f, 0.f };
		displacement target_distance = {};
		linear_compliance compliance = {};
		float damping = 0.f;
		vec3<angle> limit_lower = {};
		vec3<angle> limit_upper = {};
		std::uint32_t limited_rows = 0;
		quat rest_orientation;
		bool rest_orientation_initialized = false;

		vec3<force> pos_lambda;
		vec3<stiffness> pos_penalty;
		vec3<torque> ang_lambda;
		vec3<angular_stiffness> ang_penalty;

		vec3<angular_stiffness> soft_ang_stiffness = {};

		vec3<angle> drive_target = {};
		vec3<angular_stiffness> drive_stiffness = {};
		float drive_damping = 0.f;
		torque drive_max_torque = {};
		std::uint32_t curve_words = 0;
	};

	struct muscle_frame {
		std::uint32_t words = 0;
		id body;
	};

	struct muscle_definition {
		std::array<muscle_attachment, max_muscle_path_points> path{};
		std::array<std::optional<muscle_frame>, max_muscle_path_points> frames{};
		std::uint32_t path_count = 0;
		std::array<muscle_wrap, max_muscle_wraps> wraps{};
		std::array<std::uint32_t, max_muscle_wraps> wrap_words{};
		std::uint32_t wrap_count = 0;
		force max_force = {};
		length optimal_fiber_length = {};
		length tendon_slack_length = {};
		angle pennation_at_optimal = {};
		velocity max_contraction_velocity = {};
		float tendon_shape = 0.f;
		float excitation = 0.f;
		float activation = 0.f;
		length fiber_projection = {};
	};

	struct reset_physics_request {};

	struct joint_seed {
		id entity_a;
		id entity_b;
		vec3<force> pos_lambda;
		vec3<stiffness> pos_penalty;
		vec3<torque> ang_lambda;
		vec3<angular_stiffness> ang_penalty;
	};

	struct muscle_seed {
		id owner;
		float activation = 0.f;
		length fiber_projection = {};
	};

	struct contact_seed {
		id entity_a;
		id entity_b;
		vbd::contact_constraint contact;
	};

	struct body_seed {
		id owner;
		float accel_weight = 0.f;
	};

	struct solver_seed_request {
		std::vector<joint_seed> joints;
		std::vector<muscle_seed> muscles;
		std::vector<contact_seed> contacts;
		std::vector<body_seed> bodies;
	};

	struct motor_input {
		id owner;
		motor_component motor;
	};

	struct kinematic_input {
		id owner;
		transform_component start;
		vec3<velocity> velocity;
		vec3<angular_velocity> angular_velocity;
	};

	struct step_inputs {
		std::vector<motor_input> motors;
		std::vector<kinematic_input> kinematics;
		std::vector<impulse_request> impulses;
	};

	struct motor_override {
		std::uint64_t step = 0;
		id owner;
		motor_component motor;
	};

	struct body_snapshot {
		id owner;
		transform_component transform;
		motion_component motion;
	};

	struct body_override {
		std::uint64_t step = 0;
		id owner;
		transform_component transform;
		motion_component motion;
	};

	struct rollback_request {
		std::uint32_t steps = 0;
		std::vector<body_override> body_overrides;
		std::vector<motor_override> overrides;
	};

	struct rollback_history_request {
		int steps = 0;
	};

	struct contact_interest_request {
		bool wanted = false;
	};

	struct carried_body_state {
		id owner;
		vec3<velocity> previous_velocity;
		float accel_weight = 0.f;
	};

	class sleep_counter_table {
	public:
		auto clear() -> void {
			m_ids.clear();
			m_values.clear();
			m_index.clear();
		}

		auto set(const id owner, const std::uint32_t value) -> void {
			m_values[slot(owner)] = value;
		}

		[[nodiscard]] auto get(const id owner) const -> std::uint32_t {
			const auto it = m_index.find(owner);
			return it == m_index.end() ? 0u : m_values[it->second];
		}

		[[nodiscard]] auto view(const std::span<const id> owners) const -> std::optional<std::span<const std::uint32_t>> {
			if (!prefix_matches(owners)) {
				return std::nullopt;
			}
			return std::span<const std::uint32_t>(m_values).first(owners.size());
		}

		auto aligned(const std::span<const id> owners) -> std::span<std::uint32_t> {
			if (!prefix_matches(owners)) {
				rekey(owners);
			}
			return std::span<std::uint32_t>(m_values).first(owners.size());
		}

	private:
		[[nodiscard]] auto prefix_matches(const std::span<const id> owners) const -> bool {
			return m_ids.size() >= owners.size() && std::ranges::equal(std::span<const id>(m_ids).first(owners.size()), owners);
		}

		auto slot(const id owner) -> std::size_t {
			const auto it = m_index.find(owner);
			if (it != m_index.end()) {
				return it->second;
			}
			m_ids.push_back(owner);
			m_values.push_back(0u);
			m_index.emplace(owner, m_ids.size() - 1);
			return m_ids.size() - 1;
		}

		auto rekey(const std::span<const id> owners) -> void {
			std::vector<id> ids(owners.begin(), owners.end());
			std::vector<std::uint32_t> values(owners.size());
			std::unordered_map<id, std::size_t> index;
			index.reserve(owners.size() + m_ids.size());
			for (std::size_t i = 0; i < owners.size(); ++i) {
				values[i] = get(owners[i]);
				index.emplace(owners[i], i);
			}
			for (std::size_t i = 0; i < m_ids.size(); ++i) {
				if (index.contains(m_ids[i])) {
					continue;
				}
				index.emplace(m_ids[i], ids.size());
				ids.push_back(m_ids[i]);
				values.push_back(m_values[i]);
			}
			m_ids = std::move(ids);
			m_values = std::move(values);
			m_index = std::move(index);
		}

		std::vector<id> m_ids;
		std::vector<std::uint32_t> m_values;
		std::unordered_map<id, std::size_t> m_index;
	};

	struct step_snapshot {
		std::uint64_t step = 0;
		std::vector<body_snapshot> bodies;
		std::vector<carried_body_state> carried;
		sleep_counter_table sleep_counters;
		id_mapped_collection<joint_definition> joints;
		id_mapped_collection<muscle_definition> muscles;
		vbd::contact_cache contact_cache;
		step_inputs inputs;
	};

	struct transform_snapshot {
		vec3<position> position;
		quat orientation;
	};

	struct gpu_solver_frame_info {
		gpu::handle<gpu::buffer> snapshot;
		std::uint32_t body_count = 0;
		std::uint32_t body_stride = 0;
		std::uint32_t position_offset = 0;
		std::array<gpu::handle<gpu::buffer>, gpu::max_frames_in_flight> external_force{};
		std::uint32_t external_force_stamp_word = 0;
	};

	struct interpolation_state {
		bool advancing = true;
		int steps = 0;
		int readback_age_steps = 0;
	};

	struct joint_drive_change {
		std::uint32_t joint = 0;
		std::uint32_t drive = 0;
	};

	struct gpu_tick_plan {
		bool active = false;
		bool reset = false;
		int replay_ticks = 0;
		int total_ticks = 0;
		std::uint64_t first_tick = 0;
		std::optional<std::uint64_t> restore_tick;
		std::vector<step_inputs> per_tick;
		std::vector<joint_drive_change> joint_drive_changes;
		bool full_joint_inputs = true;
		std::uint64_t generation = 0;
		std::vector<contact_seed> contact_seeds;
		std::vector<body_seed> body_seeds;
	};

	struct joint_rest_orientation {
		id owner;
		quat rest_orientation;
	};

	struct recorded_tick_inputs {
		std::uint64_t tick = 0;
		step_inputs inputs;
	};

	struct gpu_upload_report {
		std::optional<std::flat_map<id, std::uint32_t>> body_index;
		std::vector<joint_rest_orientation> rest_orientations;
		std::vector<recorded_tick_inputs> recorded;
	};

	struct [[= same_frame_channel]] gpu_upload_payload {
		vbd::solver_upload upload;
	};

	auto sim_transform(
		const transform_component& tc,
		const motion_component* mc,
		const interpolation_state& interpolation
	) -> transform_component;

	auto render_lag(
		const interpolation_state& interpolation
	) -> time_t<float, seconds>;

	auto render_transform(
		const transform_component& tc,
		const motion_component* mc,
		const interpolation_state& interpolation
	) -> transform_component;

	struct shadow_step_trace_settings {
		[[
			= settings::describe<
				"Step a second, GPU-resident copy of the solver from the CPU solver's pre-step state "
				"every tick and log the one-step residual, then discard it. A parity instrument: it "
				"denies divergence any time to amplify, so a residual is a defect rather than chaos. "
				"Stalls the device once per tick, so timings from such a run are meaningless. "
				"Requires a restart, and requires the CPU solver."
			>{},
			= settings::restart_required{}
		]]
		bool enabled = false;

		[[
			= settings::describe<"Dump every body's one-step residual at this shadow step, once; -1 dumps nothing. "
									  "Choose the step from the aggregate column rather than letting a magnitude trigger "
									  "choose it: the steps just after first contact carry a large backend-independent "
									  "residual from the per-tick reseed, so any threshold fires there instead of at the "
									  "step where the backends actually part company.">{}
		]]
		int detail_step = -1;
	};

	struct trace_settings {
		[[
			= settings::describe<"Owner id of the one body every physics instrument traces. The cpu solver logs each of "
									  "its contacts' violation, dual force and penalty before every dual update; the gpu "
									  "solver records the same for its first substep into the collision state header; and "
									  "the contact traces print its retired per-tick contact state. 0 traces nothing. The "
									  "gpu instruments resolve this to a solver body index once the body map exists, so a "
									  "trace starts on the body's second tick rather than its first.">{}
		]]
		std::uint64_t body = 0;

		[[
			= settings::describe<"Record the gpu solver's per-stage diagnostic hash dispatches every tick so the contact "
									  "trace can print the pass-hash line. Off keeps the dispatch stream lean; the solve "
									  "itself is identical either way.">{}
		]]
		bool hashes = false;

		[[
			= settings::describe<"Log the age in ticks of the gpu body snapshot the solver served each step. The control "
									  "loop is act -> dispatch -> readback -> observe, so this age is the loop length the "
									  "policy actually faces, and one extra tick of it costs most of a locomotion policy.">{}
		]]
		bool readback_age = false;

		[[
			= settings::describe<"Count, for every gpu island solve iteration, how many islands already meet the "
									  "adaptive convergence tolerance on their own constraints, and log the running "
									  "histogram. Measures what a per-island early-out could skip; the solve itself runs "
									  "every iteration either way.">{}
		]]
		bool island_convergence = false;

		[[
			= settings::describe<"Ticks of gpu island convergence counts summed into each island_convergence line.">{},
			= settings::range<1, 100000>{}
		]]
		int island_convergence_ticks = 600;

		[[
			= settings::describe<"Track the gpu solver's per-tick diagnostic counters (contact and colour peaks, "
									  "coloring conflicts, stale reads, joint extremes) and log them whenever a peak "
									  "moves or every 60 ticks. Reads the diagnostics header the solver already reads "
									  "back each dispatch, so the solve itself is untouched.">{}
		]]
		bool gpu_diagnostics = true;

		[[
			= settings::describe<"The shadow-step parity harness, which steps a throwaway gpu copy of the solver from "
									  "the cpu solver's state every tick.">{}
		]]
		shadow_step_trace_settings shadow_step;
	};

	struct [[= system_state<"Physics">{}, = requires_setting<^^launch::data::simulate_world, true>{}, = settings::category<"Physics">{}, = deferred_system{}]] data {
		[[= settings::describe<"Step the physics world each frame.">{}]] bool update_phys = true;

		[[
			= settings::describe<
				"Run the constraint solver on the GPU instead of the CPU. The GPU pipelines and "
				"buffers are built once during startup, so this requires a restart."
			>{},
			= settings::restart_required{},
			= settings::fallback_unless<false, gpu::requires_capability<^^gpu::backend_capabilities::shader_target>>{},
			= settings::fallback_unless<false, gpu::requires_capability<^^gpu::backend_capabilities::shader_int64>>{},
			= settings::fallback_unless<false, gpu::requires_capability<^^gpu::backend_capabilities::untyped_atomics>>{},
			= shared
		]]
		bool use_gpu_solver = false;

		[[
			= settings::describe<"Dispatch at most one GPU solver tick per frame and skip while the previous "
									  "batch is still executing; excess fixed-step demand is dropped, so overload "
									  "dilates the sim instead of multiplying substeps into ever-longer batches. "
									  "Interactive only: the skip decision follows real GPU timing, so leave this "
									  "off for benches and any run that must be hash-comparable.">{}
		]]
		bool gpu_async_dispatch = false;

		[[
			= settings::describe<
				"Wait for the compute queue before reading the GPU solver's results each tick, "
				"so simulation consumers observe the previous tick's state instead of a "
				"snapshot that is max_frames_in_flight frames old. Costs the GPU/CPU overlap; "
				"for training and benches, not interactive play."
			>{},
			= settings::restart_required{},
			= shared
		]]
		bool gpu_sync_readback = false;

		[[
			= settings::describe<
				"Deliver the solver upload on the same-frame channel so the dispatch happens in the "
				"frame that produced it, instead of a next-frame channel that costs the control loop "
				"a tick. Implied by gpu_sync_readback."
			>{},
			= settings::restart_required{},
			= shared
		]]
		bool gpu_same_frame_upload = false;

		[[
			= settings::describe<
				"Read the GPU solver's full per-body state back to the host every tick, not only the "
				"slim pose and velocity snapshot the simulation consumes. Debug and parity tools that "
				"inspect solver internals need it; it multiplies the per-tick readback about five times."
			>{},
			= settings::restart_required{},
			= shared
		]]
		bool gpu_full_snapshot = false;

		[[
			= settings::describe<
				"Read every GPU joint constraint back to the host every tick, duals and stabilisation "
				"offsets included, so a diagnostic can see each joint's separation and multiplier. "
				"Off by default; the copy scales with the joint count."
			>{},
			= settings::restart_required{},
			= shared
		]]
		bool gpu_joint_snapshot = false;

		[[
			= settings::describe<
				"Read every active GPU contact constraint back to the host every tick, warm-start "
				"multipliers, penalties and feature keys included, so a diagnostic can capture the "
				"contact state a replay needs. Off by default; the copy scales with the contact count."
			>{},
			= settings::restart_required{},
			= shared
		]]
		bool gpu_contact_snapshot = false;

		[[
			= settings::describe<
				"Solve each gpu island with a coloured Gauss-Seidel sweep: bodies that share no "
				"constraint are solved together, so a sweep takes one round per colour instead of "
				"one per dependency level. Changes the solve order, so results differ from the "
				"ordered sweep."
			>{},
			= shared
		]]
		bool gpu_island_colored_sweep = true;

		[[
			= settings::describe<
				"Fewest gpu islands at which island packing turns on. Packing divides the solve "
				"workgroup count, so below this count the packed dispatch leaves the device "
				"underfilled and runs slower than one island per workgroup."
			>{},
			= settings::range<0, 1048576>{},
			= shared
		]]
		int gpu_island_pack_min_islands = 2048;

		[[
			= settings::describe<
				"Solver iterations recorded per GPU queue submission. Each submission ends with its "
				"own signal, so a heavy solve reaches the driver as several short packets instead "
				"of one long one that the OS can mistake for a hang and remove the device. "
				"Zero records every iteration of a substep in one submission."
			>{},
			= settings::range<0, 64>{},
			= shared
		]]
		int gpu_solve_iterations_per_submit = 10;

		[[
			= settings::describe<"Fold the GPU solver's per-colour Gauss-Seidel dispatches into one sweep dispatch "
									  "per iteration, sequencing colours inside the kernel with a device-scope barrier. "
									  "Bit-identical to the unfolded loop and gate-validated on both backends. The barrier "
									  "spins, so heavy graphics contention can preempt sweep workgroups and starve it; a "
									  "starved sweep bails fast, skips the rest of the batch, and drops the solver back "
									  "to the unfolded loop. The fold retries automatically after a cooldown and also "
									  "re-arms on reseed, world reset, or re-enable of this setting.">{}
		]]
		bool gpu_solve_fold = false;

		[[
			= settings::describe<"Cap the GPU solver's colour palette. Bodies that cannot take a conflict-free "
									  "colour under the cap share one deterministically instead of opening a new "
									  "colour, so the solve runs fewer, fatter colour dispatches with fewer barriers "
									  "per iteration. Conflicting pairs degrade toward undamped Jacobi for that "
									  "iteration and are surfaced by the coloring conflict counter; small caps can "
									  "destabilize stiff piles. 0 keeps the natural colouring; -1 sizes the cap "
									  "automatically from live colour populations, folding tail colours below a "
									  "population floor and backing off when conflicts exceed a budget.">{},
			= settings::range<-1, 16>{}
		]]
		int gpu_color_cap = 0;

		[[
			= settings::describe<
				"Workgroups per folded sweep dispatch. More workgroups widen the sweep's stride "
				"and raise occupancy on large scenes, but every workgroup must be co-resident "
				"for the colour barrier; oversubscribing residency trips the sweep's bail "
				"fallback. 0 keeps the built-in width of 32."
			>{},
			= settings::range<0, 256>{}
		]]
		int gpu_sweep_workgroups = 0;

		[[
			= settings::describe<
				"Constraint solver iterations per substep. With adaptive_solver_iterations off "
				"both solvers run exactly this many every substep; with it on this is the cap "
				"and either solver may stop as early as the first iteration. Higher values "
				"reduce jitter at the cost of frame time."
			>{},
			= settings::range<1, 64>{},
			= shared
		]]
		int solver_iterations = 15;

		[[
			= settings::describe<
				"Stop iterating as soon as the worst violation falls below the convergence "
				"thresholds or stops shrinking, checked from the first iteration with no "
				"lower bound. Off runs a fixed solver_iterations every substep."
			>{},
			= shared
		]]
		bool adaptive_solver_iterations = false;

		[[
			= settings::describe<"Worst contact violation below which adaptive_solver_iterations stops the "
									  "loop.">{}
		]]
		length convergence_threshold_linear = meters(1e-4f);

		[[
			= settings::describe<"Worst joint angular violation below which adaptive_solver_iterations stops the "
									  "loop.">{}
		]]
		angle convergence_threshold_angular = radians(1e-3f);

		[[
			= settings::describe<
				"Scale the linear convergence threshold with scene motion: the effective "
				"threshold becomes the larger of convergence_threshold_linear and this fraction "
				"of the fastest dynamic body's travel per substep. Churning scenes stop "
				"iterating once residual error is invisible against their own motion while "
				"settling stacks keep the tight threshold and the full adaptive budget. Applies "
				"to both solvers identically; 0 disables."
			>{},
			= settings::range<0.f, 0.25f>{},
			= shared
		]]
		float convergence_speed_scale = 0.f;

		[[
			= settings::describe<
				"Fraction of each contact's pre-existing penetration carried forward per substep; "
				"the remainder is corrected as position error. Lower values depenetrate faster "
				"but inject more energy."
			>{},
			= settings::range<0.f, 1.f>{}
		]]
		float solver_alpha = 0.99f;

		[[
			= settings::describe<"Penalty ramp rate. Each dual update grows a violated contact row's penalty by "
									  "this stiffness per meter of violation.">{}
		]]
		stiffness_per_length solver_beta = newtons_per_meter_squared(100000.f);

		[[
			= settings::describe<"Angular penalty ramp rate. Each dual update grows a violated joint angular or "
									  "limit row's penalty by this stiffness per radian of violation.">{}
		]]
		angular_stiffness_per_angle solver_ang_beta = newton_meters_per_radian_squared(100000.f);

		[[
			= settings::describe<"Per-substep decay factor for contact penalties and warm-started duals.">{},
			= settings::range<0.5f, 1.f>{}
		]]
		float solver_gamma = 0.99f;

		[[
			= settings::describe<"Run the iterations at alpha 1 and correct the carried constraint error in one "
									  "extra position-only sweep at alpha 0. Off, every iteration runs at "
									  "solver_alpha and the warm-started contact duals decay by alpha * gamma.">{}
		]]
		bool solver_post_stabilize = true;

		[[
			= settings::describe<"Measure coupled-joint limit rows in rotation, not coordinate, units: each row's "
									  "error and axis are divided by the length of its coordinate axis. Same limit "
									  "surface; near a coordinate-chart singularity the coordinate row's stiffness "
									  "grows without bound and the solve stops converging.">{}
		]]
		bool solver_coupled_limit_normalized = false;

		[[
			= settings::describe<
				"Slowest speed at which a joint's carried positional gap is closed when "
				"solver_alpha keeps part of it. Each step corrects at least this speed times "
				"the step, and never less than solver_alpha would. Zero keeps solver_alpha "
				"alone, where a millimetre gap closes at 1 % a step."
			>{},
			= settings::range<0.f, 10.f>{}
		]]
		velocity joint_correction_speed = meters_per_second(0.f);

		[[
			= settings::describe<"Start every muscle crossing a body whose pose is reset at the activation its "
									  "excitation commands on the reset tick, instead of carrying the activation it "
									  "had before the reset. Off keeps the carried activation.">{}
		]]
		bool muscle_reset_activation = false;

		[[
			= settings::describe<
				"Trust region of one body Newton step: the largest translation a single solver "
				"iteration may apply to a body. Both solvers clamp to it. Light bodies held by "
				"stiff joints overshoot when a wound-up joint dual unwinds, so articulated bodies "
				"with light distal links need a smaller region."
			>{},
			= settings::range<0.0001f, 1.f>{}
		]]
		length max_linear_step = meters(0.1f);

		[[
			= settings::describe<
				"Trust region of one body Newton step in rotation: the largest rotation a single "
				"solver iteration may apply to a body. Both solvers clamp to it."
			>{},
			= settings::range<0.0001f, 3.1415927f>{}
		]]
		angle max_angular_step = radians(0.5f);

		[[
			= settings::describe<"Base penalty stiffness for inactive contact rows. Active rows floor at the "
									  "mass-scaled value instead.">{}
		]]
		stiffness penalty_min = newtons_per_meter(1.f);

		[[
			= settings::describe<"Upper bound on contact penalty stiffness.">{}
		]]
		stiffness penalty_max = newtons_per_meter(1e9f);

		[[
			= settings::describe<"Contact offset added to every separation before the solver sees it. Bodies come "
									  "to rest with this gap.">{}
		]]
		gap collision_margin = meters(0.0005f);

		[[
			= settings::describe<"Grip envelope. Contacts within this distance keep their friction anchors and "
									  "warm-start stiffness memory.">{}
		]]
		gap stick_threshold = meters(0.01f);

		[[
			= settings::describe<
				"Coulomb friction coefficient for every contact: tangential force is capped at "
				"this multiple of the normal force."
			>{},
			= settings::range<0.f, 2.f>{},
			= shared
		]]
		float friction_coefficient = 0.6f;

		[[
			= settings::describe<"Linear speed below which a body may begin falling asleep. Zero disables sleeping "
									  "entirely, which is what a capture run wants — a sleeping island is not woken by "
									  "having its support removed.">{}
		]]
		velocity velocity_sleep_threshold = meters_per_second(0.05f);

		[[
			= settings::describe<"Angular speed below which a body may begin falling asleep. Paired with "
									  "velocity_sleep_threshold; both must be satisfied.">{}
		]]
		angular_velocity angular_sleep_threshold = radians_per_second(0.05f);

		[[
			= settings::describe<"Maximum distance at which approaching pairs get speculative contacts. Each "
									  "pair's actual window scales with its relative speed, down to "
									  "speculative_margin_floor for calm pairs.">{}
		]]
		gap speculative_margin = meters(0.02f);

		[[
			= settings::describe<"Minimum speculative contact window. Calm pairs use this window; it must stay "
									  "wider than settling pairs' gap oscillation or the contact set churns at the "
									  "boundary.">{}
		]]
		gap speculative_margin_floor = meters(0.01f);

		[[
			= settings::describe<"Use Jacobi iteration instead of Gauss-Seidel. More parallel-friendly but converges slower.">{},
			= shared
		]]
		bool use_jacobi = false;

		[[
			= settings::describe<"Every physics instrument: which body they trace, and which of them run.">{},
			= shared
		]]
		trace_settings trace;

		[[
			= settings::describe<
				"Relaxation factor for the Jacobi solver. Lower values are more stable; "
				"higher values converge faster."
			>{},
			= settings::range<0.1f, 1.0f>{},
			= shared
		]]
		float jacobi_omega = 0.67f;

		[[
			= settings::describe<
				"Every convergence_probe_interval cpu solves, also solve a copy at this many "
				"iterations with the default penalty ramp and log how far the real solve lands "
				"from it. 0 is off."
			>{},
			= settings::range<0, 256>{}
		]]
		int convergence_probe_iterations = 0;

		[[
			= settings::describe<"Cpu solves between convergence probes.">{},
			= settings::range<1, 100000>{}
		]]
		int convergence_probe_interval = 64;

		[[
			= settings::describe<
				"Solve bodies serially in height order, alternating sweep direction each "
				"iteration, instead of the parallel colour sweep. Trades parallelism for "
				"convergence on tall stacks."
			>{},
			= shared
		]]
		bool use_ordered_sweep = false;

		[[
			= settings::describe<
				"Number of substeps per simulation tick. More substeps improve stability for "
				"fast-moving bodies."
			>{},
			= settings::range<1, 8>{},
			= shared
		]]
		int physics_substeps = 2;

		[[
			= settings::describe<
				"Bodies per parallel chunk in the constraint solver colour sweep. Lower values "
				"spread the sweep across more threads at the cost of scheduling overhead."
			>{},
			= settings::range<1, 256>{}
		]]
		int color_chunk_grain = 8;

		[[
			= settings::describe<
				"Parallel chunks per worker in the broad phase. The pair test does more work for "
				"early objects than late ones, so higher values balance the load at the cost of "
				"scheduling overhead."
			>{},
			= settings::range<1, 32>{}
		]]
		int broad_phase_chunks_per_worker = 8;

		[[
			= settings::describe<
				"Fixed steps of physics history kept for rollback. Zero keeps no history; the "
				"netcode and the rollback parity scenarios set it."
			>{},
			= settings::range<0, 600>{}
		]]
		int rollback_history_steps = 0;

		bool gpu_unavailable_reported = false;
		int rollback_history_floor = 0;
		bool contact_interest = false;
		[[= shared]] std::uint64_t step_index = 0;
		[[= shared]] std::uint64_t observed_step = 0;
		[[= shared]] std::vector<step_snapshot> rollback_ring;
		[[= shared]] id_mapped_collection<joint_definition> joints;
		bool joint_rest_orientations_pending = true;
		std::vector<id> results_ensured_owners;
		std::vector<std::uint32_t> drive_joint_slots;
		std::vector<joint_drive_component> applied_drives;
		std::vector<id> applied_drive_owners;
		std::uint64_t applied_drives_joints_generation = 0;
		std::vector<std::uint8_t> drive_change_marks;
		std::vector<std::vector<joint_drive_change>> drive_change_scan;
		std::vector<joint_drive_change> drive_changes;
		bool drive_changes_full = true;
		[[= shared]] std::uint64_t joints_generation = 1;
		[[= shared]] std::uint64_t joint_inputs_generation = 1;
		std::size_t exclusion_count = 0;
		[[= shared]] std::flat_set<std::pair<std::uint64_t, std::uint64_t>> non_colliding_pairs;
		std::uint64_t non_colliding_generation = 0;
		[[= shared]] id_mapped_collection<muscle_definition> muscles;
		[[= shared]] std::uint64_t muscles_generation = 1;
		[[= shared]] std::uint64_t muscle_inputs_generation = 1;
		[[= shared]] std::vector<convex_hull> hulls;
		std::map<std::vector<std::uint32_t>, std::uint32_t> hull_blocks;
		[[= shared]] std::vector<std::uint32_t> curve_words;
		std::map<std::vector<std::uint32_t>, std::uint32_t> curve_blocks;

		[[= shared]] vbd::solver vbd_solver;
		[[= shared]] vbd::contact_cache contact_cache;
		std::vector<contact_seed> pending_contact_seeds;
		std::vector<body_seed> pending_body_seeds;
		contact_tracker contact_history;
		std::vector<contact_event> contact_events;
		[[= shared]] std::vector<moving_contact> moving_contacts;
		[[= shared]] sleep_counter_table sleep_counters;
		[[= shared]] std::flat_map<id, std::uint32_t> id_to_body_index;
		std::vector<std::pair<id, std::uint32_t>> id_to_body_index_entries;
		[[= shared]] std::uint64_t body_index_generation = 1;
		std::vector<id> gpu_body_owners;
		std::flat_map<id, transform_component> kinematic_step_start;
		std::vector<impulse_request> gpu_pending_impulses;
		std::unordered_map<id, std::uint64_t> gpu_reset_ticks;
		[[= shared]] std::vector<id> reset_bodies;
		std::vector<id> reset_scan_owners;
		[[= shared]] std::uint64_t shape_generation = 1;
		[[= shared]] gpu_tick_plan gpu_plan;
		[[= shared]] interpolation_state interpolation;
		bool gpu_sweep_fold_bailed = false;
		bool gpu_solve_fold_prev = false;
		int gpu_sweep_retry_cooldown = 0;
		int gpu_sweep_retry_backoff = 0;
		int gpu_sweep_calm_frames = 0;
		int gpu_color_cap_resolved = 0;
		int gpu_color_cap_dwell = 0;
		int gpu_color_cap_min = 0;
		std::array<std::uint64_t, vbd::limits.island_convergence_count> island_convergence_totals{};
		std::uint64_t island_convergence_generation = 0;
		int island_convergence_samples = 0;

		[[= shared]] std::vector<std::uint8_t> body_airborne;
		[[= shared]] std::vector<std::uint8_t> body_sleeping;
		std::vector<std::uint32_t> gpu_grounded_bits;

		[[= shared]] vbd::gpu_solver gpu_solver;
	};

	namespace gpu_upload {
		struct upload_scratch {
			std::vector<vbd::body_state> bodies;
			std::vector<vbd::body_scan_entry> body_scan;
			std::vector<mass_properties> body_props;
			std::vector<vbd::velocity_motor_constraint> motors;
			std::vector<vbd::joint_constraint> joints;
			std::vector<std::pair<std::uint32_t, std::uint32_t>> non_colliding_pairs;
			std::vector<vbd::body_collision_filter> body_filters;
			std::vector<vbd::joint_drive_input> joint_inputs;
			std::vector<std::uint32_t> joint_input_slots;
			std::vector<vbd::muscle_constraint> muscles;
			std::vector<vbd::muscle_path_point> muscle_points;
			std::vector<float> muscle_excitations;
			std::vector<std::uint32_t> hull_data;
			std::vector<std::uint32_t> curve_data;
			std::vector<vbd::impulse_constraint> impulses;
		};

		struct body_cache {
			std::vector<id> motion_owners;
			std::vector<id> transform_owners;
			std::vector<id> collision_owners;
			std::uint64_t shape_generation = 0;
			std::size_t hull_count = 0;
			std::vector<vbd::body_scan_entry> rest_scan;
			std::vector<mass_properties> props;
			std::vector<std::uint8_t> has_transform;
			std::vector<std::uint32_t> transform_slot;
			std::vector<std::uint32_t> collision_slot;
			std::vector<std::uint32_t> locked;
			bool valid = false;
		};

		struct [[= system_state<"Physics GPU Upload">{}, = requires_setting<^^physics::data::use_gpu_solver, true>{}, = deferred_system{}]] data {
			std::uint64_t built_generation = 0;
			std::uint64_t uploaded_joints_generation = 0;
			std::uint64_t uploaded_joint_inputs_generation = 0;
			std::uint64_t uploaded_muscles_generation = 0;
			std::uint64_t uploaded_muscle_inputs_generation = 0;
			std::vector<muscle_definition> muscles;
			std::vector<std::uint32_t> muscle_slots;
			std::uint32_t uploaded_muscle_count = 0;
			std::vector<std::uint32_t> hull_data;
			std::vector<std::uint32_t> hull_offsets;
			std::size_t packed_hull_count = 0;
			std::uint64_t hull_generation = 0;
			std::uint32_t uploaded_body_count = 0;
			std::uint32_t uploaded_joint_count = 0;
			bool force_full_joints = false;
			bool joint_inputs_full_pending = true;
			std::vector<joint_definition> joints;
			std::vector<std::uint32_t> joint_slots;
			std::vector<std::uint32_t> joint_drive_slots;
			std::size_t joint_drive_count = 0;
			[[= shared]] std::flat_map<id, std::uint32_t> joint_gpu_slots;
			[[= shared]] std::uint64_t joint_gpu_slots_generation = 0;
			[[= shared]] std::flat_map<id, std::uint32_t> muscle_gpu_slots;
			[[= shared]] std::uint64_t muscle_gpu_slots_generation = 0;
			std::vector<std::pair<id, std::uint32_t>> joint_body_index_entries;
			std::flat_map<id, std::uint32_t> body_index;
			std::vector<std::pair<id, std::uint32_t>> body_index_entries;
			std::vector<std::pair<id, std::uint32_t>> reported_body_index_entries;
			std::vector<std::uint32_t> motor_body_slots;
			std::vector<std::uint32_t> wake_body_slots;
			body_cache cached_bodies;
			std::array<upload_scratch, 3> scratch;
			std::size_t scratch_slot = 0;
		};

		[[= system_run<>{}]]
		auto run(
			data& d,
			shared_view<physics::data> phys,
			channel_write<gpu_upload_report, gpu_upload_payload, vbd::solver_upload> out,
			read<transform_component> transform,
			read<motion_component> motion,
			read<collision_component> collision,
			read<motor_component> motor,
			read<joint_drive_component> drives
		) -> async::task<>;
	}

	struct collision_pair {
		id owner;
		aabb box;
		const transform_component* tc;
		const collision_component* cc;
		const convex_hull* hull;
		std::uint32_t body_index;
		float restitution;
	};

	struct candidate_pair {
		std::uint32_t a;
		std::uint32_t b;
	};

	struct body_build_view {
		std::span<const id> motion_owners;
		std::span<const motion_component> motions;
		std::span<const id> transform_owners;
		std::span<const transform_component> transforms;
		std::span<const id> collision_owners;
		std::span<const collision_component> collisions;
		std::span<const convex_hull> hulls;
		std::span<const std::uint32_t> hull_offsets;
		std::span<const mass_properties> mass_props;
	};

	auto resolve_hull(
		const collision_shape& shape,
		std::span<const convex_hull> hulls
	) -> const convex_hull*;

	auto body_mass_properties(
		const motion_component& mc,
		const collision_shape* shape,
		const convex_hull* hull
	) -> mass_properties;

	auto solver_config_from_settings(
		const data& d
	) -> vbd::solver_config;

	auto trace_body_index(
		const data& d
	) -> std::optional<std::uint32_t>;

	auto trace_body_index(
		shared_view<data> d
	) -> std::optional<std::uint32_t>;

	auto gpu_solver_active(
		const data& d
	) -> bool;

	auto gpu_solver_active(
		shared_view<data> d
	) -> bool;

	auto gpu_solver_driving(
		const data& d
	) -> bool;

	auto gpu_solver_driving(
		shared_view<data> d
	) -> bool;

	auto gpu_solver_frame_info_of(
		const data& d
	) -> gpu_solver_frame_info;

	auto build_mass_properties(
		const body_build_view& view,
		std::vector<mass_properties>& out
	) -> void;

	struct body_scan_fill {
		std::span<vbd::body_scan_entry> entries;
		bool sparse = false;

		auto active(
			std::size_t body_count
		) const -> bool;
		auto filled(
			std::size_t body_index
		) const -> bool;
	};

	auto body_state_of(
		const motion_component& mc,
		const transform_component& tc,
		const mass_properties& props,
		std::uint32_t sleep_counter
	) -> vbd::body_state;

	auto build_body_states(
		const body_build_view& view,
		const sleep_counter_table& sleep_counters,
		std::vector<vbd::body_state>& bodies,
		std::flat_map<id, std::uint32_t>& id_to_body_index,
		std::vector<std::pair<id, std::uint32_t>>& id_to_body_index_entries,
		std::vector<std::uint8_t>& has_transform,
		const body_scan_fill& scan = {}
	) -> bool;

	auto shape_bounds_of(
		const collision_component& cc,
		const transform_component& tc,
		std::span<const convex_hull> hulls,
		std::span<const std::uint32_t> hull_offsets,
		vec3<displacement>& shape_params,
		std::uint32_t& hull_offset
	) -> bounding_box;

	auto rest_max_half_extent(
		const collision_component& cc,
		std::span<const convex_hull> hulls,
		std::span<const std::uint32_t> hull_offsets
	) -> displacement;

	auto write_body_bounds(
		vbd::body_state& b,
		const collision_component& cc,
		std::span<const convex_hull> hulls,
		std::span<const std::uint32_t> hull_offsets
	) -> displacement;

	auto build_body_bounds(
		const body_build_view& view,
		const std::flat_map<id, std::uint32_t>& id_to_body_index,
		std::span<const std::uint8_t> has_transform,
		std::span<vbd::body_state> bodies,
		const body_scan_fill& scan = {}
	) -> void;

	namespace gpu_upload {
		auto cache_matches(
			const body_cache& cache,
			const body_build_view& view,
			std::uint64_t shape_generation,
			std::size_t hull_count
		) -> bool;

		auto refresh_body_cache(
			body_cache& cache,
			const body_build_view& view,
			std::span<const vbd::body_scan_entry> scan,
			std::span<const std::uint8_t> has_transform,
			std::uint64_t shape_generation
		) -> void;

		auto fill_cached_bodies(
			body_cache& cache,
			const body_build_view& view,
			const std::flat_map<id, std::uint32_t>& body_index,
			std::span<const id> reset_bodies,
			const sleep_counter_table& sleep_counters,
			std::vector<vbd::body_state>& bodies,
			std::vector<vbd::body_scan_entry>& scan,
			std::vector<std::uint8_t>& has_transform
		) -> void;
	}

	auto build_joint_constraints(
		std::span<joint_definition> definitions,
		const std::flat_map<id, std::uint32_t>& id_to_body_index,
		std::span<const vbd::body_state> bodies,
		std::vector<vbd::joint_constraint>& out,
		std::vector<std::uint32_t>* definition_slots = nullptr
	) -> void;

	auto build_body_filters(
		std::span<const id> collision_owners,
		std::span<const collision_component> collisions,
		const std::flat_map<id, std::uint32_t>& id_to_body_index,
		std::size_t body_count,
		std::vector<vbd::body_collision_filter>& out
	) -> void;

	auto build_non_colliding_slots(
		const std::flat_set<std::pair<std::uint64_t, std::uint64_t>>& pairs,
		const std::flat_map<id, std::uint32_t>& id_to_body_index,
		std::vector<std::pair<std::uint32_t, std::uint32_t>>& out
	) -> void;

	struct body_slot_cache {
		std::span<const id> body_owners;
		std::span<const std::uint8_t> has_transform;
		std::span<std::uint32_t> slots;
	};

	auto resolve_body_slot(
		const std::flat_map<id, std::uint32_t>& id_to_body_index,
		const body_slot_cache& cache,
		std::size_t i,
		id owner
	) -> std::optional<std::uint32_t>;

	auto build_motor_constraints(
		std::span<const motor_input> motors,
		const std::flat_map<id, std::uint32_t>& id_to_body_index,
		std::span<const std::uint8_t> body_airborne,
		std::span<vbd::body_state> bodies,
		std::vector<vbd::velocity_motor_constraint>& out,
		const body_slot_cache& cache = {},
		const body_scan_fill& scan = {}
	) -> void;

	auto apply_joint_drive(
		joint_definition& jd,
		const joint_drive_component& drive
	) -> void;

	auto apply_muscle_excitation(
		muscle_definition& md,
		const muscle_component& muscle
	) -> bool;

	auto copy_joints_with_inputs(
		shared_view<data> phys,
		read<joint_drive_component>& drives,
		std::vector<joint_definition>& out
	) -> void;

	auto build_muscle_constraints(
		std::span<const muscle_definition> definitions,
		const std::flat_map<id, std::uint32_t>& id_to_body_index,
		std::vector<vbd::muscle_constraint>& out,
		std::vector<vbd::muscle_path_point>& out_points,
		std::vector<std::uint32_t>* definition_slots = nullptr
	) -> void;

	auto pack_gpu_hulls(
		std::span<const convex_hull> hulls,
		std::vector<std::uint32_t>& out_data,
		std::vector<std::uint32_t>& out_offsets
	) -> void;

	[[= system_init{}]]
	auto init(
		context& ctx,
		std::optional<shared_view<gpu::context::data>> gpu_s,
		data& d
	) -> async::task<>;

	[[
		= system_run<>{},
		= runs_after_optional<^^gpu::context::data>{}
	]]
	auto prepare(
		context& ctx,
		data& d,
		channel_write<interpolation_state> interp_out,
		set_request_read set_requests_in,
		channel_write<component_events<transform_component>, component_events<motion_component>, component_events<collision_component>> events_out,
		write<joint_spec> specs,
		write<muscle_spec> muscle_specs,
		read<muscle_component> muscles,
		read<joint_drive_component> drives,
		read<kinematic_target_component> targets,
		read<collision_exclusion> exclusions,
		write<transform_component> transform,
		write<motion_component> motion,
		write<collision_component> collision
	) -> async::task<>;

	[[= system_run<1>{}]]
	auto ensure_results(
		context& ctx,
		data& d,
		write<collision_component> collision,
		read<collision_result_component> results
	) -> async::task<>;

	[[= system_run<2>{}]]
	auto integrate(
		context& ctx,
		data& d,
		channel_read<impulse_request, reset_physics_request, solver_seed_request, rollback_request, rollback_history_request, contact_interest_request, gpu_upload_report> requests_in,
		channel_write<gpu_solver_frame_info> solver_out,
		channel_write<contact_event> contacts_out,
		write<transform_component> transform,
		write<motion_component> motion,
		read<motor_component> motor,
		write<collision_component> collision,
		write<collision_result_component> results,
		write<hull_definition> hull_definitions
	) -> async::task<>;

	[[= system_frame{}, = requires_setting<^^data::use_gpu_solver, true>{}]]
	auto frame(
		context& ctx,
		std::optional<shared_view<gpu::context::data>> gpu_s,
		data& d,
		channel_read<vbd::solver_upload> uploads_in,
		channel_write<gpu_solver_frame_info> frame_out,
		channel_write<gpu::render_pass_request> pass_out
	) -> async::task<>;

	auto create_joint(
		data& d,
		id owner,
		const joint_definition& def
	) -> void;

	auto remove_joint(
		data& d,
		id owner
	) -> void;

	auto query_transform(
		shared_view<data> d,
		id entity_id
	) -> std::optional<transform_snapshot>;

	auto is_airborne(
		shared_view<data> d,
		id entity_id
	) -> bool;

	auto is_sleeping(
		shared_view<data> d,
		id entity_id
	) -> bool;

	template <std::meta::info Member>
	auto set_request_target(
		id target,
		write<transform_component>& transform,
		write<motion_component>& motion,
		write<collision_component>& collision
	) -> auto*;

	template <typename T>
	auto publish_component_events(
		const write<T>& components,
		const channel_write<component_events<transform_component>, component_events<motion_component>, component_events<collision_component>> events_out
	) -> void;

	auto apply_set_requests(
		data& d,
		const set_request_read& requests,
		write<transform_component>& transform,
		write<motion_component>& motion,
		write<collision_component>& collision
	) -> void;

	auto apply_kinematic_targets(
		read<kinematic_target_component>& targets,
		write<transform_component>& transform,
		write<motion_component>& motion,
		std::flat_map<id, transform_component>& step_start,
		time_t<float, seconds> dt
	) -> void;

	auto apply_kinematic_target(
		id owner,
		const kinematic_target_component& target,
		transform_component* tc,
		motion_component* mc,
		std::flat_map<id, transform_component>& step_start,
		time_t<float, seconds> dt
	) -> void;

	auto collect_collision_objects(
		write<transform_component>& transform,
		write<collision_component>& collision,
		write<motion_component>& motion,
		const std::flat_map<id, std::uint32_t>& id_to_body_index,
		std::span<const convex_hull> hulls
	) -> std::vector<collision_pair>;

	auto non_colliding_pairs_of(
		std::span<const joint_definition> joints,
		read<collision_exclusion>& exclusions
	) -> std::flat_set<std::pair<std::uint64_t, std::uint64_t>>;

	auto build_pair_set(
		std::vector<collision_pair>& objects,
		const std::flat_set<std::pair<std::uint64_t, std::uint64_t>>& jointed_pairs,
		gap sweep_margin,
		std::size_t chunks_per_worker
	) -> std::vector<candidate_pair>;

	auto pair_set_valid(
		std::span<const collision_pair> objects,
		length max_travel
	) -> bool;

	auto add_scene_contacts_to_solver(
		vbd::solver& solver,
		vbd::contact_cache& contact_cache,
		std::span<const collision_pair> objects,
		std::span<const candidate_pair> candidates,
		vbd::time_step sub_dt,
		write<collision_result_component>& results,
		std::span<std::uint8_t> body_airborne,
		std::size_t chunks_per_worker
	) -> void;

	template <access_mode Transform, access_mode Motion>
	auto gather_step_inputs(
		read<motor_component>& motor,
		access<transform_component, Transform>& transform,
		access<motion_component, Motion>& motion,
		std::span<const impulse_request> impulses
	) -> step_inputs;

	auto apply_step_inputs(
		const step_inputs& inputs,
		data& d,
		write<transform_component>& transform,
		write<motion_component>& motion,
		std::span<const mass_properties> props
	) -> void;

	auto step_all_asleep(
		const step_inputs& inputs,
		const data& d,
		write<motion_component>& motion
	) -> bool;

	auto gpu_world_quiescent(
		const step_inputs& inputs,
		const data& d,
		write<motion_component>& motion
	) -> bool;

	[[nodiscard]] auto history_steps(
		const data& d
	) -> std::size_t;

	auto snapshot_step(
		data& d,
		write<transform_component>& transform,
		write<motion_component>& motion,
		const step_inputs& inputs
	) -> void;

	auto restore_step(
		data& d,
		const step_snapshot& snap,
		write<transform_component>& transform,
		write<motion_component>& motion
	) -> void;

	auto rollback(
		data& d,
		const rollback_request& request,
		write<transform_component>& transform,
		write<motion_component>& motion,
		write<collision_component>& collision,
		write<collision_result_component>& results
	) -> void;

	auto update_vbd(
		int steps,
		data& d,
		write<transform_component>& transform,
		write<motion_component>& motion,
		write<collision_component>& collision,
		write<collision_result_component>& results,
		std::span<const step_inputs> per_step
	) -> void;

	auto update_vbd_gpu(
		int steps,
		data& d,
		write<transform_component>& transform,
		write<motion_component>& motion,
		write<collision_result_component>& results,
		const step_inputs& inputs,
		std::span<const rollback_request> rollbacks,
		std::span<const gpu_upload_report> reports,
		channel_write<gpu_solver_frame_info> frame_info_out,
		bool reset,
		bool quiescent
	) -> void;
}

template <gse::access_mode Transform, gse::access_mode Motion>
auto gse::physics::gather_step_inputs(read<motor_component>& motor, access<transform_component, Transform>& transform, access<motion_component, Motion>& motion, const std::span<const impulse_request> impulses) -> step_inputs {
	step_inputs inputs;

	const auto motor_ids = motor.owner_ids();
	inputs.motors.reserve(motor.size());
	for (std::size_t i = 0; i < motor.size(); ++i) {
		inputs.motors.push_back({ .owner = motor_ids[i], .motor = motor[i] });
	}

	const auto motion_ids = motion.owner_ids();
	for (std::size_t i = 0; i < motion.size(); ++i) {
		const auto& mc = motion[i];
		if (!is_kinematic(mc)) {
			continue;
		}
		const auto* tc = transform.find(motion_ids[i]);
		if (!tc) {
			continue;
		}
		inputs.kinematics.push_back({
			.owner = motion_ids[i],
			.start = *tc,
			.velocity = mc.current_velocity,
			.angular_velocity = mc.angular_velocity,
		});
	}

	inputs.impulses.assign(impulses.begin(), impulses.end());
	return inputs;
}