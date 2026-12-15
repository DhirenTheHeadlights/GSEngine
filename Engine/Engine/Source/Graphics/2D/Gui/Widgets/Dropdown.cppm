export module gse.graphics:dropdown_widget;

import gse.assets;
import gse.concurrency;
import gse.containers;
import gse.core;
import gse.diag;
import gse.ecs;
import gse.gpu;
import gse.math;
import gse.os;
import gse.time;
import std;

import :font;
import :ids;
import :interaction;
import :render_layer;
import :styles;
import :surface_paint;
import :symbols;
import :types;
import :widget_skin;

export namespace gse::gui {
	struct dropdown_state {
		id open_dropdown_id;
		scroll_state scroll;
	};

	struct dropdown_result {
		bool changed = false;
		std::size_t new_index = 0;
	};

	struct dropdown_config {
		std::size_t max_visible_items = 8;
		float scrollbar_width = 6.f;
	};
}

namespace gse::gui::draw {
	auto dropdown(
		const draw_context& ctx,
		std::string_view name,
		std::size_t current_index,
		std::span<const std::string_view> options,
		dropdown_state& state,
		id& hot_widget_id,
		id& active_widget_id,
		const dropdown_config& config = {},
		resource::handle<font> font = {}
	) -> dropdown_result;

	auto dropdown(
		const draw_context& ctx,
		std::string_view name,
		std::size_t current_index,
		std::span<const std::string> options,
		dropdown_state& state,
		id& hot_widget_id,
		id& active_widget_id,
		const dropdown_config& config = {},
		resource::handle<font> font = {}
	) -> dropdown_result;

	auto dropdown_in_rect(
		const draw_context& ctx,
		std::string_view name,
		std::size_t current_index,
		std::span<const std::string_view> options,
		dropdown_state& state,
		const rectf& header_rect,
		id& hot_widget_id,
		id& active_widget_id,
		const dropdown_config& config = {}
	) -> dropdown_result;

	auto dropdown_in_rect(
		const draw_context& ctx,
		std::string_view name,
		std::size_t current_index,
		std::span<const std::string> options,
		dropdown_state& state,
		const rectf& header_rect,
		id& hot_widget_id,
		id& active_widget_id,
		const dropdown_config& config = {}
	) -> dropdown_result;

	auto dropdown_in_rect_keyed(
		const draw_context& ctx,
		std::uint64_t widget_key,
		std::size_t current_index,
		std::span<const std::string> options,
		dropdown_state& state,
		const rectf& header_rect,
		id& hot_widget_id,
		id& active_widget_id,
		const dropdown_config& config = {}
	) -> dropdown_result;

	auto dropdown_in_rect_keyed(
		const draw_context& ctx,
		std::uint64_t widget_key,
		std::size_t current_index,
		std::span<const std::string_view> options,
		dropdown_state& state,
		const rectf& header_rect,
		id& hot_widget_id,
		id& active_widget_id,
		const dropdown_config& config = {}
	) -> dropdown_result;
}

export namespace gse::gui {
	template <typename Option = std::string>
	struct dropdown {
		using result = dropdown_result;
		struct params {
			std::string_view name;
			std::size_t& current_index;
			std::span<const Option> options;
			dropdown_state& state;
			std::optional<rectf> rect{};
			dropdown_config config = {};
			resource::handle<font> font{};
		};
		static auto draw(const draw_context& ctx, const params& p, id& hot, id& active, id&) -> dropdown_result {
			const dropdown_result r = p.rect ? draw::dropdown_in_rect(ctx, p.name, p.current_index, p.options, p.state, *p.rect, hot, active, p.config) : draw::dropdown(ctx, p.name, p.current_index, p.options, p.state, hot, active, p.config, p.font);
			if (r.changed) {
				p.current_index = r.new_index;
			}
			return r;
		}
	};
}

namespace gse::gui::draw {
	auto dropdown_impl(
		const draw_context& ctx,
		std::string_view name,
		std::size_t current_index,
		const std::function<std::size_t()>& option_count,
		const std::function<std::string_view(std::size_t)>& get_option,
		dropdown_state& state,
		id& hot_widget_id,
		id& active_widget_id,
		const dropdown_config& config,
		resource::handle<font> font = {}
	) -> dropdown_result;

