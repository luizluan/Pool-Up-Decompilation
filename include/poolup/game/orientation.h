#ifndef POOLUP_GAME_ORIENTATION_H
#define POOLUP_GAME_ORIENTATION_H

// ============================================================================
// Ball orientation math recovered from the original matrix library.
//
// The original stores a 4 x 4 float matrix (row stride 4) followed by a type
// word at +0x44 and a flag byte at +0x48 (constructor FUN_00405490 sets both
// to 0). The ball orientation only ever uses two types:
//
//   0 — identity (FUN_00405490, or FUN_004054a0 with a zero axis or angle)
//   2 — rotation (FUN_004054a0); 2 | 2 stays 2
//
// FUN_00405780 and FUN_00406840 dispatch on both types. For 0 they copy the
// other operand; for (2, 2) they call FUN_00406280, the 3 x 3 product.
// Other types (translation, scale, generic) never reach the ball and are not
// ported.
//
// Floating point: the original runs x87 with control word 0x27f (53-bit
// precision), so intermediate values are computed in double and rounded to
// float only where the original stores a DWORD.
// ============================================================================

#include <array>
#include <cstdint>

namespace poolup::game {

struct Orientation {
    // Elements at original float indices 0..11; only 0, 1, 2, 4, 5, 6, 8, 9
    // and 10 are read by the ball code.
    std::array<float, 12> m{};
    // +0x44 type: 0 = identity, 2 = rotation.
    std::uint32_t type = 0;

    [[nodiscard]] bool identity() const noexcept { return type == 0; }
};

// FUN_004054a0 @0x4054a0 — rotation by `angle` radians around the axis
// (x, y, z). A zero axis or a zero angle gives the identity (type 0).
[[nodiscard]] Orientation rotation_from_axis_angle(float x, float y, float z,
                                                   float angle) noexcept;

// FUN_00405780 @0x405780 and FUN_00406840 @0x406840 restricted to types 0
// and 2: returns a * b. The (2, 2) case is FUN_00406280 @0x406280.
[[nodiscard]] Orientation compose(const Orientation& a,
                                  const Orientation& b) noexcept;

// Texture offsets written by FUN_00401650 @0x401650 into the ball sprite:
// +0x88, +0x8c and +0x90. Each is an angle scaled to 256 steps per turn.
struct TextureOffsets {
    int column = 0x80;  // +0x88 (constructor FUN_00401160 value)
    int first = -1;     // +0x8c
    int second = 0x40;  // +0x90

    friend bool operator==(const TextureOffsets&,
                           const TextureOffsets&) = default;
};

// FUN_00401650 @0x401650 (angle part): converts an orientation matrix into
// the three texture offsets.
[[nodiscard]] TextureOffsets texture_offsets(const Orientation& o) noexcept;

// Rolling scale at 0x46a968, set at 0x40d370 to (float)(1.0f / 7.5f):
// radians of visual rotation per unit of distance.
[[nodiscard]] float rolling_scale() noexcept;

} // namespace poolup::game

#endif // POOLUP_GAME_ORIENTATION_H
