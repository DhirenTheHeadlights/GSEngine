module;

#include <algorithm>
#include <array>
#include <cmath>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <span>
#include <type_traits>

#if !defined(GSE_NO_SIMD_X86) && (defined(__x86_64__) || defined(_M_X64) || defined(__i386__) || defined(_M_IX86))
#define GSE_SIMD_X86 1
#ifdef _MSC_VER
#include <intrin.h>
#else
#include <immintrin.h>
#endif
#endif

export module gse.math:simd;

template <typename T>
concept is_int32 = std::same_as<std::int32_t, std::remove_cvref_t<T>>;

template <typename T>
concept is_float = std::same_as<float, std::remove_cvref_t<T>>;

template <typename T>
concept is_double = std::same_as<double, std::remove_cvref_t<T>>;

template <typename T>
concept simd_val = is_int32<T> || is_float<T> || is_double<T>;

template <typename T, std::size_t Size>
concept x86_lanes = ((is_float<T> || is_int32<T>) && (Size == 4 || Size == 8)) || (is_double<T> && (Size == 2 || Size == 4));

template <typename T>
concept span = requires {
	typename T::element_type;
	requires std::is_same_v<std::remove_cvref_t<T>, std::span<typename T::element_type, T::extent>>; };

export namespace gse::simd {
	auto add(
		const span auto& lhs,
		const span auto& rhs,
		span auto result
	) -> void pre(rhs.size() == lhs.size() && result.size() == lhs.size());

	auto sub(
		const span auto& lhs,
		const span auto& rhs,
		span auto result
	) -> void pre(rhs.size() == lhs.size() && result.size() == lhs.size());

	auto mul(
		const span auto& lhs,
		const span auto& rhs,
		span auto result
	) -> void pre(rhs.size() == lhs.size() && result.size() == lhs.size());

	auto div(
		const span auto& lhs,
		const span auto& rhs,
		span auto result
	) -> void pre(rhs.size() == lhs.size() && result.size() == lhs.size());

	auto dot(
		const span auto& lhs,
		const span auto& rhs,
		simd_val auto& result
	) -> void pre(rhs.size() == lhs.size());

	auto abs(
		const span auto& v,
		span auto result
	) -> void pre(result.size() == v.size());

	auto min(
		const span auto& lhs,
		const span auto& rhs,
		span auto result
	) -> void pre(rhs.size() == lhs.size() && result.size() == lhs.size());

	auto max(
		const span auto& lhs,
		const span auto& rhs,
		span auto result
	) -> void pre(rhs.size() == lhs.size() && result.size() == lhs.size());

	auto clamp(
		const span auto& v,
		const span auto& min_v,
		const span auto& max_v,
		span auto result
	) -> void pre(min_v.size() == v.size() && max_v.size() == v.size() && result.size() == v.size());

	auto mul_mat4(
		const float* lhs,
		const float* rhs,
		float* result
	) -> void pre(lhs != nullptr && rhs != nullptr && result != nullptr);

	auto add_s(
		const span auto& lhs,
		const simd_val auto& scalar,
		span auto result
	) -> void pre(result.size() == lhs.size());

	auto sub_s(
		const span auto& lhs,
		const simd_val auto& scalar,
		span auto result
	) -> void pre(result.size() == lhs.size());

	auto mul_s(
		const span auto& lhs,
		const simd_val auto& scalar,
		span auto result
	) -> void pre(result.size() == lhs.size());

	auto div_s(
		const span auto& lhs,
		const simd_val auto& scalar,
		span auto result
	) -> void pre(result.size() == lhs.size());

	auto min_s(
		const span auto& lhs,
		const simd_val auto& scalar,
		span auto result
	) -> void pre(result.size() == lhs.size());

	auto max_s(
		const span auto& lhs,
		const simd_val auto& scalar,
		span auto result
	) -> void pre(result.size() == lhs.size());

	auto lerp_scale(
		std::span<const double> below,
		std::span<const double> above,
		double along,
		double scale,
		std::span<double> result
	) -> void pre(above.size() == below.size() && result.size() == below.size());

	auto scale(
		std::span<double> values,
		std::span<const double> factor
	) -> void pre(factor.size() == values.size());

	auto scale_s(
		std::span<double> values,
		std::span<const double> factor,
		double scalar
	) -> void pre(factor.size() == values.size());

	auto split_scale(
		std::span<double> a,
		std::span<double> b,
		double a_scale,
		double b_scale
	) -> void pre(b.size() == a.size());

	auto mix2(
		std::span<double> a,
		std::span<double> b,
		double a_to_a,
		double b_to_a,
		double a_to_b,
		double b_to_b
	) -> void pre(b.size() == a.size());

	auto propagate_linear_source(
		std::span<double> stream,
		std::span<const double> passed,
		std::span<const double> gradient_weight,
		std::span<const double> leaving,
		std::span<const double> entering,
		double area
	) -> void pre(
		passed.size() == stream.size()
		&& gradient_weight.size() == stream.size()
		&& leaving.size() == stream.size()
		&& entering.size() == stream.size()
	);

	auto propagate_linear_source_shifted(
		std::span<double> stream,
		std::span<const double> gas_passed,
		std::span<const double> gas_depth,
		double extra_passed,
		double extra_depth,
		double thin_depth,
		std::span<const double> leaving,
		std::span<const double> entering,
		double area
	) -> void pre(
		gas_passed.size() == stream.size()
		&& gas_depth.size() == stream.size()
		&& leaving.size() == stream.size()
		&& entering.size() == stream.size()
	);
}

