#ifndef POOLUP_RESOURCES_DECODE_IMAGE_DECODER_H
#define POOLUP_RESOURCES_DECODE_IMAGE_DECODER_H

#include <poolup/resources/image_decoder.h>

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace poolup::resources::decode::internal {

// Reads u16 little-endian.
[[nodiscard]] uint16_t read_u16(std::span<const std::byte> data, size_t offset);

// Read i16 little-endian.
[[nodiscard]] int16_t read_i16(std::span<const std::byte> data, size_t offset);

// Calculates the size of a line aligned to 4 bytes.
[[nodiscard]] size_t row_bytes_aligned(int width, int bytes_per_pixel);

} // namespace poolup::resources::decode::internal

#endif // POOLUP_RESOURCES_DECODE_IMAGE_DECODER_H
