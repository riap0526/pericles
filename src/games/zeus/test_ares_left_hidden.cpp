// Offline test of games/zeus/ares_left_hidden: the real detour on a copy of the game's address range with fake game
// functions that do what the disassembly of Zeus.exe 2.1.4.0 (SHA256
// 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57) says; one child process per scenario (no game, no
// DLL).
//
//   sites     other bytes in the game (here always, the image is moved): nothing hooked, as in the original
//   left      left hidden (action 0x22 or 0x23), no army on its way: let out once, after the game's own work
//   saved     as a saved game has him: hidden for years, the army's old event still in the list, over
//   army      with an army on its way, wherever its event is in the list, of both kinds: never let out
//   others    each thing that makes an event not his army's: let out all the same
//   list      events past the number of them do not count; a number past the list's end or below 0 is not followed
//   refused   another action, another god, a hostile Ares, a record not in use, no figure, a number out of the table
//   joins     he goes with an army in the game's own part of the same call: not let out
//   original  switched off: the game's function and nothing else
//   chosen    when it is on: by hand, automatic, with the variable, padded, other values
//   fault_*   a fault in what is asked or called: off from then on, the game's own function still called
#include "core/diag/autorun.h"
#include "core/diag/guard.h"
#include "core/log.h"
#include "games/zeus/ares_left_hidden.h"
#include "games/zeus/limit_tables.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <cstdio>
#include <cstring>
#include <vector>

namespace core::diag::autorun {
bool Requested() // the real one reads the command file of an automatic run
{
    return false;
}
} // namespace core::diag::autorun

