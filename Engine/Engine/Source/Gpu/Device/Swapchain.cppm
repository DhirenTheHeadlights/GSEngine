export module gse.gpu:swap_chain;

import gse.concurrency;
import gse.containers;
import gse.core;
import gse.diag;
import gse.gpu_backend;
import gse.log;
import gse.math;
import gse.time;
import std;

import :device;
import :image;

export namespace gse::gpu {
	[[nodiscard]] auto screen_uv_scale_for(
		vec2u active,
		vec2u allocated
	) -> vec2f;

	[[nodiscard]] auto screen_uv_max_for(
		vec2u active,
		vec2u allocated
	) -> vec2f;

	class swap_chain final : public non_copyable {
	public:
		[[nodiscard]]
		static auto create(
			surface surface,
			vec2i framebuffer_size,
			present_mode preferred_present_mode,
			device& dev
		) -> std::unique_ptr<swap_chain>;

		[[nodiscard]] auto surface() const -> surface;

		auto replace_surface(
			gpu::surface surface
		) -> void;

		[[nodiscard]] auto extent() const -> vec2u;

		[[nodiscard]] auto allocated() const -> vec2u;

		[[nodiscard]] auto image_count() const -> std::uint32_t;

		[[nodiscard]] auto format() const -> image_format;

		[[nodiscard]] auto present_mode() const -> present_mode;

		auto set_present_mode(
			gpu::present_mode mode
		) -> void;

		[[nodiscard]] auto image(
			std::uint32_t index
		) const -> handle<image>;

		[[nodiscard]] auto image_view(
			std::uint32_t index
		) const -> handle<image_view>;

		[[nodiscard]]
		auto acquire(
			handle<semaphore> wait_semaphore,
			std::uint64_t timeout_ns = std::numeric_limits<std::uint64_t>::max()
		) const -> acquire_next_image_result;

		[[nodiscard]]
		auto present(
			handle<semaphore> wait_semaphore,
			std::uint32_t image_index,
			std::uint64_t present_id,
			bool request_timing = true
		) -> result;

		[[nodiscard]] auto release_fence(
			std::uint32_t image_index
		) const -> handle<fence>;

		auto wait_release_fences() -> void;

		auto reset_release_fence(
			std::uint32_t image_index
		) -> void;

		[[nodiscard]]
		auto past_presentation_timing() const -> std::vector<past_present_timing>;

		[[nodiscard]] auto refresh_interval() const -> time_t<std::uint64_t>;

		using recreate_callback = std::function<void()>;
		auto on_recreate(
			recreate_callback callback
		) -> void;

		auto notify_recreated() -> void;

		auto recreate(
			vec2i framebuffer_size,
			gpu::present_mode preferred_present_mode
		) -> expected<void>;

		auto recreate_detached(
			vec2i framebuffer_size,
			gpu::present_mode preferred_present_mode
		) -> expected<void>;

		[[nodiscard]] auto resize_in_place(
			vec2i framebuffer_size
		) -> bool;

		[[nodiscard]] auto current_handle() const -> swap_chain_handle;

	private:
		swap_chain(
			swap_chain_info&& info,
			device& dev,
			gpu::surface surface
		);

		swap_chain_info m_info;
		device* m_device;
		gpu::surface m_surface;
		std::vector<recreate_callback> m_recreate_callbacks;
	};
}

auto gse::gpu::swap_chain::create(const gpu::surface surface, const vec2i framebuffer_size, const gpu::present_mode preferred_present_mode, device& dev) -> std::unique_ptr<swap_chain> {
	auto info = must(dev.create_swapchain(surface, framebuffer_size, preferred_present_mode));
	return std::unique_ptr<swap_chain>(new swap_chain(std::move(info), dev, surface));
}

gse::gpu::swap_chain::swap_chain(swap_chain_info&& info, device& dev, const gpu::surface surface)
	: m_info(std::move(info)), m_device(&dev), m_surface(surface) {}

auto gse::gpu::swap_chain::surface() const -> gpu::surface {
	return m_surface;
}

auto gse::gpu::swap_chain::replace_surface(const gpu::surface surface) -> void {
	m_surface = surface;
}

auto gse::gpu::swap_chain::extent() const -> vec2u {
	return m_info.extent;
}

auto gse::gpu::swap_chain::allocated() const -> vec2u {
	return m_info.allocated;
}

auto gse::gpu::swap_chain::image_count() const -> std::uint32_t {
	return static_cast<std::uint32_t>(m_info.images.size());
}

auto gse::gpu::swap_chain::format() const -> image_format {
	return m_info.format;
}

auto gse::gpu::swap_chain::present_mode() const -> gpu::present_mode {
	return m_info.present_mode;
}

auto gse::gpu::swap_chain::set_present_mode(const gpu::present_mode mode) -> void {
	m_info.present_mode = mode;
}

auto gse::gpu::swap_chain::image(const std::uint32_t index) const -> handle<gpu::image> {
	return m_info.images[index];
}

