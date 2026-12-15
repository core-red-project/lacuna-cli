#include "huffman.hpp"

#include <algorithm>
#include <array>
#include <ranges>
#include <vector>

#include "io/file_io.hpp"

namespace lacuna::core {

namespace {

struct SymbolCode {
    uint64_t code{0};
    uint8_t length{0};
};

struct SymbolLength {
    uint8_t symbol{0};
    uint8_t length{0};
};

struct BitWriter {
    std::ostream& out;
    uint8_t current_byte{0};
    int bit_count{0};

    explicit BitWriter(std::ostream& o) : out(o) {
    }

    bool write_bit(unsigned int bit) {
        current_byte =
            static_cast<uint8_t>((static_cast<unsigned int>(current_byte) << 1U) | (bit & 1U));
        bit_count++;
        if (bit_count == 8) {
            out.put(static_cast<char>(current_byte));
            current_byte = 0;
            bit_count = 0;
        }
        return out.good();
    }

    bool write_code(const SymbolCode& sc) {
        for (int i = static_cast<int>(sc.length) - 1; i >= 0; --i) {
            const auto bit =
                static_cast<unsigned int>((sc.code >> static_cast<unsigned int>(i)) & 1ULL);
            if (!write_bit(bit)) {
                return false;
            }
        }
        return true;
    }

    bool flush() {
        if (bit_count > 0) {
            const auto shift = static_cast<unsigned int>(8 - bit_count);
            current_byte = static_cast<uint8_t>(static_cast<unsigned int>(current_byte) << shift);
            out.put(static_cast<char>(current_byte));
            current_byte = 0;
            bit_count = 0;
        }
        return out.good();
    }
};

struct BitReader {
    std::istream& in;
    uint8_t current_byte{0};
    int bit_count{0};

    explicit BitReader(std::istream& i) : in(i) {
    }

