module gse.ide.agent:layout_impl;

import gse;
import gse.ide.highlight;
import std;

import :layout;
import :model;
import :phase;
import :stream;

auto gse::ide::agent::style_of(const row_kind kind) -> row_style {
	return annotation_from_enum<row_style>(kind, {});
}

auto gse::ide::agent::family_of(const gui::text_face face) -> markdown::family {
	switch (face) {
		case gui::text_face::text:
		case gui::text_face::text_strong:
		case gui::text_face::text_emphasis:
			return markdown::family::proportional;
		default:
			return markdown::family::monospace;
	}
}

auto gse::ide::agent::verbatim_detail(const transcript_row& row) -> bool {
	return row.kind == row_kind::tool || row.kind == row_kind::failure || !row.file.empty();
}

auto gse::ide::agent::line_base_style(const gui::style& sty, const markdown::line_info& info, const vec4f& fallback) -> markdown::display_style {
	if (info.shape == markdown::block::heading) {
		return {
			.color = sty.color_section_header,
			.face = gui::text_face::text_strong,
			.scale = markdown::heading_scale(info.heading_level),
		};
	}

	const bool fixed = markdown::verbatim(info.shape) || info.shape == markdown::block::table_row;
	const markdown::family group = fixed ? markdown::family::monospace : markdown::family::proportional;
	return markdown::style_of(markdown::base_tone(info), group, sty, fallback);
}

auto gse::ide::agent::table_extent(const std::span<const std::string> lines, const std::size_t first) -> std::size_t {
	const auto row_at = [lines](const std::size_t i) {
		std::string_view text = lines[i];
		const std::size_t start = text.find_first_not_of(" \t");
		return start == std::string_view::npos ? std::string_view{} : text.substr(start);
	};

	if (first + 1 >= lines.size() || !row_at(first).starts_with('|')) {
		return first;
	}
	if (!markdown::delimiter_row(lines[first + 1])) {
		return first;
	}

	std::size_t last = first + 1;
	while (last + 1 < lines.size() && row_at(last + 1).starts_with('|')) {
		++last;
	}
	return last;
}

auto gse::ide::agent::push_table(transcript_view& v, const gui::style& sty, const std::span<const std::string_view> rows, const transcript_metrics& metrics, transcript_cursor& cursor) -> void {
	const markdown::theme look{
		.fonts = metrics.fonts,
		.sty = sty,
		.font_size = metrics.scale,
		.content_width = cursor.available,
	};
	const markdown::table_plan plan = markdown::plan_table(rows, look, markdown::family::monospace);

	std::vector<gui::text_run> tinted;
	const markdown::display_style base = markdown::style_of(
		markdown::kind::body,
		markdown::family::monospace,
		sty,
		cursor.prefix_color
	);

	for (const auto [index, row] : std::views::enumerate(plan.rows)) {
		style_runs(row.text.runs, sty, base, tinted);
		const auto line = static_cast<std::uint32_t>(v.buffer.lines.size());
		const auto column = static_cast<std::uint32_t>(cursor.indent.size());

		push_markup_line(
			v,
			{ .text = row.text.text, .runs = tinted, .base = base },
			metrics,
			cursor
		);

		const float origin = metrics.face.width(
			v.buffer.line(line).substr(0, column),
			metrics.scale
		);
		for (const auto [c, start] : std::views::enumerate(row.starts)) {
			v.stops.push_back({
				.line = line,
				.column = column + start,
				.x = origin + plan.column_x[c],
			});
		}

		if (plan.header_rows > 0 && static_cast<std::size_t>(index) + 1 == plan.header_rows) {
			v.rules.push_back({
				.line = line,
				.x0 = origin,
				.x1 = origin + plan.width,
				.y = 1.f,
				.thickness = markdown::rule_thickness,
				.color = sty.color_border,
			});
		}
	}
}

auto gse::ide::agent::trailing_blank(const transcript_view& v) -> bool {
	return v.buffer.lines.empty() || markdown::trim(v.buffer.lines.back()).empty();
}

auto gse::ide::agent::push_gap(transcript_view& v, const transcript_cursor& cursor) -> void {
	if (trailing_blank(v)) {
		return;
	}
	v.buffer.lines.emplace_back();
	v.line_rows.push_back(cursor.row);
}

auto gse::ide::agent::code_fence_language(const std::string_view line) -> std::string_view {
	const std::optional<markdown::fence_marker> marker = markdown::fence_at(line);
	if (!marker) {
		return {};
	}
	return markdown::trim(markdown::trim(line).substr(marker->length));
}

