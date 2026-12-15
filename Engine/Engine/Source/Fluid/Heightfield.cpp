module gse.fluid:heightfield_impl;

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

import :heightfield;
import :sdf;
import :trace;

namespace gse::fluid {
	struct [[= shaders::shader_struct]] heightfield_source {
		std::uint32_t cell;
		std::uint32_t slot;
		std::int32_t units;
		std::uint32_t until_tick;
	};

	struct [[= shaders::shader_struct]] heightfield_face {
		std::int32_t mass;
		float left;
		float right;
		float tangential;
	};

	struct [[= shaders::shader_struct]] heightfield_stats_row {
		std::uint32_t tick;
		std::uint32_t volume_lo;
		std::uint32_t volume_hi;
		std::uint32_t inflow_lo;
		std::uint32_t inflow_hi;
		std::uint32_t outflow_lo;
		std::uint32_t outflow_hi;
		std::uint32_t courant;
		std::uint32_t negative;
		std::uint32_t wet_cells;
		std::uint32_t crossed;
		std::uint32_t orphans;
		std::uint32_t precipitated_lo;
		std::uint32_t precipitated_hi;
		std::uint32_t snowfall_lo;
		std::uint32_t snowfall_hi;
		std::uint32_t evaporated_lo;
		std::uint32_t evaporated_hi;
		std::uint32_t infiltrated_lo;
		std::uint32_t infiltrated_hi;
		std::uint32_t ice_lo;
		std::uint32_t ice_hi;
		std::uint32_t snow_lo;
		std::uint32_t snow_hi;
		std::int32_t forced_rain;
		std::int32_t forced_snow;
		std::int32_t forced_melt;
		std::int32_t forced_evaporation;
		std::int32_t forced_freeze;
		std::uint32_t refused_lo;
		std::uint32_t refused_hi;
		std::uint32_t overflowed_lo;
		std::uint32_t overflowed_hi;
	};

	struct [[= shaders::shader_struct]] heightfield_sample {
		std::uint32_t tick;
		length_t<float, meters> depth;
		float discharge;
		length_t<float, meters> bed;
	};

	struct [[= shaders::shader_struct]] heightfield_push_constants {
		std::uint32_t grid_x;
		std::uint32_t grid_z;
		std::uint32_t tick;
		std::uint32_t row_base;
		std::uint32_t slot_count;
		std::uint32_t source_count;
		std::uint32_t profile_base;
		std::uint32_t line_z;
		std::uint32_t line_count;
		std::uint32_t west_kind;
		std::uint32_t east_kind;
		std::uint32_t south_kind;
		std::uint32_t north_kind;
		std::int32_t west_inflow;
		std::int32_t east_inflow;
		std::int32_t south_inflow;
		std::int32_t north_inflow;
		length_t<float, meters> west_level;
		length_t<float, meters> east_level;
		length_t<float, meters> south_level;
		length_t<float, meters> north_level;
		length_t<float, meters> cell;
		length_t<float, meters> depth_unit;
		length_t<float, meters> dry_depth;
		time_t<float, seconds> dt;
		acceleration_t<float, meters_per_second_squared> gravity;
		float courant_scale;
		std::uint32_t region_i0;
		std::uint32_t region_i1;
		std::uint32_t region_k0;
		std::uint32_t region_k1;
		std::uint32_t body_count;
		std::uint32_t probe_base;
		std::uint32_t water_slot;
		std::int32_t rain_units;
		std::int32_t snow_units;
		std::int32_t melt_units;
		std::int32_t evaporation_units;
		std::int32_t infiltration_units;
		std::int32_t freeze_0;
		std::int32_t freeze_1;
		std::int32_t freeze_2;
		std::int32_t freeze_3;
	};

	struct heightfield_bindings {
		shaders::ssbo_readwrite<std::uint32_t> depth;
		shaders::ssbo_readwrite<vec2f> discharge;
		shaders::ssbo_readonly<float> bed;
		shaders::ssbo_readwrite<std::uint32_t> slots;
		shaders::ssbo_readwrite<std::uint32_t> next_slots;
		shaders::ssbo_readwrite<heightfield_face> faces_x;
		shaders::ssbo_readwrite<heightfield_face> faces_z;
		shaders::ssbo_readonly<heightfield_source> sources;
		shaders::ssbo_readwrite<heightfield_stats_row> stats;
		shaders::ssbo_readwrite<heightfield_sample> profile;
		shaders::ssbo_readonly<std::uint32_t> gate;
		shaders::ssbo_readonly<heightfield_body> bodies;
		shaders::ssbo_readwrite<heightfield_probe> probes;
		shaders::ssbo_readwrite<std::uint32_t> ice;
		shaders::ssbo_readwrite<std::uint32_t> snow;
		shaders::ssbo_readonly<std::uint32_t> open;
		shaders::ssbo_readwrite<float> lift;
		shaders::ssbo_readwrite<float> lifted;
	};

	using heightfield_pass = gpu::specs<
		gpu::types<type_pack<heightfield_source, heightfield_face, heightfield_stats_row, heightfield_sample, heightfield_body, heightfield_probe>>,
		gpu::bindings<heightfield_bindings>,
		gpu::push_constant<heightfield_push_constants>,
		gpu::helpers<"Fluid/heightfield_region", "Fluid/heightfield_cover", "Fluid/heightfield_floor", "Fluid/heightfield_store", "Fluid/heightfield_common">
	>;

	constexpr std::uint32_t heightfield_threads = 64;

	template <fixed_string BodyPath>
	using heightfield_compute = gpu::compute_entry<
		gpu::body_path<BodyPath>,
		heightfield_pass,
		gpu::threads<heightfield_threads>
	>;

