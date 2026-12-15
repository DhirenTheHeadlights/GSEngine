export module gse.gpu:device;

import std;

import :video_encoder;
import :command_contract;
import :device_contract;

import gse.gpu_backend;
import gse.assert;
import gse.ecs;
import gse.os;
import gse.core;
import gse.containers;
import gse.concurrency;
import gse.save;
import gse.math;

export namespace gse::gpu {
	class device final : public non_copyable {
	public:
		[[nodiscard]]
		static auto create(
			std::optional<shared_view<window::data>> win,
			bool validation_layers_enabled,
			backend_kind& backend,
			device_settings& device_cfg
		) -> std::unique_ptr<device>;

		~device();

		[[nodiscard]] auto handle() const -> device_handle;

		[[nodiscard]] auto surface_format() const -> image_format;

		[[nodiscard]] auto queue_family(
			queue_type queue
		) const -> std::uint32_t;

		auto wait_idle() const -> void;

		[[nodiscard]] auto timestamp_period() const -> float;

		[[nodiscard]] auto calibrated_timestamp(
			queue_type queue
		) const -> std::optional<timestamp_calibration>;

		struct perf_metrics_config {
			bool enabled = false;
			std::string metrics;
			std::uint32_t device_index = 0;
			time sampling_interval;
			bool lock_clocks = false;

			auto operator==(
				const perf_metrics_config&
			) const -> bool = default;
		};

		auto set_perf_metrics(
			const perf_metrics_config& config
		) -> void;

		auto report_device_lost(
			std::string_view operation
		) -> void;

		struct pass_marker {
			std::uint64_t frame_counter = 0;
			std::uint32_t pass_index = 0;
			id pass_type{};
		};

		enum class pass_marker_domain : std::uint8_t {
			graphics_queue = 0,
			compute_queue = 1,
			transient = 2,
		};

		static constexpr std::size_t pass_marker_domain_count = 3;

		struct pass_marker_handle {
			std::uint64_t seq = 0;
			pass_marker_domain domain = pass_marker_domain::graphics_queue;
		};

		auto begin_pass_marker(
			command_buffer_handle cmd,
			pass_marker_domain domain,
			pass_marker marker,
			std::string_view name
		) -> pass_marker_handle;

		auto checkpoint_pass_marker(
			command_buffer_handle cmd,
			pass_marker_handle handle
		) -> void;

		auto post_renderpass_pass_marker(
			command_buffer_handle cmd,
			pass_marker_handle handle
		) -> void;

		auto end_pass_marker(
			command_buffer_handle cmd,
			pass_marker_handle handle
		) -> void;

		[[nodiscard]]
		auto create_shader_program(
			const shader_program_create_info& info
		) -> shader_program;

		[[nodiscard]] auto create_semaphore() -> gpu::handle<semaphore>;

		[[nodiscard]] auto create_fence(
			bool signaled
		) -> gpu::handle<fence>;

		auto begin_one_time_commands(
			command_buffer_handle cmd
		) -> void;

		auto end_commands(
			command_buffer_handle cmd
		) -> void;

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

		[[nodiscard]]
		auto create_timeline_semaphore(
			std::uint64_t initial_value
		) -> gpu::handle<semaphore>;

		[[nodiscard]]
		auto create_exportable_semaphore() -> gpu::handle<semaphore>;

		[[nodiscard]]
		auto export_semaphore_handle(
			gpu::handle<semaphore> semaphore
		) const -> std::expected<void*, std::string>;

		[[nodiscard]]
		auto import_semaphore_handle(
			void* handle
		) -> std::expected<gpu::handle<semaphore>, std::string>;

		auto retire(
			gpu::handle<semaphore> semaphore
		) -> void;

		auto retire(
			gpu::handle<fence> fence
		) -> void;

		auto retire(
			gpu::handle<query_pool> pool
		) -> void;

		[[nodiscard]]
		auto semaphore_counter_value(
			gpu::handle<semaphore> semaphore
		) const -> std::uint64_t;

		auto wait_semaphore(
			gpu::handle<semaphore> semaphore,
			std::uint64_t value
		) const -> void;

		[[nodiscard]]
		auto wait_semaphore_for(
			gpu::handle<semaphore> semaphore,
			std::uint64_t value,
			time timeout
		) const -> bool;

		[[nodiscard]]
		auto create_timestamp_query_pool(
			std::uint32_t capacity,
			std::string_view label = {}
		) -> gpu::handle<query_pool>;

