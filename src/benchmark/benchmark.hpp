/**
 * @file benchmark.hpp
 * @brief Directory scanning and comparative compression benchmarking utilities.
 */
#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace lacuna::benchmark {

/**
 * @brief Result of a single in-memory compression trial.
 */
struct TrialResult {
    uint8_t algo_id{0};          ///< Algorithm identifier (`0x00`..`0x04`).
    size_t compressed_size{0};   ///< Total serialized byte size including `.lac` v2 framing.
    double duration_ms{0.0};     ///< Elapsed compression wall time in milliseconds.
    std::string serialized_data; ///< Full `.lac` v2 container bytes.
    bool success{false};         ///< True if the trial completed without error.
};

/**
 * @brief Comparative Store vs RLE vs Huffman vs LZ77 vs Deflate metrics for a benchmarked file.
 */
struct BenchmarkResult {
    std::string file_name;        ///< File path relative to the scanned directory.
    uint64_t original_size{0};    ///< Uncompressed file size in bytes.
    size_t rle_size{0};           ///< Compressed size produced by RLE in bytes.
    size_t huff_size{0};          ///< Compressed size produced by Canonical Huffman in bytes.
    size_t lz77_size{0};          ///< Compressed size produced by LZ77 in bytes.
    size_t deflate_size{0};       ///< Compressed size produced by Deflate (LZ77+Huffman) in bytes.
    double rle_ratio{0.0};        ///< RLE space savings percentage.
    double huff_ratio{0.0};       ///< Huffman space savings percentage.
    double lz77_ratio{0.0};       ///< LZ77 space savings percentage.
    double deflate_ratio{0.0};    ///< Deflate space savings percentage.
    double rle_time_ms{0.0};      ///< RLE compression time in milliseconds.
    double huff_time_ms{0.0};     ///< Huffman compression time in milliseconds.
    double lz77_time_ms{0.0};     ///< LZ77 compression time in milliseconds.
    double deflate_time_ms{0.0};  ///< Deflate compression time in milliseconds.
    std::string recommended_algo; ///< Winning algorithm name.
};

/**
 * @brief Performs an in-memory `.lac` v2 compression trial using @p algo_id.
 * @param original_data Raw input bytes.
 * @param algo_id `0x00` Store, `0x01` RLE, `0x02` Huffman, `0x03` LZ77, or `0x04` Deflate.
 * @return TrialResult containing serialized bytes, size, and elapsed time.
 */
[[nodiscard]] TrialResult run_trial(const std::string& original_data, uint8_t algo_id);

/**
 * @brief Recursively scans @p dir_path for all non-hidden regular files.
 * @param dir_path Target directory path.
 * @return Sorted list of regular file paths.
 */
[[nodiscard]] std::vector<std::filesystem::path>
scan_directory(const std::filesystem::path& dir_path);

/**
 * @brief Benchmarks Store, RLE, Huffman, LZ77, and Deflate on all files in @p dir_path.
 * @param dir_path Directory path to benchmark.
 * @param json_output Whether to emit JSON instead of an ASCII table.
 * @param quiet Whether to suppress non-error table output.
 * @return true on success, false if @p dir_path is not a directory.
 */
[[nodiscard]] bool
run_benchmark(const std::filesystem::path& dir_path, bool json_output = false, bool quiet = false);

} // namespace lacuna::benchmark
