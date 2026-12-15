module;

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <directx/d3d12.h>
#include <directx/d3d12video.h>
#include <dxgi1_6.h>
#include <directx/d3dx12_pipeline_state_stream.h>

__CRT_UUID_DECL(ID3D12Debug, 0x344488b7, 0x6846, 0x474b, 0xb9, 0x89, 0xf0, 0x27, 0x44, 0x82, 0x45, 0xe0)
__CRT_UUID_DECL(ID3D12Debug1, 0xaffaa4ca, 0x63fe, 0x4d8e, 0xb8, 0xad, 0x15, 0x90, 0x00, 0xaf, 0x43, 0x04)
__CRT_UUID_DECL(ID3D12InfoQueue, 0x0742a90b, 0xc387, 0x483f, 0xb9, 0x46, 0x30, 0xa7, 0xe4, 0xe6, 0x14, 0x58)
__CRT_UUID_DECL(ID3D12Device, 0x189819f1, 0x1db6, 0x4b57, 0xbe, 0x54, 0x18, 0x21, 0x33, 0x9b, 0x85, 0xf7)
__CRT_UUID_DECL(ID3D12CommandQueue, 0x0ec870a6, 0x5d7e, 0x4c22, 0x8c, 0xfc, 0x5b, 0xaa, 0xe0, 0x76, 0x16, 0xed)
__CRT_UUID_DECL(ID3D12Fence, 0x0a753dcf, 0xc4d8, 0x4b91, 0xad, 0xf6, 0xbe, 0x5a, 0x60, 0xd9, 0x5a, 0x76)
__CRT_UUID_DECL(ID3D12CommandAllocator, 0x6102dee4, 0xaf59, 0x4b09, 0xb9, 0x99, 0xb4, 0x4d, 0x73, 0xf0, 0x9b, 0x24)
__CRT_UUID_DECL(ID3D12GraphicsCommandList, 0x5b160d0f, 0xac1b, 0x4185, 0x8b, 0xa8, 0xb3, 0xae, 0x42, 0xa5, 0xa4, 0x55)
__CRT_UUID_DECL(ID3D12CommandSignature, 0xc36a797c, 0xec80, 0x4f0a, 0x89, 0x85, 0xa7, 0xb2, 0x47, 0x50, 0x82, 0xd1)
__CRT_UUID_DECL(ID3D12DescriptorHeap, 0x8efb471d, 0x616c, 0x4f49, 0x90, 0xf7, 0x12, 0x7b, 0xb7, 0x63, 0xfa, 0x51)
__CRT_UUID_DECL(ID3D12Resource, 0x696442be, 0xa72e, 0x4059, 0xbc, 0x79, 0x5b, 0x5c, 0x98, 0x04, 0x0f, 0xad)
__CRT_UUID_DECL(ID3D12RootSignature, 0xc54a6b66, 0x72df, 0x4ee8, 0x8b, 0xe5, 0xa9, 0x46, 0xa1, 0x42, 0x92, 0x14)
__CRT_UUID_DECL(ID3D12PipelineState, 0x765a30f3, 0xf624, 0x4c6f, 0xa8, 0x28, 0xac, 0xe9, 0x48, 0x62, 0x24, 0x45)
__CRT_UUID_DECL(ID3D12Device2, 0x30baa41e, 0xb15b, 0x475c, 0xa0, 0xbb, 0x1a, 0xf5, 0xc5, 0xb6, 0x43, 0x28)
__CRT_UUID_DECL(ID3D12GraphicsCommandList6, 0xc3827890, 0xe548, 0x4cfa, 0x96, 0xcf, 0x56, 0x89, 0xa9, 0x37, 0x0f, 0x80)
__CRT_UUID_DECL(ID3D12Device5, 0x8b4f173b, 0x2fea, 0x4b80, 0x8f, 0x58, 0x43, 0x07, 0x19, 0x1a, 0xb9, 0x5d)
__CRT_UUID_DECL(ID3D12GraphicsCommandList4, 0x8754318e, 0xd3a9, 0x4541, 0x98, 0xcf, 0x64, 0x5b, 0x50, 0xdc, 0x48, 0x74)
__CRT_UUID_DECL(ID3D12GraphicsCommandList7, 0xdd171223, 0x8b61, 0x4769, 0x90, 0xe3, 0x16, 0x0c, 0xcd, 0xe4, 0xe2, 0xc1)
__CRT_UUID_DECL(ID3D12Device10, 0x517f8718, 0xaa66, 0x49f9, 0xb0, 0x2b, 0xa7, 0xab, 0x89, 0xc0, 0x60, 0x31)
__CRT_UUID_DECL(ID3D12QueryHeap, 0x0d9658ae, 0xed45, 0x469e, 0xa6, 0x1d, 0x97, 0x0e, 0xc5, 0x83, 0xca, 0xb4)
__CRT_UUID_DECL(ID3D12DeviceRemovedExtendedDataSettings, 0x82bc481c, 0x6b9b, 0x4030, 0xae, 0xdb, 0x7e, 0xe3, 0xd1, 0xdf, 0x1e, 0x63)
__CRT_UUID_DECL(ID3D12DeviceRemovedExtendedData, 0x98931d33, 0x5ae8, 0x4791, 0xaa, 0x3c, 0x1a, 0x73, 0xa2, 0x93, 0x4e, 0x71)
__CRT_UUID_DECL(ID3D12VideoDevice, 0x1f052807, 0x0b46, 0x4acc, 0x8a, 0x89, 0x36, 0x4f, 0x79, 0x37, 0x18, 0xa4)
__CRT_UUID_DECL(ID3D12VideoDevice3, 0x4243adb4, 0x3a32, 0x4666, 0x97, 0x3c, 0x0c, 0xcc, 0x56, 0x25, 0xdc, 0x44)
__CRT_UUID_DECL(ID3D12VideoEncoder, 0x2e0d212d, 0x8df9, 0x44a6, 0xa7, 0x70, 0xbb, 0x28, 0x9b, 0x18, 0x27, 0x37)
__CRT_UUID_DECL(ID3D12VideoEncoderHeap, 0x22b35d96, 0x876a, 0x44c0, 0xb2, 0x5e, 0xfb, 0x8c, 0x9c, 0x7f, 0x1c, 0x4a)
__CRT_UUID_DECL(ID3D12VideoEncodeCommandList3, 0x7f027b22, 0x1515, 0x4e85, 0xaa, 0x0d, 0x02, 0x64, 0x86, 0x58, 0x05, 0x76)

export module gse.directx;

import std;

export namespace gse::directx {
	using ::ID3D12CommandAllocator;
	using ::ID3D12CommandQueue;
	using ::ID3D12DeviceChild;
	using ::ID3D12Debug;
	using ::ID3D12Debug1;
	using ::ID3D12InfoQueue;
	using ::ID3D12DescriptorHeap;
	using ::ID3D12Device;
	using ::ID3D12Device2;
	using ::ID3D12Fence;
	using ::ID3D12GraphicsCommandList;
	using ::ID3D12GraphicsCommandList6;
	using ::ID3D12GraphicsCommandList7;
	using ::ID3D12Device10;
	using ::ID3D12Resource;
	using ::ID3D12QueryHeap;
	using ::ID3D12PipelineState;
	using ::ID3D12RootSignature;
	using ::ID3D12CommandSignature;
	using ::IDXGIFactory4;
	using ::IDXGISwapChain1;
	using ::IDXGISwapChain3;

	using ::ID3D12CommandList;

	using ::D3D12_CPU_DESCRIPTOR_HANDLE;
	using ::D3D12_GPU_DESCRIPTOR_HANDLE;
	using ::D3D12_BARRIER_SYNC;
	using ::D3D12_BARRIER_ACCESS;
	using ::D3D12_BARRIER_LAYOUT;
	using ::D3D12_GLOBAL_BARRIER;
	using ::D3D12_TEXTURE_BARRIER;
	using ::D3D12_RESOURCE_DIMENSION;
	using ::D3D12_RESOURCE_FLAGS;
	using ::D3D12_HEAP_PROPERTIES;
	using ::D3D12_AUTO_BREADCRUMB_OP;
	using ::DXGI_FORMAT;

	constexpr DXGI_FORMAT format_r8g8b8a8_unorm = DXGI_FORMAT_R8G8B8A8_UNORM;
	constexpr DXGI_FORMAT format_r8g8b8a8_srgb = DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;
	constexpr DXGI_FORMAT format_b8g8r8a8_unorm = DXGI_FORMAT_B8G8R8A8_UNORM;
	constexpr DXGI_FORMAT format_b8g8r8a8_srgb = DXGI_FORMAT_B8G8R8A8_UNORM_SRGB;

	constexpr DXGI_FORMAT format_d32_float = DXGI_FORMAT_D32_FLOAT;
	constexpr DXGI_FORMAT format_r32_typeless = DXGI_FORMAT_R32_TYPELESS;
	constexpr DXGI_FORMAT format_r32_float = DXGI_FORMAT_R32_FLOAT;

	constexpr DXGI_FORMAT format_r16g16b16a16_float = DXGI_FORMAT_R16G16B16A16_FLOAT;
	constexpr DXGI_FORMAT format_r16g16_float = DXGI_FORMAT_R16G16_FLOAT;
	constexpr DXGI_FORMAT format_r11g11b10_float = DXGI_FORMAT_R11G11B10_FLOAT;
	constexpr DXGI_FORMAT format_r8g8_unorm = DXGI_FORMAT_R8G8_UNORM;
	constexpr DXGI_FORMAT format_r8g8_snorm = DXGI_FORMAT_R8G8_SNORM;
	constexpr DXGI_FORMAT format_r8_unorm = DXGI_FORMAT_R8_UNORM;
	constexpr DXGI_FORMAT format_r32g32b32_float = DXGI_FORMAT_R32G32B32_FLOAT;
	constexpr DXGI_FORMAT format_r32g32_float = DXGI_FORMAT_R32G32_FLOAT;
	constexpr DXGI_FORMAT format_r32_uint = DXGI_FORMAT_R32_UINT;
	constexpr DXGI_FORMAT format_r16_uint = DXGI_FORMAT_R16_UINT;

	constexpr std::uint32_t as_build_allow_update = D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BUILD_FLAG_ALLOW_UPDATE;
	constexpr std::uint32_t as_build_allow_compaction = D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BUILD_FLAG_ALLOW_COMPACTION;
	constexpr std::uint32_t as_build_prefer_fast_trace = D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BUILD_FLAG_PREFER_FAST_TRACE;
	constexpr std::uint32_t as_build_prefer_fast_build = D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BUILD_FLAG_PREFER_FAST_BUILD;
	constexpr std::uint32_t as_build_minimize_memory = D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BUILD_FLAG_MINIMIZE_MEMORY;
	constexpr std::uint32_t as_build_perform_update = D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BUILD_FLAG_PERFORM_UPDATE;

	constexpr auto sync_none = D3D12_BARRIER_SYNC_NONE;
	constexpr auto sync_all = D3D12_BARRIER_SYNC_ALL;
	constexpr auto sync_draw = D3D12_BARRIER_SYNC_DRAW;
	constexpr auto sync_index_input = D3D12_BARRIER_SYNC_INDEX_INPUT;
	constexpr auto sync_vertex_shading = D3D12_BARRIER_SYNC_VERTEX_SHADING;
	constexpr auto sync_pixel_shading = D3D12_BARRIER_SYNC_PIXEL_SHADING;
	constexpr auto sync_depth_stencil = D3D12_BARRIER_SYNC_DEPTH_STENCIL;
	constexpr auto sync_render_target = D3D12_BARRIER_SYNC_RENDER_TARGET;
	constexpr auto sync_compute_shading = D3D12_BARRIER_SYNC_COMPUTE_SHADING;
	constexpr auto sync_raytracing = D3D12_BARRIER_SYNC_RAYTRACING;
	constexpr auto sync_copy = D3D12_BARRIER_SYNC_COPY;
	constexpr auto sync_resolve = D3D12_BARRIER_SYNC_RESOLVE;
	constexpr auto sync_execute_indirect = D3D12_BARRIER_SYNC_EXECUTE_INDIRECT;
	constexpr auto sync_all_shading = D3D12_BARRIER_SYNC_ALL_SHADING;
	constexpr auto sync_build_raytracing_acceleration_structure = D3D12_BARRIER_SYNC_BUILD_RAYTRACING_ACCELERATION_STRUCTURE;

	constexpr auto access_common = D3D12_BARRIER_ACCESS_COMMON;
	constexpr auto access_vertex_buffer = D3D12_BARRIER_ACCESS_VERTEX_BUFFER;
	constexpr auto access_index_buffer = D3D12_BARRIER_ACCESS_INDEX_BUFFER;
	constexpr auto access_render_target = D3D12_BARRIER_ACCESS_RENDER_TARGET;
	constexpr auto access_unordered_access = D3D12_BARRIER_ACCESS_UNORDERED_ACCESS;
	constexpr auto access_depth_stencil_write = D3D12_BARRIER_ACCESS_DEPTH_STENCIL_WRITE;
	constexpr auto access_depth_stencil_read = D3D12_BARRIER_ACCESS_DEPTH_STENCIL_READ;
	constexpr auto access_shader_resource = D3D12_BARRIER_ACCESS_SHADER_RESOURCE;
	constexpr auto access_indirect_argument = D3D12_BARRIER_ACCESS_INDIRECT_ARGUMENT;
	constexpr auto access_copy_dest = D3D12_BARRIER_ACCESS_COPY_DEST;
	constexpr auto access_copy_source = D3D12_BARRIER_ACCESS_COPY_SOURCE;
	constexpr auto access_raytracing_acceleration_structure_read = D3D12_BARRIER_ACCESS_RAYTRACING_ACCELERATION_STRUCTURE_READ;
	constexpr auto access_raytracing_acceleration_structure_write = D3D12_BARRIER_ACCESS_RAYTRACING_ACCELERATION_STRUCTURE_WRITE;
	constexpr auto access_no_access = D3D12_BARRIER_ACCESS_NO_ACCESS;

	constexpr auto layout_undefined = D3D12_BARRIER_LAYOUT_UNDEFINED;
	constexpr auto layout_common = D3D12_BARRIER_LAYOUT_COMMON;
	constexpr auto layout_render_target = D3D12_BARRIER_LAYOUT_RENDER_TARGET;
	constexpr auto layout_depth_stencil_write = D3D12_BARRIER_LAYOUT_DEPTH_STENCIL_WRITE;
	constexpr auto layout_direct_queue_common = D3D12_BARRIER_LAYOUT_DIRECT_QUEUE_COMMON;
	constexpr auto layout_copy_source = D3D12_BARRIER_LAYOUT_COPY_SOURCE;
	constexpr auto layout_copy_dest = D3D12_BARRIER_LAYOUT_COPY_DEST;

	constexpr auto present_allow_tearing = DXGI_PRESENT_ALLOW_TEARING;

	constexpr auto dimension_texture_2d = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
	constexpr auto dimension_texture_3d = D3D12_RESOURCE_DIMENSION_TEXTURE3D;
	constexpr auto resource_flag_none = D3D12_RESOURCE_FLAG_NONE;
	constexpr auto resource_flag_allow_render_target = D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;
	constexpr auto resource_flag_allow_depth_stencil = D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL;
	constexpr auto resource_flag_allow_unordered_access = D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS;
	constexpr auto resource_flag_color_target = D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET | D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS;

	constexpr auto format_unknown = DXGI_FORMAT_UNKNOWN;

	using ::D3D12_BLEND;
	using ::D3D12_BLEND_OP;
	using ::D3D12_CULL_MODE;
	using ::D3D12_FILL_MODE;
	using ::D3D12_COMPARISON_FUNC;
	using ::D3D12_PRIMITIVE_TOPOLOGY_TYPE;
	using ::D3D12_PRIMITIVE_TOPOLOGY;

	constexpr auto blend_zero = D3D12_BLEND_ZERO;
	constexpr auto blend_one = D3D12_BLEND_ONE;
	constexpr auto blend_src_color = D3D12_BLEND_SRC_COLOR;
	constexpr auto blend_inv_src_color = D3D12_BLEND_INV_SRC_COLOR;
	constexpr auto blend_dst_color = D3D12_BLEND_DEST_COLOR;
	constexpr auto blend_inv_dst_color = D3D12_BLEND_INV_DEST_COLOR;
	constexpr auto blend_src_alpha = D3D12_BLEND_SRC_ALPHA;
	constexpr auto blend_inv_src_alpha = D3D12_BLEND_INV_SRC_ALPHA;
	constexpr auto blend_dst_alpha = D3D12_BLEND_DEST_ALPHA;
	constexpr auto blend_inv_dst_alpha = D3D12_BLEND_INV_DEST_ALPHA;

	constexpr auto blend_op_add = D3D12_BLEND_OP_ADD;
	constexpr auto blend_op_subtract = D3D12_BLEND_OP_SUBTRACT;
	constexpr auto blend_op_reverse_subtract = D3D12_BLEND_OP_REV_SUBTRACT;
	constexpr auto blend_op_min = D3D12_BLEND_OP_MIN;
	constexpr auto blend_op_max = D3D12_BLEND_OP_MAX;

	constexpr auto cull_none = D3D12_CULL_MODE_NONE;
	constexpr auto cull_front = D3D12_CULL_MODE_FRONT;
	constexpr auto cull_back = D3D12_CULL_MODE_BACK;

	constexpr auto fill_solid = D3D12_FILL_MODE_SOLID;
	constexpr auto fill_wireframe = D3D12_FILL_MODE_WIREFRAME;

	constexpr auto compare_never = D3D12_COMPARISON_FUNC_NEVER;
	constexpr auto compare_less = D3D12_COMPARISON_FUNC_LESS;
	constexpr auto compare_equal = D3D12_COMPARISON_FUNC_EQUAL;
	constexpr auto compare_less_equal = D3D12_COMPARISON_FUNC_LESS_EQUAL;
	constexpr auto compare_greater = D3D12_COMPARISON_FUNC_GREATER;
	constexpr auto compare_not_equal = D3D12_COMPARISON_FUNC_NOT_EQUAL;
	constexpr auto compare_greater_equal = D3D12_COMPARISON_FUNC_GREATER_EQUAL;
	constexpr auto compare_always = D3D12_COMPARISON_FUNC_ALWAYS;

	constexpr auto topology_type_point = D3D12_PRIMITIVE_TOPOLOGY_TYPE_POINT;
	constexpr auto topology_type_line = D3D12_PRIMITIVE_TOPOLOGY_TYPE_LINE;
	constexpr auto topology_type_triangle = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;

	constexpr auto topology_point_list = D3D_PRIMITIVE_TOPOLOGY_POINTLIST;
	constexpr auto topology_line_list = D3D_PRIMITIVE_TOPOLOGY_LINELIST;
	constexpr auto topology_triangle_list = D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST;

	constexpr auto clear_flag_depth = D3D12_CLEAR_FLAG_DEPTH;

	template <typename T>
	class com_ptr {
	public:
		com_ptr() = default;

		explicit com_ptr(
			T* ptr
		);

		com_ptr(
			com_ptr&& other
		) noexcept;

		auto operator=(
			com_ptr&& other
		) noexcept -> com_ptr&;

		com_ptr(
			const com_ptr&
		) = delete;

		auto operator=(
			const com_ptr&
		) -> com_ptr& = delete;

		~com_ptr();

		[[nodiscard]] auto get() const -> T*;

		auto operator->() const -> T*;

		explicit operator bool() const;

		auto reset() -> void;

		[[nodiscard]] auto put() -> T**;

	private:
		T* m_ptr = nullptr;
	};

	auto enable_debug_layer(bool gpu_based_validation) -> bool;

	auto set_resource_name(
		ID3D12Resource* resource,
		const char* name,
		std::size_t length
	) -> void;

	auto set_object_name(
		ID3D12Object* object,
		const char* name,
		std::size_t length
	) -> void;

	[[nodiscard]] auto close_command_list(
		ID3D12GraphicsCommandList* list,
		long& out_hr
	) -> bool;

	auto disable_debug_break(
		ID3D12Device* device
	) -> void;

	auto drain_debug_messages(
		ID3D12Device* device,
		void (*sink)(void* context, const char* message),
		void* context
	) -> void;

	auto enable_dred() -> bool;

	auto narrow_debug_name(
		const wchar_t* wide,
		char* out,
		int cap
	) -> const char*;

	auto dump_dred(
		ID3D12Device* device,
		void (*sink)(void* context, const char* message),
		void (*op_sink)(void* context, unsigned int index, unsigned int completed, D3D12_AUTO_BREADCRUMB_OP op),
		void* context
	) -> void;

	[[nodiscard]] auto create_factory() -> com_ptr<IDXGIFactory4>;

	[[nodiscard]] auto create_device(
		IDXGIFactory4* factory,
		long* out_hr = nullptr,
		long* out_nvidia_hr = nullptr
	) -> com_ptr<ID3D12Device>;

	[[nodiscard]] auto create_direct_queue(
		ID3D12Device* device
	) -> com_ptr<ID3D12CommandQueue>;

	[[nodiscard]] auto create_compute_queue(
		ID3D12Device* device
	) -> com_ptr<ID3D12CommandQueue>;

	[[nodiscard]] auto create_fence(
		ID3D12Device* device,
		std::uint64_t initial_value
	) -> com_ptr<ID3D12Fence>;

	[[nodiscard]] auto create_command_allocator(
		ID3D12Device* device,
		bool compute = false,
		long* out_hr = nullptr
	) -> com_ptr<ID3D12CommandAllocator>;

	[[nodiscard]] auto create_command_list(
		ID3D12Device* device,
		ID3D12CommandAllocator* allocator,
		bool compute = false,
		long* out_hr = nullptr
	) -> com_ptr<ID3D12GraphicsCommandList>;

	[[nodiscard]] auto is_compute_command_list(
		ID3D12GraphicsCommandList* list
	) -> bool;

	[[nodiscard]] auto enhanced_barriers_supported(
		ID3D12Device* device
	) -> bool;

	auto barrier(
		ID3D12GraphicsCommandList* list,
		const D3D12_GLOBAL_BARRIER* global_barriers,
		std::uint32_t global_count,
		const D3D12_TEXTURE_BARRIER* texture_barriers,
		std::uint32_t texture_count
	) -> void;

	[[nodiscard]] auto texture_discard_barrier(
		ID3D12Resource* resource,
		D3D12_BARRIER_SYNC sync_after,
		D3D12_BARRIER_ACCESS access_after,
		D3D12_BARRIER_LAYOUT layout_after
	) -> D3D12_TEXTURE_BARRIER;

	[[nodiscard]] auto texture_layout_barrier(
		ID3D12Resource* resource,
		D3D12_BARRIER_SYNC sync_before,
		D3D12_BARRIER_ACCESS access_before,
		D3D12_BARRIER_LAYOUT layout_before,
		D3D12_BARRIER_SYNC sync_after,
		D3D12_BARRIER_ACCESS access_after,
		D3D12_BARRIER_LAYOUT layout_after
	) -> D3D12_TEXTURE_BARRIER;

	[[nodiscard]] auto create_rtv_heap(
		ID3D12Device* device,
		std::uint32_t descriptor_count
	) -> com_ptr<ID3D12DescriptorHeap>;

	[[nodiscard]] auto rtv_descriptor_size(
		ID3D12Device* device
	) -> std::uint32_t;

	[[nodiscard]] auto tearing_supported(
		IDXGIFactory4* factory
	) -> bool;

	[[nodiscard]] auto create_swapchain(
		IDXGIFactory4* factory,
		ID3D12CommandQueue* queue,
		void* hwnd,
		std::uint32_t width,
		std::uint32_t height,
		std::uint32_t buffer_count,
		DXGI_FORMAT format,
		bool allow_tearing
	) -> com_ptr<IDXGISwapChain3>;

	[[nodiscard]] auto resize_swapchain_buffers(
		IDXGISwapChain3* swapchain,
		std::uint32_t width,
		std::uint32_t height,
		std::uint32_t buffer_count,
		DXGI_FORMAT format,
		bool allow_tearing
	) -> bool;

	[[nodiscard]] auto set_swapchain_source_size(
		IDXGISwapChain3* swapchain,
		std::uint32_t width,
		std::uint32_t height
	) -> bool;

	struct monitor_extent {
		std::uint32_t width = 0;
		std::uint32_t height = 0;
	};

	[[nodiscard]] auto monitor_extent_of(
		void* hwnd
	) -> monitor_extent;

	[[nodiscard]] auto swapchain_buffer(
		IDXGISwapChain3* swapchain,
		std::uint32_t index
	) -> com_ptr<ID3D12Resource>;

	struct present_statistics {
		std::uint64_t present_count = 0;
		std::uint64_t sync_time_ns = 0;
		bool valid = false;
	};

	[[nodiscard]] auto frame_statistics(
		IDXGISwapChain3* swapchain
	) -> present_statistics;

	enum class present_outcome : std::uint8_t {
		presented,
		device_lost,
		failed,
	};

	struct present_status {
		present_outcome outcome = present_outcome::presented;
		std::uint32_t code = 0;
	};

	[[nodiscard]] auto present_swapchain(
		IDXGISwapChain3* swapchain,
		std::uint32_t sync_interval,
		std::uint32_t flags
	) -> present_status;

