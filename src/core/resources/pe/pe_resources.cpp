#include <poolup/resources/pe_resources.h>

#include <optional>

namespace poolup::resources::pe {

namespace {

std::optional<std::uint32_t> u16_at(std::span<const std::byte> d, std::size_t o) {
    if (o > d.size() || d.size() - o < 2) return std::nullopt;
    return static_cast<std::uint32_t>(d[o]) |
           (static_cast<std::uint32_t>(d[o + 1]) << 8);
}

std::optional<std::uint32_t> u32_at(std::span<const std::byte> d, std::size_t o) {
    if (o > d.size() || d.size() - o < 4) return std::nullopt;
    return static_cast<std::uint32_t>(d[o]) |
           (static_cast<std::uint32_t>(d[o + 1]) << 8) |
           (static_cast<std::uint32_t>(d[o + 2]) << 16) |
           (static_cast<std::uint32_t>(d[o + 3]) << 24);
}

struct Section {
    std::uint32_t virtual_address = 0;
    std::uint32_t virtual_size = 0;
    std::uint32_t raw_offset = 0;
    std::uint32_t raw_size = 0;
};

struct Image {
    std::span<const std::byte> data;
    std::vector<Section> sections;
    std::uint32_t resource_rva = 0;
    std::uint32_t resource_size = 0;
};

constexpr std::size_t kMaxSections = 96;
constexpr std::uint32_t kMaxDirectoryEntries = 4096;

PeError parse_image(std::span<const std::byte> data, Image& out) {
    out = Image{};
    out.data = data;
    const auto mz = u16_at(data, 0);
    if (!mz || *mz != 0x5a4d) return PeError::bad_header;
    const auto lfanew = u32_at(data, 0x3c);
    if (!lfanew) return PeError::bad_header;
    const auto signature = u32_at(data, *lfanew);
    if (!signature || *signature != 0x00004550) return PeError::bad_header;
    const std::size_t coff = static_cast<std::size_t>(*lfanew) + 4;
    const auto section_count = u16_at(data, coff + 2);
    const auto optional_size = u16_at(data, coff + 16);
    if (!section_count || !optional_size || *section_count > kMaxSections) {
        return PeError::bad_header;
    }
    const std::size_t optional = coff + 20;
    const auto magic = u16_at(data, optional);
    if (!magic) return PeError::truncated;
    std::size_t count_offset = 0;
    if (*magic == 0x10b) {
        count_offset = 92;  // PE32
    } else if (*magic == 0x20b) {
        count_offset = 108;  // PE32+
    } else {
        return PeError::bad_header;
    }
    const auto directory_count = u32_at(data, optional + count_offset);
    if (!directory_count) return PeError::truncated;
    if (*directory_count > 2 && count_offset + 4 + 3 * 8 <= *optional_size) {
        const std::size_t resource_entry = optional + count_offset + 4 + 2 * 8;
        const auto rva = u32_at(data, resource_entry);
        const auto size = u32_at(data, resource_entry + 4);
        if (!rva || !size) return PeError::truncated;
        out.resource_rva = *rva;
        out.resource_size = *size;
    }
    const std::size_t table = optional + *optional_size;
    for (std::size_t i = 0; i < *section_count; ++i) {
        const std::size_t s = table + i * 40;
        const auto vsize = u32_at(data, s + 8);
        const auto va = u32_at(data, s + 12);
        const auto rsize = u32_at(data, s + 16);
        const auto roff = u32_at(data, s + 20);
        if (!vsize || !va || !rsize || !roff) return PeError::truncated;
        out.sections.push_back({*va, *vsize, *roff, *rsize});
    }
    return PeError::ok;
}

// File offset of `size` bytes at `rva`, inside one section's raw data.
std::optional<std::size_t> rva_to_offset(const Image& image, std::uint32_t rva,
                                         std::uint32_t size) {
    for (const Section& s : image.sections) {
        const std::uint64_t extent =
            s.virtual_size > s.raw_size ? s.raw_size : s.virtual_size;
        const std::uint64_t start = s.virtual_address;
        if (rva < start || static_cast<std::uint64_t>(rva) + size > start + extent) {
            continue;
        }
        const std::uint64_t offset = s.raw_offset + (rva - start);
        if (offset + size > image.data.size()) return std::nullopt;
        return static_cast<std::size_t>(offset);
    }
    return std::nullopt;
}

// Looks up `id` in the resource directory at `directory` (relative to the
// resource section). `match_any` takes the first entry (language level).
// Returns the entry's offset field.
PeError directory_lookup(const Image& image, std::size_t base,
                         std::uint32_t directory, std::uint32_t id,
                         bool match_any, std::uint32_t& entry_field) {
    if (directory > image.resource_size || image.resource_size - directory < 16) {
        return PeError::truncated;
    }
    const auto named = u16_at(image.data, base + directory + 12);
    const auto numbered = u16_at(image.data, base + directory + 14);
    if (!named || !numbered) return PeError::truncated;
    const std::uint32_t total = *named + *numbered;
    if (total > kMaxDirectoryEntries) return PeError::bad_header;
    if (static_cast<std::uint64_t>(directory) + 16 + total * 8ull > image.resource_size) {
        return PeError::truncated;
    }
    for (std::uint32_t i = 0; i < total; ++i) {
        const std::size_t entry = base + directory + 16 + i * 8;
        const auto name = u32_at(image.data, entry);
        const auto field = u32_at(image.data, entry + 4);
        if (!name || !field) return PeError::truncated;
        if (!match_any && ((*name & 0x80000000u) != 0 || *name != id)) continue;
        entry_field = *field;
        return PeError::ok;
    }
    return PeError::not_found;
}

} // namespace

PeError find_resource(std::span<const std::byte> data, std::uint16_t type,
                      std::uint16_t id, std::span<const std::byte>& out) {
    out = {};
    Image image;
    if (const PeError e = parse_image(data, image); e != PeError::ok) return e;
    if (image.resource_rva == 0 || image.resource_size == 0) {
        return PeError::no_resources;
    }
    const auto base = rva_to_offset(image, image.resource_rva, image.resource_size);
    if (!base) return PeError::truncated;

    // Type → name → language; the first two levels must be subdirectories,
    // the last a data entry.
    std::uint32_t field = 0;
    if (const PeError e = directory_lookup(image, *base, 0, type, false, field);
        e != PeError::ok) {
        return e;
    }
    if ((field & 0x80000000u) == 0) return PeError::bad_header;
    if (const PeError e = directory_lookup(image, *base, field & 0x7fffffffu, id,
                                           false, field);
        e != PeError::ok) {
        return e;
    }
    if ((field & 0x80000000u) == 0) return PeError::bad_header;
    if (const PeError e = directory_lookup(image, *base, field & 0x7fffffffu, 0,
                                           true, field);
        e != PeError::ok) {
        return e;
    }
    if ((field & 0x80000000u) != 0) return PeError::bad_header;
    if (field > image.resource_size || image.resource_size - field < 16) {
        return PeError::truncated;
    }
    const auto rva = u32_at(data, *base + field);
    const auto size = u32_at(data, *base + field + 4);
    if (!rva || !size) return PeError::truncated;
    const auto offset = rva_to_offset(image, *rva, *size);
    if (!offset) return PeError::truncated;
    out = data.subspan(*offset, *size);
    return PeError::ok;
}

PeError decode_cursor_group(std::span<const std::byte> data,
                            std::uint16_t group_id, CursorImage& out) {
    out = CursorImage{};
    std::span<const std::byte> group;
    if (const PeError e = find_resource(data, kResourceGroupCursor, group_id, group);
        e != PeError::ok) {
        return e;
    }
    // NEWHEADER (reserved, type 2, count) then 14-byte CURSORDIR entries.
    const auto type = u16_at(group, 2);
    const auto count = u16_at(group, 4);
    if (!type || !count) return PeError::truncated;
    if (*type != 2 || *count == 0) return PeError::unsupported;
    const auto cursor_id = u16_at(group, 6 + 12);
    if (!cursor_id) return PeError::truncated;

    std::span<const std::byte> cursor;
    if (const PeError e = find_resource(data, kResourceCursor,
                                        static_cast<std::uint16_t>(*cursor_id), cursor);
        e != PeError::ok) {
        return e;
    }
    // LOCALHEADER (hotspot x, y) then a BITMAPINFOHEADER whose height covers
    // the XOR and AND masks.
    const auto hot_x = u16_at(cursor, 0);
    const auto hot_y = u16_at(cursor, 2);
    const auto header_size = u32_at(cursor, 4);
    const auto width = u32_at(cursor, 8);
    const auto double_height = u32_at(cursor, 12);
    const auto bit_count = u16_at(cursor, 18);
    const auto compression = u32_at(cursor, 20);
    if (!hot_x || !hot_y || !header_size || !width || !double_height ||
        !bit_count || !compression) {
        return PeError::truncated;
    }
    if (*header_size < 40 || *bit_count != 1 || *compression != 0) {
        return PeError::unsupported;
    }
    const auto w = static_cast<std::int32_t>(*width);
    const auto h2 = static_cast<std::int32_t>(*double_height);
    if (w <= 0 || w > 256 || h2 <= 0 || h2 > 512 || (h2 % 2) != 0) {
        return PeError::unsupported;
    }
    const int h = h2 / 2;
    const std::size_t stride = static_cast<std::size_t>((w + 31) / 32) * 4;
    const std::size_t palette = 4 + *header_size;
    const std::size_t xor_mask = palette + 2 * 4;
    const std::size_t and_mask = xor_mask + stride * static_cast<std::size_t>(h);
    if (and_mask + stride * static_cast<std::size_t>(h) > cursor.size()) {
        return PeError::truncated;
    }
    const auto bit = [&](std::size_t mask, int x, int memory_row) {
        const auto byte = static_cast<std::uint8_t>(
            cursor[mask + static_cast<std::size_t>(memory_row) * stride +
                   static_cast<std::size_t>(x / 8)]);
        return (byte >> (7 - (x % 8))) & 1;
    };

    out.width = w;
    out.height = h;
    out.hot_x = static_cast<int>(*hot_x);
    out.hot_y = static_cast<int>(*hot_y);
    out.rgba.assign(static_cast<std::size_t>(w) * static_cast<std::size_t>(h) * 4, 0);
    for (int y = 0; y < h; ++y) {
        const int memory_row = h - 1 - y;  // DIB rows are bottom-up
        for (int x = 0; x < w; ++x) {
            const int a = bit(and_mask, x, memory_row);
            const int c = bit(xor_mask, x, memory_row);
            if (a == 1 && c == 1) {
                out = CursorImage{};
                return PeError::unsupported;  // screen inversion
            }
            if (a == 1) continue;  // transparent
            // RGBQUAD is blue, green, red, reserved.
            const std::size_t q = palette + static_cast<std::size_t>(c) * 4;
            std::uint8_t* p = out.rgba.data() +
                              (static_cast<std::size_t>(y) * w + x) * 4;
            p[0] = static_cast<std::uint8_t>(cursor[q + 2]);
            p[1] = static_cast<std::uint8_t>(cursor[q + 1]);
            p[2] = static_cast<std::uint8_t>(cursor[q]);
            p[3] = 255;
        }
    }
    return PeError::ok;
}

} // namespace poolup::resources::pe
