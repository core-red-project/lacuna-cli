#include <chrono>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#include "cli/cli.hpp"
#include "cli/terminal.hpp"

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

#define EXPECT_EQ(a, b) report_assert(((a) == (b)), #a " == " #b, __FILE__, __LINE__)
#define EXPECT_TRUE(cond) report_assert((cond), #cond, __FILE__, __LINE__)

struct CliResult {
    int code{0};
    std::string stdout_str;
    std::string stderr_str;
};

CliResult invoke_cli(std::initializer_list<const char*> args) {
    std::vector<std::string> storage;
    storage.reserve(args.size());
    for (const char* a : args) {
        storage.emplace_back(a);
    }
    std::vector<char*> argv;
    argv.reserve(storage.size());
    for (auto& s : storage) {
        argv.push_back(s.data());
    }

    std::ostringstream out_sink;
    std::ostringstream err_sink;
    auto* old_out = std::cout.rdbuf(out_sink.rdbuf());
    auto* old_err = std::cerr.rdbuf(err_sink.rdbuf());
    const int rc = lacuna::cli::run_cli(static_cast<int>(argv.size()), argv.data());
    std::cout.rdbuf(old_out);
    std::cerr.rdbuf(old_err);
    lacuna::cli::terminal::set_color_disabled(false);

    return CliResult{.code = rc, .stdout_str = out_sink.str(), .stderr_str = err_sink.str()};
}

template <typename Func>
void run_test(const std::string& name, Func fn) {
    std::cout << lacuna::cli::terminal::cyan("  ▶ ") << name << " ... " << std::flush;
    const int before = failed_assertions;
    const auto start = std::chrono::high_resolution_clock::now();
    fn();
    const auto end = std::chrono::high_resolution_clock::now();
    const std::chrono::duration<double, std::milli> ms = end - start;

    if (failed_assertions == before) {
        std::cout << lacuna::cli::terminal::green("PASSED") << " (" << std::fixed
                  << std::setprecision(2) << ms.count() << " ms)\n";
    } else {
        std::cout << lacuna::cli::terminal::red("FAILED") << "\n";
    }
}

void test_cli_help_version_and_onboarding() {
    auto r0 = invoke_cli({"lacuna"});
    EXPECT_EQ(r0.code, 0);
    EXPECT_TRUE(r0.stdout_str.find("Quick Start:") != std::string::npos);

    auto r_ver = invoke_cli({"lacuna", "--version"});
    EXPECT_EQ(r_ver.code, 0);
    EXPECT_TRUE(r_ver.stdout_str.find("lacuna 0.2.0") != std::string::npos);

    auto r_ver_cmd = invoke_cli({"lacuna", "version"});
    EXPECT_EQ(r_ver_cmd.code, 0);
    EXPECT_EQ(r_ver_cmd.stdout_str, r_ver.stdout_str);

    auto r_help = invoke_cli({"lacuna", "--help", "--no-color"});
    EXPECT_EQ(r_help.code, 0);
    EXPECT_TRUE(r_help.stdout_str.find("USAGE:") != std::string::npos);
    EXPECT_TRUE(r_help.stdout_str.find("COMMANDS:") != std::string::npos);
    EXPECT_TRUE(r_help.stdout_str.find("OPTIONS:") != std::string::npos);
    EXPECT_TRUE(r_help.stdout_str.find("EXAMPLES:") != std::string::npos);
}

void test_cli_argument_validation_and_suggestions() {
    auto r_typo = invoke_cli({"lacuna", "comprs"});
    EXPECT_EQ(r_typo.code, 2);
    EXPECT_TRUE(r_typo.stderr_str.find("Did you mean: compress") != std::string::npos);

    EXPECT_EQ(invoke_cli({"lacuna", "compress", "a.txt", "-o"}).code, 2);
    EXPECT_EQ(invoke_cli({"lacuna", "compress", "a.txt", "-a"}).code, 2);
    EXPECT_EQ(invoke_cli({"lacuna", "compress", "a.txt", "extra1", "extra2"}).code, 2);

    auto r_bad_algo = invoke_cli({"lacuna", "compress", "tests/fixtures/sample.txt", "-a", "hu"});
    EXPECT_EQ(r_bad_algo.code, 1);
    EXPECT_TRUE(r_bad_algo.stderr_str.find("Unknown algorithm") != std::string::npos);
}

