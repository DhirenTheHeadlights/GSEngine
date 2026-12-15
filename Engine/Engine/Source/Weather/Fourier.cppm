export module gse.weather:fourier;

import std;

import gse.math;

export namespace gse::weather {
	struct fourier_plan {
		std::size_t length = 0;
		std::vector<std::size_t> radices;
		std::vector<std::complex<double>> turns;
	};

	struct strided_rows {
		std::size_t first = 0;
		std::size_t stride = 0;
		std::size_t count = 0;
	};

	template <typename Value>
	struct zonal_spectrum {
		using spread = decltype(std::declval<Value>() - std::declval<Value>());

		spread eddy;
		std::size_t wave = 0;
		spread amplitude;
	};

	auto make_fourier_plan(
		std::size_t length
	) -> fourier_plan;

	auto transform(
		const fourier_plan& plan,
		std::span<std::complex<double>> values,
		std::span<std::complex<double>> spare
	) -> void;

	auto filter_packed(
		const fourier_plan& plan,
		std::span<const double> response,
		std::span<std::complex<double>> scratch
	) -> void;

	template <typename Value>
	auto filter_rows(
		const fourier_plan& plan,
		std::span<const double> response,
		std::span<const Value> source,
		std::span<Value> filtered,
		strided_rows rows,
		std::span<std::complex<double>> scratch
	) -> void;

	template <typename Value>
	auto zonal_spectrum_of(
		const fourier_plan& plan,
		std::span<const Value> row,
		std::span<std::complex<double>> scratch
	) -> zonal_spectrum<Value>;
}

template <typename Value>
auto gse::weather::filter_rows(const fourier_plan& plan, const std::span<const double> response, const std::span<const Value> source, const std::span<Value> filtered, const strided_rows rows, const std::span<std::complex<double>> scratch) -> void {
	const std::size_t length = plan.length;
	const std::span<std::complex<double>> packed = scratch.first(length);
	for (std::size_t pair = 0; pair < rows.count; pair += 2) {
		const std::size_t lower = rows.first + pair * rows.stride;
		const std::size_t upper = lower + rows.stride;
		const bool paired = pair + 1 < rows.count;
		const double lower_base = internal::to_storage(source[lower]);
		const double upper_base = paired ? internal::to_storage(source[upper]) : 0.0;
		for (std::size_t column = 0; column < length; ++column) {
			const double imaginary = paired ? internal::to_storage(source[upper + column]) - upper_base : 0.0;
			packed[column] = { internal::to_storage(source[lower + column]) - lower_base, imaginary };
		}

		filter_packed(plan, response, scratch);

		for (std::size_t column = 0; column < length; ++column) {
			filtered[lower + column] = internal::from_storage<Value>(packed[column].real() + lower_base);
			if (paired) {
				filtered[upper + column] = internal::from_storage<Value>(packed[column].imag() + upper_base);
			}
		}
	}
}

template <typename Value>
auto gse::weather::zonal_spectrum_of(const fourier_plan& plan, const std::span<const Value> row, const std::span<std::complex<double>> scratch) -> zonal_spectrum<Value> {
	using spread = zonal_spectrum<Value>::spread;
	const std::size_t length = plan.length;
	const std::span<std::complex<double>> values = scratch.first(length);
	const double base = internal::to_storage(row[0]);
	for (std::size_t column = 0; column < length; ++column) {
		values[column] = { internal::to_storage(row[column]) - base, 0.0 };
	}
	transform(plan, values, scratch.subspan(length, length));

	const double count = static_cast<double>(length);
	double variance = 0.0;
	std::size_t strongest = 0;
	double strongest_power = 0.0;
	for (std::size_t wave = 1; wave <= length / 2; ++wave) {
		const double power = std::norm(values[wave]) + (wave * 2 == length ? 0.0 : std::norm(values[length - wave]));
		variance += power;
		if (power > strongest_power) {
			strongest = wave;
			strongest_power = power;
		}
	}
	return {
		.eddy = internal::from_storage<spread>(std::sqrt(variance) / count),
		.wave = strongest,
		.amplitude = internal::from_storage<spread>(std::sqrt(strongest_power * (strongest * 2 == length ? 1.0 : 2.0)) / count),
	};
}
