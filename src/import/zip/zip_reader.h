#ifndef POOLUP_IMPORT_ZIP_ZIP_READER_H
#define POOLUP_IMPORT_ZIP_ZIP_READER_H

#include <poolup/import/zip_reader.h>

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>

namespace poolup::import::zip {

// Read a 16-bit little-endian integer in a byte span.
[[nodiscard]] uint16_t read_le16(std::span<const std::byte> data, size_t offset);

// Read a 32-bit little-endian integer in a byte span.
[[nodiscard]] uint32_t read_le32(std::span<const std::byte> data, size_t offset);

// Read a 64-bit little-endian integer in a byte span.
[[nodiscard]] uint64_t read_le64(std::span<const std::byte> data, size_t offset);

// Calculates standard CRC32 (0xEDB88320 polynomial) of a byte block.
[[nodiscard]] uint32_t crc32(std::span<const std::byte> data);

// Standardizes a ZIP path: bar forward, removes "./", collapses "..",
// rejects absolute and traversal paths when not allowed.
[[nodiscard]] std::string normalize_zip_path(std::string_view path,
                                             const ZipLimits& limits);

} // namespace poolup::import::zip

#endif // POOLUP_IMPORT_ZIP_ZIP_READER_H
