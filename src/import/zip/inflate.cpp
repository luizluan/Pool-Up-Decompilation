#include <poolup/import/zip/inflate.h>

#include <array>
#include <cstdint>
#include <cstring>
#include <span>
#include <vector>

#ifdef POOLUP_INFLATE_DEBUG
#include <cstdio>
#define INFL(...) std::fprintf(stderr, __VA_ARGS__)
#else
#define INFL(...) do {} while (0)
#endif

namespace poolup::import::zip {

// ============================================================================
// Bit reader LSB-first (deflate reads bits LSB first)
// ============================================================================

class BitReader {
public:
    explicit BitReader(std::span<const std::byte> data)
        : data_(data), bit_pos_(0) {}

    [[nodiscard]] bool read_bits(uint8_t n, uint32_t& out) {
        if (n == 0) { out = 0; return true; }
        if (n > 16) return false;
        uint32_t result = 0;
        for (uint8_t i = 0; i < n; ++i) {
            size_t byte_index = bit_pos_ / 8;
            uint8_t bit_index = bit_pos_ % 8;
            if (byte_index >= data_.size()) return false;
            uint8_t bit = (static_cast<uint32_t>(data_[byte_index]) >> bit_index) & 1u;
            result |= (bit << i);
            bit_pos_++;
        }
        out = result;
        return true;
    }

    [[nodiscard]] bool read_bit(uint8_t& out) {
        uint32_t val = 0;
        if (!read_bits(1, val)) return false;
        out = static_cast<uint8_t>(val);
        return true;
    }

    void align_to_byte() { bit_pos_ = (bit_pos_ + 7) & ~7; }

