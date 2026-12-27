// The offline comparison's inputs for the day's count of the workplaces, the farms on fertile ground and the goods on
// their way to each building (city/industry_day; offline_inputs.cpp has the table that names them).
#pragma once

#include "core/reimpl/offline/offline.h"

namespace zeus::reimpl::offline {

enum IndustryInput {
    kIndustryDay,      // 0x491820: nothing; the buildings, their figures, the farms' ground
    kIndustryFarm,     // 0x4a96b0: a building of any type; its ground
    kIndustryGround,   // 0x4aa5d0: the same
    kIndustryFertile,  // 0x4aa5a0: a square of the map
    kIndustryTerrain,  // 0x4aa4f0: and a mask
    kIndustryIncoming, // 0x4e1250: nothing; the figures that carry something and the buildings they go to
};

void IndustrySynthetic(core::reimpl::offline::Feed &f, IndustryInput which);
void IndustryReal(core::reimpl::offline::Feed &f, IndustryInput which);
template <IndustryInput W> void IndustrySyntheticOf(core::reimpl::offline::Feed &f)
{
    IndustrySynthetic(f, W);
}
template <IndustryInput W> void IndustryRealOf(core::reimpl::offline::Feed &f)
{
    IndustryReal(f, W);
}

} // namespace zeus::reimpl::offline
