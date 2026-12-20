#ifndef POOLUP_GAME_GAME_SOUND_H
#define POOLUP_GAME_GAME_SOUND_H

// ============================================================================
// Sound effects of the game screen — port of the selection in its event
// handler FUN_00408530 (jump table byte 0x40923c, dword 0x4091bc) and of
// FUN_004099d0 (pocketed ball).
//
// The game screen constructor (0x407edd..0x4082e9) loads 20 sound objects
// into +0x9c: index i holds RWAV 0x1772 + i (6002..6019) for i < 18, then
// 6000 (+0xe4) and 6001 (+0xe8). FUN_004093c0(index, priority, 0) plays an
// effect when effects are on (+0xf9).
//
// Index: 0 keu_zach, 1 keu_hard, 2 balzacht, 3 balmidde, 4 balband, 5 pot,
// 6 potlette, 7 potjoker, 8 jokerexp, 9 jokervee, 10 jokeront,
// 11 jokerpla, 12 bonusloo (music, +0xf4 = 0xc at 0x408a91), 13 bonusove,
// 14 dommelsc, 15 gameover, 16 potfoul, 17 foul.
// ============================================================================

#include <array>
#include <cstdint>
#include <optional>
#include <vector>

namespace poolup::game::sound {

inline constexpr std::uint16_t kEffectIdBase = 0x1772;  // 6002
inline constexpr int kEffectCount = 18;
inline constexpr int kSoundCount = 20;  // +0x9c..+0xe8

// RWAV id of sound object `index` of the game screen.
[[nodiscard]] constexpr std::uint16_t rwav_id(int index) noexcept {
    return index < kEffectCount
               ? static_cast<std::uint16_t>(kEffectIdBase + index)
               : static_cast<std::uint16_t>(0x1770 + (index - kEffectCount));
}

// Channels: 0x407ecf/0x407ed8 call 0x418fd0 and 0x418f20(4, 0). Channel 0
// holds the music (0x408359: 0x418e60(0, 0, 0)), effects rotate over 1..3.
inline constexpr int kChannelCount = 4;
inline constexpr int kMusicChannel = 0;
inline constexpr std::int32_t kChannelGapMs = 0xc8;  // 0x409463

// Music index +0xf4: 0x12 in the constructor (edi at 0x408099, stored at
// 0x4082f2), 0xc after event 0x4f (0x408a91). Event 0x41 (end of game)
// creates a one-shot timer (vtable 0x451cd4, tick 0x4083c0) that posts
// 0x4f after 0xbc2 ms (0x4089bd, 0x4089e8).
inline constexpr int kMusicTrack = 18;  // RWAV 6000 mainloop
inline constexpr int kBonusTrack = 12;  // RWAV 6014 bonusloo
inline constexpr std::uint32_t kBonusMusicDelayMs = 0xbc2;
inline constexpr int kBonusMusicEvent = 0x4f;
// Event 0x4a (end of the diamond round, 0x408f1f): music index +0xa8 = 0xe
// (RWAV 6016, 0x408fe8), then a one-shot timer of 0x1770 ms posts 0x4e
// (0x408f93, 0x408fbd), which requests screen 0x2006 through event 0x5d.
inline constexpr int kDiamondOverTrack = 14;
inline constexpr std::uint32_t kDiamondOverDelayMs = 0x1770;

// Result of a channel request.
struct ChannelPlay {
    enum class Action {
        Start,   // channel idle: start now (0x42a330 with 0x429880 idle)
        Cut,     // higher priority: flush the channel, start now (0x42a2d0,
                 // mixer 0x429780 then 0x429800)
        Queued,  // equal or lower priority on a busy channel: appended to
                 // the channel queue (0x42a330 -> 0x429800); due() starts it
    };
    int channel = 0;
    int index = 0;
    Action action = Action::Start;
};

// Effect channels of the game screen: FUN_004093c0 (rotation 0x46a700,
// 200 ms gap per channel in +0xfc..+0x108), FUN_00418e60 (priority table
// 0x46aa30) and the busy test FUN_00418f00 (mixer 0x429880). Times are the
// GetTickCount stand-in (0x425680 -> import 0x45127c). The channel length is
// tracked from the effect length because the port's mixers do not report it.
class EffectChannels {
public:
    // FUN_004093c0(index, priority, 0) for an effect of `duration_ms`.
    // Nothing when every attempt fails.
    [[nodiscard]] std::optional<ChannelPlay> play(int index, int priority,
                                                  std::uint32_t now,
                                                  std::uint32_t duration_ms);
    // Queued effects whose turn came, as Start actions.
    [[nodiscard]] std::vector<ChannelPlay> due(std::uint32_t now);
    // Opposite of mixer 0x429880: a sound plays or waits on the channel.
    [[nodiscard]] bool busy(int channel, std::uint32_t now) const noexcept;
    // FUN_00418ff0 -> 0x42a3c0: empties the channel.
    void stop(int channel) noexcept;
    // FUN_00418f20 zero-fills 0x46aa30 for the new channels.
    void reset_priorities() noexcept;

    [[nodiscard]] int rotation() const noexcept { return rotation_; }
    [[nodiscard]] int priority(int channel) const noexcept {
        return priority_[static_cast<std::size_t>(channel)];
    }

private:
    struct Item {
        int index = 0;
        std::uint32_t start = 0;
        std::uint32_t end = 0;
        bool started = false;
    };

    int rotation_ = 1;  // 0x46a700, static initializer 0x407a00
    std::array<int, kChannelCount> priority_{};
    // +0xfc: 0 in the constructor (0x407a6f) while GetTickCount is the
    // system uptime, so the first play of a channel always passes; the
    // port's clock starts at 0, so an unset slot counts as never played.
    std::array<std::optional<std::uint32_t>, kChannelCount> last_start_{};
    std::array<std::vector<Item>, kChannelCount> queue_{};
};

struct EffectCue {
    int index = 0;     // RWAV kEffectIdBase + index
    int priority = 0;  // second argument of 0x4093c0
};

// Effect for a game screen event. `diamond` is table +0x88 == 2. Events
// without a call to 0x4093c0 return nothing, among them 0x36 (cushion).
[[nodiscard]] std::optional<EffectCue> effect_for_event(int event, int argument,
                                                        bool diamond) noexcept;

} // namespace poolup::game::sound

#endif // POOLUP_GAME_GAME_SOUND_H