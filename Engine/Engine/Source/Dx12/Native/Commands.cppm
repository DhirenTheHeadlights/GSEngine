export module gse.dx12:commands;

import std;

import gse.assert;
import gse.gpu_backend;
import gse.math;
import gse.directx;
import gse.log;

import :conversions;
import :device;

export namespace gse::dx12 {
	class commands {
	public:
		commands() = default;

		explicit commands(
			gpu::command_buffer_handle cmd
		);

		[[nodiscard]] auto native() const -> gpu::command_buffer_handle;

		[[nodiscard]] auto valid() const -> bool;

		auto begin() const -> void;

		auto end() const -> void;

		auto reset() const -> void;

		auto begin_rendering(
			const gpu::rendering_info& info
		) const -> void;

		auto end_rendering() const -> void;

		auto pipeline_barrier(
			const gpu::dependency_info& dep
		) const -> void;

		auto reset_query_pool(
			gpu::handle<gpu::query_pool> pool,
			std::uint32_t first_query,
			std::uint32_t query_count
		) const -> void;

		auto write_timestamp(
			gpu::pipeline_stage_flags stage,
			gpu::handle<gpu::query_pool> pool,
			std::uint32_t query_index
		) const -> void;

		auto begin_query(
			gpu::handle<gpu::query_pool> pool,
			std::uint32_t query_index
		) const -> void;

		auto end_query(
			gpu::handle<gpu::query_pool> pool,
			std::uint32_t query_index
		) const -> void;

		auto resolve_query_pool(
			gpu::handle<gpu::query_pool> pool,
			std::uint32_t first_query,
			std::uint32_t query_count
		) const -> void;

		auto bind_shaders(
			std::span<const gpu::stage_flag> stages,
			std::span<const gpu::handle<gpu::shader_object>> shaders
		) const -> void;

		auto unbind_shaders(
			std::span<const gpu::stage_flag> stages
		) const -> void;

		auto bind_resource_heap(
			gpu::device_address heap_address,
			gpu::device_size heap_size,
			gpu::device_size reserved_offset,
			gpu::device_size reserved_size
		) const -> void;

		auto bind_sampler_heap(
			gpu::device_address heap_address,
			gpu::device_size heap_size,
			gpu::device_size reserved_offset,
			gpu::device_size reserved_size
		) const -> void;

		auto push_data(
			std::uint32_t offset,
			std::span<const std::byte> data
		) const -> void;

		auto push_constants(
			gpu::handle<gpu::pipeline_layout> layout,
			gpu::stage_flags stages,
			std::uint32_t offset,
			std::uint32_t size,
			const void* data
		) const -> void;

		auto bind_index_buffer_2(
			gpu::handle<gpu::buffer> buffer,
			gpu::device_size offset,
			gpu::device_size size,
			gpu::index_type type
		) const -> void;

		auto draw_indexed_indirect(
			gpu::handle<gpu::buffer> buffer,
			gpu::device_size offset,
			std::uint32_t draw_count,
			std::uint32_t stride
		) const -> void;

		auto draw_mesh_tasks_indirect(
			gpu::handle<gpu::buffer> buffer,
			gpu::device_size offset,
			std::uint32_t draw_count,
			std::uint32_t stride
		) const -> void;

		auto dispatch(
			std::uint32_t group_count_x,
			std::uint32_t group_count_y,
			std::uint32_t group_count_z
		) const -> void;

		auto dispatch_indirect(
			gpu::handle<gpu::buffer> buffer,
			gpu::device_size offset
		) const -> void;

		auto set_viewport(
			const gpu::viewport& viewport
		) const -> void;

		auto set_scissor(
			const rect_t<vec2i>& scissor
		) const -> void;

		auto set_vertex_input_none() const -> void;

		auto set_topology(
			gpu::topology topology
		) const -> void;

		auto set_polygon_mode(
			gpu::polygon_mode mode
		) const -> void;

		auto set_cull_mode(
			gpu::cull_mode mode
		) const -> void;

		auto set_front_face(
			gpu::front_face front_face
		) const -> void;

		auto set_depth_test_enable(
			bool enable
		) const -> void;

		auto set_depth_write_enable(
			bool enable
		) const -> void;

		auto set_depth_compare_op(
			gpu::compare_op op
		) const -> void;

