// Evidence (Zeus.exe 2.1.4.0, SHA256 382bcd28...0a57):
// - anim_timers_update 0x413330 (__cdecl, no arguments, plain ret), called by game_frame (0x51359f) right after it
//   wrote frame_time 0xf9c0f4: clears the 51 flags at 0x6668ec, then for each timer sets flag i and its last time
//   0x666820 + 4 i when frame_time >= last + 20 i, compared signed (0x413356 cmp, jl).
// - The text cursor 0x59fd60: draws nothing until 200 ms after its last time 0x10dffc8 (signed, 0x59fd7f); only this
//   function uses it, so it starts at 0.
// - screen_handle_input 0x514c8f..0x514cac: a held arrow button repeats when timeGetTime is 30 ms or more after the
//   last time 0xf9f99c (signed); only these instructions use it.
#include "games/zeus/uptime.h"

#include "core/diag/guard.h"
#include "core/log.h"
#include "core/sim/frame_timers.h"
#include "games/zeus/site.h"

namespace zeus::uptime {
namespace {

namespace ft = core::sim::frame_timers;

const Site kTimers{"anim_timers_update", 0x413330, {0x56, 0x57, 0xb9, 0x0c, 0x00, 0x00, 0x00, 0x33}};
// Checked only, so that the places below are the ones the game uses.
const Site kFlagsUse{"anim_timers_update's flags", 0x413339, {0xbf, 0xec, 0x68, 0x66, 0x00, 0x8b, 0x35, 0xf4}};
const Site kCursorUse{"text cursor", 0x59fd60, {0x8b, 0x0d, 0xf4, 0xc0, 0xf9, 0x00, 0x8b, 0x15}};
const Site kRepeatUse{"held arrow repeat", 0x514c8f, {0x8b, 0x2d, 0x9c, 0xf9, 0xf9, 0x00, 0x8b, 0xd0}};
using Timers_fn = void(__cdecl *)();
Timers_fn o_Timers = nullptr;

const Var<std::uint32_t> kFrameTime{0xf9c0f4};
constexpr DWORD kLast = 0x666820, kDue = 0x6668ec;
constexpr int kCount = 51;
constexpr std::uint32_t kStepMs = 20;
const Var<std::uint32_t> kCursorLast{0x10dffc8};
const Var<std::uint32_t> kRepeatLast{0xf9f99c};
constexpr std::uint32_t kBehindMs = 1000; // longer than both waits

core::diag::Feature g_feature{"animations after a long uptime (games/zeus/uptime)"};

void FixBody(void *)
{
    const std::uint32_t now = *kFrameTime;
    ft::FireMissed(now, At<volatile std::uint32_t>(kLast), At<volatile unsigned char>(kDue), kCount, kStepMs);
    ft::Unstick(now, *kCursorLast, kBehindMs);
    ft::Unstick(now, *kRepeatLast, kBehindMs);
}

} // namespace

void __cdecl TimersDetour()
{
    Original(o_Timers, kTimers)();
    if (*kFrameTime >= ft::kHigh && core::diag::Enabled(g_feature)) {
        core::diag::Guarded(g_feature, &FixBody, nullptr); // a fault: off (logged), the game's own way from here
    }
}

void Attach()
{
    const Site *sites[] = {&kTimers, &kFlagsUse, &kCursorUse, &kRepeatUse};
    for (const Site *s : sites) {
        if (!Matches(*s)) {
            core_log("zeus: %s at 0x%lx does not match: animations may stop on a computer that is on for more than 24 "
                     "days", s->name, static_cast<unsigned long>(s->address));
            return;
        }
    }
    Install(kTimers, &TimersDetour, o_Timers);
}

} // namespace zeus::uptime
