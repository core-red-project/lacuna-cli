#include "cli.hpp"

#include <array>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <optional>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

#include "benchmark/benchmark.hpp"
#include "cli/terminal.hpp"
#include "core/container.hpp"
#include "io/file_io.hpp"

namespace lacuna::cli {

namespace {

constexpr std::string_view lacuna_version = "0.2.0";

constexpr std::array<std::string_view, 7> known_commands =
    {"compress", "decompress", "info", "benchmark", "completions", "help", "version"};

constexpr std::array<std::string_view, 6> known_algos =
    {"store", "rle", "huffman", "lz77", "deflate", "auto"};

constexpr std::array<std::string_view, 14> known_flags = {"-o",
                                                          "--output",
                                                          "-a",
                                                          "--algo",
                                                          "-f",
                                                          "--force",
                                                          "-q",
                                                          "--quiet",
                                                          "-v",
                                                          "--verbose",
                                                          "--json",
                                                          "--no-color",
                                                          "-h",
                                                          "--help"};

struct CommandSpec {
    std::string_view name;
    std::string_view args;
    std::string_view summary;
};

struct OptionSpec {
    std::string_view flags;
    std::string_view arg;
    std::string_view summary;
};

constexpr std::array<CommandSpec, 7> command_specs = {{
    {.name = "compress",
     .args = "<file> [algo]",
     .summary = "Compress file (store, rle, huffman, lz77, deflate, auto)"},
    {.name = "decompress", .args = "<file.lac>", .summary = "Decompress .lac archive"},
    {.name = "info",
     .args = "<file.lac>",
     .summary = "Inspect .lac headers and metrics (supports '-')"},
    {.name = "benchmark",
     .args = "<dir>",
     .summary = "Benchmark Store, RLE, Huffman, LZ77, and Deflate"},
    {.name = "completions",
     .args = "<shell>",
     .summary = "Generate shell completions (bash, zsh, fish, powershell)"},
    {.name = "help", .args = "", .summary = "Show this help menu"},
    {.name = "version", .args = "", .summary = "Display version information"},
}};

constexpr std::array<OptionSpec, 9> option_specs = {{
    {.flags = "-o, --output",
     .arg = "<path>",
     .summary = "Custom destination output path (or '-' for stdout)"},
    {.flags = "-a, --algo",
     .arg = "<algo>",
     .summary = "Explicit algorithm (store|rle|huffman|lz77|deflate|auto)"},
    {.flags = "-f, --force", .arg = "", .summary = "Overwrite existing output file"},
    {.flags = "-q, --quiet", .arg = "", .summary = "Suppress non-error output"},
    {.flags = "-v, --verbose", .arg = "", .summary = "Show detailed execution diagnostics"},
    {.flags = "    --json",
     .arg = "",
     .summary = "Output machine-readable JSON (info, benchmark, compress)"},
    {.flags = "    --no-color", .arg = "", .summary = "Disable ANSI color output"},
    {.flags = "-h, --help", .arg = "", .summary = "Display help information"},
    {.flags = "-V, --version", .arg = "", .summary = "Display version information"},
}};

struct CliOptions {
    std::string command;
    std::string positional_target;
    std::optional<std::string> output_path;
    std::optional<std::string> algorithm;
    bool json_output{false};
    bool quiet{false};
    bool verbose{false};
    bool force{false};
    bool show_help{false};
    bool show_version{false};
};

void print_version() {
    std::cout << "lacuna " << lacuna_version << "\n";
}

void print_usage(std::ostream& os = std::cout) {
    using namespace lacuna::cli::terminal;
    os << bold("Lacuna") << " " << dim(std::string("v") + std::string(lacuna_version)) << " — "
       << "Minimalist binary data compression CLI\n\n"
       << bold("USAGE:\n") << "  lacuna <command> [options] <target>\n"
       << "  lacuna [options]\n\n"
       << bold("COMMANDS:\n");
    for (const auto& cmd : command_specs) {
        std::string sig(cmd.name);
        if (!cmd.args.empty()) {
            sig += ' ';
            sig += cmd.args;
        }
        const size_t pad = (sig.size() < 27) ? (27 - sig.size()) : 1;
        os << "  " << cyan(cmd.name);
        if (!cmd.args.empty()) {
            os << " " << cmd.args;
        }
        os << std::string(pad, ' ') << cmd.summary << "\n";
    }
    os << "\n" << bold("OPTIONS:\n");
    for (const auto& opt_spec : option_specs) {
        std::string sig(opt_spec.flags);
        if (!opt_spec.arg.empty()) {
            sig += ' ';
            sig += opt_spec.arg;
        }
        const size_t pad = (sig.size() < 27) ? (27 - sig.size()) : 1;
        os << "  " << yellow(opt_spec.flags);
        if (!opt_spec.arg.empty()) {
            os << " " << opt_spec.arg;
        }
        os << std::string(pad, ' ') << opt_spec.summary << "\n";
    }
    os << "\n"
       << bold("EXAMPLES:\n") << "  " << dim("# Compress with automatic per-chunk selection:")
       << "\n"
       << "  lacuna compress document.txt\n\n"
       << "  " << dim("# Compress via UNIX pipe:") << "\n"
       << "  cat data.bin | lacuna compress - -o output.lac\n\n"
       << "  " << dim("# Inspect compression ratio in JSON format:") << "\n"
       << "  lacuna info document.txt.lac --json\n\n"
       << "  " << dim("# Benchmark an entire data directory:") << "\n"
       << "  lacuna benchmark ./test_data\n";
}

void print_onboarding() {
    using namespace lacuna::cli::terminal;
    std::cout << "\n"
              << bold("  ┌─────────────────────────────────────────────────────────────┐\n")
              << bold("  │ ") << magenta("✦") << " " << bold(cyan("L A C U N A")) << " "
              << dim(std::string("v") + std::string(lacuna_version)) << "  "
              << dim("Core Red Project") << "                       │\n"
              << bold("  └─────────────────────────────────────────────────────────────┘\n") << "  "
              << dim("Zero-dependency chunked binary data compression") << "\n\n"
              << bold("  Quick Start:") << "\n"
              << "    " << cyan("lacuna compress") << " <input_file>        "
              << dim("Auto-select best algorithm per chunk") << "\n"
              << "    " << cyan("lacuna decompress") << " <file.lac>        "
              << dim("Verify CRC-32 & restore original file") << "\n"
              << "    " << cyan("lacuna info") << " <file.lac>              "
              << dim("Display compression ratio & metadata") << "\n"
              << "    " << cyan("lacuna benchmark") << " <directory>       "
              << dim("Compare algorithms across files") << "\n\n"
              << "  Run " << yellow("lacuna --help")
              << " for options, pipes, and JSON output flags.\n\n";
}

bool parse_cli_args(int argc, char** argv, CliOptions& opt) {
    std::vector<std::string_view> args;
    for (int i = 1; i < argc; ++i) {
        args.emplace_back(argv[i]);
    }

    if (args.empty()) {
        return true;
    }

    size_t idx = 0;
    while (idx < args.size()) {
        const std::string_view a = args[idx];

        if (a == "-h" || a == "--help" || a == "help") {
            opt.show_help = true;
            return true;
        }
        if (a == "-V" || a == "--version" || a == "version") {
            opt.show_version = true;
            return true;
        }
        if (a == "-q" || a == "--quiet") {
            opt.quiet = true;
            ++idx;
            continue;
        }
        if (a == "-v" || a == "--verbose") {
            opt.verbose = true;
            ++idx;
            continue;
        }
        if (a == "-f" || a == "--force") {
            opt.force = true;
            ++idx;
            continue;
        }
        if (a == "--json") {
            opt.json_output = true;
            ++idx;
            continue;
        }
        if (a == "--no-color") {
            terminal::set_color_disabled(true);
            ++idx;
            continue;
        }
        if (a == "-o" || a == "--output") {
            if (idx + 1 >= args.size()) {
                std::cerr << terminal::icon_error() << " "
                          << terminal::red("Option requires argument: ") << a << "\n";
                return false;
            }
            opt.output_path = std::string(args[++idx]);
            ++idx;
            continue;
        }
        if (a == "-a" || a == "--algo" || a == "--algorithm") {
            if (idx + 1 >= args.size()) {
                std::cerr << terminal::icon_error() << " "
                          << terminal::red("Option requires argument: ") << a << "\n";
                return false;
            }
            opt.algorithm = std::string(args[++idx]);
            ++idx;
            continue;
        }

        if (opt.command.empty()) {
            opt.command = std::string(a);
        } else if (opt.positional_target.empty()) {
            opt.positional_target = std::string(a);
        } else if (!opt.algorithm && io::parse_algo_id(a).has_value()) {
            opt.algorithm = std::string(a);
        } else {
            std::cerr << terminal::icon_error() << " " << terminal::red("Unexpected argument: ")
                      << a << "\n";
            return false;
        }
        ++idx;
    }

    return true;
}

bool check_overwrite_allowed(const std::string& input_path,
                             const std::string& out_dest,
                             bool force) {
    if (out_dest == "-") {
        return true;
    }
    std::error_code ec;
    if (input_path != "-" && std::filesystem::exists(out_dest, ec) &&
        std::filesystem::equivalent(input_path, out_dest, ec)) {
        std::cerr << terminal::icon_error() << " "
                  << terminal::red("Input and output paths refer to the same file: ") << out_dest
                  << "\n";
        return false;
    }
    if (force) {
        return true;
    }
    if (std::filesystem::exists(out_dest, ec)) {
        std::cerr << terminal::icon_error() << " " << terminal::red("Output file already exists: ")
                  << out_dest << " (use --force to overwrite)\n";
        return false;
    }
    return true;
}

std::istream* open_input_stream(const std::string& input_path,
                                std::ifstream& file_in,
                                bool require_regular_file) {
    if (input_path == "-") {
        return &std::cin;
    }
    if (require_regular_file && !io::get_file_size(input_path)) {
        std::cerr << terminal::icon_error() << " "
                  << terminal::red("Input file does not exist or is not a regular file: ")
                  << input_path << "\n";
        return nullptr;
    }
    file_in.open(input_path, std::ios::binary);
    if (!file_in) {
        std::cerr << terminal::icon_error() << " " << terminal::red("Failed to open input file: ")
                  << input_path << "\n";
        return nullptr;
    }
    return &file_in;
}

std::ostream* open_output_stream(const std::string& out_dest, std::ofstream& file_out) {
    if (out_dest == "-") {
        return &std::cout;
    }
    file_out.open(out_dest, std::ios::binary);
    if (!file_out) {
        std::cerr << terminal::icon_error() << " "
                  << terminal::red("Failed to open output file for writing: ") << out_dest << "\n";
        return nullptr;
    }
    return &file_out;
}

std::optional<io::AlgoId> parse_algo_mode(const std::optional<std::string>& algo_opt) {
    if (!algo_opt) {
        return io::AlgoId::auto_select;
    }
    if (const auto parsed = io::parse_algo_id(*algo_opt)) {
        return parsed;
    }

    const std::string_view s = *algo_opt;
    std::cerr << terminal::icon_error() << " " << terminal::red("Unknown algorithm: '") << s
              << "'\n";
    const std::string suggestion = terminal::find_suggestion(s, known_algos);
    if (!suggestion.empty()) {
        std::cerr << "  " << terminal::dim("Did you mean: ") << terminal::yellow(suggestion)
                  << "?\n";
    }
    return std::nullopt;
}

bool handle_compress(const CliOptions& opt) {
    using namespace lacuna::cli::terminal;
    const std::string& input_path = opt.positional_target;

    if (input_path.empty()) {
        std::cerr << icon_error() << " " << red("Missing target input file for compression.")
                  << "\n";
        print_usage(std::cerr);
        return false;
    }

    const auto mode_opt = parse_algo_mode(opt.algorithm);
    if (!mode_opt) {
        return false;
    }

    const std::string out_dest =
        opt.output_path.value_or(input_path == "-" ? "-" : (input_path + ".lac"));
    if (!check_overwrite_allowed(input_path, out_dest, opt.force)) {
        return false;
    }

    std::ifstream file_in;
    std::istream* in_ptr = open_input_stream(input_path, file_in, true);
    if (in_ptr == nullptr) {
        return false;
    }

    std::ofstream file_out;
    std::ostream* out_ptr = open_output_stream(out_dest, file_out);
    if (out_ptr == nullptr) {
        return false;
    }

    const auto start_time = std::chrono::high_resolution_clock::now();
    const auto stats = core::compress_stream(*in_ptr, *out_ptr, *mode_opt);
    const auto end_time = std::chrono::high_resolution_clock::now();
    const std::chrono::duration<double, std::milli> elapsed = end_time - start_time;

    if (!stats) {
        std::cerr << icon_error() << " " << red("Compression failed for: ") << input_path << "\n";
        if (out_dest != "-") {
            file_out.close();
            std::error_code ec;
            std::filesystem::remove(out_dest, ec);
        }
        return false;
    }

    const double ratio = (stats->original_bytes > 0)
                             ? ((1.0 - static_cast<double>(stats->compressed_bytes) /
                                           static_cast<double>(stats->original_bytes)) *
                                100.0)
                             : 0.0;
    const std::string_view selected_name = io::algo_name(stats->selected_algo);

    if (opt.json_output && out_dest != "-") {
        std::cout << "{\n"
                  << "  \"status\": \"success\",\n"
                  << "  \"input\": \"" << escape_json(input_path == "-" ? "<stdin>" : input_path)
                  << "\",\n"
                  << "  \"output\": \"" << escape_json(out_dest) << "\",\n"
                  << "  \"algorithm\": \"" << selected_name << "\",\n"
                  << "  \"chunks\": " << stats->chunk_count << ",\n"
                  << "  \"original_bytes\": " << stats->original_bytes << ",\n"
                  << "  \"compressed_bytes\": " << stats->compressed_bytes << ",\n"
                  << std::fixed << std::setprecision(2) << "  \"ratio_pct\": " << ratio << ",\n"
                  << "  \"duration_ms\": " << elapsed.count() << "\n"
                  << "}\n";
    } else if (!opt.quiet && out_dest != "-") {
        std::ostringstream ratio_ss;
        ratio_ss << std::fixed << std::setprecision(2) << ratio << "%";
        std::cout << icon_success() << " " << bold("Compressed") << " " << cyan(input_path)
                  << " -> " << bold(out_dest) << "\n"
                  << "  " << dim("Algorithm:") << " " << yellow(selected_name) << " "
                  << dim("│ Size:") << " " << format_bytes(stats->original_bytes) << " -> "
                  << format_bytes(stats->compressed_bytes) << " " << dim("│ Ratio:") << " "
                  << (ratio >= 0.0 ? green(ratio_ss.str()) : red(ratio_ss.str())) << "\n";
        if (opt.verbose) {
            std::cout << "  " << dim("Chunks:") << " " << stats->chunk_count << " "
                      << dim("│ Elapsed:") << " " << elapsed.count() << " ms\n";
        }
    }

    return true;
}

bool handle_decompress(const CliOptions& opt) {
    using namespace lacuna::cli::terminal;
    const std::string& input_path = opt.positional_target;

    if (input_path.empty()) {
        std::cerr << icon_error() << " " << red("Missing target .lac file for decompression.")
                  << "\n";
        print_usage(std::cerr);
        return false;
    }

    std::string out_dest;
    if (opt.output_path) {
        out_dest = *opt.output_path;
    } else if (input_path == "-") {
        out_dest = "-";
    } else if (std::string_view(input_path).ends_with(".lac")) {
        out_dest = input_path.substr(0, input_path.size() - 4);
    } else {
        out_dest = input_path + ".decompressed";
    }

    if (!check_overwrite_allowed(input_path, out_dest, opt.force)) {
        return false;
    }

    std::ifstream file_in;
    std::istream* in_ptr = open_input_stream(input_path, file_in, false);
    if (in_ptr == nullptr) {
        return false;
    }

    std::ofstream file_out;
    std::ostream* out_ptr = open_output_stream(out_dest, file_out);
    if (out_ptr == nullptr) {
        return false;
    }

    const auto start_time = std::chrono::high_resolution_clock::now();
    const auto stats = core::decompress_stream(*in_ptr, *out_ptr);
    const auto end_time = std::chrono::high_resolution_clock::now();
    const std::chrono::duration<double, std::milli> elapsed = end_time - start_time;

    if (!stats) {
        std::cerr << icon_error() << " "
                  << red("Decompression failed, CRC-32 mismatch, or corrupted payload in: ")
                  << input_path << "\n";
        if (out_dest != "-") {
            file_out.close();
            std::error_code ec;
            std::filesystem::remove(out_dest, ec);
        }
        return false;
    }

    if (opt.json_output && out_dest != "-") {
        std::cout << "{\n"
                  << "  \"status\": \"success\",\n"
                  << "  \"input\": \"" << escape_json(input_path == "-" ? "<stdin>" : input_path)
                  << "\",\n"
                  << "  \"output\": \"" << escape_json(out_dest) << "\",\n"
                  << "  \"chunks\": " << stats->chunk_count << ",\n"
                  << "  \"restored_bytes\": " << stats->restored_bytes << ",\n"
                  << "  \"duration_ms\": " << elapsed.count() << "\n"
                  << "}\n";
    } else if (!opt.quiet && out_dest != "-") {
        std::cout << icon_success() << " " << bold("Decompressed") << " " << cyan(input_path)
                  << " -> " << bold(out_dest) << " " << dim("(")
                  << format_bytes(stats->restored_bytes) << dim(")") << "\n";
        if (opt.verbose) {
            std::cout << "  " << dim("Chunks:") << " " << stats->chunk_count << " "
                      << dim("│ Elapsed:") << " " << elapsed.count() << " ms\n";
        }
    }

    return true;
}

bool handle_info(const CliOptions& opt) {
    using namespace lacuna::cli::terminal;
    const std::string& input_path = opt.positional_target;

    if (input_path.empty()) {
        std::cerr << icon_error() << " " << red("Missing target .lac file for info inspection.")
                  << "\n";
        print_usage(std::cerr);
        return false;
    }

    std::ifstream file_in;
    std::istream* in_ptr = open_input_stream(input_path, file_in, true);
    if (in_ptr == nullptr) {
        return false;
    }

    const auto info = core::inspect_stream(*in_ptr);
    if (!info) {
        std::cerr << icon_error() << " " << red("Invalid or corrupted .lac stream: ") << input_path
                  << "\n";
        return false;
    }

    const std::string_view algo_str = io::algo_name(info->mode_algo);
    const double ratio = (info->original_bytes > 0)
                             ? ((1.0 - (static_cast<double>(info->compressed_bytes) /
                                        static_cast<double>(info->original_bytes))) *
                                100.0)
                             : 0.0;

    if (opt.json_output) {
        std::cout << "{\n"
                  << "  \"file\": \"" << escape_json(input_path == "-" ? "<stdin>" : input_path)
                  << "\",\n"
                  << "  \"algorithm\": \"" << algo_str << "\",\n"
                  << "  \"version\": " << static_cast<int>(info->version) << ",\n"
                  << "  \"chunks\": " << info->chunk_count << ",\n"
                  << "  \"original_size\": " << info->original_bytes << ",\n"
                  << "  \"compressed_size\": " << info->compressed_bytes << ",\n"
                  << std::fixed << std::setprecision(2) << "  \"ratio\": " << ratio << "\n"
                  << "}\n";
    } else {
        std::cout << "Algorithm: " << algo_str << "\n";
        std::cout << "Original Size: " << info->original_bytes << " bytes\n";
        std::cout << "Compressed Size: " << info->compressed_bytes << " bytes\n";
        std::cout << std::fixed << std::setprecision(2);
        std::cout << "Ratio: " << ratio << "%\n";
        std::cout << "Chunks: " << info->chunk_count << "\n";
        std::cout << "Version: " << static_cast<int>(info->version) << "\n";
    }

    return true;
}

std::string join_words(std::span<const std::string_view> items, std::string_view sep) {
    std::string out;
    for (size_t i = 0; i < items.size(); ++i) {
        if (i > 0) {
            out += sep;
        }
        out += items[i];
    }
    return out;
}

int handle_completions(const std::string& shell) {
    if (shell == "bash") {
        std::cout << "_lacuna_completions() {\n"
                  << "    local cur=\"${COMP_WORDS[COMP_CWORD]}\"\n"
                  << "    if [[ ${COMP_CWORD} -eq 1 ]]; then\n"
                  << "        COMPREPLY=( $(compgen -W \"" << join_words(known_commands, " ")
                  << "\" -- \"${cur}\") )\n"
                  << "    else\n"
                  << "        COMPREPLY=( $(compgen -W \"" << join_words(known_flags, " ")
                  << " -V --version\" -- \"${cur}\") )\n"
                  << "    fi\n"
                  << "}\n"
                  << "complete -F _lacuna_completions lacuna\n";
        return 0;
    }
    if (shell == "zsh") {
        std::cout << "#compdef lacuna\n"
                  << "_lacuna() {\n"
                  << "    local -a commands\n"
                  << "    commands=(\n"
                  << "        'compress:Compress a file (" << join_words(known_algos, ", ")
                  << ")'\n"
                  << "        'decompress:Decompress a .lac archive'\n"
                  << "        'info:Inspect .lac headers and compression metrics'\n"
                  << "        'benchmark:Benchmark algorithms across a directory'\n"
                  << "        'completions:Generate shell completions'\n"
                  << "        'help:Show help information'\n"
                  << "        'version:Display version information'\n"
                  << "    )\n"
                  << "    _describe 'command' commands\n"
                  << "}\n"
                  << "compdef _lacuna lacuna\n";
        return 0;
    }
    if (shell == "fish") {
        for (std::string_view cmd : known_commands) {
            std::cout << "complete -c lacuna -n '__fish_use_subcommand' -a " << cmd << "\n";
        }
        return 0;
    }
    if (shell == "powershell") {
        std::cout << "Register-ArgumentCompleter -Native -CommandName lacuna -ScriptBlock {\n"
                  << "    param($wordToComplete, $commandAst, $cursorPosition)\n"
                  << "    @('" << join_words(known_commands, "','") << "') |\n"
                  << "        Where-Object { $_ -like \"$wordToComplete*\" } |\n"
                  << "        ForEach-Object { "
                     "[System.Management.Automation.CompletionResult]::new($_, $_, "
                     "'ParameterValue', $_) }\n"
                  << "}\n";
        return 0;
    }

    std::cerr << terminal::icon_error() << " " << terminal::red("Unsupported shell: '") << shell
              << "'. Expected one of: bash, zsh, fish, powershell.\n";
    return 2;
}

void print_man_page() {
    std::cout << ".TH LACUNA 1 \"2026\" \"lacuna " << lacuna_version << "\" \"User Commands\"\n"
              << ".SH NAME\nlacuna \\- minimalist binary data compression CLI\n"
              << ".SH SYNOPSIS\n.B lacuna\n\\fI<command>\\fR [\\fIoptions\\fR] [\\fItarget\\fR]\n"
              << ".SH DESCRIPTION\nZero-dependency chunked binary compression using Store, RLE, "
                 "Canonical Huffman, LZ77, and Deflate.\n"
              << ".SH COMMANDS\n";
    for (const auto& cmd : command_specs) {
        std::cout << ".TP\n.B " << cmd.name;
        if (!cmd.args.empty()) {
            std::cout << " " << cmd.args;
        }
        std::cout << "\n" << cmd.summary << "\n";
    }
    std::cout << ".SH OPTIONS\n";
    for (const auto& opt_spec : option_specs) {
        std::cout << ".TP\n.B " << opt_spec.flags;
        if (!opt_spec.arg.empty()) {
            std::cout << " " << opt_spec.arg;
        }
        std::cout << "\n" << opt_spec.summary << "\n";
    }
    std::cout << ".SH EXIT STATUS\n0 success, 1 runtime failure, 2 usage error.\n";
}

} // namespace

int run_cli(int argc, char** argv) {
    CliOptions opt;
    if (!parse_cli_args(argc, argv, opt)) {
        return 2;
    }

    if (opt.show_version) {
        print_version();
        return 0;
    }

    if (opt.show_help) {
        print_usage(std::cout);
        return 0;
    }

    if (opt.command.empty()) {
        print_onboarding();
        return 0;
    }

    if (opt.command == "compress" || opt.command == "c") {
        return handle_compress(opt) ? 0 : 1;
    }
    if (opt.command == "decompress" || opt.command == "d") {
        return handle_decompress(opt) ? 0 : 1;
    }
    if (opt.command == "info" || opt.command == "i") {
        return handle_info(opt) ? 0 : 1;
    }
    if (opt.command == "benchmark" || opt.command == "bench" || opt.command == "b") {
        const std::string dir = opt.positional_target.empty() ? "." : opt.positional_target;
        return benchmark::run_benchmark(dir, opt.json_output, opt.quiet) ? 0 : 1;
    }
    if (opt.command == "completions") {
        if (opt.positional_target.empty()) {
            std::cerr << terminal::icon_error() << " "
                      << terminal::red("Missing shell argument (bash, zsh, fish, powershell).")
                      << "\n";
            return 2;
        }
        return handle_completions(opt.positional_target);
    }
    if (opt.command == "man") {
        print_man_page();
        return 0;
    }

    std::cerr << terminal::icon_error() << " " << terminal::red("Unknown command: '") << opt.command
              << "'\n";

    const std::string suggestion = terminal::find_suggestion(opt.command, known_commands);
    if (!suggestion.empty()) {
        std::cerr << "  " << terminal::dim("Did you mean: ") << terminal::yellow(suggestion)
                  << "?\n\n";
    } else {
        std::cerr << "\n";
    }

    print_usage(std::cerr);
    return 2;
}

} // namespace lacuna::cli