	struct resource_allocation {
		std::uint64_t size = 0;
		std::uint64_t alignment = 0;
	};

	[[nodiscard]] auto allocation_info(
		ID3D12Device* device,
		ID3D12Resource* resource
	) -> resource_allocation;

	auto create_render_target_view(
		ID3D12Device* device,
		ID3D12Resource* resource,
		D3D12_CPU_DESCRIPTOR_HANDLE handle
	) -> void;

	[[nodiscard]] auto create_wait_event() -> void*;

	auto wait_fence(
		ID3D12Fence* fence,
		std::uint64_t value,
		void* event
	) -> void;

	[[nodiscard]] auto wait_fence_for(
		ID3D12Fence* fence,
		std::uint64_t value,
		std::uint32_t timeout_ms
	) -> bool;

	[[nodiscard]] auto create_buffer_resource(
		ID3D12Device* device,
		const D3D12_HEAP_PROPERTIES& heap,
		std::uint64_t size,
		D3D12_RESOURCE_FLAGS flags
	) -> com_ptr<ID3D12Resource>;

	[[nodiscard]] auto create_upload_buffer(
		ID3D12Device* device,
		std::uint64_t size
	) -> com_ptr<ID3D12Resource>;

	[[nodiscard]] auto map_buffer(
		ID3D12Resource* buffer
	) -> void*;

	[[nodiscard]] auto gpu_address(
		ID3D12Resource* buffer
	) -> std::uint64_t;

	[[nodiscard]] auto create_committed_texture(
		ID3D12Device* device,
		D3D12_RESOURCE_DIMENSION dimension,
		DXGI_FORMAT format,
		std::uint32_t width,
		std::uint32_t height,
		std::uint32_t depth_or_array_layers,
		std::uint32_t mip_levels,
		D3D12_RESOURCE_FLAGS flags
	) -> com_ptr<ID3D12Resource>;

	[[nodiscard]] auto create_shared_texture(
		ID3D12Device* device,
		DXGI_FORMAT format,
		std::uint32_t width,
		std::uint32_t height,
		D3D12_RESOURCE_FLAGS flags
	) -> com_ptr<ID3D12Resource>;

	[[nodiscard]] auto open_shared_texture(
		ID3D12Device* device,
		void* handle
	) -> com_ptr<ID3D12Resource>;

	[[nodiscard]] auto create_shared_fence(
		ID3D12Device* device,
		std::uint64_t initial_value
	) -> com_ptr<ID3D12Fence>;

	[[nodiscard]] auto open_shared_fence(
		ID3D12Device* device,
		void* handle
	) -> com_ptr<ID3D12Fence>;

	[[nodiscard]] auto share_object(
		ID3D12Device* device,
		ID3D12DeviceChild* object
	) -> void*;

	[[nodiscard]] auto texture_byte_size(
		ID3D12Device* device,
		ID3D12Resource* resource
	) -> std::uint64_t;

	[[nodiscard]] auto allows_simultaneous_access(
		ID3D12Resource* resource
	) -> bool;

	[[nodiscard]] auto allows_render_target(
		ID3D12Resource* resource
	) -> bool;

	[[nodiscard]] auto allows_depth_stencil(
		ID3D12Resource* resource
	) -> bool;

	auto upload_texture(
		ID3D12Device* device,
		ID3D12CommandQueue* queue,
		ID3D12Fence* fence,
		void* wait_event,
		ID3D12Resource* texture,
		const void* const* layer_pointers,
		std::uint32_t layer_count
	) -> void;

	struct texture_footprint {
		std::uint64_t row_pitch = 0;
		std::uint64_t total_bytes = 0;
	};

	[[nodiscard]] auto subresource_footprint(
		ID3D12Device* device,
		DXGI_FORMAT format,
		std::uint32_t width,
		std::uint32_t height
	) -> texture_footprint;

	[[nodiscard]] auto copyable_textures(
		ID3D12Resource* src,
		ID3D12Resource* dst
	) -> bool;

	struct texture_region {
		std::int32_t src_x = 0;
		std::int32_t src_y = 0;
		std::int32_t dst_x = 0;
		std::int32_t dst_y = 0;
		std::uint32_t width = 0;
		std::uint32_t height = 0;
		std::uint32_t src_subresource = 0;
		std::uint32_t dst_subresource = 0;
	};

	auto copy_texture_region(
		ID3D12GraphicsCommandList* list,
		ID3D12Resource* src,
		ID3D12Resource* dst,
		const texture_region& region
	) -> void;

	auto copy_texture_to_buffer(
		ID3D12Device* device,
		ID3D12GraphicsCommandList* list,
		ID3D12Resource* src,
		ID3D12Resource* dst,
		std::uint64_t dst_offset,
		const texture_region& region
	) -> void;

	auto copy_buffer_to_texture(
		ID3D12Device* device,
		ID3D12GraphicsCommandList* list,
		ID3D12Resource* src,
		ID3D12Resource* dst,
		std::uint64_t src_offset,
		const texture_region& region
	) -> void;

	struct blas_triangles {
		DXGI_FORMAT vertex_format;
		std::uint64_t vertex_address;
		std::uint64_t vertex_stride;
		std::uint32_t vertex_count;
		DXGI_FORMAT index_format;
		std::uint64_t index_address;
		std::uint32_t prim_count;
	};

	[[nodiscard]] auto create_default_buffer(
		ID3D12Device* device,
		std::uint64_t size,
		bool acceleration_structure = false
	) -> com_ptr<ID3D12Resource>;

	auto blas_prebuild_info(
		ID3D12Device* device,
		const blas_triangles& triangles,
		std::uint32_t build_flags,
		std::uint64_t* out_acceleration_structure_size,
		std::uint64_t* out_build_scratch_size,
		std::uint64_t* out_update_scratch_size
	) -> void;

	auto tlas_prebuild_info(
		ID3D12Device* device,
		std::uint32_t max_instances,
		std::uint64_t* out_acceleration_structure_size,
		std::uint64_t* out_build_scratch_size,
		std::uint64_t* out_update_scratch_size
	) -> void;

	auto build_blas(
		ID3D12GraphicsCommandList* list,
		std::uint64_t dst_address,
		std::uint64_t src_address,
		std::uint64_t scratch_address,
		const blas_triangles& triangles,
		std::uint32_t build_flags
	) -> void;

	auto build_tlas(
		ID3D12GraphicsCommandList* list,
		std::uint64_t dst_address,
		std::uint64_t scratch_address,
		std::uint64_t instance_address,
		std::uint32_t instance_count,
		bool allow_update
	) -> void;

	auto create_acceleration_structure_srv(
		ID3D12Device* device,
		std::uint64_t acceleration_structure_address,
		D3D12_CPU_DESCRIPTOR_HANDLE handle
	) -> void;

	[[nodiscard]] auto create_cbv_srv_uav_heap(
		ID3D12Device* device,
		std::uint32_t descriptor_count,
		bool shader_visible
	) -> com_ptr<ID3D12DescriptorHeap>;

	[[nodiscard]] auto create_sampler_heap(
		ID3D12Device* device,
		std::uint32_t descriptor_count,
		bool shader_visible
	) -> com_ptr<ID3D12DescriptorHeap>;

	[[nodiscard]] auto create_dsv_heap(
		ID3D12Device* device,
		std::uint32_t descriptor_count
	) -> com_ptr<ID3D12DescriptorHeap>;

	[[nodiscard]] auto cbv_srv_uav_descriptor_size(
		ID3D12Device* device
	) -> std::uint32_t;

	[[nodiscard]] auto sampler_descriptor_size(
		ID3D12Device* device
	) -> std::uint32_t;

	[[nodiscard]] auto dsv_descriptor_size(
		ID3D12Device* device
	) -> std::uint32_t;

	[[nodiscard]] auto descriptor_heap_cpu_start(
		ID3D12DescriptorHeap* heap
	) -> D3D12_CPU_DESCRIPTOR_HANDLE;

	[[nodiscard]] auto descriptor_heap_gpu_start(
		ID3D12DescriptorHeap* heap
	) -> D3D12_GPU_DESCRIPTOR_HANDLE;

	[[nodiscard]] auto offset_cpu_handle(
		D3D12_CPU_DESCRIPTOR_HANDLE base,
		std::uint32_t index,
		std::uint32_t increment
	) -> D3D12_CPU_DESCRIPTOR_HANDLE;

	[[nodiscard]] auto offset_gpu_handle(
		D3D12_GPU_DESCRIPTOR_HANDLE base,
		std::uint32_t index,
		std::uint32_t increment
	) -> D3D12_GPU_DESCRIPTOR_HANDLE;

	auto create_depth_stencil_view(
		ID3D12Device* device,
		ID3D12Resource* resource,
		DXGI_FORMAT format,
		D3D12_CPU_DESCRIPTOR_HANDLE handle
	) -> void;

	auto create_texture_srv(
		ID3D12Device* device,
		ID3D12Resource* resource,
		DXGI_FORMAT format,
		D3D12_CPU_DESCRIPTOR_HANDLE handle
	) -> void;

	auto create_texture_uav(
		ID3D12Device* device,
		ID3D12Resource* resource,
		DXGI_FORMAT format,
		D3D12_CPU_DESCRIPTOR_HANDLE handle
	) -> void;

	auto create_texture_srv_3d(
		ID3D12Device* device,
		ID3D12Resource* resource,
		DXGI_FORMAT format,
		D3D12_CPU_DESCRIPTOR_HANDLE handle
	) -> void;

	auto create_texture_uav_3d(
		ID3D12Device* device,
		ID3D12Resource* resource,
		DXGI_FORMAT format,
		std::uint32_t depth,
		D3D12_CPU_DESCRIPTOR_HANDLE handle
	) -> void;

	struct sampler_params {
		bool min_linear = true;
		bool mag_linear = true;
		bool mip_linear = true;
		bool anisotropy = false;
		bool comparison = false;
		std::uint32_t max_anisotropy = 1;
		std::uint32_t comparison_func = 0;
		std::uint32_t address_u = 0;
		std::uint32_t address_v = 0;
		std::uint32_t address_w = 0;
		std::uint32_t border = 0;
		float min_lod = 0.0f;
		float max_lod = 0.0f;
	};

	auto create_sampler_descriptor(
		ID3D12Device* device,
		const sampler_params& params,
		D3D12_CPU_DESCRIPTOR_HANDLE handle
	) -> void;

	constexpr std::uint32_t bindless_binding_root_parameter = 0;
	constexpr std::uint32_t bindless_push_root_parameter = 1;
	constexpr std::uint32_t bindless_binding_register = 0;
	constexpr std::uint32_t bindless_push_register = 1;
	constexpr std::uint32_t bindless_root_constant_budget = 64;

	[[nodiscard]] auto create_bindless_root_signature(
		ID3D12Device* device,
		std::uint32_t push_constants,
		std::uint32_t binding_constants,
		bool bindings_in_cbv
	) -> com_ptr<ID3D12RootSignature>;

	[[nodiscard]] auto create_gpu_upload_buffer(
		ID3D12Device* device,
		std::uint64_t size
	) -> com_ptr<ID3D12Resource>;

	[[nodiscard]] auto gpu_upload_heap_supported(
		ID3D12Device* device
	) -> bool;

	[[nodiscard]] auto mesh_shader_tier(
		ID3D12Device* device
	) -> std::uint32_t;

	[[nodiscard]] auto adapter_vendor_id(
		IDXGIFactory4* factory,
		ID3D12Device* device
	) -> std::uint32_t;

	struct video_codec_support {
		bool encode = false;
		std::uint32_t max_encode_width = 0;
		std::uint32_t max_encode_height = 0;
		bool encode_cqp = false;
		bool encode_cbr = false;
		bool encode_vbr = false;
		bool decode = false;
		std::uint32_t max_decode_width = 0;
		std::uint32_t max_decode_height = 0;
		std::uint32_t decode_tier = 0;
	};

	struct video_support {
		bool video_device = false;
		video_codec_support av1;
		video_codec_support h265;
	};

	[[nodiscard]] auto query_video_support(
		ID3D12Device* device
	) -> video_support;

	enum class video_encode_codec : std::uint8_t {
		av1,
		hevc,
	};

	enum class video_rate_mode : std::uint8_t {
		cqp,
		cbr,
		vbr,
	};

	struct video_rate_config {
		video_rate_mode mode = video_rate_mode::cqp;
		std::uint64_t average_bits_per_second = 0;
		std::uint64_t peak_bits_per_second = 0;
		std::uint32_t intra_quantizer = 0;
		std::uint32_t inter_quantizer = 0;
		std::uint32_t frame_rate_numerator = 60;
		std::uint32_t frame_rate_denominator = 1;
	};

	struct video_encode_request {
		video_encode_codec codec = video_encode_codec::av1;
		std::uint32_t width = 0;
		std::uint32_t height = 0;
		std::uint32_t gop_length = 60;
		video_rate_config rate;
	};

	struct hevc_encode_layout {
		std::uint32_t level_idc = 0;
		bool high_tier = false;
		std::uint32_t log2_min_coding_block = 3;
		std::uint32_t log2_max_coding_block = 5;
		std::uint32_t log2_min_transform_block = 2;
		std::uint32_t log2_max_transform_block = 5;
		std::uint32_t transform_depth_inter = 0;
		std::uint32_t transform_depth_intra = 0;
		bool asymmetric_motion_partitions = false;
		bool sample_adaptive_offset = false;
		bool transform_skip = false;
		bool constrained_intra_prediction = false;
		bool loop_filter_across_slices = true;
		std::uint32_t log2_max_pic_order_cnt_lsb = 8;
		std::uint32_t coded_width = 0;
		std::uint32_t coded_height = 0;
	};

	struct av1_encode_layout {
		std::uint32_t seq_level_idx = 0;
		bool high_tier = false;
		bool use_128x128_superblock = false;
		bool enable_filter_intra = false;
		bool enable_intra_edge_filter = false;
		bool enable_interintra_compound = false;
		bool enable_masked_compound = false;
		bool enable_warped_motion = false;
		bool enable_dual_filter = false;
		bool enable_order_hint = false;
		bool enable_jnt_comp = false;
		bool enable_ref_frame_mvs = false;
		bool screen_content_tools = false;
		bool enable_superres = false;
		bool enable_cdef = false;
		bool enable_restoration = false;
		std::uint32_t order_hint_bits = 8;
		std::uint32_t interpolation_filter = 0;
		bool tx_mode_select_key = true;
		bool tx_mode_select_inter = true;
	};

	using ::ID3D12VideoDevice3;
	using ::ID3D12VideoEncoder;
	using ::ID3D12VideoEncoderHeap;
	using ::ID3D12VideoEncodeCommandList3;
	using ::D3D12_VIDEO_ENCODER_AV1_POST_ENCODE_VALUES;
	using ::D3D12_VIDEO_ENCODER_AV1_PICTURE_CONTROL_SUBREGIONS_LAYOUT_DATA_TILES;

	struct video_encode_session {
		com_ptr<ID3D12VideoDevice3> video_device;
		com_ptr<ID3D12VideoEncoder> encoder;
		com_ptr<ID3D12VideoEncoderHeap> heap;
		com_ptr<ID3D12Resource> reconstructed[2];
		bool reconstructed_array = false;
		video_encode_request request;
		hevc_encode_layout hevc;
		av1_encode_layout av1;
		bool rate_reconfiguration = false;
		std::uint64_t bitstream_size = 0;
		std::uint64_t hardware_metadata_size = 0;
		std::uint64_t resolved_metadata_size = 0;
		std::uint32_t max_subregions = 1;
		std::uint32_t subregion_block_pixels = 1;
		D3D12_VIDEO_ENCODER_PROFILE_HEVC hevc_profile = D3D12_VIDEO_ENCODER_PROFILE_HEVC_MAIN;
		D3D12_VIDEO_ENCODER_AV1_PROFILE av1_profile = D3D12_VIDEO_ENCODER_AV1_PROFILE_MAIN;
		D3D12_VIDEO_ENCODER_LEVEL_TIER_CONSTRAINTS_HEVC hevc_level = {};
		D3D12_VIDEO_ENCODER_AV1_LEVEL_TIER_CONSTRAINTS av1_level = {};
		D3D12_VIDEO_ENCODER_CODEC_CONFIGURATION_HEVC hevc_config = {};
		D3D12_VIDEO_ENCODER_AV1_CODEC_CONFIGURATION av1_config = {};
		D3D12_VIDEO_ENCODER_SEQUENCE_GOP_STRUCTURE_HEVC hevc_gop = {};
		D3D12_VIDEO_ENCODER_AV1_SEQUENCE_STRUCTURE av1_gop = {};
		D3D12_VIDEO_ENCODER_FRAME_SUBREGION_LAYOUT_MODE subregion_mode = D3D12_VIDEO_ENCODER_FRAME_SUBREGION_LAYOUT_MODE_FULL_FRAME;
		D3D12_VIDEO_ENCODER_AV1_PICTURE_CONTROL_SUBREGIONS_LAYOUT_DATA_TILES av1_tiles = {};
		D3D12_VIDEO_ENCODER_AV1_TX_MODE av1_tx_key = D3D12_VIDEO_ENCODER_AV1_TX_MODE_SELECT;
		D3D12_VIDEO_ENCODER_AV1_TX_MODE av1_tx_inter = D3D12_VIDEO_ENCODER_AV1_TX_MODE_SELECT;
		D3D12_VIDEO_ENCODER_RATE_CONTROL_CQP cqp = {};
		D3D12_VIDEO_ENCODER_RATE_CONTROL_CBR cbr = {};
		D3D12_VIDEO_ENCODER_RATE_CONTROL_VBR vbr = {};
	};

	struct video_encode_frame {
		com_ptr<ID3D12CommandAllocator> allocator;
		com_ptr<ID3D12VideoEncodeCommandList3> list;
		com_ptr<ID3D12CommandAllocator> acquire_allocator;
		com_ptr<ID3D12GraphicsCommandList> acquire_list;
		com_ptr<ID3D12CommandAllocator> release_allocator;
		com_ptr<ID3D12GraphicsCommandList> release_list;
		com_ptr<ID3D12Resource> source;
		com_ptr<ID3D12Resource> bitstream;
		com_ptr<ID3D12Resource> hardware_metadata;
		com_ptr<ID3D12Resource> resolved_metadata;
		com_ptr<ID3D12QueryHeap> timestamps;
		com_ptr<ID3D12Resource> timestamp_results;
		const unsigned char* bitstream_data = nullptr;
		const unsigned char* resolved_data = nullptr;
		const std::uint64_t* timestamp_data = nullptr;
	};

	struct video_encode_picture {
		bool keyframe = true;
		std::uint32_t picture_index = 0;
		std::uint32_t order_hint = 0;
		std::uint32_t target_slot = 0;
		bool use_reference = false;
		std::uint32_t reference_slot = 1;
		std::uint32_t reference_picture_index = 0;
		std::uint32_t reference_order_hint = 0;
		bool reference_keyframe = true;
		bool rate_changed = false;
	};

	constexpr std::uint64_t video_encode_metadata_overflow = std::uint64_t{ 1 } << 63;

	struct video_encode_region {
		std::uint64_t offset = 0;
		std::uint64_t size = 0;
	};

	struct video_encode_result {
		std::uint64_t error_flags = 0;
		std::uint64_t written_bytes = 0;
		std::uint64_t region_count = 0;
		D3D12_VIDEO_ENCODER_AV1_PICTURE_CONTROL_SUBREGIONS_LAYOUT_DATA_TILES av1_tiles = {};
		D3D12_VIDEO_ENCODER_AV1_POST_ENCODE_VALUES av1_values = {};
	};

	[[nodiscard]] auto create_video_encode_queue(
		ID3D12Device* device
	) -> com_ptr<ID3D12CommandQueue>;

	[[nodiscard]] auto nv12_storage_supported(
		ID3D12Device* device
	) -> bool;

	[[nodiscard]] auto create_video_encode_session(
		ID3D12Device* device,
		const video_encode_request& request,
		video_encode_session& session
	) -> const char*;

	[[nodiscard]] auto create_video_encode_frame(
		ID3D12Device* device,
		const video_encode_session& session,
		bool storage_source,
		video_encode_frame& frame
	) -> const char*;

	auto create_texture_plane_uav(
		ID3D12Device* device,
		ID3D12Resource* resource,
		DXGI_FORMAT format,
		std::uint32_t plane,
		D3D12_CPU_DESCRIPTOR_HANDLE handle
	) -> void;

	[[nodiscard]] auto record_source_acquire(
		video_encode_frame& frame
	) -> bool;

	[[nodiscard]] auto record_source_release(
		video_encode_frame& frame,
		ID3D12Resource* luma_copy_source,
		ID3D12Resource* chroma_copy_source
	) -> bool;

	[[nodiscard]] auto record_video_encode(
		video_encode_session& session,
		video_encode_frame& frame,
		const video_encode_picture& picture
	) -> bool;

	[[nodiscard]] auto read_video_encode_result(
		const video_encode_session& session,
		const video_encode_frame& frame,
		video_encode_region* regions,
		std::uint64_t region_capacity
	) -> video_encode_result;

	auto execute_command_list(
		ID3D12CommandQueue* queue,
		ID3D12CommandList* list
	) -> void;

	auto set_video_rate(
		video_encode_session& session,
		const video_rate_config& rate
	) -> void;

	[[nodiscard]] auto create_timestamp_query_heap(
		ID3D12Device* device,
		std::uint32_t count
	) -> com_ptr<ID3D12QueryHeap>;

	[[nodiscard]] auto create_readback_buffer(
		ID3D12Device* device,
		std::uint64_t size
	) -> com_ptr<ID3D12Resource>;

	auto end_timestamp_query(
		ID3D12GraphicsCommandList* list,
		ID3D12QueryHeap* heap,
		std::uint32_t index
	) -> void;

	auto resolve_timestamp_queries(
		ID3D12GraphicsCommandList* list,
		ID3D12QueryHeap* heap,
		ID3D12Resource* readback,
		std::uint32_t first_query,
		std::uint32_t query_count
	) -> void;

	[[nodiscard]] auto timestamp_frequency(
		ID3D12CommandQueue* queue
	) -> std::uint64_t;

	struct clock_calibration {
		std::uint64_t gpu_ticks = 0;
		std::uint64_t host_ticks = 0;
		bool valid = false;
	};

	[[nodiscard]] auto calibrate_clock(
		ID3D12CommandQueue* queue
	) -> clock_calibration;

	[[nodiscard]] auto supports_unordered_access(
		ID3D12Resource* resource
	) -> bool;

	auto create_raw_buffer_uav(
		ID3D12Device* device,
		ID3D12Resource* resource,
		std::uint32_t first_element,
		std::uint32_t num_elements,
		D3D12_CPU_DESCRIPTOR_HANDLE handle
	) -> void;

	auto create_structured_buffer_uav(
		ID3D12Device* device,
		ID3D12Resource* resource,
		std::uint32_t first_element,
		std::uint32_t num_elements,
		std::uint32_t stride,
		D3D12_CPU_DESCRIPTOR_HANDLE handle
	) -> void;

	auto create_structured_buffer_srv(
		ID3D12Device* device,
		ID3D12Resource* resource,
		std::uint32_t first_element,
		std::uint32_t num_elements,
		std::uint32_t stride,
		D3D12_CPU_DESCRIPTOR_HANDLE handle
	) -> void;

	auto create_raw_buffer_srv(
		ID3D12Device* device,
		ID3D12Resource* resource,
		std::uint32_t first_element,
		std::uint32_t num_elements,
		D3D12_CPU_DESCRIPTOR_HANDLE handle
	) -> void;

	[[nodiscard]] auto create_compute_pipeline_state(
		ID3D12Device* device,
		ID3D12RootSignature* root_signature,
		const void* bytecode,
		std::size_t bytecode_size
	) -> com_ptr<ID3D12PipelineState>;

	struct render_target_blend {
		bool blend_enable = false;
		D3D12_BLEND src_blend = blend_one;
		D3D12_BLEND dst_blend = blend_zero;
		D3D12_BLEND_OP blend_op = blend_op_add;
		D3D12_BLEND src_blend_alpha = blend_one;
		D3D12_BLEND dst_blend_alpha = blend_zero;
		D3D12_BLEND_OP blend_op_alpha = blend_op_add;
		std::uint8_t write_mask = 0x0f;
	};

	struct graphics_pipeline_desc {
		ID3D12RootSignature* root_signature = nullptr;
		const void* vs = nullptr;
		std::size_t vs_size = 0;
		const void* ps = nullptr;
		std::size_t ps_size = 0;
		const void* as = nullptr;
		std::size_t as_size = 0;
		const void* ms = nullptr;
		std::size_t ms_size = 0;
		D3D12_FILL_MODE fill_mode = fill_solid;
		D3D12_CULL_MODE cull_mode = cull_back;
		bool front_counter_clockwise = true;
		bool depth_clip_enable = true;
		std::int32_t depth_bias = 0;
		float depth_bias_clamp = 0.0f;
		float depth_bias_slope = 0.0f;
		bool depth_enable = true;
		bool depth_write = true;
		D3D12_COMPARISON_FUNC depth_func = compare_less;
		D3D12_PRIMITIVE_TOPOLOGY_TYPE topology_type = topology_type_triangle;
		std::uint32_t rtv_count = 0;
		DXGI_FORMAT rtv_formats[8]{};
		render_target_blend rtv_blends[8]{};
		DXGI_FORMAT dsv_format = format_unknown;
		std::uint32_t sample_count = 1;
		bool alpha_to_coverage = false;
	};

