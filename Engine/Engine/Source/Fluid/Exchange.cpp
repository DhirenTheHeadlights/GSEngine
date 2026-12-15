module gse.fluid:exchange_impl;

import gse.assert;
import gse.containers;
import gse.core;
import gse.gpu;
import gse.gpu_record;
import gse.math;
import gse.meta;
import gse.time;
import std;

import :exchange;
import :heightfield;
import :pbf;
import :sdf;
import :trace;

namespace gse::fluid {
	struct [[= shaders::shader_struct]] exchange_stats_row {
		std::uint32_t tick;
		std::uint32_t particles;
		std::uint32_t emitted;
		std::uint32_t absorbed;
		std::uint32_t state;
		std::uint32_t peak;
		std::uint32_t mean;
		std::uint32_t foreign;
		std::uint32_t crossed_in;
		std::uint32_t crossed_out;
		std::uint32_t pairs;
		std::uint32_t skipped;
		length_t<float, meters> inside_sum;
		length_t<float, meters> outside_sum;
		length_t<float, meters> worst_gap;
		length_t<float, meters> rim_top_sum;
		length_t<float, meters> inner_top_sum;
		std::uint32_t followed_in;
		std::uint32_t followed_out;
		length_t<float, meters> region_gap;
		length_t<float, meters> deposit_relief;
		length_t<float, meters> deposit_clear_relief;
		length_t<float, meters> deposit_level;
		std::uint32_t deposit_band_cells;
		length_t<float, meters> deposit_region_mean;
		length_t<float, meters> deposit_band_mean;
		std::uint32_t spilled;
		length_t<float, meters> corner_top_sum;
		std::uint32_t corners;
		std::uint32_t overflowed_lo;
		std::uint32_t overflowed_hi;
		std::uint32_t nonfinite;
	};

	struct [[= shaders::shader_struct]] exchange_push_constants {
		std::uint32_t tick;
		std::uint32_t row_base;
		std::uint32_t slot_count;
		std::uint32_t grid_x;
		std::uint32_t region_i0;
		std::uint32_t region_i1;
		std::uint32_t region_k0;
		std::uint32_t region_k1;
		std::int32_t quantum;
		std::uint32_t layer;
		std::uint32_t budget;
		std::uint32_t quiet_ticks;
		std::uint32_t activate_speed;
		std::uint32_t quiet_speed;
		std::uint32_t quiet_mean;
		std::uint32_t body_count;
		std::int32_t border_slack;
		std::uint32_t border_cells;
		std::int32_t border_window;
		std::int32_t border_gap_limit;
		std::uint32_t grid_z;
		std::uint32_t footprint_count;
		std::uint32_t probe_base;
		std::uint32_t weathered;
		std::int32_t border_follow_slack;
		std::int32_t border_follow_ticks;
		std::uint32_t band_cells;
		std::uint32_t top_steps;
		std::uint32_t poisoned;
		length_t<float, meters> cell;
		length_t<float, meters> spacing;
		length_t<float, meters> min_x;
		length_t<float, meters> min_y;
		length_t<float, meters> min_z;
		length_t<float, meters> depth_unit;
		length_t<float, meters> dry_depth;
	};

	struct exchange_bindings {
		shaders::ssbo_readwrite<std::uint32_t> depth;
		shaders::ssbo_readwrite<vec2f> discharge;
		shaders::ssbo_readonly<float> bed;
		shaders::ssbo_readonly<std::uint32_t> slots;
		shaders::ssbo_readwrite<std::uint32_t> gate;
		shaders::ssbo_readwrite<vec4f> positions;
		shaders::ssbo_readwrite<vec4f> velocities;
		shaders::ssbo_readwrite<std::uint32_t> liquid_slots;
		shaders::ssbo_readwrite<std::uint32_t> control;
		shaders::ssbo_readwrite<std::uint32_t> offsets;
		shaders::ssbo_readwrite<std::uint32_t> tally;
		shaders::ssbo_readwrite<exchange_stats_row> stats;
		shaders::ssbo_readwrite<std::uint32_t> border;
		shaders::ssbo_readwrite<std::uint32_t> border_gap;
		shaders::ssbo_readwrite<std::uint32_t> border_follow;
		shaders::ssbo_readwrite<std::uint32_t> spill_bits;
		shaders::ssbo_readwrite<std::uint32_t> absorb_counts;
		shaders::ssbo_readonly<pbf_body_state> body_state;
		shaders::ssbo_readonly<heightfield_body> bodies;
		shaders::ssbo_readwrite<heightfield_probe> probes;
		shaders::ssbo_readonly<float> lift;
		shaders::ssbo_readonly<float> lifted;
	};

