export module gse.dx12:swapchain;

import std;
import gse.assert;
import gse.gpu_backend;
import gse.directx;
import gse.math;
import gse.log;

import :conversions;
import :device;

export namespace gse::dx12 {
	class swapchain {
	public:
		auto bind(
			device* owner
		) -> void;

		[[nodiscard]] auto create(
			vec2i framebuffer_size,
			gpu::present_mode mode,
			gpu::swap_chain_handle old_handle
		) -> gpu::swap_chain_info;

		[[nodiscard]] auto acquire_image(
			gpu::handle<gpu::semaphore> wait_semaphore
		) const -> gpu::acquire_next_image_result;

		[[nodiscard]] auto resize_in_place(
			vec2i framebuffer_size
		) -> bool;

		auto wait_release_fences() const -> void;

		auto reset_release_fence(
			std::uint32_t image_index
		) const -> void;

		[[nodiscard]] auto release_fence(
			std::uint32_t image_index
		) const -> gpu::handle<gpu::fence>;

		[[nodiscard]] auto past_presentation_timing() const -> std::vector<gpu::past_present_timing>;

		[[nodiscard]] auto present(
			const gpu::present_info& info
		) -> gpu::result;

	private:
		[[nodiscard]] auto allocation_for(
			vec2u extent
		) const -> vec2u;

		device* m_owner = nullptr;
		directx::com_ptr<directx::IDXGISwapChain3> m_swapchain;
		directx::com_ptr<directx::ID3D12DescriptorHeap> m_rtv_heap;
		std::vector<directx::com_ptr<directx::ID3D12Resource>> m_backbuffers;
		std::uint32_t m_image_count = 0;
		std::uint32_t m_rtv_size = 0;
		vec2u m_extent;
		vec2u m_allocated;
		gpu::image_format m_surface_fmt = gpu::image_format::b8g8r8a8_unorm;
		bool m_allow_tearing = false;
	};
}

namespace gse::dx12 {
	struct present_cadence {
		std::uint32_t sync_interval = 1;
		std::uint32_t flags = 0;
	};

	[[nodiscard]] auto present_cadence_of(
		gpu::present_mode mode,
		bool allow_tearing
	) -> present_cadence;
}

auto gse::dx12::present_cadence_of(const gpu::present_mode mode, const bool allow_tearing) -> present_cadence {
	switch (mode) {
	case gpu::present_mode::fifo:
	case gpu::present_mode::fifo_relaxed:
		return {
			.sync_interval = 1,
			.flags = 0,
		};
	case gpu::present_mode::mailbox:
		return {
			.sync_interval = 0,
			.flags = 0,
		};
	case gpu::present_mode::immediate:
		return {
			.sync_interval = 0,
			.flags = allow_tearing ? static_cast<std::uint32_t>(directx::present_allow_tearing) : 0u,
		};
	}
	return {};
}

auto gse::dx12::swapchain::bind(device* owner) -> void {
	m_owner = owner;
}

auto gse::dx12::swapchain::create(const vec2i framebuffer_size, const gpu::present_mode mode, const gpu::swap_chain_handle old_handle) -> gpu::swap_chain_info {
	m_owner->wait_idle();

	for (const auto& backbuffer : m_backbuffers) {
		m_owner->forget_present_image(backbuffer.get());
	}
	m_backbuffers.clear();

	const bool resize_in_place = m_swapchain
		&& m_rtv_heap
		&& old_handle == std::bit_cast<gpu::swap_chain_handle>(m_swapchain.get());

	m_image_count = 3;
	m_extent = vec2u{ static_cast<std::uint32_t>(framebuffer_size.x()), static_cast<std::uint32_t>(framebuffer_size.y()) };
	m_allocated = allocation_for(m_extent);

	if (resize_in_place) {
		log::println(log::level::debug, log::category::dx12, "resize_swapchain_buffers {}x{} allocated={}x{} swapchain={} mode={} tearing={}", m_extent.x(), m_extent.y(), m_allocated.x(), m_allocated.y(), static_cast<void*>(m_swapchain.get()), mode, m_allow_tearing);
		if (!directx::resize_swapchain_buffers(m_swapchain.get(), m_allocated.x(), m_allocated.y(), m_image_count, dxgi_format_of(m_surface_fmt), m_allow_tearing)) {
			log::println(log::level::warning, log::category::dx12, "ResizeBuffers failed at {}x{}, rebuilding the swapchain", m_allocated.x(), m_allocated.y());
			m_rtv_heap.reset();
			m_swapchain.reset();
		}
	}
	else {
		m_rtv_heap.reset();
		m_swapchain.reset();
	}

	if (!m_swapchain) {
		m_allow_tearing = directx::tearing_supported(m_owner->factory());
		log::println(log::level::debug, log::category::dx12, "create_swapchain begin {}x{} allocated={}x{} hwnd={} queue={} factory={} mode={} tearing={}", m_extent.x(), m_extent.y(), m_allocated.x(), m_allocated.y(), m_owner->hwnd(), static_cast<void*>(m_owner->graphics_queue()), static_cast<void*>(m_owner->factory()), mode, m_allow_tearing);
		m_swapchain = directx::create_swapchain(m_owner->factory(), m_owner->graphics_queue(), m_owner->hwnd(), m_allocated.x(), m_allocated.y(), m_image_count, dxgi_format_of(m_surface_fmt), m_allow_tearing);
		log::println(log::level::debug, log::category::dx12, "swapchain={}", static_cast<void*>(m_swapchain.get()));
	}

	gpu::swap_chain_info out = {
		.handle = std::bit_cast<gpu::swap_chain_handle>(m_swapchain.get()),
		.extent = m_extent,
		.allocated = m_allocated,
		.format = m_surface_fmt,
		.present_mode = mode,
	};

	if (!m_swapchain) {
		log::println(log::level::error, log::category::dx12, "create_swapchain FAILED (null swapchain)");
		return out;
	}

	if (!directx::set_swapchain_source_size(m_swapchain.get(), m_extent.x(), m_extent.y())) {
		log::println(log::level::warning, log::category::dx12, "SetSourceSize {}x{} failed on a {}x{} swapchain", m_extent.x(), m_extent.y(), m_allocated.x(), m_allocated.y());
	}

	if (!m_rtv_heap) {
		m_rtv_heap = directx::create_rtv_heap(m_owner->raw_device(), m_image_count);
		m_rtv_size = directx::rtv_descriptor_size(m_owner->raw_device());
		log::println(log::level::debug, log::category::dx12, "rtv_heap={} rtv_size={}", static_cast<void*>(m_rtv_heap.get()), m_rtv_size);
	}

	m_backbuffers.resize(m_image_count);
	for (std::uint32_t i = 0; i < m_image_count; ++i) {
		m_backbuffers[i] = directx::swapchain_buffer(m_swapchain.get(), i);
		log::println(log::level::debug, log::category::dx12, "backbuffer[{}]={}", i, static_cast<void*>(m_backbuffers[i].get()));
		if (!m_backbuffers[i] || !m_rtv_heap) {
			continue;
		}
		auto rtv = directx::descriptor_heap_cpu_start(m_rtv_heap.get());
		rtv.ptr += static_cast<std::size_t>(i) * m_rtv_size;
		directx::create_render_target_view(m_owner->raw_device(), m_backbuffers[i].get(), rtv);
		m_owner->register_view(rtv.ptr, {
			.format = dxgi_format_of(m_surface_fmt),
			.resource = m_backbuffers[i].get(),
			.rest_layout = directx::layout_common,
		});
		out.images.push_back(std::bit_cast<gpu::handle<gpu::image>>(m_backbuffers[i].get()));
		out.image_views.push_back(std::bit_cast<gpu::handle<gpu::image_view>>(rtv.ptr));
	}

	log::println(log::level::debug, log::category::dx12, "create_swapchain end images={}", out.images.size());

	return out;
}

