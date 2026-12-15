module gse.fluid:pbf_impl;

import gse.assert;
import gse.concurrency;
import gse.containers;
import gse.core;
import gse.ecs;
import gse.gpu;
import gse.gpu_record;
import gse.math;
import gse.meta;
import gse.physics;
import gse.time;
import std;

import :pbf;
import :sdf;
import :trace;

namespace gse::fluid {
	struct [[= shaders::shader_struct]] pbf_body {
		std::uint32_t role;
		std::uint32_t adopt;
		std::uint32_t gravity;
		std::uint32_t immersed;
		vec3<position> center;
		quat orientation;
		vec3<length> half_extents;
		vec3<velocity> linear_velocity;
		vec3<angular_velocity> spin;
		mass mass;
		vec3<inverse_inertia> inverse_inertia;
		std::uint32_t shape;
		length radius;
	};

	struct [[= shaders::shader_struct]] pbf_body_load {
		std::uint32_t tick;
		vec3<position> center;
		quat orientation;
		vec3<velocity> linear_velocity;
		vec3<angular_velocity> spin;
		vec3<impulse> linear_impulse;
		vec3<angular_impulse> angular_impulse;
	};

	struct [[= shaders::shader_struct]] pbf_listing {
		std::uint32_t drift;
		std::uint32_t builds;
		std::uint32_t overflowed;
		std::uint32_t listed_peak;
		std::uint32_t drift_peak;
	};

	struct [[= shaders::shader_struct]] pbf_push_constants {
		std::uint32_t grid_x;
		std::uint32_t grid_y;
		std::uint32_t grid_z;
		std::uint32_t walls;
		std::uint32_t tick;
		std::uint32_t row_base;
		std::uint32_t slot_count;
		std::uint32_t field_x;
		std::uint32_t field_y;
		std::uint32_t field_z;
		length_t<float, meters> field_cell;
		length_t<float, meters> spacing;
		length_t<float, meters> smoothing;
		time_t<float, seconds> dt;
		acceleration_t<float, meters_per_second_squared> gravity;
		length_t<float, meters> min_x;
		length_t<float, meters> min_y;
		length_t<float, meters> min_z;
		length_t<float, meters> max_x;
		length_t<float, meters> max_y;
		length_t<float, meters> max_z;
		float boundary_scale;
		float relaxation;
		float tensile;
		float density_scale;
		float length_scale;
		std::uint32_t body_count;
		std::uint32_t substep;
		std::uint32_t tick_offset;
		std::uint32_t body_row_base;
		time_t<float, seconds> tick_dt;
		float body_relaxation;
		length_t<float, meters> listed_skin;
		std::uint32_t listed_capacity;
		std::uint32_t listed_stride;
		float friction;
	};

	struct pbf_bindings {
		shaders::ssbo_readwrite<vec4f> positions;
		shaders::ssbo_readwrite<vec4f> predicted;
		shaders::ssbo_readwrite<vec4f> velocities;
		shaders::ssbo_readwrite<vec4f> sorted_predicted;
		shaders::ssbo_readwrite<vec4f> sorted_velocities;
		shaders::ssbo_readwrite<vec4f> deltas;
		shaders::ssbo_readonly<std::uint32_t> liquid_slots;
		shaders::ssbo_readwrite<float> lambdas;
		shaders::ssbo_readwrite<std::uint32_t> cell_of;
		shaders::ssbo_readwrite<std::uint32_t> cell_counts;
		shaders::ssbo_readwrite<std::uint32_t> cell_offsets;
		shaders::ssbo_readwrite<std::uint32_t> cell_particles;
		shaders::ssbo_readwrite<std::uint32_t> column_tops;
		shaders::ssbo_readwrite<pbf_stats_row> stats;
		shaders::ssbo_readonly<pbf_liquid> liquids;
		shaders::ssbo_readonly<float> boundary_distance;
		shaders::ssbo_readonly<float> boundary_fraction;
		shaders::ssbo_readonly<pbf_body> bodies;
		shaders::ssbo_readwrite<vec4f> body_deltas;
		shaders::ssbo_readwrite<vec4f> body_push;
		shaders::ssbo_readwrite<pbf_body_load> body_loads;
		shaders::ssbo_readwrite<pbf_body_state> body_state;
		shaders::ssbo_readwrite<std::uint32_t> control;
		shaders::ssbo_readwrite<vec4f> fraction_gradients;
		shaders::ssbo_readwrite<std::uint32_t> block_sums;
		shaders::ssbo_readwrite<std::uint32_t> neighbours;
		shaders::ssbo_readwrite<vec4f> listed;
		shaders::ssbo_readwrite<pbf_listing> listing;
	};

	using pbf_pass = gpu::specs<
		gpu::types<type_pack<fluid_control_words, pbf_liquid, pbf_stats_row, pbf_body, pbf_body_load, pbf_body_state, pbf_listing>>,
		gpu::bindings<pbf_bindings>,
		gpu::push_constant<pbf_push_constants>,
		gpu::helpers<"Fluid/fluid_control", "Fluid/body_footprint", "Fluid/region_leaving", "Fluid/pbf_common">
	>;

	template <fixed_string BodyPath>
	using pbf_compute = gpu::compute_entry<
		gpu::body_path<BodyPath>,
		pbf_pass,
		gpu::threads<64>
	>;

	using predict_entry = pbf_compute<"Fluid/pbf_predict">;
	using scatter_entry = pbf_compute<"Fluid/pbf_scatter">;
	using sort_entry = pbf_compute<"Fluid/pbf_sort">;
	using gather_entry = pbf_compute<"Fluid/pbf_gather">;
	using neighbours_entry = pbf_compute<"Fluid/pbf_neighbours">;
	using lambda_entry = pbf_compute<"Fluid/pbf_lambda">;
	using delta_entry = pbf_compute<"Fluid/pbf_delta">;
	using apply_entry = pbf_compute<"Fluid/pbf_apply">;
	using velocity_entry = pbf_compute<"Fluid/pbf_velocity">;
	using viscosity_entry = pbf_compute<"Fluid/pbf_viscosity">;
	using stats_clear_entry = pbf_compute<"Fluid/pbf_stats_clear">;
	using stats_entry = pbf_compute<"Fluid/pbf_stats">;
	using stats_columns_entry = pbf_compute<"Fluid/pbf_stats_columns">;
	using speed_entry = pbf_compute<"Fluid/pbf_speed">;
	using scan_blocks_entry = pbf_compute<"Fluid/pbf_scan_blocks">;
	using offset_entry = pbf_compute<"Fluid/pbf_offset">;

