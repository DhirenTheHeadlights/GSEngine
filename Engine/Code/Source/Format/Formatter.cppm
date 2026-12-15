export module gse.format:formatter;

import std;
import gse.syntax;

export namespace gse::format {
	struct options {
		int indent_width = 4;
		bool indent_with_spaces = false;
		int column_limit = 100;
	};

	struct line_edit {
		std::uint32_t line = 0;
		std::string expected;
		std::string replacement;
	};

	auto compute(
		std::span<const std::string> lines,
		const options& opts
	) -> std::vector<line_edit>;

	auto apply(
		std::vector<std::string>& lines,
		std::span<const line_edit> edits
	) -> std::size_t;

	struct block_edit {
		std::uint32_t first_line = 0;
		std::uint32_t last_line = 0;
		std::vector<std::string> replacement;
	};

	auto compute_imports(
		std::span<const std::string> lines
	) -> std::optional<block_edit>;

	auto apply_block(
		std::vector<std::string>& lines,
		const block_edit& edit
	) -> bool;

	auto compute_annotations(
		std::span<const std::string> lines,
		const options& opts
	) -> std::vector<block_edit>;

	auto compute_initializers(
		std::span<const std::string> lines,
		const options& opts
	) -> std::vector<block_edit>;

	auto compute_signatures(
		std::span<const std::string> lines,
		const options& opts
	) -> std::vector<block_edit>;

	auto compute_member_initializers(
		std::span<const std::string> lines,
		const options& opts
	) -> std::vector<block_edit>;

	auto compute_calls(
		std::span<const std::string> lines,
		const options& opts
	) -> std::vector<block_edit>;

	auto compute_templates(
		std::span<const std::string> lines,
		const options& opts
	) -> std::vector<block_edit>;

	auto compute_angle_lists(
		std::span<const std::string> lines,
		const options& opts
	) -> std::vector<block_edit>;

	auto compute_case_bodies(
		std::span<const std::string> lines,
		const options& opts
	) -> std::vector<block_edit>;

	auto compute_else_breaks(
		std::span<const std::string> lines,
		const options& opts
	) -> std::vector<block_edit>;

	auto compute_statement_breaks(
		std::span<const std::string> lines,
		const options& opts
	) -> std::vector<block_edit>;

	auto compute_control_headers(
		std::span<const std::string> lines,
		const options& opts
	) -> std::vector<block_edit>;

	auto compute_ternaries(
		std::span<const std::string> lines,
		const options& opts
	) -> std::vector<block_edit>;

	auto compute_chains(
		std::span<const std::string> lines,
		const options& opts
	) -> std::vector<block_edit>;

	auto compute_enum_bodies(
		std::span<const std::string> lines,
		const options& opts
	) -> std::vector<block_edit>;

	auto compute_multi_declarators(
		std::span<const std::string> lines,
		const options& opts
	) -> std::vector<block_edit>;

	auto compute_declarators(
		std::span<const std::string> lines,
		const options& opts
	) -> std::vector<block_edit>;

	auto compute_spacing(
		std::span<const std::string> lines,
		const options& opts
	) -> std::vector<block_edit>;

	auto compute_body_braces(
		std::span<const std::string> lines,
		const options& opts
	) -> std::vector<block_edit>;

	auto compute_class_heads(
		std::span<const std::string> lines,
		const options& opts
	) -> std::vector<block_edit>;

	auto compute_blank_lines(
		std::span<const std::string> lines,
		const options& opts
	) -> std::vector<block_edit>;

	auto compute_file_hygiene(
		std::span<const std::string> lines,
		const options& opts
	) -> std::vector<block_edit>;

	struct format_result {
		std::vector<block_edit> blocks;
		std::vector<line_edit> edits;
		std::size_t reindented = 0;
	};

	auto format_lines(
		std::vector<std::string>& lines,
		const options& opts
	) -> format_result;
}

namespace gse::format {
	enum class directive_kind {
		none,
		conditional_begin,
		conditional_alternative,
		conditional_else,
		conditional_end,
	};

	struct bracket {
		char kind = '{';
		int open_indent = 0;
		int content_indent = 0;
		bool switch_body = false;
		std::uint32_t open_line = 0;
		int angle_level = 0;
	};

	struct pending_ternary {
		std::size_t depth = 0;
		int indent = 0;
	};

	struct formatter_state {
		std::vector<bracket> stack;
		int paren_depth = 0;
		bool switch_pending = false;
		int switch_paren_base = 0;
		char last_code = ';';
		bool continuation = false;
		int statement_indent = 0;
		int angle_depth = 0;
		std::vector<pending_ternary> ternaries;
	};

	struct conditional_state {
		formatter_state entry;
		std::optional<formatter_state> completed_branch;
		bool has_else = false;
	};

	auto is_opener(char c) -> bool;
	auto is_closer(char c) -> bool;
	auto matching_opener(char c) -> char;
	auto starts_statement(char c) -> bool;
	auto ends_statement(char c) -> bool;
	auto clears_continuation(char c) -> bool;
	auto punct_starts_statement(
		std::string_view text,
		char last_code
	) -> bool;
	auto directive_of(std::string_view text) -> directive_kind;
	auto continues_directive(std::string_view text) -> bool;
	auto structurally_equivalent(
		const formatter_state& left,
		const formatter_state& right
	) -> bool;
	auto merge_branch(
		conditional_state& conditional,
		const formatter_state& branch
	) -> bool;
	auto has_matching_angle(
		std::span<const syntax::token> tokens,
		std::size_t token_index
	) -> bool;
	auto is_comment(syntax::token_type type) -> bool;
	auto is_label_keyword(std::string_view w) -> bool;
	auto leading_whitespace(std::string_view s) -> std::string_view;
	auto indent_of(std::string_view ws, int width) -> int;
	auto display_width(
		std::string_view s,
		int tab,
		int start = 0
	) -> int;
	auto make_indent(
		int level,
		int width,
		const options& opts
	) -> std::string;
	auto leading_closer_count(
		std::span<const syntax::token> line_tokens
	) -> int;
	auto is_access_specifier(
		std::span<const syntax::token> line_tokens
	) -> bool;

	struct import_line {
		std::string text;
		std::string name;
		bool partition = false;
	};

	auto trimmed(std::string_view s) -> std::string_view;

	auto parse_import(
		std::string_view s
	) -> std::optional<import_line>;

	struct source_position {
		std::uint32_t line = 0;
		std::uint32_t column = 0;
	};

	struct literal_list {
		source_position open_end;
		source_position close;
		std::vector<std::string_view> literals;
	};

	struct annotation_item {
		source_position start;
		source_position end;
		std::vector<literal_list> lists;
	};

	struct annotation_block {
		std::uint32_t first_line = 0;
		std::uint32_t last_line = 0;
		std::vector<annotation_item> items;
	};

	auto opens_template(
		std::span<const syntax::token> tokens,
		std::size_t token_index
	) -> bool;

	auto parse_annotation(
		std::span<const syntax::token> tokens,
		std::size_t open_index
	) -> std::optional<annotation_block>;

	auto render_annotation(
		std::span<const std::string> lines,
		const annotation_block& block,
		const options& opts
	) -> std::vector<std::string>;

	struct line_writer {
		std::span<const std::string> lines;
		bool keep_blank = false;
		std::vector<std::string> out;
		std::string current;

		auto trim_end() -> void;
		auto flush() -> void;

		auto copy(
			source_position from,
			source_position to
		) -> void;
	};

	struct designated_list;

	struct designated_item {
		source_position start;
		source_position end;
		std::vector<designated_list> children;
	};

	struct designated_list {
		source_position open;
		source_position close;
		std::vector<designated_item> items;
	};

	auto advance_char(
		std::span<const syntax::token> tokens,
		std::size_t& token_index,
		std::size_t& char_index
	) -> void;

	auto parse_designated(
		std::span<const syntax::token> tokens,
		std::size_t& token_index,
		std::size_t& char_index
	) -> std::optional<designated_list>;

	auto visual_width(
		std::string_view s,
		int width
	) -> int;

	auto suffix_width(
		std::span<const std::string> lines,
		source_position close,
		source_position limit
	) -> int;

	auto flat_designated(
		std::span<const std::string> lines,
		const designated_list& list
	) -> std::optional<std::string>;

	auto write_designated(
		line_writer& writer,
		const designated_list& list,
		int suffix,
		const options& opts
	) -> void;

	struct code_unit {
		std::size_t token = 0;
		char c = '\0';
		source_position start;
		source_position end;
	};

	enum class scope_kind {
		space,
		record,
		other,
	};

	struct parameter_range {
		std::size_t first = 0;
		std::size_t last = 0;
	};

	auto flatten_units(
		std::span<const syntax::token> tokens
	) -> std::vector<code_unit>;

	auto word_of(
		std::span<const syntax::token> tokens,
		const code_unit& unit
	) -> std::string_view;

	auto excluded_name(
		std::string_view word
	) -> bool;

	auto opens_angle(
		std::span<const syntax::token> tokens,
		std::span<const code_unit> units,
		std::size_t index
	) -> bool;

	auto closes_angle(
		std::span<const code_unit> units,
		std::size_t index
	) -> bool;

	auto opens_control_header(
		std::span<const syntax::token> tokens,
		std::span<const code_unit> units,
		std::size_t index
	) -> bool;

	auto valid_tail(
		std::span<const syntax::token> tokens,
		std::span<const code_unit> units,
		std::size_t close
	) -> bool;

	auto argument_ranges(
		std::span<const syntax::token> tokens,
		std::span<const code_unit> units,
		std::size_t open,
		std::size_t close
	) -> std::optional<std::vector<parameter_range>>;

	auto parameter_ranges(
		std::span<const syntax::token> tokens,
		std::span<const code_unit> units,
		std::size_t open,
		std::size_t close
	) -> std::optional<std::vector<parameter_range>>;

	auto render_parenthesised(
		std::span<const std::string> lines,
		std::span<const code_unit> units,
		std::span<const parameter_range> parameters,
		std::size_t open,
		std::size_t close,
		bool wrap,
		const options& opts
	) -> std::vector<std::string>;

	struct line_break {
		std::uint32_t line = 0;
		std::uint32_t from = 0;
		std::uint32_t to = 0;
		bool split = false;
	};

	auto render_breaks(
		std::span<const std::string> lines,
		std::vector<line_break>& breaks
	) -> std::vector<block_edit>;

	enum class brace_kind {
		scope,
		function,
		other,
	};

	auto classify_brace(
		std::span<const syntax::token> tokens,
		std::span<const code_unit> units,
		std::size_t first,
		std::size_t open
	) -> brace_kind;

	constexpr std::size_t no_unit = std::numeric_limits<std::size_t>::max();

	struct bracket_links {
		std::vector<std::size_t> match;
		std::vector<std::size_t> parent;
	};

	struct ternary_span {
		std::size_t start = 0;
		std::size_t question = 0;
		std::size_t colon = 0;
		std::size_t end = 0;
	};

	auto link_brackets(
		std::span<const code_unit> units
	) -> std::optional<bracket_links>;

	auto single_colon(
		std::span<const code_unit> units,
		std::size_t index
	) -> bool;

	auto ternary_spans(
		std::span<const syntax::token> tokens,
		std::span<const code_unit> units,
		const bracket_links& links
	) -> std::vector<ternary_span>;

	auto joinable_ternary(
		const syntax::lex_result& lex,
		std::span<const code_unit> units,
		const bracket_links& links,
		const ternary_span& span
	) -> bool;

	auto in_ternaries(
		const syntax::lex_result& lex,
		std::span<const code_unit> units,
		const bracket_links& links
	) -> std::vector<bool>;

	auto binary_logical(
		std::span<const syntax::token> tokens,
		std::span<const code_unit> units,
		std::size_t index
	) -> bool;

	auto binary_arithmetic(
		std::span<const std::string> lines,
		std::span<const syntax::token> tokens,
		std::span<const code_unit> units,
		std::size_t index
	) -> bool;

	auto continued_assignment(
		std::span<const syntax::token> tokens,
		std::span<const code_unit> units,
		std::size_t index
	) -> bool;

	auto split_qualifier(
		std::span<const syntax::token> tokens,
		std::span<const code_unit> units,
		std::size_t index
	) -> bool;

	auto trailing_pipe(
		std::span<const std::string> lines,
		std::span<const syntax::token> tokens,
		std::span<const code_unit> units,
		std::size_t index
	) -> bool;

	auto in_chains(
		std::span<const syntax::token> tokens,
		std::span<const code_unit> units,
		const bracket_links& links
	) -> std::vector<bool>;

	auto joined_text(
		std::span<const std::string> lines,
		source_position from,
		source_position to
	) -> std::string;
}

auto gse::format::is_opener(const char c) -> bool {
	return c == '(' || c == '[' || c == '{';
}

auto gse::format::is_closer(const char c) -> bool {
	return c == ')' || c == ']' || c == '}';
}

auto gse::format::matching_opener(const char c) -> char {
	switch (c) {
		case ')':
			return '(';
		case ']':
			return '[';
		case '}':
			return '{';
		default:
			return '\0';
	}
}

auto gse::format::starts_statement(const char c) -> bool {
	return c == ';' || c == '{' || c == '}' || c == ',' || c == ':' || c == '(' || c == '[' || c == ']' || c == '>';
}

auto gse::format::ends_statement(const char c) -> bool {
	return c == ';' || c == '{' || c == '}' || c == '>';
}

auto gse::format::clears_continuation(const char c) -> bool {
	return ends_statement(c) || c == ',' || c == '(' || c == '[';
}

auto gse::format::punct_starts_statement(const std::string_view text, const char last_code) -> bool {
	const char c = text.front();
	if (text == "::" || is_closer(c) || c == '{' || c == '[' || c == '(' || c == '~' || c == '^') {
		return true;
	}
	if (c == '+') {
		return text.size() > 1 && text[1] == '[';
	}
	if (c == '.') {
		return last_code == '{' || last_code == ',';
	}
	return false;
}

auto gse::format::directive_of(const std::string_view text) -> directive_kind {
	std::size_t i = 1;
	while (i < text.size() && (text[i] == ' ' || text[i] == '\t')) {
		++i;
	}
	const std::string_view directive = text.substr(i);
	if (directive == "if" || directive == "ifdef" || directive == "ifndef") {
		return directive_kind::conditional_begin;
	}
	if (directive == "elif" || directive == "elifdef" || directive == "elifndef") {
		return directive_kind::conditional_alternative;
	}
	if (directive == "else") {
		return directive_kind::conditional_else;
	}
	if (directive == "endif") {
		return directive_kind::conditional_end;
	}
	return directive_kind::none;
}

auto gse::format::continues_directive(const std::string_view text) -> bool {
	const std::size_t last = text.find_last_not_of(" \t\r");
	return last != std::string_view::npos && text[last] == '\\';
}

auto gse::format::structurally_equivalent(const formatter_state& left, const formatter_state& right) -> bool {
	if (left.paren_depth != right.paren_depth || left.switch_pending != right.switch_pending || left.switch_paren_base != right.switch_paren_base || left.angle_depth != right.angle_depth || left.stack.size() != right.stack.size()) {
		return false;
	}
	for (std::size_t i = 0; i < left.stack.size(); ++i) {
		const bracket& a = left.stack[i];
		const bracket& b = right.stack[i];
		if (a.kind != b.kind || a.open_indent != b.open_indent || a.content_indent != b.content_indent || a.switch_body != b.switch_body) {
			return false;
		}
	}
	return true;
}

auto gse::format::merge_branch(conditional_state& conditional, const formatter_state& branch) -> bool {
	if (!conditional.completed_branch) {
		conditional.completed_branch = branch;
		return true;
	}
	return structurally_equivalent(*conditional.completed_branch, branch);
}

auto gse::format::has_matching_angle(const std::span<const syntax::token> tokens, const std::size_t token_index) -> bool {
	int depth = 1;
	for (std::size_t i = token_index + 1; i < tokens.size(); ++i) {
		const syntax::token& token = tokens[i];
		if (token.type != syntax::token_type::punctuation) {
			continue;
		}
		if (token.text.contains("&&") || token.text.contains("||") || token.text.contains("==") || token.text.contains("!=") || token.text.contains("<=") || token.text.contains(">=") || token.text.contains('?')) {
			return false;
		}
		for (const char c : token.text) {
			if (c == '<') {
				++depth;
			}
			else if (c == '>') {
				--depth;
				if (depth == 0) {
					return true;
				}
			}
			else if (c == ';' || c == '{' || c == '}') {
				return false;
			}
		}
	}
	return false;
}

auto gse::format::is_comment(const syntax::token_type type) -> bool {
	return type == syntax::token_type::line_comment || type == syntax::token_type::block_comment;
}

auto gse::format::is_label_keyword(const std::string_view w) -> bool {
	return w == "case" || w == "default";
}

auto gse::format::leading_whitespace(const std::string_view s) -> std::string_view {
	std::size_t i = 0;
	while (i < s.size() && (s[i] == ' ' || s[i] == '\t')) {
		++i;
	}
	return s.substr(0, i);
}

auto gse::format::indent_of(const std::string_view ws, const int width) -> int {
	int col = 0;
	for (const char c : ws) {
		col = c == '\t' ? (col / width + 1) * width : col + 1;
	}
	return col / width;
}

auto gse::format::display_width(const std::string_view s, const int tab, const int start) -> int {
	const auto code_point_width = [](const char32_t cp) {
		if ((cp >= 0x0300 && cp <= 0x036F) || (cp >= 0x200B && cp <= 0x200F) || (cp >= 0x20D0 && cp <= 0x20FF) || (cp >= 0xFE00 && cp <= 0xFE0F)) {
			return 0;
		}
		const bool wide = (cp >= 0x1100 && cp <= 0x115F) || (cp >= 0x2E80 && cp <= 0xA4CF) || (cp >= 0xAC00 && cp <= 0xD7A3) || (cp >= 0xF900 && cp <= 0xFAFF) || (cp >= 0xFE30 && cp <= 0xFE4F) || (cp >= 0xFF00 && cp <= 0xFF60) || (cp >= 0xFFE0 && cp <= 0xFFE6) || (cp >= 0x1F300 && cp <= 0x1F64F) || (cp >= 0x1F900 && cp <= 0x1F9FF) || (cp >= 0x20000 && cp <= 0x3FFFD);
		return wide ? 2 : 1;
	};
	int col = start;
	std::size_t i = 0;
	while (i < s.size()) {
		const auto lead = static_cast<unsigned char>(s[i]);
		if (lead == '\t') {
			col = (col / tab + 1) * tab;
			++i;
			continue;
		}
		std::size_t length = 1;
		char32_t cp = lead;
		if (lead >= 0xF0 && lead < 0xF8) {
			length = 4;
			cp = lead & 0x07;
		}
		else if (lead >= 0xE0) {
			length = 3;
			cp = lead & 0x0F;
		}
		else if (lead >= 0xC0) {
			length = 2;
			cp = lead & 0x1F;
		}
		bool valid = lead < 0x80 || (length > 1 && i + length <= s.size());
		for (std::size_t k = 1; valid && k < length; ++k) {
			const auto next = static_cast<unsigned char>(s[i + k]);
			valid = (next & 0xC0) == 0x80;
			cp = (cp << 6) | (next & 0x3F);
		}
		if (!valid) {
			col += 1;
			++i;
			continue;
		}
		col += code_point_width(cp);
		i += length;
	}
	return col;
}

auto gse::format::make_indent(const int level, const int width, const options& opts) -> std::string {
	if (opts.indent_with_spaces) {
		return std::string(static_cast<std::size_t>(level) * width, ' ');
	}
	return std::string(static_cast<std::size_t>(level), '\t');
}

auto gse::format::leading_closer_count(const std::span<const syntax::token> line_tokens) -> int {
	int count = 0;
	for (const syntax::token& t : line_tokens) {
		if (t.type != syntax::token_type::punctuation) {
			return count;
		}
		for (const char c : t.text) {
			if (!is_closer(c)) {
				return count;
			}
			++count;
		}
	}
	return count;
}

auto gse::format::is_access_specifier(const std::span<const syntax::token> line_tokens) -> bool {
	if (line_tokens.size() < 2) {
		return false;
	}
	const syntax::token& first = line_tokens[0];
	const syntax::token& second = line_tokens[1];
	if (first.type != syntax::token_type::identifier || second.type != syntax::token_type::punctuation) {
		return false;
	}
	if (first.text != "public" && first.text != "private" && first.text != "protected") {
		return false;
	}
	return second.text.front() == ':' && second.text != "::";
}

