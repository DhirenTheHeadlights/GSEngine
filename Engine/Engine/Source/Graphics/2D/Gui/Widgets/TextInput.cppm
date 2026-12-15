export module gse.graphics:text_input_widget;

import gse.assets;
import gse.concurrency;
import gse.containers;
import gse.core;
import gse.diag;
import gse.ecs;
import gse.gpu;
import gse.math;
import gse.meta;
import gse.os;
import gse.time;
import std;

import :font;
import :ids;
import :input_layers;
import :interaction;
import :styles;
import :surface_paint;
import :text_select;
import :types;
import :widget_skin;

export namespace gse::gui {
	struct text_input_state {
		int caret = 0;
		int anchor = 0;
		float scroll_x = 0.f;
		deadline_timer blink;
		bool blink_on = true;
		deadline_timer repeat;
		interaction::click_state click;
		int select_granularity = 0;
		int select_origin = 0;
		bool selecting = false;
		bool password = false;
	};

	enum class text_input_result : std::uint8_t {
		editing,
		submitted,
		cancelled,
	};
}

namespace gse::gui::draw {
	auto text_input_in_rect(
		const draw_context& ctx,
		id widget_id,
		std::string& buffer,
		text_input_state& state,
		const rectf& box_rect,
		id& hot_widget_id,
		id& focus_widget_id,
		resource::handle<font> font = {}
	) -> text_input_result;

	auto text_input(
		const draw_context& ctx,
		const std::string& name,
		std::string& buffer,
		text_input_state& state,
		id& hot_widget_id,
		id& focus_widget_id,
		resource::handle<font> font = {}
	) -> text_input_result;
}

export namespace gse::gui {
	struct text_input {
		using result = text_input_result;
		struct params {
			std::string_view name;
			std::string& buffer;
			text_input_state& state;
			std::optional<rectf> rect{};
			id widget_id{};
			resource::handle<font> font{};
		};
		static auto draw(const draw_context& ctx, const params& p, id& hot, id&, id& focus) -> text_input_result {
			if (p.rect) {
				return draw::text_input_in_rect(
					ctx,
					p.widget_id.exists() ? p.widget_id : ids::make(p.name),
					p.buffer,
					p.state,
					*p.rect,
					hot,
					focus,
					p.font
				);
			}
			return draw::text_input(
				ctx,
				std::string(p.name),
				p.buffer,
				p.state,
				hot,
				focus,
				p.font
			);
		}
	};
}

namespace gse::gui::draw {
	auto flatten_newlines(
		std::string text
	) -> std::string;
}

auto gse::gui::draw::flatten_newlines(const std::string text) -> std::string {
	std::string out;
	out.reserve(text.size());
	bool pending_break = false;
	for (const char c : text) {
		if (c == '\r' || c == '\n') {
			pending_break = !out.empty();
			continue;
		}
		if (pending_break) {
			out += ' ';
			pending_break = false;
		}
		out += c;
	}
	return out;
}

auto gse::gui::draw::text_input(const draw_context& ctx, const std::string& name, std::string& buffer, text_input_state& state, id& hot_widget_id, id& focus_widget_id, const resource::handle<font> font) -> text_input_result {
	if (!ctx.current_menu) {
		return text_input_result::editing;
	}

	const id widget_id = ids::make_from_key(hash_of(name, "##Input"));

	const auto text_view = ctx.fonts.text.resolve();
	const float widget_height = text_view->line_height(ctx.style.font_size) + ctx.style.padding * 0.5f;
	const rectf content_rect = ctx.current_menu->rect.inset(
		{ ctx.style.padding, ctx.style.padding }
	);

	const rectf row_rect = rectf::from_position_size(
		{ content_rect.left(), ctx.layout_cursor.y() },
		{ content_rect.width(), widget_height }
	);

	const float label_width = content_rect.width() * ctx.style.label_column_ratio;

	const rectf label_rect = rectf::from_position_size(
		row_rect.top_left(),
		{ label_width, widget_height }
	);

	const rectf box_rect = rectf::from_position_size(
		{ row_rect.left() + label_width, row_rect.top() },
		{ content_rect.width() - label_width, widget_height }
	);

	draw::label(
		ctx,
		label_rect,
		name,
		ctx.style.input.label,
		{ .color = ctx.style.input.label_color, .font = font, .clip_rect = label_rect }
	);

	const text_input_result result = text_input_in_rect(
		ctx,
		widget_id,
		buffer,
		state,
		box_rect,
		hot_widget_id,
		focus_widget_id,
		font
	);

	ctx.layout_cursor.y() -= widget_height + ctx.style.padding;
	return result;
}

