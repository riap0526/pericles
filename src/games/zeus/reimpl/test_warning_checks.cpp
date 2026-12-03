// Offline test of games/zeus/reimpl/warning_checks: the five checks that post a city warning, against what the
// disassembly of Zeus.exe 2.1.4.0 says they do, on a copy of the game's address range (core::site::g_imageShift) with
// fake original callees (no game, no DLL).
//
// The copy is one block of executable memory from below the six reason checks (0x518a10) to past the unrest level, so
// that our code's calls through the game's addresses reach a jump the test writes there: 0x5231e0 jumps to a fake
// posting function (it records every call's three arguments and returns a value no caller may use), 0x518a10 ..
// 0x518a70 each to a fake reason check (it records which one was asked and answers what the case says in al, with
// other bits above it). The test writes its data at addresses it gives as literals (not the implementation's
// constants). Every case: the warnings posted (how many, which, in which order, every argument), which reason check was
// asked, the redraw byte, and that no other byte of the copy changed. The numbers expected are written by hand from
// the disassembly. Every branch mark reached. This checks our code against our reading of the original; that it is the
// same as the original is shown by the comparison with the exe's own code and by the runs in the game.
#include "games/zeus/reimpl/warning_checks.h"

#include "core/diag/autorun.h"
#include "core/hook/site.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

// The parts of the DLL core/reimpl links to that this test does not use.
namespace core::output { // core/platform/exe_identity
void SetNoticeFromFirstFrame(const char *, unsigned) {}
} // namespace core::output
namespace core::diag::autorun { // the script's side of the parameter scan
void SetScanHooks(const ScanHooks &) {}
} // namespace core::diag::autorun
extern "C" const wchar_t *core_files_folder(void) // core/platform/files (only the real Attach uses it)
{
    return L".\\";
}

namespace {

namespace ri = core::reimpl;
namespace zr = zeus::reimpl;
using u8 = std::uint8_t;
using u32 = std::uint32_t;
using s32 = std::int32_t;

int g_failed = 0;

void Check(bool ok, const char *what)
{
    std::printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) {
        ++g_failed;
    }
}

// The game's addresses as the disassembly has them, written here again on purpose.
constexpr DWORD kLitShow = 0x5231e0;
constexpr DWORD kLitReason[7] = {0, 0x518a50, 0x518a70, 0x518a10, 0x518a20, 0x518a40, 0x518a30}; // by the reason 1 .. 6
constexpr DWORD kLitEditor = 0x665e2c, kLitPopulation = 0xfe6a7c, kLitNeed = 0xfeaffc, kLitStock = 0xfe93c4;
constexpr DWORD kLitUnrest = 0xfeb544, kLitHygiene = 0xfe6a70, kLitBefore = 0xfeaf88, kLitPopularity = 0xfe6a68;
constexpr DWORD kLitReasonNumber = 0xfeaf90, kLitRedraw = 0xf2a6ce, kLitFigureType = 0xdbd792;

// The copy of the game's range.
constexpr DWORD kLow = 0x518000;
constexpr DWORD kHigh = 0xfec000;
constexpr std::size_t kSize = kHigh - kLow;
u8 *g_memory = nullptr;

u8 *Mem(DWORD address)
{
    if (address < kLow || address >= kHigh) {
        std::printf("FAIL the test touched 0x%08lx, outside its copy of the game's range\n",
                    static_cast<unsigned long>(address));
        std::exit(1);
    }
    return g_memory + (address - kLow);
}
s32 &Dword(DWORD address)
{
    return *reinterpret_cast<s32 *>(Mem(address));
}

// --- the fakes of the original callees

struct ShowCall {
    int id, value, zero;
    bool operator==(const ShowCall &o) const
    {
        return id == o.id && value == o.value && zero == o.zero;
    }
};
std::vector<ShowCall> g_shown;
std::vector<int> g_asked; // the reasons asked, in order
bool g_answer = false;    // what the next reason check answers
bool g_rawAnswer = false; // the next reason check returns g_raw as it is
int g_raw = 0;
bool g_setPopularity = false; // the next reason check changes the popularity (to g_newPopularity) before it answers
int g_newPopularity = 0;
int g_redrawAtShow = 0; // how often the redraw byte was already set when a warning was posted

int __cdecl FakeShow(int id, int value, int zero)
{
    g_shown.push_back({id, value, zero});
    g_redrawAtShow += *Mem(0xf2a6ce) != 0; // the original posts first and sets the byte after
    return 0x00fd3469; // what the original leaves: an address in a slot (no caller reads it)
}