		auto set_depth_bias_enable(
			bool enable
		) const -> void;

		auto set_depth_bias(
			float constant,
			float clamp,
			float slope
		) const -> void;

		auto set_depth_clamp_enable(
			bool enable
		) const -> void;

		auto set_depth_bounds_test_enable(
			bool enable
		) const -> void;

		auto set_stencil_test_enable(
			bool enable
		) const -> void;

		auto set_line_width(
			float width
		) const -> void;

		auto set_rasterizer_discard_enable(
			bool enable
		) const -> void;

		auto set_primitive_restart_enable(
			bool enable
		) const -> void;

		auto set_rasterization_samples(
			gpu::sample_count samples
		) const -> void;

		auto set_sample_mask(
			gpu::sample_count samples,
			std::uint32_t mask
		) const -> void;

		auto set_alpha_to_coverage_enable(
			bool enable
		) const -> void;

		auto set_alpha_to_one_enable(
			bool enable
		) const -> void;

		auto set_logic_op_enable(
			bool enable
		) const -> void;

		auto set_color_blend_enable(
			std::uint32_t first_attachment,
			std::span<const std::uint8_t> enables
		) const -> void;

		auto set_color_blend_equation(
			std::uint32_t first_attachment,
			std::span<const gpu::color_blend_equation> equations
		) const -> void;

		auto set_color_write_mask(
			std::uint32_t first_attachment,
			std::span<const gpu::color_component_flags> masks
		) const -> void;

		auto set_blend_constants(
			std::array<float, 4> constants
		) const -> void;

		auto copy_buffer(
			gpu::handle<gpu::buffer> src,
			gpu::handle<gpu::buffer> dst,
			const gpu::buffer_copy_region& region
		) const -> void;

		auto fill_buffer(
			gpu::handle<gpu::buffer> dst,
			gpu::device_size offset,
			gpu::device_size size,
			std::uint32_t data
		) const -> void;

		auto copy_buffer_to_image(
			gpu::handle<gpu::buffer> src,
			gpu::handle<gpu::image> dst,
			std::span<const gpu::buffer_image_copy_region> regions
		) const -> void;

		auto copy_image_to_buffer(
			gpu::handle<gpu::image> src,
			gpu::handle<gpu::buffer> dst,
			std::span<const gpu::buffer_image_copy_region> regions
		) const -> void;

		auto blit_image(
			gpu::handle<gpu::image> src,
			gpu::handle<gpu::image> dst,
			const gpu::image_blit_region& region,
			gpu::sampler_filter filter
		) const -> void;

		auto copy_image(
			gpu::handle<gpu::image> src,
			gpu::handle<gpu::image> dst,
			const gpu::image_copy_region& region
		) const -> void;

		auto release_swapchain_image_to_present(
			gpu::handle<gpu::image> img,
			gpu::pipeline_stage_flags stages,
			gpu::access_flags access
		) const -> void;

		auto draw(
			std::uint32_t vertex_count,
			std::uint32_t instance_count,
			std::uint32_t first_vertex,
			std::uint32_t first_instance
		) const -> void;

		auto draw_indexed(
			std::uint32_t index_count,
			std::uint32_t instance_count,
			std::uint32_t first_index,
			std::int32_t vertex_offset,
			std::uint32_t first_instance
		) const -> void;

		auto draw_mesh_tasks(
			std::uint32_t group_count_x,
			std::uint32_t group_count_y,
			std::uint32_t group_count_z
		) const -> void;

		auto build_acceleration_structures(
			const gpu::acceleration_structure_build_geometry_info& geometry_info,
			std::span<const gpu::acceleration_structure_build_range_info* const> range_infos
		) const -> void;

	private:
		gpu::command_buffer_handle m_cmd{};
	};
}

namespace gse::dx12 {
	auto warn_unimplemented(
		std::once_flag& flag,
		std::string_view name
	) -> void;

	auto note_no_op(
		std::once_flag& flag,
		std::string_view name,
		std::string_view reason
	) -> void;
}

auto gse::dx12::warn_unimplemented(std::once_flag& flag, const std::string_view name) -> void {
	std::call_once(flag, [name] {
		log::println(log::level::warning, log::category::dx12, "dx12: {} is not implemented; the call is ignored", name);
	});
}

