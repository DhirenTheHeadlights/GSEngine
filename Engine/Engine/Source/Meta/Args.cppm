export module gse.meta:args;

import std;

import :annotations;
import :enums;
import :fields;
import :parse;
import :settings_anno;

export namespace gse {
	template <typename Config>
	struct parsed_args {
		Config config;
		std::vector<std::string> passed;
	};

	template <typename Config>
	auto parse_args(
		int argc,
		char** argv
	) -> parsed_args<Config>;

	template <typename Config>
	auto parse_args(
		std::span<const std::string> words
	) -> parsed_args<Config>;

	template <typename Config>
	auto write_args(
		const Config& value
	) -> std::vector<std::string>;
}

namespace gse {
	auto expand_arg_files(
		std::span<const std::string> words
	) -> std::vector<std::string>;

	template <typename T>
	concept arg_value_parseable = requires(std::string_view raw, T v) {
		{ parser<T>::parse(raw, v) } -> std::same_as<bool>; };

	template <typename F>
	constexpr bool arg_is_flag = std::same_as<F, bool>;

	template <typename F>
	constexpr bool arg_is_valued = !arg_is_flag<F> && arg_value_parseable<F>;

	template <typename F>
	constexpr bool arg_is_group = !arg_is_flag<F> && !arg_value_parseable<F> && std::is_class_v<F> && std::is_aggregate_v<F>;

	enum class arg_match : std::uint8_t {
		none,
		consumed,
		bad_value,
	};

	struct arg_flag_info {
		std::string flag;
		std::string value_hint;
	};

	auto build_arg_flag(
		std::string_view prefix,
		std::string_view name
	) -> std::string;

	template <typename F>
	consteval auto arg_value_hint() -> std::string_view;

	template <typename Config>
	auto collect_arg_flags(
		std::string_view prefix,
		std::vector<arg_flag_info>& out
	) -> void;

	auto arg_edit_distance(
		std::string_view a,
		std::string_view b
	) -> std::size_t;

	auto print_arg_usage(
		std::span<const arg_flag_info> flags
	) -> void;

	[[noreturn]] auto fail_unrecognized_arg(
		std::string_view arg,
		std::span<const arg_flag_info> flags
	) -> void;

	template <std::meta::info Member, typename T>
	auto apply_arg_clamps(
		T& value
	) -> void;

	template <typename Config>
	auto try_match_arg(
		Config& cfg,
		std::string_view prefix,
		int argc,
		char** argv,
		int& i
	) -> arg_match;

	template <typename Config>
	auto append_arg_words(
		const Config& value,
		const Config& defaults,
		std::string_view prefix,
		std::vector<std::string>& out
	) -> void;
}

auto gse::build_arg_flag(const std::string_view prefix, const std::string_view name) -> std::string {
	std::string result;
	result.reserve(prefix.size() + 1 + name.size());
	if (!prefix.empty()) {
		result.append(prefix);
		result.push_back('-');
	}
	for (const char c : name) {
		result.push_back(c == '_' ? '-' : c);
	}
	return result;
}

template <typename F>
consteval auto gse::arg_value_hint() -> std::string_view {
	if constexpr (std::same_as<F, bool>) {
		return "[true|false]";
	}
	else if constexpr (std::is_enum_v<F>) {
		return "<name>";
	}
	else if constexpr (std::is_floating_point_v<F>) {
		return "<number>";
	}
	else if constexpr (std::is_integral_v<F>) {
		return "<int>";
	}
	else if constexpr (std::same_as<F, std::vector<std::string>>) {
		return "<text>  (repeatable)";
	}
	else {
		return "<text>";
	}
}

template <typename Config>
auto gse::collect_arg_flags(const std::string_view prefix, std::vector<arg_flag_info>& out) -> void {
	template for (constexpr auto m : std::define_static_array(std::meta::nonstatic_data_members_of(^^Config, std::meta::access_context::unchecked()))) {
		using F = [:std::meta::type_of(m):];
		const std::string flag = build_arg_flag(prefix, std::meta::identifier_of(m));

		if constexpr (arg_is_flag<F>) {
			out.push_back({ .flag = "--" + flag, .value_hint = std::string(arg_value_hint<F>()) });
			out.push_back({ .flag = "--no-" + flag, .value_hint = {} });
		}
		if constexpr (arg_is_valued<F>) {
			out.push_back({ .flag = "--" + flag, .value_hint = std::string(arg_value_hint<F>()) });
		}
		if constexpr (arg_is_group<F>) {
			collect_arg_flags<F>(flag, out);
		}
	}
}