	using flux_entry = heightfield_compute<"Fluid/heightfield_flux">;
	using update_entry = heightfield_compute<"Fluid/heightfield_update">;
	using claim_entry = heightfield_compute<"Fluid/heightfield_claim">;
	using clear_entry = heightfield_compute<"Fluid/heightfield_clear">;
	using reduce_entry = heightfield_compute<"Fluid/heightfield_reduce">;
	using profile_entry = heightfield_compute<"Fluid/heightfield_profile">;
	using probe_entry = gpu::compute_entry<
		gpu::body_path<"Fluid/heightfield_probe_bodies">,
		heightfield_pass,
		gpu::helpers<"Fluid/heightfield_probe">,
		gpu::threads<64>
	>;
	using weather_entry = heightfield_compute<"Fluid/heightfield_weather">;
	using lift_entry = heightfield_compute<"Fluid/heightfield_lift">;
	using lifted_entry = heightfield_compute<"Fluid/heightfield_lifted">;

	using heightfield_args = gpu::binding_args<heightfield_bindings>;

	constexpr float courant_scale = 1.0e6f;

	auto stats_bytes() -> std::size_t;

	auto profile_bytes() -> std::size_t;

	auto probe_bytes() -> std::size_t;

	auto wide_units(
		std::uint32_t lo,
		std::uint32_t hi
	) -> std::int64_t;

	auto apply_forcing(
		heightfield_push_constants& pc,
		const basin_forcing& forcing
	) -> void;

	auto push_constants_of(
		std::uint32_t x,
		std::uint32_t z,
		const std::array<basin_edge, 4>& edges,
		const fluid_basin& basin,
		const basin_region& region,
		std::uint32_t slots,
		std::uint32_t sources,
		std::uint64_t tick
	) -> heightfield_push_constants;

	constexpr std::size_t gate_bytes = 4 * sizeof(std::uint32_t);
}

auto gse::fluid::depth_unit() -> length_t<double> {
	return meters(1.0e-8);
}

auto gse::fluid::dry_depth() -> length_t<double> {
	return meters(1.0e-6);
}

auto gse::fluid::heightfield_substep() -> time_t<double> {
	return system_clock::fixed_dt<time_t<double>>() / static_cast<double>(heightfield.substeps);
}

auto gse::fluid::stats_bytes() -> std::size_t {
	return static_cast<std::size_t>(heightfield.ring_ticks) * heightfield.liquid_slots * sizeof(heightfield_stats_row);
}

auto gse::fluid::profile_bytes() -> std::size_t {
	return static_cast<std::size_t>(heightfield.profile_ring) * heightfield.line_budget * sizeof(heightfield_sample);
}

auto gse::fluid::probe_bytes() -> std::size_t {
	return static_cast<std::size_t>(heightfield.ring_ticks) * heightfield.body_slots * sizeof(heightfield_probe);
}

auto gse::fluid::probe_row_base(const std::uint64_t tick) -> std::uint32_t {
	return static_cast<std::uint32_t>(tick % heightfield.ring_ticks) * heightfield.body_slots;
}

auto gse::fluid::footprint_of(const fluid_basin& basin, const vec3<position_t<double>>& center, const basin_plan& plan) -> std::optional<basin_cover> {
	if (!inside_basin(basin, center)) {
		return std::nullopt;
	}
	const auto [nx, nz] = basin_cells(basin);
	const length_t<double> half_x = quantity_cast<length_t<double>>(plan.size.x()) * 0.5;
	const length_t<double> half_z = quantity_cast<length_t<double>>(plan.size.y()) * 0.5;
	const double along = std::abs(plan.axis.x());
	const double across = std::abs(plan.axis.y());
	const double taper = std::min(
		static_cast<double>(heightfield.lift_taper),
		2.0 * std::min(half_x, half_z) / basin.cell
	);
	const length_t<double> spread = basin.cell * taper * 0.5;
	const length_t<double> reach_x = (half_x + spread) * along + (half_z + spread) * across;
	const length_t<double> reach_z = (half_x + spread) * across + (half_z + spread) * along;
	const auto span = [&](const position_t<double> c, const position_t<double> lo, const std::uint32_t n, const length_t<double> reach) -> std::array<std::uint32_t, 2> {
		const double first = std::floor((c - reach - lo) / basin.cell);
		const double last = std::ceil((c + reach - lo) / basin.cell);
		return {
			static_cast<std::uint32_t>(std::clamp(first, 0.0, static_cast<double>(n - 1))),
			static_cast<std::uint32_t>(std::clamp(last, first + 1.0, static_cast<double>(n))),
		};
	};
	const auto extent = [&](const position_t<double> c, const position_t<double> lo, const std::uint32_t n, const length_t<double> reach) -> std::array<float, 2> {
		const double cells = n;
		return {
			static_cast<float>(std::clamp((c - reach - lo) / basin.cell, 0.0, cells)),
			static_cast<float>(std::clamp((c + reach - lo) / basin.cell, 0.0, cells)),
		};
	};
	const auto within = [&](const position_t<double> c, const position_t<double> lo, const position_t<double> hi, const length_t<double> reach) {
		return c - reach >= lo && c + reach <= hi;
	};
	const auto [i0, i1] = span(center.x(), basin.min.x(), nx, reach_x);
	const auto [k0, k1] = span(center.z(), basin.min.z(), nz, reach_z);
	return basin_cover{
		.cells = { .i0 = i0, .i1 = i1, .k0 = k0, .k1 = k1 },
		.x = extent(center.x(), basin.min.x(), nx, reach_x),
		.z = extent(center.z(), basin.min.z(), nz, reach_z),
		.center = {
			static_cast<float>((center.x() - basin.min.x()) / basin.cell),
			static_cast<float>((center.z() - basin.min.z()) / basin.cell),
		},
		.axis = {
			static_cast<float>(plan.axis.x()),
			static_cast<float>(plan.axis.y()),
		},
		.half = {
			static_cast<float>(half_x / basin.cell),
			static_cast<float>(half_z / basin.cell),
		},
		.taper = static_cast<float>(taper),
		.inside = within(center.x(), basin.min.x(), basin.max.x(), reach_x) && within(center.z(), basin.min.z(), basin.max.z(), reach_z),
	};
}

auto gse::fluid::wide_units(const std::uint32_t lo, const std::uint32_t hi) -> std::int64_t {
	return static_cast<std::int64_t>((static_cast<std::uint64_t>(hi) << 32) | lo);
}

