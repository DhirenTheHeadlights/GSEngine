export module gse.graphics:types;

import gse.core;
import gse.math;
import gse.os;
import gse.time;
import std;

import :font;
import :input_layers;
import :motion;
import :render_layer;
import :styles;
import :text_buffer;
import :texture;
import :ui_renderer;

export namespace gse::gui {
	namespace symbol {
		enum class shape : std::uint8_t {
			segment,
			arc,
		};

		struct stroke {
			shape kind = shape::segment;
			vec2f from;
			vec2f to;
			vec2f center;
			float radius = 0.f;
			angle begin;
			angle sweep;
		};
	}

	using symbol_glyph = std::span<const symbol::stroke> (*)();

	enum class resize_handle {
		none,
		left,
		right,
		top,
		bottom,
		top_left,
		top_right,
		bottom_left,
		bottom_right,
	};

	struct tooltip_state {
		std::string text;
		id widget_id;
		id pending_widget_id;
		deadline_timer show;
		vec2f position;
		bool visible = false;

		static constexpr time show_delay = seconds(0.5f);
	};

	struct scroll_axis {
		float offset = 0.f;
		float target = 0.f;
		float velocity = 0.f;
		float content = 0.f;
		bool held = false;
		bool hovered = false;
		float grab = 0.f;
	};

	struct scroll_state {
		scroll_axis y;
		scroll_axis x;
		bool auto_scroll_active = false;
		vec2f auto_scroll_anchor;
	};

	struct scroll_config {
		float scrollbar_width = 8.f;
		float scrollbar_min_height = 20.f;
		float scroll_speed = 40.f;
		float smooth_factor = 0.15f;
		bool auto_hide_scrollbar = true;
		bool smooth_scrolling = true;
		bool middle_click_auto_scroll = true;
	};

	struct scroll_bar_input {
		rectf track_rect;
		float visible_extent = 0.f;
		float content_extent = 0.f;
		bool horizontal = false;
		vec2f mouse;
		bool mouse_pressed = false;
		bool mouse_held = false;
		float min_thumb = 20.f;
	};

	struct scroll_bar_result {
		rectf track_rect;
		rectf thumb_rect;
		bool visible = false;
		bool hovered = false;
		bool held = false;
		bool used_press = false;
	};

	struct scroll_region_info {
		std::string_view id;
		vec2f size{ 0.f, 0.f };
		scroll_config config{};
	};

	struct row_list_info {
		std::string_view id;
		rectf bounds;
		float row_height = 0.f;
		std::size_t row_count = 0;
		scroll_config config{};
	};

	struct row {
		std::size_t index = 0;
		rectf rect;
		rectf visible;
		bool hovered = false;
	};

	struct tab_strip_state {
		scroll_axis scroll{};
		id scroll_active;
		id dragging;
		std::uint32_t visible_rows = 1;
	};
}

export namespace gse::gui::dock {
	enum class location {
		none,
		center,
		left,
		right,
		top,
		bottom,
	};

	struct area {
		rectf rect;
		rectf target;
		location dock_location = location::none;

		~area() noexcept = default;
	};

	struct space {
		std::array<area, 5> areas;
		location hot = location::none;

		auto select(
			vec2f point
		) -> location;

		~space() noexcept = default;
	};
}

export namespace gse::gui {
	struct menu_data {
		rectf rect;
		id parent_id;
		dock::location docked_to = dock::location::none;
		float dock_split_ratio = 0.5f;
	};

	struct drag_ghost {
		std::string label;
		vec2f position;
		bool detaching = false;
	};

	enum class caption_action : std::uint8_t {
		minimize,
		toggle_maximize,
		close,
	};

	struct draw_context;
	struct layer_scope;

	enum class panel_edge : std::uint8_t {
		left,
		right,
		top,
		bottom,
	};

	struct font_set {
		resource::handle<font> text;
		resource::handle<font> text_strong;
		resource::handle<font> text_emphasis;
		resource::handle<font> code;
		resource::handle<font> code_strong;
		resource::handle<font> code_emphasis;
		std::unordered_map<std::string, resource::handle<font>> registry;

		[[nodiscard]] auto named(
			std::string_view name
		) const -> resource::handle<font>;

		[[nodiscard]] auto face(
			text_face which,
			resource::handle<font> inherited
		) const -> resource::handle<font>;

		[[nodiscard]] auto face_or(
			resource::handle<font> requested,
			text_face fallback = text_face::text
		) const -> resource::handle<font>;
	};

