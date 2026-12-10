// The agora vendor's helpers of Zeus.exe 2.1.4.0 (the figure of kind 37), our own implementation (core/reimpl): where
// the vendor walks to fetch goods, whether it carries anything, how many loads it may take from a building of three
// kinds, and the release of one carrier figure of a building. Without the environment variables core/reimpl reads,
// none of this runs.
#pragma once

#include "core/hook/site.h"
#include "core/reimpl/reimpl.h"
#include "games/zeus/reimpl/day_slot_helpers.h"

namespace zeus::reimpl {

// The figure array from the start of record 0 (kFigures in day_slot_helpers.h is 10 bytes further on); 2000 records
// of kFigureSize bytes. The fields below are offsets from a record's start.
constexpr DWORD kFigureRecords = 0xdbd788;
constexpr DWORD kFigureRecState = 0x0e;    // byte: 2 for a figure that is let go
constexpr DWORD kFigureRecByte11 = 0x11;   // byte: set to 0 when the vendor is sent off
constexpr DWORD kFigureRecDestX = 0x24;    // word: the tile the figure walks to
constexpr DWORD kFigureRecDestY = 0x26;    // word
constexpr DWORD kFigureRecX = 0x2c;        // word: the figure's own tile
constexpr DWORD kFigureRecY = 0x2e;        // word
constexpr DWORD kFigureRecAction = 0x38;   // byte: what the figure is doing
constexpr DWORD kFigureRecBuilding5e = 0x5e; // word: the building the vendor is sent to
constexpr DWORD kFigureRecCarried = 0xc4;  // five dwords: what the vendor carries

// The fields of a building record these functions read or write (besides those in building_queries.h,
// figure_services.h and day_slot_helpers.h). +0x56 holds words by slot; in the building whose carriers are let go
// they are figure numbers.
constexpr DWORD kBuildingCounter74 = 0x74;     // word, signed
constexpr DWORD kBuildingCarrierCount = 0xa8;  // byte: lowered by 1 when a carrier is let go
constexpr DWORD kBuildingCounterDc = 0xdc;     // word, signed

// 0x4ce0e0 (figure, building): the vendor is sent to the building: to a road tile next to it found by the original's
// road access function (asked with the building's size, then with size 3), or else stays where it is with action 7.
// eax is 0.
int __cdecl VendorGoToStorage(int figure, int building);
// 0x4ce260 (figure): 1 when one of the five carried dwords is not 0, else 0 (all 32 bits).
int __cdecl VendorCarriesAnything(int figure);
// 0x4ce760 (unused, unused, building, other, carried, slot): loads 0 .. 4 from the room left (400 less the slot's
// word and the carried amount, in hundreds, at least 1) and the smaller of two counters of the other building.
int __cdecl VendorLoadsFromCounters(int unused1, int unused2, int building, int other, int carried, int slot);
// 0x4cec80 (good, unused, building, storage, carried, slot): the same with the original's building_storage_amount of
// the storage building and the good.
int __cdecl VendorLoadsFromStorage(int good, int unused, int building, int storage, int carried, int slot);
// 0x4ceeb0 (unused, good, building, granary, carried, slot): loads 0 .. 8; the room is 1100 less the carried amount
// and the building's food total for slots 0 .. 7, else 800 less the slot's word and the carried amount.
int __cdecl VendorLoadsFromGranary(int unused, int good, int building, int granary, int carried, int slot);
// 0x4cf270 (building): lets go the first of the six figures named at +0x56 that is not 0 and whose state is not 2
// (its state set to 2, the slot cleared, +0xa8 lowered); eax is 0 when there is none, else what the original leaves.
int __cdecl VendorReleaseCarrier(int building);

// Still the original's (called through its address).
extern const core::site::Site kBuildingFoodTotalSite; // 0x40cac0 (building): a sum of the building's stock words

extern const core::reimpl::Replaced kVendorGoToStorage;
extern const core::reimpl::Replaced kVendorCarriesAnything;
extern const core::reimpl::Replaced kVendorLoadsFromCounters;
extern const core::reimpl::Replaced kVendorLoadsFromStorage;
extern const core::reimpl::Replaced kVendorLoadsFromGranary;
extern const core::reimpl::Replaced kVendorReleaseCarrier;

} // namespace zeus::reimpl
