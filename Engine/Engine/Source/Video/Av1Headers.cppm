export module gse.video:av1_headers;

import std;

import gse.math;

import :bit_writer;

export namespace gse::video {
	enum class av1_frame_type : std::uint8_t {
		key = 0,
		inter = 1,
	};

	struct av1_sequence {
		vec2u max_frame_extent;
		std::uint32_t seq_level_idx = 0;
		bool high_tier = false;
		bool use_128x128_superblock = false;
		bool enable_filter_intra = false;
		bool enable_intra_edge_filter = false;
		bool enable_interintra_compound = false;
		bool enable_masked_compound = false;
		bool enable_warped_motion = false;
		bool enable_dual_filter = false;
		bool enable_order_hint = true;
		bool enable_jnt_comp = false;
		bool enable_ref_frame_mvs = false;
		bool screen_content_tools = false;
		std::uint32_t order_hint_bits = 8;
		bool enable_superres = false;
		bool enable_cdef = false;
		bool enable_restoration = false;
		bool full_range = true;
	};

	struct av1_quantization {
		std::uint32_t base_q_idx = 0;
		std::int32_t y_dc_delta = 0;
		std::int32_t u_dc_delta = 0;
		std::int32_t u_ac_delta = 0;
		std::int32_t v_dc_delta = 0;
		std::int32_t v_ac_delta = 0;
		bool using_qmatrix = false;
		std::uint32_t qm_y = 0;
		std::uint32_t qm_u = 0;
		std::uint32_t qm_v = 0;
		bool delta_q_present = false;
		std::uint32_t delta_q_res = 0;
		bool delta_lf_present = false;
		std::uint32_t delta_lf_res = 0;
		bool delta_lf_multi = false;
	};

	struct av1_segmentation {
		bool enabled = false;
		bool update_map = false;
		bool temporal_update = false;
		bool update_data = false;
		std::array<std::uint8_t, 8> enabled_features{};
		std::array<std::array<std::int32_t, 8>, 8> feature_values{};
	};

	struct av1_loop_filter {
		std::array<std::uint32_t, 4> levels{};
		std::uint32_t sharpness = 0;
		bool delta_enabled = false;
		bool update_ref_deltas = false;
		std::array<std::int32_t, 8> ref_deltas{};
		bool update_mode_deltas = false;
		std::array<std::int32_t, 2> mode_deltas{};
	};

	struct av1_cdef {
		std::uint32_t damping_minus_3 = 0;
		std::uint32_t bits = 0;
		std::array<std::uint32_t, 8> y_primary{};
		std::array<std::uint32_t, 8> y_secondary{};
		std::array<std::uint32_t, 8> uv_primary{};
		std::array<std::uint32_t, 8> uv_secondary{};
	};

	struct av1_tile_layout {
		std::vector<std::uint32_t> column_widths_sb;
		std::vector<std::uint32_t> row_heights_sb;
		std::uint32_t context_update_tile_id = 0;
	};

	struct av1_frame {
		av1_frame_type type = av1_frame_type::key;
		vec2u extent;
		vec2u render_extent;
		std::uint32_t order_hint = 0;
		std::uint32_t primary_ref_frame = 7;
		std::uint32_t refresh_frame_flags = 0xFF;
		std::array<std::uint32_t, 7> ref_frame_idx{};
		std::array<std::uint32_t, 8> ref_order_hint{};
		bool disable_cdf_update = false;
		bool disable_frame_end_update_cdf = false;
		bool allow_intrabc = false;
		bool allow_high_precision_mv = false;
		std::uint32_t interpolation_filter = 0;
		bool is_motion_mode_switchable = false;
		bool use_ref_frame_mvs = false;
		bool tx_mode_select = true;
		bool reference_select = false;
		bool skip_mode_present = false;
		bool allow_warped_motion = false;
		bool reduced_tx_set = false;
		std::array<std::uint32_t, 3> restoration_types{};
		std::uint32_t restoration_unit_shift = 0;
		std::uint32_t restoration_unit_extra_shift = 0;
		std::uint32_t restoration_uv_shift = 0;
		av1_quantization quantization;
		av1_segmentation segmentation;
		av1_loop_filter loop_filter;
		av1_cdef cdef;
		av1_tile_layout tiles;
	};