	inline constexpr float min_menu_zoom = 0.5f;
	inline constexpr float max_menu_zoom = 3.f;

	struct menu : identifiable, identifiable_owned {
		explicit menu(
			std::string_view tag,
			const menu_data& data
		);

		rectf rect;
		vec2f grab_offset;
		std::optional<vec2f> pre_docked_size;
		bool grabbed = false;
		bool chrome_drawn_this_frame = false;
		float dock_split_ratio = 0.5f;
		dock::location docked_to = dock::location::none;
		bool fixed = false;
		bool bare = false;
		std::optional<panel_edge> accent_edge;
		std::vector<std::string> tab_contents;
		std::uint32_t active_tab_index = 0;
		bool tabs_closeable = true;
		tab_strip_state tab_bar;
		float zoom = 1.f;
		std::uint32_t z_order = 0;
		bool was_begun_this_frame = false;
		bool was_visible_last_frame = false;
	};

	struct menu_item {
		std::string label;
		symbol_glyph icon = nullptr;
		std::uint32_t action_id = 0;
		bool destructive = false;
		bool enabled = true;
		bool separator_before = false;
		bool checkable = false;
		bool checked = false;
	};

	using context_menu_target = std::variant<std::monostate, std::uint64_t, id>;

	struct context_menu_open {
		vec2f position;
		std::vector<menu_item> items;
		context_menu_target target;
		id tag;
	};

	struct context_menu_state {
		bool open = false;
		bool just_opened = false;
		vec2f position;
		std::vector<menu_item> items;
		context_menu_target target;
		id tag;
	};

	struct context_menu_result {
		id tag;
		std::uint32_t action_id = 0;
		context_menu_target target;
	};

	enum class text_edit_action : std::uint32_t {
		none,
		copy,
		cut,
		paste,
	};

	struct text_edit_request {
		id widget;
		text_edit_action action = text_edit_action::none;
	};

	enum class image_encoding : std::uint8_t {
		png,
		jpeg,
		gif,
		webp,
	};

	struct image_attachment {
		std::filesystem::path path;
		vec2u size;
		image_encoding encoding = image_encoding::png;
		resource::handle<texture> preview;
	};

	struct image_attachments {
		std::vector<image_attachment> items;
		std::optional<std::size_t> viewing;

		auto take_items() -> std::vector<image_attachment>;

		auto remove(
			std::size_t index
		) -> void;
	};

	struct image_paste_state {
		id target;
		std::optional<image_attachment> ready;
	};

	struct draw_context_init {
		menu* current_menu;
		const style& style;
		const font_set& fonts;
		resource::handle<texture> blank_texture;
		vec2f& layout_cursor;
		std::vector<renderer::sprite_command>& sprites;
		std::vector<renderer::text_command>& texts;
		std::deque<std::string>& text_pool;
		std::size_t& text_pool_used;
		motion_store& motion;
		std::unordered_map<std::uint64_t, scroll_state>& widget_scrolls;
		std::unordered_map<std::uint64_t, std::unordered_set<std::uint64_t>>& widget_tree_open;
		mutable render_layer current_layer = render_layer::content;
		mutable std::uint32_t current_z_order = 0;
		render_layer input_layer = render_layer::content;
		bool input_suppressed = false;
		bool owns_keyboard = true;
		class input_layer* hit_regions = nullptr;
		tooltip_state* tooltip = nullptr;
		context_menu_state* context_menu = nullptr;
		std::optional<text_edit_request>* pending_text_edit = nullptr;
		image_paste_state& image_paste;
		std::vector<rectf> clip_stack;
		rectf frame_rect;
	};

	struct draw_context :draw_context_init, non_copyable, non_movable {
		~draw_context() = default;

		auto queue_sprite(
			renderer::sprite_command cmd
		) const -> void;

		auto queue_text(
			renderer::text_command cmd
		) const -> void;

		auto intern(
			std::string_view text
		) const -> std::string_view;

		auto open_context_menu(
			context_menu_open request
		) const -> void;

		auto set_clipboard(
			const std::string& text
		) const -> void;

		auto clipboard() const -> std::string;

		auto request_text_edit(
			id widget,
			text_edit_action action
		) const -> void;

		[[nodiscard]] auto take_text_edit(
			id widget
		) const -> text_edit_action;

		auto request_image_paste(
			id widget
		) const -> void;

		[[nodiscard]] auto take_image_paste(
			id widget
		) const -> std::optional<image_attachment>;