int Asked(int reason)
{
    g_asked.push_back(reason);
    if (g_setPopularity) {
        Dword(0xfe6a68) = g_newPopularity;
    }
    if (g_rawAnswer) {
        return g_raw;
    }
    return static_cast<int>(0x5a5a5a00u | (g_answer ? 1u : 0u)); // al alone answers
}
int __cdecl FakeReason1() { return Asked(1); }
int __cdecl FakeReason2() { return Asked(2); }
int __cdecl FakeReason3() { return Asked(3); }
int __cdecl FakeReason4() { return Asked(4); }
int __cdecl FakeReason5() { return Asked(5); }
int __cdecl FakeReason6() { return Asked(6); }

void WriteJump(DWORD at, const void *to)
{
    u8 *p = Mem(at);
    const DWORD from = reinterpret_cast<DWORD>(p) + 5;
    const DWORD rel = reinterpret_cast<DWORD>(to) - from;
    p[0] = 0xe9;
    std::memcpy(p + 1, &rel, 4);
}

// --- the memory

// Everything above the jumps is 0: not in the editor, nobody in the city, every value 0.
void ClearData()
{
    std::memset(Mem(0x600000), 0, kHigh - 0x600000);
    // The bytes around the redraw byte are not 0: a write wider than a byte would change them.
    *Mem(kLitRedraw - 1) = 0xee;
    std::memset(Mem(kLitRedraw + 1), 0xee, 3);
}

std::vector<u8> Snapshot()
{
    return std::vector<u8>(g_memory, g_memory + kSize);
}

// How many bytes changed since `before`, the redraw byte not counted.
long Changed(const std::vector<u8> &before)
{
    long n = 0;
    for (std::size_t i = 0; i < kSize; ++i) {
        if (i % 4096 == 0 && std::memcmp(&before[i], g_memory + i, 4096) == 0) {
            i += 4095;
            continue;
        }
        n += before[i] != g_memory[i] && kLow + static_cast<DWORD>(i) != kLitRedraw;
    }
    return n;
}

std::vector<long> g_marks[5];
bool g_outOfRange = false;

struct Probe {
    Probe(int which, const ri::Replaced &reg) : which_(which), n_(reg.branches.count), probe_(reg.branches.count) {}
    ~Probe()
    {
        g_marks[which_].resize(static_cast<std::size_t>(n_), 0);
        for (int k = 0; k < n_; ++k) {
            g_marks[which_][static_cast<std::size_t>(k)] += probe_.Count(k);
        }
        g_outOfRange = g_outOfRange || probe_.OutOfRange() != 0;
    }
    int which_, n_;
    ri::BranchProbe probe_;
};

std::string Shown()
{
    std::string s;
    for (const ShowCall &c : g_shown) {
        s += " (" + std::to_string(c.id) + "," + std::to_string(c.value) + "," + std::to_string(c.zero) + ")";
    }
    return s.empty() ? " none" : s;
}

// One call was made: the warnings posted are `want`, the redraw byte is `redraw`, nothing else changed.
void Judge(const char *what, const std::vector<u8> &before, const std::vector<ShowCall> &want, int redraw,
           const std::vector<int> &asked = {})
{
    char line[400];
    const long changed = Changed(before);
    std::snprintf(line, sizeof line, "%s: posted%s; the redraw byte %d; %d reason check(s) asked; %ld other byte(s) changed",
                  what, Shown().c_str(), *Mem(kLitRedraw), static_cast<int>(g_asked.size()), changed);
    Check(g_shown == want && *Mem(kLitRedraw) == redraw && g_asked == asked && changed == 0 && g_redrawAtShow == 0, line);
}

void Begin()
{
    ClearData();
    g_shown.clear();
    g_asked.clear();
    g_rawAnswer = false;
    g_setPopularity = false;
    g_redrawAtShow = 0;
}

// --- 0x523710

struct FoodCase {
    const char *what;
    int editor, population, need, stock, n;
    int want; // the warning, 0: none
};
const FoodCase kFood[] = {
    {"food: in the editor nothing", 1, 5000, 1000, 0, 0, 0},
    {"food: editor 2 is not the editor", 2, 5000, 1000, 0, 0, 0x91},
    {"food: editor 0x101 is not the editor (the whole dword is read)", 0x101, 5000, 1000, 0, 0, 0x91},
    {"food: 299 people nothing", 0, 299, 1000, 0, 0, 0},
    {"food: 300 people, no stock, n 0: warning 0x91", 0, 300, 1000, 0, 0, 0x91},
    {"food: -1 people nothing (signed)", 0, -1, 1000, 0, 0, 0},
    {"food: the stock is half the need: warning", 0, 400, 1000, 500, 0, 0x91},
    {"food: the stock is one above half the need: nothing", 0, 400, 1000, 501, 0, 0},
    {"food: need 1001 halves to 500: stock 500 warns", 0, 400, 1001, 500, 0, 0x91},
    {"food: need -1001 halves to -500 (toward zero): stock -500 warns", 0, 400, -1001, -500, 0, 0x91},
    {"food: need -1001: stock -499 does not", 0, 400, -1001, -499, 0, 0},
    {"food: n 2: warning 0x90", 0, 400, 1000, 10, 2, 0x90},
    {"food: n 1: nothing", 0, 400, 1000, 10, 1, 0},
    {"food: n 3: nothing", 0, 400, 1000, 10, 3, 0},
    {"food: n -1: nothing", 0, 400, 1000, 10, -1, 0},
    {"food: n 0x100: nothing (the whole argument is compared)", 0, 400, 1000, 10, 0x100, 0},
};

