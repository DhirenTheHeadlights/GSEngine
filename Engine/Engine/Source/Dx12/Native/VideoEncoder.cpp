module gse.dx12:video_encoder_impl;

import std;

import gse.core;
import gse.diag;
import gse.directx;
import gse.gpu_backend;
import gse.log;
import gse.math;
import gse.meta;
import gse.time;
import gse.video;

import :device;
import :video_encoder;

namespace gse::dx12 {
	constexpr std::uint64_t encode_source_lag = 2;
	constexpr std::uint32_t frame_rate_denominator = 1000;
	constexpr std::uint32_t fallback_hevc_qp = 24;
	constexpr std::uint32_t fallback_av1_q_index = 100;
	constexpr float peak_bitrate_headroom = 1.5f;
	constexpr std::uint32_t capture_wait_ms = 500;
	constexpr std::uint32_t idle_wait_ms = 2000;

	struct rate_bounds {
		bitrate average;
		bitrate peak;
	};

	[[nodiscard]] auto bounded_rate(
		bitrate requested,
		bitrate ceiling
	) -> rate_bounds;

	[[nodiscard]] auto rate_mode_of(
		gpu::encode_rate_control mode
	) -> directx::video_rate_mode;

	[[nodiscard]] auto hevc_sequence_of(
		const directx::video_encode_session& session,
		vec2u extent
	) -> video::hevc_sequence;

	[[nodiscard]] auto av1_sequence_of(
		const directx::video_encode_session& session,
		vec2u extent
	) -> video::av1_sequence;
}

auto gse::dx12::bounded_rate(const bitrate requested, const bitrate ceiling) -> rate_bounds {
	const bitrate no_ceiling = bits_per_second(0.f);
	const bitrate minimum_bitrate = megabits_per_second(0.5f);

	const bool capped = ceiling > no_ceiling;
	const auto floor = std::max(requested, minimum_bitrate);
	const auto average = capped ? std::min(floor, ceiling) : floor;
	const auto headroom = average * peak_bitrate_headroom;
	return {
		.average = average,
		.peak = capped ? std::min(headroom, ceiling) : headroom,
	};
}

auto gse::dx12::rate_mode_of(const gpu::encode_rate_control mode) -> directx::video_rate_mode {
	switch (mode) {
		case gpu::encode_rate_control::variable_bitrate:
			return directx::video_rate_mode::vbr;
		case gpu::encode_rate_control::constant_bitrate:
			return directx::video_rate_mode::cbr;
		case gpu::encode_rate_control::disabled:
		case gpu::encode_rate_control::driver_default:
			return directx::video_rate_mode::cqp;
	}
	return directx::video_rate_mode::cqp;
}

auto gse::dx12::hevc_sequence_of(const directx::video_encode_session& session, const vec2u extent) -> video::hevc_sequence {
	const auto& layout = session.hevc;
	return {
		.picture_extent = extent,
		.coded_extent = { layout.coded_width, layout.coded_height },
		.level_idc = layout.level_idc,
		.high_tier = layout.high_tier,
		.log2_min_coding_block = layout.log2_min_coding_block,
		.log2_max_coding_block = layout.log2_max_coding_block,
		.log2_min_transform_block = layout.log2_min_transform_block,
		.log2_max_transform_block = layout.log2_max_transform_block,
		.max_transform_hierarchy_depth_inter = layout.transform_depth_inter,
		.max_transform_hierarchy_depth_intra = layout.transform_depth_intra,
		.asymmetric_motion_partitions = layout.asymmetric_motion_partitions,
		.sample_adaptive_offset = layout.sample_adaptive_offset,
		.long_term_references = false,
		.transform_skip = layout.transform_skip,
		.constrained_intra_prediction = layout.constrained_intra_prediction,
		.loop_filter_across_slices = layout.loop_filter_across_slices,
		.log2_max_pic_order_cnt_lsb = layout.log2_max_pic_order_cnt_lsb,
		.max_dec_pic_buffering = 2,
		.full_range = true,
	};
}