auto gse::format::compute(const std::span<const std::string> lines, const options& opts) -> std::vector<line_edit> {
	std::vector<line_edit> edits;

	std::vector<std::string_view> views;
	views.reserve(lines.size());
	for (const std::string& l : lines) {
		views.emplace_back(l);
	}

	const syntax::lex_result lex = syntax::tokenize(views);
	const int width = std::max(1, opts.indent_width);

	formatter_state state;
	std::vector<conditional_state> conditionals;
	bool directive_continuation = false;
	std::size_t token_index = 0;

	for (std::size_t li = 0; li < views.size(); ++li) {
		const std::string_view s = views[li];
		const auto line = static_cast<std::uint32_t>(li);

		const std::size_t first_token = token_index;
		while (token_index < lex.tokens.size() && lex.tokens[token_index].line == line) {
			++token_index;
		}
		const std::span<const syntax::token> line_tokens{ lex.tokens.data() + first_token, token_index - first_token };

		const std::string_view ws = leading_whitespace(s);
		const bool normal_start = lex.line_start_modes[li] == syntax::lex_mode::normal;
		if (directive_continuation) {
			directive_continuation = continues_directive(s);
			continue;
		}

		if (line_tokens.empty()) {
			if (normal_start && !ws.empty() && ws.size() == s.size()) {
				edits.push_back({
					.line = line,
					.expected = std::string(ws),
					.replacement = "",
				});
			}
			continue;
		}

		if (std::ranges::all_of(line_tokens, is_comment, &syntax::token::type)) {
			continue;
		}

		const syntax::token& first = line_tokens.front();

		if (first.type == syntax::token_type::preprocessor) {
			if (normal_start && !ws.empty()) {
				edits.push_back({
					.line = line,
					.expected = std::string(ws),
					.replacement = "",
				});
			}
			const directive_kind directive = directive_of(first.text);
			if (directive == directive_kind::conditional_begin) {
				conditionals.push_back({ .entry = state });
			}
			else if (directive == directive_kind::conditional_alternative || directive == directive_kind::conditional_else) {
				if (conditionals.empty() || conditionals.back().has_else || !merge_branch(conditionals.back(), state)) {
					return {};
				}
				conditional_state& conditional = conditionals.back();
				conditional.has_else = directive == directive_kind::conditional_else;
				state = conditional.entry;
			}
			else if (directive == directive_kind::conditional_end) {
				if (conditionals.empty()) {
					return {};
				}
				conditional_state conditional = std::move(conditionals.back());
				conditionals.pop_back();
				if (!merge_branch(conditional, state) || (!conditional.has_else && !merge_branch(conditional, conditional.entry))) {
					return {};
				}
				state = std::move(*conditional.completed_branch);
				state.last_code = ';';
				state.continuation = false;
			}
			else {
				state.last_code = ';';
				state.continuation = false;
			}
			directive_continuation = continues_directive(s);
			continue;
		}

		const char trigger = state.last_code;
		const bool in_annotation = !state.stack.empty() && state.stack.back().kind == '[' && (trigger == '[' || trigger == ',');
		const bool annotation_start = in_annotation && first.type == syntax::token_type::punctuation && first.text.front() == '=';
		const bool operator_start = first.type == syntax::token_type::punctuation && !annotation_start && !punct_starts_statement(first.text, trigger);
		const bool chain_start = first.type == syntax::token_type::punctuation
			&& (first.text.front() == '.' || (first.text.size() > 1 && first.text[0] == '-' && first.text[1] == '>'));
		const bool ternary_close = first.type == syntax::token_type::punctuation && first.text.front() == ':' && !first.text.starts_with("::") && !state.ternaries.empty() && state.ternaries.back().depth == state.stack.size();
		const bool ternary_line = ternary_close || (first.type == syntax::token_type::punctuation && first.text.front() == '?');
		const bool angle_closer = first.type == syntax::token_type::punctuation && first.text.front() == '>';
		const bool in_angle_block = !state.stack.empty() && state.stack.back().kind == '<' && state.angle_depth == state.stack.back().angle_level;
		const bool angle_line = in_angle_block && normal_start && !is_comment(first.type)
			&& (trigger == '<' || trigger == ',' || angle_closer || (trigger == '"' && first.type == syntax::token_type::string));
		const bool eligible = angle_line || (normal_start && !state.continuation && state.angle_depth == 0
			&& starts_statement(trigger) && !is_comment(first.type) && !operator_start);

		const syntax::token* last_code_token = nullptr;
		for (const syntax::token& t : line_tokens) {
			if (!is_comment(t.type)) {
				last_code_token = &t;
			}
		}

		int effective = indent_of(ws, width);
		if (eligible) {
			int level = 0;
			if (angle_line) {
				level = angle_closer ? state.stack.back().open_indent : state.stack.back().content_indent;
			}
			else if (const int closers = leading_closer_count(line_tokens); closers > 0) {
				level = state.stack.empty() ? 0 : state.stack.back().open_indent;
			}
			else if (!state.stack.empty()) {
				const bracket& top = state.stack.back();
				if (is_access_specifier(line_tokens)) {
					level = top.open_indent;
				}
				else if (top.switch_body && !(first.type == syntax::token_type::identifier && is_label_keyword(first.text))) {
					level = top.content_indent + 1;
				}
				else {
					level = top.content_indent;
				}
			}
			level = std::max(level, 0);
			effective = level;
			if (ends_statement(trigger) || trigger == ':') {
				state.statement_indent = level;
			}

			if (std::string replacement = make_indent(level, width, opts); replacement != ws) {
				edits.push_back({
					.line = line,
					.expected = std::string(ws),
					.replacement = std::move(replacement),
				});
			}
		}
		else if (ternary_close && normal_start) {
			effective = state.ternaries.back().indent;
			if (std::string replacement = make_indent(effective, width, opts); replacement != ws) {
				edits.push_back({
					.line = line,
					.expected = std::string(ws),
					.replacement = std::move(replacement),
				});
			}
		}

		int cross_line_pop = -1;
		const syntax::token* prev_token = nullptr;
		for (const syntax::token& t : line_tokens) {
			if (is_comment(t.type)) {
				continue;
			}
			if (t.type != syntax::token_type::punctuation) {
				state.last_code = t.text.back();
				if (t.type == syntax::token_type::identifier && t.text == "switch") {
					state.switch_pending = true;
					state.switch_paren_base = state.paren_depth;
				}
				prev_token = &t;
				continue;
			}
			const bool after_ident = prev_token && prev_token->type == syntax::token_type::identifier && (prev_token->end == t.start || prev_token->text == "template");
			prev_token = &t;
			for (std::size_t ci = 0; ci < t.text.size(); ++ci) {
				const char c = t.text[ci];
				if (c == '<' && ci == 0 && t.text == "<" && after_ident && has_matching_angle(lex.tokens, static_cast<std::size_t>(&t - lex.tokens.data()))) {
					++state.angle_depth;
					if (&t == last_code_token) {
						state.stack.push_back({
							.kind = '<',
							.open_indent = effective,
							.content_indent = effective + 1,
							.open_line = line,
							.angle_level = state.angle_depth,
						});
					}
				}
				else if (c == '>' && state.angle_depth > 0 && !(ci > 0 && t.text[ci - 1] == '-')) {
					if (!state.stack.empty() && state.stack.back().kind == '<' && state.stack.back().angle_level == state.angle_depth) {
						state.stack.pop_back();
					}
					--state.angle_depth;
				}
				else if (c == '?') {
					state.ternaries.push_back({ .depth = state.stack.size(), .indent = effective });
				}
				else if (c == ':' && !(ci > 0 && t.text[ci - 1] == ':') && !(ci + 1 < t.text.size() && t.text[ci + 1] == ':')) {
					if (!state.ternaries.empty() && state.ternaries.back().depth == state.stack.size()) {
						state.ternaries.pop_back();
					}
				}
				if (c == ';') {
					std::erase_if(state.ternaries, [&](const pending_ternary& pending) {
						return pending.depth >= state.stack.size();
					});
				}
				if (c == ';' || c == '{' || c == '}') {
					const auto block = std::ranges::find(state.stack | std::views::reverse, '<', &bracket::kind);
					state.angle_depth = block == std::ranges::end(state.stack | std::views::reverse) ? 0 : block->angle_level;
				}
				if (is_opener(c)) {
					const bool body = c == '{' && state.switch_pending && state.paren_depth == state.switch_paren_base;
					if (body) {
						state.switch_pending = false;
					}
					if (c == '(') {
						++state.paren_depth;
					}
					int anchor = effective;
					if (c == '{') {
						if (ternary_line && !eligible) {
							anchor = effective;
						}
						else if (cross_line_pop >= 0) {
							anchor = cross_line_pop;
						}
						else if (!eligible && operator_start && !chain_start) {
							anchor = state.statement_indent;
						}
					}
					state.stack.push_back({
						.kind = c,
						.open_indent = anchor,
						.content_indent = anchor + 1,
						.switch_body = body,
						.open_line = line,
					});
				}
				else if (is_closer(c)) {
					if (state.stack.empty() || state.stack.back().kind != matching_opener(c)) {
						return {};
					}
					if (state.stack.back().kind == '(') {
						--state.paren_depth;
					}
					if (state.stack.back().open_line != line) {
						cross_line_pop = state.stack.back().open_indent;
					}
					state.stack.pop_back();
					std::erase_if(state.ternaries, [&](const pending_ternary& pending) {
						return pending.depth > state.stack.size();
					});
				}
				else if (c == ';') {
					state.switch_pending = false;
				}
				state.last_code = c;
			}
		}

		state.continuation = !eligible && !clears_continuation(state.last_code);
	}
	if (!conditionals.empty() || directive_continuation || !state.stack.empty()) {
		return {};
	}

	return edits;
}

auto gse::format::trimmed(const std::string_view s) -> std::string_view {
	const auto first = s.find_first_not_of(" \t\r");
	if (first == std::string_view::npos) {
		return {};
	}
	return s.substr(first, s.find_last_not_of(" \t\r") - first + 1);
}

auto gse::format::parse_import(const std::string_view s) -> std::optional<import_line> {
	std::string_view text = trimmed(s);
	if (!text.ends_with(";")) {
		return std::nullopt;
	}
	const bool exported = text.starts_with("export ");
	if (exported) {
		text = trimmed(text.substr(std::string_view("export ").size()));
	}
	if (!text.starts_with("import ")) {
		return std::nullopt;
	}
	text.remove_suffix(1);
	const std::string_view name = trimmed(text.substr(std::string_view("import ").size()));
	if (name.empty()) {
		return std::nullopt;
	}
	return import_line{
		.text = (exported ? "export import " : "import ") + std::string(name) + ";",
		.name = std::string(name),
		.partition = name.front() == ':',
	};
}

auto gse::format::compute_imports(const std::span<const std::string> lines) -> std::optional<block_edit> {
	std::size_t first = lines.size();
	std::size_t last = 0;
	std::size_t module_line = lines.size();
	std::vector<import_line> imports;

	for (std::size_t index = 0; index < lines.size(); ++index) {
		const std::string_view s = trimmed(lines[index]);
		if (s.empty()) {
			continue;
		}
		if (std::optional<import_line> parsed = parse_import(s)) {
			if (imports.empty()) {
				first = index;
			}
			last = index;
			imports.push_back(std::move(*parsed));
			continue;
		}
		if (!imports.empty()) {
			break;
		}
		if (s.starts_with("module ") || s.starts_with("export module ") || s == "module;") {
			module_line = index;
			continue;
		}
		if (s.front() != '#') {
			break;
		}
	}

	if (imports.empty()) {
		return std::nullopt;
	}

	std::vector<import_line> plain;
	std::vector<import_line> partitions;
	for (import_line& entry : imports) {
		(entry.partition ? partitions : plain).push_back(std::move(entry));
	}
	const auto by_name = [](const import_line& a, const import_line& b) {
		return a.name < b.name;
	};
	std::ranges::stable_sort(plain, by_name);
	std::ranges::stable_sort(partitions, by_name);

	std::vector<std::string> replacement;
	replacement.reserve(plain.size() + partitions.size() + 1);
	for (const import_line& entry : plain) {
		replacement.push_back(entry.text);
	}
	if (!plain.empty() && !partitions.empty()) {
		replacement.emplace_back();
	}
	for (const import_line& entry : partitions) {
		replacement.push_back(entry.text);
	}

	if (module_line < first) {
		const std::span<const std::string> gap = lines.subspan(module_line + 1, first - module_line - 1);
		if (std::ranges::all_of(gap, [](const std::string& line) { return trimmed(line).empty(); })) {
			first = module_line + 1;
			replacement.insert(replacement.begin(), std::string());
		}
	}

	if (replacement.size() == last - first + 1 && std::ranges::equal(replacement, lines.subspan(first, replacement.size()))) {
		return std::nullopt;
	}

	return block_edit{
		.first_line = static_cast<std::uint32_t>(first),
		.last_line = static_cast<std::uint32_t>(last),
		.replacement = std::move(replacement),
	};
}

auto gse::format::apply_block(std::vector<std::string>& lines, const block_edit& edit) -> bool {
	if (edit.first_line > edit.last_line || edit.last_line >= lines.size()) {
		return false;
	}
	lines.erase(lines.begin() + edit.first_line, lines.begin() + edit.last_line + 1);
	lines.insert(lines.begin() + edit.first_line, edit.replacement.begin(), edit.replacement.end());
	return true;
}

auto gse::format::opens_template(const std::span<const syntax::token> tokens, const std::size_t token_index) -> bool {
	const syntax::token& t = tokens[token_index];
	if (t.type != syntax::token_type::punctuation || t.text != "<" || token_index == 0) {
		return false;
	}
	const syntax::token& prev = tokens[token_index - 1];
	return prev.type == syntax::token_type::identifier && prev.line == t.line && prev.end == t.start && has_matching_angle(tokens, token_index);
}

auto gse::format::parse_annotation(const std::span<const syntax::token> tokens, const std::size_t open_index) -> std::optional<annotation_block> {
	annotation_block block{ .first_line = tokens[open_index].line };
	annotation_item current;
	std::vector<std::size_t> angles;
	int depth = 0;
	bool expect_item = true;

	for (std::size_t i = open_index; i < tokens.size(); ++i) {
		const syntax::token& t = tokens[i];
		if (is_comment(t.type) || t.type == syntax::token_type::preprocessor) {
			return std::nullopt;
		}
		if (t.type != syntax::token_type::punctuation) {
			if (expect_item) {
				return std::nullopt;
			}
			continue;
		}
		for (std::size_t ci = i == open_index ? 2 : 0; ci < t.text.size(); ++ci) {
			const char c = t.text[ci];
			const source_position here{
				.line = t.line,
				.column = t.start + static_cast<std::uint32_t>(ci),
			};
			if (expect_item) {
				if (c != '=') {
					return std::nullopt;
				}
				current = { .start = here };
				expect_item = false;
				continue;
			}
			if (c == '<' && opens_template(tokens, i)) {
				angles.push_back(i);
				continue;
			}
			if (c == '>' && !angles.empty() && !(ci > 0 && t.text[ci - 1] == '-')) {
				const std::size_t open_angle = angles.back();
				angles.pop_back();
				const auto inner = tokens.subspan(open_angle + 1, i - open_angle - 1);
				if (ci == 0 && inner.size() >= 2 && std::ranges::all_of(inner, [](const syntax::token& s) { return s.type == syntax::token_type::string; })) {
					literal_list list{
						.open_end = { .line = tokens[open_angle].line, .column = tokens[open_angle].end },
						.close = here,
					};
					for (const syntax::token& s : inner) {
						list.literals.push_back(s.text);
					}
					current.lists.push_back(std::move(list));
				}
				continue;
			}
			if (is_opener(c)) {
				++depth;
				continue;
			}
			if (c == ',' && depth == 0 && angles.empty()) {
				current.end = here;
				block.items.push_back(std::move(current));
				expect_item = true;
				continue;
			}
			if (!is_closer(c)) {
				continue;
			}
			if (depth > 0) {
				--depth;
				continue;
			}
			if (c != ']' || !angles.empty() || ci + 2 != t.text.size() || t.text[ci + 1] != ']') {
				return std::nullopt;
			}
			if (i + 1 < tokens.size() && tokens[i + 1].line == t.line) {
				return std::nullopt;
			}
			current.end = here;
			block.items.push_back(std::move(current));
			block.last_line = t.line;
			return block;
		}
	}
	return std::nullopt;
}

auto gse::format::render_annotation(const std::span<const std::string> lines, const annotation_block& block, const options& opts) -> std::vector<std::string> {
	const int width = std::max(1, opts.indent_width);
	const std::string ws(leading_whitespace(lines[block.first_line]));
	const int base = indent_of(ws, width);
	const std::string item_indent = make_indent(base + 1, width, opts);
	const std::string literal_indent = make_indent(base + 2, width, opts);

	line_writer writer{ .lines = lines };
	writer.out.push_back(ws + "[[");

	for (std::size_t k = 0; k < block.items.size(); ++k) {
		const annotation_item& item = block.items[k];
		writer.current = item_indent;
		source_position from = item.start;
		for (const literal_list& list : item.lists) {
			writer.copy(from, list.open_end);
			writer.flush();
			for (const std::string_view literal : list.literals) {
				writer.out.push_back(literal_indent + std::string(literal));
			}
			writer.current = item_indent;
			from = list.close;
		}
		writer.copy(from, item.end);
		if (k + 1 < block.items.size()) {
			writer.trim_end();
			writer.current += ',';
		}
		writer.flush();
	}
	writer.out.push_back(ws + "]]");
	return std::move(writer.out);
}

auto gse::format::line_writer::trim_end() -> void {
	current.erase(current.find_last_not_of(" \t\r") + 1);
}

auto gse::format::line_writer::flush() -> void {
	trim_end();
	if (keep_blank || !trimmed(current).empty()) {
		out.push_back(std::move(current));
	}
	current.clear();
}

auto gse::format::line_writer::copy(const source_position from, const source_position to) -> void {
	const std::string_view first(lines[from.line]);
	if (from.line == to.line) {
		current += first.substr(from.column, to.column - from.column);
		return;
	}
	current += first.substr(from.column);
	flush();
	for (std::uint32_t l = from.line + 1; l < to.line; ++l) {
		current = lines[l];
		flush();
	}
	current = std::string_view(lines[to.line]).substr(0, to.column);
}

auto gse::format::compute_annotations(const std::span<const std::string> lines, const options& opts) -> std::vector<block_edit> {
	std::vector<std::string_view> views;
	views.reserve(lines.size());
	for (const std::string& l : lines) {
		views.emplace_back(l);
	}
	const syntax::lex_result lex = syntax::tokenize(views);
	const std::span<const syntax::token> tokens = lex.tokens;

	std::vector<block_edit> edits;
	for (std::size_t i = 0; i < tokens.size(); ++i) {
		const syntax::token& t = tokens[i];
		const bool line_start = i == 0 || tokens[i - 1].line != t.line;
		if (t.type != syntax::token_type::punctuation || !t.text.starts_with("[[") || !line_start || lex.line_start_modes[t.line] != syntax::lex_mode::normal) {
			continue;
		}
		const std::optional<annotation_block> block = parse_annotation(tokens, i);
		if (!block || block->items.size() < 2) {
			continue;
		}
		std::vector<std::string> replacement = render_annotation(lines, *block, opts);
		const std::size_t span = block->last_line - block->first_line + 1;
		if (replacement.size() != span || !std::ranges::equal(replacement, lines.subspan(block->first_line, span))) {
			edits.push_back({
				.first_line = block->first_line,
				.last_line = block->last_line,
				.replacement = std::move(replacement),
			});
		}
		while (i + 1 < tokens.size() && tokens[i + 1].line <= block->last_line) {
			++i;
		}
	}
	std::ranges::reverse(edits);
	return edits;
}

auto gse::format::advance_char(const std::span<const syntax::token> tokens, std::size_t& token_index, std::size_t& char_index) -> void {
	const syntax::token& t = tokens[token_index];
	if (t.type == syntax::token_type::punctuation && char_index + 1 < t.text.size()) {
		++char_index;
		return;
	}
	++token_index;
	char_index = 0;
}

auto gse::format::parse_designated(const std::span<const syntax::token> tokens, std::size_t& token_index, std::size_t& char_index) -> std::optional<designated_list> {
	designated_list list{
		.open = {
			.line = tokens[token_index].line,
			.column = tokens[token_index].start + static_cast<std::uint32_t>(char_index),
		},
	};
	designated_item current;
	source_position content_end;
	std::vector<std::size_t> angles;
	int depth = 0;
	bool expect_item = true;

	std::size_t ti = token_index;
	std::size_t ci = char_index;
	for (advance_char(tokens, ti, ci); ti < tokens.size(); advance_char(tokens, ti, ci)) {
		const syntax::token& t = tokens[ti];
		if (is_comment(t.type) || t.type == syntax::token_type::preprocessor) {
			return std::nullopt;
		}
		if (t.type != syntax::token_type::punctuation) {
			if (expect_item) {
				return std::nullopt;
			}
			content_end = { .line = t.line, .column = t.end };
			continue;
		}
		const char c = t.text[ci];
		const source_position here{
			.line = t.line,
			.column = t.start + static_cast<std::uint32_t>(ci),
		};
		const source_position after{
			.line = t.line,
			.column = here.column + 1,
		};
		if (expect_item) {
			if (c == '}' && !list.items.empty()) {
				list.close = here;
				token_index = ti;
				char_index = ci;
				return list;
			}
			const bool names_member = ci + 1 == t.text.size() && ti + 1 < tokens.size() && tokens[ti + 1].type == syntax::token_type::identifier;
			if (c != '.' || !names_member) {
				return std::nullopt;
			}
			current = { .start = here };
			content_end = after;
			expect_item = false;
			continue;
		}
		if (c == '{') {
			std::size_t child_ti = ti;
			std::size_t child_ci = ci;
			if (std::optional<designated_list> child = parse_designated(tokens, child_ti, child_ci)) {
				content_end = {
					.line = child->close.line,
					.column = child->close.column + 1,
				};
				current.children.push_back(std::move(*child));
				ti = child_ti;
				ci = child_ci;
				continue;
			}
		}
		const bool top = depth == 0 && angles.empty();
		if (c == ',' && top) {
			current.end = content_end;
			list.items.push_back(std::move(current));
			current = {};
			expect_item = true;
			continue;
		}
		if (c == '}' && top) {
			current.end = content_end;
			list.items.push_back(std::move(current));
			list.close = here;
			token_index = ti;
			char_index = ci;
			return list;
		}
		content_end = after;
		if (c == '<' && opens_template(tokens, ti)) {
			angles.push_back(ti);
			continue;
		}
		if (c == '>' && !angles.empty() && !(ci > 0 && t.text[ci - 1] == '-')) {
			angles.pop_back();
			continue;
		}
		if (is_opener(c)) {
			++depth;
			continue;
		}
		if (!is_closer(c)) {
			continue;
		}
		if (depth == 0) {
			return std::nullopt;
		}
		--depth;
	}
	return std::nullopt;
}

