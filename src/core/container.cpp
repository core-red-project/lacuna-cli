#include "container.hpp"

#include <algorithm>
#include <array>
#include <sstream>
#include <string_view>

#include "core/deflate.hpp"
#include "core/huffman.hpp"
#include "core/lz77.hpp"
#include "core/rle.hpp"

namespace lacuna::core {

namespace {

// Zero-copy read-only streambuf over a contiguous char buffer.
struct ViewStreamBuf : std::streambuf {
    explicit ViewStreamBuf(std::string_view view) {
        // Safe for read-only get-area pointers: ViewStreamBuf only overrides read operations.
        char* begin =
            const_cast<char*>(view.data()); // NOLINT(cppcoreguidelines-pro-type-const-cast)
        setg(begin, begin, begin + static_cast<std::ptrdiff_t>(view.size()));
    }

    // NOLINTBEGIN(bugprone-easily-swappable-parameters)
    pos_type
    seekoff(off_type off, std::ios_base::seekdir dir, std::ios_base::openmode which) override {
        // NOLINTEND(bugprone-easily-swappable-parameters)
        if ((which & std::ios_base::in) == 0) {
            return {static_cast<off_type>(-1)};
        }
        char* target = nullptr;
        if (dir == std::ios_base::beg) {
            target = eback() + off;
        } else if (dir == std::ios_base::cur) {
            target = gptr() + off;
        } else {
            target = egptr() + off;
        }
        if (target < eback() || target > egptr()) {
            return {static_cast<off_type>(-1)};
        }
        setg(eback(), target, egptr());
        return {target - eback()};
    }

