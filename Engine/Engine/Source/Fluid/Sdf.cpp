module gse.fluid:sdf_impl;

import std;

import gse.assert;
import gse.concurrency;
import gse.core;
import gse.math;
import gse.meta;
import gse.physics;

import :sdf;

namespace gse::fluid {
	struct kernel_sample {
		int i = 0;
		int j = 0;
		int k = 0;
		double weight = 0.0;
	};

	enum class lattice_class : std::uint8_t {
		open,
		solid,
		tie
	};

	struct half_lattice {
		std::array<std::uint32_t, 3> points{};
		std::array<std::uint32_t, 3> bricks{};
		int reach = 0;
		std::vector<lattice_class> classes;
		std::vector<std::vector<std::uint32_t>> nearby;
	};

	constexpr std::uint32_t lattice_brick = 8;

	auto kernel_samples(
		length_t<double> step,
		length_t<double> smoothing
	) -> std::vector<kernel_sample>;

	auto lattice_point(
		const fluid_tank& tank,
		length_t<double> cell,
		double i,
		double j,
		double k
	) -> vec3<position_t<double>>;

	auto brick_slack(
		length_t<double> spacing
	) -> length_t<double>;

	auto nearby_obstacles(
		const fluid_tank& tank,
		std::span<const static_obstacle> obstacles,
		const vec3<position_t<double>>& center,
		length_t<double> slack
	) -> std::vector<std::uint32_t>;

	auto nearby_distance(
		const fluid_tank& tank,
		std::span<const static_obstacle> obstacles,
		std::span<const std::uint32_t> nearby,
		const vec3<position_t<double>>& p
	) -> length_t<double>;

	auto intrudes(
		const fluid_tank& tank,
		const boundary_grid& grid,
		length_t<double> cell,
		const static_obstacle& obstacle
	) -> bool;

	auto classify_lattice(
		const fluid_tank& tank,
		std::span<const static_obstacle> inside,
		const boundary_grid& grid,
		length_t<double> cell,
		int reach
	) -> half_lattice;

	auto along(
		const vec3<position_t<double>>& p,
		const static_obstacle& obstacle,
		const vec3d& axis
	) -> length_t<double>;

	auto obstacle_distance(
		const static_obstacle& obstacle,
		const vec3<position_t<double>>& p
	) -> length_t<double>;

	auto tank_distance(
		const fluid_tank& tank,
		const vec3<position_t<double>>& p
	) -> length_t<double>;

	auto node_count(
		position_t<double> from,
		position_t<double> to,
		length_t<double> cell
	) -> std::uint32_t;
}

auto gse::fluid::kernel_samples(const length_t<double> step, const length_t<double> smoothing) -> std::vector<kernel_sample> {
	const auto reach = static_cast<int>(std::ceil(smoothing / step));
	std::vector<kernel_sample> samples;
	double total = 0.0;
	for (int k = -reach; k <= reach; ++k) {
		for (int j = -reach; j <= reach; ++j) {
			for (int i = -reach; i <= reach; ++i) {
				const double u2 = static_cast<double>(i * i + j * j + k * k) * (step / smoothing) * (step / smoothing);
				if (u2 >= 1.0) {
					continue;
				}
				const double weight = (1.0 - u2) * (1.0 - u2) * (1.0 - u2);
				samples.push_back({ .i = i, .j = j, .k = k, .weight = weight });
				total += weight;
			}
		}
	}
	for (kernel_sample& sample : samples) {
		sample.weight /= total;
	}
	return samples;
}

auto gse::fluid::along(const vec3<position_t<double>>& p, const static_obstacle& obstacle, const vec3d& axis) -> length_t<double> {
	return length_t<double>((p.x() - obstacle.center.x()) * axis.x() + (p.y() - obstacle.center.y()) * axis.y() + (p.z() - obstacle.center.z()) * axis.z());
}

auto gse::fluid::obstacle_distance(const static_obstacle& obstacle, const vec3<position_t<double>>& p) -> length_t<double> {
	const length_t<double> x = along(p, obstacle, obstacle.axis_x);
	const length_t<double> y = along(p, obstacle, obstacle.axis_y);
	const length_t<double> z = along(p, obstacle, obstacle.axis_z);
	const length_t<double> zero{};

	length_t<double> distance;
	match(obstacle.shape)
		.if_is([&](const physics::box_shape& s) {
			const length_t<double> dx = abs(x) - quantity_cast<length_t<double>>(s.size.x()) * 0.5;
			const length_t<double> dy = abs(y) - quantity_cast<length_t<double>>(s.size.y()) * 0.5;
			const length_t<double> dz = abs(z) - quantity_cast<length_t<double>>(s.size.z()) * 0.5;
			const length_t<double> outside = magnitude(vec3<length_t<double>>(std::max(dx, zero), std::max(dy, zero), std::max(dz, zero)));
			const length_t<double> inside = std::min(std::max(dx, std::max(dy, dz)), zero);
			distance = outside + inside;
		})
		.else_if_is([&](const physics::sphere_shape& s) {
			distance = magnitude(vec3<length_t<double>>(x, y, z)) - quantity_cast<length_t<double>>(s.radius);
		})
		.else_if_is([&](const physics::capsule_shape& s) {
			const length_t<double> half = quantity_cast<length_t<double>>(s.half_height);
			distance = magnitude(vec3<length_t<double>>(x, y - std::clamp(y, -half, half), z)) - quantity_cast<length_t<double>>(s.radius);
		});
	return distance;
}