auto gse::ide::agent::highlighted_language(const std::string_view tag) -> bool {
	constexpr std::array known{
		std::string_view("c"),
		std::string_view("cc"),
		std::string_view("cpp"),
		std::string_view("c++"),
		std::string_view("cxx"),
		std::string_view("h"),
		std::string_view("hpp"),
		std::string_view("hxx"),
		std::string_view("cppm"),
		std::string_view("ixx"),
		std::string_view("slang"),
		std::string_view("hlsl"),
		std::string_view("glsl"),
	};

	std::string folded;
	folded.reserve(tag.size());
	for (const char c : tag) {
		folded.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
	}
	return std::ranges::find(known, folded) != known.end();
}

auto gse::ide::agent::style_runs(const std::span<const markdown::rendered_run> runs, const gui::style& sty, const markdown::display_style& base, std::vector<gui::text_run>& out) -> void {
	const markdown::family group = family_of(base.face);
	out.clear();
	out.reserve(runs.size());
	for (const markdown::rendered_run& run : runs) {
		const markdown::display_style shown = markdown::style_of(run.tone, group, sty, base.color);
		out.push_back({
			.start = run.start,
			.end = run.end,
			.color = shown.color,
			.face = shown.face,
		});
	}
}

auto gse::ide::agent::highlight_runs(const std::span<const gui::text_span> spans, const std::uint32_t line, std::vector<gui::text_run>& out) -> void {
	const auto found = std::ranges::equal_range(spans, line, {}, &gui::text_span::line);
	out.clear();
	out.reserve(found.size());
	for (const gui::text_span& span : found) {
		out.push_back({
			.start = span.start_col,
			.end = span.end_col,
			.color = span.color,
			.face = gui::text_face::code,
		});
	}
}

auto gse::ide::agent::push_markup_line(transcript_view& v, const markup_line& parsed, const transcript_metrics& metrics, transcript_cursor& cursor) -> void {
	const bool mixed = std::ranges::any_of(
		parsed.runs,
		[](const gui::text_run& run) {
			return family_of(run.face) == markdown::family::monospace;
		}
	);
	const bool proportional = family_of(parsed.base.face) == markdown::family::proportional;
	const font& face = proportional && !mixed ? metrics.body : metrics.face;

	const auto opened = static_cast<std::uint32_t>(v.buffer.lines.size());
	const std::size_t lead = cursor.first ? cursor.prefix.size() : cursor.indent.size();
	const std::size_t rows = gui::append_wrapped(
		v.buffer,
		v.spans,
		{
			.text = parsed.text,
			.runs = parsed.runs,
			.color = parsed.base.color,
			.face = parsed.base.face,
			.scale = parsed.base.scale,
		},
		{
			.face = face,
			.size = metrics.scale,
			.width = cursor.available,
			.lead = cursor.first ? cursor.prefix : std::string_view(cursor.indent),
			.indent = cursor.indent,
			.lead_color = cursor.prefix_color,
			.wrap = cursor.wrap,
		}
	);

	v.line_rows.insert(v.line_rows.end(), rows, cursor.row);
	cursor.first = cursor.first && rows == 0;

	std::size_t offset = 0;
	for (std::uint32_t line = opened; line < opened + rows && !parsed.links.empty(); ++line) {
		const std::size_t column = line == opened ? lead : cursor.indent.size();
		const std::string_view segment = std::string_view(v.buffer.lines[line]).substr(
			std::min(column, v.buffer.lines[line].size())
		);
		offset = std::min(parsed.text.find(segment, offset), parsed.text.size());
		for (const markdown::rendered_link& link : parsed.links) {
			const std::size_t from = std::max(link.start, offset);
			const std::size_t to = std::min(link.end, offset + segment.size());
			if (from < to) {
				v.targets.push_back({
					.line = line,
					.start_col = static_cast<std::uint32_t>(column + from - offset),
					.end_col = static_cast<std::uint32_t>(column + to - offset),
					.target = link.target,
				});
			}
		}
		offset += segment.size();
	}
}

