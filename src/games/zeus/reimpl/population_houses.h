// Nine small functions of Zeus.exe 2.1.4.0 around the houses and the population, our own implementation
// (core/reimpl): people moving into houses with room, the yearly mood change of the population, the yearly average
// population, people leaving the city, and four small tests of a building (a worker bonus, a mark, whether its workers
// are full, whether its walker still belongs to it) and a tier of a value. Without the environment variables
// core/reimpl reads, none of this runs.
#pragma once

#include "core/hook/site.h"
#include "core/reimpl/reimpl.h"

namespace zeus::reimpl {

// (people, flag): from the building after the cursor at 0xfe9170 (back to 1 at the table's end), the houses in use
// (+0 = 1) with a size (+5), +0x20 above 0 and people (+0x1c) above 0, of a type outside 9 .. 14 (flag's low byte 0)
// or inside it (not 0), take people up to their capacity (house_model_value(level +0x12, 0x11)); +0x1e is the room
// left. The cursor is written at each house taken. The number taken.
int __cdecl HousesTake(int people, int flag); // 0x486ef0
// (): a level of -5 .. 6 from the dwords at 0xfe6a70 and 0xfe6a6c, 3 more when the god record at 0xef6048 has its
// sanctuary; above 0 the population * level / 100 move in (0x486ef0, population_add), below 0 the population * level
// / -100 move out (0x487020, population_remove). eax: the last callee's; at level 0, the sanctuary test's.
int __cdecl PopulationMoodChange(); // 0x566d40
// (): the years' population sum at 0xfe915c plus the population, the years at 0xfe9168 plus 1, their signed quotient
// at 0xfe9158, the flag at 0xfe916c cleared; then the highest population (0x566930), whose eax it returns.
int __cdecl PopulationYearAverage(); // 0x566e30
// (n): n added to the people who left (0xfe9150), then population_remove(n); its eax.
int __cdecl PopulationLeave(int n); // 0x567600
// (building): 0 when its type's byte in the table at 0xef60b0 is not 0; else 1, 2 when the god record at 0xef607c has
// its sanctuary.
int __cdecl BuildingWorkerBonus(int building); // 0x48caf0
// (building): its byte +0x32 set to 0x16. eax: building * 35, as the original's address arithmetic leaves it.
int __cdecl BuildingMark16(int building); // 0x4e9750
// (building): in al, whether its workers (+0x40, signed) reach 0 (+0xda not 0) or building_cost(type, 5); the rest of
// eax 0, or the cost's.
int __cdecl BuildingWorkersFull(int building); // 0x4e9770
// (building): in al, 0 when +0x3c is below 100 or the figure at +0x2a still belongs to it (in use, of kind 0 or 4,
// +0x5a this building); else 1, and +0x2a cleared when that figure is in no use or of another kind or building. The
// rest of eax is what the original's arithmetic leaves there. this is not read.
int __thiscall BuildingWalkerValid(void *self, int building); // 0x4f7030
// (x): 2 from 100, 1 from 50 (75 and 50 alike), else 0. this is not read.
int __thiscall ValueTier(void *self, int x); // 0x4f7770

extern const core::site::Site kHousesRemoveSite; // 0x487020 (people, flag): people taken out of houses, eax their number

extern const core::reimpl::Replaced kHousesTake;
extern const core::reimpl::Replaced kPopulationMoodChange;
extern const core::reimpl::Replaced kPopulationYearAverage;
extern const core::reimpl::Replaced kPopulationLeave;
extern const core::reimpl::Replaced kBuildingWorkerBonus;
extern const core::reimpl::Replaced kBuildingMark16;
extern const core::reimpl::Replaced kBuildingWorkersFull;
extern const core::reimpl::Replaced kBuildingWalkerValid;
extern const core::reimpl::Replaced kValueTier;

} // namespace zeus::reimpl
