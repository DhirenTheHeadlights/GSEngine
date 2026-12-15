export module gse.gpu:device_vulkan_backend;

import std;

import :video_backend;
import :command_dispatch;

import gse.assert;
import gse.gpu_backend;
import gse.vulkan;
import gse.os;
import gse.ecs;
import gse.concurrency;
import gse.math;

export namespace gse::gpu {
	struct vulkan_device_backend {
		vulkan::aftermath aftermath;
		vulkan::instance instance;
		vulkan::device device_config;
		vulkan::queue queue;
		vulkan::command command;
		vulkan::worker_command_pools worker_pools;

		[[nodiscard]] auto handle() const -> device_handle;

		[[nodiscard]] auto queue_family(
			queue_type queue_type
		) const -> std::uint32_t;

		auto wait_idle() const -> void;

		[[nodiscard]] auto timestamp_period() const -> float;

		[[nodiscard]] auto calibrated_timestamp(
			queue_type queue
		) const -> std::optional<timestamp_calibration>;

		auto wait_for_crash_dump() -> void;

		[[nodiscard]] auto fault_enabled() const -> bool;

		[[nodiscard]] auto vendor_binary_fault_enabled() const -> bool;

		[[nodiscard]] auto query_fault_counts(
			device_fault_counts& counts
		) const -> result;

		[[nodiscard]] auto query_fault_info(
			device_fault_counts& counts,
			device_fault_info& info
		) const -> result;

		auto record_buffer_fill_u32(
			command_buffer_handle cmd,
			gpu::handle<buffer> buf,
			device_size offset,
			std::uint32_t value
		) -> void;

		auto record_checkpoint(
			command_buffer_handle cmd,
			std::uint64_t marker
		) -> void;

		[[nodiscard]] auto queue_checkpoints(
			queue_type queue_type
		) const -> std::vector<queue_checkpoint>;

		auto cmd_reset(
			command_buffer_handle cmd
		) -> void;

		auto cmd_begin(
			command_buffer_handle cmd
		) -> void;

		auto cmd_end(
			command_buffer_handle cmd
		) -> void;

		auto cmd_pipeline_barrier(
			command_buffer_handle cmd,
			const dependency_info& dep
		) -> void;

		auto cmd_release_swapchain_to_present(
			command_buffer_handle cmd,
			gpu::handle<image> img,
			pipeline_stage_flags src_stages,
			access_flags src_access
		) -> void;

		auto begin_debug_event(
			command_buffer_handle cmd,
			std::string_view label
		) -> void;

		auto end_debug_event(
			command_buffer_handle cmd
		) -> void;

		[[nodiscard]] auto frame_command_buffer(
			queue_type queue_type,
			std::uint32_t frame_index
		) const -> command_buffer_handle;

		[[nodiscard]] auto submit(
			queue_type queue_type,
			const submit_info& info,
			gpu::handle<fence> signal_fence
		) -> result;

		[[nodiscard]] auto present(
			const present_info& info
		) -> result;

		[[nodiscard]] auto wait_for_fence(
			gpu::handle<fence> f,
			std::uint64_t timeout_ns
		) const -> result;

		auto reset_fence(
			gpu::handle<fence> f
		) const -> void;

		auto reset_worker_command_pools(
			std::uint32_t frame_index
		) -> void;

		[[nodiscard]] auto acquire_worker_command_buffer(
			queue_type queue_type,
			std::size_t worker_index,
			std::uint32_t frame_index
		) -> command_buffer_handle;

		[[nodiscard]] auto create_image_unbound(
			const image_create_info& info
		) const -> std::pair<gpu::handle<image>, memory_requirements>;

		[[nodiscard]] auto create_buffer_unbound(
			const buffer_desc& info
		) const -> std::pair<gpu::handle<buffer>, memory_requirements>;

		[[nodiscard]] auto create_shared_surface(
			const shared_surface_desc& desc
		) const -> std::expected<shared_surface, std::string>;

		[[nodiscard]] auto import_shared_surface(
			const shared_surface_desc& desc,
			void* handle
		) const -> std::expected<shared_surface, std::string>;

		auto destroy_shared_surface(
			const shared_surface& surface
		) const -> void;

		[[nodiscard]] auto readback_layout(
			image_format format,
			vec2u extent
		) const -> image_readback_layout;

		auto bind_image_memory(
			gpu::handle<image> img,
			device_memory mem,
			device_size offset
		) const -> void;

		auto bind_buffer_memory(
			gpu::handle<buffer> buf,
			device_memory mem,
			device_size offset
		) const -> void;

