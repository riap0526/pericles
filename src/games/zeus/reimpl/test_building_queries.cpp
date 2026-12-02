// Offline test of games/zeus/reimpl/building_queries: our six building queries against what the disassembly of
// Zeus.exe 2.1.4.0 says they do, on a copy of the game's address range (core::site::g_imageShift) with a fake building
// array (no game, no DLL). The test places its data at addresses it writes as literals (not the implementation's
// constants). Hand-written cases with the whole eax as a literal and the exact count of every branch mark in each case
// (so that a mark on the wrong side, or a comparison that differs only when two values are equal, shows); random
// arrays against a model written a second way (the record address as building * 0x118 in 64 bits, taken modulo 2^32);
// no byte of the copy changes in any call; every branch mark reached. This checks our code against our reading of the
// original; that it is the same as the original is shown in the game (the comparison and the scan of core/reimpl).
// The type test of 0x40bcf0 is a matched function (matched/): the same cases, no branch marks.
#include "games/zeus/reimpl/building_queries.h"
#if defined(ZEUS_MATCHED_TESTS)
#include "games/zeus/reimpl/matched/matched.h"
#endif

#include "core/diag/autorun.h"
#include "core/hook/site.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>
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
using u16 = std::uint16_t;
using u32 = std::uint32_t;
using u64 = std::uint64_t;
using s16 = std::int16_t;
using s32 = std::int32_t;

int g_failed = 0;

void Check(bool ok, const char *what)
{
    std::printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) {
        ++g_failed;
    }
}

// The game's addresses as the disassembly has them (0x49b932, 0x48afb6, 0x48afe2, 0x48affc, 0x48b00f, 0x4e8d60,
// 0x40bcd2, 0x40bca2), written here again on purpose.
constexpr DWORD kLitBuildings = 0x92e658, kLitSize = 0x118;
constexpr DWORD kLitType = 0x92e668, kLitResource = 0x92e66a, kLitPrev = 0x92e690, kLitNext = 0x92e692,
                kLitLoads = 0x92e694;

// The copy of the game's range: from below building -1 to past building 32767 (the largest number a chain word can
// hold; the original reads it without a check).
constexpr DWORD kLow = 0x92e000;
constexpr DWORD kHigh = 0x11ef000;
std::vector<u8> g_memory(kHigh - kLow);

// The record's address the second way: building * 0x118 in 64 bits, modulo 2^32.
DWORD Field(u32 building, DWORD field)
{
    const u64 a = static_cast<u64>(building) * kLitSize + field;
    return static_cast<DWORD>(a & 0xffffffffu);
}
u16 &Word(DWORD address)
{
    if (address < kLow || address + 2 > kHigh) {
        std::printf("FAIL the test read 0x%08lx, outside its copy of the game's range\n",
                    static_cast<unsigned long>(address));
        std::exit(1);
    }
    return *reinterpret_cast<u16 *>(&g_memory[address - kLow]);
}
u16 &Type(s32 b)
{
    return Word(Field(static_cast<u32>(b), kLitType));
}
u16 &Prev(s32 b)
{
    return Word(Field(static_cast<u32>(b), kLitPrev));
}
u16 &Next(s32 b)
{
    return Word(Field(static_cast<u32>(b), kLitNext));
}
u16 &Good(s32 b)
{
    return Word(Field(static_cast<u32>(b), kLitResource));
}
u16 &Loads(s32 b)
{
    return Word(Field(static_cast<u32>(b), kLitLoads));
}

void Clear()
{
    std::memset(g_memory.data(), 0, g_memory.size());
}

// Each mark's count against want; the counts are added to total (the marks reached over all the cases).
bool SameMarks(const ri::BranchProbe &probe, const std::vector<long> &want, std::string *got, std::vector<long> &total)
{
    bool same = probe.OutOfRange() == 0;
    total.resize(want.size(), 0);
    for (std::size_t k = 0; k < want.size(); ++k) {
        const long c = probe.Count(static_cast<int>(k));
        *got += (k ? "," : "") + std::to_string(c);
        same = same && c == want[k];
        total[k] += c;
    }
    return same;
}

