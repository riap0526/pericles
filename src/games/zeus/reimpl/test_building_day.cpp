// Offline test of games/zeus/reimpl/building_day: our two daily building steps against what the disassembly of
// Zeus.exe 2.1.4.0 says they do, on a copy of the game's address range (core::site::g_imageShift) with a fake
// building and storage array (no game, no DLL). The test places its data at addresses it writes as literals (not the
// implementation's constants), with a non-zero byte just past the end of each loop. Hand-written cases with the whole
// eax and the three variables as literals, and the exact count of every branch mark in each case (so that a mark on
// the wrong side, or a comparison that differs only when two values are equal, shows); random arrays against a model
// written a second way (scanning down from the top, not up from the bottom); after every call, every byte that changed
// must be one the registration declares; every branch mark reached. This checks our code against our reading of the
// original; that it is the same as the original is shown in the game (the comparison and the range audit of
// core/reimpl).
#include "games/zeus/reimpl/building_day.h"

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

// The game's addresses as the disassembly has them (0x4889f0, 0x488220), written here again on purpose.
constexpr DWORD kLitStorageHighest = 0x91ebf0, kLitEver = 0x91ebf4, kLitInUse = 0x91ebf8;
constexpr DWORD kLitBuildings = 0x92e658, kLitBuildingSize = 0x118;
constexpr DWORD kLitStorages = 0x9214f8, kLitStorageSize = 0x10c;
// Where each loop stops: building 4000's state byte (past the array) and record 200's in-use byte (building 0's +8).
constexpr DWORD kLitBuildingLoopEnd = 0xa3fd58, kLitStorageLoopEnd = 0x92e660;

// The copy of the game's range: from below the three variables to past the building array.
constexpr DWORD kLow = 0x91e000;
constexpr DWORD kHigh = 0xa41000;
std::vector<u8> g_memory(kHigh - kLow);

u8 *Mem(DWORD address)
{
    if (address < kLow || address >= kHigh) {
        std::printf("FAIL the test read 0x%08lx, outside its copy of the game's range\n",
                    static_cast<unsigned long>(address));
        std::exit(1);
    }
    return &g_memory[address - kLow];
}
s32 &Dword(DWORD address)
{
    return *reinterpret_cast<s32 *>(Mem(address));
}
u8 &State(int building)
{
    return *Mem(kLitBuildings + static_cast<DWORD>(building) * kLitBuildingSize);
}
u8 &Tax(int building)
{
    return *Mem(kLitBuildings + static_cast<DWORD>(building) * kLitBuildingSize + 0x4e);
}
u8 &StorageInUse(int record)
{
    return *Mem(kLitStorages + static_cast<DWORD>(record) * kLitStorageSize + 8);
}

// Everything 0 but the byte where each loop stops: a loop that ran once more would count it.
void Clear()
{
    std::memset(g_memory.data(), 0, g_memory.size());
    *Mem(kLitBuildingLoopEnd) = 1;
    *Mem(kLitStorageLoopEnd) = 1;
}

// Every byte that changed between before and now lies in one of the registration's regions.
bool OnlyDeclared(const std::vector<u8> &before, const ri::Replaced &reg, long *outside)
{
    *outside = 0;
    for (std::size_t i = 0; i < g_memory.size(); ++i) {
        if (before[i] == g_memory[i]) {
            continue;
        }
        const DWORD a = kLow + static_cast<DWORD>(i);
        bool in = false;
        for (int r = 0; r < reg.impl.writeCount && !in; ++r) {
            const ri::Region &w = reg.impl.writes[r];
            if (a >= w.address && a < w.address + w.stride * w.count) {
                in = (a - w.address) % w.stride < w.size;
            }
        }
        if (!in) {
            ++*outside;
        }
    }
    return *outside == 0;
}

// --- the model, written a second way