auto gse::dx12::av1_sequence_of(const directx::video_encode_session& session, const vec2u extent) -> video::av1_sequence {
	const auto& layout = session.av1;
	return {
		.max_frame_extent = extent,
		.seq_level_idx = layout.seq_level_idx,
		.high_tier = layout.high_tier,
		.use_128x128_superblock = layout.use_128x128_superblock,
		.enable_filter_intra = layout.enable_filter_intra,
		.enable_intra_edge_filter = layout.enable_intra_edge_filter,
		.enable_interintra_compound = layout.enable_interintra_compound,
		.enable_masked_compound = layout.enable_masked_compound,
		.enable_warped_motion = layout.enable_warped_motion,
		.enable_dual_filter = layout.enable_dual_filter,
		.enable_order_hint = layout.enable_order_hint,
		.enable_jnt_comp = layout.enable_jnt_comp,
		.enable_ref_frame_mvs = layout.enable_ref_frame_mvs,
		.screen_content_tools = layout.screen_content_tools,
		.order_hint_bits = layout.order_hint_bits,
		.enable_superres = layout.enable_superres,
		.enable_cdef = layout.enable_cdef,
		.enable_restoration = layout.enable_restoration,
		.full_range = true,
	};
}

auto gse::dx12::video_encoder::create(device& dev, const gpu::encode_desc& desc, const gpu::encode_capabilities& caps) -> std::expected<video_encoder, std::string> {
	const vec2u encode_extent = { desc.extent.x() & ~1u, desc.extent.y() & ~1u };
	const time minimum_frame_interval = milliseconds(1.f);
	const time reference_period = seconds(1.f);
	const float frames_per_reference = reference_period / std::max(desc.frame_interval, minimum_frame_interval);
	const bool av1 = caps.codec == gpu::video_codec::av1;
	const auto fallback_quantizer = static_cast<std::uint32_t>(std::clamp<std::int32_t>(av1 ? fallback_av1_q_index : fallback_hevc_qp, caps.min_quantizer, caps.max_quantizer));
	const auto rate = bounded_rate(desc.average_bitrate, caps.max_bitrate);

	const directx::video_encode_request request = {
		.codec = av1 ? directx::video_encode_codec::av1 : directx::video_encode_codec::hevc,
		.width = encode_extent.x(),
		.height = encode_extent.y(),
		.gop_length = 60,
		.rate = {
			.mode = rate_mode_of(caps.rate_control),
			.average_bits_per_second = static_cast<std::uint64_t>(rate.average.as<bits_per_second>()),
			.peak_bits_per_second = static_cast<std::uint64_t>(rate.peak.as<bits_per_second>()),
			.intra_quantizer = fallback_quantizer,
			.inter_quantizer = fallback_quantizer,
			.frame_rate_numerator = static_cast<std::uint32_t>(std::lround(frames_per_reference * static_cast<float>(frame_rate_denominator))),
			.frame_rate_denominator = frame_rate_denominator,
		},
	};

	auto* raw = dev.raw_device();
	video_encoder enc;
	if (const auto* rejection = directx::create_video_encode_session(raw, request, enc.m_session)) {
		return std::unexpected{ std::string(rejection) };
	}

	enc.m_device = &dev;
	enc.m_regions.resize(enc.m_session.max_subregions);
	enc.m_codec = caps.codec;
	enc.m_extent = desc.extent;
	enc.m_encode_extent = encode_extent;
	enc.m_gop_size = request.gop_length;
	enc.m_bitrate_ceiling = caps.max_bitrate;
	enc.m_direct_plane_writes = directx::nv12_storage_supported(raw);

	if (!enc.m_direct_plane_writes) {
		log::println(log::level::warning, log::category::dx12, "video_encoder: typed UAV stores to NV12 are unsupported, falling back to per-frame plane copies on the graphics queue");
	}
	if (encode_extent != desc.extent) {
		log::println(log::level::warning, log::category::dx12, "video_encoder: {}x{} is odd, encoding the even {}x{} crop", desc.extent.x(), desc.extent.y(), encode_extent.x(), encode_extent.y());
	}

	for (auto& slot : enc.m_slots) {
		if (const auto* rejection = directx::create_video_encode_frame(raw, enc.m_session, enc.m_direct_plane_writes, slot.resources)) {
			return std::unexpected{ std::string(rejection) };
		}

		if (enc.m_direct_plane_writes) {
			slot.luma_slot = dev.allocate_image_slot();
			slot.chroma_slot = dev.allocate_image_slot();
			dev.write_plane_storage_image(slot.luma_slot.slot(), slot.resources.source.get(), directx::format_r8_unorm, 0);
			dev.write_plane_storage_image(slot.chroma_slot.slot(), slot.resources.source.get(), directx::format_r8g8_unorm, 1);
			continue;
		}

		slot.luma_staging = dev.create_image(
			gpu::image_desc{
				.size = encode_extent,
				.format = gpu::image_format::r8_unorm,
				.usage = { gpu::image_flag::storage, gpu::image_flag::transfer_src },
			},
			"encode.y_plane"
		);
		slot.chroma_staging = dev.create_image(
			gpu::image_desc{
				.size = encode_extent / 2u,
				.format = gpu::image_format::r8g8_unorm,
				.usage = { gpu::image_flag::storage, gpu::image_flag::transfer_src },
			},
			"encode.uv_plane"
		);
		if (!slot.luma_staging.valid() || !slot.chroma_staging.valid()) {
			return std::unexpected{ std::string("plane staging image creation failed") };
		}
	}

	enc.m_encode_fence = directx::create_fence(raw, 0);
	enc.m_handoff_fence = directx::create_fence(raw, 0);
	if (!enc.m_encode_fence || !enc.m_handoff_fence) {
		return std::unexpected{ std::string("encode fence creation failed") };
	}

	const auto frequency = directx::timestamp_frequency(dev.video_encode_queue());
	if (frequency == 0) {
		log::println(log::level::warning, log::category::dx12, "video encode queue reports no timestamp frequency; encode work will not appear in the GPU profile");
	}
	else {
		enc.m_timestamp_period_per_tick = seconds(1.0) / static_cast<double>(frequency);
	}

	enc.m_stream_header = av1
		? video::av1_sequence_header_obu(av1_sequence_of(enc.m_session, encode_extent))
		: video::hevc_parameter_sets(hevc_sequence_of(enc.m_session, encode_extent));

	log::println(
		log::category::dx12,
		"Video encoder created: {} {}x{}, {} at {:.1f:Mb/s} (peak {:.1f:Mb/s}), {} subregion(s), {} bytes of stream header",
		av1 ? "AV1" : "H.265",
		encode_extent.x(),
		encode_extent.y(),
		request.rate.mode,
		rate.average,
		rate.peak,
		enc.m_session.max_subregions,
		enc.m_stream_header.size()
	);

	return enc;
}