auto gse::fluid::basin_cells(const fluid_basin& basin) -> std::array<std::uint32_t, 2> {
	const double x = (basin.max.x() - basin.min.x()) / basin.cell;
	const double z = (basin.max.z() - basin.min.z()) / basin.cell;
	assert(
		std::abs(x - std::round(x)) < 1e-6 && std::abs(z - std::round(z)) < 1e-6,
		"a fluid basin's width and depth must be whole numbers of cells"
	);
	return { static_cast<std::uint32_t>(std::round(x)), static_cast<std::uint32_t>(std::round(z)) };
}

auto gse::fluid::rasterise_bed(const fluid_basin& basin, const std::span<const static_obstacle> obstacles) -> std::vector<position_t<double>> {
	const auto [nx, nz] = basin_cells(basin);
	const length_t<double> margin = (basin.max.x() - basin.min.x()) + (basin.max.z() - basin.min.z()) + (basin.max.y() - basin.min.y());
	const fluid_tank open{
		.min = vec3<position_t<double>>(
			basin.min.x() - margin,
			basin.min.y(),
			basin.min.z() - margin
		),
		.max = vec3<position_t<double>>(
			basin.max.x() + margin,
			basin.max.y() + margin,
			basin.max.z() + margin
		),
	};

	std::vector<position_t<double>> bed(static_cast<std::size_t>(nx) * nz);
	task::coarse_parallel(
		nz,
		1,
		[&](const std::size_t k) {
			for (std::uint32_t i = 0; i < nx; ++i) {
				const vec3<position_t<double>> top(
					basin.min.x() + basin.cell * (static_cast<double>(i) + 0.5),
					basin.max.y(),
					basin.min.z() + basin.cell * (static_cast<double>(k) + 0.5)
				);
				bed[i + nx * k] = std::clamp(
					first_surface(open, obstacles, top),
					basin.min.y(),
					basin.max.y()
				);
			}
		},
		trace_id<"fluid::bake_bed">(),
		task::lane::background
	);
	return bed;
}

auto gse::fluid::first_surface(const fluid_tank& open, const std::span<const static_obstacle> obstacles, const vec3<position_t<double>>& from) -> position_t<double> {
	const length_t<double> tolerance = meters(1.0e-7);
	constexpr int march_limit = 4096;
	vec3<position_t<double>> p = from;
	int steps = 0;
	for (length_t<double> distance = signed_distance(open, obstacles, p); distance > tolerance; distance = signed_distance(open, obstacles, p)) {
		p = vec3<position_t<double>>(p.x(), p.y() - distance, p.z());
		assert(
			++steps < march_limit,
			"the fluid surface march did not converge at {}, {}",
			from.x(),
			from.z()
		);
	}
	return p.y();
}

auto gse::fluid::sky_reach() -> length_t<double> {
	return meters(1.0e4);
}

auto gse::fluid::sky_region(const vec3<position_t<double>>& center, const length_t<double> span) -> fluid_tank {
	const length_t<double> half = span * 0.5;
	return {
		.min = vec3<position_t<double>>(
			center.x() - half,
			center.y() - sky_reach(),
			center.z() - half
		),
		.max = vec3<position_t<double>>(
			center.x() + half,
			center.y() + sky_reach(),
			center.z() + half
		),
	};
}

auto gse::fluid::bake_sky(const vec3<position_t<double>>& center, const length_t<double> span, const length_t<double> cell, const std::span<const static_obstacle> obstacles) -> sky_map {
	const fluid_tank region = sky_region(center, span);
	const fluid_tank open{
		.min = vec3<position_t<double>>(
			region.min.x() - span,
			region.min.y(),
			region.min.z() - span
		),
		.max = vec3<position_t<double>>(
			region.max.x() + span,
			region.max.y() + span,
			region.max.z() + span
		),
	};
	const auto columns = static_cast<std::uint32_t>(std::ceil(span / cell));
	sky_map sky{
		.min_x = region.min.x(),
		.min_z = region.min.z(),
		.cell = cell,
		.x = columns,
		.z = columns,
	};
	sky.top.resize(static_cast<std::size_t>(columns) * columns);
	task::coarse_parallel(
		columns,
		1,
		[&](const std::size_t k) {
			for (std::uint32_t i = 0; i < columns; ++i) {
				const vec3<position_t<double>> top(
					sky.min_x + cell * (static_cast<double>(i) + 0.5),
					region.max.y(),
					sky.min_z + cell * (static_cast<double>(k) + 0.5)
				);
				sky.top[i + columns * k] = first_surface(open, obstacles, top);
			}
		},
		trace_id<"fluid::bake_sky">(),
		task::lane::background
	);
	return sky;
}

auto gse::fluid::sky_open(const fluid_basin& basin, const std::span<const static_obstacle> obstacles, const std::span<const position_t<double>> bed) -> std::vector<std::uint32_t> {
	const auto [nx, nz] = basin_cells(basin);
	const length_t<double> margin = (basin.max.x() - basin.min.x()) + (basin.max.z() - basin.min.z()) + sky_reach();
	const fluid_tank open{
		.min = vec3<position_t<double>>(
			basin.min.x() - margin,
			basin.min.y(),
			basin.min.z() - margin
		),
		.max = vec3<position_t<double>>(
			basin.max.x() + margin,
			basin.max.y() + margin,
			basin.max.z() + margin
		),
	};
	const length_t<double> tolerance = basin.cell * 1.0e-3;

	std::vector<std::uint32_t> mask(bed.size());
	task::coarse_parallel(
		nz,
		1,
		[&](const std::size_t k) {
			for (std::uint32_t i = 0; i < nx; ++i) {
				const vec3<position_t<double>> top(
					basin.min.x() + basin.cell * (static_cast<double>(i) + 0.5),
					basin.max.y() + sky_reach(),
					basin.min.z() + basin.cell * (static_cast<double>(k) + 0.5)
				);
				if (first_surface(open, obstacles, top) <= bed[i + nx * k] + tolerance) {
					mask[i + nx * k] = 1u;
				}
				else {
					mask[i + nx * k] = 0u;
				}
			}
		},
		trace_id<"fluid::bake_sky_open">(),
		task::lane::background
	);
	return mask;
}