		[[nodiscard]] auto create_image_view(
			gpu::handle<image> img,
			const image_view_create_info& info
		) const -> gpu::handle<image_view>;

		[[nodiscard]] auto allocate_aliased_memory(
			device_size size,
			std::uint32_t memory_type_index
		) const -> device_memory;

		auto free_aliased_memory(
			device_memory mem
		) const -> void;

		[[nodiscard]] auto find_memory_type_index(
			std::uint32_t type_bits,
			memory_property_flags required
		) const -> std::uint32_t;

		auto host_upload_image_layers(
			gpu::handle<image> img,
			std::span<const void* const> layer_pointers,
			vec2u extent
		) const -> void;

		auto begin_one_time_commands(
			command_buffer_handle cmd
		) -> void;

		auto end_commands(
			command_buffer_handle cmd
		) -> void;

		[[nodiscard]] auto create_transient_command_pool(
			std::uint32_t family
		) -> transient_pool_handle;

		[[nodiscard]] auto allocate_transient_primary(
			transient_pool_handle pool
		) -> command_buffer_handle;

		auto transient_pool_try_reset(
			transient_pool_handle pool,
			std::uint64_t queue_progress
		) -> void;

		auto transient_pool_mark_in_use(
			transient_pool_handle pool,
			std::uint64_t value
		) -> void;

		auto transient_pool_reset_all(
			transient_pool_handle pool
		) -> void;

		[[nodiscard]] auto create_shader_program(
			const shader_program_create_info& info
		) -> shader_program;

		[[nodiscard]] auto create_semaphore() -> gpu::handle<semaphore>;

		[[nodiscard]] auto create_timeline_semaphore(
			std::uint64_t initial_value
		) -> gpu::handle<semaphore>;

		[[nodiscard]] auto create_exportable_semaphore() -> gpu::handle<semaphore>;

		[[nodiscard]] auto export_semaphore_handle(
			gpu::handle<semaphore> semaphore
		) const -> std::expected<void*, std::string>;

		[[nodiscard]] auto import_semaphore_handle(
			void* handle
		) -> std::expected<gpu::handle<semaphore>, std::string>;

		[[nodiscard]] auto create_fence(
			bool signaled
		) -> gpu::handle<fence>;

		auto retire_semaphore(
			gpu::handle<semaphore> semaphore
		) -> void;

		auto retire_fence(
			gpu::handle<fence> fence
		) -> void;

		auto retire_query_pool(
			gpu::handle<query_pool> pool
		) -> void;

		auto retire_buffer(
			gpu::handle<buffer> buffer
		) -> void;

		auto retire_image(
			gpu::handle<image> image,
			gpu::handle<image_view> view
		) -> void;

		[[nodiscard]] auto semaphore_counter_value(
			gpu::handle<semaphore> semaphore
		) const -> std::uint64_t;

		auto wait_semaphore(
			gpu::handle<semaphore> semaphore,
			std::uint64_t value
		) const -> void;

		[[nodiscard]] auto wait_semaphore_for(
			gpu::handle<semaphore> semaphore,
			std::uint64_t value,
			time timeout
		) const -> bool;

		[[nodiscard]] auto create_timestamp_query_pool(
			std::uint32_t capacity,
			std::string_view label
		) -> gpu::handle<query_pool>;

		[[nodiscard]] auto create_pipeline_stats_query_pool(
			std::uint32_t capacity,
			pipeline_statistic_flags statistics,
			std::string_view label
		) -> gpu::handle<query_pool>;

		[[nodiscard]] auto query_pool_results(
			gpu::handle<query_pool> pool,
			std::uint32_t first_query,
			std::uint32_t query_count,
			std::uint64_t stride
		) const -> std::pair<query_status, std::vector<std::uint64_t>>;

		[[nodiscard]] auto create_swapchain(
			surface surface,
			vec2i framebuffer_size,
			present_mode mode,
			swap_chain_handle old_handle
		) -> expected<swap_chain_info>;

		[[nodiscard]] auto resize_swapchain_in_place(
			swap_chain_handle swapchain,
			vec2i framebuffer_size
		) -> bool;

		[[nodiscard]] auto boot_surface() const -> surface;

		[[nodiscard]] auto recreate_surface(
			const window::window_surface& win,
			swap_chain_handle current_swapchain
		) -> surface;

		[[nodiscard]] auto create_surface(
			native_window_handle handle
		) -> surface;

		auto destroy_surface(
			surface surface
		) -> void;