auto gse::simd::add(const span auto& lhs, const span auto& rhs, span auto result) -> void {
	using type = std::remove_cvref_t<decltype(lhs[0] + rhs[0])>;
	constexpr std::size_t size = std::decay_t<decltype(lhs)>::extent;

#ifdef GSE_SIMD_X86
	if constexpr (is_float<type> && size == 8) {
		_mm256_storeu_ps(
			result.data(),
			_mm256_add_ps(_mm256_loadu_ps(lhs.data()), _mm256_loadu_ps(rhs.data()))
		);
	}
	else if constexpr (is_float<type> && size == 4) {
		_mm_storeu_ps(
			result.data(),
			_mm_add_ps(_mm_loadu_ps(lhs.data()), _mm_loadu_ps(rhs.data()))
		);
	}
	else if constexpr (is_double<type> && size == 4) {
		_mm256_storeu_pd(
			result.data(),
			_mm256_add_pd(_mm256_loadu_pd(lhs.data()), _mm256_loadu_pd(rhs.data()))
		);
	}
	else if constexpr (is_double<type> && size == 2) {
		_mm_storeu_pd(
			result.data(),
			_mm_add_pd(_mm_loadu_pd(lhs.data()), _mm_loadu_pd(rhs.data()))
		);
	}
	else if constexpr (is_int32<type> && size == 8) {
		_mm256_storeu_si256(
			reinterpret_cast<__m256i*>(result.data()),
			_mm256_add_epi32(
				_mm256_loadu_si256(reinterpret_cast<const __m256i*>(lhs.data())),
				_mm256_loadu_si256(reinterpret_cast<const __m256i*>(rhs.data()))
			)
		);
	}
	else if constexpr (is_int32<type> && size == 4) {
		_mm_storeu_si128(
			reinterpret_cast<__m128i*>(result.data()),
			_mm_add_epi32(
				_mm_loadu_si128(reinterpret_cast<const __m128i*>(lhs.data())),
				_mm_loadu_si128(reinterpret_cast<const __m128i*>(rhs.data()))
			)
		);
	}
	else
#endif
	{
		for (std::size_t i = 0; i < size; ++i) {
			result[i] = lhs[i] + rhs[i];
		}
	}
}

auto gse::simd::sub(const span auto& lhs, const span auto& rhs, span auto result) -> void {
	using type = std::remove_cvref_t<decltype(lhs[0] - rhs[0])>;
	constexpr std::size_t size = std::decay_t<decltype(lhs)>::extent;

#ifdef GSE_SIMD_X86
	if constexpr (is_float<type> && size == 8) {
		_mm256_storeu_ps(
			result.data(),
			_mm256_sub_ps(_mm256_loadu_ps(lhs.data()), _mm256_loadu_ps(rhs.data()))
		);
	}
	else if constexpr (is_float<type> && size == 4) {
		_mm_storeu_ps(
			result.data(),
			_mm_sub_ps(_mm_loadu_ps(lhs.data()), _mm_loadu_ps(rhs.data()))
		);
	}
	else if constexpr (is_double<type> && size == 4) {
		_mm256_storeu_pd(
			result.data(),
			_mm256_sub_pd(_mm256_loadu_pd(lhs.data()), _mm256_loadu_pd(rhs.data()))
		);
	}
	else if constexpr (is_double<type> && size == 2) {
		_mm_storeu_pd(
			result.data(),
			_mm_sub_pd(_mm_loadu_pd(lhs.data()), _mm_loadu_pd(rhs.data()))
		);
	}
	else if constexpr (is_int32<type> && size == 8) {
		_mm256_storeu_si256(
			reinterpret_cast<__m256i*>(result.data()),
			_mm256_sub_epi32(
				_mm256_loadu_si256(reinterpret_cast<const __m256i*>(lhs.data())),
				_mm256_loadu_si256(reinterpret_cast<const __m256i*>(rhs.data()))
			)
		);
	}
	else if constexpr (is_int32<type> && size == 4) {
		_mm_storeu_si128(
			reinterpret_cast<__m128i*>(result.data()),
			_mm_sub_epi32(
				_mm_loadu_si128(reinterpret_cast<const __m128i*>(lhs.data())),
				_mm_loadu_si128(reinterpret_cast<const __m128i*>(rhs.data()))
			)
		);
	}
	else
#endif
	{
		for (std::size_t i = 0; i < size; ++i) {
			result[i] = lhs[i] - rhs[i];
		}
	}
}

auto gse::simd::mul(const span auto& lhs, const span auto& rhs, span auto result) -> void {
	using type = std::remove_cvref_t<decltype(lhs[0] * rhs[0])>;
	constexpr std::size_t size = std::decay_t<decltype(lhs)>::extent;

#ifdef GSE_SIMD_X86
	if constexpr (is_float<type> && size == 8) {
		_mm256_storeu_ps(
			result.data(),
			_mm256_mul_ps(_mm256_loadu_ps(lhs.data()), _mm256_loadu_ps(rhs.data()))
		);
	}
	else if constexpr (is_float<type> && size == 4) {
		_mm_storeu_ps(
			result.data(),
			_mm_mul_ps(_mm_loadu_ps(lhs.data()), _mm_loadu_ps(rhs.data()))
		);
	}
	else if constexpr (is_double<type> && size == 4) {
		_mm256_storeu_pd(
			result.data(),
			_mm256_mul_pd(_mm256_loadu_pd(lhs.data()), _mm256_loadu_pd(rhs.data()))
		);
	}
	else if constexpr (is_double<type> && size == 2) {
		_mm_storeu_pd(
			result.data(),
			_mm_mul_pd(_mm_loadu_pd(lhs.data()), _mm_loadu_pd(rhs.data()))
		);
	}
	else if constexpr (is_int32<type> && size == 8) {
		_mm256_storeu_si256(
			reinterpret_cast<__m256i*>(result.data()),
			_mm256_mullo_epi32(
				_mm256_loadu_si256(reinterpret_cast<const __m256i*>(lhs.data())),
				_mm256_loadu_si256(reinterpret_cast<const __m256i*>(rhs.data()))
			)
		);
	}
	else if constexpr (is_int32<type> && size == 4) {
		_mm_storeu_si128(
			reinterpret_cast<__m128i*>(result.data()),
			_mm_mullo_epi32(
				_mm_loadu_si128(reinterpret_cast<const __m128i*>(lhs.data())),
				_mm_loadu_si128(reinterpret_cast<const __m128i*>(rhs.data()))
			)
		);
	}
	else
#endif
	{
		for (std::size_t i = 0; i < size; ++i) {
			result[i] = lhs[i] * rhs[i];
		}
	}
}

