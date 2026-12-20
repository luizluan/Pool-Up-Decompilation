#ifndef POOLUP_GAME_NAME_ENTRY_H
#define POOLUP_GAME_NAME_ENTRY_H

// ============================================================================
// Name edit field of the Hall of Fame screen (class 0x418450, tag 0x7345).
//
// The screen constructor 0x417580 creates it (0x417aea) for the entry that the
// last game inserted (event 8 returns the rank): id 0x3157, x 0xb4, y
// 0x453c28[rank], layer 0x64, size 0x82 x 0x10, font 0x164d (letterss), the
// entry's current name as its text. The reveal branch 0x417dad shows it.
//
// Key handler 0x4185f0 (vtable +0x90), for a key record whose flags & 7 == 0
// and whose byte +2 is the character:
//   * 8 (backspace, 0x418768): with a non-empty text, clears it all while the
//     field is still "selected" (+0x140) and removes the last character
//     otherwise; the selected flag is cleared.
//   * 9 and 13 (0x41874e, 0x4187b9) only post event 0x54 to the screen. The
//     screen (0x417e4b) turns a record whose byte +2 is 13 into event 0x5c
//     that commits the text.
//   * any other character is accepted only when the font gives it a width
//     (the table at +0x148 is the font's advance table, 0x4310b0). While the
//     field is selected (+0x140, set by the constructor 0x4184ed) the first
//     accepted character replaces the whole text. The character is appended
//     (0x42caf0) when the length is below +0x138 (0x7fffffff); after the
//     layout (vtable +0xb0) a text that needs more than +0x13c (= 1) line is
//     cut back by one character (0x4186e5..0x4186f3).
//
// UNVERIFIED: the layout engine (0x433f70 and the rich text objects) decides
// when a second line is needed. The port treats "does not fit" as the sum of
// the glyph advances exceeding the field width 0x82, which is the one-line
// case; the exact margins and the word-break characters (0x4188a0: space and
// hyphen) of the original layout are not traced. The caret and the selection
// colours (0x46aa28..0x46aa2c) are not drawn.
// ============================================================================

#include <poolup/game/font.h>

#include <cstdint>
#include <string>
#include <string_view>

namespace poolup::game::nameentry {

inline constexpr int kEditId = 0x3157;
inline constexpr int kEditX = 0xb4;
inline constexpr int kEditWidth = 0x82;
inline constexpr int kEditHeight = 0x10;
inline constexpr int kEditLayer = 0x64;
inline constexpr std::uint8_t kBackspace = 8;
inline constexpr std::uint8_t kTab = 9;
inline constexpr std::uint8_t kEnter = 13;

enum class Result {
    Ignored,  // nothing changed and no event of interest
    Edited,   // the text changed (event 0x54 with another character)
    Submit,   // Enter: event 0x54 -> 0x5c, the screen commits the text
};

class NameEdit {
public:
    NameEdit() = default;
    // `metrics` must outlive the field (the screen's font data 5711).
    NameEdit(std::string text, const font::Metrics* metrics,
             int width = kEditWidth);

    Result key(std::uint8_t character);

    [[nodiscard]] const std::string& text() const noexcept { return text_; }
    [[nodiscard]] bool selected() const noexcept { return selected_; }

private:
    std::string text_;
    const font::Metrics* metrics_ = nullptr;
    int width_ = kEditWidth;
    bool selected_ = true;  // +0x140 = 1 at 0x4184ed
};

}  // namespace poolup::game::nameentry

#endif  // POOLUP_GAME_NAME_ENTRY_H