auto gse::format::visual_width(const std::string_view s, const int width) -> int {
	const std::string_view ws = leading_whitespace(s);
	const int indent = indent_of(ws, width) * width;
	return display_width(s.substr(ws.size()), width, indent);
}

auto gse::format::suffix_width(const std::span<const std::string> lines, const source_position close, const source_position limit) -> int {
	const std::string_view line(lines[close.line]);
	const std::size_t from = std::min<std::size_t>(close.column + 1, line.size());
	const std::size_t to = limit.line == close.line ? std::min<std::size_t>(limit.column, line.size()) : line.size();
	const std::string_view rest = line.substr(from, to > from ? to - from : 0);
	return display_width(rest.substr(0, rest.find_last_not_of(" \t\r") + 1), 1);
}

auto gse::format::flat_designated(const std::span<const std::string> lines, const designated_list& list) -> std::optional<std::string> {
	std::string out = "{ ";
	for (std::size_t k = 0; k < list.items.size(); ++k) {
		const designated_item& item = list.items[k];
		if (k > 0) {
			out += ", ";
		}
		source_position from = item.start;
		for (const designated_list& child : item.children) {
			if (child.open.line != from.line) {
				return std::nullopt;
			}
			const std::optional<std::string> inner = flat_designated(lines, child);
			if (!inner) {
				return std::nullopt;
			}
			out += std::string_view(lines[from.line]).substr(from.column, child.open.column - from.column);
			out += *inner;
			from = {
				.line = child.close.line,
				.column = child.close.column + 1,
			};
		}
		if (item.end.line != from.line) {
			return std::nullopt;
		}
		out += std::string_view(lines[from.line]).substr(from.column, item.end.column - from.column);
	}
	out += " }";
	return out;
}

auto gse::format::write_designated(line_writer& writer, const designated_list& list, const int suffix, const options& opts) -> void {
	const int width = std::max(1, opts.indent_width);
	if (const std::optional<std::string> flat = flat_designated(writer.lines, list)) {
		if (display_width(*flat, width, visual_width(writer.current, width)) + suffix <= opts.column_limit) {
			writer.current += *flat;
			return;
		}
	}
	const int level = indent_of(leading_whitespace(writer.current), width);
	writer.current += '{';
	writer.flush();
	for (const designated_item& item : list.items) {
		writer.current = make_indent(level + 1, width, opts);
		source_position from = item.start;
		for (std::size_t k = 0; k < item.children.size(); ++k) {
			const designated_list& child = item.children[k];
			writer.copy(from, child.open);
			const bool next_on_line = k + 1 < item.children.size() && item.children[k + 1].open.line == child.close.line;
			const source_position limit = next_on_line ? item.children[k + 1].open : item.end;
			write_designated(writer, child, suffix_width(writer.lines, child.close, limit) + 1, opts);
			from = {
				.line = child.close.line,
				.column = child.close.column + 1,
			};
		}
		writer.copy(from, item.end);
		writer.trim_end();
		writer.current += ',';
		writer.flush();
	}
	writer.current = make_indent(level, width, opts) + '}';
}

auto gse::format::compute_initializers(const std::span<const std::string> lines, const options& opts) -> std::vector<block_edit> {
	std::vector<std::string_view> views;
	views.reserve(lines.size());
	for (const std::string& l : lines) {
		views.emplace_back(l);
	}
	const syntax::lex_result lex = syntax::tokenize(views);
	const std::span<const syntax::token> tokens = lex.tokens;
	const std::vector<code_unit> units = flatten_units(tokens);
	std::vector<bool> in_ternary(units.size(), false);
	if (const std::optional<bracket_links> links = link_brackets(units)) {
		in_ternary = in_ternaries(lex, units, *links);
	}
	const auto joined_ternary = [&](const source_position at) {
		const auto found = std::ranges::lower_bound(units, std::pair{ at.line, at.column }, {}, [](const code_unit& u) {
			return std::pair{ u.start.line, u.start.column };
		});
		return found != units.end() && found->start.line == at.line && found->start.column == at.column && in_ternary[static_cast<std::size_t>(found - units.begin())];
	};

	std::vector<block_edit> edits;
	std::vector<designated_list> group;

	const auto emit = [&] {
		if (group.empty()) {
			return;
		}
		const std::uint32_t first = group.front().open.line;
		const std::uint32_t last = group.back().close.line;
		const bool plain = std::ranges::all_of(std::views::iota(first, last + 1), [&](const std::uint32_t l) {
			return lex.line_start_modes[l] == syntax::lex_mode::normal;
		});
		if (plain) {
			line_writer writer{
				.lines = lines,
				.keep_blank = true,
			};
			source_position from{ .line = first };
			for (std::size_t k = 0; k < group.size(); ++k) {
				const designated_list& list = group[k];
				writer.copy(from, list.open);
				const bool next_on_line = k + 1 < group.size() && group[k + 1].open.line == list.close.line;
				const source_position limit = next_on_line ? group[k + 1].open : source_position{ .line = last + 1 };
				write_designated(writer, list, suffix_width(lines, list.close, limit), opts);
				from = {
					.line = list.close.line,
					.column = list.close.column + 1,
				};
			}
			writer.copy(from, {
				.line = last,
				.column = static_cast<std::uint32_t>(lines[last].size()),
			});
			writer.flush();

			const std::size_t span = last - first + 1;
			const auto same = [](const std::string& a, const std::string& b) {
				return trimmed(a) == trimmed(b);
			};
			if (!std::ranges::equal(writer.out, lines.subspan(first, span), same)) {
				edits.push_back({
					.first_line = first,
					.last_line = last,
					.replacement = std::move(writer.out),
				});
			}
		}
		group.clear();
	};

	std::size_t ti = 0;
	std::size_t ci = 0;
	while (ti < tokens.size()) {
		const syntax::token& t = tokens[ti];
		if (t.type == syntax::token_type::punctuation && t.text[ci] == '{') {
			std::size_t end_ti = ti;
			std::size_t end_ci = ci;
			if (std::optional<designated_list> list = parse_designated(tokens, end_ti, end_ci); list && joined_ternary(list->open)) {
				ti = end_ti;
				ci = end_ci;
			}
			else if (list) {
				if (!group.empty() && list->open.line > group.back().close.line) {
					emit();
				}
				group.push_back(std::move(*list));
				ti = end_ti;
				ci = end_ci;
			}
		}
		advance_char(tokens, ti, ci);
	}
	emit();

	std::ranges::reverse(edits);
	return edits;
}

auto gse::format::flatten_units(const std::span<const syntax::token> tokens) -> std::vector<code_unit> {
	std::vector<code_unit> units;
	units.reserve(tokens.size());
	for (std::size_t i = 0; i < tokens.size(); ++i) {
		const syntax::token& t = tokens[i];
		if (t.type != syntax::token_type::punctuation) {
			units.push_back({
				.token = i,
				.start = { .line = t.line, .column = t.start },
				.end = { .line = t.line, .column = t.end },
			});
			continue;
		}
		for (std::size_t ci = 0; ci < t.text.size(); ++ci) {
			const auto column = t.start + static_cast<std::uint32_t>(ci);
			units.push_back({
				.token = i,
				.c = t.text[ci],
				.start = { .line = t.line, .column = column },
				.end = { .line = t.line, .column = column + 1 },
			});
		}
	}
	return units;
}

auto gse::format::word_of(const std::span<const syntax::token> tokens, const code_unit& unit) -> std::string_view {
	if (unit.c != '\0' || tokens[unit.token].type != syntax::token_type::identifier) {
		return {};
	}
	return tokens[unit.token].text;
}

auto gse::format::excluded_name(const std::string_view word) -> bool {
	static constexpr std::array<std::string_view, 22> keywords{
		"alignas", "alignof", "decltype", "sizeof", "noexcept", "requires", "static_assert", "explicit",
		"if", "for", "while", "switch", "return", "typeid", "catch", "throw",
		"co_await", "co_return", "co_yield", "new", "delete", "template",
	};
	return std::ranges::contains(keywords, word);
}

auto gse::format::opens_angle(const std::span<const syntax::token> tokens, const std::span<const code_unit> units, const std::size_t index) -> bool {
	const code_unit& unit = units[index];
	if (unit.c != '<' || tokens[unit.token].text != "<") {
		return false;
	}
	return opens_template(tokens, unit.token) || (index > 0 && word_of(tokens, units[index - 1]) == "template");
}

auto gse::format::closes_angle(const std::span<const code_unit> units, const std::size_t index) -> bool {
	return units[index].c == '>' && !(index > 0 && units[index - 1].c == '-' && units[index - 1].token == units[index].token);
}

auto gse::format::opens_control_header(const std::span<const syntax::token> tokens, const std::span<const code_unit> units, const std::size_t index) -> bool {
	if (units[index].c != '(' || index == 0) {
		return false;
	}
	std::string_view word = word_of(tokens, units[index - 1]);
	if (word == "constexpr" && index > 1) {
		word = word_of(tokens, units[index - 2]);
		return word == "if";
	}
	return word == "if" || word == "for" || word == "while" || word == "switch";
}

auto gse::format::valid_tail(const std::span<const syntax::token> tokens, const std::span<const code_unit> units, const std::size_t close) -> bool {
	if (close + 1 >= units.size()) {
		return false;
	}
	const code_unit& next = units[close + 1];
	if (const std::string_view word = word_of(tokens, next); !word.empty()) {
		return word == "const" || word == "volatile" || word == "noexcept" || word == "override" || word == "final" || word == "requires" || word == "try";
	}
	const bool joined = close + 2 < units.size() && units[close + 2].token == next.token;
	switch (next.c) {
		case ';':
		case '{':
		case '=':
		case '&':
			return true;
		case '-':
			return joined && units[close + 2].c == '>';
		case ':':
			return !(joined && units[close + 2].c == ':');
		default:
			return false;
	}
}

auto gse::format::parameter_ranges(const std::span<const syntax::token> tokens, const std::span<const code_unit> units, const std::size_t open, const std::size_t close) -> std::optional<std::vector<parameter_range>> {
	std::optional<std::vector<parameter_range>> ranges = argument_ranges(tokens, units, open, close);
	if (!ranges) {
		return std::nullopt;
	}
	for (const parameter_range& range : *ranges) {
		const code_unit& head = units[range.first];
		const code_unit& tail = units[range.last];
		const bool declares = !word_of(tokens, head).empty() || head.c == ':' || head.c == '[';
		if (!declares || range.last == range.first || head.start.line != tail.end.line) {
			return std::nullopt;
		}
	}
	return ranges;
}

auto gse::format::argument_ranges(const std::span<const syntax::token> tokens, const std::span<const code_unit> units, const std::size_t open, const std::size_t close) -> std::optional<std::vector<parameter_range>> {
	std::vector<parameter_range> ranges;
	std::vector<char> nest;
	std::size_t first = open + 1;
	for (std::size_t i = open + 1; i <= close; ++i) {
		const code_unit& unit = units[i];
		if (i < close && unit.c == '\0') {
			const syntax::token_type type = tokens[unit.token].type;
			if (is_comment(type) || type == syntax::token_type::preprocessor) {
				return std::nullopt;
			}
			continue;
		}
		const bool top = nest.empty();
		if (i == close || (unit.c == ',' && top)) {
			if (first == i) {
				return std::nullopt;
			}
			ranges.push_back({
				.first = first,
				.last = i - 1,
			});
			first = i + 1;
			continue;
		}
		if (unit.c == '(' || unit.c == '[' || unit.c == '{') {
			nest.push_back(unit.c);
		}
		else if (opens_angle(tokens, units, i)) {
			nest.push_back('<');
		}
		else if (closes_angle(units, i) && !nest.empty() && nest.back() == '<') {
			nest.pop_back();
		}
		else if (is_closer(unit.c)) {
			while (!nest.empty() && nest.back() == '<') {
				nest.pop_back();
			}
			if (nest.empty() || nest.back() != matching_opener(unit.c)) {
				return std::nullopt;
			}
			nest.pop_back();
		}
	}
	return ranges;
}

auto gse::format::render_parenthesised(const std::span<const std::string> lines, const std::span<const code_unit> units, const std::span<const parameter_range> parameters, const std::size_t open, const std::size_t close, const bool wrap, const options& opts) -> std::vector<std::string> {
	const std::string_view open_line(lines[units[open].start.line]);
	const std::string_view close_line(lines[units[close].start.line]);
	std::string head(open_line.substr(0, units[open].end.column));
	std::string tail(trimmed(close_line.substr(units[close].start.column)));

	const auto text_of = [&](const parameter_range& range) {
		const source_position from = units[range.first].start;
		const source_position to = units[range.last].end;
		return std::string(std::string_view(lines[from.line]).substr(from.column, to.column - from.column));
	};

	if (!wrap) {
		for (std::size_t k = 0; k < parameters.size(); ++k) {
			if (k > 0) {
				head += ", ";
			}
			head += text_of(parameters[k]);
		}
		return { head + tail };
	}

	const int width = std::max(1, opts.indent_width);
	const int base = indent_of(leading_whitespace(open_line), width);
	std::vector<std::string> out;
	out.push_back(std::move(head));
	for (std::size_t k = 0; k < parameters.size(); ++k) {
		const source_position from = units[parameters[k].first].start;
		const source_position to = units[parameters[k].last].end;
		const int reference = indent_of(leading_whitespace(lines[from.line]), width);
		for (std::uint32_t l = from.line; l <= to.line; ++l) {
			const std::string_view line(lines[l]);
			const std::size_t begin = l == from.line ? from.column : 0;
			const std::size_t end = l == to.line ? to.column : line.size();
			const std::string_view text = trimmed(line.substr(begin, end - begin));
			const int level = l == from.line ? base + 1 : std::max(base + 1, base + 1 + indent_of(leading_whitespace(line), width) - reference);
			out.push_back(text.empty() ? std::string() : make_indent(level, width, opts) + std::string(text));
		}
		if (k + 1 < parameters.size()) {
			out.back() += ',';
		}
	}
	out.push_back(make_indent(base, width, opts) + tail);
	return out;
}

auto gse::format::compute_signatures(const std::span<const std::string> lines, const options& opts) -> std::vector<block_edit> {
	std::vector<std::string_view> views;
	views.reserve(lines.size());
	for (const std::string& l : lines) {
		views.emplace_back(l);
	}
	const syntax::lex_result lex = syntax::tokenize(views);
	const std::span<const syntax::token> tokens = lex.tokens;
	const std::vector<code_unit> units = flatten_units(tokens);

	std::vector<block_edit> edits;
	std::vector<scope_kind> scopes;

	const auto skip_body = [&](std::size_t index) {
		int depth = 0;
		for (; index < units.size(); ++index) {
			if (units[index].c == '{') {
				++depth;
			}
			else if (units[index].c == '}' && --depth == 0) {
				return index + 1;
			}
		}
		return units.size();
	};

	const auto qualified_at = [&](std::size_t name) {
		if (name > 0 && units[name - 1].c == '~') {
			--name;
		}
		return name >= 2 && units[name - 1].c == ':' && units[name - 2].c == ':';
	};

	std::size_t u = 0;
	while (u < units.size()) {
		std::vector<char> nest;
		std::optional<std::size_t> open;
		std::optional<std::size_t> close;
		std::optional<std::size_t> operator_index;
		bool qualified = false;
		bool has_eq = false;
		bool poisoned = false;
		bool saw_word = false;
		bool only_linkage = true;
		bool is_namespace = false;
		bool is_record = false;
		bool is_enum = false;
		int symbols = 0;

		std::size_t v = u;
		for (; v < units.size(); ++v) {
			const code_unit& unit = units[v];
			const syntax::token& t = tokens[unit.token];
			if (unit.c == '\0') {
				if (t.type == syntax::token_type::preprocessor) {
					break;
				}
				if (is_comment(t.type)) {
					poisoned = poisoned || (open && !close);
					continue;
				}
				if (!nest.empty()) {
					continue;
				}
				const std::string_view word = word_of(tokens, unit);
				saw_word = saw_word || !word.empty();
				is_namespace = is_namespace || word == "namespace";
				is_record = is_record || word == "struct" || word == "class" || word == "union";
				is_enum = is_enum || word == "enum";
				only_linkage = only_linkage && (word == "export" || word == "extern" || t.type == syntax::token_type::string);
				if (word == "operator" && !open) {
					operator_index = v;
				}
				continue;
			}

			const char c = unit.c;
			if (!nest.empty()) {
				if (c == '(' || c == '[' || c == '{') {
					nest.push_back(c);
				}
				else if (opens_angle(tokens, units, v)) {
					nest.push_back('<');
				}
				else if (closes_angle(units, v) && nest.back() == '<') {
					nest.pop_back();
				}
				else if (is_closer(c)) {
					while (!nest.empty() && nest.back() == '<') {
						nest.pop_back();
					}
					if (nest.empty() || nest.back() != matching_opener(c)) {
						poisoned = true;
						nest.clear();
						continue;
					}
					nest.pop_back();
					if (nest.empty() && open && !close) {
						close = v;
					}
				}
				continue;
			}

			if (c == ';' || c == '{' || c == '}') {
				break;
			}
			if (c == '(') {
				if (!open && !has_eq) {
					if (operator_index) {
						if (symbols == 0 && v + 1 < units.size() && units[v + 1].c == ')') {
							symbols = 2;
							++v;
							continue;
						}
						open = v;
						qualified = qualified_at(*operator_index);
					}
					else if (const std::string_view name = v > 0 ? word_of(tokens, units[v - 1]) : std::string_view{}; !name.empty() && !excluded_name(name)) {
						open = v;
						qualified = qualified_at(v - 1);
					}
				}
				nest.push_back('(');
				continue;
			}
			if (operator_index && !open) {
				++symbols;
				continue;
			}
			if (c == '[') {
				nest.push_back('[');
			}
			else if (opens_angle(tokens, units, v)) {
				nest.push_back('<');
			}
			else if (c == '=' && !open) {
				has_eq = true;
			}
		}

		if (v >= units.size()) {
			break;
		}

		const char terminator = units[v].c;
		if (terminator == '\0') {
			u = v + 1;
			continue;
		}

		const scope_kind here = scopes.empty() ? scope_kind::space : scopes.back();
		const bool candidate = open && close && !poisoned && terminator != '}' && valid_tail(tokens, units, *close);
		const bool wrap = candidate && terminator == ';';
		const bool join = candidate && here == scope_kind::space && terminator == '{' && qualified;
		if (wrap || join) {
			const std::uint32_t first = units[*open].start.line;
			const std::uint32_t last = units[*close].start.line;
			const bool fresh = edits.empty() || first > edits.back().last_line;
			const bool plain = std::ranges::all_of(std::views::iota(first, last + 1), [&](const std::uint32_t l) {
				return lex.line_start_modes[l] == syntax::lex_mode::normal;
			});
			if (fresh && plain) {
				if (const std::optional<std::vector<parameter_range>> parameters = parameter_ranges(tokens, units, *open, *close)) {
					std::vector<std::string> replacement = render_parenthesised(lines, units, *parameters, *open, *close, wrap, opts);
					const std::size_t span = last - first + 1;
					const auto same = [](const std::string& a, const std::string& b) {
						return trimmed(a) == trimmed(b);
					};
					if (!std::ranges::equal(replacement, lines.subspan(first, span), same)) {
						edits.push_back({
							.first_line = first,
							.last_line = last,
							.replacement = std::move(replacement),
						});
					}
				}
			}
		}

		if (terminator == '}') {
			if (!scopes.empty()) {
				scopes.pop_back();
			}
			u = v + 1;
			continue;
		}
		if (terminator == ';') {
			u = v + 1;
			continue;
		}

		scope_kind kind = scope_kind::other;
		if (!open && !is_enum) {
			if (is_namespace || (only_linkage && saw_word)) {
				kind = scope_kind::space;
			}
			else if (is_record) {
				kind = scope_kind::record;
			}
		}
		if (kind == scope_kind::other) {
			u = skip_body(v);
			continue;
		}
		scopes.push_back(kind);
		u = v + 1;
	}

	std::ranges::reverse(edits);
	return edits;
}

