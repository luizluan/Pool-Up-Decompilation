// PE resource reader tests: a synthetic PE32 image with one cursor group,
// malformed inputs, and, when the original executable is present, the
// cursor groups that FUN_0042df80 loads with LoadCursorA (0x69, 0x6a, 0x6b,
// 0x6f).

#include <poolup/resources/pe_resources.h>

#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

namespace {

int failures = 0;

void check(bool condition, const std::string& message) {
    std::cout << (condition ? "PASS: " : "FAIL: ") << message << "\n";
    if (!condition) {
        ++failures;
    }
}

using namespace poolup::resources::pe;

void put16(std::vector<std::byte>& d, std::size_t o, std::uint32_t v) {
    d[o] = static_cast<std::byte>(v & 0xff);
    d[o + 1] = static_cast<std::byte>((v >> 8) & 0xff);
}

void put32(std::vector<std::byte>& d, std::size_t o, std::uint32_t v) {
    put16(d, o, v & 0xffff);
    put16(d, o + 2, v >> 16);
}

void put8(std::vector<std::byte>& d, std::size_t o, std::uint8_t v) {
    d[o] = static_cast<std::byte>(v);
}

// PE32 with one section (.rsrc at RVA 0x1000, file offset 0x200) holding
// RT_CURSOR 11 and RT_GROUP_CURSOR 111 (language 1043).
// The 8 x 4 cursor, top row first:
//   y 0: all transparent
//   y 1: 4 colour-1 pixels, then 4 colour-0 pixels
//   y 2: 4 colour-0 pixels, then 4 transparent
//   y 3: all colour 1
std::vector<std::byte> make_image(bool inverted_pixel) {
    std::vector<std::byte> d(0x400, std::byte{0});
    put16(d, 0, 0x5a4d);
    put32(d, 0x3c, 0x40);
    put32(d, 0x40, 0x00004550);
    const std::size_t coff = 0x44;
    put16(d, coff, 0x14c);
    put16(d, coff + 2, 1);       // sections
    put16(d, coff + 16, 0xe0);   // optional header size
    const std::size_t opt = coff + 20;
    put16(d, opt, 0x10b);
    put32(d, opt + 92, 16);      // data directories
    put32(d, opt + 96 + 16, 0x1000);  // resource RVA
    put32(d, opt + 96 + 20, 0x200);   // resource size
    const std::size_t sec = opt + 0xe0;
    put32(d, sec + 8, 0x200);    // virtual size
    put32(d, sec + 12, 0x1000);  // RVA
    put32(d, sec + 16, 0x200);   // raw size
    put32(d, sec + 20, 0x200);   // raw offset

    const std::size_t r = 0x200;
    // Root: types 1 and 12.
    put16(d, r + 14, 2);
    put32(d, r + 16, 1);
    put32(d, r + 20, 0x80000000u | 0x20);
    put32(d, r + 24, 12);
    put32(d, r + 28, 0x80000000u | 0x38);
    // Type 1: id 11.
    put16(d, r + 0x20 + 14, 1);
    put32(d, r + 0x20 + 16, 11);
    put32(d, r + 0x20 + 20, 0x80000000u | 0x50);
    // Type 12: id 111.
    put16(d, r + 0x38 + 14, 1);
    put32(d, r + 0x38 + 16, 111);
    put32(d, r + 0x38 + 20, 0x80000000u | 0x68);
    // Language directories.
    put16(d, r + 0x50 + 14, 1);
    put32(d, r + 0x50 + 16, 1043);
    put32(d, r + 0x50 + 20, 0x80);
    put16(d, r + 0x68 + 14, 1);
    put32(d, r + 0x68 + 16, 1043);
    put32(d, r + 0x68 + 20, 0x90);
    // Data entries.
    constexpr std::uint32_t kCursorSize = 4 + 40 + 8 + 16 + 16;
    put32(d, r + 0x80, 0x1000 + 0xa0);
    put32(d, r + 0x84, kCursorSize);
    put32(d, r + 0x90, 0x1000 + 0xa0 + kCursorSize);
    put32(d, r + 0x94, 20);

    // Cursor: hotspot, BITMAPINFOHEADER, two RGBQUADs, XOR then AND.
    const std::size_t c = r + 0xa0;
    put16(d, c, 3);
    put16(d, c + 2, 2);
    put32(d, c + 4, 40);
    put32(d, c + 8, 8);
    put32(d, c + 12, 8);  // XOR + AND
    put16(d, c + 16, 1);
    put16(d, c + 18, 1);
    // Colour 1: blue 0x30, green 0x20, red 0x10.
    put8(d, c + 48, 0x30);
    put8(d, c + 49, 0x20);
    put8(d, c + 50, 0x10);
    const std::size_t x = c + 52;
    const std::size_t a = x + 16;
    // Memory row m is screen row 3 - m; stride 4 bytes.
    put8(d, x + 0 * 4, 0xff);  // y 3
    put8(d, a + 1 * 4, 0x0f);  // y 2
    put8(d, x + 2 * 4, 0xf0);  // y 1
    put8(d, a + 3 * 4, 0xff);  // y 0
    if (inverted_pixel) {
        put8(d, x + 3 * 4, 0x80);  // AND 1 and XOR 1 at (0, 0)
    }

    const std::size_t g = c + kCursorSize;
    put16(d, g + 2, 2);
    put16(d, g + 4, 1);
    put16(d, g + 6, 8);
    put16(d, g + 8, 8);
    put16(d, g + 10, 1);
    put16(d, g + 12, 1);
    put32(d, g + 14, kCursorSize);
    put16(d, g + 18, 11);
    return d;
}

std::filesystem::path exe_path() {
    if (const char* env = std::getenv("POOLUP_EXE")) {
        return env;
    }
    return std::filesystem::path(POOLUP_SOURCE_DIR) / "Pool 'm Up" / "Pool 'm Up.exe";
}

const std::uint8_t* pixel(const CursorImage& c, int x, int y) {
    return c.rgba.data() + (static_cast<std::size_t>(y) * c.width + x) * 4;
}

} // namespace

