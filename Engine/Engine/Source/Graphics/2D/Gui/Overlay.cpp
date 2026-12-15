module gse.graphics:gui_overlay_impl;

import gse.assets;
import gse.concurrency;
import gse.config;
import gse.containers;
import gse.core;
import gse.diag;
import gse.ecs;
import gse.gpu;
import gse.math;
import gse.meta;
import gse.os;
import gse.save;
import gse.time;
import std;

import :builder;
import :checkbox_widget;
import :cursor;
import :font;
import :gui;
import :gui_overlay;
import :gui_scale;
import :ids;
import :interaction;
import :menu_stack;
import :render_layer;
import :settings;
import :styles;
import :symbols;
import :tab_strip;
import :text_select;
import :texture;
import :types;
import :ui_renderer;
import :widget_skin;

auto gse::gui::apply_builtin_menu_action(viewport_state& vp, const std::uint32_t action_id) -> bool {
	const context_menu_state& cm = vp.context_menu;

	if (cm.tag == text_copy_menu_tag()) {
		if (static_cast<text_edit_action>(action_id) == text_edit_action::copy) {
			clipboard::set_text(vp.text_selection.menu_text);
		}
		return true;
	}

	if (cm.tag == text_edit_menu_tag()) {
		if (const id* widget = std::get_if<id>(&cm.target)) {
			vp.pending_text_edit = text_edit_request{
				.widget = *widget,
				.action = static_cast<text_edit_action>(action_id),
			};
		}
		return true;
	}

	return false;
}

auto gse::gui::draw_drag_ghost(data& d, viewport_state& vp) -> void {
	if (!vp.active_drag_ghost || !d.fonts.text.valid()) {
		return;
	}

	const style& sty = vp.fstate.sty;
	const drag_ghost& state = *vp.active_drag_ghost;
	const auto text_view = d.fonts.text.resolve();
	const float label_w = text_view->width(state.label, sty.font_size);
	const float ghost_h = text_view->line_height(sty.font_size) + sty.padding;
	const float icon_w = state.detaching ? ghost_h : 0.f;
	const rectf ghost = rectf::from_position_size(
		{ state.position.x() + sty.padding, state.position.y() - sty.padding },
		{ label_w + icon_w + sty.padding * 2.f, ghost_h }
	);

	const surface& ghost_surface = state.detaching ? sty.overlay.drag_ghost_detached : sty.overlay.drag_ghost;

	if (state.detaching) {
		const float edge = ghost_surface.stroke_width;
		d.sprite_commands.push_back({
			.rect = ghost.inset({ -edge, -edge }),
			.color = ghost_surface.stroke,
			.texture = d.blank_texture,
			.layer = render_layer::overlay,
			.z_order = 19,
			.corner_radius = ghost_surface.radii + vec4f(edge),
		});
	}

	d.sprite_commands.push_back({
		.rect = ghost,
		.color = ghost_surface.fill,
		.texture = d.blank_texture,
		.layer = render_layer::overlay,
		.z_order = 20,
		.corner_radius = ghost_surface.radii,
	});

	if (state.detaching) {
		symbol::draw(
			d.sprite_commands,
			d.blank_texture,
			symbol::maximize(),
			rectf::from_position_size(ghost.top_left(), { icon_w, ghost_h }),
			{
				.color = sty.overlay.glyph_color,
				.extent = sty.icon_extent,
				.layer = render_layer::overlay,
				.z_order = 21,
				.clip_rect = ghost,
			}
		);
	}

	d.text_commands.push_back({
		.font = d.fonts.text,
		.text = intern_text(d, state.label),
		.position = { ghost.left() + icon_w + sty.padding, ghost.center().y() + text_view->vertical_center_offset(sty.font_size) },
		.scale = sty.font_size,
		.color = sty.overlay.text_color,
		.clip_rect = ghost,
		.layer = render_layer::overlay,
		.z_order = 21,
	});
}