	[[nodiscard]] auto create_graphics_pipeline_state(
		ID3D12Device* device,
		const graphics_pipeline_desc& desc
	) -> com_ptr<ID3D12PipelineState>;

	[[nodiscard]] auto create_mesh_pipeline_state(
		ID3D12Device* device,
		const graphics_pipeline_desc& desc,
		long* out_hr = nullptr
	) -> com_ptr<ID3D12PipelineState>;

	auto dispatch_mesh(
		ID3D12GraphicsCommandList* list,
		std::uint32_t group_count_x,
		std::uint32_t group_count_y,
		std::uint32_t group_count_z
	) -> void;

	auto set_viewport(
		ID3D12GraphicsCommandList* list,
		float x,
		float y,
		float width,
		float height,
		float min_depth,
		float max_depth
	) -> void;

	auto set_scissor(
		ID3D12GraphicsCommandList* list,
		std::int32_t left,
		std::int32_t top,
		std::int32_t right,
		std::int32_t bottom
	) -> void;

	auto begin_event(
		ID3D12GraphicsCommandList* list,
		const char* label,
		std::size_t label_size
	) -> void;

	auto end_event(
		ID3D12GraphicsCommandList* list
	) -> void;

	auto set_index_buffer(
		ID3D12GraphicsCommandList* list,
		std::uint64_t gpu_address,
		std::uint32_t size_bytes,
		bool format_32bit
	) -> void;

	auto write_buffer_immediate(
		ID3D12GraphicsCommandList* list,
		std::uint64_t gpu_address,
		std::uint32_t value
	) -> void;

	[[nodiscard]] auto resource_byte_width(
		ID3D12Resource* resource
	) -> std::uint64_t;

	[[nodiscard]] auto create_draw_indexed_command_signature(
		ID3D12Device* device,
		std::uint32_t byte_stride
	) -> com_ptr<ID3D12CommandSignature>;

	[[nodiscard]] auto create_dispatch_mesh_command_signature(
		ID3D12Device* device,
		std::uint32_t byte_stride
	) -> com_ptr<ID3D12CommandSignature>;

	[[nodiscard]] auto create_dispatch_command_signature(
		ID3D12Device* device
	) -> com_ptr<ID3D12CommandSignature>;

	auto execute_indirect(
		ID3D12GraphicsCommandList* list,
		ID3D12CommandSignature* signature,
		std::uint32_t max_command_count,
		ID3D12Resource* argument_buffer,
		std::uint64_t argument_offset
	) -> void;
}

namespace gse::directx {
	[[nodiscard]] auto video_codec_of(
		const video_encode_session& session
	) -> D3D12_VIDEO_ENCODER_CODEC;

	[[nodiscard]] auto video_profile_of(
		video_encode_session& session
	) -> D3D12_VIDEO_ENCODER_PROFILE_DESC;

	[[nodiscard]] auto video_level_of(
		video_encode_session& session
	) -> D3D12_VIDEO_ENCODER_LEVEL_SETTING;

	[[nodiscard]] auto video_configuration_of(
		video_encode_session& session
	) -> D3D12_VIDEO_ENCODER_CODEC_CONFIGURATION;

	[[nodiscard]] auto video_gop_of(
		video_encode_session& session
	) -> D3D12_VIDEO_ENCODER_SEQUENCE_GOP_STRUCTURE;

	[[nodiscard]] auto video_rate_of(
		video_encode_session& session
	) -> D3D12_VIDEO_ENCODER_RATE_CONTROL;

	[[nodiscard]] auto video_subregions_of(
		video_encode_session& session
	) -> D3D12_VIDEO_ENCODER_PICTURE_CONTROL_SUBREGIONS_LAYOUT_DATA;

	[[nodiscard]] auto video_resolution_of(
		const video_encode_session& session
	) -> D3D12_VIDEO_ENCODER_PICTURE_RESOLUTION_DESC;

	auto fill_video_rate(
		video_encode_session& session
	) -> void;

	[[nodiscard]] auto negotiate_hevc(
		video_encode_session& session
	) -> const char*;

	[[nodiscard]] auto negotiate_av1(
		video_encode_session& session
	) -> const char*;

	[[nodiscard]] auto uniform_tiles_for(
		const video_encode_session& session
	) -> D3D12_VIDEO_ENCODER_AV1_PICTURE_CONTROL_SUBREGIONS_LAYOUT_DATA_TILES;

	[[nodiscard]] auto query_video_encoder_support(
		video_encode_session& session
	) -> const char*;

	[[nodiscard]] auto create_nv12_texture(
		ID3D12Device* device,
		std::uint32_t width,
		std::uint32_t height,
		std::uint32_t array_size,
		D3D12_RESOURCE_FLAGS flags
	) -> com_ptr<ID3D12Resource>;

	[[nodiscard]] auto create_host_visible_buffer(
		ID3D12Device* device,
		std::uint64_t size
	) -> com_ptr<ID3D12Resource>;

	[[nodiscard]] auto video_texture_barrier(
		ID3D12Resource* resource,
		std::uint32_t array_slice,
		bool whole_resource,
		D3D12_BARRIER_SYNC sync_before,
		D3D12_BARRIER_ACCESS access_before,
		D3D12_BARRIER_LAYOUT layout_before,
		D3D12_BARRIER_SYNC sync_after,
		D3D12_BARRIER_ACCESS access_after,
		D3D12_BARRIER_LAYOUT layout_after
	) -> D3D12_TEXTURE_BARRIER;

}

template <typename T>
gse::directx::com_ptr<T>::com_ptr(T* ptr) : m_ptr(ptr) {}

template <typename T>
gse::directx::com_ptr<T>::com_ptr(com_ptr&& other) noexcept : m_ptr(other.m_ptr) {
	other.m_ptr = nullptr;
}

template <typename T>
auto gse::directx::com_ptr<T>::operator=(com_ptr&& other) noexcept -> com_ptr& {
	if (this != &other) {
		reset();
		m_ptr = other.m_ptr;
		other.m_ptr = nullptr;
	}
	return *this;
}

template <typename T>
gse::directx::com_ptr<T>::~com_ptr() {
	reset();
}

template <typename T>
auto gse::directx::com_ptr<T>::get() const -> T* {
	return m_ptr;
}

template <typename T>
auto gse::directx::com_ptr<T>::operator->() const -> T* {
	return m_ptr;
}

template <typename T>
gse::directx::com_ptr<T>::operator bool() const {
	return m_ptr != nullptr;
}

template <typename T>
auto gse::directx::com_ptr<T>::reset() -> void {
	if (m_ptr) {
		m_ptr->Release();
		m_ptr = nullptr;
	}
}

template <typename T>
auto gse::directx::com_ptr<T>::put() -> T** {
	reset();
	return &m_ptr;
}

auto gse::directx::enable_debug_layer(const bool gpu_based_validation) -> bool {
	ID3D12Debug* debug = nullptr;
	if (SUCCEEDED(D3D12GetDebugInterface(IID_PPV_ARGS(&debug))) && debug) {
		debug->EnableDebugLayer();
		debug->Release();
	}
	if (!gpu_based_validation) {
		return false;
	}
	ID3D12Debug1* debug1 = nullptr;
	if (SUCCEEDED(D3D12GetDebugInterface(IID_PPV_ARGS(&debug1))) && debug1) {
		debug1->SetEnableGPUBasedValidation(TRUE);
		debug1->Release();
		return true;
	}
	return false;
}

auto gse::directx::set_resource_name(ID3D12Resource* resource, const char* name, const std::size_t length) -> void {
	set_object_name(resource, name, length);
}

auto gse::directx::set_object_name(ID3D12Object* object, const char* name, const std::size_t length) -> void {
	if (!object || !name || length == 0) {
		return;
	}
	wchar_t wide[256];
	const int written = MultiByteToWideChar(CP_UTF8, 0, name, static_cast<int>(length), wide, 255);
	wide[written > 0 ? written : 0] = L'\0';
	object->SetName(wide);
}

auto gse::directx::close_command_list(ID3D12GraphicsCommandList* list, long& out_hr) -> bool {
	const HRESULT hr = list->Close();
	out_hr = static_cast<long>(hr);
	return SUCCEEDED(hr);
}

auto gse::directx::disable_debug_break(ID3D12Device* device) -> void {
	ID3D12InfoQueue* queue = nullptr;
	if (!device || FAILED(device->QueryInterface(IID_PPV_ARGS(&queue))) || !queue) {
		return;
	}
	queue->SetBreakOnSeverity(D3D12_MESSAGE_SEVERITY_CORRUPTION, false);
	queue->SetBreakOnSeverity(D3D12_MESSAGE_SEVERITY_ERROR, false);
	queue->SetBreakOnSeverity(D3D12_MESSAGE_SEVERITY_WARNING, false);
	queue->Release();
}

auto gse::directx::drain_debug_messages(ID3D12Device* device, void (*sink)(void* context, const char* message), void* context) -> void {
	ID3D12InfoQueue* queue = nullptr;
	if (!device || !sink || FAILED(device->QueryInterface(IID_PPV_ARGS(&queue))) || !queue) {
		return;
	}
	const auto count = queue->GetNumStoredMessages();
	alignas(16) char storage[4096];
	for (UINT64 i = 0; i < count; ++i) {
		SIZE_T len = 0;
		if (FAILED(queue->GetMessage(i, nullptr, &len)) || len == 0 || len > sizeof(storage)) {
			continue;
		}
		auto* message = reinterpret_cast<D3D12_MESSAGE*>(storage);
		if (SUCCEEDED(queue->GetMessage(i, message, &len)) && message->pDescription && message->Severity <= D3D12_MESSAGE_SEVERITY_WARNING) {
			sink(context, message->pDescription);
		}
	}
	queue->ClearStoredMessages();
	queue->Release();
}

auto gse::directx::enable_dred() -> bool {
	ID3D12DeviceRemovedExtendedDataSettings* settings = nullptr;
	if (FAILED(D3D12GetDebugInterface(IID_PPV_ARGS(&settings))) || !settings) {
		return false;
	}
	settings->SetAutoBreadcrumbsEnablement(D3D12_DRED_ENABLEMENT_FORCED_ON);
	settings->SetPageFaultEnablement(D3D12_DRED_ENABLEMENT_FORCED_ON);
	settings->Release();
	return true;
}

auto gse::directx::narrow_debug_name(const wchar_t* wide, char* out, const int cap) -> const char* {
	if (!wide || cap <= 1) {
		return nullptr;
	}
	const int written = WideCharToMultiByte(CP_UTF8, 0, wide, -1, out, cap - 1, nullptr, nullptr);
	if (written <= 0) {
		return nullptr;
	}
	out[cap - 1] = '\0';
	return out;
}

auto gse::directx::dump_dred(ID3D12Device* device, void (*sink)(void* context, const char* message), void (*op_sink)(void* context, unsigned int index, unsigned int completed, D3D12_AUTO_BREADCRUMB_OP op), void* context) -> void {
	if (!device || !sink || !op_sink) {
		return;
	}
	ID3D12DeviceRemovedExtendedData* dred = nullptr;
	if (FAILED(device->QueryInterface(IID_PPV_ARGS(&dred))) || !dred) {
		sink(context, "DRED: extended data interface unavailable (not enabled before device creation)");
		return;
	}

	char line[1024];

	D3D12_DRED_AUTO_BREADCRUMBS_OUTPUT breadcrumbs = {};
	if (SUCCEEDED(dred->GetAutoBreadcrumbsOutput(&breadcrumbs))) {
		const D3D12_AUTO_BREADCRUMB_NODE* node = breadcrumbs.pHeadAutoBreadcrumbNode;
		int node_index = 0;
		int incomplete_count = 0;
		while (node && node_index < 65536) {
			const UINT32 count = node->BreadcrumbCount;
			const UINT32 completed = node->pLastBreadcrumbValue ? *node->pLastBreadcrumbValue : 0;
			if (count != 0 && completed < count) {
				++incomplete_count;
				char queue_buf[256];
				char list_buf[256];
				const char* queue_name = node->pCommandQueueDebugNameA;
				if (!queue_name) {
					queue_name = narrow_debug_name(node->pCommandQueueDebugNameW, queue_buf, static_cast<int>(sizeof(queue_buf)));
				}
				if (!queue_name) {
					queue_name = "?";
				}
				const char* list_name = node->pCommandListDebugNameA;
				if (!list_name) {
					list_name = narrow_debug_name(node->pCommandListDebugNameW, list_buf, static_cast<int>(sizeof(list_buf)));
				}
				if (!list_name) {
					list_name = "?";
				}
				std::snprintf(line, sizeof(line), "DRED node[%d] queue='%s' list='%s' completed %u/%u ops -- GPU hung in this list", node_index, queue_name, list_name, completed, count);
				sink(context, line);
				const UINT32 first = completed > 4u ? completed - 4u : 0u;
				const UINT32 last = completed + 4u < count ? completed + 4u : count;
				for (UINT32 i = first; i < last; ++i) {
					op_sink(context, i, completed, node->pCommandHistory[i]);
				}
			}
			node = node->pNext;
			++node_index;
		}
		std::snprintf(line, sizeof(line), "DRED: %d breadcrumb nodes walked, %d incomplete", node_index, incomplete_count);
		sink(context, line);
	}
	else {
		sink(context, "DRED: no auto-breadcrumb output available");
	}

	D3D12_DRED_PAGE_FAULT_OUTPUT page_fault = {};
	if (SUCCEEDED(dred->GetPageFaultAllocationOutput(&page_fault)) && page_fault.PageFaultVA != 0) {
		std::snprintf(line, sizeof(line), "DRED page fault at GPU VA 0x%llx", static_cast<unsigned long long>(page_fault.PageFaultVA));
		sink(context, line);
		for (const D3D12_DRED_ALLOCATION_NODE* a = page_fault.pHeadExistingAllocationNode; a; a = a->pNext) {
			char alloc_buf[256];
			const char* alloc_name = a->ObjectNameA;
			if (!alloc_name) {
				alloc_name = narrow_debug_name(a->ObjectNameW, alloc_buf, static_cast<int>(sizeof(alloc_buf)));
			}
			if (!alloc_name) {
				alloc_name = "?";
			}
			std::snprintf(line, sizeof(line), "    existing allocation '%s' type=%d", alloc_name, static_cast<int>(a->AllocationType));
			sink(context, line);
		}
		for (const D3D12_DRED_ALLOCATION_NODE* a = page_fault.pHeadRecentFreedAllocationNode; a; a = a->pNext) {
			char alloc_buf[256];
			const char* alloc_name = a->ObjectNameA;
			if (!alloc_name) {
				alloc_name = narrow_debug_name(a->ObjectNameW, alloc_buf, static_cast<int>(sizeof(alloc_buf)));
			}
			if (!alloc_name) {
				alloc_name = "?";
			}
			std::snprintf(line, sizeof(line), "    recently freed allocation '%s' type=%d", alloc_name, static_cast<int>(a->AllocationType));
			sink(context, line);
		}
	}

	dred->Release();
}

auto gse::directx::create_factory() -> com_ptr<IDXGIFactory4> {
	com_ptr<IDXGIFactory4> factory;
	CreateDXGIFactory2(0, IID_PPV_ARGS(factory.put()));
	return factory;
}

auto gse::directx::create_device(IDXGIFactory4* factory, long* out_hr, long* out_nvidia_hr) -> com_ptr<ID3D12Device> {
	wchar_t exe_path[MAX_PATH] = {};
	wchar_t saved_cwd[MAX_PATH] = {};
	const DWORD path_len = GetModuleFileNameW(nullptr, exe_path, MAX_PATH);
	const DWORD cwd_len = GetCurrentDirectoryW(MAX_PATH, saved_cwd);
	bool cwd_changed = false;
	if (path_len > 0 && path_len < MAX_PATH) {
		DWORD i = path_len;
		while (i > 0 && exe_path[i] != L'\\' && exe_path[i] != L'/') {
			--i;
		}
		if (i > 0) {
			exe_path[i] = L'\0';
			cwd_changed = SetCurrentDirectoryW(exe_path) != 0;
		}
	}

	com_ptr<ID3D12Device> device;
	HRESULT hr = DXGI_ERROR_NOT_FOUND;

	if (factory) {
		UINT best_index = 0;
		bool have_best = false;
		bool best_is_nvidia = false;
		SIZE_T best_vram = 0;
		for (UINT i = 0;; ++i) {
			com_ptr<IDXGIAdapter1> adapter;
			if (factory->EnumAdapters1(i, adapter.put()) == DXGI_ERROR_NOT_FOUND) {
				break;
			}
			DXGI_ADAPTER_DESC1 desc = {};
			adapter->GetDesc1(&desc);
			if ((desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) != 0) {
				continue;
			}
			const bool is_nvidia = desc.VendorId == 0x10de;
			const HRESULT support = D3D12CreateDevice(adapter.get(), D3D_FEATURE_LEVEL_11_0, __uuidof(ID3D12Device), nullptr);
			if (is_nvidia && out_nvidia_hr) {
				*out_nvidia_hr = static_cast<long>(support);
			}
			if (FAILED(support)) {
				continue;
			}
			const bool better = !have_best || (is_nvidia && !best_is_nvidia) ||
				(is_nvidia == best_is_nvidia && desc.DedicatedVideoMemory > best_vram);
			if (better) {
				best_vram = desc.DedicatedVideoMemory;
				best_index = i;
				best_is_nvidia = is_nvidia;
				have_best = true;
			}
		}
		if (have_best) {
			com_ptr<IDXGIAdapter1> best;
			if (factory->EnumAdapters1(best_index, best.put()) != DXGI_ERROR_NOT_FOUND) {
				hr = D3D12CreateDevice(best.get(), D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(device.put()));
			}
		}
	}

	if (FAILED(hr) || !device) {
		device.reset();
		hr = D3D12CreateDevice(nullptr, D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(device.put()));
	}

	if (cwd_changed && cwd_len > 0 && cwd_len < MAX_PATH) {
		SetCurrentDirectoryW(saved_cwd);
	}
	if (out_hr) {
		*out_hr = static_cast<long>(hr);
	}
	return device;
}

auto gse::directx::create_direct_queue(ID3D12Device* device) -> com_ptr<ID3D12CommandQueue> {
	const D3D12_COMMAND_QUEUE_DESC desc = {
		.Type = D3D12_COMMAND_LIST_TYPE_DIRECT,
	};
	com_ptr<ID3D12CommandQueue> queue;
	device->CreateCommandQueue(&desc, IID_PPV_ARGS(queue.put()));
	return queue;
}

auto gse::directx::create_compute_queue(ID3D12Device* device) -> com_ptr<ID3D12CommandQueue> {
	const D3D12_COMMAND_QUEUE_DESC desc = {
		.Type = D3D12_COMMAND_LIST_TYPE_COMPUTE,
	};
	com_ptr<ID3D12CommandQueue> queue;
	device->CreateCommandQueue(&desc, IID_PPV_ARGS(queue.put()));
	return queue;
}

auto gse::directx::create_fence(ID3D12Device* device, const std::uint64_t initial_value) -> com_ptr<ID3D12Fence> {
	com_ptr<ID3D12Fence> fence;
	device->CreateFence(initial_value, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(fence.put()));
	return fence;
}

auto gse::directx::create_command_allocator(ID3D12Device* device, const bool compute, long* out_hr) -> com_ptr<ID3D12CommandAllocator> {
	const auto type = compute ? D3D12_COMMAND_LIST_TYPE_COMPUTE : D3D12_COMMAND_LIST_TYPE_DIRECT;
	com_ptr<ID3D12CommandAllocator> allocator;
	const HRESULT hr = device->CreateCommandAllocator(type, IID_PPV_ARGS(allocator.put()));
	if (out_hr) {
		*out_hr = hr;
	}
	return allocator;
}

auto gse::directx::create_command_list(ID3D12Device* device, ID3D12CommandAllocator* allocator, const bool compute, long* out_hr) -> com_ptr<ID3D12GraphicsCommandList> {
	const auto type = compute ? D3D12_COMMAND_LIST_TYPE_COMPUTE : D3D12_COMMAND_LIST_TYPE_DIRECT;
	com_ptr<ID3D12GraphicsCommandList> list;
	const HRESULT hr = device->CreateCommandList(0, type, allocator, nullptr, IID_PPV_ARGS(list.put()));
	if (out_hr) {
		*out_hr = hr;
	}
	if (list) {
		list->Close();
	}
	return list;
}

auto gse::directx::is_compute_command_list(ID3D12GraphicsCommandList* list) -> bool {
	return list && list->GetType() == D3D12_COMMAND_LIST_TYPE_COMPUTE;
}

auto gse::directx::enhanced_barriers_supported(ID3D12Device* device) -> bool {
	D3D12_FEATURE_DATA_D3D12_OPTIONS12 options = {};
	if (FAILED(device->CheckFeatureSupport(D3D12_FEATURE_D3D12_OPTIONS12, &options, sizeof(options)))) {
		return false;
	}
	return options.EnhancedBarriersSupported;
}

auto gse::directx::barrier(ID3D12GraphicsCommandList* list, const D3D12_GLOBAL_BARRIER* global_barriers, const std::uint32_t global_count, const D3D12_TEXTURE_BARRIER* texture_barriers, const std::uint32_t texture_count) -> void {
	if (global_count == 0 && texture_count == 0) {
		return;
	}
	com_ptr<ID3D12GraphicsCommandList7> list7;
	list->QueryInterface(IID_PPV_ARGS(list7.put()));
	if (!list7) {
		return;
	}
	D3D12_BARRIER_GROUP groups[2] = {};
	std::uint32_t group_count = 0;
	if (global_count != 0) {
		groups[group_count].Type = D3D12_BARRIER_TYPE_GLOBAL;
		groups[group_count].NumBarriers = global_count;
		groups[group_count].pGlobalBarriers = global_barriers;
		++group_count;
	}
	if (texture_count != 0) {
		groups[group_count].Type = D3D12_BARRIER_TYPE_TEXTURE;
		groups[group_count].NumBarriers = texture_count;
		groups[group_count].pTextureBarriers = texture_barriers;
		++group_count;
	}
	list7->Barrier(group_count, groups);
}

auto gse::directx::texture_discard_barrier(ID3D12Resource* resource, const D3D12_BARRIER_SYNC sync_after, const D3D12_BARRIER_ACCESS access_after, const D3D12_BARRIER_LAYOUT layout_after) -> D3D12_TEXTURE_BARRIER {
	return {
		.SyncBefore = D3D12_BARRIER_SYNC_NONE,
		.SyncAfter = sync_after,
		.AccessBefore = D3D12_BARRIER_ACCESS_NO_ACCESS,
		.AccessAfter = access_after,
		.LayoutBefore = D3D12_BARRIER_LAYOUT_UNDEFINED,
		.LayoutAfter = allows_simultaneous_access(resource) ? D3D12_BARRIER_LAYOUT_COMMON : layout_after,
		.pResource = resource,
		.Subresources = {
			.IndexOrFirstMipLevel = 0xffffffff,
		},
		.Flags = D3D12_TEXTURE_BARRIER_FLAG_DISCARD,
	};
}

auto gse::directx::texture_layout_barrier(ID3D12Resource* resource, const D3D12_BARRIER_SYNC sync_before, const D3D12_BARRIER_ACCESS access_before, const D3D12_BARRIER_LAYOUT layout_before, const D3D12_BARRIER_SYNC sync_after, const D3D12_BARRIER_ACCESS access_after, const D3D12_BARRIER_LAYOUT layout_after) -> D3D12_TEXTURE_BARRIER {
	const bool shared = allows_simultaneous_access(resource);
	return {
		.SyncBefore = sync_before,
		.SyncAfter = sync_after,
		.AccessBefore = access_before,
		.AccessAfter = access_after,
		.LayoutBefore = shared ? D3D12_BARRIER_LAYOUT_COMMON : layout_before,
		.LayoutAfter = shared ? D3D12_BARRIER_LAYOUT_COMMON : layout_after,
		.pResource = resource,
		.Subresources = {
			.IndexOrFirstMipLevel = 0xffffffff,
		},
		.Flags = D3D12_TEXTURE_BARRIER_FLAG_NONE,
	};
}

auto gse::directx::create_rtv_heap(ID3D12Device* device, const std::uint32_t descriptor_count) -> com_ptr<ID3D12DescriptorHeap> {
	const D3D12_DESCRIPTOR_HEAP_DESC desc = {
		.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV,
		.NumDescriptors = descriptor_count,
	};
	com_ptr<ID3D12DescriptorHeap> heap;
	device->CreateDescriptorHeap(&desc, IID_PPV_ARGS(heap.put()));
	return heap;
}

auto gse::directx::rtv_descriptor_size(ID3D12Device* device) -> std::uint32_t {
	return device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);
}