// One call with a probe: the whole eax and every mark's count against the literals; no byte of the copy changed.
template <typename F, typename... A>
void One(const char *fn, const char *what, int marks, std::vector<long> &total, u32 wantEax,
         const std::vector<long> &wantMarks, F *f, A... args)
{
    const std::vector<u8> before = g_memory;
    std::string got;
    bool marksOk;
    u32 eax;
    {
        ri::BranchProbe probe(marks);
        eax = static_cast<u32>(f(args...));
        marksOk = SameMarks(probe, wantMarks, &got, total);
    }
    const bool unchanged = before == g_memory;
    char line[400];
    std::snprintf(line, sizeof line, "%s: %s (eax %08x, want %08x; marks %s%s)", fn, what, eax, wantEax, got.c_str(),
                  unchanged ? "" : "; MEMORY CHANGED");
    Check(eax == wantEax && marksOk && unchanged && static_cast<int>(wantMarks.size()) == marks, line);
}

// --- building_main: marks 0 the chain ends, 1 a step, 2 again, 3 500 steps, 4 no step at all, 5 at least one step

void MainCases(std::vector<long> &t)
{
    const auto f = &zr::BuildingMain;
    Clear();
    One("main", "prev 0: the argument", 6, t, 5, {1, 0, 0, 0, 1, 0}, f, 5);
    Prev(5) = static_cast<u16>(-3);
    One("main", "prev negative (signed): the argument", 6, t, 5, {1, 0, 0, 0, 1, 0}, f, 5);
    Clear();
    Prev(7) = 6;
    Prev(6) = 5;
    One("main", "7 -> 6 -> 5: 5 after 2 steps", 6, t, 5, {1, 2, 2, 0, 0, 1}, f, 7);
    One("main", "0x20000007 reads building 7's record; the chain's numbers are words", 6, t, 5, {1, 2, 2, 0, 0, 1}, f,
        0x20000007);
    Prev(6) = static_cast<u16>(-3);
    One("main", "7 -> 6, 6's prev negative after a step: 6", 6, t, 6, {1, 1, 1, 0, 0, 1}, f, 7);
    Prev(6) = 0x8000;
    One("main", "7 -> 6, 6's prev 0x8000 (signed: -32768): 6", 6, t, 6, {1, 1, 1, 0, 0, 1}, f, 7);
    Clear();
    One("main", "0x20000005, no step: all 32 bits of the argument come back", 6, t, 0x20000005u, {1, 0, 0, 0, 1, 0}, f,
        0x20000005);
    Prev(-1) = 0;
    One("main", "-1, no step: 0xffffffff", 6, t, 0xffffffffu, {1, 0, 0, 0, 1, 0}, f, -1);
    Prev(-1) = 3;
    One("main", "-1 -> 3", 6, t, 3, {1, 1, 1, 0, 0, 1}, f, -1);
    Prev(4000) = 0;
    One("main", "4000 (past the array), no step: 4000", 6, t, 4000, {1, 0, 0, 0, 1, 0}, f, 4000);
    Prev(4000) = 0x7fff;
    One("main", "4000 -> 32767 (no range check)", 6, t, 0x7fff, {1, 1, 1, 0, 0, 1}, f, 4000);
    Clear();
    Prev(10) = 11;
    Prev(11) = 10;
    One("main", "a cycle 10 <-> 11: 0 after 500 steps", 6, t, 0, {0, 500, 499, 1, 0, 1}, f, 10);
    Clear();
    for (int i = 2; i <= 501; ++i) {
        Prev(i) = static_cast<u16>(i - 1);
    }
    One("main", "a chain of 499 steps (500 -> 1): 1", 6, t, 1, {1, 499, 499, 0, 0, 1}, f, 500);
    One("main", "a chain of exactly 500 steps (501 -> 1): 0, though it ends at 1", 6, t, 0, {0, 500, 499, 1, 0, 1}, f,
        501);
}

// --- building_storage_amount: marks 0 type 0x3a, 1 not, 2 <= 0x3c, 3 above, 4 <= 0x3e (15), 5 above (8), 6 the loop
// entered, 7 no next space, 8 a next space, 9 no good, 10 a good, 11 another good, 12 this good, 13 again, 14 done