auto gse::dx12::note_no_op(std::once_flag& flag, const std::string_view name, const std::string_view reason) -> void {
	std::call_once(flag, [name, reason] {
		log::println(log::level::debug, log::category::dx12, "dx12: {} is a no-op; {}", name, reason);
	});
}

gse::dx12::commands::commands(const gpu::command_buffer_handle cmd) : m_cmd(cmd) {}

auto gse::dx12::commands::native() const -> gpu::command_buffer_handle {
	return m_cmd;
}

auto gse::dx12::commands::valid() const -> bool {
	return m_cmd.value != 0;
}

auto gse::dx12::commands::begin() const -> void {}

auto gse::dx12::commands::end() const -> void {
	if (active_device) {
		active_device->close_list(std::bit_cast<directx::ID3D12GraphicsCommandList*>(m_cmd));
	}
}

auto gse::dx12::commands::reset() const -> void {}

auto gse::dx12::commands::begin_rendering(const gpu::rendering_info& info) const -> void {
	if (active_device) {
		active_device->cmd_begin_rendering(m_cmd, info);
	}
}

auto gse::dx12::commands::end_rendering() const -> void {
	if (active_device) {
		active_device->cmd_end_rendering(m_cmd);
	}
}

auto gse::dx12::commands::pipeline_barrier(const gpu::dependency_info& dep) const -> void {
	if (active_device) {
		active_device->cmd_pipeline_barrier(m_cmd, dep);
	}
}

auto gse::dx12::commands::reset_query_pool(gpu::handle<gpu::query_pool>, std::uint32_t, std::uint32_t) const -> void {
	static std::once_flag flag;
	note_no_op(flag, "reset_query_pool", "D3D12 query heaps need no reset");
}

auto gse::dx12::commands::write_timestamp(gpu::pipeline_stage_flags, const gpu::handle<gpu::query_pool> pool, const std::uint32_t index) const -> void {
	if (active_device) {
		active_device->cmd_write_timestamp(m_cmd, pool, index);
	}
}

auto gse::dx12::commands::begin_query(gpu::handle<gpu::query_pool>, std::uint32_t) const -> void {
	static std::once_flag flag;
	warn_unimplemented(flag, "begin_query");
}

auto gse::dx12::commands::end_query(gpu::handle<gpu::query_pool>, std::uint32_t) const -> void {
	static std::once_flag flag;
	warn_unimplemented(flag, "end_query");
}

auto gse::dx12::commands::resolve_query_pool(const gpu::handle<gpu::query_pool> pool, const std::uint32_t first_query, const std::uint32_t query_count) const -> void {
	if (active_device) {
		active_device->cmd_resolve_query_pool(m_cmd, pool, first_query, query_count);
	}
}

auto gse::dx12::commands::bind_shaders(const std::span<const gpu::stage_flag> stages, const std::span<const gpu::handle<gpu::shader_object>> shaders) const -> void {
	auto* list = std::bit_cast<directx::ID3D12GraphicsCommandList*>(m_cmd);
	if (!list || shaders.empty()) {
		return;
	}
	const bool is_compute = std::ranges::find(stages, gpu::stage_flag::compute) != stages.end();
	if (is_compute) {
		if (auto* pso = std::bit_cast<directx::ID3D12PipelineState*>(shaders[0])) {
			list->SetPipelineState(pso);
			if (active_device) {
				active_device->note_compute_push_size(m_cmd, shaders[0]);
			}
		}
		return;
	}
	for (const auto h : shaders) {
		if (h && active_device) {
			active_device->cmd_bind_graphics_shaders(m_cmd, h);
			return;
		}
	}
}

auto gse::dx12::commands::unbind_shaders(std::span<const gpu::stage_flag>) const -> void {
	static std::once_flag flag;
	warn_unimplemented(flag, "unbind_shaders");
}

auto gse::dx12::commands::bind_resource_heap(gpu::device_address, gpu::device_size, gpu::device_size, gpu::device_size) const -> void {
	auto* list = std::bit_cast<directx::ID3D12GraphicsCommandList*>(m_cmd);
	if (!list || !active_device) {
		return;
	}
	directx::ID3D12DescriptorHeap* heaps[]{ active_device->resource_heap(), active_device->sampler_heap() };
	list->SetDescriptorHeaps(2, heaps);
}

