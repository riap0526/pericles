// The offline comparison's inputs for games/zeus/reimpl/event_queries and adventure_queries (offline_inputs.cpp has the
// table that names them). None of these functions writes anything itself, so every input is in the domain.
#pragma once

#include "core/reimpl/offline/offline.h"

namespace zeus::reimpl::offline {

// What a function is given: this (or none) and its arguments.
enum QueryInput {
    kQueryEvent,        // this an event
    kQueryEventNumber,  // and an event's number
    kQueryEventFlag,    // and a flag
    kQueryEventGood,    // and a good
    kQueryNumber,       // an event's number, this not read
    kQueryListNumber,   // this the list of events, a number
    kQueryListMessage,  // this the list of events, a message's address (a caller's buffer)
    kQueryCompany,      // a company
    kQueryCity,         // this a city
    kQueryCityGood,     // and a good, or a value its lists hold
    kQueryMapValue,     // an object of the world map and a good or value
    kQueryMapObject,    // this an object of the world map
    kQueryGoal,         // this a goal
    kQueryRoute,        // this a route
    kQueryAdventure,    // this the adventure's settings, a place, god, monster or hero
    kQueryPlain,        // a god, monster or place, this not read
    kQueryHero,         // this a hero
    kQueryMonster,      // this a monster
    kQueryMenu,         // a category of the building menu
    kQueryFlag,         // a flag, this not read
    kQueryTile,         // a tile and a building, this not read
    kQueryType,         // a building type, this not read
    kQueryBuilding,     // a building, this not read
    kQueryBuildingFlag, // and a flag
    kQueryFigureFirst,  // a figure and a building's number, this not read
    kQueryGod,          // this a god
    kQueryEstimate,     // which of the estimates, this not read
    kQueryGood,         // a good
};

void QuerySynthetic(core::reimpl::offline::Feed &f, QueryInput which);
void QueryReal(core::reimpl::offline::Feed &f, QueryInput which);
template <QueryInput W> void QuerySyntheticOf(core::reimpl::offline::Feed &f)
{
    QuerySynthetic(f, W);
}
template <QueryInput W> void QueryRealOf(core::reimpl::offline::Feed &f)
{
    QueryReal(f, W);
}

// What fills the message handed to event_of_message: 60 bytes, the event's number at +0x28.
void QueryMessageFill(core::reimpl::offline::Feed &f, DWORD address, DWORD size);

} // namespace zeus::reimpl::offline
