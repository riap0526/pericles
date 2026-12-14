// The tables of Zeus.exe 2.1.4.0 (SHA256 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57) that can
// move and grow (games/zeus/relocation.cpp), for code that computes addresses from a record number: how to use them is
// in core/hook/limit_table.h.
//
// Not here, because they are not "record number times size": the figures' free list (0xdbb84c; it keeps its size) and
// the matrices and lists after the buildings (0xa3fd58 .. 0xb1e8b4; a matrix's row is as long as the building table).
// The storage records (0x9214f8) do not move.
#pragma once

#include "core/hook/limit_table.h"

namespace zeus {

inline constexpr core::site::LimitTable kBuildingTable{0x92e658, 0x118, 4000};
inline constexpr core::site::LimitTable kBuildingListTable{0x91f5b8, 2, 4000}; // a building number each
inline constexpr core::site::LimitTable kFigureTable{0xdbd788, 0x184, 2000};
inline constexpr core::site::LimitTable kRouteTable{0xe7aec8, 500, 1000};
inline constexpr core::site::LimitTable kRouteOwnerTable{0xef4fe8, 2, 1000}; // a figure number each
inline constexpr core::site::LimitTable kArmyTable{0xdb7b40, 0x9c, 100};

} // namespace zeus
