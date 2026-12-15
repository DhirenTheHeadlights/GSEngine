module gse.dx12:device_impl;

import gse.assert;
import gse.core;
import gse.directx;
import gse.ecs;
import gse.gpu_backend;
import gse.log;
import gse.math;
import gse.meta;
import gse.os;
import gse.win32;
import std;

import :conversions;
import :device;
import :pipeline;

namespace {
	std::atomic<bool> dred_enabled{ false };
	constexpr std::uint32_t rtv_view_capacity = 1024;
	constexpr std::uint32_t dsv_view_capacity = 256;
}

namespace gse::dx12 {
	auto log_codec_support(
		std::string_view codec,
		const directx::video_codec_support& support
	) -> void;

	auto log_video_support(
		const directx::video_support& support
	) -> void;
}

auto gse::dx12::log_codec_support(const std::string_view codec, const directx::video_codec_support& support) -> void {
	if (!support.encode && !support.decode) {
		log::println(log::category::dx12, "video {}: neither encode nor decode supported", codec);
		return;
	}

	std::string encode_detail = "unsupported";
	if (support.encode) {
		std::string modes;
		for (const auto [supported, name] : { std::pair{ support.encode_cqp, "cqp" }, std::pair{ support.encode_cbr, "cbr" }, std::pair{ support.encode_vbr, "vbr" } }) {
			if (!supported) {
				continue;
			}
			if (!modes.empty()) {
				modes += '|';
			}
			modes += name;
		}
		encode_detail = std::format("max {}x{}, rate control {}", support.max_encode_width, support.max_encode_height, modes.empty() ? "none" : modes);
	}

	const std::string decode_detail = support.decode
		? std::format("max {}x{}, tier {}", support.max_decode_width, support.max_decode_height, support.decode_tier)
		: std::string("unsupported");

	log::println(log::category::dx12, "video {}: encode {} | decode {}", codec, encode_detail, decode_detail);
}

auto gse::dx12::log_video_support(const directx::video_support& support) -> void {
	if (!support.video_device) {
		log::println(log::category::dx12, "video: ID3D12VideoDevice unavailable, no hardware encode or decode");
		return;
	}
	log_codec_support("av1", support.av1);
	log_codec_support("h265", support.h265);
}

auto gse::dx12::build_graphics_pipeline_desc(const gfx_template& tmpl, const graphics_pass_state& pass, directx::ID3D12RootSignature* root_signature) -> directx::graphics_pipeline_desc {
	const auto& s = tmpl.state;

	const auto fill_of = [](const gpu::polygon_mode m) -> directx::D3D12_FILL_MODE {
		return m == gpu::polygon_mode::fill ? directx::fill_solid : directx::fill_wireframe;
	};
	const auto cull_of = [](const gpu::cull_mode m) -> directx::D3D12_CULL_MODE {
		switch (m) {
			case gpu::cull_mode::front: return directx::cull_front;
			case gpu::cull_mode::back: return directx::cull_back;
			case gpu::cull_mode::none: return directx::cull_none;
		}
		std::unreachable();
	};
	const auto compare_of = [](const gpu::compare_op op) -> directx::D3D12_COMPARISON_FUNC {
		switch (op) {
			case gpu::compare_op::never: return directx::compare_never;
			case gpu::compare_op::less: return directx::compare_less;
			case gpu::compare_op::equal: return directx::compare_equal;
			case gpu::compare_op::less_or_equal: return directx::compare_less_equal;
			case gpu::compare_op::greater: return directx::compare_greater;
			case gpu::compare_op::not_equal: return directx::compare_not_equal;
			case gpu::compare_op::greater_or_equal: return directx::compare_greater_equal;
			case gpu::compare_op::always: return directx::compare_always;
		}
		std::unreachable();
	};
	const auto factor_of = [](const gpu::blend_factor f) -> directx::D3D12_BLEND {
		switch (f) {
			case gpu::blend_factor::zero: return directx::blend_zero;
			case gpu::blend_factor::one: return directx::blend_one;
			case gpu::blend_factor::src_color: return directx::blend_src_color;
			case gpu::blend_factor::one_minus_src_color: return directx::blend_inv_src_color;
			case gpu::blend_factor::dst_color: return directx::blend_dst_color;
			case gpu::blend_factor::one_minus_dst_color: return directx::blend_inv_dst_color;
			case gpu::blend_factor::src_alpha: return directx::blend_src_alpha;
			case gpu::blend_factor::one_minus_src_alpha: return directx::blend_inv_src_alpha;
			case gpu::blend_factor::dst_alpha: return directx::blend_dst_alpha;
			case gpu::blend_factor::one_minus_dst_alpha: return directx::blend_inv_dst_alpha;
		}
		std::unreachable();
	};
	const auto op_of = [](const gpu::blend_op o) -> directx::D3D12_BLEND_OP {
		switch (o) {
			case gpu::blend_op::add: return directx::blend_op_add;
			case gpu::blend_op::subtract: return directx::blend_op_subtract;
			case gpu::blend_op::reverse_subtract: return directx::blend_op_reverse_subtract;
			case gpu::blend_op::min: return directx::blend_op_min;
			case gpu::blend_op::max: return directx::blend_op_max;
		}
		std::unreachable();
	};
	const auto topology_type_of = [](const gpu::topology t) -> directx::D3D12_PRIMITIVE_TOPOLOGY_TYPE {
		switch (t) {
			case gpu::topology::line_list: return directx::topology_type_line;
			case gpu::topology::point_list: return directx::topology_type_point;
			case gpu::topology::triangle_list: return directx::topology_type_triangle;
		}
		std::unreachable();
	};
	const auto sample_count_of = [](const gpu::sample_count c) -> std::uint32_t {
		switch (c) {
			case gpu::sample_count::e1: return 1;
			case gpu::sample_count::e2: return 2;
			case gpu::sample_count::e4: return 4;
			case gpu::sample_count::e8: return 8;
			case gpu::sample_count::e16: return 16;
			case gpu::sample_count::e32:
			case gpu::sample_count::e64:
				assert(false, "dx12: sample count {} exceeds the 16 samples D3D12 supports", std::to_underlying(c));
		}
		std::unreachable();
	};

	const bool has_depth = pass.dsv_format != directx::format_unknown;

	directx::graphics_pipeline_desc desc = {
		.root_signature = root_signature,
		.vs = tmpl.vs.data(),
		.vs_size = tmpl.vs.size(),
		.ps = tmpl.ps.data(),
		.ps_size = tmpl.ps.size(),
		.as = tmpl.task.data(),
		.as_size = tmpl.task.size(),
		.ms = tmpl.mesh.data(),
		.ms_size = tmpl.mesh.size(),
		.fill_mode = fill_of(s.polygon),
		.cull_mode = cull_of(s.cull),
		.front_counter_clockwise = s.front == gpu::front_face::counter_clockwise,
		.depth_clip_enable = !s.depth_clamp_enable,
		.depth_bias = static_cast<std::int32_t>(s.depth_bias_constant),
		.depth_bias_clamp = s.depth_bias_clamp,
		.depth_bias_slope = s.depth_bias_slope,
		.depth_enable = has_depth && s.depth.test,
		.depth_write = has_depth && s.depth.write,
		.depth_func = compare_of(s.depth.compare),
		.topology_type = topology_type_of(s.topology),
		.rtv_count = pass.rtv_count,
		.dsv_format = pass.dsv_format,
		.sample_count = sample_count_of(s.samples),
		.alpha_to_coverage = s.alpha_to_coverage_enable,
	};

	for (std::uint32_t i = 0; i < pass.rtv_count && i < 8; ++i) {
		desc.rtv_formats[i] = pass.rtv_formats[i];
		directx::render_target_blend blend;
		blend.blend_enable = i < s.blend_enables.size() && s.blend_enables[i] != 0;
		if (i < s.blend_equations.size()) {
			const auto& eq = s.blend_equations[i];
			blend.src_blend = factor_of(eq.src_color);
			blend.dst_blend = factor_of(eq.dst_color);
			blend.blend_op = op_of(eq.color_op);
			blend.src_blend_alpha = factor_of(eq.src_alpha);
			blend.dst_blend_alpha = factor_of(eq.dst_alpha);
			blend.blend_op_alpha = op_of(eq.alpha_op);
		}
		if (i < s.color_write_masks.size()) {
			blend.write_mask = static_cast<std::uint8_t>(s.color_write_masks[i].bits());
		}
		desc.rtv_blends[i] = blend;
	}

	return desc;
}

auto gse::dx12::device::create(const std::optional<shared_view<window::data>> win, const bool enable_validation, gpu::device_settings& cfg) -> gpu::expected<std::unique_ptr<device>> {
	if (enable_validation) {
		const bool gpu_validation = directx::enable_debug_layer(cfg.gpu_based_validation);
		log::println(log::category::dx12, "debug layer enabled, gpu-based validation={}", gpu_validation);
	}
	const bool dred = cfg.dred && directx::enable_dred();
	dred_enabled.store(dred, std::memory_order_relaxed);
	log::println(log::category::dx12, "dred device-removed extended data enabled={} (requested={})", dred, cfg.dred);
	auto factory = directx::create_factory();
	long device_hr = 0;
	long nvidia_hr = 0;
	auto raw_device = directx::create_device(factory.get(), &device_hr, &nvidia_hr);
	if (!raw_device.get()) {
		log::println(log::level::error, log::category::dx12, "D3D12CreateDevice failed (hr=0x{:08x}); no D3D12 adapter, or Agility SDK D3D12Core.dll could not be resolved", static_cast<std::uint32_t>(device_hr));
		return std::unexpected{ gpu::result::error_unknown };
	}
	if (!directx::enhanced_barriers_supported(raw_device.get())) {
		log::println(log::level::error, log::category::dx12, "D3D12 enhanced barriers are required (D3D12_FEATURE_D3D12_OPTIONS12.EnhancedBarriersSupported is false)");
		return std::unexpected{ gpu::result::error_unknown };
	}
	log::println(log::category::dx12, "factory={} device={} nvidia_create_hr=0x{:08x}", static_cast<void*>(factory.get()), static_cast<void*>(raw_device.get()), static_cast<std::uint32_t>(nvidia_hr));
	return std::unique_ptr<device>(new device(win, enable_validation, cfg.video_encode, std::move(factory), std::move(raw_device)));
}

gse::dx12::device::device(const std::optional<shared_view<window::data>> win, const bool enable_validation, const bool video_encode_requested, directx::com_ptr<directx::IDXGIFactory4>&& factory, directx::com_ptr<directx::ID3D12Device>&& d3d_device)
	: m_factory(std::move(factory)), m_device(std::move(d3d_device)) {
	m_validation_enabled = enable_validation;
	log::println(log::category::dx12, "ctor begin");

	if (m_validation_enabled) {
		directx::disable_debug_break(m_device.get());
	}

	m_draw_indexed_signature = directx::create_draw_indexed_command_signature(m_device.get(), sizeof(gpu::draw_indexed_indirect_command));
	m_dispatch_mesh_signature = directx::create_dispatch_mesh_command_signature(m_device.get(), sizeof(gpu::draw_mesh_tasks_indirect_command));
	m_dispatch_signature = directx::create_dispatch_command_signature(m_device.get());
	assert(m_draw_indexed_signature.get() && m_dispatch_mesh_signature.get() && m_dispatch_signature.get(), "CreateCommandSignature failed for an indirect argument layout");

	m_graphics_queue = directx::create_direct_queue(m_device.get());
	m_compute_queue = directx::create_compute_queue(m_device.get());
	constexpr std::string_view graphics_queue_name = "gse.graphics_queue";
	constexpr std::string_view compute_queue_name = "gse.compute_queue";
	directx::set_object_name(m_graphics_queue.get(), graphics_queue_name.data(), graphics_queue_name.size());
	directx::set_object_name(m_compute_queue.get(), compute_queue_name.data(), compute_queue_name.size());
	if (win) {
		m_hwnd = static_cast<win32::HWND>(win->primary.handle.value);
	}
	log::println(log::category::dx12, "queue={} hwnd={}", static_cast<void*>(m_graphics_queue.get()), m_hwnd);

	m_idle_fence = directx::create_fence(m_device.get(), 0);
	m_idle_event = directx::create_wait_event();

	for (std::size_t qi = 0; qi < gpu::queue_type_count; ++qi) {
		const bool compute = qi == static_cast<std::size_t>(gpu::queue_type::compute);
		m_frames[qi].resize(gpu::max_frames_in_flight);
		for (std::size_t fi = 0; fi < m_frames[qi].size(); ++fi) {
			auto& f = m_frames[qi][fi];
			f.allocator = directx::create_command_allocator(m_device.get(), compute);
			f.list = directx::create_command_list(m_device.get(), f.allocator.get(), compute);
			const auto name = std::format("gse.frame_primary {} f{}", compute ? "compute" : "graphics", fi);
			directx::set_object_name(f.list.get(), name.c_str(), name.size());
			register_list(f.list.get());
		}
	}

	init_bindless();

	if (video_encode_requested && (m_video_support.av1.encode || m_video_support.h265.encode)) {
		m_video_encode_queue = directx::create_video_encode_queue(m_device.get());
		if (m_video_encode_queue) {
			constexpr std::string_view video_encode_queue_name = "gse.video_encode_queue";
			directx::set_object_name(m_video_encode_queue.get(), video_encode_queue_name.data(), video_encode_queue_name.size());
		}
		else {
			log::println(log::level::warning, log::category::dx12, "video encode queue creation failed; capture limited to screenshots");
		}
	}

	m_rtv_view_heap = directx::create_rtv_heap(m_device.get(), rtv_view_capacity);
	m_dsv_view_heap = directx::create_dsv_heap(m_device.get(), dsv_view_capacity);
	m_rtv_size = directx::rtv_descriptor_size(m_device.get());
	m_dsv_size = directx::dsv_descriptor_size(m_device.get());

	active_device = this;

	log::println(log::category::dx12, "ctor end");
}