auto gse::fluid::tank_distance(const fluid_tank& tank, const vec3<position_t<double>>& p) -> length_t<double> {
	const length_t<double> zero{};
	const length_t<double> ex = length_t<double>(std::min(p.x() - tank.min.x(), tank.max.x() - p.x()));
	const length_t<double> ey = length_t<double>(std::min(p.y() - tank.min.y(), tank.max.y() - p.y()));
	const length_t<double> ez = tank.depth == depth_boundary::periodic ? std::max(ex, ey) : length_t<double>(std::min(p.z() - tank.min.z(), tank.max.z() - p.z()));
	if (ex >= zero && ey >= zero && ez >= zero) {
		return std::min(ex, std::min(ey, ez));
	}
	return -magnitude(vec3<length_t<double>>(std::min(ex, zero), std::min(ey, zero), std::min(ez, zero)));
}

auto gse::fluid::node_count(const position_t<double> from, const position_t<double> to, const length_t<double> cell) -> std::uint32_t {
	return static_cast<std::uint32_t>(std::ceil((to - from) / cell - 1e-9)) + 1;
}

auto gse::fluid::half_space_fraction(const length_t<double> distance, const length_t<double> smoothing) -> double {
	const double u = std::max(distance / smoothing, 0.0);
	if (u >= 1.0) {
		return 0.0;
	}
	const auto tail = [](const double x) {
		const double x2 = x * x;
		return x * (1.0 + x2 * (-4.0 / 3.0 + x2 * (6.0 / 5.0 + x2 * (-4.0 / 7.0 + x2 / 9.0))));
	};
	return 315.0 / 256.0 * (tail(1.0) - tail(u));
}

auto gse::fluid::body_fraction(const length_t<double> distance, const length_t<double> smoothing) -> double {
	if (distance >= length_t<double>{}) {
		return half_space_fraction(distance, smoothing);
	}
	return 1.0 - half_space_fraction(-distance, smoothing);
}

auto gse::fluid::obstacle_of(const physics::transform_component& transform, const obstacle_shape& shape) -> static_obstacle {
	const auto axis = [&](const vec3f& local) {
		const vec3f world = rotate_vector(transform.orientation, local);
		return vec3d(world.x(), world.y(), world.z());
	};
	return {
		.center = vec3<position_t<double>>(
			quantity_cast<position_t<double>>(transform.position.x()),
			quantity_cast<position_t<double>>(transform.position.y()),
			quantity_cast<position_t<double>>(transform.position.z())
		),
		.axis_x = axis(vec3f(1.f, 0.f, 0.f)),
		.axis_y = axis(vec3f(0.f, 1.f, 0.f)),
		.axis_z = axis(vec3f(0.f, 0.f, 1.f)),
		.shape = shape,
	};
}

auto gse::fluid::signed_distance(const fluid_tank& tank, const std::span<const static_obstacle> obstacles, const vec3<position_t<double>>& p) -> length_t<double> {
	length_t<double> distance = tank_distance(tank, p);
	for (const static_obstacle& obstacle : obstacles) {
		distance = std::min(distance, obstacle_distance(obstacle, p));
	}
	return distance;
}