    std::optional<int> read_bit() {
        if (bit_count == 0) {
            char c = 0;
            if (!in.get(c)) {
                return std::nullopt;
            }
            current_byte = static_cast<uint8_t>(c);
            bit_count = 8;
        }
        const auto shift = static_cast<unsigned int>(bit_count - 1);
        int bit = static_cast<int>((static_cast<unsigned int>(current_byte) >> shift) & 1U);
        bit_count--;
        return bit;
    }
};

void compute_code_lengths(const HuffmanNode* node,
                          uint8_t depth,
                          std::array<uint8_t, 256>& lengths) {
    if (node->is_leaf()) {
        lengths[node->value] = (depth == 0) ? 1 : depth;
        return;
    }
    if (node->left) {
        compute_code_lengths(node->left.get(), static_cast<uint8_t>(depth + 1), lengths);
    }
    if (node->right) {
        compute_code_lengths(node->right.get(), static_cast<uint8_t>(depth + 1), lengths);
    }
}

std::array<SymbolCode, 256> build_canonical_codes(const std::array<uint8_t, 256>& lengths) {
    std::vector<SymbolLength> active;
    active.reserve(256);
    for (int i = 0; i < 256; ++i) {
        if (lengths[i] > 0) {
            active.push_back({.symbol = static_cast<uint8_t>(i), .length = lengths[i]});
        }
    }

    std::ranges::sort(active, [](const SymbolLength& a, const SymbolLength& b) {
        if (a.length != b.length) {
            return a.length < b.length;
        }
        return a.symbol < b.symbol;
    });

    std::array<SymbolCode, 256> table{};
    uint64_t code = 0;
    uint8_t prev_len = 0;
    for (const auto& entry : active) {
        if (prev_len != 0 && entry.length > prev_len) {
            code <<= static_cast<unsigned int>(entry.length - prev_len);
        }
        table[entry.symbol] = {.code = code, .length = entry.length};
        code++;
        prev_len = entry.length;
    }
    return table;
}

std::unique_ptr<HuffmanNode> build_tree(const std::array<uint64_t, 256>& frequencies) {
    std::vector<std::unique_ptr<HuffmanNode>> heap;
    HuffmanNodeComparator cmp;

    for (int i = 0; i < 256; ++i) {
        if (frequencies[i] > 0) {
            heap.push_back(std::make_unique<HuffmanNode>(static_cast<uint8_t>(i), frequencies[i]));
        }
    }

    std::ranges::make_heap(heap, cmp);

    while (heap.size() > 1) {
        std::ranges::pop_heap(heap, cmp);
        auto left = std::move(heap.back());
        heap.pop_back();

        std::ranges::pop_heap(heap, cmp);
        auto right = std::move(heap.back());
        heap.pop_back();

        uint64_t parent_freq = left->frequency + right->frequency;
        auto parent = std::make_unique<HuffmanNode>(parent_freq, std::move(left), std::move(right));
        heap.push_back(std::move(parent));
        std::ranges::push_heap(heap, cmp);
    }

    if (heap.empty()) {
        return nullptr;
    }
    return std::move(heap.front());
}

std::unique_ptr<HuffmanNode>
build_decode_tree_from_canonical(const std::array<SymbolCode, 256>& table) {
    auto root = std::make_unique<HuffmanNode>(0, nullptr, nullptr);
    for (int sym = 0; sym < 256; ++sym) {
        const auto& sc = table[sym];
        if (sc.length == 0) {
            continue;
        }
        HuffmanNode* curr = root.get();
        for (int bit_idx = static_cast<int>(sc.length) - 1; bit_idx >= 0; --bit_idx) {
            const bool is_one = ((sc.code >> static_cast<unsigned int>(bit_idx)) & 1ULL) != 0ULL;
            auto& child = is_one ? curr->right : curr->left;
            if (!child) {
                child = std::make_unique<HuffmanNode>(0, nullptr, nullptr);
            }
            curr = child.get();
        }
        if (!curr->is_leaf()) {
            return nullptr; // Prefix collision in canonical lengths
        }
        curr->value = static_cast<uint8_t>(sym);
    }
    return root;
}

} // namespace

bool HuffmanCompressor::compress(std::istream& in, std::ostream& out) {
    if (!in || !out) {
        return false;
    }

    const auto start_pos = in.tellg();
    const bool is_seekable = (start_pos != std::istream::pos_type(-1));

    // 1. Build frequency map
    std::array<uint64_t, 256> frequencies{};
    constexpr size_t buffer_size = 65536;
    std::vector<char> buffer(buffer_size);
    std::string fallback_data;

    while (in.read(buffer.data(), static_cast<std::streamsize>(buffer.size())) || in.gcount() > 0) {
        const std::streamsize bytes_read = in.gcount();
        if (!is_seekable) {
            fallback_data.append(buffer.data(), static_cast<size_t>(bytes_read));
        }
        for (std::streamsize i = 0; i < bytes_read; ++i) {
            frequencies[static_cast<uint8_t>(buffer[i])]++;
        }
    }

    uint16_t unique_count = 0;
    uint8_t single_symbol = 0;
    for (int i = 0; i < 256; ++i) {
        if (frequencies[i] > 0) {
            unique_count++;
            single_symbol = static_cast<uint8_t>(i);
        }
    }

    // 2. Write compact canonical header: [unique_count: u16] + [symbol: u8, bit_length: u8] * N
    const auto count_low = static_cast<uint8_t>(static_cast<unsigned int>(unique_count) & 0xFFU);
    const auto count_high =
        static_cast<uint8_t>((static_cast<unsigned int>(unique_count) >> 8U) & 0xFFU);
    out.put(static_cast<char>(count_low));
    out.put(static_cast<char>(count_high));

    if (unique_count == 0) {
        return out.good();
    }
    if (unique_count == 1) {
        out.put(static_cast<char>(single_symbol));
        out.put(static_cast<char>(1));
        return out.good();
    }

    auto root = build_tree(frequencies);
    if (!root) {
        return false;
    }

    std::array<uint8_t, 256> lengths{};
    compute_code_lengths(root.get(), 0, lengths);
    const auto codes = build_canonical_codes(lengths);

    for (int i = 0; i < 256; ++i) {
        if (lengths[i] > 0) {
            out.put(static_cast<char>(static_cast<uint8_t>(i)));
            out.put(static_cast<char>(lengths[i]));
        }
    }

    // 3. Rewind input stream (or use buffered fallback) and emit canonical bitstream
    BitWriter writer(out);
    if (is_seekable) {
        in.clear();
        if (!in.seekg(start_pos)) {
            return false;
        }
        while (in.read(buffer.data(), static_cast<std::streamsize>(buffer.size())) ||
               in.gcount() > 0) {
            const std::streamsize bytes_read = in.gcount();
            for (std::streamsize i = 0; i < bytes_read; ++i) {
                const auto& sc = codes[static_cast<uint8_t>(buffer[i])];
                if (!writer.write_code(sc)) {
                    return false;
                }
            }
        }
    } else {
        for (char c : fallback_data) {
            const auto& sc = codes[static_cast<uint8_t>(c)];
            if (!writer.write_code(sc)) {
                return false;
            }
        }
    }

    return writer.flush();
}

std::optional<uint64_t>
HuffmanCompressor::decompress(std::istream& in, std::ostream& out, uint64_t expected_size) {
    if (!in || !out) {
        return std::nullopt;
    }

    char low = 0;
    char high = 0;
    if (!in.get(low) || !in.get(high)) {
        return std::nullopt;
    }

    const auto unique_count = static_cast<uint16_t>(
        static_cast<uint16_t>(static_cast<uint8_t>(low)) |
        static_cast<uint16_t>(static_cast<uint16_t>(static_cast<uint8_t>(high)) << 8U));

    if (expected_size == 0) {
        if (unique_count != 0 || in.peek() != EOF) {
            return std::nullopt;
        }
        return 0;
    }

    if (unique_count == 0 || unique_count > 256) {
        return std::nullopt;
    }

    // Deserialize compact canonical code-length table
    std::array<uint8_t, 256> lengths{};
    uint8_t single_char = 0;
    for (uint16_t i = 0; i < unique_count; ++i) {
        char sym_char = 0;
        char len_char = 0;
        if (!in.get(sym_char) || !in.get(len_char)) {
            return std::nullopt;
        }
        const auto sym = static_cast<uint8_t>(sym_char);
        const auto len = static_cast<uint8_t>(len_char);
        if (lengths[sym] != 0 || len == 0 || len > 63) {
            return std::nullopt;
        }
        lengths[sym] = len;
        single_char = sym;
    }

    if (unique_count == 1) {
        if (in.peek() != EOF) {
            return std::nullopt;
        }
        constexpr size_t buffer_size = 65536;
        std::vector<char> out_buf(std::min(static_cast<size_t>(expected_size), buffer_size),
                                  static_cast<char>(single_char));
        uint64_t remaining = expected_size;
        while (remaining > 0) {
            const size_t to_write = std::min(static_cast<size_t>(remaining), out_buf.size());
            out.write(out_buf.data(), static_cast<std::streamsize>(to_write));
            if (!out) {
                return std::nullopt;
            }
            remaining -= to_write;
        }
        return expected_size;
    }

    const auto codes = build_canonical_codes(lengths);
    const auto root = build_decode_tree_from_canonical(codes);
    if (!root) {
        return std::nullopt;
    }

    BitReader reader(in);
    constexpr size_t buffer_size = 65536;
    std::vector<char> out_buf;
    out_buf.reserve(buffer_size);

    uint64_t decompressed_count = 0;
    while (decompressed_count < expected_size) {
        const HuffmanNode* current = root.get();
        while (!current->is_leaf()) {
            auto bit_opt = reader.read_bit();
            if (!bit_opt) {
                return std::nullopt;
            }
            current = (*bit_opt == 0) ? current->left.get() : current->right.get();
            if (current == nullptr) {
                return std::nullopt;
            }
        }
        out_buf.push_back(static_cast<char>(current->value));
        decompressed_count++;

        if (out_buf.size() >= buffer_size && !io::flush_output_buffer(out, out_buf)) {
            return std::nullopt;
        }
    }

    if (!io::flush_output_buffer(out, out_buf)) {
        return std::nullopt;
    }

    // Reject trailing garbage bytes past the padded final bitstream byte
    if (in.peek() != EOF) {
        return std::nullopt;
    }

    return decompressed_count;
}

} // namespace lacuna::core
