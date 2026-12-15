module gse.weather:fourier_impl;

import std;

import gse.assert;

import :fourier;

namespace gse::weather {
	auto combine(
		const fourier_plan& plan,
		std::size_t radix,
		std::size_t span,
		std::span<const std::complex<double>> from,
		std::span<std::complex<double>> to
	) -> void;
}

auto gse::weather::make_fourier_plan(const std::size_t length) -> fourier_plan {
	assert(length > 0, "a Fourier plan needs at least one value");
	fourier_plan plan{
		.length = length,
	};
	std::size_t remaining = length;
	for (const std::size_t radix : { 3uz, 2uz }) {
		while (remaining % radix == 0) {
			plan.radices.push_back(radix);
			remaining /= radix;
		}
	}
	assert(remaining == 1, "a Fourier plan needs a length made of factors 2 and 3");

	for (std::size_t index = 0; index < length; ++index) {
		const double angle = -2.0 * std::numbers::pi * static_cast<double>(index) / static_cast<double>(length);
		plan.turns.emplace_back(std::cos(angle), std::sin(angle));
	}
	return plan;
}

auto gse::weather::combine(const fourier_plan& plan, const std::size_t radix, const std::size_t span, const std::span<const std::complex<double>> from, const std::span<std::complex<double>> to) -> void {
	const std::size_t stride = plan.length / (span * radix);
	const std::complex<double> third_sine = { 0.0, -std::sqrt(3.0) * 0.5 };
	for (std::size_t offset = 0; offset < span; ++offset) {
		const std::complex<double> once = plan.turns[offset * stride];
		const std::complex<double> twice = plan.turns[2 * offset * stride];
		for (std::size_t lane = 0; lane < stride; ++lane) {
			const std::size_t read = lane + stride * radix * offset;
			const std::size_t write = lane + stride * offset;
			const std::complex<double> first = from[read];
			const std::complex<double> second = once * from[read + stride];
			if (radix == 2) {
				to[write] = first + second;
				to[write + stride * span] = first - second;
				continue;
			}
			const std::complex<double> third = twice * from[read + 2 * stride];
			const std::complex<double> sum = second + third;
			const std::complex<double> middle = first - sum * 0.5;
			const std::complex<double> across = (second - third) * third_sine;
			to[write] = first + sum;
			to[write + stride * span] = middle + across;
			to[write + 2 * stride * span] = middle - across;
		}
	}
}

auto gse::weather::transform(const fourier_plan& plan, const std::span<std::complex<double>> values, const std::span<std::complex<double>> spare) -> void {
	std::span<std::complex<double>> from = values;
	std::span<std::complex<double>> to = spare;
	std::size_t span = 1;
	for (const std::size_t radix : plan.radices) {
		combine(plan, radix, span, from, to);
		std::swap(from, to);
		span *= radix;
	}
	if (from.data() != values.data()) {
		std::ranges::copy(from, values.begin());
	}
}

auto gse::weather::filter_packed(const fourier_plan& plan, const std::span<const double> response, const std::span<std::complex<double>> scratch) -> void {
	const std::span<std::complex<double>> packed = scratch.first(plan.length);
	const std::span<std::complex<double>> spare = scratch.subspan(plan.length, plan.length);
	transform(plan, packed, spare);
	for (std::size_t wave = 0; wave < plan.length; ++wave) {
		packed[wave] = std::conj(packed[wave] * response[wave]);
	}
	transform(plan, packed, spare);
	const double share = 1.0 / static_cast<double>(plan.length);
	for (std::complex<double>& value : packed) {
		value = std::conj(value) * share;
	}
}
