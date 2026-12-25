// The offline comparison's inputs for the jobs of the building sites and the map: the circuit of type 0xc7, the
// harvest, the two-part building, the road regions, the foreign cities' favor, the armies' morale, the coverage values
// (offline_inputs.cpp has the table that names them). What each writes lies at fixed places, in its argument's
// building, or in buildings up to the highest number in use, which every state here keeps inside the table: every input
// is in the domain.
#pragma once

#include "core/reimpl/offline/offline.h"

namespace zeus::reimpl::offline {

// What a function is given.
enum SiteInput {
    kSiteCircuit,     // 0x56f180, 0x56f270: this 0xff80d0, a circuit around the building [0xfe93c8]
    kSiteHarvest,     // 0x4a9aa0: this 0xdb68aa, the month, the day and the farms
    kSiteHarvestMark, // 0x4a9b00: the same this, a crop
    kSiteSpan,        // 0x5b02e0: a building and the caller's four dwords
    kSiteRoad,        // 0x5b04f0: a building and the roads around it
    kSiteRoadFlag,    // 0x5b0590: a building and the tile it names
    kSiteRegions,     // 0x491fe0: a map of roads
    kSiteCities,      // 0x477270: the foreign cities
    kSiteCityTier,    // 0x56fc60: this 0xff80d0, the foreign cities and the level's value
    kSiteArmies,      // 0x4ddf20: the armies
    kSiteCoverage,    // 0x491eb0: the houses
};

void SiteSynthetic(core::reimpl::offline::Feed &f, SiteInput which);
void SiteReal(core::reimpl::offline::Feed &f, SiteInput which);
template <SiteInput W> void SiteSyntheticOf(core::reimpl::offline::Feed &f)
{
    SiteSynthetic(f, W);
}
template <SiteInput W> void SiteRealOf(core::reimpl::offline::Feed &f)
{
    SiteReal(f, W);
}

} // namespace zeus::reimpl::offline