gse::dx12::video_encoder::~video_encoder() {
	if (!m_encode_fence) {
		return;
	}
	wait_idle();
	for (auto& slot : m_slots) {
		m_device->retire(slot.luma_staging.handle(), slot.luma_staging.view());
		m_device->retire(slot.chroma_staging.handle(), slot.chroma_staging.view());
	}
}

auto gse::dx12::video_encoder::wait_idle() -> void {
	if (!directx::wait_fence_for(m_encode_fence.get(), m_encode_value, idle_wait_ms) || !directx::wait_fence_for(m_handoff_fence.get(), m_handoff_value, idle_wait_ms)) {
		log::println(log::level::warning, log::category::dx12, "video_encoder: GPU work still pending after {} ms at teardown", idle_wait_ms);
	}
}

auto gse::dx12::video_encoder::set_bitrate(const bitrate rate) -> void {
	if (m_session.request.rate.mode == directx::video_rate_mode::cqp) {
		return;
	}
	const auto bounds = bounded_rate(rate, m_bitrate_ceiling);
	if (!m_session.rate_reconfiguration) {
		log::println(log::level::warning, log::category::dx12, "video_encoder: the driver cannot reconfigure rate control mid-stream; {:.1f:Mb/s} applies to the next encoder", bounds.average);
		return;
	}
	auto config = m_session.request.rate;
	config.average_bits_per_second = static_cast<std::uint64_t>(bounds.average.as<bits_per_second>());
	config.peak_bits_per_second = static_cast<std::uint64_t>(bounds.peak.as<bits_per_second>());
	directx::set_video_rate(m_session, config);
	m_rate_dirty = true;
}

auto gse::dx12::video_encoder::source_of(const per_frame& slot) const -> gpu::encode_source {
	if (m_direct_plane_writes) {
		return {
			.y = slot.luma_slot.slot(),
			.uv = slot.chroma_slot.slot(),
			.valid = true,
		};
	}
	return {
		.y = slot.luma_staging.storage_slot(),
		.uv = slot.chroma_staging.storage_slot(),
		.valid = true,
	};
}

