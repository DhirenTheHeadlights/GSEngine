module gse.graphics:types_impl;

import gse.core;
import gse.math;
import gse.os;
import gse.time;
import std;

import :font;
import :render_layer;
import :scroll_widget;
import :styles;
import :texture;
import :types;
import :ui_renderer;

gse::gui::menu::menu(std::string_view tag, const menu_data& data)
	: identifiable(tag)
	, identifiable_owned(data.parent_id)
	, rect(data.rect)
	, dock_split_ratio(data.dock_split_ratio)
	, docked_to(data.docked_to) {
	tab_contents.emplace_back(tag);
}

auto gse::gui::dock::space::select(const vec2f point) -> location {
	hot = location::none;
	for (const area& a : areas) {
		if (a.rect.width() > 0.f && a.rect.height() > 0.f && a.rect.contains(point)) {
			hot = a.dock_location;
			break;
		}
	}
	return hot;
}

gse::gui::draw_context::draw_context(draw_context_init init, const input::state& input)
	: draw_context_init(std::move(init)), m_input(input) {}

auto gse::gui::image_attachments::remove(const std::size_t index) -> void {
	items.erase(items.begin() + static_cast<std::ptrdiff_t>(index));
	if (viewing == index) {
		viewing.reset();
	}
	else if (viewing && *viewing > index) {
		--*viewing;
	}
}

auto gse::gui::image_attachments::take_items() -> std::vector<image_attachment> {
	std::vector<image_attachment> taken = std::move(items);
	items.clear();
	viewing.reset();
	return taken;
}

auto gse::gui::font_set::named(const std::string_view name) const -> resource::handle<font> {
	const auto it = registry.find(std::string(name));
	if (it == registry.end()) {
		return {};
	}
	return it->second;
}

auto gse::gui::font_set::face(const text_face which, const resource::handle<font> inherited) const -> resource::handle<font> {
	const resource::handle<font> chosen = [this, which] {
		switch (which) {
			case text_face::text:
				return text;
			case text_face::text_strong:
				return text_strong;
			case text_face::text_emphasis:
				return text_emphasis;
			case text_face::code:
				return code;
			case text_face::code_strong:
				return code_strong;
			case text_face::code_emphasis:
				return code_emphasis;
			default:
				return resource::handle<font>{};
		}
	}();

	return chosen.valid() ? chosen : inherited;
}

auto gse::gui::font_set::face_or(const resource::handle<font> requested, const text_face fallback) const -> resource::handle<font> {
	return requested.valid() ? requested : face(fallback, text);
}

auto gse::gui::draw_context::queue_sprite(renderer::sprite_command cmd) const -> void {
	if (static_cast<std::uint8_t>(cmd.layer) < static_cast<std::uint8_t>(current_layer)) {
		cmd.layer = current_layer;
	}
	if (cmd.z_order == 0) {
		cmd.z_order = current_z_order;
	}
	if (const std::optional<rectf> clip = clip_for(cmd.layer)) {
		cmd.clip_rect = cmd.clip_rect.has_value() ? cmd.clip_rect->intersection(*clip) : *clip;
	}
	sprites.push_back(std::move(cmd));
}

auto gse::gui::draw_context::intern(const std::string_view text) const -> std::string_view {
	if (text_pool_used == text_pool.size()) {
		text_pool.emplace_back();
	}
	std::string& slot = text_pool[text_pool_used++];
	slot.assign(text);
	return slot;
}

auto gse::gui::draw_context::queue_text(renderer::text_command cmd) const -> void {
	cmd.text = intern(cmd.text);

	if (static_cast<std::uint8_t>(cmd.layer) < static_cast<std::uint8_t>(current_layer)) {
		cmd.layer = current_layer;
	}
	if (cmd.z_order == 0) {
		cmd.z_order = current_z_order;
	}
	if (const std::optional<rectf> clip = clip_for(cmd.layer)) {
		cmd.clip_rect = cmd.clip_rect.has_value() ? cmd.clip_rect->intersection(*clip) : *clip;
	}
	texts.push_back(std::move(cmd));
}