	using exchange_pass = gpu::specs<
		gpu::types<type_pack<fluid_control_words, exchange_stats_row, pbf_body_state, heightfield_body, heightfield_probe>>,
		gpu::bindings<exchange_bindings>,
		gpu::push_constant<exchange_push_constants>,
		gpu::helpers<"Fluid/fluid_control", "Fluid/body_footprint", "Fluid/region_leaving", "Fluid/heightfield_store", "Fluid/exchange_common", "Fluid/heightfield_cover", "Fluid/heightfield_floor", "Fluid/heightfield_probe">
	>;

	template <fixed_string BodyPath>
	using exchange_compute = gpu::compute_entry<
		gpu::body_path<BodyPath>,
		exchange_pass,
		gpu::threads<64>
	>;

	using state_entry = exchange_compute<"Fluid/exchange_state">;
	using absorb_entry = exchange_compute<"Fluid/exchange_absorb">;
	using absorb_store_entry = exchange_compute<"Fluid/exchange_absorb_store">;
	using poison_entry = exchange_compute<"Fluid/exchange_poison">;
	using plan_entry = exchange_compute<"Fluid/exchange_plan">;
	using emit_entry = exchange_compute<"Fluid/exchange_emit">;
	using border_count_entry = exchange_compute<"Fluid/exchange_border_count">;
	using border_entry = exchange_compute<"Fluid/exchange_border">;
	using condense_entry = exchange_compute<"Fluid/exchange_condense">;
	using exchange_probe_entry = exchange_compute<"Fluid/exchange_probe">;
	using spill_mark_entry = exchange_compute<"Fluid/exchange_spill_mark">;
	using spill_entry = exchange_compute<"Fluid/exchange_spill">;

	using exchange_args = gpu::binding_args<exchange_bindings>;

	constexpr float speed_scale = 1.0e6f;
	constexpr float mean_scale = 1.0e3f;
	constexpr std::size_t tally_bytes = (10 * heightfield.liquid_slots + 1) * sizeof(std::uint32_t);
	constexpr std::size_t border_words = 2;
	constexpr std::size_t follow_bytes = 2 * heightfield.liquid_slots * sizeof(std::uint32_t);
	constexpr std::size_t spill_bytes = pbf.particle_budget / 32 * sizeof(std::uint32_t);

	constexpr std::uint32_t top_index_bits = 17;
	constexpr double top_height_max = (1u << (32 - top_index_bits)) - 1u;

	static_assert(pbf.particle_budget <= 1u << top_index_bits, "the fluid exchange border packs a particle index into the low 17 bits of a cell's highest-particle record");
	static_assert(pbf.particle_budget % 32 == 0, "the fluid exchange marks leaving particles one bit each in 32-bit words");

	auto exchange_stats_bytes() -> std::size_t;

	auto border_bytes(
		const basin_region& region
	) -> std::size_t;

	auto region_word_bytes(
		const basin_region& region
	) -> std::size_t;

	auto region_cell_count(
		const basin_region& region
	) -> std::uint32_t;

	auto scaled_speed(
		velocity_t<double> speed
	) -> std::uint32_t;
}

auto gse::fluid::exchange_speeds_of(const length_t<double> spacing) -> exchange_speeds {
	const double froude = std::sqrt(spacing / fluid_tank{}.spacing);
	return {
		.activate = meters_per_second(0.1) * froude,
		.quiet = meters_per_second(0.02) * froude,
		.quiet_mean = meters_per_second(0.06) * froude,
	};
}