auto gse::simd::div(const span auto& lhs, const span auto& rhs, span auto result) -> void {
	using type = std::remove_cvref_t<decltype(lhs[0] / rhs[0])>;
	constexpr std::size_t size = std::decay_t<decltype(lhs)>::extent;

#ifdef GSE_SIMD_X86
	if constexpr (is_float<type> && size == 8) {
		_mm256_storeu_ps(
			result.data(),
			_mm256_div_ps(_mm256_loadu_ps(lhs.data()), _mm256_loadu_ps(rhs.data()))
		);
	}
	else if constexpr (is_float<type> && size == 4) {
		_mm_storeu_ps(
			result.data(),
			_mm_div_ps(_mm_loadu_ps(lhs.data()), _mm_loadu_ps(rhs.data()))
		);
	}
	else if constexpr (is_double<type> && size == 4) {
		_mm256_storeu_pd(
			result.data(),
			_mm256_div_pd(_mm256_loadu_pd(lhs.data()), _mm256_loadu_pd(rhs.data()))
		);
	}
	else if constexpr (is_double<type> && size == 2) {
		_mm_storeu_pd(
			result.data(),
			_mm_div_pd(_mm_loadu_pd(lhs.data()), _mm_loadu_pd(rhs.data()))
		);
	}
	else
#endif
	{
		for (std::size_t i = 0; i < size; ++i) {
			result[i] = lhs[i] / rhs[i];
		}
	}
}

auto gse::simd::dot(const span auto& lhs, const span auto& rhs, simd_val auto& result) -> void {
	using type = std::remove_cvref_t<decltype(lhs[0] * rhs[0])>;
	constexpr std::size_t size = std::decay_t<decltype(lhs)>::extent;

#ifdef GSE_SIMD_X86
	if constexpr (is_float<type> && size == 8) {
		const __m256 product = _mm256_mul_ps(
			_mm256_loadu_ps(lhs.data()),
			_mm256_loadu_ps(rhs.data())
		);
		__m128 sum = _mm_add_ps(_mm256_castps256_ps128(product), _mm256_extractf128_ps(product, 1));
		sum = _mm_hadd_ps(sum, sum);
		sum = _mm_hadd_ps(sum, sum);
		result = _mm_cvtss_f32(sum);
	}
	else if constexpr (is_float<type> && size == 4) {
		result = _mm_cvtss_f32(_mm_dp_ps(_mm_loadu_ps(lhs.data()), _mm_loadu_ps(rhs.data()), 0xF1));
	}
	else if constexpr (is_double<type> && size == 4) {
		const __m256d product = _mm256_mul_pd(
			_mm256_loadu_pd(lhs.data()),
			_mm256_loadu_pd(rhs.data())
		);
		__m128d sum = _mm_add_pd(
			_mm256_castpd256_pd128(product),
			_mm256_extractf128_pd(product, 1)
		);
		sum = _mm_hadd_pd(sum, sum);
		result = _mm_cvtsd_f64(sum);
	}
	else if constexpr (is_double<type> && size == 2) {
		const __m128d product = _mm_mul_pd(_mm_loadu_pd(lhs.data()), _mm_loadu_pd(rhs.data()));
		result = _mm_cvtsd_f64(_mm_hadd_pd(product, product));
	}
	else if constexpr (is_int32<type> && size == 8) {
		const __m256i product = _mm256_mullo_epi32(
			_mm256_loadu_si256(reinterpret_cast<const __m256i*>(lhs.data())),
			_mm256_loadu_si256(reinterpret_cast<const __m256i*>(rhs.data()))
		);
		__m128i sum = _mm_add_epi32(
			_mm256_castsi256_si128(product),
			_mm256_extracti128_si256(product, 1)
		);
		sum = _mm_hadd_epi32(sum, sum);
		sum = _mm_hadd_epi32(sum, sum);
		result = _mm_cvtsi128_si32(sum);
	}
	else if constexpr (is_int32<type> && size == 4) {
		const __m128i product = _mm_mullo_epi32(
			_mm_loadu_si128(reinterpret_cast<const __m128i*>(lhs.data())),
			_mm_loadu_si128(reinterpret_cast<const __m128i*>(rhs.data()))
		);
		__m128i sum = _mm_hadd_epi32(product, product);
		sum = _mm_hadd_epi32(sum, sum);
		result = _mm_cvtsi128_si32(sum);
	}
	else
#endif
	if constexpr (x86_lanes<type, size> && !is_int32<type>) {
		std::array<type, size> product{};
		for (std::size_t i = 0; i < size; ++i) {
			product[i] = lhs[i] * rhs[i];
		}
		if constexpr (is_float<type> && size == 8) {
			result = ((product[0] + product[4]) + (product[1] + product[5])) + ((product[2] + product[6]) + (product[3] + product[7]));
		}
		else if constexpr (is_float<type>) {
			result = (product[0] + product[1]) + (product[2] + product[3]);
		}
		else if constexpr (size == 4) {
			result = (product[0] + product[2]) + (product[1] + product[3]);
		}
		else {
			result = product[0] + product[1];
		}
	}
	else {
		result = 0;
		for (std::size_t i = 0; i < size; ++i) {
			result += lhs[i] * rhs[i];
		}
	}
}

