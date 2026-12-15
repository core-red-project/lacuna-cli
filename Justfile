# Task runner command surface

# Default recipe listing available commands
default:
    @just --list

# Install and bootstrap development dependencies and git hooks
install:
    @command -v cmake >/dev/null 2>&1 || { echo "[-] cmake not found in PATH" >&2; exit 1; }
    git config core.hooksPath .githooks
    cmake --preset release

# Configure and compile in development mode with sanitizers enabled
dev:
    cmake --preset dev
    cmake --build --preset dev

# Produce release build artifacts
build:
    cmake --preset release
    cmake --build --preset release

# Run the complete automated test suite
test: build
    ctest --preset release --output-on-failure

# Run compilation correctness check with strict compiler warnings
typecheck:
    cmake --preset release
    cmake --build --preset release

# Run static analysis and linter checks
lint:
    @command -v clang-tidy >/dev/null 2>&1 || { echo "[-] clang-tidy not found in PATH; install llvm/clang-tidy" >&2; exit 1; }
    @command -v shellcheck >/dev/null 2>&1 || { echo "[-] shellcheck not found in PATH" >&2; exit 1; }
    @command -v shfmt >/dev/null 2>&1 || { echo "[-] shfmt not found in PATH" >&2; exit 1; }
    @command -v actionlint >/dev/null 2>&1 || { echo "[-] actionlint not found in PATH" >&2; exit 1; }
    cmake --preset release >/dev/null
    find src -name '*.cpp' -print0 | xargs -0 clang-tidy -p build/release
    shellcheck scripts/*.sh tests/integration_test.sh .githooks/*
    shfmt -d scripts/*.sh tests/integration_test.sh .githooks/*
    actionlint .github/workflows/*.yml

# Apply code formatting
format:
    @command -v clang-format >/dev/null 2>&1 || { echo "[-] clang-format not found in PATH" >&2; exit 1; }
    @command -v shfmt >/dev/null 2>&1 || { echo "[-] shfmt not found in PATH" >&2; exit 1; }
    find src tests -type f \( -name '*.cpp' -o -name '*.hpp' \) -print0 | xargs -0 clang-format -i
    shfmt -w scripts/*.sh tests/integration_test.sh .githooks/*

# Verify code formatting without modifying files
format-check:
    @command -v clang-format >/dev/null 2>&1 || { echo "[-] clang-format not found in PATH" >&2; exit 1; }
    @command -v shfmt >/dev/null 2>&1 || { echo "[-] shfmt not found in PATH" >&2; exit 1; }
    find src tests -type f \( -name '*.cpp' -o -name '*.hpp' \) -print0 | xargs -0 clang-format --dry-run -Werror
    shfmt -d scripts/*.sh tests/integration_test.sh .githooks/*

# Full non-mutating quality gate
check: format-check lint typecheck test
    @echo "[+] Quality gate completed successfully!"

# Remove build artifacts and caches
clean:
    rm -rf build .cache dist RELEASE_NOTES.md

# --- extras

# Run unit and integration tests with source coverage (enforces >= 90% line coverage)
coverage:
    #!/usr/bin/env bash
    set -euo pipefail
    coverage_threshold=90
    rm -rf build/coverage/*.profraw build/coverage/default.profdata
    cmake --preset coverage
    cmake --build --preset coverage
    LLVM_PROFILE_FILE="$(pwd)/build/coverage/lacuna-%p.profraw" ctest --preset coverage --output-on-failure
    if command -v xcrun >/dev/null 2>&1; then
        profdata="xcrun llvm-profdata"
        cov="xcrun llvm-cov"
    else
        profdata="llvm-profdata"
        cov="llvm-cov"
    fi
    $profdata merge -sparse build/coverage/lacuna-*.profraw -o build/coverage/default.profdata
    report="$($cov report build/coverage/unit_tests -object build/coverage/cli_tests -object build/coverage/lacuna -instr-profile=build/coverage/default.profdata --ignore-filename-regex='(tests/|src/main\.cpp)')"
    echo "$report"
    line_cov="$(echo "$report" | awk '/^TOTAL/ { gsub(/%/, "", $(NF-3)); print $(NF-3) }')"
    awk -v actual="$line_cov" -v min="$coverage_threshold" 'BEGIN { if (actual + 0 < min + 0) { printf("[-] Line coverage %.2f%% < %d%%\n", actual, min); exit 1 } printf("[+] Line coverage %.2f%% >= %d%%\n", actual, min) }'

# Benchmark CLI startup and core compression on the committed fixture
bench: build
    #!/usr/bin/env bash
    set -euo pipefail
    bin="./build/release/lacuna"
    if [[ -f "./build/release/Release/lacuna.exe" ]]; then
        bin="./build/release/Release/lacuna.exe"
    fi
    tmp_out="$(mktemp)"
    trap 'rm -f "$tmp_out"' EXIT
    if command -v hyperfine >/dev/null 2>&1; then
        hyperfine --warmup 3 "$bin --version" "$bin compress tests/fixtures/sample.txt -o $tmp_out -q"
    else
        echo "[*] hyperfine not found; running single-pass timing"
        time "$bin" --version >/dev/null
        time "$bin" compress tests/fixtures/sample.txt -o "$tmp_out" -q
    fi

# Package release binary for TARGET and VERSION into dist/
package: build
    #!/usr/bin/env bash
    set -euo pipefail
    target="${TARGET:?TARGET must be set}"
    version="${VERSION:?VERSION must be set}"
    mkdir -p dist
    stage="$(mktemp -d)"
    trap 'rm -rf "$stage"' EXIT
    bin="./build/release/lacuna"
    if [[ -f "./build/release/Release/lacuna.exe" ]]; then
        bin="./build/release/Release/lacuna.exe"
        cp "$bin" "$stage/lacuna.exe"
    elif [[ -f "./build/release/lacuna.exe" ]]; then
        cp "./build/release/lacuna.exe" "$stage/lacuna.exe"
    else
        cp "$bin" "$stage/lacuna"
    fi
    cp README.md LICENSE "$stage/"
    if [[ "$target" == *windows* ]]; then
        out_zip="$(pwd)/dist/lacuna-${version}-${target}.zip"
        (cd "$stage" && 7z a -tzip "$out_zip" .) >/dev/null 2>&1 || \
            powershell -NoProfile -Command "Compress-Archive -Path '$(cygpath -w "$stage")\\*' -DestinationPath '$(cygpath -w "$out_zip")' -Force"
    else
        tar -czf "dist/lacuna-${version}-${target}.tar.gz" -C "$stage" .
    fi

# Generate RELEASE_NOTES.md for VERSION from Conventional Commits
changelog:
    #!/usr/bin/env bash
    set -euo pipefail
    version="${VERSION:?VERSION must be set}"
    git-cliff --tag "v${version}" --latest -o RELEASE_NOTES.md

# Install compiled binary to user or system bin path (default: ~/.local)
install-bin prefix=(env_var('HOME') + "/.local"): build
    cmake --install build/release --prefix {{prefix}}
    @echo "[+] lacuna binary installed to {{prefix}}/bin/lacuna"