auto gse::gui::draw_context::set_clipboard(const std::string& text) const -> void {
	clipboard::set_text(text);
}

auto gse::gui::draw_context::clipboard() const -> std::string {
	return clipboard::text();
}

auto gse::gui::draw_context::request_text_edit(const id widget, const text_edit_action action) const -> void {
	if (pending_text_edit) {
		*pending_text_edit = text_edit_request{ .widget = widget, .action = action };
	}
}

auto gse::gui::draw_context::take_text_edit(const id widget) const -> text_edit_action {
	if (!pending_text_edit || !pending_text_edit->has_value() || (*pending_text_edit)->widget != widget) {
		return text_edit_action::none;
	}
	const text_edit_action action = (*pending_text_edit)->action;
	pending_text_edit->reset();
	return action;
}

auto gse::gui::draw_context::request_image_paste(const id widget) const -> void {
	image_paste.ready.reset();
	image_paste.target = widget;
	clipboard::request_image();
}

auto gse::gui::draw_context::take_image_paste(const id widget) const -> std::optional<image_attachment> {
	if (!image_paste.ready || image_paste.target != widget) {
		return std::nullopt;
	}
	image_paste.target = {};
	return std::exchange(image_paste.ready, std::nullopt);
}

auto gse::gui::draw_context::open_context_menu(context_menu_open request) const -> void {
	if (!context_menu) {
		return;
	}
	context_menu->open = true;
	context_menu->just_opened = true;
	context_menu->position = request.position;
	context_menu->items = std::move(request.items);
	context_menu->target = request.target;
	context_menu->tag = request.tag;
}

auto gse::gui::draw_context::current_clip() const -> std::optional<rectf> {
	if (clip_stack.empty()) {
		return std::nullopt;
	}
	return clip_stack.back();
}

auto gse::gui::draw_context::clip_for(const render_layer layer) const -> std::optional<rectf> {
	if (static_cast<std::uint8_t>(layer) > static_cast<std::uint8_t>(render_layer::popup)) {
		return std::nullopt;
	}
	return current_clip();
}

auto gse::gui::draw_context::register_hit_region(const render_layer layer, const rectf& rect) const -> void {
	if (hit_regions) {
		hit_regions->register_hit_region(layer, current_z_order, rect);
	}
}

auto gse::gui::draw_context::input_available() const -> bool {
	return input_available_at(m_input.mouse_position());
}

auto gse::gui::draw_context::input_available_at(const vec2f position) const -> bool {
	if (input_suppressed) {
		return false;
	}
	if (static_cast<std::uint8_t>(current_layer) < static_cast<std::uint8_t>(input_layer)) {
		return false;
	}
	if (!hit_regions) {
		return true;
	}
	return hit_regions->input_available_at(current_layer, current_z_order, position);
}

auto gse::gui::draw_context::hovers(const rectf& rect) const -> bool {
	const input::state& input = m_input;
	if (!rect.contains(input.mouse_position())) {
		return false;
	}
	if (const std::optional<rectf> clip = clip_for(current_layer); clip && !clip->contains(input.mouse_position())) {
		return false;
	}
	return input_available();
}

auto gse::gui::draw_context::mouse_pressed_for(const rectf& rect, const mouse_button button) const -> bool {
	const input::state& input = m_input;
	if (!input.mouse_button_pressed(button)) {
		return false;
	}
	if (!rect.contains(input.mouse_position())) {
		return false;
	}
	if (const std::optional<rectf> clip = clip_for(current_layer); clip && !clip->contains(input.mouse_position())) {
		return false;
	}
	if (!input_available()) {
		return false;
	}
	if (hit_regions && hit_regions->is_press_consumed(button)) {
		return false;
	}
	if (hit_regions) {
		hit_regions->consume_press(button);
	}
	return true;
}

