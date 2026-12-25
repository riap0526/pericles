// The offline comparison's inputs for the methods of the events (their defaults, the search for the next request, the
// journey's length, the foreign city's attitude, the messages) and for the adventure's monuments (offline_inputs.cpp
// has the table that names them). What each writes lies at fixed places, in its own record, or in a record whose
// number the states here keep inside its table: every input is in the domain.
#pragma once

#include "core/reimpl/offline/offline.h"

namespace zeus::reimpl::offline {

// What a function is given.
enum EventInput {
    kEventDefaults,      // 0x467590: this an event's record of 0x7c bytes (kBufferArgs)
    kEventNextRequest,   // 0x46d480: this the events' list 0x9173f0; 0 or the event before
    kEventTravel,        // 0x46d950: this an event; the cities, the routes
    kEventWarn,          // 0x46ea80: the same, and the date
    kEventAttitude,      // 0x46fba0, 0x46fbc0: this an event; its city's state
    kEventFillMessage,   // 0x474500: this an event; a message of 0x2c bytes (kBufferArgs)
    kEventMessageTitle,  // 0x475bf0: this an event; its kind, its +0x60 and its city's state
    kEventMessageFirst,  // 0x476400: the same with the kinds that function tells apart
    kEventMonuments,     // 0x525ef0: the buildings, the monuments' lengths, the adventure's six monuments
    kEventMonumentSlot,  // 0x5875a0: this 0xffa450; a building
    kEventMonumentKind,  // 0x587660: this a record of three dwords (kBufferArgs)
};

void EventSynthetic(core::reimpl::offline::Feed &f, EventInput which);
void EventReal(core::reimpl::offline::Feed &f, EventInput which);
template <EventInput W> void EventSyntheticOf(core::reimpl::offline::Feed &f)
{
    EventSynthetic(f, W);
}
template <EventInput W> void EventRealOf(core::reimpl::offline::Feed &f)
{
    EventReal(f, W);
}

// What fills the callers' buffers: an event's record or a message with bytes none of which is a value the functions
// store there, and an adventure's monument (kind, level, one dword more).
void EventBytesFill(core::reimpl::offline::Feed &f, DWORD address, DWORD size);
void MonumentRecordFill(core::reimpl::offline::Feed &f, DWORD address, DWORD size);

} // namespace zeus::reimpl::offline