	auto dropdown_impl_in_rect(
		const draw_context& ctx,
		id dropdown_id,
		std::size_t current_index,
		const std::function<std::size_t()>& option_count,
		const std::function<std::string_view(std::size_t)>& get_option,
		dropdown_state& state,
		const rectf& header_rect,
		id& hot_widget_id,
		id& active_widget_id,
		const dropdown_config& config,
		resource::handle<font> font = {}
	) -> dropdown_result;
}

auto gse::gui::draw::dropdown(const draw_context& ctx, const std::string_view name, const std::size_t current_index, const std::span<const std::string_view> options, dropdown_state& state, id& hot_widget_id, id& active_widget_id, const dropdown_config& config, const resource::handle<font> font) -> dropdown_result {
	return dropdown_impl(
		ctx,
		name,
		current_index,
		[&]() {
			return options.size();
		},
		[&](const std::size_t i) {
			return options[i];
		},
		state,
		hot_widget_id,
		active_widget_id,
		config,
		font
	);
}

auto gse::gui::draw::dropdown(const draw_context& ctx, const std::string_view name, const std::size_t current_index, const std::span<const std::string> options, dropdown_state& state, id& hot_widget_id, id& active_widget_id, const dropdown_config& config, const resource::handle<font> font) -> dropdown_result {
	return dropdown_impl(
		ctx,
		name,
		current_index,
		[&] {
			return options.size();
		},
		[&](const std::size_t i) -> std::string_view {
			return options[i];
		},
		state,
		hot_widget_id,
		active_widget_id,
		config,
		font
	);
}

auto gse::gui::draw::dropdown_in_rect(const draw_context& ctx, const std::string_view name, const std::size_t current_index, const std::span<const std::string_view> options, dropdown_state& state, const rectf& header_rect, id& hot_widget_id, id& active_widget_id, const dropdown_config& config) -> dropdown_result {
	return dropdown_impl_in_rect(
		ctx,
		ids::make(name),
		current_index,
		[&] {
			return options.size();
		},
		[&](const std::size_t i) {
			return options[i];
		},
		state,
		header_rect,
		hot_widget_id,
		active_widget_id,
		config
	);
}

auto gse::gui::draw::dropdown_in_rect(const draw_context& ctx, const std::string_view name, const std::size_t current_index, const std::span<const std::string> options, dropdown_state& state, const rectf& header_rect, id& hot_widget_id, id& active_widget_id, const dropdown_config& config) -> dropdown_result {
	return dropdown_impl_in_rect(
		ctx,
		ids::make(name),
		current_index,
		[&] {
			return options.size();
		},
		[&](const std::size_t i) -> std::string_view {
			return options[i];
		},
		state,
		header_rect,
		hot_widget_id,
		active_widget_id,
		config
	);
}

auto gse::gui::draw::dropdown_in_rect_keyed(const draw_context& ctx, const std::uint64_t widget_key, const std::size_t current_index, const std::span<const std::string> options, dropdown_state& state, const rectf& header_rect, id& hot_widget_id, id& active_widget_id, const dropdown_config& config) -> dropdown_result {
	return dropdown_impl_in_rect(
		ctx,
		ids::make_from_key(widget_key),
		current_index,
		[&] {
			return options.size();
		},
		[&](const std::size_t i) -> std::string_view {
			return options[i];
		},
		state,
		header_rect,
		hot_widget_id,
		active_widget_id,
		config
	);
}

auto gse::gui::draw::dropdown_in_rect_keyed(const draw_context& ctx, const std::uint64_t widget_key, const std::size_t current_index, const std::span<const std::string_view> options, dropdown_state& state, const rectf& header_rect, id& hot_widget_id, id& active_widget_id, const dropdown_config& config) -> dropdown_result {
	return dropdown_impl_in_rect(
		ctx,
		ids::make_from_key(widget_key),
		current_index,
		[&] {
			return options.size();
		},
		[&](const std::size_t i) {
			return options[i];
		},
		state,
		header_rect,
		hot_widget_id,
		active_widget_id,
		config
	);
}

