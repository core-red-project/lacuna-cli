/**
 * @file lz77.hpp
 * @brief LZSS sliding-window dictionary compressor and decompressor.
 */
#pragma once

#include <cstdint>
#include <iostream>
#include <optional>

namespace lacuna::core {

/**
 * @brief LZSS sliding-window dictionary compressor and decompressor.
 *
 * Uses a 4096-byte sliding window and 3-byte hash indexing to encode
 * repeated byte sequences (3 to 18 bytes) alongside literal bytes, grouped
 * in 8-token flag blocks.
 */
class Lz77Compressor {
public:
    /**
     * @brief Compresses raw bytes from @p in into LZSS literal/match tokens on @p out.
     * @param in Input binary stream.
     * @param out Output binary stream.
     * @return true if compression and stream writes succeeded, false otherwise.
     */
    [[nodiscard]] bool compress(std::istream& in, std::ostream& out);

    /**
     * @brief Decompresses LZSS tokens from @p in into raw bytes on @p out.
     * @param in Input compressed stream.
     * @param out Output binary stream.
     * @param expected_size Expected uncompressed byte count.
     * @return Total decompressed bytes on success, or std::nullopt on corruption or size mismatch.
     */
    [[nodiscard]] std::optional<uint64_t>
    decompress(std::istream& in, std::ostream& out, uint64_t expected_size);
};

} // namespace lacuna::core
