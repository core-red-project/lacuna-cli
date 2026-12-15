/**
 * @file rle.hpp
 * @brief Binary Run-Length Encoding (RLE) compressor and decompressor.
 */
#pragma once

#include <cstdint>
#include <iostream>
#include <optional>

namespace lacuna::core {

/**
 * @brief Binary Run-Length Encoding (RLE) compressor and decompressor.
 *
 * Encodes contiguous runs of identical bytes as `(count, value)` pairs with
 * a maximum run length of 255 bytes per block.
 */
class RleCompressor {
public:
    /**
     * @brief Compresses raw bytes from @p in into `(count, value)` RLE blocks on @p out.
     * @param in Input binary stream.
     * @param out Output binary stream.
     * @return true if compression and stream writes succeeded, false otherwise.
     */
    [[nodiscard]] bool compress(std::istream& in, std::ostream& out);

    /**
     * @brief Decompresses `(count, value)` RLE blocks from @p in into raw bytes on @p out.
     * @param in Input compressed stream.
     * @param out Output binary stream.
     * @param expected_size Expected uncompressed byte count from the `.lac` header.
     * @return Total decompressed bytes on success, or std::nullopt on corruption or size mismatch.
     */
    [[nodiscard]] std::optional<uint64_t>
    decompress(std::istream& in, std::ostream& out, uint64_t expected_size);
};

} // namespace lacuna::core