struct Highest {
    s32 inUse, ever, storage;
};
Highest ExpectHighest(s32 everBefore)
{
    Highest h{0, everBefore, 0};
    for (int i = 3999; i >= 1; --i) {
        if (State(i) != 0) {
            h.inUse = i;
            break;
        }
    }
    if (h.inUse > everBefore) {
        h.ever = h.inUse;
    }
    for (int i = 199; i >= 1; --i) {
        if (StorageInUse(i) != 0) {
            h.storage = i;
            break;
        }
    }
    return h;
}

// The tax bytes after the decay (n buildings from 1), and the eax the original leaves.
u32 ExpectDecay(s32 n, std::vector<u8> &tax)
{
    // n above 3999 (a wrong bound of the first function) reads past the array, as the original would.
    const int count = n >= 4000 ? n + 1 : 4000;
    tax.assign(static_cast<std::size_t>(count), 0);
    for (int i = 0; i < count; ++i) {
        tax[i] = Tax(i);
    }
    if (n < 1) {
        return static_cast<u32>(n);
    }
    int last = 0;
    for (int i = 1; i <= n; ++i) {
        if (State(i) == 1) {
            if (tax[i] > 0) {
                --tax[i];
            }
            last = i;
        }
    }
    return last ? ((static_cast<u32>(n) & 0xffffff00u) | tax[last]) : static_cast<u32>(n);
}

// The count each mark must have after one call of 0x4889f0 on the array as it is now (counted from the array; whether
// highest_id_ever is raised comes from the case's literals).
std::vector<long> HighestMarks(bool raised)
{
    long used = 0, records = 0;
    for (int i = 1; i <= 3999; ++i) {
        used += State(i) != 0;
    }
    for (int i = 1; i <= 199; ++i) {
        records += StorageInUse(i) != 0;
    }
    return {3999 - used, used, 3998, 1, raised ? 0 : 1, raised ? 1 : 0, 199 - records, records, 198, 1};
}

// The same for 0x488220 with the bound n.
std::vector<long> DecayMarks(s32 n)
{
    if (n < 1) {
        return {1, 0, 0, 0, 0, 0, 0, 0};
    }
    long notOne = 0, zero = 0, lowered = 0;
    for (int i = 1; i <= n; ++i) {
        if (State(i) != 1) {
            ++notOne;
        }
        else if (Tax(i) == 0) {
            ++zero;
        }
        else {
            ++lowered;
        }
    }
    return {0, 1, notOne, zero + lowered, zero, lowered, n - 1, 1};
}

// Each mark's count against want; the counts are added to total (the marks reached over all the cases: a probe does
// not pass its counts on to an outer one).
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

// --- the cases

struct HighestCase {
    const char *what;
    void (*fill)();
    s32 everBefore;
    s32 inUse, ever, storage;
};

const HighestCase kHighest[] = {
    {"no building, no storage record", [] {}, 0, 0, 0, 0},
    {"buildings 1..5 in use, ever 10 stays", [] {
         for (int i = 1; i <= 5; ++i) {
             State(i) = 1;
         }
     }, 10, 5, 10, 0},
    {"gaps: buildings 2 and 7, storage 3 and 17; in use equal to ever is not a raise", [] {
         State(2) = 1;
         State(7) = 1;
         StorageInUse(3) = 1;
         StorageInUse(17) = 1;
     }, 7, 7, 7, 17},
    {"in use above ever: building 3999 (state 3) and record 199 raise ever", [] {
         State(1) = 1;
         State(3999) = 3;
         StorageInUse(1) = 2;
         StorageInUse(199) = 0xff;
     }, 5, 3999, 3999, 199},
    {"ever negative: the comparison is signed (3 > -5 raises it)", [] { State(3) = 1; }, -5, 3, 3, 0},
    {"ever 0x7fffffff: never raised", [] { State(10) = 1; }, 0x7fffffff, 10, 0x7fffffff, 0},
    {"states 2..6 count as in use (only 0 is unused)", [] {
         State(2) = 2;
         State(4) = 4;
         State(6) = 6;
         State(9) = 5;
     }, 0, 9, 9, 0},
    {"states 0x80 and 0xff count as in use", [] {
         State(5) = 0x80;
         State(8) = 0xff;
     }, 8, 8, 8, 0},
    {"building 0 and record 0 are not looked at", [] {
         State(0) = 1;
         StorageInUse(0) = 1;
     }, 0, 0, 0, 0},
    {"no building, ever negative: in use 0 raises it to 0", [] {}, -7, 0, 0, 0},
};

