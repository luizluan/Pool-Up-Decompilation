// Cursor selection tests: FUN_0042df80 (id 0 → default, SetCursor only on
// change, DAT_0045f620 starts at 0xffff).

#include <poolup/game/cursor.h>

#include <iostream>
#include <string>

namespace {

int failures = 0;

void check(bool condition, const std::string& message) {
    std::cout << (condition ? "PASS: " : "FAIL: ") << message << "\n";
    if (!condition) {
        ++failures;
    }
}

} // namespace

int main() {
    using namespace poolup::game;
    CursorTracker tracker;
    check(tracker.current() == 0xffff, "DAT_0045f620 starts at 0xffff");
    check(tracker.select(kCursorDefault), "start-up cursor 0 is applied (0x40abb1)");
    check(tracker.current() == 0, "0 maps to DAT_0047139c = 0 (IDC_ARROW)");
    check(!tracker.select(kCursorDefault), "same id does not call SetCursor again");
    check(tracker.select(kCursorCrossHair), "0x6f is applied");
    check(!tracker.select(kCursorCrossHair), "repeated 0x6f is skipped");
    check(tracker.select(kCursorDefault) && tracker.current() == 0,
          "back to the default arrow");

    if (failures != 0) {
        std::cout << failures << " failure(s)\n";
        return 1;
    }
    std::cout << "All cursor tests passed\n";
    return 0;
}