auto gse::ide::agent::push_transcript_line(transcript_view& v, const gui::style& sty, const transcript_line& line, const transcript_metrics& metrics) -> void {
	const float wrap_width = line.wrap_width > 0.f ? line.wrap_width : metrics.width;
	transcript_cursor cursor{
		.prefix = line.prefix,
		.indent = std::string(line.prefix.size(), ' '),
		.prefix_color = line.color,
		.available = wrap_width - metrics.face.width(line.prefix, metrics.scale),
		.row = line.row,
	};

	const std::vector<std::string> raw = to_lines(line.text);
	std::vector<std::string> sources;
	sources.reserve(raw.size());
	for (const std::string& row : raw) {
		sources.push_back(expand_tabs(row));
	}

	if (!line.markdown) {
		for (const std::string& row : sources) {
			push_markup_line(
				v,
				{ .text = row, .base = { .color = line.color, .face = line.face } },
				metrics,
				cursor
			);
		}
		return;
	}

	const std::vector<std::string_view> views(sources.begin(), sources.end());
	const std::vector<markdown::line_info> classified = markdown::classify(views);

	std::vector<markdown::run> scratch;
	std::vector<gui::text_run> tinted;
	markdown::rendered_line rendered;
	std::optional<std::string_view> fence;

	for (std::size_t i = 0; i < sources.size(); ++i) {
		if (classified[i].shape == markdown::block::blank && trailing_blank(v)) {
			continue;
		}

		if (!markdown::verbatim(classified[i].shape)) {
			if (const std::size_t last = table_extent(sources, i); last > i) {
				cursor.wrap = false;
				push_table(v, sty, std::span(views).subspan(i, last - i + 1), metrics, cursor);
				cursor.wrap = true;
				i = last;
				continue;
			}
		}

		if (classified[i].shape == markdown::block::fence) {
			if (i + 1 < sources.size()) {
				push_gap(v, cursor);
			}
			fence = fence ? std::nullopt : std::optional(code_fence_language(views[i]));
			continue;
		}

		if (classified[i].shape == markdown::block::code && fence && highlighted_language(*fence)) {
			std::size_t last = i;
			while (last + 1 < sources.size() && classified[last + 1].shape == markdown::block::code) {
				++last;
			}
			push_code_block(
				v,
				std::span(sources).subspan(i, last - i + 1),
				{ .color = sty.color_text, .face = gui::text_face::code },
				metrics,
				cursor
			);
			i = last;
			continue;
		}

		const markdown::display_style base = line_base_style(sty, classified[i], line.color);
		markdown::render_line(views[i], classified[i], scratch, rendered);
		style_runs(rendered.runs, sty, base, tinted);
		push_markup_line(
			v,
			{ .text = rendered.text, .runs = tinted, .links = rendered.links, .base = base },
			metrics,
			cursor
		);
	}
}

auto gse::ide::agent::push_code_block(transcript_view& v, const std::span<const std::string> body, const markdown::display_style& base, const transcript_metrics& metrics, transcript_cursor& cursor) -> void {
	std::string source;
	for (const auto [index, row] : std::views::enumerate(body)) {
		if (index > 0) {
			source.push_back('\n');
		}
		source += row;
	}

	const std::vector<gui::text_span> spans = syntax_producer::highlight(source, nullptr);
	std::vector<gui::text_run> tinted;

	for (const auto [index, row] : std::views::enumerate(body)) {
		highlight_runs(spans, static_cast<std::uint32_t>(index), tinted);
		push_markup_line(v, { .text = row, .runs = tinted, .base = base }, metrics, cursor);
	}
}

auto gse::ide::agent::quiet_tool(const transcript_row& row) -> bool {
	if (row.kind != row_kind::tool) {
		return false;
	}
	return row.added.empty() && row.removed.empty() && !row.text.starts_with(mcp_tool_prefix);
}

auto gse::ide::agent::grouped_row(const transcript_row& row) -> bool {
	return quiet_tool(row);
}

auto gse::ide::agent::group_summary(const group_marker& group) -> std::string {
	return std::format("used {} tool{}", group.rows, group.rows == 1 ? "" : "s");
}

auto gse::ide::agent::group_detail(const session& s, const group_marker& group) -> std::string {
	std::string out;
	for (std::uint32_t i = group.row; i < group.row + group.rows && i < s.rows.size(); ++i) {
		if (i - group.row == group_detail_rows) {
			out += std::format("\n+{} more", group.rows - group_detail_rows);
			break;
		}
		if (!out.empty()) {
			out.push_back('\n');
		}
		out += tool_action(s.rows[i]);
	}
	return out;
}

auto gse::ide::agent::chat_row(const transcript_row& row) -> bool {
	return row.kind == row_kind::user || row.kind == row_kind::answer || row.kind == row_kind::text;
}

auto gse::ide::agent::after_bubble(const transcript_view& v) -> bool {
	return !v.blocks.empty() && v.blocks.back().last_line + 1 == v.buffer.lines.size();
}

auto gse::ide::agent::chat_bubble(const gui::style& sty, const transcript_row& row, const std::uint32_t first_line, const std::uint32_t last_line) -> gui::text_block {
	const bool mine = row.kind != row_kind::text;
	return {
		.first_line = first_line,
		.last_line = last_line,
		.fill = { vec3f(mine ? sty.tab.cell.selected.fill : sty.panel_alt.fill), 1.f },
		.border = mine ? sty.color_accent : sty.color_border,
		.align_right = mine,
	};
}