auto gse::simd::abs(const span auto& v, span auto result) -> void {
	using type = std::remove_cvref_t<decltype(v[0])>;
	constexpr std::size_t size = std::decay_t<decltype(v)>::extent;

#ifdef GSE_SIMD_X86
	if constexpr (is_float<type> && size == 8) {
		const __m256 mask = _mm256_castsi256_ps(_mm256_set1_epi32(0x7FFFFFFF));
		_mm256_storeu_ps(result.data(), _mm256_and_ps(_mm256_loadu_ps(v.data()), mask));
	}
	else if constexpr (is_float<type> && size == 4) {
		const __m128 mask = _mm_castsi128_ps(_mm_set1_epi32(0x7FFFFFFF));
		_mm_storeu_ps(result.data(), _mm_and_ps(_mm_loadu_ps(v.data()), mask));
	}
	else if constexpr (is_double<type> && size == 4) {
		const __m256d mask = _mm256_castsi256_pd(_mm256_set1_epi64x(0x7FFFFFFFFFFFFFFF));
		_mm256_storeu_pd(result.data(), _mm256_and_pd(_mm256_loadu_pd(v.data()), mask));
	}
	else if constexpr (is_double<type> && size == 2) {
		const __m128d mask = _mm_castsi128_pd(_mm_set1_epi64x(0x7FFFFFFFFFFFFFFF));
		_mm_storeu_pd(result.data(), _mm_and_pd(_mm_loadu_pd(v.data()), mask));
	}
	else if constexpr (is_int32<type> && size == 8) {
		_mm256_storeu_si256(
			reinterpret_cast<__m256i*>(result.data()),
			_mm256_abs_epi32(_mm256_loadu_si256(reinterpret_cast<const __m256i*>(v.data())))
		);
	}
	else if constexpr (is_int32<type> && size == 4) {
		_mm_storeu_si128(
			reinterpret_cast<__m128i*>(result.data()),
			_mm_abs_epi32(_mm_loadu_si128(reinterpret_cast<const __m128i*>(v.data())))
		);
	}
	else
#endif
	{
		for (std::size_t i = 0; i < size; ++i) {
			result[i] = std::abs(v[i]);
		}
	}
}

auto gse::simd::min(const span auto& lhs, const span auto& rhs, span auto result) -> void {
	using type = std::remove_cvref_t<decltype(lhs[0])>;
	constexpr std::size_t size = std::decay_t<decltype(lhs)>::extent;

#ifdef GSE_SIMD_X86
	if constexpr (is_float<type> && size == 8) {
		_mm256_storeu_ps(
			result.data(),
			_mm256_min_ps(_mm256_loadu_ps(lhs.data()), _mm256_loadu_ps(rhs.data()))
		);
	}
	else if constexpr (is_float<type> && size == 4) {
		_mm_storeu_ps(
			result.data(),
			_mm_min_ps(_mm_loadu_ps(lhs.data()), _mm_loadu_ps(rhs.data()))
		);
	}
	else if constexpr (is_double<type> && size == 4) {
		_mm256_storeu_pd(
			result.data(),
			_mm256_min_pd(_mm256_loadu_pd(lhs.data()), _mm256_loadu_pd(rhs.data()))
		);
	}
	else if constexpr (is_double<type> && size == 2) {
		_mm_storeu_pd(
			result.data(),
			_mm_min_pd(_mm_loadu_pd(lhs.data()), _mm_loadu_pd(rhs.data()))
		);
	}
	else if constexpr (is_int32<type> && size == 8) {
		_mm256_storeu_si256(
			reinterpret_cast<__m256i*>(result.data()),
			_mm256_min_epi32(
				_mm256_loadu_si256(reinterpret_cast<const __m256i*>(lhs.data())),
				_mm256_loadu_si256(reinterpret_cast<const __m256i*>(rhs.data()))
			)
		);
	}
	else if constexpr (is_int32<type> && size == 4) {
		_mm_storeu_si128(
			reinterpret_cast<__m128i*>(result.data()),
			_mm_min_epi32(
				_mm_loadu_si128(reinterpret_cast<const __m128i*>(lhs.data())),
				_mm_loadu_si128(reinterpret_cast<const __m128i*>(rhs.data()))
			)
		);
	}
	else
#endif
	{
		for (std::size_t i = 0; i < size; ++i) {
			if constexpr (x86_lanes<type, size>) {
				result[i] = lhs[i] < rhs[i] ? lhs[i] : rhs[i];
			}
			else {
				result[i] = std::min(lhs[i], rhs[i]);
			}
		}
	}
}

auto gse::simd::max(const span auto& lhs, const span auto& rhs, span auto result) -> void {
	using type = std::remove_cvref_t<decltype(lhs[0])>;
	constexpr std::size_t size = std::decay_t<decltype(lhs)>::extent;

#ifdef GSE_SIMD_X86
	if constexpr (is_float<type> && size == 8) {
		_mm256_storeu_ps(
			result.data(),
			_mm256_max_ps(_mm256_loadu_ps(lhs.data()), _mm256_loadu_ps(rhs.data()))
		);
	}
	else if constexpr (is_float<type> && size == 4) {
		_mm_storeu_ps(
			result.data(),
			_mm_max_ps(_mm_loadu_ps(lhs.data()), _mm_loadu_ps(rhs.data()))
		);
	}
	else if constexpr (is_double<type> && size == 4) {
		_mm256_storeu_pd(
			result.data(),
			_mm256_max_pd(_mm256_loadu_pd(lhs.data()), _mm256_loadu_pd(rhs.data()))
		);
	}
	else if constexpr (is_double<type> && size == 2) {
		_mm_storeu_pd(
			result.data(),
			_mm_max_pd(_mm_loadu_pd(lhs.data()), _mm_loadu_pd(rhs.data()))
		);
	}
	else if constexpr (is_int32<type> && size == 8) {
		_mm256_storeu_si256(
			reinterpret_cast<__m256i*>(result.data()),
			_mm256_max_epi32(
				_mm256_loadu_si256(reinterpret_cast<const __m256i*>(lhs.data())),
				_mm256_loadu_si256(reinterpret_cast<const __m256i*>(rhs.data()))
			)
		);
	}
	else if constexpr (is_int32<type> && size == 4) {
		_mm_storeu_si128(
			reinterpret_cast<__m128i*>(result.data()),
			_mm_max_epi32(
				_mm_loadu_si128(reinterpret_cast<const __m128i*>(lhs.data())),
				_mm_loadu_si128(reinterpret_cast<const __m128i*>(rhs.data()))
			)
		);
	}
	else
#endif
	{
		for (std::size_t i = 0; i < size; ++i) {
			if constexpr (x86_lanes<type, size>) {
				result[i] = lhs[i] > rhs[i] ? lhs[i] : rhs[i];
			}
			else {
				result[i] = std::max(lhs[i], rhs[i]);
			}
		}
	}
}