auto gse::dx12::swapchain::resize_in_place(const vec2i framebuffer_size) -> bool {
	const vec2u extent{ static_cast<std::uint32_t>(framebuffer_size.x()), static_cast<std::uint32_t>(framebuffer_size.y()) };
	if (!m_swapchain || extent.x() > m_allocated.x() || extent.y() > m_allocated.y()) {
		return false;
	}
	if (!directx::set_swapchain_source_size(m_swapchain.get(), extent.x(), extent.y())) {
		return false;
	}
	m_extent = extent;
	return true;
}

auto gse::dx12::swapchain::allocation_for(const vec2u extent) const -> vec2u {
	const auto monitor = directx::monitor_extent_of(m_owner->hwnd());
	return gpu::swapchain_allocation_for(extent, vec2u{ monitor.width, monitor.height });
}

auto gse::dx12::swapchain::acquire_image(const gpu::handle<gpu::semaphore> wait_semaphore) const -> gpu::acquire_next_image_result {
	assert(m_swapchain.get() != nullptr, "dx12: acquire_image on a swapchain that failed to create");
	const auto index = m_swapchain->GetCurrentBackBufferIndex();
	if (auto* sp = std::bit_cast<sync_point*>(wait_semaphore); sp && sp->fence) {
		const auto value = ++sp->value;
		m_owner->record_queue_op(queue_op_kind::cpu_signal, gpu::queue_type::graphics, sp->fence.get(), value, 0);
		sp->fence->Signal(value);
	}
	return {
		.result = gpu::result::success,
		.image_index = index,
	};
}

auto gse::dx12::swapchain::wait_release_fences() const -> void {}

auto gse::dx12::swapchain::reset_release_fence(std::uint32_t) const -> void {}

auto gse::dx12::swapchain::release_fence(std::uint32_t) const -> gpu::handle<gpu::fence> {
	return {};
}

auto gse::dx12::swapchain::past_presentation_timing() const -> std::vector<gpu::past_present_timing> {
	const auto stats = directx::frame_statistics(m_swapchain.get());
	if (!stats.valid || stats.sync_time_ns == 0) {
		return {};
	}

	return {
		gpu::past_present_timing{
			.present_id = stats.present_count,
			.first_pixel_out = nanoseconds(stats.sync_time_ns),
			.complete = true,
		}
	};
}

auto gse::dx12::swapchain::present(const gpu::present_info& info) -> gpu::result {
	for (const auto& w : info.wait_semaphores) {
		if (auto* sp = std::bit_cast<sync_point*>(w); sp && sp->fence) {
			m_owner->record_queue_op(queue_op_kind::wait, gpu::queue_type::graphics, sp->fence.get(), sp->value, 0);
			m_owner->graphics_queue()->Wait(sp->fence.get(), sp->value);
		}
	}
	assert(m_swapchain.get() != nullptr, "dx12: present on a swapchain that failed to create");
	const auto cadence = present_cadence_of(info.present_modes.front(), m_allow_tearing);
	switch (const auto [outcome, code] = directx::present_swapchain(m_swapchain.get(), cadence.sync_interval, cadence.flags); outcome) {
		case directx::present_outcome::presented: return gpu::result::success;
		case directx::present_outcome::device_lost: return gpu::result::error_device_lost;
		case directx::present_outcome::failed:
			log::println(log::level::error, log::category::dx12, "Present failed with HRESULT {:#010x}", code);
			return gpu::result::error_surface_lost_khr;
	}
	std::unreachable();
}