auto gse::arg_edit_distance(const std::string_view a, const std::string_view b) -> std::size_t {
	std::vector<std::size_t> previous(b.size() + 1);
	std::vector<std::size_t> current(b.size() + 1);
	std::ranges::iota(previous, std::size_t{ 0 });

	for (std::size_t i = 0; i < a.size(); ++i) {
		current[0] = i + 1;
		for (std::size_t j = 0; j < b.size(); ++j) {
			const std::size_t substitution = previous[j] + (a[i] == b[j] ? 0 : 1);
			current[j + 1] = std::min({ current[j] + 1, previous[j + 1] + 1, substitution });
		}
		previous.swap(current);
	}
	return previous[b.size()];
}

auto gse::print_arg_usage(const std::span<const arg_flag_info> flags) -> void {
	std::println("options:");
	for (const auto& info : flags) {
		if (info.value_hint.empty()) {
			std::println("  {}", info.flag);
		}
		else {
			std::println("  {} {}", info.flag, info.value_hint);
		}
	}
}

auto gse::fail_unrecognized_arg(const std::string_view arg, const std::span<const arg_flag_info> flags) -> void {
	std::println(std::cerr, "error: unrecognized command-line argument '{}'", arg);

	constexpr std::size_t max_distance = 3;
	constexpr std::size_t max_suggestions = 5;

	std::vector<std::pair<std::size_t, std::string_view>> scored;
	for (const auto& info : flags) {
		if (const std::size_t distance = arg_edit_distance(arg, info.flag); distance <= max_distance) {
			scored.emplace_back(distance, info.flag);
		}
	}
	std::ranges::sort(scored);
	if (scored.size() > max_suggestions) {
		scored.resize(max_suggestions);
	}

	std::vector<std::string_view> near;
	for (const auto& candidate : std::views::values(scored)) {
		near.push_back(candidate);
	}
	if (!near.empty()) {
		std::println(std::cerr, "did you mean:");
		for (const auto candidate : near) {
			std::println(std::cerr, "  {}", candidate);
		}
	}
	else {
		print_arg_usage(flags);
	}
	std::exit(2);
}

template <std::meta::info Member, typename T>
auto gse::apply_arg_clamps(T& value) -> void {
	{
		constexpr auto ann = meta::find_class_template_annotation(Member, ^^at_least);
		if constexpr (ann != std::meta::info{}) {
			constexpr auto lo = [:ann:] ::value;
			if (value < lo) {
				value = lo;
			}
		}
	}
	{
		constexpr auto ann = meta::find_class_template_annotation(Member, ^^at_most);
		if constexpr (ann != std::meta::info{}) {
			constexpr auto hi = [:ann:] ::value;
			if (value > hi) {
				value = hi;
			}
		}
	}
	{
		constexpr auto ann = meta::find_class_template_annotation(Member, ^^within);
		if constexpr (ann != std::meta::info{}) {
			constexpr auto lo = [:ann:] ::min;
			constexpr auto hi = [:ann:] ::max;
			if (value < lo) {
				value = lo;
			}
			if (value > hi) {
				value = hi;
			}
		}
	}
}

template <typename Config>
auto gse::try_match_arg(Config& cfg, const std::string_view prefix, const int argc, char** argv, int& i) -> arg_match {
	const std::string_view arg(argv[i]);
	arg_match outcome = arg_match::none;
	template for (constexpr auto m : std::define_static_array(std::meta::nonstatic_data_members_of(^^Config, std::meta::access_context::unchecked()))) {
		if (outcome == arg_match::none) {
			using F = [:std::meta::type_of(m):];
			const std::string flag = build_arg_flag(prefix, std::meta::identifier_of(m));
			const std::string positive = "--" + flag;

			if constexpr (arg_is_flag<F>) {
				const std::string negative = "--no-" + flag;
				if (arg == positive) {
					bool value = true;
					if (i + 1 < argc && parser<bool>::parse(argv[i + 1], value)) {
						i += 2;
					}
					else {
						value = true;
						++i;
					}
					cfg.[:m:] = value;
					outcome = arg_match::consumed;
				}
				else if (arg == negative) {
					cfg.[:m:] = false;
					++i;
					outcome = arg_match::consumed;
				}
			}
			if constexpr (arg_is_valued<F>) {
				if (arg == positive) {
					if (i + 1 >= argc) {
						std::println(std::cerr, "error: {} expects a value {}", positive, arg_value_hint<F>());
						outcome = arg_match::bad_value;
					}
					else if (F tmp = cfg.[:m:]; parse(argv[i + 1], tmp)) {
						apply_arg_clamps<m>(tmp);
						cfg.[:m:] = tmp;
						i += 2;
						outcome = arg_match::consumed;
					}
					else {
						std::println(
							std::cerr,
							"error: {} could not parse '{}'; expected {}",
							positive,
							argv[i + 1],
							arg_value_hint<F>()
						);
						if constexpr (std::is_enum_v<F>) {
							std::println(std::cerr, "valid names:");
							for (const auto value : enum_values<F>()) {
								std::println(std::cerr, "  {}", enum_to_string(value));
							}
						}
						outcome = arg_match::bad_value;
					}
				}
			}
			if constexpr (arg_is_group<F>) {
				outcome = try_match_arg(cfg.[:m:], flag, argc, argv, i);
			}
		}
	}
	return outcome;
}