auto gse::format::compute_member_initializers(const std::span<const std::string> lines, const options& opts) -> std::vector<block_edit> {
	std::vector<std::string_view> views;
	views.reserve(lines.size());
	for (const std::string& l : lines) {
		views.emplace_back(l);
	}
	const syntax::lex_result lex = syntax::tokenize(views);
	const std::span<const syntax::token> tokens = lex.tokens;
	const std::vector<code_unit> units = flatten_units(tokens);
	const std::optional<bracket_links> links = link_brackets(units);
	if (!links) {
		return {};
	}
	const int width = std::max(1, opts.indent_width);

	const auto initializers = [&](const std::size_t colon) -> std::optional<std::pair<std::vector<parameter_range>, std::size_t>> {
		std::vector<parameter_range> items;
		std::size_t i = colon + 1;
		while (i < units.size() && !word_of(tokens, units[i]).empty()) {
			const std::size_t first = i;
			for (; i < units.size() && units[i].c != '(' && units[i].c != '{'; ++i) {
				const char c = units[i].c;
				if (c == ';' || c == '}' || c == ')' || c == '[' || c == '=' || c == '?') {
					return std::nullopt;
				}
			}
			if (i >= units.size()) {
				return std::nullopt;
			}
			items.push_back({
				.first = first,
				.last = links->match[i],
			});
			i = links->match[i] + 1;
			if (i >= units.size()) {
				return std::nullopt;
			}
			if (units[i].c == '{') {
				return std::pair{ std::move(items), i };
			}
			if (units[i].c != ',') {
				return std::nullopt;
			}
			++i;
		}
		return std::nullopt;
	};

	const auto clean = [&](const std::size_t colon, const std::size_t body) {
		for (std::uint32_t l = units[colon].start.line; l <= units[body].start.line; ++l) {
			if (lex.line_start_modes[l] != syntax::lex_mode::normal) {
				return false;
			}
		}
		for (std::size_t j = colon; j <= body; ++j) {
			if (units[j].c == '\0' && (is_comment(tokens[units[j].token].type) || tokens[units[j].token].type == syntax::token_type::preprocessor)) {
				return false;
			}
		}
		return true;
	};

	const auto same = [](const std::string& a, const std::string& b) {
		return trimmed(a) == trimmed(b);
	};

	std::vector<block_edit> edits;
	for (std::size_t k = 1; k < units.size(); ++k) {
		if (!single_colon(units, k) || (units[k - 1].c != ')' && word_of(tokens, units[k - 1]) != "noexcept")) {
			continue;
		}
		const auto found = initializers(k);
		if (!found || !clean(k, found->second)) {
			continue;
		}
		const auto& [items, body] = *found;
		const std::uint32_t first = units[k].start.line;
		const std::uint32_t last = units[body].start.line;
		const std::string_view colon_line(lines[first]);
		const bool leads = units[k].start.column == leading_whitespace(colon_line).size();
		if (first == last && visual_width(colon_line, width) <= opts.column_limit) {
			k = body;
			continue;
		}

		const std::string indent = make_indent(indent_of(leading_whitespace(lines[units[k - 1].start.line]), width) + 1, width, opts);
		const std::string tail(trimmed(std::string_view(lines[last]).substr(units[body].start.column)));
		std::vector<std::string> replacement;
		if (!leads) {
			std::string head(colon_line.substr(0, units[k].start.column));
			head.erase(head.find_last_not_of(" \t") + 1);
			replacement.push_back(std::move(head));
		}

		std::string flat = indent + ": ";
		for (std::size_t j = 0; j < items.size(); ++j) {
			if (j > 0) {
				flat += ", ";
			}
			flat += joined_text(lines, units[items[j].first].start, units[items[j].last].end);
		}
		flat += ' ' + tail;
		if (visual_width(flat, width) <= opts.column_limit) {
			replacement.push_back(std::move(flat));
		}
		else {
			for (std::size_t j = 0; j < items.size(); ++j) {
				const source_position from = units[items[j].first].start;
				const source_position to = units[items[j].last].end;
				for (std::uint32_t l = from.line; l <= to.line; ++l) {
					const std::string_view line(lines[l]);
					const std::size_t end = l == to.line ? to.column : line.size();
					if (l == from.line) {
						replacement.push_back(indent + (j == 0 ? ": " : ", ") + std::string(trimmed(line.substr(from.column, end - from.column))));
					}
					else {
						replacement.emplace_back(line.substr(0, end));
					}
				}
			}
			replacement.back() += ' ' + tail;
		}

		if (!std::ranges::equal(replacement, lines.subspan(first, last - first + 1), same)) {
			edits.push_back({
				.first_line = first,
				.last_line = last,
				.replacement = std::move(replacement),
			});
		}
		k = body;
	}

	std::ranges::reverse(edits);
	return edits;
}

auto gse::format::apply(std::vector<std::string>& lines, const std::span<const line_edit> edits) -> std::size_t {
	std::size_t applied = 0;
	for (const line_edit& e : edits) {
		if (e.line >= lines.size()) {
			continue;
		}
		std::string& s = lines[e.line];
		if (!s.starts_with(e.expected)) {
			continue;
		}
		s.replace(0, e.expected.size(), e.replacement);
		++applied;
	}
	return applied;
}

auto gse::format::compute_calls(const std::span<const std::string> lines, const options& opts) -> std::vector<block_edit> {
	std::vector<std::string_view> views;
	views.reserve(lines.size());
	for (const std::string& l : lines) {
		views.emplace_back(l);
	}
	const syntax::lex_result lex = syntax::tokenize(views);
	const std::span<const syntax::token> tokens = lex.tokens;
	const std::vector<code_unit> units = flatten_units(tokens);

	struct open_bracket {
		char c = '(';
		std::size_t index = 0;
		bool code = false;
		std::uint32_t body_line = 0;
		bool header = false;
	};

	std::vector<std::size_t> close_of(units.size(), units.size());
	std::vector<bool> in_body(units.size(), false);
	std::vector<bool> in_header(units.size(), false);
	std::vector<std::uint32_t> body_line(units.size(), 0);
	std::vector<bool> template_close(units.size(), false);
	std::vector<open_bracket> nest;
	bool scope_word = false;
	bool only_linkage = true;
	bool saw_word = false;
	bool saw_paren = false;

	const auto reset = [&] {
		scope_word = false;
		only_linkage = true;
		saw_word = false;
		saw_paren = false;
	};

	for (std::size_t i = 0; i < units.size(); ++i) {
		const code_unit& unit = units[i];
		const bool code = !nest.empty() && nest.back().code;
		const bool statement = nest.empty() || nest.back().c == '{';
		const std::uint32_t enclosing = nest.empty() ? 0 : nest.back().body_line;
		const bool header = !nest.empty() && nest.back().header;
		if (unit.c == '\0') {
			const syntax::token& t = tokens[unit.token];
			if (statement && !code && !is_comment(t.type) && t.type != syntax::token_type::preprocessor) {
				const std::string_view word = word_of(tokens, unit);
				saw_word = saw_word || !word.empty();
				scope_word = scope_word || word == "namespace" || word == "struct" || word == "class" || word == "union" || word == "enum";
				only_linkage = only_linkage && (word == "export" || word == "extern" || t.type == syntax::token_type::string);
			}
			continue;
		}
		if (unit.c == '(' || unit.c == '[') {
			in_body[i] = code;
			in_header[i] = header;
			body_line[i] = enclosing;
			saw_paren = saw_paren || statement;
			nest.push_back({
				.c = unit.c,
				.index = i,
				.code = code,
				.body_line = enclosing,
				.header = header || opens_control_header(tokens, units, i),
			});
		}
		else if (unit.c == '{') {
			const bool declares_scope = !saw_paren && (scope_word || (only_linkage && saw_word));
			nest.push_back({
				.c = '{',
				.index = i,
				.code = code || !declares_scope,
				.body_line = unit.start.line,
				.header = header,
			});
			reset();
		}
		else if (opens_angle(tokens, units, i)) {
			nest.push_back({
				.c = '<',
				.index = i,
				.code = code,
				.body_line = enclosing,
				.header = header,
			});
		}
		else if (closes_angle(units, i) && !nest.empty() && nest.back().c == '<') {
			nest.pop_back();
			template_close[i] = true;
		}
		else if (is_closer(unit.c)) {
			while (!nest.empty() && nest.back().c == '<') {
				nest.pop_back();
			}
			if (nest.empty() || nest.back().c != matching_opener(unit.c)) {
				return {};
			}
			if (unit.c == ')') {
				close_of[nest.back().index] = i;
			}
			nest.pop_back();
			if (unit.c == '}') {
				reset();
			}
		}
		else if (unit.c == ';' && statement) {
			reset();
		}
	}

	std::vector<bool> in_joined(units.size(), false);
	if (const std::optional<bracket_links> links = link_brackets(units)) {
		in_joined = in_chains(tokens, units, *links);
		const std::vector<bool> ternary = in_ternaries(lex, units, *links);
		for (std::size_t k = 0; k < units.size(); ++k) {
			if (ternary[k]) {
				in_joined[k] = true;
			}
		}
	}

	static constexpr std::array<std::string_view, 7> statement_words{
		"constexpr", "consteval", "and", "or", "not", "case", "else",
	};

	const auto opens_call = [&](const std::size_t i) {
		if (units[i].c != '(' || !in_body[i] || in_header[i] || in_joined[i] || close_of[i] == units.size() || i == 0) {
			return false;
		}
		if (template_close[i - 1]) {
			return true;
		}
		const std::string_view name = word_of(tokens, units[i - 1]);
		return !name.empty() && !excluded_name(name) && !std::ranges::contains(statement_words, name);
	};

	const auto short_trailing_call = [&](const std::size_t open, const std::size_t close, const std::span<const parameter_range> arguments) {
		constexpr int short_call_columns = 16;
		const bool simple = std::ranges::all_of(arguments, [&](const parameter_range& argument) {
			const syntax::token_type type = tokens[units[argument.first].token].type;
			const bool literal = type == syntax::token_type::identifier || type == syntax::token_type::number || type == syntax::token_type::string;
			return argument.first == argument.last && units[argument.first].c == '\0' && literal;
		});
		const std::string_view span = std::string_view(lines[units[open].start.line]).substr(units[open - 1].start.column, units[close].end.column - units[open - 1].start.column);
		return simple && (arguments.size() == 1 || display_width(span, std::max(1, opts.indent_width)) <= short_call_columns);
	};

	const int width = std::max(1, opts.indent_width);
	const auto needs_wrap = [&](const std::size_t open, const std::size_t close, const std::span<const parameter_range> arguments) {
		const std::uint32_t first = units[open].start.line;
		if (first == units[close].start.line) {
			if (short_trailing_call(open, close, arguments)) {
				return false;
			}
			const std::string_view rest = std::string_view(lines[first]).substr(units[close].end.column);
			const bool ends_line = rest.find_first_not_of(" \t\r;,){") == std::string_view::npos;
			return ends_line && body_line[open] != first && visual_width(lines[first], width) > opts.column_limit;
		}
		std::uint32_t previous = first;
		bool spans = false;
		bool lambda = false;
		bool broken = false;
		for (const parameter_range& argument : arguments) {
			const code_unit& head = units[argument.first];
			const code_unit& tail = units[argument.last];
			const bool multiline = head.start.line != tail.end.line;
			broken = broken || head.start.line != previous;
			spans = spans || multiline;
			lambda = lambda || (multiline && head.c == '[');
			previous = tail.end.line;
		}
		broken = broken || units[close].start.line != previous;
		return broken || lambda || (arguments.size() >= 2 && spans);
	};

	std::vector<block_edit> edits;
	std::size_t i = 0;
	while (i < units.size()) {
		if (!opens_call(i)) {
			++i;
			continue;
		}
		const std::size_t close = close_of[i];
		const std::uint32_t first = units[i].start.line;
		const std::uint32_t last = units[close].start.line;
		const bool plain = std::ranges::all_of(std::views::iota(first, last + 1), [&](const std::uint32_t l) {
			return lex.line_start_modes[l] == syntax::lex_mode::normal;
		});
		const std::optional<std::vector<parameter_range>> arguments = plain ? argument_ranges(tokens, units, i, close) : std::nullopt;
		if (!arguments || !needs_wrap(i, close, *arguments)) {
			++i;
			continue;
		}
		std::vector<std::string> replacement = render_parenthesised(lines, units, *arguments, i, close, true, opts);
		const std::size_t span = last - first + 1;
		const auto same = [](const std::string& a, const std::string& b) {
			return trimmed(a) == trimmed(b);
		};
		if (std::ranges::equal(replacement, lines.subspan(first, span), same)) {
			++i;
			continue;
		}
		if (edits.empty() || first > edits.back().last_line) {
			edits.push_back({
				.first_line = first,
				.last_line = last,
				.replacement = std::move(replacement),
			});
		}
		i = close + 1;
	}

	std::ranges::reverse(edits);
	return edits;
}

auto gse::format::compute_templates(const std::span<const std::string> lines, const options&) -> std::vector<block_edit> {
	std::vector<std::string_view> views;
	views.reserve(lines.size());
	for (const std::string& l : lines) {
		views.emplace_back(l);
	}
	const syntax::lex_result lex = syntax::tokenize(views);
	const std::span<const syntax::token> tokens = lex.tokens;
	const std::vector<code_unit> units = flatten_units(tokens);

	std::vector<line_break> breaks;
	std::vector<std::size_t> nest;
	std::vector<std::size_t> open_of(units.size(), units.size());

	const auto declaration_scope = [&] {
		return nest.empty() || units[nest.back()].c == '{';
	};

	const auto plain = [&](const std::uint32_t line) {
		return lex.line_start_modes[line] == syntax::lex_mode::normal;
	};

	const auto closing_angle = [&](const std::size_t open) -> std::optional<std::size_t> {
		int depth = 0;
		for (std::size_t j = open; j < units.size(); ++j) {
			const char c = units[j].c;
			if (c == ';' || c == '{' || c == '}') {
				return std::nullopt;
			}
			if (opens_angle(tokens, units, j) || c == '(' || c == '[') {
				++depth;
			}
			else if ((closes_angle(units, j) || c == ')' || c == ']') && --depth == 0) {
				return c == '>' ? std::optional(j) : std::nullopt;
			}
		}
		return std::nullopt;
	};

	const auto constraint_end = [&](std::size_t j) -> std::optional<std::size_t> {
		while (j < units.size()) {
			if (units[j].c == '(') {
				int depth = 0;
				for (; j < units.size(); ++j) {
					const char c = units[j].c;
					if (c == ';' || c == '{' || c == '}') {
						return std::nullopt;
					}
					if (c == '(' || c == '[') {
						++depth;
					}
					else if ((c == ')' || c == ']') && --depth == 0) {
						break;
					}
				}
				if (j == units.size()) {
					return std::nullopt;
				}
				++j;
			}
			else {
				bool name = false;
				bool expects_word = true;
				while (j < units.size()) {
					if (expects_word && units[j].c == '\0' && !word_of(tokens, units[j]).empty()) {
						name = true;
						expects_word = false;
						++j;
					}
					else if (units[j].c == ':' && tokens[units[j].token].text == "::") {
						expects_word = true;
						j += 2;
					}
					else if (name && !expects_word && opens_angle(tokens, units, j)) {
						const std::optional<std::size_t> close = closing_angle(j);
						if (!close) {
							return std::nullopt;
						}
						j = *close + 1;
					}
					else {
						break;
					}
				}
				if (!name || (j < units.size() && (units[j].c == '(' || units[j].c == '<'))) {
					return std::nullopt;
				}
			}
			if (j >= units.size()) {
				return std::nullopt;
			}
			const std::string_view text = tokens[units[j].token].text;
			if (units[j].c != '\0' && (text == "&&" || text == "||")) {
				j += 2;
			}
			else if (const std::string_view word = word_of(tokens, units[j]); word == "and" || word == "or") {
				++j;
			}
			else {
				return j;
			}
		}
		return std::nullopt;
	};

	std::vector<bool> head_close(units.size(), false);

	for (std::size_t i = 0; i < units.size(); ++i) {
		const code_unit& unit = units[i];
		if (unit.c == '\0') {
			const std::string_view word = word_of(tokens, unit);
			if (word == "requires" && i > 0 && head_close[i - 1]) {
				const std::optional<std::size_t> end = constraint_end(i + 1);
				if (end && *end > i + 1) {
					const code_unit& last = units[*end - 1];
					const code_unit& next = units[*end];
					const bool comment = next.c == '\0' && is_comment(tokens[next.token].type);
					if (next.start.line == last.end.line && !comment && plain(last.end.line)) {
						breaks.push_back({
							.line = last.end.line,
							.from = last.end.column,
							.to = next.start.column,
							.split = true,
						});
					}
				}
				continue;
			}
			if (word == "template" && declaration_scope() && i + 1 < units.size() && opens_angle(tokens, units, i + 1)) {
				const char before = i > 0 ? units[i - 1].c : ';';
				const bool joined = i > 1 && units[i - 1].token == units[i - 2].token;
				const bool member = before == '.' || ((before == ':' || before == '>') && joined);
				const std::optional<std::size_t> close = member ? std::nullopt : closing_angle(i + 1);
				if (close) {
					const code_unit& angle = units[i + 1];
					const std::string_view gap = std::string_view(lines[unit.end.line]).substr(unit.end.column, angle.start.column - unit.end.column);
					if (angle.start.line == unit.end.line && gap != " " && plain(unit.end.line)) {
						breaks.push_back({
							.line = unit.end.line,
							.from = unit.end.column,
							.to = angle.start.column,
						});
					}
					head_close[*close] = true;
					const code_unit& end = units[*close];
					if (*close + 1 < units.size() && plain(end.end.line)) {
						const code_unit& next = units[*close + 1];
						const bool comment = next.c == '\0' && is_comment(tokens[next.token].type);
						if (next.start.line == end.end.line && !comment) {
							breaks.push_back({
								.line = end.end.line,
								.from = end.end.column,
								.to = next.start.column,
								.split = true,
							});
						}
					}
				}
			}
			else if (word == "requires" && declaration_scope() && i > 0) {
				std::size_t p = i - 1;
				if (const std::string_view qualifier = word_of(tokens, units[p]); (qualifier == "const" || qualifier == "noexcept") && p > 0) {
					--p;
				}
				const std::size_t open = units[p].c == ')' ? open_of[p] : units.size();
				const bool lambda = open == units.size() || (open > 0 && units[open - 1].c == ']');
				if (!lambda && units[i - 1].end.line == unit.start.line && plain(unit.start.line)) {
					breaks.push_back({
						.line = unit.start.line,
						.from = units[i - 1].end.column,
						.to = unit.start.column,
						.split = true,
					});
				}
			}
			continue;
		}
		if (unit.c == '(' || unit.c == '[' || unit.c == '{' || opens_angle(tokens, units, i)) {
			nest.push_back(i);
		}
		else if (closes_angle(units, i) && !nest.empty() && units[nest.back()].c == '<') {
			nest.pop_back();
		}
		else if (is_closer(unit.c)) {
			while (!nest.empty() && units[nest.back()].c == '<') {
				nest.pop_back();
			}
			if (nest.empty() || units[nest.back()].c != matching_opener(unit.c)) {
				return {};
			}
			open_of[i] = nest.back();
			nest.pop_back();
		}
	}

	return render_breaks(lines, breaks);
}

auto gse::format::compute_angle_lists(const std::span<const std::string> lines, const options& opts) -> std::vector<block_edit> {
	std::vector<std::string_view> views;
	views.reserve(lines.size());
	for (const std::string& l : lines) {
		views.emplace_back(l);
	}
	const syntax::lex_result lex = syntax::tokenize(views);
	const std::span<const syntax::token> tokens = lex.tokens;
	const std::vector<code_unit> units = flatten_units(tokens);
	const int width = std::max(1, opts.indent_width);

	const auto closing_angle = [&](const std::size_t open) -> std::optional<std::size_t> {
		std::vector<char> nest;
		for (std::size_t j = open; j < units.size(); ++j) {
			const char c = units[j].c;
			if (c == ';') {
				return std::nullopt;
			}
			if (opens_angle(tokens, units, j)) {
				nest.push_back('<');
			}
			else if (c == '(' || c == '[' || c == '{') {
				nest.push_back(c);
			}
			else if (closes_angle(units, j) && !nest.empty() && nest.back() == '<') {
				nest.pop_back();
				if (nest.empty()) {
					return j;
				}
			}
			else if (is_closer(c)) {
				while (!nest.empty() && nest.back() == '<') {
					nest.pop_back();
				}
				if (nest.empty() || nest.back() != matching_opener(c)) {
					return std::nullopt;
				}
				nest.pop_back();
			}
		}
		return std::nullopt;
	};

	const auto first_on_line = [&](const std::size_t i) {
		return i == 0 || units[i - 1].end.line != units[i].start.line;
	};

	const auto last_on_line = [&](const std::size_t i) {
		return i + 1 >= units.size() || units[i + 1].start.line != units[i].end.line;
	};

	const auto alias_open = [&](const std::size_t i) -> std::optional<std::size_t> {
		if (i + 3 >= units.size() || word_of(tokens, units[i + 1]).empty() || units[i + 2].c != '=') {
			return std::nullopt;
		}
		std::size_t j = i + 3;
		while (j < units.size() && (!word_of(tokens, units[j]).empty() || units[j].c == ':')) {
			++j;
		}
		if (j == i + 3 || j >= units.size() || !opens_angle(tokens, units, j)) {
			return std::nullopt;
		}
		return j;
	};

	const auto template_open = [&](const std::size_t i) -> std::optional<std::size_t> {
		if (i + 1 < units.size() && opens_angle(tokens, units, i + 1)) {
			return i + 1;
		}
		return std::nullopt;
	};

	std::vector<block_edit> edits;
	for (std::size_t i = 0; i < units.size(); ++i) {
		const std::string_view word = word_of(tokens, units[i]);
		const bool alias = word == "using";
		if ((!alias && word != "template") || !first_on_line(i)) {
			continue;
		}
		const std::uint32_t line = units[i].start.line;
		if (lex.line_start_modes[line] != syntax::lex_mode::normal || visual_width(lines[line], width) <= opts.column_limit) {
			continue;
		}
		const std::optional<std::size_t> open = alias ? alias_open(i) : template_open(i);
		const std::optional<std::size_t> close = open ? closing_angle(*open) : std::nullopt;
		if (!close || units[*close].start.line != line) {
			continue;
		}
		const std::size_t end = alias ? *close + 1 : *close;
		if (end >= units.size() || (alias && units[end].c != ';') || !last_on_line(end)) {
			continue;
		}
		const std::optional<std::vector<parameter_range>> arguments = argument_ranges(tokens, units, *open, *close);
		if (!arguments) {
			continue;
		}
		edits.push_back({
			.first_line = line,
			.last_line = line,
			.replacement = render_parenthesised(lines, units, *arguments, *open, *close, true, opts),
		});
	}

	std::ranges::reverse(edits);
	return edits;
}

