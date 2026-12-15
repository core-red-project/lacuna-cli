# Glossary

Domain terms used across **Lacuna**.

| Term | Meaning |
|---|---|
| **Archive (`.lac` v2)** | Chunked binary container consisting of a 6-byte `FileHeader`, one or more 13-byte `ChunkHeader` + payload blocks, and an EOF sentinel (`raw_size = 0`). |
| **Chunk** | Independent 256 KiB (default) uncompressed slice encoded with its own winning algorithm and verified with a 32-bit CRC. |
| **CRC-32** | Standard IEEE 802.3 32-bit cyclic redundancy check computed over each chunk's uncompressed bytes and verified on decompression. |
| **Store (`0x00`)** | Uncompressed chunk encoding selected automatically when no compressor reduces the chunk size. |
| **RLE (`0x01`)** | Byte-stream Run-Length Encoding of contiguous repeated bytes as `(count, value)` pairs. |
| **Canonical Huffman (`0x02`)** | Prefix-free bit-level entropy encoding storing compact `(symbol, bit_length)` pairs (≤ 512 bytes) in deterministic canonical order. |
| **LZ77 (`0x03`)** | LZSS sliding-window dictionary compression (4096-byte window, 3-byte hash) encoding repeated byte sequences alongside literals. |
| **Deflate (`0x04`)** | Chained two-stage compression running `LZ77` followed by `Canonical Huffman` on each chunk. |
| **Benchmark** | Directory scan comparing Store, RLE, Huffman, LZ77, and Deflate throughput and compression ratio across all non-hidden files. |