// Building b of the type, its spaces in the order given (each one's next is the following one; the last one's next
// is end).
struct Space {
    s32 id;
    u16 good;
    u16 loads;
};
void Storage(s32 b, u16 type, const std::vector<Space> &spaces, u16 end = 0)
{
    Type(b) = type;
    Next(b) = spaces.empty() ? end : static_cast<u16>(spaces[0].id);
    for (std::size_t i = 0; i < spaces.size(); ++i) {
        Good(spaces[i].id) = spaces[i].good;
        Loads(spaces[i].id) = spaces[i].loads;
        Next(spaces[i].id) = i + 1 < spaces.size() ? static_cast<u16>(spaces[i + 1].id) : end;
    }
}
std::vector<Space> Spaces(int first, const std::vector<u16> &goods, const std::vector<u16> &loads)
{
    std::vector<Space> v;
    for (std::size_t i = 0; i < goods.size(); ++i) {
        v.push_back({first + static_cast<int>(i), goods[i], loads[i]});
    }
    return v;
}

void StorageCases(std::vector<long> &t)
{
    const auto f = &zr::BuildingStorageAmount;
    const char *n = "storage";
    Clear();
    Storage(100, 0x3a, Spaces(200, {5, 0, 5, 7, 0, 0, 5, 0}, {3, 9, 4, 1, 1, 1, 2, 1}));
    One(n, "type 0x3a, 8 spaces, good 5 in three: 3 + 4 + 2", 15, t, 9,
        {1, 0, 0, 0, 0, 0, 1, 0, 8, 4, 4, 1, 3, 7, 1}, f, 100, 5);
    One(n, "0x20000064 reads building 100's record", 15, t, 9, {1, 0, 0, 0, 0, 0, 1, 0, 8, 4, 4, 1, 3, 7, 1}, f,
        0x20000064, 5);
    One(n, "good 0 never matches a space without a good", 15, t, 0, {1, 0, 0, 0, 0, 0, 1, 0, 8, 4, 4, 4, 0, 7, 1}, f,
        100, 0);
    Clear();
    std::vector<u16> twos(15, 2), oneTo15;
    for (u16 i = 1; i <= 15; ++i) {
        oneTo15.push_back(i);
    }
    Storage(100, 0x3d, Spaces(200, twos, oneTo15));
    One(n, "type 0x3d: 15 spaces, 1 + .. + 15", 15, t, 120, {0, 1, 0, 1, 1, 0, 1, 0, 15, 0, 15, 0, 15, 14, 1}, f, 100,
        2);
    Clear();
    Storage(100, 0x3e, Spaces(200, std::vector<u16>(10, 2), std::vector<u16>(10, 3)));
    One(n, "type 0x3e, the chain ends after 10 of 15: 0 (the 30 added are dropped)", 15, t, 0,
        {0, 1, 0, 1, 1, 0, 1, 1, 10, 0, 10, 0, 10, 10, 0}, f, 100, 2);
    Clear();
    Storage(100, 0x3f, Spaces(200, {1, 2, 3, 4, 5, 6, 7, 8}, {1, 1, 1, 1, 1, 1, 1, 6}));
    One(n, "type 0x3f (above 0x3e): 8 spaces, only the last has good 8", 15, t, 6,
        {0, 1, 0, 1, 0, 1, 1, 0, 8, 0, 8, 7, 1, 7, 1}, f, 100, 8);
    Clear();
    Storage(100, 0x3b, Spaces(200, std::vector<u16>(8, 0), std::vector<u16>(8, 5)));
    One(n, "type 0x3b (<= 0x3c): no space has a good", 15, t, 0, {0, 1, 1, 0, 0, 0, 1, 0, 8, 8, 0, 0, 0, 7, 1}, f,
        100, 0);
    Clear();
    Storage(100, static_cast<u16>(-5), {});
    One(n, "type -5 (signed: <= 0x3c), no space at all: 0", 15, t, 0, {0, 1, 1, 0, 0, 0, 1, 1, 0, 0, 0, 0, 0, 0, 0},
        f, 100, 1);
    Storage(100, 0x3a, {}, static_cast<u16>(-1));
    One(n, "type 0x3a, the next space -1 (signed): 0", 15, t, 0, {1, 0, 0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 0, 0, 0}, f, 100,
        1);
    Clear();
    Storage(100, 0x3a, Spaces(200, {0xffff, 3, 3, 3, 3, 3, 3, 3}, {0xfffe, 1, 1, 1, 1, 1, 1, 1}));
    One(n, "good -1 matches the word 0xffff (sign-extended); loads -2 (signed)", 15, t, 0xfffffffeu,
        {1, 0, 0, 0, 0, 0, 1, 0, 8, 0, 8, 7, 1, 7, 1}, f, 100, -1);
    One(n, "good 0xffff does not match the word 0xffff (all 32 bits compared)", 15, t, 0,
        {1, 0, 0, 0, 0, 0, 1, 0, 8, 0, 8, 8, 0, 7, 1}, f, 100, 0xffff);
    One(n, "good 0x10003 does not match 3", 15, t, 0, {1, 0, 0, 0, 0, 0, 1, 0, 8, 0, 8, 8, 0, 7, 1}, f, 100, 0x10003);
    Clear();
    Storage(100, 0x3c, Spaces(200, std::vector<u16>(9, 4), std::vector<u16>(9, 1)));
    One(n, "type 0x3c with 9 spaces: the 9th is not looked at", 15, t, 8, {0, 1, 1, 0, 0, 0, 1, 0, 8, 0, 8, 0, 8, 7, 1},
        f, 100, 4);
    Clear();
    std::vector<Space> longChain = Spaces(201, std::vector<u16>(7, 5), std::vector<u16>(7, 1));
    longChain.insert(longChain.begin(), Space{0x7fff, 5, 10});
    Storage(100, 0x3a, longChain);
    One(n, "space 32767 in the chain (no range check)", 15, t, 17, {1, 0, 0, 0, 0, 0, 1, 0, 8, 0, 8, 0, 8, 7, 1}, f,
        100, 5);
    Clear();
    Storage(100, 0x3d, {{300, 5, 2}}, 300);
    One(n, "a space whose next is itself: counted 15 times (no cycle check)", 15, t, 30,
        {0, 1, 0, 1, 1, 0, 1, 0, 15, 0, 15, 0, 15, 14, 1}, f, 100, 5);
    Clear();
    Storage(-1, 0x3a, Spaces(200, std::vector<u16>(8, 6), std::vector<u16>(8, 0x7fff)));
    One(n, "building -1; loads 0x7fff eight times", 15, t, 8 * 0x7fff, {1, 0, 0, 0, 0, 0, 1, 0, 8, 0, 8, 0, 8, 7, 1},
        f, -1, 6);
    Clear();
    Storage(100, 0x3a, Spaces(200, std::vector<u16>(7, 5), std::vector<u16>(7, 1)));
    One(n, "type 0x3a, a chain of 7 of 8 spaces, all good 5: 0 (the 7 added are dropped)", 15, t, 0,
        {1, 0, 0, 0, 0, 0, 1, 1, 7, 0, 7, 0, 7, 7, 0}, f, 100, 5);
    Clear();
    Storage(100, 0x3a, Spaces(200, std::vector<u16>(8, 0x8000), std::vector<u16>(8, 1)));
    One(n, "good -32768 matches the word 0x8000 (sign-extended)", 15, t, 8, {1, 0, 0, 0, 0, 0, 1, 0, 8, 0, 8, 0, 8, 7, 1},
        f, 100, -32768);
    One(n, "good 0x8000 does not match the word 0x8000", 15, t, 0, {1, 0, 0, 0, 0, 0, 1, 0, 8, 0, 8, 8, 0, 7, 1}, f,
        100, 0x8000);
    Clear();
    Storage(4000, 0x3e, Spaces(300, std::vector<u16>(15, 9), std::vector<u16>(15, 2)));
    One(n, "building 4000 (past the array), type 0x3e: 15 x 2", 15, t, 30, {0, 1, 0, 1, 1, 0, 1, 0, 15, 0, 15, 0, 15, 14, 1},
        f, 4000, 9);
}