	constexpr std::uint32_t scan_block_cells = 256;

	using scan_entry = gpu::compute_entry<
		gpu::body_path<"Fluid/pbf_scan">,
		pbf_pass,
		gpu::threads<scan_block_cells>
	>;

	using body_predict_entry = pbf_compute<"Fluid/pbf_body_predict">;
	using body_speed_entry = pbf_compute<"Fluid/pbf_body_speed">;

	using body_pairs_entry = gpu::compute_entry<
		gpu::body_path<"Fluid/pbf_body_pairs">,
		pbf_pass,
		gpu::helpers<"VBDPhysics/box_sat">,
		gpu::threads<64>
	>;

	using body_solve_entry = gpu::compute_entry<
		gpu::body_path<"Fluid/pbf_body_solve">,
		pbf_pass,
		gpu::threads<256>
	>;

	using body_commit_entry = gpu::compute_entry<
		gpu::body_path<"Fluid/pbf_body_commit">,
		pbf_pass,
		gpu::threads<256>
	>;

	using pbf_args = gpu::binding_args<pbf_bindings>;

	constexpr double poly6_diffusion_scale = 22.0;
	constexpr double measured_stable_smoothing = 1.1;
	constexpr float relaxation = 1.0e-2f;
	constexpr float tensile = 1.0e-3f;
	constexpr float density_scale = 1.0e4f;
	constexpr float length_scale = 1.0e6f;
	constexpr std::uint32_t untouched_top = 0xFFFFFFFFu;
	constexpr float body_relaxation = 1.0f;
	constexpr double smoothing_reach = 2.0;
	constexpr double listed_skin = 0.2;
	constexpr std::uint32_t listed_capacity = 96;
	constexpr std::uint32_t unbounded_drift = std::bit_cast<std::uint32_t>(std::numeric_limits<float>::infinity());
	constexpr std::size_t drift_offset = std::meta::offset_of(^^pbf_listing::drift).bytes;
	constexpr std::uint32_t periodic_walls = 1u;
	constexpr std::uint32_t leaving_walls = 2u;

	auto lattice_kernel_sum() -> double;

	auto lattice_count(
		position_t<double> from,
		position_t<double> to,
		length_t<double> spacing
	) -> std::uint32_t;

	auto tank_steps(
		const fluid_tank& tank,
		fluid_quality quality
	) -> pbf_steps;

	auto push_constants_of(
		const fluid_tank& tank,
		const pbf_grid& grid,
		const boundary_grid& field,
		length_t<double> field_cell,
		std::uint32_t slots,
		std::uint64_t tick,
		const pbf_steps& steps,
		float friction
	) -> pbf_push_constants;

	auto load_ring_bytes() -> std::size_t;

	template <typename Buffers>
	auto args_of(
		const Buffers& b,
		const gpu::buffer& body_buffer
	) -> pbf_args;

	template <typename Entry>
	auto dispatch_particles(
		gpu::recording_context& rec,
		const pbf_push_constants& pc,
		const pbf_args& args,
		const gpu::buffer& control
	) -> void;
}

auto gse::fluid::smoothing_radius(const length_t<double> spacing) -> length_t<double> {
	return spacing * smoothing_reach;
}

auto gse::fluid::boundary_cell(const length_t<double> spacing) -> length_t<double> {
	return spacing * 0.5;
}

auto gse::fluid::lattice_kernel_sum() -> double {
	const double reach = smoothing_reach;
	const auto steps = static_cast<int>(std::ceil(reach));
	const double scale = 315.0 / (64.0 * std::numbers::pi) / (reach * reach * reach);
	double sum = 0.0;
	for (int k = -steps; k <= steps; ++k) {
		for (int j = -steps; j <= steps; ++j) {
			for (int i = -steps; i <= steps; ++i) {
				const double u2 = static_cast<double>(i * i + j * j + k * k) / (reach * reach);
				if (u2 < 1.0) {
					sum += scale * (1.0 - u2) * (1.0 - u2) * (1.0 - u2);
				}
			}
		}
	}
	return sum;
}

auto gse::fluid::boundary_calibration() -> double {
	const double reach = smoothing_reach;
	const auto steps = static_cast<int>(std::ceil(reach));
	double behind = 0.0;
	double whole = 0.0;
	for (int k = -steps; k <= steps; ++k) {
		for (int j = -steps; j <= steps; ++j) {
			for (int i = -steps; i <= steps; ++i) {
				const double u2 = static_cast<double>(i * i + j * j + k * k) / (reach * reach);
				if (u2 >= 1.0) {
					continue;
				}
				const double weight = (1.0 - u2) * (1.0 - u2) * (1.0 - u2);
				whole += weight;
				if (i < 0) {
					behind += weight;
				}
			}
		}
	}
	const length_t<double> spacing = meters(1.0);
	return behind / whole / half_space_fraction(spacing * 0.5, smoothing_radius(spacing));
}

auto gse::fluid::particle_volume(const length_t<double> spacing) -> volume_t<double> {
	return spacing * spacing * spacing / lattice_kernel_sum();
}

auto gse::fluid::steps_of(const fluid_quality quality) -> pbf_steps {
	switch (quality) {
		case fluid_quality::balanced:
			return { .substeps = 16, .iterations = 4 };
		case fluid_quality::fast:
			return { .substeps = 8, .iterations = 2 };
		case fluid_quality::reference:
			break;
	}
	return {};
}

