// The houses' totals of Zeus.exe 2.1.4.0: three passes over the houses and one step of a building's own counter, our
// own implementation (core/reimpl). Without the environment variables core/reimpl reads, none of this runs.
#pragma once

#include "core/reimpl/reimpl.h"

namespace zeus::reimpl {

// 0x566f20: sets the mood (+0xf4, a dword) and the count of bad rounds in a row (+0xcc, a byte, at most 3) of every
// house in use, and returns the average of a score of 2, -1, -2 or -3 a house with people, rounded to the nearest; 0
// in place of a negative average while the city has fewer than 350 people and 0xfeb0db is 0.
int __cdecl HousesMoodChange();
// 0x4860a0: the list of houses made again, then every house's room (+0x1e) and most people so far (+0x22), and the
// city's two sums (0xfe6a8c the people the houses hold, 0xfe6a90 the room left). eax: how many houses were walked.
int __cdecl HousesRoomRefresh();
// 0x484de0: the culture points (+0x80) of every house and every building of type 0x7d, and +0x81: whether +0x78 is
// not 0. eax: the last building's number.
int __cdecl HousesCulturePoints();
// 0x4e8d80 (building): one step of the counter at +0xdb, when it is not 0; it goes back to 0 at 0x10 (0x22 for the
// type 0x85), when at most 5 people move into a house of types 2 .. 14. eax: the building's number times 35 with the
// counter in al, or what population_add leaves.
int __cdecl BuildingDbCounterStep(int building);

extern const core::reimpl::Replaced kHousesMoodChange;
extern const core::reimpl::Replaced kHousesRoomRefresh;
extern const core::reimpl::Replaced kHousesCulturePoints;
extern const core::reimpl::Replaced kBuildingDbCounterStep;

} // namespace zeus::reimpl
