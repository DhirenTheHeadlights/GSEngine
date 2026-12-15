export module gse.math:quant;

import std;

import gse.assert;
import gse.meta;

import :dimension;
import :vector;

namespace gse::internal {
	template <typename Tag>
	struct quantity_traits;

	struct no_parent_quantity_tag {};

	enum class quantity_semantic_kind {
		measurement,
		absolute,
		relative
	};

	export template <typename QuantityTagType, is_ratio ConversionRatio, fixed_string UnitName>
	struct unit;

	export template <typename... Units>
	struct unit_set {};

	template <std::meta::info Dim, quantity_semantic_kind Kind, typename DefaultRatio, fixed_string DefaultName>
	struct quantity_root_spec {};

	template <std::meta::info Dim, quantity_semantic_kind Kind, typename DefaultRatio, fixed_string DefaultName>
	constexpr quantity_root_spec<Dim, Kind, DefaultRatio, DefaultName> quantity_root{};

	template <std::meta::info Parent, quantity_semantic_kind Kind>
	struct quantity_child_spec {};

	template <std::meta::info Parent, quantity_semantic_kind Kind>
	constexpr quantity_child_spec<Parent, Kind> quantity_child{};

	template <std::meta::info Parent>
	struct quantity_sub_root_spec {};

	template <std::meta::info Parent>
	constexpr quantity_sub_root_spec<Parent> quantity_sub_root{};

	template <std::meta::info Parent, std::meta::info RelativeTag>
	struct quantity_absolute_spec {};

	template <std::meta::info Parent, std::meta::info RelativeTag>
	constexpr quantity_absolute_spec<Parent, RelativeTag> quantity_absolute{};

	enum class spec_kind {
		none,
		root,
		child,
		sub_root,
		absolute
	};

	consteval auto quantity_spec_type_of(
		std::meta::info tag_info
	) -> std::meta::info;

	consteval auto has_quantity_spec(
		std::meta::info tag_info
	) -> bool;

	consteval auto classify_spec(
		std::meta::info spec_t
	) -> spec_kind;

	consteval auto resolve_dim_info(
		std::meta::info tag_info
	) -> std::meta::info;

	consteval auto resolve_default_unit(
		std::meta::info tag_info
	) -> std::meta::info;

	consteval auto resolve_parent_tag(
		std::meta::info tag_info
	) -> std::meta::info;

	consteval auto resolve_unit_family_tag(
		std::meta::info tag_info
	) -> std::meta::info;

	consteval auto resolve_relative_tag(
		std::meta::info tag_info
	) -> std::meta::info;

	consteval auto resolve_semantic_kind(
		std::meta::info tag_info
	) -> quantity_semantic_kind;

	template <typename Tag>
	struct quantity_tag_traits {
		using parent_tag = [:resolve_parent_tag(^^Tag):];
		using unit_tag = [:resolve_unit_family_tag(^^Tag):];
		using relative_tag = [:resolve_relative_tag(^^Tag):];
		static constexpr quantity_semantic_kind semantic_kind = resolve_semantic_kind(^^Tag);
	};

	export template <typename... Tags>
	struct tag_list {};

	consteval auto collect_root_tags(
		std::meta::info ns
	) -> std::vector<std::meta::info>;

	template <std::meta::info Ns>
	struct namespace_root_tags {
		static constexpr auto value = std::define_static_array(collect_root_tags(Ns));
	};

	template <std::meta::info Ns>
	using scanned_tag_list = typename[:std::meta::substitute(^^tag_list, namespace_root_tags<Ns>::value):];

	template <typename Dummy = void>
	struct canonical_tag_list {
		using type = tag_list<>;
	};

	template <typename Tag>
	using tag_dimension_t = typename[:resolve_dim_info(^^Tag):];

	template <typename Dim, typename List>
	struct find_canonical_tag {
		static constexpr std::size_t match_count = 0;
		static constexpr bool found = false;
		using tag = no_parent_quantity_tag;
	};

	template <typename Dim, typename Head, typename... Tail>
	struct find_canonical_tag<Dim, tag_list<Head, Tail...>> {
		using next = find_canonical_tag<Dim, tag_list<Tail...>>;
		static constexpr bool matched = has_same_dimensions<Dim, tag_dimension_t<Head>>;
		static constexpr std::size_t match_count = (matched ? 1 : 0) + next::match_count;
		static constexpr bool found = match_count == 1;
		using tag = std::conditional_t<matched, Head, typename next::tag>;
	};

	template <typename Dim>
	struct dimension_to_tag : find_canonical_tag<Dim, typename canonical_tag_list<std::void_t<Dim>>::type> {};

	template <typename Tag, auto... U>
	struct selected_unit;

	template <typename Tag>
	struct selected_unit<Tag> {
		using type = typename[:resolve_default_unit(^^Tag):];
	};

	template <typename Tag, auto U>
	struct selected_unit<Tag, U> {
		using type = std::remove_cvref_t<decltype(U)>;
	};

	template <typename Tag, typename T = float, auto... U>
	using quantity_t = typename quantity_traits<Tag>::template type<T, typename selected_unit<Tag, U...>::type>;

	export template <typename Tag>
	struct base_unit_override {
		using type = void;
	};

	export template <typename T>
	concept is_arithmetic = std::integral<T> || std::floating_point<T>;

	constexpr auto cexpr_llround(const long double x) -> long long {
		return x >= 0 ? static_cast<long long>(x + 0.5L) : static_cast<long long>(x - 0.5L);
	}

	template <is_ratio FromRatio, is_ratio ToRatio, is_arithmetic V>
	constexpr auto scaled_by_ratio(V value) -> V {
		if constexpr (std::ratio_equal_v<FromRatio, ToRatio>) {
			return value;
		}
		else {
			using compute = std::conditional_t<std::is_integral_v<V>, long double, double>;

			const auto v = static_cast<compute>(value);
			const auto num = static_cast<compute>(FromRatio::num) * static_cast<compute>(ToRatio::den);
			const auto den = static_cast<compute>(FromRatio::den) * static_cast<compute>(ToRatio::num);
			const auto out = v * num / den;

			if constexpr (std::is_integral_v<V>) {
				return static_cast<V>(cexpr_llround(out));
			}
			else {
				return static_cast<V>(out);
			}
		}
	}
}

consteval auto gse::internal::quantity_spec_type_of(std::meta::info tag_info) -> std::meta::info {
	for (auto ann : std::meta::annotations_of(tag_info)) {
		auto t = std::meta::type_of(ann);
		if (!std::meta::has_template_arguments(t)) {
			continue;
		}
		auto tmpl = std::meta::template_of(t);
		if (tmpl == ^^quantity_root_spec || tmpl == ^^quantity_child_spec || tmpl == ^^quantity_sub_root_spec || tmpl == ^^quantity_absolute_spec) {
			return t;
		}
	}
	return std::meta::info{};
}

consteval auto gse::internal::has_quantity_spec(std::meta::info tag_info) -> bool {
	return quantity_spec_type_of(tag_info) != std::meta::info{};
}

consteval auto gse::internal::classify_spec(std::meta::info spec_t) -> spec_kind {
	if (spec_t == std::meta::info{}) {
		return spec_kind::none;
	}
	auto tmpl = std::meta::template_of(spec_t);
	if (tmpl == ^^quantity_root_spec) {
		return spec_kind::root;
	}
	if (tmpl == ^^quantity_child_spec) {
		return spec_kind::child;
	}
	if (tmpl == ^^quantity_sub_root_spec) {
		return spec_kind::sub_root;
	}
	if (tmpl == ^^quantity_absolute_spec) {
		return spec_kind::absolute;
	}
	return spec_kind::none;
}

