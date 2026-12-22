// The inputs of the offline comparison for Zeus.exe 2.1.4.0 (core/reimpl/offline): for each registration, the states
// and arguments that reach every branch mark of ours, and which of them lie in the domain its declared memory was
// worked out for.
#pragma once

#include "core/reimpl/offline/offline.h"

namespace zeus::reimpl::offline {

extern const core::reimpl::offline::Inputs kInputs[];
extern const int kInputCount;
// The stack arguments of the callees that are still the original (their Site has no convention), so that the
// arguments each side calls them with are compared too.
extern const core::reimpl::offline::CalleeArgs kCalleeArgs[];
extern const int kCalleeArgCount;
// The dwords in which an Effect callee leaves the address of a local variable of its own, which counts as the same
// local in both sides although the number differs (core/reimpl/offline, StackAddress).
extern const core::reimpl::offline::StackAddress kStackAddresses[];
extern const int kStackAddressCount;
// Where a __thiscall registration's this may point (core/reimpl/offline, ThisObjects), and the arguments that point to
// a caller's buffer (BufferArg). Null and 0 when there are none.
extern const core::reimpl::offline::ThisObjects *const kObjects;
extern const int kObjectCount;
extern const core::reimpl::offline::BufferArg *const kBufferArgs;
extern const int kBufferArgCount;
// For a function whose writes go where numbers held in memory say: whether the state is one it is called in, for the
// game's end values (core/reimpl/offline, EndsDomain). Null and 0 while there are none.
extern const core::reimpl::offline::EndsDomain *const kEndsDomain;
extern const int kEndsDomainCount;
extern const core::reimpl::offline::UnreachedMark kUnreachedMarks[];
extern const int kUnreachedMarkCount;
// Arguments the game only ever gives together, and the rows of values they come in, from the call sites
// (core/reimpl/offline, PairedArgs). Null and 0 while there are none.
extern const core::reimpl::offline::PairedArgs *const kPairedArgs;
extern const int kPairedArgCount;
// Arguments the game only ever gives as 0 or an entry of a table of its data (core/reimpl/offline, ArgEntries). Null
// and 0 while there are none.
extern const core::reimpl::offline::ArgEntries *const kArgEntries;
extern const int kArgEntryCount;
// Arguments the game only ever gives as a value from lo to hi, with each call site and how it was read
// (core/reimpl/offline, ArgRange). Null and 0 while there are none.
extern const core::reimpl::offline::ArgRange *const kArgRanges;
extern const int kArgRangeCount;

} // namespace zeus::reimpl::offline