		[[nodiscard]]
		auto create_pipeline_stats_query_pool(
			std::uint32_t capacity,
			pipeline_statistic_flags statistics,
			std::string_view label = {}
		) -> gpu::handle<query_pool>;

		[[nodiscard]]
		auto query_pool_results(
			gpu::handle<query_pool> pool,
			std::uint32_t first_query,
			std::uint32_t query_count,
			std::uint64_t stride
		) const -> std::pair<query_status, std::vector<std::uint64_t>>;

		[[nodiscard]]
		auto create_swapchain(
			surface surface,
			vec2i framebuffer_size,
			present_mode mode,
			swap_chain_handle old_handle = {}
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

		[[nodiscard]]
		auto acquire_swapchain_image(
			swap_chain_handle swapchain,
			gpu::handle<semaphore> wait_semaphore,
			std::uint64_t timeout_ns = std::numeric_limits<std::uint64_t>::max()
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

		[[nodiscard]]
		auto swapchain_past_presentation_timing(
			swap_chain_handle swapchain
		) const -> std::vector<past_present_timing>;

		[[nodiscard]]
		auto create_blas(
			const acceleration_structure_geometry& geometry,
			std::uint32_t prim_count,
			build_acceleration_structure_flags flags
		) -> blas;

		[[nodiscard]]
		auto create_tlas(
			std::uint32_t max_instances
		) -> tlas;

		[[nodiscard]]
		auto query_blas_build_sizes(
			const acceleration_structure_geometry& geometry,
			std::uint32_t prim_count,
			build_acceleration_structure_flags flags
		) const -> acceleration_structure_build_sizes;

		[[nodiscard]]
		auto acceleration_structure_scratch_alignment() const -> device_size;

		auto host_upload_image_layers(
			gpu::handle<image> img,
			std::span<const void* const> layer_pointers,
			vec2u extent
		) const -> void;

		auto upload_image_2d(
			image& img,
			const void* pixel_data
		) -> void;

		[[nodiscard]]
		auto create_buffer(
			const buffer_desc& desc,
			std::string_view tag = "",
			const std::source_location& loc = std::source_location::current()
		) -> buffer;

		template <typename T>
		[[nodiscard]]
		auto create_buffer(
			std::size_t count,
			buffer_desc desc,
			std::string_view tag = "",
			const std::source_location& loc = std::source_location::current()
		) -> buffer;

		[[nodiscard]]
		auto create_image(
			const image_desc& desc,
			std::string_view tag = ""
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

		[[nodiscard]]
		auto allocate_buffer_slot() -> bindless_handle;

		[[nodiscard]]
		auto allocate_image_slot() -> bindless_handle;

		[[nodiscard]]
		auto allocate_acceleration_structure_slot() -> bindless_handle;

		[[nodiscard]]
		auto resource_for_slot(
			std::uint32_t slot_index
		) const -> resource_ref;

		auto write_storage_buffer(
			bindless_slot slot,
			const buffer& buf,
			device_size size
		) -> void;

		auto write_storage_buffer(
			bindless_slot slot,
			gpu::handle<buffer> buf,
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

		[[nodiscard]]
		auto register_sampler(
			const sampler_desc& desc
		) -> bindless_handle;

		[[nodiscard]]
		auto register_texture(
			const image& img,
			const sampler_desc& desc
		) -> bindless_handle;

		[[nodiscard]]
		auto bindless_resource_heap_binding() const -> bindless_heap_binding;

		[[nodiscard]]
		auto bindless_sampler_heap_binding() const -> bindless_heap_binding;

		[[nodiscard]]
		auto max_push_data_size() const -> std::uint32_t;

		[[nodiscard]] auto capabilities() const -> backend_capabilities;

		auto collect_garbage() -> void;

		[[nodiscard]]
		auto frame_command_buffer(
			queue_type queue,
			std::uint32_t frame_index
		) const -> command_buffer_handle;

		auto submit(
			queue_type queue,
			const submit_info& info,
			gpu::handle<fence> signal_fence = {}
		) -> void;

		[[nodiscard]] auto present(
			const present_info& info
		) -> result;

		[[nodiscard]]
		auto wait_for_fence(
			gpu::handle<fence> f,
			std::uint64_t timeout_ns = std::numeric_limits<std::uint64_t>::max()
		) const -> result;

		auto reset_fence(
			gpu::handle<fence> f
		) const -> void;

		auto reset_worker_command_pools(
			std::uint32_t frame_index
		) -> void;

		[[nodiscard]]
		auto acquire_worker_command_buffer(
			queue_type queue,
			std::size_t worker_index,
			std::uint32_t frame_index
		) -> command_buffer_handle;

		[[nodiscard]] auto make_video_encoder(
			const encode_desc& desc
		) -> std::optional<video_encoder>;

		[[nodiscard]]
		auto create_image_unbound(
			const image_create_info& info
		) const -> std::pair<gpu::handle<image>, memory_requirements>;

		[[nodiscard]]
		auto create_buffer_unbound(
			const buffer_desc& info
		) const -> std::pair<gpu::handle<buffer>, memory_requirements>;

		[[nodiscard]]
		auto create_shared_surface(
			const shared_surface_desc& desc
		) const -> std::expected<shared_surface, std::string>;

		[[nodiscard]]
		auto import_shared_surface(
			const shared_surface_desc& desc,
			void* handle
		) const -> std::expected<shared_surface, std::string>;

		auto destroy_shared_surface(
			const shared_surface& surface
		) const -> void;

		[[nodiscard]]
		auto readback_layout(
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

		[[nodiscard]]
		auto create_image_view(
			gpu::handle<image> img,
			const image_view_create_info& info
		) const -> gpu::handle<image_view>;

		[[nodiscard]]
		auto allocate_aliased_memory(
			device_size size,
			std::uint32_t memory_type_index
		) const -> device_memory;

		auto free_aliased_memory(
			device_memory mem
		) const -> void;

		[[nodiscard]]
		auto find_memory_type_index(
			std::uint32_t type_bits,
			memory_property_flags required
		) const -> std::uint32_t;

		[[nodiscard]]
		auto make_aliased_image(
			gpu::handle<image> img_handle,
			gpu::handle<image_view> view_handle,
			image_format format,
			vec3u extent,
			const image_view_create_info& view_info
		) -> std::unique_ptr<image>;

		[[nodiscard]]
		auto make_aliased_buffer(
			gpu::handle<buffer> buf_handle,
			device_size size
		) -> std::unique_ptr<buffer>;

		[[nodiscard]] auto transient() -> transient_executor<device>&;

		[[nodiscard]] auto recorder(
			command_buffer_handle cmd
		) const -> pass_recorder;

		[[nodiscard]] auto video_encode_enabled() const -> bool;

	private:
		device(
			std::unique_ptr<void, void (*)(void*)> backend,
			const gpu_dispatch* dispatch,
			const command_dispatch* commands,
			image_format surface_format,
			bool video_encode_enabled,
			bool pass_checkpoints_enabled
		);

		template <typename B, typename Creation>
		[[nodiscard]] static auto from_backend(
			Creation&& created,
			bool pass_checkpoints
		) -> std::unique_ptr<device>;

		auto set_slot_resource(
			std::uint32_t slot_index,
			const resource_ref& ref
		) -> void;

		auto release_slot_resource(
			bindless_slot slot
		) -> void;

		auto retire_owned_buffer(
			gpu::handle<buffer> buffer
		) -> void;

		auto retire_owned_image(
			gpu::handle<image> image,
			gpu::handle<image_view> view
		) -> void;

		std::unique_ptr<void, void (*)(void*)> m_backend;
		const gpu_dispatch* m_vt = nullptr;
		const command_dispatch* m_command_dispatch = nullptr;
		std::unique_ptr<transient_executor<device>> m_transient;
		image_format m_surface_format;
		std::atomic<bool> m_device_lost_reported = false;
		bool m_video_encode_enabled = false;
		perf_metrics_config m_perf_metrics;

		std::vector<resource_ref> m_slot_resources;
		mutable std::shared_mutex m_slot_resources_mutex;
		resource_owner_ref m_owner;

		static constexpr std::size_t pass_marker_ring_size = 128;

		struct pass_marker_ring {
			std::array<pass_marker, pass_marker_ring_size> entries{};
			std::atomic<std::uint64_t> seq{ 1 };
			buffer checkpoint_buffer;
			const std::uint32_t* checkpoint_slots = nullptr;
		};

		std::array<pass_marker_ring, pass_marker_domain_count> m_pass_marker_rings;
	};
}

template <typename T>
auto gse::gpu::device::create_buffer(const std::size_t count, buffer_desc desc, const std::string_view tag, const std::source_location& loc) -> buffer {
	desc.size = count * sizeof(T);
	desc.stride = sizeof(T);
	return create_buffer(desc, tag, loc);
}
