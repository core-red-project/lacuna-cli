/**
 * @file file_io.hpp
 * @brief Low-level `.lac` v2 binary container framing, CRC-32 checksums, and filesystem helpers.
 */
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

namespace lacuna::io {

/**
 * @brief Supported compression algorithm identifiers in `.lac` v2 containers.
 */
enum class AlgoId : uint8_t {
    store = 0x00,      ///< Uncompressed raw chunk copy.
    rle = 0x01,        ///< Run-Length Encoding.
    huffman = 0x02,    ///< Canonical bit-level Huffman coding.
    lz77 = 0x03,       ///< LZSS sliding-window dictionary compression.
    deflate = 0x04,    ///< Chained LZ77 + Canonical Huffman compression.
    auto_select = 0xFF ///< Per-chunk automatic selection of smallest representation.
};

/**
 * @brief Default uncompressed chunk size (256 KiB) for streaming `.lac` v2 I/O.
 */
inline constexpr size_t default_chunk_size = 262144;

/**
 * @brief Top-level container header for Lacuna `.lac` v2 files (6 bytes).
 */
struct FileHeader {
    static constexpr std::array<char, 4> magic = {'L', 'A', 'C', '\0'};
    static constexpr uint8_t current_version = 0x02;

    uint8_t version{current_version};                             ///< Container format version.
    uint8_t mode_algo{static_cast<uint8_t>(AlgoId::auto_select)}; ///< Requested compression mode.
};

/**
 * @brief Per-chunk header preceding every compressed or end-of-stream block (13 bytes).
 */
struct ChunkHeader {
    uint8_t algo_id{0};    ///< Algorithm used to encode this chunk.
    uint32_t raw_size{0};  ///< Uncompressed byte count (`0` for EOF sentinel).
    uint32_t comp_size{0}; ///< Encoded payload byte count.
    uint32_t crc32{0};     ///< IEEE 802.3 CRC-32 of the uncompressed chunk.
};

/**
 * @brief Computes standard IEEE 802.3 CRC-32 over @p data using a compile-time lookup table.
 * @param data Byte span to checksum.
 * @return 32-bit CRC checksum.
 */
[[nodiscard]] uint32_t compute_crc32(std::span<const std::byte> data);

/**
 * @brief Writes @p buf contents to @p out and clears @p buf.
 * @param out Destination output stream.
 * @param buf Temporary output buffer to flush.
 * @return true if stream remains good, false on write error.
 */
[[nodiscard]] bool flush_output_buffer(std::ostream& out, std::vector<char>& buf);

/**
 * @brief Writes a 32-bit unsigned integer to @p out in little-endian order.
 * @param out Destination binary stream.
 * @param val Value to write.
 */
void put_u32_le(std::ostream& out, uint32_t val);

/**
 * @brief Reads a 32-bit unsigned integer from @p in in little-endian order.
 * @param in Source binary stream.
 * @param val Output integer reference.
 * @return true on success, false on EOF or stream error.
 */
[[nodiscard]] bool read_u32_le(std::istream& in, uint32_t& val);

/**
 * @brief Writes the 6-byte `.lac` v2 file header to @p out.
 * @param out Destination binary stream.
 * @param header File header to serialize.
 * @return true if written successfully, false on I/O error.
 */
[[nodiscard]] bool write_file_header(std::ostream& out, const FileHeader& header);

/**
 * @brief Reads and validates the 6-byte `.lac` v2 file header from @p in.
 * @param in Source binary stream.
 * @return Parsed FileHeader, or std::nullopt on invalid magic, version, or mode.
 */
[[nodiscard]] std::optional<FileHeader> read_file_header(std::istream& in);

/**
 * @brief Writes a 13-byte chunk header to @p out in little-endian order.
 * @param out Destination binary stream.
 * @param chunk Chunk header to serialize.
 * @return true if written successfully, false on I/O error.
 */
[[nodiscard]] bool write_chunk_header(std::ostream& out, const ChunkHeader& chunk);

/**
 * @brief Reads a 13-byte chunk header from @p in.
 * @param in Source binary stream.
 * @return Parsed ChunkHeader, or std::nullopt on EOF/truncation or invalid algorithm id.
 */
[[nodiscard]] std::optional<ChunkHeader> read_chunk_header(std::istream& in);

/**
 * @brief Retrieves the size of a regular file in bytes.
 * @param filepath Path to the target file.
 * @return File size in bytes, or std::nullopt if missing or not a regular file.
 */
[[nodiscard]] std::optional<uint64_t> get_file_size(std::string_view filepath);

/**
 * @brief Returns a human-readable label for @p algo_id.
 * @param algo_id Algorithm byte identifier.
 * @return `"Store"`, `"RLE"`, `"Huffman"`, `"LZ77"`, `"Deflate"`, `"Auto"`, or `"Unknown"`.
 */
[[nodiscard]] std::string_view algo_name(uint8_t algo_id);

/**
 * @brief Parses a CLI algorithm name (`store`, `rle`, `huffman`, `lz77`, `deflate`, `auto`).
 * @param name Algorithm name string.
 * @return Matching AlgoId, or std::nullopt if unrecognized.
 */
[[nodiscard]] std::optional<AlgoId> parse_algo_id(std::string_view name);

} // namespace lacuna::io