auto gse::dx12::device::init_bindless() -> void {
	m_gpu_upload_supported = directx::gpu_upload_heap_supported(m_device.get());
	const auto mesh_tier = directx::mesh_shader_tier(m_device.get());
	m_mesh_shaders_supported = mesh_tier != 0;
	log::println(log::category::dx12, "gpu_upload_supported={} mesh_shader_tier={} adapter_vendor=0x{:04x}", m_gpu_upload_supported, mesh_tier,directx::adapter_vendor_id(m_factory.get(), m_device.get()));

	m_video_support = directx::query_video_support(m_device.get());
	log_video_support(m_video_support);

	constexpr std::uint32_t texture_capacity = 1024;
	constexpr std::uint32_t image_capacity = 65536;
	constexpr std::uint32_t buffer_capacity = gpu::dx12_buffer_read_view_offset;
	constexpr std::uint32_t sampler_capacity = 512;

	m_cbv_srv_uav_size = directx::cbv_srv_uav_descriptor_size(m_device.get());
	m_sampler_size = directx::sampler_descriptor_size(m_device.get());

	const auto image_size = static_cast<gpu::device_size>(m_cbv_srv_uav_size);
	const auto sampler_size = static_cast<gpu::device_size>(m_sampler_size);

	const gpu::device_size texture_image_offset = 0;
	const gpu::device_size image_range_offset = texture_image_offset + texture_capacity * image_size;
	const gpu::device_size buffer_range_offset = image_range_offset + image_capacity * image_size;
	const auto resource_count = texture_capacity + image_capacity + buffer_capacity * 2;

	const gpu::device_size texture_sampler_offset = 0;
	const gpu::device_size sampler_range_offset = texture_sampler_offset + texture_capacity * sampler_size;
	const auto sampler_count = texture_capacity + sampler_capacity;

	m_resource_heap = directx::create_cbv_srv_uav_heap(m_device.get(), resource_count, true);
	m_sampler_heap = directx::create_sampler_heap(m_device.get(), sampler_count, true);

	m_resource_binding = {
		.address = directx::descriptor_heap_gpu_start(m_resource_heap.get()).ptr,
		.size = resource_count * image_size,
		.reserved_offset = 0,
		.reserved_size = 0,
	};
	m_sampler_binding = {
		.address = directx::descriptor_heap_gpu_start(m_sampler_heap.get()).ptr,
		.size = sampler_count * sampler_size,
		.reserved_offset = 0,
		.reserved_size = 0,
	};

	m_image_pool.base_offset = image_range_offset;
	m_image_pool.stride = image_size;
	m_image_pool.base_index = texture_capacity;
	m_image_pool.reset(image_capacity);

	m_buffer_pool.base_offset = buffer_range_offset;
	m_buffer_pool.stride = image_size;
	m_buffer_pool.base_index = texture_capacity + image_capacity;
	m_buffer_pool.reset(buffer_capacity);

	m_texture_pool.base_offset = texture_image_offset;
	m_texture_pool.stride = image_size;
	m_texture_pool.base_index = 0;
	m_texture_pool.reset(texture_capacity);

	m_sampler_pool.base_offset = sampler_range_offset;
	m_sampler_pool.stride = sampler_size;
	m_sampler_pool.base_index = texture_capacity;
	m_sampler_pool.reset(sampler_capacity);
}

auto gse::dx12::device::write_sampler_at(const gpu::device_size byte_offset, const gpu::sampler_desc& desc) const -> void {
	const directx::sampler_params params = {
		.min_linear = desc.min == gpu::sampler_filter::linear,
		.mag_linear = desc.mag == gpu::sampler_filter::linear,
		.mip_linear = desc.min == gpu::sampler_filter::linear,
		.anisotropy = desc.max_anisotropy > 0.0f,
		.comparison = desc.compare_enable,
		.max_anisotropy = desc.max_anisotropy > 0.0f ? std::min(static_cast<std::uint32_t>(desc.max_anisotropy), 16u) : 1u,
		.comparison_func = static_cast<std::uint32_t>(desc.compare),
		.address_u = static_cast<std::uint32_t>(desc.address_u),
		.address_v = static_cast<std::uint32_t>(desc.address_v),
		.address_w = static_cast<std::uint32_t>(desc.address_w),
		.border = static_cast<std::uint32_t>(desc.border),
		.min_lod = desc.min_lod,
		.max_lod = desc.max_lod,
	};
	const directx::D3D12_CPU_DESCRIPTOR_HANDLE handle = {
		.ptr = directx::descriptor_heap_cpu_start(m_sampler_heap.get()).ptr + static_cast<std::size_t>(byte_offset),
	};
	directx::create_sampler_descriptor(m_device.get(), params, handle);
}

auto gse::dx12::device::find_buffer(const gpu::device_address address) const -> std::pair<directx::ID3D12Resource*, gpu::device_address> {
	auto it = m_buffer_by_address.upper_bound(address);
	if (it == m_buffer_by_address.begin()) {
		return {};
	}
	--it;
	const auto base = it->first;
	const auto& [resource, buffer_size] = it->second;
	if (address >= base && address < base + buffer_size) {
		return { resource, base };
	}
	return {};
}

auto gse::dx12::device::buffer_read_view(const gpu::bindless_slot slot) const -> directx::D3D12_CPU_DESCRIPTOR_HANDLE {
	return {
		.ptr = directx::descriptor_heap_cpu_start(m_resource_heap.get()).ptr + static_cast<std::size_t>(m_buffer_pool.offset(slot) + gpu::dx12_buffer_read_view_offset * m_buffer_pool.stride),
	};
}

auto gse::dx12::device::write_buffer_srv(const directx::D3D12_CPU_DESCRIPTOR_HANDLE target, directx::ID3D12Resource* resource, const gpu::device_size offset, const gpu::device_size size, const buffer_view_format& format) const -> void {
	if (format.byte_address) {
		directx::create_raw_buffer_srv(m_device.get(), resource, static_cast<std::uint32_t>(offset / 4), static_cast<std::uint32_t>((size + 3) / 4), target);
		return;
	}
	assert(format.stride != 0 && offset % format.stride == 0, "write_buffer_srv: offset {} is not a whole number of {}-byte elements", offset, format.stride);
	directx::create_structured_buffer_srv(m_device.get(), resource, static_cast<std::uint32_t>(offset / format.stride), static_cast<std::uint32_t>(size / format.stride), static_cast<std::uint32_t>(format.stride), target);
}

auto gse::dx12::device::graphics_state(directx::ID3D12GraphicsCommandList* list) -> graphics_pass_state& {
	const std::shared_lock _(m_list_states_mutex);
	const auto it = m_list_states.find(list);
	assert(it != m_list_states.end(), "dx12: command list {} was never registered with the device", static_cast<void*>(list));
	return it->second;
}

auto gse::dx12::device::register_list(directx::ID3D12GraphicsCommandList* list) -> void {
	const std::unique_lock _(m_list_states_mutex);
	m_list_states.try_emplace(list);
}

auto gse::dx12::device::resolve_graphics_pso(graphics_pass_state& pass) -> directx::ID3D12PipelineState* {
	if (pass.resolved_pso) {
		return pass.resolved_pso;
	}
	if (!pass.pending) {
		return nullptr;
	}
	const std::lock_guard _(m_mutex);
	return resolve_graphics_pso_locked(pass);
}

auto gse::dx12::device::resolve_graphics_pso_locked(graphics_pass_state& pass) -> directx::ID3D12PipelineState* {
	for (const auto& entry : m_graphics_psos) {
		if (entry.tmpl == pass.pending && entry.rtv_count == pass.rtv_count && entry.dsv_format == pass.dsv_format && entry.rtv_formats == pass.rtv_formats) {
			pass.resolved_pso = entry.pso.get();
			return pass.resolved_pso;
		}
	}
	const auto desc = build_graphics_pipeline_desc(*pass.pending, pass, pass.pending->root_signature);
	long create_hr = 0;
	auto pso = pass.pending->is_mesh
		? directx::create_mesh_pipeline_state(m_device.get(), desc, &create_hr)
		: directx::create_graphics_pipeline_state(m_device.get(), desc);
	if (!pso) {
		log::println(log::level::error, log::category::dx12, "graphics PSO creation FAILED mesh={} rtv_count={} hr=0x{:08x} removed=0x{:08x}", pass.pending->is_mesh, pass.rtv_count, static_cast<std::uint32_t>(create_hr), static_cast<std::uint32_t>(m_device->GetDeviceRemovedReason()));
		directx::drain_debug_messages(m_device.get(), [](void*, const char* message) {
			log::println(log::level::warning, log::category::dx12_validation, "{}", message);
		}, nullptr);
		m_graphics_psos.push_back(graphics_pso_entry{
			.tmpl = pass.pending,
			.rtv_count = pass.rtv_count,
			.rtv_formats = pass.rtv_formats,
			.dsv_format = pass.dsv_format,
			.pso = {},
		});
		return nullptr;
	}
	auto* raw = pso.get();
	m_graphics_psos.push_back(graphics_pso_entry{
		.tmpl = pass.pending,
		.rtv_count = pass.rtv_count,
		.rtv_formats = pass.rtv_formats,
		.dsv_format = pass.dsv_format,
		.pso = std::move(pso),
	});
	pass.resolved_pso = raw;
	return raw;
}

auto gse::dx12::device::prewarm_graphics_pso(const gpu::shader_program_create_info& info, const gfx_template* tmpl) -> void {
	if (info.color_target_count == 0) {
		return;
	}
	graphics_pass_state warm{};
	warm.pending = tmpl;
	warm.rtv_count = info.color_target_count;
	for (std::uint32_t i = 0; i < info.color_target_count && i < warm.rtv_formats.size(); ++i) {
		if (info.color_targets[i] != gpu::color_format::hdr) {
			return;
		}
		warm.rtv_formats[i] = dxgi_format_of(gpu::image_format::r16g16b16a16_sfloat);
	}
	warm.dsv_format = info.depth_target == gpu::depth_format::d32_sfloat
		? dxgi_format_of(gpu::image_format::d32_sfloat)
		: directx::format_unknown;
	resolve_graphics_pso_locked(warm);
}

auto gse::dx12::device::view(const std::size_t descriptor_ptr) const -> view_record {
	const std::lock_guard _(m_mutex);
	const auto it = m_views.find(descriptor_ptr);
	return it == m_views.end() ? view_record{} : it->second;
}

auto gse::dx12::device::handle() const -> gpu::device_handle {
	return std::bit_cast<gpu::device_handle>(m_device.get());
}

auto gse::dx12::device::queue_family(const gpu::queue_type queue_type) const -> std::uint32_t {
	return static_cast<std::uint32_t>(queue_type);
}

auto gse::dx12::device::wait_idle() const -> void {
	constexpr std::uint32_t idle_timeout_ms = 10'000;

	const auto graphics_target = m_idle_fence->GetCompletedValue() + 1;
	record_queue_op(queue_op_kind::signal, gpu::queue_type::graphics, m_idle_fence.get(), graphics_target, 0);
	m_graphics_queue->Signal(m_idle_fence.get(), graphics_target);
	record_queue_op(queue_op_kind::cpu_wait, gpu::queue_type::graphics, m_idle_fence.get(), graphics_target, 0);
	if (!directx::wait_fence_for(m_idle_fence.get(), graphics_target, idle_timeout_ms)) {
		log::println(log::level::error, log::category::dx12, "wait_idle: graphics queue did not reach fence {} within {} ms (completed={} removed=0x{:08x})", graphics_target, idle_timeout_ms, m_idle_fence->GetCompletedValue(), static_cast<std::uint32_t>(m_device->GetDeviceRemovedReason()));
		return;
	}

	const auto compute_target = m_idle_fence->GetCompletedValue() + 1;
	record_queue_op(queue_op_kind::signal, gpu::queue_type::compute, m_idle_fence.get(), compute_target, 0);
	m_compute_queue->Signal(m_idle_fence.get(), compute_target);
	record_queue_op(queue_op_kind::cpu_wait, gpu::queue_type::compute, m_idle_fence.get(), compute_target, 0);
	if (!directx::wait_fence_for(m_idle_fence.get(), compute_target, idle_timeout_ms)) {
		log::println(log::level::error, log::category::dx12, "wait_idle: compute queue did not reach fence {} within {} ms (completed={} removed=0x{:08x})", compute_target, idle_timeout_ms, m_idle_fence->GetCompletedValue(), static_cast<std::uint32_t>(m_device->GetDeviceRemovedReason()));
	}
}