auto gse::dx12::commands::bind_sampler_heap(gpu::device_address, gpu::device_size, gpu::device_size, gpu::device_size) const -> void {
	static std::once_flag flag;
	note_no_op(flag, "bind_sampler_heap", "bind_resource_heap sets the sampler heap");
}

auto gse::dx12::commands::push_data(const std::uint32_t offset, const std::span<const std::byte> data) const -> void {
	auto* list = std::bit_cast<directx::ID3D12GraphicsCommandList*>(m_cmd);
	if (!list || data.empty()) {
		return;
	}
	if (!active_device) {
		return;
	}
	assert(data.size() % 4 == 0 && offset % 4 == 0, "dx12: push_data offset {} and size {} must be multiples of 4 bytes", offset, data.size());
	const auto num_values = static_cast<std::uint32_t>(data.size() / 4);
	const auto push_size = active_device->list_push_size(m_cmd);
	if (offset >= push_size && active_device->push_spilled_bindings(m_cmd, offset - push_size, data)) {
		return;
	}
	const bool compute_bound = active_device->compute_pso_bound(m_cmd);
	const bool graphics_bound = !directx::is_compute_command_list(list) && active_device->graphics_pso_bound(m_cmd);
	const std::uint32_t parameter = offset < push_size ? directx::bindless_push_root_parameter : directx::bindless_binding_root_parameter;
	const auto dest_offset = (offset < push_size ? offset : offset - push_size) / 4;
	if (compute_bound) {
		list->SetComputeRoot32BitConstants(parameter, num_values, data.data(), dest_offset);
	}
	if (graphics_bound) {
		list->SetGraphicsRoot32BitConstants(parameter, num_values, data.data(), dest_offset);
	}
}

auto gse::dx12::commands::push_constants(gpu::handle<gpu::pipeline_layout>, gpu::stage_flags, std::uint32_t, std::uint32_t, const void*) const -> void {
	static std::once_flag flag;
	warn_unimplemented(flag, "push_constants");
}

auto gse::dx12::commands::bind_index_buffer_2(const gpu::handle<gpu::buffer> buffer, const gpu::device_size offset, const gpu::device_size size, const gpu::index_type type) const -> void {
	if (active_device) {
		active_device->cmd_bind_index_buffer(m_cmd, buffer, offset, size, type);
	}
}

auto gse::dx12::commands::draw_indexed_indirect(const gpu::handle<gpu::buffer> buffer, const gpu::device_size offset, const std::uint32_t draw_count, const std::uint32_t stride) const -> void {
	if (active_device) {
		active_device->cmd_draw_indexed_indirect(m_cmd, buffer, offset, draw_count, stride);
	}
}

auto gse::dx12::commands::draw_mesh_tasks_indirect(const gpu::handle<gpu::buffer> buffer, const gpu::device_size offset, const std::uint32_t draw_count, const std::uint32_t stride) const -> void {
	if (active_device) {
		active_device->cmd_draw_mesh_tasks_indirect(m_cmd, buffer, offset, draw_count, stride);
	}
}

auto gse::dx12::commands::dispatch(const std::uint32_t group_count_x, const std::uint32_t group_count_y, const std::uint32_t group_count_z) const -> void {
	auto* list = std::bit_cast<directx::ID3D12GraphicsCommandList*>(m_cmd);
	if (!list) {
		return;
	}
	if (active_device && !active_device->compute_pso_bound(m_cmd)) {
		return;
	}
	list->Dispatch(group_count_x, group_count_y, group_count_z);
}

auto gse::dx12::commands::dispatch_indirect(const gpu::handle<gpu::buffer> buffer, const gpu::device_size offset) const -> void {
	if (active_device) {
		active_device->cmd_dispatch_indirect(m_cmd, buffer, offset);
	}
}

auto gse::dx12::commands::set_viewport(const gpu::viewport& viewport) const -> void {
	if (active_device) {
		active_device->cmd_set_viewport(m_cmd, viewport);
	}
}

auto gse::dx12::commands::set_scissor(const rect_t<vec2i>& scissor) const -> void {
	if (active_device) {
		active_device->cmd_set_scissor(m_cmd, scissor);
	}
}

auto gse::dx12::commands::set_vertex_input_none() const -> void {
	static std::once_flag flag;
	note_no_op(flag, "set_vertex_input_none", "the bound PSO's state applies");
}