// --- the predicates

void SanctuaryCases(std::vector<long> &t)
{
    // marks 0 below 0x54, 1 not, 2 above 0x62, 3 not
    const auto f = &zr::BuildingIsSanctuary;
    const char *n = "sanctuary";
    Clear();
    const struct {
        u16 type;
        u32 eax;
        std::vector<long> marks;
    } kCases[] = {
        {0x53, 0x00, {1, 0, 0, 0}},          {0x54, 0x01, {0, 1, 0, 1}},       {0x5b, 0x01, {0, 1, 0, 1}},
        {0x62, 0x01, {0, 1, 0, 1}},          {0x63, 0x00, {0, 1, 1, 0}},       {0x00, 0x00, {1, 0, 0, 0}},
        {0xffff, 0xffffff00u, {1, 0, 0, 0}}, {0x154, 0x100, {0, 1, 1, 0}},     {0x7fff, 0x7f00, {0, 1, 1, 0}},
        {0x8000, 0xffff8000u, {1, 0, 0, 0}}, {0x8054, 0xffff8000u, {1, 0, 0, 0}},
    };
    char what[80];
    for (const auto &c : kCases) {
        Type(77) = c.type;
        std::snprintf(what, sizeof what, "type word 0x%04x", c.type);
        One(n, what, 4, t, c.eax, c.marks, f, 77);
    }
    Type(77) = 0x60;
    One(n, "0x2000004d reads building 77's record (eax from the type, not the argument)", 4, t, 1, {0, 1, 0, 1}, f,
        0x2000004d);
    Type(-1) = 0x55;
    One(n, "building -1", 4, t, 1, {0, 1, 0, 1}, f, -1);
    Type(4000) = 0x30;
    One(n, "building 4000", 4, t, 0, {1, 0, 0, 0}, f, 4000);
}