auto gse::fluid::inside_basin(const fluid_basin& basin, const vec3<position_t<double>>& point) -> bool {
	return point.x() >= basin.min.x() && point.x() <= basin.max.x() && point.z() >= basin.min.z() && point.z() <= basin.max.z();
}

auto gse::fluid::side_of(const fluid_basin& basin, const vec3<position_t<double>>& point) -> std::optional<basin_side> {
	const bool along_x = point.x() >= basin.min.x() && point.x() <= basin.max.x();
	const bool along_z = point.z() >= basin.min.z() && point.z() <= basin.max.z();
	if (along_z && point.x() < basin.min.x() && point.x() >= basin.min.x() - basin.cell) {
		return basin_side::west;
	}
	if (along_z && point.x() > basin.max.x() && point.x() <= basin.max.x() + basin.cell) {
		return basin_side::east;
	}
	if (along_x && point.z() < basin.min.z() && point.z() >= basin.min.z() - basin.cell) {
		return basin_side::south;
	}
	if (along_x && point.z() > basin.max.z() && point.z() <= basin.max.z() + basin.cell) {
		return basin_side::north;
	}
	return std::nullopt;
}

auto gse::fluid::depth_units(const length_t<double> depth) -> std::int32_t {
	const double units = std::round(depth / depth_unit());
	assert(
		units >= 0.0 && units <= static_cast<double>(std::numeric_limits<std::int32_t>::max()),
		"a fluid depth of {} does not fit the fixed-point store",
		depth
	);
	return static_cast<std::int32_t>(units);
}

auto gse::fluid::surface_ceiling(const fluid_basin& basin) -> length_t<double> {
	return (basin.max.y() - basin.min.y()) + depth_unit() * static_cast<double>(
		std::numeric_limits<std::int32_t>::max()
	);
}

auto gse::fluid::still_depths(const fluid_basin& basin, const std::span<const position_t<double>> bed) -> std::vector<std::int32_t> {
	std::vector<std::int32_t> depth;
	depth.reserve(bed.size());
	for (const position_t<double> floor : bed) {
		depth.push_back(
			basin.level ? depth_units(std::max(length_t<double>(*basin.level - floor), length_t<double>{})) : 0
		);
	}
	return depth;
}

auto gse::fluid::held_volume(const heightfield_scene& scene, const std::int64_t units) -> volume_t<double> {
	return depth_unit() * scene.basin.cell * scene.basin.cell * static_cast<double>(units);
}

auto gse::fluid::basin_liquids(const fluid_basin& basin, const std::span<const id> fed) -> std::vector<id> {
	std::vector<id> liquids{ basin.liquid };
	for (const id liquid : fed) {
		if (!std::ranges::contains(liquids, liquid)) {
			liquids.push_back(liquid);
		}
	}
	assert(
		liquids.size() <= heightfield.liquid_slots,
		"a fluid basin holds {} liquids, over the {} slots",
		liquids.size(),
		heightfield.liquid_slots
	);
	return liquids;
}

auto gse::fluid::push_constants_of(const std::uint32_t x, const std::uint32_t z, const std::array<basin_edge, 4>& edges, const fluid_basin& basin, const basin_region& region, const std::uint32_t slots, const std::uint32_t sources, const std::uint64_t tick) -> heightfield_push_constants {
	const auto level = [&](const basin_side side) {
		return quantity_cast<length_t<float, meters>>(
			length_t<double>(edges[std::to_underlying(side)].level - basin.min.y())
		);
	};
	const auto kind = [&](const basin_side side) {
		return static_cast<std::uint32_t>(edges[std::to_underlying(side)].kind);
	};
	const auto inflow = [&](const basin_side side) {
		return edges[std::to_underlying(side)].inflow_units;
	};
	return {
		.grid_x = x,
		.grid_z = z,
		.tick = static_cast<std::uint32_t>(tick),
		.row_base = static_cast<std::uint32_t>(tick % heightfield.ring_ticks) * heightfield.liquid_slots,
		.slot_count = slots,
		.source_count = sources,
		.profile_base = static_cast<std::uint32_t>((tick / heightfield.profile_ticks) % heightfield.profile_ring) * heightfield.line_budget,
		.line_z = z / 2,
		.line_count = std::min(x, heightfield.line_budget),
		.west_kind = kind(basin_side::west),
		.east_kind = kind(basin_side::east),
		.south_kind = kind(basin_side::south),
		.north_kind = kind(basin_side::north),
		.west_inflow = inflow(basin_side::west),
		.east_inflow = inflow(basin_side::east),
		.south_inflow = inflow(basin_side::south),
		.north_inflow = inflow(basin_side::north),
		.west_level = level(basin_side::west),
		.east_level = level(basin_side::east),
		.south_level = level(basin_side::south),
		.north_level = level(basin_side::north),
		.cell = quantity_cast<length_t<float, meters>>(basin.cell),
		.depth_unit = quantity_cast<length_t<float, meters>>(depth_unit()),
		.dry_depth = quantity_cast<length_t<float, meters>>(dry_depth()),
		.dt = quantity_cast<time_t<float, seconds>>(heightfield_substep()),
		.gravity = quantity_cast<acceleration_t<float, meters_per_second_squared>>(
			vbd::gravity_magnitude()
		),
		.courant_scale = courant_scale,
		.region_i0 = region.i0,
		.region_i1 = region.i1,
		.region_k0 = region.k0,
		.region_k1 = region.k1,
		.body_count = 0,
		.probe_base = probe_row_base(tick),
		.water_slot = unowned_slot,
	};
}

auto gse::fluid::apply_forcing(heightfield_push_constants& pc, const basin_forcing& forcing) -> void {
	pc.rain_units = forcing.rain;
	pc.snow_units = forcing.snow;
	pc.melt_units = forcing.melt;
	pc.evaporation_units = forcing.evaporation;
	pc.infiltration_units = forcing.infiltration;
	pc.freeze_0 = forcing.freeze[0];
	pc.freeze_1 = forcing.freeze[1];
	pc.freeze_2 = forcing.freeze[2];
	pc.freeze_3 = forcing.freeze[3];
}

