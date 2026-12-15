module gse.fluid:immersion_impl;

import std;

import gse.core;
import gse.math;
import gse.physics;

import :immersion;

auto gse::fluid::submerged_fraction(const position bottom, const length height, const position surface) -> float {
	return std::clamp(length(surface - bottom) / height, 0.f, 1.f);
}

auto gse::fluid::drag_coefficient(const float reynolds) -> float {
	return 1.f + 10.f / std::pow(reynolds, 2.f / 3.f);
}

auto gse::fluid::immersion_load_of(const immersion_state& state) -> immersion_load {
	const float submerged = submerged_fraction(state.bottom, state.height, state.surface);
	const volume displaced = state.body_mass / state.body_density * submerged;
	const float ahead = submerged > 0.f ? submerged_fraction(state.bottom + state.heave * state.latency, state.height, state.surface) : 0.f;
	immersion_load load{
		.submerged = submerged,
		.displaced = displaced,
		.buoyancy = vec3<force>(newtons(0.f), state.liquid_density * vbd::gravity_magnitude() * displaced, newtons(0.f)),
		.lead = state.liquid_density * vbd::gravity_magnitude() * (state.body_mass / state.body_density * (ahead - submerged)),
	};

	const vec3<velocity> relative = state.body_velocity - state.flow;
	const velocity speed = magnitude(relative);
	if (submerged <= 0.f || speed <= meters_per_second(0.f)) {
		return load;
	}

	const float reynolds = state.liquid_density * speed * state.width / state.liquid_viscosity;
	const float coefficient = drag_coefficient(reynolds);
	const area side = state.width * state.height * submerged;
	const area top = state.width * state.width;
	const auto pressure = state.liquid_density * speed * coefficient * 0.5f;
	load.drag = vec3<force>(
		-pressure * side * relative.x(),
		-pressure * top * relative.y(),
		-pressure * side * relative.z()
	);
	return load;
}

auto gse::fluid::opposing_impulse(const force push, const time step, const mass body_mass, const velocity motion) -> impulse {
	const impulse limit = body_mass * abs(motion);
	return std::clamp(push * step, -limit, limit);
}

auto gse::fluid::drag_impulse(const vec3<force>& drag, const time step, const mass body_mass, const vec3<velocity>& relative) -> vec3<impulse> {
	return vec3<impulse>(
		opposing_impulse(drag.x(), step, body_mass, relative.x()),
		opposing_impulse(drag.y(), step, body_mass, relative.y()),
		opposing_impulse(drag.z(), step, body_mass, relative.z())
	);
}