auto gse::gui::draw_context::mouse_released_for(const rectf& rect, const mouse_button button) const -> bool {
	const input::state& input = m_input;
	if (!input.mouse_button_released(button)) {
		return false;
	}
	if (!rect.contains(input.mouse_position())) {
		return false;
	}
	if (const std::optional<rectf> clip = clip_for(current_layer); clip && !clip->contains(input.mouse_position())) {
		return false;
	}
	if (!input_available()) {
		return false;
	}
	if (hit_regions && hit_regions->is_release_consumed(button)) {
		return false;
	}
	if (hit_regions) {
		hit_regions->consume_release(button);
	}
	return true;
}

auto gse::gui::draw_context::mouse_released(const mouse_button button) const -> bool {
	return m_input.mouse_button_released(button);
}

auto gse::gui::draw_context::clicked_in_rect(const rectf& rect, const mouse_button button) const -> bool {
	if (!hit_regions || !rect.contains(hit_regions->press_origin())) {
		return false;
	}
	if (!within_click_slop()) {
		return false;
	}
	return mouse_released_for(rect, button);
}

auto gse::gui::draw_context::within_click_slop() const -> bool {
	if (!hit_regions) {
		return true;
	}
	constexpr float click_slop = 4.f;
	const vec2f travel = m_input.mouse_position() - hit_regions->press_origin();
	return std::abs(travel.x()) <= click_slop && std::abs(travel.y()) <= click_slop;
}

auto gse::gui::draw_context::mouse_pressed(const mouse_button button) const -> bool {
	return m_input.mouse_button_pressed(button);
}

auto gse::gui::draw_context::mouse_held(const mouse_button button) const -> bool {
	return m_input.mouse_button_held(button);
}

auto gse::gui::draw_context::mouse_position() const -> vec2f {
	return m_input.mouse_position();
}

auto gse::gui::draw_context::scroll_delta() const -> vec2f {
	return m_input.scroll_delta();
}

auto gse::gui::draw_context::key_pressed(const key k) const -> bool {
	return owns_keyboard && m_input.key_pressed(k);
}

auto gse::gui::draw_context::key_held(const key k) const -> bool {
	return owns_keyboard && m_input.key_held(k);
}

auto gse::gui::draw_context::text_entered() const -> const std::string& {
	static const std::string none;
	return owns_keyboard ? m_input.text_entered() : none;
}

auto gse::gui::draw_context::consume_press(const mouse_button button) const -> void {
	if (hit_regions) {
		hit_regions->consume_press(button);
	}
}

auto gse::gui::draw_context::consume_release(const mouse_button button) const -> void {
	if (hit_regions) {
		hit_regions->consume_release(button);
	}
}

auto gse::gui::draw_context::is_press_consumed(const mouse_button button) const -> bool {
	return hit_regions && hit_regions->is_press_consumed(button);
}

auto gse::gui::draw_context::scroll_delta_for(const rectf& rect, const scroll_axes axes) const -> vec2f {
	const input::state& input = m_input;
	if (!rect.contains(input.mouse_position())) {
		return {};
	}
	if (!input_available()) {
		return {};
	}
	const scroll_axes consumed = hit_regions ? hit_regions->consumed_scroll_axes() : scroll_axes{};
	const vec2f raw = input.scroll_delta();

	vec2f delta{};
	scroll_axes taken;
	if (axes.test(scroll_axis_kind::horizontal) && !consumed.test(scroll_axis_kind::horizontal) && raw.x() != 0.f) {
		delta.x() = raw.x();
		taken.set(scroll_axis_kind::horizontal);
	}
	if (axes.test(scroll_axis_kind::vertical) && !consumed.test(scroll_axis_kind::vertical) && raw.y() != 0.f) {
		delta.y() = raw.y();
		taken.set(scroll_axis_kind::vertical);
	}

	if (hit_regions && taken) {
		hit_regions->consume_scroll(taken);
	}
	return delta;
}

auto gse::gui::draw_context::consume_scroll(const scroll_axes axes) const -> void {
	if (hit_regions) {
		hit_regions->consume_scroll(axes);
	}
}

auto gse::gui::draw_context::is_scroll_consumed(const scroll_axes axes) const -> bool {
	return hit_regions && (hit_regions->consumed_scroll_axes() & axes).bits() == axes.bits();
}

