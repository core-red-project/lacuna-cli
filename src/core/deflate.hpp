/**
 * @file deflate.hpp
 * @brief Chained LZ77 + Canonical Huffman (Deflate-style) compressor and decompressor.
 */
#pragma once

#include <cstdint>
#include <iostream>
#include <optional>

namespace lacuna::core {

/**
 * @brief Chained LZ77 + Canonical Huffman (Deflate-style) compressor and decompressor.
 *
 * Encodes input first with `Lz77Compressor`, prepends the 4-byte intermediate LZ77
 * stream length, and entropy-codes the result with `HuffmanCompressor`.
 */
class DeflateCompressor {
public:
    /**
     * @brief Compresses @p in through LZ77 followed by Canonical Huffman into @p out.
     * @param in Input binary stream.
     * @param out Output binary stream.
     * @return true on success, false on I/O or encoding error.
     */
    [[nodiscard]] bool compress(std::istream& in, std::ostream& out);

    /**
     * @brief Decompresses @p in through Canonical Huffman followed by LZ77 into @p out.
     * @param in Input compressed stream.
     * @param out Output binary stream.
     * @param expected_size Expected final uncompressed byte count.
     * @return Total decompressed bytes on success, or std::nullopt on corruption or mismatch.
     */
    [[nodiscard]] std::optional<uint64_t>
    decompress(std::istream& in, std::ostream& out, uint64_t expected_size);
};

} // namespace lacuna::core