void FoodCases()
{
    for (const FoodCase &c : kFood) {
        Begin();
        Dword(kLitEditor) = c.editor;
        Dword(kLitPopulation) = c.population;
        Dword(kLitNeed) = c.need;
        Dword(kLitStock) = c.stock;
        const std::vector<u8> before = Snapshot();
        {
            Probe p(0, zr::kCityWarningCheckFood);
            zr::CityWarningCheckFood(c.n);
        }
        Judge(c.what, before, c.want ? std::vector<ShowCall>{{c.want, 0, 0}} : std::vector<ShowCall>{}, 0);
    }
}

// --- 0x5247a0

struct UnrestCase {
    const char *what;
    int level, before;
    int want;
};
const UnrestCase kUnrest[] = {
    {"unrest: level 0x89 nothing", 0x89, 0, 0},
    {"unrest: level 0x90 nothing", 0x90, 0, 0},
    {"unrest: level 0 nothing", 0, 0, 0},
    {"unrest: level -1 nothing (unsigned compare)", -1, 0, 0},
    {"unrest: level 0x18a nothing (the whole dword is read)", 0x18a, 0, 0},
    {"unrest: level 0x8e, before 0x18e: warning 0xad (the whole argument is compared)", 0x8e, 0x18e, 0xad},
    {"unrest: level 0x8a: warning 0xa9", 0x8a, 0x8a, 0xa9},
    {"unrest: level 0x8b: warning 0xaa", 0x8b, 0x8b, 0xaa},
    {"unrest: level 0x8c: warning 0xab", 0x8c, 0, 0xab},
    {"unrest: level 0x8d: warning 0xac, whatever it was before", 0x8d, 0x8d, 0xac},
    {"unrest: level 0x8e, before 0x8e: nothing", 0x8e, 0x8e, 0},
    {"unrest: level 0x8e, before 0x8f: warning 0xad", 0x8e, 0x8f, 0xad},
    {"unrest: level 0x8f, before 0x8f: nothing", 0x8f, 0x8f, 0},
    {"unrest: level 0x8f, before 0 (the first month): warning 0xae", 0x8f, 0, 0xae},
    {"unrest: level 0x8f, before 0x18f: warning (the whole argument is compared)", 0x8f, 0x18f, 0xae},
};

void UnrestCases()
{
    for (const UnrestCase &c : kUnrest) {
        Begin();
        Dword(kLitUnrest) = c.level;
        const std::vector<u8> before = Snapshot();
        {
            Probe p(1, zr::kCityWarningCheckUnrest);
            zr::CityWarningCheckUnrest(c.before);
        }
        Judge(c.what, before, c.want ? std::vector<ShowCall>{{c.want, 0, 0}} : std::vector<ShowCall>{}, 0);
    }
}

// --- 0x5246b0

