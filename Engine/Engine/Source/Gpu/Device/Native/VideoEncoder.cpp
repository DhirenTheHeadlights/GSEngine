module gse.gpu:video_encoder_impl;

import gse.core;
import gse.directx;
import gse.dx12;
import gse.gpu_backend;
import gse.log;
import gse.math;
import gse.meta;
import gse.vulkan;
import std;

import :device_dx12_backend;
import :device_vulkan_backend;
import :device_webgpu_backend;
import :video_backend;
import :video_encoder;

namespace gse::gpu {
	template <typename Encoder>
	class native_video_encoder final : public video_encoder_backend {
	public:
		explicit native_video_encoder(
			Encoder&& encoder
		);

		~native_video_encoder() override = default;

		auto set_bitrate(
			bitrate rate
		) -> void override;

		[[nodiscard]] auto begin_capture(
			time pts
		) -> encode_source override;

		[[nodiscard]] auto take_bitstream() -> std::optional<encoded_unit> override;

		auto submit_ready() -> void override;

		[[nodiscard]] auto stream_header() const -> std::span<const std::byte> override;

		[[nodiscard]] auto codec() const -> video_codec override;

		[[nodiscard]] auto extent() const -> vec2u override;

		[[nodiscard]] auto valid() const -> bool override;

	private:
		Encoder m_encoder;
	};

	[[nodiscard]] auto dx12_encode_capabilities(
		const directx::video_codec_support& support,
		video_codec codec
	) -> encode_capabilities;
}

template <typename Encoder>
gse::gpu::native_video_encoder<Encoder>::native_video_encoder(Encoder&& encoder) : m_encoder(std::move(encoder)) {}

template <typename Encoder>
auto gse::gpu::native_video_encoder<Encoder>::set_bitrate(const bitrate rate) -> void {
	m_encoder.set_bitrate(rate);
}

template <typename Encoder>
auto gse::gpu::native_video_encoder<Encoder>::begin_capture(const time pts) -> encode_source {
	return m_encoder.begin_capture(pts);
}

template <typename Encoder>
auto gse::gpu::native_video_encoder<Encoder>::take_bitstream() -> std::optional<encoded_unit> {
	return m_encoder.take_bitstream();
}

template <typename Encoder>
auto gse::gpu::native_video_encoder<Encoder>::submit_ready() -> void {
	m_encoder.submit_ready();
}

template <typename Encoder>
auto gse::gpu::native_video_encoder<Encoder>::stream_header() const -> std::span<const std::byte> {
	return m_encoder.stream_header();
}

template <typename Encoder>
auto gse::gpu::native_video_encoder<Encoder>::codec() const -> video_codec {
	return m_encoder.codec();
}

template <typename Encoder>
auto gse::gpu::native_video_encoder<Encoder>::extent() const -> vec2u {
	return m_encoder.extent();
}

template <typename Encoder>
auto gse::gpu::native_video_encoder<Encoder>::valid() const -> bool {
	return m_encoder.valid();
}

auto gse::gpu::dx12_encode_capabilities(const directx::video_codec_support& support, const video_codec codec) -> encode_capabilities {
	const auto rate_control = support.encode_cqp
		? encode_rate_control::driver_default
		: encode_rate_control::disabled;
	const bool av1 = codec == video_codec::av1;
	return {
		.available = support.encode,
		.codec = codec,
		.max_extent = { support.max_encode_width, support.max_encode_height },
		.rate_control = rate_control,
		.max_bitrate = bits_per_second(0.f),
		.quality_levels = 1,
		.min_quantizer = 0,
		.max_quantizer = av1 ? 255 : 51,
	};
}

gse::gpu::video_encoder::video_encoder() noexcept = default;

gse::gpu::video_encoder::~video_encoder() = default;

gse::gpu::video_encoder::video_encoder(
	video_encoder&& other
) noexcept = default;

auto gse::gpu::video_encoder::operator=(
	video_encoder&& other
) noexcept -> video_encoder& = default;

gse::gpu::video_encoder::video_encoder(std::unique_ptr<video_encoder_backend> impl) noexcept
	: m_impl(std::move(impl)) {}

auto gse::gpu::video_encoder::set_bitrate(const bitrate rate) -> void {
	m_impl->set_bitrate(rate);
}

auto gse::gpu::video_encoder::begin_capture(const time pts) -> encode_source {
	return m_impl->begin_capture(pts);
}

auto gse::gpu::video_encoder::take_bitstream() -> std::optional<encoded_unit> {
	return m_impl->take_bitstream();
}

auto gse::gpu::video_encoder::submit_ready() -> void {
	m_impl->submit_ready();
}

auto gse::gpu::video_encoder::stream_header() const -> std::span<const std::byte> {
	return m_impl->stream_header();
}

auto gse::gpu::video_encoder::codec() const -> video_codec {
	return m_impl->codec();
}

auto gse::gpu::video_encoder::extent() const -> vec2u {
	return m_impl->extent();
}

auto gse::gpu::video_encoder::valid() const -> bool {
	return m_impl && m_impl->valid();
}

auto gse::gpu::vulkan_device_backend::make_video_encoder_backend(const encode_desc& desc) -> std::unique_ptr<video_encoder_backend> {
	const auto caps = vulkan::video_encoder::probe(device_config, queue);
	if (!caps.available) {
		return nullptr;
	}
	return std::make_unique<native_video_encoder<vulkan::video_encoder>>(vulkan::video_encoder::create(device_config, queue, desc, caps));
}

auto gse::gpu::dx12_device_backend::make_video_encoder_backend(const encode_desc& desc) -> std::unique_ptr<video_encoder_backend> {
	const auto& support = device->video_support();
	for (const auto [codec, codec_support] : { std::pair{ video_codec::av1, support.av1 }, std::pair{ video_codec::h265, support.h265 } }) {
		const auto caps = dx12_encode_capabilities(codec_support, codec);
		if (!caps.available) {
			continue;
		}
		if (desc.extent.x() > caps.max_extent.x() || desc.extent.y() > caps.max_extent.y()) {
			log::println(log::category::dx12, "Video encode: {} skipped, {}x{} exceeds its {}x{} limit", codec, desc.extent.x(), desc.extent.y(), caps.max_extent.x(), caps.max_extent.y());
			continue;
		}
		auto encoder = dx12::video_encoder::create(*device, desc, caps);
		if (!encoder) {
			log::println(log::level::warning, log::category::dx12, "Video encode: {} encoder unavailable: {}", codec, encoder.error());
			continue;
		}
		return std::make_unique<native_video_encoder<dx12::video_encoder>>(std::move(*encoder));
	}
	return nullptr;
}

auto gse::gpu::webgpu_device_backend::make_video_encoder_backend(const encode_desc&) -> std::unique_ptr<video_encoder_backend> {
	return nullptr;
}