auto gse::gui::draw::dropdown_impl(const draw_context& ctx, const std::string_view name, const std::size_t current_index, const std::function<std::size_t()>& option_count, const std::function<std::string_view(std::size_t)>& get_option, dropdown_state& state, id& hot_widget_id, id& active_widget_id, const dropdown_config& config, const resource::handle<font> font) -> dropdown_result {
	if (!ctx.current_menu) {
		return {};
	}

	const auto text_view = ctx.fonts.text.resolve();
	const float row_height = text_view->line_height(ctx.style.font_size) + ctx.style.padding * 0.5f;
	const rectf content_rect = ctx.current_menu->rect.inset(
		{ ctx.style.padding, ctx.style.padding }
	);

	const float label_width = content_rect.width() * ctx.style.label_column_ratio;

	const rectf label_rect = rectf::from_position_size(
		{ content_rect.left(), ctx.layout_cursor.y() },
		{ label_width, row_height }
	);

	draw::label(
		ctx,
		label_rect,
		name,
		ctx.style.dropdown.label,
		{ .color = ctx.style.dropdown.label_color, .font = font, .clip_rect = label_rect }
	);

	const rectf header_rect = rectf::from_position_size(
		{ content_rect.left() + label_width, ctx.layout_cursor.y() },
		{ content_rect.width() - label_width, row_height }
	);

	const auto result = dropdown_impl_in_rect(
		ctx,
		ids::make(name),
		current_index,
		option_count,
		get_option,
		state,
		header_rect,
		hot_widget_id,
		active_widget_id,
		config,
		font
	);

	ctx.layout_cursor.y() -= row_height + ctx.style.padding;

	return result;
}

