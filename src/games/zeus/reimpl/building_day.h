// Two daily steps of Zeus.exe 2.1.4.0 over the building array, our own implementation (core/reimpl): which building
// and storage record numbers are in use, and the countdown of the tax collector's last visit to each house. Without
// the environment variables core/reimpl reads, none of this runs.
#pragma once

#include "core/reimpl/reimpl.h"

namespace zeus::reimpl {

// The game's addresses these two functions read and write (the image is at 0x400000, no relocations).
constexpr DWORD kStorageHighestIdInUse = 0x91ebf0;  // dword, not in the saved game
constexpr DWORD kBuildingHighestIdEver = 0x91ebf4;  // dword
constexpr DWORD kBuildingHighestIdInUse = 0x91ebf8; // dword
constexpr DWORD kBuildings = 0x92e658;              // building 0; 4000 records
constexpr DWORD kBuildingSize = 0x118;
constexpr DWORD kBuildingCount = 4000;
constexpr DWORD kBuildingState = 0x00;       // byte: 0 unused, 1 in use, other values other states
constexpr DWORD kBuildingTaxCoverage = 0x4e; // byte: set to 50 by the tax collector, counted down every day
constexpr DWORD kStorages = 0x9214f8;        // storage record 0; 200 records
constexpr DWORD kStorageSize = 0x10c;
constexpr DWORD kStorageCount = 200;
constexpr DWORD kStorageInUse = 0x08; // byte: non-zero when the record is in use

// 0x4889f0, no arguments: the highest building number whose state is not 0 (into 0x91ebf8, raising 0x91ebf4 when it
// is higher), the highest storage record number in use (into 0x91ebf0). eax as the original leaves it.
int __cdecl BuildingUpdateHighestId();
// 0x488220, no arguments: buildings 1 .. [0x91ebf8] in state 1 with a non-zero +0x4e have it lowered by 1. eax as the
// original leaves it.
int __cdecl HouseDecayTaxCoverage();

extern const core::reimpl::Replaced kBuildingUpdateHighestId;
extern const core::reimpl::Replaced kHouseDecayTaxCoverage;

} // namespace zeus::reimpl
