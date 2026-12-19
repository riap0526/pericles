// The game with larger tables: loading, saving and two arrays on the stack (larger_tables.h).
#include "games/zeus/larger_tables.h"

#include "core/diag/guard.h"
#include "core/log.h"
#include "core/ui/notice.h"
#include "games/zeus/limit_shift.h"
#include "games/zeus/limit_tables.h"
#include "games/zeus/save_svx.h"

#include <cstring>
#include <initializer_list>

namespace zeus::larger_tables {
namespace {

// save_load(file, only the first blocks, ?, ?), __cdecl: mov esi, [esp + 0x54] (the second argument); neg esi; sbb ...
const Site kLoadBlocks{"save_load before its blocks", 0x50d723, {0x8b, 0x74, 0x24, 0x54, 0xf7, 0xde, 0x1b, 0xf6}};
// save_game_write(path, with the parent city), __cdecl, ret: mov eax, 0x7a160; call (the stack probe). Returns 1 also
// when the file cannot be opened (0x50e3b0, after its message).
const Site kSaveWrite{"save_game_write", 0x50e2c0, {0xb8, 0x60, 0xa1, 0x07, 0x00, 0xe8, 0x06, 0xda}};
// mov [ebx], edi; inc esi; add ebx, 4; then (0x4c59ff) mov eax, [0x91ebf8]: one agora stall's number into an array
// of 4000 on the stack; esi counts them. No jump of the function goes into these six bytes.
const Site kStallStore{"agora stalls: one more", 0x4c59f9, {0x89, 0x3b, 0x46, 0x83, 0xc3, 0x04, 0xa1, 0xf8}};
constexpr DWORD kStallNext = 0x4c59ff;
// (x, y, the candidates' tiles, their costs, how many), __cdecl, ret: copies them into 4000 x 16 bytes on the stack.
const Site kNearest{"routing to the nearest of many", 0x58aad0, {0xb8, 0x10, 0xfa, 0x00, 0x00, 0xe8, 0xf6, 0x11}};
constexpr int kStackRecords = 4000;

// building_create(kind, x, y, how many numbers in a row, a number or 0), __cdecl, ret (0x49442c, 0x494441): the number or
// 0. mov ecx, [esp + 0x14]; push ebx; push ebp; push esi; test ...
const Site kBuildingCreate{"building_create", 0x493e70, {0x8b, 0x4c, 0x24, 0x14, 0x53, 0x55, 0x56, 0x85}};
// Clears the buildings, the figures and the routes (and more) for a new city: one argument, __cdecl, ret. push ebx;
// push esi; xor ebx, ebx; push edi; mov [0xf2a6dc], bl.
const Site kNewCity{"the city cleared for a new one", 0x5b0990, {0x53, 0x56, 0x33, 0xdb, 0x57, 0x88, 0x1d, 0xdc}};

// In building_create's search for several free numbers in a row: the first one is free, esi is the number after the
// last one needed. lea ecx, [ebx + 0x118] (6 bytes), then the loop over the others (0x493f8f); no jump goes into it. The
// search goes on with the next number at 0x493fbf.
const Site kRowOfNumbers{"building_create: several in a row", 0x493f89, {0x8d, 0x8b, 0x18, 0x01, 0x00, 0x00, 0x80, 0x39}};
constexpr DWORD kRowRefused = 0x493fbf;

// figure_route_slot(figure, &route number), __cdecl, ret; al: a route was found (the number in *route). Hands out the
// route numbers. mov eax, [esp + 4]; push ebx; xor ebx, ebx; push ebp.
const Site kRouteSlot{"figure_route_slot", 0x4cc650, {0x8b, 0x44, 0x24, 0x04, 0x53, 0x33, 0xdb, 0x55}};

// building_highest_id_ever: the game raises it now and then, not with every building, so it misses one that is gone
// again by then; it is in the save, so it also knows of earlier play.
const Var<int> kHighestBuildingEver{0x91ebf4};
constexpr DWORD kBuildingState = 0, kFigureState = 0xe;

core::diag::Feature g_loadFeature{"larger tables: the extra records cleared on loading (games/zeus/larger_tables)"};
core::diag::Feature g_saveFeature{"larger tables: no save of a larger city (games/zeus/larger_tables)"};
core::diag::Feature g_checkFeature{"larger tables: the check after a recorded tick (games/zeus/larger_tables)"};

using SaveWrite_fn = int(__cdecl *)(const char *, int);
using Nearest_fn = int(__cdecl *)(int, int, int *, int *, int);
using BuildingCreate_fn = int(__cdecl *)(int, int, int, int, int);
using NewCity_fn = int(__cdecl *)(int);
using RouteSlot_fn = int(__cdecl *)(int, int *);
SaveWrite_fn o_SaveWrite;
Nearest_fn o_Nearest;
BuildingCreate_fn o_BuildingCreate;
NewCity_fn o_NewCity;
RouteSlot_fn o_RouteSlot;

// An extra building, figure or route was made in this city, or it was read from a larger city's save: it is saved as
// one from now on (games/zeus/save_svx), even when every extra record is empty again, because some record may still
// hold such a number.
bool g_extraMade = false;
long g_checks = 0;
bool g_usedLogged = false, g_bytesLogged = false;

const core::site::LimitTable *const kTables[] = {&kBuildingTable, &kBuildingListTable, &kFigureTable, &kRouteTable,
                                                 &kRouteOwnerTable};

// first: the table's record 0, in the game or (the check after a tick) as the shift test renumbers it back.
int InUse(const core::site::LimitTable &t, DWORD state, int width, const unsigned char *first)
{
    const DWORD count = t.Count();
    int n = 0;
    for (DWORD i = t.count; i < count; ++i) {
        const unsigned char *s = first + i * t.size + state;
        n += s[0] != 0 || (width == 2 && s[1] != 0);
    }
    return n;
}

// copy: the tables as the shift test renumbers them back (limit_shift::Records; the game's own when it is off).
Extra CountIn(bool copy)
{
    const auto first = [copy](const core::site::LimitTable &t) {
        return copy ? zeus::limit_shift::Records(t) : At<const unsigned char>(t);
    };
    return {InUse(kBuildingTable, kBuildingState, 1, first(kBuildingTable)),
            InUse(kFigureTable, kFigureState, 1, first(kFigureTable)),
            InUse(kRouteOwnerTable, 0, 2, first(kRouteOwnerTable))};
}

void ClearBody(void *)
{
    // Not through Count(): with the larger layout and the game's own counts there are no extra records to clear.
    for (const core::site::LimitTable *t : kTables) {
        std::memset(At<unsigned char>(*t) + t->count * t->size, 0, (t->Count() - t->count) * t->size);
    }
    g_extraMade = false;
}

void ClearExtra()
{
    if (core::diag::Enabled(g_loadFeature)) {
        core::diag::Guarded(g_loadFeature, &ClearBody, nullptr);
    }
}

void TooLargeBody(void *p)
{
    *static_cast<bool *>(p) = g_extraMade || *kHighestBuildingEver >= static_cast<int>(kBuildingTable.count) ||
                              Count().Any();
}

void TickBody(void *)
{
    if (!g_usedLogged) {
        const Extra e = CountIn(true);
        if (e.Any()) {
            g_usedLogged = true;
            core_log("larger tables: extra records in use after %ld recorded ticks: buildings %d, figures %d, routes %d",
                     g_checks, e.buildings, e.figures, e.routes);
        }
    }
    if (!g_usedLogged && !g_bytesLogged && g_checks % 100 == 0) {
        for (const core::site::LimitTable *t : kTables) {
            const unsigned char *first = zeus::limit_shift::Records(*t);
            for (DWORD i = t->count * t->size, end = t->Count() * t->size; i < end; ++i) {
                if (first[i]) {
                    g_bytesLogged = true;
                    core_log("larger tables: a byte of an extra record that is not in use is not 0: table 0x%lx, record "
                             "%lu +0x%lx",
                             static_cast<unsigned long>(t->address), static_cast<unsigned long>(i / t->size),
                             static_cast<unsigned long>(i % t->size));
                    return;
                }
            }
        }
    }
    if (!g_usedLogged && !g_bytesLogged && g_checks % 2500 == 0) {
        core_log("larger tables: checked after %ld recorded ticks: no extra record in use, all their bytes 0", g_checks);
    }
}

int __cdecl BuildingCreate_detour(int kind, int x, int y, int inARow, int number)
{
    const int made = Original(o_BuildingCreate, kBuildingCreate)(kind, x, y, inARow, number);
    g_extraMade = g_extraMade || made >= static_cast<int>(kBuildingTable.count);
    return made;
}

int __cdecl NewCity_detour(int a)
{
    ClearExtra(); // the game clears what it has by its longer lengths; the building list and what we remember here
    return Original(o_NewCity, kNewCity)(a);
}

int __cdecl RouteSlot_detour(int figure, int *route)
{
    const int found = Original(o_RouteSlot, kRouteSlot)(figure, route);
    if ((found & 0xff) && route && *route >= static_cast<int>(kRouteTable.count)) {
        g_extraMade = true;
    }
    return found;
}

int __cdecl SaveWrite_detour(const char *path, int parent)
{
    const DWORD caller = GameAddress(__builtin_return_address(0));
    const Fit fit = Decide(parent);
    if (fit == Fit::Fits) {
        zeus::save_svx::BeforeGameSave(path);
        const int written = Original(o_SaveWrite, kSaveWrite)(path, parent);
        core_log("larger tables: \"%s\" saved (the game's own save)", path ? path : "");
        zeus::save_svx::AfterGameSave(path, caller, written);
        return written;
    }
    Extra e;
    core::diag::Guarded(g_checkFeature, [](void *p) { *static_cast<Extra *>(p) = Count(); }, &e);
    core_log("larger tables: \"%s\": the city has more than the game's save file holds or holds a number past it "
             "(extra buildings %d, figures %d, routes %d; extra numbers were made or read: %s; highest building "
             "number %d)%s",
             path ? path : "", e.buildings, e.figures, e.routes, g_extraMade ? "yes" : "no", *kHighestBuildingEver,
             fit == Fit::Larger ? "" : "; the check failed");
    if (fit == Fit::Larger) {
        return zeus::save_svx::Write(path, parent, caller, Original(o_SaveWrite, kSaveWrite));
    }
    core_log("larger tables: \"%s\" was not saved; a file of that name stays as it was", path ? path : "");
    core::ui::notice::Post(core::ui::notice::kGameNotSaved, true);
    return 1;
}

int __cdecl Nearest_detour(int x, int y, int *tiles, int *costs, int count)
{
    return Original(o_Nearest, kNearest)(x, y, tiles, costs, count > kStackRecords ? kStackRecords : count);
}

} // namespace
} // namespace zeus::larger_tables

