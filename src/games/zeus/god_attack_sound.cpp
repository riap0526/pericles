#include "games/zeus/god_attack_sound.h"

#include "core/diag/guard.h"
#include "core/log.h"
#include "games/zeus/god_appear_sound.h"
#include "games/zeus/god_attack_rule.h"
#include "games/zeus/limit_tables.h"
#include "games/zeus/site.h"

// Evidence (Zeus.exe 2.1.4.0, SHA256 382bcd28...0a57), read by disassembly:
//   figure_god_action 0x4c5d40: the action function of figure kind 67 (the gods), called only through the figure
//     kinds' table (0x63a114); __cdecl, no arguments, plain ret; the figure is the current one, 0xef57ec. At its end
//     it moves the frame on (anim_advance 0x5af8c0, 0x4c8432 / 0x4c8508).
//   god_attack_action 0x4eb5f0 (action 0x52; __thiscall, this = the gods' object 0xef5dd4, the figure, ret 4): with
//     the counter +0x92 at 0 it sets action 0x52 again (0x4eb725), and god_attack_enter 0x4eb4a0 sets the counter to
//     1 only while the target is alive and within 5 tiles (0x4eb4c0..0x4eb5c0); frame 0 -> figure_attack_sound
//     0x4d9d20 (figure_sound_attack(figure, 1), then faces the target); frame == launch frame -> the missile, frame
//     + 1; frame at the end -> counter and frame 0 (0x4eb6f9, 0x4eb6ff).
//   Action 0x11 (in figure_god_action, 0x4c675f..0x4c68e8): entered at 0x4c66d8 with the counter 5 (0x4c6734);
//     frame 0 -> the sound, frame + 1; launch frame -> the missile, frame + 1; at the end frame 0, counter - 1.
//   god_set_action 0x4abaf0 clears the frame only for action 0xb (0x4abb42): entering 0x52 or 0x11 keeps the frame.
//   The launch frame: dword table 0x63a8c4 by the god object's +0x14 (the objects at 0xef5dd8, 0x34 bytes each, by
//     the god's number +0xb), as 0x4eb652..0x4eb66d reads it.
//   figure_sound_attack 0x4db3d0: __cdecl (figure, second), ret, the caller pops (0x4d9d31 add esp, 8); its first call
//     is rand 0x5cc7a2 (0x4db3d3), used only to pick sound 1/2 or 3/4; then the figure kind's sound (kind 67: the
//     god's, 0x4db637 -> 0x4dc180 -> figure_sound_play 0x5a6fe0, which plays only for a figure on the screen with the
//     sounds on; sound_play 0x5c80b0 refuses the same sound while it plays).
//   rand 0x5cc7a2: the C runtime's (state 0x662e30); figure actions 0x4dbfd0 and 0x530180 draw from it too.
// Figure record (0x184 bytes from 0xdbd788): +0x1 frame, +0xa kind, +0xb god number, +0xe state (0 = free), +0x38
// action, +0x92 the attack's counter.
namespace zeus::god_attack_sound {
namespace {

using zeus::Function;
using zeus::Install;
using zeus::Matches;
using zeus::Original;
using zeus::Site;
using zeus::Var;
namespace rule = zeus::god_attack;

const Site kGodAction{"figure_god_action", 0x4c5d40, {0x83, 0xec, 0x18, 0xa1, 0xec, 0x57, 0xef, 0x00}};
const Site kSoundAttack{"figure_sound_attack", 0x4db3d0, {0x53, 0x56, 0x57, 0xe8, 0xca, 0x13, 0x0f, 0x00}};
const Site kRand{"rand", 0x5cc7a2, {0xa1, 0x30, 0x2e, 0x66, 0x00, 0x69, 0xc0, 0xfd}};

const Var<int> kCurrentFigure{0xef57ec};
const Var<unsigned long> kRandState{0x662e30};
constexpr unsigned char kGodKind = 67;
constexpr int kGods = 14;
constexpr DWORD kGodObjects = 0xef5dd8, kGodObjectSize = 0x34, kGodAnimIndex = 0x14;
constexpr DWORD kLaunchFrames = 0x63a8c4;
constexpr DWORD kFrame = 0x1, kKind = 0xa, kGodNumber = 0xb, kState = 0xe, kAction = 0x38, kCounter = 0x92;

using GodAction_fn = int(__cdecl *)();
using SoundAttack_fn = void(__cdecl *)(int, int);
GodAction_fn o_GodAction = nullptr;

core::diag::Feature g_feature{"gods' attack sound with each missile (games/zeus/god_attack_sound)"};

struct Counts {
    long shots = 0, ours = 0, game = 0, noMissile = 0;
} g_counts;

struct Call {
    int figure = 0;
    bool read = false;
    rule::GodState before;
    core::diag::Restore undo;
};

const unsigned char *Record(int figure)
{
    return At<const unsigned char>(kFigureTable) + static_cast<DWORD>(figure) * kFigureTable.size;
}

rule::GodState Read(int figure)
{
    const unsigned char *r = Record(figure);
    rule::GodState s;
    s.god = r[kKind] == kGodKind && r[kState] != 0;
    s.action = r[kAction];
    s.counter = r[kCounter];
    s.frame = r[kFrame];
    return s;
}

int LaunchFrame(int figure)
{
    const int god = Record(figure)[kGodNumber];
    if (god >= kGods) {
        return -1;
    }
    const int index = *At<const int>(kGodObjects + god * kGodObjectSize + kGodAnimIndex);
    return *At<const int>(kLaunchFrames + index * 4);
}

bool PowerOfTwo(long n)
{
    return n > 0 && (n & (n - 1)) == 0;
}

void Before(void *p)
{
    Call &c = *static_cast<Call *>(p);
    const int figure = *kCurrentFigure;
    if (figure <= 0 || static_cast<DWORD>(figure) >= kFigureTable.Count()) {
        return;
    }
    c.figure = figure;
    c.before = Read(figure);
    c.read = true;
}

void After(void *p)
{
    Call &c = *static_cast<Call *>(p);
    const rule::GodState after = Read(c.figure);
    const rule::Shot shot = rule::Decide(c.before, after, after.god ? LaunchFrame(c.figure) : -1);
    if (shot == rule::Shot::None) {
        return;
    }
    ++g_counts.shots;
    if (shot == rule::Shot::Ours) {
        // The game's own function picks 3 or 4 and plays it; the rand it draws is put back, so the simulation draws
        // the same numbers as without the sound (also when the call is abandoned: Guarded undoes the list).
        c.undo.Save(kRandState.ptr());
        Function<SoundAttack_fn>(kSoundAttack)(c.figure, 1);
        c.undo.Undo();
        ++g_counts.ours;
    }
    else if (shot == rule::Shot::Game) {
        ++g_counts.game;
    }
    else {
        ++g_counts.noMissile;
    }
    if (PowerOfTwo(g_counts.shots)) {
        core_log("zeus: gods' attack sound: %ld shots so far: %ld played by us, %ld by the game, %ld without a missile",
                 g_counts.shots, g_counts.ours, g_counts.game, g_counts.noMissile);
    }
}

int __cdecl GodAction_detour()
{
    Call c;
    if (core::diag::Enabled(g_feature)) {
        core::diag::Guarded(g_feature, &Before, &c);
    }
    zeus::god_appear_sound::BeforeTurn(); // whose sound of appearing the game plays in this call
    const int result = Original(o_GodAction, kGodAction)();
    zeus::god_appear_sound::AfterTurn();
    if (c.read && core::diag::Enabled(g_feature)) {
        core::diag::Guarded(g_feature, &After, &c, &c.undo);
    }
    return result;
}

} // namespace

void Attach()
{
    const Site *sites[] = {&kGodAction, &kSoundAttack, &kRand};
    for (const Site *s : sites) {
        if (!Matches(*s)) {
            core_log("zeus: gods' attack sound: %s does not match: no attack sound with the missiles", s->name);
            core::diag::Disable(g_feature, "a site does not match");
            return;
        }
    }
    if (!Install(kGodAction, &GodAction_detour, o_GodAction)) {
        core_log("zeus: gods' attack sound: figure_god_action could not be hooked: no attack sound with the missiles");
        core::diag::Disable(g_feature, "figure_god_action could not be hooked");
        return;
    }
    core_log("zeus: gods' attack sound: one with each missile of actions 0x52 and 0x11 (figure_god_action hooked)");
    zeus::god_appear_sound::Attach();
}

} // namespace zeus::god_attack_sound
