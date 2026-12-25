// The offline comparison's inputs for the city's month, day and tick totals: the taxes and the income estimates, the
// houses' mood, room and culture points, the storages' and the foods' totals (offline_inputs.cpp has the table that
// names them).
#pragma once

#include "core/reimpl/offline/offline.h"

namespace zeus::reimpl::offline {

// Which state a function is given.
enum CityInput {
    kCityTax,          // 0x488250: the houses, the tax rate, the difficulty, the attractiveness; no arguments
    kCityTrade,        // 0x518e40: the storage records, their buildings, the foreign cities; the table or 0
    kCityIncome,       // 0x518ff0: the same, the workers, the figures, the farms; the table or 0
    kCityIncomeRatio,  // 0x5194d0, 0x519550: the same, the population, building 0x85's cost; no arguments
    kCityIncomeRatios, // 0x519590: the same; this 0xfe6a58
    kCityMood,         // 0x566f20: the houses, the wages, the population, the god at 0xef5fe0; no arguments
    kCityRoom,         // 0x4860a0: the houses; no arguments
    kCityCulture,      // 0x484de0: the houses' visits; no arguments
    kCityCounterStep,  // 0x4e8d80: a building
    kCityStorages,     // 0x488c30: the storage records, their chains of spaces, the roads; no arguments
    kCityFood,         // 0x48b0d0: the granaries, the other buildings' stocks, the roads; no arguments
};

void CitySynthetic(core::reimpl::offline::Feed &f, CityInput which);
void CityReal(core::reimpl::offline::Feed &f, CityInput which);
template <CityInput W> void CitySyntheticOf(core::reimpl::offline::Feed &f)
{
    CitySynthetic(f, W);
}
template <CityInput W> void CityRealOf(core::reimpl::offline::Feed &f)
{
    CityReal(f, W);
}

// The states the functions whose writes go where numbers in memory say are called in (each says its condition where it
// is defined): for the generators' own inputs, and the first and the third for the game's end values too. The income's
// is not needed there: the memory its functions declare holds the row of any crop byte.
bool CityTaxInDomain(core::reimpl::offline::Feed &f, const core::reimpl::offline::Input &in);
bool CityIncomeInDomain(core::reimpl::offline::Feed &f, const core::reimpl::offline::Input &in);
bool CityStoragesInDomain(core::reimpl::offline::Feed &f, const core::reimpl::offline::Input &in);

} // namespace zeus::reimpl::offline