void HighestCases(std::vector<long> &total)
{
    char line[300];
    for (const HighestCase &c : kHighest) {
        Clear();
        c.fill();
        Dword(kLitEver) = c.everBefore;
        Dword(kLitInUse) = 1234;        // overwritten
        Dword(kLitStorageHighest) = 77; // overwritten
        Dword(kLitInUse + 4) = 0x5a5a;  // the next dword: not written
        const std::vector<long> marks = HighestMarks(c.inUse > c.everBefore);
        const std::vector<u8> before = g_memory;
        std::string got;
        bool marksOk;
        u32 eax;
        {
            ri::BranchProbe probe(10);
            eax = static_cast<u32>(zr::BuildingUpdateHighestId());
            marksOk = SameMarks(probe, marks, &got, total);
        }
        long outside = 0;
        const bool declared = OnlyDeclared(before, zr::kBuildingUpdateHighestId, &outside);
        const bool ok = eax == 0x92e660u && Dword(kLitInUse) == c.inUse && Dword(kLitEver) == c.ever &&
                        Dword(kLitStorageHighest) == c.storage && Dword(kLitInUse + 4) == 0x5a5a && declared &&
                        marksOk;
        std::snprintf(line, sizeof line,
                      "highest id: %s (eax %08x, in use %d, ever %d, storage %d, %ld outside, marks %s)", c.what, eax,
                      Dword(kLitInUse), Dword(kLitEver), Dword(kLitStorageHighest), outside, got.c_str());
        Check(ok, line);
    }
}

struct DecayCase {
    const char *what;
    s32 n;
    void (*fill)();
    u32 eax;
    // the tax bytes of buildings 0..9 after the call (every other building's must not change, but for the case n =
    // 3999, whose building 3999 is checked on its own)
    u8 tax[10];
};

const DecayCase kDecay[] = {
    {"n = 0: returns at once, eax 0", 0, [] {
         State(1) = 1;
         Tax(1) = 9;
     }, 0u, {0, 9}},
    {"n negative: returns at once, eax is n", -3, [] {
         State(1) = 1;
         Tax(1) = 9;
     }, 0xfffffffdu, {0, 9}},
    {"n = 0x105: state 1 lowered, 0 stays 0, other states untouched, low byte of eax from building 4", 0x105, [] {
         State(1) = 1;
         Tax(1) = 50;
         State(2) = 1;
         Tax(2) = 0;
         State(3) = 2;
         Tax(3) = 10;
         State(4) = 1;
         Tax(4) = 1;
         State(5) = 0;
         Tax(5) = 7;
         State(6) = 6;
         Tax(6) = 8;
         Tax(0) = 5;
     }, 0x100u, {5, 49, 0, 10, 0, 7, 8}},
    {"n = 0x203, no building in state 1: eax is n", 0x203, [] {
         State(1) = 2;
         Tax(1) = 50;
         State(2) = 3;
         Tax(2) = 4;
     }, 0x203u, {0, 50, 4}},
    {"the last state 1 building has 0: al is 0 though nothing was written", 0x1ff, [] {
         State(1) = 1;
         Tax(1) = 30;
         State(9) = 1;
         Tax(9) = 0;
     }, 0x100u, {0, 29, 0, 0, 0, 0, 0, 0, 0, 0}},
    {"a byte of 255 is lowered to 254 (unsigned)", 1, [] {
         State(1) = 1;
         Tax(1) = 255;
     }, 254u, {0, 254}},
    {"n = 3: building 4 in state 1 above the bound is not lowered", 3, [] {
         State(3) = 1;
         Tax(3) = 2;
         State(4) = 1;
         Tax(4) = 20;
     }, 1u, {0, 0, 0, 1, 20}},
    {"n = 3999: the last building is lowered, eax 0xf04", 3999, [] {
         State(1) = 1;
         Tax(1) = 3;
         State(3999) = 1;
         Tax(3999) = 5;
     }, 0xf04u, {0, 2}},
};