struct HygieneCase {
    const char *what;
    int now, before, improving, population;
    int want;   // the warning, 0: none
    int redraw; // the byte afterwards
};
const HygieneCase kHygieneCases[] = {
    // improving
    {"hygiene up: 61 -> 62, the same ten: nothing", 62, 61, 1, 5000, 0, 0},
    {"hygiene up: 59 -> 60 with 300 people: nothing", 60, 59, 1, 300, 0, 0},
    {"hygiene up: 59 -> 60 with 301 people: warning 0x9d + 5", 60, 59, 1, 301, 0x9d + 5, 1},
    {"hygiene up: 9 -> 10: (10 - 1) / 10 = 0: warning 0x9d", 10, 9, 1, 5000, 0x9d, 1},
    {"hygiene up: 0 -> 9 does not cross a ten: nothing", 9, 0, 1, 5000, 0, 0},
    {"hygiene up: 19 -> 5 (another ten, below 10): the byte alone", 5, 19, 1, 5000, 0, 1},
    {"hygiene up: 99 -> 100: warning 0x9d + 9", 100, 99, 1, 5000, 0x9d + 9, 1},
    {"hygiene up: the flag 0xff is on", 60, 59, 0xff, 5000, 0x9d + 5, 1},
    {"hygiene up: the flag 0x101 is on", 60, 59, 0x101, 5000, 0x9d + 5, 1},
    {"hygiene up: -5 -> 5 is the same ten (toward zero): nothing", 5, -5, 1, 5000, 0, 0},
    {"hygiene up: 5 -> -15, another ten, below 10: the byte alone", -15, 5, 1, 5000, 0, 1},
    // worsening
    {"hygiene down: the flag 0x100 has a low byte of 0", 59, 60, 0x100, 5000, 0x93 + 5, 1},
    {"hygiene down: 62 -> 61, the same ten, 20 or more: nothing", 61, 62, 0, 5000, 0, 0},
    {"hygiene down: 60 -> 59 with 300 people, 20 or more: nothing", 59, 60, 0, 300, 0, 0},
    {"hygiene down: 60 -> 59 with 301 people: warning 0x93 + 5", 59, 60, 0, 301, 0x93 + 5, 1},
    {"hygiene down: 20 -> 20 the same ten at 20: nothing", 20, 20, 0, 5000, 0, 0},
    {"hygiene down: 19 -> 19 the same ten below 20: warning 0x93 + 1 all the same", 19, 19, 0, 5000, 0x93 + 1, 1},
    {"hygiene down: 20 -> 19 with nobody in the city, below 20: warning", 19, 20, 0, 0, 0x93 + 1, 1},
    {"hygiene down: 1 -> 0: warning 0x93", 0, 1, 0, 5000, 0x93, 1},
    {"hygiene down: 10 -> 1: (1 - 1) / 10 = 0: warning 0x93", 1, 10, 0, 5000, 0x93, 1},
    {"hygiene down: 0 -> -5: (-6) / 10 = 0 toward zero: warning 0x93", -5, 0, 0, 5000, 0x93, 1},
    {"hygiene down: 0 -> -20: (-21) / 10 = -2: warning 0x93 - 2", -20, 0, 0, 5000, 0x93 - 2, 1},
    {"hygiene down: now 0x80000000: now - 1 wraps to 0x7fffffff: warning 214748364 + 0x93", static_cast<int>(0x80000000u), 0,
     0, 5000, 214748364 + 0x93, 1},
};

void HygieneCases()
{
    for (const HygieneCase &c : kHygieneCases) {
        Begin();
        Dword(kLitHygiene) = c.now;
        Dword(kLitPopulation) = c.population;
        const std::vector<u8> before = Snapshot();
        {
            Probe p(2, zr::kCityWarningCheckHygiene);
            zr::CityWarningCheckHygiene(c.before, c.improving);
        }
        Judge(c.what, before, c.want ? std::vector<ShowCall>{{c.want, 0, 0}} : std::vector<ShowCall>{}, c.redraw);
    }
}

// --- 0x524580

struct PopularityCase {
    const char *what;
    int before, now, population, reason;
    bool answer;
    int want;   // the warning, 0: none
    int redraw;
    int asked;  // the reason check asked, 0: none
};
const PopularityCase kPopularityCases[] = {
    {"popularity: 64 -> 69, the same ten: nothing, the byte not set", 64, 69, 5000, 1, false, 0, 0, 0},
    {"popularity: 69 -> 70: warning 0x63 + 7", 69, 70, 0, 1, false, 0x63 + 7, 1, 0},
    {"popularity: 99 -> 100: warning 0x63 + 10", 99, 100, 0, 1, false, 0x63 + 10, 1, 0},
    {"popularity: -1005 -> -990: warning number 0, none posted, the byte set", -1005, -990, 0, 1, false, 0, 1, 0},
    {"popularity: 70 -> 69 with 350 people: nothing", 70, 69, 350, 1, false, 0, 0, 0},
    {"popularity: 70 -> 69 with 351 people: warning 0x59 + 6", 70, 69, 351, 1, false, 0x59 + 6, 1, 0},
    {"popularity: 60 -> 50: warning 0x59 + 5 (50 is not below 50)", 60, 50, 5000, 1, false, 0x59 + 5, 1, 0},
    // below 50: the reason; r is 6 .. 0xb when its check answers, else the reason - 1; warning r + (now / 10) * 8 + 0x36
    {"popularity: 50 -> 49, reason 3, yes: 6 + 32 + 0x36", 50, 49, 5000, 3, true, 6 + 32 + 0x36, 1, 3},
    {"popularity: 50 -> 49, reason 3, no: 2 + 32 + 0x36", 50, 49, 5000, 3, false, 2 + 32 + 0x36, 1, 3},
    {"popularity: 40 -> 39, reason 4, yes: 7 + 24 + 0x36", 40, 39, 5000, 4, true, 7 + 24 + 0x36, 1, 4},
    {"popularity: 40 -> 39, reason 4, no: 3 + 24 + 0x36", 40, 39, 5000, 4, false, 3 + 24 + 0x36, 1, 4},
    {"popularity: 30 -> 29, reason 5, yes: 8 + 16 + 0x36", 30, 29, 5000, 5, true, 8 + 16 + 0x36, 1, 5},
    {"popularity: 30 -> 29, reason 5, no: 4 + 16 + 0x36", 30, 29, 5000, 5, false, 4 + 16 + 0x36, 1, 5},
    {"popularity: 20 -> 19, reason 6, yes: 9 + 8 + 0x36", 20, 19, 5000, 6, true, 9 + 8 + 0x36, 1, 6},
    {"popularity: 20 -> 19, reason 6, no: 5 + 8 + 0x36", 20, 19, 5000, 6, false, 5 + 8 + 0x36, 1, 6},
    {"popularity: 10 -> 9, reason 1, yes: 0xa + 0 + 0x36", 10, 9, 5000, 1, true, 0xa + 0x36, 1, 1},
    {"popularity: 10 -> 9, reason 1, no: 0 + 0 + 0x36", 10, 9, 5000, 1, false, 0x36, 1, 1},
    {"popularity: 20 -> 15, reason 2, yes: 0xb + 8 + 0x36", 20, 15, 5000, 2, true, 0xb + 8 + 0x36, 1, 2},
    {"popularity: 20 -> 15, reason 2, no: 1 + 8 + 0x36", 20, 15, 5000, 2, false, 1 + 8 + 0x36, 1, 2},
    {"popularity: 20 -> 15, reason 0: no check, -1 + 8 + 0x36", 20, 15, 5000, 0, true, -1 + 8 + 0x36, 1, 0},
    {"popularity: 20 -> 15, reason 7: no check, 6 + 8 + 0x36", 20, 15, 5000, 7, true, 6 + 8 + 0x36, 1, 0},
    {"popularity: 10 -> 0, reason 3, no: now is not above 0: 2 + 0x2e", 10, 0, 5000, 3, false, 2 + 0x2e, 1, 3},
    {"popularity: 0 -> -15, reason 2, yes: 0xb + 0x2e", 0, -15, 5000, 2, true, 0xb + 0x2e, 1, 2},
    {"popularity: 10 -> 0, reason -0x2d: -0x2e + 0x2e is warning 0: none posted, the byte set", 10, 0, 5000, -0x2d, false,
     0, 1, 0},
    {"popularity: 10 -> 5, reason -0x35: -0x36 + 0 + 0x36 is warning 0: none posted, the byte set", 10, 5, 5000, -0x35,
     false, 0, 1, 0},
    {"popularity: -5 -> 5 is the same ten (toward zero): nothing, the byte not set", -5, 5, 5000, 1, false, 0, 0, 0},
    {"popularity: 50 -> 45 with 350 people: nothing, no reason asked, the byte not set", 50, 45, 350, 3, true, 0, 0, 0},
};

