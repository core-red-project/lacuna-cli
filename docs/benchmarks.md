# Benchmarks

Performance baselines for **Lacuna** measured via `just bench` (`hyperfine --warmup 3`).

## Methodology

`just bench` measures two workloads:

1. **CLI startup**: `lacuna --version` wall-clock latency.
2. **Core compression**: `lacuna compress` on a fixed text fixture (`tests/fixtures/sample.txt`).

When `hyperfine` is installed, `just bench` runs warm-up and statistical iterations automatically; otherwise it falls back to timed shell invocations.

## Baselines

| Date | Machine | Command | Mean ± σ | Memory |
|---|---|---|---|---|
| 2026-12-15 | Apple Silicon (macOS, AppleClang 21, Release) | `./build/release/lacuna --version` | 1.4 ms ± 0.1 ms (min 1.3 ms, max 2.3 ms) | 1.5 MiB |
| 2026-12-15 | Apple Silicon (macOS, AppleClang 21, Release) | `./build/release/lacuna compress tests/fixtures/sample.txt -o <tmp> -q` | 2.1 ms ± 0.3 ms (min 2.0 ms, max 12.6 ms) | 1.7 MiB |

> Releases that regress a baseline by more than 10% are documented in [CHANGELOG.md](../CHANGELOG.md).