auto gse::ide::agent::link_at(const transcript_view& v, const std::uint32_t line) -> const link_marker* {
	const auto above = std::ranges::upper_bound(v.links, line, {}, &link_marker::first_line);
	if (above == v.links.begin()) {
		return nullptr;
	}

	const auto found = std::prev(above);
	return line <= found->last_line ? &*found : nullptr;
}

auto gse::ide::agent::target_at(const transcript_view& v, const std::uint32_t line, const std::uint32_t column) -> const target_marker* {
	const auto on_line = std::ranges::equal_range(v.targets, line, {}, &target_marker::line);
	const auto found = std::ranges::find_if(
		on_line,
		[column](const target_marker& t) {
			return column >= t.start_col && column < t.end_col;
		}
	);
	return found == on_line.end() ? nullptr : &*found;
}

auto gse::ide::agent::group_expanded(const session& s, const std::uint32_t row) -> bool {
	return std::ranges::find(s.expanded_groups, row) != s.expanded_groups.end();
}

auto gse::ide::agent::expand_tabs(const std::string_view text) -> std::string {
	std::string out;
	out.reserve(text.size());
	for (const char c : text) {
		if (c == '\t') {
			out.append(transcript_tab_width - out.size() % transcript_tab_width, ' ');
		}
		else {
			out.push_back(c);
		}
	}
	return out;
}

auto gse::ide::agent::clip_columns(const std::string_view text, const std::size_t offset, const std::size_t width) -> std::string_view {
	if (offset >= text.size() || width == 0) {
		return {};
	}

	std::size_t start = offset;
	while (start < text.size() && (static_cast<unsigned char>(text[start]) & 0xc0) == 0x80) {
		++start;
	}

	std::size_t end = std::min(text.size(), start + width);
	while (end > start && end < text.size() && (static_cast<unsigned char>(text[end]) & 0xc0) == 0x80) {
		--end;
	}
	return text.substr(start, end - start);
}

auto gse::ide::agent::column_overflow(const std::string_view text, const std::size_t width) -> std::size_t {
	return text.size() > width ? text.size() - width : 0;
}

auto gse::ide::agent::diff_view_for(transcript_view& v, const std::uint32_t row) -> diff_view& {
	if (const auto found = std::ranges::find(v.diffs, row, &diff_view::row); found != v.diffs.end()) {
		return *found;
	}

	v.diffs.push_back({ .row = row });
	return v.diffs.back();
}

auto gse::ide::agent::relayout_from(transcript_view& v, const std::uint32_t row) -> void {
	const auto found = std::ranges::find(v.line_rows, row);
	if (found == v.line_rows.end()) {
		return;
	}

	truncate_transcript(v, static_cast<std::uint32_t>(std::distance(v.line_rows.begin(), found)));
	while (!v.groups.empty() && v.groups.back().row >= row) {
		v.groups.pop_back();
	}
	v.flushed_rows = row;
}

auto gse::ide::agent::canvas_named(const session& s, const std::string_view name) -> const canvas_record* {
	const auto found = std::ranges::find(s.canvases, name, &canvas_record::name);
	return found == s.canvases.end() ? nullptr : &*found;
}

auto gse::ide::agent::push_canvas(const session& s, transcript_view& v, const transcript_row& row, const std::uint32_t index, const transcript_metrics& metrics) -> void {
	const canvas_record* record = canvas_named(s, row.text);
	const float line = metrics.face.line_height(metrics.scale);
	if (!record || line <= 0.f) {
		return;
	}

	const auto found = std::ranges::find(v.canvases, index, &canvas_view::row);
	canvas_view& view = found != v.canvases.end() ? *found : v.canvases.emplace_back(canvas_view{ .row = index });
	view.first_line = static_cast<std::uint32_t>(v.buffer.lines.size());

	const auto reserved = static_cast<std::uint32_t>(std::ceil(record->size[1] / line));
	for (std::uint32_t i = 0; i < reserved; ++i) {
		v.buffer.lines.emplace_back();
		v.line_rows.push_back(index);
	}
}