void test_cli_completions_and_man() {
    auto bash_res = invoke_cli({"lacuna", "completions", "bash"});
    EXPECT_EQ(bash_res.code, 0);
    EXPECT_TRUE(bash_res.stdout_str.find("_lacuna_completions") != std::string::npos);

    auto zsh_res = invoke_cli({"lacuna", "completions", "zsh"});
    EXPECT_EQ(zsh_res.code, 0);
    EXPECT_TRUE(zsh_res.stdout_str.find("#compdef lacuna") != std::string::npos);

    auto fish_res = invoke_cli({"lacuna", "completions", "fish"});
    EXPECT_EQ(fish_res.code, 0);
    EXPECT_TRUE(fish_res.stdout_str.find("complete -c lacuna") != std::string::npos);

    auto ps_res = invoke_cli({"lacuna", "completions", "powershell"});
    EXPECT_EQ(ps_res.code, 0);
    EXPECT_TRUE(ps_res.stdout_str.find("Register-ArgumentCompleter") != std::string::npos);

    EXPECT_EQ(invoke_cli({"lacuna", "completions", "tcsh"}).code, 2);
    EXPECT_EQ(invoke_cli({"lacuna", "completions"}).code, 2);

    auto man_res = invoke_cli({"lacuna", "man"});
    EXPECT_EQ(man_res.code, 0);
    EXPECT_TRUE(man_res.stdout_str.find(".TH LACUNA 1") != std::string::npos);
}

void test_cli_compress_algorithms_and_json() {
    const auto tmp = std::filesystem::temp_directory_path() / "lacuna_cli_compress_suite";
    std::filesystem::create_directories(tmp);
    const std::string src_file = (tmp / "sample.txt").string();
    const std::string out_file = (tmp / "sample.txt.lac").string();
    {
        std::ofstream f(src_file, std::ios::binary);
        f << "Lacuna CLI compress test data AAAAAAAAAAAAAAAAAAAA BBBBBBBBBBBBBBBBBBBB";
    }

    EXPECT_EQ(invoke_cli({"lacuna", "compress"}).code, 1);
    EXPECT_EQ(invoke_cli({"lacuna", "compress", "tests/fixtures/does_not_exist.txt"}).code, 1);

    for (const char* algo : {"store", "rle", "huffman", "lz77", "deflate", "auto"}) {
        auto res = invoke_cli({"lacuna",
                               "compress",
                               src_file.c_str(),
                               "-a",
                               algo,
                               "-o",
                               out_file.c_str(),
                               "-f",
                               "--json"});
        EXPECT_EQ(res.code, 0);
        EXPECT_TRUE(res.stdout_str.find("\"status\": \"success\"") != std::string::npos);
        EXPECT_TRUE(res.stdout_str.find("\"chunks\":") != std::string::npos);
    }

    auto verbose_res = invoke_cli(
        {"lacuna", "compress", src_file.c_str(), "deflate", "-o", out_file.c_str(), "-f", "-v"});
    EXPECT_EQ(verbose_res.code, 0);
    EXPECT_TRUE(verbose_res.stdout_str.find("Compressed") != std::string::npos);

    std::filesystem::remove_all(tmp);
}

void test_cli_decompress_and_corruption() {
    const auto tmp = std::filesystem::temp_directory_path() / "lacuna_cli_decompress_suite";
    std::filesystem::create_directories(tmp);
    const std::string src_file = (tmp / "data.txt").string();
    const std::string lac_file = (tmp / "data.txt.lac").string();
    const std::string alt_lac = (tmp / "archive.bin").string();
    const std::string rest_file = (tmp / "restored.txt").string();
    {
        std::ofstream f(src_file, std::ios::binary);
        f << "Roundtrip payload for CLI decompression tests 1234567890!";
    }

    EXPECT_EQ(invoke_cli({"lacuna", "decompress"}).code, 1);
    EXPECT_EQ(invoke_cli({"lacuna", "decompress", "tests/fixtures/does_not_exist.lac"}).code, 1);
    EXPECT_EQ(
        invoke_cli({"lacuna", "compress", src_file.c_str(), "-o", lac_file.c_str(), "-q"}).code, 0);
    EXPECT_EQ(
        invoke_cli({"lacuna", "compress", src_file.c_str(), "-o", alt_lac.c_str(), "-q"}).code, 0);

    auto dec_json = invoke_cli(
        {"lacuna", "decompress", lac_file.c_str(), "-o", rest_file.c_str(), "-f", "--json"});
    EXPECT_EQ(dec_json.code, 0);
    EXPECT_TRUE(dec_json.stdout_str.find("\"restored_bytes\":") != std::string::npos);

    auto dec_verb =
        invoke_cli({"lacuna", "decompress", lac_file.c_str(), "-o", rest_file.c_str(), "-f", "-v"});
    EXPECT_EQ(dec_verb.code, 0);
    EXPECT_TRUE(dec_verb.stdout_str.find("Decompressed") != std::string::npos);

    // Default .decompressed suffix when input lacks .lac extension
    EXPECT_EQ(invoke_cli({"lacuna", "decompress", alt_lac.c_str(), "-q"}).code, 0);
    EXPECT_TRUE(std::filesystem::exists(alt_lac + ".decompressed"));

    // Invalid .lac file must fail decompression
    EXPECT_EQ(invoke_cli({"lacuna", "decompress", src_file.c_str(), "-f", "-q"}).code, 1);

    std::filesystem::remove_all(tmp);
}

