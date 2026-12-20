#ifndef POOLUP_RESOURCES_MSF_MSF_READER_H
#define POOLUP_RESOURCES_MSF_MSF_READER_H

#include <poolup/resources/msf_reader.h>

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace poolup::resources::msf::internal {

// Read a 16-bit little-endian integer.
[[nodiscard]] uint16_t read_le16(std::span<const std::byte> data, size_t offset);

// Read a 32-bit little-endian integer.
[[nodiscard]] uint32_t read_le32(std::span<const std::byte> data, size_t offset);

// Convert a four-byte tag to a BlockType.
[[nodiscard]] BlockType tag_to_block_type(std::string_view tag);

// Removes fill (NUL bytes or spaces) from the end of an 8 byte name.
[[nodiscard]] std::string decode_name(std::span<const std::byte> data,
                                      size_t offset, size_t length);

} // namespace poolup::resources::msf::internal

#endif // POOLUP_RESOURCES_MSF_MSF_READER_H