auto gse::fluid::heightfield_solver::seed(const shared_view<gpu::context::data> gpu_s, const heightfield_scene& scene) -> void {
	gpu::device& device = *gpu_s.device;
	const std::uint32_t cells = scene.x * scene.z;
	assert(
		cells <= heightfield.cell_budget,
		"fluid basin needs {} cells, over the budget of {}",
		cells,
		heightfield.cell_budget
	);
	assert(
		scene.sources.size() <= heightfield.source_slots,
		"fluid basin is fed by {} sources, over the {} slots",
		scene.sources.size(),
		heightfield.source_slots
	);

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

	const std::size_t cell_words = static_cast<std::size_t>(cells) * sizeof(std::uint32_t);
	const std::size_t cell_vectors = static_cast<std::size_t>(cells) * sizeof(vec2f);
	const std::size_t faces_x = static_cast<std::size_t>(scene.x + 1) * scene.z;
	const std::size_t faces_z = static_cast<std::size_t>(scene.z + 1) * scene.x;
	const std::size_t source_bytes = heightfield.source_slots * sizeof(heightfield_source);

	buffers storage{
		.depth = create(cell_words, sizeof(std::uint32_t), "fluid.basin_depth"),
		.discharge = create(cell_vectors, sizeof(vec2f), "fluid.basin_discharge"),
		.bed = create(cell_words, sizeof(float), "fluid.basin_bed"),
		.slots = create(cell_words, sizeof(std::uint32_t), "fluid.basin_slots"),
		.next_slots = create(cell_words, sizeof(std::uint32_t), "fluid.basin_next_slots"),
		.faces_x = create(
			faces_x * sizeof(heightfield_face),
			sizeof(heightfield_face),
			"fluid.basin_faces_x"
		),
		.faces_z = create(
			faces_z * sizeof(heightfield_face),
			sizeof(heightfield_face),
			"fluid.basin_faces_z"
		),
		.sources = create(source_bytes, sizeof(heightfield_source), "fluid.basin_sources"),
		.stats = create(stats_bytes(), sizeof(heightfield_stats_row), "fluid.basin_stats"),
		.profile = create(profile_bytes(), sizeof(heightfield_sample), "fluid.basin_profile"),
		.gate = create(gate_bytes, sizeof(std::uint32_t), "fluid.basin_gate"),
		.probes = create(probe_bytes(), sizeof(heightfield_probe), "fluid.basin_probes"),
		.ice = create(cell_words, sizeof(std::uint32_t), "fluid.basin_ice"),
		.snow = create(cell_words, sizeof(std::uint32_t), "fluid.basin_snow"),
		.open = create(cell_words, sizeof(std::uint32_t), "fluid.basin_open"),
		.lift = create(cell_words, sizeof(float), "fluid.basin_lift"),
		.lifted = create(
			heightfield.body_slots * sizeof(float),
			sizeof(float),
			"fluid.basin_lifted"
		),
	};

	seed_upload upload{
		.depth = stage(cell_words, "fluid.seed_basin_depth"),
		.discharge = stage(cell_vectors, "fluid.seed_basin_discharge"),
		.bed = stage(cell_words, "fluid.seed_basin_bed"),
		.slots = stage(cell_words, "fluid.seed_basin_slots"),
		.sources = stage(source_bytes, "fluid.seed_basin_sources"),
		.open = stage(cell_words, "fluid.seed_basin_open"),
	};
	upload.depth.host_write(scene.depth.data(), cell_words);
	assert(
		scene.open.size() == cells,
		"the fluid basin's sky mask covers {} cells of {}",
		scene.open.size(),
		cells
	);
	upload.open.host_write(scene.open.data(), cell_words);

	std::vector<std::uint32_t> owners;
	owners.reserve(cells);
	for (const std::int32_t depth : scene.depth) {
		owners.push_back(depth > 0 ? 0u : unowned_slot);
	}
	upload.slots.host_write(owners.data(), cell_words);

	const float discharge = static_cast<float>(
		(scene.basin.discharge * seconds(1.0) / (meters(1.0) * meters(1.0)))
	);
	std::vector<vec2f> flow;
	std::vector<float> bed;
	flow.reserve(cells);
	bed.reserve(cells);
	for (std::size_t c = 0; c < cells; ++c) {
		flow.push_back(vec2f(scene.depth[c] > 0 ? discharge : 0.f, 0.f));
		bed.push_back(
			static_cast<float>(length_t<double>(scene.bed[c] - scene.basin.min.y()).as<meters>())
		);
	}
	upload.discharge.host_write(flow.data(), cell_vectors);
	upload.bed.host_write(bed.data(), cell_words);

	std::array<heightfield_source, heightfield.source_slots> table{};
	for (std::size_t s = 0; s < scene.sources.size(); ++s) {
		const basin_source& source = scene.sources[s];
		table[s] = {
			.cell = source.cell,
			.slot = source.slot,
			.units = source.units,
			.until_tick = static_cast<std::uint32_t>(
				std::min<std::uint64_t>(
					source.until_tick,
					std::numeric_limits<std::uint32_t>::max()
				)
			),
		};
	}
	upload.sources.host_write(table.data(), source_bytes);

	m_live.emplace(live{
		.shaders = {
			.flux = gpu::build_compute_program(device, flux_entry::pod),
			.update = gpu::build_compute_program(device, update_entry::pod),
			.claim = gpu::build_compute_program(device, claim_entry::pod),
			.clear = gpu::build_compute_program(device, clear_entry::pod),
			.reduce = gpu::build_compute_program(device, reduce_entry::pod),
			.profile = gpu::build_compute_program(device, profile_entry::pod),
			.probe = gpu::build_compute_program(device, probe_entry::pod),
			.weather = gpu::build_compute_program(device, weather_entry::pod),
			.lift = gpu::build_compute_program(device, lift_entry::pod),
			.lifted = gpu::build_compute_program(device, lifted_entry::pod),
		},
		.storage = std::move(storage),
		.marks = {
			.begin = find_or_generate_id("fluid::heightfield::begin"),
			.lift = find_or_generate_id("fluid::heightfield::lift"),
			.clear = find_or_generate_id("fluid::heightfield::clear"),
			.weather = find_or_generate_id("fluid::heightfield::weather"),
			.substeps = find_or_generate_id("fluid::heightfield::substeps"),
			.reduce = find_or_generate_id("fluid::heightfield::reduce"),
			.probe = find_or_generate_id("fluid::heightfield::probe"),
			.profile = find_or_generate_id("fluid::heightfield::profile"),
			.finish = find_or_generate_id("fluid::heightfield::finish"),
		},
		.upload = std::move(upload),
		.readback = gpu_s.render_graph->create_readback_channel(
			stats_bytes(),
			"fluid.basin_stats_readback"
		),
		.profile_readback = gpu_s.render_graph->create_readback_channel(
			profile_bytes(),
			"fluid.basin_profile_readback"
		),
		.probe_readback = gpu_s.render_graph->create_readback_channel(
			probe_bytes(),
			"fluid.basin_probe_readback"
		),
		.body_upload = gpu_s.render_graph->create_upload_channel(
			{
				.size = heightfield.body_slots * sizeof(heightfield_body),
				.stride = sizeof(heightfield_body),
				.usage = gpu::buffer_flag::storage,
			},
			"fluid.basin_body_upload"
		),
		.probe_owners = std::vector<std::array<id, heightfield.body_slots>>(heightfield.ring_ticks),
		.basin = scene.basin,
		.x = scene.x,
		.z = scene.z,
		.edges = scene.edges,
		.sources = scene.sources,
		.liquids = scene.liquids,
		.region = scene.region,
		.water_slot = scene.water_slot,
		.open_cells = static_cast<std::uint32_t>(std::ranges::count(scene.open, 1u)),
	});
}

