#include <poolup/game/wedstrijd.h>

namespace poolup::game::wedstrijd {

// 0x414640: only event 0x15 with 0x311b or 0x3122 is handled. 0x3122 returns
// at once when the page is <= 0 (0x414677), 0x311b when it is >= 3
// (0x414686); otherwise the page moves by -1 (0x3122) or +1 (0x311b) and the
// jump table at 0x4147c4 sets the page widgets.
bool Pager::on_button(std::uint16_t id, bool& changed) noexcept {
    changed = false;
    if (id != kPreviousButtonId && id != kNextButtonId) return false;
    if (id == kPreviousButtonId) {
        if (page_ <= 0) return true;
        --page_;
    } else {
        if (page_ >= kLastPage) return true;
        ++page_;
    }
    changed = true;
    return true;
}

} // namespace poolup::game::wedstrijd