auto gse::dx12::video_encoder::begin_capture(const time pts) -> gpu::encode_source {
	auto& slot = m_slots[m_capture_number % m_slots.size()];

	if (slot.submitted) {
		if (!directx::wait_fence_for(m_encode_fence.get(), slot.fence_value, capture_wait_ms)) {
			log::println(log::level::warning, log::category::dx12, "Video encode fence wait timed out; dropping capture {}", m_capture_number);
			slot.has_output = false;
			return {};
		}
		publish_encode_timestamps(slot);
		slot.submitted = false;
	}

	if (m_direct_plane_writes) {
		if (!directx::record_source_acquire(slot.resources)) {
			log::println(log::level::error, log::category::dx12, "video_encoder: failed to record the NV12 acquire barrier; dropping capture {}", m_capture_number);
			return {};
		}
		auto* graphics = m_device->graphics_queue();
		graphics->Wait(m_encode_fence.get(), m_encode_value);
		directx::execute_command_list(graphics, slot.resources.acquire_list.get());
		graphics->Signal(m_handoff_fence.get(), ++m_handoff_value);
	}

	slot.capture_pts = pts;
	slot.captured = true;
	++m_capture_number;
	return source_of(slot);
}

auto gse::dx12::video_encoder::take_bitstream() -> std::optional<gpu::encoded_unit> {
	if (m_capture_number == 0) {
		return std::nullopt;
	}
	return read_slot_bitstream(m_slots[(m_capture_number - 1) % m_slots.size()]);
}

auto gse::dx12::video_encoder::submit_ready() -> void {
	if (m_capture_number <= encode_source_lag) {
		return;
	}
	auto& slot = m_slots[(m_capture_number - 1 - encode_source_lag) % m_slots.size()];
	if (!slot.captured || slot.submitted) {
		return;
	}
	slot.captured = false;
	encode_capture(slot);
}

auto gse::dx12::video_encoder::encode_capture(per_frame& slot) -> void {
	const auto target_slot = static_cast<std::uint32_t>(m_frame_number % m_references.size());
	const auto reference_slot = target_slot ^ 1u;
	const auto& reference = m_references[reference_slot];
	const bool keyframe = m_frame_number % m_gop_size == 0 || !reference.active;
	if (keyframe) {
		m_last_keyframe_number = m_frame_number;
	}

	const auto order_hint_mask = (1u << m_session.av1.order_hint_bits) - 1;
	slot.picture = {
		.keyframe = keyframe,
		.picture_index = static_cast<std::uint32_t>(m_frame_number - m_last_keyframe_number),
		.order_hint = static_cast<std::uint32_t>(m_frame_number) & order_hint_mask,
		.target_slot = target_slot,
		.use_reference = !keyframe,
		.reference_slot = reference_slot,
		.reference_picture_index = reference.picture_index,
		.reference_order_hint = reference.order_hint,
		.reference_keyframe = reference.keyframe,
		.rate_changed = m_rate_dirty,
	};

	auto* luma = m_direct_plane_writes ? nullptr : std::bit_cast<directx::ID3D12Resource*>(slot.luma_staging.handle());
	auto* chroma = m_direct_plane_writes ? nullptr : std::bit_cast<directx::ID3D12Resource*>(slot.chroma_staging.handle());
	if (!directx::record_source_release(slot.resources, luma, chroma) || !directx::record_video_encode(m_session, slot.resources, slot.picture)) {
		log::println(log::level::error, log::category::dx12, "video_encoder: failed to record encode of frame {}; dropping it", m_frame_number);
		return;
	}

	auto* graphics = m_device->graphics_queue();
	auto* video = m_device->video_encode_queue();
	directx::execute_command_list(graphics, slot.resources.release_list.get());
	graphics->Signal(m_handoff_fence.get(), ++m_handoff_value);
	video->Wait(m_handoff_fence.get(), m_handoff_value);
	directx::execute_command_list(video, slot.resources.list.get());
	video->Signal(m_encode_fence.get(), ++m_encode_value);

	const auto calibration = directx::calibrate_clock(video);
	slot.calibration = calibration.valid
		? std::optional(gpu::timestamp_calibration{
			.gpu_ticks = calibration.gpu_ticks,
			.host_ticks = calibration.host_ticks,
			.valid_bits_mask = ~std::uint64_t{ 0 },
		})
		: std::nullopt;
	slot.fence_value = m_encode_value;
	slot.timestamp_frame = m_frame_number;
	slot.last_pts = slot.capture_pts;
	slot.submitted = true;
	slot.has_output = true;
	slot.timestamps_pending = true;
	m_rate_dirty = false;

	if (keyframe) {
		m_references = {};
	}
	m_references[target_slot] = {
		.active = true,
		.keyframe = keyframe,
		.picture_index = slot.picture.picture_index,
		.order_hint = slot.picture.order_hint,
	};
	++m_frame_number;
}