auto gse::format::compute_case_bodies(const std::span<const std::string> lines, const options&) -> std::vector<block_edit> {
	std::vector<std::string_view> views;
	views.reserve(lines.size());
	for (const std::string& l : lines) {
		views.emplace_back(l);
	}
	const syntax::lex_result lex = syntax::tokenize(views);
	const std::span<const syntax::token> tokens = lex.tokens;
	const std::vector<code_unit> units = flatten_units(tokens);

	std::vector<line_break> breaks;
	std::vector<bool> switch_scopes;
	bool switch_pending = false;

	const auto joined_colon = [&](const std::size_t j) {
		return (j > 0 && units[j - 1].c == ':' && units[j - 1].token == units[j].token) || (j + 1 < units.size() && units[j + 1].c == ':' && units[j + 1].token == units[j].token);
	};

	const auto label_end = [&](const std::size_t from) -> std::optional<std::size_t> {
		int depth = 0;
		int ternary = 0;
		for (std::size_t j = from; j < units.size(); ++j) {
			const char c = units[j].c;
			if (c == ';' || c == '{' || c == '}') {
				return std::nullopt;
			}
			if (c == '(' || c == '[') {
				++depth;
			}
			else if (c == ')' || c == ']') {
				--depth;
			}
			else if (c == '?') {
				++ternary;
			}
			else if (c == ':' && depth == 0 && !joined_colon(j)) {
				if (ternary == 0) {
					return j;
				}
				--ternary;
			}
		}
		return std::nullopt;
	};

	for (std::size_t i = 0; i < units.size(); ++i) {
		const code_unit& unit = units[i];
		if (unit.c == '\0') {
			const std::string_view word = word_of(tokens, unit);
			if (word == "switch") {
				switch_pending = true;
			}
			else if (is_label_keyword(word) && !switch_scopes.empty() && switch_scopes.back()) {
				const std::optional<std::size_t> colon = label_end(i + 1);
				if (!colon || *colon + 1 >= units.size()) {
					continue;
				}
				const code_unit& end = units[*colon];
				const code_unit& next = units[*colon + 1];
				const bool comment = next.c == '\0' && is_comment(tokens[next.token].type);
				if (next.start.line == end.end.line && next.c != '{' && !comment && lex.line_start_modes[end.end.line] == syntax::lex_mode::normal) {
					breaks.push_back({
						.line = end.end.line,
						.from = end.end.column,
						.to = next.start.column,
						.split = true,
					});
				}
				i = *colon;
			}
			continue;
		}
		if (unit.c == '{') {
			switch_scopes.push_back(switch_pending && i > 0 && units[i - 1].c == ')');
			switch_pending = false;
		}
		else if (unit.c == '}') {
			if (switch_scopes.empty()) {
				return {};
			}
			switch_scopes.pop_back();
		}
		else if (unit.c == ';') {
			switch_pending = false;
		}
	}

	return render_breaks(lines, breaks);
}

auto gse::format::compute_else_breaks(const std::span<const std::string> lines, const options&) -> std::vector<block_edit> {
	std::vector<std::string_view> views;
	views.reserve(lines.size());
	for (const std::string& l : lines) {
		views.emplace_back(l);
	}
	const syntax::lex_result lex = syntax::tokenize(views);
	const std::span<const syntax::token> tokens = lex.tokens;
	const std::vector<code_unit> units = flatten_units(tokens);

	std::vector<line_break> breaks;
	for (std::size_t i = 0; i + 1 < units.size(); ++i) {
		const code_unit& close = units[i];
		const code_unit& next = units[i + 1];
		if (close.c == '}' && next.c == '\0' && word_of(tokens, next) == "else" && next.start.line == close.end.line && lex.line_start_modes[close.end.line] == syntax::lex_mode::normal) {
			breaks.push_back({
				.line = close.end.line,
				.from = close.end.column,
				.to = next.start.column,
				.split = true,
			});
		}
	}

	return render_breaks(lines, breaks);
}

auto gse::format::compute_statement_breaks(const std::span<const std::string> lines, const options&) -> std::vector<block_edit> {
	std::vector<std::string_view> views;
	views.reserve(lines.size());
	for (const std::string& l : lines) {
		views.emplace_back(l);
	}
	const syntax::lex_result lex = syntax::tokenize(views);
	const std::span<const syntax::token> tokens = lex.tokens;
	const std::vector<code_unit> units = flatten_units(tokens);

	enum class block_kind {
		declaration,
		statement,
		other,
	};

	struct pending_break {
		line_break at;
		bool closes = false;
	};

	struct frame {
		char c = '\0';
		block_kind kind = block_kind::other;
		std::size_t open = 0;
		bool annotated = false;
		std::vector<pending_break> pending;
	};

	const auto classify = [&](const std::size_t open, const block_kind parent) -> block_kind {
		int depth = 0;
		bool called = false;
		bool captured = false;
		bool assigned = false;
		for (std::size_t j = open; j-- > 0;) {
			const code_unit& unit = units[j];
			if (unit.c == ')' || unit.c == ']') {
				if (depth == 0 && unit.c == ')') {
					called = true;
				}
				++depth;
				continue;
			}
			if (unit.c == '(' || unit.c == '[') {
				if (depth == 0) {
					break;
				}
				--depth;
				if (depth == 0 && unit.c == '[' && units[j + 1].c != '[') {
					captured = true;
				}
				if (depth == 0 && unit.c == '(' && j > 0 && word_of(tokens, units[j - 1]) == "requires") {
					return block_kind::other;
				}
				continue;
			}
			if (depth > 0) {
				continue;
			}
			if (unit.c == ';' || unit.c == '{' || unit.c == '}') {
				break;
			}
			if (unit.c == '=') {
				assigned = true;
			}
			else if (unit.c == '\0') {
				const std::string_view word = word_of(tokens, unit);
				if (word == "namespace" || word == "struct" || word == "class" || word == "union" || word == "extern" || word == "export") {
					return parent == block_kind::statement ? block_kind::other : block_kind::declaration;
				}
				if (word == "enum" || word == "requires" || word == "concept" || word == "return" || word == "co_return" || word == "co_yield" || word == "throw") {
					return block_kind::other;
				}
			}
		}
		if (captured) {
			return block_kind::other;
		}
		if (parent == block_kind::declaration) {
			return called ? block_kind::statement : block_kind::other;
		}
		const code_unit& previous = units[open - 1];
		const std::string_view keyword = previous.c == '\0' ? word_of(tokens, previous) : std::string_view();
		const bool opens_statement = previous.c == ')' || previous.c == '{' || previous.c == '}' || previous.c == ';' || previous.c == ':' || keyword == "else" || keyword == "do" || keyword == "try";
		return assigned || !opens_statement ? block_kind::other : block_kind::statement;
	};

	const auto breakable = [&](const std::size_t at) {
		return at + 1 < units.size() && units[at + 1].start.line == units[at].end.line && lex.line_start_modes[units[at].end.line] == syntax::lex_mode::normal;
	};

	const auto break_after = [&](const std::size_t at) -> line_break {
		return {
			.line = units[at].end.line,
			.from = units[at].end.column,
			.to = units[at + 1].start.column,
			.split = true,
		};
	};

	std::vector<line_break> breaks;
	std::vector<frame> stack;
	stack.push_back({
		.kind = block_kind::declaration,
	});

	for (std::size_t i = 0; i < units.size(); ++i) {
		const code_unit& unit = units[i];
		frame& top = stack.back();
		if (unit.c == '\0') {
			const syntax::token_type type = tokens[unit.token].type;
			if (is_comment(type) || type == syntax::token_type::preprocessor) {
				top.annotated = true;
			}
			continue;
		}
		if (unit.c == '(' || unit.c == '[') {
			stack.push_back({
				.c = unit.c,
			});
			continue;
		}
		if (unit.c == '{') {
			const block_kind parent = top.c == '{' || stack.size() == 1 ? top.kind : block_kind::other;
			const block_kind kind = parent == block_kind::other ? block_kind::other : classify(i, parent);
			stack.push_back({
				.c = '{',
				.kind = kind,
				.open = i,
			});
			continue;
		}
		if (unit.c == ')' || unit.c == ']') {
			if (stack.size() == 1 || stack.back().c != (unit.c == ')' ? '(' : '[')) {
				return {};
			}
			stack.pop_back();
			continue;
		}
		if (unit.c == '}') {
			if (stack.size() == 1 || top.c != '{') {
				return {};
			}
			frame closed = std::move(top);
			stack.pop_back();
			const bool several = std::ranges::any_of(closed.pending, [](const pending_break& p) {
				return !p.closes;
			});
			if (closed.kind == block_kind::statement && several && !closed.annotated) {
				if (breakable(closed.open)) {
					breaks.push_back(break_after(closed.open));
				}
				for (const pending_break& p : closed.pending) {
					breaks.push_back(p.at);
				}
			}
			frame& parent = stack.back();
			if (closed.kind == block_kind::statement && parent.c == '{' && parent.kind == block_kind::statement && breakable(i)) {
				const code_unit& next = units[i + 1];
				const std::string_view word = next.c == '\0' ? word_of(tokens, next) : std::string_view();
				const bool continues = next.c == ';' || next.c == ',' || next.c == ')' || next.c == ']' || word == "else" || word == "while" || word == "catch";
				const bool comment = next.c == '\0' && is_comment(tokens[next.token].type);
				if (!continues && !comment) {
					parent.pending.push_back({
						.at = break_after(i),
						.closes = next.c == '}',
					});
				}
			}
			continue;
		}
		if (unit.c == ';' && top.c == '{' && top.kind == block_kind::statement && breakable(i)) {
			const code_unit& next = units[i + 1];
			if (next.c == '\0' && is_comment(tokens[next.token].type)) {
				continue;
			}
			top.pending.push_back({
				.at = break_after(i),
				.closes = next.c == '}',
			});
		}
	}

	return render_breaks(lines, breaks);
}

auto gse::format::compute_control_headers(const std::span<const std::string> lines, const options&) -> std::vector<block_edit> {
	std::vector<std::string_view> views;
	views.reserve(lines.size());
	for (const std::string& l : lines) {
		views.emplace_back(l);
	}
	const syntax::lex_result lex = syntax::tokenize(views);
	const std::span<const syntax::token> tokens = lex.tokens;
	const std::vector<code_unit> units = flatten_units(tokens);

	const auto find_close = [&](const std::size_t open) -> std::optional<std::size_t> {
		std::vector<std::uint32_t> brace_lines;
		int depth = 0;
		for (std::size_t j = open; j < units.size(); ++j) {
			const code_unit& unit = units[j];
			if (unit.c == '\0') {
				const syntax::token_type type = tokens[unit.token].type;
				if (is_comment(type) || type == syntax::token_type::preprocessor) {
					return std::nullopt;
				}
			}
			else if (unit.c == '(' || unit.c == '[') {
				++depth;
			}
			else if (unit.c == '{') {
				brace_lines.push_back(unit.start.line);
			}
			else if (unit.c == '}') {
				if (brace_lines.empty() || brace_lines.back() != unit.start.line) {
					return std::nullopt;
				}
				brace_lines.pop_back();
			}
			else if (unit.c == ')' || unit.c == ']') {
				if (--depth == 0) {
					return unit.c == ')' && brace_lines.empty() ? std::optional(j) : std::nullopt;
				}
			}
		}
		return std::nullopt;
	};

	std::vector<block_edit> edits;
	std::optional<std::uint32_t> consumed;
	for (std::size_t i = 0; i < units.size(); ++i) {
		if (!opens_control_header(tokens, units, i)) {
			continue;
		}
		const std::uint32_t first = units[i].start.line;
		if (consumed && first <= *consumed) {
			continue;
		}
		const std::optional<std::size_t> close = find_close(i);
		if (!close) {
			continue;
		}
		const std::uint32_t last = units[*close].start.line;
		if (last == first || lex.line_start_modes[first] != syntax::lex_mode::normal) {
			continue;
		}
		bool normal = true;
		for (std::uint32_t l = first + 1; l <= last; ++l) {
			normal = normal && lex.line_start_modes[l] == syntax::lex_mode::normal;
		}
		if (!normal) {
			continue;
		}
		edits.push_back({
			.first_line = first,
			.last_line = last,
			.replacement = { joined_text(lines, { .line = first }, { .line = last, .column = static_cast<std::uint32_t>(lines[last].size()) }) },
		});
		consumed = last;
	}
	std::ranges::reverse(edits);
	return edits;
}

auto gse::format::joined_text(const std::span<const std::string> lines, const source_position from, const source_position to) -> std::string {
	std::string joined;
	for (std::uint32_t l = from.line; l <= to.line; ++l) {
		std::string_view text(lines[l]);
		if (l == to.line) {
			text = text.substr(0, to.column);
		}
		if (l == from.line) {
			joined = text.substr(from.column);
			continue;
		}
		joined.erase(joined.find_last_not_of(" \t\r") + 1);
		const std::string_view rest = text.substr(leading_whitespace(text).size());
		if (rest.empty()) {
			continue;
		}
		if (joined.back() != '(' && joined.back() != '[' && !joined.ends_with("::") && rest.front() != ')' && rest.front() != ']') {
			joined += ' ';
		}
		joined += rest;
	}
	return joined;
}

auto gse::format::link_brackets(const std::span<const code_unit> units) -> std::optional<bracket_links> {
	bracket_links links{
		.match = std::vector<std::size_t>(units.size(), no_unit),
		.parent = std::vector<std::size_t>(units.size(), no_unit),
	};
	std::vector<std::size_t> stack;
	for (std::size_t i = 0; i < units.size(); ++i) {
		const char c = units[i].c;
		if (is_closer(c)) {
			if (stack.empty() || units[stack.back()].c != matching_opener(c)) {
				return std::nullopt;
			}
			links.match[i] = stack.back();
			links.match[stack.back()] = i;
			stack.pop_back();
		}
		if (!stack.empty()) {
			links.parent[i] = stack.back();
		}
		if (is_opener(c)) {
			stack.push_back(i);
		}
	}
	if (!stack.empty()) {
		return std::nullopt;
	}
	return links;
}

auto gse::format::single_colon(const std::span<const code_unit> units, const std::size_t index) -> bool {
	if (units[index].c != ':') {
		return false;
	}
	const bool after = index > 0 && units[index - 1].c == ':' && units[index - 1].token == units[index].token;
	const bool before = index + 1 < units.size() && units[index + 1].c == ':' && units[index + 1].token == units[index].token;
	return !after && !before;
}

auto gse::format::ternary_spans(const std::span<const syntax::token> tokens, const std::span<const code_unit> units, const bracket_links& links) -> std::vector<ternary_span> {
	static constexpr std::array<std::string_view, 7> boundary_words{
		"return", "co_return", "co_yield", "case", "throw", "else", "do",
	};

	const auto assigns = [&](const std::size_t j) {
		if (units[j].c != '=' || (j + 1 < units.size() && units[j + 1].c == '=' && units[j + 1].token == units[j].token)) {
			return false;
		}
		if (j == 0 || units[j - 1].token != units[j].token) {
			return true;
		}
		const char previous = units[j - 1].c;
		return previous != '=' && previous != '!' && previous != '<' && previous != '>';
	};

	const auto stops = [&](const std::size_t j) {
		if (units[j].c != '\0') {
			return false;
		}
		const syntax::token_type type = tokens[units[j].token].type;
		return is_comment(type) || type == syntax::token_type::preprocessor;
	};

	std::vector<ternary_span> spans;
	for (std::size_t i = 0; i + 1 < units.size(); ++i) {
		if (units[i].c != '?' || units[i + 1].c == ':') {
			continue;
		}

		std::optional<std::size_t> colon;
		int pending = 1;
		for (std::size_t j = i + 1; j < units.size() && !colon; ++j) {
			const char c = units[j].c;
			if (is_opener(c)) {
				j = links.match[j];
			}
			else if (is_closer(c) || c == ';' || c == ',' || (c == '\0' && tokens[units[j].token].type == syntax::token_type::preprocessor)) {
				break;
			}
			else if (c == '?') {
				++pending;
			}
			else if (single_colon(units, j)) {
				--pending;
				if (pending == 0) {
					colon = j;
				}
			}
		}
		if (!colon) {
			continue;
		}

		std::size_t end = *colon;
		int nested = 0;
		for (std::size_t j = *colon + 1; j < units.size(); ++j) {
			const char c = units[j].c;
			if (is_opener(c)) {
				j = links.match[j];
			}
			else if (is_closer(c) || c == ';' || c == ',') {
				break;
			}
			else if (c == '\0' && stops(j)) {
				if (tokens[units[j].token].type == syntax::token_type::preprocessor) {
					break;
				}
				continue;
			}
			else if (c == '?') {
				++nested;
			}
			else if (single_colon(units, j)) {
				if (nested == 0) {
					break;
				}
				--nested;
			}
			end = j;
		}
		if (end == *colon) {
			continue;
		}

		std::size_t start = i;
		while (start > 0) {
			const std::size_t b = start - 1;
			const code_unit& unit = units[b];
			if (unit.c == ')' || unit.c == ']') {
				start = links.match[b];
				continue;
			}
			if (unit.c == '}') {
				const std::size_t open = links.match[b];
				const bool braced = open > 0 && units[open].start.line == unit.start.line && (units[open - 1].c == '>' || (!word_of(tokens, units[open - 1]).empty() && !std::ranges::contains(boundary_words, tokens[units[open - 1].token].text)));
				if (!braced) {
					break;
				}
				start = open;
				continue;
			}
			if (unit.c == '\0') {
				if (stops(b) || std::ranges::contains(boundary_words, tokens[unit.token].text)) {
					break;
				}
			}
			else if (is_opener(unit.c) || unit.c == ';' || unit.c == ',' || unit.c == '?' || single_colon(units, b) || assigns(b)) {
				break;
			}
			start = b;
		}
		if (start == i) {
			continue;
		}

		spans.push_back({
			.start = start,
			.question = i,
			.colon = *colon,
			.end = end,
		});
	}
	return spans;
}

auto gse::format::joinable_ternary(const syntax::lex_result& lex, const std::span<const code_unit> units, const bracket_links& links, const ternary_span& span) -> bool {
	const std::uint32_t first = units[span.start].start.line;
	const std::uint32_t last = units[span.end].end.line;
	for (std::uint32_t l = first; l <= last; ++l) {
		if (lex.line_start_modes[l] != syntax::lex_mode::normal) {
			return false;
		}
	}
	for (std::size_t j = span.start; j <= span.end; ++j) {
		const code_unit& unit = units[j];
		if (unit.c == '\0') {
			const syntax::token_type type = lex.tokens[unit.token].type;
			if (is_comment(type) || type == syntax::token_type::preprocessor) {
				return false;
			}
		}
		else if (unit.c == '{' && units[links.match[j]].start.line != unit.start.line) {
			return false;
		}
	}
	return true;
}

auto gse::format::in_ternaries(const syntax::lex_result& lex, const std::span<const code_unit> units, const bracket_links& links) -> std::vector<bool> {
	std::vector<bool> marked(units.size(), false);
	for (const ternary_span& span : ternary_spans(lex.tokens, units, links)) {
		if (joinable_ternary(lex, units, links, span)) {
			std::fill_n(marked.begin() + static_cast<std::ptrdiff_t>(span.start), span.end - span.start + 1, true);
		}
	}
	return marked;
}