    [[nodiscard]] size_t bit_position() const { return bit_pos_; }

private:
    std::span<const std::byte> data_;
    size_t bit_pos_;
};

// ============================================================================
// Huffman table builder
// ============================================================================

struct HuffmanCode {
    uint16_t value;   // symbol decoded
    uint8_t length;   // code length in bits
};

// Build Huffman codes from code length array.
// Returns true if successful.
[[nodiscard]] bool build_huffman_codes(
    std::span<const uint8_t> code_lengths,
    std::vector<uint16_t>& out_codes,
    std::vector<uint8_t>& out_lengths) {
    // Invariant: the vectors have the same size of `code_lengths` (1:1 with the
    // symbol index), including for symbols without code (length 0).
    // It is accurate because `decode_symbol` returns `i` as the original symbol — if
    // here we were compacting, a length (257+) would return as an index
    // small and the inflator would fall off the length table.
    out_codes.assign(code_lengths.size(), 0u);
    out_lengths.assign(code_lengths.size(), 0u);

    int max_bits = 0;
    for (uint8_t len : code_lengths) {
        if (len > max_bits) max_bits = len;
    }
    if (max_bits == 0) return true;

    // Count codes per bit length.
    std::array<int, 16> bl_count{};
    for (uint8_t len : code_lengths) {
        if (len > 0) bl_count[len - 1]++;
    }

    // Find the first code for each bit length.
    std::array<uint32_t, 16> next_code{};
    uint32_t code = 0;
    for (int bits = 1; bits <= max_bits; ++bits) {
        code = (code + bl_count[bits - 1]) << 1;
        next_code[bits] = code;
    }

    // Assign codes to symbols.
    for (size_t i = 0; i < code_lengths.size(); ++i) {
        uint8_t len = code_lengths[i];
        if (len != 0) {
            out_codes[i] = static_cast<uint16_t>(next_code[len - 1]++);
            out_lengths[i] = len;
        }
    }
    return true;
}

// Decode one symbol using the Huffman codes.
// Returns true if a symbol was decoded.
[[nodiscard]] bool decode_symbol(
    BitReader& reader,
    const std::vector<uint16_t>& codes,
    const std::vector<uint8_t>& lengths,
    uint16_t& out_symbol) {
    uint32_t code = 0;

    for (uint8_t len = 1; len <= 15; ++len) {
        uint8_t bit = 0;
        if (!reader.read_bit(bit)) return false;
        code = (code << 1) | bit;

        for (size_t i = 0; i < codes.size(); ++i) {
            if (lengths[i] == len && codes[i] == code) {
                out_symbol = static_cast<uint16_t>(i);
                return true;
            }
        }
    }
    return false;  // code not found
}

// ============================================================================
// Fixed Huffman tables (block type 1)
// ============================================================================

// Fixed literal/length code lengths (288 codes).
constexpr std::array<uint8_t, 288> fixed_lit_len_lengths = []() {
    std::array<uint8_t, 288> lengths{};
    for (int i = 0; i < 144; ++i) lengths[i] = 8;
    for (int i = 144; i < 256; ++i) lengths[i] = 9;
    for (int i = 256; i < 280; ++i) lengths[i] = 7;
    for (int i = 280; i < 288; ++i) lengths[i] = 8;
    return lengths;
}();

// Fixed distance code lengths (32 codes).
constexpr std::array<uint8_t, 32> fixed_dist_lengths = []() {
    std::array<uint8_t, 32> lengths{};
    for (int i = 0; i < 32; ++i) lengths[i] = 5;
    return lengths;
}();

// Length base table (length codes 257-285).
constexpr std::array<uint32_t, 30> length_base = {
    3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31,
    35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258
};
constexpr std::array<uint8_t, 30> length_extra = {
    0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2,
    3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0
};

// Distance base table (distance codes 0-29).
constexpr std::array<uint32_t, 30> dist_base = {
    1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193,
    257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145,
    8193, 12289, 16385, 24577
};
constexpr std::array<uint8_t, 30> dist_extra = {
    0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6,
    7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13
};

// Code length order for dynamic blocks.
constexpr std::array<uint8_t, 19> code_length_order = {
    16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15
};

// ============================================================================
// Inflate implementation
// ============================================================================

InflateError inflate(
    std::span<const std::byte> input,
    std::vector<std::byte>& output) {
    output.clear();

    BitReader reader(input);

    bool final_block = false;
    while (!final_block) {
        uint8_t bfinal = 0;
        if (!reader.read_bit(bfinal)) return InflateError::incomplete;
        final_block = (bfinal == 1);

        uint32_t btype = 0;
        if (!reader.read_bits(2, btype)) return InflateError::incomplete;

        if (btype == 0) {
            // Stored (uncompressed) block.
            reader.align_to_byte();

            size_t byte_pos = reader.bit_position() / 8;
            if (byte_pos + 4 > input.size()) return InflateError::incomplete;

            uint16_t len = 0;
            uint16_t nlen = 0;
            std::memcpy(&len, input.data() + byte_pos, 2);
            std::memcpy(&nlen, input.data() + byte_pos + 2, 2);

            if ((len ^ nlen) != 0xFFFF) return InflateError::invalid_data;

            byte_pos += 4;
            reader = BitReader(input.subspan(byte_pos));

            if (byte_pos + len > input.size()) return InflateError::incomplete;
            output.insert(output.end(),
                          input.data() + byte_pos,
                          input.data() + byte_pos + len);

            reader = BitReader(input.subspan(byte_pos + len));
        }
        else if (btype == 1) {
            // Fixed Huffman codes.
            std::vector<uint16_t> lit_codes, dist_codes;
            std::vector<uint8_t> lit_lens, dist_lens;

            if (!build_huffman_codes(fixed_lit_len_lengths, lit_codes, lit_lens)) {
                return InflateError::invalid_code_lengths;
            }
            if (!build_huffman_codes(fixed_dist_lengths, dist_codes, dist_lens)) {
                return InflateError::invalid_code_lengths;
            }

            for (;;) {
                uint16_t symbol = 0;
                if (!decode_symbol(reader, lit_codes, lit_lens, symbol)) {
                    return InflateError::incomplete;
                }

                if (symbol < 256) {
                    output.push_back(static_cast<std::byte>(symbol));
                }
                else if (symbol == 256) {
                    break;  // end of block
                }
                else {
                    // Length/distance pair.
                    uint32_t code_index = symbol - 257;
                    if (code_index >= length_base.size()) {
                        return InflateError::invalid_data;
                    }
                    uint32_t length = length_base[code_index];
                    uint8_t extra_bits = length_extra[code_index];
                    if (extra_bits > 0) {
                        uint32_t extra = 0;
                        if (!reader.read_bits(extra_bits, extra)) {
                            return InflateError::incomplete;
                        }
                        length += extra;
                    }

                    uint16_t dist_symbol = 0;
                    if (!decode_symbol(reader, dist_codes, dist_lens, dist_symbol)) {
                        return InflateError::incomplete;
                    }
                    if (dist_symbol >= dist_base.size()) {
                        return InflateError::invalid_data;
                    }
                    uint32_t distance = dist_base[dist_symbol];
                    uint8_t dist_extra_bits = dist_extra[dist_symbol];
                    if (dist_extra_bits > 0) {
                        uint32_t extra = 0;
                        if (!reader.read_bits(dist_extra_bits, extra)) {
                            return InflateError::incomplete;
                        }
                        distance += extra;
                    }

                    if (distance > output.size()) {
                        return InflateError::invalid_data;
                    }

                    for (uint32_t i = 0; i < length; ++i) {
                        size_t pos = output.size() - distance;
                        output.push_back(output[pos]);
                    }
                }
            }
        }
        else if (btype == 2) {
            // Dynamic Huffman codes.
            uint32_t hlit = 0, hdist = 0, hclen = 0;
            if (!reader.read_bits(5, hlit)) return InflateError::incomplete;
            if (!reader.read_bits(5, hdist)) return InflateError::incomplete;
            if (!reader.read_bits(4, hclen)) return InflateError::incomplete;

            hlit += 257;
            hdist += 1;
            hclen += 4;
            INFL("[inflate] dynamic hlit=%u hdist=%u hclen=%u\n", hlit, hdist, hclen);

            // Read code length code lengths.
            std::array<uint8_t, 19> cl_lengths{};
            for (uint32_t i = 0; i < hclen; ++i) {
                uint32_t len = 0;
                if (!reader.read_bits(3, len)) return InflateError::incomplete;
                cl_lengths[code_length_order[i]] = static_cast<uint8_t>(len);
            }

            std::vector<uint16_t> cl_codes;
            std::vector<uint8_t> cl_lengths_out;
            if (!build_huffman_codes(cl_lengths, cl_codes, cl_lengths_out)) {
                return InflateError::invalid_code_lengths;
            }

            // Read lit/len and dist code lengths using CL codes.
            auto read_code_lengths = [&](std::vector<uint8_t>& lengths,
                                         size_t count) {
                lengths.assign(count, 0);
                size_t i = 0;
                while (i < count) {
                    uint16_t symbol = 0;
                    if (!decode_symbol(reader, cl_codes, cl_lengths_out, symbol)) {
                        return false;
                    }
                    if (symbol < 16) {
                        lengths[i++] = static_cast<uint8_t>(symbol);
                    }
                    else if (symbol == 16) {
                        uint32_t repeat = 0;
                        if (!reader.read_bits(2, repeat)) return false;
                        repeat += 3;
                        if (i == 0 || i + repeat > count) return false;
                        uint8_t prev = lengths[i - 1];
                        for (uint32_t r = 0; r < repeat; ++r) lengths[i++] = prev;
                    }
                    else if (symbol == 17) {
                        uint32_t repeat = 0;
                        if (!reader.read_bits(3, repeat)) return false;
                        repeat += 3;
                        if (i + repeat > count) return false;
                        for (uint32_t r = 0; r < repeat; ++r) lengths[i++] = 0;
                    }
                    else if (symbol == 18) {
                        uint32_t repeat = 0;
                        if (!reader.read_bits(7, repeat)) return false;
                        repeat += 11;
                        if (i + repeat > count) return false;
                        for (uint32_t r = 0; r < repeat; ++r) lengths[i++] = 0;
                    }
                    else {
                        return false;
                    }
                }
                return true;
            };

            std::vector<uint8_t> lit_len_lengths(hlit);
            std::vector<uint8_t> dist_lengths(hdist);

            if (!read_code_lengths(lit_len_lengths, hlit)) {
                return InflateError::invalid_code_lengths;
            }
            if (!read_code_lengths(dist_lengths, hdist)) {
                return InflateError::invalid_code_lengths;
            }
#ifdef POOLUP_INFLATE_DEBUG
            {
                std::array<int, 16> hist{};
                for (auto l : lit_len_lengths) hist[l & 15]++;
                INFL("[inflate] lit-len hist:");
                for (int k = 0; k < 16; ++k) if (hist[k]) INFL(" %d:%d", k, hist[k]);
                INFL("\n");
                std::array<int, 16> hdist_hist{};
                for (auto l : dist_lengths) hdist_hist[l & 15]++;
                INFL("[inflate] dist-len hist:");
                for (int k = 0; k < 16; ++k) if (hdist_hist[k]) INFL(" %d:%d", k, hdist_hist[k]);
                INFL("\n");
            }
#endif

            std::vector<uint16_t> lit_codes, dist_codes;
            std::vector<uint8_t> lit_lens_out, dist_lens_out;
            if (!build_huffman_codes(lit_len_lengths, lit_codes, lit_lens_out)) {
                return InflateError::invalid_code_lengths;
            }
            if (!build_huffman_codes(dist_lengths, dist_codes, dist_lens_out)) {
                return InflateError::invalid_code_lengths;
            }
            INFL("[inflate] tables lit=%zu dist=%zu\n", lit_codes.size(), dist_codes.size());

            for (;;) {
                uint16_t symbol = 0;
                if (!decode_symbol(reader, lit_codes, lit_lens_out, symbol)) {
                    return InflateError::incomplete;
                }

                if (symbol < 256) {
                    output.push_back(static_cast<std::byte>(symbol));
                }
                else if (symbol == 256) {
                    break;
                }
                else {
                    uint32_t code_index = symbol - 257;
                    if (code_index >= length_base.size()) {
                        INFL("[inflate] invalid_data L%d symbol=%u code_index=%u\n",
                             __LINE__, symbol, code_index);
                        return InflateError::invalid_data;
                    }
                    uint32_t length = length_base[code_index];
                    uint8_t extra_bits = length_extra[code_index];
                    if (extra_bits > 0) {
                        uint32_t extra = 0;
                        if (!reader.read_bits(extra_bits, extra)) {
                            return InflateError::incomplete;
                        }
                        length += extra;
                    }

                    uint16_t dist_symbol = 0;
                    if (!decode_symbol(reader, dist_codes, dist_lens_out, dist_symbol)) {
                        return InflateError::incomplete;
                    }
                    if (dist_symbol >= dist_base.size()) {
                        INFL("[inflate] invalid_data L%d dist_symbol=%u\n", __LINE__, dist_symbol);
                        return InflateError::invalid_data;
                    }
                    uint32_t distance = dist_base[dist_symbol];
                    uint8_t dist_extra_bits = dist_extra[dist_symbol];
                    if (dist_extra_bits > 0) {
                        uint32_t extra = 0;
                        if (!reader.read_bits(dist_extra_bits, extra)) {
                            return InflateError::incomplete;
                        }
                        distance += extra;
                    }

                    if (distance > output.size()) {
                        INFL("[inflate] invalid_data L%d distance=%u out=%zu\n",
                             __LINE__, distance, output.size());
                        return InflateError::invalid_data;
                    }

                    for (uint32_t i = 0; i < length; ++i) {
                        size_t pos = output.size() - distance;
                        output.push_back(output[pos]);
                    }
                }
            }
        }
        else {
            // btype == 3: reserved/invalid.
            return InflateError::invalid_block_type;
        }
    }

    return InflateError::ok;
}

} // namespace poolup::import::zip