	constexpr std::uint8_t av1_obu_sequence_header = 1;
	constexpr std::uint8_t av1_obu_frame_header = 3;
	constexpr std::uint8_t av1_obu_tile_group = 4;
	constexpr std::uint32_t av1_primary_ref_none = 7;
	constexpr std::uint32_t av1_tile_size_bytes = 4;

	[[nodiscard]] auto av1_sequence_header_obu(
		const av1_sequence& sequence
	) -> std::vector<std::byte>;

	[[nodiscard]] auto av1_frame_obus(
		const av1_sequence& sequence,
		const av1_frame& frame,
		std::span<const std::span<const std::byte>> tiles
	) -> std::vector<std::byte>;
}

namespace gse::video {
	constexpr std::uint32_t max_tile_width = 4096;
	constexpr std::uint32_t max_tile_area = 4096 * 2304;
	constexpr std::uint32_t max_tile_cols = 64;
	constexpr std::uint32_t max_tile_rows = 64;
	constexpr std::uint32_t av1_bt709 = 1;
	constexpr std::array<std::uint32_t, 8> segmentation_feature_bits = { 8, 6, 6, 6, 6, 3, 0, 0 };
	constexpr std::array<bool, 8> segmentation_feature_signed = { true, true, true, true, true, false, false, false };

	struct superblock_grid {
		std::uint32_t columns = 0;
		std::uint32_t rows = 0;
		std::uint32_t size_log2 = 0;
	};

	[[nodiscard]] auto tile_log2(
		std::uint32_t block_size,
		std::uint32_t target
	) -> std::uint32_t;

	[[nodiscard]] auto superblocks_of(
		const av1_sequence& sequence,
		vec2u extent
	) -> superblock_grid;

	[[nodiscard]] auto relative_distance(
		const av1_sequence& sequence,
		std::uint32_t a,
		std::uint32_t b
	) -> std::int32_t;

	[[nodiscard]] auto coded_lossless(
		const av1_frame& frame
	) -> bool;

	[[nodiscard]] auto skip_mode_allowed(
		const av1_sequence& sequence,
		const av1_frame& frame
	) -> bool;

	auto write_delta_q(
		bit_writer& w,
		std::int32_t delta
	) -> void;

	auto write_frame_size(
		bit_writer& w,
		const av1_sequence& sequence,
		const av1_frame& frame
	) -> void;

	auto write_tile_info(
		bit_writer& w,
		const av1_sequence& sequence,
		const av1_frame& frame
	) -> void;

	auto write_quantization(
		bit_writer& w,
		const av1_frame& frame
	) -> void;

	auto write_segmentation(
		bit_writer& w,
		const av1_frame& frame
	) -> void;

	auto write_loop_filter(
		bit_writer& w,
		const av1_frame& frame
	) -> void;

	auto write_cdef(
		bit_writer& w,
		const av1_frame& frame
	) -> void;

	auto write_restoration(
		bit_writer& w,
		const av1_sequence& sequence,
		const av1_frame& frame
	) -> void;

	[[nodiscard]] auto av1_uncompressed_header(
		const av1_sequence& sequence,
		const av1_frame& frame
	) -> std::vector<std::byte>;

	[[nodiscard]] auto av1_tile_group(
		std::span<const std::span<const std::byte>> tiles
	) -> std::vector<std::byte>;
}