auto gse::fluid::tank_steps(const fluid_tank& tank, const fluid_quality quality) -> pbf_steps {
	const pbf_steps chosen = steps_of(quality);
	return {
		.substeps = tank.substeps.value_or(chosen.substeps),
		.iterations = tank.iterations.value_or(chosen.iterations),
	};
}

auto gse::fluid::substep(const pbf_steps& steps) -> time_t<double> {
	return system_clock::fixed_dt<time_t<double>>() / static_cast<double>(steps.substeps);
}

auto gse::fluid::viscosity_smoothing(const dynamic_viscosity_t<double> viscosity, const density_t<double> rest_density, const length_t<double> spacing, const pbf_steps& steps) -> double {
	const length_t<double> h = smoothing_radius(spacing);
	return poly6_diffusion_scale * (viscosity / rest_density) * substep(steps) / (h * h);
}

auto gse::fluid::stable_viscosity(const density_t<double> rest_density) -> dynamic_viscosity_t<double> {
	const dynamic_viscosity_t<double> reference = pascal_seconds(1.0);
	return reference * (measured_stable_smoothing / viscosity_smoothing(
		reference,
		rest_density,
		fluid_tank{}.spacing,
		steps_of(fluid_quality::reference)
	));
}

auto gse::fluid::lattice_count(const position_t<double> from, const position_t<double> to, const length_t<double> spacing) -> std::uint32_t {
	return static_cast<std::uint32_t>(std::floor((to - from) / spacing + 1e-9));
}

auto gse::fluid::seed_lattice(pbf_scene& scene, const fluid_block& block, const std::uint32_t slot) -> std::uint32_t {
	const length_t<double> spacing = scene.tank.spacing;
	const std::uint32_t nx = lattice_count(block.min.x(), block.max.x(), spacing);
	const std::uint32_t ny = lattice_count(block.min.y(), block.max.y(), spacing);
	const std::uint32_t nz = lattice_count(block.min.z(), block.max.z(), spacing);

	for (std::uint32_t k = 0; k < nz; ++k) {
		for (std::uint32_t j = 0; j < ny; ++j) {
			for (std::uint32_t i = 0; i < nx; ++i) {
				const position_t<double> x = block.min.x() + spacing * (static_cast<double>(i) + 0.5);
				const position_t<double> y = block.min.y() + spacing * (static_cast<double>(j) + 0.5);
				const position_t<double> z = block.min.z() + spacing * (static_cast<double>(k) + 0.5);
				scene.positions.push_back(vec4f(
					static_cast<float>(x.as<meters>()),
					static_cast<float>(y.as<meters>()),
					static_cast<float>(z.as<meters>()),
					0.f
				));
				scene.slots.push_back(slot);
			}
		}
	}
	return nx * ny * nz;
}

auto gse::fluid::push_constants_of(const fluid_tank& tank, const pbf_grid& grid, const boundary_grid& field, const length_t<double> field_cell, const std::uint32_t slots, const std::uint64_t tick, const pbf_steps& steps, const float friction) -> pbf_push_constants {
	return {
		.grid_x = grid.x,
		.grid_y = grid.y,
		.grid_z = grid.z,
		.walls = (tank.depth == depth_boundary::periodic ? periodic_walls : 0u) | (tank.border == region_border::exchanging ? leaving_walls : 0u),
		.tick = static_cast<std::uint32_t>(tick),
		.row_base = static_cast<std::uint32_t>(tick % pbf.ring_ticks) * pbf.liquid_slots,
		.slot_count = slots,
		.field_x = field.x,
		.field_y = field.y,
		.field_z = field.z,
		.field_cell = quantity_cast<length_t<float, meters>>(field_cell),
		.spacing = quantity_cast<length_t<float, meters>>(tank.spacing),
		.smoothing = quantity_cast<length_t<float, meters>>(smoothing_radius(tank.spacing)),
		.dt = quantity_cast<time_t<float, seconds>>(substep(steps)),
		.gravity = quantity_cast<acceleration_t<float, meters_per_second_squared>>(
			-vbd::gravity_magnitude()
		),
		.min_x = quantity_cast<length_t<float, meters>>(tank.min.x()),
		.min_y = quantity_cast<length_t<float, meters>>(tank.min.y()),
		.min_z = quantity_cast<length_t<float, meters>>(tank.min.z()),
		.max_x = quantity_cast<length_t<float, meters>>(tank.max.x()),
		.max_y = quantity_cast<length_t<float, meters>>(tank.max.y()),
		.max_z = quantity_cast<length_t<float, meters>>(tank.max.z()),
		.boundary_scale = static_cast<float>(boundary_calibration()),
		.relaxation = relaxation,
		.tensile = tensile,
		.density_scale = density_scale,
		.length_scale = length_scale,
		.body_count = 0,
		.substep = 0,
		.tick_offset = 0,
		.body_row_base = static_cast<std::uint32_t>(tick % pbf.ring_ticks) * pbf.body_slots,
		.tick_dt = system_clock::fixed_dt<time_t<float, seconds>>(),
		.body_relaxation = body_relaxation,
		.listed_skin = quantity_cast<length_t<float, meters>>(
			smoothing_radius(tank.spacing) * listed_skin
		),
		.listed_capacity = listed_capacity,
		.listed_stride = pbf.particle_budget,
		.friction = friction,
	};
}

auto gse::fluid::load_ring_bytes() -> std::size_t {
	return static_cast<std::size_t>(pbf.ring_ticks) * pbf.body_slots * sizeof(pbf_body_load);
}

template <typename Entry>
auto gse::fluid::dispatch_particles(gpu::recording_context& rec, const pbf_push_constants& pc, const pbf_args& args, const gpu::buffer& control) -> void {
	rec.push_bindings<Entry>(pc, args);
	rec.dispatch_indirect(control, control_groups_offset);
}

