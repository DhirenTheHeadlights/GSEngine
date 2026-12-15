export module gse.tests.fluid_immersion;

import std;

import gse.core;
import gse.fluid;
import gse.math;
import gse.physics;
import gse.test;

export namespace gse::tests::fluid_immersion {
	[[= test::unit{ .tags = "fluid" }]]
	auto a_body_at_rest_does_not_open_the_region(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "fluid" }]]
	auto a_body_opens_the_region_only_above_the_activation_speed(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "fluid" }]]
	auto the_activation_speed_grows_with_the_particle_spacing(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "fluid" }]]
	auto a_body_without_heave_feels_only_its_present_draft(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "fluid" }]]
	auto a_body_clear_of_the_liquid_gets_no_early_buoyancy(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "fluid" }]]
	auto a_submerged_body_sinking_deeper_keeps_its_buoyancy(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "fluid" }]]
	auto a_heaving_body_feels_the_buoyancy_of_the_draft_ahead(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "fluid" }]]
	auto an_opposing_impulse_cannot_reverse_the_motion(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "fluid" }]]
	auto the_lead_damps_a_heave_the_sampling_delay_would_grow(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "fluid" }]]
	auto an_impulse_in_a_single_substep_leaves_no_velocity_lag(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "fluid" }]]
	auto a_body_held_against_gravity_in_two_substeps_lags_by_a_quarter_step(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "fluid" }]]
	auto the_velocity_lag_is_the_extra_travel_of_an_impulse_given_at_once(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "fluid" }]]
	auto a_body_made_kinematic_again_starts_from_where_it_is(
		test::context& ctx
	) -> void;
}

namespace gse::tests::fluid_immersion {
	auto falling(
		velocity speed
	) -> vec3<velocity>;

	auto crate_at(
		position bottom,
		position surface
	) -> fluid::immersion_state;

	auto heave_growth(
		float own_rise,
		std::uint32_t lead_ticks
	) -> float;
}

auto gse::tests::fluid_immersion::falling(const velocity speed) -> vec3<velocity> {
	return vec3<velocity>(meters_per_second(0.f), -speed, meters_per_second(0.f));
}

auto gse::tests::fluid_immersion::crate_at(const position bottom, const position surface) -> fluid::immersion_state {
	return {
		.body_mass = kilograms(8.192f),
		.body_density = kilograms_per_cubic_meter(500.f),
		.width = meters(0.32f),
		.bottom = bottom,
		.height = meters(0.16f),
		.surface = surface,
		.liquid_density = kilograms_per_cubic_meter(1000.f),
		.liquid_viscosity = millipascal_seconds(1.f),
	};
}

auto gse::tests::fluid_immersion::heave_growth(const float own_rise, const std::uint32_t lead_ticks) -> float {
	const time tick = seconds(1.f / 60.f);
	const position level = meters(0.2f);
	const position rest = meters(0.12f);
	const std::size_t sample_ticks = 5;
	const std::size_t rows = 600;
	const force weight = fluid::immersion_load_of(crate_at(rest, level)).buoyancy.y();

	std::vector<position> bottoms{ rest + meters(0.01f), rest + meters(0.01f) };
	std::vector<impulse> pushes{ impulse{} };
	velocity speed;
	for (std::size_t row = 1; row + 1 < rows; ++row) {
		const position sampled = bottoms[row >= sample_ticks ? row - sample_ticks : 0];
		fluid::immersion_state state = crate_at(bottoms[row], level - (sampled - rest) * own_rise);
		state.heave = (bottoms[row] - bottoms[row - 1]) / tick;
		state.latency = tick * static_cast<float>(lead_ticks);
		const fluid::immersion_load load = fluid::immersion_load_of(state);
		pushes.push_back((load.buoyancy.y() - weight) * tick + fluid::opposing_impulse(load.lead, tick, state.body_mass, state.heave));
		speed += pushes[row - 1] / state.body_mass;
		bottoms.push_back(bottoms[row] + speed * tick);
	}

	const auto swing = [&](const std::size_t from, const std::size_t to) -> length {
		return std::ranges::max(std::span(bottoms).subspan(from, to - from) | std::views::transform([&](const position bottom) -> length {
			return abs(bottom - rest);
		}));
	};
	return swing(420, 540) / swing(60, 180);
}

