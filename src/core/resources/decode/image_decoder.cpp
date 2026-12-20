#include <poolup/resources/image_decoder.h>

#include <algorithm>
#include <array>
#include <cstring>
#include <vector>

namespace poolup::resources::decode {
namespace {

uint16_t read_u16_impl(const std::byte* p) noexcept {
    uint16_t v = 0;
    std::memcpy(&v, p, 2);
    return v;
}

int16_t read_i16_impl(const std::byte* p) noexcept {
    int16_t v = 0;
    std::memcpy(&v, p, 2);
    return v;
}

} // namespace

namespace internal {

uint16_t read_u16(std::span<const std::byte> data, size_t offset) {
    if (offset + 2 > data.size()) return 0;
    return read_u16_impl(reinterpret_cast<const std::byte*>(data.data() + offset));
}

int16_t read_i16(std::span<const std::byte> data, size_t offset) {
    if (offset + 2 > data.size()) return 0;
    return read_i16_impl(reinterpret_cast<const std::byte*>(data.data() + offset));
}

size_t row_bytes_aligned(int width, int bytes_per_pixel) {
    size_t raw = static_cast<size_t>(width) * static_cast<size_t>(bytes_per_pixel);
    return (raw + 3) & ~static_cast<size_t>(3);
}

} // namespace internal

ImageError decode_rcx(std::span<const std::byte> data,
                      RcxPalette& out) {
    out = RcxPalette{};

    if (data.size() < 2) {
        return ImageError::truncated;
    }

    // RCX Header:
    // 0: u16 quantity of colors
    // 2: triplets RGB (count * 3)
    // followed by optional auxiliary tables of 0x8000 or 0x10000 bytes.
    const uint16_t count = internal::read_u16(data, 0);
    if (count <= 1 || count > 256) {
        return ImageError::bad_header;
    }

    const size_t palette_size = 2 + static_cast<size_t>(count) * 3;
    if (palette_size > data.size()) {
        return ImageError::truncated;
    }

    out.rgb.resize(static_cast<size_t>(count) * 3);
    std::memcpy(out.rgb.data(), data.data() + 2, out.rgb.size());

    const size_t remaining = data.size() - palette_size;
    const std::byte* aux = data.data() + palette_size;

    // Known tables: 0x8000, 0x10000 or 0x18000 (0x10000 + 0x8000).
    switch (remaining) {
        case 0:
            break;
        case 0x8000:
            out.table_128x256.resize(0x8000);
            std::memcpy(out.table_128x256.data(), aux, 0x8000);
            break;
        case 0x10000:
            out.table_256x256.resize(0x10000);
            std::memcpy(out.table_256x256.data(), aux, 0x10000);
            break;
        case 0x18000:
            out.table_256x256.resize(0x10000);
            std::memcpy(out.table_256x256.data(), aux, 0x10000);
            out.table_128x256.resize(0x8000);
            std::memcpy(out.table_128x256.data(), aux + 0x10000, 0x8000);
            break;
        default:
            return ImageError::size_mismatch;
    }

    return ImageError::ok;
}

ImageError decode_riw(std::span<const std::byte> data,
                      std::span<const std::uint8_t> palette,
                      DecodedImage& out) {
    out = DecodedImage{};

    if (data.size() < 18) {
        return ImageError::truncated;
    }

    // RIW Header (18 bytes):
    // 0: u16 largura
    // 2: i16 height (negative = bottom-up). original: 0x41d670 reads the
    //    rows in file order into a bottom-up bitmap (+0xb = 1, 0x41e5f0) and
    //    flips them (0x423c60) only when the height is positive.
    // 4: u16 bits por pixel
    // ... remaining header (up to 18 bytes)
    int width = static_cast<int>(internal::read_u16(data, 0));
    int16_t signed_height = internal::read_i16(data, 2);
    uint16_t bpp = internal::read_u16(data, 4);

    if (width <= 0 || signed_height == 0) {
        return ImageError::bad_header;
    }

    int height = signed_height < 0 ? -signed_height : signed_height;
    out.bottom_up = signed_height < 0;
    out.bpp = static_cast<int>(bpp);
    out.width = width;
    out.height = height;

    if (bpp != 8 && bpp != 24) {
        return ImageError::unsupported_bpp;
    }

    int bytes_per_pixel = bpp / 8;
    size_t row_bytes = internal::row_bytes_aligned(width, bytes_per_pixel);
    size_t expected = 18 + row_bytes * static_cast<size_t>(height);

    if (data.size() < expected) {
        return ImageError::size_mismatch;
    }

    const std::byte* pixel_data = data.data() + 18;

    if (bpp == 8) {
        // Indexed image: applies the RCX palette.
        out.pixels.resize(width * height * 4);
        for (int y = 0; y < height; ++y) {
            size_t src_row = static_cast<size_t>(y) * row_bytes;
            size_t dst_row = static_cast<size_t>(y) * static_cast<size_t>(width) * 4;
            for (int x = 0; x < width; ++x) {
                uint8_t index = static_cast<uint8_t>(pixel_data[src_row + x]);
                size_t palette_idx = static_cast<size_t>(index) * 3;
                if (palette_idx + 2 >= palette.size()) {
                    return ImageError::bad_header;
                }
                size_t dst = dst_row + static_cast<size_t>(x) * 4;
                out.pixels[dst] = palette[palette_idx];
                out.pixels[dst + 1] = palette[palette_idx + 1];
                out.pixels[dst + 2] = palette[palette_idx + 2];
                out.pixels[dst + 3] = 255; //  opaque by default
            }
        }
    } else {
        // Image 24 bpp: bytes kept in file order (B, G, R; see 0x4230a0).
        out.pixels.resize(width * height * 3);
        for (int y = 0; y < height; ++y) {
            size_t src_row = static_cast<size_t>(y) * row_bytes;
            size_t dst_row = static_cast<size_t>(y) * static_cast<size_t>(width) * 3;
            for (int x = 0; x < width; ++x) {
                size_t dst = dst_row + static_cast<size_t>(x) * 3;
                out.pixels[dst] = static_cast<uint8_t>(pixel_data[src_row + x * 3]);
                out.pixels[dst + 1] = static_cast<uint8_t>(pixel_data[src_row + x * 3 + 1]);
                out.pixels[dst + 2] = static_cast<uint8_t>(pixel_data[src_row + x * 3 + 2]);
            }
        }
    }

    return ImageError::ok;
}

ImageError decode_rax(std::span<const std::byte> data,
                      DecodedImage& out) {
    out = DecodedImage{};

    if (data.size() < 6) {
        return ImageError::truncated;
    }

    // RAX Header (6 bytes):
    // 0: u16 largura
    // 2: i16 height (sign ignored)
    // 4: u16 bpp (= 0 for alpha mask)
    int width = static_cast<int>(internal::read_u16(data, 0));
    int16_t signed_height = internal::read_i16(data, 2);
    uint16_t bpp = internal::read_u16(data, 4);

    if (width <= 0 || signed_height == 0 || bpp != 0) {
        return ImageError::bad_header;
    }

    // original: 0x41d000 takes |height| and keeps the rows in file order;
    // 0x41d120 and the mode 8 blit (0x41f350 case 8) index them with a
    // top-based row. RAX rows are therefore
    // top-down whatever the sign, unlike RIW rows (see decode_riw).
    int height = signed_height < 0 ? -signed_height : signed_height;
    out.bottom_up = false;
    out.bpp = 0;
    out.width = width;
    out.height = height;

    size_t expected = 6 + static_cast<size_t>(width) * static_cast<size_t>(height);
    if (data.size() < expected) {
        return ImageError::size_mismatch;
    }

    const std::byte* alpha_data = data.data() + 6;
    out.alpha.resize(width * height);
    for (size_t i = 0; i < static_cast<size_t>(width) * static_cast<size_t>(height); ++i) {
        // Original scale: 0 = transparent, 63 = opaque.
        uint8_t value = static_cast<uint8_t>(alpha_data[i]);
        out.alpha[i] = static_cast<uint8_t>((value * 255) / 63);
    }

    return ImageError::ok;
}

std::vector<std::uint8_t> dither_bgr24_to_indexed(
    std::span<const std::uint8_t> bgr, int width, int height,
    std::span<const std::uint8_t> palette_rgb,
    std::span<const std::uint8_t> table565) {
    std::vector<std::uint8_t> out;
    if (width <= 0 || height <= 0 || table565.size() < 0x10000 ||
        palette_rgb.size() < 256 * 3 ||
        bgr.size() < static_cast<std::size_t>(width) * height * 3) {
        return out;
    }
    out.resize(static_cast<std::size_t>(width) * static_cast<std::size_t>(height));

    // 0x41c450: 0x1800 dwords at 0x46ab80 are zeroed. They hold two rows of
    // int16 errors starting at 0x46ab86 (row A) and 0x46db86 (row B); here
    // both are indices in shorts from 0x46ab80. Row widths above 0x7ff
    // pixels would leave the original buffer; they are rejected.
    if (width > 0x7fe) {
        out.clear();
        return out;
    }
    constexpr int kRowA = 3;       // 0x46ab86
    constexpr int kRowB = 0x1803;  // 0x46db86
    std::vector<std::int16_t> err(0x3000 + 6, 0);
    int current = kRowA;  // DAT_00470e88
    int next = kRowB;     // DAT_00470e8c
    int last_parity = 0;  // DAT_00470e86

    const auto wrap = [](int value) { return static_cast<std::int16_t>(value); };
    for (int row = 0; row < height; ++row) {
        // The row counter of 0x4230a0 counts down from the height.
        const int parity = (height - row) & 1;
        for (int x = 0; x < width; ++x) {
            const std::size_t src = (static_cast<std::size_t>(row) * width + x) * 3;
            const int b = bgr[src];
            const int g = bgr[src + 1];
            const int r = bgr[src + 2];
            // 0x41c4b0: same parity → advance one pixel; otherwise select
            // the buffers for this parity without advancing.
            if (parity == last_parity) {
                current += 3;
                next += 3;
            } else {
                current = parity == 0 ? kRowA : kRowB;
                next = parity == 0 ? kRowB : kRowA;
                last_parity = parity;
            }
            const std::int16_t sr = wrap(r + ((err[current] + 8) >> 4));
            const std::int16_t sg = wrap(g + ((err[current + 1] + 8) >> 4));
            const std::int16_t sb = wrap(b + ((err[current + 2] + 8) >> 4));
            const auto clamp = [](std::int16_t v) { return v < 0 ? 0 : (v > 0xff ? 0xff : v); };
            const int cr = clamp(sr);
            const int cg = clamp(sg);
            const int cb = clamp(sb);
            const std::uint8_t index =
                table565[static_cast<std::size_t>(((cr & 0xf8) << 8) | ((cg & 0xfc) << 3) |
                                                  ((cb >> 3) & 0x1f))];
            out[static_cast<std::size_t>(row) * width + x] = index;
            // The error uses the unclamped sums.
            const int er = wrap(sr - palette_rgb[index * 3u]);
            const int eg = wrap(sg - palette_rgb[index * 3u + 1]);
            const int eb = wrap(sb - palette_rgb[index * 3u + 2]);
            const std::array<int, 3> e{er, eg, eb};
            for (int c = 0; c < 3; ++c) {
                err[static_cast<std::size_t>(current + c)] = 0;
                err[static_cast<std::size_t>(current + 3 + c)] = wrap(e[c] * 7);
                auto& below_left = err[static_cast<std::size_t>(next - 3 + c)];
                below_left = wrap(below_left + e[c] * 3);
                auto& below = err[static_cast<std::size_t>(next + c)];
                below = wrap(below + e[c] * 5);
                auto& below_right = err[static_cast<std::size_t>(next + 3 + c)];
                below_right = wrap(below_right + e[c]);
            }
        }
    }
    return out;
}

} // namespace poolup::resources::decode