auto gse::simd::clamp(const span auto& v, const span auto& min_v, const span auto& max_v, span auto result) -> void {
	using type = std::remove_cvref_t<decltype(v[0])>;
	constexpr std::size_t size = std::decay_t<decltype(v)>::extent;

#ifdef GSE_SIMD_X86
	if constexpr (is_float<type> && size == 8) {
		const __m256 upper = _mm256_min_ps(
			_mm256_loadu_ps(v.data()),
			_mm256_loadu_ps(max_v.data())
		);
		_mm256_storeu_ps(result.data(), _mm256_max_ps(upper, _mm256_loadu_ps(min_v.data())));
	}
	else if constexpr (is_float<type> && size == 4) {
		const __m128 upper = _mm_min_ps(_mm_loadu_ps(v.data()), _mm_loadu_ps(max_v.data()));
		_mm_storeu_ps(result.data(), _mm_max_ps(upper, _mm_loadu_ps(min_v.data())));
	}
	else if constexpr (is_double<type> && size == 4) {
		const __m256d upper = _mm256_min_pd(
			_mm256_loadu_pd(v.data()),
			_mm256_loadu_pd(max_v.data())
		);
		_mm256_storeu_pd(result.data(), _mm256_max_pd(upper, _mm256_loadu_pd(min_v.data())));
	}
	else if constexpr (is_double<type> && size == 2) {
		const __m128d upper = _mm_min_pd(_mm_loadu_pd(v.data()), _mm_loadu_pd(max_v.data()));
		_mm_storeu_pd(result.data(), _mm_max_pd(upper, _mm_loadu_pd(min_v.data())));
	}
	else if constexpr (is_int32<type> && size == 8) {
		const __m256i upper = _mm256_min_epi32(
			_mm256_loadu_si256(reinterpret_cast<const __m256i*>(v.data())),
			_mm256_loadu_si256(reinterpret_cast<const __m256i*>(max_v.data()))
		);
		_mm256_storeu_si256(
			reinterpret_cast<__m256i*>(result.data()),
			_mm256_max_epi32(
				upper,
				_mm256_loadu_si256(reinterpret_cast<const __m256i*>(min_v.data()))
			)
		);
	}
	else if constexpr (is_int32<type> && size == 4) {
		const __m128i upper = _mm_min_epi32(
			_mm_loadu_si128(reinterpret_cast<const __m128i*>(v.data())),
			_mm_loadu_si128(reinterpret_cast<const __m128i*>(max_v.data()))
		);
		_mm_storeu_si128(
			reinterpret_cast<__m128i*>(result.data()),
			_mm_max_epi32(upper, _mm_loadu_si128(reinterpret_cast<const __m128i*>(min_v.data())))
		);
	}
	else
#endif
	{
		for (std::size_t i = 0; i < size; ++i) {
			if constexpr (x86_lanes<type, size>) {
				const type upper = v[i] < max_v[i] ? v[i] : max_v[i];
				result[i] = upper > min_v[i] ? upper : min_v[i];
			}
			else {
				result[i] = std::clamp(v[i], min_v[i], max_v[i]);
			}
		}
	}
}

auto gse::simd::mul_mat4(const float* lhs, const float* rhs, float* result) -> void {
#ifdef GSE_SIMD_X86
	const __m128 a0 = _mm_loadu_ps(lhs);
	const __m128 a1 = _mm_loadu_ps(lhs + 4);
	const __m128 a2 = _mm_loadu_ps(lhs + 8);
	const __m128 a3 = _mm_loadu_ps(lhs + 12);

	for (int col = 0; col < 4; ++col) {
		const float* b_col = rhs + col * 4;

		__m128 result_col = _mm_mul_ps(a0, _mm_set1_ps(b_col[0]));
		result_col = _mm_add_ps(result_col, _mm_mul_ps(a1, _mm_set1_ps(b_col[1])));
		result_col = _mm_add_ps(result_col, _mm_mul_ps(a2, _mm_set1_ps(b_col[2])));
		result_col = _mm_add_ps(result_col, _mm_mul_ps(a3, _mm_set1_ps(b_col[3])));

		_mm_storeu_ps(result + col * 4, result_col);
	}
#else
	for (int col = 0; col < 4; ++col) {
		const float* b_col = rhs + col * 4;

		for (int row = 0; row < 4; ++row) {
			result[col * 4 + row] = lhs[row] * b_col[0] + lhs[4 + row] * b_col[1] + lhs[8 + row] * b_col[2] + lhs[12 + row] * b_col[3];
		}
	}
#endif
}

auto gse::simd::add_s(const span auto& lhs, const simd_val auto& scalar, span auto result) -> void {
	using type = std::remove_cvref_t<decltype(lhs[0])>;
	constexpr std::size_t size = std::decay_t<decltype(lhs)>::extent;

#ifdef GSE_SIMD_X86
	if constexpr (is_float<type> && size == 8) {
		_mm256_storeu_ps(
			result.data(),
			_mm256_add_ps(_mm256_loadu_ps(lhs.data()), _mm256_set1_ps(scalar))
		);
	}
	else if constexpr (is_float<type> && size == 4) {
		_mm_storeu_ps(result.data(), _mm_add_ps(_mm_loadu_ps(lhs.data()), _mm_set1_ps(scalar)));
	}
	else if constexpr (is_double<type> && size == 4) {
		_mm256_storeu_pd(
			result.data(),
			_mm256_add_pd(_mm256_loadu_pd(lhs.data()), _mm256_set1_pd(scalar))
		);
	}
	else if constexpr (is_double<type> && size == 2) {
		_mm_storeu_pd(result.data(), _mm_add_pd(_mm_loadu_pd(lhs.data()), _mm_set1_pd(scalar)));
	}
	else if constexpr (is_int32<type> && size == 8) {
		_mm256_storeu_si256(
			reinterpret_cast<__m256i*>(result.data()),
			_mm256_add_epi32(
				_mm256_loadu_si256(reinterpret_cast<const __m256i*>(lhs.data())),
				_mm256_set1_epi32(scalar)
			)
		);
	}
	else if constexpr (is_int32<type> && size == 4) {
		_mm_storeu_si128(
			reinterpret_cast<__m128i*>(result.data()),
			_mm_add_epi32(
				_mm_loadu_si128(reinterpret_cast<const __m128i*>(lhs.data())),
				_mm_set1_epi32(scalar)
			)
		);
	}
	else
#endif
	{
		for (std::size_t i = 0; i < size; ++i) {
			result[i] = lhs[i] + scalar;
		}
	}
}

