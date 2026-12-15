#include "file_io.hpp"

#include <filesystem>

namespace lacuna::io {

namespace {

consteval std::array<uint32_t, 256> make_crc32_table() {
    std::array<uint32_t, 256> table{};
    for (uint32_t i = 0; i < 256; ++i) {
        uint32_t crc = i;
        for (int bit = 0; bit < 8; ++bit) {
            const uint32_t mask = (crc & 1U) != 0U ? 0xEDB88320U : 0U;
            crc = (crc >> 1U) ^ mask;
        }
        table[i] = crc;
    }
    return table;
}

constexpr auto crc32_table = make_crc32_table();

bool is_valid_chunk_algo(uint8_t algo) {
    return algo == static_cast<uint8_t>(AlgoId::store) ||
           algo == static_cast<uint8_t>(AlgoId::rle) ||
           algo == static_cast<uint8_t>(AlgoId::huffman) ||
           algo == static_cast<uint8_t>(AlgoId::lz77) ||
           algo == static_cast<uint8_t>(AlgoId::deflate);
}

bool is_valid_mode_algo(uint8_t algo) {
    return is_valid_chunk_algo(algo) || algo == static_cast<uint8_t>(AlgoId::auto_select);
}

} // namespace

void put_u32_le(std::ostream& out, uint32_t val) {
    for (unsigned int i = 0; i < 4; ++i) {
        out.put(static_cast<char>(static_cast<uint8_t>((val >> (i * 8U)) & 0xFFU)));
    }
}

bool read_u32_le(std::istream& in, uint32_t& val) {
    std::array<char, 4> buf{};
    in.read(buf.data(), static_cast<std::streamsize>(buf.size()));
    if (in.gcount() != static_cast<std::streamsize>(buf.size())) {
        return false;
    }
    val = 0;
    for (unsigned int i = 0; i < 4; ++i) {
        val |= static_cast<uint32_t>(static_cast<uint8_t>(buf[i])) << (i * 8U);
    }
    return true;
}

bool flush_output_buffer(std::ostream& out, std::vector<char>& buf) {
    if (!buf.empty()) {
        out.write(buf.data(), static_cast<std::streamsize>(buf.size()));
        buf.clear();
    }
    return out.good();
}

uint32_t compute_crc32(std::span<const std::byte> data) {
    uint32_t crc = 0xFFFFFFFFU;
    for (std::byte b : data) {
        const auto idx = static_cast<uint8_t>(crc ^ std::to_integer<uint8_t>(b));
        crc = (crc >> 8U) ^ crc32_table[idx];
    }
    return crc ^ 0xFFFFFFFFU;
}

bool write_file_header(std::ostream& out, const FileHeader& header) {
    if (!out) {
        return false;
    }
    out.write(FileHeader::magic.data(), static_cast<std::streamsize>(FileHeader::magic.size()));
    out.put(static_cast<char>(header.version));
    out.put(static_cast<char>(header.mode_algo));
    return out.good();
}

std::optional<FileHeader> read_file_header(std::istream& in) {
    if (!in) {
        return std::nullopt;
    }

    std::array<char, 4> magic_buf{};
    in.read(magic_buf.data(), static_cast<std::streamsize>(magic_buf.size()));
    if (in.gcount() != static_cast<std::streamsize>(magic_buf.size()) ||
        magic_buf != FileHeader::magic) {
        return std::nullopt;
    }

    char ver_char = 0;
    char algo_char = 0;
    if (!in.get(ver_char) || !in.get(algo_char)) {
        return std::nullopt;
    }

    const auto version = static_cast<uint8_t>(ver_char);
    const auto mode_algo = static_cast<uint8_t>(algo_char);
    if (version != FileHeader::current_version || !is_valid_mode_algo(mode_algo)) {
        return std::nullopt;
    }

    return FileHeader{.version = version, .mode_algo = mode_algo};
}

bool write_chunk_header(std::ostream& out, const ChunkHeader& chunk) {
    if (!out) {
        return false;
    }
    out.put(static_cast<char>(chunk.algo_id));
    put_u32_le(out, chunk.raw_size);
    put_u32_le(out, chunk.comp_size);
    put_u32_le(out, chunk.crc32);
    return out.good();
}

std::optional<ChunkHeader> read_chunk_header(std::istream& in) {
    if (!in) {
        return std::nullopt;
    }

    char algo_char = 0;
    if (!in.get(algo_char)) {
        return std::nullopt;
    }

    ChunkHeader chunk;
    chunk.algo_id = static_cast<uint8_t>(algo_char);
    if (!is_valid_chunk_algo(chunk.algo_id)) {
        return std::nullopt;
    }

    if (!read_u32_le(in, chunk.raw_size) || !read_u32_le(in, chunk.comp_size) ||
        !read_u32_le(in, chunk.crc32)) {
        return std::nullopt;
    }

    return chunk;
}

std::optional<uint64_t> get_file_size(std::string_view filepath) {
    std::error_code ec;
    const std::filesystem::path p{filepath};
    if (std::filesystem::is_regular_file(p, ec)) {
        const auto sz = std::filesystem::file_size(p, ec);
        if (!ec) {
            return sz;
        }
    }
    return std::nullopt;
}

std::string_view algo_name(uint8_t algo_id) {
    switch (static_cast<AlgoId>(algo_id)) {
        case AlgoId::store:
            return "Store";
        case AlgoId::rle:
            return "RLE";
        case AlgoId::huffman:
            return "Huffman";
        case AlgoId::lz77:
            return "LZ77";
        case AlgoId::deflate:
            return "Deflate";
        case AlgoId::auto_select:
            return "Auto";
    }
    return "Unknown";
}

std::optional<AlgoId> parse_algo_id(std::string_view name) {
    if (name == "store") {
        return AlgoId::store;
    }
    if (name == "rle") {
        return AlgoId::rle;
    }
    if (name == "huffman") {
        return AlgoId::huffman;
    }
    if (name == "lz77") {
        return AlgoId::lz77;
    }
    if (name == "deflate") {
        return AlgoId::deflate;
    }
    if (name == "auto") {
        return AlgoId::auto_select;
    }
    return std::nullopt;
}

} // namespace lacuna::io