auto gse::dx12::commands::set_topology(gpu::topology) const -> void {
	static std::once_flag flag;
	note_no_op(flag, "set_topology", "the bound PSO's state applies");
}

auto gse::dx12::commands::set_polygon_mode(gpu::polygon_mode) const -> void {
	static std::once_flag flag;
	note_no_op(flag, "set_polygon_mode", "the bound PSO's state applies");
}

auto gse::dx12::commands::set_cull_mode(gpu::cull_mode) const -> void {
	static std::once_flag flag;
	note_no_op(flag, "set_cull_mode", "the bound PSO's state applies");
}

auto gse::dx12::commands::set_front_face(gpu::front_face) const -> void {
	static std::once_flag flag;
	note_no_op(flag, "set_front_face", "the bound PSO's state applies");
}

auto gse::dx12::commands::set_depth_test_enable(bool) const -> void {
	static std::once_flag flag;
	note_no_op(flag, "set_depth_test_enable", "the bound PSO's state applies");
}

auto gse::dx12::commands::set_depth_write_enable(bool) const -> void {
	static std::once_flag flag;
	note_no_op(flag, "set_depth_write_enable", "the bound PSO's state applies");
}

auto gse::dx12::commands::set_depth_compare_op(gpu::compare_op) const -> void {
	static std::once_flag flag;
	note_no_op(flag, "set_depth_compare_op", "the bound PSO's state applies");
}

auto gse::dx12::commands::set_depth_bias_enable(bool) const -> void {
	static std::once_flag flag;
	note_no_op(flag, "set_depth_bias_enable", "the bound PSO's state applies");
}

auto gse::dx12::commands::set_depth_bias(float, float, float) const -> void {
	static std::once_flag flag;
	note_no_op(flag, "set_depth_bias", "the bound PSO's state applies");
}

auto gse::dx12::commands::set_depth_clamp_enable(bool) const -> void {
	static std::once_flag flag;
	note_no_op(flag, "set_depth_clamp_enable", "the bound PSO's state applies");
}

auto gse::dx12::commands::set_depth_bounds_test_enable(bool) const -> void {
	static std::once_flag flag;
	note_no_op(flag, "set_depth_bounds_test_enable", "the bound PSO's state applies");
}

auto gse::dx12::commands::set_stencil_test_enable(bool) const -> void {
	static std::once_flag flag;
	note_no_op(flag, "set_stencil_test_enable", "the bound PSO's state applies");
}

auto gse::dx12::commands::set_line_width(float) const -> void {
	static std::once_flag flag;
	note_no_op(flag, "set_line_width", "the bound PSO's state applies");
}

auto gse::dx12::commands::set_rasterizer_discard_enable(bool) const -> void {
	static std::once_flag flag;
	note_no_op(flag, "set_rasterizer_discard_enable", "the bound PSO's state applies");
}

auto gse::dx12::commands::set_primitive_restart_enable(bool) const -> void {
	static std::once_flag flag;
	note_no_op(flag, "set_primitive_restart_enable", "the bound PSO's state applies");
}

auto gse::dx12::commands::set_rasterization_samples(gpu::sample_count) const -> void {
	static std::once_flag flag;
	note_no_op(flag, "set_rasterization_samples", "the bound PSO's state applies");
}

auto gse::dx12::commands::set_sample_mask(gpu::sample_count, std::uint32_t) const -> void {
	static std::once_flag flag;
	note_no_op(flag, "set_sample_mask", "the bound PSO's state applies");
}

auto gse::dx12::commands::set_alpha_to_coverage_enable(bool) const -> void {
	static std::once_flag flag;
	note_no_op(flag, "set_alpha_to_coverage_enable", "the bound PSO's state applies");
}

auto gse::dx12::commands::set_alpha_to_one_enable(bool) const -> void {
	static std::once_flag flag;
	note_no_op(flag, "set_alpha_to_one_enable", "the bound PSO's state applies");
}

auto gse::dx12::commands::set_logic_op_enable(bool) const -> void {
	static std::once_flag flag;
	note_no_op(flag, "set_logic_op_enable", "the bound PSO's state applies");
}