auto gse::gui::draw_context::key_pressed_for(const key k) const -> bool {
	const input::state& input = m_input;
	if (!owns_keyboard || !input.key_pressed(k)) {
		return false;
	}
	if (hit_regions && hit_regions->is_key_press_consumed(k)) {
		return false;
	}
	if (hit_regions) {
		hit_regions->consume_key_press(k);
	}
	return true;
}

auto gse::gui::draw_context::consume_key_press(const key k) const -> void {
	if (hit_regions) {
		hit_regions->consume_key_press(k);
	}
}

auto gse::gui::draw_context::set_tooltip(const id& widget_id, const std::string_view text) const -> void {
	if (!tooltip || text.empty()) {
		return;
	}

	tooltip->pending_widget_id = widget_id;
	if (tooltip->text != text) {
		tooltip->text.assign(text);
	}
	tooltip->position = m_input.mouse_position();
}

auto gse::gui::draw_context::next_row(const resource::handle<font>& font, const float height_multiplier) const -> rectf {
	if (!current_menu) {
		return {};
	}

	const float row_height = (font.resolve()->line_height(style.font_size) + style.padding * style.widget_height_padding) * height_multiplier;
	const rectf content_rect = current_menu->rect.inset({ style.padding, style.padding });

	const rectf row = rectf::from_position_size(
		{ content_rect.left(), layout_cursor.y() },
		{ content_rect.width(), row_height }
	);

	layout_cursor.y() -= row_height + style.padding + style.item_spacing;
	return row;
}

auto gse::gui::draw_context::animated_color(const id& widget_id, const vec4f target, const inverse_time speed) const -> vec4f {
	return motion.sample(
		widget_id,
		motion_channel::color,
		target,
		target,
		{ .duration = 1.f / speed }
	);
}

auto gse::gui::draw_context::presence(const id& widget_id, const bool present, const motion_spec& spec) const -> float {
	const vec4f target{ present ? 1.f : 0.f, 0.f, 0.f, 0.f };
	return motion.sample(widget_id, motion_channel::presence, target, {}, spec).x();
}

auto gse::gui::draw_context::animated_rect(const id& widget_id, const rectf& target, const motion_spec& spec) const -> rectf {
	const vec4f packed{ target.min().x(), target.min().y(), target.max().x(), target.max().y() };
	const vec4f value = motion.sample(widget_id, motion_channel::rect, packed, packed, spec);
	return rectf({ .min = { value.x(), value.y() }, .max = { value.z(), value.w() } });
}

auto gse::gui::draw_context::motion_counts() const -> motion_stats {
	return motion.stats();
}

gse::gui::scroll_handle::scroll_handle(draw_context& ctx, scroll_state& state, const rectf& visible_rect, const float saved_layout_y, const scroll_config& config) noexcept
	: m_ctx(&ctx)
	, m_state(&state)
	, m_visible_rect(visible_rect)
	, m_saved_menu_rect(ctx.current_menu ? ctx.current_menu->rect : rectf{})
	, m_saved_layout_y(saved_layout_y)
	, m_content_start_y(visible_rect.top() + state.y.offset)
	, m_config(config)
	, m_active(true) {
	ctx.layout_cursor.y() = m_content_start_y;
	ctx.clip_stack.push_back(visible_rect);
	if (ctx.current_menu) {
		const rectf shrunk = rectf({
			.min = ctx.current_menu->rect.min(),
			.max = { ctx.current_menu->rect.max().x() - config.scrollbar_width, ctx.current_menu->rect.max().y() },
		});
		ctx.current_menu->rect = shrunk;
	}
}

gse::gui::scroll_handle::scroll_handle(scroll_handle&& other) noexcept
	: m_ctx(other.m_ctx)
	, m_state(other.m_state)
	, m_visible_rect(other.m_visible_rect)
	, m_saved_menu_rect(other.m_saved_menu_rect)
	, m_saved_layout_y(other.m_saved_layout_y)
	, m_content_start_y(other.m_content_start_y)
	, m_content_width(other.m_content_width)
	, m_config(other.m_config)
	, m_active(other.m_active) {
	other.m_active = false;
}

