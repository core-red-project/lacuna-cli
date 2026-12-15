#!/usr/bin/env bash
# End-to-end process smoke tests for real stdin/stdout pipes and on-disk CRC-32 tampering.
set -euo pipefail

LACUNA_BIN="${1:-./build/release/lacuna}"
TEMP_DIR=""

cleanup() {
  if [[ -n "$TEMP_DIR" && -d "$TEMP_DIR" ]]; then
    rm -rf "$TEMP_DIR"
  fi
}
trap cleanup EXIT

main() {
  if [[ ! -f "$LACUNA_BIN" ]]; then
    echo "[-] ERROR: Binary not found at $LACUNA_BIN. Please build first." >&2
    exit 1
  fi

  TEMP_DIR="$(mktemp -d)"
  printf '%s\n' "Hello, Lacuna! Pipe integration payload: AAAAAAAAAAAAAAAAAAAA BBBBBBBBB." >"$TEMP_DIR/original.txt"

  # Real UNIX pipe streaming (stdin -> stdout -> file -> stdin -> file)
  "$LACUNA_BIN" compress - -o "$TEMP_DIR/pipe.lac" -q <"$TEMP_DIR/original.txt"
  "$LACUNA_BIN" info - <"$TEMP_DIR/pipe.lac" | grep -q "Version: 2"
  "$LACUNA_BIN" decompress - -o "$TEMP_DIR/pipe_decomp.txt" -q <"$TEMP_DIR/pipe.lac"
  if ! cmp -s "$TEMP_DIR/pipe_decomp.txt" "$TEMP_DIR/original.txt"; then
    echo "[-] ERROR: Pipe streaming roundtrip differs from original!" >&2
    exit 1
  fi
  echo "[+] UNIX Pipe Streaming (compress/info/decompress '-') Passed!"

  # On-disk CRC-32 tampering detection
  python3 -c 'import sys; b = bytearray(sys.stdin.buffer.read()); b[-15] ^= 0x01; sys.stdout.buffer.write(b)' \
    <"$TEMP_DIR/pipe.lac" >"$TEMP_DIR/corrupt.lac"
  if "$LACUNA_BIN" decompress "$TEMP_DIR/corrupt.lac" -o "$TEMP_DIR/corrupt.txt" 2>/dev/null; then
    echo "[-] ERROR: Expected CRC-32 failure on tampered .lac!" >&2
    exit 1
  fi
  echo "[+] On-disk CRC-32 Corruption Detection Passed!"
}

main "$@"