		[[nodiscard]] auto acquire_swapchain_image(
			swap_chain_handle swapchain,
			gpu::handle<semaphore> wait_semaphore,
			std::uint64_t timeout_ns
		) const -> acquire_next_image_result;

		auto wait_swapchain_release_fences(
			swap_chain_handle swapchain
		) const -> void;

		auto reset_swapchain_release_fence(
			swap_chain_handle swapchain,
			std::uint32_t image_index
		) const -> void;

		[[nodiscard]] auto swapchain_release_fence(
			swap_chain_handle swapchain,
			std::uint32_t image_index
		) const -> gpu::handle<fence>;

		[[nodiscard]] auto swapchain_past_presentation_timing(
			swap_chain_handle swapchain
		) const -> std::vector<past_present_timing>;

		[[nodiscard]] auto create_blas(
			const acceleration_structure_geometry& geometry,
			std::uint32_t prim_count,
			build_acceleration_structure_flags flags
		) -> blas;

		[[nodiscard]] auto create_tlas(
			std::uint32_t max_instances
		) -> tlas;

		[[nodiscard]] auto query_blas_build_sizes(
			const acceleration_structure_geometry& geometry,
			std::uint32_t prim_count,
			build_acceleration_structure_flags flags
		) const -> acceleration_structure_build_sizes;

		[[nodiscard]] auto acceleration_structure_scratch_alignment() const -> device_size;

		[[nodiscard]] auto create_buffer(
			const buffer_desc& desc,
			std::string_view tag,
			const std::source_location& loc
		) -> buffer;

		[[nodiscard]] auto create_image(
			const image_desc& desc,
			std::string_view tag
		) -> image;

		[[nodiscard]] auto buffer_slot(
			gpu::handle<buffer> buffer
		) const -> bindless_slot;

		[[nodiscard]] auto buffer_address(
			gpu::handle<buffer> buffer
		) const -> device_address;

		[[nodiscard]] auto buffer_size(
			gpu::handle<buffer> buffer
		) const -> device_size;

		[[nodiscard]] auto buffer_mapped(
			gpu::handle<buffer> buffer
		) const -> std::byte*;

		[[nodiscard]] auto image_sampled_slot(
			gpu::handle<image> image
		) const -> bindless_slot;

		[[nodiscard]] auto image_storage_slot(
			gpu::handle<image> image
		) const -> bindless_slot;

		[[nodiscard]] auto image_format_of(
			gpu::handle<image> image
		) const -> image_format;

		[[nodiscard]] auto image_extent(
			gpu::handle<image> image
		) const -> vec3u;

		[[nodiscard]] auto image_view_of(
			gpu::handle<image> image
		) const -> gpu::handle<image_view>;

		[[nodiscard]] auto allocate_buffer_slot() -> bindless_handle;

		[[nodiscard]] auto allocate_image_slot() -> bindless_handle;

		[[nodiscard]] auto allocate_acceleration_structure_slot() -> bindless_handle;

		auto write_storage_buffer(
			bindless_slot slot,
			device_address address,
			device_size size
		) -> void;

		auto write_acceleration_structure(
			bindless_slot slot,
			device_address as_address
		) -> void;

		auto write_sampled_image(
			bindless_slot slot,
			const image& img
		) -> void;

		[[nodiscard]] auto register_sampler(
			const sampler_desc& desc
		) -> bindless_handle;

		[[nodiscard]] auto register_texture(
			const image& img,
			const sampler_desc& desc
		) -> bindless_handle;

		[[nodiscard]] auto bindless_resource_heap_binding() const -> bindless_heap_binding;

		[[nodiscard]] auto bindless_sampler_heap_binding() const -> bindless_heap_binding;

		[[nodiscard]] auto max_push_data_size() const -> std::uint32_t;

		[[nodiscard]] auto capabilities() const -> backend_capabilities;

		auto collect_garbage() -> void;

		[[nodiscard]] auto make_video_encoder_backend(
			const encode_desc& desc
		) -> std::unique_ptr<video_encoder_backend>;
	};

	struct vulkan_backend_creation {
		std::unique_ptr<vulkan_device_backend> backend;
		const command_dispatch* commands = nullptr;
		image_format surface_format = image_format::b8g8r8a8_unorm;
		bool video_encode_enabled = false;
	};

	[[nodiscard]] auto create_vulkan_device_backend(
		std::optional<shared_view<window::data>> win,
		bool validation_layers_enabled,
		device_settings& cfg
	) -> expected<vulkan_backend_creation>;
}

auto gse::gpu::vulkan_device_backend::handle() const -> device_handle {
	return device_config.device_handle();
}