void DecayCases(std::vector<long> &total)
{
    char line[300];
    for (const DecayCase &c : kDecay) {
        Clear();
        c.fill();
        Dword(kLitInUse) = c.n;
        std::vector<u8> taxBefore(4000);
        for (int i = 0; i < 4000; ++i) {
            taxBefore[i] = Tax(i);
        }
        const std::vector<long> marks = DecayMarks(c.n);
        const std::vector<u8> before = g_memory;
        std::string got;
        bool marksOk;
        u32 eax;
        {
            ri::BranchProbe probe(8);
            eax = static_cast<u32>(zr::HouseDecayTaxCoverage());
            marksOk = SameMarks(probe, marks, &got, total);
        }
        long outside = 0;
        const bool declared = OnlyDeclared(before, zr::kHouseDecayTaxCoverage, &outside);
        bool taxOk = Tax(3999) == (c.n == 3999 ? 4 : taxBefore[3999]);
        for (int i = 0; i < 3999; ++i) {
            taxOk = taxOk && Tax(i) == (i < 10 ? c.tax[i] : taxBefore[i]);
        }
        const bool nKept = Dword(kLitInUse) == c.n;
        std::snprintf(line, sizeof line, "tax decay: %s (eax %08x, %ld outside, marks %s)", c.what, eax, outside,
                      got.c_str());
        Check(eax == c.eax && taxOk && nKept && declared && marksOk, line);
    }
}

// Random arrays against the model: states mostly 0 and 1, some 2..6 and 0x80..0xff; tax bytes 0..255; ever around
// the result.
void Random()
{
    std::mt19937 rng(20251125u);
    long wrongHighest = 0, wrongDecay = 0, outside = 0, runs = 0;
    for (int run = 0; run < 300; ++run) {
        Clear();
        const int top = static_cast<int>(rng() % 4000);
        for (int i = 1; i <= top; ++i) {
            const u32 r = rng() % 100;
            State(i) = r < 30   ? 0
                       : r < 90 ? 1
                       : r < 98 ? static_cast<u8>(2 + rng() % 5)
                                : static_cast<u8>(0x80 + rng() % 0x80);
            Tax(i) = static_cast<u8>(rng() % 4 == 0 ? 0 : rng());
        }
        for (int i = 1; i < 200; ++i) {
            StorageInUse(i) = rng() % 3 == 0 ? static_cast<u8>(1 + rng() % 255) : 0;
        }
        const s32 everBefore = static_cast<s32>(rng() % 4200) - 100;
        Dword(kLitEver) = everBefore;

        const Highest want = ExpectHighest(everBefore);
        std::vector<u8> before = g_memory;
        const u32 eax1 = static_cast<u32>(zr::BuildingUpdateHighestId());
        long out = 0;
        OnlyDeclared(before, zr::kBuildingUpdateHighestId, &out);
        outside += out;
        if (eax1 != 0x92e660u || Dword(kLitInUse) != want.inUse || Dword(kLitEver) != want.ever ||
            Dword(kLitStorageHighest) != want.storage) {
            ++wrongHighest;
        }

        // Sometimes a bound other than the one just computed (the decay reads whatever is there).
        if (run % 5 == 0) {
            Dword(kLitInUse) = static_cast<s32>(rng() % 4000) - 10;
        }
        const s32 n = Dword(kLitInUse);
        std::vector<u8> tax;
        const u32 wantEax = ExpectDecay(n, tax);
        before = g_memory;
        const u32 eax2 = static_cast<u32>(zr::HouseDecayTaxCoverage());
        OnlyDeclared(before, zr::kHouseDecayTaxCoverage, &out);
        outside += out;
        bool same = eax2 == wantEax;
        for (int i = 0; i < 4000 && same; ++i) {
            same = Tax(i) == tax[i];
        }
        if (!same) {
            ++wrongDecay;
        }
        ++runs;
    }
    char line[200];
    std::snprintf(line, sizeof line,
                  "random arrays (%ld): %ld different in highest id, %ld in tax decay, %ld bytes outside", runs,
                  wrongHighest, wrongDecay, outside);
    Check(wrongHighest == 0 && wrongDecay == 0 && outside == 0, line);
}

