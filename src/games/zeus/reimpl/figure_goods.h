// Helpers of Zeus.exe 2.1.4.0 for the goods figures bring to buildings and for a house's image group, our own
// implementation (core/reimpl): raw goods added to an industry building's stock, the delivery marks a building gets
// when a figure arrives, and the image group of a house by its level. Without the environment variables core/reimpl
// reads, none of this runs.
#pragma once

#include "core/hook/site.h"
#include "core/reimpl/reimpl.h"
#include "games/zeus/reimpl/building_queries.h"
#include "games/zeus/reimpl/figure_moves.h"

namespace zeus::reimpl {

// The fields of a building record these functions read or write (besides those in building_day.h,
// building_queries.h, agora_vendor.h and figure_carriers.h).
constexpr DWORD kBuildingByteA9 = 0xa9; // byte: set to 0x20 when a figure delivers to the building
constexpr DWORD kBuildingByteAb = 0xab; // byte: a count 0 .. 4 raised at each delivery
constexpr DWORD kBuildingWordDe = 0xde; // word: 7 when a building of type 0x88 takes good 0x12 into +0xdc

// The exe's two tables of a house's image group by its level (dwords): the base game's and the one used when
// science_names (0x4200f0) answers 1.
constexpr DWORD kHouseGroups = 0x5f6078;
constexpr DWORD kHouseGroupsPoseidon = 0x5f60c8;

// 0x48c410 (building, amount, good): the good taken into an industry building's stock (types 53 .. 55, 133, 135,
// 136, 212; the building's +0x12 is the good it wants), capped at 300, 400 or 800 by the type; a building of type
// 136 takes good 18 into +0xdc (capped at 300) when its +0xde is 7. eax the amount taken (0: none).
int __cdecl BuildingAddInputGoods(int building, int amount, int good);
// 0x491ef0 (figure): the building the figure delivers to (+0x5e) has its +0xab counted 0 .. 4; for figures of kinds
// 16, 18 and 73 .. 75 its +0xa9 is set to 0x20, for kind 15 that of its main building. eax building * 35.
int __cdecl DeliveryMarkBuilding(int figure);
// 0x494e40 (level): the image group of a house of the level, from one of the two tables by science_names.
int __cdecl HouseImageGroupLevel(int level);
// 0x494e70 (building): house_image_group_level of the building's +0x12.
int __cdecl HouseImageGroup(int building);

extern const core::reimpl::Replaced kBuildingAddInputGoods;
extern const core::reimpl::Replaced kDeliveryMarkBuilding;
extern const core::reimpl::Replaced kHouseImageGroupLevel;
extern const core::reimpl::Replaced kHouseImageGroup;

} // namespace zeus::reimpl