		auto register_hit_region(
			render_layer layer,
			const rectf& rect
		) const -> void;

		[[nodiscard]] auto input_available() const -> bool;

		[[nodiscard]] auto input_available_at(
			vec2f position
		) const -> bool;

		[[nodiscard]] auto hovers(
			const rectf& rect
		) const -> bool;

		[[nodiscard]]
		auto mouse_pressed_for(
			const rectf& rect,
			mouse_button button = mouse_button::button_1
		) const -> bool;

		[[nodiscard]]
		auto mouse_released_for(
			const rectf& rect,
			mouse_button button = mouse_button::button_1
		) const -> bool;

		[[nodiscard]]
		auto mouse_released(
			mouse_button button = mouse_button::button_1
		) const -> bool;

		[[nodiscard]]
		auto within_click_slop(
		) const -> bool;

		[[nodiscard]]
		auto clicked_in_rect(
			const rectf& rect,
			mouse_button button = mouse_button::button_1
		) const -> bool;

		[[nodiscard]]
		auto mouse_pressed(
			mouse_button button = mouse_button::button_1
		) const -> bool;

		[[nodiscard]]
		auto mouse_held(
			mouse_button button = mouse_button::button_1
		) const -> bool;

		[[nodiscard]] auto mouse_position() const -> vec2f;

		[[nodiscard]] auto scroll_delta() const -> vec2f;

		[[nodiscard]] auto key_pressed(
			key k
		) const -> bool;

		[[nodiscard]] auto key_held(
			key k
		) const -> bool;

		[[nodiscard]] auto text_entered() const -> const std::string&;

		auto consume_press(
			mouse_button button = mouse_button::button_1
		) const -> void;

		auto consume_release(
			mouse_button button = mouse_button::button_1
		) const -> void;

		[[nodiscard]] auto is_press_consumed(
			mouse_button button = mouse_button::button_1
		) const -> bool;

		[[nodiscard]] auto scroll_delta_for(
			const rectf& rect,
			scroll_axes axes = all_scroll_axes
		) const -> vec2f;

		auto consume_scroll(
			scroll_axes axes = all_scroll_axes
		) const -> void;

		[[nodiscard]] auto is_scroll_consumed(
			scroll_axes axes = all_scroll_axes
		) const -> bool;

		[[nodiscard]] auto key_pressed_for(
			key k
		) const -> bool;

		auto consume_key_press(
			key k
		) const -> void;

		auto set_tooltip(
			const id& widget_id,
			std::string_view text
		) const -> void;

		auto next_row(
			const resource::handle<font>& font,
			float height_multiplier = 1.f
		) const -> rectf;

		auto animated_color(
			const id& widget_id,
			vec4f target,
			inverse_time speed = per_second(10.f)
		) const -> vec4f;

		auto presence(
			const id& widget_id,
			bool present,
			const motion_spec& spec = {}
		) const -> float;

		auto animated_rect(
			const id& widget_id,
			const rectf& target,
			const motion_spec& spec = {}
		) const -> rectf;

		[[nodiscard]] auto motion_counts() const -> motion_stats;

		[[nodiscard]] auto current_clip() const -> std::optional<rectf>;

		[[nodiscard]] auto clip_for(
			render_layer layer
		) const -> std::optional<rectf>;

		[[nodiscard]] auto scoped_layer(
			render_layer layer
		) const -> layer_scope;

		[[nodiscard]] auto scoped_layer(
			render_layer layer,
			std::uint32_t z_order
		) const -> layer_scope;

	protected:
		draw_context(
			draw_context_init init,
			const input::state& input
		);

	private:
		const input::state& m_input;
	};

	struct layer_scope : non_copyable {
		layer_scope() noexcept = default;

		layer_scope(
			const draw_context& ctx,
			render_layer layer
		) noexcept;

		layer_scope(
			const draw_context& ctx,
			render_layer layer,
			std::uint32_t z_order
		) noexcept;

		layer_scope(
			layer_scope&& other
		) noexcept;

		auto operator=(
			layer_scope&& other
		) noexcept -> layer_scope&;

		~layer_scope() noexcept;

	private:
		const draw_context* m_ctx = nullptr;
		render_layer m_saved = render_layer::content;
		std::uint32_t m_saved_z = 0;
		bool m_active = false;
	};

	struct scroll_handle : non_copyable {
		scroll_handle() noexcept = default;

		scroll_handle(
			draw_context& ctx,
			scroll_state& state,
			const rectf& visible_rect,
			float saved_layout_y,
			const scroll_config& config
		) noexcept;

