// Offline test of games/zeus/god_appear_rule: which god plays the sound of appearing (no game, no DLL).
#include "games/zeus/god_appear_rule.h"

#include <cstdio>
#include <map>
#include <vector>

namespace {

using zeus::god_appear::kAppearAction;
using zeus::god_appear::Turns;
constexpr std::uint8_t kWalk = 0x08, kGone = 0x0b, kFight = 0x51;

int g_failed = 0;

void Check(bool ok, const char *what)
{
    std::printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) {
        ++g_failed;
    }
}

struct God {
    bool used = true;
    std::uint8_t action = kWalk;
    int count = 0; // +0x36
};

// The game's side: the figures' turns in order, action 0x0a returning early nine times, the flag played at the end.
struct City {
    bool fixed = true;
    bool flag = false;
    std::map<int, God> gods;
    std::vector<int> played;
    Turns turns;

    void Appear(int figure)
    {
        gods[figure] = God{true, kAppearAction, 0};
        flag = true;
    }

    // Entering action 0x51 with the target far away, outside the god's turn (god_engage_enter).
    void Teleport(int figure)
    {
        gods[figure].action = kFight;
        if (fixed) {
            turns.Teleports(figure);
        }
        else {
            flag = true;
        }
    }

    void Turn(int figure, God &g, bool moves)
    {
        if (fixed) {
            flag = turns.Before(figure, g.action);
        }
        bool early = false;
        if (g.action == kAppearAction) {
            if (++g.count < 10) {
                early = true;
            }
            else if (g.count == 25) {
                g.action = kWalk;
            }
        }
        if (moves) {
            flag = true; // a god that moves by itself in a fight
        }
        if (!early && flag) {
            played.push_back(figure);
            flag = false;
        }
        if (fixed) {
            turns.After(figure, g.used, g.action, flag);
            flag = false;
        }
    }

    void Tick(int moves = -1)
    {
        for (auto &[figure, g] : gods) {
            if (g.used) {
                Turn(figure, g, figure == moves);
            }
        }
    }

    void Run(int ticks)
    {
        for (int i = 0; i < ticks; ++i) {
            Tick();
        }
    }
};

using List = std::vector<int>;

} // namespace

int main()
{
    for (const int other : {5, 50}) { // before and after the new god in the figures' order
        City was;
        was.fixed = false;
        was.gods[other];
        was.Appear(20);
        was.Run(40);
        Check(was.played == List{other}, "the game alone: another god takes the sound (what is being fixed)");
        City c;
        c.gods[other];
        c.Run(3);
        c.Appear(20);
        c.Run(9);
        Check(c.played.empty(), "nothing during the nine turns that return early");
        c.Run(1);
        Check(c.played == List{20}, "the new god plays at its tenth turn");
        c.Run(60);
        Check(c.played == List{20}, "once only");
    }
    {
        City was, c;
        was.fixed = false;
        was.Appear(20);
        c.Appear(20);
        bool same = true;
        for (int i = 0; i < 40; ++i) {
            was.Tick();
            c.Tick();
            same = same && was.played == c.played;
        }
        Check(same && c.played == List{20}, "a god alone in the city: the same tick as the game");
    }
    {
        City c;
        c.gods[5];
        c.Appear(20);
        c.Appear(30);
        c.Run(40);
        Check(c.played == List({20, 30}), "two that appear at once both play");
    }
    {
        City c;
        c.gods[5].action = kFight;
        c.gods[8];
        c.Run(2);
        c.Tick(5);
        c.Run(2);
        c.Tick(5);
        Check(c.played == List({5, 5}), "a god that moves by itself in a fight plays each time, in that turn");
        c.Appear(20);
        c.Tick(5);
        c.Run(20);
        Check(c.played == List({5, 5, 5, 20}), "and does not take another's sound");
    }
    {
        City c;
        c.gods[5];
        c.Appear(20);
        c.Run(4);
        c.gods.erase(20); // gone before its tenth turn
        c.Run(20);
        Check(c.played.empty(), "a god gone before it could play: nobody plays for it");
        c.gods[20]; // the figure used again by a god that does not appear
        c.Run(20);
        Check(c.played.empty(), "nor the next god with the same figure");
        c.gods[20].action = kGone;
        c.Run(1);
        c.Appear(20);
        c.Run(20);
        Check(c.played == List{20}, "the same figure appearing again plays");
    }
    for (const bool fixed : {false, true}) {
        City c;
        c.fixed = fixed;
        c.gods[5];
        c.gods[8].action = kFight;
        c.Run(3);
        c.Teleport(8);
        c.Run(20);
        Check(c.played == (fixed ? List{8} : List{5}),
              fixed ? "a teleport begun outside the god's turn: its own, once" : "the game: another god's");
    }
    {
        City c;
        c.gods[8].action = kFight;
        c.Run(3);
        c.Teleport(8);
        c.Appear(20);
        c.Run(20);
        Check(c.played == List({8, 20}), "a teleport and another god that appears: both play, each its own");
        c.gods[20].action = kFight;
        c.Teleport(20);
        c.gods.erase(20);
        c.Run(5);
        Check(c.played == List({8, 20}), "a god gone before its turn: nobody plays for it");
        c.Tick(8);
        Check(c.played == List({8, 20, 8}), "a teleport in the own turn afterwards: once");
    }
    std::printf(g_failed ? "%d FAILED\n" : "all passed\n", g_failed);
    return g_failed ? 1 : 0;
}
