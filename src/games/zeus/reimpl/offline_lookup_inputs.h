// The offline comparison's inputs for the table lookups and the target object's constructor
// (games/zeus/reimpl/table_lookups and the constructor in record_inits): functions whose only writes go into variables
// or a record their callers hand in. The caller buffers' fill is BufferBytesFill (offline_buffer_inputs.h).
#pragma once

#include "core/reimpl/offline/offline.h"

namespace zeus::reimpl::offline {

// Which state a function is given.
enum LookupInput {
    kLookupTradeFlags, // no state read; two percentages, a mode, two byte variables and a dword variable (buffers)
    kLookupSlotCopy,   // this one of the 8 heroes (objects): its dword at +8, and the 24-byte record that follows from it
    kLookupSlotTile,   // a building's type word and cell, the tile record of that type, a cell of the cell table, the view origin
    kLookupGotoTarget, // the global dword at 0x665e44 and a building's two words and byte; this a record of 0x18 bytes
};

void LookupSynthetic(core::reimpl::offline::Feed &f, LookupInput which);
void LookupReal(core::reimpl::offline::Feed &f, LookupInput which);
template <LookupInput W> void LookupSyntheticOf(core::reimpl::offline::Feed &f)
{
    LookupSynthetic(f, W);
}
template <LookupInput W> void LookupRealOf(core::reimpl::offline::Feed &f)
{
    LookupReal(f, W);
}

} // namespace zeus::reimpl::offline