auto gse::dx12::device::timestamp_period() const -> float {
	const auto frequency = directx::timestamp_frequency(m_graphics_queue.get());
	if (frequency == 0) {
		return 1.0f;
	}
	return static_cast<float>(1.0e9 / static_cast<double>(frequency));
}

auto gse::dx12::device::video_support() const -> const directx::video_support& {
	return m_video_support;
}

gse::dx12::device::~device() {
	log::println(log::category::dx12, "bindless high water: buffer {}/{} image {}/{} texture {}/{} sampler {}/{}", m_buffer_pool.high_water, m_buffer_pool.capacity, m_image_pool.high_water, m_image_pool.capacity, m_texture_pool.high_water, m_texture_pool.capacity, m_sampler_pool.high_water, m_sampler_pool.capacity);
}

auto gse::dx12::device::mesh_shaders_supported() const -> bool {
	return m_mesh_shaders_supported;
}

auto gse::dx12::device::calibrated_timestamp(const gpu::queue_type queue) const -> std::optional<gpu::timestamp_calibration> {
	const auto sample = directx::calibrate_clock(command_queue(queue));
	if (!sample.valid) {
		return std::nullopt;
	}
	return gpu::timestamp_calibration{
		.gpu_ticks = sample.gpu_ticks,
		.host_ticks = sample.host_ticks,
		.valid_bits_mask = ~std::uint64_t{ 0 }
	};
}

auto gse::dx12::device::cmd_write_timestamp(const gpu::command_buffer_handle cmd, const gpu::handle<gpu::query_pool> pool_handle, const std::uint32_t index) -> void {
	auto* list = std::bit_cast<directx::ID3D12GraphicsCommandList*>(cmd);
	auto* pool = std::bit_cast<timestamp_query_pool*>(pool_handle);
	if (!list || !pool || !pool->heap || index >= pool->capacity) {
		return;
	}
	directx::end_timestamp_query(list, pool->heap.get(), index);
}

auto gse::dx12::device::cmd_resolve_query_pool(const gpu::command_buffer_handle cmd, const gpu::handle<gpu::query_pool> pool_handle, const std::uint32_t first_query, const std::uint32_t query_count) -> void {
	auto* list = std::bit_cast<directx::ID3D12GraphicsCommandList*>(cmd);
	auto* pool = std::bit_cast<timestamp_query_pool*>(pool_handle);
	if (!list || !pool || !pool->heap || !pool->readback || query_count == 0 || first_query + query_count > pool->capacity) {
		return;
	}
	directx::resolve_timestamp_queries(list, pool->heap.get(), pool->readback.get(), first_query, query_count);
}

auto gse::dx12::device::record_buffer_fill_u32(const gpu::command_buffer_handle cmd, const gpu::handle<gpu::buffer> buf, const gpu::device_size offset, const std::uint32_t value) -> void {
	auto* list = std::bit_cast<directx::ID3D12GraphicsCommandList*>(cmd);
	auto* resource = std::bit_cast<directx::ID3D12Resource*>(buf);
	if (!list || !resource) {
		return;
	}
	directx::write_buffer_immediate(list, directx::gpu_address(resource) + offset, value);
}

auto gse::dx12::device::cmd_reset(const gpu::command_buffer_handle cmd) -> void {
	auto* list = std::bit_cast<directx::ID3D12GraphicsCommandList*>(cmd);
	for (auto& frames : m_frames) {
		for (auto& f : frames) {
			if (f.list.get() == list) {
				f.allocator->Reset();
				list->Reset(f.allocator.get(), nullptr);
				reset_acquired_list(list);
				return;
			}
		}
	}
}

auto gse::dx12::device::cmd_begin(gpu::command_buffer_handle) -> void {}

auto gse::dx12::device::cmd_end(const gpu::command_buffer_handle cmd) -> void {
	close_list(std::bit_cast<directx::ID3D12GraphicsCommandList*>(cmd));
}

auto gse::dx12::device::cmd_pipeline_barrier(const gpu::command_buffer_handle cmd, const gpu::dependency_info& dep) -> void {
	auto* list = std::bit_cast<directx::ID3D12GraphicsCommandList*>(cmd);
	if (!list) {
		return;
	}
	const bool compute_list = directx::is_compute_command_list(list);
	static thread_local std::vector<directx::D3D12_GLOBAL_BARRIER> globals;
	static thread_local std::vector<directx::D3D12_TEXTURE_BARRIER> textures;
	globals.clear();
	textures.clear();

	constexpr auto any_access = static_cast<directx::D3D12_BARRIER_ACCESS>(
		static_cast<int>(directx::access_shader_resource) | static_cast<int>(directx::access_unordered_access) |
		static_cast<int>(directx::access_copy_source) | static_cast<int>(directx::access_copy_dest) |
		static_cast<int>(directx::access_indirect_argument) |
		static_cast<int>(directx::access_raytracing_acceleration_structure_read) |
		static_cast<int>(directx::access_raytracing_acceleration_structure_write)
	);

	const auto add_global = [&](const gpu::pipeline_stage_flags src_stages, const gpu::access_flags src_access, const gpu::pipeline_stage_flags dst_stages, const gpu::access_flags dst_access) {
		constexpr int attachment_access = static_cast<int>(directx::access_render_target) | static_cast<int>(directx::access_depth_stencil_write) | static_cast<int>(directx::access_depth_stencil_read);
		constexpr int attachment_sync = static_cast<int>(directx::sync_render_target) | static_cast<int>(directx::sync_depth_stencil);
		const auto strip_attachment_sync = [](const directx::D3D12_BARRIER_SYNC sync) {
			const int bits = static_cast<int>(sync) & ~attachment_sync;
			return bits == 0 ? directx::sync_all : static_cast<directx::D3D12_BARRIER_SYNC>(bits);
		};
		directx::D3D12_GLOBAL_BARRIER b{
			.SyncBefore = strip_attachment_sync(barrier_sync_of(src_stages, src_access, compute_list)),
			.SyncAfter = strip_attachment_sync(barrier_sync_of(dst_stages, dst_access, compute_list)),
			.AccessBefore = static_cast<directx::D3D12_BARRIER_ACCESS>(static_cast<int>(barrier_access_of(src_access, compute_list)) & ~attachment_access),
			.AccessAfter = static_cast<directx::D3D12_BARRIER_ACCESS>(static_cast<int>(barrier_access_of(dst_access, compute_list)) & ~attachment_access),
		};
		if (b.AccessBefore == directx::access_common) {
			b.SyncBefore = directx::sync_all;
			b.AccessBefore = any_access;
		}
		if (b.AccessAfter == directx::access_common) {
			b.SyncAfter = directx::sync_all;
			b.AccessAfter = any_access;
		}
		for (auto& existing : globals) {
			if (existing.SyncBefore == b.SyncBefore && existing.SyncAfter == b.SyncAfter) {
				existing.AccessBefore = static_cast<directx::D3D12_BARRIER_ACCESS>(static_cast<int>(existing.AccessBefore) | static_cast<int>(b.AccessBefore));
				existing.AccessAfter = static_cast<directx::D3D12_BARRIER_ACCESS>(static_cast<int>(existing.AccessAfter) | static_cast<int>(b.AccessAfter));
				return;
			}
		}
		globals.push_back(b);
	};

	for (const auto& mb : dep.memory_barriers) {
		if (mb.src_access.test(gpu::access_flag::host_write) && mb.src_stages.test(gpu::pipeline_stage_flag::host)) {
			continue;
		}
		add_global(mb.src_stages, mb.src_access, mb.dst_stages, mb.dst_access);
	}
	for (const auto& ib : dep.image_discards) {
		auto* res = std::bit_cast<directx::ID3D12Resource*>(ib.image);
		if (!res) {
			continue;
		}
		assert(!compute_list, "dx12: an image discard on the compute queue is not supported (images rest in DIRECT_QUEUE_COMMON)");
		textures.push_back(directx::texture_discard_barrier(res, directx::sync_all, directx::access_common, rest_layout(res)));
		if (ib.src_access.bits() != 0) {
			add_global(ib.src_stages, ib.src_access, ib.dst_stages, ib.dst_access);
		}
	}
	directx::barrier(list, globals.data(), static_cast<std::uint32_t>(globals.size()), textures.data(), static_cast<std::uint32_t>(textures.size()));
}

auto gse::dx12::device::rest_layout(directx::ID3D12Resource* resource) const -> directx::D3D12_BARRIER_LAYOUT {
	if (directx::allows_simultaneous_access(resource)) {
		return directx::layout_common;
	}
	const std::lock_guard _(m_mutex);
	return m_present_images.contains(resource) ? directx::layout_common : directx::layout_direct_queue_common;
}

auto gse::dx12::device::cmd_release_swapchain_to_present(gpu::command_buffer_handle, gpu::handle<gpu::image>, gpu::pipeline_stage_flags, gpu::access_flags) -> void {}

auto gse::dx12::device::begin_debug_event(const gpu::command_buffer_handle cmd, const std::string_view label) -> void {
	if (auto* list = std::bit_cast<directx::ID3D12GraphicsCommandList*>(cmd)) {
		directx::begin_event(list, label.data(), label.size());
		if (dred_enabled.load(std::memory_order_relaxed)) {
			directx::set_object_name(list, label.data(), label.size());
		}
	}
}

auto gse::dx12::device::end_debug_event(const gpu::command_buffer_handle cmd) -> void {
	if (auto* list = std::bit_cast<directx::ID3D12GraphicsCommandList*>(cmd)) {
		directx::end_event(list);
	}
}

auto gse::dx12::device::cmd_begin_rendering(const gpu::command_buffer_handle cmd, const gpu::rendering_info& info) -> void {
	auto* list = std::bit_cast<directx::ID3D12GraphicsCommandList*>(cmd);
	if (!list) {
		return;
	}
	static thread_local std::vector<directx::D3D12_CPU_DESCRIPTOR_HANDLE> rtvs;
	rtvs.clear();
	rtvs.reserve(info.color_attachments.size());

	static thread_local std::vector<directx::D3D12_TEXTURE_BARRIER> attachment_barriers;
	attachment_barriers.clear();

	graphics_pass_state pass;
	pass.rtv_count = static_cast<std::uint32_t>(info.color_attachments.size());
	for (std::size_t i = 0; i < info.color_attachments.size(); ++i) {
		const auto& att = info.color_attachments[i];
		const auto ptr = std::bit_cast<std::size_t>(att.image_view);
		const directx::D3D12_CPU_DESCRIPTOR_HANDLE rtv = { .ptr = ptr };
		rtvs.push_back(rtv);
		const auto record = view(ptr);
		if (i < 8) {
			pass.rtv_formats[i] = record.format;
			pass.rtv_views[i] = record;
		}
		if (record.resource) {
			attachment_barriers.push_back(directx::texture_layout_barrier(record.resource, directx::sync_all, directx::access_common, record.rest_layout, directx::sync_render_target, directx::access_render_target, directx::layout_render_target));
		}
	}

	directx::D3D12_CPU_DESCRIPTOR_HANDLE dsv = {};
	const directx::D3D12_CPU_DESCRIPTOR_HANDLE* dsv_ptr = nullptr;
	if (info.depth_attachment) {
		const auto ptr = std::bit_cast<std::size_t>(info.depth_attachment->image_view);
		dsv = { .ptr = ptr };
		dsv_ptr = &dsv;
		const auto record = view(ptr);
		pass.dsv_format = record.format;
		pass.dsv_view = record;
		if (record.resource) {
			attachment_barriers.push_back(directx::texture_layout_barrier(record.resource, directx::sync_all, directx::access_common, record.rest_layout, directx::sync_depth_stencil, directx::access_depth_stencil_write, directx::layout_depth_stencil_write));
		}
	}

	directx::barrier(list, nullptr, 0, attachment_barriers.data(), static_cast<std::uint32_t>(attachment_barriers.size()));

	for (std::size_t i = 0; i < info.color_attachments.size(); ++i) {
		const auto& att = info.color_attachments[i];
		if (att.load == gpu::load_op::clear) {
			const std::array<float, 4> color = { att.color_clear_value.r, att.color_clear_value.g, att.color_clear_value.b, att.color_clear_value.a };
			list->ClearRenderTargetView(rtvs[i], color.data(), 0, nullptr);
		}
	}
	if (info.depth_attachment && info.depth_attachment->load == gpu::load_op::clear) {
		list->ClearDepthStencilView(dsv, directx::clear_flag_depth, info.depth_attachment->depth_clear_value.depth, 0, 0, nullptr);
	}

	list->OMSetRenderTargets(static_cast<std::uint32_t>(rtvs.size()), rtvs.empty() ? nullptr : rtvs.data(), false, dsv_ptr);

	auto& state = graphics_state(list);
	state.rtv_count = pass.rtv_count;
	state.rtv_formats = pass.rtv_formats;
	state.rtv_views = pass.rtv_views;
	state.dsv_view = pass.dsv_view;
	state.dsv_format = pass.dsv_format;
	state.resolved_pso = nullptr;
}

