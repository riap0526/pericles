// Ares back in the city when the army he went with came home without a battle (ares_left_hidden.h).
#include "games/zeus/ares_left_hidden.h"

#include "core/diag/autorun.h"
#include "core/diag/guard.h"
#include "core/log.h"
#include "games/zeus/limit_tables.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <cstring>
#include <cwchar>

namespace zeus::ares_left_hidden {
namespace {

// Both __cdecl without arguments, ret (0x483fe6 and 0x461a5d push nothing; neither reads ecx or edx).
const Site kMonthly{"gods_monthly_update", 0x4e69a0, {0x83, 0xec, 0x38, 0x53, 0x55, 0x56, 0x57, 0xbe}};
const Site kLeaveArmy{"ares_leave_army", 0x4c5780, {0xb9, 0xdc, 0x5e, 0xef, 0x00, 0xe8, 0x06, 0x4d}};
using Plain_fn = void(__cdecl *)();
Plain_fn o_Monthly = nullptr;

// Ares's record (the gods' are 0x34 bytes each from 0xef5dd8, he is the 6th): +0 is 1 when he is hostile to the city,
// +0x18 his figure or 0.
constexpr DWORD kAresGod = 0xef5edc;
const Var<unsigned char> kAresSide{kAresGod};
const Var<DWORD> kAresFigure{kAresGod + 0x18};
constexpr unsigned char kHostile = 1;

// A figure's record: what 0x4ea490 asks before it takes a god's figure for his, and the action.
constexpr DWORD kKind = 0xa, kWhich = 0xb, kState = 0xe, kAction = 0x38;
constexpr unsigned char kGodKind = 67, kAres = 5, kInUse = 1, kGoingWithArmy = 0x22, kWithArmy = 0x23;

// The events: the number of them, then room for 150 records of 0x7c bytes. +2 (the kind) is 1 or 0x1e for those the game
// looks through for an army to go with (0x46d480). That also asks for +0x32, but it is not asked here: the monthly work
// on the events (0x46d380, 0x46ed70) goes on without it, and 0x4de75b clears it by an event number that enemy soldiers
// keep, which may be an old one. An army's event that is over has state 10.
const Var<int> kEventCount{0x9173f0};
constexpr DWORD kEvents = 0x9173f4, kEventSize = 0x7c;
constexpr int kMostEvents = 150;
constexpr DWORD kEventKind = 2, kGoods = 4, kFlags = 0x28, kEventState = 0x30;
constexpr unsigned char kRequest = 1, kRequestToo = 0x1e;
constexpr short kSoldiers = 0x18, kOnItsWay = 6;
constexpr unsigned kAresWithIt = 0x1000;

core::diag::Feature g_feature{"Ares left hidden (games/zeus/ares_left_hidden)"};
bool g_release = false;

template <typename T> T Get(const unsigned char *record, DWORD field)
{
    T v;
    std::memcpy(&v, record + field, sizeof(v));
    return v;
}

bool WithAnArmy()
{
    const int count = *kEventCount < kMostEvents ? *kEventCount : kMostEvents;
    for (int i = 0; i < count; ++i) {
        const unsigned char *e = At<const unsigned char>(kEvents) + static_cast<DWORD>(i) * kEventSize;
        if ((e[kEventKind] == kRequest || e[kEventKind] == kRequestToo) &&
            Get<short>(e, kGoods) == kSoldiers && Get<short>(e, kEventState) == kOnItsWay &&
            (Get<unsigned>(e, kFlags) & kAresWithIt) != 0) {
            return true;
        }
    }
    return false;
}

void LetOut(void *)
{
    const DWORD figure = *kAresFigure;
    if (*kAresSide == kHostile || figure == 0 || figure >= kFigureTable.Count()) {
        return;
    }
    const unsigned char *r = At<const unsigned char>(kFigureTable) + figure * kFigureTable.size;
    if (r[kKind] != kGodKind || r[kWhich] != kAres || r[kState] != kInUse ||
        (r[kAction] != kGoingWithArmy && r[kAction] != kWithArmy) || WithAnArmy()) {
        return;
    }
    Function<Plain_fn>(kLeaveArmy)();
    core_log("zeus: Ares was left hidden after an army came back without a battle: he is in the city again (figure "
             "%lu)",
             figure);
}

void __cdecl Monthly_detour()
{
    Original(o_Monthly, kMonthly)();
    if (g_release && core::diag::Enabled(g_feature)) {
        core::diag::Guarded(g_feature, &LetOut, nullptr);
    }
}

// The run's variable is this word, with or without the spaces a test runner pads it with (several hundred).
bool RunAsks(const wchar_t *word)
{
    constexpr DWORD kChars = 1024;
    static wchar_t v[kChars];
    DWORD n = GetEnvironmentVariableW(L"IMPRESSIONS_ARES_LEFT", v, kChars);
    if (n == 0 || n >= kChars) {
        return false;
    }
    while (n > 0 && v[n - 1] == L' ') {
        v[--n] = 0;
    }
    return std::wcscmp(v, word) == 0;
}

const char *Choose(bool automatic)
{
    if (automatic) {
        g_release = RunAsks(L"release");
        return g_release ? "an automatic run that asks for it"
                         : "an automatic run: always original unless the run asks";
    }
    g_release = !RunAsks(L"original");
    return g_release ? "a game started by hand" : "a game started by hand that asks for the original";
}

} // namespace

void Attach()
{
    const char *why = Choose(core::diag::autorun::Requested());
    if (!Matches(kMonthly) || !Matches(kLeaveArmy) || !Install(kMonthly, &Monthly_detour, o_Monthly)) {
        g_release = false;
        core::diag::Disable(g_feature, "a place does not match or the hook could not be installed");
        why = "not installed: a place does not match the known Zeus.exe, or the hook";
    }
    core_log("zeus: Ares left hidden: %s (%s)", g_release ? "release" : "original", why);
}

const Detour *Detours(int *count)
{
    static const Detour kDetours[] = {{&kMonthly, reinterpret_cast<void *>(&Monthly_detour)}};
    *count = 1;
    return kDetours;
}

bool Releases()
{
    return g_release && core::diag::Enabled(g_feature);
}

bool ChooseForTest(bool automatic)
{
    Choose(automatic);
    return g_release;
}

} // namespace zeus::ares_left_hidden
