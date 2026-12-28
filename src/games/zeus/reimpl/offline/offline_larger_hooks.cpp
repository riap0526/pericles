// The larger tables' hooks for the offline comparison (offline_larger_hooks.h).
// Zeus.exe 2.1.4.0, SHA-256 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57.
//
// The hooks are the ones the game runs with (games/zeus/people_room, games/zeus/larger_tables): the same functions,
// led to from the game's entries by the comparison. What is added here only counts how often each did something else
// than hand the call on, from what it was given and gave back.
//
// The probes run each hook and the game's function behind it twice from the same state. Their states are given as they
// are, not renumbered: a city whose own 1,999 figures and 999 routes are taken and which goes on past them, as a
// player's game has it. (Renumbered, the game's own numbers are free, and the hooks that hand numbers out and take them
// back are not installed in the shift test at all.)
#include "games/zeus/reimpl/offline/offline_larger_hooks.h"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <iterator>

#include "games/zeus/larger_tables.h"
#include "games/zeus/limit_tables.h"
#include "games/zeus/people_room.h"

namespace zeus::reimpl::offline {

using core::reimpl::Cdecl;
using core::reimpl::Region;
using core::reimpl::offline::Feed;
using core::reimpl::offline::HookProbe;
using core::reimpl::offline::Input;
using core::reimpl::offline::LargerHook;

namespace {

using u8 = std::uint8_t;
using s16 = std::int16_t;
using u16 = std::uint16_t;
using s32 = std::int32_t;
using u32 = std::uint32_t;

constexpr DWORD kCreate = 0x4d9fd0, kDelete = 0x4da250, kRouteSlot = 0x4cc650, kNearest = 0x58aad0;

// The figure record's fields used here.
constexpr DWORD kNextOnTile = 8, kKind = 0xa, kState = 0xe, kTile = 0x20, kRoute = 0x3a, kTarget = 0x82;
constexpr DWORD kRing = 0xdbb84c, kRingHead = 0xdbb840, kRingTail = 0xdbb844, kRingCount = 0xdbb848;
constexpr DWORD kHighestEver = 0xdbb838, kHighest = 0xdbb83c;
constexpr int kRingSize = 1999;
constexpr int kLastKind = 0x4e; // the last row of the table of kinds (0x6396b0, 40 bytes each)
constexpr DWORD kTileFigures = 0xd0d878, kMapFirst = 0xda2f80;
constexpr int kRow = 228, kTiles = kRow * kRow;
constexpr DWORD kPassable = 0x105fe40; // a word a tile; the search goes on over tiles with a bit of 0x10c

// What the hook of the function that makes a figure writes and the function itself does not: a number past the game's
// own is put into the empty ring for the function to take. (Deleting a figure writes both places by itself.)
constexpr Region kCreateExtra[] = {{kRingTail, 4}, {kRing, kRingSize * 4}};

template <typename F> struct Behind {
    F detour = nullptr;
    long otherWay = 0;
};
Behind<void(__cdecl *)(int)> g_delete;
Behind<int(__cdecl *)(int, int *)> g_routeSlot;
Behind<int(__cdecl *)(int, int, int *, int *, int)> g_nearest;

void __cdecl CountedDelete(int number)
{
    g_delete.otherWay += number >= static_cast<int>(kFigureTable.count);
    g_delete.detour(number);
}
int __cdecl CountedRouteSlot(int figure, int *route)
{
    const int found = g_routeSlot.detour(figure, route);
    g_routeSlot.otherWay += (found & 0xff) != 0 && *route >= static_cast<int>(kRouteTable.count);
    return found;
}
int __cdecl CountedNearest(int x, int y, int *tiles, int *costs, int count)
{
    g_nearest.otherWay += count > 4000;
    return g_nearest.detour(x, y, tiles, costs, count);
}

struct Hooks {
    LargerHook all[4];
    int count = 0;
    Hooks()
    {
        int people = 0, tables = 0;
        const Lead *p = people_room::Leads(&people), *t = larger_tables::Leads(&tables);
        for (int i = 0; i < people + tables; ++i) {
            const Lead &l = i < people ? p[i] : t[i - people];
            LargerHook h{l.site->name, l.site->address, l.site->expect, nullptr, l.original, nullptr, false};
            if (l.site->address == kCreate) {
                h.detour = l.detour;
                h.otherWay = &people_room::ExtraNumbers;
                h.needed = true;
                h.marks = kCreateExtra;
                h.markCount = static_cast<int>(std::size(kCreateExtra));
            }
            else if (l.site->address == kDelete) {
                g_delete.detour = reinterpret_cast<void(__cdecl *)(int)>(l.detour);
                h.detour = reinterpret_cast<const void *>(&CountedDelete);
                h.otherWay = [] { return g_delete.otherWay; };
                h.marks = kCreateExtra;
                h.markCount = static_cast<int>(std::size(kCreateExtra));
            }
            else if (l.site->address == kRouteSlot) {
                g_routeSlot.detour = reinterpret_cast<int(__cdecl *)(int, int *)>(l.detour);
                h.detour = reinterpret_cast<const void *>(&CountedRouteSlot);
                h.otherWay = [] { return g_routeSlot.otherWay; };
            }
            else if (l.site->address == kNearest) {
                g_nearest.detour = reinterpret_cast<int(__cdecl *)(int, int, int *, int *, int)>(l.detour);
                h.detour = reinterpret_cast<const void *>(&CountedNearest);
                h.otherWay = [] { return g_nearest.otherWay; };
            }
            if (count < static_cast<int>(std::size(all))) {
                all[count++] = h; // (one this file does not know has no count and is refused)
            }
        }
    }
};
const Hooks &TheHooks()
{
    static const Hooks hooks;
    return hooks;
}

template <typename T> void Put(Feed &f, DWORD address, T value)
{
    std::memcpy(f.At<u8>(address), &value, sizeof value);
    f.Commit(address, sizeof value);
}

int FigureCount()
{
    return static_cast<int>(kFigureTable.Count());
}
DWORD FigureAt(int n)
{
    return kFigureTable.Start() + static_cast<DWORD>(n) * kFigureTable.size;
}
template <typename T> void PutFigure(Feed &f, int n, DWORD field, T value)
{
    Put(f, FigureAt(n) + field, value);
}

// The figures of a city that has all of its own 1,999 and more: how the records past them are taken.
enum class Past { kNone, kFirst, kSome, kAll };
void Figures(Feed &f, Past past)
{
    const int count = FigureCount();
    u8 *first = f.At<u8>(FigureAt(0));
    std::memset(first, 0, static_cast<size_t>(count) * kFigureTable.size);
    const int upTo = static_cast<int>(kFigureTable.count) + (past == Past::kFirst ? f.Rnd(1, 300) : 0);
    for (int n = 1; n < count; ++n) {
        const bool taken = n < upTo || past == Past::kAll || (past == Past::kSome && f.Rnd(0, 1));
        if (!taken) {
            continue;
        }
        u8 *r = first + static_cast<size_t>(n) * kFigureTable.size;
        r[kState] = f.Rnd(0, 15) ? 1 : 2;
        r[kKind] = static_cast<u8>(f.Rnd(1, 4));
        const s32 tile = f.Rnd(0, kTiles - 1);
        std::memcpy(r + kTile, &tile, sizeof tile);
    }
    f.Commit(FigureAt(0), static_cast<DWORD>(count) * kFigureTable.size);
}

void Ring(Feed &f, int head, int count)
{
    for (int k = 0; k < kRingSize; ++k) {
        const s32 number = f.Rnd(1, kRingSize);
        std::memcpy(f.At<u8>(kRing + static_cast<DWORD>(k) * 4), &number, sizeof number);
    }
    f.Commit(kRing, kRingSize * 4);
    Put<s32>(f, kRingHead, head);
    Put<s32>(f, kRingTail, (head + count) % kRingSize);
    Put<s32>(f, kRingCount, count);
}

void CreateInputs(Feed &f)
{
    for (int i = 0; i < 400 * f.Scale(); ++i) {
        if (i % 20 == 0) {
            f.Reset();
            Figures(f, static_cast<Past>(i / 20 % 4));
            for (int t = 0; t < kTiles; ++t) {
                const u32 terrain = f.Rnd(0, 9) ? 0u : f.Bits();
                std::memcpy(f.At<u8>(0xcce128 + static_cast<DWORD>(t) * 4), &terrain, sizeof terrain);
            }
            f.Commit(0xcce128, kTiles * 4);
            Put<u8>(f, 0x7cbdc8, static_cast<u8>(i / 20 % 2));
        }
        const int head = i % 7 == 0 ? kRingSize - 1 : f.Rnd(0, kRingSize - 1);
        const bool empty = i % 4 != 0;
        Ring(f, head, empty ? 0 : f.Rnd(1, kRingSize - 1));
        if (!empty) { // the number at the head is a free one
            const int n = f.Rnd(1, kRingSize);
            PutFigure<u8>(f, n, kState, 0);
            Put<s32>(f, kRing + static_cast<DWORD>(head) * 4, n);
        }
        Put<s32>(f, 0x8f9858, i % 11 == 0 ? 99 : f.Rnd(0, 99));  // the next trader record
        Put<s32>(f, 0xf13624, i % 13 == 0 ? 99 : f.Rnd(0, 99));  // the next place in the list of random numbers
        Put<s32>(f, 0xda2f88, 2 * f.Rnd(0, 3));                  // the way the map is turned
        Put<s32>(f, kHighest, f.Rnd(1, FigureCount() - 1));
        Put<s32>(f, kHighestEver, f.Rnd(1, FigureCount() - 1));
        const int x = f.Rnd(0, kRow - 1), y = f.Rnd(0, kRow - 1), tile = y * kRow + x;
        // Now and then somebody stands there already (one of the city's own).
        const s16 there = static_cast<s16>(f.Rnd(0, 3) ? 0 : f.Rnd(1, kRingSize));
        Put<s16>(f, kTileFigures + static_cast<DWORD>(tile) * 2, there);
        if (there) {
            PutFigure<s32>(f, there, kTile, tile);
        }
        Input in;
        in.args[0] = f.Rnd(0, 8);
        in.args[1] = i % 5 == 0 ? 0x13 + f.Rnd(0, 1) : f.Rnd(1, kLastKind);
        in.args[2] = x;
        in.args[3] = y;
        in.args[4] = f.Rnd(0, 8);
        in.args[5] = f.Rnd(0, 1);
        in.asItIs = true;
        f.Compare(in);
    }
}

void DeleteInputs(Feed &f)
{
    for (int i = 0; i < 400 * f.Scale(); ++i) {
        if (i % 20 == 0) {
            f.Reset();
            Figures(f, i / 20 % 2 ? Past::kSome : Past::kAll);
        }
        const bool extra = i % 4 != 0;
        const int n = extra ? f.Rnd(static_cast<int>(kFigureTable.count), FigureCount() - 1) : f.Rnd(1, kRingSize);
        // A number past the game's own comes back to a ring in any state, full included; one of its own to a ring with
        // room.
        Ring(f, i % 7 == 0 ? kRingSize - 1 : f.Rnd(0, kRingSize - 1),
             i % 3 == 0 ? 0 : f.Rnd(1, extra ? kRingSize : kRingSize - 1));
        const int tile = f.Rnd(0, kTiles - 1);
        PutFigure<u8>(f, n, kState, static_cast<u8>(f.Rnd(1, 2)));
        PutFigure<u8>(f, n, kKind, static_cast<u8>(f.Rnd(1, kLastKind)));
        PutFigure<s32>(f, n, kTile, tile);
        PutFigure<s16>(f, n, kNextOnTile, 0);
        PutFigure<u32>(f, n, 0x10c, f.Rnd(0, 1) ? 2u : 0u); // somebody may be after it
        PutFigure<s16>(f, n, 0x5a, static_cast<s16>(f.Rnd(0, 1) ? f.Rnd(1, 3999) : 0));
        for (int k = 0; k < 3; ++k) {
            PutFigure<s16>(f, f.Rnd(1, FigureCount() - 1), kTarget, static_cast<s16>(n));
        }
        Put<s16>(f, kTileFigures + static_cast<DWORD>(tile) * 2, static_cast<s16>(f.Rnd(0, 3) ? n : 0));
        Put<s32>(f, kHighest, f.Rnd(0, 1) ? n : f.Rnd(1, FigureCount() - 1));
        Input in;
        in.args[0] = n;
        in.asItIs = true;
        f.Compare(in);
    }
}

void RouteSlotInputs(Feed &f)
{
    const DWORD route = f.Scratch(16);
    const int routes = static_cast<int>(kRouteTable.Count());
    if (!route) {
        return; // (the run then says that it compared nothing)
    }
    int taken = 0;
    for (int i = 0; i < 400 * f.Scale(); ++i) {
        if (i % 10 == 0) {
            // The first so many routes taken, each by a living figure that has it; up to all of them.
            f.Reset();
            Figures(f, Past::kAll);
            const int kind = i / 10 % 5;
            taken = kind == 0   ? f.Rnd(0, 998)
                    : kind == 1 ? 999
                    : kind == 2 ? 1000
                    : kind == 3 ? f.Rnd(1001, routes - 2)
                                : routes - 1;
            for (int r = 1; r < routes; ++r) {
                const s16 owner = static_cast<s16>(r <= taken ? r : 0);
                std::memcpy(f.At<u8>(kRouteOwnerTable.Start() + static_cast<DWORD>(r) * 2), &owner, sizeof owner);
                if (owner) {
                    const s16 own = static_cast<s16>(r);
                    u8 *record = f.At<u8>(FigureAt(owner));
                    std::memcpy(record + kRoute, &own, sizeof own);
                    record[kState] = 1;
                }
            }
            f.Commit(kRouteOwnerTable.Start(), static_cast<DWORD>(routes) * 2);
            f.Commit(FigureAt(0), static_cast<DWORD>(FigureCount()) * kFigureTable.size);
        }
        const int way = f.Rnd(0, 5);
        int figure = f.Rnd(4001, FigureCount() - 1); // one without a route
        if (taken > 0 && way == 0) {
            figure = f.Rnd(1, taken); // one that has its route still
        }
        else if (taken > 0 && way == 1) {
            PutFigure<s16>(f, figure, kRoute, static_cast<s16>(f.Rnd(1, taken))); // one whose route is another's
        }
        else if (taken > 0 && way == 2) {
            PutFigure<u8>(f, f.Rnd(1, taken), kState, 2); // a route whose figure is gone
        }
        Put<s32>(f, route, f.Rnd(-5, 5000));
        Input in;
        in.args[0] = figure;
        in.args[1] = static_cast<s32>(route);
        in.buffers[0] = {route, 4};
        in.bufferCount = 1;
        in.asItIs = true;
        f.Compare(in);
    }
}

void NearestInputs(Feed &f)
{
    constexpr int kMost = 5000;
    const DWORD tiles = f.Scratch(kMost * 4), costs = f.Scratch(kMost * 4);
    if (!tiles || !costs) {
        return;
    }
    for (int i = 0; i < 200 * f.Scale(); ++i) {
        if (i % 20 == 0) {
            f.Reset();
            // Roads and what else can be walked on, the map's edge closed.
            const int open = i / 20 % 3 == 0 ? 95 : f.Rnd(55, 90);
            for (int t = 0; t < kTiles; ++t) {
                const int x = t % kRow, y = t / kRow;
                const bool inside = x > 1 && x < kRow - 2 && y > 1 && y < kRow - 2;
                const u16 pass = inside && f.Rnd(0, 99) < open ? static_cast<u16>(f.Rnd(0, 1) ? 4 : 0x100) : u16{0};
                std::memcpy(f.At<u8>(kPassable + static_cast<DWORD>(t) * 2), &pass, sizeof pass);
            }
            f.Commit(kPassable, kTiles * 2);
        }
        const int kind = i % 6;
        const int count = kind == 0   ? 4001
                          : kind == 1 ? f.Rnd(4001, kMost)
                          : kind == 2 ? 4000
                          : kind == 3 ? f.Rnd(3000, 3999)
                                      : f.Rnd(0, 60);
        // More candidates than are looked at: the ones left out are the nearest and the cheapest, so that a search
        // that took them would end elsewhere.
        const int x = f.Rnd(20, kRow - 21), y = f.Rnd(20, kRow - 21);
        for (int k = 0; k < kMost; ++k) {
            const bool beyond = k >= 4000;
            const s32 tile = beyond ? (y + f.Rnd(-3, 3)) * kRow + x + f.Rnd(-3, 3) : f.Rnd(0, kTiles - 1);
            const s32 cost = beyond ? 0 : f.Rnd(1, 400);
            std::memcpy(f.At<u8>(tiles + static_cast<DWORD>(k) * 4), &tile, sizeof tile);
            std::memcpy(f.At<u8>(costs + static_cast<DWORD>(k) * 4), &cost, sizeof cost);
        }
        f.Commit(tiles, kMost * 4);
        f.Commit(costs, kMost * 4);
        Input in;
        in.args[0] = x;
        in.args[1] = y;
        in.args[2] = static_cast<s32>(tiles);
        in.args[3] = static_cast<s32>(costs);
        in.args[4] = count;
        in.buffers[0] = {tiles, kMost * 4};
        in.buffers[1] = {costs, kMost * 4};
        in.bufferCount = 2;
        in.asItIs = true;
        f.Compare(in);
    }
}

constexpr Region Whole(const core::site::LimitTable &t)
{
    return Region(t.address, t.size, t.size, t.count);
}

// What the hooked functions write: the game's own (their instructions and those of what they call), then what the hook
// writes besides.
constexpr Region kCreateWrites[] = {
    Whole(kFigureTable),
    {kHighestEver, 4},
    {kHighest, 4},
    {kRingHead, 4},
    {kRingCount, 4},
    {0xef57f0, 4},           // the next sequence number
    {0xf13624, 0x1c4},       // the random numbers' state
    {kTileFigures, kTiles * 2},
    {0x8f9858, 8 + 100 * 88}, // the traders' records, given to kinds 0x13 and 0x14 in turn
    {0xfeb084, 4}, {0xfeb0c8, 4}, // the counts of two groups of kinds
    {0xef5800, 0x5bc},       // the counter of each kind that takes turns
    kCreateExtra[0], kCreateExtra[1],
};
constexpr Region kDeleteWrites[] = {
    Whole(kFigureTable), Whole(kBuildingTable), Whole(kRouteOwnerTable), Whole(kArmyTable),
    {kHighest, 4},       {kRingTail, 4},        {kRingCount, 4},         {kRing, kRingSize * 4},
    {0xf13958, 8},       {0xfe6a5c, 1},         {0xfe6a7c, 4},           {0xfe9174, 2},
    {0xfeb084, 4},       {0xfeb0c8, 4},         {0xfeb0e8, 8},
    {0xfeb3e8, 8},       {0x8fbac0, 0x23c, 0x23c, 22}, // the world's cities
    {kTileFigures, kTiles * 2},
    {0xf0e4e8, 4, 0x1c, 8},
};
constexpr Region kRouteSlotWrites[] = {
    Region(kFigureTable.address + kRoute, 2, kFigureTable.size, kFigureTable.count),
    Whole(kRouteOwnerTable),
};
constexpr Region kNearestWrites[] = {
    {0x102d1c4, 4}, {0x102d1f4, 12}, {0x1079460, 0xcb10 * 4}, {0x10ac0a0, 0xcb10 * 4}, {0x10df2c0, 4},
};

struct Probes {
    HookProbe all[4];
    int count = 0;
    Probes()
    {
        const Hooks &h = TheHooks();
        for (int i = 0; i < h.count; ++i) {
            const char *name = h.all[i].name;
            switch (h.all[i].address) {
            case kCreate:
                all[count++] = {name, Cdecl(6), kCreateWrites, std::size(kCreateWrites), &CreateInputs, {name, -1, 0, 0}};
                break;
            case kDelete:
                all[count++] = {name, Cdecl(1), kDeleteWrites, std::size(kDeleteWrites), &DeleteInputs, {name, -1, 0, 0}};
                break;
            case kRouteSlot:
                all[count++] = {name, Cdecl(2), kRouteSlotWrites, std::size(kRouteSlotWrites), &RouteSlotInputs,
                                {name, -1, 0, 0}};
                break;
            case kNearest:
                all[count++] = {name, Cdecl(5), kNearestWrites, std::size(kNearestWrites), &NearestInputs,
                                {name, -1, 0, 0}};
                break;
            }
        }
    }
};

} // namespace

const LargerHook *LargerHooks(int *count)
{
    *count = TheHooks().count;
    return TheHooks().all;
}

const HookProbe *HookProbes(int *count)
{
    static const Probes probes;
    *count = probes.count;
    return probes.all;
}

bool LargerHooksHold(std::string *why)
{
    if (!people_room::ExtraHolds()) {
        *why = "the numbers past the game's own were switched off after a fault (games/zeus/people_room)";
        return false;
    }
    return true;
}

void EmptyFigureRing(Feed &f, int head)
{
    Put<s32>(f, kRingHead, head);
    Put<s32>(f, kRingTail, head);
    Put<s32>(f, kRingCount, 0);
}

} // namespace zeus::reimpl::offline