auto gse::fluid::pbf_solver::seed(const shared_view<gpu::context::data> gpu_s, const pbf_scene& scene, const fluid_quality quality, const float friction) -> void {
	const fluid_tank& tank = scene.tank;
	const pbf_steps steps = tank_steps(tank, quality);
	gpu::device& device = *gpu_s.device;
	const length_t<double> h = smoothing_radius(tank.spacing);
	const pbf_grid grid{
		.x = static_cast<std::uint32_t>(std::ceil((tank.max.x() - tank.min.x()) / h)),
		.y = static_cast<std::uint32_t>(std::ceil((tank.max.y() - tank.min.y()) / h)),
		.z = static_cast<std::uint32_t>(std::ceil((tank.max.z() - tank.min.z()) / h)),
	};
	const std::uint32_t cells = grid.x * grid.y * grid.z;
	const auto particles = static_cast<std::uint32_t>(scene.positions.size());

	assert(
		cells <= pbf.cell_budget,
		"fluid tank needs {} grid cells, over the budget of {}",
		cells,
		pbf.cell_budget
	);
	assert(
		particles <= pbf.particle_budget,
		"fluid scene seeds {} particles, over the budget of {}",
		particles,
		pbf.particle_budget
	);
	assert(
		scene.liquids.size() <= pbf.liquid_slots,
		"fluid scene holds {} liquids, over the {} slots",
		scene.liquids.size(),
		pbf.liquid_slots
	);
	assert(
		steps.substeps >= 1 && steps.iterations >= 1,
		"a fluid tank steps {} substeps of {} iterations a tick, and needs at least one of each",
		steps.substeps,
		steps.iterations
	);
	if (tank.depth == depth_boundary::periodic) {
		assert(
			grid.z >= 3,
			"a periodic fluid tank needs a depth of at least three smoothing radii, so a cell never neighbours itself"
		);
		assert(
			std::abs(((tank.max.z() - tank.min.z()) / h) - static_cast<double>(grid.z)) < 1e-6,
			"a periodic fluid tank depth must be a whole number of smoothing radii"
		);
	}

	constexpr gpu::buffer_usage storage_dst{ gpu::buffer_flag::storage, gpu::buffer_flag::transfer_dst };
	constexpr gpu::buffer_usage storage_src_dst = storage_dst | gpu::buffer_flag::transfer_src;
	const auto create = [&](const std::size_t size, const std::size_t stride, const std::string_view tag) {
		return device.create_buffer(
			{
				.size = size,
				.stride = stride,
				.usage = storage_src_dst,
				.writable = true,
				.device_local = true,
			},
			tag
		);
	};
	const auto stage = [&](const std::size_t size, const std::string_view tag) {
		return device.create_buffer(
			{
				.size = size,
				.usage = { gpu::buffer_flag::storage, gpu::buffer_flag::transfer_src },
			},
			tag
		);
	};

	const std::size_t particle_vectors = pbf.particle_budget * sizeof(vec4f);
	const std::size_t particle_words = pbf.particle_budget * sizeof(std::uint32_t);
	const std::size_t cell_words = pbf.cell_budget * sizeof(std::uint32_t);
	const std::size_t stats_bytes = pbf.ring_ticks * pbf.liquid_slots * sizeof(pbf_stats_row);
	const std::size_t field_bytes = scene.boundary.fraction.size() * sizeof(float);

	buffers storage{
		.positions = create(particle_vectors, sizeof(vec4f), "fluid.positions"),
		.predicted = create(particle_vectors, sizeof(vec4f), "fluid.predicted"),
		.velocities = create(particle_vectors, sizeof(vec4f), "fluid.velocities"),
		.sorted_predicted = create(particle_vectors, sizeof(vec4f), "fluid.sorted_predicted"),
		.sorted_velocities = create(particle_vectors, sizeof(vec4f), "fluid.sorted_velocities"),
		.deltas = create(particle_vectors, sizeof(vec4f), "fluid.deltas"),
		.liquid_slots = create(particle_words, sizeof(std::uint32_t), "fluid.liquid_slots"),
		.lambdas = create(particle_words, sizeof(float), "fluid.lambdas"),
		.cell_of = create(particle_words, sizeof(std::uint32_t), "fluid.cell_of"),
		.cell_counts = create(cell_words, sizeof(std::uint32_t), "fluid.cell_counts"),
		.cell_offsets = create(cell_words, sizeof(std::uint32_t), "fluid.cell_offsets"),
		.cell_particles = create(particle_words, sizeof(std::uint32_t), "fluid.cell_particles"),
		.column_tops = create(
			cell_words * pbf.liquid_slots,
			sizeof(std::uint32_t),
			"fluid.column_tops"
		),
		.stats = create(stats_bytes, sizeof(pbf_stats_row), "fluid.stats"),
		.liquids = create(
			pbf.liquid_slots * sizeof(pbf_liquid),
			sizeof(pbf_liquid),
			"fluid.liquids"
		),
		.boundary_distance = create(field_bytes, sizeof(float), "fluid.boundary_distance"),
		.boundary_fraction = create(field_bytes, sizeof(float), "fluid.boundary_fraction"),
		.body_deltas = create(particle_vectors, sizeof(vec4f), "fluid.body_deltas"),
		.body_push = create(particle_vectors, sizeof(vec4f), "fluid.body_push"),
		.body_loads = create(load_ring_bytes(), sizeof(pbf_body_load), "fluid.body_loads"),
		.body_state = create(
			pbf.body_slots * sizeof(pbf_body_state),
			sizeof(pbf_body_state),
			"fluid.body_state"
		),
		.control = device.create_buffer(
			{
				.size = control_bytes,
				.stride = sizeof(std::uint32_t),
				.usage = { gpu::buffer_flag::storage, gpu::buffer_flag::indirect, gpu::buffer_flag::transfer_dst, gpu::buffer_flag::transfer_src },
				.writable = true,
				.device_local = true,
			},
			"fluid.control"
		),
		.fraction_gradients = create(particle_vectors, sizeof(vec4f), "fluid.fraction_gradients"),
		.block_sums = create(
			gpu::group_count<scan_entry>(pbf.cell_budget).x() * sizeof(std::uint32_t),
			sizeof(std::uint32_t),
			"fluid.block_sums"
		),
		.neighbours = create(
			particle_words * listed_capacity,
			sizeof(std::uint32_t),
			"fluid.neighbours"
		),
		.listed = create(particle_vectors, sizeof(vec4f), "fluid.listed"),
		.listing = create(sizeof(pbf_listing), sizeof(pbf_listing), "fluid.listing"),
	};

	seed_upload upload{
		.positions = stage(particle_vectors, "fluid.seed_positions"),
		.liquid_slots = stage(particle_words, "fluid.seed_liquid_slots"),
		.liquids = stage(pbf.liquid_slots * sizeof(pbf_liquid), "fluid.seed_liquids"),
		.boundary_distance = stage(field_bytes, "fluid.seed_boundary_distance"),
		.boundary_fraction = stage(field_bytes, "fluid.seed_boundary_fraction"),
		.control = stage(control_bytes, "fluid.seed_control"),
	};
	std::array<std::uint32_t, control_words.fluid_control_size> control{};
	control[control_words.fluid_control_groups] = gpu::group_count<predict_entry>(particles).x();
	control[control_words.fluid_control_groups_y] = 1;
	control[control_words.fluid_control_groups_z] = 1;
	control[control_words.fluid_control_count] = particles;
	upload.control.host_write(control.data(), sizeof(control));
	upload.positions.host_zero();
	upload.positions.host_write(scene.positions.data(), scene.positions.size() * sizeof(vec4f));
	upload.liquid_slots.host_write(scene.slots.data(), scene.slots.size() * sizeof(std::uint32_t));
	upload.boundary_distance.host_write(scene.boundary.distance.data(), field_bytes);
	upload.boundary_fraction.host_write(scene.boundary.fraction.data(), field_bytes);

	const volume_t<double> volume = particle_volume(tank.spacing);
	std::array<pbf_liquid, pbf.liquid_slots> table{};
	for (std::size_t slot = 0; slot < scene.liquids.size(); ++slot) {
		const pbf_liquid_slot& liquid = scene.liquids[slot];
		const double smoothing = viscosity_smoothing(
			liquid.viscosity,
			liquid.rest_density,
			tank.spacing,
			steps
		);
		assert(
			smoothing <= measured_stable_smoothing,
			"liquid {} smooths velocity by {} a substep at a particle spacing of {} and {} substeps a tick, over the stable limit of {}",
			liquid.liquid,
			smoothing,
			tank.spacing,
			steps.substeps,
			measured_stable_smoothing
		);
		table[slot] = {
			.rest_density = quantity_cast<density_t<float, kilograms_per_cubic_meter>>(
				liquid.rest_density
			),
			.particle_mass = quantity_cast<mass_t<float, kilograms>>(liquid.rest_density * volume),
			.viscosity_smoothing = static_cast<float>(smoothing),
		};
	}
	upload.liquids.host_write(table.data(), sizeof(table));

	m_live.emplace(live{
		.shaders = {
			.predict = gpu::build_compute_program(device, predict_entry::pod),
			.scan = gpu::build_compute_program(device, scan_entry::pod),
			.scan_blocks = gpu::build_compute_program(device, scan_blocks_entry::pod),
			.offset = gpu::build_compute_program(device, offset_entry::pod),
			.scatter = gpu::build_compute_program(device, scatter_entry::pod),
			.sort = gpu::build_compute_program(device, sort_entry::pod),
			.gather = gpu::build_compute_program(device, gather_entry::pod),
			.neighbours = gpu::build_compute_program(device, neighbours_entry::pod),
			.lambda = gpu::build_compute_program(device, lambda_entry::pod),
			.delta = gpu::build_compute_program(device, delta_entry::pod),
			.apply = gpu::build_compute_program(device, apply_entry::pod),
			.velocity = gpu::build_compute_program(device, velocity_entry::pod),
			.viscosity = gpu::build_compute_program(device, viscosity_entry::pod),
			.stats_clear = gpu::build_compute_program(device, stats_clear_entry::pod),
			.stats = gpu::build_compute_program(device, stats_entry::pod),
			.stats_columns = gpu::build_compute_program(device, stats_columns_entry::pod),
			.body_predict = gpu::build_compute_program(device, body_predict_entry::pod),
			.body_solve = gpu::build_compute_program(device, body_solve_entry::pod),
			.body_pairs = gpu::build_compute_program(device, body_pairs_entry::pod),
			.body_commit = gpu::build_compute_program(device, body_commit_entry::pod),
			.speed = gpu::build_compute_program(device, speed_entry::pod),
			.body_speed = gpu::build_compute_program(device, body_speed_entry::pod),
		},
		.storage = std::move(storage),
		.marks = {
			.listing = find_or_generate_id("fluid::pbf::listing"),
			.solve = find_or_generate_id("fluid::pbf::solve"),
			.speed = find_or_generate_id("fluid::pbf::speed"),
			.stats = find_or_generate_id("fluid::pbf::stats"),
			.finish = find_or_generate_id("fluid::pbf::finish"),
		},
		.upload = std::move(upload),
		.readback = gpu_s.render_graph->create_readback_channel(
			stats_bytes,
			"fluid.stats_readback"
		),
		.body_upload = gpu_s.render_graph->create_upload_channel(
			{
				.size = pbf.body_slots * sizeof(pbf_body),
				.stride = sizeof(pbf_body),
				.usage = gpu::buffer_flag::storage,
			},
			"fluid.body_upload"
		),
		.load_readback = gpu_s.render_graph->create_readback_channel(
			load_ring_bytes(),
			"fluid.load_readback"
		),
		.load_owners = std::vector<std::array<id, pbf.body_slots>>(pbf.ring_ticks),
		.tank = tank,
		.liquids = scene.liquids,
		.grid = grid,
		.field = scene.boundary.grid,
		.field_cell = scene.boundary.cell,
		.steps = steps,
		.exchange = scene.exchange,
		.friction = friction,
	});
}