consteval auto gse::internal::resolve_dim_info(std::meta::info tag_info) -> std::meta::info {
	auto spec_t = quantity_spec_type_of(tag_info);
	auto kind = classify_spec(spec_t);
	if (kind == spec_kind::root) {
		return std::meta::extract<std::meta::info>(std::meta::template_arguments_of(spec_t)[0]);
	}
	if (kind == spec_kind::child || kind == spec_kind::sub_root || kind == spec_kind::absolute) {
		auto parent_info = std::meta::extract<std::meta::info>(std::meta::template_arguments_of(spec_t)[0]);
		return resolve_dim_info(parent_info);
	}
	return std::meta::info{};
}

consteval auto gse::internal::resolve_default_unit(std::meta::info tag_info) -> std::meta::info {
	auto spec_t = quantity_spec_type_of(tag_info);
	auto kind = classify_spec(spec_t);
	if (kind == spec_kind::root) {
		auto args = std::meta::template_arguments_of(spec_t);
		std::array<std::meta::info, 3> unit_args = { tag_info, args[2], args[3] };
		return std::meta::substitute(^^unit, unit_args);
	}
	if (kind == spec_kind::child || kind == spec_kind::sub_root || kind == spec_kind::absolute) {
		auto parent_info = std::meta::extract<std::meta::info>(std::meta::template_arguments_of(spec_t)[0]);
		return resolve_default_unit(parent_info);
	}
	return std::meta::info{};
}

consteval auto gse::internal::resolve_parent_tag(std::meta::info tag_info) -> std::meta::info {
	auto spec_t = quantity_spec_type_of(tag_info);
	auto kind = classify_spec(spec_t);
	if (kind == spec_kind::child || kind == spec_kind::sub_root || kind == spec_kind::absolute) {
		return std::meta::extract<std::meta::info>(std::meta::template_arguments_of(spec_t)[0]);
	}
	return ^^no_parent_quantity_tag;
}

consteval auto gse::internal::resolve_unit_family_tag(std::meta::info tag_info) -> std::meta::info {
	auto spec_t = quantity_spec_type_of(tag_info);
	auto kind = classify_spec(spec_t);
	if (kind == spec_kind::root) {
		return tag_info;
	}
	if (kind == spec_kind::child || kind == spec_kind::sub_root || kind == spec_kind::absolute) {
		auto parent_info = std::meta::extract<std::meta::info>(std::meta::template_arguments_of(spec_t)[0]);
		return resolve_unit_family_tag(parent_info);
	}
	return tag_info;
}

consteval auto gse::internal::resolve_relative_tag(std::meta::info tag_info) -> std::meta::info {
	auto spec_t = quantity_spec_type_of(tag_info);
	auto kind = classify_spec(spec_t);
	if (kind == spec_kind::root || kind == spec_kind::sub_root) {
		return tag_info;
	}
	if (kind == spec_kind::child) {
		auto parent_info = std::meta::extract<std::meta::info>(std::meta::template_arguments_of(spec_t)[0]);
		return resolve_relative_tag(parent_info);
	}
	if (kind == spec_kind::absolute) {
		return std::meta::extract<std::meta::info>(std::meta::template_arguments_of(spec_t)[1]);
	}
	return tag_info;
}

consteval auto gse::internal::resolve_semantic_kind(std::meta::info tag_info) -> quantity_semantic_kind {
	auto spec_t = quantity_spec_type_of(tag_info);
	auto kind = classify_spec(spec_t);
	if (kind == spec_kind::root || kind == spec_kind::child) {
		return std::meta::extract<quantity_semantic_kind>(std::meta::template_arguments_of(spec_t)[1]);
	}
	if (kind == spec_kind::sub_root) {
		return quantity_semantic_kind::relative;
	}
	if (kind == spec_kind::absolute) {
		return quantity_semantic_kind::absolute;
	}
	return quantity_semantic_kind::measurement;
}

namespace gse::internal {
	export template <typename QuantityTagType, is_ratio ConversionRatio, fixed_string UnitName>
	struct unit {
		using quantity_tag = QuantityTagType;
		using conversion_ratio = ConversionRatio;
		static constexpr auto unit_name = UnitName;

		template <typename T>
		constexpr auto operator()(
			T value
		) const noexcept;

		template <typename T, typename... Rest>
		requires(sizeof...(Rest) > 0) && is_arithmetic<T> && (is_arithmetic<Rest> && ...)
		constexpr auto operator()(
			T first,
			Rest... rest
		) const noexcept;
	};
}

template <typename QuantityTagType, gse::internal::is_ratio ConversionRatio, gse::fixed_string UnitName>
template <typename T>
constexpr auto gse::internal::unit<QuantityTagType, ConversionRatio, UnitName>::operator()(T value) const noexcept {
	using quantity_template = quantity_traits<QuantityTagType>;
	using result_type = typename quantity_template::template type<T>;
	using scale = std::ratio_divide<ConversionRatio, typename result_type::default_unit::conversion_ratio>;
	constexpr bool scales_exactly = scale::den == 1 && (scale::num == 1 || sizeof(T) >= sizeof(std::int64_t));
	static_assert(
		!std::is_integral_v<T> || scales_exactly,
		"converting this unit into storage scales the value, and the integer type given cannot absorb it: "
		"a scale below 1 truncates (centimeters(5) is 0 m, degrees(90) is 1 rad) and a scale above 1 needs "
		"64 bits (seconds(5) overflows int nanoseconds). Pass a floating-point value, widen the integer "
		"(milliseconds(std::uint64_t{ 5 })), or name the storage unit with quantity_t<T, unit>::from<unit>()."
	);
	return result_type::template from<unit>(value);
}

template <typename QuantityTagType, gse::internal::is_ratio ConversionRatio, gse::fixed_string UnitName>
template <typename T, typename... Rest>
requires(sizeof...(Rest) > 0) && gse::internal::is_arithmetic<T> && (gse::internal::is_arithmetic<Rest> && ...)
constexpr auto gse::internal::unit<QuantityTagType, ConversionRatio, UnitName>::operator()(T first, Rest... rest) const noexcept {
	using common = std::common_type_t<T, Rest...>;
	using element_type = typename quantity_traits<QuantityTagType>::template type<common>;
	return vec<element_type, 1 + sizeof...(Rest)>(
		(*this)(static_cast<common>(first)),
		(*this)(static_cast<common>(rest))...
	);
}

namespace gse::internal {
	export template <typename T>
	concept is_unit = requires {
		typename std::remove_cvref_t<T>::quantity_tag;
		{ std::remove_cvref_t<T>::unit_name } -> std::convertible_to<std::string_view>;
		typename std::remove_cvref_t<T>::conversion_ratio;
		requires is_ratio<typename std::remove_cvref_t<T>::conversion_ratio>; };

	struct generic_quantity_tag {};
	using no_default_unit = unit<generic_quantity_tag, std::ratio<1>, "no_default_unit">;

	template <typename Tag>
	using normalized_tag_t = std::remove_cvref_t<Tag>;

	template <typename Tag>
	using parent_quantity_tag_t = quantity_tag_traits<normalized_tag_t<Tag>>::parent_tag;

	template <typename Tag>
	using unit_family_tag_t = quantity_tag_traits<normalized_tag_t<Tag>>::unit_tag;

	template <typename Tag>
	using relative_quantity_tag_t = quantity_tag_traits<normalized_tag_t<Tag>>::relative_tag;

	template <typename Tag>
	constexpr quantity_semantic_kind semantic_kind_v = quantity_tag_traits<normalized_tag_t<Tag>>::semantic_kind;

	template <typename Tag>
	constexpr bool is_generic_tag_v = std::same_as<normalized_tag_t<Tag>, generic_quantity_tag>;

	template <typename Tag1, typename Tag2>
	constexpr bool same_unit_family_v = is_generic_tag_v<Tag1> || is_generic_tag_v<Tag2> ||
		std::same_as<unit_family_tag_t<Tag1>, unit_family_tag_t<Tag2>>;

