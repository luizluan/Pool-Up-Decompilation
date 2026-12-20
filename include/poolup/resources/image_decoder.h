#ifndef POOLUP_RESOURCES_IMAGE_DECODER_H
#define POOLUP_RESOURCES_IMAGE_DECODER_H

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace poolup::resources::decode {

// Result of decoding an MSF image.
struct DecodedImage {
    int width = 0;
    int height = 0;
    int bpp = 0;                 // 8 (indexed) or 24 (RGB)
    bool bottom_up = false;      //  negative height in MSF = bottom-up storage
    // RGBA when bpp==8 (use palette). When bpp==24: 3 bytes per pixel in file
    // order, which is B, G, R (0x4230a0 reads red from byte 2).
    std::vector<std::uint8_t> pixels;
    std::vector<std::uint8_t> alpha;   // RAX masks only (0.255)
};

// Image decoding errors.
enum class ImageError : uint8_t {
    ok = 0,
    truncated = 1,
    bad_header = 2,
    unsupported_bpp = 3,
    size_mismatch = 4,
};

// Decodes a RIW block (image) using the RCX palette.
// `palette` must contain 256 RGB colors when bpp==8.
[[nodiscard]] ImageError decode_riw(std::span<const std::byte> data,
                                    std::span<const std::uint8_t> palette,
                                    DecodedImage& out);

// RCX palette decoded.
struct RcxPalette {
    std::vector<std::uint8_t> rgb;            // count * 3 (triplets R,G,B)
    std::vector<std::uint8_t> table_256x256;  // 0x10000 bytes, optional
    std::vector<std::uint8_t> table_128x256;  // 0x8000 bytes, optional
};

// Decodes an RCX block (optional palette + auxiliary tables).
[[nodiscard]] ImageError decode_rcx(std::span<const std::byte> data,
                                    RcxPalette& out);

// Decodes a RAX block (alpha mask, 6 bits per pixel).
[[nodiscard]] ImageError decode_rax(std::span<const std::byte> data,
                                    DecodedImage& out);

// 24 bpp RIW → 8 bpp, as the original loader does for the 8 bpp screen
// (FUN_004230a0 case 0x18 → 8, FUN_0041c450, FUN_0041c4b0): Floyd–Steinberg
// error diffusion with weights 7/3/5/1 (in 1/16), clamped channels looked
// up in the 5-6-5 inverse table (palette+0x1c, 0x10000 bytes), rows
// processed in file order with error buffers swapped by row parity.
// gr is DecodedImage::pixels of a 24 bpp image (width · 3 bytes per row),
// palette_rgb holds 256 R, G, B triplets.
[[nodiscard]] std::vector<std::uint8_t> dither_bgr24_to_indexed(
    std::span<const std::uint8_t> bgr, int width, int height,
    std::span<const std::uint8_t> palette_rgb,
    std::span<const std::uint8_t> table565);

} // namespace poolup::resources::decode

#endif // POOLUP_RESOURCES_IMAGE_DECODER_H
