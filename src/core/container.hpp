/**
 * @file container.hpp
 * @brief Streaming `.lac` v2 chunked container compression, decompression, and inspection.
 */
#pragma once

#include <cstdint>
#include <iostream>
#include <optional>

#include "io/file_io.hpp"

namespace lacuna::core {

/**
 * @brief Summary statistics returned by streaming `.lac` v2 compression.
 */
struct CompressStats {
    uint64_t original_bytes{0};   ///< Total uncompressed bytes read.
    uint64_t compressed_bytes{0}; ///< Total `.lac` container bytes written.
    uint64_t chunk_count{0};      ///< Number of data chunks emitted.
    uint8_t selected_algo{0};     ///< Dominant or requested algorithm identifier.
};

/**
 * @brief Summary statistics returned by streaming `.lac` v2 decompression.
 */
struct DecompressStats {
    uint64_t restored_bytes{0}; ///< Total decompressed bytes written.
    uint64_t chunk_count{0};    ///< Number of data chunks verified and decoded.
};

/**
 * @brief Container metadata extracted by streaming `.lac` v2 inspection.
 */
struct ContainerInfo {
    uint8_t version{0};           ///< Container format version.
    uint8_t mode_algo{0};         ///< Header mode algorithm (`AlgoId`).
    uint64_t original_bytes{0};   ///< Sum of uncompressed chunk sizes.
    uint64_t compressed_bytes{0}; ///< Total container byte size.
    uint64_t chunk_count{0};      ///< Number of data chunks in the container.
};

/**
 * @brief Compresses @p in to @p out as a chunked `.lac` v2 stream in `O(chunk_size)` memory.
 * @param in Input raw binary stream (file or stdin).
 * @param out Output `.lac` v2 binary stream (file or stdout).
 * @param mode Algorithm mode (`store`, `rle`, `huffman`, `lz77`, `deflate`, or `auto_select`).
 * @param chunk_size Maximum uncompressed bytes per chunk.
 * @return Compression statistics on success, or std::nullopt on I/O or encoding error.
 */
[[nodiscard]] std::optional<CompressStats>
compress_stream(std::istream& in,
                std::ostream& out,
                io::AlgoId mode = io::AlgoId::auto_select,
                size_t chunk_size = io::default_chunk_size);

/**
 * @brief Decompresses a chunked `.lac` v2 stream from @p in to @p out, verifying CRC-32 per chunk.
 * @param in Input `.lac` v2 binary stream.
 * @param out Output raw binary stream.
 * @return Decompression statistics on success, or std::nullopt on corruption, CRC mismatch, or
 * trailing data.
 */
[[nodiscard]] std::optional<DecompressStats> decompress_stream(std::istream& in, std::ostream& out);

/**
 * @brief Inspects a `.lac` v2 stream (file or stdin) without decompressing payloads.
 * @param in Input `.lac` v2 binary stream.
 * @return Container metadata on success, or std::nullopt if malformed or truncated.
 */
[[nodiscard]] std::optional<ContainerInfo> inspect_stream(std::istream& in);

} // namespace lacuna::core
