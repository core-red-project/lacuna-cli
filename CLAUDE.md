# Lacuna

## Purpose
Zero-dependency, local-first C++20 CLI binary compression utility implementing Run-Length Encoding (RLE) and bit-level Huffman coding with trial-based auto-selection.

## Topology
**Monolithic** — single C++20 codebase (`lacuna_core` static library linked by the `lacuna` CLI executable and `unit_tests` binary), built with CMake (>= 3.21) and driven by the root `Justfile`. Supported distribution targets: Linux (`x86_64`), macOS Apple Silicon (`aarch64`), and Windows (`x86_64`).

## Commands
All project tasks are driven through `just`:

- `just install` — configure git hooks (`core.hooksPath .githooks`) and verify required build tools
- `just dev` — configure and build Debug with Address & UB Sanitizers (`build/dev/`)
- `just build` — produce Release build artifacts (`build/release/`)
- `just test` — run `ctest` (C++ unit tests + CLI integration tests)
- `just typecheck` — compile Release target with strict warnings (`-Wall -Wextra -Wpedantic -Werror` / `/W4 /WX`)
- `just lint` — run `clang-tidy`, `shellcheck`, `shfmt -d`, and `actionlint`
- `just format` — format C++ sources (`clang-format -i`) and shell scripts (`shfmt -w`)
- `just format-check` — verify C++ and shell formatting without modifying files
- `just check` — full non-mutating quality gate (`format-check`, `lint`, `typecheck`, `test`); must pass before any commit or push
- `just clean` — remove `build/` and temporary caches
- `just bench` — measure CLI startup and compression latency on `tests/fixtures/sample.txt` (outside `just check`)

## Where things go

| What | Where |
|---|---|
| CLI entry point & command routing | `src/main.cpp` |
| Terminal styling, color & suggestions | `src/cli/` |
| Compression algorithms (`RleCompressor`, `HuffmanCompressor`) | `src/core/` |
| Binary `.lac` header & file stream I/O | `src/io/` |
| Directory scanner & algorithm benchmarking | `src/benchmark/` |
| Unit tests, integration tests & fixtures | `tests/` |
| Commit validation & helper scripts | `scripts/` |
| Git hooks (`pre-commit`, `commit-msg`) | `.githooks/` |
| Documentation, glossary, benchmarks & banner | `docs/` |
| CI & release workflows | `.github/workflows/` |

(See `docs/glossary.md` for domain terms.)

## Conventions
- **Modern C++20**: favor RAII, value semantics, `std::string_view`, `std::span`, and `std::optional`; no raw owning pointers and no external runtime dependencies.
- **Naming**: `lower_snake_case` for functions, variables, and namespaces; `PascalCase` for classes, structs, and enums; trailing `_` for private members; `kebab-case` for CLI subcommands and `--long-flags`.
- **Error handling**: return explicit booleans or `std::optional` on failure; never leak file handles. Diagnostics and errors go to `stderr`; data goes to `stdout`. Exit codes: `0` success, `1` runtime failure, `2` usage error.
- **Formatting & lint**: `.clang-format` (LLVM-based, 4 spaces, 100 columns) and `.clang-tidy` (`WarningsAsErrors: '*'`). Shell scripts follow bash 3.2 compatibility (`#!/usr/bin/env bash`, `set -euo pipefail`, `shellcheck`, `shfmt`).
- **Git workflow**: Conventional Commits (`feat`, `fix`, `docs`, `style`, `refactor`, `perf`, `test`, `build`, `ci`, `chore`, `revert`) enforced by `.githooks/commit-msg` and CI.

## Do not
- Do not commit without `just check` passing or bypass hooks with `--no-verify`.
- Do not edit `build/`, `.animoria/`, or generated `compile_commands.json`.
- Do not add external runtime dependencies to `lacuna_core` or `lacuna`.
- Do not use `git archive` exclusions or floating action/runner versions in workflows.
