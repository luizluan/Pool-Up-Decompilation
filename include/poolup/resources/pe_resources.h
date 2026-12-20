#ifndef POOLUP_RESOURCES_PE_RESOURCES_H
#define POOLUP_RESOURCES_PE_RESOURCES_H

// Static reader for the Win32 resources of the original executable.
//
// The original loads its cursors with LoadCursorA(hInstance, id) in
// FUN_0042df80 when the id is below 32000. Those cursors are RT_GROUP_CURSOR
// resources of Pool 'm Up.exe, not MSF entries. This reader parses the PE
// headers and the resource directory without mapping or running any code.

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace poolup::resources::pe {

enum class PeError : std::uint8_t {
    ok = 0,
    bad_header,    // not a PE image, or inconsistent headers
    no_resources,  // no resource directory
    not_found,     // the type or id is absent
    truncated,     // an offset or size points outside the file
    unsupported,   // a resource format this reader does not decode
};

inline constexpr std::uint16_t kResourceCursor = 1;       // RT_CURSOR
inline constexpr std::uint16_t kResourceGroupCursor = 12;  // RT_GROUP_CURSOR

// Finds resource `type`/`id` (numeric) and returns its bytes. When several
// languages exist, the first directory entry is used.
[[nodiscard]] PeError find_resource(std::span<const std::byte> image,
                                    std::uint16_t type, std::uint16_t id,
                                    std::span<const std::byte>& out);

// A decoded cursor: top-down RGBA rows, alpha 0 or 255.
struct CursorImage {
    int width = 0;
    int height = 0;
    int hot_x = 0;
    int hot_y = 0;
    std::vector<std::uint8_t> rgba;
};

// Decodes the first image of cursor group `group_id`. Only 1 bpp cursors
// are supported. A pixel with AND = 1 and XOR = 1 inverts the screen under
// it; RGBA cannot express that, so such a cursor reports `unsupported`.
[[nodiscard]] PeError decode_cursor_group(std::span<const std::byte> image,
                                          std::uint16_t group_id,
                                          CursorImage& out);

} // namespace poolup::resources::pe

#endif // POOLUP_RESOURCES_PE_RESOURCES_H