auto gse::ide::agent::update_diff_scroll(const gui::draw_context& ctx, transcript_view& v, const rectf& area, const float advance) -> std::optional<std::uint32_t> {
	if (advance <= 0.f) {
		return {};
	}

	constexpr gui::scroll_config bar = {
		.auto_hide_scrollbar = false,
		.middle_click_auto_scroll = false,
	};
	const gui::text_area_layout geometry = gui::text_area_layout_of(
		ctx,
		{
			.buffer = v.buffer,
			.state = v.state,
			.rect = area,
			.spans = v.spans,
			.stops = v.stops,
			.blocks = v.blocks,
			.indent_width = transcript_tab_width,
		}
	);
	std::optional<std::uint32_t> stale;

	for (diff_view& view : v.diffs) {
		if (view.line == unplaced_line || view.first_line == unplaced_line || view.overflow == 0 || view.width <= diff_indent) {
			if (view.columns > 0) {
				view.columns = 0;
				view.scroll = {};
				stale = stale ? std::min(*stale, view.row) : view.row;
			}
			continue;
		}

		const float body_top = geometry.top - geometry.line_top(view.first_line);
		const float bar_center = geometry.top - geometry.line_top(view.line) - geometry.line_extent(view.line) * 0.5f;
		const float top = std::min(body_top, area.top());
		const float bottom = std::max(bar_center - bar.scrollbar_width * 0.5f, area.bottom());

		if (top - bottom <= bar.scrollbar_width) {
			continue;
		}

		const rectf body = rectf::from_position_size(
			{ geometry.text_left + static_cast<float>(diff_indent) * advance, top },
			{ static_cast<float>(view.width - diff_indent) * advance, top - bottom }
		);

		gui::scroll_area(
			ctx,
			view.scroll,
			body,
			{ body.width() + static_cast<float>(view.overflow) * advance, body.height() },
			bar
		);

		if (const auto columns = static_cast<std::size_t>(std::max(0.f, view.scroll.x.offset) / advance); columns != view.columns) {
			view.columns = columns;
			stale = stale ? std::min(*stale, view.row) : view.row;
		}
	}

	return stale;
}

auto gse::ide::agent::hunk_start_line(const transcript_row& row) -> std::uint32_t {
	if (row.file.empty()) {
		return 1;
	}
	const std::vector<std::string> lines = file_lines(row.file);
	return locate_lines(lines, row.removed)
		.or_else([&] { return locate_lines(lines, row.added); })
		.value_or(1);
}

auto gse::ide::agent::push_diff_line(transcript_view& v, const gui::style& sty, const std::uint32_t index, const diff_layout& layout, const std::span<const diff_cell> cells) -> void {
	const auto line = static_cast<std::uint32_t>(v.buffer.lines.size());
	std::string text(diff_indent, ' ');

	for (std::size_t i = 0; i < cells.size(); ++i) {
		const diff_cell& cell = cells[i];
		const std::string number = cell.number > 0 ? std::to_string(cell.number) : std::string{};
		const auto marked = static_cast<std::uint32_t>(text.size());

		text.append(layout.gutter - std::min(layout.gutter, number.size()), ' ');
		text += number;
		text.push_back(' ');
		v.spans.push_back({
			.line = line,
			.start_col = marked,
			.end_col = static_cast<std::uint32_t>(text.size()),
			.color = sty.color_text_disabled,
		});

		const auto body = static_cast<std::uint32_t>(text.size());
		text += cell.text;
		v.spans.push_back({
			.line = line,
			.start_col = body,
			.end_col = static_cast<std::uint32_t>(text.size()),
			.color = cell.color,
		});

		if (i + 1 < cells.size()) {
			text.append(layout.width - std::min(layout.width, cell.text.size()) + diff_gap, ' ');
		}
	}

	v.buffer.lines.push_back(std::move(text));
	v.line_rows.push_back(index);
}

auto gse::ide::agent::push_diff_side(transcript_view& v, const gui::style& sty, diff_view& view, const std::span<const std::string> lines, const std::uint32_t start, const std::uint32_t index, const diff_layout& layout, const vec4f& color) -> void {
	for (std::size_t i = 0; i < lines.size(); ++i) {
		const std::string expanded = expand_tabs(lines[i]);
		view.overflow = std::max(view.overflow, column_overflow(expanded, layout.width));

		const std::array<diff_cell, 1> cells = {
			diff_cell{
				.number = start + static_cast<std::uint32_t>(i),
				.text = clip_columns(expanded, layout.offset, layout.width),
				.color = color,
			},
		};
		push_diff_line(v, sty, index, layout, cells);
	}
}