void test_cli_overwrite_protection() {
    const auto tmp = std::filesystem::temp_directory_path() / "lacuna_cli_overwrite_suite";
    std::filesystem::create_directories(tmp);
    const std::string src_file = (tmp / "in.txt").string();
    const std::string out_file = (tmp / "in.txt.lac").string();
    {
        std::ofstream f(src_file, std::ios::binary);
        f << "Overwrite guard test payload";
    }

    EXPECT_EQ(
        invoke_cli({"lacuna", "compress", src_file.c_str(), "-o", out_file.c_str(), "-q"}).code, 0);
    auto blocked_comp =
        invoke_cli({"lacuna", "compress", src_file.c_str(), "-o", out_file.c_str(), "-q"});
    EXPECT_EQ(blocked_comp.code, 1);
    EXPECT_TRUE(blocked_comp.stderr_str.find("--force") != std::string::npos);

    auto blocked_dec = invoke_cli({"lacuna", "decompress", out_file.c_str(), "-q"});
    EXPECT_EQ(blocked_dec.code, 1);
    EXPECT_TRUE(blocked_dec.stderr_str.find("--force") != std::string::npos);

    EXPECT_EQ(invoke_cli({"lacuna", "decompress", out_file.c_str(), "-f", "-q"}).code, 0);

    // Same input/output path must be rejected even with --force (data-loss guard)
    auto same_path =
        invoke_cli({"lacuna", "compress", src_file.c_str(), "-o", src_file.c_str(), "-f", "-q"});
    EXPECT_EQ(same_path.code, 1);
    EXPECT_TRUE(same_path.stderr_str.find("same file") != std::string::npos);

    std::filesystem::remove_all(tmp);
}

void test_cli_info_and_benchmark() {
    const auto tmp = std::filesystem::temp_directory_path() / "lacuna_cli_info_suite";
    std::filesystem::create_directories(tmp);
    const std::string src_file = (tmp / "in.txt").string();
    const std::string lac_file = (tmp / "in.txt.lac").string();
    {
        std::ofstream f(src_file, std::ios::binary);
        f << "Info and benchmark CLI test payload AAAAAAAAAAAAA";
    }
    EXPECT_EQ(
        invoke_cli({"lacuna", "compress", src_file.c_str(), "-o", lac_file.c_str(), "-q"}).code, 0);

    EXPECT_EQ(invoke_cli({"lacuna", "info"}).code, 1);
    EXPECT_EQ(invoke_cli({"lacuna", "info", "tests/fixtures/does_not_exist.lac"}).code, 1);
    EXPECT_EQ(invoke_cli({"lacuna", "info", "tests/fixtures/sample.txt"}).code, 1);

    auto info_txt = invoke_cli({"lacuna", "info", lac_file.c_str()});
    EXPECT_EQ(info_txt.code, 0);
    EXPECT_TRUE(info_txt.stdout_str.find("Version: 2") != std::string::npos);

    auto info_json = invoke_cli({"lacuna", "info", lac_file.c_str(), "--json"});
    EXPECT_EQ(info_json.code, 0);
    EXPECT_TRUE(info_json.stdout_str.find("\"version\": 2") != std::string::npos);

    auto bench_json = invoke_cli({"lacuna", "benchmark", "tests/fixtures", "--json"});
    EXPECT_EQ(bench_json.code, 0);
    EXPECT_TRUE(bench_json.stdout_str.find("\"deflate\":") != std::string::npos);
    EXPECT_EQ(invoke_cli({"lacuna", "benchmark", "tests/fixtures/empty.bin"}).code, 1);

    std::filesystem::remove_all(tmp);
}

} // namespace

int main() {
    std::cout << "\n" << lacuna::cli::terminal::bold("=== Lacuna CLI Test Suite ===") << "\n";

    run_test("CLI Help, Version & Onboarding", test_cli_help_version_and_onboarding);
    run_test("CLI Argument Validation & Suggestions", test_cli_argument_validation_and_suggestions);
    run_test("CLI Shell Completions & Man Page", test_cli_completions_and_man);
    run_test("CLI Compress Algorithms & JSON", test_cli_compress_algorithms_and_json);
    run_test("CLI Decompress & Corruption Rejection", test_cli_decompress_and_corruption);
    run_test("CLI Overwrite Protection (--force)", test_cli_overwrite_protection);
    run_test("CLI Info & Benchmark Subcommands", test_cli_info_and_benchmark);

    std::cout << "\nAssertions: " << total_assertions << " | Failures: " << failed_assertions
              << "\n";

    if (failed_assertions == 0) {
        std::cout << lacuna::cli::terminal::green("✔ All CLI tests passed successfully!") << "\n\n";
        return 0;
    }

    std::cout << lacuna::cli::terminal::red("✖ Some CLI tests failed.") << "\n\n";
    return 1;
}