auto gse::fluid::pbf_solver::seeded() const -> bool {
	return m_live.has_value();
}

auto gse::fluid::pbf_solver::step(const channel_write<gpu::render_pass_request> pass_out, const std::uint64_t first_tick, const std::uint32_t ticks, const bool record, const std::span<const moving_body> bodies) -> async::task<> {
	prepare(first_tick, ticks, bodies);
	auto rec = co_await gpu::pass<pbf_step_stage>(pass_out).pipeline(m_live->shaders.predict);
	begin(rec);
	for (std::uint32_t t = 0; t < ticks; ++t) {
		record_tick(rec, first_tick + t, t, { .solve = true, .stats = record });
	}
	finish(rec, record);
}

auto gse::fluid::pbf_solver::prepare(const std::uint64_t first_tick, const std::uint32_t ticks, const std::span<const moving_body> bodies) -> void {
	live& l = *m_live;
	std::uint32_t body_count = 0;
	std::array<pbf_body, pbf.body_slots> table{};
	for (pbf_body& empty : table) {
		empty.adopt = 1;
	}
	std::array<id, pbf.body_slots> owners{};
	for (const moving_body& body : bodies) {
		table[body.slot] = {
			.role = static_cast<std::uint32_t>(body.role),
			.adopt = body.adopt ? 1u : 0u,
			.gravity = body.affected_by_gravity ? 1u : 0u,
			.immersed = body.immersed ? 1u : 0u,
			.center = body.center,
			.orientation = body.orientation,
			.half_extents = body.half_extents,
			.linear_velocity = body.linear_velocity,
			.spin = body.spin,
			.mass = body.mass,
			.inverse_inertia = body.inverse_inertia,
			.shape = static_cast<std::uint32_t>(
				body.capsule_radius ? body_shape::capsule : body_shape::box
			),
			.radius = body.capsule_radius.value_or(length{}),
		};
		owners[body.slot] = body.owner;
		body_count = std::max(body_count, body.slot + 1);
	}
	l.body_target = &l.body_upload.write_target();
	l.body_target->host_write(table.data(), sizeof(table));
	l.body_count = body_count;

	if (body_count > 0 && !m_bodies_present) {
		m_loaded_tick = first_tick - 1;
	}
	m_bodies_present = body_count > 0;

	for (std::uint32_t t = 0; t < ticks; ++t) {
		l.load_owners[(first_tick + t) % pbf.ring_ticks] = owners;
	}
}