auto gse::fluid::bake_boundary(const fluid_tank& tank, const std::span<const static_obstacle> obstacles, const length_t<double> cell, const length_t<double> smoothing) -> boundary_field {
	const bool periodic = tank.depth == depth_boundary::periodic;

	boundary_field field{
		.grid = {
			.x = node_count(tank.min.x(), tank.max.x(), cell),
			.y = node_count(tank.min.y(), tank.max.y(), cell),
			.z = periodic ? static_cast<std::uint32_t>(std::round((tank.max.z() - tank.min.z()) / cell)) : node_count(tank.min.z(), tank.max.z(), cell),
		},
		.cell = cell,
	};
	if (periodic) {
		assert(std::abs((tank.max.z() - tank.min.z()) / cell - static_cast<double>(field.grid.z)) < 1e-6, "a periodic fluid tank depth must be a whole number of boundary cells");
	}

	const std::size_t nodes = static_cast<std::size_t>(field.grid.x) * field.grid.y * field.grid.z;
	field.distance.resize(nodes);
	field.fraction.resize(nodes);

	const std::vector<kernel_sample> samples = kernel_samples(cell * 0.5, smoothing);
	const int reach = std::ranges::max(samples | std::views::transform([](const kernel_sample& sample) {
		return std::max({ std::abs(sample.i), std::abs(sample.j), std::abs(sample.k) });
	}));

	std::vector<std::uint8_t> intruding(obstacles.size());
	task::coarse_parallel(
		obstacles.size(),
		1,
		[&](const std::size_t index) {
			intruding[index] = intrudes(tank, field.grid, cell, obstacles[index]);
		},
		trace_id<"fluid::bake_intrusions">(),
		task::lane::background
	);
	std::vector<static_obstacle> inside;
	for (const auto [obstacle, in] : std::views::zip(obstacles, intruding)) {
		if (in) {
			inside.push_back(obstacle);
		}
	}
	assert(!periodic || inside.empty(), "static obstacles in a fluid tank need wall depth, the periodic depth does not wrap them");

	const half_lattice lattice = classify_lattice(tank, inside, field.grid, cell, reach);
	const auto [px, py, pz] = lattice.points;
	const auto [bx, by, bz] = lattice.bricks;
	std::vector<std::ptrdiff_t> offsets;
	offsets.reserve(samples.size());
	for (const kernel_sample& sample : samples) {
		offsets.push_back(sample.i + static_cast<std::ptrdiff_t>(px) * (sample.j + static_cast<std::ptrdiff_t>(py) * sample.k));
	}

	task::coarse_parallel(
		field.grid.z,
		1,
		[&](const std::size_t k) {
			for (std::uint32_t j = 0; j < field.grid.y; ++j) {
				for (std::uint32_t i = 0; i < field.grid.x; ++i) {
					const std::size_t index = i + static_cast<std::size_t>(field.grid.x) * (j + static_cast<std::size_t>(field.grid.y) * k);
					const std::size_t si = 2 * static_cast<std::size_t>(i) + reach;
					const std::size_t sj = 2 * static_cast<std::size_t>(j) + reach;
					const std::size_t sk = 2 * k + reach;
					const std::size_t brick = si / lattice_brick + bx * (sj / lattice_brick + static_cast<std::size_t>(by) * (sk / lattice_brick));
					const length_t<double> distance = nearby_distance(tank, inside, lattice.nearby[brick], lattice_point(tank, cell, i, j, static_cast<double>(k)));
					field.distance[index] = quantity_cast<length_t<float, meters>>(distance);

					if (distance >= smoothing) {
						field.fraction[index] = 0.f;
						continue;
					}
					if (distance <= -smoothing) {
						field.fraction[index] = 1.f;
						continue;
					}

					const auto center = static_cast<std::ptrdiff_t>(si + px * (sj + static_cast<std::size_t>(py) * sk));
					double fraction = 0.0;
					for (const auto [sample, offset] : std::views::zip(samples, offsets)) {
						const lattice_class at = lattice.classes[static_cast<std::size_t>(center + offset)];
						if (at == lattice_class::tie) {
							fraction += 0.5 * sample.weight;
						}
						else if (at == lattice_class::solid) {
							fraction += sample.weight;
						}
					}
					field.fraction[index] = static_cast<float>(fraction);
				}
			}
		},
		trace_id<"fluid::bake_boundary">(),
		task::lane::background
	);
	return field;
}

auto gse::fluid::lattice_point(const fluid_tank& tank, const length_t<double> cell, const double i, const double j, const double k) -> vec3<position_t<double>> {
	return vec3<position_t<double>>(tank.min.x() + cell * i, tank.min.y() + cell * j, tank.min.z() + cell * k);
}

auto gse::fluid::brick_slack(const length_t<double> spacing) -> length_t<double> {
	return spacing * (std::numbers::sqrt3 * static_cast<double>(lattice_brick - 1) + 1.0);
}

auto gse::fluid::nearby_obstacles(const fluid_tank& tank, const std::span<const static_obstacle> obstacles, const vec3<position_t<double>>& center, const length_t<double> slack) -> std::vector<std::uint32_t> {
	const length_t<double> wall = tank_distance(tank, center) + slack;
	std::vector<std::uint32_t> nearby;
	for (std::uint32_t index = 0; index < obstacles.size(); ++index) {
		if (obstacle_distance(obstacles[index], center) - slack <= wall) {
			nearby.push_back(index);
		}
	}
	return nearby;
}

auto gse::fluid::nearby_distance(const fluid_tank& tank, const std::span<const static_obstacle> obstacles, const std::span<const std::uint32_t> nearby, const vec3<position_t<double>>& p) -> length_t<double> {
	length_t<double> distance = tank_distance(tank, p);
	for (const std::uint32_t index : nearby) {
		distance = std::min(distance, obstacle_distance(obstacles[index], p));
	}
	return distance;
}