auto gse::dx12::device::cmd_end_rendering(const gpu::command_buffer_handle cmd) -> void {
	auto* list = std::bit_cast<directx::ID3D12GraphicsCommandList*>(cmd);
	if (!list) {
		return;
	}
	static thread_local std::vector<directx::D3D12_TEXTURE_BARRIER> attachment_barriers;
	attachment_barriers.clear();

	auto& state = graphics_state(list);
	for (std::uint32_t i = 0; i < state.rtv_count && i < state.rtv_views.size(); ++i) {
		const auto& record = state.rtv_views[i];
		if (record.resource) {
			attachment_barriers.push_back(directx::texture_layout_barrier(record.resource, directx::sync_render_target, directx::access_render_target, directx::layout_render_target, directx::sync_all, directx::access_common, record.rest_layout));
		}
	}
	if (state.dsv_view.resource) {
		attachment_barriers.push_back(directx::texture_layout_barrier(state.dsv_view.resource, directx::sync_depth_stencil, directx::access_depth_stencil_write, directx::layout_depth_stencil_write, directx::sync_all, directx::access_common, state.dsv_view.rest_layout));
	}
	directx::barrier(list, nullptr, 0, attachment_barriers.data(), static_cast<std::uint32_t>(attachment_barriers.size()));

	state.rtv_views = {};
	state.dsv_view = {};
}

auto gse::dx12::device::cmd_bind_graphics_shaders(const gpu::command_buffer_handle cmd, const gpu::handle<gpu::shader_object> shader) -> void {
	auto* list = std::bit_cast<directx::ID3D12GraphicsCommandList*>(cmd);
	if (!list) {
		return;
	}
	auto* tmpl = std::bit_cast<gfx_template*>(shader);
	auto& state = graphics_state(list);
	state.pending = tmpl;
	state.push_size = tmpl ? tmpl->push_size : 0;
	state.bindings_in_cbv = tmpl && tmpl->bindings_in_cbv;
	state.resolved_pso = nullptr;
	if (tmpl && tmpl->root_signature) {
		directx::ID3D12DescriptorHeap* heaps[]{ m_resource_heap.get(), m_sampler_heap.get() };
		list->SetDescriptorHeaps(2, heaps);
		list->SetGraphicsRootSignature(tmpl->root_signature);
	}
}

auto gse::dx12::device::drain_validation_messages() const -> void {
	if (!m_validation_enabled) {
		return;
	}
	directx::drain_debug_messages(m_device.get(), [](void*, const char* message) {
		log::println(log::level::warning, log::category::dx12_validation, "{}", message);
	}, nullptr);
}

auto gse::dx12::device::dump_dred_once() -> void {
	if (m_dred_dumped.exchange(true)) {
		return;
	}
	if (!dred_enabled.load(std::memory_order_relaxed)) {
		log::println(log::level::error, log::category::dx12, "no breadcrumbs: dred is disabled; set the dred device setting and reproduce to name the failing pass and the faulting allocation");
	}
	else {
		directx::dump_dred(
			m_device.get(),
			[](void*, const char* message) {
				log::println(log::level::error, log::category::dx12, "{}", message);
			},
			[](void*, const unsigned int index, const unsigned int completed, const directx::D3D12_AUTO_BREADCRUMB_OP op) {
				const auto tag = index < completed ? "done" : (index == completed ? ">> HUNG" : "pending");
				log::println(log::level::error, log::category::dx12, "    op[{}] {} {}", index, tag, enum_to_string(op));
			},
			nullptr
		);
	}
	dump_queue_ops();
}

auto gse::dx12::device::record_queue_op(const queue_op_kind kind, const gpu::queue_type queue, const void* fence, const std::uint64_t value, const std::uint32_t list_count) const -> void {
	const std::lock_guard _(m_queue_op_mutex);
	m_queue_op_ring[m_queue_op_seq % queue_op_ring_size] = {
		.seq = m_queue_op_seq,
		.kind = kind,
		.queue = queue,
		.fence = fence,
		.value = value,
		.list_count = list_count,
	};
	++m_queue_op_seq;
}

auto gse::dx12::device::register_sync_point(const sync_point* sp) -> void {
	const std::lock_guard _(m_queue_op_mutex);
	m_sync_point_registry.push_back(sp);
}

auto gse::dx12::device::dump_queue_ops() -> void {
	const std::lock_guard _(m_queue_op_mutex);
	const auto count = std::min<std::uint64_t>(m_queue_op_seq, queue_op_ring_size);
	log::println(log::level::error, log::category::dx12, "queue-op ring: {} ops total, dumping last {} (newest last)", m_queue_op_seq, count);
	for (std::uint64_t s = m_queue_op_seq - count; s < m_queue_op_seq; ++s) {
		const auto& op = m_queue_op_ring[s % queue_op_ring_size];
		log::println(log::level::error, log::category::dx12, "  [{}] {} {} fence={} value={} lists={}", op.seq, enum_to_string(op.queue), enum_to_string(op.kind), op.fence, op.value, op.list_count);
	}
	log::println(log::level::error, log::category::dx12, "sync points: {}", m_sync_point_registry.size());
	for (std::size_t i = 0; i < m_sync_point_registry.size(); ++i) {
		const auto* sp = m_sync_point_registry[i];
		if (!sp || !sp->fence) {
			continue;
		}
		const auto completed = sp->fence->GetCompletedValue();
		log::println(log::level::error, log::category::dx12, "  sync[{}] {} fence={} cpu_value={} completed={}{}", i, sp->is_timeline ? "timeline" : "binary", static_cast<const void*>(sp->fence.get()), sp->value, completed, completed < sp->value ? "  << LAGGING" : "");
	}
	if (m_idle_fence) {
		log::println(log::level::error, log::category::dx12, "  idle fence={} completed={}", static_cast<const void*>(m_idle_fence.get()), m_idle_fence->GetCompletedValue());
	}
}

auto gse::dx12::device::note_compute_push_size(const gpu::command_buffer_handle cmd, const gpu::handle<gpu::shader_object> shader) -> void {
	auto* list = std::bit_cast<directx::ID3D12GraphicsCommandList*>(cmd);
	if (!list) {
		return;
	}
	auto* pso = std::bit_cast<directx::ID3D12PipelineState*>(shader);
	compute_pso_layout layout;
	{
		const std::lock_guard _(m_mutex);
		if (const auto it = m_compute_layouts.find(pso); it != m_compute_layouts.end()) {
			layout = it->second;
		}
	}
	auto& state = graphics_state(list);
	state.push_size = layout.push_size;
	state.bindings_in_cbv = layout.bindings_in_cbv;
	state.compute_pso_bound = true;
	if (layout.root_signature) {
		directx::ID3D12DescriptorHeap* heaps[]{ m_resource_heap.get(), m_sampler_heap.get() };
		list->SetDescriptorHeaps(2, heaps);
		list->SetComputeRootSignature(layout.root_signature);
	}
}

auto gse::dx12::device::compute_pso_bound(const gpu::command_buffer_handle cmd) -> bool {
	auto* list = std::bit_cast<directx::ID3D12GraphicsCommandList*>(cmd);
	if (!list) {
		return false;
	}
	return graphics_state(list).compute_pso_bound;
}

auto gse::dx12::device::graphics_pso_bound(const gpu::command_buffer_handle cmd) -> bool {
	auto* list = std::bit_cast<directx::ID3D12GraphicsCommandList*>(cmd);
	if (!list) {
		return false;
	}
	return graphics_state(list).pending != nullptr;
}

auto gse::dx12::device::list_push_size(const gpu::command_buffer_handle cmd) -> std::uint32_t {
	auto* list = std::bit_cast<directx::ID3D12GraphicsCommandList*>(cmd);
	if (!list) {
		return 0;
	}
	return graphics_state(list).push_size;
}

auto gse::dx12::device::push_spilled_bindings(const gpu::command_buffer_handle cmd, const std::uint32_t offset, const std::span<const std::byte> data) -> bool {
	constexpr std::uint64_t cbv_alignment = 256;
	constexpr std::uint64_t arena_chunk_bytes = 64 * 1024;

	auto* list = std::bit_cast<directx::ID3D12GraphicsCommandList*>(cmd);
	auto& state = graphics_state(list);
	if (!state.bindings_in_cbv) {
		return false;
	}

	if (state.binding_shadow.size() < offset + data.size()) {
		state.binding_shadow.resize(offset + data.size());
	}
	std::memcpy(state.binding_shadow.data() + offset, data.data(), data.size());

	auto& arena = state.binding_arena;
	const auto block_bytes = (state.binding_shadow.size() + cbv_alignment - 1) / cbv_alignment * cbv_alignment;
	if (arena.cursor + block_bytes > arena.capacity) {
		const auto chunk_bytes = std::max(arena_chunk_bytes, block_bytes);
		auto chunk = directx::create_upload_buffer(m_device.get(), chunk_bytes);
		arena.mapped = static_cast<std::byte*>(directx::map_buffer(chunk.get()));
		arena.base_address = directx::gpu_address(chunk.get());
		arena.cursor = 0;
		arena.capacity = chunk_bytes;
		arena.chunks.push_back(std::move(chunk));
	}

	std::memcpy(arena.mapped + arena.cursor, state.binding_shadow.data(), state.binding_shadow.size());
	const auto address = arena.base_address + arena.cursor;
	arena.cursor += block_bytes;

	if (state.compute_pso_bound) {
		list->SetComputeRootConstantBufferView(directx::bindless_binding_root_parameter, address);
	}
	if (!directx::is_compute_command_list(list) && state.pending) {
		list->SetGraphicsRootConstantBufferView(directx::bindless_binding_root_parameter, address);
	}
	return true;
}

auto gse::dx12::device::cmd_set_viewport(const gpu::command_buffer_handle cmd, const gpu::viewport& viewport) -> void {
	if (auto* list = std::bit_cast<directx::ID3D12GraphicsCommandList*>(cmd)) {
		directx::set_viewport(list, viewport.x, viewport.y + viewport.height, viewport.width, -viewport.height, viewport.min_depth, viewport.max_depth);
	}
}

auto gse::dx12::device::cmd_set_scissor(const gpu::command_buffer_handle cmd, const rect_t<vec2i>& scissor) -> void {
	auto* list = std::bit_cast<directx::ID3D12GraphicsCommandList*>(cmd);
	if (!list) {
		return;
	}
	const auto min = scissor.min();
	const auto size = scissor.size();
	directx::set_scissor(list, min.x(), min.y(), min.x() + size.x(), min.y() + size.y());
}

auto gse::dx12::device::cmd_bind_index_buffer(const gpu::command_buffer_handle cmd, const gpu::handle<gpu::buffer> buffer, const gpu::device_size offset, const gpu::device_size size, const gpu::index_type type) -> void {
	auto* list = std::bit_cast<directx::ID3D12GraphicsCommandList*>(cmd);
	auto* resource = std::bit_cast<directx::ID3D12Resource*>(buffer);
	if (!list || !resource) {
		return;
	}
	const auto base = directx::gpu_address(resource);
	const auto width = size == gpu::whole_size ? directx::resource_byte_width(resource) - offset : size;
	directx::set_index_buffer(list, base + offset, static_cast<std::uint32_t>(width), type == gpu::index_type::uint32);
}

auto gse::dx12::device::cmd_draw(const gpu::command_buffer_handle cmd, const std::uint32_t vertex_count, const std::uint32_t instance_count, const std::uint32_t first_vertex, const std::uint32_t first_instance) -> void {
	auto* list = std::bit_cast<directx::ID3D12GraphicsCommandList*>(cmd);
	if (!list) {
		return;
	}
	auto& state = graphics_state(list);
	auto* pso = resolve_graphics_pso(state);
	if (!pso) {
		return;
	}
	list->SetPipelineState(pso);
	list->IASetPrimitiveTopology(primitive_topology_of(state.pending->state.topology));
	list->DrawInstanced(vertex_count, instance_count, first_vertex, first_instance);
}

auto gse::dx12::device::cmd_draw_indexed(const gpu::command_buffer_handle cmd, const std::uint32_t index_count, const std::uint32_t instance_count, const std::uint32_t first_index, const std::int32_t vertex_offset, const std::uint32_t first_instance) -> void {
	auto* list = std::bit_cast<directx::ID3D12GraphicsCommandList*>(cmd);
	if (!list) {
		return;
	}
	auto& state = graphics_state(list);
	auto* pso = resolve_graphics_pso(state);
	if (!pso) {
		return;
	}
	list->SetPipelineState(pso);
	list->IASetPrimitiveTopology(primitive_topology_of(state.pending->state.topology));
	list->DrawIndexedInstanced(index_count, instance_count, first_index, vertex_offset, first_instance);
}

auto gse::dx12::device::cmd_draw_indexed_indirect(const gpu::command_buffer_handle cmd, const gpu::handle<gpu::buffer> buffer, const gpu::device_size offset, const std::uint32_t draw_count, const std::uint32_t stride) -> void {
	auto* list = std::bit_cast<directx::ID3D12GraphicsCommandList*>(cmd);
	auto* resource = std::bit_cast<directx::ID3D12Resource*>(buffer);
	if (!list || !resource) {
		return;
	}
	auto& state = graphics_state(list);
	auto* pso = resolve_graphics_pso(state);
	if (!pso) {
		return;
	}
	list->SetPipelineState(pso);
	assert(stride == sizeof(gpu::draw_indexed_indirect_command), "draw_indexed_indirect stride {} does not match the command signature built at init", stride);
	list->IASetPrimitiveTopology(primitive_topology_of(state.pending->state.topology));
	directx::execute_indirect(list, m_draw_indexed_signature.get(), draw_count, resource, offset);
}

