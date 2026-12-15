#include "benchmark.hpp"

#include <algorithm>
#include <chrono>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <ranges>
#include <sstream>

#include "cli/terminal.hpp"
#include "core/container.hpp"
#include "io/file_io.hpp"

namespace lacuna::benchmark {

namespace terminal = lacuna::cli::terminal;

namespace {

struct CountingStreamBuf : std::streambuf {
    size_t count{0};

protected:
    int_type overflow(int_type ch) override {
        if (ch != traits_type::eof()) {
            count++;
        }
        return ch;
    }

    std::streamsize xsputn(const char* /*s*/, std::streamsize n) override {
        count += static_cast<size_t>(n);
        return n;
    }
};

struct StreamTrialMetrics {
    uint64_t original_size{0};
    size_t compressed_size{0};
    double duration_ms{0.0};
    bool success{false};
};

StreamTrialMetrics run_file_trial(const std::filesystem::path& path, io::AlgoId algo) {
    StreamTrialMetrics metrics;
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        return metrics;
    }
    CountingStreamBuf count_buf;
    std::ostream sink(&count_buf);

    const auto start = std::chrono::high_resolution_clock::now();
    const auto stats = core::compress_stream(in, sink, algo);
    const auto end = std::chrono::high_resolution_clock::now();

    if (!stats) {
        return metrics;
    }
    const std::chrono::duration<double, std::milli> duration = end - start;
    metrics.original_size = stats->original_bytes;
    metrics.compressed_size = count_buf.count;
    metrics.duration_ms = duration.count();
    metrics.success = true;
    return metrics;
}

void scan_recursive(const std::filesystem::path& dir, std::vector<std::filesystem::path>& files) {
    std::error_code ec;
    for (const auto& entry : std::filesystem::directory_iterator(dir, ec)) {
        if (ec) {
            continue;
        }
        const std::string name = entry.path().filename().string();
        if (!name.empty() && name.front() == '.') {
            continue;
        }
        std::error_code type_ec;
        if (entry.is_regular_file(type_ec)) {
            files.push_back(entry.path());
        } else if (entry.is_directory(type_ec)) {
            scan_recursive(entry.path(), files);
        }
    }
}

std::string pad_right(std::string_view text, size_t width) {
    std::string out(text);
    if (out.size() < width) {
        out.append(width - out.size(), ' ');
    }
    return out;
}

double calc_ratio(size_t compressed, uint64_t original) {
    if (original == 0) {
        return 0.0;
    }
    return (1.0 - (static_cast<double>(compressed) / static_cast<double>(original))) * 100.0;
}

} // namespace

TrialResult run_trial(const std::string& original_data, uint8_t algo_id) {
    TrialResult result;
    result.algo_id = algo_id;

    if (algo_id > static_cast<uint8_t>(io::AlgoId::deflate)) {
        return result;
    }

    std::istringstream in(original_data, std::ios::binary);
    std::ostringstream out(std::ios::binary);

    const auto start = std::chrono::high_resolution_clock::now();
    const auto stats = core::compress_stream(in, out, static_cast<io::AlgoId>(algo_id));
    const auto end = std::chrono::high_resolution_clock::now();

    if (!stats) {
        return result;
    }

    const std::chrono::duration<double, std::milli> duration = end - start;
    result.duration_ms = duration.count();
    result.serialized_data = out.str();
    result.compressed_size = result.serialized_data.size();
    result.success = true;
    return result;
}

std::vector<std::filesystem::path> scan_directory(const std::filesystem::path& dir_path) {
    std::vector<std::filesystem::path> files;
    std::error_code ec;
    if (std::filesystem::exists(dir_path, ec) && std::filesystem::is_directory(dir_path, ec)) {
        scan_recursive(dir_path, files);
    }
    std::ranges::sort(files);
    return files;
}