auto gse::format::compute_ternaries(const std::span<const std::string> lines, const options& opts) -> std::vector<block_edit> {
	std::vector<std::string_view> views;
	views.reserve(lines.size());
	for (const std::string& l : lines) {
		views.emplace_back(l);
	}
	const syntax::lex_result lex = syntax::tokenize(views);
	const std::span<const syntax::token> tokens = lex.tokens;
	const std::vector<code_unit> units = flatten_units(tokens);
	const std::optional<bracket_links> links = link_brackets(units);
	if (!links) {
		return {};
	}

	const auto source_of = [&](const std::size_t from, const std::size_t to) {
		return joined_text(lines, units[from].start, units[to].end);
	};

	const auto starts_line = [&](const std::size_t index) {
		return index == 0 || units[index - 1].end.line != units[index].start.line;
	};

	const auto ends_line = [&](const std::size_t index) {
		return index + 1 == units.size() || units[index + 1].start.line != units[index].end.line;
	};

	const auto trailing_return = [&](const std::size_t brace) {
		std::size_t k = brace;
		while (k > 0) {
			const std::size_t b = k - 1;
			const code_unit& unit = units[b];
			if (unit.c == ')' || unit.c == ']') {
				k = links->match[b];
				continue;
			}
			if (unit.c == '>' && b > 0 && units[b - 1].c == '-' && units[b - 1].token == unit.token) {
				return std::ranges::none_of(std::views::iota(b + 1, brace), [&](const std::size_t t) {
					return word_of(tokens, units[t]) == "auto";
				});
			}
			if (unit.c == '\0' ? is_comment(tokens[unit.token].type) || tokens[unit.token].type == syntax::token_type::preprocessor : is_opener(unit.c) || unit.c == '}' || unit.c == ';' || unit.c == ',' || unit.c == '=') {
				return false;
			}
			k = b;
		}
		return false;
	};

	const auto explicit_return = [&](std::size_t brace) {
		while (brace != no_unit && brace > 0 && units[brace].c == '{') {
			const std::size_t before = brace - 1;
			const code_unit& previous = units[before];
			const std::string_view word = word_of(tokens, previous);
			const std::size_t open = previous.c == ')' ? links->match[before] : no_unit;
			const bool control = open != no_unit && (opens_control_header(tokens, units, open) || (open > 0 && word_of(tokens, units[open - 1]) == "catch"));
			const bool block = previous.c == ';' || previous.c == '{' || previous.c == '}' || single_colon(units, before) || word == "else" || word == "do" || word == "try";
			if (!control && !block) {
				return trailing_return(brace);
			}
			brace = links->parent[brace];
		}
		return false;
	};

	const auto assignment_target = [&](const std::size_t assign) -> std::optional<std::size_t> {
		if (units[assign].c != '=' || tokens[units[assign].token].text != "=") {
			return std::nullopt;
		}
		bool want_name = true;
		std::size_t k = assign;
		while (k > 0) {
			const std::size_t b = k - 1;
			const code_unit& unit = units[b];
			if (want_name) {
				if (unit.c == ']') {
					k = links->match[b];
					continue;
				}
				if (word_of(tokens, unit).empty()) {
					return std::nullopt;
				}
				want_name = false;
				k = b;
				continue;
			}
			if (unit.c == '.') {
				want_name = true;
				k = b;
				continue;
			}
			const bool joined = b > 0 && units[b - 1].token == unit.token;
			if (joined && ((unit.c == '>' && units[b - 1].c == '-') || (unit.c == ':' && units[b - 1].c == ':'))) {
				want_name = true;
				k = b - 1;
				continue;
			}
			return k;
		}
		return std::nullopt;
	};

	const int width = std::max(1, opts.indent_width);

	const auto rewrite = [&](const ternary_span& span) -> std::optional<block_edit> {
		const std::size_t semicolon = span.end + 1;
		if (span.start == 0 || semicolon >= units.size() || units[semicolon].c != ';' || !ends_line(semicolon)) {
			return std::nullopt;
		}
		const std::size_t head = span.start - 1;
		const bool returns = word_of(tokens, units[head]) == "return";
		const std::optional<std::size_t> statement = returns ? std::optional(head) : assignment_target(head);
		if (!statement || *statement == 0 || !starts_line(*statement)) {
			return std::nullopt;
		}
		const std::size_t before = *statement - 1;
		const char previous = units[before].c;
		if (previous != ';' && previous != '{' && previous != '}' && !single_colon(units, before)) {
			return std::nullopt;
		}
		const std::size_t scope = links->parent[*statement];
		if (scope == no_unit || units[scope].c != '{' || (returns && !explicit_return(scope))) {
			return std::nullopt;
		}

		const std::uint32_t first = units[*statement].start.line;
		const std::uint32_t last = units[semicolon].end.line;
		const std::string flat = joined_text(lines, { .line = first }, { .line = last, .column = static_cast<std::uint32_t>(lines[last].size()) });
		if (first == last && visual_width(flat, width) <= opts.column_limit) {
			return std::nullopt;
		}

		const bool wrapped = units[span.start].c == '(' && links->match[span.start] == span.question - 1;
		const std::string condition = wrapped ? source_of(span.start + 1, span.question - 2) : source_of(span.start, span.question - 1);
		const std::string target = returns ? std::string("return ") : source_of(*statement, head - 1) + " = ";
		const int base = indent_of(leading_whitespace(lines[first]), width);
		const std::string outer = make_indent(base, width, opts);
		const std::string inner = make_indent(base + 1, width, opts);

		std::vector<std::string> out{
			outer + "if (" + condition + ") {",
			inner + target + source_of(span.question + 1, span.colon - 1) + ";",
			outer + "}",
		};
		const std::string other = target + source_of(span.colon + 1, span.end) + ";";
		if (returns) {
			out.push_back(outer + other);
		}
		else {
			out.push_back(outer + "else {");
			out.push_back(inner + other);
			out.push_back(outer + "}");
		}
		return block_edit{
			.first_line = first,
			.last_line = last,
			.replacement = std::move(out),
		};
	};

	std::vector<block_edit> edits;
	std::optional<std::uint32_t> consumed;
	for (const ternary_span& span : ternary_spans(tokens, units, *links)) {
		const std::uint32_t first = units[span.start].start.line;
		const std::uint32_t last = units[span.end].end.line;
		if ((consumed && first <= *consumed) || !joinable_ternary(lex, units, *links, span)) {
			continue;
		}
		if (std::optional<block_edit> statement = rewrite(span)) {
			if (consumed && statement->first_line <= *consumed) {
				continue;
			}
			consumed = statement->last_line;
			edits.push_back(std::move(*statement));
			continue;
		}
		if (first == last) {
			continue;
		}
		edits.push_back({
			.first_line = first,
			.last_line = last,
			.replacement = { joined_text(lines, { .line = first }, { .line = last, .column = static_cast<std::uint32_t>(lines[last].size()) }) },
		});
		consumed = last;
	}
	std::ranges::reverse(edits);
	return edits;
}

auto gse::format::binary_logical(const std::span<const syntax::token> tokens, const std::span<const code_unit> units, const std::size_t index) -> bool {
	if (index == 0 || index + 1 >= units.size()) {
		return false;
	}
	const code_unit& unit = units[index];
	const std::string_view text = tokens[unit.token].text;
	const bool symbol = unit.c != '\0' && (text == "&&" || text == "||") && units[index + 1].token == unit.token;
	const bool word = word_of(tokens, unit) == "and" || word_of(tokens, unit) == "or";
	if (!symbol && !word) {
		return false;
	}
	const std::size_t after = symbol ? index + 2 : index + 1;
	if (after >= units.size()) {
		return false;
	}
	const code_unit& left = units[index - 1];
	const code_unit& right = units[after];
	const auto operand = [&](const code_unit& u) {
		return u.c == '\0' && !is_comment(tokens[u.token].type) && tokens[u.token].type != syntax::token_type::preprocessor;
	};
	const bool ends = operand(left) || left.c == ')' || left.c == ']' || left.c == '>' || left.c == '}';
	const bool begins = operand(right) || right.c == '(' || right.c == '!' || right.c == '[' || right.c == '~';
	return ends && begins;
}

auto gse::format::binary_arithmetic(const std::span<const std::string> lines, const std::span<const syntax::token> tokens, const std::span<const code_unit> units, const std::size_t index) -> bool {
	if (index == 0 || index >= units.size()) {
		return false;
	}
	const code_unit& unit = units[index];
	if (unit.c == '\0' || units[index - 1].token == unit.token) {
		return false;
	}
	const std::string_view text = tokens[unit.token].text;
	constexpr std::array operators = {
		std::string_view("+"), std::string_view("-"), std::string_view("*"), std::string_view("/"), std::string_view("%"),
		std::string_view("|"), std::string_view("&"), std::string_view("^"),
		std::string_view("=="), std::string_view("!="), std::string_view("<="), std::string_view(">="), std::string_view("<=>"),
	};
	if (std::ranges::find(operators, text) == operators.end()) {
		return false;
	}
	const std::size_t after = index + text.size();
	if (after >= units.size()) {
		return false;
	}
	const code_unit& left = units[index - 1];
	const code_unit& right = units[after];
	const bool line_start = left.end.line != unit.start.line;
	if (line_start && (text == "-" || text == "*" || text == "&")) {
		return false;
	}
	if (text == "|") {
		const auto pipeline = [&](const std::uint32_t line) {
			return lines[line].contains("views::") || lines[line].contains("ranges::");
		};
		if (pipeline(left.end.line) || pipeline(right.start.line)) {
			return false;
		}
	}
	const auto operand = [&](const code_unit& u) {
		return u.c == '\0' && !is_comment(tokens[u.token].type) && tokens[u.token].type != syntax::token_type::preprocessor;
	};
	const bool ends = operand(left) || left.c == ')' || left.c == ']';
	const bool begins = operand(right) || right.c == '(' || right.c == '!' || right.c == '~';
	return ends && begins;
}

auto gse::format::continued_assignment(const std::span<const syntax::token> tokens, const std::span<const code_unit> units, const std::size_t index) -> bool {
	if (index == 0 || index + 1 >= units.size()) {
		return false;
	}
	const code_unit& unit = units[index];
	if (unit.c != '=' || tokens[unit.token].text != "=") {
		return false;
	}
	const code_unit& left = units[index - 1];
	const code_unit& right = units[index + 1];
	if (right.start.line == unit.end.line || left.end.line != unit.start.line) {
		return false;
	}
	if (right.c == '\0') {
		const syntax::token_type type = tokens[right.token].type;
		return !is_comment(type) && type != syntax::token_type::preprocessor && type != syntax::token_type::string;
	}
	return true;
}

auto gse::format::split_qualifier(const std::span<const syntax::token> tokens, const std::span<const code_unit> units, const std::size_t index) -> bool {
	if (index == 0 || index + 2 >= units.size()) {
		return false;
	}
	const code_unit& unit = units[index];
	if (unit.c != ':' || tokens[unit.token].text != "::" || units[index - 1].token == unit.token) {
		return false;
	}
	const code_unit& left = units[index - 1];
	const code_unit& right = units[index + 2];
	if (right.start.line == unit.end.line || left.end.line != unit.start.line) {
		return false;
	}
	const bool name_left = left.c == '>' || (left.c == '\0' && tokens[left.token].type == syntax::token_type::identifier);
	const bool name_right = right.c == '\0' && tokens[right.token].type == syntax::token_type::identifier;
	return name_left && name_right;
}

auto gse::format::trailing_pipe(const std::span<const std::string> lines, const std::span<const syntax::token> tokens, const std::span<const code_unit> units, const std::size_t index) -> bool {
	if (index == 0 || index + 1 >= units.size()) {
		return false;
	}
	const code_unit& unit = units[index];
	if (unit.c != '|' || tokens[unit.token].text != "|" || units[index - 1].token == unit.token) {
		return false;
	}
	const code_unit& left = units[index - 1];
	const code_unit& right = units[index + 1];
	if (left.end.line != unit.start.line || right.start.line == unit.end.line) {
		return false;
	}
	const auto pipeline = [&](const std::uint32_t line) {
		return lines[line].contains("views::") || lines[line].contains("ranges::");
	};
	if (!pipeline(left.end.line) && !pipeline(right.start.line)) {
		return false;
	}
	const auto operand = [&](const code_unit& u) {
		return u.c == '\0' && !is_comment(tokens[u.token].type) && tokens[u.token].type != syntax::token_type::preprocessor;
	};
	const bool ends = operand(left) || left.c == ')' || left.c == ']';
	const bool begins = operand(right) || right.c == '(';
	return ends && begins;
}

auto gse::format::in_chains(const std::span<const syntax::token> tokens, const std::span<const code_unit> units, const bracket_links& links) -> std::vector<bool> {
	std::vector<bool> marked(units.size(), false);
	for (std::size_t k = 0; k < units.size(); ++k) {
		if (!binary_logical(tokens, units, k)) {
			continue;
		}
		const std::size_t scope = links.parent[k];
		const std::uint32_t line = units[k].start.line;
		const auto mark = [&](const std::size_t i) {
			if (units[i].c != '(') {
				return;
			}
			for (std::size_t p = links.parent[i]; ; p = links.parent[p]) {
				if (p == scope) {
					marked[i] = true;
					return;
				}
				if (p == no_unit) {
					return;
				}
			}
		};
		for (std::size_t i = k; i > 0 && units[i - 1].start.line == line; --i) {
			mark(i - 1);
		}
		for (std::size_t i = k + 1; i < units.size() && units[i].start.line == line; ++i) {
			mark(i);
		}
	}
	return marked;
}

auto gse::format::compute_chains(const std::span<const std::string> lines, const options&) -> std::vector<block_edit> {
	std::vector<std::string_view> views;
	views.reserve(lines.size());
	for (const std::string& l : lines) {
		views.emplace_back(l);
	}
	const syntax::lex_result lex = syntax::tokenize(views);
	const std::span<const syntax::token> tokens = lex.tokens;
	const std::vector<code_unit> units = flatten_units(tokens);
	const std::optional<bracket_links> links = link_brackets(units);
	if (!links) {
		return {};
	}

	const auto in_control_header = [&](const std::size_t index) {
		for (std::size_t p = links->parent[index]; p != no_unit; p = links->parent[p]) {
			if (opens_control_header(tokens, units, p)) {
				return true;
			}
		}
		return false;
	};

	const auto value_opener = [&](const std::uint32_t line) -> std::size_t {
		std::size_t open = no_unit;
		for (std::size_t j = 0; j < units.size() && units[j].start.line <= line; ++j) {
			if (units[j].start.line != line) {
				continue;
			}
			if (open != no_unit) {
				return no_unit;
			}
			const code_unit& unit = units[j];
			if (unit.c == '{') {
				if (units[links->match[j]].start.line == line) {
					return no_unit;
				}
				open = j;
				continue;
			}
			const bool name = unit.c == '\0' && tokens[unit.token].type == syntax::token_type::identifier;
			if (!name && unit.c != ':' && unit.c != '<' && unit.c != '>' && unit.c != ',') {
				return no_unit;
			}
		}
		return open;
	};

	const auto joinable = [&](const std::size_t around, const std::uint32_t first, const std::uint32_t last, const std::size_t allowed = no_unit) {
		for (std::uint32_t l = first; l <= last; ++l) {
			if (lex.line_start_modes[l] != syntax::lex_mode::normal) {
				return false;
			}
		}
		std::size_t from = around;
		while (from > 0 && units[from - 1].end.line >= first) {
			--from;
		}
		for (std::size_t j = from; j < units.size() && units[j].start.line <= last; ++j) {
			const code_unit& unit = units[j];
			if (unit.c == '\0') {
				const syntax::token_type type = tokens[unit.token].type;
				if (is_comment(type) || type == syntax::token_type::preprocessor) {
					return false;
				}
			}
			else if (unit.c == '{' && j != allowed && units[links->match[j]].start.line != unit.start.line) {
				return false;
			}
		}
		return true;
	};

	std::vector<block_edit> edits;
	std::optional<std::uint32_t> consumed;
	for (std::size_t k = 0; k < units.size(); ++k) {
		if (trailing_pipe(lines, tokens, units, k) && !in_control_header(k)) {
			const std::uint32_t first = units[k].start.line;
			const std::uint32_t last = units[k + 1].start.line;
			if (last != first + 1 || (consumed && first <= *consumed) || !joinable(k, first, last)) {
				continue;
			}
			std::string head = lines[first].substr(0, units[k].start.column);
			head.erase(head.find_last_not_of(" \t") + 1);
			const std::string_view next(lines[last]);
			const std::string_view indent = leading_whitespace(next);
			edits.push_back({
				.first_line = first,
				.last_line = last,
				.replacement = { std::move(head), std::string(indent) + "| " + std::string(next.substr(indent.size())) },
			});
			consumed = last;
			continue;
		}
		const bool assignment = continued_assignment(tokens, units, k);
		const bool joins = assignment || binary_logical(tokens, units, k) || binary_arithmetic(lines, tokens, units, k) || split_qualifier(tokens, units, k);
		if (!joins || in_control_header(k)) {
			continue;
		}
		const std::size_t last_unit = tokens[units[k].token].type == syntax::token_type::identifier ? k : k + tokens[units[k].token].text.size() - 1;
		const std::uint32_t first = units[k - 1].end.line;
		const std::uint32_t last = units[last_unit + 1].start.line;
		const std::size_t allowed = assignment ? value_opener(last) : no_unit;
		if (first == last || (consumed && first <= *consumed) || !joinable(k, first, last, allowed)) {
			continue;
		}
		edits.push_back({
			.first_line = first,
			.last_line = last,
			.replacement = { joined_text(lines, { .line = first }, { .line = last, .column = static_cast<std::uint32_t>(lines[last].size()) }) },
		});
		consumed = last;
	}
	std::ranges::reverse(edits);
	return edits;
}

auto gse::format::render_breaks(const std::span<const std::string> lines, std::vector<line_break>& breaks) -> std::vector<block_edit> {
	std::ranges::sort(breaks, {}, [](const line_break& b) {
		return std::pair(b.line, b.from);
	});

	std::vector<block_edit> edits;
	for (std::size_t b = 0; b < breaks.size();) {
		const std::uint32_t line = breaks[b].line;
		const std::string_view text(lines[line]);
		const std::string indent(leading_whitespace(text));
		std::vector<std::string> out;
		std::string current;
		std::size_t position = 0;
		for (; b < breaks.size() && breaks[b].line == line; ++b) {
			current += text.substr(position, breaks[b].from - position);
			if (breaks[b].split) {
				current.erase(current.find_last_not_of(" \t") + 1);
				out.push_back(std::move(current));
				current = indent;
			}
			else {
				current += ' ';
			}
			position = breaks[b].to;
		}
		current += text.substr(position);
		out.push_back(std::move(current));
		edits.push_back({
			.first_line = line,
			.last_line = line,
			.replacement = std::move(out),
		});
	}

	std::ranges::reverse(edits);
	return edits;
}

auto gse::format::compute_enum_bodies(const std::span<const std::string> lines, const options& opts) -> std::vector<block_edit> {
	std::vector<std::string_view> views;
	views.reserve(lines.size());
	for (const std::string& l : lines) {
		views.emplace_back(l);
	}
	const syntax::lex_result lex = syntax::tokenize(views);
	const std::span<const syntax::token> tokens = lex.tokens;
	const std::vector<code_unit> units = flatten_units(tokens);

	std::vector<block_edit> edits;
	for (std::size_t i = 0; i < units.size(); ++i) {
		if (word_of(tokens, units[i]) != "enum" || (i > 0 && word_of(tokens, units[i - 1]) == "using")) {
			continue;
		}
		std::size_t open = i + 1;
		while (open < units.size() && units[open].c != '{' && units[open].c != ';' && units[open].c != '(') {
			++open;
		}
		if (open >= units.size() || units[open].c != '{') {
			continue;
		}

		std::vector<std::pair<std::size_t, std::size_t>> segments;
		std::vector<char> nest;
		std::optional<std::size_t> close;
		std::size_t first = open + 1;
		bool clean = true;
		for (std::size_t j = open + 1; j < units.size() && clean; ++j) {
			const code_unit& unit = units[j];
			if (unit.c == '\0') {
				const syntax::token_type type = tokens[unit.token].type;
				clean = !is_comment(type) && type != syntax::token_type::preprocessor;
				continue;
			}
			if (nest.empty() && unit.c == '}') {
				close = j;
				break;
			}
			if (nest.empty() && unit.c == ',') {
				segments.emplace_back(first, j);
				first = j + 1;
			}
			else if (unit.c == '(' || unit.c == '[' || unit.c == '{') {
				nest.push_back(unit.c);
			}
			else if (opens_angle(tokens, units, j)) {
				nest.push_back('<');
			}
			else if (closes_angle(units, j) && !nest.empty() && nest.back() == '<') {
				nest.pop_back();
			}
			else if (is_closer(unit.c)) {
				while (!nest.empty() && nest.back() == '<') {
					nest.pop_back();
				}
				clean = !nest.empty() && nest.back() == matching_opener(unit.c);
				if (clean) {
					nest.pop_back();
				}
			}
		}
		if (!close || !clean) {
			continue;
		}
		i = *close;
		const bool trailing = first == *close;
		if (!trailing) {
			segments.emplace_back(first, *close);
		}
		const code_unit& brace = units[open];
		const code_unit& end = units[*close];
		const bool plain = std::ranges::all_of(std::views::iota(brace.start.line, end.start.line + 1), [&](const std::uint32_t l) {
			return lex.line_start_modes[l] == syntax::lex_mode::normal;
		});
		if (segments.empty() || !plain) {
			continue;
		}

		if (brace.start.line == end.start.line) {
			const std::uint32_t line = brace.start.line;
			const std::string_view text(lines[line]);
			const std::string indent(leading_whitespace(text));
			const std::string inner = indent + make_indent(1, opts.indent_width, opts);
			std::vector<std::string> out;
			out.emplace_back(text.substr(0, brace.end.column));
			for (const auto& [from, to] : segments) {
				const std::uint32_t start = units[from].start.column;
				out.push_back(inner + std::string(text.substr(start, units[to - 1].end.column - start)) + ",");
			}
			out.push_back(indent + std::string(text.substr(end.start.column)));
			edits.push_back({
				.first_line = line,
				.last_line = line,
				.replacement = std::move(out),
			});
		}
		else if (!trailing) {
			const code_unit& last = units[segments.back().second - 1];
			std::string text = lines[last.end.line];
			text.insert(last.end.column, ",");
			edits.push_back({
				.first_line = last.end.line,
				.last_line = last.end.line,
				.replacement = { std::move(text) },
			});
		}
	}

	std::ranges::reverse(edits);
	return edits;
}

