// The registrations of this build, in the order they are handed to core/reimpl. There is one list: the game layer
// (games/zeus/replaced.cpp) and the offline comparison with the exe's own code (offline_compare.exe) both build their
// array from this macro, so a function registered here is compared offline too, and one that is not is in neither.
//
// A macro of the entries rather than an array of its own: the game layer keeps its array where it was (a static in
// its attach function), so moving the list here changed nothing in ddraw.dll.
#pragma once

#include "games/zeus/reimpl/building_day.h"
#include "games/zeus/reimpl/building_queries.h"
#include "games/zeus/reimpl/calc_direction.h"
#include "games/zeus/reimpl/desirability_rect.h"
#include "games/zeus/reimpl/routing_path.h"

#define ZEUS_REPLACED_FUNCTIONS                                                                                       \
    &::zeus::reimpl::kCalcGeneralDirection, &::zeus::reimpl::kCalcMissileShooterDirection,                            \
        &::zeus::reimpl::kCalcMissileDirection, &::zeus::reimpl::kBuildingUpdateHighestId,                            \
        &::zeus::reimpl::kHouseDecayTaxCoverage, &::zeus::reimpl::kBuildingMain,                                      \
        &::zeus::reimpl::kBuildingStorageAmount, &::zeus::reimpl::kBuildingIsSanctuary,                               \
        &::zeus::reimpl::kBuildingTypeIsAgora, &::zeus::reimpl::kBuildingIsGrandAgora,                                \
        &::zeus::reimpl::kBuildingIsCommonAgora, &::zeus::reimpl::kDesirabilityAddRect,                               \
        &::zeus::reimpl::kMapRoutingGetPathOnWater, &::zeus::reimpl::kMapRoutingGetPath
