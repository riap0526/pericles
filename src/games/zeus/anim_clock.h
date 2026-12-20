// The figures' animation timing inside a simulation tick.
//
// The game keeps 51 animation timers and, once per frame and by the real time (anim_timers_update 0x413330), lights
// flag i in anim_due 0x6668ec when i * 20 ms have passed since the timer last fired; the flags are cleared again on
// the next frame. Many figures' actions, which run in the simulation tick, advance their animation only when the
// flag of their picture's animation speed is lit (anim_advance 0x5af8c0). On a fast computer a frame takes a
// millisecond or two and a tick runs only every 20 ms or more, so the frame that lights a flag rarely has a tick:
// those animations hardly move (gods appearing slowly, urchin collectors at an irregular pace).
//
// The fix (keep each picture's own speed): for the length of each tick the flags are replaced by
// flags of the same rule on a clock of the game's time, which moves on by one tick's length per tick; after the tick
// the frame's own flags are put back for the drawing. This is what the game does on a computer that draws exactly
// one frame per tick.
//
// No Windows or game dependency: tested offline (test_anim_clock.cpp).
#pragma once

#include <cstdint>

namespace zeus::anim {

constexpr int kTimers = 51;         // anim_timer 0x666820 (51 dwords), anim_due 0x6668ec (51 bytes)
constexpr std::uint32_t kStepMs = 20; // timer i fires every i * 20 ms (anim_timers_update)

struct Clock {
    std::uint32_t now = 0;           // the game's time in ms, moved on by Advance
    std::uint32_t last[kTimers] = {}; // when each timer last fired (as anim_timer)
};

// Moves the clock on by stepMs and fills due[i] with 1 for the timers that fire now (the game's rule: now >=
// last[i] + i * 20, then last[i] = now), 0 for the others. Timer 0 fires every time, as in the game.
void Advance(Clock &c, std::uint32_t stepMs, unsigned char due[kTimers]);

// The gods' animations (figure kind 67, figure_god_action 0x4c5d40) move one step every tick instead, as in the other
// games of the series: the god's every attack waits for its attack animation to finish, so the picture's own speed
// made the gods fight several times slower than every other figure. The god's action calls anim_advance at two places
// with the ratio `and ebx, 0x64` (bl ? 100 : 0); with 0 there the frame moves on at every call, the way the game
// already takes for a few of the god's actions. The two immediates become 0.
constexpr int kGodSiteBytes = 8;
constexpr int kGodRatioAt = 2; // the immediate in the site's `83 e3 64`

enum class GodSite {
    Original, // the known bytes
    PerTick,  // the known bytes with the immediate already 0 (an exe patched that way before)
    Other,    // anything else
};

// What one site holds (found) against the known bytes (expect, after any moved table field).
GodSite ClassifyGodSite(const unsigned char found[kGodSiteBytes], const unsigned char expect[kGodSiteBytes]);

enum class GodPlan {
    Write,          // both are the known bytes: write the two immediates
    AlreadyPerTick, // both are already 0: nothing to write
    Leave,          // anything else: write nothing, the gods keep the picture's speed
};

GodPlan PlanGodSites(GodSite first, GodSite second);

} // namespace zeus::anim