auto gse::fluid::exchange_stats_bytes() -> std::size_t {
	return static_cast<std::size_t>(exchange.ring_ticks) * heightfield.liquid_slots * sizeof(exchange_stats_row);
}

auto gse::fluid::region_cell_count(const basin_region& region) -> std::uint32_t {
	return (region.i1 - region.i0) * (region.k1 - region.k0);
}

auto gse::fluid::border_bytes(const basin_region& region) -> std::size_t {
	return static_cast<std::size_t>(region_cell_count(region)) * border_words * sizeof(std::uint32_t);
}

auto gse::fluid::region_word_bytes(const basin_region& region) -> std::size_t {
	return static_cast<std::size_t>(region_cell_count(region)) * sizeof(std::uint32_t);
}

auto gse::fluid::scaled_speed(const velocity_t<double> speed) -> std::uint32_t {
	return static_cast<std::uint32_t>(std::round(speed / meters_per_second(1.0) * speed_scale));
}

auto gse::fluid::opens_region(const vec3<velocity>& body_velocity, const length_t<double> spacing) -> bool {
	return scaled_speed(quantity_cast<velocity_t<double>>(magnitude(body_velocity))) > scaled_speed(
		exchange_speeds_of(spacing).activate
	);
}

auto gse::fluid::particle_quantum(const fluid_basin& basin, const length_t<double> spacing) -> std::int32_t {
	const double units = particle_volume(spacing) / (basin.cell * basin.cell * depth_unit());
	assert(
		units >= 1.0 && units <= static_cast<double>(std::numeric_limits<std::int32_t>::max()),
		"a particle of the fluid exchange holds {} depth units of a basin cell, outside the fixed-point store",
		units
	);
	return static_cast<std::int32_t>(std::round(units));
}

auto gse::fluid::region_of(const fluid_basin& basin, const fluid_tank& tank) -> basin_region {
	const auto [x, z] = basin_cells(basin);
	const auto index = [&](const position_t<double> at, const position_t<double> origin) {
		const double cells = (at - origin) / basin.cell;
		assert(
			std::abs(cells - std::round(cells)) < 1e-6,
			"a fluid exchange tank must lie on the basin's cell lines"
		);
		return static_cast<std::uint32_t>(std::round(cells));
	};
	const basin_region region{
		.i0 = index(tank.min.x(), basin.min.x()),
		.i1 = index(tank.max.x(), basin.min.x()),
		.k0 = index(tank.min.z(), basin.min.z()),
		.k1 = index(tank.max.z(), basin.min.z()),
	};
	assert(
		region.i0 >= 1 && region.i1 + 1 <= x && region.k0 >= 1 && region.k1 + 1 <= z && region.i0 < region.i1 && region.k0 < region.k1,
		"a fluid exchange tank must lie strictly inside its basin, away from the basin's edges"
	);
	return region;
}

auto gse::fluid::particles_across_cell(const length_t<double> cell, const length_t<double> spacing) -> std::optional<std::uint32_t> {
	if (spacing <= length_t<double>{}) {
		return std::nullopt;
	}
	const double across = cell / spacing;
	if (std::abs(across - std::round(across)) >= 1e-6) {
		return std::nullopt;
	}
	return static_cast<std::uint32_t>(std::round(across));
}