namespace {

using zeus::At;
using zeus::g_imageShift;
using zeus::kFigureTable;

int g_failures = 0;

void Check(bool ok, const char *what)
{
    if (!ok) {
        std::printf("  FAIL: %s\n", what);
        ++g_failures;
    }
}

constexpr DWORD kImageBase = 0x400000, kImageSize = 0x1211000;
constexpr DWORD aAres = 0xef5edc, aAthena = 0xef5e74, aEventCount = 0x9173f0, aEvents = 0x9173f4, aAppear = 0xef618d;
constexpr int kAresFigure = 7, kEvents = 150, kInCity = 12;

int g_monthly = 0, g_leave = 0, g_monthlyBefore = 0;
bool g_leaveFaults = false, g_joins = false;

BYTE *Figure(int n)
{
    return At<BYTE>(kFigureTable) + n * static_cast<int>(kFigureTable.size);
}

BYTE *Event(int n)
{
    return At<BYTE>(aEvents) + n * 0x7c;
}

template <typename T> void Put(BYTE *record, DWORD field, T value)
{
    std::memcpy(record + field, &value, sizeof(value));
}

// An army of ours on its way with Ares.
void ArmyWithAres(int n, BYTE kind = 1)
{
    BYTE *e = Event(n);
    std::memset(e, 0, 0x7c);
    Put<short>(e, 0, static_cast<short>(n));
    e[2] = kind;
    Put<short>(e, 4, 0x18);
    Put<unsigned>(e, 0x28, 0x1002);
    Put<short>(e, 0x2e, 5);
    Put<short>(e, 0x30, 6);
    e[0x32] = 1;
}

void __cdecl FakeMonthly()
{
    ++g_monthly;
    if (g_joins) {
        ArmyWithAres(3);
        Figure(kAresFigure)[0x38] = 0x22;
    }
}

void __cdecl FakeLeave() // 0x4c5780
{
    ++g_leave;
    g_monthlyBefore = g_monthly;
    if (g_leaveFaults) {
        *reinterpret_cast<volatile int *>(4) = 1;
    }
    BYTE *r = Figure(*At<int>(aAres + 0x18));
    *At<BYTE>(aAppear) = 1;
    r[1] = 0;
    r[0x38] = 0xa;
    r[0x34] = 0x14;
}

void Thunk(DWORD address, const void *target)
{
    BYTE *p = At<BYTE>(address);
    p[0] = 0xe9;
    *reinterpret_cast<DWORD *>(p + 1) = reinterpret_cast<DWORD>(target) - reinterpret_cast<DWORD>(p + 5);
}

void Month()
{
    int n = 0;
    const zeus::Detour *d = zeus::ares_left_hidden::Detours(&n);
    if (n != 1 || std::strcmp(d[0].site->name, "gods_monthly_update") != 0) {
        std::printf("  no hook\n");
        ExitProcess(4);
    }
    reinterpret_cast<void(__cdecl *)()>(d[0].detour)();
}

// Ares hidden, action 0x23; 12 events, none an army's. The counts at 0.
void Reset(BYTE action = 0x23)
{
    std::memset(At<BYTE>(aEvents), 0, (kEvents + 1) * 0x7c);
    *At<int>(aEventCount) = kInCity;
    for (int i = 0; i < kInCity; ++i) {
        Event(i)[2] = 1;
        Event(i)[0x32] = 1;
        Put<short>(Event(i), 4, static_cast<short>(3 + i));
    }
    std::memset(Figure(0), 0, 40 * kFigureTable.size);
    for (const int n : {kAresFigure, 11}) {
        BYTE *r = Figure(n);
        r[1] = 9;
        r[0xa] = 67;
        r[0xb] = n == kAresFigure ? 5 : 3;
        r[0xe] = 1;
        r[0x38] = action;
        r[0x65] = 1;
    }
    std::memset(At<BYTE>(0xef5dd8), 0, 14 * 0x34);
    *At<int>(aAres + 0x18) = kAresFigure;
    *At<int>(aAthena + 0x18) = 11;
    *At<BYTE>(aAppear) = 0;
    g_monthly = g_leave = g_monthlyBefore = 0;
}

std::vector<BYTE> Everything()
{
    std::vector<BYTE> v(Figure(0), Figure(40));
    v.insert(v.end(), At<BYTE>(aEventCount), Event(kEvents));
    v.insert(v.end(), At<BYTE>(0xef5dd8), At<BYTE>(0xef5dd8) + 0x400);
    return v;
}

bool LetOut()
{
    g_leave = 0;
    Month();
    return g_leave == 1 && Figure(kAresFigure)[0x38] == 0xa;
}

// Neither let out nor anything changed.
bool LeftAlone()
{
    const std::vector<BYTE> before = Everything();
    g_leave = 0;
    Month();
    return g_leave == 0 && Everything() == before;
}

void On()
{
    SetEnvironmentVariableW(L"IMPRESSIONS_ARES_LEFT", nullptr);
    Check(zeus::ares_left_hidden::ChooseForTest(false) && zeus::ares_left_hidden::Releases(), "on by hand");
}

void Sites()
{
    zeus::ares_left_hidden::Attach();
    Check(!zeus::ares_left_hidden::Releases(), "other bytes there: off");
    Check(LeftAlone() && g_monthly == 1, "only the game's function");
    // Switched off, not only left: asked to be on again it stays as the original.
    zeus::ares_left_hidden::ChooseForTest(false);
    Check(!zeus::ares_left_hidden::Releases() && LeftAlone(), "still off");
}

void Left()
{
    On();
    for (const BYTE action : {BYTE{0x22}, BYTE{0x23}}) {
        Reset(action);
        const std::vector<BYTE> other(Figure(11), Figure(12));
        Check(LetOut(), "let out");
        Check(g_monthly == 1 && g_monthlyBefore == 1, "after the game's own work, which is done once");
        Check(std::vector<BYTE>(Figure(11), Figure(12)) == other, "the other god as before");
        Check(LeftAlone(), "the next month: nothing more");
    }
}

void Saved()
{
    On();
    Reset();
    ArmyWithAres(4); // as it is after the army came home: over, his bit still there
    Put<short>(Event(4), 0x30, 10);
    Event(4)[0x32] = 0;
    Check(LetOut(), "let out in the first month after loading");
}

void Army()
{
    On();
    for (const BYTE action : {BYTE{0x22}, BYTE{0x23}}) {
        for (const BYTE kind : {BYTE{1}, BYTE{0x1e}}) {
            for (const int at : {0, 1, 5, kInCity - 1}) {
                Reset(action);
                ArmyWithAres(at, kind);
                Check(LeftAlone(), "on the way: left alone");
                Put<short>(Event(at), 0x2e, 1); // there, waiting for the month of the battle (0x46f547)
                Put<unsigned>(Event(at), 0x28, 0x11402);
                Check(LeftAlone(), "waiting for the battle: left alone");
                Event(at)[0x32] = 0; // cleared by 0x4de75b: the game fights the battle all the same
                Check(LeftAlone(), "not marked in use: left alone");
                Put<short>(Event(at), 0x30, 8); // on the way back
                Check(LetOut(), "on the way back without a battle: let out");
            }
        }
    }
    Reset();
    *At<int>(aEventCount) = kEvents;
    ArmyWithAres(kEvents - 1);
    Check(LeftAlone(), "the last event of a full list: left alone");
    Reset();
    ArmyWithAres(2);
    Put<unsigned>(Event(2), 0x28, 2); // an army without him before his own
    ArmyWithAres(6);
    Check(LeftAlone(), "the second army is his: left alone");
}

void Others()
{
    On();
    struct Case {
        DWORD field;
        short value;
        const char *what;
    };
    const Case cases[] = {
        {2, 2, "another kind of event"},
        {2, 0x1f, "a kind next to it"},        {4, 0x17, "goods, no soldiers"},
        {0x30, 0, "a request not answered"},   {0x30, 5, "the state before"},
        {0x30, 7, "the way back from a battle"}, {0x30, 9, "another way back"}, {0x30, 10, "over"},
    };
    for (const Case &c : cases) {
        Reset();
        ArmyWithAres(5);
        if (c.field == 2) {
            Event(5)[c.field] = static_cast<BYTE>(c.value);
        }
        else {
            Put<short>(Event(5), c.field, c.value);
        }
        Check(LetOut(), c.what);
    }
    for (const unsigned flags : {0u, 0x2u, 0xffffefffu}) {
        Reset();
        ArmyWithAres(5);
        Put<unsigned>(Event(5), 0x28, flags);
        Check(LetOut(), "an army without him");
    }
}

void List()
{
    On();
    Reset();
    ArmyWithAres(kInCity); // left over behind the end
    Check(LetOut(), "behind the end: does not count");
    for (const int count : {0, -1, -2147483647}) {
        Reset();
        ArmyWithAres(0);
        *At<int>(aEventCount) = count;
        Check(LetOut(), "an empty list");
    }
    for (const int count : {kEvents + 1, 0x7fffffff}) {
        Reset();
        ArmyWithAres(kEvents); // what follows the list in memory
        *At<int>(aEventCount) = count;
        Check(LetOut(), "a number past the end: only the list");
    }
}

void Refused()
{
    On();
    for (int action = 0; action < 256; ++action) {
        if (action != 0x22 && action != 0x23) {
            Reset(static_cast<BYTE>(action));
            Check(LeftAlone(), "another action");
        }
    }
    struct Case {
        DWORD field;
        BYTE value;
        const char *what;
    };
    for (const Case &c : {Case{0xa, 68, "a monster's record"}, Case{0xb, 3, "another god's record"},
                          Case{0xe, 0, "a free record"}, Case{0xe, 2, "a record to be removed"}}) {
        Reset();
        Figure(kAresFigure)[c.field] = c.value;
        Check(LeftAlone(), c.what);
    }
    Reset();
    *At<BYTE>(aAres) = 1;
    Check(LeftAlone(), "hostile to the city");
    for (const int n : {0, -1, static_cast<int>(kFigureTable.Count()), 0x7fffffff}) {
        Reset();
        // What would be read for these numbers looks like him.
        std::memcpy(Figure(0), Figure(kAresFigure), kFigureTable.size);
        std::memcpy(Figure(-1), Figure(kAresFigure), kFigureTable.size);
        std::memcpy(Figure(static_cast<int>(kFigureTable.Count())), Figure(kAresFigure), kFigureTable.size);
        *At<int>(aAres + 0x18) = n;
        Check(LeftAlone(), "no figure or none of the table");
        std::memset(Figure(-1), 0, kFigureTable.size);
        std::memset(Figure(static_cast<int>(kFigureTable.Count())), 0, kFigureTable.size);
    }
    Reset();
    const int last = static_cast<int>(kFigureTable.Count()) - 1;
    std::memcpy(Figure(last), Figure(kAresFigure), kFigureTable.size);
    *At<int>(aAres + 0x18) = last;
    Month();
    Check(g_leave == 1 && Figure(last)[0x38] == 0xa, "the last figure of the table: let out");
    Check(zeus::ares_left_hidden::Releases(), "no fault on the way");
}

void Joins()
{
    On();
    Reset(0xa);
    g_joins = true;
    Month();
    Check(g_leave == 0 && Figure(kAresFigure)[0x38] == 0x22, "goes with an army in the same call: left alone");
    g_joins = false;
    Check(LeftAlone(), "and the month after");
}

void Original()
{
    SetEnvironmentVariableW(L"IMPRESSIONS_ARES_LEFT", L"original");
    Check(!zeus::ares_left_hidden::ChooseForTest(false), "by hand asking for the original");
    for (int i = 0; i < 3; ++i) {
        Check(LeftAlone(), "only the game's function");
    }
    Check(g_monthly == 3, "the game's function each month");
}

void Chosen()
{
    struct Case {
        const wchar_t *value;
        bool byHand, automatic;
    };
    const Case cases[] = {
        {nullptr, true, false},      {L"release", true, true},     {L"release      ", true, true},
        {L"original", false, false}, {L"original    ", false, false}, {L"releasex", true, false},
        {L"originals", true, false}, {L" ", true, false},
    };
    for (const Case &c : cases) {
        SetEnvironmentVariableW(L"IMPRESSIONS_ARES_LEFT", c.value);
        Check(zeus::ares_left_hidden::ChooseForTest(false) == c.byHand, "by hand");
        Check(zeus::ares_left_hidden::ChooseForTest(true) == c.automatic, "an automatic run");
    }
}

void FaultCalling()
{
    On();
    Reset();
    g_leaveFaults = true;
    Month();
    Check(g_leave == 1 && g_monthly == 1 && !zeus::ares_left_hidden::Releases(), "a fault: off");
    g_leaveFaults = false;
    Check(LeftAlone() && g_monthly == 2, "then the game's function only");
}

void FaultAsking()
{
    On();
    Reset();
    DWORD old = 0;
    VirtualProtect(At<BYTE>(0x917000), 0x1000, PAGE_NOACCESS, &old);
    Month();
    VirtualProtect(At<BYTE>(0x917000), 0x1000, old, &old);
    Check(g_leave == 0 && g_monthly == 1 && !zeus::ares_left_hidden::Releases(), "a fault: off, not let out");
    Check(LeftAlone() && g_monthly == 2, "then the game's function only");
}

void Setup()
{
    BYTE *block = static_cast<BYTE *>(VirtualAlloc(nullptr, kImageSize, MEM_COMMIT | MEM_RESERVE,
                                                   PAGE_EXECUTE_READWRITE));
    if (!block) {
        std::printf("cannot allocate the game's address range\n");
        ExitProcess(3);
    }
    g_imageShift = reinterpret_cast<DWORD>(block) - kImageBase;
    Thunk(0x4e69a0, reinterpret_cast<void *>(&FakeMonthly));
    Thunk(0x4c5780, reinterpret_cast<void *>(&FakeLeave));
    Reset();
}

struct Scenario {
    const char *name;
    void (*run)();
};

const Scenario kScenarios[] = {
    {"sites", &Sites},     {"left", &Left},       {"saved", &Saved},       {"army", &Army},
    {"others", &Others},   {"list", &List},       {"refused", &Refused},   {"joins", &Joins},
    {"original", &Original}, {"chosen", &Chosen}, {"fault_calling", &FaultCalling},
    {"fault_asking", &FaultAsking},
};

} // namespace

