#ifndef POOLUP_RESOURCES_MSF_READER_H
#define POOLUP_RESOURCES_MSF_READER_H

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace poolup::resources::msf {

// Block types recognized in the PoolEmUp.MSF file.
enum class BlockType : uint8_t {
    unknown = 0,
    rcx = 1,      // Color palette
    riw = 2,      // Indexed or RGB image
    rax = 3,      //  Transparency mask (alpha)
    rwav = 4,     //  Audio PCM 8-bit unsigned mono
    rdx = 5,      // Fonte
    raw_obj = 6,  //  Generic object (????)
};

// MSF catalog entry.
struct MsfsEntry {
    uint16_t id = 0;
    std::string tag;          // "RCX ", "RIW ", "RAX ", "RWAV", "RDX ", "????"
    std::string name;         // Up to 8 characters, filled with NUL bytes or spaces
    uint32_t offset = 0;      //  Absolute block offset in MSF
    uint32_t size = 0;        //  Block size
    BlockType type = BlockType::unknown;
    std::vector<std::byte> data;  //  Extracted content (filled after reading)
};

// MSF reading result.
struct MsfsArchive {
    uint16_t version = 0;
    uint32_t entry_count = 0;
    uint16_t reserved = 0;
    std::vector<MsfsEntry> entries;
    std::unordered_map<std::string, size_t> entries_by_name;
    std::unordered_map<uint16_t, size_t> entries_by_id;
};

// MSF reading errors.
enum class MsfsError : uint8_t {
    ok = 0,
    too_small = 1,
    bad_signature = 2,
    bad_version = 3,
    table_overflow = 4,
    bad_entry_offset = 5,
    bad_entry_size = 6,
    truncated = 7,
    unknown_block_type = 8,
    duplicate_name = 9,
    duplicate_id = 10,
    read_error = 11,
};

// Reads and validates an MSF file without extracting blocks individually.
// Do not execute package code.
[[nodiscard]] MsfsError inspect_msf(std::span<const std::byte> data,
                                    MsfsArchive& archive);

// Extracts raw data from an MSF entry into a buffer.
[[nodiscard]] MsfsError extract_entry(std::span<const std::byte> data,
                                      const MsfsArchive& archive,
                                      size_t entry_index,
                                      std::vector<std::byte>& out_data);

// Find an entry by name (e.g. "poolgame", "ball0x0").
[[nodiscard]] std::optional<size_t> find_entry_by_name(
    const MsfsArchive& archive, std::string_view name);

// Find an entry by the numerical ID.
[[nodiscard]] std::optional<size_t> find_entry_by_id(
    const MsfsArchive& archive, uint16_t id);

} // namespace poolup::resources::msf

#endif // POOLUP_RESOURCES_MSF_READER_H
