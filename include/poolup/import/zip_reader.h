#ifndef POOLUP_IMPORT_ZIP_READER_H
#define POOLUP_IMPORT_ZIP_READER_H

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace poolup::import {

// ZIP package import errors, no unexpected exceptions.
enum class ZipError : uint8_t {
    ok = 0,
    not_a_zip = 1,
    truncated = 2,
    unsupported_compression = 3,
    unsafe_path = 4,
    duplicate_entry = 5,
    too_many_entries = 6,
    too_large_archive = 7,
    decompression_bomb = 8,
    corrupted_entry = 9,
    read_error = 10,
    unknown = 255,
};

struct ZipEntry {
    std::string path;              // Standard path relative to ZIP root.
    std::string original_path;     //  Path exactly as stored in ZIP.
    uint32_t uncompressed_size = 0;
    uint32_t compressed_size = 0;
    uint64_t offset = 0;           // Offset of local file header.
    uint32_t crc32 = 0;
    bool is_directory = false;
    bool is_symlink = false;       //  Default ZIP does not store symlink; it signals suspicious attributes.
};

// Validation result of a ZIP file. Do not extract anything; just inspect.
struct ZipInspection {
    ZipError error = ZipError::ok;
    std::string error_message;
    std::vector<ZipEntry> entries;
    uint64_t total_compressed_size = 0;
    uint64_t total_uncompressed_size = 0;
    std::unordered_map<std::string, size_t> path_occurrences;
};

// Security limits to avoid zip bombs and unsafe paths.
struct ZipLimits {
    size_t max_entries = 10'000;
    uint64_t max_archive_bytes = 2ull * 1024ull * 1024ull * 1024ull; // 2 GiB
    uint64_t max_single_uncompressed_bytes = 256ull * 1024ull * 1024ull; // 256 MiB
    uint64_t max_decompression_ratio = 100; // descomprimido / comprimido
    bool allow_traversal = false;
    bool allow_absolute_paths = false;
    bool allow_symlinks = false;
    bool allow_duplicates = false;
};

// Validates a ZIP file without extracting it. Does not execute package code.
[[nodiscard]] ZipInspection inspect_zip(std::span<const std::byte> data,
                                        const ZipLimits& limits = ZipLimits{});

// Extract a validated entry for a memory buffer.
// Returns error if the index is invalid or the data is corrupted.
[[nodiscard]] std::pair<ZipError, std::vector<std::byte>> extract_entry(
    std::span<const std::byte> data,
    const ZipInspection& inspection,
    size_t entry_index);

} // namespace poolup::import

#endif // POOLUP_IMPORT_ZIP_READER_H