#if defined(ZEUS_MATCHED_TESTS)
void AgoraTypeCases(std::vector<long> &t)
{
    // A matched function (matched/): no branch marks; the offline comparison reaches every run of the original's code.
    const auto f = &zr::matched::building_type_is_agora;
    const char *n = "agora type";
    Clear();
    const struct {
        s32 type;
        u32 eax;
    } kCases[] = {
        {0x3e, 0}, {0x3f, 1},      {0x40, 1},    {0x41, 0},
        {0x1003f, 0}, {0x10040, 0}, {-1, 0},     {static_cast<s32>(0x8000003f), 0},
        {0, 0},
    };
    char what[80];
    for (const auto &c : kCases) {
        std::snprintf(what, sizeof what, "type 0x%08x (only the argument, all 32 bits)", static_cast<u32>(c.type));
        One(n, what, 0, t, c.eax, {}, f, c.type);
    }
}
#endif

void AgoraCases(std::vector<long> &tg, std::vector<long> &tc)
{
    // marks 0 not equal, 1 equal
    Clear();
    Type(100) = 0x40;
    One("grand agora", "type 0x40: (100 * 35 = 0xdac) & ~0xff | 1", 2, tg, 0xd01, {0, 1}, &zr::BuildingIsGrandAgora,
        100);
    One("common agora", "type 0x40: 0xd00", 2, tc, 0xd00, {1, 0}, &zr::BuildingIsCommonAgora, 100);
    One("grand agora", "0x20000064: the same record, eax 0x60000d01 (35 * 0x20000000 wraps)", 2, tg, 0x60000d01u,
        {0, 1}, &zr::BuildingIsGrandAgora, 0x20000064);
    Type(100) = 0x3f;
    One("grand agora", "type 0x3f: 0xd00", 2, tg, 0xd00, {1, 0}, &zr::BuildingIsGrandAgora, 100);
    One("common agora", "type 0x3f: 0xd01", 2, tc, 0xd01, {0, 1}, &zr::BuildingIsCommonAgora, 100);
    Type(100) = 0x140;
    One("grand agora", "type word 0x140 is not 0x40 (the whole word compared)", 2, tg, 0xd00, {1, 0},
        &zr::BuildingIsGrandAgora, 100);
    Type(100) = 0x13f;
    One("common agora", "type word 0x13f is not 0x3f", 2, tc, 0xd00, {1, 0}, &zr::BuildingIsCommonAgora, 100);
    Type(-1) = 0x3f;
    One("common agora", "building -1: -35 = 0xffffffdd, eax 0xffffff01", 2, tc, 0xffffff01u, {0, 1},
        &zr::BuildingIsCommonAgora, -1);
    Type(4000) = 0x40;
    One("grand agora", "building 4000: 140000 = 0x222e0, eax 0x22201", 2, tg, 0x22201, {0, 1},
        &zr::BuildingIsGrandAgora, 4000);
    Type(7) = 0x3f;
    One("grand agora", "building 7 (35 * 7 = 0xf5): eax 0", 2, tg, 0, {1, 0}, &zr::BuildingIsGrandAgora, 7);
    // Types on both sides of the value (a "<=" or ">=" in place of "==" would pass the cases above for one of them).
    for (const u16 type : {0x3e, 0x00, 0xffff, 0x41}) {
        Type(100) = type;
        char what[80];
        std::snprintf(what, sizeof what, "type word 0x%04x is neither 0x3f nor 0x40", type);
        One("grand agora", what, 2, tg, 0xd00, {1, 0}, &zr::BuildingIsGrandAgora, 100);
        One("common agora", what, 2, tc, 0xd00, {1, 0}, &zr::BuildingIsCommonAgora, 100);
    }
    Type(-1) = 0x40;
    One("grand agora", "building -1: eax 0xffffff01", 2, tg, 0xffffff01u, {0, 1}, &zr::BuildingIsGrandAgora, -1);
    Type(4000) = 0x3f;
    One("common agora", "building 4000: eax 0x22201", 2, tc, 0x22201, {0, 1}, &zr::BuildingIsCommonAgora, 4000);
}

