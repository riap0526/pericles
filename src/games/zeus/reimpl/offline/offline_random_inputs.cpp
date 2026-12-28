// The offline comparison's inputs for the turn of the random numbers (offline_random_inputs.h).
// Zeus.exe 2.1.4.0, SHA-256 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57.
//
// The place in the list is 0 .. 99, as every writer of it in the exe leaves it; the function does not check it, so no
// other is given. The registers are 31 bits in a game (each round puts the new bit in as the 31st); the 32nd is given
// too, now and then: the original shifts them as unsigned numbers. What the function writes holds something else before
// the call. On a snapshot the game's own state is compared first, then the same as here, put back after each.
#include "games/zeus/reimpl/offline/offline_random_inputs.h"

#include "games/zeus/reimpl/offline/offline_people_state.h"

namespace zeus::reimpl::offline {

namespace {

using namespace people;

void Turns(Feed &f)
{
    // Every place, and registers in which few bits, or all of them, are set: each round's two bits one by one.
    for (int i = 0; i < 100; ++i) {
        State s(f);
        Random(s, i, f.Bits() & 0x7fffffffu, f.Bits() & 0x7fffffffu);
        const bool on = f.Compare(Input{});
        s.Back();
        if (!on) {
            return;
        }
    }
    for (int bit = 0; bit < 34; ++bit) {
        const u32 one = bit < 32 ? 1u << bit : bit == 32 ? 0u : 0xffffffffu;
        for (int side = 0; side < 2; ++side) {
            State s(f);
            Random(s, RandomPlace(f), side ? one : ~one, side ? ~one : one);
            const bool on = f.Compare(Input{});
            s.Back();
            if (!on) {
                return;
            }
        }
    }
    for (int i = 0; i < 300 * f.Scale(); ++i) {
        const u32 top = OneIn(f, 8) ? 0xffffffffu : 0x7fffffffu;
        State s(f);
        Random(s, RandomPlace(f), f.Bits() & top, f.Bits() & top);
        const bool on = f.Compare(Input{});
        s.Back();
        if (!on) {
            return;
        }
    }
}

} // namespace

void RandomNextSynthetic(Feed &f) { Turns(f); }

void RandomNextReal(Feed &f)
{
    if (f.Compare(Input{})) {
        Turns(f);
    }
}

} // namespace zeus::reimpl::offline