auto gse::dx12::video_encoder::read_slot_bitstream(per_frame& slot) -> std::optional<gpu::encoded_unit> {
	if (!slot.has_output) {
		return std::nullopt;
	}
	slot.has_output = false;

	const auto result = directx::read_video_encode_result(m_session, slot.resources, m_regions.data(), m_regions.size());
	if (result.error_flags != 0) {
		log::println(log::level::warning, log::category::dx12, "Video encode reported errors 0x{:x} for a {} frame; dropping it", result.error_flags, slot.picture.keyframe ? "key" : "inter");
		return std::nullopt;
	}
	if (result.written_bytes == 0) {
		return std::nullopt;
	}

	gpu::encoded_unit unit;
	unit.pts = slot.last_pts;
	unit.keyframe = slot.picture.keyframe;
	if (m_codec == gpu::video_codec::av1) {
		unit.bytes = av1_bitstream(slot, result);
	}
	else {
		const auto* begin = reinterpret_cast<const std::byte*>(slot.resources.bitstream_data);
		unit.bytes.assign(begin, begin + std::min(result.written_bytes, m_session.bitstream_size));
	}
	return unit;
}

auto gse::dx12::video_encoder::av1_bitstream(const per_frame& slot, const directx::video_encode_result& result) const -> std::vector<std::byte> {
	const auto& values = result.av1_values;
	const auto& picture = slot.picture;

	video::av1_frame frame{
		.type = picture.keyframe ? video::av1_frame_type::key : video::av1_frame_type::inter,
		.extent = m_encode_extent,
		.render_extent = m_encode_extent,
		.order_hint = picture.order_hint,
		.primary_ref_frame = picture.keyframe ? video::av1_primary_ref_none : static_cast<std::uint32_t>(values.PrimaryRefFrame),
		.refresh_frame_flags = 0xFF,
		.interpolation_filter = m_session.av1.interpolation_filter,
		.tx_mode_select = picture.keyframe ? m_session.av1.tx_mode_select_key : m_session.av1.tx_mode_select_inter,
		.reference_select = values.CompoundPredictionType != 0,
	};
	for (std::size_t i = 0; i < frame.ref_frame_idx.size(); ++i) {
		frame.ref_frame_idx[i] = static_cast<std::uint32_t>(values.ReferenceIndices[i] & 7u);
	}
	frame.ref_order_hint.fill(picture.reference_order_hint);

	const auto& q = values.Quantization;
	frame.quantization = {
		.base_q_idx = static_cast<std::uint32_t>(q.BaseQIndex),
		.y_dc_delta = static_cast<std::int32_t>(q.YDCDeltaQ),
		.u_dc_delta = static_cast<std::int32_t>(q.UDCDeltaQ),
		.u_ac_delta = static_cast<std::int32_t>(q.UACDeltaQ),
		.v_dc_delta = static_cast<std::int32_t>(q.VDCDeltaQ),
		.v_ac_delta = static_cast<std::int32_t>(q.VACDeltaQ),
		.using_qmatrix = q.UsingQMatrix != 0,
		.qm_y = static_cast<std::uint32_t>(q.QMY),
		.qm_u = static_cast<std::uint32_t>(q.QMU),
		.qm_v = static_cast<std::uint32_t>(q.QMV),
		.delta_q_present = values.QuantizationDelta.DeltaQPresent != 0,
		.delta_q_res = static_cast<std::uint32_t>(values.QuantizationDelta.DeltaQRes),
		.delta_lf_present = values.LoopFilterDelta.DeltaLFPresent != 0,
		.delta_lf_res = static_cast<std::uint32_t>(values.LoopFilterDelta.DeltaLFRes),
		.delta_lf_multi = values.LoopFilterDelta.DeltaLFMulti != 0,
	};

	const auto& lf = values.LoopFilter;
	frame.loop_filter.levels = {
		static_cast<std::uint32_t>(lf.LoopFilterLevel[0]),
		static_cast<std::uint32_t>(lf.LoopFilterLevel[1]),
		static_cast<std::uint32_t>(lf.LoopFilterLevelU),
		static_cast<std::uint32_t>(lf.LoopFilterLevelV),
	};
	frame.loop_filter.sharpness = static_cast<std::uint32_t>(lf.LoopFilterSharpnessLevel);
	frame.loop_filter.delta_enabled = lf.LoopFilterDeltaEnabled != 0;
	frame.loop_filter.update_ref_deltas = lf.UpdateRefDelta != 0;
	frame.loop_filter.update_mode_deltas = lf.UpdateModeDelta != 0;
	for (std::size_t i = 0; i < frame.loop_filter.ref_deltas.size(); ++i) {
		frame.loop_filter.ref_deltas[i] = static_cast<std::int32_t>(lf.RefDeltas[i]);
	}
	for (std::size_t i = 0; i < frame.loop_filter.mode_deltas.size(); ++i) {
		frame.loop_filter.mode_deltas[i] = static_cast<std::int32_t>(lf.ModeDeltas[i]);
	}

	const auto& cdef = values.CDEF;
	frame.cdef.damping_minus_3 = static_cast<std::uint32_t>(cdef.CdefDampingMinus3);
	frame.cdef.bits = static_cast<std::uint32_t>(cdef.CdefBits);
	for (std::size_t i = 0; i < frame.cdef.y_primary.size(); ++i) {
		frame.cdef.y_primary[i] = static_cast<std::uint32_t>(cdef.CdefYPriStrength[i]);
		frame.cdef.y_secondary[i] = static_cast<std::uint32_t>(cdef.CdefYSecStrength[i]);
		frame.cdef.uv_primary[i] = static_cast<std::uint32_t>(cdef.CdefUVPriStrength[i]);
		frame.cdef.uv_secondary[i] = static_cast<std::uint32_t>(cdef.CdefUVSecStrength[i]);
	}

	const auto& tiles = result.av1_tiles;
	for (std::uint64_t i = 0; i < tiles.ColCount; ++i) {
		frame.tiles.column_widths_sb.push_back(static_cast<std::uint32_t>(tiles.ColWidths[i]));
	}
	for (std::uint64_t i = 0; i < tiles.RowCount; ++i) {
		frame.tiles.row_heights_sb.push_back(static_cast<std::uint32_t>(tiles.RowHeights[i]));
	}
	frame.tiles.context_update_tile_id = static_cast<std::uint32_t>(tiles.ContextUpdateTileId);

	std::vector<std::span<const std::byte>> tile_data;
	tile_data.reserve(result.region_count);
	for (const auto& region : std::span(m_regions).first(result.region_count)) {
		tile_data.emplace_back(reinterpret_cast<const std::byte*>(slot.resources.bitstream_data) + region.offset, region.size);
	}
	return video::av1_frame_obus(av1_sequence_of(m_session, m_encode_extent), frame, tile_data);
}

