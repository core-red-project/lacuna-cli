#include <cassert>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#include "benchmark/benchmark.hpp"
#include "cli/terminal.hpp"
#include "core/container.hpp"
#include "core/deflate.hpp"
#include "core/huffman.hpp"
#include "core/lz77.hpp"
#include "core/rle.hpp"
#include "io/file_io.hpp"

namespace {

int total_assertions = 0;
int failed_assertions = 0;

void report_assert(bool condition, const char* expr, const char* file, int line) {
    ++total_assertions;
    if (!condition) {
        ++failed_assertions;
        std::cerr << "  " << lacuna::cli::terminal::red("FAILED: ") << expr << " at " << file << ":"
                  << line << "\n";
    }
}

#define EXPECT(cond) report_assert((cond), #cond, __FILE__, __LINE__)
#define EXPECT_EQ(a, b) report_assert(((a) == (b)), #a " == " #b, __FILE__, __LINE__)
#define EXPECT_TRUE(cond) report_assert((cond), #cond, __FILE__, __LINE__)
#define EXPECT_FALSE(cond) report_assert(!(cond), "!(" #cond ")", __FILE__, __LINE__)

template <typename Func>
void run_test(const std::string& name, Func fn) {
    std::cout << lacuna::cli::terminal::cyan("  ▶ ") << name << " ... " << std::flush;
    int before_failures = failed_assertions;
    auto start = std::chrono::high_resolution_clock::now();
    fn();
    auto end = std::chrono::high_resolution_clock::now();
    std::chrono::duration<double, std::milli> ms = end - start;

    if (failed_assertions == before_failures) {
        std::cout << lacuna::cli::terminal::green("PASSED") << " (" << std::fixed
                  << std::setprecision(2) << ms.count() << " ms)\n";
    } else {
        std::cout << lacuna::cli::terminal::red("FAILED") << "\n";
    }
}

void test_rle_roundtrip() {
    lacuna::core::RleCompressor rle;

    {
        std::istringstream in("", std::ios::binary);
        std::ostringstream out(std::ios::binary);
        EXPECT_TRUE(rle.compress(in, out));
        EXPECT_EQ(out.str().size(), 0ULL);

        std::istringstream decomp_in(out.str(), std::ios::binary);
        std::ostringstream decomp_out(std::ios::binary);
        auto res = rle.decompress(decomp_in, decomp_out, 0);
        EXPECT_TRUE(res.has_value());
        EXPECT_EQ(res.value(), 0ULL);
    }

    {
        std::string original = "AAAAABBBCCDAA";
        std::istringstream in(original, std::ios::binary);
        std::ostringstream out(std::ios::binary);
        EXPECT_TRUE(rle.compress(in, out));

        std::istringstream decomp_in(out.str(), std::ios::binary);
        std::ostringstream decomp_out(std::ios::binary);
        auto res = rle.decompress(decomp_in, decomp_out, original.size());
        EXPECT_TRUE(res.has_value());
        EXPECT_EQ(res.value(), original.size());
        EXPECT_EQ(decomp_out.str(), original);
    }

    {
        std::string long_run(600, 'X');
        std::istringstream in(long_run, std::ios::binary);
        std::ostringstream out(std::ios::binary);
        EXPECT_TRUE(rle.compress(in, out));
        EXPECT_EQ(out.str().size(), 6ULL);

        std::istringstream decomp_in(out.str(), std::ios::binary);
        std::ostringstream decomp_out(std::ios::binary);
        auto res = rle.decompress(decomp_in, decomp_out, long_run.size());
        EXPECT_TRUE(res.has_value());
        EXPECT_EQ(decomp_out.str(), long_run);
    }
}

void test_huffman_roundtrip() {
    lacuna::core::HuffmanCompressor huff;

    {
        std::istringstream in("", std::ios::binary);
        std::ostringstream out(std::ios::binary);
        EXPECT_TRUE(huff.compress(in, out));

        std::istringstream decomp_in(out.str(), std::ios::binary);
        std::ostringstream decomp_out(std::ios::binary);
        auto res = huff.decompress(decomp_in, decomp_out, 0);
        EXPECT_TRUE(res.has_value());
        EXPECT_EQ(res.value(), 0ULL);
    }

    {
        std::string single(500, 'A');
        std::istringstream in(single, std::ios::binary);
        std::ostringstream out(std::ios::binary);
        EXPECT_TRUE(huff.compress(in, out));

        std::istringstream decomp_in(out.str(), std::ios::binary);
        std::ostringstream decomp_out(std::ios::binary);
        auto res = huff.decompress(decomp_in, decomp_out, single.size());
        EXPECT_TRUE(res.has_value());
        EXPECT_EQ(decomp_out.str(), single);
    }

    {
        std::string text =
            "Lacuna compression test with canonical Huffman tree serialization and bit packing!";
        std::istringstream in(text, std::ios::binary);
        std::ostringstream out(std::ios::binary);
        EXPECT_TRUE(huff.compress(in, out));

        std::istringstream decomp_in(out.str(), std::ios::binary);
        std::ostringstream decomp_out(std::ios::binary);
        auto res = huff.decompress(decomp_in, decomp_out, text.size());
        EXPECT_TRUE(res.has_value());
        EXPECT_EQ(decomp_out.str(), text);
    }

    {
        std::string all_bytes;
        all_bytes.reserve(256 * 2);
        for (int rep = 0; rep < 2; ++rep) {
            for (int b = 0; b < 256; ++b) {
                all_bytes.push_back(static_cast<char>(b));
            }
        }
        std::istringstream in(all_bytes, std::ios::binary);
        std::ostringstream out(std::ios::binary);
        EXPECT_TRUE(huff.compress(in, out));

        std::istringstream decomp_in(out.str(), std::ios::binary);
        std::ostringstream decomp_out(std::ios::binary);
        auto res = huff.decompress(decomp_in, decomp_out, all_bytes.size());
        EXPECT_TRUE(res.has_value());
        EXPECT_EQ(decomp_out.str(), all_bytes);
    }
}

void test_lz77_roundtrip_and_corruption() {
    lacuna::core::Lz77Compressor lz;

    // Empty
    {
        std::istringstream in("", std::ios::binary);
        std::ostringstream out(std::ios::binary);
        EXPECT_TRUE(lz.compress(in, out));
        std::istringstream d_in(out.str(), std::ios::binary);
        std::ostringstream d_out(std::ios::binary);
        auto res = lz.decompress(d_in, d_out, 0);
        EXPECT_TRUE(res.has_value());
        EXPECT_EQ(*res, 0ULL);
    }

    // Repetitive JSON payload
    {
        std::string json;
        for (int i = 0; i < 40; ++i) {
            json += "{\"key\":\"value\",\"enabled\":true,\"items\":[1,2,3]}\n";
        }
        std::istringstream in(json, std::ios::binary);
        std::ostringstream out(std::ios::binary);
        EXPECT_TRUE(lz.compress(in, out));
        EXPECT_TRUE(out.str().size() < json.size());

        std::istringstream d_in(out.str(), std::ios::binary);
        std::ostringstream d_out(std::ios::binary);
        auto res = lz.decompress(d_in, d_out, json.size());
        EXPECT_TRUE(res.has_value());
        EXPECT_EQ(d_out.str(), json);
    }

    // Large (>64 KiB) streaming window compaction roundtrip
    {
        std::string large;
        large.reserve(80000);
        for (int i = 0; i < 2000; ++i) {
            large += "lacuna_lz77_streaming_window_block_test_";
        }
        std::istringstream in(large, std::ios::binary);
        std::ostringstream out(std::ios::binary);
        EXPECT_TRUE(lz.compress(in, out));
        std::istringstream d_in(out.str(), std::ios::binary);
        std::ostringstream d_out(std::ios::binary);
        auto res = lz.decompress(d_in, d_out, large.size());
        EXPECT_TRUE(res.has_value());
        EXPECT_EQ(d_out.str(), large);
    }

    // Corruption cases
    std::string bad_dist("\x01\x05\x00", 3); // Flag=match at pos 0 -> dist > 0
    std::istringstream bd_in(bad_dist, std::ios::binary);
    std::ostringstream bd_out(std::ios::binary);
    EXPECT_FALSE(lz.decompress(bd_in, bd_out, 4).has_value());

    std::string trunc_match("\x01\x00", 2);
    std::istringstream tm_in(trunc_match, std::ios::binary);
    std::ostringstream tm_out(std::ios::binary);
    EXPECT_FALSE(lz.decompress(tm_in, tm_out, 4).has_value());

    // Deflate (chained LZ77 + Canonical Huffman) roundtrip & corruption
    lacuna::core::DeflateCompressor def;
    std::string rep_json;
    for (int i = 0; i < 30; ++i) {
        rep_json += "{\"service\":\"lacuna\",\"mode\":\"deflate\"}\n";
    }
    std::istringstream df_in(rep_json, std::ios::binary);
    std::ostringstream df_out(std::ios::binary);
    EXPECT_TRUE(def.compress(df_in, df_out));
    EXPECT_TRUE(df_out.str().size() < rep_json.size());
    std::istringstream df_dec_in(df_out.str(), std::ios::binary);
    std::ostringstream df_dec_out(std::ios::binary);
    EXPECT_EQ(def.decompress(df_dec_in, df_dec_out, rep_json.size()).value_or(0), rep_json.size());
    EXPECT_EQ(df_dec_out.str(), rep_json);

    std::istringstream bad_df("AB", std::ios::binary);
    std::ostringstream bad_df_out(std::ios::binary);
    EXPECT_FALSE(def.decompress(bad_df, bad_df_out, 10).has_value());

    std::istringstream bad_in;
    bad_in.setstate(std::ios::failbit);
    EXPECT_FALSE(def.compress(bad_in, bad_df_out));
    EXPECT_FALSE(def.decompress(bad_in, bad_df_out, 10).has_value());

    std::string trailing("\x00"
                         "A\x99",
                         3);
    std::istringstream tr_in(trailing, std::ios::binary);
    std::ostringstream tr_out(std::ios::binary);
    EXPECT_FALSE(lz.decompress(tr_in, tr_out, 1).has_value());
}

void test_v2_container_and_crc32() {
    const std::string payload = "Hello Lacuna v2! Hello Lacuna v2! AAAAAAAAAAAAAAAAAAAAAAAA";
    const uint32_t crc = lacuna::io::compute_crc32(std::as_bytes(std::span{payload}));
    EXPECT_TRUE(crc != 0);

    // Multi-chunk streaming with small 16-byte chunks
    std::istringstream in(payload, std::ios::binary);
    std::ostringstream out(std::ios::binary);
    auto cstats = lacuna::core::compress_stream(in, out, lacuna::io::AlgoId::auto_select, 16);
    EXPECT_TRUE(cstats.has_value());
    EXPECT_EQ(cstats->original_bytes, payload.size());
    EXPECT_TRUE(cstats->chunk_count >= 3);

    std::string container = out.str();
    std::istringstream d_in(container, std::ios::binary);
    std::ostringstream d_out(std::ios::binary);
    auto dstats = lacuna::core::decompress_stream(d_in, d_out);
    EXPECT_TRUE(dstats.has_value());
    EXPECT_EQ(dstats->restored_bytes, payload.size());
    EXPECT_EQ(d_out.str(), payload);

    // Inspect stream
    std::istringstream i_in(container, std::ios::binary);
    auto info = lacuna::core::inspect_stream(i_in);
    EXPECT_TRUE(info.has_value());
    EXPECT_EQ(info->version, lacuna::io::FileHeader::current_version);
    EXPECT_EQ(info->original_bytes, payload.size());

    // Flip 1 bit in CRC-32 of first chunk -> must fail decompression
    std::string bad_crc = container;
    bad_crc[15] ^= 0x01;
    std::istringstream bc_in(bad_crc, std::ios::binary);
    std::ostringstream bc_out(std::ios::binary);
    EXPECT_FALSE(lacuna::core::decompress_stream(bc_in, bc_out).has_value());

    // Trailing garbage after sentinel -> must fail decompression and inspection
    std::string extra = container + "JUNK";
    std::istringstream ex_in(extra, std::ios::binary);
    std::ostringstream ex_out(std::ios::binary);
    EXPECT_FALSE(lacuna::core::decompress_stream(ex_in, ex_out).has_value());
    std::istringstream ex_info_in(extra, std::ios::binary);
    EXPECT_FALSE(lacuna::core::inspect_stream(ex_info_in).has_value());

    // Invalid chunk_size and malformed container headers
    std::istringstream empty_in("", std::ios::binary);
    std::ostringstream empty_out(std::ios::binary);
    EXPECT_FALSE(
        lacuna::core::compress_stream(empty_in, empty_out, lacuna::io::AlgoId::auto_select, 0)
            .has_value());
    std::istringstream bad_hdr_in("NOPE", std::ios::binary);
    EXPECT_FALSE(lacuna::core::decompress_stream(bad_hdr_in, empty_out).has_value());
    bad_hdr_in.clear();
    bad_hdr_in.seekg(0);
    EXPECT_FALSE(lacuna::core::inspect_stream(bad_hdr_in).has_value());
}

void test_header_serialization() {
    lacuna::io::FileHeader fhdr{lacuna::io::FileHeader::current_version,
                                static_cast<uint8_t>(lacuna::io::AlgoId::lz77)};
    std::ostringstream out(std::ios::binary);
    EXPECT_TRUE(lacuna::io::write_file_header(out, fhdr));

    lacuna::io::ChunkHeader chdr{static_cast<uint8_t>(lacuna::io::AlgoId::store), 100, 100, 12345};
    EXPECT_TRUE(lacuna::io::write_chunk_header(out, chdr));

    std::istringstream in(out.str(), std::ios::binary);
    auto parsed_f = lacuna::io::read_file_header(in);
    EXPECT_TRUE(parsed_f.has_value());
    EXPECT_EQ(parsed_f->mode_algo, static_cast<uint8_t>(lacuna::io::AlgoId::lz77));

    auto parsed_c = lacuna::io::read_chunk_header(in);
    EXPECT_TRUE(parsed_c.has_value());
    EXPECT_EQ(parsed_c->raw_size, 100U);
    EXPECT_EQ(parsed_c->crc32, 12345U);

    // Corrupted magic bytes & invalid version & invalid algo
    std::string corrupt = out.str();
    corrupt[0] = 'X';
    std::istringstream corrupt_in(corrupt, std::ios::binary);
    EXPECT_FALSE(lacuna::io::read_file_header(corrupt_in).has_value());

    std::string bad_ver = out.str();
    bad_ver[4] = static_cast<char>(0x99);
    std::istringstream bad_ver_in(bad_ver, std::ios::binary);
    EXPECT_FALSE(lacuna::io::read_file_header(bad_ver_in).has_value());

    std::string bad_algo = out.str();
    bad_algo[5] = 0x55;
    std::istringstream bad_algo_in(bad_algo, std::ios::binary);
    EXPECT_FALSE(lacuna::io::read_file_header(bad_algo_in).has_value());

    EXPECT_EQ(lacuna::io::algo_name(0x00), "Store");
    EXPECT_EQ(lacuna::io::algo_name(0x01), "RLE");
    EXPECT_EQ(lacuna::io::algo_name(0x02), "Huffman");
    EXPECT_EQ(lacuna::io::algo_name(0x03), "LZ77");
    EXPECT_EQ(lacuna::io::algo_name(0x04), "Deflate");
    EXPECT_EQ(lacuna::io::algo_name(0xFF), "Auto");
    EXPECT_EQ(lacuna::io::algo_name(0x77), "Unknown");
    EXPECT_TRUE(lacuna::io::parse_algo_id("deflate") == lacuna::io::AlgoId::deflate);
    EXPECT_FALSE(lacuna::io::parse_algo_id("nope").has_value());
}

void test_terminal_and_json_escape() {
    using namespace lacuna::cli::terminal;

    EXPECT_EQ(levenshtein_distance("compress", "compress"), 0ULL);
    EXPECT_EQ(levenshtein_distance("compress", "comprs"), 2ULL);

    std::vector<std::string_view> candidates = {"compress", "decompress", "info", "benchmark"};
    EXPECT_EQ(find_suggestion("comprs", candidates), "compress");
    EXPECT_EQ(find_suggestion("xyzunknown", candidates), "");
    EXPECT_EQ(find_suggestion("", candidates), "");

    EXPECT_EQ(format_bytes(500), "500 B");
    EXPECT_EQ(format_bytes(1024), "1.00 KB");
    EXPECT_EQ(format_bytes(1048576), "1.00 MB");
    EXPECT_EQ(format_bytes(1073741824ULL), "1.00 GB");

    EXPECT_EQ(escape_json("C:\\dir\\\"file\".txt\n\t\x01"),
              "C:\\\\dir\\\\\\\"file\\\".txt\\n\\t\\u0001");

    set_color_disabled(true);
    EXPECT_FALSE(is_color_enabled(std::cout));
    EXPECT_EQ(reset(), "");
    EXPECT_EQ(bold("x"), "x");
    EXPECT_EQ(dim("x"), "x");
    EXPECT_EQ(red("x"), "x");
    EXPECT_EQ(green("x"), "x");
    EXPECT_EQ(yellow("x"), "x");
    EXPECT_EQ(blue("x"), "x");
    EXPECT_EQ(magenta("x"), "x");
    EXPECT_EQ(cyan("x"), "x");
    EXPECT_EQ(gray("x"), "x");
    EXPECT_EQ(icon_success(), "[ok]");
    EXPECT_EQ(icon_error(), "[x]");
    EXPECT_EQ(icon_info(), "[i]");
    EXPECT_EQ(icon_sparkle(), "*");
    set_color_disabled(false);
}

void test_space_loss_store_fallback() {
    // 256 distinct bytes: auto_select must choose Store (0x00) instead of inflating
    std::string incompressible;
    incompressible.reserve(256);
    for (int i = 0; i < 256; ++i) {
        incompressible.push_back(static_cast<char>(i));
    }

    std::istringstream in(incompressible, std::ios::binary);
    std::ostringstream out(std::ios::binary);
    auto stats = lacuna::core::compress_stream(in, out, lacuna::io::AlgoId::auto_select);
    EXPECT_TRUE(stats.has_value());
    EXPECT_EQ(stats->selected_algo, static_cast<uint8_t>(lacuna::io::AlgoId::store));

    std::istringstream d_in(out.str(), std::ios::binary);
    std::ostringstream d_out(std::ios::binary);
    auto dstats = lacuna::core::decompress_stream(d_in, d_out);
    EXPECT_TRUE(dstats.has_value());
    EXPECT_EQ(d_out.str(), incompressible);
}

void test_rle_huffman_corruption_edges() {
    lacuna::core::RleCompressor rle;
    lacuna::core::HuffmanCompressor huff;

    std::string zero_run("\x00\x41", 2);
    std::istringstream z_in(zero_run, std::ios::binary);
    std::ostringstream z_out(std::ios::binary);
    EXPECT_FALSE(rle.decompress(z_in, z_out, 1).has_value());

    std::string odd_rle("\x03", 1);
    std::istringstream or_in(odd_rle, std::ios::binary);
    std::ostringstream or_out(std::ios::binary);
    EXPECT_FALSE(rle.decompress(or_in, or_out, 3).has_value());

    std::string mismatch_rle("\x03\x41", 2);
    std::istringstream mr_in(mismatch_rle, std::ios::binary);
    std::ostringstream mr_out(std::ios::binary);
    EXPECT_FALSE(rle.decompress(mr_in, mr_out, 2).has_value());
    std::istringstream mr2_in(mismatch_rle, std::ios::binary);
    EXPECT_FALSE(rle.decompress(mr2_in, mr_out, 0).has_value());

    // Huffman duplicate symbol, zero-count, >256, cursor offset, and truncated bitstream
    std::string dup_huff("\x02\x00"
                         "A\x01"
                         "A\x01",
                         6);
    std::istringstream dh_in(dup_huff, std::ios::binary);
    std::ostringstream dh_out(std::ios::binary);
    EXPECT_FALSE(huff.decompress(dh_in, dh_out, 2).has_value());

    std::string zero_huff("\x00\x00", 2);
    std::istringstream zh_in(zero_huff, std::ios::binary);
    EXPECT_FALSE(huff.decompress(zh_in, dh_out, 2).has_value());

    std::string over_huff("\x01\x01", 2);
    std::istringstream oh_in(over_huff, std::ios::binary);
    EXPECT_FALSE(huff.decompress(oh_in, dh_out, 2).has_value());

    std::string trunc_bits("\x02\x00"
                           "A\x01"
                           "B\x01",
                           6);
    std::istringstream tb_in(trunc_bits, std::ios::binary);
    EXPECT_FALSE(huff.decompress(tb_in, dh_out, 2).has_value());

    std::istringstream cur_in("PREFhello world hello world", std::ios::binary);
    cur_in.seekg(4);
    std::ostringstream cur_comp(std::ios::binary);
    EXPECT_TRUE(huff.compress(cur_in, cur_comp));
    std::istringstream cur_dec_in(cur_comp.str(), std::ios::binary);
    std::ostringstream cur_dec_out(std::ios::binary);
    auto cur_res = huff.decompress(cur_dec_in, cur_dec_out, 23);
    EXPECT_TRUE(cur_res.has_value());
    EXPECT_EQ(cur_dec_out.str(), "hello world hello world");

    std::string trunc_huff("\x02\x00"
                           "A\x01",
                           4);
    std::istringstream th_in(trunc_huff, std::ios::binary);
    std::ostringstream th_out(std::ios::binary);
    EXPECT_FALSE(huff.decompress(th_in, th_out, 1).has_value());

    // Trailing garbage in Huffman decompress
    std::istringstream h_in("ABABABAB", std::ios::binary);
    std::ostringstream h_out(std::ios::binary);
    EXPECT_TRUE(huff.compress(h_in, h_out));
    std::string with_garbage = h_out.str() + "\xFF";
    std::istringstream hg_in(with_garbage, std::ios::binary);
    std::ostringstream hg_out(std::ios::binary);
    EXPECT_FALSE(huff.decompress(hg_in, hg_out, 8).has_value());

    // Large (>64KB) RLE and Huffman roundtrips
    std::string large_alt;
    large_alt.reserve(80000);
    for (int i = 0; i < 40000; ++i) {
        large_alt.push_back(static_cast<char>((i % 2 == 0) ? 'A' : 'B'));
    }
    std::istringstream la_in(large_alt, std::ios::binary);
    std::ostringstream la_comp(std::ios::binary);
    EXPECT_TRUE(rle.compress(la_in, la_comp));
    std::istringstream la_dec_in(la_comp.str(), std::ios::binary);
    std::ostringstream la_dec_out(std::ios::binary);
    EXPECT_EQ(rle.decompress(la_dec_in, la_dec_out, large_alt.size()).value_or(0),
              large_alt.size());

    std::string large_huff;
    large_huff.reserve(70000);
    for (int i = 0; i < 70000; ++i) {
        large_huff.push_back(static_cast<char>('a' + (i % 26)));
    }
    std::istringstream lh_in(large_huff, std::ios::binary);
    std::ostringstream lh_comp(std::ios::binary);
    EXPECT_TRUE(huff.compress(lh_in, lh_comp));
    std::istringstream lh_dec_in(lh_comp.str(), std::ios::binary);
    std::ostringstream lh_dec_out(std::ios::binary);
    EXPECT_EQ(huff.decompress(lh_dec_in, lh_dec_out, large_huff.size()).value_or(0),
              large_huff.size());

    // Stream failbit I/O guards
    std::istringstream bad_in;
    bad_in.setstate(std::ios::failbit);
    std::ostringstream bad_out;
    bad_out.setstate(std::ios::failbit);
    EXPECT_FALSE(lacuna::io::write_file_header(bad_out, {}));
    EXPECT_FALSE(lacuna::io::write_chunk_header(bad_out, {}));
    EXPECT_FALSE(lacuna::io::read_file_header(bad_in).has_value());
    EXPECT_FALSE(lacuna::io::read_chunk_header(bad_in).has_value());
    EXPECT_FALSE(lacuna::io::get_file_size("tests/fixtures").has_value());

    // Benchmark: empty dir (text + JSON), nested subdir, long filename (>28 chars), and RLE winner
    auto bench_tmp = std::filesystem::temp_directory_path() / "lacuna_bench_edge_test";
    std::filesystem::create_directories(bench_tmp / "sub");
    {
        std::ostringstream empty_sink;
        auto* ob = std::cout.rdbuf(empty_sink.rdbuf());
        EXPECT_TRUE(lacuna::benchmark::run_benchmark(bench_tmp, false, false));
        EXPECT_TRUE(lacuna::benchmark::run_benchmark(bench_tmp, true, false));
        std::cout.rdbuf(ob);
    }
    {
        std::ofstream f1(bench_tmp / "sub" / "very_long_nested_benchmark_filename_exceeding_28.txt",
                         std::ios::binary);
        f1 << std::string(1000, 'A');
        std::ofstream f2(bench_tmp / "huff_case.txt", std::ios::binary);
        for (int i = 0; i < 400; ++i) {
            f2 << static_cast<char>('A' + (i % 3));
        }
        std::ofstream f3(bench_tmp / "lz77_case.txt", std::ios::binary);
        for (int i = 0; i < 20; ++i) {
            f3 << "lacuna_lz77_pattern_";
        }
    }
    EXPECT_TRUE(lacuna::benchmark::run_trial("hello world", 0x04).success);
    EXPECT_FALSE(lacuna::benchmark::run_trial("hello world", 0x99).success);
    EXPECT_FALSE(lacuna::benchmark::run_benchmark("tests/fixtures/empty.bin", false, true));
    std::ostringstream sink;
    auto* old_buf = std::cout.rdbuf(sink.rdbuf());
    EXPECT_TRUE(lacuna::benchmark::run_benchmark(bench_tmp, false, false));
    EXPECT_TRUE(lacuna::benchmark::run_benchmark("tests/fixtures", false, false));
    EXPECT_TRUE(lacuna::benchmark::run_benchmark("tests/fixtures", true, false));
    std::cout.rdbuf(old_buf);
    std::filesystem::remove_all(bench_tmp);
    EXPECT_TRUE(sink.str().find("\"lz77\"") != std::string::npos);
}

} // namespace

int main() {
    std::cout << "\n"
              << lacuna::cli::terminal::bold("=== Lacuna Native C++ Unit Tests ===") << "\n";

    run_test("RLE Compressor Roundtrip", test_rle_roundtrip);
    run_test("Canonical Huffman Roundtrip", test_huffman_roundtrip);
    run_test("LZ77 Roundtrip & Corruption", test_lz77_roundtrip_and_corruption);
    run_test("v2 Chunked Container & CRC-32", test_v2_container_and_crc32);
    run_test("File & Chunk Header Serialization", test_header_serialization);
    run_test("Terminal Utilities & JSON Escaping", test_terminal_and_json_escape);
    run_test("Space Loss Store Fallback", test_space_loss_store_fallback);
    run_test("RLE/Huffman Edge Cases & Benchmark", test_rle_huffman_corruption_edges);

    std::cout << "\nAssertions: " << total_assertions << " | Failures: " << failed_assertions
              << "\n";

    if (failed_assertions == 0) {
        std::cout << lacuna::cli::terminal::green("✔ All unit tests passed successfully!")
                  << "\n\n";
        return 0;
    }

    std::cout << lacuna::cli::terminal::red("✖ Some unit tests failed.") << "\n\n";
    return 1;
}
