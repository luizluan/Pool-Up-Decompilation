#ifndef POOLUP_GAME_VEC2_H
#define POOLUP_GAME_VEC2_H

// ============================================================================
// 2-float vector used by the original simulation.
//
// The original binary (MFC, Win32) saves the vectors as two floats
// consecutive and uses four auxiliary routines to manipulate them:
//
// FUN_0040d880 @0x40d880 — copy (dst = src)
// FUN_0040e480 @ 0x40e480 — escala in-place (v *= s)
// FUN_0040e700 @0x40e700 — assignment (v = {x, y})
// FUN_0040e720 @ 0x40e720 — soma in-place   (dst += src)
//
// The port uses a struct POD with the same order of fields, so that the
// match to the offsets of the original be direct.
//
// Note: English identifiers, comments in Portuguese —
// Same convention adopted in include/poolup/game/aim_math.h.
// ============================================================================

namespace poolup::game {

struct Vec2 {
    float x = 0.0f;
    float y = 0.0f;
};

// FUN_0040d880 @0x40d880 — copy.
[[nodiscard]] constexpr Vec2 vec_copy(const Vec2& src) noexcept { return src; }

// FUN_0040e480 @ 0x40e480 — escala in-place.
constexpr void vec_scale(Vec2& v, float factor) noexcept {
    v.x *= factor;
    v.y *= factor;
}

// FUN_0040e700 @0x40e700 — assignment.
constexpr void vec_set(Vec2& v, float x, float y) noexcept {
    v.x = x;
    v.y = y;
}

// FUN_0040e720 @ 0x40e720 — soma in-place.
constexpr void vec_add(Vec2& dst, const Vec2& src) noexcept {
    dst.x += src.x;
    dst.y += src.y;
}

} // namespace poolup::game

#endif // POOLUP_GAME_VEC2_H