	template <typename T>
	constexpr bool dependent_false_v = false;

	template <typename Tag, typename Override = typename base_unit_override<normalized_tag_t<Tag>>::type, bool IsGeneric = is_generic_tag_v<Tag>>
	struct tag_canonical_unit {
		using type = Override;
	};

	template <typename Tag>
	struct tag_canonical_unit<Tag, void, false> {
		using type = typename selected_unit<normalized_tag_t<Tag>>::type;
	};

	template <typename Tag>
	struct tag_canonical_unit<Tag, void, true> {
		using type = no_default_unit;
	};

	template <typename Tag>
	using tag_canonical_unit_t = typename tag_canonical_unit<Tag>::type;

	template <typename Tag, typename PeerTag, typename DefUnit>
	using storage_unit_t = std::conditional_t<is_generic_tag_v<Tag>, tag_canonical_unit_t<PeerTag>, DefUnit>;

	template <typename FromUnit, typename ToUnit, is_arithmetic V>
	constexpr auto rescaled(
		V value
	) -> V;

	template <typename AncestorTag, typename DescendantTag>
	consteval auto is_same_or_ancestor_tag() -> bool;

	template <typename Tag1, typename Tag2>
	consteval auto common_ancestor_tag_fn() {
		using t1 = normalized_tag_t<Tag1>;
		using t2 = normalized_tag_t<Tag2>;

		if constexpr (std::same_as<t1, t2>) {
			return std::type_identity<t1>{};
		}
		else if constexpr (is_same_or_ancestor_tag<t1, t2>()) {
			return std::type_identity<t1>{};
		}
		else if constexpr (is_same_or_ancestor_tag<t2, t1>()) {
			return std::type_identity<t2>{};
		}
		else if constexpr (std::same_as<parent_quantity_tag_t<t1>, no_parent_quantity_tag>) {
			return std::type_identity<unit_family_tag_t<t1>>{};
		}
		else {
			return common_ancestor_tag_fn<parent_quantity_tag_t<t1>, t2>();
		}
	}

	template <typename Tag1, typename Tag2>
	using common_ancestor_tag_t = decltype(common_ancestor_tag_fn<Tag1, Tag2>())::type;

	template <typename Tag1, typename Tag2>
	consteval auto addition_result_tag_fn() {
		using t1 = normalized_tag_t<Tag1>;
		using t2 = normalized_tag_t<Tag2>;

		if constexpr (is_generic_tag_v<t1>) {
			return std::type_identity<t2>{};
		}
		else if constexpr (is_generic_tag_v<t2>) {
			return std::type_identity<t1>{};
		}
		else {
			constexpr auto k1 = semantic_kind_v<t1>;
			constexpr auto k2 = semantic_kind_v<t2>;

			if constexpr (k1 == quantity_semantic_kind::absolute && k2 == quantity_semantic_kind::relative) {
				return std::type_identity<t1>{};
			}
			else if constexpr (k1 == quantity_semantic_kind::relative && k2 == quantity_semantic_kind::absolute) {
				return std::type_identity<t2>{};
			}
			else if constexpr (k1 == quantity_semantic_kind::absolute && k2 == quantity_semantic_kind::absolute) {
				static_assert(dependent_false_v<t1>, "Cannot add two absolute quantities");
			}
			else if constexpr (k1 == quantity_semantic_kind::relative && k2 == quantity_semantic_kind::relative) {
				return std::type_identity<relative_quantity_tag_t<common_ancestor_tag_t<t1, t2>>>{};
			}
			else {
				return std::type_identity<common_ancestor_tag_t<t1, t2>>{};
			}
		}
	}

	template <typename Tag1, typename Tag2>
	using addition_result_tag_t = decltype(addition_result_tag_fn<Tag1, Tag2>())::type;

	template <typename Tag1, typename Tag2>
	consteval auto subtraction_result_tag_fn() {
		using t1 = normalized_tag_t<Tag1>;
		using t2 = normalized_tag_t<Tag2>;

		if constexpr (is_generic_tag_v<t1>) {
			return std::type_identity<t2>{};
		}
		else if constexpr (is_generic_tag_v<t2>) {
			return std::type_identity<t1>{};
		}
		else {
			constexpr auto k1 = semantic_kind_v<t1>;
			constexpr auto k2 = semantic_kind_v<t2>;

			if constexpr (k1 == quantity_semantic_kind::absolute && k2 == quantity_semantic_kind::absolute) {
				return std::type_identity<relative_quantity_tag_t<common_ancestor_tag_t<t1, t2>>>{};
			}
			else if constexpr (k1 == quantity_semantic_kind::absolute && k2 == quantity_semantic_kind::relative) {
				return std::type_identity<t1>{};
			}
			else if constexpr (k1 == quantity_semantic_kind::relative && k2 == quantity_semantic_kind::absolute) {
				static_assert(dependent_false_v<t1>, "Cannot subtract an absolute quantity from a relative quantity");
			}
			else if constexpr (k1 == quantity_semantic_kind::relative && k2 == quantity_semantic_kind::relative) {
				return std::type_identity<relative_quantity_tag_t<common_ancestor_tag_t<t1, t2>>>{};
			}
			else {
				return std::type_identity<common_ancestor_tag_t<t1, t2>>{};
			}
		}
	}

	template <typename Tag1, typename Tag2>
	using subtraction_result_tag_t = decltype(subtraction_result_tag_fn<Tag1, Tag2>())::type;

	template <typename Tag, typename ValueType>
	using quantity_for_tag_t = quantity_traits<Tag>::template type<ValueType>;

	template <typename UnitType, typename QuantityType>
	concept valid_unit_for_quantity =
		same_unit_family_v<typename UnitType::quantity_tag, typename QuantityType::quantity_tag>;

	export template <is_arithmetic ArithmeticType, is_dimension Dimensions, typename QuantityTagType, typename DefaultUnitType>
	class quantity {
	public:
		using value_type = ArithmeticType;
		using dimension = Dimensions;
		using quantity_tag = QuantityTagType;
		using default_unit = DefaultUnitType;

		constexpr quantity() = default;

		template <is_arithmetic T2, is_dimension Dim2, typename Tag2, typename Unit2>
		requires has_same_dimensions<Dimensions, Dim2> &&
			same_unit_family_v<QuantityTagType, Tag2>
		explicit(
			!is_generic_tag_v<Tag2> &&
			(is_generic_tag_v<QuantityTagType> ||
			 (semantic_kind_v<QuantityTagType> != semantic_kind_v<Tag2> &&
			  !is_same_or_ancestor_tag<Tag2, QuantityTagType>()))
		) constexpr quantity(
			const quantity<T2, Dim2, Tag2, Unit2>& other
		);

		template <is_arithmetic T2, is_dimension Dim2, typename Tag2, typename Unit2>
		requires(!has_same_dimensions<Dimensions, Dim2>)
		constexpr quantity(
			const quantity<T2, Dim2, Tag2, Unit2>&
		);

		template <is_unit UnitType>
		requires valid_unit_for_quantity<UnitType, quantity>
		constexpr auto set(
			ArithmeticType value
		) -> void;

		template <is_unit UnitType>
		requires valid_unit_for_quantity<UnitType, quantity>
		constexpr auto as() const -> ArithmeticType;

		template <auto UnitObj>
		requires is_unit<decltype(UnitObj)> &&
			valid_unit_for_quantity<decltype(UnitObj), quantity>
		constexpr auto as() const -> ArithmeticType;

		template <is_unit UnitType>
		requires valid_unit_for_quantity<UnitType, quantity>
		constexpr static auto from(
			ArithmeticType value
		) -> quantity;

		template <auto UnitObj>
		requires is_unit<decltype(UnitObj)> &&
			valid_unit_for_quantity<decltype(UnitObj), quantity>
		constexpr static auto from(
			ArithmeticType value
		) -> quantity;

