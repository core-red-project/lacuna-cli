#include "deflate.hpp"

#include <limits>
#include <sstream>
#include <string>

#include "core/huffman.hpp"
#include "core/lz77.hpp"
#include "io/file_io.hpp"

namespace lacuna::core {

bool DeflateCompressor::compress(std::istream& in, std::ostream& out) {
    if (!in || !out) {
        return false;
    }

    std::ostringstream lz_out(std::ios::binary);
    Lz77Compressor lz;
    if (!lz.compress(in, lz_out)) {
        return false;
    }

    const std::string lz_bytes = lz_out.str();
    if (lz_bytes.size() > std::numeric_limits<uint32_t>::max()) {
        return false;
    }
    io::put_u32_le(out, static_cast<uint32_t>(lz_bytes.size()));
    if (!out.good()) {
        return false;
    }

    std::istringstream huff_in(lz_bytes, std::ios::binary);
    HuffmanCompressor huff;
    return huff.compress(huff_in, out);
}

std::optional<uint64_t>
DeflateCompressor::decompress(std::istream& in, std::ostream& out, uint64_t expected_size) {
    if (!in || !out) {
        return std::nullopt;
    }

    uint32_t lz_size = 0;
    if (!io::read_u32_le(in, lz_size)) {
        return std::nullopt;
    }

    std::ostringstream lz_buf(std::ios::binary);
    HuffmanCompressor huff;
    const auto huff_restored = huff.decompress(in, lz_buf, lz_size);
    if (!huff_restored || *huff_restored != lz_size) {
        return std::nullopt;
    }

    std::istringstream lz_in(lz_buf.str(), std::ios::binary);
    Lz77Compressor lz;
    return lz.decompress(lz_in, out, expected_size);
}

} // namespace lacuna::core