extern "C" {
void *g_zeusLoadBlocks = nullptr;
void *g_zeusStallStore = nullptr, *g_zeusStallSkip = nullptr;
void *g_zeusRowOfNumbers = nullptr, *g_zeusRowRefused = nullptr;
int g_zeusBuildingCount = 0x7fffffff; // how many building records there are

__attribute__((used)) void zeus_load_blocks(int firstBlocksOnly)
{
    if (firstBlocksOnly == 0) {
        zeus::larger_tables::ClearExtra();
    }
}

// Every register and the flags kept; the function's second argument is at [esp + 0x54] there, 0x24 bytes higher after
// the two pushes.
__attribute__((naked)) void zeus_load_blocks_detour(void)
{
    __asm__ volatile("pushal\n\t"
                     "pushfl\n\t"
                     "pushl 0x78(%esp)\n\t"
                     "call _zeus_load_blocks\n\t"
                     "addl $4, %esp\n\t"
                     "popfl\n\t"
                     "popal\n\t"
                     "jmp *_g_zeusLoadBlocks\n\t");
}

// esi: how many are stored already. The flags are not used by what follows (a mov, then inc, add and cmp).
__attribute__((naked)) void zeus_stall_store_detour(void)
{
    __asm__ volatile("cmpl $4000, %esi\n\t"
                     "jge 1f\n\t"
                     "jmp *_g_zeusStallStore\n\t"
                     "1:\n\t"
                     "jmp *_g_zeusStallSkip\n\t");
}

// The flags are not used by what follows either way (lea and cmp; mov and add).
__attribute__((naked)) void zeus_row_of_numbers_detour(void)
{
    __asm__ volatile("cmpl _g_zeusBuildingCount, %esi\n\t"
                     "jg 1f\n\t"
                     "jmp *_g_zeusRowOfNumbers\n\t"
                     "1:\n\t"
                     "jmp *_g_zeusRowRefused\n\t");
}
}

