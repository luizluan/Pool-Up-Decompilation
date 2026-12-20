// Name edit field of the Hall of Fame (0x418450, key handler 0x4185f0) and
// the entry rename of 0x412850.

#include <poolup/game/high_score.h>
#include <poolup/game/name_entry.h>

#include <iostream>
#include <string>

namespace {

int failures = 0;

void check(bool condition, const std::string& message) {
    std::cout << (condition ? "PASS: " : "FAIL: ") << message << "\n";
    if (!condition) ++failures;
}

using poolup::game::font::Metrics;
using poolup::game::nameentry::NameEdit;
using poolup::game::nameentry::Result;

// Every printable ASCII character is 10 px wide, others 0 (no glyph).
Metrics make_metrics() {
    Metrics metrics;
    for (int c = 0x20; c < 0x7f; ++c) {
        metrics.width[static_cast<std::size_t>(c)] = 10;
    }
    return metrics;
}

void edit_tests() {
    const Metrics metrics = make_metrics();
    NameEdit edit("Player", &metrics);
    check(edit.text() == "Player" && edit.selected(),
          "the field starts selected with the entry name (+0x140 = 1)");

    check(edit.key('A') == Result::Edited && edit.text() == "A" &&
              !edit.selected(),
          "the first character replaces the whole selected text (0x418661)");
    check(edit.key('b') == Result::Edited && edit.text() == "Ab",
          "later characters are appended (0x42caf0)");
    check(edit.key(1) == Result::Ignored && edit.text() == "Ab",
          "a character without a glyph is ignored (table +0x148)");
    check(edit.key(poolup::game::nameentry::kTab) == Result::Ignored,
          "Tab only posts event 0x54, it is not a commit");
    check(edit.key(poolup::game::nameentry::kBackspace) == Result::Edited &&
              edit.text() == "A",
          "backspace removes the last character (0x418768)");
    check(edit.key(poolup::game::nameentry::kBackspace) == Result::Edited &&
              edit.text().empty(),
          "backspace empties the text");
    check(edit.key(poolup::game::nameentry::kBackspace) == Result::Ignored,
          "backspace on an empty text does nothing");
    check(edit.key(poolup::game::nameentry::kEnter) == Result::Submit,
          "Enter submits (0x417e4b -> event 0x5c)");
}

void selection_tests() {
    const Metrics metrics = make_metrics();
    NameEdit edit("Player", &metrics);
    check(edit.key(poolup::game::nameentry::kBackspace) == Result::Edited &&
              edit.text().empty() && !edit.selected(),
          "backspace while selected clears the whole text");

    NameEdit unmatched("Player", &metrics);
    check(unmatched.key(2) == Result::Ignored && unmatched.selected() &&
              unmatched.text() == "Player",
          "an ignored character keeps the selection");
}

void width_tests() {
    const Metrics metrics = make_metrics();  // field 0x82 = 130 px = 13 glyphs
    NameEdit edit("x", &metrics);
    for (int i = 0; i < 20; ++i) edit.key('W');
    check(edit.text() == std::string(13, 'W'),
          "text that no longer fits the field width 0x82 is cut back (0x4186e5)");
    check(edit.key('Z') == Result::Edited && edit.text() == std::string(13, 'W'),
          "a further character is dropped at the width limit");
    check(edit.key(poolup::game::nameentry::kBackspace) == Result::Edited &&
              edit.key('Z') == Result::Edited &&
              edit.text() == std::string(12, 'W') + "Z",
          "after a backspace a character fits again");
}

void rename_tests() {
    using poolup::game::highscore::Table;
    using poolup::game::highscore::make_code;
    Table table;
    const int rank = table.insert("Player", 1000, 1);
    check(rank == 0, "the game over entry lands at rank 0");
    table.rename(rank, "Luiz");
    check(table.entry(rank).name == "Luiz" && table.entry(rank).score == 1000 &&
              table.entry(rank).games == 1,
          "rename (0x412850) keeps the score and the games");
    check(table.entry(rank).code == make_code("Luiz", 1000, 1),
          "rename recomputes the entry code (0x413350)");
    table.rename(99, "x");
    check(table.entry(0).name == "Luiz", "rename ignores a rank of 8 or more");
}

}  // namespace

int main() {
    edit_tests();
    selection_tests();
    width_tests();
    rename_tests();
    if (failures != 0) {
        std::cout << failures << " failure(s)\n";
        return 1;
    }
    std::cout << "All name entry tests passed\n";
    return 0;
}