		constexpr static auto canonical_storage_scale() -> float;

		template <is_arithmetic T2, is_dimension Dim2, typename Tag2, typename Unit2>
		requires has_same_dimensions<Dimensions, Dim2> && same_unit_family_v<QuantityTagType, Tag2>
		constexpr auto operator<=>(
			const quantity<T2, Dim2, Tag2, Unit2>& other
		) const;

		template <is_arithmetic T2, is_dimension Dim2, typename Tag2, typename Unit2>
		requires has_same_dimensions<Dimensions, Dim2> && same_unit_family_v<QuantityTagType, Tag2>
		constexpr auto operator==(
			const quantity<T2, Dim2, Tag2, Unit2>& other
		) const -> bool;

		// Public only because P2996 requires structural types for NTTP, and
		// structural types must have all non-static data members public. Once that
		// constraint relaxes, move this back to `protected`. Do not assign directly.
		ArithmeticType m_val = static_cast<ArithmeticType>(0);

	protected:
		template <is_unit UnitType>
		constexpr auto converted_value(
			ArithmeticType value
		) const -> ArithmeticType;
	};
}

template <typename AncestorTag, typename DescendantTag>
consteval auto gse::internal::is_same_or_ancestor_tag() -> bool {
	using ancestor = normalized_tag_t<AncestorTag>;
	using descendant = normalized_tag_t<DescendantTag>;

	if constexpr (std::same_as<ancestor, descendant>) {
		return true;
	}
	else if constexpr (std::same_as<descendant, no_parent_quantity_tag>) {
		return false;
	}
	else if constexpr (std::same_as<parent_quantity_tag_t<descendant>, no_parent_quantity_tag>) {
		return false;
	}
	else {
		return is_same_or_ancestor_tag<ancestor, parent_quantity_tag_t<descendant>>();
	}
}

template <typename FromUnit, typename ToUnit, gse::internal::is_arithmetic V>
constexpr auto gse::internal::rescaled(V value) -> V {
	return scaled_by_ratio<typename FromUnit::conversion_ratio, typename ToUnit::conversion_ratio>(value);
}

template <gse::internal::is_arithmetic A, gse::internal::is_dimension D, typename Tag, typename DefUnit>
template <gse::internal::is_arithmetic T2, gse::internal::is_dimension D2, typename Tag2, typename Unit2>
requires gse::internal::has_same_dimensions<D, D2> && gse::internal::same_unit_family_v<Tag, Tag2>
constexpr gse::internal::quantity<A, D, Tag, DefUnit>::quantity(const quantity<T2, D2, Tag2, Unit2>& other)
	: m_val(static_cast<A>(rescaled<storage_unit_t<Tag2, Tag, Unit2>, storage_unit_t<Tag, Tag2, DefUnit>>(other.m_val))) {
}

template <gse::internal::is_arithmetic A, gse::internal::is_dimension D, typename Tag, typename DefUnit>
template <gse::internal::is_arithmetic T2, gse::internal::is_dimension D2, typename Tag2, typename Unit2>
requires(!gse::internal::has_same_dimensions<D, D2>)
constexpr gse::internal::quantity<A, D, Tag, DefUnit>::quantity(const quantity<T2, D2, Tag2, Unit2>&) {
	dimension_mismatch_diagnostic<D, D2>{};
}

template <gse::internal::is_arithmetic A, gse::internal::is_dimension D, typename Tag, typename DefUnit>
template <gse::internal::is_unit UnitType>
requires gse::internal::valid_unit_for_quantity<UnitType, gse::internal::quantity<A, D, Tag, DefUnit>>
constexpr auto gse::internal::quantity<A, D, Tag, DefUnit>::set(A value) -> void {
	m_val = this->template converted_value<UnitType>(value);
}

template <gse::internal::is_arithmetic A, gse::internal::is_dimension D, typename Tag, typename DefUnit>
template <gse::internal::is_unit UnitType>
requires gse::internal::valid_unit_for_quantity<UnitType, gse::internal::quantity<A, D, Tag, DefUnit>>
constexpr auto gse::internal::quantity<A, D, Tag, DefUnit>::as() const -> A {
	return value_in<UnitType>(*this);
}

template <gse::internal::is_arithmetic A, gse::internal::is_dimension D, typename Tag, typename DefUnit>
template <auto UnitObj>
requires gse::internal::is_unit<decltype(UnitObj)> && gse::internal::valid_unit_for_quantity<decltype(UnitObj), gse::internal::quantity<A, D, Tag, DefUnit>>
constexpr auto gse::internal::quantity<A, D, Tag, DefUnit>::as() const -> A {
	return this->template as<decltype(UnitObj)>();
}

template <gse::internal::is_arithmetic A, gse::internal::is_dimension D, typename Tag, typename DefUnit>
template <gse::internal::is_unit UnitType>
requires gse::internal::valid_unit_for_quantity<UnitType, gse::internal::quantity<A, D, Tag, DefUnit>>
constexpr auto gse::internal::quantity<A, D, Tag, DefUnit>::from(A value) -> quantity {
	quantity result;
	result.m_val = result.template converted_value<UnitType>(value);
	return result;
}

template <gse::internal::is_arithmetic A, gse::internal::is_dimension D, typename Tag, typename DefUnit>
template <auto UnitObj>
requires gse::internal::is_unit<decltype(UnitObj)> && gse::internal::valid_unit_for_quantity<decltype(UnitObj), gse::internal::quantity<A, D, Tag, DefUnit>>
constexpr auto gse::internal::quantity<A, D, Tag, DefUnit>::from(A value) -> quantity {
	return from<decltype(UnitObj)>(value);
}

template <gse::internal::is_arithmetic A, gse::internal::is_dimension D, typename Tag, typename DefUnit>
constexpr auto gse::internal::quantity<A, D, Tag, DefUnit>::canonical_storage_scale() -> float {
	using can_type = typename tag_canonical_unit<Tag>::type;
	using r = std::ratio_divide<typename can_type::conversion_ratio, typename DefUnit::conversion_ratio>;
	return static_cast<float>(r::num) / static_cast<float>(r::den);
}

template <gse::internal::is_arithmetic A, gse::internal::is_dimension D, typename Tag, typename DefUnit>
template <gse::internal::is_arithmetic T2, gse::internal::is_dimension D2, typename Tag2, typename Unit2>
requires gse::internal::has_same_dimensions<D, D2> && gse::internal::same_unit_family_v<Tag, Tag2>
constexpr auto gse::internal::quantity<A, D, Tag, DefUnit>::operator<=>(const quantity<T2, D2, Tag2, Unit2>& other) const {
	using common_t = std::common_type_t<A, T2>;
	const auto lhs = static_cast<common_t>(m_val);
	const auto rhs = rescaled<storage_unit_t<Tag2, Tag, Unit2>, storage_unit_t<Tag, Tag2, DefUnit>>(static_cast<common_t>(other.m_val));
	return lhs <=> rhs;
}

template <gse::internal::is_arithmetic A, gse::internal::is_dimension D, typename Tag, typename DefUnit>
template <gse::internal::is_arithmetic T2, gse::internal::is_dimension D2, typename Tag2, typename Unit2>
requires gse::internal::has_same_dimensions<D, D2> && gse::internal::same_unit_family_v<Tag, Tag2>
constexpr auto gse::internal::quantity<A, D, Tag, DefUnit>::operator==(const quantity<T2, D2, Tag2, Unit2>& other) const -> bool {
	return ((*this <=> other) == 0);
}

template <gse::internal::is_arithmetic A, gse::internal::is_dimension D, typename Tag, typename DefUnit>
template <gse::internal::is_unit UnitType>
constexpr auto gse::internal::quantity<A, D, Tag, DefUnit>::converted_value(A value) const -> A {
	return scaled_by_ratio<typename UnitType::conversion_ratio, typename DefUnit::conversion_ratio>(value);
}

