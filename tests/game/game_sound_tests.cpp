// Game screen sound selection tests: FUN_00408530 and FUN_004099d0.

#include <poolup/game/game_sound.h>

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

bool is(int event, int argument, bool diamond, int index, int priority) {
    const auto cue = poolup::game::sound::effect_for_event(event, argument, diamond);
    return cue && cue->index == index && cue->priority == priority;
}

using poolup::game::sound::ChannelPlay;
using poolup::game::sound::EffectChannels;

bool played(const std::optional<ChannelPlay>& p, int channel, int index,
            ChannelPlay::Action action) {
    return p && p->channel == channel && p->index == index && p->action == action;
}

// FUN_004093c0 with FUN_00418e60 and the mixer queue (0x42a2d0, 0x42a330,
// 0x429780, 0x429800, 0x429880).
void channel_tests() {
    using A = ChannelPlay::Action;
    {
        EffectChannels ch;
        // 0x46a700 starts at 1 (0x407a00) and is incremented before use.
        check(played(ch.play(1, 4, 1000, 100), 2, 1, A::Start),
              "first effect goes to channel 2 (rotation 1 -> 2)");
        check(ch.priority(2) == 4, "channel priority stored (0x418ea0)");
        check(played(ch.play(3, 2, 1000, 100), 3, 3, A::Start),
              "second effect goes to channel 3");
        check(played(ch.play(3, 2, 1000, 100), 1, 3, A::Start),
              "rotation wraps from 3 to 1 (0x40942e)");
        // All three channels started at 1000: within 200 ms every attempt
        // fails, and the rotation still advances three times.
        check(!ch.play(5, 3, 1200, 100), "within 200 ms of each start the effect is dropped (0x409469)");
        check(ch.rotation() == 1, "three failed attempts advance the rotation three times");
        // 201 ms later the gap passed (strict > 0xc8).
        check(played(ch.play(5, 3, 1201, 100), 2, 5, A::Start),
              "after more than 200 ms the channel is free again");
    }
    {
        EffectChannels ch;
        (void)ch.play(0xf, 5, 1000, 2000);  // channel 2, priority 5, busy until 3000
        (void)ch.play(1, 4, 1000, 100);     // channel 3
        (void)ch.play(1, 4, 1000, 100);     // channel 1
        // Next attempt starts at channel 2: priority 5 > 3 and busy -> skip;
        // channels 3 and 1 hold priority 4 > 3 but are idle -> usable.
        check(played(ch.play(5, 3, 1500, 100), 3, 5, A::Start),
              "busy channel with a higher priority is skipped (0x40944c)");
        check(ch.busy(2, 2999) && !ch.busy(2, 3000), "busy until the effect ends");
    }
    {
        EffectChannels ch;
        (void)ch.play(3, 2, 1000, 1000);  // channel 2, priority 2, until 2000
        (void)ch.play(3, 2, 1000, 10);    // channel 3
        (void)ch.play(3, 2, 1000, 10);    // channel 1
        // Higher priority on a busy channel cuts it (0x418e9c -> 0x42a2d0).
        check(played(ch.play(0xd, 4, 1300, 500), 2, 0xd, A::Cut),
              "higher priority cuts the busy channel");
        check(ch.busy(2, 1799) && !ch.busy(2, 1800), "the cut effect owns the channel");
    }
    {
        EffectChannels ch;
        (void)ch.play(3, 2, 1000, 1000);  // channel 2 until 2000
        (void)ch.play(3, 2, 1000, 10);    // channel 3
        (void)ch.play(3, 2, 1000, 10);    // channel 1
        // Same priority on a busy channel queues behind it (0x42a330 -> 0x429800).
        check(played(ch.play(5, 2, 1300, 400), 2, 5, A::Queued),
              "equal priority on a busy channel is queued");
        check(ch.due(1999).empty(), "queued effect waits for the current one");
        const auto due = ch.due(2000);
        check(due.size() == 1 && due[0].channel == 2 && due[0].index == 5 &&
                  due[0].action == A::Start,
              "queued effect starts when the channel frees");
        check(ch.busy(2, 2399) && !ch.busy(2, 2400), "queued effect runs its length");
    }
    {
        EffectChannels ch;
        (void)ch.play(3, 2, 1000, 1000);  // channel 2
        (void)ch.play(3, 2, 1000, 10);
        (void)ch.play(3, 2, 1000, 10);
        (void)ch.play(5, 2, 1300, 400);   // queued on 2
        (void)ch.play(3, 2, 1300, 10);    // channel 3 (idle)
        (void)ch.play(3, 2, 1300, 10);    // channel 1
        check(played(ch.play(0xf, 5, 1600, 100), 2, 0xf, A::Cut),
              "cut on a channel with a queue");
        check(ch.due(5000).empty(), "a cut clears the channel queue (0x429780)");
    }
    {
        EffectChannels ch;
        (void)ch.play(1, 4, 1000, 50);
        ch.stop(2);
        check(!ch.busy(2, 1001), "stop frees the channel (0x418ff0)");
        ch.reset_priorities();
        check(ch.priority(2) == 0, "0x418f20 clears the priorities");
        check(ch.rotation() == 2, "the rotation is global and is not reset");
    }
}

