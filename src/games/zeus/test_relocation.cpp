// Offline test of moving the limit tables (core/hook/relocate.h, games/zeus/relocation.cpp). No game, no DLL.
//
//   test_relocation.exe                 the mechanism on a small made-up image: every check that must move nothing,
//                                       the move itself, the old place made unreadable, the baseline that only
//                                       reserves, and site.h's Map, Unmap, Expected, CopyFromGame and UnmapPointer;
//                                       a new place too near the old one, to the byte; the next places when the
//                                       first ones are refused, as the system gives them;
//                                       LimitTable (core/hook/limit_table.h) in four layouts, and the game's tables
//                                       (games/zeus/limit_tables.h) against the list's
//   test_relocation.exe --saves <list>  the saves named in this file (UTF-8, one path a line): which of them the check
//                                       before the game reads one would refuse, and how long it takes
//   test_relocation.exe --exe <Zeus.exe> the game layer's list on your own Zeus.exe 2.1.4.0 (read only; its image is
//                                       copied into memory of this program): every field and data word holds what the
//                                       list says, then the move runs on the copy and every field, kept field and
//                                       data word is checked afterwards, and the game's own int_to_text prints
//                                       numbers around ten million (its 10000000 looks like a building's address);
//                                       a monster's random building (test_random_building.cpp) in both layouts
#include "core/hook/limit_table.h"
#include "core/hook/relocate.h"
#include "core/hook/site.h"
#include "core/hook/test_places.h"
#include "core/log.h"
#include "core/platform/exe_identity.h"
#include "games/zeus/limit_tables.h"
#include "games/zeus/relocation.h"
#include "games/zeus/save_svx.h"
#include "games/zeus/test_larger_tables.h"
#include "games/zeus/test_limit_shift.h"
#include "games/zeus/test_random_building.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>


extern "C" void zeus_after_save_copy(void); // games/zeus/relocation.cpp: what the hook after the save copy runs

namespace core::output { // the exe check's notice is not shown here (stub)
void SetNoticeFromFirstFrame(const char *, unsigned)
{
}
} // namespace core::output