auto gse::gpu::vulkan_device_backend::queue_family(const queue_type queue_type) const -> std::uint32_t {
	return device_config.queue_family(queue_type);
}

auto gse::gpu::vulkan_device_backend::wait_idle() const -> void {
	device_config.wait_idle(queue);
}

auto gse::gpu::vulkan_device_backend::timestamp_period() const -> float {
	return device_config.timestamp_period();
}

auto gse::gpu::vulkan_device_backend::calibrated_timestamp(const queue_type queue) const -> std::optional<timestamp_calibration> {
	return device_config.calibrated_timestamp(queue);
}

auto gse::gpu::vulkan_device_backend::wait_for_crash_dump() -> void {
	aftermath.wait_for_crash_dump();
}

auto gse::gpu::vulkan_device_backend::fault_enabled() const -> bool {
	return device_config.fault_enabled();
}

auto gse::gpu::vulkan_device_backend::vendor_binary_fault_enabled() const -> bool {
	return device_config.vendor_binary_fault_enabled();
}

auto gse::gpu::vulkan_device_backend::query_fault_counts(device_fault_counts& counts) const -> result {
	return device_config.query_fault_counts(counts);
}

auto gse::gpu::vulkan_device_backend::query_fault_info(device_fault_counts& counts, device_fault_info& info) const -> result {
	return device_config.query_fault_info(counts, info);
}

auto gse::gpu::vulkan_device_backend::record_buffer_fill_u32(const command_buffer_handle cmd, const gpu::handle<buffer> buf, const device_size offset, const std::uint32_t value) -> void {
	vulkan::commands(cmd).fill_buffer(buf, offset, sizeof(std::uint32_t), value);
}

auto gse::gpu::vulkan_device_backend::record_checkpoint(const command_buffer_handle cmd, const std::uint64_t marker) -> void {
	if (device_config.diagnostic_checkpoints_enabled()) {
		vulkan::commands(cmd).set_checkpoint(marker);
	}
}

auto gse::gpu::vulkan_device_backend::queue_checkpoints(const queue_type queue_type) const -> std::vector<queue_checkpoint> {
	if (!device_config.diagnostic_checkpoints_enabled()) {
		return {};
	}
	return queue.checkpoints(queue_type);
}

auto gse::gpu::vulkan_device_backend::cmd_reset(const command_buffer_handle cmd) -> void {
	vulkan::commands(cmd).reset();
}

auto gse::gpu::vulkan_device_backend::cmd_begin(const command_buffer_handle cmd) -> void {
	vulkan::commands(cmd).begin();
}

auto gse::gpu::vulkan_device_backend::cmd_end(const command_buffer_handle cmd) -> void {
	vulkan::commands(cmd).end();
}

auto gse::gpu::vulkan_device_backend::cmd_pipeline_barrier(const command_buffer_handle cmd, const dependency_info& dep) -> void {
	vulkan::commands(cmd).pipeline_barrier(dep);
}

auto gse::gpu::vulkan_device_backend::cmd_release_swapchain_to_present(const command_buffer_handle cmd, const gpu::handle<image> img, const pipeline_stage_flags src_stages, const access_flags src_access) -> void {
	vulkan::commands(cmd).release_swapchain_image_to_present(img, src_stages, src_access);
}

auto gse::gpu::vulkan_device_backend::begin_debug_event(const command_buffer_handle cmd, const std::string_view label) -> void {
	vulkan::commands(cmd).begin_debug_label(label);
}

auto gse::gpu::vulkan_device_backend::end_debug_event(const command_buffer_handle cmd) -> void {
	vulkan::commands(cmd).end_debug_label();
}

auto gse::gpu::vulkan_device_backend::frame_command_buffer(const queue_type queue_type, const std::uint32_t frame_index) const -> command_buffer_handle {
	return command.frame_command_buffer(queue_type, frame_index);
}

auto gse::gpu::vulkan_device_backend::submit(const queue_type queue_type, const submit_info& info, const gpu::handle<fence> signal_fence) -> result {
	return queue.submit(queue_type, info, signal_fence);
}

auto gse::gpu::vulkan_device_backend::present(const present_info& info) -> result {
	return queue.present(info);
}

auto gse::gpu::vulkan_device_backend::wait_for_fence(const gpu::handle<fence> f, const std::uint64_t timeout_ns) const -> result {
	return device_config.wait_for_fence(f, timeout_ns);
}

auto gse::gpu::vulkan_device_backend::reset_fence(const gpu::handle<fence> f) const -> void {
	device_config.reset_fence(f);
}