auto gse::simd::sub_s(const span auto& lhs, const simd_val auto& scalar, span auto result) -> void {
	using type = std::remove_cvref_t<decltype(lhs[0])>;
	constexpr std::size_t size = std::decay_t<decltype(lhs)>::extent;

#ifdef GSE_SIMD_X86
	if constexpr (is_float<type> && size == 8) {
		_mm256_storeu_ps(
			result.data(),
			_mm256_sub_ps(_mm256_loadu_ps(lhs.data()), _mm256_set1_ps(scalar))
		);
	}
	else if constexpr (is_float<type> && size == 4) {
		_mm_storeu_ps(result.data(), _mm_sub_ps(_mm_loadu_ps(lhs.data()), _mm_set1_ps(scalar)));
	}
	else if constexpr (is_double<type> && size == 4) {
		_mm256_storeu_pd(
			result.data(),
			_mm256_sub_pd(_mm256_loadu_pd(lhs.data()), _mm256_set1_pd(scalar))
		);
	}
	else if constexpr (is_double<type> && size == 2) {
		_mm_storeu_pd(result.data(), _mm_sub_pd(_mm_loadu_pd(lhs.data()), _mm_set1_pd(scalar)));
	}
	else if constexpr (is_int32<type> && size == 8) {
		_mm256_storeu_si256(
			reinterpret_cast<__m256i*>(result.data()),
			_mm256_sub_epi32(
				_mm256_loadu_si256(reinterpret_cast<const __m256i*>(lhs.data())),
				_mm256_set1_epi32(scalar)
			)
		);
	}
	else if constexpr (is_int32<type> && size == 4) {
		_mm_storeu_si128(
			reinterpret_cast<__m128i*>(result.data()),
			_mm_sub_epi32(
				_mm_loadu_si128(reinterpret_cast<const __m128i*>(lhs.data())),
				_mm_set1_epi32(scalar)
			)
		);
	}
	else
#endif
	{
		for (std::size_t i = 0; i < size; ++i) {
			result[i] = lhs[i] - scalar;
		}
	}
}

auto gse::simd::mul_s(const span auto& lhs, const simd_val auto& scalar, span auto result) -> void {
	using type = std::remove_cvref_t<decltype(lhs[0])>;
	constexpr std::size_t size = std::decay_t<decltype(lhs)>::extent;

#ifdef GSE_SIMD_X86
	if constexpr (is_float<type> && size == 8) {
		_mm256_storeu_ps(
			result.data(),
			_mm256_mul_ps(_mm256_loadu_ps(lhs.data()), _mm256_set1_ps(scalar))
		);
	}
	else if constexpr (is_float<type> && size == 4) {
		_mm_storeu_ps(result.data(), _mm_mul_ps(_mm_loadu_ps(lhs.data()), _mm_set1_ps(scalar)));
	}
	else if constexpr (is_double<type> && size == 4) {
		_mm256_storeu_pd(
			result.data(),
			_mm256_mul_pd(_mm256_loadu_pd(lhs.data()), _mm256_set1_pd(scalar))
		);
	}
	else if constexpr (is_double<type> && size == 2) {
		_mm_storeu_pd(result.data(), _mm_mul_pd(_mm_loadu_pd(lhs.data()), _mm_set1_pd(scalar)));
	}
	else if constexpr (is_int32<type> && size == 8) {
		_mm256_storeu_si256(
			reinterpret_cast<__m256i*>(result.data()),
			_mm256_mullo_epi32(
				_mm256_loadu_si256(reinterpret_cast<const __m256i*>(lhs.data())),
				_mm256_set1_epi32(scalar)
			)
		);
	}
	else if constexpr (is_int32<type> && size == 4) {
		_mm_storeu_si128(
			reinterpret_cast<__m128i*>(result.data()),
			_mm_mullo_epi32(
				_mm_loadu_si128(reinterpret_cast<const __m128i*>(lhs.data())),
				_mm_set1_epi32(scalar)
			)
		);
	}
	else
#endif
	{
		for (std::size_t i = 0; i < size; ++i) {
			result[i] = lhs[i] * scalar;
		}
	}
}

auto gse::simd::div_s(const span auto& lhs, const simd_val auto& scalar, span auto result) -> void {
	using type = std::remove_cvref_t<decltype(lhs[0])>;
	constexpr std::size_t size = std::decay_t<decltype(lhs)>::extent;

#ifdef GSE_SIMD_X86
	if constexpr (is_float<type> && size == 8) {
		_mm256_storeu_ps(
			result.data(),
			_mm256_div_ps(_mm256_loadu_ps(lhs.data()), _mm256_set1_ps(scalar))
		);
	}
	else if constexpr (is_float<type> && size == 4) {
		_mm_storeu_ps(result.data(), _mm_div_ps(_mm_loadu_ps(lhs.data()), _mm_set1_ps(scalar)));
	}
	else if constexpr (is_double<type> && size == 4) {
		_mm256_storeu_pd(
			result.data(),
			_mm256_div_pd(_mm256_loadu_pd(lhs.data()), _mm256_set1_pd(scalar))
		);
	}
	else if constexpr (is_double<type> && size == 2) {
		_mm_storeu_pd(result.data(), _mm_div_pd(_mm_loadu_pd(lhs.data()), _mm_set1_pd(scalar)));
	}
	else
#endif
	{
		for (std::size_t i = 0; i < size; ++i) {
			result[i] = lhs[i] / scalar;
		}
	}
}