auto gse::video::av1_sequence_header_obu(const av1_sequence& sequence) -> std::vector<std::byte> {
	const auto width_bits = std::max<std::uint32_t>(static_cast<std::uint32_t>(std::bit_width(sequence.max_frame_extent.x() - 1)), 1);
	const auto height_bits = std::max<std::uint32_t>(static_cast<std::uint32_t>(std::bit_width(sequence.max_frame_extent.y() - 1)), 1);

	bit_writer w;
	w.bits(3, 0);
	w.flag(false);
	w.flag(false);
	w.flag(false);
	w.flag(false);
	w.bits(5, 0);
	w.bits(12, 0);
	w.bits(5, sequence.seq_level_idx);
	if (sequence.seq_level_idx > 7) {
		w.flag(sequence.high_tier);
	}
	w.bits(4, width_bits - 1);
	w.bits(4, height_bits - 1);
	w.bits(width_bits, sequence.max_frame_extent.x() - 1);
	w.bits(height_bits, sequence.max_frame_extent.y() - 1);
	w.flag(false);
	w.flag(sequence.use_128x128_superblock);
	w.flag(sequence.enable_filter_intra);
	w.flag(sequence.enable_intra_edge_filter);
	w.flag(sequence.enable_interintra_compound);
	w.flag(sequence.enable_masked_compound);
	w.flag(sequence.enable_warped_motion);
	w.flag(sequence.enable_dual_filter);
	w.flag(sequence.enable_order_hint);
	if (sequence.enable_order_hint) {
		w.flag(sequence.enable_jnt_comp);
		w.flag(sequence.enable_ref_frame_mvs);
	}
	w.flag(false);
	w.flag(sequence.screen_content_tools);
	if (sequence.screen_content_tools) {
		w.flag(false);
		w.flag(false);
	}
	if (sequence.enable_order_hint) {
		w.bits(3, sequence.order_hint_bits - 1);
	}
	w.flag(sequence.enable_superres);
	w.flag(sequence.enable_cdef);
	w.flag(sequence.enable_restoration);
	w.flag(false);
	w.flag(false);
	w.flag(true);
	w.bits(8, av1_bt709);
	w.bits(8, av1_bt709);
	w.bits(8, av1_bt709);
	w.flag(sequence.full_range);
	w.bits(2, 0);
	w.flag(true);
	w.flag(false);
	w.trailing_bits();

	std::vector<std::byte> out;
	append_obu(out, av1_obu_sequence_header, w.take());
	return out;
}

auto gse::video::av1_frame_obus(const av1_sequence& sequence, const av1_frame& frame, const std::span<const std::span<const std::byte>> tiles) -> std::vector<std::byte> {
	std::vector<std::byte> out;
	append_obu(out, av1_obu_frame_header, av1_uncompressed_header(sequence, frame));
	append_obu(out, av1_obu_tile_group, av1_tile_group(tiles));
	return out;
}

auto gse::video::tile_log2(const std::uint32_t block_size, const std::uint32_t target) -> std::uint32_t {
	std::uint32_t k = 0;
	while ((block_size << k) < target) {
		++k;
	}
	return k;
}

auto gse::video::superblocks_of(const av1_sequence& sequence, const vec2u extent) -> superblock_grid {
	const auto mi_columns = 2 * ((extent.x() + 7) >> 3);
	const auto mi_rows = 2 * ((extent.y() + 7) >> 3);
	const std::uint32_t shift = sequence.use_128x128_superblock ? 5 : 4;
	return {
		.columns = (mi_columns + (1u << shift) - 1) >> shift,
		.rows = (mi_rows + (1u << shift) - 1) >> shift,
		.size_log2 = shift + 2,
	};
}

auto gse::video::relative_distance(const av1_sequence& sequence, const std::uint32_t a, const std::uint32_t b) -> std::int32_t {
	if (!sequence.enable_order_hint) {
		return 0;
	}
	const auto difference = static_cast<std::int32_t>(a) - static_cast<std::int32_t>(b);
	const std::int32_t m = 1 << (sequence.order_hint_bits - 1);
	return (difference & (m - 1)) - (difference & m);
}

auto gse::video::coded_lossless(const av1_frame& frame) -> bool {
	const auto& q = frame.quantization;
	if (q.y_dc_delta != 0 || q.u_dc_delta != 0 || q.u_ac_delta != 0 || q.v_dc_delta != 0 || q.v_ac_delta != 0) {
		return false;
	}
	const auto& seg = frame.segmentation;
	if (!seg.enabled) {
		return q.base_q_idx == 0;
	}
	for (std::size_t segment = 0; segment < seg.enabled_features.size(); ++segment) {
		const bool alt_q = (seg.enabled_features[segment] & 1u) != 0;
		const auto index = alt_q ? std::clamp(static_cast<std::int32_t>(q.base_q_idx) + seg.feature_values[segment][0], 0, 255) : static_cast<std::int32_t>(q.base_q_idx);
		if (index != 0) {
			return false;
		}
	}
	return true;
}