auto gse::fluid::exchange_scene_of(const heightfield_scene& basin, const fluid_tank& tank) -> exchange_scene {
	const std::optional<std::uint32_t> layer = particles_across_cell(
		basin.basin.cell,
		tank.spacing
	);
	assert(
		layer.has_value(),
		"a fluid exchange basin's cell must be a whole number of particle spacings"
	);
	const auto border_cells = static_cast<std::uint32_t>(
		std::ceil(exchange.border_radii * smoothing_radius(tank.spacing) / basin.basin.cell - 1e-6)
	);
	const std::int64_t border_slack = std::llround(
		static_cast<double>(border_cells) * exchange.border_slack_radii * (tank.spacing * 0.5) / depth_unit()
	);
	const std::int64_t border_follow_slack = std::llround(
		exchange.border_follow_slack_radii * (tank.spacing * 0.5) / depth_unit()
	);
	const length_t<double> height = tank.max.y() - basin.basin.min.y();
	const length_t<double> held = depth_unit() * static_cast<double>(
		std::numeric_limits<std::int32_t>::max()
	);
	assert(
		height <= held * exchange.region_height_share,
		"a fluid exchange tank reaches {} above its basin's floor, over the {} a cell can take back when its particles are absorbed",
		height,
		held * exchange.region_height_share
	);
	std::uint32_t top_steps = exchange.top_steps;
	while (top_steps > 1 && height / tank.spacing * static_cast<double>(top_steps) > top_height_max) {
		top_steps /= 2;
	}
	assert(
		height / tank.spacing * static_cast<double>(top_steps) <= top_height_max,
		"a fluid exchange tank reaches {} spacings above its basin's floor, more than a column's highest-particle record can tell apart",
		height / tank.spacing
	);
	if (tank.border == region_border::exchanging) {
		assert(
			tank.depth == depth_boundary::wall,
			"a fluid exchange tank with an exchanging border must have walled depth, since its particles leave through all four side walls"
		);
		const basin_region& region = basin.region;
		assert(
			region.i0 >= border_cells && region.i1 + border_cells <= basin.x && region.k0 >= border_cells && region.k1 + border_cells <= basin.z,
			"a fluid exchange tank with an exchanging border must lie {} cells inside its basin, the width of the strip its border levels against",
			border_cells
		);
		assert(
			border_slack < exchange.border_gap_limit,
			"a fluid exchange border crosses at a level gap of {} depth units summed over its {} cells, beyond the {} its running mean holds",
			border_slack,
			border_cells,
			exchange.border_gap_limit
		);
	}
	return {
		.basin = basin.basin,
		.region = basin.region,
		.x = basin.x,
		.z = basin.z,
		.quantum = particle_quantum(basin.basin, tank.spacing),
		.layer = *layer,
		.spacing = tank.spacing,
		.border = tank.border,
		.border_cells = border_cells,
		.border_slack = static_cast<std::int32_t>(border_slack),
		.border_follow_slack = static_cast<std::int32_t>(border_follow_slack),
		.top_steps = top_steps,
		.liquids = basin.liquids,
	};
}

auto gse::fluid::exchange_solver::seed(const shared_view<gpu::context::data> gpu_s, const exchange_scene& scene) -> void {
	gpu::device& device = *gpu_s.device;
	const auto create = [&](const std::size_t size, const std::size_t stride, const std::string_view tag) {
		return device.create_buffer(
			{
				.size = size,
				.stride = stride,
				.usage = { gpu::buffer_flag::storage, gpu::buffer_flag::transfer_dst, gpu::buffer_flag::transfer_src },
				.writable = true,
				.device_local = true,
			},
			tag
		);
	};

	m_live.emplace(live{
		.shaders = {
			.state = gpu::build_compute_program(device, state_entry::pod),
			.absorb = gpu::build_compute_program(device, absorb_entry::pod),
			.absorb_store = gpu::build_compute_program(device, absorb_store_entry::pod),
			.poison = gpu::build_compute_program(device, poison_entry::pod),
			.plan = gpu::build_compute_program(device, plan_entry::pod),
			.emit = gpu::build_compute_program(device, emit_entry::pod),
			.border_count = gpu::build_compute_program(device, border_count_entry::pod),
			.border = gpu::build_compute_program(device, border_entry::pod),
			.condense = gpu::build_compute_program(device, condense_entry::pod),
			.probe = gpu::build_compute_program(device, exchange_probe_entry::pod),
			.spill_mark = gpu::build_compute_program(device, spill_mark_entry::pod),
			.spill = gpu::build_compute_program(device, spill_entry::pod),
		},
		.marks = {
			.state = find_or_generate_id("fluid::exchange::state"),
			.spill = find_or_generate_id("fluid::exchange::spill"),
			.border = find_or_generate_id("fluid::exchange::border"),
			.condense = find_or_generate_id("fluid::exchange::condense"),
			.absorb = find_or_generate_id("fluid::exchange::absorb"),
			.plan = find_or_generate_id("fluid::exchange::plan"),
			.emit = find_or_generate_id("fluid::exchange::emit"),
			.probe = find_or_generate_id("fluid::exchange::probe"),
			.finish = find_or_generate_id("fluid::exchange::finish"),
		},
		.offsets = create(
			(region_cell_count(scene.region) + 1) * sizeof(std::uint32_t),
			sizeof(std::uint32_t),
			"fluid.exchange_offsets"
		),
		.tally = create(tally_bytes, sizeof(std::uint32_t), "fluid.exchange_tally"),
		.stats = create(exchange_stats_bytes(), sizeof(exchange_stats_row), "fluid.exchange_stats"),
		.border = create(
			border_bytes(scene.region),
			sizeof(std::uint32_t),
			"fluid.exchange_border"
		),
		.border_gap = create(
			region_word_bytes(scene.region),
			sizeof(std::uint32_t),
			"fluid.exchange_border_gap"
		),
		.border_follow = create(
			follow_bytes,
			sizeof(std::uint32_t),
			"fluid.exchange_border_follow"
		),
		.spill_bits = create(spill_bytes, sizeof(std::uint32_t), "fluid.exchange_spill_bits"),
		.absorb_counts = create(
			region_word_bytes(scene.region),
			sizeof(std::uint32_t),
			"fluid.exchange_absorb_counts"
		),
		.readback = gpu_s.render_graph->create_readback_channel(
			exchange_stats_bytes(),
			"fluid.exchange_stats_readback"
		),
		.scene = scene,
	});
}