auto gse::gui::update_tooltip(data& d, viewport_state& vp) -> void {
	if (vp.tooltip.pending_widget_id.exists()) {
		if (vp.tooltip.pending_widget_id != vp.tooltip.widget_id) {
			vp.tooltip.widget_id = vp.tooltip.pending_widget_id;
			vp.tooltip.show.arm(tooltip_state::show_delay);
		}
	}
	else {
		vp.tooltip.widget_id.reset();
		vp.tooltip.show.disarm();
		vp.tooltip.text.clear();
	}

	if (vp.tooltip.widget_id.exists() && vp.tooltip.show.due() && !vp.tooltip.text.empty() && d.fonts.text.valid()) {
		const float padding = vp.fstate.sty.padding;
		const float font_size = vp.fstate.sty.font_size;
		const auto text_view = d.fonts.text.resolve();
		const float line_height = text_view->line_height(font_size);

		auto lines = std::views::split(std::string_view(vp.tooltip.text), '\n');
		float text_width = 0.f;
		std::size_t line_count = 0;
		for (const auto line : lines) {
			text_width = std::max(text_width, text_view->width(std::string_view(line), font_size));
			++line_count;
		}

		const float tooltip_width = text_width + padding * 2.f;
		const float tooltip_height = line_height * static_cast<float>(line_count) + padding;

		vec2f tooltip_pos = vp.tooltip.position + vec2f(15.f, -15.f);

		if (tooltip_pos.x() + tooltip_width > vp.frame_rect.right()) {
			tooltip_pos.x() = vp.frame_rect.right() - tooltip_width;
		}
		if (tooltip_pos.x() < vp.frame_rect.left()) {
			tooltip_pos.x() = vp.frame_rect.left();
		}
		if (tooltip_pos.y() > vp.frame_rect.top()) {
			tooltip_pos.y() = vp.frame_rect.top();
		}
		if (tooltip_pos.y() - tooltip_height < vp.frame_rect.bottom()) {
			tooltip_pos.y() = vp.frame_rect.bottom() + tooltip_height;
		}

		const rectf tooltip_rect = rectf::from_position_size(
			tooltip_pos,
			{ tooltip_width, tooltip_height }
		);

		const surface& tooltip_surface = vp.fstate.sty.overlay.tooltip;
		const float tooltip_edge = tooltip_surface.stroke_width;

		d.sprite_commands.push_back({
			.rect = tooltip_rect,
			.color = tooltip_surface.fill,
			.texture = d.blank_texture,
			.layer = render_layer::modal,
			.z_order = 100,
		});

		d.sprite_commands.push_back({
			.rect = tooltip_rect.inset({ -tooltip_edge, -tooltip_edge }),
			.color = tooltip_surface.stroke,
			.texture = d.blank_texture,
			.layer = render_layer::modal,
			.z_order = 99,
		});

		float line_center_y = tooltip_rect.top() - padding * 0.5f - line_height * 0.5f;
		for (const auto line : lines) {
			d.text_commands.push_back({
				.font = d.fonts.text,
				.text = intern_text(d, std::string_view(line)),
				.position = { tooltip_rect.left() + padding, line_center_y + text_view->vertical_center_offset(font_size) },
				.scale = font_size,
				.color = vp.fstate.sty.overlay.text_color,
				.layer = render_layer::modal,
				.z_order = 100,
			});
			line_center_y -= line_height;
		}
	}

	vp.tooltip.pending_widget_id.reset();
}