auto gse::gui::draw::text_input_in_rect(const draw_context& ctx, const id widget_id, std::string& buffer, text_input_state& state, const rectf& box_rect, id& hot_widget_id, id& focus_widget_id, const resource::handle<font> font) -> text_input_result {
	text_input_result result = text_input_result::editing;
	const auto fnt = ctx.fonts.face_or(font);
	const auto fnt_view = fnt.resolve();
	const input_skin& skin = ctx.style.input;
	const float text_padding = skin.text_padding;
	const float caret_extent = skin.caret_width;
	constexpr time blink_interval = milliseconds(500.f);
	constexpr time repeat_delay = milliseconds(400.f);
	constexpr time repeat_interval = milliseconds(33.f);
	state.caret = std::clamp(state.caret, 0, static_cast<int>(buffer.size()));
	state.anchor = std::clamp(state.anchor, 0, static_cast<int>(buffer.size()));

	const bool hovered = ctx.hovers(box_rect);

	if (hovered) {
		hot_widget_id = widget_id;
	}

	if (ctx.hit_regions) {
		ctx.hit_regions->block_text_selection(box_rect);
	}

	if (ctx.mouse_pressed_for(box_rect)) {
		focus_widget_id = widget_id;
	}
	else if (ctx.mouse_pressed() && focus_widget_id == widget_id && ctx.input_available()) {
		focus_widget_id = {};
	}

	const bool focused = (focus_widget_id == widget_id);

	auto pick_index_from_x = [&](const float x_local) -> int {
		const int n = static_cast<int>(buffer.size());
		const std::vector<float> offsets = fnt_view->caret_offsets(
			state.password ? std::string(buffer.size(), '*') : buffer,
			ctx.style.font_size
		);
		float best_dx = std::numeric_limits<float>::max();
		int best_k = 0;

		for (int k = 0; k <= n; ++k) {
			if (const float dx = std::abs(offsets[static_cast<std::size_t>(k)] - state.scroll_x - x_local); dx < best_dx) {
				best_dx = dx;
				best_k = k;
			}
		}

		return best_k;
	};

	auto classify_char = [](const char c) -> int {
		if (std::isalnum(static_cast<unsigned char>(c)) || c == '_') {
			return 1;
		}
		if (c == ' ' || c == '\t') {
			return 0;
		}
		return 2;
	};

	auto word_bounds = [&](const std::string_view text, const int index) -> std::pair<int, int> {
		const int n = static_cast<int>(text.size());
		if (n == 0) {
			return { 0, 0 };
		}
		const int i = std::clamp(index, 0, n - 1);
		const int cls = classify_char(text[static_cast<std::size_t>(i)]);
		int lo = i;
		int hi = i;
		while (lo > 0 && classify_char(text[static_cast<std::size_t>(lo - 1)]) == cls) {
			--lo;
		}
		while (hi + 1 < n && classify_char(text[static_cast<std::size_t>(hi + 1)]) == cls) {
			++hi;
		}
		return { lo, hi + 1 };
	};

	if (ctx.mouse_pressed_for(box_rect)) {
		const bool shift = ctx.key_held(key::left_shift) || ctx.key_held(key::right_shift);
		const float x_local = ctx.mouse_position().x() - box_rect.left();
		const int i = std::clamp(pick_index_from_x(x_local), 0, static_cast<int>(buffer.size()));
		interaction::register_click(state.click, { x_local, 0.f });
		state.select_origin = i;

		if (shift) {
			state.caret = i;
			state.select_granularity = 0;
		}
		else if (state.click.count == 3) {
			state.anchor = 0;
			state.caret = static_cast<int>(buffer.size());
			state.select_granularity = 2;
		}
		else if (state.click.count == 2) {
			const auto [lo, hi] = word_bounds(buffer, i);
			state.anchor = lo;
			state.caret = hi;
			state.select_granularity = 1;
		}
		else {
			state.caret = state.anchor = i;
			state.select_granularity = 0;
		}

		state.selecting = true;
		state.blink.arm(blink_interval);
		state.blink_on = true;
	}

	if (state.selecting) {
		if (ctx.mouse_held()) {
			const float x_local = ctx.mouse_position().x() - box_rect.left();
			const int current = std::clamp(
				pick_index_from_x(x_local),
				0,
				static_cast<int>(buffer.size())
			);
			if (state.select_granularity == 1) {
				const auto [anchor_lo, anchor_hi] = word_bounds(buffer, state.select_origin);
				const auto [current_lo, current_hi] = word_bounds(buffer, current);
				if (current < state.select_origin) {
					state.anchor = anchor_hi;
					state.caret = current_lo;
				}
				else {
					state.anchor = anchor_lo;
					state.caret = current_hi;
				}
			}
			else if (state.select_granularity == 0) {
				state.caret = current;
			}
			state.blink.arm(blink_interval);
			state.blink_on = true;
		}
		else {
			state.selecting = false;
		}
	}

	auto has_sel = [](const text_input_state& s) -> bool {
		return s.caret != s.anchor;
	};

	auto sel_range = [](const text_input_state& s) -> std::pair<int, int> {
		return s.caret < s.anchor ? std::pair{ s.caret, s.anchor } : std::pair{ s.anchor, s.caret };
	};

	if (ctx.mouse_pressed_for(box_rect, mouse_button::button_2)) {
		focus_widget_id = widget_id;
		const bool selection_now = has_sel(state);
		ctx.open_context_menu({
			.position = ctx.mouse_position(),
			.items = {
				{
					.label = "Copy",
					.action_id = static_cast<std::uint32_t>(text_edit_action::copy),
					.enabled = selection_now && !state.password,
				},
				{
					.label = "Cut",
					.action_id = static_cast<std::uint32_t>(text_edit_action::cut),
					.enabled = selection_now && !state.password,
				},
				{
					.label = "Paste",
					.action_id = static_cast<std::uint32_t>(text_edit_action::paste),
					.enabled = !ctx.clipboard().empty(),
				},
			},
			.target = widget_id,
			.tag = text_edit_menu_tag(),
		});
	}

	switch (ctx.take_text_edit(widget_id)) {
		case text_edit_action::copy:
			if (!state.password && has_sel(state)) {
				auto [a, b] = sel_range(state);
				ctx.set_clipboard(buffer.substr(a, b - a));
			}
			break;
		case text_edit_action::cut:
			if (!state.password && has_sel(state)) {
				auto [a, b] = sel_range(state);
				ctx.set_clipboard(buffer.substr(a, b - a));
				buffer.erase(a, b - a);
				state.caret = state.anchor = a;
			}
			break;
		case text_edit_action::paste:
			if (std::string paste = flatten_newlines(ctx.clipboard()); !paste.empty()) {
				if (has_sel(state)) {
					auto [a, b] = sel_range(state);
					buffer.erase(a, b - a);
					state.caret = state.anchor = a;
				}
				buffer.insert(state.caret, paste);
				state.caret += static_cast<int>(paste.size());
				state.anchor = state.caret;
			}
			break;
		case text_edit_action::none:
			break;
	}

	if (focused) {
		const bool shift = ctx.key_held(key::left_shift) || ctx.key_held(key::right_shift);
		const bool ctrl = ctx.key_held(key::left_control) || ctx.key_held(key::right_control);

		if (const std::string_view entered = ctx.text_entered(); !entered.empty() && !ctrl) {
			if (has_sel(state)) {
				auto [a, b] = sel_range(state);
				buffer.erase(a, b - a);
				state.caret = state.anchor = a;
			}

			buffer.insert(state.caret, entered);
			state.caret += static_cast<int>(entered.size());
			state.anchor = state.caret;
			state.blink.arm(blink_interval);
			state.blink_on = true;
		}

		auto move_caret = [&](int new_i) {
			new_i = std::clamp(new_i, 0, static_cast<int>(buffer.size()));
			if (shift) {
				state.caret = new_i;
			}
			else {
				state.caret = state.anchor = new_i;
			}
			state.blink.arm(blink_interval);
			state.blink_on = true;
		};

		auto word_left = [](const std::string_view t, int i) -> int {
			i = std::max(i, 0);
			while (i > 0 && !std::isalnum(static_cast<unsigned char>(t[i - 1]))) {
				--i;
			}
			while (i > 0 && std::isalnum(static_cast<unsigned char>(t[i - 1]))) {
				--i;
			}
			return i;
		};

		auto word_right = [](const std::string_view t, int i) -> int {
			const int n = static_cast<int>(t.size());
			while (i < n && !std::isalnum(static_cast<unsigned char>(t[i]))) {
				++i;
			}
			while (i < n && std::isalnum(static_cast<unsigned char>(t[i]))) {
				++i;
			}
			return i;
		};

		if (!state.password && ctrl && ctx.key_pressed_for(key::c) && has_sel(state)) {
			auto [a, b] = sel_range(state);
			ctx.set_clipboard(buffer.substr(a, b - a));
		}

		if (ctrl && ctx.key_pressed_for(key::a)) {
			state.anchor = 0;
			state.caret = static_cast<int>(buffer.size());
			state.select_granularity = 0;
			state.blink.arm(blink_interval);
			state.blink_on = true;
		}

		if (!state.password && ctrl && ctx.key_pressed_for(key::x) && has_sel(state)) {
			auto [a, b] = sel_range(state);
			ctx.set_clipboard(buffer.substr(a, b - a));
			buffer.erase(a, b - a);
			state.caret = state.anchor = a;
			state.blink.arm(blink_interval);
			state.blink_on = true;
		}

		if (ctrl && ctx.key_pressed_for(key::v)) {
			std::string paste = flatten_newlines(ctx.clipboard());
			if (!paste.empty()) {
				if (has_sel(state)) {
					auto [a, b] = sel_range(state);
					buffer.erase(a, b - a);
					state.caret = state.anchor = a;
				}
				buffer.insert(state.caret, paste);
				state.caret += static_cast<int>(paste.size());
				state.anchor = state.caret;
				state.blink.arm(blink_interval);
				state.blink_on = true;
			}
		}

		if (ctx.key_pressed_for(key::home)) {
			move_caret(0);
		}

		if (ctx.key_pressed_for(key::end)) {
			move_caret(static_cast<int>(buffer.size()));
		}

		if (ctx.key_pressed_for(key::left)) {
			move_caret(ctrl ? word_left(buffer, state.caret) : state.caret - 1);
		}

		if (ctx.key_pressed_for(key::right)) {
			move_caret(ctrl ? word_right(buffer, state.caret) : state.caret + 1);
		}

		auto do_backspace = [&] {
			if (has_sel(state)) {
				auto [a, b] = sel_range(state);
				buffer.erase(a, b - a);
				state.caret = state.anchor = a;
			}
			else if (ctrl && state.caret > 0) {
				const int start = word_left(buffer, state.caret);
				buffer.erase(start, state.caret - start);
				state.caret = state.anchor = start;
			}
			else if (state.caret > 0) {
				buffer.erase(state.caret - 1, 1);
				--state.caret;
				state.anchor = state.caret;
			}
			state.blink.arm(blink_interval);
			state.blink_on = true;
		};

		auto do_delete = [&] {
			if (has_sel(state)) {
				auto [a, b] = sel_range(state);
				buffer.erase(a, b - a);
				state.caret = state.anchor = a;
			}
			else if (ctrl && state.caret < static_cast<int>(buffer.size())) {
				const int end = word_right(buffer, state.caret);
				buffer.erase(state.caret, end - state.caret);
			}
			else if (state.caret < static_cast<int>(buffer.size())) {
				buffer.erase(state.caret, 1);
			}
			state.blink.arm(blink_interval);
			state.blink_on = true;
		};

		if (ctx.key_pressed_for(key::backspace)) {
			do_backspace();
			state.repeat.arm(repeat_delay);
		}

		if (ctx.key_pressed_for(key::del)) {
			do_delete();
			state.repeat.arm(repeat_delay);
		}

		if (state.repeat.armed() && (ctx.key_held(key::backspace) || ctx.key_held(key::del))) {
			if (state.repeat.due()) {
				if (ctx.key_held(key::backspace)) {
					do_backspace();
				}
				if (ctx.key_held(key::del)) {
					do_delete();
				}
				state.repeat.arm(repeat_interval);
			}
		}
		else {
			state.repeat.disarm();
		}

		const float caret_x = fnt_view->width(
			(state.password ? std::string(buffer.size(), '*') : buffer).substr(0, state.caret),
			ctx.style.font_size
		);

		if (const float inner_r = std::max(0.f, box_rect.width() - text_padding * 2.f - caret_extent); caret_x - state.scroll_x > inner_r) {
			state.scroll_x = caret_x - inner_r;
		}

		if (caret_x - state.scroll_x < text_padding) {
			state.scroll_x = caret_x - text_padding;
		}

		if (state.scroll_x < 0.f) {
			state.scroll_x = 0.f;
		}

		if (!state.blink.armed()) {
			state.blink.arm(blink_interval);
		}
		else if (state.blink.due()) {
			state.blink.arm(blink_interval);
			state.blink_on = !state.blink_on;
		}

		if (ctx.key_pressed_for(key::enter) || ctx.key_pressed_for(key::kp_enter)) {
			result = text_input_result::submitted;
			focus_widget_id = {};
		}
		else if (ctx.key_pressed_for(key::escape)) {
			result = text_input_result::cancelled;
			focus_widget_id = {};
		}
	}

	draw::fill_surface(ctx, box_rect, skin.box, {});

	const rectf clip_rect = box_rect.inset({ text_padding, 0.f });
	const vec2f text_pos = { box_rect.left() + text_padding,
		box_rect.center().y() + fnt_view->vertical_center_offset(ctx.style.font_size) };

	if (focused && has_sel(state)) {
		auto [a, b] = sel_range(state);
		const float ax = fnt_view->width((state.password ? std::string(buffer.size(), '*') : buffer).substr(0, a), ctx.style.font_size) - state.scroll_x;
		const float bx = fnt_view->width((state.password ? std::string(buffer.size(), '*') : buffer).substr(0, b), ctx.style.font_size) - state.scroll_x;

		const rectf sel_rect = rectf::from_position_size(
			{ text_pos.x() + ax, box_rect.top() - (box_rect.height() - ctx.style.font_size) / 2.f },
			{ std::max(1.f, bx - ax),
				ctx.style.font_size }
		);

		draw::fill_surface(ctx, sel_rect, skin.selection, { .clip_rect = clip_rect });
	}

	ctx.queue_text({
		.font = fnt,
		.text = state.password ? std::string(buffer.size(), '*') : buffer,
		.position = { text_pos.x() - state.scroll_x, text_pos.y() },
		.scale = ctx.style.font_size,
		.color = skin.text_color,
		.clip_rect = clip_rect,
	});

	if (focused && state.blink_on) {
		const float cx = fnt_view->width((state.password ? std::string(buffer.size(), '*') : buffer).substr(0, state.caret), ctx.style.font_size) - state.scroll_x;
		const rectf cursor_rect = rectf::from_position_size(
			{ text_pos.x() + cx, box_rect.top() - (box_rect.height() - ctx.style.font_size) / 2.f },
			{ caret_extent, ctx.style.font_size }
		);

		draw::fill_surface(ctx, cursor_rect, skin.caret, { .clip_rect = clip_rect });
	}

	return result;
}