// Game screen music: +0xf4 track on channel 0.
void music_tests() {
    namespace s = poolup::game::sound;
    check(s::kChannelCount == 4, "game screen opens 4 channels (0x407ed8)");
    check(s::kMusicTrack == 18 && s::rwav_id(s::kMusicTrack) == 6000,
          "game music is index 18, RWAV 6000 mainloop (0x408099, 0x4082f2)");
    check(s::rwav_id(0) == 6002 && s::rwav_id(17) == 6019 && s::rwav_id(19) == 6001,
          "sound object ids of the game screen constructor (0x407f08..0x4082e2)");
    check(s::kBonusTrack == 12, "bonus music is index 12, bonusloo (0x408a91)");
    check(s::kBonusMusicDelayMs == 3010, "bonus music timer is 0xbc2 ms (0x4089e8)");
    check(s::kBonusMusicEvent == 0x4f, "the timer posts event 0x4f (0x4089bd)");
}

} // namespace

int main() {
    using poolup::game::sound::effect_for_event;
    check(is(0x2f, 0, false, 1, 4), "shot plays keu_hard (index 1, priority 4)");
    check(is(0x35, 0x102, false, 3, 2), "ball contact plays balmidde (3, 2)");
    check(!effect_for_event(0x36, 0, false), "cushion contact plays nothing");
    check(is(0x38, 3, false, 5, 3), "own ball pocketed plays pot (5)");
    check(is(0x38, 0, false, 0x10, 3), "cue ball pocketed plays potfoul (16)");
    check(is(0x38, -4, false, 7, 3), "bonus pocket plays potjoker (7)");
    check(is(0x39, 9, false, 0x10, 3), "opponent ball (0x39) plays potfoul");
    check(is(0x39, -9, false, 7, 3), "opponent ball in a bonus pocket plays potjoker");
    check(is(0x38, 4, true, 6, 3), "diamond ball pocketed plays potlette (6)");
    check(is(0x38, 0, true, 0x10, 3), "diamond cue ball plays potfoul");
    check(is(0x3f, 0, false, 0x11, 3), "foul message plays foul (17)");
    check(is(0x3e, 0, false, 0xf, 5), "8-ball in the wrong pocket plays gameover (15)");
    check(is(0x41, 0, false, 0xd, 4), "end of game plays bonusove (13)");
    check(is(0x3b, 0, false, 0xb, 4), "special ball plays jokerpla (11)");
    check(is(0x47, 0, false, 0xa, 5) && is(0x48, 0, false, 8, 5) &&
              is(0x49, 0, false, 9, 5),
          "special ball effects play jokeront, jokerexp and jokervee");
    check(!effect_for_event(0x31, 0, false), "panel refresh plays nothing");

    channel_tests();
    music_tests();

    if (failures != 0) {
        std::cout << failures << " failure(s)\n";
        return 1;
    }
    std::cout << "All game sound tests passed\n";
    return 0;
}