auto gse::ide::agent::push_diff(transcript_view& v, const gui::style& sty, transcript_row& row, const std::uint32_t index, const transcript_metrics& metrics) -> void {
	if (row.removed.empty() && row.added.empty()) {
		return;
	}

	if (!row.start_line) {
		row.start_line = hunk_start_line(row);
	}

	const std::uint32_t start = *row.start_line;
	const std::size_t pairs = std::max(row.removed.size(), row.added.size());
	const std::size_t gutter = std::to_string(start + static_cast<std::uint32_t>(pairs)).size();

	const float advance = metrics.face.width("0", metrics.scale);
	const auto columns = advance > 0.f ? static_cast<std::size_t>(metrics.width / advance) : 0;
	const std::size_t fixed = diff_indent + (gutter + 1) * 2 + diff_gap;
	const std::size_t side = columns > fixed ? (columns - fixed) / 2 : 0;

	const std::size_t stacked = diff_indent + gutter + 1;
	const bool split = !row.removed.empty() && !row.added.empty() && side >= diff_min_side_columns;

	diff_view& view = diff_view_for(v, index);
	view.overflow = 0;
	view.first_line = static_cast<std::uint32_t>(v.buffer.lines.size());

	const diff_layout layout = {
		.gutter = gutter,
		.width = split ? side : std::max(diff_min_columns, columns > stacked ? columns - stacked : 0),
		.offset = view.columns,
	};
	view.width = static_cast<std::uint32_t>(split ? fixed + side * 2 : stacked + layout.width);

	if (!split) {
		push_diff_side(v, sty, view, row.removed, start, index, layout, sty.color_removed);
		push_diff_side(v, sty, view, row.added, start, index, layout, sty.color_added);
	}

	for (std::size_t i = 0; split && i < pairs; ++i) {
		const std::string left = i < row.removed.size() ? expand_tabs(row.removed[i]) : std::string{};
		const std::string right = i < row.added.size() ? expand_tabs(row.added[i]) : std::string{};
		view.overflow = std::max(
			{ view.overflow, column_overflow(left, side), column_overflow(right, side) }
		);

		const std::array<diff_cell, 2> cells = {
			diff_cell{
				.number = i < row.removed.size() ? start + static_cast<std::uint32_t>(i) : 0,
				.text = clip_columns(left, layout.offset, side),
				.color = sty.color_removed,
			},
			diff_cell{
				.number = i < row.added.size() ? start + static_cast<std::uint32_t>(i) : 0,
				.text = clip_columns(right, layout.offset, side),
				.color = sty.color_added,
			},
		};
		push_diff_line(v, sty, index, layout, cells);
	}

	if (view.overflow == 0) {
		view.line = unplaced_line;
		view.first_line = unplaced_line;
		return;
	}

	view.line = static_cast<std::uint32_t>(v.buffer.lines.size());
	v.buffer.lines.emplace_back();
	v.line_rows.push_back(index);
}

auto gse::ide::agent::push_change_summary(transcript_view& v, const gui::style& sty, const transcript_row& row, const std::uint32_t index) -> void {
	const auto line = static_cast<std::uint32_t>(v.buffer.lines.size());
	std::string text(diff_indent, ' ');

	const auto append = [&](const std::string_view piece, const vec4f& color) {
		const auto start = static_cast<std::uint32_t>(text.size());
		text += piece;
		v.spans.push_back({
			.line = line,
			.start_col = start,
			.end_col = static_cast<std::uint32_t>(text.size()),
			.color = color,
		});
	};

	append(row.file.filename().generic_display_string(), sty.color_file);

	if (!row.added.empty()) {
		text.append(diff_gap, ' ');
		append(std::format("+{}", row.added.size()), sty.color_added);
	}
	if (!row.removed.empty()) {
		text.append(diff_gap, ' ');
		append(std::format("-{}", row.removed.size()), sty.color_removed);
	}

	v.buffer.lines.push_back(std::move(text));
	v.line_rows.push_back(index);
}

auto gse::ide::agent::group_at(const transcript_view& v, const std::uint32_t line) -> const group_marker* {
	const auto found = std::ranges::find(v.groups, line, &group_marker::toggle_line);
	return found == v.groups.end() ? nullptr : &*found;
}

auto gse::ide::agent::marker_at(const transcript_view& v, const std::uint32_t line) -> const group_marker* {
	if (const group_marker* group = group_at(v, line)) {
		return group;
	}
	if (const auto found = std::ranges::find(v.previews, line, &group_marker::toggle_line); found != v.previews.end()) {
		return &*found;
	}
	return nullptr;
}

auto gse::ide::agent::toggle_marker(session& s, transcript_view& v, const group_marker& marker) -> void {
	const std::uint32_t row = marker.row;
	const std::uint32_t line = marker.line;

	if (const auto found = std::ranges::find(s.expanded_groups, row); found != s.expanded_groups.end()) {
		s.expanded_groups.erase(found);
	}
	else {
		s.expanded_groups.push_back(row);
	}

	if (line < v.state.line_tops.size()) {
		v.state.scroll.y.offset = v.state.line_tops[line];
		v.state.scroll.y.target = v.state.scroll.y.offset;
	}
	v.state.tail_pinned = false;

	truncate_transcript(v, line);
	std::erase_if(
		v.groups,
		[line](const group_marker& held) {
			return held.line >= line;
		}
	);
	v.flushed_rows = row;

	for (transcript_view* sibling : views_of(s)) {
		if (sibling != &v) {
			relayout_from(*sibling, row);
		}
	}
}