namespace gse::internal {
	export template <typename TargetUnit, is_arithmetic A, is_dimension D, typename Tag, typename DefUnit>
	requires is_unit<TargetUnit>
	constexpr auto value_in(
		const quantity<A, D, Tag, DefUnit>& q
	) -> A;

	template <typename... Units, typename Fn>
	constexpr auto dispatch_named_unit(
		unit_set<Units...> units,
		std::string_view name,
		Fn&& fn
	) -> bool;

	template <typename... Units>
	auto unit_names_of(
		unit_set<Units...> units
	) -> std::span<const std::string_view>;

	export template <typename Tag>
	auto unit_names() -> std::span<const std::string_view>;

	consteval auto collect_unit_types(
		std::meta::info ns
	) -> std::vector<std::meta::info>;

	template <std::meta::info Ns>
	struct namespace_unit_types {
		static constexpr auto value = std::define_static_array(collect_unit_types(Ns));
	};

	template <std::meta::info Ns>
	using scanned_unit_set = typename[:std::meta::substitute(^^unit_set, namespace_unit_types<Ns>::value):];

	template <typename Dummy = void>
	struct unit_registry {
		using type = unit_set<>;
	};

	template <typename Unit, typename Set>
	struct unit_set_prepend;

	template <typename Unit, typename... Units>
	struct unit_set_prepend<Unit, unit_set<Units...>> {
		using type = unit_set<Unit, Units...>;
	};

	template <typename Tag, typename Set>
	struct units_for_tag {
		using type = unit_set<>;
	};

	template <typename Tag, typename Head, typename... Tail>
	struct units_for_tag<Tag, unit_set<Head, Tail...>> {
		using rest = typename units_for_tag<Tag, unit_set<Tail...>>::type;
		using type = std::conditional_t<
			std::same_as<typename Head::quantity_tag, Tag>,
			typename unit_set_prepend<Head, rest>::type,
			rest
		>;
	};

	template <typename Tag>
	using unit_list_t = typename units_for_tag<Tag, typename unit_registry<std::void_t<Tag>>::type>::type;

	template <typename Tag>
	concept has_unit_list = !std::same_as<unit_list_t<Tag>, unit_set<>>;
}

template <typename TargetUnit, gse::internal::is_arithmetic A, gse::internal::is_dimension D, typename Tag, typename DefUnit>
requires gse::internal::is_unit<TargetUnit>
constexpr auto gse::internal::value_in(const quantity<A, D, Tag, DefUnit>& q) -> A {
	return scaled_by_ratio<typename DefUnit::conversion_ratio, typename TargetUnit::conversion_ratio>(q.m_val);
}

consteval auto gse::internal::collect_root_tags(std::meta::info ns) -> std::vector<std::meta::info> {
	std::vector<std::meta::info> out;
	for (const auto m : std::meta::members_of(ns, std::meta::access_context::unchecked())) {
		if (!std::meta::is_type(m)) {
			continue;
		}
		if (classify_spec(quantity_spec_type_of(m)) != spec_kind::root) {
			continue;
		}
		out.push_back(m);
	}
	return out;
}

consteval auto gse::internal::collect_unit_types(std::meta::info ns) -> std::vector<std::meta::info> {
	std::vector<std::meta::info> out;
	for (const auto m : std::meta::members_of(ns, std::meta::access_context::unchecked())) {
		if (!std::meta::is_variable(m)) {
			continue;
		}
		std::array<std::meta::info, 1> decay_args = { std::meta::type_of(m) };
		const auto t = std::meta::dealias(std::meta::substitute(^^std::remove_cvref_t, decay_args));
		if (!std::meta::has_template_arguments(t)) {
			continue;
		}
		if (std::meta::template_of(t) != ^^unit) {
			continue;
		}
		out.push_back(t);
	}
	return out;
}

template <typename... Units, typename Fn>
constexpr auto gse::internal::dispatch_named_unit(unit_set<Units...>, std::string_view name, Fn&& fn) -> bool {
	bool found = false;
	auto try_match = [&](const auto& unit_const) {
		if (!found && name == std::string_view(std::remove_cvref_t<decltype(unit_const)>::unit_name)) {
			fn(unit_const);
			found = true;
		}
	};
	(try_match(Units{}), ...);
	return found;
}

template <typename... Units>
auto gse::internal::unit_names_of(unit_set<Units...>) -> std::span<const std::string_view> {
	static constexpr std::array<std::string_view, sizeof...(Units)> names{ std::string_view(Units::unit_name)... };
	return names;
}

template <typename Tag>
auto gse::internal::unit_names() -> std::span<const std::string_view> {
	return unit_names_of(unit_list_t<unit_family_tag_t<Tag>>{});
}

template <typename A, typename Dim, typename Tag, typename Unit, typename CharT>
struct std::formatter<gse::internal::quantity<A, Dim, Tag, Unit>, CharT> {
	formatter<A, CharT> value_fmt;
	basic_string_view<CharT> unit_override;
	optional<std::size_t> unit_arg;
	bool hide_unit = false;

	template <class ParseContext>
	constexpr auto parse(ParseContext& ctx) -> ParseContext::iterator {
		auto begin = ctx.begin();
		auto end = ctx.end();

		auto value_spec_end = begin;
		while (value_spec_end != end && *value_spec_end != ':' && *value_spec_end != '}') {
			++value_spec_end;
		}

		basic_string_view<CharT> value_spec(begin, value_spec_end);
		basic_format_parse_context<CharT> sub(value_spec);
		value_fmt.parse(sub);

		if (value_spec_end == end || *value_spec_end != ':') {
			return value_spec_end;
		}

		auto unit_start = value_spec_end + 1;
		auto unit_end = unit_start;

		if (unit_start != end && *unit_start == '{') {
			unit_end = unit_start + 1;
			if (unit_end == end || *unit_end != '}') {
				__builtin_abort();
			}
			unit_arg = ctx.next_arg_id();
			ctx.check_dynamic_spec_string(*unit_arg);
			++unit_end;
		}
		else {
			while (unit_end != end) {
				const auto c = *unit_end;
				const bool is_alpha = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
				const bool is_digit = c >= '0' && c <= '9';
				if (!is_alpha && !is_digit && c != '^' && c != '_' && c != '/') {
					break;
				}
				++unit_end;
			}
			unit_override = basic_string_view<CharT>(unit_start, unit_end);
		}

		if (unit_end != end && *unit_end == '!') {
			hide_unit = true;
			++unit_end;
		}
		return unit_end;
	}

	template <typename FormatContext>
	auto format(const gse::internal::quantity<A, Dim, Tag, Unit>& q, FormatContext& ctx) const {
		auto it = ctx.out();

		auto format_default = [&] {
			it = value_fmt.format(gse::internal::value_in<Unit>(q), ctx);
			if (hide_unit) {
				return;
			}
			if constexpr (!same_as<Unit, gse::internal::no_default_unit>) {
				it = ranges::copy(
					string_view{ " " },
					it
				)
					.out;
				it = ranges::copy(
					string_view{ Unit::unit_name },
					it
				)
					.out;
			}
		};

		basic_string_view<CharT> selected = unit_override;
		if (unit_arg) {
			ctx.arg(*unit_arg).visit([&selected]<typename T>(const T& value) {
				if constexpr (same_as<T, basic_string_view<CharT>>) {
					selected = value;
				}
				else if constexpr (same_as<T, const CharT*>) {
					selected = value;
				}
			});
		}

		if (selected.empty()) {
			format_default();
			return it;
		}

		bool dispatched = false;
		if constexpr (gse::internal::has_unit_list<gse::internal::unit_family_tag_t<Tag>>) {
			dispatched = gse::internal::dispatch_named_unit(
				gse::internal::unit_list_t<gse::internal::unit_family_tag_t<Tag>>{},
				selected,
				[&](auto unit_const) {
					using U = remove_cvref_t<decltype(unit_const)>;
					it = value_fmt.format(gse::internal::value_in<U>(q), ctx);
					if (hide_unit) {
						return;
					}
					it = ranges::copy(
						string_view{ " " },
						it
					)
						.out;
					it = ranges::copy(
						string_view{ U::unit_name },
						it
					)
						.out;
				}
			);
		}

		if (!dispatched) {
			format_default();
		}

		return it;
	}
};