auto gse::gpu::vulkan_device_backend::reset_worker_command_pools(const std::uint32_t frame_index) -> void {
	worker_pools.reset_frame(frame_index);
}

auto gse::gpu::vulkan_device_backend::acquire_worker_command_buffer(const queue_type queue_type, const std::size_t worker_index, const std::uint32_t frame_index) -> command_buffer_handle {
	return worker_pools.acquire_command_buffer(device_config, queue_type, worker_index, frame_index);
}

auto gse::gpu::vulkan_device_backend::create_image_unbound(const image_create_info& info) const -> std::pair<gpu::handle<image>, memory_requirements> {
	return device_config.create_image_unbound(info);
}

auto gse::gpu::vulkan_device_backend::create_buffer_unbound(const buffer_desc& info) const -> std::pair<gpu::handle<buffer>, memory_requirements> {
	return device_config.create_buffer_unbound(info);
}

auto gse::gpu::vulkan_device_backend::create_shared_surface(const shared_surface_desc& desc) const -> std::expected<shared_surface, std::string> {
	return device_config.create_shared_surface(desc);
}

auto gse::gpu::vulkan_device_backend::import_shared_surface(const shared_surface_desc& desc, void* handle) const -> std::expected<shared_surface, std::string> {
	return device_config.import_shared_surface(desc, handle);
}

auto gse::gpu::vulkan_device_backend::destroy_shared_surface(const shared_surface& surface) const -> void {
	device_config.destroy_shared_surface(surface);
}

auto gse::gpu::vulkan_device_backend::readback_layout(const image_format format, const vec2u extent) const -> image_readback_layout {
	const device_size row_pitch = static_cast<device_size>(extent.x()) * bytes_per_pixel(format);
	return {
		.row_pitch = row_pitch,
		.size = row_pitch * extent.y(),
	};
}

auto gse::gpu::vulkan_device_backend::bind_image_memory(const gpu::handle<image> img, const device_memory mem, const device_size offset) const -> void {
	device_config.bind_image_memory(img, mem, offset);
}

auto gse::gpu::vulkan_device_backend::bind_buffer_memory(const gpu::handle<buffer> buf, const device_memory mem, const device_size offset) const -> void {
	device_config.bind_buffer_memory(buf, mem, offset);
}

auto gse::gpu::vulkan_device_backend::create_image_view(const gpu::handle<image> img, const image_view_create_info& info) const -> gpu::handle<image_view> {
	return device_config.create_image_view(img, info);
}

auto gse::gpu::vulkan_device_backend::allocate_aliased_memory(const device_size size, const std::uint32_t memory_type_index) const -> device_memory {
	return device_config.allocate_aliased_memory(size, memory_type_index);
}

auto gse::gpu::vulkan_device_backend::free_aliased_memory(const device_memory mem) const -> void {
	device_config.free_aliased_memory(mem);
}

auto gse::gpu::vulkan_device_backend::find_memory_type_index(const std::uint32_t type_bits, const memory_property_flags required) const -> std::uint32_t {
	return device_config.find_memory_type_index(type_bits, required);
}

auto gse::gpu::vulkan_device_backend::host_upload_image_layers(const gpu::handle<image> img, const std::span<const void* const> layer_pointers, const vec2u extent) const -> void {
	device_config.host_upload_image_layers(img, layer_pointers, extent);
}

auto gse::gpu::vulkan_device_backend::begin_one_time_commands(const command_buffer_handle cmd) -> void {
	device_config.begin_one_time_commands(cmd);
}

auto gse::gpu::vulkan_device_backend::end_commands(const command_buffer_handle cmd) -> void {
	device_config.end_commands(cmd);
}

auto gse::gpu::vulkan_device_backend::create_transient_command_pool(const std::uint32_t family) -> transient_pool_handle {
	return device_config.create_transient_command_pool(family);
}

auto gse::gpu::vulkan_device_backend::allocate_transient_primary(const transient_pool_handle pool) -> command_buffer_handle {
	return device_config.allocate_transient_primary(pool);
}

auto gse::gpu::vulkan_device_backend::transient_pool_try_reset(const transient_pool_handle pool, const std::uint64_t queue_progress) -> void {
	device_config.transient_pool_try_reset(pool, queue_progress);
}

auto gse::gpu::vulkan_device_backend::transient_pool_mark_in_use(const transient_pool_handle pool, const std::uint64_t value) -> void {
	device_config.transient_pool_mark_in_use(pool, value);
}

auto gse::gpu::vulkan_device_backend::transient_pool_reset_all(const transient_pool_handle pool) -> void {
	device_config.transient_pool_reset_all(pool);
}