// --- random arrays against the model (the record address the second way, the loops written as the description says)

u32 ModelMain(u32 b)
{
    u32 cur = b;
    for (int steps = 1;; ++steps) {
        const s32 p = static_cast<s16>(Word(Field(cur, kLitPrev)));
        if (p <= 0) {
            return cur;
        }
        if (steps == 500) {
            return 0;
        }
        cur = static_cast<u32>(p);
    }
}
u32 ModelStorage(u32 b, u32 good)
{
    const s32 type = static_cast<s16>(Word(Field(b, kLitType)));
    const int spaces = type == 0x3d || type == 0x3e ? 15 : 8;
    u32 sum = 0, cur = b;
    for (int i = 0; i < spaces; ++i) {
        const s32 next = static_cast<s16>(Word(Field(cur, kLitNext)));
        if (next <= 0) {
            return 0;
        }
        cur = static_cast<u32>(next);
        const u16 g = Word(Field(cur, kLitResource));
        if (g != 0 && static_cast<u32>(static_cast<s16>(g)) == good) {
            sum += static_cast<u32>(static_cast<s32>(static_cast<s16>(Word(Field(cur, kLitLoads)))));
        }
    }
    return sum;
}
u32 ModelSanctuary(u32 b)
{
    const s32 type = static_cast<s16>(Word(Field(b, kLitType)));
    return (static_cast<u32>(type) & 0xffffff00u) | (type >= 0x54 && type <= 0x62 ? 1u : 0u);
}
#if defined(ZEUS_MATCHED_TESTS)
u32 ModelAgoraType(u32 type)
{
    return type == 0x3f || type == 0x40 ? 1u : 0u;
}
#endif
u32 ModelTypeIs(u32 b, u16 value)
{
    const u32 high = static_cast<u32>((static_cast<u64>(b) * 35u) & 0xffffff00u);
    return high | (Word(Field(b, kLitType)) == value ? 1u : 0u);
}

