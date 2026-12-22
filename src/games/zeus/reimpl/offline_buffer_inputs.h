// The offline comparison's inputs for the functions that write into a record or variables their callers hand in, and
// for the bounded writers compared with them (games/zeus/reimpl/record_inits and the others offline_inputs.cpp names
// with them).
#pragma once

#include "core/reimpl/offline/offline.h"

namespace zeus::reimpl::offline {

// Which state a function is given.
enum BufferInput {
    kBufferQueuedRecord, // the year and the month; this a record of 16 bytes (kBufferArgs)
    kBufferTrailDecay,   // the counter, the map's height, its rows' runs and the trail marks they cover; no arguments
    kBufferEventClear,   // this an event record of 0x7c bytes (kBufferArgs); no state read
    kBufferCityRelation, // this one of the 22 cities (objects): its kind byte and the dword at +0xd4
    kBufferNodePool,     // this one of the two pools (objects): the used count and the nodes' flags; four arguments
    kBufferTextUpper,    // the text at 0xf2a3f0: up to 3 characters of any value, then a 0; one argument
};

void BufferSynthetic(core::reimpl::offline::Feed &f, BufferInput which);
void BufferReal(core::reimpl::offline::Feed &f, BufferInput which);
template <BufferInput W> void BufferSyntheticOf(core::reimpl::offline::Feed &f)
{
    BufferSynthetic(f, W);
}
template <BufferInput W> void BufferRealOf(core::reimpl::offline::Feed &f)
{
    BufferReal(f, W);
}

// What fills a caller's buffer before each input: every byte any value (0 now and then), so that a byte the function
// should write and does not, or should leave and does not, shows.
void BufferBytesFill(core::reimpl::offline::Feed &f, DWORD address, DWORD size);

} // namespace zeus::reimpl::offline
