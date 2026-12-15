export module gse.dx12:video_encoder;

import std;

import gse.core;
import gse.directx;
import gse.gpu_backend;
import gse.math;
import gse.time;

import :device;

export namespace gse::dx12 {
	class video_encoder final : public non_copyable {
	public:
		video_encoder() = default;

		~video_encoder();

		video_encoder(
			video_encoder&& other
		) noexcept = default;

		auto operator=(
			video_encoder&&
		) -> video_encoder& = delete;

		[[nodiscard]] static auto create(
			device& dev,
			const gpu::encode_desc& desc,
			const gpu::encode_capabilities& caps
		) -> std::expected<video_encoder, std::string>;

		auto set_bitrate(
			bitrate rate
		) -> void;

		[[nodiscard]] auto begin_capture(
			time pts
		) -> gpu::encode_source;

		[[nodiscard]] auto take_bitstream() -> std::optional<gpu::encoded_unit>;

		auto submit_ready() -> void;

		[[nodiscard]] auto stream_header() const -> std::span<const std::byte>;

		[[nodiscard]] auto codec() const -> gpu::video_codec;

		[[nodiscard]] auto extent() const -> vec2u;

		[[nodiscard]] auto valid() const -> bool;

	private:
		struct per_frame {
			directx::video_encode_frame resources;
			gpu::bindless_handle luma_slot;
			gpu::bindless_handle chroma_slot;
			gpu::image luma_staging;
			gpu::image chroma_staging;
			directx::video_encode_picture picture;
			time capture_pts{};
			time last_pts{};
			std::optional<gpu::timestamp_calibration> calibration;
			std::uint64_t fence_value = 0;
			std::uint64_t timestamp_frame = 0;
			bool captured = false;
			bool submitted = false;
			bool has_output = false;
			bool timestamps_pending = false;
		};

		struct reference_picture {
			bool active = false;
			bool keyframe = true;
			std::uint32_t picture_index = 0;
			std::uint32_t order_hint = 0;
		};

		[[nodiscard]] auto source_of(
			const per_frame& slot
		) const -> gpu::encode_source;

		auto encode_capture(
			per_frame& slot
		) -> void;

		[[nodiscard]] auto read_slot_bitstream(
			per_frame& slot
		) -> std::optional<gpu::encoded_unit>;

		[[nodiscard]] auto av1_bitstream(
			const per_frame& slot,
			const directx::video_encode_result& result
		) const -> std::vector<std::byte>;

		auto publish_encode_timestamps(
			per_frame& slot
		) -> void;

		auto wait_idle() -> void;

		device* m_device = nullptr;
		directx::video_encode_session m_session;
		std::array<per_frame, 3> m_slots;
		std::array<reference_picture, 2> m_references;
		directx::com_ptr<directx::ID3D12Fence> m_encode_fence;
		directx::com_ptr<directx::ID3D12Fence> m_handoff_fence;
		std::uint64_t m_encode_value = 0;
		std::uint64_t m_handoff_value = 0;
		std::vector<std::byte> m_stream_header;
		std::vector<directx::video_encode_region> m_regions;
		gpu::video_codec m_codec = gpu::video_codec::av1;
		vec2u m_extent;
		vec2u m_encode_extent;
		std::uint64_t m_capture_number = 0;
		std::uint64_t m_frame_number = 0;
		std::uint64_t m_last_keyframe_number = 0;
		std::uint32_t m_gop_size = 60;
		time_t<double> m_timestamp_period_per_tick = nanoseconds(1.0);
		bitrate m_bitrate_ceiling = bits_per_second(0.f);
		bool m_rate_dirty = false;
		bool m_direct_plane_writes = false;
	};
}