void Random()
{
    std::mt19937 rng(0x5eed0003u);
    long calls = 0, wrong[6] = {0, 0, 0, 0, 0, 0}, changed = 0;
    const u16 kTypes[] = {0x3a, 0x3b, 0x3c, 0x3d, 0x3e, 0x3f, 0x40, 0x41, 0x53, 0x54, 0x62, 0x63, 0, 0xffff, 0x8000};
    for (int run = 0; run < 200; ++run) {
        Clear();
        for (int i = -1; i <= 4000; ++i) {
            const u32 r = rng() % 100;
            Type(i) = r < 70 ? kTypes[rng() % (sizeof kTypes / sizeof kTypes[0])] : static_cast<u16>(rng());
            // prev: mostly 0 (a main building) or a lower number, some negative, a few cycles or far numbers (up to
            // 32767: past the array, where the records are 0, so a chain ends there)
            const u32 p = rng() % 100;
            Prev(i) = p < 50   ? 0
                      : p < 80 ? static_cast<u16>(i > 1 ? 1 + rng() % (i - 1) : 0)
                      : p < 90 ? static_cast<u16>(-static_cast<int>(1 + rng() % 5))
                      : p < 98 ? static_cast<u16>(1 + rng() % 4000)
                               : static_cast<u16>(4001 + rng() % (0x7fff - 4000));
            const u32 q = rng() % 100;
            Next(i) = q < 20   ? static_cast<u16>(-static_cast<int>(rng() % 3))
                      : q < 98 ? static_cast<u16>(1 + rng() % 4000)
                               : static_cast<u16>(4001 + rng() % (0x7fff - 4000));
            Good(i) = rng() % 3 == 0 ? 0 : static_cast<u16>(rng() % 4 == 0 ? rng() : rng() % 40);
            Loads(i) = static_cast<u16>(rng() % 5 == 0 ? rng() : rng() % 33);
        }
        const std::vector<u8> before = g_memory;
        for (int k = 0; k < 400; ++k) {
            u32 b = static_cast<u32>(static_cast<s32>(rng() % 4002) - 1);
            if (k % 50 == 0) {
                b += 0x20000000u * (1 + rng() % 7);
            }
            const u32 good = k % 40 == 0 ? rng() : static_cast<u32>(static_cast<s32>(rng() % 42) - 1);
            const u32 type = k % 3 == 0 ? rng() : static_cast<u32>(static_cast<s32>(rng() % 200) - 50);
            wrong[0] += static_cast<u32>(zr::BuildingMain(static_cast<int>(b))) != ModelMain(b);
            wrong[1] += static_cast<u32>(zr::BuildingStorageAmount(static_cast<int>(b), static_cast<int>(good))) !=
                        ModelStorage(b, good);
            wrong[2] += static_cast<u32>(zr::BuildingIsSanctuary(static_cast<int>(b))) != ModelSanctuary(b);
#if defined(ZEUS_MATCHED_TESTS)
            wrong[3] +=
                static_cast<u32>(zr::matched::building_type_is_agora(static_cast<int>(type))) != ModelAgoraType(type);
#else
            static_cast<void>(type);
#endif
            wrong[4] += static_cast<u32>(zr::BuildingIsGrandAgora(static_cast<int>(b))) != ModelTypeIs(b, 0x40);
            wrong[5] += static_cast<u32>(zr::BuildingIsCommonAgora(static_cast<int>(b))) != ModelTypeIs(b, 0x3f);
            calls += 6;
        }
        changed += before != g_memory;
    }
    char line[300];
    std::snprintf(line, sizeof line,
                  "random arrays (200 x 400 x 6 = %ld calls): different main %ld, storage %ld, sanctuary %ld, agora "
                  "type %ld, grand %ld, common %ld; runs with a byte changed %ld",
                  calls, wrong[0], wrong[1], wrong[2], wrong[3], wrong[4], wrong[5], changed);
    Check(!wrong[0] && !wrong[1] && !wrong[2] && !wrong[3] && !wrong[4] && !wrong[5] && !changed, line);
}

// The marks never reached over all the cases.
void AllMarks(const char *fn, const std::vector<long> &total, int n)
{
    std::string s;
    for (int k = 0; k < n; ++k) {
        if (k >= static_cast<int>(total.size()) || total[k] == 0) {
            s += ' ' + std::to_string(k);
        }
    }
    char line[200];
    std::snprintf(line, sizeof line, "%s: every one of the %d branch marks reached (unreached:%s)", fn, n,
                  s.empty() ? " none" : s.c_str());
    Check(s.empty() && static_cast<int>(total.size()) == n, line);
}

} // namespace