int main(int argc, char **argv)
{
    if (argc >= 2) {
        for (const Scenario &s : kScenarios) {
            if (std::strcmp(argv[1], s.name) == 0) {
                DeleteFileA("test_ares_left_hidden.log");
                core_log_open(GetModuleHandleW(nullptr), "test_ares_left_hidden.log");
                core::diag::InstallExceptionLog();
                Setup();
                s.run();
                return g_failures ? 1 : 0;
            }
        }
        std::printf("unknown scenario %s\n", argv[1]);
        return 2;
    }
    char self[MAX_PATH];
    GetModuleFileNameA(nullptr, self, MAX_PATH);
    int failed = 0;
    for (const Scenario &s : kScenarios) {
        std::printf("%s\n", s.name);
        std::fflush(stdout);
        char cmd[MAX_PATH + 64];
        std::snprintf(cmd, sizeof(cmd), "\"%s\" %s", self, s.name);
        STARTUPINFOA si{};
        si.cb = sizeof(si);
        PROCESS_INFORMATION pi{};
        DWORD code = 99;
        if (CreateProcessA(nullptr, cmd, nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi)) {
            WaitForSingleObject(pi.hProcess, 30000);
            GetExitCodeProcess(pi.hProcess, &code);
            CloseHandle(pi.hProcess);
            CloseHandle(pi.hThread);
        }
        if (code != 0) {
            std::printf("  scenario %s FAILED (exit code %lu)\n", s.name, code);
            ++failed;
        }
    }
    std::printf("RESULT: %s (%d scenario(s) failed)\n", failed ? "FAIL" : "PASS", failed);
    return failed ? 1 : 0;
}
