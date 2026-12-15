#include "lz77.hpp"

#include <algorithm>
#include <array>
#include <vector>

namespace lacuna::core {

namespace {

constexpr size_t window_size = 4096;
constexpr size_t min_match = 3;
constexpr size_t max_match = 18;
constexpr size_t hash_size = 4096;
constexpr size_t stream_block_size = 65536;

uint32_t hash3(uint8_t a, uint8_t b, uint8_t c) {
    const uint32_t val = (static_cast<uint32_t>(a) << 10U) ^ (static_cast<uint32_t>(b) << 5U) ^
                         static_cast<uint32_t>(c);
    return val & (hash_size - 1U);
}

void encode_lzss_range(std::vector<uint8_t>& buf,
                       size_t& pos,
                       size_t safe_limit,
                       std::vector<int32_t>& head,
                       std::vector<char>& out_buf,
                       bool is_eof) {
    while (pos < safe_limit) {
        const size_t flag_idx = out_buf.size();
        out_buf.push_back(0);
        uint8_t flags = 0;

        for (unsigned int bit = 0; bit < 8 && (!is_eof || pos < buf.size()); ++bit) {
            size_t best_len = 0;
            size_t best_dist = 0;

            if (pos + min_match <= buf.size()) {
                const uint32_t h = hash3(buf[pos], buf[pos + 1], buf[pos + 2]);
                const int32_t prev = head[h];
                head[h] = static_cast<int32_t>(pos);

                if (prev >= 0) {
                    const auto prev_pos = static_cast<size_t>(prev);
                    const size_t dist = pos - prev_pos;
                    if (dist >= 1 && dist <= window_size) {
                        const size_t limit = std::min(max_match, buf.size() - pos);
                        size_t len = 0;
                        while (len < limit && buf[prev_pos + len] == buf[pos + len]) {
                            len++;
                        }
                        if (len >= min_match) {
                            best_len = len;
                            best_dist = dist;
                        }
                    }
                }
            }

            if (best_len >= min_match) {
                flags |= static_cast<uint8_t>(1U << bit);
                const auto dist_enc = static_cast<uint16_t>(best_dist - 1);
                const auto len_enc = static_cast<uint8_t>(best_len - min_match);
                const auto low = static_cast<uint8_t>(dist_enc & 0xFFU);
                const auto high =
                    static_cast<uint8_t>(((static_cast<unsigned int>(dist_enc) >> 8U) & 0x0FU) |
                                         ((static_cast<unsigned int>(len_enc) & 0x0FU) << 4U));
                out_buf.push_back(static_cast<char>(low));
                out_buf.push_back(static_cast<char>(high));
                pos += best_len;
            } else {
                out_buf.push_back(static_cast<char>(buf[pos]));
                pos++;
            }
        }
        out_buf[flag_idx] = static_cast<char>(flags);
    }
}

} // namespace

bool Lz77Compressor::compress(std::istream& in, std::ostream& out) {
    if (!in || !out) {
        return false;
    }

    std::vector<uint8_t> buf;
    buf.reserve(window_size + stream_block_size);
    std::vector<char> read_buf(stream_block_size);
    std::vector<int32_t> head(hash_size, -1);
    std::vector<char> out_buf;
    out_buf.reserve(stream_block_size);

    size_t pos = 0;
    while (in.read(read_buf.data(), static_cast<std::streamsize>(read_buf.size())) ||
           in.gcount() > 0) {
        const auto n = static_cast<size_t>(in.gcount());
        for (size_t i = 0; i < n; ++i) {
            buf.push_back(static_cast<uint8_t>(read_buf[i]));
        }

        constexpr size_t tail_reserve = 8 * max_match;
        if (buf.size() > tail_reserve) {
            encode_lzss_range(buf, pos, buf.size() - tail_reserve, head, out_buf, false);
            if (!out_buf.empty()) {
                out.write(out_buf.data(), static_cast<std::streamsize>(out_buf.size()));
                if (!out.good()) {
                    return false;
                }
                out_buf.clear();
            }
        }

        if (pos > window_size) {
            const size_t shift = pos - window_size;
            buf.erase(buf.begin(), buf.begin() + static_cast<std::ptrdiff_t>(shift));
            pos -= shift;
            const auto shift_i = static_cast<int32_t>(shift);
            for (int32_t& h : head) {
                h = (h >= shift_i) ? (h - shift_i) : -1;
            }
        }
    }

    if (pos < buf.size()) {
        encode_lzss_range(buf, pos, buf.size(), head, out_buf, true);
        if (!out_buf.empty()) {
            out.write(out_buf.data(), static_cast<std::streamsize>(out_buf.size()));
        }
    }

    return out.good();
}

std::optional<uint64_t>
Lz77Compressor::decompress(std::istream& in, std::ostream& out, uint64_t expected_size) {
    if (!in || !out) {
        return std::nullopt;
    }

    if (expected_size == 0) {
        if (in.peek() != EOF) {
            return std::nullopt;
        }
        return 0;
    }

    std::vector<char> restored;
    restored.reserve(static_cast<size_t>(std::min<uint64_t>(expected_size, 1048576ULL)));

    while (restored.size() < expected_size) {
        char flag_char = 0;
        if (!in.get(flag_char)) {
            return std::nullopt;
        }
        const auto flags = static_cast<uint8_t>(flag_char);

        for (unsigned int bit = 0; bit < 8 && restored.size() < expected_size; ++bit) {
            const bool is_match = (flags & (1U << bit)) != 0U;
            if (!is_match) {
                char lit = 0;
                if (!in.get(lit)) {
                    return std::nullopt;
                }
                restored.push_back(lit);
            } else {
                char low_c = 0;
                char high_c = 0;
                if (!in.get(low_c) || !in.get(high_c)) {
                    return std::nullopt;
                }
                const auto low = static_cast<uint8_t>(low_c);
                const auto high = static_cast<uint8_t>(high_c);
                const size_t dist =
                    (static_cast<size_t>(low) | ((static_cast<size_t>(high) & 0x0FU) << 8U)) + 1U;
                const size_t len = ((static_cast<size_t>(high) >> 4U) & 0x0FU) + min_match;

                if (dist > restored.size() || len > expected_size - restored.size()) {
                    return std::nullopt;
                }

                const size_t copy_start = restored.size() - dist;
                for (size_t i = 0; i < len; ++i) {
                    restored.push_back(restored[copy_start + i]);
                }
            }
        }
    }

    if (restored.size() != expected_size || in.peek() != EOF) {
        return std::nullopt;
    }

    out.write(restored.data(), static_cast<std::streamsize>(restored.size()));
    if (!out.good()) {
        return std::nullopt;
    }
    return expected_size;
}

} // namespace lacuna::core
