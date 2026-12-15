export module gse.tests.window;

import std;

import gse.core;
import gse.math;
import gse.os;
import gse.test;
import gse.win32;

export namespace gse::tests::window {
	[[= test::unit{ .tags = "window" }]]
	auto dpi_change_rescales_and_moves(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "window" }]]
	auto focus_loss_releases_cursor_clip(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "window" }]]
	auto surrogate_pair_becomes_one_codepoint(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "window", .isolated = true }]]
	auto leaving_exclusive_mode_restores_desktop_mode(
		test::context& ctx
	) -> void;
}

namespace gse::tests::window {
	class hidden_surface {
	public:
		hidden_surface();

		~hidden_surface();

		hidden_surface(const hidden_surface&) = delete;
		auto operator=(const hidden_surface&) -> hidden_surface& = delete;

		[[nodiscard]] auto created() const -> bool;

		[[nodiscard]] auto handle() const -> win32::HWND;

		[[nodiscard]] auto surface() -> gse::window::window_surface&;

		auto send(
			win32::UINT msg,
			win32::WPARAM wparam,
			win32::LPARAM lparam
		) -> void;

	private:
		gse::window::window_surface m_surface;
		bool m_created = false;
	};

	[[nodiscard]] auto window_rect(
		win32::HWND handle
	) -> rect_t<vec2i>;

	[[nodiscard]] auto cursor_clip() -> rect_t<vec2i>;

	[[nodiscard]] auto virtual_screen() -> rect_t<vec2i>;

	[[nodiscard]] auto to_rect(
		const win32::RECT& r
	) -> rect_t<vec2i>;

	[[nodiscard]] auto text_of(
		const std::vector<input::event>& events
	) -> std::vector<std::uint32_t>;
}

gse::tests::window::hidden_surface::hidden_surface() : m_created(gse::window::create_hidden_surface(m_surface, { 640, 480 })) {}

gse::tests::window::hidden_surface::~hidden_surface() {
	gse::window::destroy_hidden_surface(m_surface);
}

auto gse::tests::window::hidden_surface::created() const -> bool {
	return m_created;
}

auto gse::tests::window::hidden_surface::handle() const -> win32::HWND {
	return static_cast<win32::HWND>(m_surface.handle.value);
}

auto gse::tests::window::hidden_surface::surface() -> gse::window::window_surface& {
	return m_surface;
}

auto gse::tests::window::hidden_surface::send(const win32::UINT msg, const win32::WPARAM wparam, const win32::LPARAM lparam) -> void {
	win32::SendMessageW(handle(), msg, wparam, lparam);
}

auto gse::tests::window::to_rect(const win32::RECT& r) -> rect_t<vec2i> {
	return rect_t<vec2i>::from_position_size(
		{ static_cast<int>(r.left), static_cast<int>(r.top) },
		{ static_cast<int>(r.right - r.left), static_cast<int>(r.bottom - r.top) }
	);
}

auto gse::tests::window::window_rect(const win32::HWND handle) -> rect_t<vec2i> {
	win32::RECT r{};
	win32::GetWindowRect(handle, &r);
	return to_rect(r);
}

auto gse::tests::window::cursor_clip() -> rect_t<vec2i> {
	win32::RECT r{};
	win32::GetClipCursor(&r);
	return to_rect(r);
}

auto gse::tests::window::virtual_screen() -> rect_t<vec2i> {
	return rect_t<vec2i>::from_position_size(
		{ win32::GetSystemMetrics(win32::sm_xvirtualscreen), win32::GetSystemMetrics(win32::sm_yvirtualscreen) },
		{ win32::GetSystemMetrics(win32::sm_cxvirtualscreen), win32::GetSystemMetrics(win32::sm_cyvirtualscreen) }
	);
}

auto gse::tests::window::text_of(const std::vector<input::event>& events) -> std::vector<std::uint32_t> {
	std::vector<std::uint32_t> codepoints;
	for (const auto& event : events) {
		if (const auto* text = std::get_if<input::text_entered>(&event)) {
			codepoints.push_back(text->codepoint);
		}
	}
	return codepoints;
}

