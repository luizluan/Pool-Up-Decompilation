#ifndef POOLUP_IMPORT_SETUP_SETUP_EXTRACTOR_H
#define POOLUP_IMPORT_SETUP_SETUP_EXTRACTOR_H

#include <poolup/import/setup_extractor.h>

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace poolup::import::setup::internal {

// Reads u16 little-endian.
[[nodiscard]] uint16_t read_u16(std::span<const std::byte> data, size_t offset);

// Read u32 little-endian.
[[nodiscard]] uint32_t read_u32(std::span<const std::byte> data, size_t offset);

// Look for a byte signature on a span.
[[nodiscard]] std::optional<size_t> find_signature(
    std::span<const std::byte> data,
    std::span<const std::byte> signature);

// Checks if a file is a valid PE executable (Start with MZ).
[[nodiscard]] bool is_pe_executable(std::span<const std::byte> data);

} // namespace poolup::import::setup::internal

#endif // POOLUP_IMPORT_SETUP_SETUP_EXTRACTOR_H