auto gse::video::skip_mode_allowed(const av1_sequence& sequence, const av1_frame& frame) -> bool {
	if (frame.type == av1_frame_type::key || !frame.reference_select || !sequence.enable_order_hint) {
		return false;
	}

	std::optional<std::uint32_t> forward;
	std::optional<std::uint32_t> backward;
	for (const auto index : frame.ref_frame_idx) {
		const auto hint = frame.ref_order_hint[index];
		if (relative_distance(sequence, hint, frame.order_hint) < 0) {
			if (!forward || relative_distance(sequence, hint, *forward) > 0) {
				forward = hint;
			}
		}
		else if (relative_distance(sequence, hint, frame.order_hint) > 0) {
			if (!backward || relative_distance(sequence, hint, *backward) < 0) {
				backward = hint;
			}
		}
	}

	if (!forward) {
		return false;
	}
	if (backward) {
		return true;
	}
	return std::ranges::any_of(frame.ref_frame_idx, [&](const std::uint32_t index) {
		return relative_distance(sequence, frame.ref_order_hint[index], *forward) < 0;
	});
}

auto gse::video::write_delta_q(bit_writer& w, const std::int32_t delta) -> void {
	w.flag(delta != 0);
	if (delta != 0) {
		w.su(7, delta);
	}
}

auto gse::video::write_frame_size(bit_writer& w, const av1_sequence& sequence, const av1_frame& frame) -> void {
	if (sequence.enable_superres) {
		w.flag(false);
	}
	const bool render_differs = frame.render_extent != frame.extent;
	w.flag(render_differs);
	if (render_differs) {
		w.bits(16, frame.render_extent.x() - 1);
		w.bits(16, frame.render_extent.y() - 1);
	}
}

auto gse::video::write_tile_info(bit_writer& w, const av1_sequence& sequence, const av1_frame& frame) -> void {
	const auto grid = superblocks_of(sequence, frame.extent);
	const std::uint32_t max_tile_width_sb = max_tile_width >> grid.size_log2;
	const std::uint32_t area_limit_sb = max_tile_area >> (2 * grid.size_log2);
	const auto min_log2_tiles = std::max(tile_log2(max_tile_width_sb, grid.columns), tile_log2(area_limit_sb, grid.rows * grid.columns));

	w.flag(false);

	std::uint32_t remaining = grid.columns;
	std::uint32_t widest = 0;
	for (const auto width : frame.tiles.column_widths_sb) {
		w.ns(std::min(remaining, max_tile_width_sb), width - 1);
		widest = std::max(widest, width);
		remaining -= width;
	}

	const auto max_tile_area_sb = min_log2_tiles > 0 ? (grid.rows * grid.columns) >> (min_log2_tiles + 1) : grid.rows * grid.columns;
	const auto max_tile_height_sb = std::max<std::uint32_t>(max_tile_area_sb / widest, 1);
	remaining = grid.rows;
	for (const auto height : frame.tiles.row_heights_sb) {
		w.ns(std::min(remaining, max_tile_height_sb), height - 1);
		remaining -= height;
	}

	const auto columns_log2 = tile_log2(1, static_cast<std::uint32_t>(frame.tiles.column_widths_sb.size()));
	const auto rows_log2 = tile_log2(1, static_cast<std::uint32_t>(frame.tiles.row_heights_sb.size()));
	if (columns_log2 > 0 || rows_log2 > 0) {
		w.bits(columns_log2 + rows_log2, frame.tiles.context_update_tile_id);
		w.bits(2, av1_tile_size_bytes - 1);
	}
}

