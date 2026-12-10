// Offline test of moving the limit tables (core/hook/relocate.h, games/zeus/relocation.cpp). No game, no DLL.
//
//   test_relocation.exe                 the mechanism on a small made-up image: every check that must move nothing,
//                                       the move itself, the old place made unreadable, the baseline that only
//                                       reserves, and site.h's Map, Unmap, Expected, CopyFromGame and UnmapPointer
//   test_relocation.exe --exe <Zeus.exe> the game layer's list on your own Zeus.exe 2.1.4.0 (read only; its image is
//                                       copied into memory of this program): every field and data word holds what the
//                                       list says, then the move runs on the copy and every field, kept field and
//                                       data word is checked afterwards
#include "core/hook/relocate.h"
#include "core/hook/site.h"
#include "core/log.h"
#include "core/platform/exe_identity.h"
#include "games/zeus/relocation.h"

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

const rl::Table kTablesT[] = {{"A", kA, kAEnd}, {"B", kB, kBEnd}};
const cs::MovedField kFieldsT[] = {{0x401010, 0}, {0x401020, 0}, {0x401031, 1}};
const rl::Kept kKeptT[] = {{0x401100, kA + 4, kA + 4}};
const rl::DataWord kDataT[] = {{0x410000, kA}};

BYTE *g_image = nullptr;

void Image()
{
    if (!g_image) {
        g_image = static_cast<BYTE *>(VirtualAlloc(nullptr, kSize, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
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
    } cases[] = {{nullptr, 0, rl::Mode::kOff},           {L"moved", 0, rl::Mode::kMoved},
                 {L"moved_guarded", 0, rl::Mode::kMovedGuarded}, {L"reserved", 0, rl::Mode::kReserved},
                 {L"moved_guarded", 375, rl::Mode::kMovedGuarded}, {L"reserved", 383, rl::Mode::kReserved},
                 {L"move", 0, rl::Mode::kOff},           {L"", 375, rl::Mode::kOff},
                 {L"off", 380, rl::Mode::kOff}};
    bool ok = true;
    for (const Case &c : cases) {
        if (c.value) {
            std::wstring v = std::wstring(c.value) + std::wstring(c.pad, L' ');
            SetEnvironmentVariableW(L"IMPRESSIONS_LIMIT_TABLES", v.c_str());
        }
        else {
            SetEnvironmentVariableW(L"IMPRESSIONS_LIMIT_TABLES", nullptr);
        }
        ok = ok && rl::Requested() == c.want;
    }
    SetEnvironmentVariableW(L"IMPRESSIONS_LIMIT_TABLES", nullptr);
    Check(ok, "the switch: the three modes, padded with spaces to a traced run's length too; others off");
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

// --- the game layer's list on the real exe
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
    return true;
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
        const rl::Table &t = p.tables[p.fields[i].range];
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
    rl::ResetForTest();
}

} // namespace

int main(int argc, char **argv)
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    core_log_open(GetModuleHandleW(nullptr), "test_relocation.log");
    Switch();
    Mechanism();
    if (argc == 3 && std::strcmp(argv[1], "--exe") == 0) {
        RealExe(argv[2]);
    }
    else {
        std::printf("the list on Zeus.exe: SKIPPED (no --exe)\n");
    }
    std::printf("RESULT: %s\n", g_fails ? "FAIL" : "PASS");
    return g_fails ? 1 : 0;
}