auto gse::tests::fluid_immersion::a_body_at_rest_does_not_open_the_region(test::context& ctx) -> void {
	ctx.expect(!fluid::opens_region(vec3<velocity>{}, millimeters(20.0)));
}

auto gse::tests::fluid_immersion::a_body_opens_the_region_only_above_the_activation_speed(test::context& ctx) -> void {
	const length_t<double> spacing = millimeters(20.0);
	const velocity activate = quantity_cast<velocity>(fluid::exchange_speeds_of(spacing).activate);

	ctx.expect(!fluid::opens_region(falling(activate * 0.25f), spacing));
	ctx.expect(fluid::opens_region(falling(activate * 2.5f), spacing));
}

auto gse::tests::fluid_immersion::the_activation_speed_grows_with_the_particle_spacing(test::context& ctx) -> void {
	const vec3<velocity> sinking = falling(meters_per_second(0.15f));

	ctx.expect(fluid::opens_region(sinking, millimeters(5.0)));
	ctx.expect(!fluid::opens_region(sinking, millimeters(20.0)));
}

auto gse::tests::fluid_immersion::a_body_without_heave_feels_only_its_present_draft(test::context& ctx) -> void {
	fluid::immersion_state state = crate_at(meters(0.12f), meters(0.2f));
	state.latency = seconds(0.1f);
	const fluid::immersion_load load = fluid::immersion_load_of(state);
	const force hydrostatic = state.liquid_density * vbd::gravity_magnitude() * load.displaced;

	ctx.expect_near(load.submerged, 0.5f, 1e-6f);
	ctx.expect_eq(load.buoyancy.y(), hydrostatic);
	ctx.expect_eq(load.lead, newtons(0.f));
}

auto gse::tests::fluid_immersion::a_body_clear_of_the_liquid_gets_no_early_buoyancy(test::context& ctx) -> void {
	fluid::immersion_state state = crate_at(meters(0.21f), meters(0.2f));
	state.heave = meters_per_second(-1.f);
	state.latency = seconds(0.1f);
	const fluid::immersion_load load = fluid::immersion_load_of(state);

	ctx.expect_eq(load.submerged, 0.f);
	ctx.expect_eq(load.buoyancy.y(), newtons(0.f));
	ctx.expect_eq(load.lead, newtons(0.f));
}

auto gse::tests::fluid_immersion::a_submerged_body_sinking_deeper_keeps_its_buoyancy(test::context& ctx) -> void {
	fluid::immersion_state state = crate_at(meters(0.f), meters(0.2f));
	state.heave = meters_per_second(-0.5f);
	state.latency = seconds(0.1f);
	const fluid::immersion_load load = fluid::immersion_load_of(state);

	ctx.expect_eq(load.submerged, 1.f);
	ctx.expect_eq(load.lead, newtons(0.f));
}

auto gse::tests::fluid_immersion::a_heaving_body_feels_the_buoyancy_of_the_draft_ahead(test::context& ctx) -> void {
	fluid::immersion_state sinking = crate_at(meters(0.12f), meters(0.2f));
	sinking.heave = meters_per_second(-0.1f);
	sinking.latency = seconds(0.1f);
	fluid::immersion_state rising = sinking;
	rising.heave = meters_per_second(0.1f);
	const force gained = sinking.liquid_density * vbd::gravity_magnitude() * (sinking.width * sinking.width * meters(0.01f));
	const force tolerance = newtons(1e-3f);

	ctx.expect_near(fluid::immersion_load_of(sinking).lead, gained, tolerance);
	ctx.expect_near(fluid::immersion_load_of(rising).lead, -gained, tolerance);
	ctx.expect_eq(fluid::immersion_load_of(sinking).submerged, fluid::immersion_load_of(rising).submerged);
}

auto gse::tests::fluid_immersion::an_opposing_impulse_cannot_reverse_the_motion(test::context& ctx) -> void {
	const time tick = seconds(1.f / 60.f);
	const mass body = kilograms(8.f);
	const velocity sinking = meters_per_second(-0.01f);
	const impulse stopping = body * meters_per_second(0.01f);

	ctx.expect_eq(fluid::opposing_impulse(newtons(1000.f), tick, body, sinking), stopping);
	ctx.expect_eq(fluid::opposing_impulse(newtons(-1000.f), tick, body, sinking), -stopping);
	ctx.expect_eq(fluid::opposing_impulse(newtons(1.f), tick, body, sinking), newtons(1.f) * tick);
	ctx.expect_eq(fluid::opposing_impulse(newtons(1000.f), tick, body, meters_per_second(0.f)), impulse{});
}

