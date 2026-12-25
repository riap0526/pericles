// Six queries of Zeus.exe 2.1.4.0 over the building array, our own implementation (core/reimpl): which building is
// the main one of a building spread over several tiles, how many loads of one good a storage building holds, and
// four building type predicates (one of them, 0x40bcf0, only looks at its argument). They read the building
// array and write nothing. Without the environment variables core/reimpl reads, none of this runs.
#pragma once

#include "core/reimpl/reimpl.h"
#include "games/zeus/reimpl/building_day.h"

namespace zeus::reimpl {

// The fields of a building record these queries read (kBuildings and kBuildingSize are in building_day.h).
constexpr DWORD kBuildingType = 0x10;     // word, signed: the building type
constexpr DWORD kBuildingResource = 0x12; // word: the good a storage space holds (0: none)
constexpr DWORD kBuildingPrevPart = 0x38; // word, signed: the previous part of a building spread over several tiles
constexpr DWORD kBuildingNextPart = 0x3a; // word, signed: the next storage space of a storage building
constexpr DWORD kBuildingLoads = 0x3c;    // word, signed: how many loads the storage space holds

// 0x49b920 (building): follows +0x38 while it is above 0, at most 500 steps. eax: the argument itself after 0 steps
// (all 32 bits), else the last building number reached; 0 after 500 steps.
int __cdecl BuildingMain(int building);
// 0x48afa0 (building, good): the loads of the good over the building's 8 or 15 storage spaces (15 for types 0x3d and
// 0x3e); 0 when the chain of spaces ends early.
int __cdecl BuildingStorageAmount(int building, int resource);
// 0x4e8d50 (building): al = 1 when the type is 0x54 .. 0x62; the rest of eax is the sign-extended type's.
int __cdecl BuildingIsSanctuary(int building);
// 0x40bcf0 (building type): 1 when it is 0x3f or 0x40, else 0 (all of eax).
int __cdecl BuildingTypeIsAgora(int type);
// 0x40bcc0 (building): al = 1 when the type word is 0x40; the rest of eax is the argument times 35's.
int __cdecl BuildingIsGrandAgora(int building);
// 0x40bc90 (building): al = 1 when the type word is 0x3f; the rest of eax as above.
int __cdecl BuildingIsCommonAgora(int building);

extern const core::reimpl::Replaced kBuildingMain;
extern const core::reimpl::Replaced kBuildingStorageAmount;
extern const core::reimpl::Replaced kBuildingIsSanctuary;
extern const core::reimpl::Replaced kBuildingTypeIsAgora;
extern const core::reimpl::Replaced kBuildingIsGrandAgora;
extern const core::reimpl::Replaced kBuildingIsCommonAgora;

} // namespace zeus::reimpl