template <typename Buffers>
auto gse::fluid::args_of(const Buffers& b, const gpu::buffer& body_buffer) -> pbf_args {
	return {
		.positions = b.positions,
		.predicted = b.predicted,
		.velocities = b.velocities,
		.sorted_predicted = b.sorted_predicted,
		.sorted_velocities = b.sorted_velocities,
		.deltas = b.deltas,
		.liquid_slots = b.liquid_slots,
		.lambdas = b.lambdas,
		.cell_of = b.cell_of,
		.cell_counts = b.cell_counts,
		.cell_offsets = b.cell_offsets,
		.cell_particles = b.cell_particles,
		.column_tops = b.column_tops,
		.stats = b.stats,
		.liquids = b.liquids,
		.boundary_distance = b.boundary_distance,
		.boundary_fraction = b.boundary_fraction,
		.bodies = body_buffer,
		.body_deltas = b.body_deltas,
		.body_push = b.body_push,
		.body_loads = b.body_loads,
		.body_state = b.body_state,
		.control = b.control,
		.fraction_gradients = b.fraction_gradients,
		.block_sums = b.block_sums,
		.neighbours = b.neighbours,
		.listed = b.listed,
		.listing = b.listing,
	};
}

auto gse::fluid::pbf_solver::begin(gpu::recording_context& rec) -> void {
	live& l = *m_live;
	const buffers& b = l.storage;
	const std::size_t field_bytes = static_cast<std::size_t>(l.field.x) * l.field.y * l.field.z * sizeof(float);
	if (l.upload) {
		rec.fill_buffer(b.velocities, 0, pbf.particle_budget * sizeof(vec4f));
		rec.fill_buffer(b.stats, 0, pbf.ring_ticks * pbf.liquid_slots * sizeof(pbf_stats_row));
		rec.fill_buffer(b.body_loads, 0, load_ring_bytes());
		rec.fill_buffer(b.body_push, 0, pbf.particle_budget * sizeof(vec4f));
		rec.fill_buffer(b.body_deltas, 0, pbf.particle_budget * sizeof(vec4f));
		rec.fill_buffer(b.body_state, 0, pbf.body_slots * sizeof(pbf_body_state));
		rec.copy_buffer(l.upload->positions, b.positions, pbf.particle_budget * sizeof(vec4f));
		rec.copy_buffer(
			l.upload->liquid_slots,
			b.liquid_slots,
			pbf.particle_budget * sizeof(std::uint32_t)
		);
		rec.copy_buffer(l.upload->liquids, b.liquids, pbf.liquid_slots * sizeof(pbf_liquid));
		rec.copy_buffer(l.upload->boundary_distance, b.boundary_distance, field_bytes);
		rec.copy_buffer(l.upload->boundary_fraction, b.boundary_fraction, field_bytes);
		rec.copy_buffer(l.upload->control, b.control, control_bytes);
		l.upload.reset();
	}
}