void PopularityCases()
{
    for (const PopularityCase &c : kPopularityCases) {
        Begin();
        Dword(kLitBefore) = c.before;
        Dword(kLitPopularity) = c.now;
        Dword(kLitPopulation) = c.population;
        Dword(kLitReasonNumber) = c.reason;
        g_answer = c.answer;
        const std::vector<u8> before = Snapshot();
        {
            Probe p(3, zr::kCityWarningCheckPopularity);
            zr::CityWarningCheckPopularity();
        }
        Judge(c.what, before, c.want ? std::vector<ShowCall>{{c.want, 0, 0}} : std::vector<ShowCall>{}, c.redraw,
              c.asked ? std::vector<int>{c.asked} : std::vector<int>{});
    }
}

// --- 0x4e3310

struct EncounterCase {
    const char *what;
    int a, b;
    int typeA, subA, typeB, subB;
    int want; // the text number, -1: nothing posted
};
const EncounterCase kEncounter[] = {
    {"encounter: a 0 nothing", 0, 2, 0x43, 1, 0x43, 1, -1},
    {"encounter: a -5 nothing", -5, 2, 0x43, 1, 0x43, 1, -1},
    {"encounter: 0x43 and 0x43: 14 * 3 + 5", 1, 2, 0x43, 3, 0x43, 5, 14 * 3 + 5},
    {"encounter: 0x43 and 0x43, both 0: text 0", 1, 2, 0x43, 0, 0x43, 0, 0},
    {"encounter: 0x43 and 0x45: 8 * 3 + 5 + 0x144", 1, 2, 0x43, 3, 0x45, 5, 8 * 3 + 5 + 0x144},
    {"encounter: 0x43 and 0x44: nothing", 1, 2, 0x43, 3, 0x44, 5, -1},
    {"encounter: 0x43 and 0x42: nothing", 1, 2, 0x43, 3, 0x42, 5, -1},
    {"encounter: 0x44 and 0x45: 8 * 2 + 7 + 0xc4", 3, 9, 0x44, 2, 0x45, 7, 8 * 2 + 7 + 0xc4},
    {"encounter: 0x44 and 0x43: nothing", 3, 9, 0x44, 2, 0x43, 7, -1},
    {"encounter: 0x44 and 0x44: nothing", 3, 9, 0x44, 2, 0x44, 7, -1},
    {"encounter: 0x45 and 0x43: nothing (the order matters)", 3, 9, 0x45, 2, 0x43, 7, -1},
    {"encounter: 0x42 and 0x45: nothing", 3, 9, 0x42, 2, 0x45, 7, -1},
    {"encounter: bytes of 255: 14 * 255 + 255 (unsigned)", 1, 2, 0x43, 255, 0x43, 255, 14 * 255 + 255},
    {"encounter: a and b the same figure, 0x43: 14 * 4 + 4", 6, 6, 0x43, 4, 0x43, 4, 14 * 4 + 4},
    {"encounter: figure 2000", 2000, 1999, 0x44, 1, 0x45, 1, 8 + 1 + 0xc4},
    {"encounter: 0x43 and 0x45, bytes of 255 (unsigned)", 1, 2, 0x43, 255, 0x45, 255, 8 * 255 + 255 + 0x144},
    {"encounter: 0x44 and 0x45, bytes of 255 (unsigned)", 1, 2, 0x44, 255, 0x45, 255, 8 * 255 + 255 + 0xc4},
    {"encounter: b 0 is not refused (only a is checked): record 0 is read", 1, 0, 0x44, 2, 0x45, 7, 8 * 2 + 7 + 0xc4},
    {"encounter: b -1 is not refused: the record before the table is read", 1, -1, 0x43, 2, 0x43, 3, 14 * 2 + 3},
};