auto gse::ide::agent::truncate_transcript(transcript_view& v, const std::uint32_t line) -> void {
	v.buffer.lines.resize(line);
	v.line_rows.resize(line);
	while (!v.spans.empty() && v.spans.back().line >= line) {
		v.spans.pop_back();
	}
	while (!v.stops.empty() && v.stops.back().line >= line) {
		v.stops.pop_back();
	}
	while (!v.rules.empty() && v.rules.back().line >= line) {
		v.rules.pop_back();
	}
	while (!v.blocks.empty() && v.blocks.back().last_line >= line) {
		v.blocks.pop_back();
	}
	while (!v.links.empty() && v.links.back().last_line >= line) {
		v.links.pop_back();
	}
	while (!v.targets.empty() && v.targets.back().line >= line) {
		v.targets.pop_back();
	}
	std::erase_if(
		v.previews,
		[line](const group_marker& held) {
			return held.line >= line;
		}
	);
	for (diff_view& view : v.diffs) {
		if (view.line != unplaced_line && view.line >= line) {
			view.line = unplaced_line;
			view.first_line = unplaced_line;
		}
	}
	for (canvas_view& view : v.canvases) {
		if (view.first_line != unplaced_line && view.first_line >= line) {
			view.first_line = unplaced_line;
		}
	}
}

auto gse::ide::agent::push_answer(transcript_view& v, const gui::style& sty, const transcript_row& row, const std::uint32_t index, const transcript_metrics& metrics) -> void {
	for (const question_option& option : row.options) {
		push_transcript_line(
			v,
			sty,
			{
				.prefix = option.chosen ? "[x] " : "[ ] ",
				.text = option.label,
				.color = option.chosen ? sty.color_accent : sty.color_text_secondary,
				.face = gui::text_face::text,
				.row = index,
				.wrap_width = metrics.width * chat_wrap_fraction,
			},
			metrics
		);
	}

	if (!row.detail.empty()) {
		push_transcript_line(
			v,
			sty,
			{
				.prefix = "",
				.text = row.detail,
				.color = sty.color_text,
				.face = gui::text_face::text,
				.row = index,
				.wrap_width = metrics.width * chat_wrap_fraction,
			},
			metrics
		);
	}
}

auto gse::ide::agent::push_row(session& s, transcript_view& v, const gui::style& sty, transcript_row& row, const std::uint32_t index, const transcript_metrics& metrics) -> void {
	const bool chat = chat_row(row);
	const auto entered = static_cast<std::uint32_t>(v.buffer.lines.size());
	if ((chat || after_bubble(v)) && !v.buffer.lines.empty()) {
		v.buffer.lines.emplace_back();
		v.line_rows.push_back(index);
	}

	const auto opened = static_cast<std::uint32_t>(v.buffer.lines.size());
	const row_style look = style_of(row.kind);

	push_transcript_line(
		v,
		sty,
		{
			.prefix = look.prefix,
			.text = row.text,
			.color = sty.*look.color,
			.face = gui::text_face::text,
			.row = index,
			.wrap_width = chat && row.kind != row_kind::text ? metrics.width * chat_wrap_fraction : 0.f,
			.markdown = row.kind == row_kind::text,
		},
		metrics
	);

	const bool edit = !row.added.empty() || !row.removed.empty();
	const bool compact = edit && v.filter != row_filter::changes;

	if (row.kind == row_kind::answer) {
		push_answer(v, sty, row, index, metrics);
	}
	else if (compact) {
		push_change_summary(v, sty, row, index);
	}
	else if (!row.detail.empty()) {
		push_transcript_line(
			v,
			sty,
			{
				.prefix = "    ",
				.text = row.detail,
				.color = row.file.empty() ? sty.color_text_secondary : sty.color_file,
				.face = verbatim_detail(row) ? gui::text_face::code : gui::text_face::text,
				.row = index,
				.markdown = row.kind == row_kind::phase,
			},
			metrics
		);
	}

	if (!row.file.empty()) {
		v.links.push_back({
			.first_line = opened,
			.last_line = static_cast<std::uint32_t>(v.buffer.lines.size()) - 1,
			.row = index,
		});
	}

	if (!compact) {
		push_diff(v, sty, row, index, metrics);
	}

	if (row.kind == row_kind::canvas) {
		push_canvas(s, v, row, index, metrics);
	}

	const bool previewable = row.kind == row_kind::user || (row.kind == row_kind::tool && !edit);
	if (previewable && v.buffer.lines.size() - opened > row_preview_lines) {
		const bool expanded = group_expanded(s, index);
		if (!expanded) {
			truncate_transcript(v, opened + row_preview_lines);
		}

		const auto toggle = static_cast<std::uint32_t>(v.buffer.lines.size());
		push_transcript_line(
			v,
			sty,
			{
				.prefix = "",
				.text = expanded ? "show less" : "show more",
				.color = sty.color_accent,
				.face = gui::text_face::text,
				.row = index,
			},
			metrics
		);

		v.previews.push_back({ .row = index, .line = entered, .rows = 1, .toggle_line = toggle });
	}

	if (chat && v.buffer.lines.size() > opened) {
		v.blocks.push_back(
			chat_bubble(sty, row, opened, static_cast<std::uint32_t>(v.buffer.lines.size()) - 1)
		);
	}
}