auto gse::fluid::pbf_solver::record_tick(gpu::recording_context& rec, const std::uint64_t tick, const std::uint32_t offset, const pbf_tick_work work) -> void {
	live& l = *m_live;
	const programs& shaders = l.shaders;
	const buffers& b = l.storage;
	const std::uint32_t cells = l.grid.x * l.grid.y * l.grid.z;
	const std::uint32_t columns = l.grid.x * l.grid.z;
	const auto slots = static_cast<std::uint32_t>(l.liquids.size());
	const std::uint32_t body_count = l.body_count;
	const pbf_args args = args_of(b, *l.body_target);

	pbf_push_constants pc = push_constants_of(
		l.tank,
		l.grid,
		l.field,
		l.field_cell,
		slots,
		tick,
		l.steps,
		l.friction
	);
	pc.body_count = body_count;
	pc.tick_offset = offset;

	rec.mark(l.marks.listing);
	rec.fill_buffer(b.listing, 0, sizeof(pbf_listing));
	const std::uint32_t substeps = work.solve ? l.steps.substeps : 0u;
	if (substeps > 0) {
		rec.mark(l.marks.solve);
	}
	for (std::uint32_t sub = 0; sub < substeps; ++sub) {
		pc.substep = sub;
		rec.fill_buffer(b.cell_counts, 0, cells * sizeof(std::uint32_t));
		rec.fill_buffer(b.listing, drift_offset, sizeof(std::uint32_t), unbounded_drift);

		if (body_count > 0) {
			rec.bind(shaders.body_predict);
			rec.dispatch<body_predict_entry>(
				pc,
				args,
				gpu::group_count<body_predict_entry>(body_count)
			);
		}

		rec.bind(shaders.predict);
		dispatch_particles<predict_entry>(rec, pc, args, b.control);

		rec.bind(shaders.scan);
		rec.dispatch<scan_entry>(pc, args, gpu::group_count<scan_entry>(cells));

		rec.bind(shaders.scan_blocks);
		rec.dispatch<scan_blocks_entry>(pc, args, gpu::group_count<scan_blocks_entry>(1u));

		rec.bind(shaders.offset);
		rec.dispatch<offset_entry>(pc, args, gpu::group_count<offset_entry>(cells));

		rec.bind(shaders.scatter);
		dispatch_particles<scatter_entry>(rec, pc, args, b.control);

		rec.bind(shaders.sort);
		rec.dispatch<sort_entry>(pc, args, gpu::group_count<sort_entry>(cells));

		rec.bind(shaders.gather);
		dispatch_particles<gather_entry>(rec, pc, args, b.control);

		for (std::uint32_t iteration = 0; iteration < l.steps.iterations; ++iteration) {
			rec.bind(shaders.neighbours);
			dispatch_particles<neighbours_entry>(rec, pc, args, b.control);

			rec.bind(shaders.lambda);
			dispatch_particles<lambda_entry>(rec, pc, args, b.control);

			rec.bind(shaders.delta);
			dispatch_particles<delta_entry>(rec, pc, args, b.control);

			rec.fill_buffer(b.listing, drift_offset, sizeof(std::uint32_t));
			rec.bind(shaders.apply);
			dispatch_particles<apply_entry>(rec, pc, args, b.control);

			if (body_count > 0) {
				rec.bind(shaders.body_solve);
				rec.dispatch<body_solve_entry>(
					pc,
					args,
					gpu::group_count<body_solve_entry>(body_count * 256u)
				);
			}
			if (body_count > 1) {
				rec.bind(shaders.body_pairs);
				rec.dispatch<body_pairs_entry>(pc, args, gpu::group_count<body_pairs_entry>(1u));
			}
		}

		rec.bind(shaders.velocity);
		dispatch_particles<velocity_entry>(rec, pc, args, b.control);

		rec.bind(shaders.neighbours);
		dispatch_particles<neighbours_entry>(rec, pc, args, b.control);

		rec.bind(shaders.viscosity);
		dispatch_particles<viscosity_entry>(rec, pc, args, b.control);

		if (body_count > 0) {
			rec.bind(shaders.body_commit);
			rec.dispatch<body_commit_entry>(
				pc,
				args,
				gpu::group_count<body_commit_entry>(body_count * 256u)
			);
		}
	}

	pc.substep = l.steps.substeps - 1;
	if (work.solve && l.exchange) {
		rec.mark(l.marks.speed);
		rec.bind(shaders.speed);
		dispatch_particles<speed_entry>(rec, pc, args, b.control);

		if (body_count > 0) {
			rec.bind(shaders.body_speed);
			rec.dispatch<body_speed_entry>(
				pc,
				args,
				gpu::group_count<body_speed_entry>(body_count)
			);
		}
	}
	if (!work.stats) {
		return;
	}
	if (!m_collected_tick) {
		m_collected_tick = tick - 1;
	}

	rec.mark(l.marks.stats);
	rec.fill_buffer(b.column_tops, 0, columns * pbf.liquid_slots * sizeof(std::uint32_t));

	rec.bind(shaders.stats_clear);
	rec.dispatch<stats_clear_entry>(pc, args, gpu::group_count<stats_clear_entry>(slots));

	rec.bind(shaders.stats);
	dispatch_particles<stats_entry>(rec, pc, args, b.control);

	rec.bind(shaders.stats_columns);
	rec.dispatch<stats_columns_entry>(
		pc,
		args,
		gpu::group_count<stats_columns_entry>(columns * slots)
	);
}

auto gse::fluid::pbf_solver::finish(gpu::recording_context& rec, const bool record) -> void {
	live& l = *m_live;
	const buffers& b = l.storage;
	rec.mark(l.marks.finish);
	if (record) {
		const std::size_t stats_bytes = pbf.ring_ticks * pbf.liquid_slots * sizeof(pbf_stats_row);
		rec.copy_buffer(
			b.stats,
			l.readback.publish_target(++l.generation, stats_bytes),
			stats_bytes
		);
	}
	if (l.body_count > 0) {
		rec.copy_buffer(
			b.body_loads,
			l.load_readback.publish_target(++l.load_generation, load_ring_bytes()),
			load_ring_bytes()
		);
	}
}

auto gse::fluid::pbf_solver::exchange_view() const -> pbf_exchange_view {
	const buffers& b = m_live->storage;
	return {
		.positions = b.positions,
		.velocities = b.velocities,
		.liquid_slots = b.liquid_slots,
		.control = b.control,
		.body_state = b.body_state,
		.body_count = m_live->body_count,
	};
}