auto gse::directx::tearing_supported(IDXGIFactory4* factory) -> bool {
	com_ptr<IDXGIFactory5> factory5;
	if (FAILED(factory->QueryInterface(IID_PPV_ARGS(factory5.put())))) {
		return false;
	}
	BOOL allowed = FALSE;
	if (FAILED(factory5->CheckFeatureSupport(DXGI_FEATURE_PRESENT_ALLOW_TEARING, &allowed, sizeof(allowed)))) {
		return false;
	}
	return allowed != FALSE;
}

auto gse::directx::create_swapchain(IDXGIFactory4* factory, ID3D12CommandQueue* queue, void* hwnd, const std::uint32_t width, const std::uint32_t height, const std::uint32_t buffer_count, const DXGI_FORMAT format, const bool allow_tearing) -> com_ptr<IDXGISwapChain3> {
	const DXGI_SWAP_CHAIN_DESC1 desc = {
		.Width = width,
		.Height = height,
		.Format = format,
		.SampleDesc = {
			.Count = 1,
		},
		.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT,
		.BufferCount = buffer_count,
		.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD,
		.Flags = allow_tearing ? static_cast<UINT>(DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING) : 0u,
	};

	IDXGISwapChain1* sc1 = nullptr;
	factory->CreateSwapChainForHwnd(queue, static_cast<HWND>(hwnd), &desc, nullptr, nullptr, &sc1);

	com_ptr<IDXGISwapChain3> swapchain;
	if (sc1) {
		sc1->QueryInterface(IID_PPV_ARGS(swapchain.put()));
		sc1->Release();
	}
	return swapchain;
}

auto gse::directx::resize_swapchain_buffers(IDXGISwapChain3* swapchain, const std::uint32_t width, const std::uint32_t height, const std::uint32_t buffer_count, const DXGI_FORMAT format, const bool allow_tearing) -> bool {
	const UINT flags = allow_tearing ? static_cast<UINT>(DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING) : 0u;
	return SUCCEEDED(swapchain->ResizeBuffers(buffer_count, width, height, format, flags));
}

auto gse::directx::set_swapchain_source_size(IDXGISwapChain3* swapchain, const std::uint32_t width, const std::uint32_t height) -> bool {
	return SUCCEEDED(swapchain->SetSourceSize(width, height));
}

auto gse::directx::monitor_extent_of(void* hwnd) -> monitor_extent {
	const HMONITOR monitor = MonitorFromWindow(static_cast<HWND>(hwnd), MONITOR_DEFAULTTONEAREST);
	MONITORINFO info{};
	info.cbSize = sizeof(info);
	if (!GetMonitorInfoW(monitor, &info)) {
		return {};
	}
	return {
		.width = static_cast<std::uint32_t>(info.rcMonitor.right - info.rcMonitor.left),
		.height = static_cast<std::uint32_t>(info.rcMonitor.bottom - info.rcMonitor.top),
	};
}

auto gse::directx::swapchain_buffer(IDXGISwapChain3* swapchain, const std::uint32_t index) -> com_ptr<ID3D12Resource> {
	com_ptr<ID3D12Resource> buffer;
	swapchain->GetBuffer(index, IID_PPV_ARGS(buffer.put()));
	return buffer;
}

auto gse::directx::present_swapchain(IDXGISwapChain3* swapchain, const std::uint32_t sync_interval, const std::uint32_t flags) -> present_status {
	const HRESULT hr = swapchain->Present(sync_interval, flags);
	const auto code = static_cast<std::uint32_t>(hr);
	if (hr == DXGI_ERROR_DEVICE_REMOVED || hr == DXGI_ERROR_DEVICE_RESET) {
		return { .outcome = present_outcome::device_lost, .code = code };
	}
	if (FAILED(hr)) {
		return { .outcome = present_outcome::failed, .code = code };
	}
	return { .outcome = present_outcome::presented, .code = code };
}

auto gse::directx::allocation_info(ID3D12Device* device, ID3D12Resource* resource) -> resource_allocation {
	D3D12_RESOURCE_DESC desc{};
	resource->GetDesc(&desc);
	D3D12_RESOURCE_ALLOCATION_INFO info{};
	device->GetResourceAllocationInfo(&info, 0, 1, &desc);
	return {
		.size = info.SizeInBytes,
		.alignment = info.Alignment,
	};
}

auto gse::directx::frame_statistics(IDXGISwapChain3* swapchain) -> present_statistics {
	if (!swapchain) {
		return {};
	}

	DXGI_FRAME_STATISTICS stats{};
	if (FAILED(swapchain->GetFrameStatistics(&stats))) {
		return {};
	}

	LARGE_INTEGER frequency{};
	if (!QueryPerformanceFrequency(&frequency) || frequency.QuadPart <= 0) {
		return {};
	}

	const auto ticks = static_cast<std::uint64_t>(stats.SyncQPCTime.QuadPart);
	const auto per_second = static_cast<std::uint64_t>(frequency.QuadPart);
	constexpr std::uint64_t nanos_per_second = 1'000'000'000;

	return {
		.present_count = stats.PresentCount,
		.sync_time_ns = ticks / per_second * nanos_per_second + ticks % per_second * nanos_per_second / per_second,
		.valid = true,
	};
}

auto gse::directx::create_render_target_view(ID3D12Device* device, ID3D12Resource* resource, const D3D12_CPU_DESCRIPTOR_HANDLE handle) -> void {
	device->CreateRenderTargetView(resource, nullptr, handle);
}

auto gse::directx::create_wait_event() -> void* {
	return CreateEventW(nullptr, FALSE, FALSE, nullptr);
}

auto gse::directx::wait_fence(ID3D12Fence* fence, const std::uint64_t value, void* event) -> void {
	if (fence->GetCompletedValue() < value) {
		fence->SetEventOnCompletion(value, event);
		WaitForSingleObject(event, INFINITE);
	}
}

auto gse::directx::wait_fence_for(ID3D12Fence* fence, const std::uint64_t value, const std::uint32_t timeout_ms) -> bool {
	if (fence->GetCompletedValue() >= value) {
		return true;
	}

	void* event = CreateEventW(nullptr, FALSE, FALSE, nullptr);
	if (event == nullptr) {
		return false;
	}

	fence->SetEventOnCompletion(value, event);
	const bool reached = WaitForSingleObject(event, timeout_ms) == WAIT_OBJECT_0;
	CloseHandle(event);
	return reached;
}

auto gse::directx::create_upload_buffer(ID3D12Device* device, const std::uint64_t size) -> com_ptr<ID3D12Resource> {
	const D3D12_HEAP_PROPERTIES heap = {
		.Type = D3D12_HEAP_TYPE_UPLOAD,
	};

	return create_buffer_resource(device, heap, size, D3D12_RESOURCE_FLAG_NONE);
}

auto gse::directx::create_buffer_resource(ID3D12Device* device, const D3D12_HEAP_PROPERTIES& heap, const std::uint64_t size, const D3D12_RESOURCE_FLAGS flags) -> com_ptr<ID3D12Resource> {
	const D3D12_RESOURCE_DESC1 desc = {
		.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER,
		.Width = size == 0 ? 1 : size,
		.Height = 1,
		.DepthOrArraySize = 1,
		.MipLevels = 1,
		.Format = DXGI_FORMAT_UNKNOWN,
		.SampleDesc = {
			.Count = 1,
		},
		.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR,
		.Flags = flags,
	};

	com_ptr<ID3D12Device10> device10;
	device->QueryInterface(IID_PPV_ARGS(device10.put()));
	com_ptr<ID3D12Resource> resource;
	if (device10) {
		device10->CreateCommittedResource3(&heap, D3D12_HEAP_FLAG_NONE, &desc, D3D12_BARRIER_LAYOUT_UNDEFINED, nullptr, nullptr, 0, nullptr, IID_PPV_ARGS(resource.put()));
	}
	return resource;
}

auto gse::directx::map_buffer(ID3D12Resource* buffer) -> void* {
	void* ptr = nullptr;
	buffer->Map(0, nullptr, &ptr);
	return ptr;
}

auto gse::directx::gpu_address(ID3D12Resource* buffer) -> std::uint64_t {
	return buffer->GetGPUVirtualAddress();
}

auto gse::directx::create_committed_texture(ID3D12Device* device, const D3D12_RESOURCE_DIMENSION dimension, const DXGI_FORMAT format, const std::uint32_t width, const std::uint32_t height, const std::uint32_t depth_or_array_layers, const std::uint32_t mip_levels, const D3D12_RESOURCE_FLAGS flags) -> com_ptr<ID3D12Resource> {
	const D3D12_HEAP_PROPERTIES heap = {
		.Type = D3D12_HEAP_TYPE_DEFAULT,
	};

	const D3D12_RESOURCE_DESC1 desc = {
		.Dimension = dimension,
		.Width = width,
		.Height = height,
		.DepthOrArraySize = static_cast<std::uint16_t>(depth_or_array_layers),
		.MipLevels = static_cast<std::uint16_t>(mip_levels),
		.Format = format,
		.SampleDesc = {
			.Count = 1,
		},
		.Flags = flags,
	};

	com_ptr<ID3D12Device10> device10;
	device->QueryInterface(IID_PPV_ARGS(device10.put()));
	com_ptr<ID3D12Resource> resource;
	if (device10) {
		device10->CreateCommittedResource3(&heap, D3D12_HEAP_FLAG_NONE, &desc, D3D12_BARRIER_LAYOUT_DIRECT_QUEUE_COMMON, nullptr, nullptr, 0, nullptr, IID_PPV_ARGS(resource.put()));
	}
	return resource;
}

auto gse::directx::create_shared_texture(ID3D12Device* device, const DXGI_FORMAT format, const std::uint32_t width, const std::uint32_t height, const D3D12_RESOURCE_FLAGS flags) -> com_ptr<ID3D12Resource> {
	const D3D12_HEAP_PROPERTIES heap = {
		.Type = D3D12_HEAP_TYPE_DEFAULT,
	};

	const auto shared_flags = static_cast<D3D12_RESOURCE_FLAGS>(static_cast<int>(flags) | static_cast<int>(D3D12_RESOURCE_FLAG_ALLOW_SIMULTANEOUS_ACCESS));

	const D3D12_RESOURCE_DESC1 desc = {
		.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D,
		.Width = width,
		.Height = height,
		.DepthOrArraySize = 1,
		.MipLevels = 1,
		.Format = format,
		.SampleDesc = {
			.Count = 1,
		},
		.Flags = shared_flags,
	};

	com_ptr<ID3D12Device10> device10;
	device->QueryInterface(IID_PPV_ARGS(device10.put()));
	com_ptr<ID3D12Resource> resource;
	if (device10) {
		device10->CreateCommittedResource3(&heap, D3D12_HEAP_FLAG_SHARED, &desc, D3D12_BARRIER_LAYOUT_COMMON, nullptr, nullptr, 0, nullptr, IID_PPV_ARGS(resource.put()));
	}
	return resource;
}

auto gse::directx::open_shared_texture(ID3D12Device* device, void* handle) -> com_ptr<ID3D12Resource> {
	com_ptr<ID3D12Resource> resource;
	device->OpenSharedHandle(handle, IID_PPV_ARGS(resource.put()));
	return resource;
}

auto gse::directx::create_shared_fence(ID3D12Device* device, const std::uint64_t initial_value) -> com_ptr<ID3D12Fence> {
	com_ptr<ID3D12Fence> fence;
	device->CreateFence(initial_value, D3D12_FENCE_FLAG_SHARED, IID_PPV_ARGS(fence.put()));
	return fence;
}

auto gse::directx::open_shared_fence(ID3D12Device* device, void* handle) -> com_ptr<ID3D12Fence> {
	com_ptr<ID3D12Fence> fence;
	device->OpenSharedHandle(handle, IID_PPV_ARGS(fence.put()));
	return fence;
}

auto gse::directx::share_object(ID3D12Device* device, ID3D12DeviceChild* object) -> void* {
	HANDLE handle = nullptr;
	if (FAILED(device->CreateSharedHandle(object, nullptr, GENERIC_ALL, nullptr, &handle))) {
		return nullptr;
	}
	return handle;
}

auto gse::directx::texture_byte_size(ID3D12Device* device, ID3D12Resource* resource) -> std::uint64_t {
	D3D12_RESOURCE_DESC desc;
	resource->GetDesc(&desc);
	std::uint64_t total_bytes = 0;
	device->GetCopyableFootprints(&desc, 0, 1, 0, nullptr, nullptr, nullptr, &total_bytes);
	return total_bytes;
}

auto gse::directx::allows_simultaneous_access(ID3D12Resource* resource) -> bool {
	D3D12_RESOURCE_DESC desc;
	resource->GetDesc(&desc);
	return (static_cast<int>(desc.Flags) & static_cast<int>(D3D12_RESOURCE_FLAG_ALLOW_SIMULTANEOUS_ACCESS)) != 0;
}

auto gse::directx::allows_render_target(ID3D12Resource* resource) -> bool {
	D3D12_RESOURCE_DESC desc;
	resource->GetDesc(&desc);
	return (static_cast<int>(desc.Flags) & static_cast<int>(D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET)) != 0;
}

auto gse::directx::allows_depth_stencil(ID3D12Resource* resource) -> bool {
	D3D12_RESOURCE_DESC desc;
	resource->GetDesc(&desc);
	return (static_cast<int>(desc.Flags) & static_cast<int>(D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL)) != 0;
}

auto gse::directx::subresource_footprint(ID3D12Device* device, const DXGI_FORMAT format, const std::uint32_t width, const std::uint32_t height) -> texture_footprint {
	const D3D12_RESOURCE_DESC desc = {
		.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D,
		.Alignment = 0,
		.Width = width,
		.Height = height,
		.DepthOrArraySize = 1,
		.MipLevels = 1,
		.Format = format,
		.SampleDesc = { .Count = 1, .Quality = 0 },
		.Layout = D3D12_TEXTURE_LAYOUT_UNKNOWN,
		.Flags = D3D12_RESOURCE_FLAG_NONE,
	};

	D3D12_PLACED_SUBRESOURCE_FOOTPRINT placed = {};
	std::uint64_t total_bytes = 0;
	device->GetCopyableFootprints(&desc, 0, 1, 0, &placed, nullptr, nullptr, &total_bytes);

	return {
		.row_pitch = placed.Footprint.RowPitch,
		.total_bytes = total_bytes,
	};
}

auto gse::directx::copyable_textures(ID3D12Resource* src, ID3D12Resource* dst) -> bool {
	auto family = [](const DXGI_FORMAT f) -> DXGI_FORMAT {
		switch (f) {
			case DXGI_FORMAT_R8G8B8A8_UNORM:
			case DXGI_FORMAT_R8G8B8A8_UNORM_SRGB:
			case DXGI_FORMAT_R8G8B8A8_TYPELESS:
				return DXGI_FORMAT_R8G8B8A8_TYPELESS;
			case DXGI_FORMAT_B8G8R8A8_UNORM:
			case DXGI_FORMAT_B8G8R8A8_UNORM_SRGB:
			case DXGI_FORMAT_B8G8R8A8_TYPELESS:
				return DXGI_FORMAT_B8G8R8A8_TYPELESS;
			default:
				return f;
		}
	};

	D3D12_RESOURCE_DESC src_desc;
	D3D12_RESOURCE_DESC dst_desc;
	src->GetDesc(&src_desc);
	dst->GetDesc(&dst_desc);
	return family(src_desc.Format) == family(dst_desc.Format);
}

auto gse::directx::copy_texture_region(ID3D12GraphicsCommandList* list, ID3D12Resource* src, ID3D12Resource* dst, const texture_region& region) -> void {
	const D3D12_TEXTURE_COPY_LOCATION source = {
		.pResource = src,
		.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX,
		.SubresourceIndex = region.src_subresource,
	};
	const D3D12_TEXTURE_COPY_LOCATION destination = {
		.pResource = dst,
		.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX,
		.SubresourceIndex = region.dst_subresource,
	};
	const D3D12_BOX box = {
		.left = static_cast<UINT>(region.src_x),
		.top = static_cast<UINT>(region.src_y),
		.front = 0,
		.right = static_cast<UINT>(region.src_x) + region.width,
		.bottom = static_cast<UINT>(region.src_y) + region.height,
		.back = 1,
	};
	list->CopyTextureRegion(
		&destination,
		static_cast<UINT>(region.dst_x),
		static_cast<UINT>(region.dst_y),
		0,
		&source,
		&box
	);
}

auto gse::directx::copy_texture_to_buffer(ID3D12Device* device, ID3D12GraphicsCommandList* list, ID3D12Resource* src, ID3D12Resource* dst, const std::uint64_t dst_offset, const texture_region& region) -> void {
	D3D12_RESOURCE_DESC src_desc;
	src->GetDesc(&src_desc);

	const auto footprint = subresource_footprint(device, src_desc.Format, region.width, region.height);

	const D3D12_TEXTURE_COPY_LOCATION source = {
		.pResource = src,
		.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX,
		.SubresourceIndex = region.src_subresource,
	};
	const D3D12_TEXTURE_COPY_LOCATION destination = {
		.pResource = dst,
		.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT,
		.PlacedFootprint = {
			.Offset = dst_offset,
			.Footprint = {
				.Format = src_desc.Format,
				.Width = region.width,
				.Height = region.height,
				.Depth = 1,
				.RowPitch = static_cast<UINT>(footprint.row_pitch),
			},
		},
	};
	const D3D12_BOX box = {
		.left = static_cast<UINT>(region.src_x),
		.top = static_cast<UINT>(region.src_y),
		.front = 0,
		.right = static_cast<UINT>(region.src_x) + region.width,
		.bottom = static_cast<UINT>(region.src_y) + region.height,
		.back = 1,
	};
	list->CopyTextureRegion(&destination, 0, 0, 0, &source, &box);
}

auto gse::directx::copy_buffer_to_texture(ID3D12Device* device, ID3D12GraphicsCommandList* list, ID3D12Resource* src, ID3D12Resource* dst, const std::uint64_t src_offset, const texture_region& region) -> void {
	D3D12_RESOURCE_DESC dst_desc;
	dst->GetDesc(&dst_desc);

	const auto footprint = subresource_footprint(device, dst_desc.Format, region.width, region.height);

	const D3D12_TEXTURE_COPY_LOCATION source = {
		.pResource = src,
		.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT,
		.PlacedFootprint = {
			.Offset = src_offset,
			.Footprint = {
				.Format = dst_desc.Format,
				.Width = region.width,
				.Height = region.height,
				.Depth = 1,
				.RowPitch = static_cast<UINT>(footprint.row_pitch),
			},
		},
	};
	const D3D12_TEXTURE_COPY_LOCATION destination = {
		.pResource = dst,
		.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX,
		.SubresourceIndex = region.dst_subresource,
	};
	list->CopyTextureRegion(
		&destination,
		static_cast<UINT>(region.dst_x),
		static_cast<UINT>(region.dst_y),
		0,
		&source,
		nullptr
	);
}

auto gse::directx::upload_texture(ID3D12Device* device, ID3D12CommandQueue* queue, ID3D12Fence* fence, void* wait_event, ID3D12Resource* texture, const void* const* layer_pointers, const std::uint32_t layer_count) -> void {
	if (layer_count == 0) {
		return;
	}

	D3D12_RESOURCE_DESC desc;
	texture->GetDesc(&desc);

	std::uint64_t total_bytes = 0;
	device->GetCopyableFootprints(&desc, 0, layer_count, 0, nullptr, nullptr, nullptr, &total_bytes);

	auto upload = create_upload_buffer(device, total_bytes);
	if (!upload) {
		return;
	}
	auto* mapped = static_cast<unsigned char*>(map_buffer(upload.get()));
	if (!mapped) {
		return;
	}

	auto allocator = create_command_allocator(device);
	auto list = create_command_list(device, allocator.get());
	list->Reset(allocator.get(), nullptr);

	std::uint64_t base = 0;
	for (std::uint32_t layer = 0; layer < layer_count; ++layer) {
		D3D12_PLACED_SUBRESOURCE_FOOTPRINT footprint = {};
		std::uint32_t row_count = 0;
		std::uint64_t row_size = 0;
		std::uint64_t layer_bytes = 0;
		device->GetCopyableFootprints(&desc, layer, 1, base, &footprint, &row_count, &row_size, &layer_bytes);

		const auto* src = static_cast<const unsigned char*>(layer_pointers[layer]);
		for (std::uint32_t row = 0; row < row_count; ++row) {
			auto* dst_row = mapped + footprint.Offset + static_cast<std::uint64_t>(row) * footprint.Footprint.RowPitch;
			const auto* src_row = src + static_cast<std::uint64_t>(row) * row_size;
			for (std::uint64_t i = 0; i < row_size; ++i) {
				dst_row[i] = src_row[i];
			}
		}

		const D3D12_TEXTURE_COPY_LOCATION destination = {
			.pResource = texture,
			.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX,
			.SubresourceIndex = layer,
		};
		const D3D12_TEXTURE_COPY_LOCATION source = {
			.pResource = upload.get(),
			.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT,
			.PlacedFootprint = footprint,
		};
		list->CopyTextureRegion(&destination, 0, 0, 0, &source, nullptr);

		base = (footprint.Offset + layer_bytes + 511) & ~static_cast<std::uint64_t>(511);
	}

	upload->Unmap(0, nullptr);

	list->Close();
	ID3D12CommandList* lists[] = { list.get() };
	queue->ExecuteCommandLists(1, lists);
	const auto target = fence->GetCompletedValue() + 1;
	queue->Signal(fence, target);
	wait_fence(fence, target, wait_event);
}

auto gse::directx::create_default_buffer(ID3D12Device* device, const std::uint64_t size, const bool acceleration_structure) -> com_ptr<ID3D12Resource> {
	const D3D12_HEAP_PROPERTIES heap = {
		.Type = D3D12_HEAP_TYPE_DEFAULT,
	};
	const int flags = static_cast<int>(D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS) | (acceleration_structure ? static_cast<int>(D3D12_RESOURCE_FLAG_RAYTRACING_ACCELERATION_STRUCTURE) : 0);
	return create_buffer_resource(device, heap, size, static_cast<D3D12_RESOURCE_FLAGS>(flags));
}

auto gse::directx::create_timestamp_query_heap(ID3D12Device* device, const std::uint32_t count) -> com_ptr<ID3D12QueryHeap> {
	const D3D12_QUERY_HEAP_DESC desc = {
		.Type = D3D12_QUERY_HEAP_TYPE_TIMESTAMP,
		.Count = count,
		.NodeMask = 0,
	};
	com_ptr<ID3D12QueryHeap> heap;
	device->CreateQueryHeap(&desc, IID_PPV_ARGS(heap.put()));
	return heap;
}

auto gse::directx::create_readback_buffer(ID3D12Device* device, const std::uint64_t size) -> com_ptr<ID3D12Resource> {
	const D3D12_HEAP_PROPERTIES heap = {
		.Type = D3D12_HEAP_TYPE_READBACK,
	};
	return create_buffer_resource(device, heap, size, D3D12_RESOURCE_FLAG_NONE);
}

auto gse::directx::end_timestamp_query(ID3D12GraphicsCommandList* list, ID3D12QueryHeap* heap, const std::uint32_t index) -> void {
	list->EndQuery(heap, D3D12_QUERY_TYPE_TIMESTAMP, index);
}

auto gse::directx::resolve_timestamp_queries(ID3D12GraphicsCommandList* list, ID3D12QueryHeap* heap, ID3D12Resource* readback, const std::uint32_t first_query, const std::uint32_t query_count) -> void {
	list->ResolveQueryData(heap, D3D12_QUERY_TYPE_TIMESTAMP, first_query, query_count, readback, static_cast<std::uint64_t>(first_query) * sizeof(std::uint64_t));
}

auto gse::directx::timestamp_frequency(ID3D12CommandQueue* queue) -> std::uint64_t {
	std::uint64_t frequency = 0;
	if (FAILED(queue->GetTimestampFrequency(&frequency))) {
		return 0;
	}
	return frequency;
}

auto gse::directx::calibrate_clock(ID3D12CommandQueue* queue) -> clock_calibration {
	clock_calibration result;
	if (FAILED(queue->GetClockCalibration(&result.gpu_ticks, &result.host_ticks))) {
		return result;
	}
	result.valid = true;
	return result;
}

auto gse::directx::blas_prebuild_info(ID3D12Device* device, const blas_triangles& triangles, const std::uint32_t build_flags, std::uint64_t* out_acceleration_structure_size, std::uint64_t* out_build_scratch_size, std::uint64_t* out_update_scratch_size) -> void {
	D3D12_RAYTRACING_GEOMETRY_DESC geometry = {};
	geometry.Type = D3D12_RAYTRACING_GEOMETRY_TYPE_TRIANGLES;
	geometry.Flags = D3D12_RAYTRACING_GEOMETRY_FLAG_OPAQUE;
	geometry.Triangles.IndexFormat = triangles.index_format;
	geometry.Triangles.VertexFormat = triangles.vertex_format;
	geometry.Triangles.IndexCount = triangles.prim_count * 3;
	geometry.Triangles.VertexCount = triangles.vertex_count;
	geometry.Triangles.IndexBuffer = triangles.index_address;
	geometry.Triangles.VertexBuffer.StartAddress = triangles.vertex_address;
	geometry.Triangles.VertexBuffer.StrideInBytes = triangles.vertex_stride;

	D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_INPUTS inputs = {};
	inputs.Type = D3D12_RAYTRACING_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL;
	inputs.DescsLayout = D3D12_ELEMENTS_LAYOUT_ARRAY;
	inputs.Flags = static_cast<D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BUILD_FLAGS>(build_flags);
	inputs.NumDescs = 1;
	inputs.pGeometryDescs = &geometry;

	com_ptr<ID3D12Device5> device5;
	device->QueryInterface(IID_PPV_ARGS(device5.put()));
	D3D12_RAYTRACING_ACCELERATION_STRUCTURE_PREBUILD_INFO info = {};
	if (device5) {
		device5->GetRaytracingAccelerationStructurePrebuildInfo(&inputs, &info);
	}
	*out_acceleration_structure_size = info.ResultDataMaxSizeInBytes;
	*out_build_scratch_size = info.ScratchDataSizeInBytes;
	*out_update_scratch_size = info.UpdateScratchDataSizeInBytes;
}