auto gse::format::classify_brace(const std::span<const syntax::token> tokens, const std::span<const code_unit> units, const std::size_t first, const std::size_t open) -> brace_kind {
	std::vector<std::size_t> top;
	std::vector<char> nest;
	for (std::size_t j = first; j < open; ++j) {
		const code_unit& unit = units[j];
		if (unit.c == '\0') {
			const syntax::token_type type = tokens[unit.token].type;
			if (type == syntax::token_type::preprocessor) {
				return brace_kind::other;
			}
			if (is_comment(type)) {
				continue;
			}
		}
		const bool closer = is_closer(unit.c) || (closes_angle(units, j) && !nest.empty() && nest.back() == '<');
		if (nest.empty() && !closer) {
			top.push_back(j);
		}
		if (unit.c == '(' || unit.c == '[' || unit.c == '{') {
			nest.push_back(unit.c);
		}
		else if (opens_angle(tokens, units, j)) {
			nest.push_back('<');
		}
		else if (closes_angle(units, j) && !nest.empty() && nest.back() == '<') {
			nest.pop_back();
		}
		else if (is_closer(unit.c)) {
			while (!nest.empty() && nest.back() == '<') {
				nest.pop_back();
			}
			if (nest.empty() || nest.back() != matching_opener(unit.c)) {
				return brace_kind::other;
			}
			nest.pop_back();
		}
		if (closer && nest.empty()) {
			top.push_back(j);
		}
	}
	if (top.empty() || !nest.empty()) {
		return brace_kind::other;
	}

	const auto single_colon = [&](const std::size_t j) {
		const bool before = j > 0 && units[j - 1].c == ':' && units[j - 1].token == units[j].token;
		const bool after = j + 1 < units.size() && units[j + 1].c == ':' && units[j + 1].token == units[j].token;
		return units[j].c == ':' && !before && !after;
	};

	std::optional<std::size_t> record;
	std::optional<std::size_t> first_close;
	std::optional<std::size_t> last_open;
	bool initializers = false;
	for (std::size_t t = 0; t < top.size(); ++t) {
		const code_unit& unit = units[top[t]];
		const std::string_view word = word_of(tokens, unit);
		if (word == "enum" || word == "using" || word == "typedef" || word == "return" || word == "concept") {
			return brace_kind::other;
		}
		if (word == "namespace") {
			return brace_kind::scope;
		}
		if (!record && (word == "struct" || word == "class" || word == "union")) {
			record = t;
		}
		if (unit.c == '=' && tokens[unit.token].text == "=" && !(t > 0 && word_of(tokens, units[top[t - 1]]) == "operator")) {
			return brace_kind::other;
		}
		if (unit.c == '(') {
			last_open = t;
		}
		if (unit.c == ')' && !first_close) {
			first_close = t;
		}
		if (first_close && single_colon(top[t])) {
			initializers = true;
		}
	}

	const code_unit& last = units[top.back()];
	if (last.c == ',' || last.c == '(' || last.c == '=') {
		return brace_kind::other;
	}

	if (record) {
		bool previous_word = false;
		for (std::size_t t = *record + 1; t < top.size(); ++t) {
			const code_unit& unit = units[top[t]];
			const std::string_view word = word_of(tokens, unit);
			if (single_colon(top[t])) {
				break;
			}
			if (!word.empty()) {
				if (previous_word && word != "final") {
					return brace_kind::other;
				}
				previous_word = true;
				continue;
			}
			if (unit.c != ':' && unit.c != '<' && unit.c != '>' && !(unit.c == '[' || unit.c == ']')) {
				return brace_kind::other;
			}
			previous_word = false;
		}
		return brace_kind::scope;
	}

	if (!last_open) {
		return brace_kind::other;
	}
	if (*last_open > 1 && word_of(tokens, units[top[*last_open - 1]]) == "requires" && word_of(tokens, units[top[*last_open - 2]]) == "requires") {
		return brace_kind::other;
	}
	if (initializers && last.c != ')' && last.c != '}') {
		return brace_kind::other;
	}
	return brace_kind::function;
}

auto gse::format::compute_body_braces(const std::span<const std::string> lines, const options&) -> std::vector<block_edit> {
	std::vector<std::string_view> views;
	views.reserve(lines.size());
	for (const std::string& l : lines) {
		views.emplace_back(l);
	}
	const syntax::lex_result lex = syntax::tokenize(views);
	const std::span<const syntax::token> tokens = lex.tokens;
	const std::vector<code_unit> units = flatten_units(tokens);

	struct frame {
		std::size_t open = 0;
		brace_kind kind = brace_kind::other;
	};

	std::vector<frame> stack;
	std::vector<std::pair<std::size_t, std::size_t>> bodies;
	std::size_t head = 0;
	for (std::size_t i = 0; i < units.size(); ++i) {
		const code_unit& unit = units[i];
		const bool declaration = stack.empty() || stack.back().kind == brace_kind::scope;
		if (unit.c == '\0') {
			if (declaration && tokens[unit.token].type == syntax::token_type::preprocessor) {
				head = i + 1;
			}
			continue;
		}
		switch (unit.c) {
			case '(':
			case '[':
				stack.push_back({ .open = i });
				break;
			case ')':
			case ']':
				if (!stack.empty()) {
					stack.pop_back();
				}
				break;
			case '{': {
				const brace_kind kind = declaration ? classify_brace(tokens, units, head, i) : brace_kind::other;
				stack.push_back({ .open = i, .kind = kind });
				if (kind == brace_kind::scope) {
					head = i + 1;
				}
				break;
			}
			case '}': {
				if (stack.empty()) {
					break;
				}
				const frame f = stack.back();
				stack.pop_back();
				if (f.kind != brace_kind::other) {
					bodies.emplace_back(f.open, i);
					head = i + 1;
				}
				break;
			}
			case ';':
				if (declaration) {
					head = i + 1;
				}
				break;
			case ':':
				if (const std::string_view word = i > 0 ? word_of(tokens, units[i - 1]) : std::string_view(); declaration && (word == "public" || word == "private" || word == "protected")) {
					head = i + 1;
				}
				break;
			default:
				break;
		}
	}
	std::ranges::sort(bodies);

	std::vector<bool> claimed(lines.size(), false);
	const auto available = [&](const std::uint32_t from, const std::uint32_t to) {
		return std::ranges::all_of(std::views::iota(from, to + 1), [&](const std::uint32_t l) {
			return !claimed[l] && lex.line_start_modes[l] == syntax::lex_mode::normal;
		});
	};
	const auto claim = [&](const std::uint32_t from, const std::uint32_t to) {
		for (std::uint32_t l = from; l <= to; ++l) {
			claimed[l] = true;
		}
	};
	const auto plain = [&](const std::size_t from, const std::size_t to) {
		return std::ranges::none_of(std::views::iota(from, to + 1), [&](const std::size_t j) {
			const syntax::token_type type = tokens[units[j].token].type;
			return units[j].c == '\0' && (is_comment(type) || type == syntax::token_type::preprocessor);
		});
	};

	std::vector<block_edit> edits;
	std::vector<line_break> breaks;
	for (const auto& [o, c] : bodies) {
		const code_unit& open = units[o];
		const code_unit& close = units[c];
		const std::string_view open_text(lines[open.start.line]);
		if (o > 0 && open.start.column == leading_whitespace(open_text).size()) {
			const code_unit& previous = units[o - 1];
			if (previous.end.line < open.start.line && plain(o - 1, o) && available(previous.end.line, open.start.line)) {
				claim(previous.end.line, open.start.line);
				edits.push_back({
					.first_line = previous.end.line,
					.last_line = open.start.line,
					.replacement = { lines[previous.end.line].substr(0, previous.end.column) + " " + std::string(open_text.substr(open.start.column)) },
				});
			}
			continue;
		}
		if (c == o + 1) {
			if ((open.end.line != close.start.line || open.end.column != close.start.column) && available(open.start.line, close.start.line)) {
				claim(open.start.line, close.start.line);
				edits.push_back({
					.first_line = open.start.line,
					.last_line = close.start.line,
					.replacement = { std::string(open_text.substr(0, open.end.column)) + lines[close.start.line].substr(close.start.column) },
				});
			}
			continue;
		}
		if (open.start.line == close.start.line && plain(o, c) && available(open.start.line, open.start.line)) {
			claim(open.start.line, open.start.line);
			breaks.push_back({
				.line = open.start.line,
				.from = open.end.column,
				.to = units[o + 1].start.column,
				.split = true,
			});
			breaks.push_back({
				.line = open.start.line,
				.from = units[c - 1].end.column,
				.to = close.start.column,
				.split = true,
			});
		}
	}

	std::ranges::move(render_breaks(lines, breaks), std::back_inserter(edits));
	std::ranges::sort(edits, std::ranges::greater{}, &block_edit::first_line);
	return edits;
}

auto gse::format::compute_class_heads(const std::span<const std::string> lines, const options& opts) -> std::vector<block_edit> {
	std::vector<std::string_view> views;
	views.reserve(lines.size());
	for (const std::string& l : lines) {
		views.emplace_back(l);
	}
	const syntax::lex_result lex = syntax::tokenize(views);
	const std::span<const syntax::token> tokens = lex.tokens;
	const std::vector<code_unit> units = flatten_units(tokens);
	const int width = std::max(1, opts.indent_width);

	const auto matching = [&](const std::size_t open) -> std::optional<std::size_t> {
		const char opener = units[open].c;
		const char closer = opener == '[' ? ']' : ')';
		int depth = 0;
		for (std::size_t j = open; j < units.size(); ++j) {
			if (units[j].c == opener) {
				++depth;
			}
			else if (units[j].c == closer && --depth == 0) {
				return j;
			}
			else if (units[j].c == ';') {
				return std::nullopt;
			}
		}
		return std::nullopt;
	};

	std::vector<block_edit> edits;
	std::vector<line_break> breaks;
	for (std::size_t k = 0; k < units.size(); ++k) {
		const std::string_view key = word_of(tokens, units[k]);
		if (key != "struct" && key != "class" && key != "union") {
			continue;
		}
		if (k > 0 && units[k - 1].end.line == units[k].start.line && word_of(tokens, units[k - 1]) != "export") {
			continue;
		}

		std::size_t j = k + 1;
		std::optional<std::size_t> spec_end;
		while (j + 1 < units.size()) {
			std::optional<std::size_t> close;
			if (units[j].c == '[' && units[j + 1].c == '[') {
				close = matching(j);
			}
			else if (word_of(tokens, units[j]) == "alignas" && units[j + 1].c == '(') {
				close = matching(j + 1);
			}
			else {
				break;
			}
			if (!close) {
				spec_end.reset();
				break;
			}
			spec_end = *close;
			j = *close + 1;
		}
		if (!spec_end || j >= units.size() || word_of(tokens, units[j]).empty()) {
			continue;
		}
		const std::size_t name = j;

		std::optional<std::size_t> open;
		bool clean = true;
		for (std::size_t m = k; m < units.size() && clean; ++m) {
			const code_unit& unit = units[m];
			if (unit.c == '\0') {
				const syntax::token_type type = tokens[unit.token].type;
				clean = !is_comment(type) && type != syntax::token_type::preprocessor;
				continue;
			}
			if (m > name && unit.c == '{') {
				open = m;
				break;
			}
			clean = !(m > name && (unit.c == ';' || unit.c == '=' || unit.c == '(' || unit.c == '}'));
		}
		if (!clean || !open) {
			continue;
		}

		const code_unit& spec = units[*spec_end];
		const std::uint32_t head_line = units[k].start.line;
		const std::uint32_t name_line = units[name].start.line;
		if (spec.end.line != head_line || lex.line_start_modes[head_line] != syntax::lex_mode::normal || lex.line_start_modes[name_line] != syntax::lex_mode::normal) {
			continue;
		}

		if (name_line == head_line + 1 && units[name].start.column == leading_whitespace(lines[name_line]).size()) {
			const std::string joined = joined_text(lines, { .line = head_line }, { .line = name_line, .column = static_cast<std::uint32_t>(lines[name_line].size()) });
			if (visual_width(joined, width) <= opts.column_limit) {
				edits.push_back({
					.first_line = head_line,
					.last_line = name_line,
					.replacement = { joined },
				});
			}
		}
		else if (name_line == head_line && visual_width(lines[head_line], width) > opts.column_limit) {
			breaks.push_back({
				.line = head_line,
				.from = spec.end.column,
				.to = units[name].start.column,
				.split = true,
			});
		}
		k = *open;
	}

	std::ranges::move(render_breaks(lines, breaks), std::back_inserter(edits));
	std::ranges::sort(edits, std::ranges::greater{}, &block_edit::first_line);
	return edits;
}

auto gse::format::compute_blank_lines(const std::span<const std::string> lines, const options&) -> std::vector<block_edit> {
	std::vector<std::string_view> views;
	views.reserve(lines.size());
	for (const std::string& l : lines) {
		views.emplace_back(l);
	}
	const syntax::lex_result lex = syntax::tokenize(views);
	const std::span<const syntax::token> tokens = lex.tokens;

	constexpr std::size_t none = std::numeric_limits<std::size_t>::max();
	std::vector<std::size_t> first(lines.size(), none);
	std::vector<std::size_t> last(lines.size(), none);
	for (std::size_t i = 0; i < tokens.size(); ++i) {
		if (first[tokens[i].line] == none) {
			first[tokens[i].line] = i;
		}
		last[tokens[i].line] = i;
	}

	const auto is_punct = [&](const std::size_t index) {
		return index != none && tokens[index].type == syntax::token_type::punctuation;
	};
	const auto is_access_label = [&](const std::size_t line) {
		const std::size_t f = first[line];
		if (f == none || last[line] != f + 1 || !is_punct(f + 1) || tokens[f + 1].text != ":") {
			return false;
		}
		const std::string_view word = tokens[f].text;
		return word == "public" || word == "private" || word == "protected";
	};
	const auto is_blank = [&](const std::size_t line) {
		return trimmed(lines[line]).empty() && lex.line_start_modes[line] == syntax::lex_mode::normal;
	};

	std::vector<block_edit> edits;
	for (std::size_t i = 1; i < lines.size();) {
		if (!is_blank(i)) {
			++i;
			continue;
		}
		std::size_t end = i;
		while (end + 1 < lines.size() && is_blank(end + 1)) {
			++end;
		}
		const std::size_t previous = i - 1;
		const std::size_t next = end + 1;
		if (next < lines.size() && trimmed(lines[previous]).size() > 0) {
			const bool after_open = is_punct(last[previous]) && tokens[last[previous]].text.back() == '{';
			const bool before_close = is_punct(first[next]) && tokens[first[next]].text.front() == '}';
			const bool remove = after_open || before_close || is_access_label(previous);
			if (remove) {
				edits.push_back({
					.first_line = static_cast<std::uint32_t>(i),
					.last_line = static_cast<std::uint32_t>(end),
				});
			}
			else if (end > i) {
				edits.push_back({
					.first_line = static_cast<std::uint32_t>(i),
					.last_line = static_cast<std::uint32_t>(end),
					.replacement = { std::string() },
				});
			}
		}
		i = end + 1;
	}

	std::ranges::reverse(edits);
	return edits;
}

auto gse::format::compute_file_hygiene(const std::span<const std::string> lines, const options&) -> std::vector<block_edit> {
	std::vector<std::string_view> views;
	views.reserve(lines.size());
	for (const std::string& l : lines) {
		views.emplace_back(l);
	}
	const syntax::lex_result lex = syntax::tokenize(views);

	const auto stripped = [&](const std::size_t line) {
		const std::string& s = lines[line];
		if (line + 1 < lines.size() && lex.line_start_modes[line + 1] != syntax::lex_mode::normal) {
			return s;
		}
		const std::size_t end = s.find_last_not_of(" \t");
		return end == std::string::npos ? std::string() : s.substr(0, end + 1);
	};

	std::vector<block_edit> edits;
	const auto content = std::ranges::find_if(lines | std::views::reverse, [](const std::string& l) {
		return !trimmed(l).empty();
	});
	if (content == (lines | std::views::reverse).end()) {
		return edits;
	}
	const auto last = static_cast<std::size_t>(std::ranges::distance(content, (lines | std::views::reverse).end()) - 1);
	std::size_t body_end = lines.size();
	const bool tail_normal = std::ranges::all_of(std::views::iota(last + 1, lines.size()), [&](const std::size_t i) {
		return lex.line_start_modes[i] == syntax::lex_mode::normal;
	});
	if (tail_normal) {
		const bool canonical = lines.size() == last + 2 && lines.back().empty() && stripped(last) == lines[last];
		if (!canonical) {
			edits.push_back({
				.first_line = static_cast<std::uint32_t>(last),
				.last_line = static_cast<std::uint32_t>(lines.size() - 1),
				.replacement = { stripped(last), std::string() },
			});
		}
		body_end = last;
	}
	for (std::size_t line = body_end; line-- > 0;) {
		if (std::string s = stripped(line); s != lines[line]) {
			edits.push_back({
				.first_line = static_cast<std::uint32_t>(line),
				.last_line = static_cast<std::uint32_t>(line),
				.replacement = { std::move(s) },
			});
		}
	}
	return edits;
}

auto gse::format::compute_multi_declarators(const std::span<const std::string> lines, const options&) -> std::vector<block_edit> {
	std::vector<std::string_view> views;
	views.reserve(lines.size());
	for (const std::string& l : lines) {
		views.emplace_back(l);
	}
	const syntax::lex_result lex = syntax::tokenize(views);
	const std::span<const syntax::token> tokens = lex.tokens;

	static constexpr std::array<std::string_view, 30> rejected{
		"return", "co_return", "co_yield", "co_await", "throw", "delete", "new", "case", "default", "goto",
		"using", "typedef", "template", "friend", "enum", "concept", "if", "for", "while", "switch",
		"do", "else", "operator", "static_assert", "namespace", "class", "struct", "union", "decltype", "requires",
	};
	static constexpr std::array<std::string_view, 3> access{ "public", "private", "protected" };

	const auto at_statement_start = [&](const std::size_t first) {
		std::size_t p = first;
		while (p > 0 && is_comment(tokens[p - 1].type)) {
			--p;
		}
		if (p == 0) {
			return true;
		}
		const std::string_view prev = tokens[p - 1].text;
		if (prev == ";" || prev == "{" || prev == "}") {
			return true;
		}
		return prev == ":" && p >= 2 && std::ranges::contains(access, tokens[p - 2].text);
	};

	struct segment {
		std::size_t first = 0;
		std::size_t last = 0;
	};

	const auto split_statement = [&](const std::size_t first, const std::size_t end) -> std::optional<std::vector<segment>> {
		std::vector<segment> segments;
		std::size_t angles = 0;
		int depth = 0;
		std::size_t begin = first;
		for (std::size_t i = first; i < end; ++i) {
			const syntax::token& t = tokens[i];
			if (t.type != syntax::token_type::punctuation) {
				continue;
			}
			if (opens_template(tokens, i)) {
				++angles;
				continue;
			}
			const std::size_t closers = std::min(t.text.find_first_not_of('>'), t.text.size());
			if (closers == t.text.size() && angles > 0) {
				if (angles < closers) {
					return std::nullopt;
				}
				angles -= closers;
				continue;
			}
			if (t.text == "(" || t.text == "[" || t.text == "{") {
				++depth;
				continue;
			}
			if (t.text == ")" || t.text == "]" || t.text == "}") {
				if (--depth < 0) {
					return std::nullopt;
				}
				continue;
			}
			if (t.text.find(';') != std::string_view::npos && t.text != ";") {
				return std::nullopt;
			}
			if (depth > 0 || angles > 0 || (t.text != "," && t.text != ";")) {
				continue;
			}
			if (i == begin) {
				return std::nullopt;
			}
			segments.push_back({ .first = begin, .last = i - 1 });
			begin = i + 1;
		}
		if (depth != 0 || angles != 0 || begin != end || segments.size() < 2) {
			return std::nullopt;
		}
		return segments;
	};

	const auto plain_declarator = [&](const std::size_t name, const std::size_t last) {
		if (tokens[name].type != syntax::token_type::identifier) {
			return false;
		}
		if (name == last) {
			return true;
		}
		const std::string_view next = tokens[name + 1].text;
		return next == "=" || (next == "{" && tokens[last].text == "}");
	};

	const auto plain_type = [&](const std::size_t first, const std::size_t name) {
		std::size_t angles = 0;
		for (std::size_t i = first; i < name; ++i) {
			const syntax::token& t = tokens[i];
			if (t.type == syntax::token_type::identifier) {
				if (angles == 0 && std::ranges::contains(rejected, t.text)) {
					return false;
				}
				continue;
			}
			if (opens_template(tokens, i)) {
				++angles;
				continue;
			}
			const std::size_t closers = std::min(t.text.find_first_not_of('>'), t.text.size());
			if (closers == t.text.size() && closers <= angles) {
				angles -= closers;
				continue;
			}
			if (angles == 0 && t.text != "::") {
				return false;
			}
		}
		return angles == 0;
	};

	std::vector<block_edit> edits;
	for (std::size_t end = 0; end < tokens.size();) {
		const std::size_t first = end;
		const std::uint32_t line = tokens[first].line;
		while (end < tokens.size() && tokens[end].line == line) {
			++end;
		}
		const std::span<const syntax::token> on_line = tokens.subspan(first, end - first);
		const bool candidate = lex.line_start_modes[line] == syntax::lex_mode::normal && on_line.back().text == ";" && on_line.front().type == syntax::token_type::identifier && std::ranges::none_of(on_line, [](const syntax::token& t) { return is_comment(t.type) || t.type == syntax::token_type::preprocessor; });
		if (!candidate || !at_statement_start(first)) {
			continue;
		}
		const std::optional<std::vector<segment>> segments = split_statement(first, end);
		if (!segments) {
			continue;
		}
		const segment& head = segments->front();
		std::optional<std::size_t> name;
		for (std::size_t i = head.first; i <= head.last && tokens[i].text != "=" && tokens[i].text != "{"; ++i) {
			if (tokens[i].type == syntax::token_type::identifier) {
				name = i;
			}
		}
		if (!name || *name == head.first || !plain_declarator(*name, head.last) || !plain_type(head.first, *name)) {
			continue;
		}
		if (!std::ranges::all_of(*segments | std::views::drop(1), [&](const segment& s) { return plain_declarator(s.first, s.last); })) {
			continue;
		}
		const std::string_view text = lines[line];
		const std::string_view indent = leading_whitespace(text);
		const std::string_view prefix = text.substr(tokens[first].start, tokens[*name].start - tokens[first].start);
		std::vector<std::string> replacement;
		for (const auto [index, s] : std::views::enumerate(*segments)) {
			const std::size_t from = index == 0 ? *name : s.first;
			replacement.push_back(std::format("{}{}{};", indent, prefix, text.substr(tokens[from].start, tokens[s.last].end - tokens[from].start)));
		}
		edits.push_back({
			.first_line = line,
			.last_line = line,
			.replacement = std::move(replacement),
		});
	}
	std::ranges::reverse(edits);
	return edits;
}