auto gse::fluid::heightfield_solver::seeded() const -> bool {
	return m_live.has_value();
}

auto gse::fluid::heightfield_solver::place(const std::uint64_t first_tick, const std::uint32_t ticks, const std::span<const basin_footprint> footprints) -> void {
	live& l = *m_live;
	assert(
		footprints.size() <= heightfield.body_slots,
		"{} bodies stand in the fluid basin, over the {} body slots",
		footprints.size(),
		heightfield.body_slots
	);
	std::array<heightfield_body, heightfield.body_slots> table{};
	std::array<id, heightfield.body_slots> owners{};
	for (std::size_t b = 0; b < footprints.size(); ++b) {
		const basin_footprint& footprint = footprints[b];
		const basin_cover& cover = footprint.cover;
		table[b] = {
			.i0 = cover.cells.i0,
			.i1 = cover.cells.i1,
			.k0 = cover.cells.k0,
			.k1 = cover.cells.k1,
			.x0 = cover.x[0],
			.x1 = cover.x[1],
			.z0 = cover.z[0],
			.z1 = cover.z[1],
			.center_x = cover.center[0],
			.center_z = cover.center[1],
			.axis_x = cover.axis[0],
			.axis_z = cover.axis[1],
			.half_x = cover.half[0],
			.half_z = cover.half[1],
			.taper = cover.taper,
			.lift = quantity_cast<length_t<float, meters>>(footprint.lift),
		};
		owners[b] = footprint.owner;
	}
	l.body_upload.write_target().host_write(table.data(), sizeof(table));
	l.body_count = static_cast<std::uint32_t>(footprints.size());
	for (std::uint32_t t = 0; t < ticks; ++t) {
		l.probe_owners[(first_tick + t) % heightfield.ring_ticks] = owners;
	}
}

auto gse::fluid::heightfield_solver::force(const std::span<const basin_forcing> forcing) -> void {
	m_live->forcing.assign(forcing.begin(), forcing.end());
}

auto gse::fluid::heightfield_solver::step(const channel_write<gpu::render_pass_request> pass_out, const std::uint64_t first_tick, const std::uint32_t ticks) -> async::task<> {
	auto rec = co_await gpu::pass<heightfield_step_stage>(pass_out).pipeline(program());
	begin(rec);
	for (std::uint32_t t = 0; t < ticks; ++t) {
		record_tick(rec, first_tick + t, t);
	}
	finish(rec);
}

auto gse::fluid::heightfield_solver::program() const -> const gpu::shader_program& {
	return m_live->shaders.clear;
}

auto gse::fluid::heightfield_solver::exchange_view() const -> heightfield_exchange_view {
	const live& l = *m_live;
	const buffers& b = l.storage;
	return {
		.depth = b.depth,
		.discharge = b.discharge,
		.bed = b.bed,
		.slots = b.slots,
		.gate = b.gate,
		.bodies = l.body_upload.current(),
		.probes = b.probes,
		.lift = b.lift,
		.lifted = b.lifted,
		.body_count = l.body_count,
	};
}

auto gse::fluid::heightfield_solver::render_view() const -> heightfield_render_view {
	const live& l = *m_live;
	const buffers& b = l.storage;
	return {
		.depth = b.depth.slot(),
		.discharge = b.discharge.slot(),
		.bed = b.bed.slot(),
		.slots = b.slots.slot(),
		.ice = b.ice.slot(),
		.snow = b.snow.slot(),
		.open = b.open.slot(),
		.gate = b.gate.slot(),
		.lift = b.lift.slot(),
		.body_count = l.body_count,
	};
}