auto gse::fluid::pbf_solver::render_view() const -> pbf_render_view {
	const buffers& b = m_live->storage;
	return {
		.positions = b.positions.slot(),
		.velocities = b.velocities.slot(),
		.liquid_slots = b.liquid_slots.slot(),
		.control = b.control.slot(),
	};
}

auto gse::fluid::pbf_solver::collect(std::vector<particle_row>& rows, const std::optional<std::uint64_t> span) -> neighbour_tally {
	neighbour_tally tally;
	const gpu::readback_view view = m_live->readback.latest();
	if (view.bytes.empty()) {
		return tally;
	}

	const std::span<const pbf_stats_row> ring(
		reinterpret_cast<const pbf_stats_row*>(view.bytes.data()),
		view.bytes.size() / sizeof(pbf_stats_row)
	);
	const length_t<double> stats_length = meters(1.0 / length_scale);
	const time_t<double> fixed_dt = system_clock::fixed_dt<time_t<double>>();

	for (std::uint64_t tick = *m_collected_tick + 1; !span || tick <= *span; ++tick) {
		const std::size_t base = static_cast<std::size_t>(tick % pbf.ring_ticks) * pbf.liquid_slots;
		if (ring[base].tick != static_cast<std::uint32_t>(tick)) {
			break;
		}
		const pbf_stats_row& first = ring[base];
		tally += {
			.builds = first.builds,
			.overflowed = first.overflowed,
			.listed_peak = first.listed_peak,
			.drift_peak = meters(static_cast<double>(std::bit_cast<float>(first.drift_peak))),
		};
		for (std::size_t slot = 0; slot < m_live->liquids.size(); ++slot) {
			const pbf_stats_row& row = ring[base + slot];
			const bool surfaced = row.top_min != untouched_top;
			const bool wall_surfaced = row.wall_top_min != untouched_top;
			const bool free_surfaced = row.free_columns > 0;
			rows.push_back({
				.tick = tick,
				.at = fixed_dt * static_cast<double>(tick),
				.liquid = m_live->liquids[slot].liquid,
				.radius = m_live->tank.spacing * 0.5,
				.particles = row.particles,
				.interior = row.interior,
				.mean_density_ratio = row.interior > 0 ? static_cast<double>(row.density_sum) / static_cast<double>(row.interior) / density_scale : 0.0,
				.max_density_ratio = static_cast<double>(row.density_max) / density_scale,
				.escaped = row.escaped,
				.front = stats_length * static_cast<double>(row.front),
				.surface_top = stats_length * static_cast<double>(row.top_max),
				.surface_relief = surfaced ? stats_length * static_cast<double>(row.top_max - row.top_min) : length_t<double>{},
				.wall_surface_relief = wall_surfaced ? stats_length * static_cast<double>(row.wall_top_max - row.wall_top_min) : length_t<double>{},
				.penetration = stats_length * static_cast<double>(row.penetration),
				.free_level = free_surfaced ? stats_length * (static_cast<double>(row.free_level_sum) / static_cast<double>(row.free_columns)) : length_t<double>{},
				.free_relief = free_surfaced ? stats_length * static_cast<double>(row.free_top_max - row.free_top_min) : length_t<double>{},
				.free_columns = row.free_columns,
				.foreign_close = row.foreign_close,
				.foreign_gap = row.foreign_gap != untouched_top ? std::optional(stats_length * static_cast<double>(row.foreign_gap)) : std::nullopt,
				.foreign_band = row.foreign_x_max >= row.foreign_x_min && row.foreign_x_min != untouched_top ? stats_length * static_cast<double>(row.foreign_x_max - row.foreign_x_min) : length_t<double>{},
				.body_penetration = stats_length * static_cast<double>(row.body_penetration),
				.body_penetration_floor = stats_length * static_cast<double>(
					row.body_penetration_floor
				),
				.body_penetration_side = stats_length * static_cast<double>(
					row.body_penetration_side
				),
				.body_penetration_lid = stats_length * static_cast<double>(
					row.body_penetration_lid
				),
				.body_penetration_clear = stats_length * static_cast<double>(
					row.body_penetration_clear
				),
				.leaving = row.leaving,
				.wall_held = row.wall_held,
				.lid_held = row.lid_held,
			});
		}
		m_collected_tick = tick;
	}
	return tally;
}

auto gse::fluid::pbf_solver::collect_bodies(std::vector<body_row>& rows) -> void {
	const gpu::readback_view view = m_live->load_readback.latest();
	if (view.bytes.empty()) {
		return;
	}

	const std::span<const pbf_body_load> ring(
		reinterpret_cast<const pbf_body_load*>(view.bytes.data()),
		view.bytes.size() / sizeof(pbf_body_load)
	);
	const time_t<double> fixed_dt = system_clock::fixed_dt<time_t<double>>();

	for (std::uint64_t tick = m_loaded_tick + 1;; ++tick) {
		const std::size_t base = static_cast<std::size_t>(tick % pbf.ring_ticks) * pbf.body_slots;
		if (!std::ranges::contains(ring.subspan(base, pbf.body_slots), static_cast<std::uint32_t>(tick), &pbf_body_load::tick)) {
			break;
		}
		const std::array<id, pbf.body_slots>& owners = m_live->load_owners[tick % pbf.ring_ticks];
		for (std::size_t slot = 0; slot < pbf.body_slots; ++slot) {
			const pbf_body_load& load = ring[base + slot];
			if (load.tick != static_cast<std::uint32_t>(tick)) {
				continue;
			}
			rows.push_back({
				.tick = tick,
				.at = fixed_dt * static_cast<double>(tick),
				.owner = owners[slot],
				.center = load.center,
				.orientation = load.orientation,
				.linear_velocity = load.linear_velocity,
				.spin = load.spin,
				.linear_impulse = load.linear_impulse,
				.angular_impulse = load.angular_impulse,
			});
		}
		m_loaded_tick = tick;
	}
}
