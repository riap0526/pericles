// The shift test of the larger tables (limit_shift.h).
#include "games/zeus/limit_shift.h"

#include "core/hook/hook.h"
#include "core/log.h"
#include "games/zeus/limit_tables.h"
#include "games/zeus/site.h"

#include <cstdio>
#include <cstring>
#include <cwchar>

extern "C" {
// The two hooks' code (below): what they load and where they go on.
int g_zeusShiftBuildingFirst = 1;
void *g_zeusShiftBuildingRecord = nullptr;
void *g_zeusShiftBuildingBack = nullptr;
int g_zeusShiftRouteFirst = 1;
void *g_zeusShiftRouteBack = nullptr;

// building_create's search for a free number (0x493f4a): mov ebp, 1; mov [esp + 0x24], ebp; mov ebx, <record 1's
// state>; on at 0x493f58. Here the first number tried is the shifted one; the flags are set again before they are read
// (0x493f5b sub, 0x493f5d cmp).
__attribute__((naked)) void zeus_shift_building_first(void)
{
    __asm__ volatile("movl _g_zeusShiftBuildingFirst, %ebp\n\t"
                     "movl %ebp, 0x24(%esp)\n\t"
                     "movl _g_zeusShiftBuildingRecord, %ebx\n\t"
                     "jmp *_g_zeusShiftBuildingBack\n\t");
}

// The search for a free route (0x4cc6a7): mov eax, 1; mov [edi], eax (the number tried, kept in the caller's variable);
// on at 0x4cc6ae, which loads ecx before reading it. eax stays 1: the loop compares a byte with al (0x4cc6dc).
__attribute__((naked)) void zeus_shift_route_first(void)
{
    __asm__ volatile("movl $1, %eax\n\t"
                     "movl _g_zeusShiftRouteFirst, %ecx\n\t"
                     "movl %ecx, (%edi)\n\t"
                     "jmp *_g_zeusShiftRouteBack\n\t");
}
}