auto gse::dx12::device::cmd_draw_mesh_tasks(const gpu::command_buffer_handle cmd, const std::uint32_t group_count_x, const std::uint32_t group_count_y, const std::uint32_t group_count_z) -> void {
	auto* list = std::bit_cast<directx::ID3D12GraphicsCommandList*>(cmd);
	if (!list) {
		return;
	}
	auto& state = graphics_state(list);
	auto* pso = resolve_graphics_pso(state);
	if (!pso) {
		return;
	}
	list->SetPipelineState(pso);
	directx::dispatch_mesh(list, group_count_x, group_count_y, group_count_z);
}

auto gse::dx12::device::cmd_draw_mesh_tasks_indirect(const gpu::command_buffer_handle cmd, const gpu::handle<gpu::buffer> buffer, const gpu::device_size offset, const std::uint32_t draw_count, const std::uint32_t stride) -> void {
	auto* list = std::bit_cast<directx::ID3D12GraphicsCommandList*>(cmd);
	auto* resource = std::bit_cast<directx::ID3D12Resource*>(buffer);
	if (!list || !resource) {
		return;
	}
	auto& state = graphics_state(list);
	auto* pso = resolve_graphics_pso(state);
	if (!pso) {
		return;
	}
	assert(stride == sizeof(gpu::draw_mesh_tasks_indirect_command), "draw_mesh_tasks_indirect stride {} does not match the command signature built at init", stride);
	list->SetPipelineState(pso);
	directx::execute_indirect(list, m_dispatch_mesh_signature.get(), draw_count, resource, offset);
}

auto gse::dx12::device::cmd_dispatch_indirect(const gpu::command_buffer_handle cmd, const gpu::handle<gpu::buffer> buffer, const gpu::device_size offset) -> void {
	auto* list = std::bit_cast<directx::ID3D12GraphicsCommandList*>(cmd);
	auto* resource = std::bit_cast<directx::ID3D12Resource*>(buffer);
	if (!list || !resource) {
		return;
	}
	if (!compute_pso_bound(cmd)) {
		return;
	}
	gpu::device_size size = 0;
	bool live = false;
	{
		const std::lock_guard _(m_mutex);
		if (const auto it = m_live_buffers.find(buffer.value); it != m_live_buffers.end()) {
			live = true;
			size = it->second.size;
		}
	}
	assert(live, "dispatch_indirect buffer {} is not a live buffer", buffer.value);
	assert(offset % 4 == 0, "dispatch_indirect offset {} is not 4-byte aligned", offset);
	assert(offset + 3 * sizeof(std::uint32_t) <= size, "dispatch_indirect offset {} reads past the end of a {}-byte buffer", offset, size);
	directx::execute_indirect(list, m_dispatch_signature.get(), 1, resource, offset);
}

auto gse::dx12::device::frame_command_buffer(const gpu::queue_type queue_type, const std::uint32_t frame_index) const -> gpu::command_buffer_handle {
	const auto& frames = m_frames[static_cast<std::size_t>(queue_type)];
	if (frames.empty()) {
		return {};
	}
	return std::bit_cast<gpu::command_buffer_handle>(frames[frame_index % frames.size()].list.get());
}

auto gse::dx12::device::graphics_queue() const -> directx::ID3D12CommandQueue* {
	return m_graphics_queue.get();
}

auto gse::dx12::device::command_queue(const gpu::queue_type queue_type) const -> directx::ID3D12CommandQueue* {
	return queue_type == gpu::queue_type::compute ? m_compute_queue.get() : m_graphics_queue.get();
}

auto gse::dx12::device::video_encode_queue() const -> directx::ID3D12CommandQueue* {
	return m_video_encode_queue.get();
}

auto gse::dx12::device::validation_enabled() const -> bool {
	return m_validation_enabled;
}

auto gse::dx12::device::idle_event() const -> void* {
	return m_idle_event;
}

auto gse::dx12::device::factory() const -> directx::IDXGIFactory4* {
	return m_factory.get();
}

auto gse::dx12::device::hwnd() const -> void* {
	return m_hwnd;
}

auto gse::dx12::device::register_view(const std::size_t descriptor_ptr, const view_record& record) -> void {
	const std::lock_guard _(m_mutex);
	m_views[descriptor_ptr] = record;
	if (record.rest_layout == directx::layout_common && record.resource) {
		m_present_images.insert(record.resource);
	}
}

auto gse::dx12::device::forget_present_image(directx::ID3D12Resource* resource) -> void {
	const std::lock_guard _(m_mutex);
	m_present_images.erase(resource);
}

auto gse::dx12::device::is_present_image(directx::ID3D12Resource* resource) const -> bool {
	const std::lock_guard _(m_mutex);
	return m_present_images.contains(resource);
}

auto gse::dx12::device::create_image_unbound(const gpu::image_create_info& info) const -> std::pair<gpu::handle<gpu::image>, gpu::memory_requirements> {
	const std::lock_guard _(m_mutex);
	const bool is_3d = info.extent.z() > 1;
	const auto dimension = is_3d ? directx::dimension_texture_3d : directx::dimension_texture_2d;
	const std::uint32_t depth_or_layers = is_3d ? info.extent.z() : info.array_layers;

	int flag_bits = static_cast<int>(directx::resource_flag_none);
	if (info.usage.test(gpu::image_flag::color_attachment)) {
		flag_bits |= static_cast<int>(directx::resource_flag_allow_render_target);
	}
	if (info.usage.test(gpu::image_flag::depth_attachment)) {
		flag_bits |= static_cast<int>(directx::resource_flag_allow_depth_stencil);
	}
	if (info.usage.test(gpu::image_flag::storage)) {
		flag_bits |= static_cast<int>(directx::resource_flag_allow_unordered_access);
	}
	const auto flags = static_cast<directx::D3D12_RESOURCE_FLAGS>(flag_bits);

	auto resource = directx::create_committed_texture(m_device.get(), dimension, resource_format_of(info.format), info.extent.x(), info.extent.y(), depth_or_layers, info.mip_levels, flags);
	if (!resource) {
		return {};
	}
	auto* raw = resource.get();
	m_owned_images.emplace(raw, std::move(resource));

	const auto allocation = directx::allocation_info(m_device.get(), raw);
	return {
		std::bit_cast<gpu::handle<gpu::image>>(raw),
		gpu::memory_requirements{
			.size = allocation.size,
			.alignment = allocation.alignment,
			.memory_type_bits = 1,
		},
	};
}

auto gse::dx12::device::create_buffer_unbound(const gpu::buffer_desc& info) const -> std::pair<gpu::handle<gpu::buffer>, gpu::memory_requirements> {
	const std::lock_guard _(m_mutex);
	auto resource = m_gpu_upload_supported
		? directx::create_gpu_upload_buffer(m_device.get(), info.size)
		: directx::create_upload_buffer(m_device.get(), info.size);
	if (!resource) {
		return {};
	}
	const auto address = directx::gpu_address(resource.get());
	auto* raw = resource.get();
	m_buffer_by_address.emplace(address, std::pair{ raw, info.size });
	m_owned_buffers.emplace(raw, std::move(resource));
	const auto allocation = directx::allocation_info(m_device.get(), raw);
	return {
		std::bit_cast<gpu::handle<gpu::buffer>>(raw),
		gpu::memory_requirements{
			.size = allocation.size,
			.alignment = allocation.alignment,
			.memory_type_bits = 1,
		},
	};
}

auto gse::dx12::device::bind_image_memory(gpu::handle<gpu::image>, gpu::device_memory, gpu::device_size) const -> void {}

auto gse::dx12::device::bind_buffer_memory(gpu::handle<gpu::buffer>, gpu::device_memory, gpu::device_size) const -> void {}

auto gse::dx12::device::create_image_view(const gpu::handle<gpu::image> img, const gpu::image_view_create_info& info) const -> gpu::handle<gpu::image_view> {
	auto* resource = std::bit_cast<directx::ID3D12Resource*>(img);
	if (!resource) {
		return {};
	}
	const std::lock_guard _(m_mutex);
	const auto format = dxgi_format_of(info.format);
	const auto rest = directx::allows_simultaneous_access(resource) ? directx::layout_common : directx::layout_direct_queue_common;
	if (info.aspects.test(gpu::image_aspect_flag::depth)) {
		assert(directx::allows_depth_stencil(resource), "dx12: depth view requested on an image created without depth_attachment usage");
		const auto handle = next_dsv_view_handle();
		directx::create_depth_stencil_view(m_device.get(), resource, format, handle);
		m_views[handle.ptr] = { .format = format, .resource = resource, .rest_layout = rest };
		return std::bit_cast<gpu::handle<gpu::image_view>>(handle.ptr);
	}
	if (!directx::allows_render_target(resource)) {
		return {};
	}
	const auto handle = next_rtv_view_handle();
	directx::create_render_target_view(m_device.get(), resource, handle);
	m_views[handle.ptr] = { .format = format, .resource = resource, .rest_layout = rest };
	return std::bit_cast<gpu::handle<gpu::image_view>>(handle.ptr);
}

auto gse::dx12::device::next_rtv_view_handle() const -> directx::D3D12_CPU_DESCRIPTOR_HANDLE {
	const auto start = directx::descriptor_heap_cpu_start(m_rtv_view_heap.get());
	if (!m_rtv_view_free.empty()) {
		const auto index = m_rtv_view_free.back();
		m_rtv_view_free.pop_back();
		return directx::offset_cpu_handle(start, index, m_rtv_size);
	}
	assert(m_rtv_view_next < rtv_view_capacity, "dx12: RTV view heap exhausted ({} of {} used)", m_rtv_view_next, rtv_view_capacity);
	return directx::offset_cpu_handle(start, m_rtv_view_next++, m_rtv_size);
}

auto gse::dx12::device::next_dsv_view_handle() const -> directx::D3D12_CPU_DESCRIPTOR_HANDLE {
	const auto start = directx::descriptor_heap_cpu_start(m_dsv_view_heap.get());
	if (!m_dsv_view_free.empty()) {
		const auto index = m_dsv_view_free.back();
		m_dsv_view_free.pop_back();
		return directx::offset_cpu_handle(start, index, m_dsv_size);
	}
	assert(m_dsv_view_next < dsv_view_capacity, "dx12: DSV view heap exhausted ({} of {} used)", m_dsv_view_next, dsv_view_capacity);
	return directx::offset_cpu_handle(start, m_dsv_view_next++, m_dsv_size);
}

auto gse::dx12::device::forget_views_of(directx::ID3D12Resource* resource) const -> void {
	const auto rtv_start = directx::descriptor_heap_cpu_start(m_rtv_view_heap.get()).ptr;
	const auto dsv_start = directx::descriptor_heap_cpu_start(m_dsv_view_heap.get()).ptr;
	const auto rtv_end = rtv_start + static_cast<std::size_t>(rtv_view_capacity) * m_rtv_size;
	const auto dsv_end = dsv_start + static_cast<std::size_t>(dsv_view_capacity) * m_dsv_size;
	std::erase_if(m_views, [&](const auto& entry) {
		const auto& [ptr, record] = entry;
		if (record.resource != resource) {
			return false;
		}
		if (ptr >= rtv_start && ptr < rtv_end) {
			m_rtv_view_free.push_back(static_cast<std::uint32_t>((ptr - rtv_start) / m_rtv_size));
		}
		else if (ptr >= dsv_start && ptr < dsv_end) {
			m_dsv_view_free.push_back(static_cast<std::uint32_t>((ptr - dsv_start) / m_dsv_size));
		}
		return true;
	});
}

auto gse::dx12::device::create_shared_surface(const gpu::shared_surface_desc& desc) const -> std::expected<gpu::shared_surface, std::string> {
	int flag_bits = static_cast<int>(directx::resource_flag_none);
	if (desc.usage.test(gpu::image_flag::color_attachment)) {
		flag_bits |= static_cast<int>(directx::resource_flag_allow_render_target);
	}
	if (desc.usage.test(gpu::image_flag::storage)) {
		flag_bits |= static_cast<int>(directx::resource_flag_allow_unordered_access);
	}

	auto resource = directx::create_shared_texture(m_device.get(), resource_format_of(desc.format), desc.extent.x(), desc.extent.y(), static_cast<directx::D3D12_RESOURCE_FLAGS>(flag_bits));
	if (!resource) {
		return std::unexpected(std::format("shared surface {} creation failed (removed=0x{:08x})", desc.extent, static_cast<std::uint32_t>(m_device->GetDeviceRemovedReason())));
	}
	auto* raw = resource.get();

	void* shared = directx::share_object(m_device.get(), raw);
	if (!shared) {
		return std::unexpected(std::string("CreateSharedHandle failed for shared surface"));
	}

	constexpr std::string_view surface_name = "gse.shared_surface";
	directx::set_resource_name(raw, surface_name.data(), surface_name.size());
	const auto byte_size = directx::texture_byte_size(m_device.get(), raw);
	{
		const std::lock_guard _(m_mutex);
		m_owned_images.emplace(raw, std::move(resource));
	}

	const gpu::image_view_create_info view_info{
		.format = desc.format,
		.view_type = gpu::image_view_type::e2d,
		.aspects = gpu::image_aspect_flags(gpu::image_aspect_flag::color),
		.level_count = 1,
		.layer_count = 1,
	};
	const auto image_handle = std::bit_cast<gpu::handle<gpu::image>>(raw);

	return gpu::shared_surface{
		.image = image_handle,
		.view = create_image_view(image_handle, view_info),
		.memory = {},
		.extent = desc.extent,
		.format = desc.format,
		.size = byte_size,
		.handle = shared,
	};
}

