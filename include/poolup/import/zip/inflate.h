#ifndef POOLUP_IMPORT_ZIP_INFLATE_H
#define POOLUP_IMPORT_ZIP_INFLATE_H

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace poolup::import::zip {

// Deflate decompression errors (inflate).
enum class InflateError : uint8_t {
    ok = 0,
    invalid_data = 1,
    incomplete = 2,
    invalid_block_type = 3,
    invalid_code_lengths = 4,
    invalid_literal_distance = 5,
    buffer_overflow = 6,
};

// Decompress deflate data (ZIP 8 compression method).
// Pure implementation in C++20, no external dependencies.
// `input` is the compressed data, `output` receives the decompressed data.
[[nodiscard]] InflateError inflate(
    std::span<const std::byte> input,
    std::vector<std::byte>& output);

} // namespace poolup::import::zip

#endif // POOLUP_IMPORT_ZIP_INFLATE_H
