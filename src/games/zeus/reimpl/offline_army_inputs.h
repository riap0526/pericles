// The offline comparison's inputs for the five counts over the figures and the companies (games/zeus/reimpl/
// figure_army_counts): the figure chain's leader, the three counts of the figures by kind, the companies' totals and the
// first target near a figure. Every one writes only buffers its caller hands in (kBufferRows), none reads this.
#pragma once

#include "core/reimpl/offline/offline.h"

namespace zeus::reimpl::offline {

// Which state a function is given.
enum ArmyInput {
    kArmyChainLeader,    // the figures' kind and leader words; two arguments: a figure, a buffer
    kArmyCountType,      // the figures' state, action, kind, sub-kind and +0x92; two values, two buffers
    kArmyCountThree,     // the figures' state, action and kind; six buffers
    kArmyMilitaryTotals, // the companies 1 .. 100 and the figures; three buffers
    kArmyRingTarget,     // the figures, the grid of figures on the tiles, the map's first tile, the ring's words
};

void ArmySynthetic(core::reimpl::offline::Feed &f, ArmyInput which);
void ArmyReal(core::reimpl::offline::Feed &f, ArmyInput which);
template <ArmyInput W> void ArmySyntheticOf(core::reimpl::offline::Feed &f)
{
    ArmySynthetic(f, W);
}
template <ArmyInput W> void ArmyRealOf(core::reimpl::offline::Feed &f)
{
    ArmyReal(f, W);
}

} // namespace zeus::reimpl::offline
