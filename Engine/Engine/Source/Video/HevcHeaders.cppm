export module gse.video:hevc_headers;

import std;

import gse.math;

import :bit_writer;

export namespace gse::video {
	struct hevc_sequence {
		vec2u picture_extent;
		vec2u coded_extent;
		std::uint32_t level_idc = 0;
		bool high_tier = false;
		std::uint32_t log2_min_coding_block = 3;
		std::uint32_t log2_max_coding_block = 5;
		std::uint32_t log2_min_transform_block = 2;
		std::uint32_t log2_max_transform_block = 5;
		std::uint32_t max_transform_hierarchy_depth_inter = 0;
		std::uint32_t max_transform_hierarchy_depth_intra = 0;
		bool asymmetric_motion_partitions = false;
		bool sample_adaptive_offset = false;
		bool long_term_references = false;
		bool transform_skip = false;
		bool constrained_intra_prediction = false;
		bool loop_filter_across_slices = true;
		std::uint32_t log2_max_pic_order_cnt_lsb = 8;
		std::uint32_t max_dec_pic_buffering = 2;
		bool full_range = true;
	};

	constexpr std::uint8_t hevc_nal_vps = 32;
	constexpr std::uint8_t hevc_nal_sps = 33;
	constexpr std::uint8_t hevc_nal_pps = 34;

	[[nodiscard]] auto hevc_parameter_sets(
		const hevc_sequence& sequence
	) -> std::vector<std::byte>;
}

namespace gse::video {
	constexpr std::uint32_t hevc_main_profile_idc = 1;
	constexpr std::uint32_t video_format_unspecified = 5;
	constexpr std::uint32_t hevc_bt709 = 1;
	constexpr std::uint32_t chroma_subsampling = 2;

	auto write_profile_tier_level(
		bit_writer& w,
		const hevc_sequence& sequence
	) -> void;

	auto write_sub_layer_ordering(
		bit_writer& w,
		const hevc_sequence& sequence
	) -> void;

	[[nodiscard]] auto hevc_vps(
		const hevc_sequence& sequence
	) -> std::vector<std::byte>;

	[[nodiscard]] auto hevc_sps(
		const hevc_sequence& sequence
	) -> std::vector<std::byte>;

	[[nodiscard]] auto hevc_pps(
		const hevc_sequence& sequence
	) -> std::vector<std::byte>;
}

auto gse::video::hevc_parameter_sets(const hevc_sequence& sequence) -> std::vector<std::byte> {
	std::vector<std::byte> out;
	append_annex_b_nal(out, hevc_nal_vps, hevc_vps(sequence));
	append_annex_b_nal(out, hevc_nal_sps, hevc_sps(sequence));
	append_annex_b_nal(out, hevc_nal_pps, hevc_pps(sequence));
	return out;
}

auto gse::video::write_profile_tier_level(bit_writer& w, const hevc_sequence& sequence) -> void {
	w.bits(2, 0);
	w.flag(sequence.high_tier);
	w.bits(5, hevc_main_profile_idc);
	for (std::uint32_t j = 0; j < 32; ++j) {
		w.flag(j == hevc_main_profile_idc);
	}
	w.flag(true);
	w.flag(false);
	w.flag(true);
	w.flag(true);
	w.bits(43, 0);
	w.flag(false);
	w.bits(8, sequence.level_idc);
}

auto gse::video::write_sub_layer_ordering(bit_writer& w, const hevc_sequence& sequence) -> void {
	w.flag(false);
	w.ue(sequence.max_dec_pic_buffering - 1);
	w.ue(0);
	w.ue(0);
}

auto gse::video::hevc_vps(const hevc_sequence& sequence) -> std::vector<std::byte> {
	bit_writer w;
	w.bits(4, 0);
	w.bits(2, 3);
	w.bits(6, 0);
	w.bits(3, 0);
	w.flag(true);
	w.bits(16, 0xFFFF);
	write_profile_tier_level(w, sequence);
	write_sub_layer_ordering(w, sequence);
	w.bits(6, 0);
	w.ue(0);
	w.flag(false);
	w.flag(false);
	w.trailing_bits();
	return w.take();
}

auto gse::video::hevc_sps(const hevc_sequence& sequence) -> std::vector<std::byte> {
	const auto crop = (sequence.coded_extent - sequence.picture_extent) / chroma_subsampling;
	const bool cropped = crop.x() != 0 || crop.y() != 0;

	bit_writer w;
	w.bits(4, 0);
	w.bits(3, 0);
	w.flag(true);
	write_profile_tier_level(w, sequence);
	w.ue(0);
	w.ue(1);
	w.ue(sequence.coded_extent.x());
	w.ue(sequence.coded_extent.y());
	w.flag(cropped);
	if (cropped) {
		w.ue(0);
		w.ue(crop.x());
		w.ue(0);
		w.ue(crop.y());
	}
	w.ue(0);
	w.ue(0);
	w.ue(sequence.log2_max_pic_order_cnt_lsb - 4);
	write_sub_layer_ordering(w, sequence);
	w.ue(sequence.log2_min_coding_block - 3);
	w.ue(sequence.log2_max_coding_block - sequence.log2_min_coding_block);
	w.ue(sequence.log2_min_transform_block - 2);
	w.ue(sequence.log2_max_transform_block - sequence.log2_min_transform_block);
	w.ue(sequence.max_transform_hierarchy_depth_inter);
	w.ue(sequence.max_transform_hierarchy_depth_intra);
	w.flag(false);
	w.flag(sequence.asymmetric_motion_partitions);
	w.flag(sequence.sample_adaptive_offset);
	w.flag(false);
	w.ue(0);
	w.flag(sequence.long_term_references);
	if (sequence.long_term_references) {
		w.ue(0);
	}
	w.flag(false);
	w.flag(false);
	w.flag(true);
	w.flag(false);
	w.flag(false);
	w.flag(true);
	w.bits(3, video_format_unspecified);
	w.flag(sequence.full_range);
	w.flag(true);
	w.bits(8, hevc_bt709);
	w.bits(8, hevc_bt709);
	w.bits(8, hevc_bt709);
	w.flag(false);
	w.flag(false);
	w.flag(false);
	w.flag(false);
	w.flag(false);
	w.flag(false);
	w.flag(false);
	w.flag(false);
	w.trailing_bits();
	return w.take();
}

auto gse::video::hevc_pps(const hevc_sequence& sequence) -> std::vector<std::byte> {
	bit_writer w;
	w.ue(0);
	w.ue(0);
	w.flag(false);
	w.flag(false);
	w.bits(3, 0);
	w.flag(false);
	w.flag(true);
	w.ue(0);
	w.ue(0);
	w.se(0);
	w.flag(sequence.constrained_intra_prediction);
	w.flag(sequence.transform_skip);
	w.flag(true);
	w.ue(0);
	w.se(0);
	w.se(0);
	w.flag(true);
	w.flag(false);
	w.flag(false);
	w.flag(false);
	w.flag(false);
	w.flag(false);
	w.flag(sequence.loop_filter_across_slices);
	w.flag(true);
	w.flag(false);
	w.flag(false);
	w.se(0);
	w.se(0);
	w.flag(false);
	w.flag(sequence.long_term_references);
	w.ue(0);
	w.flag(false);
	w.flag(false);
	w.trailing_bits();
	return w.take();
}
