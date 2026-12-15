export module gse.tests.fluid_exchange;

import std;

import gse.fluid;
import gse.math;
import gse.test;

export namespace gse::tests::fluid_exchange {
	[[= test::unit{ .tags = "fluid" }]]
	auto a_cell_counts_the_whole_spacings_across_it(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "fluid" }]]
	auto a_spacing_that_does_not_divide_the_cell_is_refused(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "fluid" }]]
	auto a_spacing_that_is_not_positive_is_refused(
		test::context& ctx
	) -> void;
}

auto gse::tests::fluid_exchange::a_cell_counts_the_whole_spacings_across_it(test::context& ctx) -> void {
	ctx.expect(fluid::particles_across_cell(centimeters(2.0), centimeters(1.0)) == std::optional<std::uint32_t>(2));
	ctx.expect(fluid::particles_across_cell(centimeters(2.0), millimeters(5.0)) == std::optional<std::uint32_t>(4));
}

auto gse::tests::fluid_exchange::a_spacing_that_does_not_divide_the_cell_is_refused(test::context& ctx) -> void {
	ctx.expect(!fluid::particles_across_cell(centimeters(2.0), centimeters(3.0)).has_value());
}

auto gse::tests::fluid_exchange::a_spacing_that_is_not_positive_is_refused(test::context& ctx) -> void {
	ctx.expect(!fluid::particles_across_cell(centimeters(2.0), length_t<double>{}).has_value());
	ctx.expect(!fluid::particles_across_cell(centimeters(2.0), centimeters(-1.0)).has_value());
}