auto gse::gui::draw::dropdown_impl_in_rect(const draw_context& ctx, const id dropdown_id, const std::size_t current_index, const std::function<std::size_t()>& option_count, const std::function<std::string_view(std::size_t)>& get_option, dropdown_state& state, const rectf& header_rect, id& hot_widget_id, id& active_widget_id, const dropdown_config& config, const resource::handle<font> font) -> dropdown_result {
	const auto fnt = ctx.fonts.face_or(font);
	const auto fnt_view = fnt.resolve();
	if (!ctx.current_menu) {
		return {};
	}

	const bool is_open = state.open_dropdown_id == dropdown_id;
	dropdown_result result;

	const float row_height = header_rect.height();
	const std::size_t count = option_count();

	float max_option_width = header_rect.width();
	for (std::size_t i = 0; i < count; ++i) {
		max_option_width = std::max(
			max_option_width,
			fnt_view->width(get_option(i), ctx.style.font_size) + ctx.style.padding * 2.f
		);
	}

	const rectf& frame = ctx.frame_rect;
	const std::size_t wanted_count = std::min(count, config.max_visible_items);
	const float wanted_height = static_cast<float>(wanted_count) * row_height;
	const float room_below = header_rect.bottom() - frame.bottom();
	const float room_above = frame.top() - header_rect.top();
	const bool opens_below = wanted_height <= room_below || (wanted_height > room_above && room_below >= room_above);
	const float room = opens_below ? room_below : room_above;
	const std::size_t visible_count = std::clamp(
		static_cast<std::size_t>(std::max(room, 0.f) / row_height),
		std::size_t{ 1 },
		std::max(wanted_count, std::size_t{ 1 })
	);
	const float visible_height = static_cast<float>(visible_count) * row_height;
	const bool needs_scroll = count > visible_count;
	const float list_width = needs_scroll ? max_option_width + config.scrollbar_width : max_option_width;
	const float list_left = std::clamp(
		header_rect.left(),
		frame.left(),
		std::max(frame.left(), frame.right() - list_width)
	);
	const float list_top = opens_below ? header_rect.bottom() : header_rect.top() + visible_height;
	const rectf list_rect = rectf::from_position_size(
		{ list_left, list_top },
		{ list_width, visible_height }
	);
	const std::uint32_t list_z = ctx.current_z_order + 1;

	if (is_open && count > 0) {
		const auto _ = ctx.scoped_layer(render_layer::modal, list_z);
		ctx.register_hit_region(render_layer::modal, list_rect);
	}

	const dropdown_skin& skin = ctx.style.dropdown;

	const interaction::press header = interaction::press_in_rect(
		ctx,
		hot_widget_id,
		active_widget_id,
		dropdown_id,
		{ .rect = header_rect, .selected = is_open }
	);

	if (header.activated) {
		if (is_open) {
			state.open_dropdown_id.reset();
		}
		else {
			state.open_dropdown_id = dropdown_id;
			state.scroll = {};
		}
	}

	draw::fill_surface(ctx, header_rect, header.select(skin.header.surfaces), {});

	const std::string_view current_label = current_index < count ? get_option(current_index) : std::string_view{};

	draw::label(
		ctx,
		header_rect.inset({ ctx.style.padding, 0.f }),
		current_label,
		skin.header.label,
		{ .color = header.select(skin.header.label_colors), .font = font, .clip_rect = header_rect }
	);

	const float arrow_size = ctx.style.font_size;
	const rectf arrow_rect = rectf::from_position_size(
		{ header_rect.right() - arrow_size - ctx.style.padding, header_rect.top() },
		{ arrow_size, header_rect.height() }
	);
	symbol::draw(
		ctx,
		is_open ? symbol::chevron_up() : symbol::chevron_down(),
		arrow_rect,
		{ .color = skin.arrow_color, .extent = ctx.style.icon_extent }
	);

	if (is_open && count > 0) {
		const auto _ = ctx.scoped_layer(render_layer::modal, list_z);

		const float total_content_height = static_cast<float>(count) * row_height;

		const rectf content_area = needs_scroll ? rectf::from_position_size(list_rect.top_left(), { max_option_width, visible_height }) : list_rect;

		draw::fill_surface(ctx, list_rect, skin.panel, {});

		const scroll_config list_scroll_cfg{
			.scrollbar_width = config.scrollbar_width,
			.scroll_speed = row_height * 2.f,
			.smooth_factor = 0.2f,
			.auto_hide_scrollbar = false,
		};

		const float voff = scroll_area(ctx, state.scroll, list_rect, { list_rect.width(), total_content_height }, list_scroll_cfg).y();

		const vec2f mouse_pos = ctx.mouse_position();

		const std::size_t first_visible = static_cast<std::size_t>(voff / row_height);
		const std::size_t last_visible = std::min(count, first_visible + visible_count + 2);

		for (std::size_t i = first_visible; i < last_visible; ++i) {
			const float item_y = list_rect.top() - static_cast<float>(i) * row_height + voff;

			if (item_y < list_rect.bottom() - row_height || item_y > list_rect.top() + row_height) {
				continue;
			}

			const rectf option_rect = rectf::from_position_size(
				{ content_area.left(), item_y },
				{ content_area.width(), row_height }
			);

			const float clipped_top = std::min(option_rect.top(), content_area.top());
			const float clipped_bottom = std::max(option_rect.bottom(), content_area.bottom());
			const float clipped_height = clipped_top - clipped_bottom;

			if (clipped_height <= 0.f) {
				continue;
			}

			const rectf clipped_option = rectf::from_position_size(
				{ option_rect.left(), clipped_top },
				{ content_area.width(), clipped_height }
			);

			const bool option_hovered = content_area.contains(mouse_pos) && ctx.hovers(option_rect);

			const interaction::press row{
				.hovered = option_hovered,
				.selected = i == current_index,
			};

			draw::fill_surface(ctx, clipped_option, row.select(skin.option.surfaces), {});

			draw::label(
				ctx,
				option_rect.inset({ ctx.style.padding, 0.f }),
				get_option(i),
				skin.option.label,
				{
					.color = row.select(skin.option.label_colors),
					.font = font,
					.clip_rect = content_area,
				}
			);

			if (option_hovered && ctx.mouse_pressed_for(option_rect)) {
				result.changed = true;
				result.new_index = i;
				state.open_dropdown_id.reset();
			}
		}
	}

	const std::array<rectf, 1> keep_open = { header_rect };
	if (state.open_dropdown_id == dropdown_id && interaction::dismissed_by_outside_press(ctx, {
		.body = list_rect,
		.keep_open = keep_open,
		.suppressed = state.scroll.y.held,
	})) {
		state.open_dropdown_id.reset();
	}

	return result;
}
