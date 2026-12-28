// What the replaced functions that make or delete a figure of Zeus.exe 2.1.4.0 (SHA256
// 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57) share: the original functions they call for it,
// and the memory those write. Without the environment variables core/reimpl reads, none of this runs.
//
// The memory was read from the disassembly of each function and of everything it calls. In the larger layout the hooks
// on figure_create and figure_delete (games/zeus/people_room) also write the ring's end and any place in the ring.
#pragma once

#include "core/hook/site.h"
#include "core/reimpl/reimpl.h"
#include "games/zeus/replaced.h"

namespace zeus::reimpl {

// 0x4d9fd0 (owner, kind, x, y, direction, on the map): the number of the new figure, or 0. It takes the next number of
// the ring of free ones; without one, with a number of 0 or less or with one still in use (these two are taken from
// the ring all the same) it answers 0. Only a figure made turns the random numbers, once.
extern const core::site::Site kFigureCreateSite;
using FigureCreateFn = int(__cdecl *)(int owner, int kind, int x, int y, int direction, int onMap);
// 0x4da250 (figure): deletes it and all that points to it; its number goes back into the ring.
extern const core::site::Site kFigureDeleteSite;
using FigureDeleteFn = int(__cdecl *)(int figure);
// 0x4d6630 (figure): starts it roaming the roads around its building (+0x5a). May turn the random numbers.
extern const core::site::Site kFigureStartRoamingSite;
using FigureStartRoamingFn = int(__cdecl *)(int figure);
// 0x4104d0 (kind, and nine more): an effect's figure; the address of its record, or 0.
extern const core::site::Site kEffectCreateSite;
using EffectCreateFn = int(__cdecl *)(int kind, int, int, int, int, int, int, int, int, int);

inline constexpr core::reimpl::Region kFigureRecordWrites{0xdbd788, 0x184, 0x184, 2000};
inline constexpr core::reimpl::Region kFigureNumbersWrites{0xdbb838, 0x14};     // the highest two, the ring's head, end, count
inline constexpr core::reimpl::Region kFigureRingWrites{0xdbb84c, 1999 * 4};    // the free numbers
inline constexpr core::reimpl::Region kFigureSequenceWrites{0xef57f0, 4};       // the next figure's number in turn
inline constexpr core::reimpl::Region kFigureTurnsWrites{0xef5800, 0x5bc};      // the counters of the kinds that take turns
inline constexpr core::reimpl::Region kFiguresOnTileWrites{0xd0d878, 228 * 228 * 2}; // the first figure on each tile
inline constexpr core::reimpl::Region kTraderRecordWrites{0x8f9858, 8 + 100 * 88}; // the kinds 0x13 and 0x14 only
inline constexpr core::reimpl::Region kFigureGroupAWrites{0xfeb084, 4};         // the counts of two groups of kinds
inline constexpr core::reimpl::Region kFigureGroupBWrites{0xfeb0c8, 4};
inline constexpr core::reimpl::Region kEffectCountWrites{0x666808, 8};          // the effects' count and the last one

// What a call of figure_create may write.
#define ZEUS_FIGURE_CREATE_WRITES                                                                                      \
    ::zeus::reimpl::kFigureRecordWrites, ::zeus::reimpl::kFigureNumbersWrites, ::zeus::reimpl::kFigureRingWrites,      \
        ::zeus::reimpl::kFigureSequenceWrites, ::zeus::reimpl::kFigureTurnsWrites,                                     \
        ::zeus::reimpl::kFiguresOnTileWrites, ::zeus::reimpl::kTraderRecordWrites,                                     \
        ::zeus::reimpl::kFigureGroupAWrites, ::zeus::reimpl::kFigureGroupBWrites, ::zeus::replaced::kRandomStateWrites

// What a figure sent off to roam (kFigureStartRoamingSite) may write besides: its choice of four directions, and for
// an agora's the square its people come out at (0x40bee0). The building's direction (+0x34) is each function's own.
inline constexpr core::reimpl::Region kRoamingScratchWrites{0xda2470, 0x20};
inline constexpr core::reimpl::Region kFoundTileWrites{0xf13940, 8}; // the square a search found: y, x
inline constexpr core::reimpl::Region kAgoraPairWrites{0x665e44, 4}; // 0x40d7e0
// The building each model object was last asked about (0x53c200): a part of a monument, a palace or a sanctuary.
inline constexpr core::reimpl::Region kModelBuildingWrites{0xfe463c, 4, 16, 170};

// What a call of figure_delete may write (by the figure's kind: its building's, its company's, its city's fields).
#define ZEUS_FIGURE_DELETE_WRITES                                                                                      \
    ::zeus::reimpl::kFigureRecordWrites, ::zeus::reimpl::kFigureNumbersWrites, ::zeus::reimpl::kFigureRingWrites,      \
        ::zeus::reimpl::kFiguresOnTileWrites, ::zeus::reimpl::kFigureGroupAWrites,                                     \
        ::zeus::reimpl::kFigureGroupBWrites, {0xef4fe8, 2 * 1000}, /* the routes' owners */                            \
        {0x92e658 + 0x1c, 4, 0x118, 4000}, {0x92e658 + 0x2a, 8, 0x118, 4000}, {0x92e658 + 0x56, 12, 0x118, 4000},      \
        {0x92e658 + 0x6a, 2, 0x118, 4000}, {0x92e658 + 0x72, 2, 0x118, 4000}, {0x92e658 + 0x9e, 1, 0x118, 4000},       \
        {0x92e658 + 0xa1, 1, 0x118, 4000}, {0x92e658 + 0xa8, 2, 0x118, 4000}, {0x92e658 + 0xb8, 2, 0x118, 4000},       \
        {0x92e658 + 0xbc, 8, 0x118, 4000}, {0x92e658 + 0xc4, 2, 0x118, 4000}, {0x92e658 + 0xc8, 4, 0x118, 4000},       \
        {0x92e658 + 0xf0, 4, 0x118, 4000}, {0x92e658 + 0x114, 4, 0x118, 4000}, {0xdb7b40 + 8, 16, 0x9c, 100},          \
        {0xdb7b40 + 0x84, 4, 0x9c, 100}, {0x8fbac0 + 0xc, 2, 0x23c, 22}, {0x8fbac0 + 0x12, 6, 0x23c, 22},                  \
        {0xf13958, 8},                                                                                                 \
        {0xfe6a5c, 1}, {0xfe6a7c, 4}, {0xfe9174, 2}, {0xfeb0e8, 8}, {0xfeb3e8, 8}, {0xf0e4e8, 4, 0x1c, 8},             \
        ::zeus::reimpl::kModelBuildingWrites

} // namespace zeus::reimpl