auto gse::fluid::exchange_solver::seeded() const -> bool {
	return m_live.has_value();
}

auto gse::fluid::exchange_solver::begin(gpu::recording_context& rec) -> void {
	live& l = *m_live;
	if (l.cleared) {
		return;
	}
	rec.fill_buffer(l.stats, 0, exchange_stats_bytes());
	rec.fill_buffer(l.tally, 0, tally_bytes);
	rec.fill_buffer(l.offsets, 0, (region_cell_count(l.scene.region) + 1) * sizeof(std::uint32_t));
	rec.fill_buffer(l.border_gap, 0, region_word_bytes(l.scene.region));
	rec.fill_buffer(l.border_follow, 0, follow_bytes);
	rec.fill_buffer(l.absorb_counts, 0, region_word_bytes(l.scene.region));
	l.cleared = true;
}

auto gse::fluid::exchange_solver::record_tick(gpu::recording_context& rec, const std::uint64_t tick, const heightfield_exchange_view& basin, const pbf_exchange_view& particles, const std::uint32_t poisoned) -> void {
	const live& l = *m_live;
	const exchange_scene& scene = l.scene;
	const exchange_speeds speeds = exchange_speeds_of(scene.spacing);
	const exchange_args args{
		.depth = basin.depth,
		.discharge = basin.discharge,
		.bed = basin.bed,
		.slots = basin.slots,
		.gate = basin.gate,
		.positions = particles.positions,
		.velocities = particles.velocities,
		.liquid_slots = particles.liquid_slots,
		.control = particles.control,
		.offsets = l.offsets,
		.tally = l.tally,
		.stats = l.stats,
		.border = l.border,
		.border_gap = l.border_gap,
		.border_follow = l.border_follow,
		.spill_bits = l.spill_bits,
		.absorb_counts = l.absorb_counts,
		.body_state = particles.body_state,
		.bodies = basin.bodies,
		.probes = basin.probes,
		.lift = basin.lift,
		.lifted = basin.lifted,
	};
	const exchange_push_constants pc{
		.tick = static_cast<std::uint32_t>(tick),
		.row_base = static_cast<std::uint32_t>(tick % exchange.ring_ticks) * heightfield.liquid_slots,
		.slot_count = static_cast<std::uint32_t>(scene.liquids.size()),
		.grid_x = scene.x,
		.region_i0 = scene.region.i0,
		.region_i1 = scene.region.i1,
		.region_k0 = scene.region.k0,
		.region_k1 = scene.region.k1,
		.quantum = scene.quantum,
		.layer = scene.layer,
		.budget = pbf.particle_budget,
		.quiet_ticks = exchange.quiet_ticks,
		.activate_speed = scaled_speed(speeds.activate),
		.quiet_speed = scaled_speed(speeds.quiet),
		.quiet_mean = static_cast<std::uint32_t>(
			std::round(speeds.quiet_mean / meters_per_second(1.0) * mean_scale)
		),
		.body_count = particles.body_count,
		.border_slack = scene.border_slack,
		.border_cells = scene.border_cells,
		.border_window = exchange.border_window,
		.border_gap_limit = exchange.border_gap_limit,
		.grid_z = scene.z,
		.footprint_count = basin.body_count,
		.probe_base = probe_row_base(tick),
		.weathered = scene.basin.weathered ? 1u : 0u,
		.border_follow_slack = scene.border_follow_slack,
		.border_follow_ticks = exchange.border_follow_ticks,
		.band_cells = scene.border == region_border::exchanging ? scene.border_cells : 0u,
		.top_steps = scene.top_steps,
		.poisoned = poisoned,
		.cell = quantity_cast<length_t<float, meters>>(scene.basin.cell),
		.spacing = quantity_cast<length_t<float, meters>>(scene.spacing),
		.min_x = quantity_cast<length_t<float, meters>>(scene.basin.min.x()),
		.min_y = quantity_cast<length_t<float, meters>>(scene.basin.min.y()),
		.min_z = quantity_cast<length_t<float, meters>>(scene.basin.min.z()),
		.depth_unit = quantity_cast<length_t<float, meters>>(depth_unit()),
		.dry_depth = quantity_cast<length_t<float, meters>>(dry_depth()),
	};

	rec.mark(l.marks.state);
	rec.bind(l.shaders.state);
	rec.dispatch<state_entry>(pc, args, gpu::group_count<state_entry>(1u));

	const bool exchanging = scene.border == region_border::exchanging;
	const bool probed = basin.body_count > 0;
	const bool weathered = scene.basin.weathered;
	if (exchanging) {
		rec.mark(l.marks.spill);
		rec.fill_buffer(l.spill_bits, 0, spill_bytes);

		rec.bind(l.shaders.spill_mark);
		rec.push_bindings<spill_mark_entry>(pc, args);
		rec.dispatch_indirect(particles.control, control_groups_offset);

		rec.bind(l.shaders.spill);
		rec.dispatch<spill_entry>(pc, args, gpu::group_count<spill_entry>(1u));
	}
	if (exchanging || weathered) {
		rec.mark(l.marks.border);
		rec.fill_buffer(l.border, 0, border_bytes(scene.region));

		rec.bind(l.shaders.border_count);
		rec.push_bindings<border_count_entry>(pc, args);
		rec.dispatch_indirect(particles.control, control_groups_offset);
	}
	if (exchanging) {
		rec.bind(l.shaders.border);
		rec.dispatch<border_entry>(pc, args, gpu::group_count<border_entry>(1u));
	}
	if (weathered) {
		rec.mark(l.marks.condense);
		rec.bind(l.shaders.condense);
		rec.dispatch<condense_entry>(pc, args, gpu::group_count<condense_entry>(1u));
	}

	rec.mark(l.marks.absorb);
	if (poisoned > 0) {
		rec.bind(l.shaders.poison);
		rec.dispatch<poison_entry>(pc, args, gpu::group_count<poison_entry>(poisoned));
	}
	rec.bind(l.shaders.absorb);
	rec.push_bindings<absorb_entry>(pc, args);
	rec.dispatch_indirect(particles.control, control_groups_offset);

	rec.bind(l.shaders.absorb_store);
	rec.dispatch<absorb_store_entry>(pc, args, gpu::group_count<absorb_store_entry>(1u));

	rec.mark(l.marks.plan);
	rec.bind(l.shaders.plan);
	rec.dispatch<plan_entry>(pc, args, gpu::group_count<plan_entry>(1u));

	rec.mark(l.marks.emit);
	rec.bind(l.shaders.emit);
	rec.dispatch<emit_entry>(
		pc,
		args,
		gpu::group_count<emit_entry>(region_cell_count(scene.region))
	);

	if (probed) {
		rec.mark(l.marks.probe);
		rec.bind(l.shaders.probe);
		rec.dispatch<exchange_probe_entry>(
			pc,
			args,
			gpu::group_count<exchange_probe_entry>(basin.body_count)
		);
	}
}

