#include <poolup/import/zip_reader.h>
#include <poolup/import/zip/inflate.h>

#include <algorithm>
#include <array>
#include <cstring>
#include <iostream>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>

namespace poolup::import {
namespace {

// Note: memcpy is not constexpr in the pattern; clang rejects constexpr here.
[[nodiscard]] inline uint16_t read_le16_impl(const std::byte* p) noexcept {
    uint16_t v = 0;
    std::memcpy(&v, p, 2);
    return v;
}

[[nodiscard]] inline uint32_t read_le32_impl(const std::byte* p) noexcept {
    uint32_t v = 0;
    std::memcpy(&v, p, 4);
    return v;
}

[[nodiscard]] inline uint64_t read_le64_impl(const std::byte* p) noexcept {
    uint64_t v = 0;
    std::memcpy(&v, p, 8);
    return v;
}

[[nodiscard]] bool starts_with(std::string_view haystack,
                               std::string_view needle) noexcept {
    return haystack.size() >= needle.size() &&
           haystack.compare(0, needle.size(), needle) == 0;
}

// ZIP local file header: PK\x03\x04. signature
[[nodiscard]] bool is_local_file_header(std::string_view data) noexcept {
    return data.size() >= 4 && data[0] == 'P' && data[1] == 'K' &&
           data[2] == '\x03' && data[3] == '\x04';
}

// ZIP central directory: PK\x01\x02. signature
[[nodiscard]] bool is_central_directory_header(std::string_view data) noexcept {
    return data.size() >= 4 && data[0] == 'P' && data[1] == 'K' &&
           data[2] == '\x01' && data[3] == '\x02';
}

// Zip central directory end: PK\x05\x06. signature
[[nodiscard]] bool is_end_of_central_directory(std::string_view data) noexcept {
    return data.size() >= 4 && data[0] == 'P' && data[1] == 'K' &&
           data[2] == '\x05' && data[3] == '\x06';
}

} // namespace

uint16_t read_le16(std::span<const std::byte> data, size_t offset) {
    if (offset + 2 > data.size()) return 0;
    return read_le16_impl(reinterpret_cast<const std::byte*>(data.data() + offset));
}

uint32_t read_le32(std::span<const std::byte> data, size_t offset) {
    if (offset + 4 > data.size()) return 0;
    return read_le32_impl(reinterpret_cast<const std::byte*>(data.data() + offset));
}

uint64_t read_le64(std::span<const std::byte> data, size_t offset) {
    if (offset + 8 > data.size()) return 0;
    return read_le64_impl(reinterpret_cast<const std::byte*>(data.data() + offset));
}

uint32_t crc32(std::span<const std::byte> data) {
    static constexpr std::array<uint32_t, 256> table = []() {
        std::array<uint32_t, 256> t{};
        for (uint32_t i = 0; i < 256; ++i) {
            uint32_t crc = i;
            for (int j = 0; j < 8; ++j) {
                crc = (crc & 1u) ? (0xEDB88320u ^ (crc >> 1)) : (crc >> 1);
            }
            t[i] = crc;
        }
        return t;
    }();

    uint32_t crc = 0xFFFFFFFFu;
    for (std::byte b : data) {
        crc = table[(crc ^ static_cast<uint32_t>(b)) & 0xFFu] ^ (crc >> 8);
    }
    return crc ^ 0xFFFFFFFFu;
}

std::string normalize_zip_path(std::string_view path,
                                    const ZipLimits& limits) {
    // Rejects absolute paths before normalizing (the start bar would be
    // discarded as an empty component).
    if (!path.empty() && (path[0] == '/' || path[0] == '\\')) {
        if (!limits.allow_absolute_paths) return "";
    }
    if (path.size() >= 2 && path[1] == ':') {
        const char drive = path[0];
        if ((drive >= 'a' && drive <= 'z') || (drive >= 'A' && drive <= 'Z')) {
            if (!limits.allow_absolute_paths) return "";
        }
    }

    std::string result;
    result.reserve(path.size());

    // Convert inverted bars to normal bars.
    for (char c : path) {
        result.push_back(c == '\\' ? '/' : c);
    }

    // Removes component "./" and collapses ".." with controlled crossing.
    std::string normalized;
    size_t start = 0;
    while (start <= result.size()) {
        size_t sep = result.find('/', start);
        if (sep == std::string::npos) sep = result.size();
        std::string_view component =
            std::string_view(result).substr(start, sep - start);

        if (component == "." || component.empty()) {
            // ignores empty components and "."
        } else if (component == "..") {
            if (!limits.allow_traversal) {
                return ""; //  signifies unsafe crossing
            }
            if (!normalized.empty()) {
                size_t last_sep = normalized.find_last_of('/');
                if (last_sep == std::string::npos) {
                    normalized.clear();
                } else {
                    normalized.resize(last_sep);
                }
            }
        } else {
            if (!normalized.empty()) normalized.push_back('/');
            normalized.append(component);
        }

        if (sep == result.size()) break;
        start = sep + 1;
    }

    // Rejects absolute paths (start with "/" or unit letter).
    if (!normalized.empty() && normalized[0] == '/') {
        if (!limits.allow_absolute_paths) return "";
        // removes start bar if allowed
        normalized.erase(0, 1);
    }

    if (normalized.size() >= 2 &&
        normalized[1] == ':' &&
        ((normalized[0] >= 'a' && normalized[0] <= 'z') ||
         (normalized[0] >= 'A' && normalized[0] <= 'Z'))) {
        if (!limits.allow_absolute_paths) return "";
        normalized.erase(0, 2);
        if (!normalized.empty() && normalized[0] == '/') normalized.erase(0, 1);
    }

    return normalized;
}

[[nodiscard]] ZipInspection inspect_zip(std::span<const std::byte> data,
                                        const ZipLimits& limits) {
    ZipInspection result;

    if (data.size() < 22) {
        result.error = ZipError::not_a_zip;
        result.error_message = "File too small to be a ZIP";
        return result;
    }

    // Find End of Central Directory (EOCD) at the end of the file.
    // EOCD has at least 22 bytes and PK\x05\x06. signature
    const size_t eocd_min = 22;
    size_t eocd_offset = data.size();
    bool found_eocd = false;

    // Limited scan for not reading giant files unnecessarily.
    const size_t scan_window = std::min<size_t>(data.size(), 64 * 1024);
    for (size_t i = scan_window; i >= eocd_min; --i) {
        size_t pos = data.size() - i;
        if (data[pos] == std::byte{'P'} && data[pos + 1] == std::byte{'K'} &&
            data[pos + 2] == std::byte{'\x05'} && data[pos + 3] == std::byte{'\x06'}) {
            eocd_offset = pos;
            found_eocd = true;
            break;
        }
    }

    if (!found_eocd) {
        result.error = ZipError::not_a_zip;
        result.error_message = "EOCD (end of central directory) not found";
        return result;
    }

    // Fixed EOCD (no ZIP64):
    // 0: assinatura (4)
    // 4: disco deste (2)
    // 6: Central directory disk (2)
    // 8: Total entries on disk (2)
    // 10: Total entries in central directory (2)
    // 12: Central directory size (4)
    // 16: Central directory offset (4)
    // 20: comment length (2)
    // 22: Comment (variable)

    uint16_t entries_in_cd = read_le32(data, eocd_offset + 10) & 0xFFFFu;
    uint32_t cd_size = read_le32(data, eocd_offset + 12);
    uint32_t cd_offset = read_le32(data, eocd_offset + 16);
    uint16_t comment_length = read_le32(data, eocd_offset + 20) & 0xFFFFu;

    if (eocd_offset + 22 + comment_length != data.size()) {
        result.error = ZipError::truncated;
        result.error_message = " ZIP comment does not match file size";
        return result;
    }

    if (cd_offset + cd_size > data.size()) {
        result.error = ZipError::truncated;
        result.error_message = "Central directory exceeds the end of file";
        return result;
    }

    if (entries_in_cd == 0) {
        result.error = ZipError::ok;
        return result;
    }

    if (entries_in_cd > limits.max_entries) {
        result.error = ZipError::too_many_entries;
        result.error_message =
            " Too many ZIP entries: " + std::to_string(entries_in_cd);
        return result;
    }

    // Scan the central directory. Each entry has at least 46 bytes.
    const std::byte* cd_base = data.data() + cd_offset;
    size_t cd_remaining = cd_size;
    size_t entries_read = 0;

    while (cd_remaining >= 46) {
        if (cd_base[0] != std::byte{'P'} || cd_base[1] != std::byte{'K'} ||
            cd_base[2] != std::byte{'\x01'} || cd_base[3] != std::byte{'\x02'}) {
            result.error = ZipError::corrupted_entry;
            result.error_message = "Corrupt central directory header";
            return result;
        }

        // Campos do central directory header:
        // 0: assinatura (4)
        // 4: version made by (2)
        // 6: required version (2)
        // 8: flag of general purpose (2)
        // 10: compression method (2)
        // 12: modification time (2)
        // 14: Date of modification (2)
        // 16: CRC32 (4)
        // 20: tablet size (4)
        // 24: uncompressed size (4)
        // 28: file name length (2)
        // 30: extra field length (2)
        // 32: file comment length (2)
        // 34: start disk (2)
        // 36: internal attributes (2)
        // 38: external attributes (4)
        // 42: offset of local header (4)

        // Every field is read from this record (cd_base), not from the first one.
        uint16_t compression_method =
            static_cast<uint16_t>(read_le32_impl(reinterpret_cast<const std::byte*>(cd_base + 10)) & 0xFFFFu);
        uint32_t compressed_size =
            read_le32_impl(reinterpret_cast<const std::byte*>(cd_base + 20));
        uint32_t uncompressed_size =
            read_le32_impl(reinterpret_cast<const std::byte*>(cd_base + 24));
        uint16_t name_length =
            static_cast<uint16_t>(read_le32_impl(reinterpret_cast<const std::byte*>(cd_base + 28)) & 0xFFFFu);
        uint16_t extra_length =
            static_cast<uint16_t>(read_le32_impl(reinterpret_cast<const std::byte*>(cd_base + 30)) & 0xFFFFu);
        uint16_t comment_length_entry =
            static_cast<uint16_t>(read_le32_impl(reinterpret_cast<const std::byte*>(cd_base + 32)) & 0xFFFFu);
        uint32_t local_header_offset =
            read_le32_impl(reinterpret_cast<const std::byte*>(cd_base + 42));

        // Read the name of the central directory file.
        const size_t record_offset = static_cast<size_t>(cd_base - data.data());
        size_t name_offset = record_offset + 46;
        if (name_offset + name_length > data.size()) {
            result.error = ZipError::truncated;
            result.error_message = " Entry name exceeds the end of the file";
            return result;
        }
        std::string original_name(reinterpret_cast<const char*>(data.data() + name_offset),
                                  name_length);

        // Detects directory: ends with '/' or external attributes suggest directory.
        bool is_directory = !original_name.empty() &&
                            (original_name.back() == '/' || original_name.back() == '\\');

        // Detects suspicious attributes (symlink etc.) by external attributes.
        bool suspicious_symlink = false;
        if (!is_directory) {
            uint32_t external_attributes =
                read_le32_impl(reinterpret_cast<const std::byte*>(cd_base + 38));
            // Unix mode: bits 31–24. A symbolic link uses 0xA0000000 (S_ISLNK).
            uint32_t mode = (external_attributes >> 24) & 0xFFu;
            suspicious_symlink = (mode == 0xA0u);
        }

        // It normalizes the way.
        std::string normalized = normalize_zip_path(original_name, limits);
        if (normalized.empty() && !original_name.empty()) {
            result.error = ZipError::unsafe_path;
            result.error_message = "Unsafe ZIP path: " + original_name;
            return result;
        }

        // Verifica duplicatas.
        if (!limits.allow_duplicates) {
            if (result.path_occurrences.contains(normalized)) {
                result.error = ZipError::duplicate_entry;
                result.error_message = "Duplicate ZIP entry: " + normalized;
                return result;
            }
            result.path_occurrences[normalized] = entries_read;
        }

        // Check compression method (only 0 = stored, 8 = deflate supported on this inspector).
        if (compression_method != 0 && compression_method != 8) {
            result.error = ZipError::unsupported_compression;
            result.error_message =
                "Unsupported compression method: " + std::to_string(compression_method);
            return result;
        }

        // Check for decompressed size.
        if (uncompressed_size > limits.max_single_uncompressed_bytes) {
            result.error = ZipError::too_large_archive;
            result.error_message =
                " Entry too large: " + std::to_string(uncompressed_size) + " bytes";
            return result;
        }

        // Check for decompression pump.
        if (compressed_size > 0 &&
            uncompressed_size > compressed_size * limits.max_decompression_ratio) {
            result.error = ZipError::decompression_bomb;
            result.error_message =
                "Excessive decompression ratio for entry: " + normalized;
            return result;
        }

        result.entries.push_back(ZipEntry{
            .path = normalized,
            .original_path = original_name,
            .uncompressed_size = uncompressed_size,
            .compressed_size = compressed_size,
            .offset = local_header_offset,
            .crc32 = read_le32_impl(reinterpret_cast<const std::byte*>(cd_base + 16)),
            .is_directory = is_directory,
            .is_symlink = suspicious_symlink,
        });

        result.total_compressed_size += compressed_size;
        result.total_uncompressed_size += uncompressed_size;

        // Advance to the next entry in the central directory.
        size_t entry_size = 46 + name_length + extra_length + comment_length_entry;
        if (entry_size > cd_remaining) {
            result.error = ZipError::truncated;
            result.error_message = " Entry exceeds the central directory";
            return result;
        }
        cd_base += entry_size;
        cd_remaining -= entry_size;
        entries_read += 1;
    }

    if (entries_read != entries_in_cd) {
        result.error = ZipError::corrupted_entry;
        result.error_message =
            "Entradas lidas (" + std::to_string(entries_read) +
            ") differ from expected (" + std::to_string(entries_in_cd) + ")";
        return result;
    }

    result.error = ZipError::ok;
    return result;
}

std::pair<ZipError, std::vector<std::byte>> extract_entry(
    std::span<const std::byte> data,
    const ZipInspection& inspection,
    size_t entry_index) {

    if (entry_index >= inspection.entries.size()) {
        return {ZipError::corrupted_entry, {}};
    }

    const ZipEntry& entry = inspection.entries[entry_index];

    if (entry.is_directory) {
        return {ZipError::ok, {}};
    }

    // Local file header:
    // 0: assinatura PK\x03\x04 (4)
    // 4: required version (2)
    // 6: flag of general purpose (2)
    // 8: compression method (2)
    // 10: modification time (2)
    // 12: Date of modification (2)
    // 14: CRC32 (4)
    // 18: compressed size (4)
    // 22: uncompressed size (4)
    // 26: file name length (2)
    // 28: extra field length (2)
    // 30: file name (variable)
    // ...

    if (entry.offset + 30 > data.size()) {
        return {ZipError::truncated, {}};
    }

    const std::byte* local_base = data.data() + entry.offset;
    if (local_base[0] != std::byte{'P'} || local_base[1] != std::byte{'K'} ||
        local_base[2] != std::byte{'\x03'} || local_base[3] != std::byte{'\x04'}) {
        return {ZipError::corrupted_entry, {}};
    }

    uint16_t name_length =
        static_cast<uint16_t>(read_le32_impl(reinterpret_cast<const std::byte*>(local_base + 26)) & 0xFFFFu);
    uint16_t extra_length =
        static_cast<uint16_t>(read_le32_impl(reinterpret_cast<const std::byte*>(local_base + 28)) & 0xFFFFu);

    size_t data_offset = entry.offset + 30 + name_length + extra_length;
    if (data_offset + entry.compressed_size > data.size()) {
        return {ZipError::truncated, {}};
    }

    std::vector<std::byte> output;
    output.reserve(entry.uncompressed_size);

    uint16_t compression_method =
        static_cast<uint16_t>(read_le32_impl(reinterpret_cast<const std::byte*>(local_base + 8)) & 0xFFFFu);

    if (compression_method == 0) {
        // Stored (no compression): copies directly.
        output.assign(data.data() + data_offset,
                      data.data() + data_offset + entry.compressed_size);
    } else if (compression_method == 8) {
        // Deflate: Try to decompress with inflate.
        std::span<const std::byte> compressed(
            data.data() + data_offset, entry.compressed_size);
        auto inflate_err = zip::inflate(compressed, output);
        if (inflate_err != zip::InflateError::ok) {
            return {ZipError::unsupported_compression, {}};
        }
    } else {
        return {ZipError::unsupported_compression, {}};
    }

    // Check CRC32 if available.
    if (entry.crc32 != 0 && crc32(output) != entry.crc32) {
        return {ZipError::corrupted_entry, {}};
    }

    return {ZipError::ok, std::move(output)};
}

} // namespace poolup::import