auto gse::fluid::heightfield_solver::begin(gpu::recording_context& rec) -> void {
	live& l = *m_live;
	const buffers& b = l.storage;
	const std::uint32_t cells = l.x * l.z;
	rec.mark(l.marks.begin);
	l.profiled = false;
	if (l.upload) {
		const std::size_t cell_words = static_cast<std::size_t>(cells) * sizeof(std::uint32_t);
		rec.fill_buffer(b.stats, 0, stats_bytes());
		rec.fill_buffer(b.profile, 0, profile_bytes());
		rec.fill_buffer(b.gate, 0, gate_bytes);
		rec.fill_buffer(b.probes, 0, probe_bytes());
		rec.fill_buffer(b.ice, 0, cell_words);
		rec.fill_buffer(b.snow, 0, cell_words);
		rec.copy_buffer(l.upload->open, b.open, cell_words);
		rec.copy_buffer(l.upload->depth, b.depth, cell_words);
		rec.copy_buffer(
			l.upload->discharge,
			b.discharge,
			static_cast<std::size_t>(cells) * sizeof(vec2f)
		);
		rec.copy_buffer(l.upload->bed, b.bed, cell_words);
		rec.copy_buffer(l.upload->slots, b.slots, cell_words);
		rec.copy_buffer(
			l.upload->sources,
			b.sources,
			heightfield.source_slots * sizeof(heightfield_source)
		);
		l.upload.reset();
	}
}

auto gse::fluid::heightfield_solver::finish(gpu::recording_context& rec) -> void {
	live& l = *m_live;
	const buffers& b = l.storage;
	rec.mark(l.marks.finish);
	rec.copy_buffer(
		b.stats,
		l.readback.publish_target(++l.generation, stats_bytes()),
		stats_bytes()
	);
	if (l.profiled) {
		rec.copy_buffer(
			b.profile,
			l.profile_readback.publish_target(++l.profile_generation, profile_bytes()),
			profile_bytes()
		);
	}
	if (l.body_count > 0) {
		rec.copy_buffer(
			b.probes,
			l.probe_readback.publish_target(++l.probe_generation, probe_bytes()),
			probe_bytes()
		);
	}
}

auto gse::fluid::heightfield_solver::record_tick(gpu::recording_context& rec, const std::uint64_t tick, const std::uint32_t index) -> void {
	live& l = *m_live;
	const programs& shaders = l.shaders;
	const buffers& b = l.storage;
	const std::uint32_t cells = l.x * l.z;

	const heightfield_args args{
		.depth = b.depth,
		.discharge = b.discharge,
		.bed = b.bed,
		.slots = b.slots,
		.next_slots = b.next_slots,
		.faces_x = b.faces_x,
		.faces_z = b.faces_z,
		.sources = b.sources,
		.stats = b.stats,
		.profile = b.profile,
		.gate = b.gate,
		.bodies = l.body_upload.current(),
		.probes = b.probes,
		.ice = b.ice,
		.snow = b.snow,
		.open = b.open,
		.lift = b.lift,
		.lifted = b.lifted,
	};

	heightfield_push_constants pc = push_constants_of(
		l.x,
		l.z,
		l.edges,
		l.basin,
		l.region,
		static_cast<std::uint32_t>(l.liquids.size()),
		static_cast<std::uint32_t>(l.sources.size()),
		tick
	);
	pc.body_count = l.body_count;
	pc.water_slot = l.water_slot;
	if (index < l.forcing.size()) {
		apply_forcing(pc, l.forcing[index]);
	}

	if (index == 0 && l.body_count > 0) {
		rec.mark(l.marks.lift);
		rec.bind(shaders.lift);
		rec.dispatch<lift_entry>(pc, args, gpu::group_count<lift_entry>(cells));

		rec.bind(shaders.lifted);
		rec.dispatch<lifted_entry>(
			pc,
			args,
			gpu::group_count<lifted_entry>(l.body_count * heightfield_threads)
		);
	}

	rec.mark(l.marks.clear);
	rec.bind(shaders.clear);
	rec.dispatch<clear_entry>(pc, args, gpu::group_count<clear_entry>(pc.slot_count));

	if (l.water_slot != unowned_slot) {
		rec.mark(l.marks.weather);
		rec.bind(shaders.weather);
		rec.dispatch<weather_entry>(pc, args, gpu::group_count<weather_entry>(cells));
	}

	static_assert(heightfield.substeps % 2 == 0, "the heightfield's cell owners alternate between two buffers each substep, so a tick must end on the buffer it started on");
	heightfield_args swapped = args;
	std::swap(swapped.slots, swapped.next_slots);
	const std::array<const heightfield_args*, 2> owners{ &args, &swapped };

	rec.mark(l.marks.substeps);
	for (std::uint32_t sub = 0; sub < heightfield.substeps; ++sub) {
		const heightfield_args& claiming = *owners[sub % 2];
		const heightfield_args& claimed = *owners[(sub + 1) % 2];

		rec.bind(shaders.claim);
		rec.dispatch<claim_entry>(pc, claiming, gpu::group_count<claim_entry>(cells));

		rec.bind(shaders.flux);
		rec.dispatch<flux_entry>(pc, claimed, gpu::group_count<flux_entry>(cells));

		rec.bind(shaders.update);
		rec.dispatch<update_entry>(pc, claimed, gpu::group_count<update_entry>(cells));
	}

	rec.mark(l.marks.reduce);
	rec.bind(shaders.reduce);
	rec.dispatch<reduce_entry>(pc, args, gpu::group_count<reduce_entry>(cells));

	if (l.body_count > 0) {
		rec.mark(l.marks.probe);
		rec.bind(shaders.probe);
		rec.dispatch<probe_entry>(pc, args, gpu::group_count<probe_entry>(l.body_count));
	}

	if (tick % heightfield.profile_ticks == 0) {
		rec.mark(l.marks.profile);
		rec.bind(shaders.profile);
		rec.dispatch<profile_entry>(pc, args, gpu::group_count<profile_entry>(pc.line_count));
		l.profiled = true;
	}
}

