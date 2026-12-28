// Offline test of games/zeus/trade_goods_list: the real detour on a copy of the game's address range with a fake drawing that
// fills the list and compares its rows as the disassembly of Zeus.exe 2.1.4.0 (SHA256
// 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57) says; one child process per scenario (no game, no DLL).
//
//   hooked    the hook itself, at the function's own address: the game's first bytes there, then a call of the fake
//   panels    both side panels' way there: 0x517000, which our side panel calls and the game's own, jumps to it (0x51704a)
//   sites     one of its first eight bytes another one: the function is left as it is
//   original  the fake without the detour, to see that it does what the game does: past the records from 388 messages on
//   full      18 rows, any number of messages: no record past the 36, the line below the last row, the number as it was
//   shorter   1 to 15 goods: the same lines as without the detour
//   longer    17 to 20 goods: the rows past the 18th do not stay in what follows the list
#include "core/diag/guard.h"
#include "core/log.h"
#include "games/zeus/trade_goods_list.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <cstdio>
#include <cstring>
#include <vector>

namespace {

using zeus::At;
using zeus::g_imageShift;

constexpr DWORD kImageBase = 0x400000, kImageSize = 0x1211000;
constexpr DWORD aList = 0xf9fd28, aStates = 0x1607ec4, aCount = 0x10dfe3c, aGoods = 0x10dfe40;
constexpr int kRows = 18, kRecords = 36, kBehindRows = 8;
constexpr DWORD kTaken = 5; // exit code: the function's own address is not free in this process
constexpr int kBuys = 5, kSells = 7, kNoTrade = 9;

int g_failures = 0;
int g_calls = 0;
int g_past = 0;            // how many times a number that is no good's was looked up, past the records
bool g_pastImage = false;  // and past the end of the program's memory
std::vector<int> g_lines;  // the rows with a line below them
std::vector<int> g_list;   // the list as it was while it was drawn, with what follows it

void Check(bool ok, const char *what, int number = 0)
{
    if (!ok) {
        std::printf("  FAIL: %s (%d)\n", what, number);
        ++g_failures;
    }
}

int &State(int good)
{
    return *At<int>(aStates + static_cast<DWORD>(good) * 0x60);
}

// 0x517e30: the headings and the goods, not stopped at the 18th row.
void Fill()
{
    int *const list = At<int>(aList);
    const int *const goods = At<int>(aGoods);
    const int count = *At<int>(aCount);
    const auto add = [&](int n, int state) {
        for (int i = 0; i < count; ++i) {
            if ((state != kSells || i < 18) && goods[i] != 0xf && goods[i] != 0x16 && State(goods[i]) == state) {
                list[n++] = goods[i];
            }
        }
        return n;
    };
    list[0] = -1;
    int n = add(1, kBuys);
    n -= n == 1;
    list[n++] = -2;
    const int first = n;
    n = add(n, kSells);
    n -= n == first;
    n = add(n, kNoTrade);
    for (; n < kRows; ++n) {
        list[n] = -3;
    }
}

// 0x517f50: the loop at 0x517f7f to 0x517fd5.
void __cdecl FakeDraw()
{
    ++g_calls;
    Fill();
    const int *const list = At<int>(aList);
    g_list.assign(list, list + kRows + kBehindRows);
    g_lines.clear();
    for (int i = 0; i < *At<int>(aCount) + 2; ++i) {
        const int *const next = list + i + 1;
        if (next >= list + kRows + 1 || list[i] < 0 || State(list[i]) == kNoTrade) {
            continue;
        }
        if (*next >= kRecords) {
            ++g_past;
            if (aStates + static_cast<DWORD>(*next) * 0x60 + 4 > kImageBase + kImageSize) {
                g_pastImage = true; // the game ends here
                continue;
            }
        }
        if (State(list[i]) != State(*next)) {
            g_lines.push_back(i);
        }
    }
}

void Draw()
{
    int n = 0;
    const zeus::Detour *d = zeus::trade_goods_list::Detours(&n);
    if (n != 1 || std::strcmp(d[0].site->name, "sidebar_trade_goods_draw") != 0) {
        std::printf("  no hook\n");
        ExitProcess(4);
    }
    reinterpret_cast<void(__cdecl *)()>(d[0].detour)();
}

// The first `bought` of the goods are bought, the next `sold` sold, the others not traded. Behind the list: the number of
// messages and numbers to recognize.
void Reset(int goods, int bought, int sold, int messages)
{
    for (int g = -4; g < kRecords; ++g) {
        State(g) = g >= 0 ? kNoTrade : 0;
    }
    int n = 0;
    for (int id = 1; n < goods; ++id) {
        if (id == 0xf || id == 0x16) {
            continue;
        }
        At<int>(aGoods)[n] = id;
        State(id) = n < bought ? kBuys : n < bought + sold ? kSells : kNoTrade;
        ++n;
    }
    *At<int>(aCount) = goods;
    int *const list = At<int>(aList);
    for (int i = 0; i < kRows; ++i) {
        list[i] = 0;
    }
    list[kRows] = messages;
    for (int i = 1; i < kBehindRows; ++i) {
        list[kRows + i] = 7000 + i;
    }
    g_calls = g_past = 0;
    g_pastImage = false;
}

bool BehindAsBefore(int messages)
{
    const int *const behind = At<int>(aList) + kRows;
    bool same = behind[0] == messages;
    for (int i = 1; i < kBehindRows; ++i) {
        same = same && behind[i] == 7000 + i;
    }
    return same;
}

const int kMessages[] = {0, 1, 2, 17, 35, 36, 100, 387, 388, 1000, 0x7fffffff / 96};

// The page of the function's own address, in a process of this program that has not started yet. Once it runs, Windows
// puts its own data (code pages, stacks) at low addresses and may take the page first; this program itself is linked at
// a high address for the same reason.
constexpr DWORD kPage = 0x510000;
constexpr DWORD kPageSize = 0x10000;

bool KeepPage(HANDLE process)
{
    void *const page = reinterpret_cast<void *>(kPage);
    return VirtualAllocEx(process, page, kPageSize, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE) == page;
}

// The function at its own address, with the game's first bytes: room for its locals, ebx and ebp kept, the fake called.
BYTE *RealFunction()
{
    MEMORY_BASIC_INFORMATION m{};
    const bool kept = VirtualQuery(reinterpret_cast<void *>(kPage), &m, sizeof(m)) == sizeof(m) &&
                      m.AllocationBase == reinterpret_cast<void *>(kPage) && m.RegionSize == kPageSize &&
                      m.State == MEM_COMMIT && m.Type == MEM_PRIVATE && m.Protect == PAGE_EXECUTE_READWRITE;
    if (!kept && !KeepPage(GetCurrentProcess())) { // not kept: a scenario started by hand
        ExitProcess(kTaken);
    }
    BYTE code[] = {0x81, 0xec, 0xf8, 0x03, 0x00, 0x00, 0x53, 0x55, 0xe8, 0, 0, 0, 0,
                   0x5d, 0x5b, 0x81, 0xc4, 0xf8, 0x03, 0x00, 0x00, 0xc3};
    BYTE *const at = reinterpret_cast<BYTE *>(0x517f50);
    const DWORD to = reinterpret_cast<DWORD>(&FakeDraw) - reinterpret_cast<DWORD>(at + 13);
    std::memcpy(code + 9, &to, 4);
    std::memcpy(at, code, sizeof(code));
    FlushInstructionCache(GetCurrentProcess(), at, sizeof(code));
    return at;
}

void Hooked()
{
    BYTE *const at = RealFunction();
    zeus::trade_goods_list::Attach();
    Check(at[0] == 0xe9, "hooked");
    for (const int messages : kMessages) {
        Reset(16, 4, 12, messages);
        reinterpret_cast<void(__cdecl *)()>(at)();
        Check(g_calls == 1 && g_past == 0 && !g_lines.empty() && g_lines.back() == kRows - 1 && BehindAsBefore(messages),
              "called at its address: the list ends at its last row", messages);
    }
}

void Panels()
{
    RealFunction();
    BYTE *const draw = reinterpret_cast<BYTE *>(0x517000); // here only its jump to the goods
    const BYTE jump[5] = {0xe9, 0x01, 0x0f, 0x00, 0x00};   // the game's own bytes at 0x51704a
    draw[0] = 0xeb;
    draw[1] = 0x48;
    std::memcpy(draw + 0x4a, jump, sizeof(jump));
    FlushInstructionCache(GetCurrentProcess(), draw, 0x60);
    const auto category = reinterpret_cast<void(__cdecl *)()>(draw);
    Reset(16, 4, 12, 388);
    category();
    Check(g_calls == 1 && g_pastImage, "without the hook: past the end");
    zeus::trade_goods_list::Attach();
    for (const int messages : kMessages) {
        Reset(16, 4, 12, messages);
        category();
        Check(g_calls == 1 && g_past == 0 && !g_lines.empty() && g_lines.back() == kRows - 1 && BehindAsBefore(messages),
              "a side panel: the list ends at its last row", messages);
    }
}

void Sites()
{
    BYTE *const at = RealFunction();
    const std::vector<BYTE> before(at, at + 22);
    for (int i = 0; i < 8; ++i) {
        at[i] ^= 1;
        zeus::trade_goods_list::Attach();
        at[i] ^= 1;
        Check(std::vector<BYTE>(at, at + 22) == before, "another byte there: left as it is", i);
    }
}

void OriginalDraw()
{
    Reset(16, 4, 12, 387);
    FakeDraw();
    Check(g_past == 1 && !g_pastImage, "387 messages: past the records, still in the program's memory");
    Reset(16, 4, 12, 388);
    FakeDraw();
    Check(g_pastImage, "388 messages: past the end");
    Reset(16, 4, 11, 1000);
    FakeDraw();
    Check(g_past == 0, "the last good not traded: not looked up");
    Reset(20, 4, 14, 1000);
    FakeDraw();
    Check(!BehindAsBefore(1000), "20 goods: written over what follows");
}

void Full()
{
    struct Case {
        int goods, bought;
    };
    for (const Case &c : {Case{16, 4}, Case{16, 1}, Case{16, 15}, Case{17, 0}}) { // two headings, or only the second
        for (const int messages : kMessages) {
            Reset(c.goods, c.bought, c.goods - c.bought, messages);
            Draw();
            Check(g_calls == 1, "drawn once", messages);
            Check(g_list[kRows - 1] > 0 && State(g_list[kRows - 1]) == kSells, "the 18th row is a good that is sold", messages);
            Check(g_past == 0 && !g_pastImage, "nothing past the records", messages);
            Check(!g_lines.empty() && g_lines.back() == kRows - 1, "a line below the last row", messages);
            Check(BehindAsBefore(messages), "what follows the list as it was", messages);
        }
    }
}

void Shorter()
{
    for (int goods = 0; goods <= 16; ++goods) {
        for (int bought = 0; bought <= goods; ++bought) {
            for (int sold = 0; sold <= goods - bought; ++sold) {
                if (goods == 16 && bought + sold == 16) {
                    continue; // full
                }
                Reset(goods, bought, sold, 20);
                FakeDraw();
                const std::vector<int> lines = g_lines, list(g_list.begin(), g_list.begin() + kRows);
                Reset(goods, bought, sold, 20);
                Draw();
                Check(g_lines == lines && std::vector<int>(g_list.begin(), g_list.begin() + kRows) == list,
                      "the same rows and lines as without the detour", goods);
                Check(BehindAsBefore(20), "what follows the list as it was", goods);
            }
        }
    }
}

void Longer()
{
    for (int goods = 17; goods <= 20; ++goods) {
        for (int bought = 0; bought <= goods; ++bought) {
            for (const int sold : {0, 1, (goods - bought) / 2, goods - bought}) {
                if (bought + sold > goods) {
                    continue;
                }
                for (const int messages : {20, 1000}) {
                    Reset(goods, bought, sold, messages);
                    Draw();
                    Check(g_past == 0 && !g_pastImage, "nothing past the records", goods);
                    Check(BehindAsBefore(messages), "what follows the list as it was", goods);
                }
            }
        }
    }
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
    BYTE *p = At<BYTE>(0x517f50);
    p[0] = 0xe9;
    *reinterpret_cast<DWORD *>(p + 1) = reinterpret_cast<DWORD>(&FakeDraw) - reinterpret_cast<DWORD>(p + 5);
}

struct Scenario {
    const char *name;
    void (*run)();
};

const Scenario kScenarios[] = {
    {"hooked", &Hooked}, {"panels", &Panels}, {"sites", &Sites}, {"original", &OriginalDraw}, {"full", &Full}, {"shorter", &Shorter}, {"longer", &Longer},
};

} // namespace

int main(int argc, char **argv)
{
    if (argc >= 2) {
        for (const Scenario &s : kScenarios) {
            if (std::strcmp(argv[1], s.name) == 0) {
                DeleteFileA("test_trade_goods_list.log");
                core_log_open(GetModuleHandleW(nullptr), "test_trade_goods_list.log");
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
        for (int tries = 0; tries < 20 && (tries == 0 || code == kTaken); ++tries) {
            if (CreateProcessA(nullptr, cmd, nullptr, nullptr, FALSE, CREATE_SUSPENDED, nullptr, nullptr, &si, &pi)) {
                KeepPage(pi.hProcess); // when it is not free, the scenario says so (kTaken)
                ResumeThread(pi.hThread);
                WaitForSingleObject(pi.hProcess, 30000);
                GetExitCodeProcess(pi.hProcess, &code);
                CloseHandle(pi.hProcess);
                CloseHandle(pi.hThread);
            }
        }
        if (code != 0) {
            std::printf("  scenario %s FAILED (exit code %lu)\n", s.name, code);
            ++failed;
        }
    }
    std::printf("RESULT: %s (%d scenario(s) failed)\n", failed ? "FAIL" : "PASS", failed);
    return failed ? 1 : 0;
}
