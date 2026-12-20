#ifndef POOLUP_GAME_SCREEN_CATALOG_H
#define POOLUP_GAME_SCREEN_CATALOG_H

// ============================================================================
// Target-class table of the original screen manager.
//
// 0x42af50 looks a class key up in the registry built by FUN_0042ff90 at the
// static initializers 0x40c8b0 .. 0x40cfb5. The key is the first dword of the
// registered descriptor (the value the initializer pushes); 0x42ad30 then
// creates the object through descriptor +0x14 and calls its vtable +0x9c.
// The app event handler 0x40a4a0 requests the screen ids below.
//
// Every value comes from the executable:
// - initializer_va points at the `push tag` instruction. The descriptor is the
//   `mov ecx, imm32` right after it and the object size is the `push imm32`
//   right before it.
// - create_va is descriptor +0x14; constructor_va is the call target inside
//   create_va.
// - screen_tag_va points at the immediate of the tag check in 0x40a4a0
//   (`cmp dword ptr [eax+0x40], tag`) or, for the intro, at the `push tag` of
//   its constructor 0x414808. 0 when no tag check is known: the game screen is
//   compared by id at +0x44 (0x40a788) instead.
// ============================================================================

#include <array>
#include <cstdint>

namespace poolup::game::screens {

struct ScreenClass {
    std::uint32_t id;           // screen id requested by 0x40a4a0 (0: none)
    std::uint32_t tag;          // class key (descriptor +0x0)
    std::uint32_t descriptor_va;   // registered descriptor object
    std::uint32_t create_va;       // descriptor +0x14: dynamic create function
    std::uint32_t constructor_va;  // constructor called by create_va
    std::uint32_t object_size;     // descriptor +0x4
    std::uint32_t initializer_va;  // `push tag` in the static initializer
    std::uint32_t screen_tag;      // widget class tag of the screen object (+0x40)
    std::uint32_t screen_tag_va;   // immediate of the tag evidence
};

// Ordered by class key (the registry is searched by key).
inline constexpr std::array<ScreenClass, 8> kScreenClasses{{
    // 0x40c8ce, created at 0x40a4dc / 0x40a6fe / 0x40a6fa / 0x40a729.
    {0x2000, 0x800, 0x46a880, 0x40c920, 0x407a10, 0x114, 0x40c8ce, 0, 0},
    // 0x40c9ce, requested by events 0x4e and 0x5d; tag checked at 0x40a654.
    {0x2006, 0x801, 0x46a8e8, 0x40ca10, 0x417440, 0xc8, 0x40c9ce, 0x7350, 0x40a657},
    // 0x40cc9b, requested from item 0x3155; tag checked at 0x40a811.
    {0x2001, 0x802, 0x46a948, 0x40cce0, 0x40d090, 0x70, 0x40cc9b, 0x6372, 0x40a814},
    // 0x40cabe, opened by message 0x401 at 0x40b453; tag pushed at 0x414808.
    {0x2007, 0x803, 0x46a858, 0x40cb00, 0x414800, 0x8c, 0x40cabe, 0x6950, 0x414809},
    // 0x40cbab, requested by event 0x5e; tag checked at 0x40a68f.
    {0x2008, 0x804, 0x46a8c8, 0x40cbf0, 0x414260, 0x74, 0x40cbab, 0x696e, 0x40a692},
    // 0x40cd8b, requested by event 0x5f; tag checked at 0x40a6ca.
    {0x2009, 0x805, 0x46a8a0, 0x40cdd0, 0x410800, 0x70, 0x40cd8b, 0x6350, 0x40a6cd},
    // 0x40cebe, requested by event 0x61 and item 0x3144; tag at 0x40a619.
    {0x200a, 0x806, 0x46a928, 0x40cf00, 0x410af0, 0x94, 0x40cebe, 0x7550, 0x40a61c},
    // 0x40cfab: registered but never requested by 0x40a4a0.
    {0, 0x807, 0x46a908, 0x40cff0, 0x411820, 0x70, 0x40cfab, 0, 0},
}};

// The class the app requests for a screen id, or nullptr.
[[nodiscard]] constexpr const ScreenClass* screen_class_for_id(
    std::uint32_t id) noexcept {
    if (id == 0) return nullptr;
    for (const ScreenClass& entry : kScreenClasses) {
        if (entry.id == id) return &entry;
    }
    return nullptr;
}

// The class registered under a class key, or nullptr.
[[nodiscard]] constexpr const ScreenClass* screen_class_for_tag(
    std::uint32_t tag) noexcept {
    for (const ScreenClass& entry : kScreenClasses) {
        if (entry.tag == tag) return &entry;
    }
    return nullptr;
}

} // namespace poolup::game::screens

#endif // POOLUP_GAME_SCREEN_CATALOG_H
