// Offline test of games/zeus/god_attack_rule: when a god's missile gets its attack sound (no game, no DLL).
#include "games/zeus/god_attack_rule.h"

#include <cstdio>

namespace {

using zeus::god_attack::Decide;
using zeus::god_attack::GodState;
using zeus::god_attack::Shot;
constexpr std::uint8_t kAttack = zeus::god_attack::kAttackAction, kVolley = zeus::god_attack::kVolleyAction;
constexpr std::uint8_t kEngage = 0x51, kApproach = 0x53, kAfterVolleys = 0x13;
constexpr int kLaunch = 12;

int g_failed = 0;

void Check(bool ok, const char *what)
{
    std::printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) {
        ++g_failed;
    }
}

GodState God(std::uint8_t action, std::uint8_t counter, std::uint8_t frame)
{
    GodState s;
    s.god = true;
    s.action = action;
    s.counter = counter;
    s.frame = frame;
    return s;
}

// One attack of action 0x52 as the game runs it: the frame moves on at the end of every `every`-th call (1: the
// gods' animation one step per tick); launch frame kLaunch, last frame `last`. Returns the sounds (the game's at frame 0 with the counter
// set, and ours by the rule) and the missiles over `rounds` rounds; the target goes after the last round.
struct Tally {
    int game = 0, ours = 0, missiles = 0;
};

Tally RunAttack(int startFrame, int rounds, int last, int count, int every)
{
    Tally t;
    GodState g = God(kEngage, 0, static_cast<std::uint8_t>(startFrame));
    int done = 0;
    for (int tick = 0; tick < 2000 && g.action != kApproach; ++tick) {
        const GodState before = g;
        bool gameSound = false;
        if (g.action == kEngage) { // reaches the target: god_attack_enter
            g.action = kAttack;
            g.counter = 1;
        }
        else if (g.counter == 0) { // set 0x52 again: the target is checked
            if (done >= rounds) {
                g.action = kApproach; // gone: no next shot
            }
            else {
                g.counter = 1;
            }
        }
        else if (g.frame == 0) {
            gameSound = true;
        }
        else if (g.frame == kLaunch) {
            ++t.missiles;
            ++g.frame;
        }
        else if (g.frame >= last) {
            g.counter = 0;
            g.frame = 0;
            ++done;
        }
        if (tick % every == 0) { // anim_advance at the end of figure_god_action (every n-th call)
            g.frame = static_cast<std::uint8_t>(g.frame + 1 >= count ? 0 : g.frame + 1);
        }
        t.game += gameSound;
        t.ours += Decide(before, g, kLaunch) == Shot::Ours;
    }
    return t;
}

} // namespace

int main()
{
    // Action 0x52.
    Check(Decide(God(kEngage, 0, 7), God(kAttack, 1, 4), kLaunch) == Shot::Ours,
          "0x52 entered from 0x51, frame 4 after the call: ours (the first missile)");
    Check(Decide(God(kEngage, 0, 7), God(kAttack, 1, 0), kLaunch) == Shot::Game,
          "0x52 entered with frame 0 after the call: the game plays it at the next call");
    Check(Decide(God(kEngage, 0, 7), God(kAttack, 1, 15), kLaunch) == Shot::NoMissile,
          "0x52 entered past the launch frame: no missile in this round, nothing");
    Check(Decide(God(kEngage, 0, 7), God(kAttack, 1, kLaunch), kLaunch) == Shot::Ours,
          "0x52 entered at the launch frame: the missile follows at the next call: ours");
    Check(Decide(God(kAttack, 1, 18), God(kAttack, 0, 1), kLaunch) == Shot::None,
          "0x52 round ends (counter 1 -> 0): nothing yet");
    Check(Decide(God(kAttack, 0, 1), God(kAttack, 1, 2), kLaunch) == Shot::Ours,
          "0x52 entered again with the target there (counter 0 -> 1): ours");
    Check(Decide(God(kAttack, 0, 1), God(kEngage, 0, 2), kLaunch) == Shot::None,
          "0x52 target gone (back to 0x51): nothing after the last missile");
    Check(Decide(God(kAttack, 0, 1), God(kApproach, 0, 2), kLaunch) == Shot::None,
          "0x52 target too far (0x53): nothing");
    Check(Decide(God(kAttack, 1, 5), God(kAttack, 1, 6), kLaunch) == Shot::None, "0x52 in a round: nothing");
    Check(Decide(God(kAttack, 1, 0), God(kAttack, 1, 1), kLaunch) == Shot::None,
          "0x52 the game's own frame-0 call: nothing of ours");
    Check(Decide(God(kApproach, 0, 3), God(kAttack, 1, 4), kLaunch) == Shot::Ours, "0x52 entered from 0x53: ours");
    Check(Decide(God(kEngage, 0, 7), God(kAttack, 1, 4), -1) == Shot::Ours,
          "launch frame unknown: a confirmed shot past frame 0 is played");

    // Action 0x11.
    Check(Decide(God(0x10, 0, 3), God(kVolley, 5, 4), kLaunch) == Shot::Ours, "0x11 entered: ours");
    Check(Decide(God(0x10, 0, 3), God(kVolley, 5, 0), kLaunch) == Shot::Game, "0x11 entered with frame 0: the game's");
    Check(Decide(God(kVolley, 4, 18), God(kVolley, 3, 1), kLaunch) == Shot::Ours,
          "0x11 round ends with rounds left (4 -> 3): ours");
    Check(Decide(God(kVolley, 1, 18), God(kVolley, 0, 1), kLaunch) == Shot::None, "0x11 last round ends (1 -> 0): nothing");
    Check(Decide(God(kVolley, 0, 1), God(kAfterVolleys, 0, 0), kLaunch) == Shot::None, "0x11 done (0x13): nothing");
    Check(Decide(God(kVolley, 3, 5), God(kVolley, 3, 6), kLaunch) == Shot::None, "0x11 in a round: nothing");

    // Not a god, or gone.
    GodState other = God(kAttack, 1, 4);
    other.god = false;
    Check(Decide(God(kEngage, 0, 7), other, kLaunch) == Shot::None, "not a god (or freed in the call): nothing");
    GodState wasOther = God(kAttack, 1, 4);
    wasOther.god = false;
    Check(Decide(wasOther, God(kAttack, 1, 4), kLaunch) == Shot::Ours,
          "a god made in this call straight into 0x52: ours");
    Check(Decide(God(kAttack, 1, 4), God(0x0b, 1, 0), kLaunch) == Shot::None, "another action: nothing");

    // Whole attacks: one sound per missile, from the game or from us, whatever the frame at the start.
    bool everyStart = true;
    for (int start = 0; start < 24; ++start) {
        const Tally t = RunAttack(start, 5, 20, 22, 1);
        if (t.missiles == 0 || t.game + t.ours != t.missiles) {
            std::printf("     start %d: %d missiles, %d by the game, %d ours\n", start, t.missiles, t.game, t.ours);
            everyStart = false;
        }
    }
    Check(everyStart, "0x52 one step per tick: one sound per missile from every starting frame");
    const Tally slow = RunAttack(3, 5, 20, 22, 3);
    Check(slow.game + slow.ours == slow.missiles && slow.missiles == 5,
          "0x52 frame moving on every third call (the picture's speed): still one sound per missile");

    std::printf(g_failed ? "%d FAILED\n" : "all passed\n", g_failed);
    return g_failed ? 1 : 0;
}