template <typename A, typename Dim, typename Tag, typename Unit>
struct std::atomic<gse::internal::quantity<A, Dim, Tag, Unit>> {
	using value_type = gse::internal::quantity<A, Dim, Tag, Unit>;
	using difference_type = value_type;

	static constexpr bool is_always_lock_free = ::std::atomic<A>::is_always_lock_free;

	constexpr atomic() noexcept = default;

	constexpr atomic(const value_type desired) noexcept
		: m_raw(desired.m_val) {
	}

	atomic(const atomic&) = delete;
	auto operator=(const atomic&) -> atomic& = delete;

	auto operator=(const value_type desired) noexcept -> value_type {
		store(desired);
		return desired;
	}

	operator value_type() const noexcept {
		return load();
	}

	[[nodiscard]] auto is_lock_free() const noexcept -> bool {
		return m_raw.is_lock_free();
	}

	auto store(const value_type desired, const memory_order order = memory_order_seq_cst) noexcept -> void {
		m_raw.store(desired.m_val, order);
	}

	[[nodiscard]] auto load(const memory_order order = memory_order_seq_cst) const noexcept -> value_type {
		return value_type::template from<Unit>(m_raw.load(order));
	}

	auto exchange(const value_type desired, const memory_order order = memory_order_seq_cst) noexcept -> value_type {
		return value_type::template from<Unit>(m_raw.exchange(desired.m_val, order));
	}

	auto compare_exchange_weak(value_type& expected, const value_type desired, const memory_order success, const memory_order failure) noexcept -> bool {
		A raw = expected.m_val;
		const bool exchanged = m_raw.compare_exchange_weak(raw, desired.m_val, success, failure);
		expected = value_type::template from<Unit>(raw);
		return exchanged;
	}

	auto compare_exchange_weak(value_type& expected, const value_type desired, const memory_order order = memory_order_seq_cst) noexcept -> bool {
		A raw = expected.m_val;
		const bool exchanged = m_raw.compare_exchange_weak(raw, desired.m_val, order);
		expected = value_type::template from<Unit>(raw);
		return exchanged;
	}

	auto compare_exchange_strong(value_type& expected, const value_type desired, const memory_order success, const memory_order failure) noexcept -> bool {
		A raw = expected.m_val;
		const bool exchanged = m_raw.compare_exchange_strong(raw, desired.m_val, success, failure);
		expected = value_type::template from<Unit>(raw);
		return exchanged;
	}

	auto compare_exchange_strong(value_type& expected, const value_type desired, const memory_order order = memory_order_seq_cst) noexcept -> bool {
		A raw = expected.m_val;
		const bool exchanged = m_raw.compare_exchange_strong(raw, desired.m_val, order);
		expected = value_type::template from<Unit>(raw);
		return exchanged;
	}

	auto fetch_add(const difference_type arg, const memory_order order = memory_order_seq_cst) noexcept -> value_type {
		return value_type::template from<Unit>(m_raw.fetch_add(arg.m_val, order));
	}

	auto fetch_sub(const difference_type arg, const memory_order order = memory_order_seq_cst) noexcept -> value_type {
		return value_type::template from<Unit>(m_raw.fetch_sub(arg.m_val, order));
	}

	auto operator+=(const difference_type arg) noexcept -> value_type {
		return value_type::template from<Unit>(m_raw.fetch_add(arg.m_val) + arg.m_val);
	}

	auto operator-=(const difference_type arg) noexcept -> value_type {
		return value_type::template from<Unit>(m_raw.fetch_sub(arg.m_val) - arg.m_val);
	}

	auto wait(const value_type old, const memory_order order = memory_order_seq_cst) const noexcept -> void {
		m_raw.wait(old.m_val, order);
	}

	auto notify_one() noexcept -> void {
		m_raw.notify_one();
	}

	auto notify_all() noexcept -> void {
		m_raw.notify_all();
	}

private:
	::std::atomic<A> m_raw;
};

export template <typename A, typename Dim, typename Tag, typename Unit>
struct gse::parser<gse::internal::quantity<A, Dim, Tag, Unit>> {
	static auto parse(std::string_view raw, internal::quantity<A, Dim, Tag, Unit>& out) -> bool {
		while (!raw.empty() && (raw.front() == ' ' || raw.front() == '\t')) {
			raw.remove_prefix(1);
		}

		const auto* first = raw.data();
		const auto* last = first + raw.size();

		A tmp{};
		const auto num_result = std::from_chars(first, last, tmp);
		if (num_result.ec != std::errc{}) {
			return false;
		}

		std::string_view suffix(num_result.ptr, last);
		while (!suffix.empty() && (suffix.front() == ' ' || suffix.front() == '\t')) {
			suffix.remove_prefix(1);
		}
		while (!suffix.empty() && (suffix.back() == ' ' || suffix.back() == '\t')) {
			suffix.remove_suffix(1);
		}

		if constexpr (internal::has_unit_list<internal::unit_family_tag_t<Tag>>) {
			if (suffix.empty()) {
				return false;
			}

			bool matched = false;
			internal::dispatch_named_unit(
				internal::unit_list_t<internal::unit_family_tag_t<Tag>>{},
				suffix,
				[&](const auto& u) {
					using U = std::remove_cvref_t<decltype(u)>;
					out = internal::quantity<A, Dim, Tag, Unit>::template from<U>(tmp);
					matched = true;
				}
			);
			return matched;
		}

		if (suffix.empty()) {
			out = internal::quantity<A, Dim, Tag, Unit>::template from<Unit>(tmp);
			return true;
		}

		return false;
	}
};

export template <typename A, typename Dim, typename Tag, typename Unit>
struct gse::scalar<gse::internal::quantity<A, Dim, Tag, Unit>> {
	using type = A;

	static auto get(const internal::quantity<A, Dim, Tag, Unit>& v) -> A {
		return internal::value_in<Unit>(v);
	}

	static auto from(A v) -> internal::quantity<A, Dim, Tag, Unit> {
		return internal::quantity<A, Dim, Tag, Unit>::template from<Unit>(v);
	}
};

export namespace gse::internal {
	template <typename Q>
	concept is_quantity = requires {
		typename std::remove_cvref_t<Q>::value_type;
		typename std::remove_cvref_t<Q>::dimension;
		typename std::remove_cvref_t<Q>::quantity_tag;
		typename std::remove_cvref_t<Q>::default_unit; };

	template <typename Q1, typename Q2>
	concept has_same_dimension_as = is_quantity<Q1> && is_quantity<Q2> &&
		has_same_dimensions<typename std::remove_cvref_t<Q1>::dimension, typename std::remove_cvref_t<Q2>::dimension>;

	template <typename T, is_dimension Dim>
	using generic_quantity = quantity<T, Dim, generic_quantity_tag, no_default_unit>;

	template <typename Tag>
	requires(has_quantity_spec(^^Tag))
	struct quantity_traits<Tag> {
		template <typename T, typename U = typename[:resolve_default_unit(^^Tag):]>
		using type = quantity<T, typename[:resolve_dim_info(^^Tag):], Tag, U>;
	};

	template <bool IsGeneric, typename Tag, typename ValueType, typename Dim>
	struct lazy_quantity_for_tag {
		using type = quantity_for_tag_t<Tag, ValueType>;
	};

	template <typename Tag, typename ValueType, typename Dim>
	struct lazy_quantity_for_tag<true, Tag, ValueType, Dim> {
		using type = generic_quantity<ValueType, Dim>;
	};