auto gse::dx12::commands::set_color_blend_enable(std::uint32_t, std::span<const std::uint8_t>) const -> void {
	static std::once_flag flag;
	note_no_op(flag, "set_color_blend_enable", "the bound PSO's state applies");
}

auto gse::dx12::commands::set_color_blend_equation(std::uint32_t, std::span<const gpu::color_blend_equation>) const -> void {
	static std::once_flag flag;
	note_no_op(flag, "set_color_blend_equation", "the bound PSO's state applies");
}

auto gse::dx12::commands::set_color_write_mask(std::uint32_t, std::span<const gpu::color_component_flags>) const -> void {
	static std::once_flag flag;
	note_no_op(flag, "set_color_write_mask", "the bound PSO's state applies");
}

auto gse::dx12::commands::set_blend_constants(std::array<float, 4>) const -> void {
	static std::once_flag flag;
	note_no_op(flag, "set_blend_constants", "the bound PSO's state applies");
}

auto gse::dx12::commands::copy_buffer(const gpu::handle<gpu::buffer> src, const gpu::handle<gpu::buffer> dst, const gpu::buffer_copy_region& region) const -> void {
	auto* list = std::bit_cast<directx::ID3D12GraphicsCommandList*>(m_cmd);
	auto* src_res = std::bit_cast<directx::ID3D12Resource*>(src);
	auto* dst_res = std::bit_cast<directx::ID3D12Resource*>(dst);
	if (list && src_res && dst_res) {
		list->CopyBufferRegion(dst_res, region.dst_offset, src_res, region.src_offset, region.size);
	}
}

auto gse::dx12::commands::fill_buffer(const gpu::handle<gpu::buffer> dst, const gpu::device_size offset, const gpu::device_size size, const std::uint32_t data) const -> void {
	constexpr gpu::device_size max_immediate_fill_bytes = 256;
	auto* list = std::bit_cast<directx::ID3D12GraphicsCommandList*>(m_cmd);
	auto* dst_res = std::bit_cast<directx::ID3D12Resource*>(dst);
	if (!list || !dst_res || !active_device) {
		return;
	}
	if (data != 0) {
		assert(size <= max_immediate_fill_bytes && size % 4 == 0, "dx12 fill_buffer writes non-zero values one dword at a time, so it takes at most {} B in whole dwords; got {} B of {:#x}", max_immediate_fill_bytes, size, data);
		const auto base = directx::gpu_address(dst_res) + offset;
		for (gpu::device_size word = 0; word < size; word += 4) {
			directx::write_buffer_immediate(list, base + word, data);
		}
		return;
	}
	auto* src = active_device->fill_source_buffer();
	if (!src) {
		return;
	}
	constexpr gpu::device_size chunk = 4ull * 1024 * 1024;
	gpu::device_size written = 0;
	while (written < size) {
		const gpu::device_size step = std::min(chunk, size - written);
		list->CopyBufferRegion(dst_res, offset + written, src, 0, step);
		written += step;
	}
}

auto gse::dx12::commands::copy_buffer_to_image(const gpu::handle<gpu::buffer> src, const gpu::handle<gpu::image> dst, const std::span<const gpu::buffer_image_copy_region> regions) const -> void {
	auto* list = std::bit_cast<directx::ID3D12GraphicsCommandList*>(m_cmd);
	auto* src_res = std::bit_cast<directx::ID3D12Resource*>(src);
	auto* dst_res = std::bit_cast<directx::ID3D12Resource*>(dst);
	if (!list || !src_res || !dst_res || !active_device) {
		return;
	}
	for (const auto& region : regions) {
		assert(region.buffer_row_length == 0, "dx12 copy_buffer_to_image sources the device row pitch; got buffer_row_length={}", region.buffer_row_length);
		assert(region.image_subresource.base_array_layer == 0, "dx12 copy_buffer_to_image only implements array layer 0; got {}", region.image_subresource.base_array_layer);
		directx::copy_buffer_to_texture(
			active_device->raw_device(),
			list,
			src_res,
			dst_res,
			region.buffer_offset,
			{
				.dst_x = region.image_offset.x(),
				.dst_y = region.image_offset.y(),
				.width = region.image_extent.x(),
				.height = region.image_extent.y(),
				.dst_subresource = region.image_subresource.mip_level,
			}
		);
	}
}