auto gse::gpu::vulkan_device_backend::create_shader_program(const shader_program_create_info& info) -> shader_program {
	return device_config.create_shader_program(info);
}

auto gse::gpu::vulkan_device_backend::create_semaphore() -> gpu::handle<semaphore> {
	return device_config.create_semaphore();
}

auto gse::gpu::vulkan_device_backend::create_timeline_semaphore(const std::uint64_t initial_value) -> gpu::handle<semaphore> {
	return device_config.create_timeline_semaphore(initial_value);
}

auto gse::gpu::vulkan_device_backend::create_exportable_semaphore() -> gpu::handle<semaphore> {
	return device_config.create_exportable_semaphore();
}

auto gse::gpu::vulkan_device_backend::export_semaphore_handle(const gpu::handle<semaphore> semaphore) const -> std::expected<void*, std::string> {
	return device_config.export_semaphore_handle(semaphore);
}

auto gse::gpu::vulkan_device_backend::import_semaphore_handle(void* handle) -> std::expected<gpu::handle<semaphore>, std::string> {
	return device_config.import_semaphore_handle(handle);
}

auto gse::gpu::vulkan_device_backend::create_fence(const bool signaled) -> gpu::handle<fence> {
	return device_config.create_fence(signaled);
}

auto gse::gpu::vulkan_device_backend::retire_semaphore(const gpu::handle<semaphore> semaphore) -> void {
	device_config.retire(semaphore);
}

auto gse::gpu::vulkan_device_backend::retire_fence(const gpu::handle<fence> fence) -> void {
	device_config.retire(fence);
}

auto gse::gpu::vulkan_device_backend::retire_query_pool(const gpu::handle<query_pool> pool) -> void {
	device_config.retire(pool);
}

auto gse::gpu::vulkan_device_backend::retire_buffer(const gpu::handle<buffer> buffer) -> void {
	device_config.retire(buffer);
}

auto gse::gpu::vulkan_device_backend::retire_image(const gpu::handle<image> image, const gpu::handle<image_view> view) -> void {
	device_config.retire(image, view);
}

auto gse::gpu::vulkan_device_backend::semaphore_counter_value(const gpu::handle<semaphore> semaphore) const -> std::uint64_t {
	return device_config.semaphore_counter_value(semaphore);
}

auto gse::gpu::vulkan_device_backend::wait_semaphore(const gpu::handle<semaphore> semaphore, const std::uint64_t value) const -> void {
	device_config.wait_semaphore(semaphore, value);
}

auto gse::gpu::vulkan_device_backend::wait_semaphore_for(const gpu::handle<semaphore> semaphore, const std::uint64_t value, const time timeout) const -> bool {
	return device_config.wait_semaphore_for(semaphore, value, timeout);
}

auto gse::gpu::vulkan_device_backend::create_timestamp_query_pool(const std::uint32_t capacity, const std::string_view label) -> gpu::handle<query_pool> {
	return device_config.create_timestamp_query_pool(capacity, label);
}

auto gse::gpu::vulkan_device_backend::create_pipeline_stats_query_pool(const std::uint32_t capacity, const pipeline_statistic_flags statistics, const std::string_view label) -> gpu::handle<query_pool> {
	return device_config.create_pipeline_stats_query_pool(capacity, statistics, label);
}

auto gse::gpu::vulkan_device_backend::query_pool_results(const gpu::handle<query_pool> pool, const std::uint32_t first_query, const std::uint32_t query_count, const std::uint64_t stride) const -> std::pair<query_status, std::vector<std::uint64_t>> {
	return device_config.query_pool_results(pool, first_query, query_count, stride);
}

auto gse::gpu::vulkan_device_backend::create_swapchain(const surface surface, const vec2i framebuffer_size, const present_mode mode, const swap_chain_handle old_handle) -> expected<swap_chain_info> {
	return device_config.create_swap_chain(surface, framebuffer_size, mode, instance.monitor_extent_of(surface), old_handle);
}

auto gse::gpu::vulkan_device_backend::resize_swapchain_in_place(const swap_chain_handle swapchain, const vec2i framebuffer_size) -> bool {
	return device_config.resize_swapchain_in_place(swapchain, vec2u{ static_cast<std::uint32_t>(framebuffer_size.x()), static_cast<std::uint32_t>(framebuffer_size.y()) });
}

auto gse::gpu::vulkan_device_backend::boot_surface() const -> surface {
	return instance.surface();
}

auto gse::gpu::vulkan_device_backend::create_surface(const native_window_handle handle) -> surface {
	return instance.create_owned_surface(handle);
}