	template <is_quantity Q1, is_quantity Q2>
	using addition_result_t = lazy_quantity_for_tag<
		is_generic_tag_v<addition_result_tag_t<typename Q1::quantity_tag, typename Q2::quantity_tag>>,
		addition_result_tag_t<typename Q1::quantity_tag, typename Q2::quantity_tag>,
		std::common_type_t<typename Q1::value_type, typename Q2::value_type>,
		typename Q1::dimension
	>::type;

	template <is_quantity Q1, is_quantity Q2>
	using subtraction_result_t = lazy_quantity_for_tag<
		is_generic_tag_v<subtraction_result_tag_t<typename Q1::quantity_tag, typename Q2::quantity_tag>>,
		subtraction_result_tag_t<typename Q1::quantity_tag, typename Q2::quantity_tag>,
		std::common_type_t<typename Q1::value_type, typename Q2::value_type>,
		typename Q1::dimension
	>::type;

	template <typename T1, typename T2>
	consteval auto common_quantity_fn() {
		if constexpr (is_quantity<T1> && is_quantity<T2>) {
			if constexpr (std::is_same_v<typename T1::quantity_tag, generic_quantity_tag>) {
				return std::type_identity<T2>{};
			}
			else {
				return std::type_identity<T1>{};
			}
		}
		else {
			return std::type_identity<std::common_type_t<T1, T2>>{};
		}
	}

	template <typename T1, typename T2>
	using common_quantity_t = decltype(common_quantity_fn<T1, T2>())::type;

	template <typename Q>
	using quantity_base_unit_t = typename tag_canonical_unit<typename Q::quantity_tag>::type;
}

export namespace gse::internal {
	template <is_quantity Q1, is_quantity Q2>
	requires has_same_dimension_as<Q1, Q2>
	constexpr auto operator+(
		const Q1& lhs,
		const Q2& rhs
	) -> addition_result_t<Q1, Q2>;

	template <is_quantity Q1, is_quantity Q2>
	requires has_same_dimension_as<Q1, Q2>
	constexpr auto operator-(
		const Q1& lhs,
		const Q2& rhs
	) -> subtraction_result_t<Q1, Q2>;

	template <is_quantity Q1, is_quantity Q2>
	constexpr auto operator*(
		const Q1& lhs,
		const Q2& rhs
	);

	template <is_quantity Q, is_arithmetic S>
	constexpr auto operator*(
		const Q& lhs,
		const S& rhs
	) -> Q;

	template <is_arithmetic S, is_quantity Q>
	constexpr auto operator*(
		const S& lhs,
		const Q& rhs
	) -> Q;

	template <is_quantity Q1, is_quantity Q2>
	requires has_same_dimension_as<Q1, Q2>
	constexpr auto operator/(
		const Q1& lhs,
		const Q2& rhs
	) -> Q1::value_type;

	template <is_quantity Q1, is_quantity Q2>
	constexpr auto operator/(
		const Q1& lhs,
		const Q2& rhs
	);

	template <is_quantity Q, is_arithmetic S>
	constexpr auto operator/(
		const Q& lhs,
		const S& rhs
	) -> Q;

	template <is_arithmetic S, is_quantity Q>
	constexpr auto operator/(
		const S& lhs,
		const Q& rhs
	);

	template <is_quantity Q1, is_quantity Q2>
	requires has_same_dimension_as<Q1, Q2>
	constexpr auto operator+=(
		Q1& lhs,
		const Q2& rhs
	) -> Q1&;

	template <is_quantity Q1, is_quantity Q2>
	requires has_same_dimension_as<Q1, Q2>
	constexpr auto operator-=(
		Q1& lhs,
		const Q2& rhs
	) -> Q1&;

	template <is_quantity Q, is_arithmetic S>
	constexpr auto operator*=(
		Q& lhs,
		const S& rhs
	) -> Q&;

	template <is_quantity Q, is_arithmetic S>
	constexpr auto operator/=(
		Q& lhs,
		const S& rhs
	) -> Q&;

	template <is_quantity Q>
	constexpr auto operator-(
		const Q& v
	) -> Q;

	template <is_quantity Q1, is_quantity Q2>
	requires(!has_same_dimension_as<Q1, Q2>)
	constexpr auto operator+(const Q1& lhs, const Q2&) -> Q1 {
		dimension_mismatch_diagnostic<typename Q1::dimension, typename Q2::dimension>{};
		return lhs;
	}

	template <is_quantity Q1, is_quantity Q2>
	requires(!has_same_dimension_as<Q1, Q2>)
	constexpr auto operator-(const Q1& lhs, const Q2&) -> Q1 {
		dimension_mismatch_diagnostic<typename Q1::dimension, typename Q2::dimension>{};
		return lhs;
	}

	template <is_quantity Q1, is_quantity Q2>
	requires(!has_same_dimension_as<Q1, Q2>)
	constexpr auto operator+=(Q1& lhs, const Q2&) -> Q1& {
		dimension_mismatch_diagnostic<typename Q1::dimension, typename Q2::dimension>{};
		return lhs;
	}

	template <is_quantity Q1, is_quantity Q2>
	requires(!has_same_dimension_as<Q1, Q2>)
	constexpr auto operator-=(Q1& lhs, const Q2&) -> Q1& {
		dimension_mismatch_diagnostic<typename Q1::dimension, typename Q2::dimension>{};
		return lhs;
	}
}

template <gse::internal::is_quantity Q1, gse::internal::is_quantity Q2>
requires gse::internal::has_same_dimension_as<Q1, Q2>
constexpr auto gse::internal::operator+(const Q1& lhs, const Q2& rhs) -> addition_result_t<Q1, Q2> {
	using result_type = addition_result_t<Q1, Q2>;
	return result_type::template from<typename result_type::default_unit>(
		value_in<typename result_type::default_unit>(lhs) + value_in<typename result_type::default_unit>(rhs)
	);
}

template <gse::internal::is_quantity Q1, gse::internal::is_quantity Q2>
requires gse::internal::has_same_dimension_as<Q1, Q2>
constexpr auto gse::internal::operator-(const Q1& lhs, const Q2& rhs) -> subtraction_result_t<Q1, Q2> {
	using result_type = subtraction_result_t<Q1, Q2>;
	return result_type::template from<typename result_type::default_unit>(
		value_in<typename result_type::default_unit>(lhs) - value_in<typename result_type::default_unit>(rhs)
	);
}

template <gse::internal::is_quantity Q1, gse::internal::is_quantity Q2>
constexpr auto gse::internal::operator*(const Q1& lhs, const Q2& rhs) {
	using result_v = std::common_type_t<typename Q1::value_type, typename Q2::value_type>;
	using result_d = decltype(typename Q1::dimension() * typename Q2::dimension());
	const auto product = value_in<quantity_base_unit_t<Q1>>(lhs) * value_in<quantity_base_unit_t<Q2>>(rhs);
	if constexpr (std::same_as<result_d, dimensionless>) {
		return product;
	}
	else if constexpr (dimension_to_tag<result_d>::found) {
		using found_tag = typename dimension_to_tag<result_d>::tag;
		using result_t = typename quantity_traits<found_tag>::template type<result_v>;
		return result_t::template from<quantity_base_unit_t<result_t>>(product);
	}
	else {
		return generic_quantity<result_v, result_d>::template from<no_default_unit>(product);
	}
}

template <gse::internal::is_quantity Q, gse::internal::is_arithmetic S>
constexpr auto gse::internal::operator*(const Q& lhs, const S& rhs) -> Q {
	return Q::template from<typename Q::default_unit>(value_in<typename Q::default_unit>(lhs) * static_cast<typename Q::value_type>(rhs));
}

