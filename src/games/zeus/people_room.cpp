// The held figure records freed when a city is loaded (people_room.h).
#include "games/zeus/people_room.h"

#include <cstring>
#include <cwchar>

#include "core/diag/autorun.h"
#include "core/diag/guard.h"
#include "core/log.h"
#include "games/zeus/larger_tables.h"
#include "games/zeus/limit_shift.h"
#include "games/zeus/limit_tables.h"

namespace zeus::people_room {
namespace {

// figure_free_list_rebuild (Zeus.exe 2.1.4.0): push ebx; push esi; xor ebx, ebx; push edi; mov [0xdbb848], ebx.
// 0xdbb848 (the free list's count) is not in a moved table, so these bytes stay as they are when tables move.
const Site kRebuild{"figure_free_list_rebuild", 0x4d9f40, {0x53, 0x56, 0x33, 0xdb, 0x57, 0x89, 0x1d, 0x48}};

constexpr int kKind = 0xa;      // byte
constexpr int kState = 0xe;     // byte: 0 free, 1 in use, 2 to be removed
constexpr int kTarget = 0x82;   // short: another figure's number (cleared by figure_delete through 0x4e32c0)
constexpr int kMaxCount = 8192; // the most records FreeHeld takes

constexpr const wchar_t *kRunVariable = L"IMPRESSIONS_PEOPLE_ROOM";

core::diag::Feature g_feature{"room for people (games/zeus/people_room)"};

void(__cdecl *o_Rebuild)() = nullptr;
// figure_create(6 arguments) -> the number or 0, and figure_delete(number): both __cdecl, ret (0x4da248, 0x4da9ee).
const Site kCreate{"figure_create", 0x4d9fd0, {0xa1, 0x48, 0xb8, 0xdb, 0x00, 0x53, 0x33, 0xdb}};
const Site kDelete{"figure_delete", 0x4da250, {0x8b, 0x44, 0x24, 0x04, 0x83, 0xec, 0x0c, 0x53}};
// What the rebuild calls for a figure in use: (number, 1), __cdecl (0x4d9f79 .. 0x4d9f83); and for kind 6: no arguments.
const Site kSoldierCount{"figure soldier count", 0x4e3420, {0x8b, 0x44, 0x24, 0x04, 0x33, 0xc9, 0x3b, 0xc1}};
const Site kKindCount{"figure kind 6 count", 0x410490, {0xa1, 0x08, 0x68, 0x66, 0x00, 0x40, 0xa3, 0x08}};
// The ring of free numbers 1 .. 1,999. The three variables are not in a moved table.
constexpr DWORD kRing = 0xdbb84c;
constexpr int kRingSize = 1999;
const Var<int> kRingHead{0xdbb840}, kRingTail{0xdbb844}, kRingCount{0xdbb848};

core::diag::Feature g_extraFeature{"figure numbers past 1,999 (games/zeus/people_room)"};
// Apart from the one above: a fault while handing numbers out must not end the taking back of those already out (they
// would fill the ring past its 1,999 places).
core::diag::Feature g_extraBackFeature{"figure numbers past 1,999 given back (games/zeus/people_room)"};
int(__cdecl *o_Create)(int, int, int, int, int, int) = nullptr;
void(__cdecl *o_Delete)(int) = nullptr;
long g_extraNumbers = 0;

bool g_reclaim = false;
const char *g_why = "not attached";

bool Held(const unsigned char *r, int stride)
{
    if (r[kState] != 2) {
        return false;
    }
    for (int i = 0; i < stride; ++i) {
        if (i != kState && r[i] != 0) {
            return false;
        }
    }
    return true;
}

struct Pass {
    bool free;
    Freed out;
};

void Body(void *p)
{
    Pass &pass = *static_cast<Pass *>(p);
    pass.out = FreeHeld(At<unsigned char>(kFigureTable), static_cast<int>(kFigureTable.Count()),
                        static_cast<int>(kFigureTable.size), pass.free);
}

volatile int &Ring(int at)
{
    return *At<volatile int>(kRing + static_cast<DWORD>(at) * 4);
}

// The ring is empty: the lowest free extra number into it, as if it had been put back last.
void FeedRing(void *)
{
    if (*kRingCount != 0) {
        return;
    }
    const unsigned char *first = At<const unsigned char>(kFigureTable);
    const DWORD count = kFigureTable.Count();
    DWORD n = kFigureTable.count;
    while (n < count && first[n * kFigureTable.size + kState] != 0) {
        ++n;
    }
    const int head = *kRingHead;
    if (n == count || head < 0 || head >= kRingSize) {
        return; // full: figure_create returns 0, as the original does with its 1,999
    }
    Ring(head) = static_cast<int>(n);
    *kRingTail = head + 1 < kRingSize ? head + 1 : 0;
    *kRingCount = 1;
    zeus::larger_tables::ExtraFigureMade();
    if (g_extraNumbers++ == 0) {
        core_log("zeus: figures: all 1,999 numbers of the original are in use: number %lu handed out (the original game "
                 "makes no figure here)",
                 static_cast<unsigned long>(n));
    }
}

int __cdecl Create_detour(int a, int b, int c, int d, int e, int f)
{
    if (core::diag::Enabled(g_extraFeature)) {
        core::diag::Guarded(g_extraFeature, &FeedRing, nullptr);
    }
    return Original(o_Create, kCreate)(a, b, c, d, e, f);
}

struct Deleted {
    int number, count, tail, slot;
};

void BeforeDelete(void *p)
{
    Deleted &d = *static_cast<Deleted *>(p);
    d.count = *kRingCount;
    d.tail = *kRingTail;
    if (d.tail >= 0 && d.tail < kRingSize) {
        d.slot = Ring(d.tail);
    }
}

void AfterDelete(void *p)
{
    const Deleted &d = *static_cast<Deleted *>(p);
    const int next = d.tail + 1 < kRingSize ? d.tail + 1 : 0;
    if (d.tail < 0 || d.tail >= kRingSize || *kRingCount != d.count + 1 || *kRingTail != next ||
        Ring(d.tail) != d.number) {
        // Not just this number put back: left as the game has it (the number is then handed out from the ring).
        core_log("zeus: figures: number %d stays in the ring after its figure was deleted (count %d, then %d)", d.number,
                 d.count, *kRingCount);
        return;
    }
    Ring(d.tail) = d.slot; // with a full ring this is the head's number
    *kRingTail = d.tail;
    *kRingCount = d.count;
}

void __cdecl Delete_detour(int number)
{
    Deleted d{number, 0, -1, 0};
    const bool extra = number >= static_cast<int>(kFigureTable.count) && core::diag::Enabled(g_extraBackFeature) &&
                       core::diag::Guarded(g_extraBackFeature, &BeforeDelete, &d);
    Original(o_Delete, kDelete)(number);
    if (extra) {
        core::diag::Guarded(g_extraBackFeature, &AfterDelete, &d);
    }
}

// After the game's own rebuild, for the records it does not know, in its order (from the last down).
void RebuildExtra(void *)
{
    const unsigned char *first = At<const unsigned char>(kFigureTable);
    for (DWORD n = kFigureTable.Count() - 1; n >= kFigureTable.count; --n) {
        const unsigned char *r = first + n * kFigureTable.size;
        if (r[kState] == 0 || r[kState] == 2) {
            continue;
        }
        zeus::larger_tables::ExtraFigureMade();
        Function<void(__cdecl *)(int, int)>(kSoldierCount)(static_cast<int>(n), 1);
        if (r[kKind] == 6) {
            Function<void(__cdecl *)()>(kKindCount)();
        }
    }
}

void __cdecl Rebuild_detour()
{
    Pass pass{g_reclaim, {}};
    if (core::diag::Enabled(g_feature)) {
        if (core::diag::Guarded(g_feature, &Body, &pass)) {
            if (pass.free) {
                core_log("zeus: people room: %d held figure records freed, %d references to them cleared",
                         pass.out.records, pass.out.references);
            }
            else {
                core_log("zeus: people room: %d held figure records kept (original)", pass.out.records);
            }
        }
        else {
            core_log("zeus: people room: the held figure records were not freed (a fault): the game's own rebuild");
        }
    }
    Original(o_Rebuild, kRebuild)();
    if (kFigureTable.Count() > kFigureTable.count && core::diag::Enabled(g_extraFeature)) {
        core::diag::Guarded(g_extraFeature, &RebuildExtra, nullptr);
    }
}

// The variable as a test runner gives it: "reclaim", "original" or "" (not set or other). A traced run pads every
// variable with spaces to one length (several hundred characters), so the buffer is large.
const wchar_t *RunAsks()
{
    constexpr DWORD kChars = 1024;
    static wchar_t v[kChars];
    const DWORD n = GetEnvironmentVariableW(kRunVariable, v, kChars);
    if (n == 0 || n >= kChars) {
        return L"";
    }
    std::size_t len = std::wcslen(v);
    while (len > 0 && v[len - 1] == L' ') {
        v[--len] = 0;
    }
    if (std::wcscmp(v, L"reclaim") == 0) {
        return L"reclaim";
    }
    return std::wcscmp(v, L"original") == 0 ? L"original" : L"";
}

void Choose(bool automatic)
{
    const wchar_t *asked = RunAsks();
    if (automatic) {
        g_reclaim = std::wcscmp(asked, L"reclaim") == 0;
        g_why = g_reclaim ? "an automatic run that asks for it" : "an automatic run: always original unless the run asks";
    }
    else if (std::wcscmp(asked, L"original") == 0) {
        // A game started by a script whose whole run is compared with another (both must be the original game).
        g_reclaim = false;
        g_why = "a game started by hand that asks for the original";
    }
    else {
        g_reclaim = true;
        g_why = "a game started by hand";
    }
}

} // namespace

Freed FreeHeld(unsigned char *table, int count, int stride, bool free)
{
    Freed f;
    if (count > kMaxCount) {
        count = kMaxCount;
    }
    static bool held[kMaxCount];
    std::memset(held, 0, sizeof(held));
    for (int n = 1; n < count; ++n) {
        unsigned char *r = table + n * stride;
        if (Held(r, stride)) {
            held[n] = true;
            ++f.records;
            if (free) {
                r[kState] = 0;
            }
        }
    }
    if (!free || f.records == 0) {
        return f;
    }
    // As 0x4e32c0 does for a deleted figure: every record from 1 up, empty ones included.
    for (int n = 1; n < count; ++n) {
        unsigned char *r = table + n * stride;
        short target;
        std::memcpy(&target, r + kTarget, sizeof(target));
        if (target > 0 && target < count && held[target]) {
            const short zero = 0;
            std::memcpy(r + kTarget, &zero, sizeof(zero));
            ++f.references;
        }
    }
    return f;
}

bool ChooseForTest(bool automatic)
{
    Choose(automatic);
    return g_reclaim;
}

void Attach()
{
    Choose(core::diag::autorun::Requested());
    if (!Matches(kRebuild)) {
        core::diag::Disable(g_feature, "figure_free_list_rebuild does not match");
        g_reclaim = false;
        core_log("zeus: people room: original (not installed: figure_free_list_rebuild does not match the known "
                 "Zeus.exe)");
        return;
    }
    if (!Install(kRebuild, &Rebuild_detour, o_Rebuild)) {
        core::diag::Disable(g_feature, "the hook could not be installed");
        g_reclaim = false;
        core_log("zeus: people room: original (not installed: the hook on figure_free_list_rebuild)");
        return;
    }
    core_log("zeus: people room: %s (%s)", g_reclaim ? "reclaim" : "original", g_why);
}

void AttachExtra()
{
    if (kFigureTable.Count() <= kFigureTable.count) {
        return;
    }
    if (zeus::limit_shift::On()) { // every number is past 1,999 there: the game's own ring hands them out
        core_log("zeus: figures: the shift test: the numbers past 1,999 are not handed out here");
        return;
    }
    // The delete hook first: a number from 2,000 up must never be handed out without it.
    if (!Matches(kCreate) || !Matches(kDelete) || !Matches(kSoldierCount) || !Matches(kKindCount) ||
        !Install(kDelete, &Delete_detour, o_Delete) || !Install(kCreate, &Create_detour, o_Create)) {
        core::diag::Disable(g_extraFeature, "a site does not match or a hook could not be installed");
        core_log("zeus: figures: at most 1,999, as in the original (the numbers past them are not handed out)");
        return;
    }
    core_log("zeus: figures: numbers from 2,000 to %lu are handed out when the original's are all in use",
             static_cast<unsigned long>(kFigureTable.Count() - 1));
}

long ExtraNumbers()
{
    return g_extraNumbers;
}

bool Reclaims()
{
    return g_reclaim && core::diag::Enabled(g_feature);
}

const Detour *Detours(int *count)
{
    static const Detour kDetours[] = {
        {&kRebuild, reinterpret_cast<void *>(&Rebuild_detour)},
        {&kCreate, reinterpret_cast<void *>(&Create_detour)},
        {&kDelete, reinterpret_cast<void *>(&Delete_detour)},
    };
    *count = static_cast<int>(sizeof(kDetours) / sizeof(kDetours[0]));
    return kDetours;
}

} // namespace zeus::people_room
