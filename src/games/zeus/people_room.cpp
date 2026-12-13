// The held figure records freed when a city is loaded (people_room.h).
#include "games/zeus/people_room.h"

#include <cstring>
#include <cwchar>

#include "core/diag/autorun.h"
#include "core/diag/guard.h"
#include "core/log.h"

namespace zeus::people_room {
namespace {

// figure_free_list_rebuild (Zeus.exe 2.1.4.0): push ebx; push esi; xor ebx, ebx; push edi; mov [0xdbb848], ebx.
// 0xdbb848 (the free list's count) is not in a moved table, so these bytes stay as they are when tables move.
const Site kRebuild{"figure_free_list_rebuild", 0x4d9f40, {0x53, 0x56, 0x33, 0xdb, 0x57, 0x89, 0x1d, 0x48}};

constexpr DWORD kFigures = 0xdbd788;
constexpr int kFigureCount = 2000;
constexpr int kFigureSize = 0x184;
constexpr int kState = 0xe;     // byte: 0 free, 1 in use, 2 to be removed
constexpr int kTarget = 0x82;   // short: another figure's number (cleared by figure_delete through 0x4e32c0)
constexpr int kMaxCount = 4096; // the most records FreeHeld takes (a larger table later: raise it)

constexpr const wchar_t *kRunVariable = L"IMPRESSIONS_PEOPLE_ROOM";

core::diag::Feature g_feature{"room for people (games/zeus/people_room)"};

void(__cdecl *o_Rebuild)() = nullptr;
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
    pass.out = FreeHeld(At<unsigned char>(kFigures), kFigureCount, kFigureSize, pass.free);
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

bool Reclaims()
{
    return g_reclaim && core::diag::Enabled(g_feature);
}

const Detour *Detours(int *count)
{
    static const Detour kDetours[] = {
        {&kRebuild, reinterpret_cast<void *>(&Rebuild_detour)},
    };
    *count = static_cast<int>(sizeof(kDetours) / sizeof(kDetours[0]));
    return kDetours;
}

} // namespace zeus::people_room