void EncounterCases()
{
    for (const EncounterCase &c : kEncounter) {
        Begin();
        if (c.a > 0) {
            *Mem(kLitFigureType + static_cast<DWORD>(c.a) * 0x184) = static_cast<u8>(c.typeA);
            *Mem(kLitFigureType + 1 + static_cast<DWORD>(c.a) * 0x184) = static_cast<u8>(c.subA);
        }
        if (c.b != c.a) {
            *Mem(kLitFigureType + static_cast<DWORD>(c.b) * 0x184) = static_cast<u8>(c.typeB);
            *Mem(kLitFigureType + 1 + static_cast<DWORD>(c.b) * 0x184) = static_cast<u8>(c.subB);
        }
        const std::vector<u8> before = Snapshot();
        {
            Probe p(4, zr::kFigureWarningEncounter);
            zr::FigureWarningEncounter(c.a, c.b);
        }
        Judge(c.what, before, c.want >= 0 ? std::vector<ShowCall>{{0x3e9, c.want, 0}} : std::vector<ShowCall>{}, 0);
    }
}

// Cases the tables above cannot say: a warning of number 0 that is posted, a reason check that changes the popularity
// before it answers, an answer in al that is not 0 or 1.
void OddCases()
{
    // 0x5246b0, worsening: (now - 1) / 10 + 0x93 = 0 for now = -1470; that path does not test the number.
    Begin();
    Dword(kLitHygiene) = -1470;
    Dword(kLitPopulation) = 5000;
    std::vector<u8> before = Snapshot();
    {
        Probe p(2, zr::kCityWarningCheckHygiene);
        zr::CityWarningCheckHygiene(0, 0);
    }
    Judge("hygiene down: now -1470 gives warning number 0, posted all the same", before, {{0, 0, 0}}, 1);

    // 0x524661: the popularity is read again after the reason check. 20 -> 15, reason 3, no; the check sets it to 9:
    // 2 + (9 / 10) * 8 + 0x36 (with the first value it would be 2 + 8 + 0x36).
    for (int to : {9, 0}) {
        Begin();
        Dword(kLitBefore) = 20;
        Dword(kLitPopularity) = 15;
        Dword(kLitPopulation) = 5000;
        Dword(kLitReasonNumber) = 3;
        g_answer = false;
        g_setPopularity = true;
        g_newPopularity = to;
        {
            Probe p(3, zr::kCityWarningCheckPopularity);
            zr::CityWarningCheckPopularity();
        }
        const std::vector<ShowCall> want = {{to == 9 ? 2 + 0x36 : 2 + 0x2e, 0, 0}};
        char line[200];
        std::snprintf(line, sizeof line, "popularity: the reason check changes it to %d: the warning is from the value read again:%s",
                      to, Shown().c_str());
        Check(g_shown == want && *Mem(kLitRedraw) == 1 && g_asked == std::vector<int>{3} && g_redrawAtShow == 0, line);
    }

    // al = 0x80 with nothing above it is a yes; 0x100 (al 0) is a no.
    for (int raw : {0x80, 0x100}) {
        Begin();
        Dword(kLitBefore) = 50;
        Dword(kLitPopularity) = 49;
        Dword(kLitPopulation) = 5000;
        Dword(kLitReasonNumber) = 4;
        g_rawAnswer = true;
        g_raw = raw;
        before = Snapshot();
        {
            Probe p(3, zr::kCityWarningCheckPopularity);
            zr::CityWarningCheckPopularity();
        }
        Judge(raw == 0x80 ? "popularity: a reason check answering 0x80 is a yes (al alone)"
                          : "popularity: a reason check answering 0x100 is a no (al alone)",
              before, {{(raw == 0x80 ? 7 : 3) + 32 + 0x36, 0, 0}}, 1, {4});
    }
}