auto gse::dx12::device::import_shared_surface(const gpu::shared_surface_desc& desc, void* handle) const -> std::expected<gpu::shared_surface, std::string> {
	auto resource = directx::open_shared_texture(m_device.get(), handle);
	if (!resource) {
		return std::unexpected(std::string("OpenSharedHandle failed for shared surface"));
	}
	auto* raw = resource.get();

	constexpr std::string_view surface_name = "gse.imported_surface";
	directx::set_resource_name(raw, surface_name.data(), surface_name.size());
	const auto byte_size = directx::texture_byte_size(m_device.get(), raw);
	{
		const std::lock_guard _(m_mutex);
		m_owned_images.emplace(raw, std::move(resource));
	}

	const gpu::image_view_create_info view_info{
		.format = desc.format,
		.view_type = gpu::image_view_type::e2d,
		.aspects = gpu::image_aspect_flags(gpu::image_aspect_flag::color),
		.level_count = 1,
		.layer_count = 1,
	};
	const auto image_handle = std::bit_cast<gpu::handle<gpu::image>>(raw);

	return gpu::shared_surface{
		.image = image_handle,
		.view = create_image_view(image_handle, view_info),
		.memory = {},
		.extent = desc.extent,
		.format = desc.format,
		.size = byte_size,
		.handle = nullptr,
	};
}

auto gse::dx12::device::destroy_shared_surface(const gpu::shared_surface& surface) const -> void {
	auto* resource = std::bit_cast<directx::ID3D12Resource*>(surface.image);
	{
		const std::lock_guard _(m_mutex);
		m_owned_images.erase(resource);
		forget_views_of(resource);
	}
	if (surface.handle) {
		win32::CloseHandle(surface.handle);
	}
}

auto gse::dx12::device::readback_layout(const gpu::image_format format, const vec2u extent) const -> gpu::image_readback_layout {
	const auto footprint = directx::subresource_footprint(m_device.get(), resource_format_of(format), extent.x(), extent.y());
	return {
		.row_pitch = footprint.row_pitch,
		.size = footprint.total_bytes,
	};
}

auto gse::dx12::device::allocate_aliased_memory(gpu::device_size, std::uint32_t) const -> gpu::device_memory {
	const std::lock_guard _(m_mutex);
	return gpu::device_memory{ .value = ++m_aliased_counter };
}

auto gse::dx12::device::free_aliased_memory(gpu::device_memory) const -> void {}

auto gse::dx12::device::find_memory_type_index(std::uint32_t, gpu::memory_property_flags) const -> std::uint32_t {
	return 0;
}

auto gse::dx12::device::host_upload_image_layers(const gpu::handle<gpu::image> img, const std::span<const void* const> layer_pointers, vec2u) const -> void {
	const std::lock_guard _(m_mutex);
	auto* resource = std::bit_cast<directx::ID3D12Resource*>(img);
	if (!resource || layer_pointers.empty()) {
		return;
	}
	directx::upload_texture(m_device.get(), m_graphics_queue.get(), m_idle_fence.get(), m_idle_event, resource, layer_pointers.data(), static_cast<std::uint32_t>(layer_pointers.size()));
}

auto gse::dx12::device::raw_device() const -> directx::ID3D12Device* {
	return m_device.get();
}

auto gse::dx12::device::fill_source_buffer() const -> directx::ID3D12Resource* {
	const std::lock_guard _(m_mutex);
	if (!m_fill_source) {
		constexpr std::uint64_t fill_source_size = 4ull * 1024 * 1024;
		m_fill_source = directx::create_default_buffer(m_device.get(), fill_source_size);
	}
	return m_fill_source.get();
}

auto gse::dx12::device::reset_acquired_list(directx::ID3D12GraphicsCommandList* list) -> void {
	auto& state = graphics_state(list);
	auto arena = std::move(state.binding_arena);
	auto shadow = std::move(state.binding_shadow);
	if (arena.chunks.size() > 1) {
		arena.chunks.erase(arena.chunks.begin(), arena.chunks.end() - 1);
	}
	arena.cursor = 0;
	shadow.clear();
	state = graphics_pass_state{
		.binding_shadow = std::move(shadow),
		.binding_arena = std::move(arena),
	};
	const std::lock_guard _(m_unclosed_mutex);
	m_unclosed_lists.erase(list);
}

auto gse::dx12::device::close_list(directx::ID3D12GraphicsCommandList* list) -> void {
	if (!list) {
		return;
	}
	long hr = 0;
	if (directx::close_command_list(list, hr)) {
		return;
	}
	log::println(
		log::level::error,
		log::category::dx12,
		"Close() FAILED on list {} hr=0x{:08x} removed=0x{:08x}; it recorded an invalid command and will not be "
		"submitted. Enable Graphics.validation_layers_enabled to have the debug layer name the offending command",
		static_cast<void*>(list),
		static_cast<std::uint32_t>(hr),
		static_cast<std::uint32_t>(m_device->GetDeviceRemovedReason())
	);
	drain_validation_messages();
	const std::lock_guard _(m_unclosed_mutex);
	m_unclosed_lists.insert(list);
}

auto gse::dx12::device::list_unclosed(directx::ID3D12GraphicsCommandList* list) const -> bool {
	const std::lock_guard _(m_unclosed_mutex);
	return m_unclosed_lists.contains(list);
}

auto gse::dx12::device::create_shader_program(const gpu::shader_program_create_info& info) -> gpu::shader_program {
	const std::lock_guard _(m_mutex);
	const auto [root_signature, bindings_in_cbv] = m_root_signatures.acquire(m_device.get(), {
		.push_bytes = info.push_offset_start,
		.binding_bytes = info.binding_args_size,
	});
	std::vector<gpu::stage_flag> stages;
	std::vector<gpu::handle<gpu::shader_object>> shader_handles;
	if (info.is_compute && !info.stages.empty()) {
		const auto& cs = info.stages[0];
		auto pso = directx::create_compute_pipeline_state(m_device.get(), root_signature, cs.spirv.data(), cs.spirv.size() * sizeof(std::uint32_t));
		if (pso) {
			stages.push_back(gpu::stage_flag::compute);
			shader_handles.push_back(std::bit_cast<gpu::handle<gpu::shader_object>>(pso.get()));
			m_compute_layouts[pso.get()] = {
				.push_size = info.push_offset_start,
				.root_signature = root_signature,
				.bindings_in_cbv = bindings_in_cbv,
			};
			m_owned_psos.push_back(std::move(pso));
		}
		else {
			log::println(log::level::error, log::category::dx12, "compute PSO creation FAILED removed=0x{:08x}", static_cast<std::uint32_t>(m_device->GetDeviceRemovedReason()));
			directx::drain_debug_messages(m_device.get(), [](void*, const char* message) {
				log::println(log::level::warning, log::category::dx12_validation, "{}", message);
			}, nullptr);
		}
	}
	else if (!info.stages.empty()) {
		gfx_template tmpl;
		tmpl.state = info.state;
		tmpl.is_mesh = info.is_mesh;
		tmpl.push_size = info.push_offset_start;
		tmpl.root_signature = root_signature;
		tmpl.bindings_in_cbv = bindings_in_cbv;
		for (const auto& stage : info.stages) {
			const auto* bytes = reinterpret_cast<const std::byte*>(stage.spirv.data());
			std::vector<std::byte> blob(bytes, bytes + stage.spirv.size() * sizeof(std::uint32_t));
			switch (stage.stage) {
				case gpu::stage_flag::vertex: tmpl.vs = std::move(blob); break;
				case gpu::stage_flag::fragment: tmpl.ps = std::move(blob); break;
				case gpu::stage_flag::mesh: tmpl.mesh = std::move(blob); break;
				case gpu::stage_flag::task: tmpl.task = std::move(blob); break;
				default: break;
			}
		}
		m_gfx_templates.push_back(std::move(tmpl));
		auto* tmpl_ptr = &m_gfx_templates.back();
		const auto handle = std::bit_cast<gpu::handle<gpu::shader_object>>(tmpl_ptr);
		for (const auto& stage : info.stages) {
			stages.push_back(stage.stage);
			shader_handles.push_back(handle);
		}
		prewarm_graphics_pso(info, tmpl_ptr);
	}
	return gpu::shader_program(
		std::bit_cast<gpu::handle<gpu::pipeline_layout>>(root_signature),
		std::move(stages),
		std::move(shader_handles),
		info.state,
		info.is_compute,
		info.is_mesh
	);
}

auto gse::dx12::device::create_semaphore() -> gpu::handle<gpu::semaphore> {
	const std::lock_guard _(m_mutex);
	return std::bit_cast<gpu::handle<gpu::semaphore>>(new_sync_point({
		.fence = directx::create_fence(m_device.get(), 0),
		.value = 0,
	}));
}

auto gse::dx12::device::create_timeline_semaphore(const std::uint64_t initial_value) -> gpu::handle<gpu::semaphore> {
	const std::lock_guard _(m_mutex);
	return std::bit_cast<gpu::handle<gpu::semaphore>>(new_sync_point({
		.fence = directx::create_fence(m_device.get(), initial_value),
		.value = initial_value,
		.is_timeline = true,
	}));
}

auto gse::dx12::device::create_exportable_semaphore() -> gpu::handle<gpu::semaphore> {
	const std::lock_guard _(m_mutex);
	return std::bit_cast<gpu::handle<gpu::semaphore>>(new_sync_point({
		.fence = directx::create_shared_fence(m_device.get(), 0),
		.value = 0,
		.is_timeline = true,
	}));
}

auto gse::dx12::device::export_semaphore_handle(const gpu::handle<gpu::semaphore> semaphore) const -> std::expected<void*, std::string> {
	auto* sp = std::bit_cast<sync_point*>(semaphore);
	if (!sp || !sp->fence) {
		return std::unexpected(std::string("export_semaphore_handle: semaphore has no fence"));
	}
	void* shared = directx::share_object(m_device.get(), sp->fence.get());
	if (!shared) {
		return std::unexpected(std::string("CreateSharedHandle failed for fence; it must come from create_exportable_semaphore"));
	}
	return shared;
}

auto gse::dx12::device::import_semaphore_handle(void* handle) -> std::expected<gpu::handle<gpu::semaphore>, std::string> {
	auto fence = directx::open_shared_fence(m_device.get(), handle);
	if (!fence) {
		return std::unexpected(std::string("OpenSharedHandle failed for fence"));
	}
	const std::lock_guard _(m_mutex);
	return std::bit_cast<gpu::handle<gpu::semaphore>>(new_sync_point({
		.fence = std::move(fence),
		.value = 0,
		.is_timeline = true,
	}));
}

auto gse::dx12::device::create_fence(const bool signaled) -> gpu::handle<gpu::fence> {
	const std::lock_guard _(m_mutex);
	auto* sp = new_sync_point({
		.fence = directx::create_fence(m_device.get(), 0),
		.value = 0,
	});
	if (signaled && sp->fence) {
		sp->value = 1;
		sp->fence->Signal(1);
	}
	return std::bit_cast<gpu::handle<gpu::fence>>(sp);
}

auto gse::dx12::device::retire_frame() const -> std::uint64_t {
	return m_resource_frame + gpu::max_frames_in_flight + 1;
}

auto gse::dx12::device::new_sync_point(sync_point&& initial) -> sync_point* {
	sync_point* sp = nullptr;
	if (!m_free_sync_points.empty()) {
		sp = m_free_sync_points.back();
		m_free_sync_points.pop_back();
		*sp = std::move(initial);
	}
	else {
		sp = &m_sync_points.emplace_back(std::move(initial));
	}
	register_sync_point(sp);
	return sp;
}

auto gse::dx12::device::retire_semaphore(const gpu::handle<gpu::semaphore> semaphore) -> void {
	if (semaphore) {
		const std::lock_guard _(m_mutex);
		m_retired_sync_points.push_back({ semaphore.value, retire_frame() });
	}
}

auto gse::dx12::device::retire_fence(const gpu::handle<gpu::fence> fence) -> void {
	if (fence) {
		const std::lock_guard _(m_mutex);
		m_retired_sync_points.push_back({ fence.value, retire_frame() });
	}
}

auto gse::dx12::device::retire_query_pool(const gpu::handle<gpu::query_pool> pool) -> void {
	if (pool) {
		const std::lock_guard _(m_mutex);
		m_retired_query_pools.push_back({ pool.value, retire_frame() });
	}
}

auto gse::dx12::device::retire(const gpu::handle<gpu::buffer> buffer) -> void {
	if (buffer) {
		const std::lock_guard _(m_mutex);
		m_retired_buffers.push_back({ buffer.value, retire_frame() });
	}
}

auto gse::dx12::device::retire(const gpu::handle<gpu::image> image, gpu::handle<gpu::image_view>) -> void {
	if (image) {
		const std::lock_guard _(m_mutex);
		m_retired_images.push_back({ image.value, retire_frame() });
	}
}