		scroll_handle(
			scroll_handle&& other
		) noexcept;

		auto operator=(
			scroll_handle&& other
		) noexcept -> scroll_handle&;

		~scroll_handle() noexcept;

		[[nodiscard]] auto valid() const -> bool;

		[[nodiscard]] auto visible_rect() const -> const rectf&;

		[[nodiscard]] auto offset() const -> float;

		[[nodiscard]] auto offset_x() const -> float;

		auto set_content_width(
			float width
		) -> void;

	private:
		draw_context* m_ctx = nullptr;
		scroll_state* m_state = nullptr;
		rectf m_visible_rect;
		rectf m_saved_menu_rect;
		float m_saved_layout_y = 0.f;
		float m_content_start_y = 0.f;
		float m_content_width = 0.f;
		scroll_config m_config{};
		bool m_active = false;
	};

	[[nodiscard]] auto scroll_region(
		draw_context& ctx,
		const scroll_region_info& info
	) -> scroll_handle;

	template <typename F>
	requires std::invocable<F, const row&>
	auto row_list(
		draw_context& ctx,
		const row_list_info& info,
		F&& draw_row
	) -> void;

	auto scroll_area(
		const draw_context& ctx,
		scroll_state& state,
		const rectf& visible_rect,
		vec2f content_size,
		const scroll_config& config = {}
	) -> vec2f;

	auto update_scroll_bar(
		scroll_axis& axis,
		const scroll_bar_input& input
	) -> scroll_bar_result;
}

template <typename F>
requires std::invocable<F, const gse::gui::row&>
auto gse::gui::row_list(draw_context& ctx, const row_list_info& info, F&& draw_row) -> void {
	if (info.row_height <= 0.f) {
		return;
	}

	ctx.layout_cursor = { info.bounds.left(), info.bounds.top() };

	const scroll_handle region = scroll_region(
		ctx,
		{ .id = info.id, .size = info.bounds.size(), .config = info.config }
	);
	if (!region.valid()) {
		return;
	}

	const rectf& visible_rect = region.visible_rect();
	const float content_start_y = ctx.layout_cursor.y();
	const float content_height = static_cast<float>(info.row_count) * info.row_height;
	const float row_width = std::max(
		0.f,
		visible_rect.width() - (content_height > visible_rect.height() ? info.config.scrollbar_width : 0.f)
	);

	const float first_edge = region.offset() / info.row_height;
	const float past_last_edge = (region.offset() + visible_rect.height()) / info.row_height;
	const auto first = static_cast<std::size_t>(std::max(0.f, std::floor(first_edge)));
	const auto past_last = std::min(
		info.row_count,
		static_cast<std::size_t>(std::max(0.f, std::ceil(past_last_edge)))
	);

	for (std::size_t i = first; i < past_last; ++i) {
		const rectf rect = rectf::from_position_size(
			{ visible_rect.left(), content_start_y - static_cast<float>(i) * info.row_height },
			{ row_width, info.row_height }
		);
		const rectf visible = rect.intersection(visible_rect);
		if (visible.height() <= 0.f) {
			continue;
		}
		draw_row(row{
			.index = i,
			.rect = rect,
			.visible = visible,
			.hovered = ctx.hovers(visible),
		});
	}

	ctx.layout_cursor.y() = content_start_y - content_height;
}

namespace gse::gui::states {
	struct idle {};

	struct dragging {
		id menu_id;
		vec2f offset;
	};

	struct resizing {
		id menu_id;
		resize_handle handle;
	};

	struct resizing_divider {
		id parent_id;
		id child_id;
	};

	struct pending_drag {
		id menu_id;
		vec2f start_position;
		vec2f offset;
		std::optional<std::uint32_t> tab_index;
	};
}

namespace gse::gui {
	struct state {
		using value_type = std::variant<
			states::idle,
			states::dragging,
			states::resizing,
			states::resizing_divider,
			states::pending_drag
		>;

		value_type v;

		template <typename T>
		requires(!std::same_as<std::remove_cvref_t<T>, state>) && std::constructible_from<value_type, T&&>
		state(T&& x) : v(std::forward<T>(x)) {}

		template <typename T>
		requires(!std::same_as<std::remove_cvref_t<T>, state>) && std::assignable_from<value_type&, T&&>
		auto operator=(T&& x) -> state& {
			v = std::forward<T>(x);
			return *this;
		}
	};
}