auto gse::gpu::swap_chain::image_view(const std::uint32_t index) const -> handle<gpu::image_view> {
	return m_info.image_views[index];
}

auto gse::gpu::swap_chain::acquire(const handle<semaphore> wait_semaphore, const std::uint64_t timeout_ns) const -> acquire_next_image_result {
	return m_device->acquire_swapchain_image(m_info.handle, wait_semaphore, timeout_ns);
}

auto gse::gpu::swap_chain::present(const handle<semaphore> wait_semaphore, const std::uint32_t image_index, const std::uint64_t present_id, const bool request_timing) -> result {
	reset_release_fence(image_index);

	const auto swapchain_handle = m_info.handle;
	const auto current_present_mode = m_info.present_mode;
	const auto release_fence_handle = m_device->swapchain_release_fence(m_info.handle, image_index);
	const time_t<std::uint64_t> feedback_only_target{};

	present_info info{
		.wait_semaphores = std::span(&wait_semaphore, 1),
		.swapchains = std::span(&swapchain_handle, 1),
		.image_indices = std::span(&image_index, 1),
		.present_modes = std::span(&current_present_mode, 1),
		.release_fences = std::span(&release_fence_handle, 1),
		.present_ids = std::span(&present_id, 1),
		.time_domain_id = m_info.time_domain_id,
	};

	if (m_info.time_domain_id != 0 && request_timing) {
		info.target_present_times = std::span(&feedback_only_target, 1);
		info.present_stage_queries = present_stage_flags(present_stage_flag::image_first_pixel_out);
	}

	return m_device->present(info);
}

auto gse::gpu::swap_chain::release_fence(const std::uint32_t image_index) const -> handle<fence> {
	return m_device->swapchain_release_fence(m_info.handle, image_index);
}

auto gse::gpu::swap_chain::wait_release_fences() -> void {
	m_device->wait_swapchain_release_fences(m_info.handle);
}

auto gse::gpu::swap_chain::reset_release_fence(const std::uint32_t image_index) -> void {
	m_device->reset_swapchain_release_fence(m_info.handle, image_index);
}

auto gse::gpu::swap_chain::past_presentation_timing() const -> std::vector<past_present_timing> {
	return m_device->swapchain_past_presentation_timing(m_info.handle);
}

auto gse::gpu::swap_chain::refresh_interval() const -> time_t<std::uint64_t> {
	return m_info.refresh_interval;
}

auto gse::gpu::swap_chain::on_recreate(recreate_callback callback) -> void {
	m_recreate_callbacks.push_back(std::move(callback));
}

auto gse::gpu::swap_chain::notify_recreated() -> void {
	for (const auto& callback : m_recreate_callbacks) {
		callback();
	}
}

auto gse::gpu::swap_chain::recreate(const vec2i framebuffer_size, const gpu::present_mode preferred_present_mode) -> expected<void> {
	m_device->wait_swapchain_release_fences(m_info.handle);

	auto info = m_device->create_swapchain(
		m_surface,
		framebuffer_size,
		preferred_present_mode,
		m_info.handle
	);
	if (!info) {
		return std::unexpected(info.error());
	}

	m_info = std::move(*info);
	return {};
}

auto gse::gpu::swap_chain::recreate_detached(const vec2i framebuffer_size, const gpu::present_mode preferred_present_mode) -> expected<void> {
	m_info = {};

	auto info = m_device->create_swapchain(m_surface, framebuffer_size, preferred_present_mode, {});
	if (!info) {
		return std::unexpected(info.error());
	}

	m_info = std::move(*info);
	return {};
}

auto gse::gpu::swap_chain::resize_in_place(const vec2i framebuffer_size) -> bool {
	if (!m_device->resize_swapchain_in_place(m_info.handle, framebuffer_size)) {
		return false;
	}
	m_info.extent = vec2u{ static_cast<std::uint32_t>(framebuffer_size.x()), static_cast<std::uint32_t>(framebuffer_size.y()) };
	return true;
}

auto gse::gpu::swap_chain::current_handle() const -> swap_chain_handle {
	return m_info.handle;
}

auto gse::gpu::screen_uv_scale_for(const vec2u active, const vec2u allocated) -> vec2f {
	if (allocated.x() == 0 || allocated.y() == 0) {
		return vec2f{ 1.f, 1.f };
	}
	return vec2f{
		static_cast<float>(active.x()) / static_cast<float>(allocated.x()),
		static_cast<float>(active.y()) / static_cast<float>(allocated.y()),
	};
}

auto gse::gpu::screen_uv_max_for(const vec2u active, const vec2u allocated) -> vec2f {
	if (allocated.x() == 0 || allocated.y() == 0) {
		return vec2f{ 1.f, 1.f };
	}
	const auto scale = screen_uv_scale_for(active, allocated);
	return vec2f{
		scale.x() - 0.5f / static_cast<float>(allocated.x()),
		scale.y() - 0.5f / static_cast<float>(allocated.y()),
	};
}
