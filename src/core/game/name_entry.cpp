#include <poolup/game/name_entry.h>

#include <utility>

namespace poolup::game::nameentry {

NameEdit::NameEdit(std::string text, const font::Metrics* metrics, int width)
    : text_(std::move(text)), metrics_(metrics), width_(width) {}

Result NameEdit::key(std::uint8_t character) {
    if (metrics_ == nullptr) return Result::Ignored;
    if (character == kBackspace) {  // 0x418768
        if (text_.empty()) return Result::Ignored;
        if (selected_) {
            text_.clear();
        } else {
            text_.pop_back();
        }
        selected_ = false;
        return Result::Edited;
    }
    if (character == kEnter) return Result::Submit;  // 0x4187b9
    if (character == kTab) return Result::Ignored;   // 0x41874e
    if (metrics_->width[character] == 0) return Result::Ignored;  // 0x418642
    if (selected_) text_.clear();  // 0x418661: the first key replaces all
    selected_ = false;             // 0x418688
    text_.push_back(static_cast<char>(character));  // 0x4186a4: 0x42caf0
    if (metrics_->text_width(text_) > width_) {     // 0x4186e1..0x4186f3
        text_.pop_back();
    }
    return Result::Edited;
}

}  // namespace poolup::game::nameentry