auto gse::dx12::device::destroy_buffer(directx::ID3D12Resource* resource) -> void {
	const auto value = std::bit_cast<gpu::handle<gpu::buffer>>(resource).value;
	if (const auto it = m_live_buffers.find(value); it != m_live_buffers.end()) {
		if (it->second.slot.valid()) {
			m_buffer_pool.release(it->second.slot);
		}
		m_live_buffers.erase(it);
	}
	m_buffer_by_address.erase(directx::gpu_address(resource));
	m_owned_buffers.erase(resource);
}

auto gse::dx12::device::destroy_image(directx::ID3D12Resource* resource) -> void {
	assert(!m_present_images.contains(resource), "dx12: a present image was retired through the resource owner; swapchain images belong to the swapchain");
	const auto value = std::bit_cast<gpu::handle<gpu::image>>(resource).value;
	if (const auto it = m_live_images.find(value); it != m_live_images.end()) {
		if (it->second.storage_slot.valid()) {
			m_image_pool.release(it->second.storage_slot);
		}
		if (it->second.sampled_slot.valid()) {
			m_image_pool.release(it->second.sampled_slot);
		}
		m_live_images.erase(it);
	}
	forget_views_of(resource);
	m_owned_images.erase(resource);
}

auto gse::dx12::device::semaphore_counter_value(const gpu::handle<gpu::semaphore> semaphore) const -> std::uint64_t {
	auto* sp = std::bit_cast<sync_point*>(semaphore);
	return sp && sp->fence ? sp->fence->GetCompletedValue() : 0;
}

auto gse::dx12::device::wait_semaphore(const gpu::handle<gpu::semaphore> semaphore, const std::uint64_t value) const -> void {
	if (auto* sp = std::bit_cast<sync_point*>(semaphore); sp && sp->fence) {
		directx::wait_fence(sp->fence.get(), value, m_idle_event);
	}
}

auto gse::dx12::device::wait_semaphore_for(const gpu::handle<gpu::semaphore> semaphore, const std::uint64_t value, const time timeout) const -> bool {
	auto* sp = std::bit_cast<sync_point*>(semaphore);
	if (!sp || !sp->fence) {
		return false;
	}
	return directx::wait_fence_for(sp->fence.get(), value, static_cast<std::uint32_t>(std::max(0.f, timeout.as<milliseconds>())));
}

auto gse::dx12::device::create_timestamp_query_pool(const std::uint32_t capacity, const std::string_view label) -> gpu::handle<gpu::query_pool> {
	const std::lock_guard _(m_mutex);
	auto pool = std::make_unique<timestamp_query_pool>();
	pool->capacity = capacity;
	pool->heap = directx::create_timestamp_query_heap(m_device.get(), capacity);
	pool->readback = directx::create_readback_buffer(m_device.get(), static_cast<std::uint64_t>(capacity) * sizeof(std::uint64_t));
	if (!pool->heap || !pool->readback) {
		return {};
	}
	if (!label.empty()) {
		directx::set_resource_name(pool->readback.get(), label.data(), label.size());
	}
	auto* raw = pool.get();
	m_query_pools.push_back(std::move(pool));
	return std::bit_cast<gpu::handle<gpu::query_pool>>(raw);
}

auto gse::dx12::device::create_pipeline_stats_query_pool(std::uint32_t, gpu::pipeline_statistic_flags, std::string_view) -> gpu::handle<gpu::query_pool> {
	return {};
}

auto gse::dx12::device::query_pool_results(const gpu::handle<gpu::query_pool> pool_handle, const std::uint32_t first_query, const std::uint32_t query_count, std::uint64_t) const -> std::pair<gpu::query_status, std::vector<std::uint64_t>> {
	auto* pool = std::bit_cast<timestamp_query_pool*>(pool_handle);
	if (!pool || !pool->readback || first_query + query_count > pool->capacity) {
		return { gpu::query_status::error, {} };
	}
	const auto* mapped = static_cast<const std::uint64_t*>(directx::map_buffer(pool->readback.get()));
	if (!mapped) {
		return { gpu::query_status::error, {} };
	}
	std::vector<std::uint64_t> values(mapped + first_query, mapped + first_query + query_count);
	pool->readback->Unmap(0, nullptr);
	return { gpu::query_status::success, std::move(values) };
}

auto gse::dx12::device::create_blas(const gpu::acceleration_structure_geometry& geometry, const std::uint32_t prim_count, const gpu::build_acceleration_structure_flags flags) -> gpu::blas {
	const auto sizes = query_blas_build_sizes(geometry, prim_count, flags);

	auto storage = create_buffer(
		gpu::buffer_desc{
			.size = sizes.acceleration_structure_size,
			.usage = gpu::buffer_flag::acceleration_structure_storage,
		},
		"blas.storage",
		std::source_location::current()
	);

	const auto address = storage.device_address();

	return gpu::blas{
		std::move(storage),
		gpu::acceleration_structure{ address },
		address,
	};
}

auto gse::dx12::device::create_tlas(const std::uint32_t max_instances) -> gpu::tlas {
	std::uint64_t as_size = 0;
	std::uint64_t build_scratch = 0;
	std::uint64_t update_scratch = 0;
	directx::tlas_prebuild_info(m_device.get(), max_instances, &as_size, &build_scratch, &update_scratch);

	const auto alignment = acceleration_structure_scratch_alignment();

	auto storage = create_buffer(
		gpu::buffer_desc{
			.size = as_size,
			.usage = gpu::buffer_flag::acceleration_structure_storage,
		},
		"tlas.storage",
		std::source_location::current()
	);

	auto scratch = create_buffer(
		gpu::buffer_desc{
			.size = std::max(build_scratch, update_scratch) + alignment,
			.usage = gpu::buffer_flag::acceleration_structure_scratch,
		},
		"tlas.scratch",
		std::source_location::current()
	);

	auto instance_buffer = create_buffer(
		gpu::buffer_desc{
			.size = static_cast<gpu::device_size>(max_instances) * sizeof(gpu::acceleration_structure_instance),
			.stride = sizeof(gpu::acceleration_structure_instance),
			.usage = { gpu::buffer_flag::acceleration_structure_build_input, gpu::buffer_flag::storage },
		},
		"tlas.instances",
		std::source_location::current()
	);

	const auto address = storage.device_address();

	return gpu::tlas{
		std::move(storage),
		std::move(scratch),
		std::move(instance_buffer),
		gpu::acceleration_structure{ address },
		address,
	};
}

auto gse::dx12::device::query_blas_build_sizes(const gpu::acceleration_structure_geometry& geometry, const std::uint32_t prim_count, const gpu::build_acceleration_structure_flags flags) const -> gpu::acceleration_structure_build_sizes {
	const directx::blas_triangles triangles{
		.vertex_format = blas_vertex_format_of(geometry.triangles.vertex_format),
		.vertex_address = geometry.triangles.vertex_data,
		.vertex_stride = geometry.triangles.vertex_stride,
		.vertex_count = geometry.triangles.max_vertex + 1,
		.index_format = index_format_of(geometry.triangles.index_type),
		.index_address = geometry.triangles.index_data,
		.prim_count = prim_count,
	};

	std::uint64_t as_size = 0;
	std::uint64_t build_scratch = 0;
	std::uint64_t update_scratch = 0;
	directx::blas_prebuild_info(m_device.get(), triangles, acceleration_structure_build_flags_of(flags, gpu::build_acceleration_structure_mode::build), &as_size, &build_scratch, &update_scratch);

	return {
		.acceleration_structure_size = as_size,
		.build_scratch_size = build_scratch,
		.update_scratch_size = update_scratch,
	};
}

auto gse::dx12::device::acceleration_structure_scratch_alignment() const -> gpu::device_size {
	return 256;
}

auto gse::dx12::device::buffer_slot(const gpu::handle<gpu::buffer> buffer) const -> gpu::bindless_slot {
	const std::lock_guard _(m_mutex);
	const auto it = m_live_buffers.find(buffer.value);
	return it == m_live_buffers.end() ? gpu::bindless_slot{} : it->second.slot;
}

auto gse::dx12::device::buffer_address(const gpu::handle<gpu::buffer> buffer) const -> gpu::device_address {
	const std::lock_guard _(m_mutex);
	const auto it = m_live_buffers.find(buffer.value);
	return it == m_live_buffers.end() ? 0 : it->second.address;
}

auto gse::dx12::device::buffer_size(const gpu::handle<gpu::buffer> buffer) const -> gpu::device_size {
	const std::lock_guard _(m_mutex);
	const auto it = m_live_buffers.find(buffer.value);
	return it == m_live_buffers.end() ? 0 : it->second.size;
}

auto gse::dx12::device::buffer_mapped(const gpu::handle<gpu::buffer> buffer) const -> std::byte* {
	const std::lock_guard _(m_mutex);
	const auto it = m_live_buffers.find(buffer.value);
	return it == m_live_buffers.end() ? nullptr : it->second.mapped;
}

auto gse::dx12::device::image_sampled_slot(const gpu::handle<gpu::image> image) const -> gpu::bindless_slot {
	const std::lock_guard _(m_mutex);
	const auto it = m_live_images.find(image.value);
	return it == m_live_images.end() ? gpu::bindless_slot{} : it->second.sampled_slot;
}

auto gse::dx12::device::image_storage_slot(const gpu::handle<gpu::image> image) const -> gpu::bindless_slot {
	const std::lock_guard _(m_mutex);
	const auto it = m_live_images.find(image.value);
	return it == m_live_images.end() ? gpu::bindless_slot{} : it->second.storage_slot;
}

auto gse::dx12::device::image_format_of(const gpu::handle<gpu::image> image) const -> gpu::image_format {
	const std::lock_guard _(m_mutex);
	const auto it = m_live_images.find(image.value);
	return it == m_live_images.end() ? gpu::image_format::undefined : it->second.format;
}

auto gse::dx12::device::image_extent(const gpu::handle<gpu::image> image) const -> vec3u {
	const std::lock_guard _(m_mutex);
	const auto it = m_live_images.find(image.value);
	return it == m_live_images.end() ? vec3u{} : it->second.extent;
}

auto gse::dx12::device::image_view(const gpu::handle<gpu::image> image) const -> gpu::handle<gpu::image_view> {
	const std::lock_guard _(m_mutex);
	const auto it = m_live_images.find(image.value);
	return it == m_live_images.end() ? gpu::handle<gpu::image_view>{} : it->second.view;
}

auto gse::dx12::device::create_buffer(const gpu::buffer_desc& desc, const std::string_view tag, const std::source_location&) -> gpu::buffer {
	const std::lock_guard _(m_mutex);
	if (desc.usage.test(gpu::buffer_flag::acceleration_structure_storage) || desc.usage.test(gpu::buffer_flag::acceleration_structure_scratch)) {
		auto as_resource = directx::create_default_buffer(m_device.get(), desc.size, desc.usage.test(gpu::buffer_flag::acceleration_structure_storage));
		if (!as_resource) {
			return {};
		}
		auto* as_raw = as_resource.get();
		directx::set_resource_name(as_raw, tag.data(), tag.size());
		const auto as_address = directx::gpu_address(as_raw);
		m_buffer_by_address.emplace(as_address, std::pair{ as_raw, desc.size });
		m_owned_buffers.emplace(as_raw, std::move(as_resource));
		const auto as_handle = std::bit_cast<gpu::handle<gpu::buffer>>(as_raw);
		m_live_buffers[as_handle.value] = live_buffer{ {}, desc.size, as_address, nullptr };
		return gpu::buffer(
			as_handle,
			desc.size,
			as_address,
			nullptr,
			{}
		);
	}
	assert(!desc.device_local || (!desc.data && !desc.readback), "a device-local buffer cannot carry init data or readback semantics");

	auto resource = [&] {
		if (desc.readback) {
			return directx::create_readback_buffer(m_device.get(), desc.size);
		}
		if (desc.device_local) {
			return directx::create_default_buffer(m_device.get(), desc.size);
		}
		if (m_gpu_upload_supported) {
			return directx::create_gpu_upload_buffer(m_device.get(), desc.size);
		}
		return directx::create_upload_buffer(m_device.get(), desc.size);
	}();
	if (!resource) {
		log::println(log::level::error, log::category::dx12, "create_buffer FAILED size={} removed=0x{:08x}", desc.size, static_cast<std::uint32_t>(m_device->GetDeviceRemovedReason()));
		directx::drain_debug_messages(m_device.get(), [](void*, const char* message) {
			log::println(log::level::warning, log::category::dx12_validation, "{}", message);
		}, nullptr);
		dump_dred_once();
		return {};
	}
	auto* mapped = desc.device_local ? nullptr : static_cast<std::byte*>(directx::map_buffer(resource.get()));
	const auto address = directx::gpu_address(resource.get());
	if (desc.data && mapped) {
		std::memcpy(mapped, desc.data, desc.size);
	}
	auto* raw = resource.get();
	directx::set_resource_name(raw, tag.data(), tag.size());
	m_buffer_by_address.emplace(address, std::pair{ raw, desc.size });
	m_owned_buffers.emplace(raw, std::move(resource));

	const buffer_view_format format = {
		.stride = desc.stride ? desc.stride : desc.size,
		.byte_address = desc.usage.test(gpu::buffer_flag::byte_address),
	};
	gpu::bindless_slot slot;
	if (gpu::takes_slot(desc)) {
		slot = m_buffer_pool.allocate();
		const directx::D3D12_CPU_DESCRIPTOR_HANDLE handle = {
			.ptr = directx::descriptor_heap_cpu_start(m_resource_heap.get()).ptr + static_cast<std::size_t>(m_buffer_pool.offset(slot)),
		};
		if (desc.writable) {
			assert(directx::supports_unordered_access(raw), "create_buffer '{}': writable bindless buffer landed on a heap without allow_unordered_access (readback={}); creating a uav on it would remove the device", tag, desc.readback);
			if (format.byte_address) {
				directx::create_raw_buffer_uav(m_device.get(), raw, 0, static_cast<std::uint32_t>((desc.size + 3) / 4), handle);
			}
			else {
				directx::create_structured_buffer_uav(m_device.get(), raw, 0, static_cast<std::uint32_t>(format.stride ? desc.size / format.stride : 1), static_cast<std::uint32_t>(format.stride), handle);
			}
		}
		else {
			write_buffer_srv(handle, raw, 0, desc.size, format);
		}
		write_buffer_srv(buffer_read_view(slot), raw, 0, desc.size, format);
	}

	const auto buffer_handle = std::bit_cast<gpu::handle<gpu::buffer>>(raw);
	m_live_buffers[buffer_handle.value] = live_buffer{
		.slot = slot,
		.size = desc.size,
		.address = address,
		.mapped = mapped,
		.format = format,
	};
	return gpu::buffer(
		buffer_handle,
		desc.size,
		address,
		mapped,
		slot
	);
}

