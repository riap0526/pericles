// The buildings soldiers and monsters go to, and the leader of a figure's chain, of Zeus.exe 2.1.4.0, our own
// implementation (core/reimpl). Without the environment variables core/reimpl reads, none of this runs.
#pragma once

#include "core/reimpl/reimpl.h"

namespace zeus::reimpl {

// 0x4cdc50 (figure, addresses of x, y and a building's number): the next house for this kind of soldier, from the one
// after 0xfeb0e8 on; without one the building 0xfe91e8, without that -1 three times. eax is y, or the last address when
// no house was found.
int __cdecl SoldierNextHouse(int figure, int x, int y, int building);

// 0x4c8eb0 (figure, building): the figure sets out (action 7) in a straight line for the building's road tile. eax is
// what cross_country_init leaves.
int __cdecl FigureStartAttackBuilding(int figure, int building);

// 0x4c3660 (figure): figure_chain_leader (0x4c3600) without its count of steps: the figure the chain ends at, or 0.
int __cdecl FigureChainLeaderOf(int figure);

extern const core::reimpl::Replaced kSoldierNextHouse, kFigureStartAttackBuilding, kFigureChainLeaderOf;

} // namespace zeus::reimpl
