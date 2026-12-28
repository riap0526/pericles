// The offline comparison's inputs for the people who come to the houses and those who leave them (figure/immigrants,
// city/houses_and_people; offline_inputs.cpp has the table that names them).
#pragma once

#include "core/reimpl/offline/offline.h"

namespace zeus::reimpl::offline {

// 0x412dc0: a square, a flag (its low byte) and a value; the effects' count, the free numbers.
void ImmigrantCartSynthetic(core::reimpl::offline::Feed &f);
void ImmigrantCartReal(core::reimpl::offline::Feed &f);
// 0x486c50: a building and people (the low byte); the entry point, the random numbers, the free numbers.
void ImmigrantFamilySynthetic(core::reimpl::offline::Feed &f);
void ImmigrantFamilyReal(core::reimpl::offline::Feed &f);
// 0x486860: people; the list of the houses, their room and who is on the way to them.
void ImmigrantsSendSynthetic(core::reimpl::offline::Feed &f);
void ImmigrantsSendReal(core::reimpl::offline::Feed &f);
// 0x487160: a square and people; the population.
void HomelessCreateSynthetic(core::reimpl::offline::Feed &f);
void HomelessCreateReal(core::reimpl::offline::Feed &f);
// 0x4871b0: nothing; the list of the houses, their people and room.
void HousesEvictSynthetic(core::reimpl::offline::Feed &f);
void HousesEvictReal(core::reimpl::offline::Feed &f);
// 0x5bfde0: nothing (this is only handed on); the buildings, the roads beside them, the random numbers.
void HouseWalkersSynthetic(core::reimpl::offline::Feed &f);
void HouseWalkersReal(core::reimpl::offline::Feed &f);

} // namespace zeus::reimpl::offline