auto gse::fluid::intrudes(const fluid_tank& tank, const boundary_grid& grid, const length_t<double> cell, const static_obstacle& obstacle) -> bool {
	const length_t<double> shadowed = cell * 1e-3;
	const length_t<double> slack = brick_slack(cell);
	const double middle = static_cast<double>(lattice_brick - 1) * 0.5;
	for (std::uint32_t k0 = 0; k0 < grid.z; k0 += lattice_brick) {
		for (std::uint32_t j0 = 0; j0 < grid.y; j0 += lattice_brick) {
			for (std::uint32_t i0 = 0; i0 < grid.x; i0 += lattice_brick) {
				const vec3<position_t<double>> center = lattice_point(tank, cell, i0 + middle, j0 + middle, k0 + middle);
				if (obstacle_distance(obstacle, center) - slack > tank_distance(tank, center) + slack) {
					continue;
				}
				for (std::uint32_t k = k0; k < std::min(k0 + lattice_brick, grid.z); ++k) {
					for (std::uint32_t j = j0; j < std::min(j0 + lattice_brick, grid.y); ++j) {
						for (std::uint32_t i = i0; i < std::min(i0 + lattice_brick, grid.x); ++i) {
							const vec3<position_t<double>> node = lattice_point(tank, cell, i, j, k);
							if (obstacle_distance(obstacle, node) < tank_distance(tank, node) - shadowed) {
								return true;
							}
						}
					}
				}
			}
		}
	}
	return false;
}

auto gse::fluid::classify_lattice(const fluid_tank& tank, const std::span<const static_obstacle> inside, const boundary_grid& grid, const length_t<double> cell, const int reach) -> half_lattice {
	const length_t<double> step = cell * 0.5;
	const length_t<double> surface_tie = step * 1e-6;
	const length_t<double> slack = brick_slack(step);
	const double middle = static_cast<double>(lattice_brick - 1) * 0.5;
	const std::array nodes{ grid.x, grid.y, grid.z };

	half_lattice lattice{ .reach = reach };
	for (std::size_t axis = 0; axis < nodes.size(); ++axis) {
		lattice.points[axis] = 2 * (nodes[axis] - 1) + 1 + 2 * static_cast<std::uint32_t>(reach);
		lattice.bricks[axis] = (lattice.points[axis] + lattice_brick - 1) / lattice_brick;
	}
	const auto [px, py, pz] = lattice.points;
	const auto [bx, by, bz] = lattice.bricks;
	lattice.classes.resize(static_cast<std::size_t>(px) * py * pz);
	lattice.nearby.resize(static_cast<std::size_t>(bx) * by * bz);

	const auto half = [reach](const double point) {
		return (point - reach) * 0.5;
	};
	task::coarse_parallel(
		lattice.nearby.size(),
		1,
		[&](const std::size_t brick) {
			const auto i0 = static_cast<std::uint32_t>(brick % bx) * lattice_brick;
			const auto j0 = static_cast<std::uint32_t>(brick / bx % by) * lattice_brick;
			const auto k0 = static_cast<std::uint32_t>(brick / (static_cast<std::size_t>(bx) * by)) * lattice_brick;
			const vec3<position_t<double>> center = lattice_point(tank, cell, half(i0 + middle), half(j0 + middle), half(k0 + middle));
			lattice.nearby[brick] = nearby_obstacles(tank, inside, center, slack);
			const std::span<const std::uint32_t> nearby = lattice.nearby[brick];

			const length_t<double> at_center = nearby_distance(tank, inside, nearby, center);
			std::optional<lattice_class> whole;
			if (at_center > slack) {
				whole = lattice_class::open;
			}
			else if (at_center < -slack) {
				whole = lattice_class::solid;
			}

			for (std::uint32_t k = k0; k < std::min(k0 + lattice_brick, pz); ++k) {
				for (std::uint32_t j = j0; j < std::min(j0 + lattice_brick, py); ++j) {
					for (std::uint32_t i = i0; i < std::min(i0 + lattice_brick, px); ++i) {
						const std::size_t index = i + px * (j + static_cast<std::size_t>(py) * k);
						if (whole) {
							lattice.classes[index] = *whole;
							continue;
						}
						const length_t<double> at = nearby_distance(tank, inside, nearby, lattice_point(tank, cell, half(i), half(j), half(k)));
						if (abs(at) <= surface_tie) {
							lattice.classes[index] = lattice_class::tie;
						}
						else if (at < length_t<double>{}) {
							lattice.classes[index] = lattice_class::solid;
						}
						else {
							lattice.classes[index] = lattice_class::open;
						}
					}
				}
			}
		},
		trace_id<"fluid::bake_lattice">(),
		task::lane::background
	);
	return lattice;
}
