#ifndef POOLUP_IMPORT_NORMALIZER_IMPL_H
#define POOLUP_IMPORT_NORMALIZER_IMPL_H

#include <poolup/import/normalizer.h>

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace poolup::import::internal {

// Calculates SHA-256 from a block of bytes.
[[nodiscard]] std::string sha256_hex(std::span<const std::byte> data);

// Finds a string (file path) in a byte span.
[[nodiscard]] std::optional<size_t> find_path_string(
    std::span<const std::byte> data,
    std::string_view path);

} // namespace poolup::import::internal

#endif // POOLUP_IMPORT_NORMALIZER_IMPL_H
