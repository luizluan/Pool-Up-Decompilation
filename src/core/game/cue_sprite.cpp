// Port of the cue view renderer (FUN_00402050, FUN_00402420, FUN_004026f0).
// See cue_sprite.h. x87 runs with 53-bit precision (control word 0x27f):
// intermediate values are doubles, rounded to float where the original
// stores a DWORD. __ftol (0x435b60) truncates; 0x4360fb is floor.

#include <poolup/game/cue_sprite.h>

#include <poolup/game/ball_sprite.h>

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace poolup::game {

namespace {

int ftol(double v) noexcept { return static_cast<int>(v); }

// Constants of .rdata.
constexpr float k315 = 315.0f;               // 0x4518a0
constexpr float k360 = 360.0f;               // 0x45189c
constexpr float kMinus45 = -45.0f;           // 0x451898
constexpr float k45 = 45.0f;                 // 0x451894
constexpr float k90 = 90.0f;                 // 0x451890
constexpr double kFour = 4.0;                // 0x451888
constexpr float kInv180 = 0.0055555557f;     // 0x451880
constexpr float kSubSteps = 64.0f;           // 0x45187c
constexpr float kSubStepsNeg = 63.0f;        // 0x451878
constexpr double kHalf = 0.5;                // 0x4515b8
constexpr float kOne = 1.0f;                 // 0x4515b0
constexpr double kOneD = 1.0;                // 0x4516e0
constexpr double k180 = 180.0;               // 0x451870
constexpr double kPi = 3.14159265;           // 0x451770
constexpr double k45D = 45.0;                // 0x451868

std::uint8_t blend64(std::uint8_t cur, std::uint8_t prev, int fr) noexcept {
    // ((cur - prev)·fr + prev·64) >> 6, arithmetic shift.
    const int v = (static_cast<int>(cur) - static_cast<int>(prev)) * fr +
                  (static_cast<int>(prev) << 6);
    return static_cast<std::uint8_t>(v >> 6);
}

std::uint8_t blend_palette(std::uint16_t cur, std::uint16_t prev, int fr) noexcept {
    // ((C[cur] - C[prev])·fr + C[prev]·64) >> 14.
    const int v = (static_cast<int>(cur) - static_cast<int>(prev)) * fr +
                  (static_cast<int>(prev) << 6);
    return static_cast<std::uint8_t>(v >> 14);
}

// Sub-pixel shift for passes 2 and 3 (0x40306f, 0x403539).
struct Shift {
    int whole = 0;
    int fraction = 0;
};

}  // namespace

Palette16 make_palette16(std::span<const std::uint8_t> rgb) {
    Palette16 out{};
    for (std::size_t i = 0; i < out.size() && i * 3 + 2 < rgb.size(); ++i) {
        for (std::size_t c = 0; c < 3; ++c) {
            out[i][c] = static_cast<std::uint16_t>(rgb[i * 3 + c] * 0x101);
        }
    }
    return out;
}

int find_palette_colour(std::span<const std::uint8_t> rgb, std::uint8_t r,
                        std::uint8_t g, std::uint8_t b) noexcept {
    for (std::size_t i = 0; i < 256 && i * 3 + 2 < rgb.size(); ++i) {
        if (rgb[i * 3] == r && rgb[i * 3 + 1] == g && rgb[i * 3 + 2] == b) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

IndexedBitmap compose_cue_source(const IndexedBitmap& blank,
                                 const IndexedBitmap& cue,
                                 std::span<const std::uint8_t> mask,
                                 std::span<const std::uint8_t> inverse,
                                 std::span<const std::uint8_t> weights) {
    IndexedBitmap out = blank;
    if (cue.width != blank.width || cue.height != blank.height) {
        return out;
    }
    // 0x41f350 case 8: memory row y pairs with mask row H - 1 - y.
    const auto w = static_cast<std::size_t>(out.width);
    const int h = out.height;
    for (int y = 0; y < h; ++y) {
        const std::size_t row = static_cast<std::size_t>(y) * w;
        const std::size_t mask_row = static_cast<std::size_t>(h - 1 - y) * w;
        for (std::size_t x = 0; x < w; ++x) {
            const std::size_t i = row + x;
            if (i >= cue.pixels.size()) return out;
            const std::size_t m = mask_row + x;
            const std::uint8_t a = m < mask.size() ? mask[m] : kAlphaOpaque;
            out.pixels[i] =
                blend_alpha_index(inverse, weights, cue.pixels[i], out.pixels[i], a);
        }
    }
    return out;
}

float cue_render_angle(float radians) noexcept {
    // fld rad; fmul 180.0; fdiv 3.14159265; fsubr 45.0; fstp float.
    return static_cast<float>(k45D - static_cast<double>(radians) * k180 / kPi);
}

CueAngle normalize_cue_angle(float angle) noexcept {
    double a = angle;
    float stored = angle;
    if (a > k315) {
        do {
            a -= k360;
        } while (a > k315);
        stored = static_cast<float>(a);
    }
    if (a < kMinus45) {
        do {
            a += k360;
        } while (a < kMinus45);
        stored = static_cast<float>(a);
    }
    CueAngle out;
    if (a > k45) {
        do {
            a -= k90;
            ++out.quadrant;
        } while (a > k45);
        stored = static_cast<float>(a);
    }
    out.degrees = stored;
    return out;
}

CueImage rotate_cue(const IndexedBitmap& source, float degrees, std::uint8_t key,
                    const Palette16& palette,
                    std::span<const std::uint8_t> inverse) {
    CueImage out;
    const int w = source.width;
    const int h = source.height;
    if (w <= 0 || h <= 0 ||
        source.pixels.size() < static_cast<std::size_t>(w) * static_cast<std::size_t>(h) ||
        inverse.size() != 0x10000) {
        return out;
    }

    // 0x4027d2: θ = atan(1)·4 · a · (1/180)f, kept unrounded for tan.
    const double theta_exact = std::atan2(1.0, 1.0) * kFour *
                               static_cast<double>(degrees) *
                               static_cast<double>(kInv180);
    const float theta = static_cast<float>(theta_exact);
    const float t = std::fabs(static_cast<float>(std::tan(theta_exact * kHalf)));
    const float s = std::fabs(static_cast<float>(std::sin(static_cast<double>(theta))));
    const double c = std::cos(static_cast<double>(theta));
    const bool negative = theta < 0.0f;

    const int ws = ftol(w * static_cast<double>(s) + kHalf);
    const int out_w = ws + ftol(h * c + kHalf);
    const int out_h = ftol(h * static_cast<double>(s) + kHalf) + ftol(w * c + kHalf);
    if (out_w <= 0 || out_h <= 0) {
        return out;
    }
    const auto W = static_cast<std::size_t>(out_w);
    const std::size_t pixels = W * static_cast<std::size_t>(out_h);
    std::vector<std::uint8_t> rgb(pixels * 3, 0);  // B, G, R per pixel
    std::vector<std::uint8_t> alpha(pixels, 0);

    // 0x402adc: x0 = ftol((h - 1)·t + 0.5); pass 2 origin column.
    const int x0 = ftol((h - 1) * static_cast<double>(t) + kHalf);
    const int column_origin = negative ? w : x0;

    // --- Pass 1: x shear by tan(θ/2) (0x402c26) ----------------------------
    for (int y = 0; y < h && y < out_h; ++y) {
        const double f = y * static_cast<double>(t);
        const int ix = ftol(f);
        const int fr = ftol((f - ix) * static_cast<double>(kSubSteps));
        const std::uint8_t* row = source.pixels.data() + static_cast<std::size_t>(y) * w;
        const int start = negative ? ix : x0 - ix;
        std::uint8_t prev = key;
        const auto emit = [&](int x, std::uint8_t cur) {
            const int pos = start + x;
            if (pos < 0 || pos >= out_w) return;
            const std::size_t i = static_cast<std::size_t>(y) * W + static_cast<std::size_t>(pos);
            alpha[i] = static_cast<std::uint8_t>((prev == key ? 0 : 0x3f - fr) +
                                                 (cur == key ? 0 : fr));
            for (int ch = 0; ch < 3; ++ch) {
                // Bytes are B, G, R: palette16 channel 2, 1, 0.
                rgb[i * 3 + static_cast<std::size_t>(ch)] = blend_palette(
                    palette[cur][2 - ch], palette[prev][2 - ch], fr);
            }
            prev = cur;
        };
        if (!negative) {
            for (int x = 0; x < w; ++x) emit(x, row[x]);
        } else {
            // 0x402dfb: right to left, the neighbour is on the right.
            for (int x = w - 1; x >= 0; --x) emit(x, row[x]);
        }
    }

    // --- Pass 2: y shear by sin θ (0x40306f), columns 0..x0 + w - 1 --------
    const int columns = x0 + w;
    for (int col = 0; col < columns && col < out_w; ++col) {
        double v = static_cast<double>(col - column_origin) * static_cast<double>(s);
        if (negative) v = -v;
        Shift shift;
        if (v < 0.0) {
            const double v1 = v - static_cast<double>(kOne);
            const float stored = static_cast<float>(v1);
            shift.whole = ftol(std::floor(v1));
            shift.fraction = ftol((static_cast<double>(kOne) -
                                   (static_cast<double>(stored) - shift.whole)) *
                                  static_cast<double>(kSubStepsNeg));
        } else {
            shift.whole = ftol(v);
            shift.fraction = ftol((v - shift.whole) * static_cast<double>(kSubSteps));
        }
        const auto at = [&](int r) {
            return static_cast<std::size_t>(r) * W + static_cast<std::size_t>(col);
        };
        std::array<std::uint8_t, 4> prev{};  // alpha, B, G, R
        const auto step = [&](int dst, int src) {
            const std::size_t d = at(dst);
            const std::size_t sidx = at(src);
            const std::array<std::uint8_t, 4> cur{alpha[sidx], rgb[sidx * 3],
                                                  rgb[sidx * 3 + 1], rgb[sidx * 3 + 2]};
            alpha[d] = blend64(cur[0], prev[0], shift.fraction);
            for (std::size_t ch = 0; ch < 3; ++ch) {
                rgb[d * 3 + ch] = blend64(cur[ch + 1], prev[ch + 1], shift.fraction);
            }
            prev = cur;
        };
        const auto clear = [&](int r) {
            const std::size_t d = at(r);
            alpha[d] = 0;
            rgb[d * 3] = rgb[d * 3 + 1] = rgb[d * 3 + 2] = 0;
        };
        if (shift.whole >= 0) {
            for (int r = out_h - 1; r >= shift.whole; --r) step(r, r - shift.whole);
            for (int r = std::min(shift.whole, out_h) - 1; r >= 0; --r) clear(r);
        } else {
            const int n = -shift.whole;
            for (int r = 0; r < out_h - n; ++r) step(r, r + n);
            for (int r = std::max(out_h - n, 0); r < out_h; ++r) clear(r);
        }
    }

    // --- Pass 3: x shear by tan(θ/2) and palette lookup (0x403539) ---------
    out.width = out_w;
    out.height = out_h;
    out.index.assign(pixels, 0);
    out.alpha.assign(pixels, 0);
    const int row_origin = negative ? ws : out_h - ws;
    for (int r = 0; r < out_h; ++r) {
        float v = static_cast<float>(static_cast<double>(r - row_origin) *
                                     static_cast<double>(t));
        if (negative) v = -v;
        Shift shift;
        if (v < 0.0f) {
            shift.whole = ftol(std::floor(static_cast<double>(v)) - kOneD);
            shift.fraction =
                ftol((static_cast<double>(kOne) -
                      ((static_cast<double>(v) - static_cast<double>(kOne)) - shift.whole)) *
                     static_cast<double>(kSubStepsNeg));
        } else {
            shift.whole = ftol(v);
            shift.fraction = ftol((static_cast<double>(v) - shift.whole) *
                                  static_cast<double>(kSubSteps));
        }
        const std::size_t base = static_cast<std::size_t>(r) * W;
        std::array<std::uint8_t, 4> prev{};
        const auto step = [&](int dst, int src) {
            const std::size_t sidx = base + static_cast<std::size_t>(src);
            const std::array<std::uint8_t, 4> cur{alpha[sidx], rgb[sidx * 3],
                                                  rgb[sidx * 3 + 1], rgb[sidx * 3 + 2]};
            const std::size_t d = base + static_cast<std::size_t>(dst);
            out.alpha[d] = blend64(cur[0], prev[0], shift.fraction);
            const unsigned b = blend64(cur[1], prev[1], shift.fraction);
            const unsigned g = blend64(cur[2], prev[2], shift.fraction);
            const unsigned red = blend64(cur[3], prev[3], shift.fraction);
            const unsigned rgb565 = ((red & 0xf8u) << 8) | ((g & 0xfcu) << 3) | (b >> 3);
            out.index[d] = inverse[rgb565];
            prev = cur;
        };
        if (shift.whole >= 0) {
            for (int x = 0; x < out_w - shift.whole; ++x) step(x, x + shift.whole);
        } else {
            const int n = -shift.whole;
            for (int x = out_w - 1; x >= n; --x) step(x, x - n);
        }
        // The remaining pixels stay 0 (index 0, alpha 0), as the original
        // clears them.
    }
    return out;
}

CuePlacement place_cue(float ball_x, float ball_y, float length, float angle,
                       float diagonal, int width, int height) noexcept {
    // 0x40248a: d = diag·0.5 + L; x = ftol(cos·d + bx - W·0.5 + 0.5).
    const double d = static_cast<double>(diagonal) * kHalf + static_cast<double>(length);
    const double a = static_cast<double>(angle);
    CuePlacement p;
    p.x = static_cast<std::int16_t>(
        ftol(std::cos(a) * d + ball_x - width * kHalf + kHalf));
    p.y = static_cast<std::int16_t>(
        ftol(std::sin(a) * d + ball_y - height * kHalf + kHalf));
    return p;
}

float cue_diagonal(int width, int height) noexcept {
    return static_cast<float>(std::sqrt(static_cast<double>(
        static_cast<float>(width * width + height * height))));
}

} // namespace poolup::game