bool run_benchmark(const std::filesystem::path& dir_path, bool json_output, bool quiet) {
    std::error_code ec;
    if (!std::filesystem::exists(dir_path, ec) || !std::filesystem::is_directory(dir_path, ec)) {
        std::cerr << terminal::icon_error() << " "
                  << terminal::red("Benchmark path is not a directory: ") << dir_path.string()
                  << "\n";
        return false;
    }

    const std::vector<std::filesystem::path> files = scan_directory(dir_path);

    if (files.empty()) {
        if (json_output) {
            std::cout << "{\"directory\": \"" << terminal::escape_json(dir_path.string())
                      << "\", \"files_count\": 0, \"results\": []}\n";
        } else if (!quiet) {
            std::cout << terminal::icon_info()
                      << " No regular files found in: " << dir_path.string() << "\n";
        }
        return true;
    }

    std::vector<BenchmarkResult> results;
    results.reserve(files.size());

    const bool show_progress = (!json_output && !quiet && terminal::is_color_enabled(std::cerr));
    size_t processed = 0;

    for (const auto& path : files) {
        processed++;
        if (show_progress) {
            std::cerr << "\r" << terminal::cyan("⠋") << " Benchmarking [" << processed << "/"
                      << files.size() << "] " << terminal::dim(path.filename().string()) << "..."
                      << std::flush;
        }

        const auto store_m = run_file_trial(path, io::AlgoId::store);
        const auto rle_m = run_file_trial(path, io::AlgoId::rle);
        const auto huff_m = run_file_trial(path, io::AlgoId::huffman);
        const auto lz77_m = run_file_trial(path, io::AlgoId::lz77);
        const auto def_m = run_file_trial(path, io::AlgoId::deflate);
        if (!store_m.success || !rle_m.success || !huff_m.success || !lz77_m.success ||
            !def_m.success) {
            continue;
        }

        BenchmarkResult res;
        std::error_code rel_ec;
        const auto rel = std::filesystem::relative(path, dir_path, rel_ec);
        res.file_name = rel_ec ? path.filename().string() : rel.string();
        res.original_size = store_m.original_size;
        res.rle_size = rle_m.compressed_size;
        res.huff_size = huff_m.compressed_size;
        res.lz77_size = lz77_m.compressed_size;
        res.deflate_size = def_m.compressed_size;
        res.rle_ratio = calc_ratio(res.rle_size, res.original_size);
        res.huff_ratio = calc_ratio(res.huff_size, res.original_size);
        res.lz77_ratio = calc_ratio(res.lz77_size, res.original_size);
        res.deflate_ratio = calc_ratio(res.deflate_size, res.original_size);
        res.rle_time_ms = rle_m.duration_ms;
        res.huff_time_ms = huff_m.duration_ms;
        res.lz77_time_ms = lz77_m.duration_ms;
        res.deflate_time_ms = def_m.duration_ms;

        size_t best_size = store_m.compressed_size;
        res.recommended_algo = "Store";
        if (res.rle_size < best_size) {
            best_size = res.rle_size;
            res.recommended_algo = "RLE";
        }
        if (res.huff_size < best_size) {
            best_size = res.huff_size;
            res.recommended_algo = "Huffman";
        }
        if (res.lz77_size < best_size) {
            best_size = res.lz77_size;
            res.recommended_algo = "LZ77";
        }
        if (res.deflate_size < best_size) {
            res.recommended_algo = "Deflate";
        }

        results.push_back(std::move(res));
    }

    if (show_progress) {
        std::cerr << "\r\033[K" << std::flush;
    }

    if (json_output) {
        std::cout << "{\n  \"directory\": \"" << terminal::escape_json(dir_path.string())
                  << "\",\n";
        std::cout << "  \"files_count\": " << results.size() << ",\n";
        std::cout << "  \"results\": [\n";
        for (size_t i = 0; i < results.size(); ++i) {
            const auto& r = results[i];
            std::cout << "    {\n";
            std::cout << "      \"file\": \"" << terminal::escape_json(r.file_name) << "\",\n";
            std::cout << "      \"original_bytes\": " << r.original_size << ",\n";
            std::cout << "      \"rle\": { \"bytes\": " << r.rle_size
                      << ", \"ratio_pct\": " << std::fixed << std::setprecision(2) << r.rle_ratio
                      << ", \"duration_ms\": " << std::setprecision(3) << r.rle_time_ms << " },\n";
            std::cout << "      \"huffman\": { \"bytes\": " << r.huff_size
                      << ", \"ratio_pct\": " << std::fixed << std::setprecision(2) << r.huff_ratio
                      << ", \"duration_ms\": " << std::setprecision(3) << r.huff_time_ms << " },\n";
            std::cout << "      \"lz77\": { \"bytes\": " << r.lz77_size
                      << ", \"ratio_pct\": " << std::fixed << std::setprecision(2) << r.lz77_ratio
                      << ", \"duration_ms\": " << std::setprecision(3) << r.lz77_time_ms << " },\n";
            std::cout << "      \"deflate\": { \"bytes\": " << r.deflate_size
                      << ", \"ratio_pct\": " << std::fixed << std::setprecision(2)
                      << r.deflate_ratio << ", \"duration_ms\": " << std::setprecision(3)
                      << r.deflate_time_ms << " },\n";
            std::cout << "      \"winner\": \"" << r.recommended_algo << "\"\n";
            std::cout << "    }" << (i + 1 < results.size() ? "," : "") << "\n";
        }
        std::cout << "  ]\n}\n";
        return true;
    }

    if (quiet) {
        return true;
    }

    constexpr size_t table_width = 112;
    std::cout << std::string(table_width, '-') << "\n";
    std::cout << "| " << terminal::bold(pad_right("File Name", 26)) << " | "
              << terminal::bold(pad_right("Orig Size", 10)) << " | "
              << terminal::bold(pad_right("RLE", 9)) << " | "
              << terminal::bold(pad_right("Huffman", 9)) << " | "
              << terminal::bold(pad_right("LZ77", 9)) << " | "
              << terminal::bold(pad_right("Deflate", 9)) << " | "
              << terminal::bold(pad_right("Best Time", 10)) << " | "
              << terminal::bold(pad_right("Winner", 8)) << " |\n";
    std::cout << std::string(table_width, '-') << "\n";

    for (const auto& res : results) {
        std::string fn = res.file_name;
        if (fn.size() > 26) {
            fn = "..." + fn.substr(fn.size() - 23);
        }

        auto fmt_pct = [](double val) {
            std::ostringstream ss;
            ss << std::fixed << std::setprecision(2) << val << "%";
            return ss.str();
        };

        double win_ms = 0.0;
        if (res.recommended_algo == "RLE") {
            win_ms = res.rle_time_ms;
        } else if (res.recommended_algo == "Huffman") {
            win_ms = res.huff_time_ms;
        } else if (res.recommended_algo == "LZ77") {
            win_ms = res.lz77_time_ms;
        } else if (res.recommended_algo == "Deflate") {
            win_ms = res.deflate_time_ms;
        }
        std::ostringstream time_ss;
        time_ss << std::fixed << std::setprecision(2) << win_ms << " ms";

        const std::string winner_padded = pad_right(res.recommended_algo, 8);
        std::string winner_styled = winner_padded;
        if (res.recommended_algo == "Deflate") {
            winner_styled = terminal::magenta(winner_padded);
        } else if (res.recommended_algo == "LZ77") {
            winner_styled = terminal::green(winner_padded);
        } else if (res.recommended_algo == "Huffman") {
            winner_styled = terminal::cyan(winner_padded);
        } else if (res.recommended_algo == "RLE") {
            winner_styled = terminal::yellow(winner_padded);
        }

        std::cout << "| " << pad_right(fn, 26) << " | "
                  << pad_right(std::to_string(res.original_size) + " B", 10) << " | "
                  << pad_right(fmt_pct(res.rle_ratio), 9) << " | "
                  << pad_right(fmt_pct(res.huff_ratio), 9) << " | "
                  << pad_right(fmt_pct(res.lz77_ratio), 9) << " | "
                  << pad_right(fmt_pct(res.deflate_ratio), 9) << " | "
                  << pad_right(time_ss.str(), 10) << " | " << winner_styled << " |\n";
    }

    std::cout << std::string(table_width, '-') << "\n";
    return true;
}

} // namespace lacuna::benchmark