namespace zeus::limit_shift {
namespace {

constexpr const wchar_t *kVariable = L"IMPRESSIONS_LIMIT_SHIFT";

// The exe's .data (Zeus.exe 2.1.4.0), as games/zeus/trace.cpp checks it.
constexpr DWORD kDataLow = 0x5e8000, kDataSize = 0x1025608;

const Site kBuildingFirst{"building_create: the first number tried", 0x493f4a,
                          {0xbd, 0x01, 0x00, 0x00, 0x00, 0x89, 0x6c, 0x24}};
constexpr DWORD kBuildingBack = 0x493f58;
// A monster's random building (RandomBuildingFn). It starts at the building it has now + rand % the highest building
// number in use + 1 and takes the first one from there up, so a renumbered city would pick others: PickAsUnshifted.
// Counted, and logged, to show whether a run reaches it.
const Site kRandomBuilding{"a monster's random building", 0x532d80, {0xa1, 0x24, 0x36, 0xf1, 0x00, 0x8b, 0x0d, 0xd4}};
RandomBuildingFn o_RandomBuilding = nullptr;
// What it reads and calls: the highest building number in use, the random number just drawn (15 bits), and the search
// from a number up: __cdecl (the first number, where the one found goes, a kind, what to ask of a building; 5: in use and
// the main part of its building), returns al.
constexpr DWORD kHighestBuilding = 0x91ebf8, kRandom15 = 0xf137d0, kBuildingFrom = 0x568700;
constexpr DWORD kBuildingX = 0x26, kBuildingY = 0x28;
int g_randomBuildingCalls = 0;
constexpr int kRandomBuildingLogged = 20;
const Site kRouteFirst{"route search: the first number tried", 0x4cc6a7, {0xb8, 0x01, 0x00, 0x00, 0x00, 0x89, 0x07, 0x8b}};
constexpr DWORD kRouteBack = 0x4cc6ae;

// --- what holds a number (docs: the list of the fields that hold a building, figure or route number)

enum class Of : unsigned char { kBuilding, kFigure, kRoute };
enum class Width : unsigned char { k16, k32, k15 }; // k15: the low 15 bits of a word, the top bit a flag

struct Field {
    DWORD offset;
    Width width;
    Of of;
};

// In every record of a table.
const Field kBuildingFields[] = {
    {0x2a, Width::k16, Of::kFigure}, {0x2e, Width::k16, Of::kFigure},
    {0xb8, Width::k16, Of::kFigure},
    {0x7c, Width::k32, Of::kFigure},
    {0x38, Width::k16, Of::kBuilding}, {0x3a, Width::k16, Of::kBuilding},
};
// Fields that hold a number only in the records of some kinds; in the others the same bytes keep an amount, a timer or
// a constant, which a renumbering would change. Only the kinds whose writer was read are listed: a kind not seen (in
// another city) keeps its bytes.
constexpr DWORD kBuildingKind = 0x10; // a building's kind: the word at +0x10
constexpr DWORD kFigureKind = 0xa;    // a figure's kind: the byte at +0xa (+0xb is another field)
struct ByKind {
    Field field;
    unsigned short kinds[10]; // the kinds whose field is a number (0 ends the list)
};
const ByKind kBuildingByKind[] = {
    {{0x2c, Width::k16, Of::kFigure}, {37, 68, 69, 70, 71, 72, 73, 212}}, // they point back; houses keep 1 to 5
    {{0xb6, Width::k15, Of::kFigure}, {44, 58, 69, 132, 136}}, // a worker (0x4ab080, 0x4ab6f0 write 58 and 132);
                                                              // others (35, 36, 217): about 100 to 160
    {{0x56, Width::k16, Of::kFigure}, {133}}, // kind 133: six carriers (0x4cf270); others: goods
    {{0x58, Width::k16, Of::kFigure}, {133}},
    {{0x5a, Width::k16, Of::kFigure}, {133}},
    {{0x5c, Width::k16, Of::kFigure}, {133}},
    {{0x5e, Width::k16, Of::kFigure}, {133}},
    {{0x60, Width::k16, Of::kFigure}, {133}},
    {{0xbc, Width::k16, Of::kFigure}, {61, 62}}, // up to four figures, which name the building back in +0x5a; others:
    {{0xbe, Width::k16, Of::kFigure}, {61, 62}}, // below 0, and in a piece of a monument how far it is (0x540e16)
    {{0xc0, Width::k16, Of::kFigure}, {61, 62}},
    {{0xc2, Width::k16, Of::kFigure}, {61, 62}},
};
// A piece of a sanctuary or a monument: for each of three materials (goods 0xb, 0x10, 0x11) the piece that has this one's
// share reserved (0x542900 writes it, 0x542895 looks the piece up), and the artisan at work on it (a figure of kind 0x3a:
// 0x542099, 0x541610). Other kinds keep amounts there.
const Field kPieceFields[] = {
    {0xa4, Width::k32, Of::kBuilding}, {0xb0, Width::k32, Of::kBuilding}, {0x5c, Width::k32, Of::kFigure}};
// The third material's (0x5427b7) shares its word with flags every building has (0x4c91c6 and others): a number only
// when it names a piece of the same kind, which is what the game compares first.
constexpr DWORD kPieceThird = 0xc4;
// The kinds made of pieces, as 0x53c2c0 tells them.
bool IsPiece(unsigned short kind)
{
    return (kind >= 0x54 && kind <= 0x62) || kind == 0x75 || (kind >= 0x64 && kind <= 0x72);
}
const Field kFigureFields[] = {
    {0x08, Width::k16, Of::kFigure}, {0x68, Width::k16, Of::kFigure},
    {0x82, Width::k16, Of::kFigure}, {0x84, Width::k16, Of::kFigure}, {0x90, Width::k16, Of::kFigure},
    {0x8c, Width::k16, Of::kFigure}, {0x8e, Width::k16, Of::kFigure}, // the two it fights with (0x4d4960 frees them)
    {0x3a, Width::k16, Of::kRoute},
};
// Figure +0x5e is a building, except in a monster (kind 0x44) whose kind of monster (the dword at +0 of its record
// in the monster table, chosen by the figure's byte +0xb) is 1 or 10: 0x532f10 then writes 0 or 1 there, which of
// the map's two points it walks to (0x532eb0).
constexpr DWORD kFigureTarget = 0x5e, kFigureMonster = 0xb;
constexpr unsigned short kFigureIsMonster = 0x44;
constexpr DWORD kMonsterTable = 0xfe43f0, kMonsterSize = 32, kMonsterCount = 18;
const int kMonsterWithPoint[] = {1, 10};
// Building +0x30 is a figure, except in kind 82, where it is another building (of kind 146, which names it back).
constexpr DWORD kBuildingThird = 0x30;
constexpr unsigned short kBuildingThirdIsBuilding = 82;
// Figure +0x5a is the building the figure belongs to, except in the two kinds of missile (0x2d, 0x34), where it is the
// figure that shot it (0x4d9dbb writes it).
constexpr DWORD kFigureHome = 0x5a;
bool HomeIsFigure(unsigned short kind)
{
    return kind == 0x2d || kind == 0x34;
}
// Kind 6 keeps a building's number in +0x178 only when the byte at +0x16c is 0xb, 0xc (0x450262) or 0x11; with 0x12
// it is a flag (0 or 1), with 0xd and 0x13 it is 0.
constexpr DWORD kFigureEventBuilding = 0x178, kFigureEventKind = 0x16c;
constexpr unsigned short kFigureEventFigure = 6;
const unsigned char kFigureEventWithBuilding[] = {0xb, 0xc, 0x11};
const ByKind kFigureByKind[] = {
    {{0x5c, Width::k16, Of::kFigure}, {0x4d}},       // a figure of kind 0x4c, which names it back
    {{0x5c, Width::k16, Of::kBuilding}, {0x1, 0x3}}, // others: an amount (0x3e), a value that changes every tick
                                                      // (0x33) or one of a few constants (0x3b)
    // 0x4c: written at 0x4e9abb and 0x4e9b35; 0x43, a god: the missile (kind 0x2d) just made, written at 0x4eab88 and
    // looked up at 0x4eee01, where its +0x5a must name the god
    {{0x138, Width::k32, Of::kFigure}, {0x31, 0x32, 0x43, 0x4c}},
    {{0x138, Width::k32, Of::kBuilding}, {0x33}},
    {{0x164, Width::k32, Of::kFigure}, {0x1e, 0x1f, 0x4c}}, // 0x4c: written at 0x4f7cbe; others: a constant (17, 11,
                                                            // 10, 49)
    {{0xb0, Width::k16, Of::kBuilding}, {0x25}},
    {{0xb4, Width::k16, Of::kBuilding}, {0x25}}, // another building of the same figure (kind 58 seen)
    {{0xb8, Width::k16, Of::kBuilding}, {0x25}}, // a third (a city read back from a larger save: 1139, shifted 5139)
    {{0x128, Width::k32, Of::kFigure}, {0x41}}, // the cart behind it (kind 4, whose +0x68 names it); others: an amount
};

bool Listed(const ByKind &f, unsigned short kind)
{
    for (unsigned short k : f.kinds) {
        if (k == 0) {
            break;
        }
        if (k == kind) {
            return true;
        }
    }
    return false;
}

// Arrays and variables of .data (not in a larger table): count fields of stride bytes from address.
struct Fixed {
    DWORD address, stride, count, offset;
    Width width;
    Of of;
};
const Fixed kFixed[] = {
    {0xd26e98, 2, 51984, 0, Width::k16, Of::kBuilding},  // each map tile's building
    {0xd0d878, 2, 51984, 0, Width::k16, Of::kFigure},    // each map tile's first figure
    {0x91f1d0, 2, 500, 0, Width::k16, Of::kBuilding},    // a list of 500 buildings (save block 71)
    {0x91ede8, 2, 500, 0, Width::k16, Of::kBuilding},    // another (save block 72)
    {0xd7fc08, 2, 500, 0, Width::k16, Of::kBuilding},    // the numbers 0x4a6f80 calls reserved
    {0x9214f8, 268, 200, 4, Width::k16, Of::kBuilding},  // the storage records' building
    {0xef5dd8, 52, 14, 0x8, Width::k32, Of::kBuilding},  // the gods: each one's temple
    {0xef5dd8, 52, 14, 0x18, Width::k32, Of::kFigure},   // the god in the city (0x4807e3)
    {0xdb7b40, 0x9c, 100, 0x6, Width::k16, Of::kBuilding}, // each army's building (0x4dd20e)
    {0xfeaeb8, 2, 10, 0, Width::k16, Of::kBuilding},     // up to ten buildings of kind 0x3c (0x491d47)
    {0xfe93c8, 4, 2, 0, Width::k32, Of::kBuilding},      // two buildings (0x56e29c, 0x56e2f0; 0x56f439 compares)
    {0x8fbac0, 572, 22, 0x12, Width::k16, Of::kFigure},  // each empire city's three figures (0x4da6da,
    {0x8fbac0, 572, 22, 0x14, Width::k16, Of::kFigure},  // 0x4da6f1, 0x4da708 clear the one that is gone;
    {0x8fbac0, 572, 22, 0x16, Width::k16, Of::kFigure},  // 0x5ba2ec writes a new one)
    {0xdb7b40, 0x9c, 100, 0x3e, Width::k16, Of::kBuilding}, // the building it is sent to (0x5027c8)
    {0x9173f4, 124, 150, 0x46, Width::k16, Of::kBuilding},  // the same in the invasion's event (0x50027b copies it)
    {0xf0e4e8, 28, 8, 0x0, Width::k32, Of::kFigure},     // the heroes: each one's figure
    {0xf0e4e8, 28, 8, 0x4, Width::k32, Of::kBuilding},   // and hall
    {0xfe43f0, 32, 18, 0x4, Width::k32, Of::kFigure},    // the monsters: each kind's figure
    {0xfe43f0, 32, 18, 0x10, Width::k32, Of::kFigure},   // and up to four more of that kind
    {0xfe43f0, 32, 18, 0x14, Width::k32, Of::kFigure},
    {0xfe43f0, 32, 18, 0x18, Width::k32, Of::kFigure},
    {0xfe43f0, 32, 18, 0x1c, Width::k32, Of::kFigure},
    {0xdbb84c, 4, 1999, 0, Width::k32, Of::kFigure},     // the ring of free figure numbers
    {0xffa110, 4, 7, 0, Width::k32, Of::kFigure},
    {0x10df2f4, 4, 1, 0, Width::k32, Of::kFigure},
    {0x7818e4, 4, 1, 0, Width::k32, Of::kFigure},
    {0xef57f4, 4, 1, 0, Width::k32, Of::kFigure},
    {0xffa0f0, 4, 1, 0, Width::k32, Of::kFigure},
    {0xfe9170, 4, 1, 0, Width::k32, Of::kBuilding}, // the cursors of loops that go round the buildings
    {0xfe9174, 2, 1, 0, Width::k16, Of::kBuilding},
    {0xfe919c, 2, 7, 0, Width::k16, Of::kBuilding}, // one a good: where the round of kind 0x39 goes on (0x48b7c4)
    {0xfe91aa, 2, 1, 0, Width::k16, Of::kBuilding},
    {0xfeb0e8, 4, 1, 0, Width::k32, Of::kBuilding},
    {0xfe91e8, 4, 1, 0, Width::k32, Of::kBuilding},
    {0x91ebf4, 4, 1, 0, Width::k32, Of::kBuilding}, // the highest building number ever
    {0x91ebf8, 4, 1, 0, Width::k32, Of::kBuilding}, // the highest building number in use
};
// The army records (moved, not larger): their members and their leader.
constexpr DWORD kArmy = 0xdb7b40, kArmySize = 0x9c, kArmyCount = 100;
const DWORD kArmyFields[] = {0x8, 0xa, 0xc, 0xe, 0x10, 0x12, 0x14, 0x16, 0x40};

// The larger tables copied for the view (their count records and more), in this order.
const core::site::LimitTable *const kTables[] = {&kBuildingTable, &kBuildingListTable, &kFigureTable, &kRouteTable,
                                                 &kRouteOwnerTable};
constexpr int kTableCount = sizeof(kTables) / sizeof(kTables[0]);

int Range(Of of, const Shift &s, int *count)
{
    switch (of) {
    case Of::kBuilding: *count = static_cast<int>(kBuildingTable.count); return s.buildings;
    case Of::kFigure: *count = static_cast<int>(kFigureTable.count); return s.figures;
    default: *count = static_cast<int>(kRouteTable.count); return s.routes;
    }
}

void Value(unsigned char *p, Width w, Of of, const Shift &s)
{
    int count = 0;
    const int shift = Range(of, s, &count);
    if (w == Width::k32) {
        int v;
        std::memcpy(&v, p, 4);
        v = Swap(v, count, shift);
        std::memcpy(p, &v, 4);
        return;
    }
    short v;
    std::memcpy(&v, p, 2);
    if (w == Width::k15) {
        const int low = static_cast<unsigned short>(v) & 0x7fff;
        v = static_cast<short>((static_cast<unsigned short>(v) & 0x8000) | (Swap(low, count, shift) & 0x7fff));
    }
    else {
        v = static_cast<short>(Swap(v, count, shift));
    }
    std::memcpy(p, &v, 2);
}

// Records 1 .. count-1 and the same plus shift change places.
void SwapRecords(unsigned char *first, DWORD size, int count, int shift)
{
    unsigned char tmp[512];
    for (int i = 1; i < count && shift != 0; ++i) {
        unsigned char *a = first + static_cast<DWORD>(i) * size, *b = first + static_cast<DWORD>(i + shift) * size;
        for (DWORD done = 0; done < size; done += sizeof(tmp)) {
            const DWORD n = size - done < sizeof(tmp) ? size - done : static_cast<DWORD>(sizeof(tmp));
            std::memcpy(tmp, a + done, n);
            std::memcpy(a + done, b + done, n);
            std::memcpy(b + done, tmp, n);
        }
    }
}

// --- the run

bool g_read = false, g_on = false, g_shifted = false, g_failed = false;
bool g_loaded = false; // "loaded": the city was read already shifted (a larger city's save of a shifted run)
Shift g_shift;

// The view: .data as CopyFromGame gives it, and each larger table whole, renumbered back.
unsigned char *g_data = nullptr;
unsigned char *g_tables[kTableCount] = {};
DWORD g_tableBytes[kTableCount] = {};

unsigned char *LiveTable(const core::site::LimitTable &t)
{
    return At<unsigned char>(t);
}
unsigned char *LiveData(unsigned long address)
{
    return At<unsigned char>(address);
}
unsigned char *CopyTable(const core::site::LimitTable &t)
{
    for (int i = 0; i < kTableCount; ++i) {
        if (kTables[i] == &t || kTables[i]->address == t.address) {
            return g_tables[i];
        }
    }
    return nullptr;
}
unsigned char *CopyData(unsigned long address)
{
    return g_data + (address - kDataLow);
}

bool Prepare()
{
    if (!g_data || !g_shifted) {
        return false;
    }
    core::site::CopyFromGame(g_data, kDataLow, kDataSize);
    for (int i = 0; i < kTableCount; ++i) {
        std::memcpy(g_tables[i], LiveTable(*kTables[i]), g_tableBytes[i]);
    }
    Renumber(Memory{&CopyTable, &CopyData}, g_shift);
    // The tables' records as the game's .data names them (the original's counts) from the renumbered copies.
    for (int i = 0; i < kTableCount; ++i) {
        const core::site::LimitTable &t = *kTables[i];
        std::memcpy(g_data + (t.address - kDataLow), g_tables[i], t.count * t.size);
    }
    return true;
}

const void *Locate(unsigned long address, unsigned long size)
{
    for (int i = 0; i < kTableCount; ++i) {
        const unsigned long live = reinterpret_cast<unsigned long>(LiveTable(*kTables[i]));
        if (address >= live && address - live < g_tableBytes[i]) {
            return address - live + size <= g_tableBytes[i] ? g_tables[i] + (address - live) : nullptr;
        }
    }
    const unsigned long low = kDataLow + g_imageShift;
    unsigned long at = address;
    if (at < low || at - low >= kDataSize) {
        at = core::site::UnmapPointer(address); // a moved table that is not larger: where .data names it
    }
    if (at >= low && at - low < kDataSize && at - low + size <= kDataSize) {
        return g_data + (at - low);
    }
    return nullptr;
}

void CopyOut(unsigned char *out)
{
    std::memcpy(out, g_data, kDataSize);
}

// The trace's header names the copy; the comparison reads the shifts from this line (a number past the original's
// count that the copy does not put back, outside the save, is accepted only as exactly that shift).
char g_viewName[128] = "limit shift: the city renumbered back";
const core::diag::trace::View kView{g_viewName, &Prepare, &Locate, &CopyOut};

bool Read()
{
    constexpr DWORD kChars = 1024; // a test runner pads its variables to one length (hundreds of spaces)
    static wchar_t v[kChars];
    const DWORD n = GetEnvironmentVariableW(kVariable, v, kChars);
    if (n == 0 || n >= kChars) {
        if (n >= kChars) {
            core_log("limit shift: %ls is longer than %lu characters: not on", kVariable, kChars);
        }
        return false;
    }
    std::size_t len = std::wcslen(v);
    while (len > 0 && v[len - 1] == L' ') {
        v[--len] = 0;
    }
    // "on" shifts the three kinds of numbers; "buildings", "figures" or "routes" only that one (the others by 0),
    // to tell which kind of number a difference comes from; "copy" none (the copy and the hooks only).
    const Shift all = Widest();
    g_shift = all;
    if (std::wcscmp(v, L"copy") == 0) {
        g_shift = Shift{0, 0, 0};
    }
    else if (std::wcscmp(v, L"loaded") == 0) {
        g_loaded = true; // as "on", but the city is not renumbered
    }
    else if (std::wcscmp(v, L"buildings") == 0) {
        g_shift = Shift{all.buildings, 0, 0};
    }
    else if (std::wcscmp(v, L"figures") == 0) {
        g_shift = Shift{0, all.figures, 0};
    }
    else if (std::wcscmp(v, L"routes") == 0) {
        g_shift = Shift{0, 0, all.routes};
    }
    else if (std::wcscmp(v, L"on") != 0) {
        if (std::wcscmp(v, L"off") != 0) {
            core_log("limit shift: %ls is \"%ls\": not on", kVariable, v);
        }
        return false;
    }
    if (kBuildingTable.Count() < 2 * kBuildingTable.count ||
        kBuildingTable.Count() < static_cast<DWORD>(g_shift.buildings) + kBuildingTable.count ||
        kFigureTable.Count() < static_cast<DWORD>(g_shift.figures) + kFigureTable.count ||
        kRouteTable.Count() < static_cast<DWORD>(g_shift.routes) + kRouteTable.count ||
        kRouteOwnerTable.Count() != kRouteTable.Count()) {
        core_log("limit shift: asked for, but the tables do not have the larger counts: off");
        return false;
    }
    g_data = static_cast<unsigned char *>(VirtualAlloc(nullptr, kDataSize, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE));
    for (int i = 0; i < kTableCount && g_data; ++i) {
        g_tableBytes[i] = kTables[i]->Count() * kTables[i]->size;
        g_tables[i] = static_cast<unsigned char *>(
            VirtualAlloc(nullptr, g_tableBytes[i], MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE));
        if (!g_tables[i]) {
            g_data = nullptr;
        }
    }
    if (!g_data) {
        core_log("limit shift: asked for, but no memory for the copy: off");
        return false;
    }
    return true;
}

} // namespace

Shift Widest()
{
    const auto top = [](const core::site::LimitTable &t) {
        const int room = static_cast<int>(t.Count()) - static_cast<int>(t.count);
        return room < 0 ? 0 : room / 16 * 16;
    };
    return Shift{top(kBuildingTable), top(kFigureTable), top(kRouteTable)};
}

bool On()
{
    if (!g_read) {
        g_read = true;
        g_on = Read();
        if (g_on) {
            std::snprintf(g_viewName, sizeof g_viewName,
                          "limit shift: the city renumbered back; shifts: buildings %d, figures %d, routes %d",
                          g_shift.buildings, g_shift.figures, g_shift.routes);
            core_log("limit shift: on: %s (buildings +%d, figures +%d, routes +%d); the trace hashes it renumbered back",
                     g_loaded ? "the city is read shifted already, only the figures' free ring is rebuilt"
                              : "the city is renumbered before the first recorded tick",
                     g_shift.buildings, g_shift.figures, g_shift.routes);
        }
    }
    return g_on;
}

namespace {

char __fastcall RandomBuilding_detour(void *monsters, void *edx, int *building, int *x, int *y)
{
    const char picked = PickAsUnshifted(o_RandomBuilding, g_shift.buildings, monsters, edx, building, x, y);
    ++g_randomBuildingCalls;
    if (g_randomBuildingCalls <= kRandomBuildingLogged) {
        core_log("limit shift: a monster's random building (0x532d80) reached, time %d; it picked %d%s",
                 g_randomBuildingCalls, picked ? *building : 0,
                 g_randomBuildingCalls == kRandomBuildingLogged ? " (no more of these lines)" : "");
    }
    return picked;
}

bool InstallHooks()
{
    if (!Matches(kBuildingFirst) || !Matches(kRouteFirst)) {
        core_log("limit shift: a place of the two hooks does not match: the city is not renumbered");
        return false;
    }
    void *unused1 = nullptr, *unused2 = nullptr;
    if (!core_hook_install(kBuildingFirst.name, reinterpret_cast<void *>(kBuildingFirst.address + g_imageShift),
                           reinterpret_cast<void *>(&zeus_shift_building_first), &unused1) ||
        !core_hook_install(kRouteFirst.name, reinterpret_cast<void *>(kRouteFirst.address + g_imageShift),
                           reinterpret_cast<void *>(&zeus_shift_route_first), &unused2)) {
        core_log("limit shift: a hook could not be installed: the city is not renumbered");
        return false;
    }
    void *original = nullptr;
    if (Matches(kRandomBuilding) &&
        core_hook_install(kRandomBuilding.name, reinterpret_cast<void *>(kRandomBuilding.address + g_imageShift),
                          reinterpret_cast<void *>(&RandomBuilding_detour), &original)) {
        o_RandomBuilding = reinterpret_cast<RandomBuildingFn>(original);
        core_log("limit shift: a monster's random building (0x532d80) is counted%s",
                 g_shift.buildings ? " and picked as with the city's own numbers" : "");
    }
    else {
        core_log("limit shift: a monster's random building (0x532d80) is not counted (its place does not match)");
    }
    return true;
}

bool (*g_install)() = &InstallHooks;

} // namespace

// "loaded": the game rebuilt its ring of free figure numbers after loading (figure_free_list_rebuild 0x4d9f40) from
// the low numbers, which are all empty in a shifted city. The ring a shifted run would have: the same rule (from
// 1,999 down, a record whose state +0xe is 0 goes to the tail, state 2 and the others do not) on the shifted numbers.
// The slots past the ring's count keep what was there before the load: in a game just started (the trace starts only
// so), what figure_init 0x4d9ed0 wrote, slot k = k + 1, shifted as a shifted run renumbers it.
void RebuildRing()
{
    const Var<int> head{0xdbb840}, tail{0xdbb844}, count{0xdbb848};
    int *slot = At<int>(0xdbb84c);
    const unsigned char *figures = LiveTable(kFigureTable);
    int n = 0;
    for (int i = static_cast<int>(kFigureTable.count) - 1; i >= 1; --i) {
        const int number = i + g_shift.figures;
        if (figures[static_cast<DWORD>(number) * kFigureTable.size + 0xe] == 0) {
            slot[n++] = number;
        }
    }
    for (int k = n; k < static_cast<int>(kFigureTable.count) - 1; ++k) {
        slot[k] = k + 1 + g_shift.figures;
    }
    *head = 0;
    *tail = n < static_cast<int>(kFigureTable.count) - 1 ? n : 0;
    *count = n;
}

bool BeforeEntry()
{
    if (!On() || g_shifted) {
        return !g_failed;
    }
    g_failed = true; // until it is done
    g_zeusShiftBuildingFirst = 1 + g_shift.buildings;
    g_zeusShiftBuildingRecord = LiveTable(kBuildingTable) + static_cast<DWORD>(1 + g_shift.buildings) *
                                                                kBuildingTable.size;
    g_zeusShiftBuildingBack = reinterpret_cast<void *>(kBuildingBack + g_imageShift);
    g_zeusShiftRouteFirst = 1 + g_shift.routes;
    g_zeusShiftRouteBack = reinterpret_cast<void *>(kRouteBack + g_imageShift);
    if (!g_install()) {
        return false;
    }
    if (g_loaded) {
        RebuildRing();
    }
    else {
        Renumber(Memory{&LiveTable, &LiveData}, g_shift);
    }
    g_shifted = true;
    g_failed = false;
    core_log("limit shift: the city %s; new buildings from %d, new routes from %d",
             g_loaded ? "read shifted already (the figures' free ring rebuilt on the shifted numbers)" : "renumbered",
             g_zeusShiftBuildingFirst, g_zeusShiftRouteFirst);
    return true;
}

const core::diag::trace::View *View()
{
    return On() ? &kView : nullptr;
}

const unsigned char *Records(const core::site::LimitTable &t)
{
    if (g_on && g_shifted) {
        if (const unsigned char *c = CopyTable(t)) {
            return c;
        }
    }
    return At<const unsigned char>(t);
}

void Renumber(const Memory &m, const Shift &s)
{
    SwapRecords(m.table(kBuildingTable), kBuildingTable.size, static_cast<int>(kBuildingTable.count), s.buildings);
    SwapRecords(m.table(kFigureTable), kFigureTable.size, static_cast<int>(kFigureTable.count), s.figures);
    SwapRecords(m.table(kRouteTable), kRouteTable.size, static_cast<int>(kRouteTable.count), s.routes);
    SwapRecords(m.table(kRouteOwnerTable), kRouteOwnerTable.size, static_cast<int>(kRouteOwnerTable.count), s.routes);

    unsigned char *b = m.table(kBuildingTable);
    for (DWORD i = 0, n = kBuildingTable.Count(); i < n; ++i) {
        unsigned char *r = b + i * kBuildingTable.size;
        for (const Field &f : kBuildingFields) {
            Value(r + f.offset, f.width, f.of, s);
        }
        unsigned short kind;
        std::memcpy(&kind, r + kBuildingKind, 2);
        Value(r + kBuildingThird, Width::k16, kind == kBuildingThirdIsBuilding ? Of::kBuilding : Of::kFigure, s);
        for (const ByKind &f : kBuildingByKind) {
            if (Listed(f, kind)) {
                Value(r + f.field.offset, f.field.width, f.field.of, s);
            }
        }
        if (IsPiece(kind)) {
            for (const Field &f : kPieceFields) {
                Value(r + f.offset, f.width, f.of, s);
            }
            short third;
            std::memcpy(&third, r + kPieceThird, 2);
            const int named = Swap(third, static_cast<int>(kBuildingTable.count), s.buildings);
            if (named > 0 && static_cast<DWORD>(named) < n &&
                std::memcmp(b + static_cast<DWORD>(named) * kBuildingTable.size + kBuildingKind, &kind, 2) == 0) {
                Value(r + kPieceThird, Width::k16, Of::kBuilding, s);
            }
        }
    }
    unsigned char *fig = m.table(kFigureTable);
    for (DWORD i = 0, n = kFigureTable.Count(); i < n; ++i) {
        unsigned char *r = fig + i * kFigureTable.size;
        for (const Field &f : kFigureFields) {
            Value(r + f.offset, f.width, f.of, s);
        }
        const unsigned short kind = r[kFigureKind];
        bool point = false;
        if (kind == kFigureIsMonster && r[kFigureMonster] < kMonsterCount) {
            int monster;
            std::memcpy(&monster, m.data(kMonsterTable + r[kFigureMonster] * kMonsterSize), 4);
            for (int k : kMonsterWithPoint) {
                point = point || monster == k;
            }
        }
        if (!point) {
            Value(r + kFigureTarget, Width::k16, Of::kBuilding, s);
        }
        Value(r + kFigureHome, Width::k16, HomeIsFigure(kind) ? Of::kFigure : Of::kBuilding, s);
        for (unsigned char e : kFigureEventWithBuilding) {
            if (kind == kFigureEventFigure && r[kFigureEventKind] == e) {
                Value(r + kFigureEventBuilding, Width::k16, Of::kBuilding, s);
            }
        }
        for (const ByKind &f : kFigureByKind) {
            if (Listed(f, kind)) {
                Value(r + f.field.offset, f.field.width, f.field.of, s);
            }
        }
    }
    unsigned char *own = m.table(kRouteOwnerTable);
    for (DWORD i = 0, n = kRouteOwnerTable.Count(); i < n; ++i) {
        Value(own + i * kRouteOwnerTable.size, Width::k16, Of::kFigure, s);
    }
    unsigned char *list = m.table(kBuildingListTable);
    for (DWORD i = 0, n = kBuildingListTable.Count(); i < n; ++i) {
        Value(list + i * kBuildingListTable.size, Width::k16, Of::kBuilding, s);
    }
    for (const Fixed &f : kFixed) {
        for (DWORD i = 0; i < f.count; ++i) {
            Value(m.data(f.address + i * f.stride + f.offset), f.width, f.of, s);
        }
    }
    for (DWORD i = 0; i < kArmyCount; ++i) {
        for (DWORD o : kArmyFields) {
            Value(m.data(kArmy + i * kArmySize + o), Width::k16, Of::kFigure, s);
        }
    }
}

char PickAsUnshifted(RandomBuildingFn pick, int shift, void *monsters, void *edx, int *building, int *x, int *y)
{
    const int from = *building, oldX = *x, oldY = *y;
    const char picked = pick(monsters, edx, building, x, y);
    const int highest = *At<int>(kHighestBuilding) - shift; // the city's own highest number
    if (shift == 0 || highest <= 0) {
        return picked;
    }
    // The game's own pick is not used, but the place it read with it must be that building's: when it is not, the game's
    // code read the wrong record, and its answer goes on as it is, for the comparison to find.
    if (picked && *building > 0 && static_cast<DWORD>(*building) < kBuildingTable.Count()) {
        const unsigned char *own = LiveTable(kBuildingTable) + static_cast<DWORD>(*building) * kBuildingTable.size;
        short place[2];
        std::memcpy(&place[0], own + kBuildingX, 2);
        std::memcpy(&place[1], own + kBuildingY, 2);
        if (place[0] != *x || place[1] != *y) {
            core_log("limit shift: the game's own random building %d came with the place %d, %d, not its %d, %d", *building,
                     *x, *y, place[0], place[1]);
            return picked;
        }
    }
    using FromFn = char(__cdecl *)(int first, int *found, int kind, int ask);
    const int first = (from == 0 ? shift : from) + *At<int>(kRandom15) % highest + 1;
    int found = 0;
    *building = 0;
    *x = oldX;
    *y = oldY;
    if (!reinterpret_cast<FromFn>(kBuildingFrom + g_imageShift)(first, &found, 0, 5)) {
        return 0;
    }
    const unsigned char *r = LiveTable(kBuildingTable) + static_cast<DWORD>(found) * kBuildingTable.size;
    short at[2];
    std::memcpy(&at[0], r + kBuildingX, 2);
    std::memcpy(&at[1], r + kBuildingY, 2);
    *building = found;
    *x = at[0];
    *y = at[1];
    return 1;
}

void SetInstallForTest(bool (*install)())
{
    g_install = install;
}

void SetHooksForTest(void *buildingBack, void *routeBack, int buildingFirst, void *buildingRecord, int routeFirst)
{
    g_zeusShiftBuildingBack = buildingBack;
    g_zeusShiftRouteBack = routeBack;
    g_zeusShiftBuildingFirst = buildingFirst;
    g_zeusShiftBuildingRecord = buildingRecord;
    g_zeusShiftRouteFirst = routeFirst;
}

} // namespace zeus::limit_shift