auto gse::gpu::vulkan_device_backend::destroy_surface(const surface surface) -> void {
	instance.destroy_owned_surface(surface);
}

auto gse::gpu::vulkan_device_backend::recreate_surface(const window::window_surface& win, const swap_chain_handle current_swapchain) -> surface {
	device_config.wait_idle(queue);
	device_config.destroy_swapchain(current_swapchain);
	instance.destroy_surface();
	const auto created = instance.create_surface(win.handle);
	assert(created.has_value(), "Failed to recreate the Vulkan window surface");
	return instance.surface();
}

auto gse::gpu::vulkan_device_backend::acquire_swapchain_image(const swap_chain_handle swapchain, const gpu::handle<semaphore> wait_semaphore, const std::uint64_t timeout_ns) const -> acquire_next_image_result {
	return device_config.acquire_next_image(swapchain, wait_semaphore, timeout_ns);
}

auto gse::gpu::vulkan_device_backend::wait_swapchain_release_fences(const swap_chain_handle swapchain) const -> void {
	device_config.wait_swapchain_release_fences(swapchain);
}

auto gse::gpu::vulkan_device_backend::reset_swapchain_release_fence(const swap_chain_handle swapchain, const std::uint32_t image_index) const -> void {
	device_config.reset_swapchain_release_fence(swapchain, image_index);
}

auto gse::gpu::vulkan_device_backend::swapchain_release_fence(const swap_chain_handle swapchain, const std::uint32_t image_index) const -> gpu::handle<fence> {
	return device_config.swapchain_release_fence(swapchain, image_index);
}

auto gse::gpu::vulkan_device_backend::swapchain_past_presentation_timing(const swap_chain_handle swapchain) const -> std::vector<past_present_timing> {
	return device_config.swapchain_past_presentation_timing(swapchain);
}

auto gse::gpu::vulkan_device_backend::create_blas(const acceleration_structure_geometry& geometry, const std::uint32_t prim_count, const build_acceleration_structure_flags flags) -> blas {
	return device_config.create_blas(geometry, prim_count, flags);
}

auto gse::gpu::vulkan_device_backend::create_tlas(const std::uint32_t max_instances) -> tlas {
	return device_config.create_tlas(max_instances);
}

auto gse::gpu::vulkan_device_backend::query_blas_build_sizes(const acceleration_structure_geometry& geometry, const std::uint32_t prim_count, const build_acceleration_structure_flags flags) const -> acceleration_structure_build_sizes {
	return device_config.query_blas_build_sizes(geometry, prim_count, flags);
}

auto gse::gpu::vulkan_device_backend::acceleration_structure_scratch_alignment() const -> device_size {
	return device_config.acceleration_structure_scratch_alignment();
}

auto gse::gpu::vulkan_device_backend::create_buffer(const buffer_desc& desc, const std::string_view tag, const std::source_location& loc) -> buffer {
	return device_config.create_buffer(desc, tag, loc);
}

auto gse::gpu::vulkan_device_backend::create_image(const image_desc& desc, const std::string_view tag) -> image {
	return device_config.create_image(desc, tag);
}

auto gse::gpu::vulkan_device_backend::buffer_slot(const gpu::handle<buffer> buffer) const -> bindless_slot {
	return device_config.buffer_slot(buffer);
}

auto gse::gpu::vulkan_device_backend::buffer_address(const gpu::handle<buffer> buffer) const -> device_address {
	return device_config.buffer_address(buffer);
}

auto gse::gpu::vulkan_device_backend::buffer_size(const gpu::handle<buffer> buffer) const -> device_size {
	return device_config.buffer_size(buffer);
}

auto gse::gpu::vulkan_device_backend::buffer_mapped(const gpu::handle<buffer> buffer) const -> std::byte* {
	return device_config.buffer_mapped(buffer);
}

auto gse::gpu::vulkan_device_backend::image_sampled_slot(const gpu::handle<image> image) const -> bindless_slot {
	return device_config.image_sampled_slot(image);
}

auto gse::gpu::vulkan_device_backend::image_storage_slot(const gpu::handle<image> image) const -> bindless_slot {
	return device_config.image_storage_slot(image);
}

auto gse::gpu::vulkan_device_backend::image_format_of(const gpu::handle<image> image) const -> image_format {
	return device_config.image_format_of(image);
}

auto gse::gpu::vulkan_device_backend::image_extent(const gpu::handle<image> image) const -> vec3u {
	return device_config.image_extent(image);
}