auto gse::format::compute_declarators(const std::span<const std::string> lines, const options&) -> std::vector<block_edit> {
	std::vector<std::string_view> views;
	views.reserve(lines.size());
	for (const std::string& l : lines) {
		views.emplace_back(l);
	}
	const syntax::lex_result lex = syntax::tokenize(views);
	const std::span<const syntax::token> tokens = lex.tokens;

	std::vector<std::optional<std::size_t>> template_name(tokens.size());
	std::vector<std::size_t> open_angles;
	for (std::size_t i = 0; i < tokens.size(); ++i) {
		const syntax::token& t = tokens[i];
		if (t.type != syntax::token_type::punctuation) {
			continue;
		}
		if (opens_template(tokens, i)) {
			open_angles.push_back(i);
			continue;
		}
		const std::size_t closers = std::min(t.text.find_first_not_of('>'), t.text.size());
		if (closers > 0 && open_angles.size() >= closers) {
			const std::size_t outer = open_angles[open_angles.size() - closers];
			open_angles.resize(open_angles.size() - closers);
			if (closers == t.text.size()) {
				template_name[i] = outer - 1;
			}
		}
		else if (closers > 0 || t.text.find_first_of(";{}") != std::string_view::npos) {
			open_angles.clear();
		}
	}

	static constexpr std::array<std::string_view, 5> symbols{ "&", "&&", "*", "**", "*&" };
	static constexpr std::array<std::string_view, 15> builtins{
		"auto", "void", "bool", "char", "wchar_t", "char8_t", "char16_t", "char32_t", "short",
		"int", "long", "float", "double", "signed", "unsigned",
	};
	static constexpr std::array<std::string_view, 7> specifiers{
		"const", "volatile", "typename", "constexpr", "static", "mutable", "thread_local",
	};

	const auto is_word = [&](const std::size_t i) {
		return tokens[i].type == syntax::token_type::identifier;
	};

	enum class left_kind {
		none,
		type,
		template_type,
		return_type,
	};

	const auto classify_left = [&](const std::size_t k) {
		if (!template_name[k] && !is_word(k)) {
			return left_kind::none;
		}
		if (!template_name[k]) {
			const std::string_view word = tokens[k].text;
			if (word == "const" || word == "volatile") {
				const bool qualifies_function = k > 0 && tokens[k - 1].type == syntax::token_type::punctuation && tokens[k - 1].text.ends_with(')');
				return qualifies_function ? left_kind::none : left_kind::type;
			}
			if (std::ranges::contains(builtins, word)) {
				return left_kind::type;
			}
		}
		std::size_t head = template_name[k].value_or(k);
		while (head >= 2 && tokens[head - 1].text == "::" && is_word(head - 2)) {
			head -= 2;
		}
		if (head == 0) {
			return left_kind::none;
		}
		if (is_word(head - 1) && std::ranges::contains(specifiers, tokens[head - 1].text)) {
			return template_name[k] ? left_kind::template_type : left_kind::type;
		}
		if (tokens[head - 1].text == "->") {
			return left_kind::return_type;
		}
		return left_kind::none;
	};

	const auto right_gap = [&](const left_kind left, const syntax::token& next) -> std::optional<std::string_view> {
		if (next.text == "{" || next.text == "=") {
			return " ";
		}
		if (next.text == ";") {
			return "";
		}
		if (left == left_kind::return_type) {
			return std::nullopt;
		}
		if (next.type == syntax::token_type::identifier) {
			return " ";
		}
		if (next.type != syntax::token_type::punctuation) {
			return std::nullopt;
		}
		if (next.text.starts_with("...")) {
			return "";
		}
		switch (next.text.front()) {
			case ')':
			case ',':
			case '>':
				return "";
			case '[':
				return " ";
			default:
				return std::nullopt;
		}
	};

	struct gap {
		std::uint32_t begin = 0;
		std::uint32_t end = 0;
		std::string_view text;
	};

	std::vector<std::vector<gap>> gaps(lines.size());
	for (std::size_t i = 1; i + 1 < tokens.size(); ++i) {
		const syntax::token& symbol = tokens[i];
		if (symbol.type != syntax::token_type::punctuation) {
			continue;
		}
		const std::size_t split = std::min(symbol.text.find_first_not_of("&*"), symbol.text.size());
		const std::string_view head = symbol.text.substr(0, split);
		const std::string_view rest = symbol.text.substr(split);
		if (!std::ranges::contains(symbols, head)) {
			continue;
		}
		const syntax::token& prev = tokens[i - 1];
		const syntax::token& next = tokens[i + 1];
		if (prev.line != symbol.line || lex.line_start_modes[symbol.line] != syntax::lex_mode::normal) {
			continue;
		}
		const left_kind left = classify_left(i - 1);
		if (left == left_kind::none || (left == left_kind::template_type && head == "&&")) {
			continue;
		}
		if (!rest.empty()) {
			const bool closes = rest.starts_with(';') || (left != left_kind::return_type && (rest.starts_with(')') || rest.starts_with(',') || rest.starts_with('>') || rest.starts_with("...")));
			if (closes) {
				gaps[symbol.line].push_back({ .begin = prev.end, .end = symbol.start, .text = "" });
			}
			continue;
		}
		if (next.line != symbol.line) {
			continue;
		}
		const std::optional<std::string_view> after = right_gap(left, next);
		if (!after) {
			continue;
		}
		gaps[symbol.line].push_back({ .begin = prev.end, .end = symbol.start, .text = "" });
		gaps[symbol.line].push_back({ .begin = symbol.end, .end = next.start, .text = *after });
	}

	std::vector<block_edit> edits;
	for (std::size_t line = lines.size(); line-- > 0;) {
		if (gaps[line].empty()) {
			continue;
		}
		std::string text = lines[line];
		for (const gap& g : gaps[line] | std::views::reverse) {
			text.replace(g.begin, g.end - g.begin, g.text);
		}
		if (text != lines[line]) {
			edits.push_back({
				.first_line = static_cast<std::uint32_t>(line),
				.last_line = static_cast<std::uint32_t>(line),
				.replacement = { std::move(text) },
			});
		}
	}
	return edits;
}

auto gse::format::compute_spacing(const std::span<const std::string> lines, const options&) -> std::vector<block_edit> {
	std::vector<std::string_view> views;
	views.reserve(lines.size());
	for (const std::string& l : lines) {
		views.emplace_back(l);
	}
	const syntax::lex_result lex = syntax::tokenize(views);
	const std::span<const syntax::token> tokens = lex.tokens;
	const std::vector<code_unit> units = flatten_units(tokens);
	std::vector<std::size_t> first_unit(tokens.size(), 0);
	for (std::size_t k = units.size(); k-- > 0;) {
		first_unit[units[k].token] = k;
	}

	std::vector<bool> skip_line(lines.size(), false);
	for (std::size_t l = 0; l < lines.size(); ++l) {
		skip_line[l] = lex.line_start_modes[l] != syntax::lex_mode::normal;
	}
	for (const syntax::token& t : tokens) {
		if (t.type == syntax::token_type::preprocessor) {
			skip_line[t.line] = true;
		}
	}

	static constexpr std::array<std::string_view, 5> control_words{ "if", "for", "while", "switch", "catch" };
	static constexpr std::array<std::string_view, 5> casts{ "static_cast", "dynamic_cast", "const_cast", "reinterpret_cast", "bit_cast" };
	static constexpr std::array<std::string_view, 12> assignments{ "=", "+=", "-=", "*=", "/=", "%=", "|=", "^=", "&=", "<<=", ">>=", "<<" };
	static constexpr std::array<std::string_view, 11> arithmetic{ "+", "-", "/", "%", "|", "^", "==", "!=", "<=", ">=", "<=>" };
	static constexpr std::array<std::string_view, 12> prefix_words{
		"operator", "return", "case", "co_return", "co_yield", "co_await", "throw", "else", "do", "and", "or", "not",
	};

	struct gap {
		std::uint32_t begin = 0;
		std::uint32_t end = 0;
		std::string_view text;
	};

	std::vector<std::vector<gap>> gaps(lines.size());
	const auto set_gap = [&](const std::size_t left, const std::size_t right, const std::string_view text) {
		const syntax::token& a = tokens[left];
		const syntax::token& b = tokens[right];
		if (a.line != b.line || skip_line[a.line] || is_comment(a.type) || is_comment(b.type)) {
			return;
		}
		const std::string_view current = std::string_view(lines[a.line]).substr(a.end, b.start - a.end);
		if (current == text) {
			return;
		}
		const bool editable = text.empty() ? current.find_first_not_of(' ') == std::string_view::npos : current.empty();
		if (editable) {
			gaps[a.line].push_back({ .begin = a.end, .end = b.start, .text = text });
		}
	};

	const auto punct = [&](const std::size_t k) {
		return tokens[k].type == syntax::token_type::punctuation;
	};

	const auto gap_text = [&](const std::size_t left, const std::size_t right) {
		return std::string_view(lines[tokens[left].line]).substr(tokens[left].end, tokens[right].start - tokens[left].end);
	};

	const auto close_cast = [&](const std::size_t open) -> std::optional<std::size_t> {
		int depth = 0;
		for (std::size_t j = open; j < tokens.size() && tokens[j].line == tokens[open].line; ++j) {
			if (!punct(j)) {
				continue;
			}
			const std::string_view text = tokens[j].text;
			for (std::size_t c = 0; c < text.size(); ++c) {
				if (text[c] == ';' || text[c] == '{' || text[c] == '}') {
					return std::nullopt;
				}
				if (text[c] == '<') {
					++depth;
				}
				else if (text[c] == '>' && !(c > 0 && text[c - 1] == '-') && --depth == 0) {
					return c + 1 == text.size() ? std::optional(j) : std::nullopt;
				}
			}
		}
		return std::nullopt;
	};

	for (std::size_t i = 0; i < tokens.size(); ++i) {
		const syntax::token& t = tokens[i];
		const bool has_prev = i > 0;
		const bool has_next = i + 1 < tokens.size();
		if (t.type == syntax::token_type::identifier) {
			if (!has_next || !punct(i + 1)) {
				continue;
			}
			const std::string_view word = t.text;
			const std::string_view next = tokens[i + 1].text;
			const bool after_if = has_prev && tokens[i - 1].type == syntax::token_type::identifier && tokens[i - 1].text == "if";
			if (next.starts_with('(') && (std::ranges::contains(control_words, word) || (word == "constexpr" && after_if))) {
				set_gap(i, i + 1, " ");
			}
			if (word == "template" && next.starts_with('<')) {
				set_gap(i, i + 1, " ");
			}
			if (std::ranges::contains(casts, word) && next == "<") {
				if (const std::optional<std::size_t> close = close_cast(i + 1); close && *close + 1 < tokens.size() && punct(*close + 1) && tokens[*close + 1].text.starts_with('(')) {
					set_gap(*close, *close + 1, "");
				}
			}
			continue;
		}
		if (t.type != syntax::token_type::punctuation || !has_prev || !has_next) {
			continue;
		}
		const std::string_view text = t.text;
		const syntax::token& prev = tokens[i - 1];
		const syntax::token& next = tokens[i + 1];
		const bool next_closes = next.type == syntax::token_type::punctuation && std::string_view(")]}>").contains(next.text.front());
		if (text.ends_with(',') && text.find_first_not_of(")]}>") == text.size() - 1 && !next_closes) {
			set_gap(i, i + 1, " ");
		}
		if (text.starts_with(',')) {
			set_gap(i - 1, i, "");
		}
		if (text.ends_with('{') && !(next.type == syntax::token_type::punctuation && next.text.starts_with('}'))) {
			set_gap(i, i + 1, " ");
		}
		if (text.starts_with('}') && !(prev.type == syntax::token_type::punctuation && prev.text.ends_with('{'))) {
			set_gap(i - 1, i, " ");
		}
		if (text == "!" || text == "~") {
			set_gap(i, i + 1, "");
			continue;
		}
		const bool operand_next = next.type == syntax::token_type::identifier || next.type == syntax::token_type::number || (next.type == syntax::token_type::punctuation && next.text.starts_with('('));
		const bool after_opener = prev.type == syntax::token_type::punctuation && (prev.text.ends_with('(') || prev.text.ends_with('[') || prev.text.ends_with(','));
		if ((text == "-" || text == "+" || text == "*" || text == "&") && after_opener && operand_next) {
			set_gap(i, i + 1, "");
			continue;
		}
		if (prev.type == syntax::token_type::identifier && std::ranges::contains(prefix_words, prev.text)) {
			continue;
		}
		const std::size_t unit = first_unit[i];
		bool binary = false;
		if (std::ranges::contains(assignments, text)) {
			binary = !prev.text.ends_with('[');
		}
		else if (std::ranges::contains(arithmetic, text)) {
			binary = binary_arithmetic(lines, tokens, units, unit);
		}
		else if (text == "*" || text == "&" || text == "&&" || text == "||") {
			const bool declarator_spacing = gap_text(i - 1, i).empty() && !gap_text(i, i + 1).empty();
			if (text == "||") {
				binary = binary_logical(tokens, units, unit);
			}
			else if (text == "&&") {
				binary = !declarator_spacing && prev.text.ends_with(')') && binary_logical(tokens, units, unit);
			}
			else {
				const bool numeric = prev.type == syntax::token_type::number || next.type == syntax::token_type::number;
				binary = !declarator_spacing && numeric && binary_arithmetic(lines, tokens, units, unit);
			}
		}
		if (binary) {
			set_gap(i - 1, i, " ");
			set_gap(i, i + 1, " ");
		}
	}

	std::vector<block_edit> edits;
	for (std::size_t line = lines.size(); line-- > 0;) {
		std::vector<gap>& row = gaps[line];
		if (row.empty()) {
			continue;
		}
		std::ranges::sort(row, {}, &gap::begin);
		const auto [first, last] = std::ranges::unique(row, {}, &gap::begin);
		row.erase(first, last);
		std::string text = lines[line];
		for (const gap& g : row | std::views::reverse) {
			text.replace(g.begin, g.end - g.begin, g.text);
		}
		edits.push_back({
			.first_line = static_cast<std::uint32_t>(line),
			.last_line = static_cast<std::uint32_t>(line),
			.replacement = { std::move(text) },
		});
	}
	return edits;
}

auto gse::format::format_lines(std::vector<std::string>& lines, const options& opts) -> format_result {
	format_result result;
	if (std::optional<block_edit> imports = compute_imports(lines); imports && apply_block(lines, *imports)) {
		result.blocks.push_back(std::move(*imports));
	}
	for (block_edit& block : compute_spacing(lines, opts)) {
		if (apply_block(lines, block)) {
			result.blocks.push_back(std::move(block));
		}
	}
	for (block_edit& block : compute_annotations(lines, opts)) {
		if (apply_block(lines, block)) {
			result.blocks.push_back(std::move(block));
		}
	}
	for (block_edit& block : compute_enum_bodies(lines, opts)) {
		if (apply_block(lines, block)) {
			result.blocks.push_back(std::move(block));
		}
	}
	for (block_edit& block : compute_initializers(lines, opts)) {
		if (apply_block(lines, block)) {
			result.blocks.push_back(std::move(block));
		}
	}
	for (block_edit& block : compute_multi_declarators(lines, opts)) {
		if (apply_block(lines, block)) {
			result.blocks.push_back(std::move(block));
		}
	}
	for (block_edit& block : compute_declarators(lines, opts)) {
		if (apply_block(lines, block)) {
			result.blocks.push_back(std::move(block));
		}
	}
	for (block_edit& block : compute_signatures(lines, opts)) {
		if (apply_block(lines, block)) {
			result.blocks.push_back(std::move(block));
		}
	}
	for (block_edit& block : compute_member_initializers(lines, opts)) {
		if (apply_block(lines, block)) {
			result.blocks.push_back(std::move(block));
		}
	}
	for (bool changed = true; changed;) {
		changed = false;
		for (block_edit& block : compute_calls(lines, opts)) {
			if (apply_block(lines, block)) {
				result.blocks.push_back(std::move(block));
				changed = true;
			}
		}
	}
	for (block_edit& block : compute_initializers(lines, opts)) {
		if (apply_block(lines, block)) {
			result.blocks.push_back(std::move(block));
		}
	}
	for (block_edit& block : compute_templates(lines, opts)) {
		if (apply_block(lines, block)) {
			result.blocks.push_back(std::move(block));
		}
	}
	for (block_edit& block : compute_angle_lists(lines, opts)) {
		if (apply_block(lines, block)) {
			result.blocks.push_back(std::move(block));
		}
	}
	for (block_edit& block : compute_case_bodies(lines, opts)) {
		if (apply_block(lines, block)) {
			result.blocks.push_back(std::move(block));
		}
	}
	for (bool changed = true; changed;) {
		changed = false;
		for (block_edit& block : compute_body_braces(lines, opts)) {
			if (apply_block(lines, block)) {
				result.blocks.push_back(std::move(block));
				changed = true;
			}
		}
	}
	for (block_edit& block : compute_class_heads(lines, opts)) {
		if (apply_block(lines, block)) {
			result.blocks.push_back(std::move(block));
		}
	}
	bool rewrote = false;
	for (bool changed = true; changed;) {
		changed = false;
		for (block_edit& block : compute_ternaries(lines, opts)) {
			if (apply_block(lines, block)) {
				result.blocks.push_back(std::move(block));
				changed = true;
				rewrote = true;
			}
		}
	}
	for (bool changed = true; changed;) {
		changed = false;
		for (block_edit& block : compute_chains(lines, opts)) {
			if (apply_block(lines, block)) {
				result.blocks.push_back(std::move(block));
				changed = true;
				rewrote = true;
			}
		}
	}
	for (bool changed = rewrote; changed;) {
		changed = false;
		for (block_edit& block : compute_calls(lines, opts)) {
			if (apply_block(lines, block)) {
				result.blocks.push_back(std::move(block));
				changed = true;
			}
		}
	}
	if (rewrote) {
		for (block_edit& block : compute_initializers(lines, opts)) {
			if (apply_block(lines, block)) {
				result.blocks.push_back(std::move(block));
			}
		}
		for (block_edit& block : compute_angle_lists(lines, opts)) {
			if (apply_block(lines, block)) {
				result.blocks.push_back(std::move(block));
			}
		}
	}
	for (block_edit& block : compute_control_headers(lines, opts)) {
		if (apply_block(lines, block)) {
			result.blocks.push_back(std::move(block));
		}
	}
	for (block_edit& block : compute_statement_breaks(lines, opts)) {
		if (apply_block(lines, block)) {
			result.blocks.push_back(std::move(block));
		}
	}
	for (block_edit& block : compute_else_breaks(lines, opts)) {
		if (apply_block(lines, block)) {
			result.blocks.push_back(std::move(block));
		}
	}
	for (block_edit& block : compute_blank_lines(lines, opts)) {
		if (apply_block(lines, block)) {
			result.blocks.push_back(std::move(block));
		}
	}
	for (block_edit& block : compute_file_hygiene(lines, opts)) {
		if (apply_block(lines, block)) {
			result.blocks.push_back(std::move(block));
		}
	}
	result.edits = compute(lines, opts);
	result.reindented = apply(lines, result.edits);
	return result;
}