auto gse::dx12::video_encoder::publish_encode_timestamps(per_frame& slot) -> void {
	if (!slot.timestamps_pending) {
		return;
	}
	slot.timestamps_pending = false;

	const auto begin_ticks = slot.resources.timestamp_data[0];
	const auto end_ticks = slot.resources.timestamp_data[1];
	if (end_ticks < begin_ticks) {
		return;
	}

	const auto span = static_cast<double>(end_ticks - begin_ticks) * m_timestamp_period_per_tick;
	const auto encode_id = trace_id<"video::encode">();
	profile::ingest_gpu_sample(encode_id, span);
	if (!slot.calibration) {
		return;
	}
	const auto begin = system_clock::from_query_performance_counter(slot.calibration->host_ticks) + static_cast<double>(static_cast<std::int64_t>(begin_ticks - slot.calibration->gpu_ticks)) * m_timestamp_period_per_tick;
	const auto end = begin + span;
	if (begin < time_t<double>{}) {
		return;
	}

	const auto key = (slot.timestamp_frame << 16) | (static_cast<std::uint64_t>(gpu::queue_type::video_encode) << 14);
	trace::begin_async_at(encode_id, key, trace::gpu_video_encode_virtual_tid, time_t<std::uint64_t>(begin));
	trace::end_async_at(encode_id, key, trace::gpu_video_encode_virtual_tid, time_t<std::uint64_t>(end));
}

auto gse::dx12::video_encoder::stream_header() const -> std::span<const std::byte> {
	return m_stream_header;
}

auto gse::dx12::video_encoder::codec() const -> gpu::video_codec {
	return m_codec;
}

auto gse::dx12::video_encoder::extent() const -> vec2u {
	return m_extent;
}

auto gse::dx12::video_encoder::valid() const -> bool {
	return static_cast<bool>(m_session.encoder);
}