void Registration(const ri::Replaced &r, const char *name, DWORD address, const BYTE (&bytes)[8], int args, const void *fn,
                  int marks, bool writes, int callees)
{
    char line[300];
    bool ok = std::strcmp(r.name, name) == 0 && r.address == address && std::memcmp(r.expect, bytes, 8) == 0 &&
              r.convention.conv == ri::Conv::kCdecl && r.convention.args == args && r.impl.kind == ri::Kind::kOnce &&
              r.impl.fn == fn && r.compare.mask == 0 && r.branches.count == marks && r.calls.count == callees &&
              r.calls.list[0].kind == ri::CalleeKind::kEffect && r.calls.list[0].site == &zr::kCityWarningShow &&
              r.calls.list[0].convention.conv == ri::Conv::kCdecl && r.calls.list[0].convention.args == 3 &&
              r.calls.list[0].recordCount == 3;
    ok = ok && (writes ? r.impl.writeCount == 1 && r.impl.writes[0].address == kLitRedraw && r.impl.writes[0].size == 1 &&
                             r.impl.writes[0].count == 1
                       : r.impl.writeCount == 0);
    const core::site::Site *reasons[7] = {nullptr, &zr::kPopularityReasonCheck1, &zr::kPopularityReasonCheck2,
                                         &zr::kPopularityReasonCheck3, &zr::kPopularityReasonCheck4,
                                         &zr::kPopularityReasonCheck5, &zr::kPopularityReasonCheck6};
    for (int i = 1; i < r.calls.count; ++i) {
        ok = ok && i <= 6 && r.calls.list[i].kind == ri::CalleeKind::kTwice && r.calls.list[i].site == reasons[i];
    }
    ok = ok && r.impl.recordCount == -1; // its own arguments are all recorded by value
    std::snprintf(line, sizeof line,
                  "registration: %s 0x%lx, __cdecl %d, once-only, eax not compared, %d marks, %s, the posting function "
                  "an Effect of three values%s",
                  name, static_cast<unsigned long>(address), args, marks,
                  writes ? "writes the redraw byte" : "writes nothing", callees > 1 ? ", six reason checks twice" : "");
    Check(ok, line);
}

} // namespace