auto gse::gui::scroll_handle::operator=(scroll_handle&& other) noexcept -> scroll_handle& {
	if (this == &other) {
		return *this;
	}
	if (m_active) {
		run_scroll_end(
			*m_ctx,
			*m_state,
			m_visible_rect,
			m_content_start_y,
			m_content_width,
			m_config
		);
		m_ctx->clip_stack.pop_back();
		if (m_ctx->current_menu) {
			m_ctx->current_menu->rect = m_saved_menu_rect;
		}
		m_ctx->layout_cursor.y() = m_saved_layout_y - m_visible_rect.height() - m_ctx->style.padding;
	}
	m_ctx = other.m_ctx;
	m_state = other.m_state;
	m_visible_rect = other.m_visible_rect;
	m_saved_menu_rect = other.m_saved_menu_rect;
	m_saved_layout_y = other.m_saved_layout_y;
	m_content_start_y = other.m_content_start_y;
	m_content_width = other.m_content_width;
	m_config = other.m_config;
	m_active = other.m_active;
	other.m_active = false;
	return *this;
}

gse::gui::scroll_handle::~scroll_handle() noexcept {
	if (!m_active) {
		return;
	}
	run_scroll_end(*m_ctx, *m_state, m_visible_rect, m_content_start_y, m_content_width, m_config);
	m_ctx->clip_stack.pop_back();
	if (m_ctx->current_menu) {
		m_ctx->current_menu->rect = m_saved_menu_rect;
	}
	m_ctx->layout_cursor.y() = m_saved_layout_y - m_visible_rect.height() - m_ctx->style.padding;
}

auto gse::gui::scroll_handle::valid() const -> bool {
	return m_active;
}

auto gse::gui::scroll_handle::visible_rect() const -> const rectf& {
	return m_visible_rect;
}

auto gse::gui::scroll_handle::offset() const -> float {
	return m_state ? m_state->y.offset : 0.f;
}

auto gse::gui::scroll_handle::offset_x() const -> float {
	return m_state ? m_state->x.offset : 0.f;
}

auto gse::gui::scroll_handle::set_content_width(const float width) -> void {
	m_content_width = width;
}

auto gse::gui::draw_context::scoped_layer(const render_layer layer) const -> layer_scope {
	return layer_scope{ *this, layer };
}

auto gse::gui::draw_context::scoped_layer(const render_layer layer, const std::uint32_t z_order) const -> layer_scope {
	return layer_scope{ *this, layer, z_order };
}

gse::gui::layer_scope::layer_scope(const draw_context& ctx, const render_layer layer) noexcept
	: layer_scope(ctx, layer, ctx.current_z_order) {}

gse::gui::layer_scope::layer_scope(const draw_context& ctx, const render_layer layer, const std::uint32_t z_order) noexcept
	: m_ctx(&ctx), m_saved(ctx.current_layer), m_saved_z(ctx.current_z_order), m_active(true) {
	ctx.current_layer = layer;
	ctx.current_z_order = z_order;
}

gse::gui::layer_scope::layer_scope(layer_scope&& other) noexcept
	: m_ctx(other.m_ctx)
	, m_saved(other.m_saved)
	, m_saved_z(other.m_saved_z)
	, m_active(other.m_active) {
	other.m_active = false;
}

auto gse::gui::layer_scope::operator=(layer_scope&& other) noexcept -> layer_scope& {
	if (this == &other) {
		return *this;
	}
	if (m_active && m_ctx) {
		m_ctx->current_layer = m_saved;
		m_ctx->current_z_order = m_saved_z;
	}
	m_ctx = other.m_ctx;
	m_saved = other.m_saved;
	m_saved_z = other.m_saved_z;
	m_active = other.m_active;
	other.m_active = false;
	return *this;
}

gse::gui::layer_scope::~layer_scope() noexcept {
	if (m_active && m_ctx) {
		m_ctx->current_layer = m_saved;
		m_ctx->current_z_order = m_saved_z;
	}
}