auto gse::directx::tlas_prebuild_info(ID3D12Device* device, const std::uint32_t max_instances, std::uint64_t* out_acceleration_structure_size, std::uint64_t* out_build_scratch_size, std::uint64_t* out_update_scratch_size) -> void {
	*out_acceleration_structure_size = 0;
	*out_build_scratch_size = 0;
	*out_update_scratch_size = 0;

	com_ptr<ID3D12Device5> device5;
	device->QueryInterface(IID_PPV_ARGS(device5.put()));
	if (!device5) {
		return;
	}

	const D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BUILD_FLAGS flag_sets[] = {
		D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BUILD_FLAG_PREFER_FAST_BUILD,
		D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BUILD_FLAG_PREFER_FAST_BUILD | D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BUILD_FLAG_ALLOW_UPDATE,
	};

	for (const auto flags : flag_sets) {
		D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_INPUTS inputs = {};
		inputs.Type = D3D12_RAYTRACING_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL;
		inputs.DescsLayout = D3D12_ELEMENTS_LAYOUT_ARRAY;
		inputs.Flags = flags;
		inputs.NumDescs = max_instances;

		D3D12_RAYTRACING_ACCELERATION_STRUCTURE_PREBUILD_INFO info = {};
		device5->GetRaytracingAccelerationStructurePrebuildInfo(&inputs, &info);
		if (info.ResultDataMaxSizeInBytes > *out_acceleration_structure_size) {
			*out_acceleration_structure_size = info.ResultDataMaxSizeInBytes;
		}
		if (info.ScratchDataSizeInBytes > *out_build_scratch_size) {
			*out_build_scratch_size = info.ScratchDataSizeInBytes;
		}
		if (info.UpdateScratchDataSizeInBytes > *out_update_scratch_size) {
			*out_update_scratch_size = info.UpdateScratchDataSizeInBytes;
		}
	}
}

auto gse::directx::build_blas(ID3D12GraphicsCommandList* list, const std::uint64_t dst_address, const std::uint64_t src_address, const std::uint64_t scratch_address, const blas_triangles& triangles, const std::uint32_t build_flags) -> void {
	D3D12_RAYTRACING_GEOMETRY_DESC geometry = {};
	geometry.Type = D3D12_RAYTRACING_GEOMETRY_TYPE_TRIANGLES;
	geometry.Flags = D3D12_RAYTRACING_GEOMETRY_FLAG_OPAQUE;
	geometry.Triangles.IndexFormat = triangles.index_format;
	geometry.Triangles.VertexFormat = triangles.vertex_format;
	geometry.Triangles.IndexCount = triangles.prim_count * 3;
	geometry.Triangles.VertexCount = triangles.vertex_count;
	geometry.Triangles.IndexBuffer = triangles.index_address;
	geometry.Triangles.VertexBuffer.StartAddress = triangles.vertex_address;
	geometry.Triangles.VertexBuffer.StrideInBytes = triangles.vertex_stride;

	D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_DESC desc = {};
	desc.DestAccelerationStructureData = dst_address;
	desc.SourceAccelerationStructureData = src_address;
	desc.Inputs.Type = D3D12_RAYTRACING_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL;
	desc.Inputs.DescsLayout = D3D12_ELEMENTS_LAYOUT_ARRAY;
	desc.Inputs.Flags = static_cast<D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BUILD_FLAGS>(build_flags);
	desc.Inputs.NumDescs = 1;
	desc.Inputs.pGeometryDescs = &geometry;
	desc.ScratchAccelerationStructureData = scratch_address;

	com_ptr<ID3D12GraphicsCommandList4> list4;
	list->QueryInterface(IID_PPV_ARGS(list4.put()));
	if (list4) {
		list4->BuildRaytracingAccelerationStructure(&desc, 0, nullptr);
	}
}

auto gse::directx::build_tlas(ID3D12GraphicsCommandList* list, const std::uint64_t dst_address, const std::uint64_t scratch_address, const std::uint64_t instance_address, const std::uint32_t instance_count, const bool allow_update) -> void {
	D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_DESC desc = {};
	desc.DestAccelerationStructureData = dst_address;
	desc.Inputs.Type = D3D12_RAYTRACING_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL;
	desc.Inputs.DescsLayout = D3D12_ELEMENTS_LAYOUT_ARRAY;
	desc.Inputs.Flags = D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BUILD_FLAG_PREFER_FAST_BUILD | (allow_update ? D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BUILD_FLAG_ALLOW_UPDATE : D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BUILD_FLAG_NONE);
	desc.Inputs.NumDescs = instance_count;
	desc.Inputs.InstanceDescs = instance_address;
	desc.ScratchAccelerationStructureData = scratch_address;

	com_ptr<ID3D12GraphicsCommandList4> list4;
	list->QueryInterface(IID_PPV_ARGS(list4.put()));
	if (list4) {
		list4->BuildRaytracingAccelerationStructure(&desc, 0, nullptr);
	}
}

auto gse::directx::create_acceleration_structure_srv(ID3D12Device* device, const std::uint64_t acceleration_structure_address, const D3D12_CPU_DESCRIPTOR_HANDLE handle) -> void {
	D3D12_SHADER_RESOURCE_VIEW_DESC srv = {};
	srv.Format = DXGI_FORMAT_UNKNOWN;
	srv.ViewDimension = D3D12_SRV_DIMENSION_RAYTRACING_ACCELERATION_STRUCTURE;
	srv.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
	srv.RaytracingAccelerationStructure.Location = acceleration_structure_address;
	device->CreateShaderResourceView(nullptr, &srv, handle);
}

auto gse::directx::create_cbv_srv_uav_heap(ID3D12Device* device, const std::uint32_t descriptor_count, const bool shader_visible) -> com_ptr<ID3D12DescriptorHeap> {
	const D3D12_DESCRIPTOR_HEAP_DESC desc = {
		.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV,
		.NumDescriptors = descriptor_count,
		.Flags = shader_visible ? D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE : D3D12_DESCRIPTOR_HEAP_FLAG_NONE,
	};
	com_ptr<ID3D12DescriptorHeap> heap;
	device->CreateDescriptorHeap(&desc, IID_PPV_ARGS(heap.put()));
	return heap;
}

auto gse::directx::create_sampler_heap(ID3D12Device* device, const std::uint32_t descriptor_count, const bool shader_visible) -> com_ptr<ID3D12DescriptorHeap> {
	const D3D12_DESCRIPTOR_HEAP_DESC desc = {
		.Type = D3D12_DESCRIPTOR_HEAP_TYPE_SAMPLER,
		.NumDescriptors = descriptor_count,
		.Flags = shader_visible ? D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE : D3D12_DESCRIPTOR_HEAP_FLAG_NONE,
	};
	com_ptr<ID3D12DescriptorHeap> heap;
	device->CreateDescriptorHeap(&desc, IID_PPV_ARGS(heap.put()));
	return heap;
}

auto gse::directx::create_dsv_heap(ID3D12Device* device, const std::uint32_t descriptor_count) -> com_ptr<ID3D12DescriptorHeap> {
	const D3D12_DESCRIPTOR_HEAP_DESC desc = {
		.Type = D3D12_DESCRIPTOR_HEAP_TYPE_DSV,
		.NumDescriptors = descriptor_count,
	};
	com_ptr<ID3D12DescriptorHeap> heap;
	device->CreateDescriptorHeap(&desc, IID_PPV_ARGS(heap.put()));
	return heap;
}

auto gse::directx::cbv_srv_uav_descriptor_size(ID3D12Device* device) -> std::uint32_t {
	return device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
}

auto gse::directx::sampler_descriptor_size(ID3D12Device* device) -> std::uint32_t {
	return device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_SAMPLER);
}

auto gse::directx::dsv_descriptor_size(ID3D12Device* device) -> std::uint32_t {
	return device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_DSV);
}

auto gse::directx::descriptor_heap_cpu_start(ID3D12DescriptorHeap* heap) -> D3D12_CPU_DESCRIPTOR_HANDLE {
	D3D12_CPU_DESCRIPTOR_HANDLE handle = {};
	heap->GetCPUDescriptorHandleForHeapStart(&handle);
	return handle;
}

auto gse::directx::descriptor_heap_gpu_start(ID3D12DescriptorHeap* heap) -> D3D12_GPU_DESCRIPTOR_HANDLE {
	D3D12_GPU_DESCRIPTOR_HANDLE handle = {};
	heap->GetGPUDescriptorHandleForHeapStart(&handle);
	return handle;
}

auto gse::directx::offset_cpu_handle(const D3D12_CPU_DESCRIPTOR_HANDLE base, const std::uint32_t index, const std::uint32_t increment) -> D3D12_CPU_DESCRIPTOR_HANDLE {
	return {
		.ptr = base.ptr + static_cast<std::size_t>(index) * increment,
	};
}

auto gse::directx::offset_gpu_handle(const D3D12_GPU_DESCRIPTOR_HANDLE base, const std::uint32_t index, const std::uint32_t increment) -> D3D12_GPU_DESCRIPTOR_HANDLE {
	return {
		.ptr = base.ptr + static_cast<std::uint64_t>(index) * increment,
	};
}

auto gse::directx::create_depth_stencil_view(ID3D12Device* device, ID3D12Resource* resource, const DXGI_FORMAT format, const D3D12_CPU_DESCRIPTOR_HANDLE handle) -> void {
	const D3D12_DEPTH_STENCIL_VIEW_DESC desc = {
		.Format = format,
		.ViewDimension = D3D12_DSV_DIMENSION_TEXTURE2D,
	};
	device->CreateDepthStencilView(resource, &desc, handle);
}

auto gse::directx::create_texture_srv(ID3D12Device* device, ID3D12Resource* resource, const DXGI_FORMAT format, const D3D12_CPU_DESCRIPTOR_HANDLE handle) -> void {
	const D3D12_SHADER_RESOURCE_VIEW_DESC desc = {
		.Format = format,
		.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D,
		.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING,
		.Texture2D = {
			.MipLevels = 1,
		},
	};
	device->CreateShaderResourceView(resource, &desc, handle);
}

auto gse::directx::create_texture_uav(ID3D12Device* device, ID3D12Resource* resource, const DXGI_FORMAT format, const D3D12_CPU_DESCRIPTOR_HANDLE handle) -> void {
	const D3D12_UNORDERED_ACCESS_VIEW_DESC desc = {
		.Format = format,
		.ViewDimension = D3D12_UAV_DIMENSION_TEXTURE2D,
	};
	device->CreateUnorderedAccessView(resource, nullptr, &desc, handle);
}

auto gse::directx::create_texture_srv_3d(ID3D12Device* device, ID3D12Resource* resource, const DXGI_FORMAT format, const D3D12_CPU_DESCRIPTOR_HANDLE handle) -> void {
	const D3D12_SHADER_RESOURCE_VIEW_DESC desc = {
		.Format = format,
		.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE3D,
		.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING,
		.Texture3D = {
			.MipLevels = 1,
		},
	};
	device->CreateShaderResourceView(resource, &desc, handle);
}

auto gse::directx::create_texture_uav_3d(ID3D12Device* device, ID3D12Resource* resource, const DXGI_FORMAT format, const std::uint32_t depth, const D3D12_CPU_DESCRIPTOR_HANDLE handle) -> void {
	const D3D12_UNORDERED_ACCESS_VIEW_DESC desc = {
		.Format = format,
		.ViewDimension = D3D12_UAV_DIMENSION_TEXTURE3D,
		.Texture3D = {
			.WSize = depth,
		},
	};
	device->CreateUnorderedAccessView(resource, nullptr, &desc, handle);
}

auto gse::directx::create_sampler_descriptor(ID3D12Device* device, const sampler_params& params, const D3D12_CPU_DESCRIPTOR_HANDLE handle) -> void {
	const auto address = [](const std::uint32_t code) -> D3D12_TEXTURE_ADDRESS_MODE {
		switch (code) {
			case 1: return D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
			case 2: return D3D12_TEXTURE_ADDRESS_MODE_BORDER;
			case 3: return D3D12_TEXTURE_ADDRESS_MODE_MIRROR;
			default: return D3D12_TEXTURE_ADDRESS_MODE_WRAP;
		}
	};
	const auto reduction = params.comparison ? D3D12_FILTER_REDUCTION_TYPE_COMPARISON : D3D12_FILTER_REDUCTION_TYPE_STANDARD;
	const D3D12_FILTER filter = params.anisotropy
		? D3D12_ENCODE_ANISOTROPIC_FILTER(reduction)
		: D3D12_ENCODE_BASIC_FILTER(
			params.min_linear ? D3D12_FILTER_TYPE_LINEAR : D3D12_FILTER_TYPE_POINT,
			params.mag_linear ? D3D12_FILTER_TYPE_LINEAR : D3D12_FILTER_TYPE_POINT,
			params.mip_linear ? D3D12_FILTER_TYPE_LINEAR : D3D12_FILTER_TYPE_POINT,
			reduction);

	D3D12_SAMPLER_DESC desc = {
		.Filter = filter,
		.AddressU = address(params.address_u),
		.AddressV = address(params.address_v),
		.AddressW = address(params.address_w),
		.MipLODBias = 0.0f,
		.MaxAnisotropy = params.max_anisotropy,
		.ComparisonFunc = params.comparison
			? static_cast<D3D12_COMPARISON_FUNC>(D3D12_COMPARISON_FUNC_NEVER + params.comparison_func)
			: D3D12_COMPARISON_FUNC_NONE,
		.MinLOD = params.min_lod,
		.MaxLOD = params.max_lod,
	};
	if (params.border == 0) {
		desc.BorderColor[0] = desc.BorderColor[1] = desc.BorderColor[2] = desc.BorderColor[3] = 1.0f;
	} else if (params.border == 1) {
		desc.BorderColor[3] = 1.0f;
	}
	device->CreateSampler(&desc, handle);
}

auto gse::directx::create_bindless_root_signature(ID3D12Device* device, const std::uint32_t push_constants, const std::uint32_t binding_constants, const bool bindings_in_cbv) -> com_ptr<ID3D12RootSignature> {
	const D3D12_ROOT_PARAMETER binding_param = bindings_in_cbv
		? D3D12_ROOT_PARAMETER{
			.ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV,
			.Descriptor = {
				.ShaderRegister = bindless_binding_register,
				.RegisterSpace = 0,
			},
			.ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL,
		}
		: D3D12_ROOT_PARAMETER{
			.ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS,
			.Constants = {
				.ShaderRegister = bindless_binding_register,
				.RegisterSpace = 0,
				.Num32BitValues = binding_constants,
			},
			.ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL,
		};
	const D3D12_ROOT_PARAMETER params[2] = {
		binding_param,
		{
			.ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS,
			.Constants = {
				.ShaderRegister = bindless_push_register,
				.RegisterSpace = 0,
				.Num32BitValues = push_constants,
			},
			.ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL,
		},
	};
	const D3D12_ROOT_SIGNATURE_DESC desc = {
		.NumParameters = 2,
		.pParameters = params,
		.Flags = D3D12_ROOT_SIGNATURE_FLAG_CBV_SRV_UAV_HEAP_DIRECTLY_INDEXED | D3D12_ROOT_SIGNATURE_FLAG_SAMPLER_HEAP_DIRECTLY_INDEXED,
	};
	com_ptr<ID3DBlob> blob;
	com_ptr<ID3DBlob> error;
	D3D12SerializeRootSignature(&desc, D3D_ROOT_SIGNATURE_VERSION_1, blob.put(), error.put());
	com_ptr<ID3D12RootSignature> root_signature;
	if (blob) {
		device->CreateRootSignature(0, blob->GetBufferPointer(), blob->GetBufferSize(), IID_PPV_ARGS(root_signature.put()));
	}
	return root_signature;
}

auto gse::directx::gpu_upload_heap_supported(ID3D12Device* device) -> bool {
	D3D12_FEATURE_DATA_D3D12_OPTIONS16 options = {};
	if (FAILED(device->CheckFeatureSupport(D3D12_FEATURE_D3D12_OPTIONS16, &options, sizeof(options)))) {
		return false;
	}
	return options.GPUUploadHeapSupported;
}

auto gse::directx::mesh_shader_tier(ID3D12Device* device) -> std::uint32_t {
	D3D12_FEATURE_DATA_D3D12_OPTIONS7 options = {};
	if (FAILED(device->CheckFeatureSupport(D3D12_FEATURE_D3D12_OPTIONS7, &options, sizeof(options)))) {
		return 0;
	}
	return static_cast<std::uint32_t>(options.MeshShaderTier);
}

auto gse::directx::adapter_vendor_id(IDXGIFactory4* factory, ID3D12Device* device) -> std::uint32_t {
	if (!factory || !device) {
		return 0;
	}
	LUID luid = {};
	device->GetAdapterLuid(&luid);
	for (UINT i = 0;; ++i) {
		com_ptr<IDXGIAdapter1> adapter;
		if (factory->EnumAdapters1(i, adapter.put()) == DXGI_ERROR_NOT_FOUND) {
			break;
		}
		DXGI_ADAPTER_DESC1 desc = {};
		adapter->GetDesc1(&desc);
		if (desc.AdapterLuid.LowPart == luid.LowPart && desc.AdapterLuid.HighPart == luid.HighPart) {
			return desc.VendorId;
		}
	}
	return 0;
}

auto gse::directx::query_video_support(ID3D12Device* device) -> video_support {
	video_support out;
	if (!device) {
		return out;
	}

	com_ptr<ID3D12VideoDevice> video;
	if (FAILED(device->QueryInterface(IID_PPV_ARGS(video.put())))) {
		return out;
	}
	out.video_device = true;

	const auto decode_supported_at = [&video](const GUID& profile, const UINT width, const UINT height, std::uint32_t& out_tier) {
		D3D12_FEATURE_DATA_VIDEO_DECODE_SUPPORT support = {
			.NodeIndex = 0,
			.Configuration = {
				.DecodeProfile = profile,
				.BitstreamEncryption = D3D12_BITSTREAM_ENCRYPTION_TYPE_NONE,
				.InterlaceType = D3D12_VIDEO_FRAME_CODED_INTERLACE_TYPE_NONE,
			},
			.Width = width,
			.Height = height,
			.DecodeFormat = DXGI_FORMAT_NV12,
			.FrameRate = { .Numerator = 60, .Denominator = 1 },
			.BitRate = 0,
		};
		if (FAILED(video->CheckFeatureSupport(D3D12_FEATURE_VIDEO_DECODE_SUPPORT, &support, sizeof(support)))) {
			return false;
		}
		if ((support.SupportFlags & D3D12_VIDEO_DECODE_SUPPORT_FLAG_SUPPORTED) == 0) {
			return false;
		}
		out_tier = static_cast<std::uint32_t>(support.DecodeTier);
		return true;
	};

	const auto encode_rate_control_supported = [&video](const D3D12_VIDEO_ENCODER_CODEC codec, const D3D12_VIDEO_ENCODER_RATE_CONTROL_MODE mode) {
		D3D12_FEATURE_DATA_VIDEO_ENCODER_RATE_CONTROL_MODE support = {
			.NodeIndex = 0,
			.Codec = codec,
			.RateControlMode = mode,
			.IsSupported = FALSE,
		};
		if (FAILED(video->CheckFeatureSupport(D3D12_FEATURE_VIDEO_ENCODER_RATE_CONTROL_MODE, &support, sizeof(support)))) {
			return false;
		}
		return support.IsSupported != FALSE;
	};

	struct candidate_extent {
		UINT width;
		UINT height;
	};

	const auto fill = [&](const GUID& decode_profile, const D3D12_VIDEO_ENCODER_CODEC codec, video_codec_support& slot) {
		const candidate_extent candidates[] = { { 1920, 1080 }, { 3840, 2160 } };
		for (const candidate_extent& candidate : candidates) {
			std::uint32_t tier = 0;
			if (!decode_supported_at(decode_profile, candidate.width, candidate.height, tier)) {
				continue;
			}
			slot.decode = true;
			slot.max_decode_width = candidate.width;
			slot.max_decode_height = candidate.height;
			slot.decode_tier = tier;
		}

		D3D12_FEATURE_DATA_VIDEO_ENCODER_CODEC codec_support = {
			.NodeIndex = 0,
			.Codec = codec,
			.IsSupported = FALSE,
		};
		if (FAILED(video->CheckFeatureSupport(D3D12_FEATURE_VIDEO_ENCODER_CODEC, &codec_support, sizeof(codec_support))) || codec_support.IsSupported == FALSE) {
			return;
		}
		slot.encode = true;

		D3D12_FEATURE_DATA_VIDEO_ENCODER_OUTPUT_RESOLUTION resolution = {
			.NodeIndex = 0,
			.Codec = codec,
			.ResolutionRatiosCount = 0,
			.IsSupported = FALSE,
			.pResolutionRatios = nullptr,
		};
		if (SUCCEEDED(video->CheckFeatureSupport(D3D12_FEATURE_VIDEO_ENCODER_OUTPUT_RESOLUTION, &resolution, sizeof(resolution))) && resolution.IsSupported != FALSE) {
			slot.max_encode_width = resolution.MaxResolutionSupported.Width;
			slot.max_encode_height = resolution.MaxResolutionSupported.Height;
		}

		slot.encode_cqp = encode_rate_control_supported(codec, D3D12_VIDEO_ENCODER_RATE_CONTROL_MODE_CQP);
		slot.encode_cbr = encode_rate_control_supported(codec, D3D12_VIDEO_ENCODER_RATE_CONTROL_MODE_CBR);
		slot.encode_vbr = encode_rate_control_supported(codec, D3D12_VIDEO_ENCODER_RATE_CONTROL_MODE_VBR);
	};

	constexpr GUID decode_profile_av1_profile0 = { 0xb8be4ccb, 0xcf53, 0x46ba, { 0x8d, 0x59, 0xd6, 0xb8, 0xa6, 0xda, 0x5d, 0x2a } };
	constexpr GUID decode_profile_hevc_main = { 0x5b11d51b, 0x2f4c, 0x4452, { 0xbc, 0xc3, 0x09, 0xf2, 0xa1, 0x16, 0x0c, 0xc0 } };

	fill(decode_profile_av1_profile0, D3D12_VIDEO_ENCODER_CODEC_AV1, out.av1);
	fill(decode_profile_hevc_main, D3D12_VIDEO_ENCODER_CODEC_HEVC, out.h265);

	return out;
}

auto gse::directx::video_codec_of(const video_encode_session& session) -> D3D12_VIDEO_ENCODER_CODEC {
	return session.request.codec == video_encode_codec::av1 ? D3D12_VIDEO_ENCODER_CODEC_AV1 : D3D12_VIDEO_ENCODER_CODEC_HEVC;
}

auto gse::directx::video_profile_of(video_encode_session& session) -> D3D12_VIDEO_ENCODER_PROFILE_DESC {
	D3D12_VIDEO_ENCODER_PROFILE_DESC desc = {};
	if (session.request.codec == video_encode_codec::av1) {
		desc.DataSize = sizeof(session.av1_profile);
		desc.pAV1Profile = &session.av1_profile;
	}
	else {
		desc.DataSize = sizeof(session.hevc_profile);
		desc.pHEVCProfile = &session.hevc_profile;
	}
	return desc;
}

auto gse::directx::video_level_of(video_encode_session& session) -> D3D12_VIDEO_ENCODER_LEVEL_SETTING {
	D3D12_VIDEO_ENCODER_LEVEL_SETTING desc = {};
	if (session.request.codec == video_encode_codec::av1) {
		desc.DataSize = sizeof(session.av1_level);
		desc.pAV1LevelSetting = &session.av1_level;
	}
	else {
		desc.DataSize = sizeof(session.hevc_level);
		desc.pHEVCLevelSetting = &session.hevc_level;
	}
	return desc;
}

auto gse::directx::video_configuration_of(video_encode_session& session) -> D3D12_VIDEO_ENCODER_CODEC_CONFIGURATION {
	D3D12_VIDEO_ENCODER_CODEC_CONFIGURATION desc = {};
	if (session.request.codec == video_encode_codec::av1) {
		desc.DataSize = sizeof(session.av1_config);
		desc.pAV1Config = &session.av1_config;
	}
	else {
		desc.DataSize = sizeof(session.hevc_config);
		desc.pHEVCConfig = &session.hevc_config;
	}
	return desc;
}