int main()
{
    g_memory = static_cast<u8 *>(VirtualAlloc(nullptr, kSize, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE));
    if (!g_memory) {
        std::printf("FAIL no memory for the copy of the game's range\n");
        return 1;
    }
    core::site::g_imageShift = reinterpret_cast<DWORD>(g_memory) - kLow;
    WriteJump(kLitShow, reinterpret_cast<const void *>(&FakeShow));
    WriteJump(kLitReason[1], reinterpret_cast<const void *>(&FakeReason1));
    WriteJump(kLitReason[2], reinterpret_cast<const void *>(&FakeReason2));
    WriteJump(kLitReason[3], reinterpret_cast<const void *>(&FakeReason3));
    WriteJump(kLitReason[4], reinterpret_cast<const void *>(&FakeReason4));
    WriteJump(kLitReason[5], reinterpret_cast<const void *>(&FakeReason5));
    WriteJump(kLitReason[6], reinterpret_cast<const void *>(&FakeReason6));
    FlushInstructionCache(GetCurrentProcess(), g_memory, kSize);

    const BYTE foodBytes[8] = {0x83, 0x3d, 0x2c, 0x5e, 0x66, 0x00, 0x01, 0x74};
    const BYTE unrestBytes[8] = {0xa1, 0x44, 0xb5, 0xfe, 0x00, 0x05, 0x76, 0xff};
    const BYTE hygieneBytes[8] = {0x8a, 0x44, 0x24, 0x08, 0x56, 0x8b, 0x35, 0x70};
    const BYTE popularityBytes[8] = {0x8b, 0x0d, 0x88, 0xaf, 0xfe, 0x00, 0xb8, 0x67};
    const BYTE encounterBytes[8] = {0x8b, 0x44, 0x24, 0x04, 0x85, 0xc0, 0x0f, 0x8e};
    Registration(zr::kCityWarningCheckFood, "city_warning_check_food", 0x523710, foodBytes, 1,
                 reinterpret_cast<const void *>(&zr::CityWarningCheckFood), 10, false, 1);
    Registration(zr::kCityWarningCheckUnrest, "city_warning_check_unrest", 0x5247a0, unrestBytes, 1,
                 reinterpret_cast<const void *>(&zr::CityWarningCheckUnrest), 12, false, 1);
    Registration(zr::kCityWarningCheckHygiene, "city_warning_check_hygiene", 0x5246b0, hygieneBytes, 2,
                 reinterpret_cast<const void *>(&zr::CityWarningCheckHygiene), 17, true, 1);
    Registration(zr::kCityWarningCheckPopularity, "city_warning_check_popularity", 0x524580, popularityBytes, 0,
                 reinterpret_cast<const void *>(&zr::CityWarningCheckPopularity), 36, true, 7);
    Registration(zr::kFigureWarningEncounter, "figure_warning_encounter", 0x4e3310, encounterBytes, 2,
                 reinterpret_cast<const void *>(&zr::FigureWarningEncounter), 13, false, 1);
    const BYTE showBytes[8] = {0xa0, 0xc9, 0xa7, 0xf2, 0x00, 0x81, 0xec, 0xf4};
    Check(zr::kCityWarningShow.address == kLitShow && std::memcmp(zr::kCityWarningShow.expect, showBytes, 8) == 0 &&
              zr::kPopularityReasonCheck1.address == kLitReason[1] && zr::kPopularityReasonCheck2.address == kLitReason[2] &&
              zr::kPopularityReasonCheck3.address == kLitReason[3] && zr::kPopularityReasonCheck4.address == kLitReason[4] &&
              zr::kPopularityReasonCheck5.address == kLitReason[5] && zr::kPopularityReasonCheck6.address == kLitReason[6],
          "sites: the posting function 0x5231e0 and the six reason checks at the disassembly's addresses");
    const BYTE reasonBytes[7][8] = {{},
                                    {0xa1, 0xe8, 0x96, 0xfe, 0x00, 0x8b, 0x0d, 0x7c},  // 0x518a50
                                    {0xe8, 0x5b, 0xe6, 0x04, 0x00, 0x85, 0xc0, 0x0f},  // 0x518a70: calls 0x5670d0
                                    {0xe8, 0x0b, 0xe7, 0x04, 0x00, 0x85, 0xc0, 0x0f},  // 0x518a10: calls 0x567120
                                    {0xe8, 0x4b, 0xe7, 0x04, 0x00, 0x85, 0xc0, 0x0f},  // 0x518a20: calls 0x567170
                                    {0xe8, 0xab, 0xe4, 0x04, 0x00, 0x85, 0xc0, 0x0f},  // 0x518a40: calls 0x566ef0
                                    {0xe8, 0x3b, 0xe4, 0x04, 0x00, 0x85, 0xc0, 0x0f}}; // 0x518a30: calls 0x566e70
    Check(std::memcmp(zr::kPopularityReasonCheck1.expect, reasonBytes[1], 8) == 0 &&
              std::memcmp(zr::kPopularityReasonCheck2.expect, reasonBytes[2], 8) == 0 &&
              std::memcmp(zr::kPopularityReasonCheck3.expect, reasonBytes[3], 8) == 0 &&
              std::memcmp(zr::kPopularityReasonCheck4.expect, reasonBytes[4], 8) == 0 &&
              std::memcmp(zr::kPopularityReasonCheck5.expect, reasonBytes[5], 8) == 0 &&
              std::memcmp(zr::kPopularityReasonCheck6.expect, reasonBytes[6], 8) == 0,
          "sites: the six reason checks' first eight bytes are the disassembly's");
    Check(zr::kEditorMode == kLitEditor && zr::kCityPopulation == kLitPopulation && zr::kFoodNeeded == kLitNeed &&
              zr::kFoodStock == kLitStock && zr::kUnrestLevel == kLitUnrest && zr::kHygiene == kLitHygiene &&
              zr::kPopularityBefore == kLitBefore && zr::kPopularity == kLitPopularity &&
              zr::kPopularityReason == kLitReasonNumber && zr::kScreenRedraw == kLitRedraw &&
              zr::kEncounterType == kLitFigureType && zr::kEncounterSubtype == kLitFigureType + 1 &&
              zr::kEncounterRecord == 0x184,
          "constants: the implementation's addresses and sizes are the disassembly's");

    FoodCases();
    UnrestCases();
    HygieneCases();
    PopularityCases();
    EncounterCases();
    OddCases();

    const ri::Replaced *regs[5] = {&zr::kCityWarningCheckFood, &zr::kCityWarningCheckUnrest, &zr::kCityWarningCheckHygiene,
                                   &zr::kCityWarningCheckPopularity, &zr::kFigureWarningEncounter};
    char line[400];
    for (int i = 0; i < 5; ++i) {
        std::string unreached;
        for (int k = 0; k < regs[i]->branches.count; ++k) {
            if (k >= static_cast<int>(g_marks[i].size()) || g_marks[i][static_cast<std::size_t>(k)] == 0) {
                unreached += " " + std::to_string(k);
            }
        }
        std::snprintf(line, sizeof line, "%s: every one of the %d branch marks reached (unreached:%s)", regs[i]->name,
                      regs[i]->branches.count, unreached.empty() ? " none" : unreached.c_str());
        Check(unreached.empty(), line);
    }
    Check(!g_outOfRange, "no branch mark out of range");

    std::printf("%s\n", g_failed ? "FAILED" : "all passed");
    return g_failed ? 1 : 0;
}
