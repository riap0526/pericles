// Replaced functions of Zeus.exe 2.1.4.0 (core/reimpl): the game layer's part. Without the environment variables
// core/reimpl reads, nothing here installs anything.
//
// Named memory a registration's writes must include when the function (or anything it calls) draws from it: drawing
// the same call twice (ours, then the original) would otherwise move it twice.
//   kRandomStateWrites  the game's own random numbers: the pool's index, the pool (100 x 4 bytes) and the six values
//                       taken from it, 0xf13624 .. 0xf137e7 (random_generate_next 0x4488c0 reads and writes them)
//   kCrtRandWrites      the C runtime's rand state 0x662e30 (rand 0x5cc7a2)
#pragma once

#include "core/reimpl/reimpl.h"

namespace zeus::replaced {

inline constexpr core::reimpl::Region kRandomStateWrites{0xf13624, 0xf137e8 - 0xf13624};
inline constexpr core::reimpl::Region kCrtRandWrites{0x662e30, 4};

// From the game layer's attach, last: the registrations of this build (games/zeus/reimpl) to core/reimpl.
void Attach();

} // namespace zeus::replaced