auto gse::fluid::heightfield_solver::collect(std::vector<heightfield_row>& rows, std::vector<profile_row>& profiles) -> void {
	const live& l = *m_live;
	const time_t<double> fixed_dt = system_clock::fixed_dt<time_t<double>>();
	const volume_t<double> unit_volume = depth_unit() * l.basin.cell * l.basin.cell;

	if (const gpu::readback_view view = l.readback.latest(); !view.bytes.empty()) {
		const std::span<const heightfield_stats_row> ring(
			reinterpret_cast<const heightfield_stats_row*>(view.bytes.data()),
			view.bytes.size() / sizeof(heightfield_stats_row)
		);
		for (std::uint64_t tick = m_collected_tick + 1;; ++tick) {
			const std::size_t base = static_cast<std::size_t>(tick % heightfield.ring_ticks) * heightfield.liquid_slots;
			if (ring[base].tick != static_cast<std::uint32_t>(tick)) {
				break;
			}
			for (std::size_t slot = 0; slot < l.liquids.size(); ++slot) {
				const heightfield_stats_row& row = ring[base + slot];
				m_inflow[slot] += wide_units(row.inflow_lo, row.inflow_hi);
				m_outflow[slot] += wide_units(row.outflow_lo, row.outflow_hi);
				m_precipitated[slot] += wide_units(row.precipitated_lo, row.precipitated_hi);
				m_snowfall[slot] += wide_units(row.snowfall_lo, row.snowfall_hi);
				m_evaporated[slot] += wide_units(row.evaporated_lo, row.evaporated_hi);
				m_infiltrated[slot] += wide_units(row.infiltrated_lo, row.infiltrated_hi);
				m_refused[slot] += wide_units(row.refused_lo, row.refused_hi);
				m_overflowed[slot] += wide_units(row.overflowed_lo, row.overflowed_hi);
				const std::int64_t volume = wide_units(row.volume_lo, row.volume_hi);
				rows.push_back({
					.tick = tick,
					.at = fixed_dt * static_cast<double>(tick),
					.liquid = l.liquids[slot],
					.volume_units = volume,
					.inflow_units = m_inflow[slot],
					.outflow_units = m_outflow[slot],
					.volume = unit_volume * static_cast<double>(volume),
					.inflow = unit_volume * static_cast<double>(m_inflow[slot]),
					.outflow = unit_volume * static_cast<double>(m_outflow[slot]),
					.courant = static_cast<double>(row.courant) / courant_scale,
					.negative = row.negative,
					.wet_cells = row.wet_cells,
					.crossed = row.crossed,
					.orphans = row.orphans,
					.precipitated_units = m_precipitated[slot],
					.snowfall_units = m_snowfall[slot],
					.evaporated_units = m_evaporated[slot],
					.infiltrated_units = m_infiltrated[slot],
					.ice_units = wide_units(row.ice_lo, row.ice_hi),
					.snow_units = wide_units(row.snow_lo, row.snow_hi),
					.open_cells = l.open_cells,
					.forced_rain = row.forced_rain,
					.forced_snow = row.forced_snow,
					.forced_melt = row.forced_melt,
					.forced_evaporation = row.forced_evaporation,
					.forced_freeze = row.forced_freeze,
					.refused_units = m_refused[slot],
					.overflowed_units = m_overflowed[slot],
				});
			}
			m_collected_tick = tick;
		}
	}

	const gpu::readback_view view = l.profile_readback.latest();
	if (view.bytes.empty()) {
		return;
	}
	const std::span<const heightfield_sample> ring(
		reinterpret_cast<const heightfield_sample*>(view.bytes.data()),
		view.bytes.size() / sizeof(heightfield_sample)
	);
	const std::uint32_t count = std::min(l.x, heightfield.line_budget);
	for (std::uint64_t tick = m_profiled_tick + heightfield.profile_ticks;; tick += heightfield.profile_ticks) {
		const std::size_t base = static_cast<std::size_t>((tick / heightfield.profile_ticks) % heightfield.profile_ring) * heightfield.line_budget;
		if (ring[base].tick != static_cast<std::uint32_t>(tick)) {
			break;
		}
		for (std::uint32_t i = 0; i < count; ++i) {
			const heightfield_sample& sample = ring[base + i];
			profiles.push_back({
				.tick = tick,
				.at = fixed_dt * static_cast<double>(tick),
				.index = i,
				.x = l.basin.min.x() + l.basin.cell * (static_cast<double>(i) + 0.5),
				.bed = l.basin.min.y() + quantity_cast<length_t<double>>(sample.bed),
				.depth = quantity_cast<length_t<double>>(sample.depth),
				.discharge = meters(1.0) * meters(1.0) / seconds(1.0) * static_cast<double>(
					sample.discharge
				),
			});
		}
		m_profiled_tick = tick;
	}
}

auto gse::fluid::heightfield_solver::sampled(std::vector<body_sample>& samples, const std::uint64_t seen) const -> void {
	const live& l = *m_live;
	const gpu::readback_view view = l.probe_readback.latest();
	if (view.bytes.empty()) {
		return;
	}
	const std::span<const heightfield_probe> ring(
		reinterpret_cast<const heightfield_probe*>(view.bytes.data()),
		view.bytes.size() / sizeof(heightfield_probe)
	);
	std::uint32_t newest = 0;
	for (std::size_t t = 0; t < heightfield.ring_ticks; ++t) {
		const std::uint32_t tick = ring[t * heightfield.body_slots].tick;
		if (tick <= seen) {
			newest = std::max(newest, tick);
		}
	}
	const std::size_t base = static_cast<std::size_t>(newest % heightfield.ring_ticks) * heightfield.body_slots;
	const std::array<id, heightfield.body_slots>& owners = l.probe_owners[newest % heightfield.ring_ticks];
	for (std::size_t b = 0; b < heightfield.body_slots; ++b) {
		const heightfield_probe& probe = ring[base + b];
		if (probe.tick == 0 || probe.tick != newest) {
			continue;
		}
		samples.push_back({
			.owner = owners[b],
			.tick = probe.tick,
			.slot = probe.slot,
			.surface = l.basin.min.y() + quantity_cast<length_t<double>>(probe.surface),
			.depth = quantity_cast<length_t<double>>(probe.depth),
			.flow_x = quantity_cast<velocity_t<double>>(probe.flow_x),
			.flow_z = quantity_cast<velocity_t<double>>(probe.flow_z),
			.lifted = quantity_cast<volume_t<double>>(probe.lifted),
		});
	}
}
