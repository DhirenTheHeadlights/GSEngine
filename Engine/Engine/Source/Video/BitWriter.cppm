export module gse.video:bit_writer;

import std;

export namespace gse::video {
	class bit_writer {
	public:
		auto bits(
			std::uint32_t count,
			std::uint64_t value
		) -> void;

		auto flag(
			bool value
		) -> void;

		auto ue(
			std::uint32_t value
		) -> void;

		auto se(
			std::int32_t value
		) -> void;

		auto su(
			std::uint32_t count,
			std::int64_t value
		) -> void;

		auto ns(
			std::uint32_t range,
			std::uint32_t value
		) -> void;

		auto le(
			std::uint32_t byte_count,
			std::uint64_t value
		) -> void;

		auto trailing_bits() -> void;

		auto byte_align() -> void;

		[[nodiscard]] auto aligned() const -> bool;

		[[nodiscard]] auto bit_count() const -> std::uint64_t;

		[[nodiscard]] auto take() -> std::vector<std::byte>;

	private:
		std::vector<std::byte> m_bytes;
		std::uint8_t m_pending = 0;
		std::uint32_t m_pending_bits = 0;
	};

	auto append_leb128(
		std::vector<std::byte>& out,
		std::uint64_t value
	) -> void;

	auto append_annex_b_nal(
		std::vector<std::byte>& out,
		std::uint8_t nal_unit_type,
		std::span<const std::byte> rbsp
	) -> void;

	auto append_obu(
		std::vector<std::byte>& out,
		std::uint8_t obu_type,
		std::span<const std::byte> payload
	) -> void;
}

auto gse::video::bit_writer::bits(const std::uint32_t count, const std::uint64_t value) -> void {
	for (std::uint32_t i = count; i > 0; --i) {
		flag(((value >> (i - 1)) & 1u) != 0);
	}
}

auto gse::video::bit_writer::flag(const bool value) -> void {
	m_pending = static_cast<std::uint8_t>((m_pending << 1) | (value ? 1u : 0u));
	++m_pending_bits;
	if (m_pending_bits == 8) {
		m_bytes.push_back(std::byte{ m_pending });
		m_pending = 0;
		m_pending_bits = 0;
	}
}

auto gse::video::bit_writer::ue(const std::uint32_t value) -> void {
	const std::uint64_t coded = static_cast<std::uint64_t>(value) + 1;
	const auto length = static_cast<std::uint32_t>(std::bit_width(coded));
	bits(length - 1, 0);
	bits(length, coded);
}

auto gse::video::bit_writer::se(const std::int32_t value) -> void {
	const auto magnitude = static_cast<std::uint32_t>(value < 0 ? -static_cast<std::int64_t>(value) : value);
	ue(value > 0 ? magnitude * 2 - 1 : magnitude * 2);
}

auto gse::video::bit_writer::su(const std::uint32_t count, const std::int64_t value) -> void {
	bits(count, static_cast<std::uint64_t>(value) & ((std::uint64_t{ 1 } << count) - 1));
}

auto gse::video::bit_writer::ns(const std::uint32_t range, const std::uint32_t value) -> void {
	const auto width = static_cast<std::uint32_t>(std::bit_width(range));
	const std::uint32_t threshold = (1u << width) - range;
	if (value < threshold) {
		bits(width - 1, value);
		return;
	}
	const std::uint32_t shifted = value + threshold;
	bits(width - 1, shifted >> 1);
	bits(1, shifted & 1u);
}

auto gse::video::bit_writer::le(const std::uint32_t byte_count, const std::uint64_t value) -> void {
	for (std::uint32_t i = 0; i < byte_count; ++i) {
		bits(8, (value >> (8 * i)) & 0xFFu);
	}
}

auto gse::video::bit_writer::trailing_bits() -> void {
	flag(true);
	byte_align();
}

auto gse::video::bit_writer::byte_align() -> void {
	while (m_pending_bits != 0) {
		flag(false);
	}
}

auto gse::video::bit_writer::aligned() const -> bool {
	return m_pending_bits == 0;
}

auto gse::video::bit_writer::bit_count() const -> std::uint64_t {
	return m_bytes.size() * 8 + m_pending_bits;
}

auto gse::video::bit_writer::take() -> std::vector<std::byte> {
	byte_align();
	return std::exchange(m_bytes, {});
}

auto gse::video::append_leb128(std::vector<std::byte>& out, std::uint64_t value) -> void {
	do {
		auto byte = static_cast<std::uint8_t>(value & 0x7Fu);
		value >>= 7;
		if (value != 0) {
			byte |= 0x80u;
		}
		out.push_back(std::byte{ byte });
	} while (value != 0);
}

auto gse::video::append_annex_b_nal(std::vector<std::byte>& out, const std::uint8_t nal_unit_type, const std::span<const std::byte> rbsp) -> void {
	constexpr std::uint8_t temporal_id_plus1 = 1;
	out.insert(out.end(), { std::byte{ 0x00 }, std::byte{ 0x00 }, std::byte{ 0x00 }, std::byte{ 0x01 } });
	out.push_back(std::byte{ static_cast<std::uint8_t>(nal_unit_type << 1) });
	out.push_back(std::byte{ temporal_id_plus1 });

	std::uint32_t zero_run = 0;
	for (const auto byte : rbsp) {
		if (zero_run >= 2 && static_cast<std::uint8_t>(byte) <= 0x03) {
			out.push_back(std::byte{ 0x03 });
			zero_run = 0;
		}
		out.push_back(byte);
		zero_run = byte == std::byte{ 0x00 } ? zero_run + 1 : 0;
	}
}

auto gse::video::append_obu(std::vector<std::byte>& out, const std::uint8_t obu_type, const std::span<const std::byte> payload) -> void {
	constexpr std::uint8_t has_size_field = 0x02;
	out.push_back(std::byte{ static_cast<std::uint8_t>((obu_type << 3) | has_size_field) });
	append_leb128(out, payload.size());
	out.insert(out.end(), payload.begin(), payload.end());
}