auto gse::gpu::vulkan_device_backend::image_view_of(const gpu::handle<image> image) const -> gpu::handle<image_view> {
	return device_config.image_view(image);
}

auto gse::gpu::vulkan_device_backend::allocate_buffer_slot() -> bindless_handle {
	return device_config.allocate_buffer_slot();
}

auto gse::gpu::vulkan_device_backend::allocate_image_slot() -> bindless_handle {
	return device_config.allocate_image_slot();
}

auto gse::gpu::vulkan_device_backend::allocate_acceleration_structure_slot() -> bindless_handle {
	return device_config.allocate_acceleration_structure_slot();
}

auto gse::gpu::vulkan_device_backend::write_storage_buffer(const bindless_slot slot, const device_address address, const device_size size) -> void {
	device_config.write_storage_buffer(slot, address, size);
}

auto gse::gpu::vulkan_device_backend::write_acceleration_structure(const bindless_slot slot, const device_address as_address) -> void {
	device_config.write_acceleration_structure(slot, as_address);
}

auto gse::gpu::vulkan_device_backend::write_sampled_image(const bindless_slot slot, const image& img) -> void {
	device_config.write_sampled_image(slot, img);
}

auto gse::gpu::vulkan_device_backend::register_sampler(const sampler_desc& desc) -> bindless_handle {
	return device_config.register_sampler(desc);
}

auto gse::gpu::vulkan_device_backend::register_texture(const image& img, const sampler_desc& desc) -> bindless_handle {
	return device_config.register_texture(img, desc);
}

auto gse::gpu::vulkan_device_backend::bindless_resource_heap_binding() const -> bindless_heap_binding {
	return device_config.bindless_resource_heap_binding();
}

auto gse::gpu::vulkan_device_backend::bindless_sampler_heap_binding() const -> bindless_heap_binding {
	return device_config.bindless_sampler_heap_binding();
}

auto gse::gpu::vulkan_device_backend::max_push_data_size() const -> std::uint32_t {
	return static_cast<std::uint32_t>(device_config.descriptor_heap_properties().max_push_data_size);
}

auto gse::gpu::vulkan_device_backend::capabilities() const -> backend_capabilities {
	return {
		.ray_queries = true,
		.shader_target = true,
		.mesh_shaders = true,
		.bindless_texture_table = true,
		.shader_int64 = true,
		.untyped_atomics = true,
		.shared_surface_export = true,
	};
}

auto gse::gpu::vulkan_device_backend::collect_garbage() -> void {
	device_config.collect_garbage();
}

auto gse::gpu::create_vulkan_device_backend(const std::optional<shared_view<window::data>> win, const bool validation_layers_enabled, device_settings& cfg) -> expected<vulkan_backend_creation> {
	auto aftermath_tracker = vulkan::aftermath::create({});

	auto created_instance = vulkan::instance::create(win ? vulkan::instance::required_window_extensions() : std::span<const char* const>{}, validation_layers_enabled);
	if (!created_instance) {
		return std::unexpected{ created_instance.error() };
	}
	auto& instance = *created_instance;
	if (win) {
		if (auto surface = instance.create_surface(win->primary.handle); !surface) {
			return std::unexpected{ surface.error() };
		}
	}

	auto created = vulkan::device::create(instance, cfg, aftermath_tracker);
	if (!created) {
		return std::unexpected{ created.error() };
	}
	auto& creation = *created;
	std::array<std::uint32_t, queue_type_count> queue_families{};
	queue_families[static_cast<std::size_t>(queue_type::graphics)] = creation.families.graphics_family.value();
	queue_families[static_cast<std::size_t>(queue_type::compute)] = creation.families.compute_family.value();
	queue_families[static_cast<std::size_t>(queue_type::video_encode)] = creation.families.graphics_family.value();

	auto command = vulkan::command::create(creation.device, queue_families);

	auto worker_pools = vulkan::worker_command_pools::create(creation.device, queue_families, task::thread_count());

	const auto surface_format = win ? vulkan::pick_surface_format(creation.device, instance) : image_format::b8g8r8a8_srgb;

	auto backend = std::make_unique<vulkan_device_backend>(
		std::move(aftermath_tracker),
		std::move(instance),
		std::move(creation.device),
		std::move(creation.queue),
		std::move(command),
		std::move(worker_pools)
	);

	backend->device_config.init_bindless();

	return vulkan_backend_creation{
		.backend = std::move(backend),
		.commands = command_dispatch_for<vulkan::commands>(),
		.surface_format = surface_format,
		.video_encode_enabled = creation.video_encode_enabled,
	};
}
