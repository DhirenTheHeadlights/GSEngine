export module gse.gpu:video_backend;

import std;

import gse.core;
import gse.gpu_backend;
import gse.math;

export namespace gse::gpu {
	class video_encoder_backend : public non_copyable {
	public:
		virtual ~video_encoder_backend() = default;

		virtual auto set_bitrate(
			bitrate rate
		) -> void = 0;

		[[nodiscard]] virtual auto begin_capture(
			time pts
		) -> encode_source = 0;

		[[nodiscard]] virtual auto take_bitstream() -> std::optional<encoded_unit> = 0;

		virtual auto submit_ready() -> void = 0;

		[[nodiscard]] virtual auto stream_header() const -> std::span<const std::byte> = 0;

		[[nodiscard]] virtual auto codec() const -> video_codec = 0;

		[[nodiscard]] virtual auto extent() const -> vec2u = 0;

		[[nodiscard]] virtual auto valid() const -> bool = 0;
	};
}