auto gse::directx::video_gop_of(video_encode_session& session) -> D3D12_VIDEO_ENCODER_SEQUENCE_GOP_STRUCTURE {
	D3D12_VIDEO_ENCODER_SEQUENCE_GOP_STRUCTURE desc = {};
	if (session.request.codec == video_encode_codec::av1) {
		desc.DataSize = sizeof(session.av1_gop);
		desc.pAV1SequenceStructure = &session.av1_gop;
	}
	else {
		desc.DataSize = sizeof(session.hevc_gop);
		desc.pHEVCGroupOfPictures = &session.hevc_gop;
	}
	return desc;
}

auto gse::directx::video_rate_of(video_encode_session& session) -> D3D12_VIDEO_ENCODER_RATE_CONTROL {
	D3D12_VIDEO_ENCODER_RATE_CONTROL rate = {
		.Mode = D3D12_VIDEO_ENCODER_RATE_CONTROL_MODE_CQP,
		.Flags = D3D12_VIDEO_ENCODER_RATE_CONTROL_FLAG_NONE,
		.ConfigParams = {},
		.TargetFrameRate = {
			.Numerator = session.request.rate.frame_rate_numerator,
			.Denominator = session.request.rate.frame_rate_denominator,
		},
	};
	switch (session.request.rate.mode) {
		case video_rate_mode::cqp:
			rate.ConfigParams.DataSize = sizeof(session.cqp);
			rate.ConfigParams.pConfiguration_CQP = &session.cqp;
			break;
		case video_rate_mode::cbr:
			rate.Mode = D3D12_VIDEO_ENCODER_RATE_CONTROL_MODE_CBR;
			rate.ConfigParams.DataSize = sizeof(session.cbr);
			rate.ConfigParams.pConfiguration_CBR = &session.cbr;
			break;
		case video_rate_mode::vbr:
			rate.Mode = D3D12_VIDEO_ENCODER_RATE_CONTROL_MODE_VBR;
			rate.ConfigParams.DataSize = sizeof(session.vbr);
			rate.ConfigParams.pConfiguration_VBR = &session.vbr;
			break;
	}
	return rate;
}

auto gse::directx::video_subregions_of(video_encode_session& session) -> D3D12_VIDEO_ENCODER_PICTURE_CONTROL_SUBREGIONS_LAYOUT_DATA {
	D3D12_VIDEO_ENCODER_PICTURE_CONTROL_SUBREGIONS_LAYOUT_DATA desc = {};
	if (session.subregion_mode != D3D12_VIDEO_ENCODER_FRAME_SUBREGION_LAYOUT_MODE_FULL_FRAME) {
		desc.DataSize = sizeof(session.av1_tiles);
		desc.pTilesPartition_AV1 = &session.av1_tiles;
	}
	return desc;
}

auto gse::directx::video_resolution_of(const video_encode_session& session) -> D3D12_VIDEO_ENCODER_PICTURE_RESOLUTION_DESC {
	return {
		.Width = session.request.width,
		.Height = session.request.height,
	};
}

auto gse::directx::fill_video_rate(video_encode_session& session) -> void {
	const auto& rate = session.request.rate;
	session.cqp = {
		.ConstantQP_FullIntracodedFrame = rate.intra_quantizer,
		.ConstantQP_InterPredictedFrame_PrevRefOnly = rate.inter_quantizer,
		.ConstantQP_InterPredictedFrame_BiDirectionalRef = rate.inter_quantizer,
	};
	session.cbr = {
		.TargetBitRate = rate.average_bits_per_second,
	};
	session.vbr = {
		.TargetAvgBitRate = rate.average_bits_per_second,
		.PeakBitRate = rate.peak_bits_per_second,
	};
}

auto gse::directx::negotiate_hevc(video_encode_session& session) -> const char* {
	D3D12_VIDEO_ENCODER_CODEC_CONFIGURATION_SUPPORT_HEVC caps = {};
	D3D12_FEATURE_DATA_VIDEO_ENCODER_CODEC_CONFIGURATION_SUPPORT query = {
		.NodeIndex = 0,
		.Codec = D3D12_VIDEO_ENCODER_CODEC_HEVC,
		.Profile = video_profile_of(session),
	};
	query.CodecSupportLimits.DataSize = sizeof(caps);
	query.CodecSupportLimits.pHEVCSupport = &caps;
	if (const auto hr = session.video_device->CheckFeatureSupport(D3D12_FEATURE_VIDEO_ENCODER_CODEC_CONFIGURATION_SUPPORT, &query, sizeof(query)); FAILED(hr) || !query.IsSupported) {
		return "HEVC Main codec configuration is unsupported";
	}

	const auto range_extension_required =
		D3D12_VIDEO_ENCODER_CODEC_CONFIGURATION_SUPPORT_HEVC_FLAG_TRANSFORM_SKIP_ROTATION_ENABLED_REQUIRED |
		D3D12_VIDEO_ENCODER_CODEC_CONFIGURATION_SUPPORT_HEVC_FLAG_TRANSFORM_SKIP_CONTEXT_ENABLED_REQUIRED |
		D3D12_VIDEO_ENCODER_CODEC_CONFIGURATION_SUPPORT_HEVC_FLAG_IMPLICIT_RDPCM_ENABLED_REQUIRED |
		D3D12_VIDEO_ENCODER_CODEC_CONFIGURATION_SUPPORT_HEVC_FLAG_EXPLICIT_RDPCM_ENABLED_REQUIRED |
		D3D12_VIDEO_ENCODER_CODEC_CONFIGURATION_SUPPORT_HEVC_FLAG_EXTENDED_PRECISION_PROCESSING_REQUIRED |
		D3D12_VIDEO_ENCODER_CODEC_CONFIGURATION_SUPPORT_HEVC_FLAG_INTRA_SMOOTHING_DISABLED_REQUIRED |
		D3D12_VIDEO_ENCODER_CODEC_CONFIGURATION_SUPPORT_HEVC_FLAG_HIGH_PRECISION_OFFSETS_ENABLED_REQUIRED |
		D3D12_VIDEO_ENCODER_CODEC_CONFIGURATION_SUPPORT_HEVC_FLAG_PERSISTENT_RICE_ADAPTATION_ENABLED_REQUIRED |
		D3D12_VIDEO_ENCODER_CODEC_CONFIGURATION_SUPPORT_HEVC_FLAG_CABAC_BYPASS_ALIGNMENT_ENABLED_REQUIRED |
		D3D12_VIDEO_ENCODER_CODEC_CONFIGURATION_SUPPORT_HEVC_FLAG_CROSS_COMPONENT_PREDICTION_ENABLED_FLAG_REQUIRED |
		D3D12_VIDEO_ENCODER_CODEC_CONFIGURATION_SUPPORT_HEVC_FLAG_CHROMA_QP_OFFSET_LIST_ENABLED_FLAG_REQUIRED;
	if ((caps.SupportFlags & range_extension_required) != 0) {
		return "driver requires HEVC range-extension tools";
	}

	auto flags = D3D12_VIDEO_ENCODER_CODEC_CONFIGURATION_HEVC_FLAG_NONE;
	if ((caps.SupportFlags & D3D12_VIDEO_ENCODER_CODEC_CONFIGURATION_SUPPORT_HEVC_FLAG_ASYMETRIC_MOTION_PARTITION_REQUIRED) != 0) {
		flags |= D3D12_VIDEO_ENCODER_CODEC_CONFIGURATION_HEVC_FLAG_USE_ASYMETRIC_MOTION_PARTITION;
	}
	if ((caps.SupportFlags & D3D12_VIDEO_ENCODER_CODEC_CONFIGURATION_SUPPORT_HEVC_FLAG_SAO_FILTER_SUPPORT) != 0) {
		flags |= D3D12_VIDEO_ENCODER_CODEC_CONFIGURATION_HEVC_FLAG_ENABLE_SAO_FILTER;
	}

	session.hevc_config = {
		.ConfigurationFlags = flags,
		.MinLumaCodingUnitSize = caps.MinLumaCodingUnitSize,
		.MaxLumaCodingUnitSize = caps.MaxLumaCodingUnitSize,
		.MinLumaTransformUnitSize = caps.MinLumaTransformUnitSize,
		.MaxLumaTransformUnitSize = caps.MaxLumaTransformUnitSize,
		.max_transform_hierarchy_depth_inter = caps.max_transform_hierarchy_depth_inter,
		.max_transform_hierarchy_depth_intra = caps.max_transform_hierarchy_depth_intra,
	};

	constexpr std::uint32_t log2_max_pic_order_cnt_lsb = 8;
	session.hevc_gop = {
		.GOPLength = session.request.gop_length,
		.PPicturePeriod = 1,
		.log2_max_pic_order_cnt_lsb_minus4 = static_cast<UCHAR>(log2_max_pic_order_cnt_lsb - 4),
	};

	D3D12_VIDEO_ENCODER_CODEC_PICTURE_CONTROL_SUPPORT_HEVC picture = {};
	D3D12_FEATURE_DATA_VIDEO_ENCODER_CODEC_PICTURE_CONTROL_SUPPORT picture_query = {
		.NodeIndex = 0,
		.Codec = D3D12_VIDEO_ENCODER_CODEC_HEVC,
		.Profile = video_profile_of(session),
	};
	picture_query.PictureSupport.DataSize = sizeof(picture);
	picture_query.PictureSupport.pHEVCSupport = &picture;
	if (const auto hr = session.video_device->CheckFeatureSupport(D3D12_FEATURE_VIDEO_ENCODER_CODEC_PICTURE_CONTROL_SUPPORT, &picture_query, sizeof(picture_query)); FAILED(hr) || !picture_query.IsSupported || picture.MaxL0ReferencesForP == 0 || picture.MaxDPBCapacity == 0) {
		return "HEVC P frames with one reference are unsupported";
	}

	session.hevc = {
		.log2_min_coding_block = 3 + static_cast<std::uint32_t>(caps.MinLumaCodingUnitSize),
		.log2_max_coding_block = 3 + static_cast<std::uint32_t>(caps.MaxLumaCodingUnitSize),
		.log2_min_transform_block = 2 + static_cast<std::uint32_t>(caps.MinLumaTransformUnitSize),
		.log2_max_transform_block = 2 + static_cast<std::uint32_t>(caps.MaxLumaTransformUnitSize),
		.transform_depth_inter = caps.max_transform_hierarchy_depth_inter,
		.transform_depth_intra = caps.max_transform_hierarchy_depth_intra,
		.asymmetric_motion_partitions = (flags & D3D12_VIDEO_ENCODER_CODEC_CONFIGURATION_HEVC_FLAG_USE_ASYMETRIC_MOTION_PARTITION) != 0,
		.sample_adaptive_offset = (flags & D3D12_VIDEO_ENCODER_CODEC_CONFIGURATION_HEVC_FLAG_ENABLE_SAO_FILTER) != 0,
		.log2_max_pic_order_cnt_lsb = log2_max_pic_order_cnt_lsb,
	};
	return nullptr;
}

auto gse::directx::negotiate_av1(video_encode_session& session) -> const char* {
	D3D12_VIDEO_ENCODER_AV1_CODEC_CONFIGURATION_SUPPORT caps = {};
	D3D12_FEATURE_DATA_VIDEO_ENCODER_CODEC_CONFIGURATION_SUPPORT query = {
		.NodeIndex = 0,
		.Codec = D3D12_VIDEO_ENCODER_CODEC_AV1,
		.Profile = video_profile_of(session),
	};
	query.CodecSupportLimits.DataSize = sizeof(caps);
	query.CodecSupportLimits.pAV1Support = &caps;
	if (const auto hr = session.video_device->CheckFeatureSupport(D3D12_FEATURE_VIDEO_ENCODER_CODEC_CONFIGURATION_SUPPORT, &query, sizeof(query)); FAILED(hr) || !query.IsSupported) {
		return "AV1 Main codec configuration is unsupported";
	}

	const auto wanted = D3D12_VIDEO_ENCODER_AV1_FEATURE_FLAG_ORDER_HINT_TOOLS | D3D12_VIDEO_ENCODER_AV1_FEATURE_FLAG_CDEF_FILTERING | D3D12_VIDEO_ENCODER_AV1_FEATURE_FLAG_INTRA_EDGE_FILTER;
	const auto features = caps.RequiredFeatureFlags | (caps.SupportedFeatureFlags & wanted);
	constexpr std::uint32_t order_hint_bits = 8;
	session.av1_config = {
		.FeatureFlags = features,
		.OrderHintBitsMinus1 = order_hint_bits - 1,
	};
	session.av1_gop = {
		.IntraDistance = session.request.gop_length,
		.InterFramePeriod = 1,
	};

	const auto pick_tx_mode = [](const D3D12_VIDEO_ENCODER_AV1_TX_MODE_FLAGS supported) {
		return (supported & D3D12_VIDEO_ENCODER_AV1_TX_MODE_FLAG_SELECT) != 0 ? D3D12_VIDEO_ENCODER_AV1_TX_MODE_SELECT : D3D12_VIDEO_ENCODER_AV1_TX_MODE_LARGEST;
	};
	const auto lossy_tx_modes = D3D12_VIDEO_ENCODER_AV1_TX_MODE_FLAG_SELECT | D3D12_VIDEO_ENCODER_AV1_TX_MODE_FLAG_LARGEST;
	const auto key_supported = caps.SupportedTxModes[D3D12_VIDEO_ENCODER_AV1_FRAME_TYPE_KEY_FRAME];
	const auto inter_supported = caps.SupportedTxModes[D3D12_VIDEO_ENCODER_AV1_FRAME_TYPE_INTER_FRAME];
	if ((key_supported & lossy_tx_modes) == 0 || (inter_supported & lossy_tx_modes) == 0) {
		return "AV1 encoder supports only 4x4 transforms, which a lossy stream cannot signal";
	}
	const auto key_tx = pick_tx_mode(key_supported);
	const auto inter_tx = pick_tx_mode(inter_supported);
	session.av1_tx_key = key_tx;
	session.av1_tx_inter = inter_tx;

	std::uint32_t interpolation_filter = D3D12_VIDEO_ENCODER_AV1_INTERPOLATION_FILTERS_EIGHTTAP;
	while (interpolation_filter <= D3D12_VIDEO_ENCODER_AV1_INTERPOLATION_FILTERS_SWITCHABLE && (static_cast<std::uint32_t>(caps.SupportedInterpolationFilters) & (1u << interpolation_filter)) == 0) {
		++interpolation_filter;
	}
	if (interpolation_filter > D3D12_VIDEO_ENCODER_AV1_INTERPOLATION_FILTERS_SWITCHABLE) {
		return "AV1 encoder reports no interpolation filter";
	}

	D3D12_VIDEO_ENCODER_CODEC_AV1_PICTURE_CONTROL_SUPPORT picture = {};
	D3D12_FEATURE_DATA_VIDEO_ENCODER_CODEC_PICTURE_CONTROL_SUPPORT picture_query = {
		.NodeIndex = 0,
		.Codec = D3D12_VIDEO_ENCODER_CODEC_AV1,
		.Profile = video_profile_of(session),
	};
	picture_query.PictureSupport.DataSize = sizeof(picture);
	picture_query.PictureSupport.pAV1Support = &picture;
	const auto needed_frame_types = D3D12_VIDEO_ENCODER_AV1_FRAME_TYPE_FLAG_KEY_FRAME | D3D12_VIDEO_ENCODER_AV1_FRAME_TYPE_FLAG_INTER_FRAME;
	if (const auto hr = session.video_device->CheckFeatureSupport(D3D12_FEATURE_VIDEO_ENCODER_CODEC_PICTURE_CONTROL_SUPPORT, &picture_query, sizeof(picture_query)); FAILED(hr) || !picture_query.IsSupported || picture.MaxUniqueReferencesPerFrame == 0 || (picture.SupportedFrameTypes & needed_frame_types) != needed_frame_types) {
		return "AV1 key plus single-reference inter frames are unsupported";
	}

	const auto has = [features](const D3D12_VIDEO_ENCODER_AV1_FEATURE_FLAGS flag) {
		return (features & flag) != 0;
	};
	session.av1 = {
		.use_128x128_superblock = has(D3D12_VIDEO_ENCODER_AV1_FEATURE_FLAG_128x128_SUPERBLOCK),
		.enable_filter_intra = has(D3D12_VIDEO_ENCODER_AV1_FEATURE_FLAG_FILTER_INTRA),
		.enable_intra_edge_filter = has(D3D12_VIDEO_ENCODER_AV1_FEATURE_FLAG_INTRA_EDGE_FILTER),
		.enable_interintra_compound = has(D3D12_VIDEO_ENCODER_AV1_FEATURE_FLAG_INTERINTRA_COMPOUND),
		.enable_masked_compound = has(D3D12_VIDEO_ENCODER_AV1_FEATURE_FLAG_MASKED_COMPOUND),
		.enable_warped_motion = has(D3D12_VIDEO_ENCODER_AV1_FEATURE_FLAG_WARPED_MOTION),
		.enable_dual_filter = has(D3D12_VIDEO_ENCODER_AV1_FEATURE_FLAG_DUAL_FILTER),
		.enable_order_hint = has(D3D12_VIDEO_ENCODER_AV1_FEATURE_FLAG_ORDER_HINT_TOOLS),
		.enable_jnt_comp = has(D3D12_VIDEO_ENCODER_AV1_FEATURE_FLAG_JNT_COMP),
		.enable_ref_frame_mvs = has(D3D12_VIDEO_ENCODER_AV1_FEATURE_FLAG_FRAME_REFERENCE_MOTION_VECTORS),
		.screen_content_tools = has(D3D12_VIDEO_ENCODER_AV1_FEATURE_FLAG_PALETTE_ENCODING) || has(D3D12_VIDEO_ENCODER_AV1_FEATURE_FLAG_INTRA_BLOCK_COPY),
		.enable_superres = has(D3D12_VIDEO_ENCODER_AV1_FEATURE_FLAG_SUPER_RESOLUTION),
		.enable_cdef = has(D3D12_VIDEO_ENCODER_AV1_FEATURE_FLAG_CDEF_FILTERING),
		.enable_restoration = has(D3D12_VIDEO_ENCODER_AV1_FEATURE_FLAG_LOOP_RESTORATION_FILTER),
		.order_hint_bits = order_hint_bits,
		.interpolation_filter = interpolation_filter,
		.tx_mode_select_key = key_tx == D3D12_VIDEO_ENCODER_AV1_TX_MODE_SELECT,
		.tx_mode_select_inter = inter_tx == D3D12_VIDEO_ENCODER_AV1_TX_MODE_SELECT,
	};
	return nullptr;
}

auto gse::directx::uniform_tiles_for(const video_encode_session& session) -> D3D12_VIDEO_ENCODER_AV1_PICTURE_CONTROL_SUBREGIONS_LAYOUT_DATA_TILES {
	const auto tile_log2 = [](const std::uint32_t block, const std::uint32_t target) {
		std::uint32_t k = 0;
		while ((block << k) < target) {
			++k;
		}
		return k;
	};

	const std::uint32_t superblock_log2 = session.av1.use_128x128_superblock ? 7 : 6;
	const std::uint32_t superblock = 1u << superblock_log2;
	const auto columns_sb = (session.request.width + superblock - 1) >> superblock_log2;
	const auto rows_sb = (session.request.height + superblock - 1) >> superblock_log2;
	constexpr std::uint32_t max_tile_width = 4096;
	constexpr std::uint32_t max_tile_area = 4096 * 2304;
	const auto max_tile_width_sb = max_tile_width >> superblock_log2;
	const auto max_tile_area_sb = max_tile_area >> (2 * superblock_log2);
	const auto columns_log2 = tile_log2(max_tile_width_sb, columns_sb);
	const auto area_log2 = tile_log2(max_tile_area_sb, rows_sb * columns_sb);
	const auto min_tiles_log2 = columns_log2 > area_log2 ? columns_log2 : area_log2;
	const auto rows_log2 = min_tiles_log2 > columns_log2 ? min_tiles_log2 - columns_log2 : 0;

	D3D12_VIDEO_ENCODER_AV1_PICTURE_CONTROL_SUBREGIONS_LAYOUT_DATA_TILES tiles = {};
	const auto split = [](const std::uint32_t total, const std::uint32_t count_log2, UINT64* sizes) -> UINT64 {
		const auto size = (total + (1u << count_log2) - 1) >> count_log2;
		UINT64 count = 0;
		for (std::uint32_t start = 0; start < total; start += size) {
			sizes[count++] = size < total - start ? size : total - start;
		}
		return count;
	};
	tiles.ColCount = split(columns_sb, columns_log2, tiles.ColWidths);
	tiles.RowCount = split(rows_sb, rows_log2, tiles.RowHeights);
	return tiles;
}

auto gse::directx::query_video_encoder_support(video_encode_session& session) -> const char* {
	const auto resolution = video_resolution_of(session);
	D3D12_VIDEO_ENCODER_PROFILE_HEVC suggested_hevc_profile = {};
	D3D12_VIDEO_ENCODER_AV1_PROFILE suggested_av1_profile = {};
	D3D12_VIDEO_ENCODER_LEVEL_TIER_CONSTRAINTS_HEVC suggested_hevc_level = {};
	D3D12_VIDEO_ENCODER_AV1_LEVEL_TIER_CONSTRAINTS suggested_av1_level = {};
	D3D12_FEATURE_DATA_VIDEO_ENCODER_RESOLUTION_SUPPORT_LIMITS limits = {};

	D3D12_FEATURE_DATA_VIDEO_ENCODER_SUPPORT1 support = {
		.NodeIndex = 0,
		.Codec = video_codec_of(session),
		.InputFormat = DXGI_FORMAT_NV12,
		.CodecConfiguration = video_configuration_of(session),
		.CodecGopSequence = video_gop_of(session),
		.RateControl = video_rate_of(session),
		.IntraRefresh = D3D12_VIDEO_ENCODER_INTRA_REFRESH_MODE_NONE,
		.SubregionFrameEncoding = session.subregion_mode,
		.ResolutionsListCount = 1,
		.pResolutionList = &resolution,
		.pResolutionDependentSupport = &limits,
		.SubregionFrameEncodingData = video_subregions_of(session),
	};
	if (session.request.codec == video_encode_codec::av1) {
		support.SuggestedProfile.DataSize = sizeof(suggested_av1_profile);
		support.SuggestedProfile.pAV1Profile = &suggested_av1_profile;
		support.SuggestedLevel.DataSize = sizeof(suggested_av1_level);
		support.SuggestedLevel.pAV1LevelSetting = &suggested_av1_level;
	}
	else {
		support.SuggestedProfile.DataSize = sizeof(suggested_hevc_profile);
		support.SuggestedProfile.pHEVCProfile = &suggested_hevc_profile;
		support.SuggestedLevel.DataSize = sizeof(suggested_hevc_level);
		support.SuggestedLevel.pHEVCLevelSetting = &suggested_hevc_level;
	}

	if (const auto hr = session.video_device->CheckFeatureSupport(D3D12_FEATURE_VIDEO_ENCODER_SUPPORT1, &support, sizeof(support)); FAILED(hr)) {
		return "D3D12_FEATURE_VIDEO_ENCODER_SUPPORT1 failed";
	}
	if ((support.SupportFlags & D3D12_VIDEO_ENCODER_SUPPORT_FLAG_GENERAL_SUPPORT_OK) == 0) {
		return "encoder configuration rejected by D3D12_FEATURE_VIDEO_ENCODER_SUPPORT1";
	}

	session.hevc_level = suggested_hevc_level;
	session.av1_level = suggested_av1_level;
	session.rate_reconfiguration = (support.SupportFlags & D3D12_VIDEO_ENCODER_SUPPORT_FLAG_RATE_CONTROL_RECONFIGURATION_AVAILABLE) != 0;
	session.reconstructed_array = (support.SupportFlags & D3D12_VIDEO_ENCODER_SUPPORT_FLAG_RECONSTRUCTED_FRAMES_REQUIRE_TEXTURE_ARRAYS) != 0;
	session.max_subregions = limits.MaxSubregionsNumber == 0 ? 1 : limits.MaxSubregionsNumber;
	session.subregion_block_pixels = limits.SubregionBlockPixelsSize == 0 ? 1 : limits.SubregionBlockPixelsSize;
	return nullptr;
}

auto gse::directx::create_nv12_texture(ID3D12Device* device, const std::uint32_t width, const std::uint32_t height, const std::uint32_t array_size, const D3D12_RESOURCE_FLAGS flags) -> com_ptr<ID3D12Resource> {
	const D3D12_HEAP_PROPERTIES heap = {
		.Type = D3D12_HEAP_TYPE_DEFAULT,
	};
	const D3D12_RESOURCE_DESC1 desc = {
		.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D,
		.Width = width,
		.Height = height,
		.DepthOrArraySize = static_cast<std::uint16_t>(array_size),
		.MipLevels = 1,
		.Format = DXGI_FORMAT_NV12,
		.SampleDesc = {
			.Count = 1,
		},
		.Flags = flags,
	};

	com_ptr<ID3D12Device10> device10;
	device->QueryInterface(IID_PPV_ARGS(device10.put()));
	com_ptr<ID3D12Resource> resource;
	if (device10) {
		device10->CreateCommittedResource3(&heap, D3D12_HEAP_FLAG_NONE, &desc, D3D12_BARRIER_LAYOUT_COMMON, nullptr, nullptr, 0, nullptr, IID_PPV_ARGS(resource.put()));
	}
	return resource;
}