int main()
{
    core::site::g_imageShift = reinterpret_cast<DWORD>(g_memory.data()) - kLow;

    // The registrations (the fields the game's code is checked against when they are installed).
    struct Want {
        const ri::Replaced *r;
        const char *name;
        DWORD address;
        u8 first[8];
        int args, branches;
        const void *fn;
    };
    const Want kWant[] = {
        {&zr::kBuildingMain, "building_main", 0x49b920, {0x8b, 0x44, 0x24, 0x04, 0x33, 0xd2, 0x8d, 0x0c}, 1, 6,
         reinterpret_cast<const void *>(&zr::BuildingMain)},
        {&zr::kBuildingStorageAmount, "building_storage_amount", 0x48afa0,
         {0x8b, 0x4c, 0x24, 0x04, 0x53, 0x56, 0x57, 0x8d}, 2, 15,
         reinterpret_cast<const void *>(&zr::BuildingStorageAmount)},
        {&zr::kBuildingIsSanctuary, "building_is_sanctuary", 0x4e8d50, {0x8b, 0x4c, 0x24, 0x04, 0x8d, 0x04, 0xcd, 0x00},
         1, 4, reinterpret_cast<const void *>(&zr::BuildingIsSanctuary)},
#if defined(ZEUS_MATCHED_TESTS)
        {&zr::kBuildingTypeIsAgora, "building_type_is_agora", 0x40bcf0, {0x8b, 0x44, 0x24, 0x04, 0x83, 0xf8, 0x3f, 0x74},
         1, 0, reinterpret_cast<const void *>(&zr::matched::building_type_is_agora)},
#endif
        {&zr::kBuildingIsGrandAgora, "building_is_grand_agora", 0x40bcc0,
         {0x8b, 0x4c, 0x24, 0x04, 0x8d, 0x04, 0xcd, 0x00}, 1, 2,
         reinterpret_cast<const void *>(&zr::BuildingIsGrandAgora)},
        {&zr::kBuildingIsCommonAgora, "building_is_common_agora", 0x40bc90,
         {0x8b, 0x4c, 0x24, 0x04, 0x8d, 0x04, 0xcd, 0x00}, 1, 2,
         reinterpret_cast<const void *>(&zr::BuildingIsCommonAgora)},
    };
    for (const Want &w : kWant) {
        const ri::Replaced &r = *w.r;
        char line[200];
        std::snprintf(line, sizeof line,
                      "registration %s: address, first bytes, __cdecl with %d argument(s), pure without memory, "
                      "our function, the whole eax compared, no callees, Branches(%d)",
                      w.name, w.args, w.branches);
        Check(std::strcmp(r.name, w.name) == 0 && r.address == w.address &&
                  std::memcmp(r.expect, w.first, 8) == 0 && r.convention.conv == ri::Conv::kCdecl &&
                  r.convention.args == w.args && r.impl.kind == ri::Kind::kPure && r.impl.writeCount == 0 &&
                  r.impl.fn == w.fn && r.compare.mask == 0xffffffffu && r.calls.count == 0 &&
                  r.branches.count == w.branches,
              line);
    }
    Check(zr::kBuildings == kLitBuildings && zr::kBuildingSize == kLitSize &&
              zr::kBuildings + zr::kBuildingType == kLitType && zr::kBuildings + zr::kBuildingResource == kLitResource &&
              zr::kBuildings + zr::kBuildingPrevPart == kLitPrev && zr::kBuildings + zr::kBuildingNextPart == kLitNext &&
              zr::kBuildings + zr::kBuildingLoads == kLitLoads,
          "constants: the implementation's addresses are the disassembly's");

    std::vector<long> tMain, tStorage, tSanctuary, tAgoraType, tGrand, tCommon;
    MainCases(tMain);
    AllMarks("main", tMain, zr::kBuildingMain.branches.count);
    StorageCases(tStorage);
    AllMarks("storage", tStorage, zr::kBuildingStorageAmount.branches.count);
    SanctuaryCases(tSanctuary);
    AllMarks("sanctuary", tSanctuary, zr::kBuildingIsSanctuary.branches.count);
#if defined(ZEUS_MATCHED_TESTS)
    AgoraTypeCases(tAgoraType);
    AllMarks("agora type", tAgoraType, zr::kBuildingTypeIsAgora.branches.count);
#endif
    AgoraCases(tGrand, tCommon);
    AllMarks("grand agora", tGrand, zr::kBuildingIsGrandAgora.branches.count);
    AllMarks("common agora", tCommon, zr::kBuildingIsCommonAgora.branches.count);
    Random();

    std::printf("%s\n", g_failed ? "FAILED" : "all passed");
    return g_failed ? 1 : 0;
}