namespace gse::dx12 {
	auto present_copy_enter(directx::ID3D12GraphicsCommandList* list, directx::ID3D12Resource* resource, const bool as_source) -> bool {
		if (!active_device || !active_device->is_present_image(resource)) {
			return false;
		}
		const auto b = directx::texture_layout_barrier(
			resource,
			directx::sync_all,
			directx::access_common,
			directx::layout_common,
			directx::sync_copy,
			as_source ? directx::access_copy_source : directx::access_copy_dest,
			as_source ? directx::layout_copy_source : directx::layout_copy_dest
		);
		directx::barrier(list, nullptr, 0, &b, 1);
		return true;
	}

	auto present_copy_leave(directx::ID3D12GraphicsCommandList* list, directx::ID3D12Resource* resource, const bool as_source) -> void {
		const auto b = directx::texture_layout_barrier(
			resource,
			directx::sync_copy,
			as_source ? directx::access_copy_source : directx::access_copy_dest,
			as_source ? directx::layout_copy_source : directx::layout_copy_dest,
			directx::sync_all,
			directx::access_common,
			directx::layout_common
		);
		directx::barrier(list, nullptr, 0, &b, 1);
	}
}

auto gse::dx12::commands::copy_image_to_buffer(const gpu::handle<gpu::image> src, const gpu::handle<gpu::buffer> dst, const std::span<const gpu::buffer_image_copy_region> regions) const -> void {
	auto* list = std::bit_cast<directx::ID3D12GraphicsCommandList*>(m_cmd);
	auto* src_res = std::bit_cast<directx::ID3D12Resource*>(src);
	auto* dst_res = std::bit_cast<directx::ID3D12Resource*>(dst);
	if (!list || !src_res || !dst_res || !active_device) {
		return;
	}
	const bool src_present = present_copy_enter(list, src_res, true);
	for (const auto& region : regions) {
		assert(region.buffer_row_length == 0, "dx12 copy_image_to_buffer sources the device row pitch; got buffer_row_length={}", region.buffer_row_length);
		assert(region.image_subresource.base_array_layer == 0, "dx12 copy_image_to_buffer only implements array layer 0; got {}", region.image_subresource.base_array_layer);
		directx::copy_texture_to_buffer(
			active_device->raw_device(),
			list,
			src_res,
			dst_res,
			region.buffer_offset,
			{
				.src_x = region.image_offset.x(),
				.src_y = region.image_offset.y(),
				.width = region.image_extent.x(),
				.height = region.image_extent.y(),
				.src_subresource = region.image_subresource.mip_level,
			}
		);
	}
	if (src_present) {
		present_copy_leave(list, src_res, true);
	}
}

auto gse::dx12::commands::blit_image(const gpu::handle<gpu::image> src, const gpu::handle<gpu::image> dst, const gpu::image_blit_region& region, gpu::sampler_filter) const -> void {
	auto* list = std::bit_cast<directx::ID3D12GraphicsCommandList*>(m_cmd);
	auto* src_res = std::bit_cast<directx::ID3D12Resource*>(src);
	auto* dst_res = std::bit_cast<directx::ID3D12Resource*>(dst);
	if (!list || !src_res || !dst_res) {
		return;
	}

	const vec3i src_size = region.src_offsets[1] - region.src_offsets[0];
	const vec3i dst_size = region.dst_offsets[1] - region.dst_offsets[0];
	assert(
		src_size == dst_size,
		"dx12 blit_image cannot rescale; d3d12 copies are 1:1. Source {} destination {}: size the destination to the frame target",
		src_size,
		dst_size
	);
	assert(
		directx::copyable_textures(src_res, dst_res),
		"dx12 blit_image cannot convert formats; d3d12 copies stay within a format family. Give the destination the frame target's format"
	);

	const bool src_present = present_copy_enter(list, src_res, true);
	const bool dst_present = present_copy_enter(list, dst_res, false);
	directx::copy_texture_region(
		list,
		src_res,
		dst_res,
		{
			.src_x = region.src_offsets[0].x(),
			.src_y = region.src_offsets[0].y(),
			.dst_x = region.dst_offsets[0].x(),
			.dst_y = region.dst_offsets[0].y(),
			.width = static_cast<std::uint32_t>(src_size.x()),
			.height = static_cast<std::uint32_t>(src_size.y()),
			.src_subresource = region.src_subresource.mip_level,
			.dst_subresource = region.dst_subresource.mip_level,
		}
	);
	if (src_present) {
		present_copy_leave(list, src_res, true);
	}
	if (dst_present) {
		present_copy_leave(list, dst_res, false);
	}
}