auto gse::simd::min_s(const span auto& lhs, const simd_val auto& scalar, span auto result) -> void {
	using type = std::remove_cvref_t<decltype(lhs[0])>;
	constexpr std::size_t size = std::decay_t<decltype(lhs)>::extent;

#ifdef GSE_SIMD_X86
	if constexpr (is_float<type> && size == 8) {
		_mm256_storeu_ps(
			result.data(),
			_mm256_min_ps(_mm256_loadu_ps(lhs.data()), _mm256_set1_ps(scalar))
		);
	}
	else if constexpr (is_float<type> && size == 4) {
		_mm_storeu_ps(result.data(), _mm_min_ps(_mm_loadu_ps(lhs.data()), _mm_set1_ps(scalar)));
	}
	else if constexpr (is_double<type> && size == 4) {
		_mm256_storeu_pd(
			result.data(),
			_mm256_min_pd(_mm256_loadu_pd(lhs.data()), _mm256_set1_pd(scalar))
		);
	}
	else if constexpr (is_double<type> && size == 2) {
		_mm_storeu_pd(result.data(), _mm_min_pd(_mm_loadu_pd(lhs.data()), _mm_set1_pd(scalar)));
	}
	else if constexpr (is_int32<type> && size == 8) {
		_mm256_storeu_si256(
			reinterpret_cast<__m256i*>(result.data()),
			_mm256_min_epi32(
				_mm256_loadu_si256(reinterpret_cast<const __m256i*>(lhs.data())),
				_mm256_set1_epi32(scalar)
			)
		);
	}
	else if constexpr (is_int32<type> && size == 4) {
		_mm_storeu_si128(
			reinterpret_cast<__m128i*>(result.data()),
			_mm_min_epi32(
				_mm_loadu_si128(reinterpret_cast<const __m128i*>(lhs.data())),
				_mm_set1_epi32(scalar)
			)
		);
	}
	else
#endif
	{
		for (std::size_t i = 0; i < size; ++i) {
			if constexpr (x86_lanes<type, size>) {
				result[i] = lhs[i] < scalar ? lhs[i] : scalar;
			}
			else {
				result[i] = std::min(lhs[i], scalar);
			}
		}
	}
}

auto gse::simd::max_s(const span auto& lhs, const simd_val auto& scalar, span auto result) -> void {
	using type = std::remove_cvref_t<decltype(lhs[0])>;
	constexpr std::size_t size = std::decay_t<decltype(lhs)>::extent;

#ifdef GSE_SIMD_X86
	if constexpr (is_float<type> && size == 8) {
		_mm256_storeu_ps(
			result.data(),
			_mm256_max_ps(_mm256_loadu_ps(lhs.data()), _mm256_set1_ps(scalar))
		);
	}
	else if constexpr (is_float<type> && size == 4) {
		_mm_storeu_ps(result.data(), _mm_max_ps(_mm_loadu_ps(lhs.data()), _mm_set1_ps(scalar)));
	}
	else if constexpr (is_double<type> && size == 4) {
		_mm256_storeu_pd(
			result.data(),
			_mm256_max_pd(_mm256_loadu_pd(lhs.data()), _mm256_set1_pd(scalar))
		);
	}
	else if constexpr (is_double<type> && size == 2) {
		_mm_storeu_pd(result.data(), _mm_max_pd(_mm_loadu_pd(lhs.data()), _mm_set1_pd(scalar)));
	}
	else if constexpr (is_int32<type> && size == 8) {
		_mm256_storeu_si256(
			reinterpret_cast<__m256i*>(result.data()),
			_mm256_max_epi32(
				_mm256_loadu_si256(reinterpret_cast<const __m256i*>(lhs.data())),
				_mm256_set1_epi32(scalar)
			)
		);
	}
	else if constexpr (is_int32<type> && size == 4) {
		_mm_storeu_si128(
			reinterpret_cast<__m128i*>(result.data()),
			_mm_max_epi32(
				_mm_loadu_si128(reinterpret_cast<const __m128i*>(lhs.data())),
				_mm_set1_epi32(scalar)
			)
		);
	}
	else
#endif
	{
		for (std::size_t i = 0; i < size; ++i) {
			if constexpr (x86_lanes<type, size>) {
				result[i] = lhs[i] > scalar ? lhs[i] : scalar;
			}
			else {
				result[i] = std::max(lhs[i], scalar);
			}
		}
	}
}

auto gse::simd::lerp_scale(const std::span<const double> below, const std::span<const double> above, const double along, const double scale, const std::span<double> result) -> void {
	const std::size_t count = below.size();
	std::size_t i = 0;
#ifdef GSE_SIMD_X86
	const __m256d along_v = _mm256_set1_pd(along);
	const __m256d scale_v = _mm256_set1_pd(scale);
	for (; i + 4 <= count; i += 4) {
		const __m256d b = _mm256_loadu_pd(below.data() + i);
		const __m256d a = _mm256_loadu_pd(above.data() + i);
		const __m256d interp = _mm256_add_pd(b, _mm256_mul_pd(_mm256_sub_pd(a, b), along_v));
		_mm256_storeu_pd(result.data() + i, _mm256_mul_pd(scale_v, interp));
	}
#endif
	for (; i < count; ++i) {
		result[i] = scale * (below[i] + (above[i] - below[i]) * along);
	}
}

auto gse::simd::scale(const std::span<double> values, const std::span<const double> factor) -> void {
	const std::size_t count = values.size();
	std::size_t i = 0;
#ifdef GSE_SIMD_X86
	for (; i + 4 <= count; i += 4) {
		_mm256_storeu_pd(
			values.data() + i,
			_mm256_mul_pd(_mm256_loadu_pd(values.data() + i), _mm256_loadu_pd(factor.data() + i))
		);
	}
#endif
	for (; i < count; ++i) {
		values[i] = values[i] * factor[i];
	}
}

auto gse::simd::scale_s(const std::span<double> values, const std::span<const double> factor, const double scalar) -> void {
	const std::size_t count = values.size();
	std::size_t i = 0;
#ifdef GSE_SIMD_X86
	const __m256d scalar_v = _mm256_set1_pd(scalar);
	for (; i + 4 <= count; i += 4) {
		const __m256d combined = _mm256_mul_pd(_mm256_loadu_pd(factor.data() + i), scalar_v);
		_mm256_storeu_pd(values.data() + i, _mm256_mul_pd(_mm256_loadu_pd(values.data() + i), combined));
	}
#endif
	for (; i < count; ++i) {
		values[i] = values[i] * (factor[i] * scalar);
	}
}

