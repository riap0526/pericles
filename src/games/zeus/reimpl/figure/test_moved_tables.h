// For the offline tests of the functions about armies, figures and the buildings they go to, on top of
// building/test_state_harness.h: a call of ours with the tables at another place, as core/hook/relocate leaves them.
//
// The other place is a whole second copy of the game's range, so that a number past a table's end, or below 0, finds
// there what it finds in the first; the old place of the tables is filled with rubbish meanwhile. After the call what
// was written in the second copy goes back into the first, where it is compared with the model's like any other call.
// The tables may have more records then (the counts of the larger layout).
#pragma once

#include "games/zeus/reimpl/building/test_state_harness.h"

#include "core/hook/limit_table.h"

namespace moved_test {

using namespace state_test;

// The game's addresses as the disassembly has them.
constexpr u32 kLitHouses = 0x91f5b8, kLitBuildings = 0x92e658, kLitBuildingSize = 0x118;
constexpr u32 kLitArmies = 0xdb7b40, kLitArmySize = 0x9c, kLitFigures = 0xdbd788, kLitFigureSize = 0x184;
constexpr u32 kLitHighest = 0x91ebf8;
constexpr u32 kLitRoutes = 0xe7aec8, kLitRouteSize = 500, kLitOwners = 0xef4fe8;

// How many records the tables have now (the models use these).
inline u32 g_buildings = 4000, g_figures = 2000, g_routes = 1000;

inline u32 Building(u32 n, u32 field)
{
    return kLitBuildings + n * kLitBuildingSize + field;
}
inline u32 Army(u32 n, u32 field)
{
    return kLitArmies + n * kLitArmySize + field;
}
inline u32 Figure(u32 n, u32 field)
{
    return kLitFigures + n * kLitFigureSize + field;
}
inline u32 Route(u32 n, u32 place)
{
    return kLitRoutes + n * kLitRouteSize + place;
}
inline u32 Owner(u32 n)
{
    return kLitOwners + n * 2;
}

// The same for the fakes, which run while the tables are at the other place: the table's present start first.
template <typename T> volatile T &Now(u32 table, u32 offset)
{
    return *reinterpret_cast<volatile T *>(core::site::Map(table) + offset + core::site::g_imageShift);
}
template <typename T> volatile T &FigureNow(u32 n, u32 field)
{
    return Now<T>(kLitFigures, n * kLitFigureSize + field);
}
template <typename T> volatile T &ArmyNow(u32 n, u32 field)
{
    return Now<T>(kLitArmies, n * kLitArmySize + field);
}
template <typename T> volatile T &BuildingNow(u32 n, u32 field)
{
    return Now<T>(kLitBuildings, n * kLitBuildingSize + field);
}

struct Span {
    u32 from, to;
};
constexpr Span kTables[] = {{kLitHouses, kLitHouses + 8000},
                            {kLitBuildings, kLitBuildings + 4000 * kLitBuildingSize},
                            {kLitArmies, kLitArmies + 100 * kLitArmySize},
                            {kLitFigures, kLitFigures + 2000 * kLitFigureSize},
                            {kLitRoutes, kLitRoutes + 1000 * kLitRouteSize},
                            {kLitOwners, kLitOwners + 2000}};
constexpr int kTableCount = static_cast<int>(sizeof kTables / sizeof kTables[0]);

inline u8 *g_second = nullptr, *g_third = nullptr;
inline long g_movedRuns = 0;

inline int WithMovedTables(const std::function<int()> &ours)
{
    if (!g_second) {
        g_second = static_cast<u8 *>(VirtualAlloc(nullptr, kSize, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
        g_third = static_cast<u8 *>(VirtualAlloc(nullptr, kSize, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
        if (!g_second || !g_third) {
            std::printf("FAIL no memory for the second copy\n");
            std::exit(1);
        }
    }
    std::memcpy(g_second, g_memory, kSize);
    std::memcpy(g_third, g_memory, kSize);
    const DWORD shift = reinterpret_cast<DWORD>(g_second) - reinterpret_cast<DWORD>(g_memory);
    core::site::MovedRange moved[kTableCount];
    for (int i = 0; i < kTableCount; ++i) {
        moved[i] = {kTables[i].from, kTables[i].to, shift};
        std::memset(Mem(kTables[i].from), 0x01, kTables[i].to - kTables[i].from);
    }
    const core::site::EnlargedTable counts[] = {{kLitBuildings, g_buildings}, {kLitFigures, g_figures},
                                                {kLitRoutes, g_routes}, {kLitOwners, g_routes}};
    core::site::g_moved = moved;
    core::site::g_movedCount = kTableCount;
    core::site::g_movedLow = kTables[0].from;
    core::site::g_movedHigh = kTables[kTableCount - 1].to;
    core::site::g_enlarged = counts;
    core::site::g_enlargedCount = 4;
    const int answer = ours();
    core::site::g_moved = nullptr;
    core::site::g_movedCount = 0;
    core::site::g_movedLow = core::site::g_movedHigh = 0;
    core::site::g_enlarged = nullptr;
    core::site::g_enlargedCount = 0;
    ++g_movedRuns;
    // A byte written in the old place (the rubbish is gone there) would be lost here: it is looked for first.
    for (const Span &t : kTables) {
        const u8 *const old = Mem(t.from);
        bool touched = false;
        for (u32 i = 0; i < t.to - t.from; ++i) {
            touched = touched || old[i] != 0x01;
        }
        if (touched) {
            Check(false, "nothing is written to the old place of a table");
        }
        std::memcpy(Mem(t.from), g_second + (t.from - kLow), t.to - t.from);
    }
    for (u32 at = 0; at < kSize; at += 4096) { // written past a table's end
        if (std::memcmp(g_second + at, g_third + at, 4096) == 0) {
            continue;
        }
        for (u32 i = at; i < at + 4096; ++i) {
            if (g_second[i] != g_third[i]) {
                g_memory[i] = g_second[i];
            }
        }
    }
    return answer;
}

// 0x4e1b20: the figure's army has its +0x6a lowered to 10; the answer is what the test put into the figure's record.
constexpr u32 kLitStatFn = 0x4e1b20, kStatAnswer = 0x170;
inline int __cdecl FakeStat(int figure, int item)
{
    Record(kLitStatFn, 0, static_cast<u32>(figure), static_cast<u32>(item));
    const u32 army = static_cast<u32>(static_cast<s16>(FigureNow<u16>(static_cast<u32>(figure), 0x60)));
    if (army != 0 && ArmyNow<u8>(army, 0x69) == 0 && ArmyNow<u8>(army, 0x6a) >= 0x0b) {
        ArmyNow<u8>(army, 0x6a) = 0x0a;
    }
    return static_cast<int>(FigureNow<u32>(static_cast<u32>(figure), kStatAnswer));
}

} // namespace moved_test