auto gse::video::write_quantization(bit_writer& w, const av1_frame& frame) -> void {
	const auto& q = frame.quantization;
	w.bits(8, q.base_q_idx);
	write_delta_q(w, q.y_dc_delta);
	const bool differs = q.u_dc_delta != q.v_dc_delta || q.u_ac_delta != q.v_ac_delta;
	w.flag(differs);
	write_delta_q(w, q.u_dc_delta);
	write_delta_q(w, q.u_ac_delta);
	if (differs) {
		write_delta_q(w, q.v_dc_delta);
		write_delta_q(w, q.v_ac_delta);
	}
	w.flag(q.using_qmatrix);
	if (q.using_qmatrix) {
		w.bits(4, q.qm_y);
		w.bits(4, q.qm_u);
		w.bits(4, q.qm_v);
	}
}

auto gse::video::write_segmentation(bit_writer& w, const av1_frame& frame) -> void {
	const auto& seg = frame.segmentation;
	w.flag(seg.enabled);
	if (!seg.enabled) {
		return;
	}
	bool update_data = true;
	if (frame.primary_ref_frame != av1_primary_ref_none) {
		w.flag(seg.update_map);
		if (seg.update_map) {
			w.flag(seg.temporal_update);
		}
		w.flag(seg.update_data);
		update_data = seg.update_data;
	}
	if (!update_data) {
		return;
	}
	for (std::size_t segment = 0; segment < seg.enabled_features.size(); ++segment) {
		for (std::size_t feature = 0; feature < segmentation_feature_bits.size(); ++feature) {
			const bool enabled = (seg.enabled_features[segment] & (1u << feature)) != 0;
			w.flag(enabled);
			if (!enabled) {
				continue;
			}
			const auto value = seg.feature_values[segment][feature];
			if (segmentation_feature_signed[feature]) {
				w.su(1 + segmentation_feature_bits[feature], value);
			}
			else {
				w.bits(segmentation_feature_bits[feature], static_cast<std::uint32_t>(value));
			}
		}
	}
}

auto gse::video::write_loop_filter(bit_writer& w, const av1_frame& frame) -> void {
	const auto& lf = frame.loop_filter;
	w.bits(6, lf.levels[0]);
	w.bits(6, lf.levels[1]);
	if (lf.levels[0] != 0 || lf.levels[1] != 0) {
		w.bits(6, lf.levels[2]);
		w.bits(6, lf.levels[3]);
	}
	w.bits(3, lf.sharpness);
	w.flag(lf.delta_enabled);
	if (!lf.delta_enabled) {
		return;
	}
	const bool update = lf.update_ref_deltas || lf.update_mode_deltas;
	w.flag(update);
	if (!update) {
		return;
	}
	for (const auto delta : lf.ref_deltas) {
		w.flag(lf.update_ref_deltas);
		if (lf.update_ref_deltas) {
			w.su(7, delta);
		}
	}
	for (const auto delta : lf.mode_deltas) {
		w.flag(lf.update_mode_deltas);
		if (lf.update_mode_deltas) {
			w.su(7, delta);
		}
	}
}

auto gse::video::write_cdef(bit_writer& w, const av1_frame& frame) -> void {
	const auto& cdef = frame.cdef;
	w.bits(2, cdef.damping_minus_3);
	w.bits(2, cdef.bits);
	for (std::uint32_t i = 0; i < (1u << cdef.bits); ++i) {
		w.bits(4, cdef.y_primary[i]);
		w.bits(2, cdef.y_secondary[i]);
		w.bits(4, cdef.uv_primary[i]);
		w.bits(2, cdef.uv_secondary[i]);
	}
}

auto gse::video::write_restoration(bit_writer& w, const av1_sequence& sequence, const av1_frame& frame) -> void {
	bool uses_restoration = false;
	bool uses_chroma_restoration = false;
	for (std::size_t plane = 0; plane < frame.restoration_types.size(); ++plane) {
		w.bits(2, frame.restoration_types[plane]);
		if (frame.restoration_types[plane] != 0) {
			uses_restoration = true;
			uses_chroma_restoration = uses_chroma_restoration || plane > 0;
		}
	}
	if (!uses_restoration) {
		return;
	}
	w.bits(1, frame.restoration_unit_shift);
	if (!sequence.use_128x128_superblock && frame.restoration_unit_shift != 0) {
		w.bits(1, frame.restoration_unit_extra_shift);
	}
	if (uses_chroma_restoration) {
		w.bits(1, frame.restoration_uv_shift);
	}
}