auto gse::gui::process_context_menu(data& d, viewport_state& vp, const input::state& input_state, const channel_write<ui_focus_request, popout_toggle, set_cursor_shape_request, renderer::sprite_command, renderer::text_command, context_menu_result, window_close_request, window_minimize_request, window_toggle_maximize_request, window_chrome_metrics_request> channels) -> void {
	context_menu_state& cm = vp.context_menu;
	if (!cm.open) {
		return;
	}
	if (!d.fonts.text.valid() || cm.items.empty()) {
		cm.open = false;
		return;
	}

	const style& sty = vp.fstate.sty;
	const vec2f mouse = input_state.mouse_position();
	constexpr render_layer layer = render_layer::popup;
	constexpr std::uint32_t base_z = 4000;

	const auto text_view = d.fonts.text.resolve();
	const float row_h = text_view->line_height(sty.font_size) + sty.padding * 0.5f;
	const float sep_h = sty.padding * 0.5f;

	float max_label = 0.f;
	for (const menu_item& it : cm.items) {
		max_label = std::max(max_label, text_view->width(it.label, sty.font_size));
	}
	const bool any_icon = std::ranges::any_of(
		cm.items,
		[](const menu_item& it) { return it.icon != nullptr; }
	);
	const bool any_check = std::ranges::any_of(
		cm.items,
		[](const menu_item& it) { return it.checkable; }
	);
	const float icon_col = any_icon ? sty.font_size : 0.f;
	const float check_col = any_check ? checkbox_extent(sty) + sty.padding * 0.5f : 0.f;
	const float width = max_label + icon_col + check_col + sty.padding * 4.f;

	float total_h = sty.padding;
	for (const menu_item& it : cm.items) {
		total_h += (it.separator_before ? sep_h : 0.f) + row_h;
	}

	vec2f pos = cm.position;
	const float min_x = vp.frame_rect.left() + 2.f;
	const float min_y = vp.frame_rect.bottom() + total_h + 2.f;
	pos.x() = std::clamp(pos.x(), min_x, std::max(min_x, vp.frame_rect.right() - width - 2.f));
	pos.y() = std::clamp(pos.y(), min_y, std::max(min_y, vp.frame_rect.top() - 2.f));

	const rectf panel = rectf::from_position_size(pos, { width, total_h });

	const float shadow_offset = sty.modal_shadow_offset;

	d.sprite_commands.push_back({
		.rect = rectf::from_position_size(
			{ pos.x() + shadow_offset, pos.y() - shadow_offset },
			{ width, total_h }
		),
		.color = sty.modal.shadow.fill,
		.texture = d.blank_texture,
		.layer = layer,
		.z_order = base_z,
		.corner_radius = sty.modal.shadow.radii,
	});
	d.sprite_commands.push_back({
		.rect = panel,
		.color = sty.modal.panel.fill,
		.texture = d.blank_texture,
		.layer = layer,
		.z_order = base_z + 1,
		.corner_radius = sty.modal.panel.radii,
	});

	float y = panel.top() - sty.padding * 0.5f;
	bool selected = false;
	const bool left_pressed = input_state.mouse_button_pressed(mouse_button::button_1);
	const bool left_released = input_state.mouse_button_released(mouse_button::button_1);
	const std::uint64_t target_key = std::visit(
		[](const auto& target) -> std::uint64_t {
			using target_type = std::remove_cvref_t<decltype(target)>;
			if constexpr (std::same_as<target_type, std::monostate>) {
				return stable_id("context_menu_no_target");
			}
			else if constexpr (std::same_as<target_type, id>) {
				return hash_of("context_menu_id_target", target.number());
			}
			else {
				return hash_of("context_menu_numeric_target", target);
			}
		},
		cm.target
	);
	for (std::size_t i = 0; i < cm.items.size(); ++i) {
		const menu_item& it = cm.items[i];
		if (it.separator_before) {
			d.sprite_commands.push_back({
				.rect = rectf::from_position_size(
					{ panel.left() + sty.padding, y - sep_h * 0.5f },
					{ width - sty.padding * 2.f, sty.separator_thickness }
				),
				.color = sty.context_menu.separator.fill,
				.texture = d.blank_texture,
				.layer = layer,
				.z_order = base_z + 2,
			});
			y -= sep_h;
		}

		const rectf row = rectf::from_position_size({ panel.left(), y }, { width, row_h });
		const bool hovered = row.contains(mouse) && it.enabled;
		const id row_id = ids::make_from_key(
			hash_of(cm.tag.number(), target_key, "context_menu_row", i)
		);
		const bool activated = interaction::activate_on_click(
			vp.active_widget_id,
			row_id,
			hovered,
			hovered && left_pressed,
			left_released
		);

		const context_menu_skin& item_style = sty.context_menu;
		const interaction::press row_state{ .enabled = it.enabled, .hovered = hovered };

		if (hovered) {
			const float inset = item_style.row_inset;
			d.sprite_commands.push_back({
				.rect = rectf::from_position_size(
					{ panel.left() + inset, y },
					{ width - inset * 2.f, row_h }
				),
				.color = item_style.row_hover.fill,
				.texture = d.blank_texture,
				.layer = layer,
				.z_order = base_z + 2,
				.corner_radius = item_style.row_hover.radii,
			});
		}

		const vec4f text_color = it.enabled && it.destructive ? item_style.destructive_color : row_state.select(item_style.label_colors);
		if (it.checkable) {
			const float extent = checkbox_extent(sty);
			draw_checkbox(
				d.sprite_commands,
				d.blank_texture,
				rectf::from_position_size(
					{ row.left() + sty.padding, row.center().y() + extent * 0.5f },
					{ extent, extent }
				),
				it.checked,
				{
					.color_frame = row_state.select(sty.checkbox.frame),
					.color_mark = row_state.select(sty.checkbox.mark),
					.extent = extent,
					.layer = layer,
					.z_order = base_z + 3,
				}
			);
		}
		if (it.icon) {
			symbol::draw(
				d.sprite_commands,
				d.blank_texture,
				it.icon(),
				rectf::from_position_size(
					{ row.left() + sty.padding + check_col, y },
					{ sty.font_size, row_h }
				),
				{
					.color = text_color,
					.extent = sty.icon_extent,
					.layer = layer,
					.z_order = base_z + 3,
				}
			);
		}
		d.text_commands.push_back({
			.font = d.fonts.text,
			.text = intern_text(d, it.label),
			.position = { row.left() + sty.padding * 1.5f + check_col + icon_col, row.center().y() + text_view->vertical_center_offset(sty.font_size) },
			.scale = sty.font_size,
			.color = text_color,
			.clip_rect = row,
			.layer = layer,
			.z_order = base_z + 3,
		});

		if (activated) {
			if (!apply_builtin_menu_action(vp, it.action_id)) {
				channels.push<context_menu_result>({
					.tag = cm.tag,
					.action_id = it.action_id,
					.target = cm.target,
				});
			}
			selected = true;
		}

		y -= row_h;
	}

	bool dismiss = selected;
	if (cm.just_opened) {
		cm.just_opened = false;
	}
	else {
		const bool outside_press = (input_state.mouse_button_pressed(mouse_button::button_1) || input_state.mouse_button_pressed(mouse_button::button_2)) && !panel.contains(mouse);
		if (outside_press || input_state.key_pressed(key::escape)) {
			dismiss = true;
		}
	}

	if (dismiss) {
		cm.open = false;
		cm.just_opened = false;
		cm.items.clear();
	}
}