auto gse::expand_arg_files(const std::span<const std::string> words) -> std::vector<std::string> {
	std::vector<std::string> out;
	for (const std::string& word : words) {
		if (!word.starts_with('@')) {
			out.push_back(word);
			continue;
		}
		const std::filesystem::path path(word.substr(1));
		std::ifstream file(path);
		if (!file) {
			std::println(std::cerr, "error: cannot read argument file '{}'", path.generic_display_string());
			std::exit(2);
		}
		std::vector<std::string> nested;
		for (std::string line; std::getline(file, line);) {
			std::istringstream tokens(line);
			for (std::string token; tokens >> token;) {
				if (token.starts_with('#')) {
					break;
				}
				nested.push_back(std::move(token));
			}
		}
		std::ranges::move(expand_arg_files(nested), std::back_inserter(out));
	}
	return out;
}

template <typename Config>
auto gse::parse_args(const int argc, char** argv) -> parsed_args<Config> {
	const std::vector<std::string> words(argv + std::min(argc, 1), argv + argc);
	return parse_args<Config>(words);
}

template <typename Config>
auto gse::parse_args(const std::span<const std::string> words) -> parsed_args<Config> {
	std::vector<std::string> expanded = expand_arg_files(words);
	std::vector<char*> pointers{ nullptr };
	for (std::string& word : expanded) {
		pointers.push_back(word.data());
	}
	const int argc = static_cast<int>(pointers.size());
	char** argv = pointers.data();

	std::vector<arg_flag_info> flags;
	collect_arg_flags<Config>({}, flags);

	parsed_args<Config> result{};
	int i = 1;
	while (i < argc) {
		const std::string_view arg(argv[i]);
		if (arg == "--help" || arg == "-h") {
			print_arg_usage(flags);
			std::exit(0);
		}
		switch (try_match_arg(result.config, {}, argc, argv, i)) {
			case arg_match::consumed:
				result.passed.emplace_back(arg);
				break;
			case arg_match::bad_value:
				std::exit(2);
			case arg_match::none:
				fail_unrecognized_arg(arg, flags);
		}
	}
	return result;
}

template <typename Config>
auto gse::append_arg_words(const Config& value, const Config& defaults, const std::string_view prefix, std::vector<std::string>& out) -> void {
	template for (constexpr auto m : std::define_static_array(std::meta::nonstatic_data_members_of(^^Config, std::meta::access_context::unchecked()))) {
		using F = [:std::meta::type_of(m):];
		const std::string flag = build_arg_flag(prefix, std::meta::identifier_of(m));

		if constexpr (arg_is_flag<F>) {
			if (value.[:m:] != defaults.[:m:]) {
				out.push_back((value.[:m:] ? "--" : "--no-") + flag);
			}
		}
		if constexpr (arg_is_valued<F>) {
			if constexpr (meta::is_list_field<F>) {
				for (const auto& element : value.[:m:]) {
					out.push_back("--" + flag);
					out.push_back(meta::write_field(element));
				}
			}
			else if (!(value.[:m:] == defaults.[:m:])) {
				out.push_back("--" + flag);
				out.push_back(meta::write_field(value.[:m:]));
			}
		}
		if constexpr (arg_is_group<F>) {
			append_arg_words(value.[:m:], defaults.[:m:], flag, out);
		}
	}
}

template <typename Config>
auto gse::write_args(const Config& value) -> std::vector<std::string> {
	std::vector<std::string> words;
	append_arg_words(value, Config{}, {}, words);
	return words;
}