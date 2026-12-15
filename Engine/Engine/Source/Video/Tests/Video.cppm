export module gse.tests.video;

import std;

import gse.math;
import gse.test;
import gse.video;

export namespace gse::tests::video {
	[[= test::unit{ .tags = "video" }]]
	auto exp_golomb_codes_match_the_spec_table(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "video" }]]
	auto non_symmetric_codes_round_trip(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "video" }]]
	auto annex_b_payload_gets_emulation_prevention(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "video" }]]
	auto leb128_matches_known_encodings(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "video" }]]
	auto hevc_parameter_sets_carry_the_picture_size(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "video" }]]
	auto av1_sequence_header_carries_profile_level_and_size(
		test::context& ctx
	) -> void;

	[[= test::unit{ .tags = "video" }]]
	auto av1_tile_group_prefixes_every_tile_but_the_last(
		test::context& ctx
	) -> void;
}

namespace gse::tests::video {
	class bit_reader {
	public:
		explicit bit_reader(
			std::span<const std::byte> bytes
		);

		[[nodiscard]] auto bits(
			std::uint32_t count
		) -> std::uint64_t;

		[[nodiscard]] auto ue() -> std::uint32_t;

		[[nodiscard]] auto ns(
			std::uint32_t range
		) -> std::uint32_t;

	private:
		std::span<const std::byte> m_bytes;
		std::size_t m_position = 0;
	};

	[[nodiscard]] auto strip_emulation_prevention(
		std::span<const std::byte> payload
	) -> std::vector<std::byte>;

	[[nodiscard]] auto nal_payloads(
		std::span<const std::byte> stream
	) -> std::vector<std::vector<std::byte>>;

	[[nodiscard]] auto bytes_of(
		std::initializer_list<std::uint8_t> values
	) -> std::vector<std::byte>;
}

gse::tests::video::bit_reader::bit_reader(const std::span<const std::byte> bytes) : m_bytes(bytes) {}

auto gse::tests::video::bit_reader::bits(const std::uint32_t count) -> std::uint64_t {
	std::uint64_t value = 0;
	for (std::uint32_t i = 0; i < count; ++i) {
		const auto byte = static_cast<std::uint8_t>(m_bytes[m_position / 8]);
		value = (value << 1) | ((byte >> (7 - m_position % 8)) & 1u);
		++m_position;
	}
	return value;
}

auto gse::tests::video::bit_reader::ue() -> std::uint32_t {
	std::uint32_t leading_zeros = 0;
	while (bits(1) == 0) {
		++leading_zeros;
	}
	return static_cast<std::uint32_t>((std::uint64_t{ 1 } << leading_zeros) - 1 + bits(leading_zeros));
}

auto gse::tests::video::bit_reader::ns(const std::uint32_t range) -> std::uint32_t {
	const auto width = static_cast<std::uint32_t>(std::bit_width(range));
	const std::uint32_t threshold = (1u << width) - range;
	const auto value = static_cast<std::uint32_t>(bits(width - 1));
	if (value < threshold) {
		return value;
	}
	return (value << 1) - threshold + static_cast<std::uint32_t>(bits(1));
}

auto gse::tests::video::strip_emulation_prevention(const std::span<const std::byte> payload) -> std::vector<std::byte> {
	std::vector<std::byte> out;
	std::uint32_t zero_run = 0;
	for (const auto byte : payload) {
		if (zero_run >= 2 && byte == std::byte{ 0x03 }) {
			zero_run = 0;
			continue;
		}
		out.push_back(byte);
		zero_run = byte == std::byte{ 0x00 } ? zero_run + 1 : 0;
	}
	return out;
}