namespace {

namespace rl = core::relocate;
namespace cs = core::site;

int g_fails = 0;

void Check(bool ok, const char *what)
{
    std::printf("%-78s %s\n", what, ok ? "ok" : "FAILED");
    g_fails += ok ? 0 : 1;
}

DWORD Get(DWORD gameAddress)
{
    DWORD v;
    std::memcpy(&v, reinterpret_cast<const void *>(gameAddress + cs::g_imageShift), 4);
    return v;
}

void Put(DWORD gameAddress, DWORD v)
{
    std::memcpy(reinterpret_cast<void *>(gameAddress + cs::g_imageShift), &v, 4);
}

DWORD Protection(DWORD gameAddress)
{
    MEMORY_BASIC_INFORMATION mbi{};
    VirtualQuery(reinterpret_cast<void *>(gameAddress + cs::g_imageShift), &mbi, sizeof(mbi));
    return mbi.Protect;
}

// --- the made-up image: 0x400000 .. 0x420000 of game addresses
//   code 0x401000 .. 0x403000: fields at 0x401010 (table A), 0x401020 (table A's loop end, in B), 0x401031 (table B,
//     not aligned), 0x401100 (kept: table C's loop end, in A)
//   C (not moved) 0x408000 .. 0x408100, A 0x408100 .. 0x40a100, B 0x40a100 .. 0x40c000
//   data word 0x410000 holds A's start
constexpr DWORD kBase = 0x400000, kSize = 0x20000;
constexpr DWORD kCodeLow = 0x401000, kCodeHigh = 0x403000;
constexpr DWORD kA = 0x408100, kAEnd = 0x40a100, kB = 0x40a100, kBEnd = 0x40c000, kC = 0x408000;

// (entries of one byte: with the free space Image() keeps on either side of the copy, the span is never too near it,
// wherever the system puts it; OldPlace has others)
const rl::Table kTablesT[] = {{"A", kA, kAEnd, 1}, {"B", kB, kBEnd, 1}};
const cs::MovedField kFieldsT[] = {{0x401010, 0}, {0x401020, 0}, {0x401031, 1}};
const rl::Kept kKeptT[] = {{0x401100, kA + 4, kA + 4}};
const rl::DataWord kDataT[] = {{0x410000, kA}};

BYTE *g_image = nullptr;

void Image()
{
    if (!g_image) {
        // In the middle of 1 MB reserved: no span the system places comes within half of that.
        BYTE *around = static_cast<BYTE *>(VirtualAlloc(nullptr, 0x100000, MEM_RESERVE, PAGE_NOACCESS));
        g_image = around ? static_cast<BYTE *>(VirtualAlloc(around + 0x80000, kSize, MEM_COMMIT, PAGE_READWRITE)) : nullptr;
    }
    DWORD was = 0;
    VirtualProtect(g_image, kSize, PAGE_READWRITE, &was); // the last case left the code read-only or a page unreadable
    std::memset(g_image, 0, kSize);
    cs::g_imageShift = reinterpret_cast<DWORD>(g_image) - kBase;
    DWORD old = 0;
    VirtualProtect(g_image + (kCodeLow - kBase), kCodeHigh - kCodeLow, PAGE_EXECUTE_READ, &old);
    VirtualProtect(g_image + (kCodeLow - kBase), kCodeHigh - kCodeLow, PAGE_EXECUTE_READWRITE, &old);
    Put(0x401010, kA + 0x10);
    Put(0x401020, kAEnd + 2); // a loop end: its value is in B, it belongs to A
    Put(0x401031, kB + 0x24);
    Put(0x401100, kA + 4);    // C's loop end: kept
    VirtualProtect(g_image + (kCodeLow - kBase), kCodeHigh - kCodeLow, PAGE_EXECUTE_READ, &old);
    Put(0x410000, kA);
    Put(kA + 0x40, 0x12345678); // content that must be copied to the new place
    Put(kB + 0x80, 0x9abcdef0);
}

rl::Plan TestPlan()
{
    rl::Plan p{kTablesT, 2, kFieldsT, 3, 0, kKeptT, 1, kDataT, 1, kCodeLow, kCodeHigh, 0x10};
    p.valuesHash = rl::ValuesHash(p);
    return p;
}

// The switch as the test runner gives it: padded with spaces to 400 characters in a traced run.
void Switch()
{
    struct Case {
        const wchar_t *value;
        int pad;
        rl::Mode want;
    } cases[] = {{L"moved", 0, rl::Mode::kMoved},
                 {L"moved_guarded", 0, rl::Mode::kMovedGuarded}, {L"reserved", 0, rl::Mode::kReserved},
                 {L"moved_guarded", 375, rl::Mode::kMovedGuarded}, {L"reserved", 383, rl::Mode::kReserved},
                 {L"move", 0, rl::Mode::kOff},           
                 {L"off", 380, rl::Mode::kOff},          {L"enlarged", 0, rl::Mode::kEnlarged},
                 {L"enlarged_guarded", 300, rl::Mode::kEnlargedGuarded},
                 {L"enlarged_layout", 0, rl::Mode::kEnlargedLayout},
                 {L"enlarged_layout_guarded", 0, rl::Mode::kEnlargedLayoutGuarded},
                 {L"enlarged_reserved", 0, rl::Mode::kEnlargedReserved}, {L"enlarge", 0, rl::Mode::kOff}};
    bool ok = true;
    for (const Case &c : cases) {
        std::wstring v = std::wstring(c.value) + std::wstring(c.pad, L' ');
        SetEnvironmentVariableW(L"IMPRESSIONS_LIMIT_TABLES", v.c_str());
        // Whatever the game's default is: a variable that says something goes first.
        ok = ok && rl::Requested(rl::Mode::kOff) == c.want && rl::Requested(rl::Mode::kEnlarged) == c.want;
    }
    Check(ok, "the switch: every mode, padded with spaces to a traced run's length too; others off");
    ok = true;
    for (const wchar_t *blank : {static_cast<const wchar_t *>(nullptr), L"", L"     "}) {
        SetEnvironmentVariableW(L"IMPRESSIONS_LIMIT_TABLES", blank);
        ok = ok && rl::Requested(rl::Mode::kOff) == rl::Mode::kOff &&
             rl::Requested(rl::Mode::kEnlarged) == rl::Mode::kEnlarged;
    }
    SetEnvironmentVariableW(L"IMPRESSIONS_LIMIT_TABLES", nullptr);
    Check(ok, "the switch: not set or blank: the game's own default");
}

void Mechanism()
{
    // Nothing moves: off, not at the entry point, not the tested exe, a wrong hash, a kept field changed, a data word
    // changed, a field outside its table.
    struct Case {
        const char *what;
        rl::Mode mode;
        bool atEntry, tested;
        int spoil; // 0 none, 1 hash, 2 kept, 3 data, 4 a field far from its table
    } cases[] = {
        {"mechanism: off: nothing moved", rl::Mode::kOff, true, true, 0},
        {"mechanism: not at the exe's entry point: nothing moved", rl::Mode::kMoved, false, true, 0},
        {"mechanism: not the tested exe: nothing moved", rl::Mode::kMoved, true, false, 0},
        {"mechanism: a field's value is not the list's (hash): nothing moved", rl::Mode::kMoved, true, true, 1},
        {"mechanism: a kept field changed: nothing moved", rl::Mode::kMoved, true, true, 2},
        {"mechanism: a data word changed: nothing moved", rl::Mode::kMoved, true, true, 3},
        {"mechanism: a field's value far from its table: nothing moved", rl::Mode::kMoved, true, true, 4},
    };
    for (const Case &c : cases) {
        Image();
        rl::Plan p = TestPlan();
        DWORD old = 0;
        VirtualProtect(g_image + (kCodeLow - kBase), kCodeHigh - kCodeLow, PAGE_EXECUTE_READWRITE, &old);
        if (c.spoil == 1) {
            Put(0x401010, kA + 0x14);
        }
        if (c.spoil == 2) {
            Put(0x401100, kA + 8);
        }
        if (c.spoil == 4) {
            Put(0x401031, kBEnd + 0x100);
            p.valuesHash = rl::ValuesHash(p); // the hash agrees: only the range check can refuse it
        }
        VirtualProtect(g_image + (kCodeLow - kBase), kCodeHigh - kCodeLow, PAGE_EXECUTE_READ, &old);
        if (c.spoil == 3) {
            Put(0x410000, kA + 1);
        }
        std::vector<BYTE> before(g_image, g_image + kSize);
        const bool moved = rl::Run(p, c.mode, c.atEntry, c.tested);
        Check(!moved && cs::g_movedCount == 0 && std::memcmp(before.data(), g_image, kSize) == 0 &&
                  Protection(kCodeLow) == PAGE_EXECUTE_READ,
              c.what);
        rl::ResetForTest();
    }

    // reserved: the memory, nothing moved.
    Image();
    {
        rl::Plan p = TestPlan();
        std::vector<BYTE> before(g_image, g_image + kSize);
        const bool moved = rl::Run(p, rl::Mode::kReserved, true, true);
        Check(!moved && cs::g_movedCount == 0 && std::memcmp(before.data(), g_image, kSize) == 0 &&
                  cs::Map(kA) == kA,
              "mechanism: reserved: nothing moved, Map changes nothing");
        rl::ResetForTest();
    }

    // moved.
    Image();
    rl::Plan p = TestPlan();
    const bool moved = rl::Run(p, rl::Mode::kMoved, true, true);
    const DWORD d = cs::g_movedCount ? cs::g_moved[0].shift : 0;
    Check(moved && d != 0 && cs::g_movedCount == 2 && cs::g_moved[1].shift == d, "mechanism: moved, one distance");
    Check(Get(0x401010) == kA + 0x10 + d && Get(0x401020) == kAEnd + 2 + d && Get(0x401031) == kB + 0x24 + d,
          "mechanism: every field shifted (a loop end in the next table too)");
    Check(Get(0x401100) == kA + 4, "mechanism: the kept field keeps its value");
    Check(Get(0x410000) == kA + d, "mechanism: the data word shifted");
    Check(Protection(kCodeLow) == PAGE_EXECUTE_READ, "mechanism: the code's protection is back");
    Check(*cs::At<DWORD>(kA + 0x40) == 0x12345678 && *cs::At<DWORD>(kB + 0x80) == 0x9abcdef0,
          "mechanism: the contents copied; At<T>() reads the new place");
    Check(reinterpret_cast<DWORD>(cs::At<BYTE>(kA)) == kA + d + cs::g_imageShift, "mechanism: At<T>() maps");
    const cs::Var<DWORD> v{kB + 0x80};
    Check(*v == 0x9abcdef0, "mechanism: Var<T> maps");
    Check(cs::Map(kC) == kC && cs::Map(kAEnd + d) == kAEnd + d && cs::Map(kCodeLow) == kCodeLow,
          "mechanism: Map leaves other addresses and new ones alone");
    Check(cs::Unmap(kA + 5 + d) == kA + 5 && cs::Unmap(kC) == kC && cs::Unmap(kA + 5) == kA + 5,
          "mechanism: Unmap is Map's inverse, other addresses stay");
    {
        // Expected: the known bytes of a hook at 0x40100e (8 bytes: the field 0x401010 inside), at 0x401030 (the
        // field 0x401031 inside), and at 0x401012 (the field 0x401010 only half inside).
        BYTE k[8], e[8];
        std::memcpy(k, "\x90\x90\x10\x81\x40\x00\x90\x90", 8); // 0x40100e .. 0x401015 with 0x408110 at +2
        cs::Expected(0x40100e, k, e, 8);
        DWORD f;
        std::memcpy(&f, e + 2, 4);
        Check(f == kA + 0x10 + d && e[0] == 0x90 && e[7] == 0x90, "mechanism: Expected shifts a field inside");
        std::memcpy(k, "\x00\x00\x90\x90\x90\x90\x90\x90", 8); // 0x401012: the field's last two bytes
        cs::Expected(0x401012, k, e, 8);
        const DWORD now = Get(0x401010);
        Check(std::memcmp(e, reinterpret_cast<const BYTE *>(&now) + 2, 2) == 0 && e[2] == 0x90,
              "mechanism: Expected takes a field only partly inside from the code");
        std::memcpy(k, "\x90\x90\x90\x90\x90\x90\x90\x90", 8);
        cs::Expected(0x401200, k, e, 8);
        Check(std::memcmp(e, k, 8) == 0, "mechanism: Expected leaves bytes without a field alone");
    }
    {
        // CopyFromGame across C (old place) and A (new place); UnmapPointer on a pointer to A's new place.
        std::vector<BYTE> copy(0x200);
        cs::CopyFromGame(copy.data(), kA - 0x100, copy.size());
        DWORD w;
        std::memcpy(&w, copy.data() + 0x140, 4);
        Check(w == 0x12345678, "mechanism: CopyFromGame reads a moved table at its new place");
        Check(cs::UnmapPointer(kA + 0x20 + d + cs::g_imageShift) == kA + 0x20 + cs::g_imageShift &&
                  cs::UnmapPointer(kC + cs::g_imageShift) == kC + cs::g_imageShift,
              "mechanism: UnmapPointer puts a pointer to the new place back, others stay");
    }
    rl::ResetForTest();

    // moved_guarded: the old place's whole pages unreadable (A's page 0x409000; B's 0x40b000).
    Image();
    p = TestPlan();
    Check(rl::Run(p, rl::Mode::kMovedGuarded, true, true) && Protection(0x409000) == PAGE_NOACCESS &&
              Protection(0x40b000) == PAGE_NOACCESS && Protection(kC) != PAGE_NOACCESS,
          "mechanism: moved_guarded: the old pages unreadable, C's page not");
    rl::ResetForTest();
}

// --- the larger layout on the made-up image: A from 32 to 64 records of 0x100 bytes, B a matrix of 31 rows that grow
// from 0x100 to 0x180 bytes. 0x401020 is A's loop end; the numbers: 0x401040 a limit (32 -> 64), 0x401050 a row's
// length, 0x401061 the count of a shift (one byte, other bytes after it).
const DWORD kNewSizesT[] = {0x4000, 31 * 0x180};
const rl::Growth kGrowthsT[] = {{0, 0x2000, true}};
const rl::GrownField kGrownT[] = {{0x401020, 0}};
const rl::Number kNumbersT[] = {{0x401040, 4, true, 32, 64}, {0x401050, 4, false, 0x100, 0x180},
                                {0x401061, 1, false, 5, 6}};
const rl::Rows kRowsT[] = {{1, 31, 0x100, 0x180}};
const cs::EnlargedTable kCountsT[] = {{kA, 64}};

void Larger()
{
    struct Case {
        const char *what;
        int spoil; // 0 the plan as it is, 1 a number another value, 2 two numbers overlap, 3 the rows do not add up,
                   // 4 a grown field that is not in the list, 5 no larger layout, 6 a number over a field, 7 the hash
    } cases[] = {{"larger: a number of the code is another one: nothing moved", 1},
                 {"larger: two numbers overlap: nothing moved", 2},
                 {"larger: a matrix's rows do not add up: nothing moved", 3},
                 {"larger: a grown field is not in the list: nothing moved", 4},
                 {"larger: a plan without a larger layout: nothing moved", 5},
                 {"larger: a number over a field: nothing moved", 6},
                 {"larger: a field's value is not the list's: nothing moved", 7}};
    const auto numbers = [] {
        Image();
        DWORD old = 0;
        VirtualProtect(g_image + (kCodeLow - kBase), kCodeHigh - kCodeLow, PAGE_EXECUTE_READWRITE, &old);
        Put(0x401040, 32);
        Put(0x401050, 0x100);
        Put(0x401060, 0x9090'05e1); // e1 05 90 90: the shift's count and what follows it
        VirtualProtect(g_image + (kCodeLow - kBase), kCodeHigh - kCodeLow, PAGE_EXECUTE_READ, &old);
        Put(kB + 5 * 0x100 + 0x20, 0x55667788); // row 5
    };
    const rl::Enlarge larger{kNewSizesT, kGrowthsT, 1, kGrownT, 1, kNumbersT, 3, kRowsT, 1, kCountsT, 1};
    for (const Case &c : cases) {
        numbers();
        rl::Plan p = TestPlan();
        rl::Enlarge e = larger;
        rl::Number n[3] = {kNumbersT[0], kNumbersT[1], kNumbersT[2]};
        const rl::Rows rows[] = {{1, 31, 0x100, 0x170}};
        const rl::GrownField grown[] = {{0x401024, 0}};
        e.numbers = n;
        n[0].from = c.spoil == 1 ? 33 : 32;
        n[1].address = c.spoil == 2 ? 0x401042 : c.spoil == 6 ? 0x401012 : 0x401050;
        if (c.spoil == 6) { // sorted: the one over the field 0x401010 first
            std::swap(n[0], n[1]);
        }
        e.rows = c.spoil == 3 ? rows : kRowsT;
        e.fields = c.spoil == 4 ? grown : kGrownT;
        p.enlarge = c.spoil == 5 ? nullptr : &e;
        p.valuesHash += c.spoil == 7;
        std::vector<BYTE> before(g_image, g_image + kSize);
        const bool moved = rl::Run(p, rl::Mode::kEnlarged, true, true);
        Check(!moved && cs::g_movedCount == 0 && !cs::g_largerLayout && cs::g_enlargedCount == 0 &&
                  std::memcmp(before.data(), g_image, kSize) == 0,
              c.what);
        rl::ResetForTest();
    }

    rl::Plan p = TestPlan();
    for (const rl::Mode mode : {rl::Mode::kEnlargedReserved, rl::Mode::kEnlargedLayout, rl::Mode::kEnlarged,
                                rl::Mode::kEnlargedGuarded}) {
        const bool counts = mode == rl::Mode::kEnlarged || mode == rl::Mode::kEnlargedGuarded;
        numbers();
        p = TestPlan();
        p.enlarge = &larger;
        std::vector<BYTE> before(g_image, g_image + kSize);
        const bool moved = rl::Run(p, mode, true, true);
        if (mode == rl::Mode::kEnlargedReserved) {
            Check(!moved && !cs::g_largerLayout && cs::g_largerMemory && cs::g_movedCount == 0 &&
                      std::memcmp(before.data(), g_image, kSize) == 0,
                  "larger: enlarged_reserved: nothing moved");
            const cs::LimitTable t{kA, 4, 32};
            Check(t.Count() == 32 && t.LargerCount() == 64,
                  "larger: enlarged_reserved: the game's count kept, the larger layout's count known (memory by it)");
            rl::ResetForTest();
            continue;
        }
        const DWORD a = cs::Map(kA), b = cs::Map(kB);
        Check(moved && cs::g_largerLayout && cs::g_movedCount == 32 && a != kA && b == a + 0x4000,
              "larger: A first, B right after A's new end (as the old tables touch), one range per row of B");
        Check(Get(0x401010) == a + 0x10 && Get(0x401031) == b + 0x24 && Get(0x401020) == a + (counts ? 0x4002 : 0x2002) &&
                  Get(0x401100) == kA + 4 && Get(0x410000) == a,
              counts ? "larger: the fields: A's loop end is the new end" : "larger: only the layout: A's loop ends where it did");
        Check(Get(0x401040) == (counts ? 64u : 32u) && Get(0x401050) == 0x180 && Get(0x401060) == 0x9090'06e1,
              counts ? "larger: the numbers: the limit, the row, the shift's one byte"
                     : "larger: only the layout: the row and the shift, not the limit");
        Check(*cs::At<DWORD>(kA + 0x40) == 0x12345678 && Get(b + 5 * 0x180 + 0x20) == 0x55667788 &&
                  *cs::At<DWORD>(kB + 5 * 0x100 + 0x20) == 0x55667788,
              "larger: the contents, a row of B at its new place");
        bool back = true;
        for (DWORD at = kA; at < kBEnd; at += 0x34) {
            back = back && cs::Unmap(cs::Map(at)) == at;
        }
        Check(back && cs::Unmap(a + 0x2010) == a + 0x2010 && cs::Map(a + 0x2010) == a + 0x2010,
              "larger: Unmap is Map's inverse; a record past the old count is in no old place");
        constexpr cs::LimitTable table{kA, 0x100, 32};
        Check(table.Count() == (counts ? 64u : 32u) && table.Start() == a && table.End() == a + (counts ? 0x4000 : 0x2000),
              "larger: LimitTable: the count and the end");
        {
            // Expected at places with a number inside, one only partly inside, the shift's byte, and none.
            BYTE k[8], e[8];
            bool same = true;
            for (DWORD at = 0x401008; at < 0x401070; ++at) {
                std::memcpy(k, before.data() + (at - kBase), 8);
                cs::Expected(at, k, e, 8);
                same = same && std::memcmp(e, reinterpret_cast<const void *>(at + cs::g_imageShift), 8) == 0;
            }
            Check(same, "larger: Expected gives the rewritten code at every place around the fields and the numbers");
            std::memcpy(k, before.data() + (0x401040 - kBase), 8);
            k[0] = 33;
            cs::Expected(0x401040, k, e, 8);
            Check(std::memcmp(e, reinterpret_cast<const void *>(0x401040 + cs::g_imageShift), 8) != 0,
                  "larger: Expected of other bytes does not match");
        }
        Check((Protection(0x409000) == PAGE_NOACCESS) == (mode == rl::Mode::kEnlargedGuarded),
              "larger: the old pages unreadable only when asked");
        rl::ResetForTest();
    }
    Check(!cs::g_largerLayout && !cs::g_largerMemory && cs::g_enlargedCount == 0 && cs::Map(kA) == kA, "larger: forgotten after the test");
    Check(cs::g_largerCounts == nullptr && cs::g_largerCountsCount == 0 && cs::LimitTable{kA, 4, 32}.LargerCount() == 32,
          "larger: the larger layout's counts forgotten after the test");
}

bool FreshImage()
{
    Image();
    return true;
}

// The next places, as the system gives them (the image has free space around it: the first one may be used).
void Places()
{
    const rl::Enlarge larger{kNewSizesT, kGrowthsT, 1, kGrownT, 1, nullptr, 0, kRowsT, 1, kCountsT, 1};
    Image();
    rl::Plan p = TestPlan();
    p.enlarge = &larger;
    test_places::Check("places", p, true, &FreshImage, &Check);
    test_places::AllTooNear(p, &FreshImage, &Check);
    test_places::Given(p, &FreshImage, &Check);
}

// --- the new place's distance from the old one (relocate.h Table::entry): a span reserved where the test says
BYTE *g_region = nullptr; // 8 MB reserved: the image in its middle, the span below or above it
DWORD g_spanAt = 0;       // the game address of the span's first table page

void *ReserveAt(DWORD bytes)
{
    BYTE *at = reinterpret_cast<BYTE *>(g_spanAt - 0x1000 + cs::g_imageShift); // a page of nothing before the tables
    return at >= g_region && at + bytes <= g_region + 0x800000 ? at : nullptr;
}

// The last line of the log (this program's own, test_relocation.log).
std::string LastLogLine()
{
    char path[MAX_PATH];
    GetModuleFileNameA(nullptr, path, MAX_PATH);
    std::string name = path;
    name = name.substr(0, name.find_last_of("\\/") + 1) + "test_relocation.log";
    HANDLE f = CreateFileA(name.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                           OPEN_EXISTING, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE) {
        return "";
    }
    std::string text(GetFileSize(f, nullptr), '\0');
    DWORD got = 0;
    ReadFile(f, text.data(), static_cast<DWORD>(text.size()), &got, nullptr);
    CloseHandle(f);
    text.resize(got);
    while (!text.empty() && (text.back() == '\n' || text.back() == '\r')) {
        text.pop_back();
    }
    return text.substr(text.find_last_of('\n') + 1);
}

void OldPlace()
{
    BYTE *const was = g_image;
    g_region = static_cast<BYTE *>(VirtualAlloc(nullptr, 0x800000, MEM_RESERVE, PAGE_NOACCESS));
    g_image = g_region ? static_cast<BYTE *>(VirtualAlloc(g_region + 0x400000, kSize, MEM_COMMIT, PAGE_READWRITE)) : nullptr;
    if (!g_image) {
        Check(false, "near: memory for the test");
        g_image = was;
        return;
    }
    rl::SetReserveForTest(&ReserveAt);
    // The span lies a whole number of pages from the old place, so the one byte is in the tables: B's end for a span
    // above, B's start for one below.
    struct Case {
        const char *what;
        DWORD spanAt;
        DWORD bFrom, bTo, entryA, entryB;
        bool larger, moves;
        DWORD rows = 31; // of the matrix B, when larger
    } cases[] = {
        // Above: A's new start 0x49c100, record -32768 (of 16 bytes) less 64 KB at 0x40c100.
        {"near: above, record -32768 less 64 KB right after the old place: moved", 0x49c000, kB, 0x40c100, 0x10, 4, false, true},
        {"near: above, one byte of the old place in reach: nothing moved", 0x49c000, kB, 0x40c101, 0x10, 4, false, false},
        {"near: above, the same place, records of one byte more: nothing moved", 0x49c000, kB, 0x40c100, 0x11, 4, false,
         false},
        // Below: B's new start 0x3d8100, the end of record 32767 (of 4 bytes) and 64 KB at 0x408100, A's old start.
        {"near: below, record 32767 and 64 KB end at the old place: moved", 0x3d6000, 0x40a100, kBEnd, 4, 4, false, true},
        {"near: below, one byte of the old place in reach: nothing moved", 0x3d6000, 0x40a101, kBEnd, 4, 4, false, false},
        {"near: below, the same place, records of one byte more: nothing moved", 0x3d6000, 0x40a100, kBEnd, 4, 5, false,
         false},
        // The larger layout below: B's first row is out of reach in both, its last one (30 rows of 0x180 on) in one.
        {"near: larger, below, no row of the matrix in reach: moved", 0x3d1000, kB, kBEnd, 4, 4, true, true},
        {"near: larger, below, only the matrix's last row in reach: nothing moved", 0x3d2000, kB, kBEnd, 4, 4, true,
         false},
        // B's new start 0x3d5100: its row 32 starts at 0x3d8100, whose reach ends at A's old start to the byte.
        {"near: larger, below, the reach of the last of 33 rows ends at the old place: moved", 0x3d1000, kB, 0x40c200, 4,
         4, true, true, 33},
        {"near: larger, below, one row more: nothing moved", 0x3d1000, kB, 0x40c300, 4, 4, true, false, 34},
    };
    for (const Case &c : cases) {
        Image();
        g_spanAt = c.spanAt;
        rl::Plan p = TestPlan();
        const rl::Table tables[] = {{"A", kA, kAEnd, c.entryA}, {"B", c.bFrom, c.bTo, c.entryB}};
        p.tables = tables;
        const DWORD sizes[] = {kNewSizesT[0], c.rows * 0x180};
        const rl::Rows rows[] = {{1, c.rows, 0x100, 0x180}};
        const rl::Enlarge larger{sizes, kGrowthsT, 1, kGrownT, 1, nullptr, 0, rows, 1, kCountsT, 1};
        p.enlarge = c.larger ? &larger : nullptr;
        std::vector<BYTE> before(g_image, g_image + kSize);
        const bool moved = rl::Run(p, c.larger ? rl::Mode::kEnlarged : rl::Mode::kMoved, true, true);
        const std::string line = LastLogLine();
        const bool untouched = cs::g_movedCount == 0 && !cs::g_largerLayout && !cs::g_largerMemory &&
                               std::memcmp(before.data(), g_image, kSize) == 0 && Protection(kCodeLow) == PAGE_EXECUTE_READ;
        const bool said = line.find("nothing moved: the new place") != std::string::npos &&
                          line.find("too near the old one") != std::string::npos;
        Check(c.moves ? moved && cs::Map(kA) == c.spanAt + 0x100 && !said : !moved && untouched && said, c.what);
        rl::ResetForTest();
        if (c.larger) { // its baseline takes the same place, or refuses it as the move does
            Image();
            rl::Run(p, rl::Mode::kEnlargedReserved, true, true);
            Check(cs::g_largerMemory == c.moves && cs::g_movedCount == 0, "near: the baseline that only reserves: the same answer");
            rl::ResetForTest();
        }
        if (c.moves) {
            continue;
        }
        for (rl::Mode mode : {rl::Mode::kReserved, rl::Mode::kMovedGuarded, rl::Mode::kEnlargedLayout,
                              rl::Mode::kEnlargedLayoutGuarded, rl::Mode::kEnlargedGuarded}) { // refused in every mode
            if ((mode >= rl::Mode::kEnlargedReserved) != c.larger) {
                continue;
            }
            Image();
            before.assign(g_image, g_image + kSize);
            const bool other = rl::Run(p, mode, true, true);
            Check(!other && cs::g_movedCount == 0 && !cs::g_largerLayout && !cs::g_largerMemory &&
                      std::memcmp(before.data(), g_image, kSize) == 0 &&
                      LastLogLine().find("too near the old one") != std::string::npos,
                  "near: the other modes: nothing moved either");
            rl::ResetForTest();
        }
    }
    rl::SetReserveForTest(nullptr);
    VirtualFree(g_region, 0, MEM_RELEASE);
    g_region = nullptr;
    g_image = was;
}

// --- LimitTable: code that computes addresses from a record number
// Two tables one after the other, 4 records of 16 bytes each; kTag is a word of a record.
constexpr cs::LimitTable kFirst{0x412000, 0x10, 4}, kSecond{0x412040, 0x10, 4};
constexpr DWORD kTag = 6;

// As a replaced function does it: the sum of one record of the first table, and a loop over all of them.
DWORD TagAddress(DWORD number)
{
    return number * kFirst.size + kFirst + kTag;
}

int SumOfTags(int *rounds)
{
    int sum = 0;
    *rounds = 0;
    for (DWORD at = kFirst + kFirst.size + kTag; at < kFirst.End() + kTag; at += kFirst.size) { // from record 1
        sum += *cs::At<volatile WORD>(at);
        ++*rounds;
    }
    return sum;
}

void LimitTables()
{
    struct Layout {
        const char *what;
        cs::MovedRange moved[2];
        int movedCount;
        DWORD count; // of the first table, 0: not enlarged
    } layouts[] = {
        {"LimitTable: nothing moved: the game's own addresses and count", {}, 0, 0},
        {"LimitTable: both moved by one distance", {{0x412000, 0x412040, 0x2000}, {0x412040, 0x412080, 0x2000}}, 2, 0},
        {"LimitTable: each table its own distance",
         {{0x412000, 0x412040, 0x2000}, {0x412040, 0x412080, 0x3000}}, 2, 0},
        {"LimitTable: the first table enlarged to 9 records, the second right after it",
         {{0x412000, 0x412040, 0x2000}, {0x412040, 0x412080, 0x2050}}, 2, 9},
    };
    for (const Layout &l : layouts) {
        Image();
        const DWORD shift = l.movedCount ? l.moved[0].shift : 0, n = l.count ? l.count : 4;
        const DWORD secondShift = l.movedCount ? l.moved[1].shift : 0;
        if (l.movedCount) {
            cs::g_moved = l.moved;
            cs::g_movedCount = l.movedCount;
            cs::g_movedLow = 0x412000;
            cs::g_movedHigh = 0x412080;
            cs::g_movedNewLow = 0x412000 + shift;
            cs::g_movedNewHigh = 0x412080 + secondShift;
        }
        const cs::EnlargedTable enlarged{0x412000, l.count};
        if (l.count) {
            cs::g_enlarged = &enlarged;
            cs::g_enlargedCount = 1;
        }
        int want = 0;
        bool ok = kFirst.Start() == 0x412000 + shift && kFirst.Count() == n &&
                  kFirst.End() == 0x412000 + shift + n * 0x10 && kSecond.Start() == 0x412040 + secondShift &&
                  kSecond.Count() == 4 && kFirst.address == 0x412000 && kFirst.count == 4;
        for (DWORD i = 0; i < n; ++i) {
            // Written straight into this program's memory, without Map or At.
            const WORD tag = static_cast<WORD>(100 + i);
            std::memcpy(g_image + (0x412000 - kBase) + shift + i * 0x10 + kTag, &tag, 2);
            want += i ? tag : 0;
            ok = ok && TagAddress(i) == 0x412000 + shift + i * 0x10 + kTag &&
                 *cs::At<WORD>(TagAddress(i)) == tag; // At() does not move it a second time
        }
        int rounds = 0;
        ok = ok && SumOfTags(&rounds) == want && rounds == static_cast<int>(n) - 1;
        if (l.movedCount && secondShift != shift) {
            // The same sum from a plain constant: right up to the last record the game has, then in the next table.
            ok = ok && cs::Map(0x412000 + 3 * 0x10 + kTag) == TagAddress(3) &&
                 cs::Map(0x412000 + 4 * 0x10 + kTag) != TagAddress(4);
        }
        Check(ok, l.what);
        cs::g_enlarged = nullptr;
        cs::g_enlargedCount = 0;
        rl::ResetForTest();
    }

    // The game's tables are the list's.
    const rl::Plan &p = zeus::relocation::Plan();
    struct Named {
        const char *name;
        cs::LimitTable table;
    } named[] = {{"building_list", zeus::kBuildingListTable}, {"buildings", zeus::kBuildingTable},
                 {"companies", zeus::kArmyTable},             {"figures", zeus::kFigureTable},
                 {"paths", zeus::kRouteTable},                {"path_owners", zeus::kRouteOwnerTable}};
    bool same = true;
    for (const Named &n : named) {
        bool found = false;
        for (int i = 0; i < p.tableCount; ++i) {
            found = found || (std::strcmp(p.tables[i].name, n.name) == 0 && p.tables[i].from == n.table.address &&
                              p.tables[i].to == n.table.address + n.table.size * n.table.count);
        }
        same = same && found;
    }
    Check(same, "LimitTable: the six tables of games/zeus/limit_tables.h are the list's, start and end");
}

// --- the game layer's list on the real exe
BYTE *g_exeImage = nullptr;

bool LoadExe(const char *path)
{
    HANDLE f = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE) {
        return false;
    }
    std::vector<BYTE> file(GetFileSize(f, nullptr));
    DWORD got = 0;
    const bool ok = ReadFile(f, file.data(), static_cast<DWORD>(file.size()), &got, nullptr) && got == file.size();
    CloseHandle(f);
    if (!ok) {
        return false;
    }
    char sha[65];
    core::exe::Sha256(file.data(), file.size(), sha);
    if (std::strcmp(sha, "382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57") != 0) {
        std::printf("not Zeus.exe 2.1.4.0: %s\n", sha);
        return false;
    }
    const auto *dos = reinterpret_cast<const IMAGE_DOS_HEADER *>(file.data());
    const auto *nt = reinterpret_cast<const IMAGE_NT_HEADERS32 *>(file.data() + dos->e_lfanew);
    const DWORD size = nt->OptionalHeader.SizeOfImage, base = nt->OptionalHeader.ImageBase;
    BYTE *image = static_cast<BYTE *>(VirtualAlloc(nullptr, size, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    if (!image) {
        return false;
    }
    std::memcpy(image, file.data(), nt->OptionalHeader.SizeOfHeaders);
    const auto *s = IMAGE_FIRST_SECTION(nt);
    for (int i = 0; i < nt->FileHeader.NumberOfSections; ++i) {
        const DWORD n = s[i].SizeOfRawData < s[i].Misc.VirtualSize ? s[i].SizeOfRawData : s[i].Misc.VirtualSize;
        std::memcpy(image + s[i].VirtualAddress, file.data() + s[i].PointerToRawData, n);
        if (s[i].Characteristics & IMAGE_SCN_MEM_EXECUTE) {
            DWORD old = 0;
            VirtualProtect(image + s[i].VirtualAddress, s[i].Misc.VirtualSize, PAGE_EXECUTE_READ, &old);
        }
    }
    cs::g_imageShift = reinterpret_cast<DWORD>(image) - base;
    g_exeImage = image;
    return true;
}

// A place far from the copy of the exe's image, as the system gives the game one (there tens of MB lie between them; here
// the first free memory is right behind the copy, in reach of the longest records). Freed by the next call.
void *ReserveFar(DWORD bytes)
{
    static void *last = nullptr;
    if (last) {
        VirtualFree(last, 0, MEM_RELEASE);
        last = nullptr;
    }
    for (DWORD at = reinterpret_cast<DWORD>(g_exeImage) + 0x4000000; !last && at < 0x70000000; at += 0x1000000) {
        last = VirtualAlloc(reinterpret_cast<void *>(at & ~0xffffu), bytes, MEM_RESERVE, PAGE_NOACCESS);
    }
    return last;
}

const char *g_exePath = nullptr;

bool FreshExe()
{
    if (g_exeImage) {
        VirtualFree(g_exeImage, 0, MEM_RELEASE);
        g_exeImage = nullptr;
    }
    return LoadExe(g_exePath);
}

// The same on the exe's own list: the first free memory behind the copy of its image is too near.
void PlacesExe(const char *path)
{
    g_exePath = path;
    rl::SetReserveForTest(nullptr);
    test_places::Check("places, the exe", zeus::relocation::Plan(), false, &FreshExe, &Check);
}

// The game's int_to_text (0x508540, __cdecl: the number, where in the buffer to start, whether a positive number gets
// a plus sign; it returns the end) on the copy of the image. It calls nothing; the only addresses in it are the four of
// its 256-byte buffer 0xf27530, which are made to name the copy's.
bool TextBuffer()
{
    int found = 0;
    DWORD old = 0;
    BYTE *code = reinterpret_cast<BYTE *>(0x508540 + cs::g_imageShift);
    const DWORD size = 0x50863d - 0x508540, buffer = 0xf27530;
    VirtualProtect(code, size, PAGE_EXECUTE_READWRITE, &old);
    for (DWORD i = 0; i + 4 <= size; ++i) {
        if (std::memcmp(code + i, &buffer, 4) == 0) {
            const DWORD here = buffer + cs::g_imageShift;
            std::memcpy(code + i, &here, 4);
            ++found;
            i += 3;
        }
    }
    VirtualProtect(code, size, old, &old);
    FlushInstructionCache(GetCurrentProcess(), code, size);
    return found == 4;
}

bool Prints(int number, const char *want)
{
    using IntToTextFn = int(__cdecl *)(int, int, int);
    const int end = reinterpret_cast<IntToTextFn>(0x508540 + cs::g_imageShift)(number, 0, 0);
    const char *text = reinterpret_cast<const char *>(0xf27530 + cs::g_imageShift);
    const bool ok = std::strcmp(text, want) == 0 && end == static_cast<int>(std::strlen(want));
    std::printf("  the game prints %d as \"%s\"%s\n", number, text, ok ? "" : " (WRONG)");
    return ok;
}

void RealExe(const char *path)
{
    if (!LoadExe(path)) {
        Check(false, "the list: Zeus.exe 2.1.4.0 read");
        return;
    }
    const rl::Plan &p = zeus::relocation::Plan();
    Check(rl::ValuesHash(p) == p.valuesHash, "the list: the fields' values hash to the list's");
    std::vector<DWORD> old(p.fieldCount);
    bool inTable = true;
    for (int i = 0; i < p.fieldCount; ++i) {
        old[i] = Get(p.fields[i].address);
        const rl::Table &t = p.tables[p.fields[i].add];
        inTable = inTable && old[i] + p.slack >= t.from && old[i] < t.to + p.slack;
    }
    Check(inTable, "the list: every field's value is in or next to its table");
    bool kept = true;
    for (int i = 0; i < p.keptCount; ++i) {
        kept = kept && Get(p.kept[i].address) >= p.kept[i].low && Get(p.kept[i].address) <= p.kept[i].high;
    }
    Check(kept, "the list: the kept fields hold their values");
    bool data = true;
    for (int i = 0; i < p.dataCount; ++i) {
        data = data && Get(p.data[i].address) == p.data[i].value;
    }
    Check(data, "the list: the save table's six rows hold the tables' starts");
    std::printf("  %d tables, %d fields, %d kept, %d data words\n", p.tableCount, p.fieldCount, p.keptCount,
                p.dataCount);
    RandomBuilding(&Check, false);

    const bool moved = rl::Run(p, rl::Mode::kMoved, true, true);
    const DWORD d = cs::g_movedCount ? cs::g_moved[0].shift : 0;
    Check(moved && d != 0, "the move on the copy of the exe's image");
    bool shifted = true;
    for (int i = 0; i < p.fieldCount && moved; ++i) {
        shifted = shifted && Get(p.fields[i].address) == old[i] + d;
    }
    Check(moved && shifted, "after the move: every field shifted by the one distance");
    kept = true;
    for (int i = 0; i < p.keptCount; ++i) {
        kept = kept && Get(p.kept[i].address) == p.kept[i].low;
    }
    Check(kept, "after the move: the kept fields unchanged");
    data = true;
    for (int i = 0; i < p.dataCount; ++i) {
        data = data && Get(p.data[i].address) == p.data[i].value + d;
    }
    Check(data, "after the move: the save table's rows point to the new place");
    {
        // The save: save_game_write copies the save table (0x63c2d0, 139 x 20 bytes) into block 2 (0xf9c1d0); with
        // the tables moved six records hold the new addresses. The hook after the copy puts the old ones back, so the
        // copy is the table as it was before the move, byte for byte.
        std::vector<BYTE> before(old.size() ? 2780 : 0);
        std::memcpy(before.data(), cs::At<const BYTE>(0x63c2d0), 2780); // after the move (six rows shifted)
        for (int i = 0; i < p.dataCount; ++i) { // the table as the exe has it
            const DWORD v = p.data[i].value;
            std::memcpy(before.data() + (p.data[i].address - 0x63c2d0), &v, 4);
        }
        std::memcpy(cs::At<BYTE>(0xf9c1d0), cs::At<const BYTE>(0x63c2d0), 2780); // the game's copy (rep movsd)
        const bool shiftedCopy = std::memcmp(cs::At<const BYTE>(0xf9c1d0), before.data(), 2780) != 0;
        zeus_after_save_copy();
        Check(moved && shiftedCopy && std::memcmp(cs::At<const BYTE>(0xf9c1d0), before.data(), 2780) == 0,
              "after the move: the save's copy of the table gets the old addresses back (byte for byte)");
    }
    Check(cs::Map(0x92e658) == 0x92e658 + d && cs::Map(0x9214f8) == 0x9214f8 && cs::Map(0xdbb830) == 0xdbb830 &&
              cs::Map(0xe7aed7) == 0xe7aed7 + d,
          "after the move: Map moves the buildings and a figure loop's end, not the storages or the seven variables");
    Check(moved && TextBuffer(), "after the move: int_to_text's buffer (four operands)");
    const bool below = Prints(9999999, "9999999"), at = Prints(10000000, "10000000");
    const bool above = Prints(12345678, "12345678"), negative = Prints(-12345678, "-12345678");
    Check(below && at && above && negative, "after the move: the game's numbers of ten million and more are whole");
    rl::ResetForTest();
}

// The larger layout on a fresh copy of the exe's image: every field against the rule (its table's new start, or the
// new end for a loop's end), the exceptions by hand, the numbers, what must stay.
void RealExeLarger(const char *path, rl::Mode mode)
{
    if (!LoadExe(path)) {
        Check(false, "larger, the exe: Zeus.exe 2.1.4.0 read");
        return;
    }
    const bool counts = mode == rl::Mode::kEnlarged;
    const rl::Plan &p = zeus::relocation::Plan();
    std::vector<DWORD> old(p.fieldCount);
    for (int i = 0; i < p.fieldCount; ++i) {
        old[i] = Get(p.fields[i].address);
    }
    std::vector<BYTE> code(p.codeHigh - p.codeLow);
    std::memcpy(code.data(), reinterpret_cast<const void *>(p.codeLow + cs::g_imageShift), code.size());
    std::printf("  %s\n", counts ? "the larger counts" : "only the layout");
    Check(rl::Run(p, mode, true, true) && cs::g_largerLayout, "larger, the exe: moved");

    // The tables in the list's order: after the buildings come the first counts, the two matrices (27 rows of a dword per
    // building), the second counts and the three lists of candidates.
    enum { kList, kBuildingRecords, kCountsOne, kMatrixOne, kMatrixTwo, kCountsTwo, kCandidatesOne, kCandidatesTwo,
           kCandidatesThree, kArmies, kFreeNumbers, kFigureRecords, kRoutes, kOwners };
    const auto start = [&](int table) { return cs::Map(p.tables[table].from); };
    const DWORD b = start(kBuildingRecords), matrixOne = start(kMatrixOne), matrixTwo = start(kMatrixTwo);
    const DWORD candidatesTwo = start(kCandidatesTwo), candidatesThree = start(kCandidatesThree);
    Check(b == start(kList) + 32000 + (0x92e658 - 0x9214f8) && start(kCountsOne) == b + 16000 * 280 &&
              matrixOne == start(kCountsOne) + 108 && matrixTwo == matrixOne + 27 * 64000 &&
              start(kCountsTwo) == matrixTwo + 27 * 64000 && start(kCandidatesOne) == start(kCountsTwo) + 112 &&
              candidatesTwo == start(kCandidatesOne) + 64000 && candidatesThree == candidatesTwo + 64000 &&
              start(kFreeNumbers) == start(kArmies) + 15600 + (0xdbb84c - 0xdbb830) &&
              start(kFigureRecords) == start(kFreeNumbers) + 7996 &&
              start(kRoutes) == start(kFigureRecords) + 8000 * 388 && start(kOwners) == start(kRoutes) + 4000 * 500,
          "larger, the exe: every table right after the one before it, with the old gaps");

    struct ByHand {
        DWORD field, value;
    } hand[] = {
        {0x542480, b + (counts ? 15999 : 3999) * 280 + 0x10}, // the last building's kind
        {0x40e8ce, matrixTwo - 4}, // the first matrix's last element, as "the second minus one"
        {0x40efa3, matrixOne - 4},
        {0x40f21a, matrixTwo + 19 * 64000},
        {0x40f237, matrixOne + 19 * 64000 - 4},
        {0x40f320, matrixTwo + 15 * 64000},
        {0x40f33d, matrixOne + 15 * 64000 - 4},
        {0x40f3ed, matrixTwo - 4},
        {0x489058, candidatesThree - 4},
        {0x48919e, candidatesTwo - 4},
    };
    bool byHand = true;
    for (const ByHand &h : hand) {
        byHand = byHand && Get(h.field) == h.value;
    }
    Check(byHand, "larger, the exe: the last building, the rows and \"the next table minus one\"");
    int ends = 0, exceptions = 0, wrong = 0;
    for (int i = 0; i < p.fieldCount; ++i) {
        const rl::Table &t = p.tables[p.fields[i].add];
        const DWORD now = Get(p.fields[i].address), grown = p.enlarge->newSizes[p.fields[i].add] - (t.to - t.from);
        DWORD want = cs::Map(t.from) + (old[i] - t.from);
        if (old[i] >= t.to && grown) { // a loop's end
            ++ends;
            want += counts ? grown : 0;
        }
        if (now != want) {
            bool known = false;
            for (int k = 0; k < p.enlarge->fieldCount; ++k) {
                known = known || (p.enlarge->fields[k].address == p.fields[i].address);
            }
            exceptions += known;
            wrong += !known;
        }
    }
    // Of the 26 exceptions that are no loop's end, one has the value the rule gives too (the first matrix minus one: the
    // counts before it keep their size), and with only the layout the last building as well.
    std::printf("  %d loop ends, %d other exceptions, %d wrong\n", ends, exceptions, wrong);
    Check(ends == 101 && wrong == 0 && exceptions == (counts ? 25 : 24), "larger, the exe: every field's new value");

    int limits = 0, layout = 0;
    bool numbers = true;
    for (int i = 0; i < p.enlarge->numberCount; ++i) {
        const rl::Number &n = p.enlarge->numbers[i];
        const DWORD now = n.width == 4 ? Get(n.address) : Get(n.address) & 0xff;
        numbers = numbers && now == (n.limit && !counts ? n.from : n.to);
        (n.limit ? limits : layout)++;
    }
    Check(numbers && limits == 35 && layout == 16, "larger, the exe: the 35 limits and the 16 lengths");
    // Nothing else of the code changed: every other byte is the exe's.
    std::vector<bool> may(code.size());
    for (int i = 0; i < p.fieldCount; ++i) {
        for (int k = 0; k < 4; ++k) {
            may[p.fields[i].address - p.codeLow + k] = true;
        }
    }
    for (int i = 0; i < p.enlarge->numberCount; ++i) {
        for (int k = 0; k < p.enlarge->numbers[i].width; ++k) {
            may[p.enlarge->numbers[i].address - p.codeLow + k] = true;
        }
    }
    int other = 0;
    const BYTE *now = reinterpret_cast<const BYTE *>(p.codeLow + cs::g_imageShift);
    for (std::size_t i = 0; i < code.size(); ++i) {
        other += !may[i] && now[i] != code[i];
    }
    Check(other == 0, "larger, the exe: no other byte of the code changed (the batch of 3,999 tiles, the ring's 1,999)");
    Check(Get(0x63c504) == start(kFigureRecords) && Get(0x63c50c) == 2000 && Get(0x63c590) == b && Get(0x63c598) == 4000,
          "larger, the exe: the save table names the new places and keeps the original's counts");
    if (counts) {
        RandomBuilding(&Check, true);
        LargerTables(&Check);
        LimitShift(&Check);
    }
    rl::ResetForTest();
}

// The saves named in a file (UTF-8, one path a line) through the check that decides whether the game is given one.
int Saves(const char *list)
{
    std::FILE *f = std::fopen(list, "rb");
    if (!f) {
        return 1;
    }
    char line[2048];
    int whole = 0, bad = 0;
    double most = 0;
    while (std::fgets(line, sizeof line, f)) {
        line[std::strcspn(line, "\r\n")] = 0;
        wchar_t wide[1024];
        MultiByteToWideChar(CP_UTF8, 0, line, -1, wide, 1024);
        std::vector<unsigned char> d;
        const HANDLE h = CreateFileW(wide, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
        DWORD got = 0;
        if (h != INVALID_HANDLE_VALUE) {
            d.resize(GetFileSize(h, nullptr));
            ReadFile(h, d.data(), static_cast<DWORD>(d.size()), &got, nullptr);
            CloseHandle(h);
        }
        LARGE_INTEGER from, to, per;
        QueryPerformanceFrequency(&per);
        QueryPerformanceCounter(&from);
        std::string why = "cannot be read";
        const bool ok = !d.empty() && got == d.size() && zeus::save_svx::GameSaveUnpacks(d, &why);
        QueryPerformanceCounter(&to);
        const double ms = static_cast<double>(to.QuadPart - from.QuadPart) * 1000 / static_cast<double>(per.QuadPart);
        most = ms > most ? ms : most;
        ++(ok ? whole : bad);
        if (!ok) {
            std::printf("NOT WHOLE: %s: %s\n", line, why.c_str());
        }
    }
    std::fclose(f);
    std::printf("%d whole, %d not; at most %.1f ms\n", whole, bad, most);
    return bad ? 1 : 0;
}

} // namespace

int main(int argc, char **argv)
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    if (argc == 3 && std::strcmp(argv[1], "--saves") == 0) {
        return Saves(argv[2]);
    }
    core_log_open(GetModuleHandleW(nullptr), "test_relocation.log");
    Switch();
    Mechanism();
    Larger();
    Places();
    OldPlace();
    LimitTables();
    test_places::Limits(&Check);
    if (argc == 3 && std::strcmp(argv[1], "--exe") == 0) {
        PlacesExe(argv[2]);
        rl::SetReserveForTest(&ReserveFar);
        RealExe(argv[2]);
        RealExeLarger(argv[2], rl::Mode::kEnlargedLayout);
        RealExeLarger(argv[2], rl::Mode::kEnlarged);
    }
    else {
        std::printf("the list on Zeus.exe: SKIPPED (no --exe)\n");
    }
    std::printf("RESULT: %s\n", g_fails ? "FAIL" : "PASS");
    return g_fails ? 1 : 0;
}