template <gse::internal::is_arithmetic S, gse::internal::is_quantity Q>
constexpr auto gse::internal::operator*(const S& lhs, const Q& rhs) -> Q {
	return Q::template from<typename Q::default_unit>(static_cast<typename Q::value_type>(lhs) * value_in<typename Q::default_unit>(rhs));
}

template <gse::internal::is_quantity Q1, gse::internal::is_quantity Q2>
requires gse::internal::has_same_dimension_as<Q1, Q2>
constexpr auto gse::internal::operator/(const Q1& lhs, const Q2& rhs) -> Q1::value_type {
	return value_in<quantity_base_unit_t<Q1>>(lhs) / value_in<quantity_base_unit_t<Q2>>(rhs);
}

template <gse::internal::is_quantity Q1, gse::internal::is_quantity Q2>
constexpr auto gse::internal::operator/(const Q1& lhs, const Q2& rhs) {
	using result_v = std::common_type_t<typename Q1::value_type, typename Q2::value_type>;
	using result_d = decltype(typename Q1::dimension() / typename Q2::dimension());
	const auto quotient = value_in<quantity_base_unit_t<Q1>>(lhs) / value_in<quantity_base_unit_t<Q2>>(rhs);
	if constexpr (dimension_to_tag<result_d>::found) {
		using found_tag = typename dimension_to_tag<result_d>::tag;
		using result_t = typename quantity_traits<found_tag>::template type<result_v>;
		return result_t::template from<quantity_base_unit_t<result_t>>(quotient);
	}
	else {
		return generic_quantity<result_v, result_d>::template from<no_default_unit>(quotient);
	}
}

template <gse::internal::is_quantity Q, gse::internal::is_arithmetic S>
constexpr auto gse::internal::operator/(const Q& lhs, const S& rhs) -> Q {
	return Q::template from<typename Q::default_unit>(value_in<typename Q::default_unit>(lhs) / static_cast<typename Q::value_type>(rhs));
}

template <gse::internal::is_arithmetic S, gse::internal::is_quantity Q>
constexpr auto gse::internal::operator/(const S& lhs, const Q& rhs) {
	using result_v = Q::value_type;
	using result_d = decltype(dimensionless{} / typename Q::dimension());
	const auto quotient = static_cast<result_v>(lhs) / value_in<quantity_base_unit_t<Q>>(rhs);
	if constexpr (dimension_to_tag<result_d>::found) {
		using found_tag = typename dimension_to_tag<result_d>::tag;
		using result_t = typename quantity_traits<found_tag>::template type<result_v>;
		return result_t::template from<quantity_base_unit_t<result_t>>(quotient);
	}
	else {
		return generic_quantity<result_v, result_d>::template from<no_default_unit>(quotient);
	}
}

template <gse::internal::is_quantity Q1, gse::internal::is_quantity Q2>
requires gse::internal::has_same_dimension_as<Q1, Q2>
constexpr auto gse::internal::operator+=(Q1& lhs, const Q2& rhs) -> Q1& {
	lhs = Q1(lhs + rhs);
	return lhs;
}

template <gse::internal::is_quantity Q1, gse::internal::is_quantity Q2>
requires gse::internal::has_same_dimension_as<Q1, Q2>
constexpr auto gse::internal::operator-=(Q1& lhs, const Q2& rhs) -> Q1& {
	lhs = Q1(lhs - rhs);
	return lhs;
}

template <gse::internal::is_quantity Q, gse::internal::is_arithmetic S>
constexpr auto gse::internal::operator*=(Q& lhs, const S& rhs) -> Q& {
	lhs.template set<typename Q::default_unit>(value_in<typename Q::default_unit>(lhs) * rhs);
	return lhs;
}

template <gse::internal::is_quantity Q, gse::internal::is_arithmetic S>
constexpr auto gse::internal::operator/=(Q& lhs, const S& rhs) -> Q& {
	lhs.template set<typename Q::default_unit>(value_in<typename Q::default_unit>(lhs) / rhs);
	return lhs;
}

template <gse::internal::is_quantity Q>
constexpr auto gse::internal::operator-(const Q& v) -> Q {
	return Q::template from<typename Q::default_unit>(-value_in<typename Q::default_unit>(v));
}

export namespace gse {
	template <typename ToQuantity, typename FromQuantity>
	requires internal::has_same_dimension_as<ToQuantity, FromQuantity>
	constexpr auto quantity_cast(
		const FromQuantity& q
	) -> ToQuantity;

	template <internal::is_quantity Q1, internal::is_quantity Q2>
	requires internal::has_same_dimension_as<Q1, Q2>
	constexpr auto fmod(
		const Q1& a,
		const Q2& b
	) -> Q1 pre(internal::value_in<typename Q1::default_unit>(b) != 0);
}

template <typename ToQuantity, typename FromQuantity>
requires gse::internal::has_same_dimension_as<ToQuantity, FromQuantity>
constexpr auto gse::quantity_cast(const FromQuantity& q) -> ToQuantity {
	using to_unit = ToQuantity::default_unit;
	using to_val = ToQuantity::value_type;

	const auto value_in_to_unit = internal::value_in<to_unit>(q);

	if constexpr (std::is_integral_v<to_val>) {
		return ToQuantity::template from<to_unit>(static_cast<to_val>(internal::cexpr_llround(static_cast<long double>(value_in_to_unit))));
	}
	else {
		return ToQuantity::template from<to_unit>(static_cast<to_val>(value_in_to_unit));
	}
}

template <gse::internal::is_quantity Q1, gse::internal::is_quantity Q2>
requires gse::internal::has_same_dimension_as<Q1, Q2>
constexpr auto gse::fmod(const Q1& a, const Q2& b) -> Q1 {
	return Q1::template from<typename Q1::default_unit>(
		std::fmod(
			internal::value_in<typename Q1::default_unit>(a),
			internal::value_in<typename Q1::default_unit>(b)
		)
	);
}

export namespace gse {
	template <internal::is_quantity Q>
	constexpr auto abs(const Q& q) -> Q {
		return Q::template from<typename Q::default_unit>(std::abs(internal::value_in<typename Q::default_unit>(q)));
	}

	template <internal::is_quantity Q>
	constexpr auto isfinite(const Q& q) -> bool {
		return std::isfinite(internal::value_in<typename Q::default_unit>(q));
	}

	template <internal::is_quantity Q>
	constexpr auto isnan(const Q& q) -> bool {
		return std::isnan(internal::value_in<typename Q::default_unit>(q));
	}

	template <internal::is_quantity Q1, internal::is_quantity Q2>
	requires internal::has_same_dimension_as<Q1, Q2>
	auto hypot(const Q1& a, const Q2& b) -> Q1 {
		const auto av = internal::value_in<typename Q1::default_unit>(a);
		const auto bv = internal::value_in<typename Q1::default_unit>(b);
		return Q1::template from<typename Q1::default_unit>(std::sqrt(av * av + bv * bv));
	}

	template <internal::is_quantity Q>
	constexpr auto sqrt(const Q& q) pre(internal::value_in<internal::quantity_base_unit_t<Q>>(q) >= 0) {
		using result_d = decltype(internal::dim_sqrt(typename Q::dimension()));
		return internal::generic_quantity<typename Q::value_type, result_d>::template from<internal::no_default_unit>(std::sqrt(internal::value_in<internal::quantity_base_unit_t<Q>>(q)));
	}

	template <internal::is_quantity Q>
	constexpr auto cbrt(const Q& q) {
		using result_d = decltype(internal::dim_cbrt(typename Q::dimension()));
		return internal::generic_quantity<typename Q::value_type, result_d>::template from<internal::no_default_unit>(std::cbrt(internal::value_in<internal::quantity_base_unit_t<Q>>(q)));
	}

	template <internal::is_quantity Q>
	constexpr auto floor(const Q& q) -> Q {
		return Q::template from<typename Q::default_unit>(std::floor(internal::value_in<typename Q::default_unit>(q)));
	}
}