auto gse::ide::agent::shows(const row_filter filter, const transcript_row& row) -> bool {
	switch (filter) {
		case row_filter::all:
			return true;
		case row_filter::conversation:
			return row.kind != row_kind::tool && row.kind != row_kind::question;
		case row_filter::changes:
			return !row.file.empty() && !(row.added.empty() && row.removed.empty());
	}
	return true;
}

auto gse::ide::agent::reset_view(transcript_view& v) -> void {
	v.buffer.lines.clear();
	v.spans.clear();
	v.stops.clear();
	v.rules.clear();
	v.blocks.clear();
	v.links.clear();
	v.targets.clear();
	v.line_rows.clear();
	v.groups.clear();
	v.previews.clear();
	v.flushed_rows = 0;
	for (diff_view& view : v.diffs) {
		view.line = unplaced_line;
		view.first_line = unplaced_line;
	}
	for (canvas_view& view : v.canvases) {
		view.first_line = unplaced_line;
	}
}

auto gse::ide::agent::views_of(session& s) -> std::array<transcript_view*, 5> {
	return { &s.full, &s.changes, &s.everything, &s.followup, &s.live_run };
}

auto gse::ide::agent::sync_transcript(session& s, transcript_view& v, const gui::style& sty, const transcript_metrics& metrics) -> void {
	const std::uint64_t key = gui::style_key(sty);
	if (std::abs(v.wrap_width - metrics.width) > 0.5f || v.style_key != key) {
		v.wrap_width = metrics.width;
		v.style_key = key;
		reset_view(v);
	}

	for (v.flushed_rows = std::max(v.flushed_rows, v.first_row); v.flushed_rows < s.rows.size(); ++v.flushed_rows) {
		transcript_row& row = s.rows[v.flushed_rows];
		const auto row_index = static_cast<std::uint32_t>(v.flushed_rows);

		if (!shows(v.filter, row)) {
			continue;
		}

		if (v.filter == row_filter::changes) {
			if (const std::optional<std::string> section = run_section_of(s, row_index)) {
				push_transcript_line(
					v,
					sty,
					{
						.text = *section,
						.color = sty.color_text_secondary,
						.face = gui::text_face::text,
						.row = row_index,
					},
					metrics
				);
			}
		}

		if (!grouped_row(row)) {
			push_row(s, v, sty, row, row_index, metrics);
			continue;
		}

		if (v.flushed_rows > 0 && !v.groups.empty() && grouped_row(s.rows[v.flushed_rows - 1])) {
			truncate_transcript(v, v.groups.back().line);
		}
		else {
			if (after_bubble(v)) {
				v.buffer.lines.emplace_back();
				v.line_rows.push_back(row_index);
			}
			v.groups.push_back({
				.row = row_index,
				.line = static_cast<std::uint32_t>(v.buffer.lines.size()),
			});
		}

		group_marker& group = v.groups.back();
		group.rows = row_index - group.row + 1;

		const bool expanded = group_expanded(s, group.row);
		group.toggle_line = group.line;

		push_transcript_line(
			v,
			sty,
			{
				.prefix = expanded ? "- " : "+ ",
				.text = group_summary(group),
				.color = sty.*style_of(row_kind::tool).color,
				.face = gui::text_face::text,
				.row = group.row,
			},
			metrics
		);

		if (!expanded) {
			continue;
		}

		for (std::uint32_t i = group.row; i <= row_index; ++i) {
			push_row(s, v, sty, s.rows[i], i, metrics);
		}
	}
}