auto gse::fluid::exchange_solver::finish(gpu::recording_context& rec) -> void {
	live& l = *m_live;
	rec.mark(l.marks.finish);
	rec.copy_buffer(
		l.stats,
		l.readback.publish_target(++l.generation, exchange_stats_bytes()),
		exchange_stats_bytes()
	);
}

auto gse::fluid::exchange_solver::collect(std::vector<exchange_row>& rows, std::vector<border_row>& borders) -> void {
	const live& l = *m_live;
	const gpu::readback_view view = l.readback.latest();
	if (view.bytes.empty()) {
		return;
	}
	const std::span<const exchange_stats_row> ring(
		reinterpret_cast<const exchange_stats_row*>(view.bytes.data()),
		view.bytes.size() / sizeof(exchange_stats_row)
	);
	const time_t<double> fixed_dt = system_clock::fixed_dt<time_t<double>>();
	for (std::uint64_t tick = m_collected_tick + 1;; ++tick) {
		const std::size_t base = static_cast<std::size_t>(tick % exchange.ring_ticks) * heightfield.liquid_slots;
		if (ring[base].tick != static_cast<std::uint32_t>(tick)) {
			break;
		}
		for (std::size_t slot = 0; slot < l.scene.liquids.size(); ++slot) {
			const exchange_stats_row& row = ring[base + slot];
			rows.push_back({
				.tick = tick,
				.at = fixed_dt * static_cast<double>(tick),
				.liquid = l.scene.liquids[slot],
				.quantum = l.scene.quantum,
				.particles = row.particles,
				.emitted = row.emitted,
				.absorbed = row.absorbed,
				.foreign = row.foreign,
				.active = row.state != 0,
				.peak_speed = meters_per_second(1.0) * (static_cast<double>(row.peak) / speed_scale),
				.mean_speed = meters_per_second(1.0) * (static_cast<double>(row.mean) / mean_scale),
				.deposit_relief = quantity_cast<length_t<double>>(row.deposit_relief),
				.deposit_clear_relief = quantity_cast<length_t<double>>(row.deposit_clear_relief),
				.deposit_level = quantity_cast<length_t<double>>(row.deposit_level),
				.deposit_band_cells = row.deposit_band_cells,
				.deposit_region_mean = quantity_cast<length_t<double>>(row.deposit_region_mean),
				.deposit_band_mean = quantity_cast<length_t<double>>(row.deposit_band_mean),
				.spilled = row.spilled,
				.overflowed_units = static_cast<std::int64_t>(
					(static_cast<std::uint64_t>(row.overflowed_hi) << 32) | row.overflowed_lo
				),
				.nonfinite = row.nonfinite,
			});
			if (l.scene.border != region_border::exchanging) {
				continue;
			}
			const double judged = std::max(row.pairs, 1u);
			borders.push_back({
				.tick = tick,
				.at = fixed_dt * static_cast<double>(tick),
				.liquid = l.scene.liquids[slot],
				.crossed_in = row.crossed_in,
				.crossed_out = row.crossed_out,
				.pairs = row.pairs,
				.skipped = row.skipped,
				.inside = quantity_cast<length_t<double>>(row.inside_sum) / judged,
				.outside = quantity_cast<length_t<double>>(row.outside_sum) / judged,
				.worst_gap = quantity_cast<length_t<double>>(row.worst_gap),
				.rim_top = quantity_cast<length_t<double>>(row.rim_top_sum) / judged,
				.inner_top = quantity_cast<length_t<double>>(row.inner_top_sum) / judged,
				.followed_in = row.followed_in,
				.followed_out = row.followed_out,
				.region_gap = quantity_cast<length_t<double>>(row.region_gap),
				.corner_top = quantity_cast<length_t<double>>(row.corner_top_sum) / static_cast<double>(
					std::max(row.corners, 1u)
				),
			});
		}
		m_collected_tick = tick;
	}
}