// The marks never reached over all the cases.
std::string Unreached(const std::vector<long> &total, int n, bool *none)
{
    std::string s;
    for (int k = 0; k < n; ++k) {
        if (k >= static_cast<int>(total.size()) || total[k] == 0) {
            s += ' ' + std::to_string(k);
        }
    }
    *none = s.empty();
    return s.empty() ? " none" : s;
}

} // namespace

int main()
{
    core::site::g_imageShift = reinterpret_cast<DWORD>(g_memory.data()) - kLow;

    // The registrations (the fields the game's code is checked against when they are installed).
    const ri::Replaced &a = zr::kBuildingUpdateHighestId, &b = zr::kHouseDecayTaxCoverage;
    Check(a.address == 0x4889f0 && a.branches.count == 10 && b.address == 0x488220 && b.branches.count == 8,
          "registrations: addresses and branch counts");
    Check(a.convention.conv == ri::Conv::kCdecl && a.convention.args == 0 && b.convention.conv == ri::Conv::kCdecl &&
              b.convention.args == 0 && a.impl.kind == ri::Kind::kStateful && b.impl.kind == ri::Kind::kStateful &&
              a.compare.mask == 0xffffffffu && b.compare.mask == 0xffffffffu &&
              a.impl.fn == reinterpret_cast<const void *>(&zr::BuildingUpdateHighestId) &&
              b.impl.fn == reinterpret_cast<const void *>(&zr::HouseDecayTaxCoverage),
          "registrations: __cdecl without arguments, stateful, our function, the whole eax compared");
    Check(a.impl.writeCount == 1 && a.impl.writes[0].address == 0x91ebf0 && a.impl.writes[0].size == 12 &&
              a.impl.writes[0].count == 1 && b.impl.writeCount == 1 && b.impl.writes[0].address == 0x92e6a6 &&
              b.impl.writes[0].size == 1 && b.impl.writes[0].stride == 0x118 && b.impl.writes[0].count == 4000,
          "registrations: the regions 0x91ebf0 + 12 and 0x92e6a6, 1 byte every 0x118, 4000 times");
    Check(zr::kStorageHighestIdInUse == kLitStorageHighest && zr::kBuildingHighestIdEver == kLitEver &&
              zr::kBuildingHighestIdInUse == kLitInUse && zr::kBuildings == kLitBuildings &&
              zr::kBuildingSize == kLitBuildingSize && zr::kStorages == kLitStorages &&
              zr::kStorageSize == kLitStorageSize && zr::kBuildingState == 0 && zr::kBuildingTaxCoverage == 0x4e &&
              zr::kStorageInUse == 8 && zr::kBuildingCount == 4000 && zr::kStorageCount == 200,
          "constants: the implementation's addresses and sizes are the disassembly's");

    char line[200];
    bool none = false;
    std::vector<long> totalA, totalB;
    HighestCases(totalA);
    std::snprintf(line, sizeof line, "highest id: every one of the %d branch marks reached (unreached:%s)",
                  a.branches.count, Unreached(totalA, a.branches.count, &none).c_str());
    Check(none && static_cast<int>(totalA.size()) == a.branches.count, line);
    DecayCases(totalB);
    std::snprintf(line, sizeof line, "tax decay: every one of the %d branch marks reached (unreached:%s)",
                  b.branches.count, Unreached(totalB, b.branches.count, &none).c_str());
    Check(none && static_cast<int>(totalB.size()) == b.branches.count, line);
    Random();

    std::printf("%s\n", g_failed ? "FAILED" : "all passed");
    return g_failed ? 1 : 0;
}