    pos_type seekpos(pos_type pos, std::ios_base::openmode which) override {
        return seekoff(static_cast<off_type>(pos), std::ios_base::beg, which);
    }
};

template <typename Fn>
bool dispatch_codec(uint8_t algo_id, Fn&& fn) {
    switch (static_cast<io::AlgoId>(algo_id)) {
        case io::AlgoId::rle:
            return fn(RleCompressor{});
        case io::AlgoId::huffman:
            return fn(HuffmanCompressor{});
        case io::AlgoId::lz77:
            return fn(Lz77Compressor{});
        case io::AlgoId::deflate:
            return fn(DeflateCompressor{});
        case io::AlgoId::store:
        case io::AlgoId::auto_select:
            return false;
    }
    return false;
}

std::optional<std::string> encode_chunk_with(uint8_t algo_id, std::string_view raw) {
    ViewStreamBuf view_buf(raw);
    std::istream in(&view_buf);
    std::ostringstream out(std::ios::binary);
    const bool ok = dispatch_codec(algo_id, [&](auto codec) { return codec.compress(in, out); });
    return ok ? std::optional<std::string>(out.str()) : std::nullopt;
}

std::optional<std::string>
decode_chunk_with(uint8_t algo_id, std::string_view payload, uint32_t expected_size) {
    if (algo_id == static_cast<uint8_t>(io::AlgoId::store)) {
        return (payload.size() == expected_size) ? std::optional<std::string>(payload)
                                                 : std::nullopt;
    }
    ViewStreamBuf view_buf(payload);
    std::istream in(&view_buf);
    std::ostringstream out(std::ios::binary);
    std::optional<uint64_t> restored;
    dispatch_codec(algo_id, [&](auto codec) {
        restored = codec.decompress(in, out, expected_size);
        return restored.has_value();
    });
    if (!restored || *restored != expected_size) {
        return std::nullopt;
    }
    return out.str();
}

} // namespace

std::optional<CompressStats>
compress_stream(std::istream& in, std::ostream& out, io::AlgoId mode, size_t chunk_size) {
    if (!in || !out || chunk_size == 0) {
        return std::nullopt;
    }

    const io::FileHeader file_hdr{.version = io::FileHeader::current_version,
                                  .mode_algo = static_cast<uint8_t>(mode)};
    if (!io::write_file_header(out, file_hdr)) {
        return std::nullopt;
    }

    CompressStats stats;
    stats.compressed_bytes = 6;
    stats.selected_algo = static_cast<uint8_t>(mode);

    std::vector<char> read_buf(chunk_size);
    std::array<uint64_t, 5> algo_counts{};

    while (in.read(read_buf.data(), static_cast<std::streamsize>(read_buf.size())) ||
           in.gcount() > 0) {
        const auto raw_len = static_cast<size_t>(in.gcount());
        const std::string_view raw_view(read_buf.data(), raw_len);

        auto chosen_algo = static_cast<uint8_t>(mode);
        std::string encoded_payload;
        bool use_raw_store = false;

        if (mode == io::AlgoId::auto_select) {
            chosen_algo = static_cast<uint8_t>(io::AlgoId::store);
            use_raw_store = true;
            size_t best_size = raw_len;

            const std::array<uint8_t, 2> candidates = {
                static_cast<uint8_t>(io::AlgoId::rle),
                static_cast<uint8_t>(io::AlgoId::deflate),
            };
            for (uint8_t cand : candidates) {
                auto encoded = encode_chunk_with(cand, raw_view);
                if (encoded && encoded->size() < best_size) {
                    chosen_algo = cand;
                    best_size = encoded->size();
                    encoded_payload = std::move(*encoded);
                    use_raw_store = false;
                }
            }
        } else if (mode == io::AlgoId::store) {
            use_raw_store = true;
        } else {
            auto encoded = encode_chunk_with(chosen_algo, raw_view);
            if (!encoded) {
                return std::nullopt;
            }
            encoded_payload = std::move(*encoded);
        }

        const std::string_view payload_view =
            use_raw_store ? raw_view : std::string_view(encoded_payload);
        const uint32_t crc = io::compute_crc32(std::as_bytes(std::span{read_buf.data(), raw_len}));
        const io::ChunkHeader chunk_hdr{.algo_id = chosen_algo,
                                        .raw_size = static_cast<uint32_t>(raw_len),
                                        .comp_size = static_cast<uint32_t>(payload_view.size()),
                                        .crc32 = crc};
        if (!io::write_chunk_header(out, chunk_hdr)) {
            return std::nullopt;
        }
        if (!payload_view.empty()) {
            out.write(payload_view.data(), static_cast<std::streamsize>(payload_view.size()));
            if (!out) {
                return std::nullopt;
            }
        }

        stats.original_bytes += raw_len;
        stats.compressed_bytes += 13 + payload_view.size();
        stats.chunk_count++;
        if (chosen_algo < algo_counts.size()) {
            algo_counts[chosen_algo]++;
        }
    }

    const io::ChunkHeader sentinel{.algo_id = static_cast<uint8_t>(io::AlgoId::store),
                                   .raw_size = 0,
                                   .comp_size = 0,
                                   .crc32 = 0};
    if (!io::write_chunk_header(out, sentinel)) {
        return std::nullopt;
    }
    stats.compressed_bytes += 13;

    if (mode == io::AlgoId::auto_select && stats.chunk_count > 0) {
        uint8_t best = 0;
        uint64_t best_cnt = 0;
        for (size_t i = 0; i < algo_counts.size(); ++i) {
            if (algo_counts[i] > best_cnt) {
                best_cnt = algo_counts[i];
                best = static_cast<uint8_t>(i);
            }
        }
        stats.selected_algo = best;
    }

    return stats;
}

std::optional<DecompressStats> decompress_stream(std::istream& in, std::ostream& out) {
    const auto file_hdr = io::read_file_header(in);
    if (!file_hdr) {
        return std::nullopt;
    }

    DecompressStats stats;
    while (true) {
        const auto chunk_hdr = io::read_chunk_header(in);
        if (!chunk_hdr) {
            return std::nullopt;
        }

        if (chunk_hdr->raw_size == 0) {
            if (chunk_hdr->comp_size != 0 || chunk_hdr->crc32 != 0 || in.peek() != EOF) {
                return std::nullopt;
            }
            break;
        }

        if (chunk_hdr->comp_size > 64U * 1024U * 1024U) {
            return std::nullopt;
        }

        std::string payload(chunk_hdr->comp_size, '\0');
        if (chunk_hdr->comp_size > 0) {
            in.read(payload.data(), static_cast<std::streamsize>(chunk_hdr->comp_size));
            if (in.gcount() != static_cast<std::streamsize>(chunk_hdr->comp_size)) {
                return std::nullopt;
            }
        }

        auto restored = decode_chunk_with(chunk_hdr->algo_id, payload, chunk_hdr->raw_size);
        if (!restored) {
            return std::nullopt;
        }

        const uint32_t actual_crc =
            io::compute_crc32(std::as_bytes(std::span{restored->data(), restored->size()}));
        if (actual_crc != chunk_hdr->crc32) {
            return std::nullopt;
        }

        out.write(restored->data(), static_cast<std::streamsize>(restored->size()));
        if (!out) {
            return std::nullopt;
        }

        stats.restored_bytes += restored->size();
        stats.chunk_count++;
    }

    return stats;
}

std::optional<ContainerInfo> inspect_stream(std::istream& in) {
    const auto file_hdr = io::read_file_header(in);
    if (!file_hdr) {
        return std::nullopt;
    }

    ContainerInfo info;
    info.version = file_hdr->version;
    info.mode_algo = file_hdr->mode_algo;
    info.compressed_bytes = 6;

    std::vector<char> skip_buf(65536);
    while (true) {
        const auto chunk_hdr = io::read_chunk_header(in);
        if (!chunk_hdr) {
            return std::nullopt;
        }
        info.compressed_bytes += 13;

        if (chunk_hdr->raw_size == 0) {
            if (chunk_hdr->comp_size != 0 || chunk_hdr->crc32 != 0 || in.peek() != EOF) {
                return std::nullopt;
            }
            break;
        }

        uint32_t remaining = chunk_hdr->comp_size;
        while (remaining > 0) {
            const auto to_read =
                static_cast<size_t>(std::min<uint32_t>(remaining, skip_buf.size()));
            in.read(skip_buf.data(), static_cast<std::streamsize>(to_read));
            if (in.gcount() != static_cast<std::streamsize>(to_read)) {
                return std::nullopt;
            }
            remaining -= static_cast<uint32_t>(to_read);
        }

        info.original_bytes += chunk_hdr->raw_size;
        info.compressed_bytes += chunk_hdr->comp_size;
        info.chunk_count++;
    }

    return info;
}

} // namespace lacuna::core
