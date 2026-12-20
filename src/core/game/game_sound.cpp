// Port of the game screen sound selection. See game_sound.h.

#include <poolup/game/game_sound.h>

namespace poolup::game::sound {

namespace {

// FUN_004099d0 @0x4099d0: `ball` is the event argument (negative for a
// bonus pocket), `foul` is 1 for event 0x39 and 0 for 0x38.
EffectCue pocket_effect(int ball, bool foul, bool diamond) noexcept {
    if (diamond) {
        // 0x409a04: mode 2.
        return {ball > 0 ? 6 : 0x10, 3};
    }
    if (ball < 0) {
        return {7, 3};  // 0x409a29
    }
    if (!foul && ball != 0) {
        return {5, 3};  // 0x409a46
    }
    return {0x10, 3};  // 0x409a4e
}

}  // namespace

std::optional<EffectCue> effect_for_event(int event, int argument,
                                          bool diamond) noexcept {
    switch (event) {
        case 0x2f: return EffectCue{1, 4};    // 0x408773, shot
        case 0x35: return EffectCue{3, 2};    // 0x40875b, ball contact
        case 0x38: return pocket_effect(argument, false, diamond);  // 0x40872f
        case 0x39: return pocket_effect(argument, true, diamond);   // 0x408745
        case 0x3b: return EffectCue{0xb, 4};  // 0x408d20
        case 0x3e: return EffectCue{0xf, 5};  // 0x408900
        case 0x3f: return EffectCue{0x11, 3}; // 0x40894a
        case 0x41: return EffectCue{0xd, 4};  // 0x408974
        case 0x47: return EffectCue{0xa, 5};  // 0x408e5d
        case 0x48: return EffectCue{8, 5};    // 0x408e07
        case 0x49: return EffectCue{9, 5};    // 0x408e48
        default: return std::nullopt;
    }
}

namespace {

bool after(std::uint32_t a, std::uint32_t b) noexcept {
    return static_cast<std::int32_t>(a - b) > 0;
}

}  // namespace

bool EffectChannels::busy(int channel, std::uint32_t now) const noexcept {
    for (const auto& item : queue_[static_cast<std::size_t>(channel)]) {
        if (after(item.end, now)) return true;
    }
    return false;
}

std::optional<ChannelPlay> EffectChannels::play(int index, int priority,
                                                std::uint32_t now,
                                                std::uint32_t duration_ms) {
    // 0x409413: three attempts (counter 0..2 at 0x40949b).
    for (int attempt = 0; attempt <= 2; ++attempt) {
        // 0x409423: increment, wrap above 3 to 1.
        if (++rotation_ > 3) rotation_ = 1;
        const int ch = rotation_;
        const auto slot = static_cast<std::size_t>(ch);
        // 0x409438: a channel holding a higher priority is used only when
        // idle (0x418f00).
        if (priority_[slot] > priority && busy(ch, now)) continue;
        // 0x40944e..0x409469: signed now - last > 200.
        if (last_start_[slot] &&
            static_cast<std::int32_t>(now - *last_start_[slot]) <= kChannelGapMs) {
            continue;
        }
        // 0x418e60(channel, priority, 0): restart when the new priority is
        // higher (0x418e8e; the equal case needs the third argument).
        const bool restart = priority > priority_[slot];
        const bool was_busy = busy(ch, now);
        priority_[slot] = priority;  // 0x418ea0
        last_start_[slot] = now;     // 0x40948a
        auto& queue = queue_[slot];
        if (restart || !was_busy) {
            queue.clear();  // 0x429780 flush (or nothing left playing)
            queue.push_back({index, now, now + duration_ms, true});
            return ChannelPlay{ch, index,
                               restart && was_busy ? ChannelPlay::Action::Cut
                                                   : ChannelPlay::Action::Start};
        }
        // 0x42a330 -> 0x429800: appended after the last queued sound.
        const std::uint32_t start = queue.back().end;
        queue.push_back({index, start, start + duration_ms, false});
        return ChannelPlay{ch, index, ChannelPlay::Action::Queued};
    }
    return std::nullopt;
}

std::vector<ChannelPlay> EffectChannels::due(std::uint32_t now) {
    std::vector<ChannelPlay> out;
    for (int ch = 0; ch < kChannelCount; ++ch) {
        auto& queue = queue_[static_cast<std::size_t>(ch)];
        for (auto& item : queue) {
            if (!item.started && !after(item.start, now)) {
                item.started = true;
                out.push_back({ch, item.index, ChannelPlay::Action::Start});
            }
        }
        std::erase_if(queue, [now](const Item& item) {
            return item.started && !after(item.end, now);
        });
    }
    return out;
}

void EffectChannels::stop(int channel) noexcept {
    queue_[static_cast<std::size_t>(channel)].clear();
}

void EffectChannels::reset_priorities() noexcept {
    priority_.fill(0);
}

} // namespace poolup::game::sound