auto gse::directx::create_host_visible_buffer(ID3D12Device* device, const std::uint64_t size) -> com_ptr<ID3D12Resource> {
	const D3D12_HEAP_PROPERTIES heap = {
		.Type = D3D12_HEAP_TYPE_CUSTOM,
		.CPUPageProperty = D3D12_CPU_PAGE_PROPERTY_WRITE_BACK,
		.MemoryPoolPreference = D3D12_MEMORY_POOL_L0,
	};
	return create_buffer_resource(device, heap, size, D3D12_RESOURCE_FLAG_NONE);
}

auto gse::directx::video_texture_barrier(ID3D12Resource* resource, const std::uint32_t array_slice, const bool whole_resource, const D3D12_BARRIER_SYNC sync_before, const D3D12_BARRIER_ACCESS access_before, const D3D12_BARRIER_LAYOUT layout_before, const D3D12_BARRIER_SYNC sync_after, const D3D12_BARRIER_ACCESS access_after, const D3D12_BARRIER_LAYOUT layout_after) -> D3D12_TEXTURE_BARRIER {
	D3D12_TEXTURE_BARRIER barrier = {
		.SyncBefore = sync_before,
		.SyncAfter = sync_after,
		.AccessBefore = access_before,
		.AccessAfter = access_after,
		.LayoutBefore = layout_before,
		.LayoutAfter = layout_after,
		.pResource = resource,
		.Subresources = {
			.IndexOrFirstMipLevel = 0xffffffff,
		},
		.Flags = D3D12_TEXTURE_BARRIER_FLAG_NONE,
	};
	if (!whole_resource) {
		barrier.Subresources = {
			.IndexOrFirstMipLevel = 0,
			.NumMipLevels = 1,
			.FirstArraySlice = array_slice,
			.NumArraySlices = 1,
			.FirstPlane = 0,
			.NumPlanes = 2,
		};
	}
	return barrier;
}

auto gse::directx::create_video_encode_queue(ID3D12Device* device) -> com_ptr<ID3D12CommandQueue> {
	const D3D12_COMMAND_QUEUE_DESC desc = {
		.Type = D3D12_COMMAND_LIST_TYPE_VIDEO_ENCODE,
	};
	com_ptr<ID3D12CommandQueue> queue;
	device->CreateCommandQueue(&desc, IID_PPV_ARGS(queue.put()));
	return queue;
}

auto gse::directx::nv12_storage_supported(ID3D12Device* device) -> bool {
	D3D12_FEATURE_DATA_FORMAT_SUPPORT support = {
		.Format = DXGI_FORMAT_NV12,
	};
	if (FAILED(device->CheckFeatureSupport(D3D12_FEATURE_FORMAT_SUPPORT, &support, sizeof(support)))) {
		return false;
	}
	return (support.Support1 & D3D12_FORMAT_SUPPORT1_TYPED_UNORDERED_ACCESS_VIEW) != 0 && (support.Support2 & D3D12_FORMAT_SUPPORT2_UAV_TYPED_STORE) != 0;
}

auto gse::directx::create_video_encode_session(ID3D12Device* device, const video_encode_request& request, video_encode_session& session) -> const char* {
	session.request = request;
	device->QueryInterface(IID_PPV_ARGS(session.video_device.put()));
	if (!session.video_device) {
		return "ID3D12VideoDevice3 is unavailable";
	}
	fill_video_rate(session);

	const bool av1 = request.codec == video_encode_codec::av1;
	if (const auto* rejection = av1 ? negotiate_av1(session) : negotiate_hevc(session)) {
		return rejection;
	}

	D3D12_FEATURE_DATA_VIDEO_ENCODER_OUTPUT_RESOLUTION output = {
		.NodeIndex = 0,
		.Codec = video_codec_of(session),
		.ResolutionRatiosCount = 0,
	};
	if (const auto hr = session.video_device->CheckFeatureSupport(D3D12_FEATURE_VIDEO_ENCODER_OUTPUT_RESOLUTION, &output, sizeof(output)); FAILED(hr) || !output.IsSupported) {
		return "output resolution limits are unavailable";
	}
	if (request.width < output.MinResolutionSupported.Width || request.height < output.MinResolutionSupported.Height || request.width > output.MaxResolutionSupported.Width || request.height > output.MaxResolutionSupported.Height) {
		return "requested extent is outside the encoder resolution limits";
	}

	if (av1) {
		const char* rejection = nullptr;
		bool supported = false;
		const D3D12_VIDEO_ENCODER_FRAME_SUBREGION_LAYOUT_MODE modes[] = { D3D12_VIDEO_ENCODER_FRAME_SUBREGION_LAYOUT_MODE_FULL_FRAME, D3D12_VIDEO_ENCODER_FRAME_SUBREGION_LAYOUT_MODE_UNIFORM_GRID_PARTITION };
		for (const auto mode : modes) {
			session.subregion_mode = mode;
			session.av1_tiles = mode == D3D12_VIDEO_ENCODER_FRAME_SUBREGION_LAYOUT_MODE_FULL_FRAME ? D3D12_VIDEO_ENCODER_AV1_PICTURE_CONTROL_SUBREGIONS_LAYOUT_DATA_TILES{} : uniform_tiles_for(session);
			rejection = query_video_encoder_support(session);
			if (!rejection) {
				supported = true;
				break;
			}
		}
		if (!supported) {
			return rejection;
		}
		session.av1.seq_level_idx = static_cast<std::uint32_t>(session.av1_level.Level);
		session.av1.high_tier = session.av1_level.Tier == D3D12_VIDEO_ENCODER_AV1_TIER_HIGH;
	}
	else {
		if (const auto* rejection = query_video_encoder_support(session)) {
			return rejection;
		}
		constexpr std::uint32_t level_idc[] = { 30, 60, 63, 90, 93, 120, 123, 150, 153, 156, 180, 183, 186 };
		session.hevc.level_idc = level_idc[static_cast<std::uint32_t>(session.hevc_level.Level)];
		session.hevc.high_tier = session.hevc_level.Tier == D3D12_VIDEO_ENCODER_TIER_HEVC_HIGH;
		const auto align_up = [](const std::uint32_t value, const std::uint32_t multiple) {
			return (value + multiple - 1) / multiple * multiple;
		};
		const auto min_coding_block = 1u << session.hevc.log2_min_coding_block;
		const auto dimension_multiple = min_coding_block > session.subregion_block_pixels ? min_coding_block : session.subregion_block_pixels;
		session.hevc.coded_width = align_up(request.width, dimension_multiple);
		session.hevc.coded_height = align_up(request.height, dimension_multiple);
	}

	const auto resolution = video_resolution_of(session);
	D3D12_FEATURE_DATA_VIDEO_ENCODER_RESOURCE_REQUIREMENTS requirements = {
		.NodeIndex = 0,
		.Codec = video_codec_of(session),
		.Profile = video_profile_of(session),
		.InputFormat = DXGI_FORMAT_NV12,
		.PictureTargetResolution = resolution,
	};
	if (const auto hr = session.video_device->CheckFeatureSupport(D3D12_FEATURE_VIDEO_ENCODER_RESOURCE_REQUIREMENTS, &requirements, sizeof(requirements)); FAILED(hr) || !requirements.IsSupported) {
		return "encoder resource requirements are unavailable";
	}
	constexpr std::uint64_t minimum_bitstream_size = 4 * 1024 * 1024;
	const auto raw_frame_size = static_cast<std::uint64_t>(request.width) * request.height * 3 / 2;
	const std::uint64_t bitstream_alignment = requirements.CompressedBitstreamBufferAccessAlignment == 0 ? 1 : requirements.CompressedBitstreamBufferAccessAlignment;
	session.bitstream_size = ((raw_frame_size > minimum_bitstream_size ? raw_frame_size : minimum_bitstream_size) + bitstream_alignment - 1) / bitstream_alignment * bitstream_alignment;
	session.hardware_metadata_size = requirements.MaxEncoderOutputMetadataBufferSize == 0 ? 1 : requirements.MaxEncoderOutputMetadataBufferSize;
	session.resolved_metadata_size = sizeof(D3D12_VIDEO_ENCODER_OUTPUT_METADATA) + session.max_subregions * sizeof(D3D12_VIDEO_ENCODER_FRAME_SUBREGION_METADATA);
	if (av1) {
		session.resolved_metadata_size += sizeof(D3D12_VIDEO_ENCODER_AV1_PICTURE_CONTROL_SUBREGIONS_LAYOUT_DATA_TILES) + sizeof(D3D12_VIDEO_ENCODER_AV1_POST_ENCODE_VALUES);
	}

	const D3D12_VIDEO_ENCODER_DESC encoder_desc = {
		.NodeMask = 0,
		.Flags = D3D12_VIDEO_ENCODER_FLAG_NONE,
		.EncodeCodec = video_codec_of(session),
		.EncodeProfile = video_profile_of(session),
		.InputFormat = DXGI_FORMAT_NV12,
		.CodecConfiguration = video_configuration_of(session),
		.MaxMotionEstimationPrecision = D3D12_VIDEO_ENCODER_MOTION_ESTIMATION_PRECISION_MODE_MAXIMUM,
	};
	if (const auto hr = session.video_device->CreateVideoEncoder(&encoder_desc, IID_PPV_ARGS(session.encoder.put())); FAILED(hr)) {
		return "CreateVideoEncoder failed";
	}

	const D3D12_VIDEO_ENCODER_HEAP_DESC heap_desc = {
		.NodeMask = 0,
		.Flags = D3D12_VIDEO_ENCODER_HEAP_FLAG_NONE,
		.EncodeCodec = video_codec_of(session),
		.EncodeProfile = video_profile_of(session),
		.EncodeLevel = video_level_of(session),
		.ResolutionsListCount = 1,
		.pResolutionList = &resolution,
	};
	if (const auto hr = session.video_device->CreateVideoEncoderHeap(&heap_desc, IID_PPV_ARGS(session.heap.put())); FAILED(hr)) {
		return "CreateVideoEncoderHeap failed";
	}

	const auto reference_flags = D3D12_RESOURCE_FLAG_VIDEO_ENCODE_REFERENCE_ONLY | D3D12_RESOURCE_FLAG_DENY_SHADER_RESOURCE;
	if (session.reconstructed_array) {
		session.reconstructed[0] = create_nv12_texture(device, request.width, request.height, 2, reference_flags);
		if (!session.reconstructed[0]) {
			return "reconstructed picture array creation failed";
		}
	}
	else {
		for (auto& texture : session.reconstructed) {
			texture = create_nv12_texture(device, request.width, request.height, 1, reference_flags);
			if (!texture) {
				return "reconstructed picture creation failed";
			}
		}
	}

	return nullptr;
}

auto gse::directx::create_video_encode_frame(ID3D12Device* device, const video_encode_session& session, const bool storage_source, video_encode_frame& frame) -> const char* {
	if (const auto hr = device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_VIDEO_ENCODE, IID_PPV_ARGS(frame.allocator.put())); FAILED(hr)) {
		return "video encode CreateCommandAllocator failed";
	}
	if (const auto hr = device->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_VIDEO_ENCODE, frame.allocator.get(), nullptr, IID_PPV_ARGS(frame.list.put())); FAILED(hr)) {
		return "ID3D12VideoEncodeCommandList3 creation failed";
	}
	frame.list->Close();

	frame.acquire_allocator = create_command_allocator(device);
	frame.release_allocator = create_command_allocator(device);
	if (!frame.acquire_allocator || !frame.release_allocator) {
		return "handoff command allocator creation failed";
	}
	frame.acquire_list = create_command_list(device, frame.acquire_allocator.get());
	frame.release_list = create_command_list(device, frame.release_allocator.get());
	if (!frame.acquire_list || !frame.release_list) {
		return "handoff command list creation failed";
	}

	frame.source = create_nv12_texture(device, session.request.width, session.request.height, 1, storage_source ? D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS : D3D12_RESOURCE_FLAG_NONE);
	if (!frame.source) {
		return "NV12 source texture creation failed";
	}

	const D3D12_HEAP_PROPERTIES device_heap = {
		.Type = D3D12_HEAP_TYPE_DEFAULT,
	};
	frame.bitstream = create_host_visible_buffer(device, session.bitstream_size);
	frame.hardware_metadata = create_buffer_resource(device, device_heap, session.hardware_metadata_size, D3D12_RESOURCE_FLAG_NONE);
	frame.resolved_metadata = create_host_visible_buffer(device, session.resolved_metadata_size);
	frame.timestamps = create_timestamp_query_heap(device, 2);
	frame.timestamp_results = create_host_visible_buffer(device, 2 * sizeof(std::uint64_t));
	if (!frame.bitstream || !frame.hardware_metadata || !frame.resolved_metadata || !frame.timestamps || !frame.timestamp_results) {
		return "encode output buffer creation failed (CPU-visible custom heap rejected?)";
	}

	frame.bitstream_data = static_cast<const unsigned char*>(map_buffer(frame.bitstream.get()));
	frame.resolved_data = static_cast<const unsigned char*>(map_buffer(frame.resolved_metadata.get()));
	frame.timestamp_data = static_cast<const std::uint64_t*>(map_buffer(frame.timestamp_results.get()));
	if (!frame.bitstream_data || !frame.resolved_data || !frame.timestamp_data) {
		return "encode output buffers could not be mapped";
	}
	return nullptr;
}

auto gse::directx::create_texture_plane_uav(ID3D12Device* device, ID3D12Resource* resource, const DXGI_FORMAT format, const std::uint32_t plane, const D3D12_CPU_DESCRIPTOR_HANDLE handle) -> void {
	D3D12_UNORDERED_ACCESS_VIEW_DESC desc = {
		.Format = format,
		.ViewDimension = D3D12_UAV_DIMENSION_TEXTURE2D,
	};
	desc.Texture2D.MipSlice = 0;
	desc.Texture2D.PlaneSlice = plane;
	device->CreateUnorderedAccessView(resource, nullptr, &desc, handle);
}

auto gse::directx::record_source_acquire(video_encode_frame& frame) -> bool {
	if (FAILED(frame.acquire_allocator->Reset()) || FAILED(frame.acquire_list->Reset(frame.acquire_allocator.get(), nullptr))) {
		return false;
	}
	const auto to_shader = video_texture_barrier(frame.source.get(), 0, true, D3D12_BARRIER_SYNC_NONE, D3D12_BARRIER_ACCESS_NO_ACCESS, D3D12_BARRIER_LAYOUT_COMMON, D3D12_BARRIER_SYNC_NONE, D3D12_BARRIER_ACCESS_NO_ACCESS, D3D12_BARRIER_LAYOUT_DIRECT_QUEUE_COMMON);
	barrier(frame.acquire_list.get(), nullptr, 0, &to_shader, 1);
	return SUCCEEDED(frame.acquire_list->Close());
}

auto gse::directx::record_source_release(video_encode_frame& frame, ID3D12Resource* luma_copy_source, ID3D12Resource* chroma_copy_source) -> bool {
	if (FAILED(frame.release_allocator->Reset()) || FAILED(frame.release_list->Reset(frame.release_allocator.get(), nullptr))) {
		return false;
	}
	auto* list = frame.release_list.get();
	auto* source = frame.source.get();
	if (luma_copy_source) {
		const auto to_copy = video_texture_barrier(source, 0, true, D3D12_BARRIER_SYNC_NONE, D3D12_BARRIER_ACCESS_NO_ACCESS, D3D12_BARRIER_LAYOUT_COMMON, D3D12_BARRIER_SYNC_COPY, D3D12_BARRIER_ACCESS_COPY_DEST, D3D12_BARRIER_LAYOUT_COPY_DEST);
		barrier(list, nullptr, 0, &to_copy, 1);

		const auto copy_plane = [&](ID3D12Resource* from, const std::uint32_t plane) {
			D3D12_TEXTURE_COPY_LOCATION destination = {
				.pResource = source,
				.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX,
			};
			destination.SubresourceIndex = plane;
			D3D12_TEXTURE_COPY_LOCATION origin = {
				.pResource = from,
				.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX,
			};
			origin.SubresourceIndex = 0;
			list->CopyTextureRegion(&destination, 0, 0, 0, &origin, nullptr);
		};
		copy_plane(luma_copy_source, 0);
		copy_plane(chroma_copy_source, 1);

		const auto to_common = video_texture_barrier(source, 0, true, D3D12_BARRIER_SYNC_COPY, D3D12_BARRIER_ACCESS_COPY_DEST, D3D12_BARRIER_LAYOUT_COPY_DEST, D3D12_BARRIER_SYNC_NONE, D3D12_BARRIER_ACCESS_NO_ACCESS, D3D12_BARRIER_LAYOUT_COMMON);
		barrier(list, nullptr, 0, &to_common, 1);
	}
	else {
		const auto to_common = video_texture_barrier(source, 0, true, D3D12_BARRIER_SYNC_NONE, D3D12_BARRIER_ACCESS_NO_ACCESS, D3D12_BARRIER_LAYOUT_DIRECT_QUEUE_COMMON, D3D12_BARRIER_SYNC_NONE, D3D12_BARRIER_ACCESS_NO_ACCESS, D3D12_BARRIER_LAYOUT_COMMON);
		barrier(list, nullptr, 0, &to_common, 1);
	}
	return SUCCEEDED(list->Close());
}

auto gse::directx::record_video_encode(video_encode_session& session, video_encode_frame& frame, const video_encode_picture& picture) -> bool {
	if (FAILED(frame.allocator->Reset()) || FAILED(frame.list->Reset(frame.allocator.get()))) {
		return false;
	}
	auto* list = frame.list.get();
	list->EndQuery(frame.timestamps.get(), D3D12_QUERY_TYPE_TIMESTAMP, 0);

	const bool array = session.reconstructed_array;
	auto* target = array ? session.reconstructed[0].get() : session.reconstructed[picture.target_slot].get();
	auto* reference = array ? session.reconstructed[0].get() : session.reconstructed[picture.reference_slot].get();
	const std::uint32_t target_subresource = array ? picture.target_slot : 0;
	UINT reference_subresource = array ? picture.reference_slot : 0;

	const auto submit_textures = [list](const D3D12_TEXTURE_BARRIER* barriers, const std::uint32_t count) {
		D3D12_BARRIER_GROUP group = {
			.Type = D3D12_BARRIER_TYPE_TEXTURE,
			.NumBarriers = count,
		};
		group.pTextureBarriers = barriers;
		list->Barrier(1, &group);
	};

	const auto transition_buffers = [list](ID3D12Resource* first, ID3D12Resource* second, ID3D12Resource* third, const D3D12_RESOURCE_STATES before, const D3D12_RESOURCE_STATES after) {
		ID3D12Resource* buffers[] = { first, second, third };
		D3D12_RESOURCE_BARRIER barriers[3] = {};
		UINT count = 0;
		for (auto* buffer : buffers) {
			if (!buffer) {
				continue;
			}
			barriers[count].Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
			barriers[count].Transition.pResource = buffer;
			barriers[count].Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
			barriers[count].Transition.StateBefore = before;
			barriers[count].Transition.StateAfter = after;
			++count;
		}
		list->ResourceBarrier(count, barriers);
	};

	D3D12_TEXTURE_BARRIER to_encode[3] = {};
	std::uint32_t to_encode_count = 0;
	to_encode[to_encode_count++] = (video_texture_barrier(frame.source.get(), 0, true, D3D12_BARRIER_SYNC_NONE, D3D12_BARRIER_ACCESS_NO_ACCESS, D3D12_BARRIER_LAYOUT_COMMON, D3D12_BARRIER_SYNC_VIDEO_ENCODE, D3D12_BARRIER_ACCESS_VIDEO_ENCODE_READ, D3D12_BARRIER_LAYOUT_VIDEO_ENCODE_READ));
	to_encode[to_encode_count++] = (video_texture_barrier(target, target_subresource, !array, D3D12_BARRIER_SYNC_NONE, D3D12_BARRIER_ACCESS_NO_ACCESS, D3D12_BARRIER_LAYOUT_COMMON, D3D12_BARRIER_SYNC_VIDEO_ENCODE, D3D12_BARRIER_ACCESS_VIDEO_ENCODE_WRITE, D3D12_BARRIER_LAYOUT_VIDEO_ENCODE_WRITE));
	if (picture.use_reference) {
		to_encode[to_encode_count++] = (video_texture_barrier(reference, reference_subresource, !array, D3D12_BARRIER_SYNC_NONE, D3D12_BARRIER_ACCESS_NO_ACCESS, D3D12_BARRIER_LAYOUT_COMMON, D3D12_BARRIER_SYNC_VIDEO_ENCODE, D3D12_BARRIER_ACCESS_VIDEO_ENCODE_READ, D3D12_BARRIER_LAYOUT_VIDEO_ENCODE_READ));
	}
	submit_textures(to_encode, to_encode_count);
	transition_buffers(frame.bitstream.get(), frame.hardware_metadata.get(), frame.resolved_metadata.get(), D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_STATE_VIDEO_ENCODE_WRITE);

	ID3D12Resource* reference_textures[] = { reference };
	D3D12_VIDEO_ENCODE_REFERENCE_FRAMES references = {
		.NumTexture2Ds = picture.use_reference ? 1u : 0u,
		.ppTexture2Ds = picture.use_reference ? reference_textures : nullptr,
		.pSubresources = picture.use_reference && array ? &reference_subresource : nullptr,
	};

	D3D12_VIDEO_ENCODER_PICTURE_CONTROL_DESC picture_control = {
		.IntraRefreshFrameIndex = 0,
		.Flags = D3D12_VIDEO_ENCODER_PICTURE_CONTROL_FLAG_USED_AS_REFERENCE_PICTURE,
		.PictureControlCodecData = {},
		.ReferenceFrames = references,
	};

	UINT hevc_list0[] = { 0 };
	D3D12_VIDEO_ENCODER_REFERENCE_PICTURE_DESCRIPTOR_HEVC hevc_reference = {
		.ReconstructedPictureResourceIndex = 0,
		.IsRefUsedByCurrentPic = TRUE,
		.IsLongTermReference = FALSE,
		.PictureOrderCountNumber = picture.reference_picture_index,
		.TemporalLayerIndex = 0,
	};
	D3D12_VIDEO_ENCODER_PICTURE_CONTROL_CODEC_DATA_HEVC hevc = {
		.Flags = D3D12_VIDEO_ENCODER_PICTURE_CONTROL_CODEC_DATA_HEVC_FLAG_NONE,
		.FrameType = picture.keyframe ? D3D12_VIDEO_ENCODER_FRAME_TYPE_HEVC_IDR_FRAME : D3D12_VIDEO_ENCODER_FRAME_TYPE_HEVC_P_FRAME,
		.slice_pic_parameter_set_id = 0,
		.PictureOrderCountNumber = picture.picture_index,
		.TemporalLayerIndex = 0,
		.List0ReferenceFramesCount = picture.use_reference ? 1u : 0u,
		.pList0ReferenceFrames = picture.use_reference ? hevc_list0 : nullptr,
		.List1ReferenceFramesCount = 0,
		.pList1ReferenceFrames = nullptr,
		.ReferenceFramesReconPictureDescriptorsCount = picture.use_reference ? 1u : 0u,
		.pReferenceFramesReconPictureDescriptors = picture.use_reference ? &hevc_reference : nullptr,
	};

	D3D12_VIDEO_ENCODER_AV1_PICTURE_CONTROL_CODEC_DATA av1 = {};
	if (session.request.codec == video_encode_codec::av1) {
		av1.Flags = D3D12_VIDEO_ENCODER_AV1_PICTURE_CONTROL_FLAG_NONE;
		av1.FrameType = picture.keyframe ? D3D12_VIDEO_ENCODER_AV1_FRAME_TYPE_KEY_FRAME : D3D12_VIDEO_ENCODER_AV1_FRAME_TYPE_INTER_FRAME;
		av1.CompoundPredictionType = D3D12_VIDEO_ENCODER_AV1_COMP_PREDICTION_TYPE_SINGLE_REFERENCE;
		av1.InterpolationFilter = static_cast<D3D12_VIDEO_ENCODER_AV1_INTERPOLATION_FILTERS>(session.av1.interpolation_filter);
		av1.TxMode = picture.keyframe ? session.av1_tx_key : session.av1_tx_inter;
		av1.SuperResDenominator = D3D12_VIDEO_ENCODER_AV1_SUPERRES_NUM;
		av1.OrderHint = picture.order_hint;
		av1.PictureIndex = picture.picture_index;
		av1.TemporalLayerIndexPlus1 = 1;
		av1.SpatialLayerIndexPlus1 = 1;
		for (auto& descriptor : av1.ReferenceFramesReconPictureDescriptors) {
			descriptor.ReconstructedPictureResourceIndex = D3D12_VIDEO_ENCODER_AV1_INVALID_DPB_RESOURCE_INDEX;
			if (!picture.use_reference) {
				continue;
			}
			descriptor = {
				.ReconstructedPictureResourceIndex = 0,
				.TemporalLayerIndexPlus1 = 1,
				.SpatialLayerIndexPlus1 = 1,
				.FrameType = picture.reference_keyframe ? D3D12_VIDEO_ENCODER_AV1_FRAME_TYPE_KEY_FRAME : D3D12_VIDEO_ENCODER_AV1_FRAME_TYPE_INTER_FRAME,
				.WarpedMotionInfo = {
					.TransformationType = D3D12_VIDEO_ENCODER_AV1_REFERENCE_WARPED_MOTION_TRANSFORMATION_IDENTITY,
				},
				.OrderHint = picture.reference_order_hint,
				.PictureIndex = picture.reference_picture_index,
			};
		}
		constexpr UINT primary_ref_none = 7;
		av1.PrimaryRefFrame = picture.keyframe ? primary_ref_none : 0;
		av1.RefreshFrameFlags = 0xFF;
		if (session.request.rate.mode == video_rate_mode::cqp) {
			av1.Quantization.BaseQIndex = picture.keyframe ? session.request.rate.intra_quantizer : session.request.rate.inter_quantizer;
		}
		picture_control.PictureControlCodecData.DataSize = sizeof(av1);
		picture_control.PictureControlCodecData.pAV1PicData = &av1;
	}
	else {
		picture_control.PictureControlCodecData.DataSize = sizeof(hevc);
		picture_control.PictureControlCodecData.pHEVCPicData = &hevc;
	}

	const D3D12_VIDEO_ENCODER_ENCODEFRAME_INPUT_ARGUMENTS input = {
		.SequenceControlDesc = {
			.Flags = picture.rate_changed ? D3D12_VIDEO_ENCODER_SEQUENCE_CONTROL_FLAG_RATE_CONTROL_CHANGE : D3D12_VIDEO_ENCODER_SEQUENCE_CONTROL_FLAG_NONE,
			.IntraRefreshConfig = {
				.Mode = D3D12_VIDEO_ENCODER_INTRA_REFRESH_MODE_NONE,
				.IntraRefreshDuration = 0,
			},
			.RateControl = video_rate_of(session),
			.PictureTargetResolution = video_resolution_of(session),
			.SelectedLayoutMode = session.subregion_mode,
			.FrameSubregionsLayoutData = video_subregions_of(session),
			.CodecGopSequence = video_gop_of(session),
		},
		.PictureControlDesc = picture_control,
		.pInputFrame = frame.source.get(),
		.InputFrameSubresource = 0,
		.CurrentFrameBitstreamMetadataSize = 0,
	};
	const D3D12_VIDEO_ENCODER_ENCODEFRAME_OUTPUT_ARGUMENTS output = {
		.Bitstream = {
			.pBuffer = frame.bitstream.get(),
			.FrameStartOffset = 0,
		},
		.ReconstructedPicture = {
			.pReconstructedPicture = target,
			.ReconstructedPictureSubresource = target_subresource,
		},
		.EncoderOutputMetadata = {
			.pBuffer = frame.hardware_metadata.get(),
			.Offset = 0,
		},
	};
	list->EncodeFrame(session.encoder.get(), session.heap.get(), &input, &output);

	transition_buffers(frame.hardware_metadata.get(), nullptr, nullptr, D3D12_RESOURCE_STATE_VIDEO_ENCODE_WRITE, D3D12_RESOURCE_STATE_VIDEO_ENCODE_READ);

	const D3D12_VIDEO_ENCODER_RESOLVE_METADATA_INPUT_ARGUMENTS resolve_input = {
		.EncoderCodec = video_codec_of(session),
		.EncoderProfile = video_profile_of(session),
		.EncoderInputFormat = DXGI_FORMAT_NV12,
		.EncodedPictureEffectiveResolution = video_resolution_of(session),
		.HWLayoutMetadata = {
			.pBuffer = frame.hardware_metadata.get(),
			.Offset = 0,
		},
	};
	const D3D12_VIDEO_ENCODER_RESOLVE_METADATA_OUTPUT_ARGUMENTS resolve_output = {
		.ResolvedLayoutMetadata = {
			.pBuffer = frame.resolved_metadata.get(),
			.Offset = 0,
		},
	};
	list->ResolveEncoderOutputMetadata(&resolve_input, &resolve_output);
	transition_buffers(frame.hardware_metadata.get(), nullptr, nullptr, D3D12_RESOURCE_STATE_VIDEO_ENCODE_READ, D3D12_RESOURCE_STATE_COMMON);
	transition_buffers(frame.bitstream.get(), frame.resolved_metadata.get(), nullptr, D3D12_RESOURCE_STATE_VIDEO_ENCODE_WRITE, D3D12_RESOURCE_STATE_COMMON);

	D3D12_TEXTURE_BARRIER to_common[3] = {};
	std::uint32_t to_common_count = 0;
	to_common[to_common_count++] = (video_texture_barrier(frame.source.get(), 0, true, D3D12_BARRIER_SYNC_VIDEO_ENCODE, D3D12_BARRIER_ACCESS_VIDEO_ENCODE_READ, D3D12_BARRIER_LAYOUT_VIDEO_ENCODE_READ, D3D12_BARRIER_SYNC_NONE, D3D12_BARRIER_ACCESS_NO_ACCESS, D3D12_BARRIER_LAYOUT_COMMON));
	to_common[to_common_count++] = (video_texture_barrier(target, target_subresource, !array, D3D12_BARRIER_SYNC_VIDEO_ENCODE, D3D12_BARRIER_ACCESS_VIDEO_ENCODE_WRITE, D3D12_BARRIER_LAYOUT_VIDEO_ENCODE_WRITE, D3D12_BARRIER_SYNC_NONE, D3D12_BARRIER_ACCESS_NO_ACCESS, D3D12_BARRIER_LAYOUT_COMMON));
	if (picture.use_reference) {
		to_common[to_common_count++] = (video_texture_barrier(reference, reference_subresource, !array, D3D12_BARRIER_SYNC_VIDEO_ENCODE, D3D12_BARRIER_ACCESS_VIDEO_ENCODE_READ, D3D12_BARRIER_LAYOUT_VIDEO_ENCODE_READ, D3D12_BARRIER_SYNC_NONE, D3D12_BARRIER_ACCESS_NO_ACCESS, D3D12_BARRIER_LAYOUT_COMMON));
	}
	submit_textures(to_common, to_common_count);

	list->EndQuery(frame.timestamps.get(), D3D12_QUERY_TYPE_TIMESTAMP, 1);
	list->ResolveQueryData(frame.timestamps.get(), D3D12_QUERY_TYPE_TIMESTAMP, 0, 2, frame.timestamp_results.get(), 0);
	return SUCCEEDED(list->Close());
}

