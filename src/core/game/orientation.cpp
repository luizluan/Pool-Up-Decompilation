// ============================================================================
// Ball orientation math — port of the original matrix routines.
//
// FUN_004054a0 @0x4054a0 — rotation from axis and angle
// FUN_00405780 @0x405780 — product into a new matrix (types 0 and 2 only)
// FUN_00406840 @0x406840 — product in place (types 0 and 2 only)
// FUN_00406280 @0x406280 — 3 x 3 product, summation order preserved
// FUN_00401650 @0x401650 — orientation to texture offsets
// FUN_00435f60 @0x435f60 — MSVC _CIasin: atan2(x, sqrt((1 + x)(1 - x)))
// ============================================================================

#include <poolup/game/orientation.h>

#include <cmath>

namespace poolup::game {
namespace {

// 0x4515a0: the double 0x400921fb53c8d4f1 (3.14159265, not M_PI).
constexpr double kPi = 3.14159265;
// 0x4515b8: 0.5; 0x4516c0: 256.0.
constexpr double kHalf = 0.5;
constexpr double kSteps = 256.0;

float to_float(double value) noexcept { return static_cast<float>(value); }

// __ftol (0x435b60): truncation toward zero.
int ftol(double value) noexcept { return static_cast<int>(value); }

} // namespace

float rolling_scale() noexcept {
    // 0x40d370: fld 1.0f (0x4515b0); fdiv 7.5f (0x45264c); fstp 0x46a968.
    return to_float(1.0 / 7.5);
}

Orientation rotation_from_axis_angle(float x, float y, float z,
                                     float angle) noexcept {
    Orientation r;
    // |axis|² stored as a float at [esp+0x1c].
    const float length_sq = to_float((static_cast<double>(x) * x +
                                      static_cast<double>(y) * y) +
                                     static_cast<double>(z) * z);
    if (length_sq == 0.0f || angle == 0.0f) {
        return r;  // 0x4055df: type 0.
    }

    const double inverse = 1.0 / std::sqrt(static_cast<double>(length_sq));
    const float ux = to_float(x * inverse);
    const float uy = to_float(y * inverse);
    const double uz = z * inverse;  // Stays on the FPU stack.

    const double c = std::cos(static_cast<double>(angle));
    const double t = 1.0 - c;
    const double s = std::sin(static_cast<double>(angle));

    const float sx = to_float(s * ux);  // [esp+0x14]
    const float sy = to_float(s * uy);  // [esp+0x10]
    const float sz = to_float(s * uz);  // [esp+0x0c]
    const float tx = to_float(t * ux);  // [esp+0x04]
    const float ty = to_float(t * uy);  // [esp+0x08]

    r.m[0] = to_float(static_cast<double>(tx) * ux + c);
    r.m[5] = to_float(static_cast<double>(ty) * uy + c);
    r.m[10] = to_float(t * uz * uz + c);

    const float txy = to_float(static_cast<double>(tx) * uy);
    const float txz = to_float(static_cast<double>(tx) * uz);
    const double tyz = uz * static_cast<double>(ty);

    r.m[1] = to_float(static_cast<double>(txy) - sz);
    r.m[2] = to_float(static_cast<double>(txz) + sy);
    r.m[4] = to_float(static_cast<double>(txy) + sz);
    r.m[6] = to_float(tyz - sx);
    r.m[8] = to_float(static_cast<double>(txz) - sy);
    r.m[9] = to_float(tyz + sx);
    r.type = 2;
    return r;
}

Orientation compose(const Orientation& a, const Orientation& b) noexcept {
    if (b.identity()) {
        return a;
    }
    if (a.identity()) {
        return b;
    }
    // FUN_00406280: out = a · b, in the x87 summation order.
    const auto& p = a.m;
    const auto& q = b.m;
    const auto mul = [](float u, float v) {
        return static_cast<double>(u) * static_cast<double>(v);
    };
    Orientation r;
    r.m[0] = to_float((mul(p[0], q[0]) + mul(p[1], q[4])) + mul(p[2], q[8]));
    r.m[1] = to_float((mul(p[0], q[1]) + mul(q[9], p[2])) + mul(p[1], q[5]));
    r.m[2] = to_float((mul(q[10], p[2]) + mul(p[1], q[6])) + mul(q[2], p[0]));
    r.m[4] = to_float((mul(p[4], q[0]) + mul(p[6], q[8])) + mul(p[5], q[4]));
    r.m[5] = to_float((mul(q[9], p[6]) + mul(q[5], p[5])) + mul(p[4], q[1]));
    r.m[6] = to_float((mul(q[10], p[6]) + mul(q[6], p[5])) + mul(q[2], p[4]));
    r.m[8] = to_float((mul(p[8], q[0]) + mul(p[10], q[8])) + mul(p[9], q[4]));
    r.m[9] = to_float((mul(q[9], p[10]) + mul(q[5], p[9])) + mul(p[8], q[1]));
    r.m[10] =
        to_float((mul(q[10], p[10]) + mul(q[6], p[9])) + mul(q[2], p[8]));
    r.type = a.type | b.type;
    return r;
}

TextureOffsets texture_offsets(const Orientation& o) noexcept {
    // An identity matrix reads as the unit matrix.
    std::array<float, 12> m = o.m;
    if (o.identity()) {
        m = {1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f,
             0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f};
    }
    const double m00 = m[0];
    const double m01 = m[1];
    const double m02 = m[2];
    const double m11 = m[5];
    const double m20 = m[8];
    const double m21 = m[9];
    const double m22 = m[10];

    // 0x4016a3: a, kept as a double at [esp+0x14].
    double a = (m00 == 0.0) ? kPi * kHalf : std::atan(m02 / m00);

    // 0x4016cd: b. 0x435f60 is asin.
    double b = 0.0;
    if (!(m00 < 0.0)) {
        b = std::asin(-m01);
    } else if (m01 < 0.0) {
        b = kPi - std::asin(-m01);
    } else {
        b = -kPi - std::asin(-m01);
    }

    // 0x40171b: c.
    double c = 0.0;
    if (m11 == 0.0) {
        c = kPi * kHalf;
    } else if (m00 != 0.0 && !((m20 * m02) / m00 > m22)) {
        c = std::atan(m21 / m11);
    } else {
        const double q = m21 / m11;
        c = (q < 0.0) ? std::atan(q) + kPi : std::atan(q) - kPi;
    }

    // 0x40178b: wrap each negative angle by 2π (pi + pi).
    const double two_pi = kPi + kPi;
    if (c < 0.0) {
        c += two_pi;
    }
    if (a < 0.0) {
        a += two_pi;
    }
    if (b < 0.0) {
        b += two_pi;
    }

    TextureOffsets out;
    out.column = ftol(c * kSteps / two_pi);  // +0x88
    out.first = ftol(a * kSteps / two_pi);   // +0x8c
    out.second = ftol(b * kSteps / two_pi);  // +0x90
    return out;
}

} // namespace poolup::game
