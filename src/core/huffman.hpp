/**
 * @file huffman.hpp
 * @brief Canonical bit-level Huffman coding compressor, decompressor, and tree structures.
 */
#pragma once

#include <cstdint>
#include <iostream>
#include <memory>
#include <optional>

namespace lacuna::core {

/**
 * @brief Node structure representing a leaf or internal node in the Huffman tree.
 */
struct HuffmanNode {
    uint8_t value{0};                   ///< Byte symbol stored at leaf nodes.
    uint64_t frequency{0};              ///< Combined symbol frequency of this subtree.
    std::unique_ptr<HuffmanNode> left;  ///< Left child (bit `0`).
    std::unique_ptr<HuffmanNode> right; ///< Right child (bit `1`).

    /**
     * @brief Constructs a leaf node for byte @p val with occurrence count @p freq.
     * @param val Byte value represented by this leaf.
     * @param freq Frequency of @p val in the input stream.
     */
    HuffmanNode(uint8_t val, uint64_t freq) // NOLINT(bugprone-easily-swappable-parameters)
        : value(val), frequency(freq) {
    }

    /**
     * @brief Constructs an internal node joining @p l and @p r.
     * @param freq Sum of child frequencies.
     * @param l Left child subtree.
     * @param r Right child subtree.
     */
    HuffmanNode(uint64_t freq, std::unique_ptr<HuffmanNode> l, std::unique_ptr<HuffmanNode> r)
        : frequency(freq), left(std::move(l)), right(std::move(r)) {
    }

    /**
     * @brief Returns true when this node has no children.
     * @return true if leaf node, false if internal node.
     */
    [[nodiscard]] bool is_leaf() const {
        return !left && !right;
    }
};

/**
 * @brief Deterministic min-heap comparator for Huffman tree nodes.
 *
 * Breaks frequency ties by comparing the minimum byte value in each subtree
 * so compression and decompression always reconstruct identical trees.
 */
struct HuffmanNodeComparator {
    /**
     * @brief Orders @p a before @p b in a min-heap (returns true when @p a has higher priority
     * weight).
     * @param a First node.
     * @param b Second node.
     * @return true if @p a should sink below @p b in a max-heap-backed min-heap.
     */
    bool operator()(const std::unique_ptr<HuffmanNode>& a,
                    const std::unique_ptr<HuffmanNode>& b) const {
        if (a->frequency != b->frequency) {
            return a->frequency > b->frequency; // Min-heap (smallest frequency first)
        }
        return get_min_value(*a) > get_min_value(*b);
    }

private:
    static uint8_t get_min_value(const HuffmanNode& node) {
        if (node.is_leaf()) {
            return node.value;
        }
        uint8_t min_l = get_min_value(*node.left);
        uint8_t min_r = get_min_value(*node.right);
        return std::min(min_l, min_r);
    }
};

/**
 * @brief Bit-level Huffman Coding compressor and decompressor.
 */
class HuffmanCompressor {
public:
    /**
     * @brief Compresses @p in by serializing a canonical frequency table and bit-packed payload to
     * @p out.
     * @param in Input binary stream (seekable or non-seekable).
     * @param out Output binary stream.
     * @return true on success, false on I/O failure.
     */
    [[nodiscard]] bool compress(std::istream& in, std::ostream& out);

    /**
     * @brief Reconstructs the Huffman tree from @p in and decodes @p expected_size bytes to @p out.
     * @param in Input compressed stream.
     * @param out Output binary stream.
     * @param expected_size Expected uncompressed byte count from the `.lac` header.
     * @return Total decompressed bytes on success, or std::nullopt on corruption or size mismatch.
     */
    [[nodiscard]] std::optional<uint64_t>
    decompress(std::istream& in, std::ostream& out, uint64_t expected_size);
};

} // namespace lacuna::core