auto gse::dx12::device::create_image(const gpu::image_desc& desc, const std::string_view tag) -> gpu::image {
	const std::lock_guard _(m_mutex);
	const auto dimension = desc.depth > 1 ? directx::dimension_texture_3d : directx::dimension_texture_2d;
	const std::uint32_t depth_or_layers = desc.depth > 1 ? desc.depth : 1;

	int flag_bits = static_cast<int>(directx::resource_flag_none);
	if (desc.usage.test(gpu::image_flag::color_attachment)) {
		flag_bits |= static_cast<int>(directx::resource_flag_allow_render_target);
	}
	if (desc.usage.test(gpu::image_flag::depth_attachment)) {
		flag_bits |= static_cast<int>(directx::resource_flag_allow_depth_stencil);
	}
	if (desc.usage.test(gpu::image_flag::storage)) {
		flag_bits |= static_cast<int>(directx::resource_flag_allow_unordered_access);
	}
	const auto flags = static_cast<directx::D3D12_RESOURCE_FLAGS>(flag_bits);

	auto resource = directx::create_committed_texture(m_device.get(), dimension, resource_format_of(desc.format), desc.size.x(), desc.size.y(), depth_or_layers, 1, flags);
	if (!resource) {
		log::println(log::level::error, log::category::dx12, "create_image FAILED size={} depth={} fmt={} flags={} removed=0x{:08x}", desc.size, depth_or_layers, desc.format, flags, static_cast<std::uint32_t>(m_device->GetDeviceRemovedReason()));
		directx::drain_debug_messages(m_device.get(), [](void*, const char* message) {
			log::println(log::level::warning, log::category::dx12_validation, "{}", message);
		}, nullptr);
		dump_dred_once();
		return {};
	}
	auto* raw = resource.get();
	directx::set_resource_name(raw, tag.data(), tag.size());
	m_owned_images.emplace(raw, std::move(resource));

	gpu::handle<gpu::image_view> view;
	if (desc.usage.test(gpu::image_flag::depth_attachment)) {
		const auto handle = next_dsv_view_handle();
		directx::create_depth_stencil_view(m_device.get(), raw, dxgi_format_of(desc.format), handle);
		m_views[handle.ptr] = { .format = dxgi_format_of(desc.format), .resource = raw };
		view = std::bit_cast<gpu::handle<gpu::image_view>>(handle.ptr);
	}
	else if (desc.usage.test(gpu::image_flag::color_attachment)) {
		const auto handle = next_rtv_view_handle();
		directx::create_render_target_view(m_device.get(), raw, handle);
		m_views[handle.ptr] = { .format = dxgi_format_of(desc.format), .resource = raw };
		view = std::bit_cast<gpu::handle<gpu::image_view>>(handle.ptr);
	}

	gpu::bindless_slot storage_slot;
	gpu::bindless_slot sampled_slot;
	const bool is_3d = desc.depth > 1;
	if (desc.usage.test(gpu::image_flag::sampled)) {
		sampled_slot = m_image_pool.allocate();
		const directx::D3D12_CPU_DESCRIPTOR_HANDLE srv = {
			.ptr = directx::descriptor_heap_cpu_start(m_resource_heap.get()).ptr + static_cast<std::size_t>(m_image_pool.offset(sampled_slot)),
		};
		if (is_3d) {
			directx::create_texture_srv_3d(m_device.get(), raw, srv_format_of(desc.format), srv);
		}
		else {
			directx::create_texture_srv(m_device.get(), raw, srv_format_of(desc.format), srv);
		}
	}
	if (desc.usage.test(gpu::image_flag::storage)) {
		storage_slot = m_image_pool.allocate();
		const directx::D3D12_CPU_DESCRIPTOR_HANDLE uav = {
			.ptr = directx::descriptor_heap_cpu_start(m_resource_heap.get()).ptr + static_cast<std::size_t>(m_image_pool.offset(storage_slot)),
		};
		if (is_3d) {
			directx::create_texture_uav_3d(m_device.get(), raw, srv_format_of(desc.format), desc.depth, uav);
		}
		else {
			directx::create_texture_uav(m_device.get(), raw, srv_format_of(desc.format), uav);
		}
	}

	const auto image_handle = std::bit_cast<gpu::handle<gpu::image>>(raw);
	m_live_images[image_handle.value] = live_image{ view, storage_slot, sampled_slot, desc.format, vec3u{ desc.size.x(), desc.size.y(), desc.depth }, {} };
	return gpu::image(
		image_handle,
		view,
		desc.format,
		vec3u{ desc.size.x(), desc.size.y(), desc.depth },
		{},
		storage_slot,
		sampled_slot
	);
}

auto gse::dx12::device::allocate_buffer_slot() -> gpu::bindless_handle {
	const std::lock_guard _(m_mutex);
	return gpu::bindless_handle(&m_buffer_pool, m_buffer_pool.allocate());
}

auto gse::dx12::device::allocate_image_slot() -> gpu::bindless_handle {
	const std::lock_guard _(m_mutex);
	return gpu::bindless_handle(&m_image_pool, m_image_pool.allocate());
}

auto gse::dx12::device::allocate_acceleration_structure_slot() -> gpu::bindless_handle {
	const std::lock_guard _(m_mutex);
	return gpu::bindless_handle(&m_buffer_pool, m_buffer_pool.allocate());
}

auto gse::dx12::device::write_storage_buffer(const gpu::bindless_slot slot, const gpu::device_address address, const gpu::device_size size) -> void {
	const std::lock_guard _(m_mutex);
	const auto [resource, base] = find_buffer(address);
	if (!resource) {
		return;
	}
	if (!directx::supports_unordered_access(resource)) {
		log::println(log::level::error, log::category::dx12, "write_storage_buffer SKIPPED: resource at address=0x{:x} (base=0x{:x} size={}) was not created with allow_unordered_access; creating a uav on it would remove the device", address, base, size);
		return;
	}
	const auto first_element = static_cast<std::uint32_t>((address - base) / 4);
	const auto num_elements = static_cast<std::uint32_t>((size + 3) / 4);
	const directx::D3D12_CPU_DESCRIPTOR_HANDLE handle = {
		.ptr = directx::descriptor_heap_cpu_start(m_resource_heap.get()).ptr + static_cast<std::size_t>(m_buffer_pool.offset(slot)),
	};
	directx::create_raw_buffer_uav(m_device.get(), resource, first_element, num_elements, handle);
	const auto live = m_live_buffers.find(std::bit_cast<gpu::handle<gpu::buffer>>(resource).value);
	assert(live != m_live_buffers.end(), "write_storage_buffer: resource at address=0x{:x} was not made by create_buffer, so its read view format is unknown", address);
	write_buffer_srv(buffer_read_view(slot), resource, address - base, size, live->second.format);
}

auto gse::dx12::device::write_acceleration_structure(const gpu::bindless_slot slot, const gpu::device_address as_address) -> void {
	const std::lock_guard _(m_mutex);
	const directx::D3D12_CPU_DESCRIPTOR_HANDLE handle = {
		.ptr = directx::descriptor_heap_cpu_start(m_resource_heap.get()).ptr + static_cast<std::size_t>(m_buffer_pool.offset(slot)),
	};
	directx::create_acceleration_structure_srv(m_device.get(), as_address, handle);
}

auto gse::dx12::device::write_sampled_image(const gpu::bindless_slot slot, const gpu::image& img) -> void {
	auto* resource = std::bit_cast<directx::ID3D12Resource*>(img.handle());
	if (!resource) {
		return;
	}
	const std::lock_guard _(m_mutex);
	const directx::D3D12_CPU_DESCRIPTOR_HANDLE handle = {
		.ptr = directx::descriptor_heap_cpu_start(m_resource_heap.get()).ptr + static_cast<std::size_t>(m_image_pool.offset(slot)),
	};
	directx::create_texture_srv(m_device.get(), resource, srv_format_of(img.format()), handle);
}

auto gse::dx12::device::write_plane_storage_image(const gpu::bindless_slot slot, directx::ID3D12Resource* resource, const directx::DXGI_FORMAT format, const std::uint32_t plane) -> void {
	const std::lock_guard _(m_mutex);
	const directx::D3D12_CPU_DESCRIPTOR_HANDLE handle = {
		.ptr = directx::descriptor_heap_cpu_start(m_resource_heap.get()).ptr + static_cast<std::size_t>(m_image_pool.offset(slot)),
	};
	directx::create_texture_plane_uav(m_device.get(), resource, format, plane, handle);
}

auto gse::dx12::device::register_sampler(const gpu::sampler_desc& desc) -> gpu::bindless_handle {
	const std::lock_guard _(m_mutex);
	const auto slot = m_sampler_pool.allocate();
	write_sampler_at(m_sampler_pool.offset(slot), desc);
	return gpu::bindless_handle(&m_sampler_pool, slot);
}

auto gse::dx12::device::register_texture(const gpu::image& img, const gpu::sampler_desc& desc) -> gpu::bindless_handle {
	const std::lock_guard _(m_mutex);
	const auto slot = m_texture_pool.allocate();
	if (auto* resource = std::bit_cast<directx::ID3D12Resource*>(img.handle())) {
		const directx::D3D12_CPU_DESCRIPTOR_HANDLE srv = {
			.ptr = directx::descriptor_heap_cpu_start(m_resource_heap.get()).ptr + static_cast<std::size_t>(m_texture_pool.offset(slot)),
		};
		directx::create_texture_srv(m_device.get(), resource, srv_format_of(img.format()), srv);
	}
	write_sampler_at(static_cast<gpu::device_size>(slot.index) * m_sampler_size, desc);
	return gpu::bindless_handle(&m_texture_pool, slot);
}

auto gse::dx12::device::bindless_resource_heap_binding() const -> gpu::bindless_heap_binding {
	return m_resource_binding;
}

auto gse::dx12::device::bindless_sampler_heap_binding() const -> gpu::bindless_heap_binding {
	return m_sampler_binding;
}

auto gse::dx12::device::collect_garbage() -> void {
	const std::lock_guard _(m_mutex);
	++m_resource_frame;
	const auto due = [&](const gpu::retired_resource& r) {
		return m_resource_frame >= r.retire_after;
	};
	std::erase_if(m_retired_buffers, [&](const gpu::retired_resource& r) {
		if (!due(r)) {
			return false;
		}
		destroy_buffer(std::bit_cast<directx::ID3D12Resource*>(r.value));
		return true;
	});
	std::erase_if(m_retired_images, [&](const gpu::retired_resource& r) {
		if (!due(r)) {
			return false;
		}
		destroy_image(std::bit_cast<directx::ID3D12Resource*>(r.value));
		return true;
	});
	std::erase_if(m_retired_query_pools, [&](const gpu::retired_resource& r) {
		if (!due(r)) {
			return false;
		}
		const auto* raw = std::bit_cast<const timestamp_query_pool*>(r.value);
		std::erase_if(m_query_pools, [raw](const std::unique_ptr<timestamp_query_pool>& p) {
			return p.get() == raw;
		});
		return true;
	});
	std::erase_if(m_retired_sync_points, [&](const gpu::retired_resource& r) {
		if (!due(r)) {
			return false;
		}
		auto* sp = std::bit_cast<sync_point*>(r.value);
		{
			const std::lock_guard registry_lock(m_queue_op_mutex);
			std::erase(m_sync_point_registry, sp);
		}
		*sp = {};
		m_free_sync_points.push_back(sp);
		return true;
	});
}

auto gse::dx12::device::resource_heap() const -> directx::ID3D12DescriptorHeap* {
	return m_resource_heap.get();
}

auto gse::dx12::device::sampler_heap() const -> directx::ID3D12DescriptorHeap* {
	return m_sampler_heap.get();
}