auto gse::directx::read_video_encode_result(const video_encode_session& session, const video_encode_frame& frame, video_encode_region* regions, const std::uint64_t region_capacity) -> video_encode_result {
	video_encode_result result;
	const auto* cursor = frame.resolved_data;
	D3D12_VIDEO_ENCODER_OUTPUT_METADATA metadata = {};
	std::memcpy(&metadata, cursor, sizeof(metadata));
	cursor += sizeof(metadata);
	result.error_flags = metadata.EncodeErrorFlags;
	result.written_bytes = metadata.EncodedBitstreamWrittenBytesCount;
	if (metadata.WrittenSubregionsCount > session.max_subregions || metadata.WrittenSubregionsCount > region_capacity) {
		result.error_flags |= video_encode_metadata_overflow;
		return result;
	}

	std::uint64_t subregion_start = 0;
	for (std::uint64_t i = 0; i < metadata.WrittenSubregionsCount; ++i) {
		D3D12_VIDEO_ENCODER_FRAME_SUBREGION_METADATA region = {};
		std::memcpy(&region, cursor, sizeof(region));
		cursor += sizeof(region);
		regions[i] = {
			.offset = subregion_start + region.bStartOffset,
			.size = region.bSize - region.bStartOffset,
		};
		subregion_start += region.bSize;
	}
	result.region_count = metadata.WrittenSubregionsCount;

	if (session.request.codec == video_encode_codec::av1) {
		std::memcpy(&result.av1_tiles, cursor, sizeof(result.av1_tiles));
		cursor += sizeof(result.av1_tiles);
		std::memcpy(&result.av1_values, cursor, sizeof(result.av1_values));
	}
	return result;
}

auto gse::directx::execute_command_list(ID3D12CommandQueue* queue, ID3D12CommandList* list) -> void {
	ID3D12CommandList* lists[] = { list };
	queue->ExecuteCommandLists(1, lists);
}

auto gse::directx::set_video_rate(video_encode_session& session, const video_rate_config& rate) -> void {
	session.request.rate = rate;
	fill_video_rate(session);
}

auto gse::directx::create_gpu_upload_buffer(ID3D12Device* device, const std::uint64_t size) -> com_ptr<ID3D12Resource> {
	const D3D12_HEAP_PROPERTIES heap = {
		.Type = D3D12_HEAP_TYPE_GPU_UPLOAD,
		.CPUPageProperty = D3D12_CPU_PAGE_PROPERTY_UNKNOWN,
		.MemoryPoolPreference = D3D12_MEMORY_POOL_UNKNOWN,
	};
	return create_buffer_resource(device, heap, size, D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS);
}

auto gse::directx::supports_unordered_access(ID3D12Resource* resource) -> bool {
	if (!resource) {
		return false;
	}
	D3D12_RESOURCE_DESC desc = {};
	resource->GetDesc(&desc);
	return (static_cast<int>(desc.Flags) & static_cast<int>(resource_flag_allow_unordered_access)) != 0;
}

auto gse::directx::create_raw_buffer_uav(ID3D12Device* device, ID3D12Resource* resource, const std::uint32_t first_element, const std::uint32_t num_elements, const D3D12_CPU_DESCRIPTOR_HANDLE handle) -> void {
	const D3D12_UNORDERED_ACCESS_VIEW_DESC desc = {
		.Format = DXGI_FORMAT_R32_TYPELESS,
		.ViewDimension = D3D12_UAV_DIMENSION_BUFFER,
		.Buffer = {
			.FirstElement = first_element,
			.NumElements = num_elements,
			.Flags = D3D12_BUFFER_UAV_FLAG_RAW,
		},
	};
	device->CreateUnorderedAccessView(resource, nullptr, &desc, handle);
}

auto gse::directx::create_structured_buffer_uav(ID3D12Device* device, ID3D12Resource* resource, const std::uint32_t first_element, const std::uint32_t num_elements, const std::uint32_t stride, const D3D12_CPU_DESCRIPTOR_HANDLE handle) -> void {
	const D3D12_UNORDERED_ACCESS_VIEW_DESC desc = {
		.Format = DXGI_FORMAT_UNKNOWN,
		.ViewDimension = D3D12_UAV_DIMENSION_BUFFER,
		.Buffer = {
			.FirstElement = first_element,
			.NumElements = num_elements,
			.StructureByteStride = stride,
			.Flags = D3D12_BUFFER_UAV_FLAG_NONE,
		},
	};
	device->CreateUnorderedAccessView(resource, nullptr, &desc, handle);
}

auto gse::directx::create_structured_buffer_srv(ID3D12Device* device, ID3D12Resource* resource, const std::uint32_t first_element, const std::uint32_t num_elements, const std::uint32_t stride, const D3D12_CPU_DESCRIPTOR_HANDLE handle) -> void {
	const D3D12_SHADER_RESOURCE_VIEW_DESC desc = {
		.Format = DXGI_FORMAT_UNKNOWN,
		.ViewDimension = D3D12_SRV_DIMENSION_BUFFER,
		.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING,
		.Buffer = {
			.FirstElement = first_element,
			.NumElements = num_elements,
			.StructureByteStride = stride,
			.Flags = D3D12_BUFFER_SRV_FLAG_NONE,
		},
	};
	device->CreateShaderResourceView(resource, &desc, handle);
}

auto gse::directx::create_raw_buffer_srv(ID3D12Device* device, ID3D12Resource* resource, const std::uint32_t first_element, const std::uint32_t num_elements, const D3D12_CPU_DESCRIPTOR_HANDLE handle) -> void {
	const D3D12_SHADER_RESOURCE_VIEW_DESC desc = {
		.Format = DXGI_FORMAT_R32_TYPELESS,
		.ViewDimension = D3D12_SRV_DIMENSION_BUFFER,
		.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING,
		.Buffer = {
			.FirstElement = first_element,
			.NumElements = num_elements,
			.StructureByteStride = 0,
			.Flags = D3D12_BUFFER_SRV_FLAG_RAW,
		},
	};
	device->CreateShaderResourceView(resource, &desc, handle);
}

auto gse::directx::create_compute_pipeline_state(ID3D12Device* device, ID3D12RootSignature* root_signature, const void* bytecode, const std::size_t bytecode_size) -> com_ptr<ID3D12PipelineState> {
	const D3D12_COMPUTE_PIPELINE_STATE_DESC desc = {
		.pRootSignature = root_signature,
		.CS = {
			.pShaderBytecode = bytecode,
			.BytecodeLength = bytecode_size,
		},
	};
	com_ptr<ID3D12PipelineState> pso;
	device->CreateComputePipelineState(&desc, IID_PPV_ARGS(pso.put()));
	return pso;
}

namespace gse::directx {
	auto build_blend_desc(const graphics_pipeline_desc& desc) -> D3D12_BLEND_DESC {
		D3D12_BLEND_DESC blend = {};
		blend.AlphaToCoverageEnable = desc.alpha_to_coverage;
		blend.IndependentBlendEnable = TRUE;
		for (std::size_t i = 0; i < 8; ++i) {
			const auto& b = desc.rtv_blends[i];
			blend.RenderTarget[i] = {
				.BlendEnable = b.blend_enable,
				.LogicOpEnable = FALSE,
				.SrcBlend = b.src_blend,
				.DestBlend = b.dst_blend,
				.BlendOp = b.blend_op,
				.SrcBlendAlpha = b.src_blend_alpha,
				.DestBlendAlpha = b.dst_blend_alpha,
				.BlendOpAlpha = b.blend_op_alpha,
				.LogicOp = D3D12_LOGIC_OP_NOOP,
				.RenderTargetWriteMask = b.write_mask,
			};
		}
		return blend;
	}

	auto build_rasterizer_desc(const graphics_pipeline_desc& desc) -> D3D12_RASTERIZER_DESC {
		return {
			.FillMode = desc.fill_mode,
			.CullMode = desc.cull_mode,
			.FrontCounterClockwise = desc.front_counter_clockwise,
			.DepthBias = desc.depth_bias,
			.DepthBiasClamp = desc.depth_bias_clamp,
			.SlopeScaledDepthBias = desc.depth_bias_slope,
			.DepthClipEnable = desc.depth_clip_enable,
		};
	}

	auto build_depth_stencil_desc(const graphics_pipeline_desc& desc) -> D3D12_DEPTH_STENCIL_DESC {
		return {
			.DepthEnable = desc.depth_enable,
			.DepthWriteMask = desc.depth_write ? D3D12_DEPTH_WRITE_MASK_ALL : D3D12_DEPTH_WRITE_MASK_ZERO,
			.DepthFunc = desc.depth_func,
			.StencilEnable = FALSE,
		};
	}
}

auto gse::directx::create_graphics_pipeline_state(ID3D12Device* device, const graphics_pipeline_desc& desc) -> com_ptr<ID3D12PipelineState> {
	D3D12_GRAPHICS_PIPELINE_STATE_DESC pso = {};
	pso.pRootSignature = desc.root_signature;
	pso.VS = {
		.pShaderBytecode = desc.vs,
		.BytecodeLength = desc.vs_size,
	};
	pso.PS = {
		.pShaderBytecode = desc.ps,
		.BytecodeLength = desc.ps_size,
	};
	pso.BlendState = build_blend_desc(desc);
	pso.SampleMask = 0xffffffffu;
	pso.RasterizerState = build_rasterizer_desc(desc);
	pso.DepthStencilState = build_depth_stencil_desc(desc);
	pso.InputLayout = {
		.pInputElementDescs = nullptr,
		.NumElements = 0,
	};
	pso.PrimitiveTopologyType = desc.topology_type;
	pso.NumRenderTargets = desc.rtv_count;
	for (std::uint32_t i = 0; i < desc.rtv_count && i < 8; ++i) {
		pso.RTVFormats[i] = desc.rtv_formats[i];
	}
	pso.DSVFormat = desc.dsv_format;
	pso.SampleDesc = {
		.Count = desc.sample_count,
		.Quality = 0,
	};
	com_ptr<ID3D12PipelineState> out;
	device->CreateGraphicsPipelineState(&pso, IID_PPV_ARGS(out.put()));
	return out;
}

auto gse::directx::create_mesh_pipeline_state(ID3D12Device* device, const graphics_pipeline_desc& desc, long* out_hr) -> com_ptr<ID3D12PipelineState> {
	com_ptr<ID3D12Device2> device2;
	const HRESULT qi_hr = device->QueryInterface(IID_PPV_ARGS(device2.put()));
	if (!device2) {
		if (out_hr) {
			*out_hr = qi_hr;
		}
		return {};
	}
	D3DX12_MESH_SHADER_PIPELINE_STATE_DESC mesh = {};
	mesh.pRootSignature = desc.root_signature;
	mesh.AS = {
		.pShaderBytecode = desc.as,
		.BytecodeLength = desc.as_size,
	};
	mesh.MS = {
		.pShaderBytecode = desc.ms,
		.BytecodeLength = desc.ms_size,
	};
	mesh.PS = {
		.pShaderBytecode = desc.ps,
		.BytecodeLength = desc.ps_size,
	};
	mesh.BlendState = build_blend_desc(desc);
	mesh.SampleMask = 0xffffffffu;
	mesh.RasterizerState = build_rasterizer_desc(desc);
	mesh.DepthStencilState = build_depth_stencil_desc(desc);
	mesh.PrimitiveTopologyType = desc.topology_type;
	mesh.NumRenderTargets = desc.rtv_count;
	for (std::uint32_t i = 0; i < desc.rtv_count && i < 8; ++i) {
		mesh.RTVFormats[i] = desc.rtv_formats[i];
	}
	mesh.DSVFormat = desc.dsv_format;
	mesh.SampleDesc = {
		.Count = desc.sample_count,
		.Quality = 0,
	};

	CD3DX12_PIPELINE_STATE_STREAM2 stream(mesh);
	const D3D12_PIPELINE_STATE_STREAM_DESC stream_desc = {
		.SizeInBytes = sizeof(stream),
		.pPipelineStateSubobjectStream = &stream,
	};
	com_ptr<ID3D12PipelineState> out;
	const HRESULT hr = device2->CreatePipelineState(&stream_desc, IID_PPV_ARGS(out.put()));
	if (out_hr) {
		*out_hr = hr;
	}
	return out;
}

auto gse::directx::dispatch_mesh(ID3D12GraphicsCommandList* list, const std::uint32_t group_count_x, const std::uint32_t group_count_y, const std::uint32_t group_count_z) -> void {
	com_ptr<ID3D12GraphicsCommandList6> list6;
	list->QueryInterface(IID_PPV_ARGS(list6.put()));
	if (list6) {
		list6->DispatchMesh(group_count_x, group_count_y, group_count_z);
	}
}

auto gse::directx::set_viewport(ID3D12GraphicsCommandList* list, const float x, const float y, const float width, const float height, const float min_depth, const float max_depth) -> void {
	const D3D12_VIEWPORT viewport = {
		.TopLeftX = x,
		.TopLeftY = y,
		.Width = width,
		.Height = height,
		.MinDepth = min_depth,
		.MaxDepth = max_depth,
	};
	list->RSSetViewports(1, &viewport);
}

auto gse::directx::set_scissor(ID3D12GraphicsCommandList* list, const std::int32_t left, const std::int32_t top, const std::int32_t right, const std::int32_t bottom) -> void {
	const D3D12_RECT rect = {
		.left = left,
		.top = top,
		.right = right,
		.bottom = bottom,
	};
	list->RSSetScissorRects(1, &rect);
}

auto gse::directx::begin_event(ID3D12GraphicsCommandList* list, const char* label, const std::size_t label_size) -> void {
	constexpr std::uint32_t pix3blob_version = 2;
	constexpr std::uint64_t pix_event_begin_event_no_args = 0x002;
	constexpr std::uint64_t pix_event_type_bit_shift = 10;
	constexpr std::uint64_t pix_string_copy_chunk_size_bit_shift = 55;
	constexpr std::uint64_t pix_string_is_ansi_bit_shift = 54;

	constexpr std::size_t header_qwords = 3;
	constexpr std::size_t max_blob_qwords = 64;
	constexpr std::size_t max_label_size = (max_blob_qwords - header_qwords - 1) * sizeof(std::uint64_t);
	const std::size_t clamped_size = label_size < max_label_size ? label_size : max_label_size;

	std::uint64_t blob[max_blob_qwords] = {};
	blob[0] = pix_event_begin_event_no_args << pix_event_type_bit_shift;
	blob[1] = 0;
	blob[2] = (static_cast<std::uint64_t>(8) << pix_string_copy_chunk_size_bit_shift) | (static_cast<std::uint64_t>(1) << pix_string_is_ansi_bit_shift);

	const std::size_t string_qwords = (clamped_size + sizeof(std::uint64_t)) / sizeof(std::uint64_t);
	std::memcpy(blob + header_qwords, label, clamped_size);

	const std::size_t total_qwords = header_qwords + string_qwords;
	list->BeginEvent(pix3blob_version, blob, static_cast<std::uint32_t>(total_qwords * sizeof(std::uint64_t)));
}

auto gse::directx::end_event(ID3D12GraphicsCommandList* list) -> void {
	list->EndEvent();
}

auto gse::directx::set_index_buffer(ID3D12GraphicsCommandList* list, const std::uint64_t gpu_address, const std::uint32_t size_bytes, const bool format_32bit) -> void {
	const D3D12_INDEX_BUFFER_VIEW view = {
		.BufferLocation = gpu_address,
		.SizeInBytes = size_bytes,
		.Format = format_32bit ? DXGI_FORMAT_R32_UINT : DXGI_FORMAT_R16_UINT,
	};
	list->IASetIndexBuffer(&view);
}

auto gse::directx::write_buffer_immediate(ID3D12GraphicsCommandList* list, const std::uint64_t gpu_address, const std::uint32_t value) -> void {
	com_ptr<ID3D12GraphicsCommandList6> list6;
	list->QueryInterface(IID_PPV_ARGS(list6.put()));
	if (!list6) {
		return;
	}
	const D3D12_WRITEBUFFERIMMEDIATE_PARAMETER parameter = {
		.Dest = gpu_address,
		.Value = value,
	};
	constexpr D3D12_WRITEBUFFERIMMEDIATE_MODE mode = D3D12_WRITEBUFFERIMMEDIATE_MODE_MARKER_OUT;
	list6->WriteBufferImmediate(1, &parameter, &mode);
}

auto gse::directx::resource_byte_width(ID3D12Resource* resource) -> std::uint64_t {
	D3D12_RESOURCE_DESC desc = {};
	resource->GetDesc(&desc);
	return desc.Width;
}

auto gse::directx::create_draw_indexed_command_signature(ID3D12Device* device, const std::uint32_t byte_stride) -> com_ptr<ID3D12CommandSignature> {
	const D3D12_INDIRECT_ARGUMENT_DESC argument = {
		.Type = D3D12_INDIRECT_ARGUMENT_TYPE_DRAW_INDEXED,
	};
	const D3D12_COMMAND_SIGNATURE_DESC desc = {
		.ByteStride = byte_stride,
		.NumArgumentDescs = 1,
		.pArgumentDescs = &argument,
	};
	com_ptr<ID3D12CommandSignature> signature;
	device->CreateCommandSignature(&desc, nullptr, IID_PPV_ARGS(signature.put()));
	return signature;
}

auto gse::directx::create_dispatch_mesh_command_signature(ID3D12Device* device, const std::uint32_t byte_stride) -> com_ptr<ID3D12CommandSignature> {
	const D3D12_INDIRECT_ARGUMENT_DESC argument = {
		.Type = D3D12_INDIRECT_ARGUMENT_TYPE_DISPATCH_MESH,
	};
	const D3D12_COMMAND_SIGNATURE_DESC desc = {
		.ByteStride = byte_stride,
		.NumArgumentDescs = 1,
		.pArgumentDescs = &argument,
	};
	com_ptr<ID3D12CommandSignature> signature;
	device->CreateCommandSignature(&desc, nullptr, IID_PPV_ARGS(signature.put()));
	return signature;
}

auto gse::directx::create_dispatch_command_signature(ID3D12Device* device) -> com_ptr<ID3D12CommandSignature> {
	const D3D12_INDIRECT_ARGUMENT_DESC argument = {
		.Type = D3D12_INDIRECT_ARGUMENT_TYPE_DISPATCH,
	};
	const D3D12_COMMAND_SIGNATURE_DESC desc = {
		.ByteStride = sizeof(D3D12_DISPATCH_ARGUMENTS),
		.NumArgumentDescs = 1,
		.pArgumentDescs = &argument,
	};
	com_ptr<ID3D12CommandSignature> signature;
	device->CreateCommandSignature(&desc, nullptr, IID_PPV_ARGS(signature.put()));
	return signature;
}

auto gse::directx::execute_indirect(ID3D12GraphicsCommandList* list, ID3D12CommandSignature* signature, const std::uint32_t max_command_count, ID3D12Resource* argument_buffer, const std::uint64_t argument_offset) -> void {
	list->ExecuteIndirect(signature, max_command_count, argument_buffer, argument_offset, nullptr, 0);
}
