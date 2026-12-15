export module gse.fluid:immersion;

import std;

import gse.core;
import gse.math;

export namespace gse::fluid {
	struct immersed_body {
		density body_density;
		length width;
	};

	struct fluid_passthrough {};

	struct fluid_coupled {};

	struct immersion {
		id liquid;
		length depth;
		position surface;
		vec3<velocity> flow;
		float submerged = 0.f;
		bool in_liquid = false;
	};

	struct immersion_state {
		mass body_mass;
		density body_density;
		length width;
		position bottom;
		length height;
		position surface;
		vec3<velocity> body_velocity;
		velocity heave;
		time latency;
		vec3<velocity> flow;
		density liquid_density;
		dynamic_viscosity liquid_viscosity;
	};

	struct immersion_load {
		float submerged = 0.f;
		volume displaced;
		vec3<force> buoyancy;
		force lead;
		vec3<force> drag;
	};

	auto submerged_fraction(
		position bottom,
		length height,
		position surface
	) -> float;

	auto drag_coefficient(
		float reynolds
	) -> float;

	auto immersion_load_of(
		const immersion_state& state
	) -> immersion_load;

	auto opposing_impulse(
		force push,
		time step,
		mass body_mass,
		velocity motion
	) -> impulse;

	auto drag_impulse(
		const vec3<force>& drag,
		time step,
		mass body_mass,
		const vec3<velocity>& relative
	) -> vec3<impulse>;
}
