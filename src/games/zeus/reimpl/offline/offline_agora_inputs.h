// The offline comparison's inputs for the agora's lists of missing goods, the monuments' goods, the two targets'
// constructors, and the jobs that look over the map: the tiles beside a quarry, the nearest resource, the nearest road
// around a rectangle, the desirability of the terrain, the search with the mask 0x13d (offline_inputs.cpp has the
// table that names them).
#pragma once

#include "core/reimpl/offline/offline.h"

namespace zeus::reimpl::offline {

// What a function is given.
enum AgoraInput {
    kAgoraFoods,      // 0x40d840: an agora, the goods' counts, the caller's five goods; the city's list of foods
    kAgoraGoods,      // 0x40dae0: the same, the four other goods
    kAgoraArms,       // 0x40dc50: the same, the armament
    kAgoraArmsSource, // 0x40e210: an agora, the counts and the nearest buildings
    kAgoraMonument,   // 0x543c30: a part of a monument, a good, set or clear
    kAgoraTarget,     // 0x40d7b0, 0x40d7e0: this in a caller buffer; a building, a flag, a place
    kAgoraNeighbors,  // 0x49f120: a tile and a limit
    kAgoraFind,       // 0x4a85b0: a place, a least growth, a kind of resource, two outputs, a flag
    kAgoraFindIn,     // 0x4a86e0: the same with a rectangle
    kAgoraExists,     // 0x48cdb0: a kind and a place
    kAgoraRing,       // 0x4a39d0: a rectangle and the farthest ring
    kAgoraTerrain,    // 0x493c80: the map
    kAgoraReach,      // 0x588d30: two places
};

void AgoraSynthetic(core::reimpl::offline::Feed &f, AgoraInput which);
void AgoraReal(core::reimpl::offline::Feed &f, AgoraInput which);
template <AgoraInput W> void AgoraSyntheticOf(core::reimpl::offline::Feed &f)
{
    AgoraSynthetic(f, W);
}
template <AgoraInput W> void AgoraRealOf(core::reimpl::offline::Feed &f)
{
    AgoraReal(f, W);
}

// 0x543c30 writes the building its argument's +0x12 leads back to: whether that is one of the table, or nothing is
// written at all (for the game's end values, on a state the function need not be called in).
bool MonumentStateInDomain(core::reimpl::offline::Feed &f, const core::reimpl::offline::Input &in);

} // namespace zeus::reimpl::offline