auto gse::dx12::commands::copy_image(const gpu::handle<gpu::image> src, const gpu::handle<gpu::image> dst, const gpu::image_copy_region& region) const -> void {
	auto* list = std::bit_cast<directx::ID3D12GraphicsCommandList*>(m_cmd);
	auto* src_res = std::bit_cast<directx::ID3D12Resource*>(src);
	auto* dst_res = std::bit_cast<directx::ID3D12Resource*>(dst);
	if (!list || !src_res || !dst_res) {
		return;
	}
	const bool src_present = present_copy_enter(list, src_res, true);
	const bool dst_present = present_copy_enter(list, dst_res, false);
	directx::copy_texture_region(
		list,
		src_res,
		dst_res,
		{
			.src_x = region.src_offset.x(),
			.src_y = region.src_offset.y(),
			.dst_x = region.dst_offset.x(),
			.dst_y = region.dst_offset.y(),
			.width = region.extent.x(),
			.height = region.extent.y(),
			.src_subresource = region.src_subresource.mip_level,
			.dst_subresource = region.dst_subresource.mip_level,
		}
	);
	if (src_present) {
		present_copy_leave(list, src_res, true);
	}
	if (dst_present) {
		present_copy_leave(list, dst_res, false);
	}
}

auto gse::dx12::commands::release_swapchain_image_to_present(gpu::handle<gpu::image>, gpu::pipeline_stage_flags, gpu::access_flags) const -> void {}

auto gse::dx12::commands::draw(const std::uint32_t vertex_count, const std::uint32_t instance_count, const std::uint32_t first_vertex, const std::uint32_t first_instance) const -> void {
	if (active_device) {
		active_device->cmd_draw(m_cmd, vertex_count, instance_count, first_vertex, first_instance);
	}
}

auto gse::dx12::commands::draw_indexed(const std::uint32_t index_count, const std::uint32_t instance_count, const std::uint32_t first_index, const std::int32_t vertex_offset, const std::uint32_t first_instance) const -> void {
	if (active_device) {
		active_device->cmd_draw_indexed(m_cmd, index_count, instance_count, first_index, vertex_offset, first_instance);
	}
}

auto gse::dx12::commands::draw_mesh_tasks(const std::uint32_t group_count_x, const std::uint32_t group_count_y, const std::uint32_t group_count_z) const -> void {
	if (active_device) {
		active_device->cmd_draw_mesh_tasks(m_cmd, group_count_x, group_count_y, group_count_z);
	}
}

auto gse::dx12::commands::build_acceleration_structures(const gpu::acceleration_structure_build_geometry_info& geometry_info, const std::span<const gpu::acceleration_structure_build_range_info* const> range_infos) const -> void {
	auto* list = std::bit_cast<directx::ID3D12GraphicsCommandList*>(m_cmd);
	if (!list || geometry_info.geometries.empty() || range_infos.empty()) {
		return;
	}
	const auto& geometry = geometry_info.geometries[0];
	const auto dst = geometry_info.dst.value;
	const auto scratch = geometry_info.scratch_address;
	if (geometry_info.type == gpu::acceleration_structure_type::bottom_level) {
		const directx::blas_triangles triangles{
			.vertex_format = blas_vertex_format_of(geometry.triangles.vertex_format),
			.vertex_address = geometry.triangles.vertex_data,
			.vertex_stride = geometry.triangles.vertex_stride,
			.vertex_count = geometry.triangles.max_vertex + 1,
			.index_format = index_format_of(geometry.triangles.index_type),
			.index_address = geometry.triangles.index_data,
			.prim_count = range_infos[0]->primitive_count,
		};
		directx::build_blas(list, dst, geometry_info.src.value, scratch, triangles, acceleration_structure_build_flags_of(geometry_info.flags, geometry_info.mode));
	}
	else {
		const bool allow_update = geometry_info.flags.test(gpu::build_acceleration_structure_flag::allow_update);
		directx::build_tlas(list, dst, scratch, geometry.instances.data, range_infos[0]->primitive_count, allow_update);
	}
}