auto gse::video::av1_uncompressed_header(const av1_sequence& sequence, const av1_frame& frame) -> std::vector<std::byte> {
	const bool intra = frame.type == av1_frame_type::key;
	const bool lossless = coded_lossless(frame);

	bit_writer w;
	w.flag(false);
	w.bits(2, static_cast<std::uint32_t>(frame.type));
	w.flag(true);
	if (!intra) {
		w.flag(false);
	}
	w.flag(frame.disable_cdf_update);
	w.flag(false);
	if (sequence.enable_order_hint) {
		w.bits(sequence.order_hint_bits, frame.order_hint);
	}
	if (!intra) {
		w.bits(3, frame.primary_ref_frame);
		w.bits(8, frame.refresh_frame_flags);
	}

	if (intra) {
		write_frame_size(w, sequence, frame);
		if (sequence.screen_content_tools) {
			w.flag(frame.allow_intrabc);
		}
	}
	else {
		if (sequence.enable_order_hint) {
			w.flag(false);
		}
		for (const auto index : frame.ref_frame_idx) {
			w.bits(3, index);
		}
		write_frame_size(w, sequence, frame);
		w.flag(frame.allow_high_precision_mv);
		constexpr std::uint32_t switchable_filter = 4;
		w.flag(frame.interpolation_filter == switchable_filter);
		if (frame.interpolation_filter != switchable_filter) {
			w.bits(2, frame.interpolation_filter);
		}
		w.flag(frame.is_motion_mode_switchable);
		if (sequence.enable_ref_frame_mvs) {
			w.flag(frame.use_ref_frame_mvs);
		}
	}

	if (!frame.disable_cdf_update) {
		w.flag(frame.disable_frame_end_update_cdf);
	}

	write_tile_info(w, sequence, frame);
	write_quantization(w, frame);
	write_segmentation(w, frame);

	const auto& q = frame.quantization;
	if (q.base_q_idx > 0) {
		w.flag(q.delta_q_present);
	}
	if (q.delta_q_present) {
		w.bits(2, q.delta_q_res);
		if (!frame.allow_intrabc) {
			w.flag(q.delta_lf_present);
			if (q.delta_lf_present) {
				w.bits(2, q.delta_lf_res);
				w.flag(q.delta_lf_multi);
			}
		}
	}

	if (!lossless && !frame.allow_intrabc) {
		write_loop_filter(w, frame);
		if (sequence.enable_cdef) {
			write_cdef(w, frame);
		}
		if (sequence.enable_restoration) {
			write_restoration(w, sequence, frame);
		}
	}
	if (!lossless) {
		w.flag(frame.tx_mode_select);
	}
	if (!intra) {
		w.flag(frame.reference_select);
	}
	if (skip_mode_allowed(sequence, frame)) {
		w.flag(frame.skip_mode_present);
	}
	if (!intra && sequence.enable_warped_motion) {
		w.flag(frame.allow_warped_motion);
	}
	w.flag(frame.reduced_tx_set);
	if (!intra) {
		for (std::uint32_t reference = 0; reference < frame.ref_frame_idx.size(); ++reference) {
			w.flag(false);
		}
	}
	w.trailing_bits();
	return w.take();
}

auto gse::video::av1_tile_group(const std::span<const std::span<const std::byte>> tiles) -> std::vector<std::byte> {
	bit_writer prefix;
	if (tiles.size() > 1) {
		prefix.flag(false);
	}
	auto payload = prefix.take();
	for (std::size_t i = 0; i < tiles.size(); ++i) {
		if (i + 1 < tiles.size()) {
			bit_writer size;
			size.le(av1_tile_size_bytes, tiles[i].size() - 1);
			const auto bytes = size.take();
			payload.insert(payload.end(), bytes.begin(), bytes.end());
		}
		payload.insert(payload.end(), tiles[i].begin(), tiles[i].end());
	}
	return payload;
}