namespace zeus::larger_tables {

bool SitesMatch()
{
    for (const Site *s : {&kLoadBlocks, &kSaveWrite, &kStallStore, &kNearest, &kBuildingCreate, &kNewCity, &kRowOfNumbers,
                          &kRouteSlot}) {
        if (!Matches(*s)) {
            core_log("larger tables: %s at 0x%lx does not match the known Zeus.exe", s->name,
                     static_cast<unsigned long>(s->address));
            return false;
        }
    }
    return zeus::save_svx::SitesMatch();
}

void Attach()
{
    g_zeusStallSkip = reinterpret_cast<void *>(kStallNext + g_imageShift);
    bool ok = core_hook_install(kLoadBlocks.name, reinterpret_cast<void *>(kLoadBlocks.address),
                                reinterpret_cast<void *>(&zeus_load_blocks_detour), &g_zeusLoadBlocks) != 0;
    ok = core_hook_install(kStallStore.name, reinterpret_cast<void *>(kStallStore.address),
                           reinterpret_cast<void *>(&zeus_stall_store_detour), &g_zeusStallStore) != 0 && ok;
    if (kBuildingTable.Count() > kBuildingTable.count) { // not with only the layout: that is the original's search
        g_zeusRowRefused = reinterpret_cast<void *>(kRowRefused + g_imageShift);
        g_zeusBuildingCount = static_cast<int>(kBuildingTable.Count());
        ok = core_hook_install(kRowOfNumbers.name, reinterpret_cast<void *>(kRowOfNumbers.address),
                               reinterpret_cast<void *>(&zeus_row_of_numbers_detour), &g_zeusRowOfNumbers) != 0 && ok;
    }
    ok = Install(kNearest, &Nearest_detour, o_Nearest) && ok;
    ok = Install(kBuildingCreate, &BuildingCreate_detour, o_BuildingCreate) && ok;
    ok = Install(kNewCity, &NewCity_detour, o_NewCity) && ok;
    ok = Install(kRouteSlot, &RouteSlot_detour, o_RouteSlot) && ok;
    ok = zeus::save_svx::Attach() && ok; // reading .svx before anything can write one
    ok = Install(kSaveWrite, &SaveWrite_detour, o_SaveWrite) && ok;
    if (!ok) {
        const BYTE never[] = {0xb8, 1, 0, 0, 0, 0xc3}; // mov eax, 1; ret
        const bool patched = core::site::PatchCode(kSaveWrite.address, never, sizeof(never));
        core_log("larger tables: a hook could not be installed: this run %s", patched ? "never saves a game"
                                                                                       : "must not be used to save a game");
        return;
    }
    core_log("larger tables: loading clears the extra records, a city that needs them is not saved, two arrays on the "
             "stack take at most %d, a building of many parts gets its numbers within the table",
             kStackRecords);
}

Extra Count()
{
    return CountIn(false);
}

void ExtraFigureMade()
{
    g_extraMade = true;
}

bool TooLargeToSave()
{
    return Decide(0) != Fit::Fits;
}

Fit Decide(int parent)
{
    bool tooLarge = true;
    if (!core::diag::Enabled(g_saveFeature) || !core::diag::Guarded(g_saveFeature, &TooLargeBody, &tooLarge)) {
        return Fit::Unknown; // the check faulted, now or before
    }
    if (tooLarge) {
        return Fit::Larger;
    }
    // A colony carries its parent city's file; one in the larger format must not be cut to the game's 500,000 bytes.
    return zeus::save_svx::TakesParent(parent) && zeus::save_svx::ParentIsOurs() ? Fit::Larger : Fit::Fits;
}

void MarkLarger()
{
    g_extraMade = true;
}

void TickCheck()
{
    ++g_checks;
    if (core::diag::Enabled(g_checkFeature)) {
        core::diag::Guarded(g_checkFeature, &TickBody, nullptr);
    }
}

void SetStoreForTest(void *next, void *skip)
{
    g_zeusStallStore = next;
    g_zeusStallSkip = skip;
}

void SetRowForTest(void *next, void *refused)
{
    g_zeusRowOfNumbers = next;
    g_zeusRowRefused = refused;
    g_zeusBuildingCount = static_cast<int>(kBuildingTable.Count());
}

void SetLoadForTest(void *next)
{
    g_zeusLoadBlocks = next;
}

const Detour *Detours(int *count)
{
    static const Detour kDetours[] = {
        {&kLoadBlocks, reinterpret_cast<void *>(&zeus_load_blocks_detour)},
        {&kSaveWrite, reinterpret_cast<void *>(&SaveWrite_detour)},
        {&kStallStore, reinterpret_cast<void *>(&zeus_stall_store_detour)},
        {&kNearest, reinterpret_cast<void *>(&Nearest_detour)},
        {&kBuildingCreate, reinterpret_cast<void *>(&BuildingCreate_detour)},
        {&kRowOfNumbers, reinterpret_cast<void *>(&zeus_row_of_numbers_detour)},
        {&kNewCity, reinterpret_cast<void *>(&NewCity_detour)},
        {&kRouteSlot, reinterpret_cast<void *>(&RouteSlot_detour)},
    };
    *count = static_cast<int>(sizeof(kDetours) / sizeof(kDetours[0]));
    return kDetours;
}

} // namespace zeus::larger_tables