int main() {
    // --- Synthetic image --------------------------------------------------
    {
        const auto image = make_image(false);
        std::span<const std::byte> group;
        check(find_resource(image, kResourceGroupCursor, 111, group) == PeError::ok &&
                  group.size() == 20,
              "group 111 found through type, id and language levels");
        std::span<const std::byte> none;
        check(find_resource(image, kResourceGroupCursor, 112, none) ==
                  PeError::not_found,
              "absent id reports not_found");
        check(find_resource(image, 3, 1, none) == PeError::not_found,
              "absent type reports not_found");

        CursorImage cursor;
        check(decode_cursor_group(image, 111, cursor) == PeError::ok,
              "cursor group 111 decodes");
        check(cursor.width == 8 && cursor.height == 4, "size 8 x 4 (half of biHeight)");
        check(cursor.hot_x == 3 && cursor.hot_y == 2, "hotspot from LOCALHEADER");
        check(pixel(cursor, 0, 0)[3] == 0 && pixel(cursor, 7, 0)[3] == 0,
              "top row transparent (AND = 1)");
        const auto* white = pixel(cursor, 0, 1);
        check(white[0] == 0x10 && white[1] == 0x20 && white[2] == 0x30 &&
                  white[3] == 255,
              "colour 1 converts RGBQUAD blue-green-red to RGBA");
        check(pixel(cursor, 4, 1)[3] == 255 && pixel(cursor, 4, 1)[0] == 0,
              "colour 0 is opaque black");
        check(pixel(cursor, 0, 2)[3] == 255 && pixel(cursor, 4, 2)[3] == 0,
              "AND mask splits row 2");
        check(pixel(cursor, 7, 3)[3] == 255 && pixel(cursor, 7, 3)[0] == 0x10,
              "bottom screen row is the first memory row");
    }

    // --- Malformed inputs -------------------------------------------------
    {
        CursorImage cursor;
        std::span<const std::byte> out;
        check(find_resource({}, kResourceGroupCursor, 111, out) == PeError::bad_header,
              "empty input is not a PE image");
        auto no_mz = make_image(false);
        no_mz[0] = std::byte{0};
        check(find_resource(no_mz, kResourceGroupCursor, 111, out) == PeError::bad_header,
              "missing MZ rejected");
        auto far_header = make_image(false);
        put32(far_header, 0x3c, 0x7fffffff);
        check(find_resource(far_header, kResourceGroupCursor, 111, out) ==
                  PeError::bad_header,
              "e_lfanew outside the file rejected");
        auto cut = make_image(false);
        cut.resize(0x2a0);
        check(decode_cursor_group(cut, 111, cursor) == PeError::truncated,
              "resource data past the end reports truncated");
        auto no_rsrc = make_image(false);
        put32(no_rsrc, 0x44 + 20 + 96 + 16, 0);
        check(find_resource(no_rsrc, kResourceGroupCursor, 111, out) ==
                  PeError::no_resources,
              "zero resource directory reports no_resources");
        auto loop = make_image(false);
        put16(loop, 0x200 + 14, 0xffff);
        check(find_resource(loop, kResourceGroupCursor, 111, out) != PeError::ok,
              "oversized directory rejected");
        check(decode_cursor_group(make_image(true), 111, cursor) == PeError::unsupported &&
                  cursor.rgba.empty(),
              "screen-inverting pixel reports unsupported");
    }

    // --- Original executable (FR-005) --------------------------------------
    const auto path = exe_path();
    if (!std::filesystem::exists(path)) {
        std::cout << "SKIP: original executable not found at " << path.string() << "\n";
    } else {
        std::ifstream in(path, std::ios::binary);
        std::vector<char> raw((std::istreambuf_iterator<char>(in)),
                              std::istreambuf_iterator<char>());
        const std::span<const std::byte> image(
            reinterpret_cast<const std::byte*>(raw.data()), raw.size());
        struct Expected {
            std::uint16_t id;
            int hot_x;
            int hot_y;
        };
        // 0x69 open hand, 0x6a closed hand, 0x6b pointing hand, 0x6f cross-hair.
        for (const Expected e : {Expected{0x69, 8, 9}, Expected{0x6a, 8, 9},
                                 Expected{0x6b, 7, 0}, Expected{0x6f, 8, 8}}) {
            CursorImage cursor;
            const PeError error = decode_cursor_group(image, e.id, cursor);
            check(error == PeError::ok && cursor.width == 32 && cursor.height == 32 &&
                      cursor.hot_x == e.hot_x && cursor.hot_y == e.hot_y,
                  "cursor group " + std::to_string(e.id) + " is 32 x 32 with hotspot (" +
                      std::to_string(e.hot_x) + ", " + std::to_string(e.hot_y) + ")");
        }
        CursorImage aim;
        if (decode_cursor_group(image, 0x6f, aim) == PeError::ok) {
            check(pixel(aim, 0, 0)[3] == 0, "0x6f corner is transparent");
            const auto* outline = pixel(aim, 7, 0);
            check(outline[3] == 255 && outline[0] == 0, "0x6f outline at (7, 0) is black");
            const auto* arrow = pixel(aim, 7, 1);
            check(arrow[3] == 255 && arrow[0] == 255 && arrow[1] == 255 && arrow[2] == 255,
                  "0x6f top arrow at (7, 1) is white");
        }
    }

    if (failures != 0) {
        std::cout << failures << " failure(s)\n";
        return 1;
    }
    std::cout << "All PE resource tests passed\n";
    return 0;
}