auto gse::tests::window::dpi_change_rescales_and_moves(test::context& ctx) -> void {
	hidden_surface hidden;
	if (!ctx.expect(hidden.created())) {
		return;
	}

	const auto original = window_rect(hidden.handle());
	const auto original_dpi = static_cast<unsigned int>(std::lround(hidden.surface().content_scale * 96.f));
	const unsigned int probe_dpi = original_dpi == 144 ? 96 : 144;

	const win32::RECT suggested{
		.left = original.top_left().x() + 16,
		.top = original.top_left().y() + 16,
		.right = original.top_left().x() + original.size().x() + 48,
		.bottom = original.top_left().y() + original.size().y() + 48,
	};
	hidden.send(win32::wm_dpichanged, static_cast<win32::WPARAM>(probe_dpi | (probe_dpi << 16)), reinterpret_cast<win32::LPARAM>(&suggested));

	ctx.expect_eq(hidden.surface().content_scale, static_cast<float>(probe_dpi) / 96.f);
	ctx.expect_eq(window_rect(hidden.handle()), to_rect(suggested));
}

auto gse::tests::window::focus_loss_releases_cursor_clip(test::context& ctx) -> void {
	hidden_surface hidden;
	if (!ctx.expect(hidden.created())) {
		return;
	}
	auto& s = hidden.surface();

	gse::window::set_cursor_capture(s, true);
	const auto _ = make_scope_exit([&s] {
		gse::window::set_cursor_capture(s, false);
	});

	win32::RECT client{};
	win32::GetClientRect(hidden.handle(), &client);
	win32::POINT origin{ .x = client.left, .y = client.top };
	win32::ClientToScreen(hidden.handle(), &origin);
	const auto client_on_screen = rect_t<vec2i>::from_position_size(
		{ static_cast<int>(origin.x), static_cast<int>(origin.y) },
		{ static_cast<int>(client.right - client.left), static_cast<int>(client.bottom - client.top) }
	);
	if (!ctx.expect_eq(cursor_clip(), client_on_screen)) {
		return;
	}

	std::ignore = s.input_events.drain();
	hidden.send(win32::wm_killfocus, 0, 0);
	const auto emitted = s.input_events.drain();

	ctx.expect_eq(cursor_clip(), virtual_screen());
	ctx.expect(!s.focused);
	ctx.expect_eq(std::ranges::count_if(emitted, [](const input::event& e) {
		return std::holds_alternative<input::focus_lost>(e);
	}), 1);
}

auto gse::tests::window::surrogate_pair_becomes_one_codepoint(test::context& ctx) -> void {
	hidden_surface hidden;
	if (!ctx.expect(hidden.created())) {
		return;
	}
	auto& s = hidden.surface();

	std::ignore = s.input_events.drain();
	hidden.send(win32::wm_char, 0xD83D, 0);
	hidden.send(win32::wm_char, 0xDE00, 0);
	ctx.expect_eq(text_of(s.input_events.drain()), std::vector<std::uint32_t>{ 0x1F600 });

	hidden.send(win32::wm_char, 0xDE00, 0);
	ctx.expect(text_of(s.input_events.drain()).empty());
}

auto gse::tests::window::leaving_exclusive_mode_restores_desktop_mode(test::context& ctx) -> void {
	constexpr int primary_monitor = 0;

	const auto before = gse::window::display_resolution(primary_monitor);
	if (!ctx.expect(before.has_value())) {
		return;
	}

	const auto resolutions = gse::window::enumerate_resolutions(primary_monitor);
	const auto other = std::ranges::find_if(resolutions, [&before](const resolution_info& r) {
		return r.width != before->width || r.height != before->height;
	});
	if (other == resolutions.end()) {
		return;
	}

	if (!ctx.expect(gse::window::enter_exclusive_mode(primary_monitor, *other))) {
		return;
	}
	const auto during = gse::window::display_resolution(primary_monitor);
	gse::window::leave_exclusive_mode();
	const auto after = gse::window::display_resolution(primary_monitor);

	if (ctx.expect(during.has_value())) {
		ctx.expect_eq(std::pair{ during->width, during->height }, std::pair{ other->width, other->height });
	}
	if (ctx.expect(after.has_value())) {
		ctx.expect_eq(std::tuple{ after->width, after->height, after->refresh_rate }, std::tuple{ before->width, before->height, before->refresh_rate });
	}
}
