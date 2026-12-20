#include <poolup/resources/msf_reader.h>

#include <algorithm>
#include <array>
#include <cstring>
#include <string>
#include <string_view>
#include <vector>

namespace poolup::resources::msf {
namespace {

[[nodiscard]] uint16_t read_le16_impl(const std::byte* p) noexcept {
    uint16_t v = 0;
    std::memcpy(&v, p, 2);
    return v;
}

[[nodiscard]] uint32_t read_le32_impl(const std::byte* p) noexcept {
    uint32_t v = 0;
    std::memcpy(&v, p, 4);
    return v;
}

} // namespace

namespace internal {

uint16_t read_le16(std::span<const std::byte> data, size_t offset) {
    if (offset + 2 > data.size()) return 0;
    return read_le16_impl(reinterpret_cast<const std::byte*>(data.data() + offset));
}

uint32_t read_le32(std::span<const std::byte> data, size_t offset) {
    if (offset + 4 > data.size()) return 0;
    return read_le32_impl(reinterpret_cast<const std::byte*>(data.data() + offset));
}

BlockType tag_to_block_type(std::string_view tag) {
    if (tag == "RCX ") return BlockType::rcx;
    if (tag == "RIW ") return BlockType::riw;
    if (tag == "RAX ") return BlockType::rax;
    if (tag == "RWAV") return BlockType::rwav;
    if (tag == "RDX ") return BlockType::rdx;
    if (tag == "????") return BlockType::raw_obj;
    return BlockType::unknown;
}

std::string decode_name(std::span<const std::byte> data,
                        size_t offset, size_t length) {
    std::string result;
    result.reserve(length);
    for (size_t i = 0; i < length; ++i) {
        char c = static_cast<char>(data[offset + i]);
        if (c == '\0') break;
        result.push_back(c);
    }
    // Removes spaces on the right (MSF convention).
    while (!result.empty() && result.back() == ' ') result.pop_back();
    return result;
}

} // namespace internal

MsfsError inspect_msf(std::span<const std::byte> data,
                      MsfsArchive& archive) {
    archive = MsfsArchive{};

    // MSF needs at least the header (8 bytes) + at least one input (22 bytes).
    if (data.size() < 30) {
        return MsfsError::too_small;
    }

    // Header:
    // 0: u16 version (= 3)
    // 2: u32 number of entries
    // 6: u16 reservado (= 0)
    archive.version = internal::read_le16(data, 0);
    archive.entry_count = internal::read_le32(data, 2);
    archive.reserved = internal::read_le16(data, 6);

    if (archive.version != 3) {
        return MsfsError::bad_version;
    }

    const size_t table_start = 8;
    const size_t entry_size = 22;
    const size_t table_end = table_start + archive.entry_count * entry_size;

    if (table_end > data.size()) {
        return MsfsError::table_overflow;
    }

    // Read every entry in the table.
    for (uint32_t i = 0; i < archive.entry_count; ++i) {
        size_t pos = table_start + static_cast<size_t>(i) * entry_size;

        MsfsEntry entry;
        entry.id = internal::read_le16(data, pos);
        entry.tag = std::string(reinterpret_cast<const char*>(data.data() + pos + 2), 4);
        entry.name = internal::decode_name(data, pos + 6, 8);
        entry.offset = internal::read_le32(data, pos + 14);
        entry.size = internal::read_le32(data, pos + 18);
        entry.type = internal::tag_to_block_type(entry.tag);

        // Validate offset and block size.
        if (entry.offset < table_end) {
            return MsfsError::bad_entry_offset;
        }
        if (entry.offset + entry.size > data.size()) {
            return MsfsError::bad_entry_size;
        }

        // Duplicate names and IDs are legitimate in MSF: multiple entries
        // represent frames of the same animation (e.g. "buitenra" 8x,
        // "newcueal" 5x) and some IDs repeat each other.
        // first occurrence; index access remains available.
        size_t idx = archive.entries.size();
        archive.entries.push_back(entry);
        if (!entry.name.empty() &&
            !archive.entries_by_name.contains(entry.name)) {
            archive.entries_by_name[entry.name] = idx;
        }
        if (!archive.entries_by_id.contains(entry.id)) {
            archive.entries_by_id[entry.id] = idx;
        }
    }

    return MsfsError::ok;
}

MsfsError extract_entry(std::span<const std::byte> data,
                        const MsfsArchive& archive,
                        size_t entry_index,
                        std::vector<std::byte>& out_data) {
    if (entry_index >= archive.entries.size()) {
        return MsfsError::read_error;
    }

    const MsfsEntry& entry = archive.entries[entry_index];

    if (entry.offset + entry.size > data.size()) {
        return MsfsError::truncated;
    }

    out_data.assign(data.data() + entry.offset,
                    data.data() + entry.offset + entry.size);
    return MsfsError::ok;
}

std::optional<size_t> find_entry_by_name(const MsfsArchive& archive,
                                         std::string_view name) {
    auto it = archive.entries_by_name.find(std::string(name));
    if (it != archive.entries_by_name.end()) return it->second;
    return std::nullopt;
}

std::optional<size_t> find_entry_by_id(const MsfsArchive& archive,
                                       uint16_t id) {
    auto it = archive.entries_by_id.find(id);
    if (it != archive.entries_by_id.end()) return it->second;
    return std::nullopt;
}

} // namespace poolup::resources::msf