auto gse::tests::fluid_immersion::the_lead_damps_a_heave_the_sampling_delay_would_grow(test::context& ctx) -> void {
	const std::uint32_t lead_ticks = 7;

	ctx.expect(heave_growth(0.5f, 0) > 2.f);
	ctx.expect(heave_growth(1.f, 0) > 2.f);
	ctx.expect(heave_growth(0.5f, lead_ticks) < 0.1f);
	ctx.expect(heave_growth(1.f, lead_ticks) < 0.1f);
}

auto gse::tests::fluid_immersion::an_impulse_in_a_single_substep_leaves_no_velocity_lag(test::context& ctx) -> void {
	const mass body = kilograms(8.f);
	const vec3<impulse> held = falling(meters_per_second(-1.f)) * body;

	ctx.expect_eq(physics::impulse_velocity_lag(held, body, 1).y(), meters_per_second(0.f));
}

auto gse::tests::fluid_immersion::a_body_held_against_gravity_in_two_substeps_lags_by_a_quarter_step(test::context& ctx) -> void {
	const time tick = seconds(1.f / 60.f);
	const mass body = kilograms(8.f);
	const vec3<impulse> held(newton_seconds(0.f), body * vbd::gravity_magnitude() * tick, newton_seconds(0.f));

	const vec3<velocity> lag = physics::impulse_velocity_lag(held, body, 2);
	ctx.expect_near(lag.y(), vbd::gravity_magnitude() * tick * 0.25f, meters_per_second(1e-6f));
	ctx.expect_eq(lag.x(), meters_per_second(0.f));
	ctx.expect_eq(lag.z(), meters_per_second(0.f));
}

auto gse::tests::fluid_immersion::the_velocity_lag_is_the_extra_travel_of_an_impulse_given_at_once(test::context& ctx) -> void {
	const time tick = seconds(1.f / 60.f);
	const mass body = kilograms(8.f);
	const vec3<impulse> held = falling(meters_per_second(-1.f)) * body;

	for (const int substeps : { 1, 2, 4, 8 }) {
		const time substep = tick / static_cast<float>(substeps);
		const velocity at_once = held.y() / body;
		velocity spread;
		length travelled_at_once;
		length travelled_spread;
		for (int taken = 0; taken < substeps; ++taken) {
			spread += at_once / static_cast<float>(substeps);
			travelled_at_once += at_once * substep;
			travelled_spread += spread * substep;
		}
		const velocity lag = physics::impulse_velocity_lag(held, body, substeps).y();
		ctx.expect_near((travelled_at_once - travelled_spread) / tick, lag, meters_per_second(1e-6f));
	}
}

auto gse::tests::fluid_immersion::a_body_made_kinematic_again_starts_from_where_it_is(test::context& ctx) -> void {
	const time tick = seconds(1.f / 60.f);
	const id crate = generate_id("kinematic crate");
	const vec3<current_position> adopted(meters(0.f), meters(0.2f), meters(0.f));
	const vec3<current_position> handed_back(meters(0.f), meters(0.18f), meters(0.f));
	const vec3<current_position> moved(meters(0.3f), meters(0.15f), meters(0.f));
	const vec3<current_position> readopted(meters(0.3f), meters(0.16f), meters(0.f));
	std::flat_map<id, physics::transform_component> step_start;
	physics::transform_component transform{ .position = adopted };
	physics::motion_component motion;

	motion.body = physics::kinematic_body{};
	physics::apply_kinematic_target(crate, { .position = handed_back }, &transform, &motion, step_start, tick);
	ctx.expect(step_start.contains(crate));

	motion.body = physics::dynamic_body{};
	physics::apply_kinematic_target(crate, { .position = handed_back }, &transform, &motion, step_start, tick);
	ctx.expect(!step_start.contains(crate));

	transform.position = moved;
	motion.body = physics::kinematic_body{};
	physics::apply_kinematic_target(crate, { .position = readopted }, &transform, &motion, step_start, tick);
	ctx.expect_eq(transform.position.x(), moved.x());
	ctx.expect_eq(transform.position.y(), moved.y());
	ctx.expect_eq(motion.current_velocity.x(), (readopted.x() - moved.x()) / tick);
	ctx.expect_eq(motion.current_velocity.y(), (readopted.y() - moved.y()) / tick);
}