auto gse::simd::split_scale(const std::span<double> a, const std::span<double> b, const double a_scale, const double b_scale) -> void {
	const std::size_t count = a.size();
	std::size_t i = 0;
#ifdef GSE_SIMD_X86
	const __m256d a_scale_v = _mm256_set1_pd(a_scale);
	const __m256d b_scale_v = _mm256_set1_pd(b_scale);
	for (; i + 4 <= count; i += 4) {
		const __m256d v = _mm256_loadu_pd(a.data() + i);
		_mm256_storeu_pd(b.data() + i, _mm256_mul_pd(v, b_scale_v));
		_mm256_storeu_pd(a.data() + i, _mm256_mul_pd(v, a_scale_v));
	}
#endif
	for (; i < count; ++i) {
		const double v = a[i];
		b[i] = v * b_scale;
		a[i] = v * a_scale;
	}
}

auto gse::simd::mix2(const std::span<double> a, const std::span<double> b, const double a_to_a, const double b_to_a, const double a_to_b, const double b_to_b) -> void {
	const std::size_t count = a.size();
	std::size_t i = 0;
#ifdef GSE_SIMD_X86
	const __m256d aa_v = _mm256_set1_pd(a_to_a);
	const __m256d ba_v = _mm256_set1_pd(b_to_a);
	const __m256d ab_v = _mm256_set1_pd(a_to_b);
	const __m256d bb_v = _mm256_set1_pd(b_to_b);
	for (; i + 4 <= count; i += 4) {
		const __m256d va = _mm256_loadu_pd(a.data() + i);
		const __m256d vb = _mm256_loadu_pd(b.data() + i);
		_mm256_storeu_pd(a.data() + i, _mm256_add_pd(_mm256_mul_pd(va, aa_v), _mm256_mul_pd(vb, ba_v)));
		_mm256_storeu_pd(b.data() + i, _mm256_add_pd(_mm256_mul_pd(va, ab_v), _mm256_mul_pd(vb, bb_v)));
	}
#endif
	for (; i < count; ++i) {
		const double va = a[i];
		const double vb = b[i];
		a[i] = va * a_to_a + vb * b_to_a;
		b[i] = va * a_to_b + vb * b_to_b;
	}
}

auto gse::simd::propagate_linear_source(const std::span<double> stream, const std::span<const double> passed, const std::span<const double> gradient_weight, const std::span<const double> leaving, const std::span<const double> entering, const double area) -> void {
	const std::size_t count = stream.size();
	std::size_t i = 0;
#ifdef GSE_SIMD_X86
	const __m256d one_v = _mm256_set1_pd(1.0);
	const __m256d area_v = _mm256_set1_pd(area);
	for (; i + 4 <= count; i += 4) {
		const __m256d p = _mm256_loadu_pd(passed.data() + i);
		const __m256d gw = _mm256_loadu_pd(gradient_weight.data() + i);
		const __m256d lv = _mm256_loadu_pd(leaving.data() + i);
		const __m256d en = _mm256_loadu_pd(entering.data() + i);
		const __m256d one_m_p = _mm256_sub_pd(one_v, p);
		const __m256d src = _mm256_add_pd(_mm256_mul_pd(lv, one_m_p), _mm256_mul_pd(_mm256_sub_pd(en, lv), gw));
		const __m256d cur = _mm256_loadu_pd(stream.data() + i);
		_mm256_storeu_pd(stream.data() + i, _mm256_add_pd(_mm256_mul_pd(cur, p), _mm256_mul_pd(src, area_v)));
	}
#endif
	for (; i < count; ++i) {
		const double p = passed[i];
		const double lv = leaving[i];
		const double src = lv * (1.0 - p) + (entering[i] - lv) * gradient_weight[i];
		stream[i] = stream[i] * p + src * area;
	}
}

auto gse::simd::propagate_linear_source_shifted(const std::span<double> stream, const std::span<const double> gas_passed, const std::span<const double> gas_depth, const double extra_passed, const double extra_depth, const double thin_depth, const std::span<const double> leaving, const std::span<const double> entering, const double area) -> void {
	const std::size_t count = stream.size();
	std::size_t i = 0;
#ifdef GSE_SIMD_X86
	const __m256d one_v = _mm256_set1_pd(1.0);
	const __m256d half_v = _mm256_set1_pd(0.5);
	const __m256d ep_v = _mm256_set1_pd(extra_passed);
	const __m256d ed_v = _mm256_set1_pd(extra_depth);
	const __m256d thin_v = _mm256_set1_pd(thin_depth);
	const __m256d area_v = _mm256_set1_pd(area);
	for (; i + 4 <= count; i += 4) {
		const __m256d p = _mm256_mul_pd(_mm256_loadu_pd(gas_passed.data() + i), ep_v);
		const __m256d d = _mm256_add_pd(_mm256_loadu_pd(gas_depth.data() + i), ed_v);
		const __m256d one_m_p = _mm256_sub_pd(one_v, p);
		const __m256d thin_mask = _mm256_cmp_pd(d, thin_v, _CMP_LT_OQ);
		const __m256d safe_d = _mm256_blendv_pd(d, one_v, thin_mask);
		const __m256d thick_w = _mm256_sub_pd(_mm256_div_pd(one_m_p, safe_d), p);
		const __m256d thin_w = _mm256_mul_pd(half_v, one_m_p);
		const __m256d gw = _mm256_blendv_pd(thick_w, thin_w, thin_mask);
		const __m256d lv = _mm256_loadu_pd(leaving.data() + i);
		const __m256d en = _mm256_loadu_pd(entering.data() + i);
		const __m256d src = _mm256_add_pd(_mm256_mul_pd(lv, one_m_p), _mm256_mul_pd(_mm256_sub_pd(en, lv), gw));
		const __m256d cur = _mm256_loadu_pd(stream.data() + i);
		_mm256_storeu_pd(stream.data() + i, _mm256_add_pd(_mm256_mul_pd(cur, p), _mm256_mul_pd(src, area_v)));
	}
#endif
	for (; i < count; ++i) {
		const double p = gas_passed[i] * extra_passed;
		const double d = gas_depth[i] + extra_depth;
		const double gw = d < thin_depth ? 0.5 * (1.0 - p) : (1.0 - p) / d - p;
		const double lv = leaving[i];
		const double src = lv * (1.0 - p) + (entering[i] - lv) * gw;
		stream[i] = stream[i] * p + src * area;
	}
}