auto gse::tests::video::nal_payloads(const std::span<const std::byte> stream) -> std::vector<std::vector<std::byte>> {
	std::vector<std::size_t> starts;
	for (std::size_t i = 0; i + 3 < stream.size(); ++i) {
		if (stream[i] == std::byte{ 0 } && stream[i + 1] == std::byte{ 0 } && stream[i + 2] == std::byte{ 0 } && stream[i + 3] == std::byte{ 1 }) {
			starts.push_back(i + 4);
		}
	}
	std::vector<std::vector<std::byte>> out;
	for (std::size_t i = 0; i < starts.size(); ++i) {
		const auto end = i + 1 < starts.size() ? starts[i + 1] - 4 : stream.size();
		out.emplace_back(stream.begin() + static_cast<std::ptrdiff_t>(starts[i]), stream.begin() + static_cast<std::ptrdiff_t>(end));
	}
	return out;
}

auto gse::tests::video::bytes_of(const std::initializer_list<std::uint8_t> values) -> std::vector<std::byte> {
	std::vector<std::byte> out;
	for (const auto value : values) {
		out.push_back(std::byte{ value });
	}
	return out;
}

auto gse::tests::video::exp_golomb_codes_match_the_spec_table(test::context& ctx) -> void {
	gse::video::bit_writer w;
	w.ue(0);
	w.ue(1);
	w.ue(2);
	w.ue(3);
	w.se(1);
	w.se(-1);
	ctx.expect_eq(w.bit_count(), std::uint64_t{ 1 + 3 + 3 + 5 + 3 + 3 });
	ctx.expect(w.take() == bytes_of({ 0b1010'0110, 0b0100'0100, 0b1100'0000 }));
}

auto gse::tests::video::non_symmetric_codes_round_trip(test::context& ctx) -> void {
	for (const std::uint32_t range : { 1u, 2u, 3u, 5u, 7u, 30u, 64u }) {
		gse::video::bit_writer w;
		for (std::uint32_t value = 0; value < range; ++value) {
			w.ns(range, value);
		}
		const auto bytes = w.take();
		bit_reader r(bytes);
		for (std::uint32_t value = 0; value < range; ++value) {
			ctx.expect_eq(r.ns(range), value);
		}
	}
}

auto gse::tests::video::annex_b_payload_gets_emulation_prevention(test::context& ctx) -> void {
	std::vector<std::byte> out;
	const auto rbsp = bytes_of({ 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x03, 0x80 });
	gse::video::append_annex_b_nal(out, gse::video::hevc_nal_sps, rbsp);
	ctx.expect(out == bytes_of({ 0x00, 0x00, 0x00, 0x01, 0x42, 0x01, 0x00, 0x00, 0x03, 0x01, 0x00, 0x00, 0x03, 0x00, 0x00, 0x03, 0x00, 0x03, 0x80 }));
	const auto payload = std::span<const std::byte>(out).subspan(6);
	ctx.expect(strip_emulation_prevention(payload) == rbsp);
}

auto gse::tests::video::leb128_matches_known_encodings(test::context& ctx) -> void {
	std::vector<std::byte> out;
	gse::video::append_leb128(out, 0);
	gse::video::append_leb128(out, 127);
	gse::video::append_leb128(out, 300);
	ctx.expect(out == bytes_of({ 0x00, 0x7F, 0xAC, 0x02 }));
}

auto gse::tests::video::hevc_parameter_sets_carry_the_picture_size(test::context& ctx) -> void {
	const gse::video::hevc_sequence sequence{
		.picture_extent = { 1918, 1080 },
		.coded_extent = { 1920, 1088 },
		.level_idc = 123,
	};
	const auto stream = gse::video::hevc_parameter_sets(sequence);
	const auto nals = nal_payloads(stream);
	if (!ctx.expect_eq(nals.size(), std::size_t{ 3 })) {
		return;
	}

	ctx.expect_eq(static_cast<std::uint32_t>(nals[0][0]) >> 1, std::uint32_t{ gse::video::hevc_nal_vps });
	ctx.expect_eq(static_cast<std::uint32_t>(nals[1][0]) >> 1, std::uint32_t{ gse::video::hevc_nal_sps });
	ctx.expect_eq(static_cast<std::uint32_t>(nals[2][0]) >> 1, std::uint32_t{ gse::video::hevc_nal_pps });

	const auto sps = strip_emulation_prevention(std::span<const std::byte>(nals[1]).subspan(2));
	bit_reader r(sps);
	ctx.expect_eq(r.bits(4), std::uint64_t{ 0 });
	ctx.expect_eq(r.bits(3), std::uint64_t{ 0 });
	ctx.expect_eq(r.bits(1), std::uint64_t{ 1 });
	ctx.expect_eq(r.bits(8), std::uint64_t{ 1 });
	(void)r.bits(32 + 4 + 43 + 1);
	ctx.expect_eq(r.bits(8), std::uint64_t{ 123 });
	ctx.expect_eq(r.ue(), std::uint32_t{ 0 });
	ctx.expect_eq(r.ue(), std::uint32_t{ 1 });
	ctx.expect_eq(r.ue(), std::uint32_t{ 1920 });
	ctx.expect_eq(r.ue(), std::uint32_t{ 1088 });
	ctx.expect_eq(r.bits(1), std::uint64_t{ 1 });
	ctx.expect_eq(r.ue(), std::uint32_t{ 0 });
	ctx.expect_eq(r.ue(), std::uint32_t{ 1 });
	ctx.expect_eq(r.ue(), std::uint32_t{ 0 });
	ctx.expect_eq(r.ue(), std::uint32_t{ 4 });
}

auto gse::tests::video::av1_sequence_header_carries_profile_level_and_size(test::context& ctx) -> void {
	const gse::video::av1_sequence sequence{
		.max_frame_extent = { 1280, 720 },
		.seq_level_idx = 9,
		.high_tier = true,
	};
	const auto obu = gse::video::av1_sequence_header_obu(sequence);
	if (!ctx.expect(obu.size() > 2)) {
		return;
	}
	ctx.expect_eq(static_cast<std::uint8_t>(obu[0]), std::uint8_t{ 0x0A });
	ctx.expect_eq(static_cast<std::size_t>(obu[1]), obu.size() - 2);

	bit_reader r(std::span<const std::byte>(obu).subspan(2));
	ctx.expect_eq(r.bits(3), std::uint64_t{ 0 });
	ctx.expect_eq(r.bits(4), std::uint64_t{ 0 });
	ctx.expect_eq(r.bits(5), std::uint64_t{ 0 });
	ctx.expect_eq(r.bits(12), std::uint64_t{ 0 });
	ctx.expect_eq(r.bits(5), std::uint64_t{ 9 });
	ctx.expect_eq(r.bits(1), std::uint64_t{ 1 });
	const auto width_bits = r.bits(4) + 1;
	const auto height_bits = r.bits(4) + 1;
	ctx.expect_eq(r.bits(static_cast<std::uint32_t>(width_bits)) + 1, std::uint64_t{ 1280 });
	ctx.expect_eq(r.bits(static_cast<std::uint32_t>(height_bits)) + 1, std::uint64_t{ 720 });
}

auto gse::tests::video::av1_tile_group_prefixes_every_tile_but_the_last(test::context& ctx) -> void {
	const gse::video::av1_sequence sequence{
		.max_frame_extent = { 64, 64 },
	};
	gse::video::av1_frame frame{
		.extent = { 64, 64 },
		.render_extent = { 64, 64 },
	};
	frame.tiles.column_widths_sb = { 1 };
	frame.tiles.row_heights_sb = { 1 };

	const auto first = bytes_of({ 0xAA, 0xBB });
	const auto second = bytes_of({ 0xCC });
	const std::array<std::span<const std::byte>, 2> tiles = { first, second };
	const auto obus = gse::video::av1_frame_obus(sequence, frame, tiles);

	const auto header_size = static_cast<std::size_t>(obus[1]);
	const auto tile_group = std::span<const std::byte>(obus).subspan(2 + header_size);
	ctx.expect_eq(static_cast<std::uint32_t>(tile_group[0]) >> 3, std::uint32_t{ gse::video::av1_obu_tile_group });
	ctx.expect(std::vector(tile_group.begin() + 2, tile_group.end()) == bytes_of({ 0x00, 0x01, 0x00, 0x00, 0x00, 0xAA, 0xBB, 0xCC }));
}
