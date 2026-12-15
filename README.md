# Lacuna

![Lacuna banner](docs/assets/lacuna-banner.png)

![Version](https://img.shields.io/badge/version-0.2.0-blue)
![License](https://img.shields.io/badge/License-MIT-green)
[![CI](https://github.com/core-red-project/lacuna-cli/actions/workflows/ci.yml/badge.svg)](https://github.com/core-red-project/lacuna-cli/actions/workflows/ci.yml)
![Platform](https://img.shields.io/badge/platform-linux%20%7C%20macos%20%7C%20windows-lightgrey)

<p align="center">
  <strong>Single binary ✦ Zero dependencies ✦ Bit-exact roundtrip</strong><br>
  <em>A minimalist, high-performance C++20 CLI data compression tool leveraging Store, RLE, Canonical Huffman, LZ77, and Deflate.</em>
</p>

<p align="center">
  <a href="#about">About</a> ✦
  <a href="#features">Features</a> ✦
  <a href="#install">Install</a> ✦
  <a href="#usage">Usage</a> ✦
  <a href="#commands">Commands</a> ✦
  <a href="#output--exit-codes">Exit Codes</a> ✦
  <a href="#architecture">Architecture</a> ✦
  <a href="#contributing">Contributing</a>
</p>

---

## About

**Lacuna** is a minimalist, zero-dependency, high-performance CLI data compression tool built for the Core Red Project realm within the Sxnnyside Project ecosystem.

It exists to provide clean, offline binary data compression without external dependencies, focusing on simplicity, extreme reliability, and strict modern C++20 systems standards.

It implements **Store**, **Run-Length Encoding (RLE)**, **Canonical Huffman Coding**, **LZ77**, and **Deflate** (chained LZ77 + Huffman) in a chunked `.lac` v2 container with per-chunk **CRC-32** integrity verification and automatic per-chunk algorithm selection.

### Philosophy

> *"An intentional absence: encoding silence and stripping redundancy to reveal the space left behind."*

Part of the Core Red Project realm within the Sxnnyside Project ecosystem.

## Features

- **Per-Chunk Auto-Selection (`Store` Fallback)**: Evaluates RLE, Canonical Huffman, LZ77, and Deflate per 256 KiB chunk, falling back to `Store` when compression does not reduce size.
- **Chunked `.lac` v2 & CRC-32 Integrity**: Constant-memory streaming (`O(chunk_size)`) with per-chunk IEEE 802.3 CRC-32 verification and trailing-data checks.
- **Overwrite Protection**: Refuses to overwrite existing destination files unless `-f, --force` is passed.
- **UNIX Pipe Composability**: Full `stdin`/`stdout` streaming support via `-`.
- **Machine-Readable JSON**: Structured `--json` output on `compress`, `info`, and `benchmark`.
- **Shell Completions & Man Page**: Built-in `completions` (`bash`, `zsh`, `fish`, `powershell`) and `man` page generation.

## Install

### Prebuilt Binaries

Download the archive for your platform (`x86_64-unknown-linux-gnu`, `aarch64-apple-darwin`, or `x86_64-pc-windows-msvc`) from [GitHub Releases](https://github.com/core-red-project/lacuna-cli/releases) and verify it against `SHA256SUMS`.

> **Note (Windows):** The Windows release binary is unsigned.

### From Source

**Prerequisites:**

- CMake (>= 3.21)
- C++20 Compiler (GCC >= 11, Clang >= 13, Apple Clang >= 14, or MSVC >= 19.30)
- `just` (>= 1.25)

```bash
git clone https://github.com/core-red-project/lacuna-cli.git
cd lacuna-cli

just install
just build
```

The release binary is produced at `build/release/lacuna`.

## Usage

```bash
# Compress a file using the best algorithm (RLE or Huffman auto-selected)
lacuna compress input.txt

# Compress a file specifying the algorithm explicitly
lacuna compress input.txt --algo huffman
lacuna compress input.txt --algo rle

# Compress via UNIX pipe
cat data.bin | lacuna compress - -o output.lac

# Decompress a compressed .lac file
lacuna decompress input.txt.lac

# Inspect metadata in JSON format
lacuna info input.txt.lac --json

# Benchmark RLE vs Huffman across a directory
lacuna benchmark ./data_dir
```

## Commands

| Command | Description |
|---|---|
| `compress <file> [algo]` | Compress a file or `-` (stdin) using `store`, `rle`, `huffman`, `lz77`, `deflate`, or `auto` |
| `decompress <file.lac>` | Decompress and verify a `.lac` archive to disk or `-` (stdout) |
| `info <file.lac>` | Inspect `.lac` v2 metadata and compression ratio (supports `-` stdin) |
| `benchmark <dir>` | Benchmark Store, RLE, Huffman, LZ77, and Deflate across all non-hidden files |
| `completions <shell>` | Print shell completions (`bash`, `zsh`, `fish`, `powershell`) |
| `help` | Display usage information (`-h`, `--help`) |
| `version` | Print `lacuna X.Y.Z` (`-V`, `--version`) |

**Global flags:** `-o, --output <path>`, `-a, --algo <store|rle|huffman|lz77|deflate|auto>`, `-f, --force`, `-q, --quiet`, `-v, --verbose`, `--json`, `--no-color` (also respects `NO_COLOR`), `-h, --help`, `-V, --version`.

## Output & Exit Codes

- `stdout` carries command data (compressed bytes when `-o -`, JSON when `--json`, help, version, completions).
- `stderr` carries diagnostics, progress, and errors.

| Code | Meaning |
|---|---|
| `0` | Success |
| `1` | Runtime failure (I/O error, corrupted header, compression failure) |
| `2` | Usage error (invalid flags, missing required arguments, unknown command) |

## Configuration

Lacuna is stateless and requires no configuration file. It respects `NO_COLOR` (standard environment variable) to disable ANSI colors.

## Benchmarks

See [docs/benchmarks.md](docs/benchmarks.md) for methodology and recorded baselines (`just bench`).

## Architecture

```
lacuna-cli/
├── src/
│   ├── main.cpp        # CLI entry point and command routing
│   ├── core/           # RLE and Huffman compression engines
│   ├── cli/            # Terminal styling, color, and typo suggestions
│   ├── io/             # Binary .lac header serialization and file I/O
│   └── benchmark/      # Directory scanner and algorithm benchmarking
└── tests/              # C++ unit tests, integration tests, and fixtures
```

## Contributing

Contributions are accepted. See [CONTRIBUTING.md](CONTRIBUTING.md) for guidelines.

Before contributing, read the [Code of Conduct](CODE_OF_CONDUCT.md).

## License

This project is licensed under **MIT** — see the [LICENSE](LICENSE) file for details.

---

<p align="center">
  <strong>Lacuna</strong> — A Core Red Project<br>
  <em>&copy; 2026 Sxnnyside Project</em>
</p>
