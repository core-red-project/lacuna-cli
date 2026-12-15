# Changelog

All notable changes to **Lacuna** are documented here.

This project follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/)
and [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

---

## [Unreleased]

---

## [0.2.0] — 2026-12-15

### Added

- **`.lac` v2 Chunked Container & CRC-32**: Added 256 KiB streaming chunk container (`FileHeader` + `ChunkHeader` + EOF sentinel) with per-chunk IEEE 802.3 CRC-32 verification, trailing-data checks, and `lacuna info -` stdin inspection.
- **New Codecs (`Store`, `LZ77`, `Deflate`)**: Added `Store` (`0x00`) zero-expansion fallback, `LZ77` (`0x03`) sliding-window compressor, and `Deflate` (`0x04`) chained `LZ77 + Canonical Huffman` codec.
- **CLI Surface & Safety**: Added `completions <shell>` (`bash`, `zsh`, `fish`, `powershell`), hidden `man` page generator, `--no-color`, `-f`/`--force` overwrite protection, JSON string escaping (`escape_json`), and documented exit code `2` for usage errors.
- **Documentation & Benchmarks**: Added `docs/glossary.md`, `docs/benchmarks.md` with recorded `hyperfine` baselines, `docs/assets/lacuna-banner.png`, and complete Doxygen/CDoc comments across public headers.
- **Build, Coverage & Automation**: Added `CMakePresets.json` (`dev`, `release`, `coverage`), `ENABLE_COVERAGE` with `llvm-cov` (`just coverage` enforcing >= 90% line coverage), `cliff.toml`, `.editorconfig`, `.gitattributes`, `.githooks/`, commit validation scripts, and `.github/dependabot.yml`.
- **Test Fixtures & Edge-Case Suite**: Added `tests/fixtures/` (`sample.txt`, `config.json`, `empty.bin`, `incompressible.bin`) and unit tests for corruption handling, CRC-32 tampering, space expansion, multi-buffer streams, cursor preservation, and CLI routing.

### Changed

- **Canonical Huffman**: Replaced raw `uint64_t` frequency tables with compact canonical `(symbol, bit_length)` headers (<= 512 bytes) and strict trailing-byte validation.
- **Modular Layout & DRY Refactors**: Reorganized `src/utils/` into `src/cli/`, `src/io/`, and `src/benchmark/`; extracted `lacuna_core` (including `cli.cpp`), centralized `make_compressor()` and `parse_algo_id()`, shared `flush_output_buffer()`, and streamed `benchmark` trials directly from disk.
- **Task Runner & CI/Release**: Updated `Justfile` with non-mutating `format-check`, strict `lint` (`clang-tidy`, `shellcheck`, `shfmt`, `actionlint`), `bench`, `package`, and `changelog`; updated `ci.yml` and `release.yml` with pinned action SHAs, Linux/macOS (Apple Silicon)/Windows matrices, and `SHA256SUMS`.
- **RLE Compression Buffering**: Buffered RLE compression output in 64 KB chunks to reduce stream write overhead.

### Fixed

- **Huffman Stream & Corruption Safety**: Preserved caller stream cursor position (`tellg`/`seekg`) with non-seekable fallback in `HuffmanCompressor::compress`, and rejected duplicate symbols, zero-frequency entries, and `uint64_t` frequency-sum overflows in `HuffmanCompressor::decompress`.
- **RLE Decompression Overflow Guard**: Replaced `total_decompressed + count > expected_size` with overflow-safe `count > expected_size - total_decompressed`.
- **Static Analysis Compliance**: Resolved `clang-tidy` warnings-as-errors findings (`modernize-use-ranges`, `bugprone-signed-bitwise`, `bugprone-exception-escape`, `readability-identifier-naming`).

---

## [0.1.1] — 2026-08-27

### Added

- **Modern CLI Terminal UX**: Styled ANSI colors, indicators (`✔`, `✖`, `ℹ`, `✦`), and strict `NO_COLOR`/TTY detection.
- **Flexible Argument Parsing**: Standard flags `-o/--output`, `-a/--algo`, `-q/--quiet`, `-v/--verbose`, `-h/--help`, `-V/--version`.
- **Structured JSON Output**: Flag `--json` across `info`, `compress`, and `benchmark` for CI pipelines and AI agents.
- **UNIX Pipe Composability**: Full streaming support for standard streams with `-` (`cat data | lacuna compress - -o output.lac`).
- **Typo Suggester**: Intelligent command and algorithm suggestions based on Levenshtein distance (*"Did you mean: compress?"*).
- **Benchmark Progress Feedback**: Dynamic interactive progress indicators during directory benchmarking.
- **Native C++ Unit Test Runner**: High-speed in-memory unit tests in `tests/unit_tests.cpp` covering compression algorithms, headers, and terminal utilities.
- **Task Runner Integration**: Justfile recipes for development, building, testing, linting, formatting, and installation.

---

## [0.1.0] — 2026-06-15

### Added

- **Initial Suite Release**: Multi-algorithm CLI compression tool for the Sxnnyside Project ecosystem.
- **RleCompressor**: Binary Run-Length Encoding engine.
- **HuffmanCompressor**: High-performance, bit-level Huffman Coding engine with deterministic leaf comparator.
- **In-Memory Trial Benchmarks**: Sequentially evaluates algorithms in memory to dynamically write the smallest size.
- **Directory Benchmarking Command**: Recursively scans and timed-benchmarks `.json`, `.yaml`, `.yml`, `.toml`, and `.txt` files, producing a clean ASCII report.
- **Onboarding UX**: Typography layouts, tips, and command explanations.
- **Robust Error Handling**: Non-zero exits on header version mismatches, table corruption, payload truncation, or empty-file failures.

---

[Unreleased]: https://github.com/core-red-project/lacuna-cli/compare/v0.2.0...HEAD
[0.2.0]: https://github.com/core-red-project/lacuna-cli/compare/v0.1.1...v0.2.0
[0.1.1]: https://github.com/core-red-project/lacuna-cli/compare/v0.1.0...v0.1.1
[0.1.0]: https://github.com/core-red-project/lacuna-cli/releases/tag/v0.1.0
