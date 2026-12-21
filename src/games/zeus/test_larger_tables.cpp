// Offline test of games/zeus/larger_tables and of the figure numbers past 1,999 (games/zeus/people_room), called by
// test_relocation with the tables enlarged on a copy of the exe's image. The game's functions are models of ours, written
// from the disassembly (the ring of free numbers: 0x4d9ed0, 0x4d9f40, 0x4d9fd0, 0x4da250), placed at the game's addresses.
#include "games/zeus/test_larger_tables.h"
#include "games/zeus/test_save_svx.h"

#include "core/diag/autorun.h"
#include "core/ui/notice.h"
#include "games/zeus/larger_tables.h"
#include "games/zeus/limit_tables.h"
#include "games/zeus/people_room.h"

#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <string>
#include <utility>
#include <vector>

extern "C" void zeus_load_blocks(int firstBlocksOnly);
extern "C" void zeus_load_blocks_detour(void);
extern "C" void zeus_row_of_numbers_detour(void);
extern "C" void zeus_stall_store_detour(void);

namespace core::diag::autorun { // an automatic run: the held records are only counted (stub)
bool Requested()
{
    return true;
}
} // namespace core::diag::autorun

namespace {
std::string g_notice;
}
namespace core::ui::notice { // the notice box (stub)
void Post(const char *text, bool)
{
    g_notice = text;
}
} // namespace core::ui::notice

namespace {

using namespace zeus;

void (*g_check)(bool, const char *);

const Var<int> kHead{0xdbb840}, kTail{0xdbb844}, kFree{0xdbb848}, kHighestEver{0x91ebf4};

int &Slot(int i)
{
    return *At<int>(0xdbb84c + static_cast<DWORD>(i) * 4);
}

unsigned char *Figure(int n)
{
    return At<unsigned char>(kFigureTable) + n * kFigureTable.size;
}

unsigned char *Building(int n)
{
    return At<unsigned char>(kBuildingTable) + n * kBuildingTable.size;
}

unsigned short &Owner(int n)
{
    return At<unsigned short>(kRouteOwnerTable)[n];
}

// --- the game's functions, models
void PutBack(int n)
{
    Slot(*kTail) = n;
    *kTail = *kTail + 1 < 1999 ? *kTail + 1 : 0;
    *kFree = *kFree + 1;
}

void Clear() // 0x4d9ed0 with the enlarged length
{
    std::memset(Figure(0), 0, kFigureTable.Count() * kFigureTable.size);
    *kHead = 0;
    *kTail = 0;
    *kFree = 0;
    for (int n = 1; n < 2000; ++n) {
        PutBack(n);
    }
}

int __cdecl Create(int, int kind, int, int, int, int) // 0x4d9fd0
{
    if (*kFree == 0) {
        return 0;
    }
    const int n = Slot(*kHead);
    *kHead = *kHead + 1 < 1999 ? *kHead + 1 : 0;
    *kFree = *kFree - 1;
    if (n <= 0 || Figure(n)[0xe] != 0) {
        return 0;
    }
    std::memset(Figure(n), 0, kFigureTable.size);
    Figure(n)[0xe] = 1;
    Figure(n)[0xa] = static_cast<unsigned char>(kind);
    return n;
}

int g_deleteAlso = 0; // one more figure deleted inside the next delete

void __cdecl Delete(int n) // 0x4da250: its last act is the ring
{
    if (g_deleteAlso) {
        const int other = g_deleteAlso;
        g_deleteAlso = 0;
        Delete(other);
    }
    std::memset(Figure(n), 0, kFigureTable.size);
    PutBack(n);
}

std::vector<int> g_counted;
int g_kind6 = 0;

void __cdecl SoldierCount(int n, int up)
{
    g_counted.push_back(up == 1 ? n : -n);
}

void __cdecl KindCount()
{
    ++g_kind6;
}

void __cdecl Rebuild() // 0x4d9f40, its own records
{
    *kHead = 0;
    *kTail = 0;
    *kFree = 0;
    for (int n = 1999; n > 0; --n) {
        if (Figure(n)[0xe] == 0) {
            PutBack(n);
        }
    }
}

// building_create: here only the number asked for (0x493e70 with a number), or 0.
int __cdecl BuildingCreate(int kind, int, int, int, int number)
{
    if (number >= static_cast<int>(kBuildingTable.Count())) {
        return 0;
    }
    Building(number)[0] = 3;
    Building(number)[0x10] = static_cast<unsigned char>(kind);
    return number;
}

// 0x5b0990: the records cleared, the highest building number too; no rebuild of the ring, nothing loaded.
int __cdecl NewCity(int a)
{
    std::memset(Building(0), 0, kBuildingTable.Count() * kBuildingTable.size);
    *kHighestEver = 0;
    Clear();
    return a + 1;
}

std::string g_saved;
int g_savedParent = -1;
int __cdecl SaveWrite(const char *path, int parent)
{
    g_saved = path;
    g_savedParent = parent;
    return 7;
}

int g_nearestCount = -1;
int __cdecl Nearest(int x, int y, int *tiles, int *costs, int count)
{
    g_nearestCount = count;
    return x * 1000 + y + (tiles && costs ? 0 : 1000000);
}

// A jump to fn at a game address of the image.
void Place(DWORD address, void *fn)
{
    BYTE *at = reinterpret_cast<BYTE *>(address + g_imageShift);
    DWORD old = 0;
    VirtualProtect(at, 5, PAGE_EXECUTE_READWRITE, &old);
    const DWORD rel = reinterpret_cast<DWORD>(fn) - reinterpret_cast<DWORD>(at + 5);
    at[0] = 0xe9;
    std::memcpy(at + 1, &rel, 4);
    VirtualProtect(at, 5, old, &old);
    FlushInstructionCache(GetCurrentProcess(), at, 5);
}

template <typename F> F DetourOf(const Detour *list, int count, DWORD address)
{
    for (int i = 0; i < count; ++i) {
        if (list[i].site->address == address) {
            return reinterpret_cast<F>(list[i].detour);
        }
    }
    return nullptr;
}

// --- 0x4c59f9: stores 1 .. count as the game's loop does, through our detour; the stored count comes back in esi
extern "C" {
void *g_stallDetour = reinterpret_cast<void *>(&zeus_stall_store_detour);
void stall_next(void); // the game's own six bytes, then on at 0x4c59ff
void stall_skip(void); // 0x4c59ff
__asm__(".text\n"
        ".globl _stall_next\n"
        "_stall_next:\n\t"
        "movl %edi, (%ebx)\n\t"
        "incl %esi\n\t"
        "addl $4, %ebx\n\t"
        "jmp _stall_skip\n");
__attribute__((naked)) int __cdecl StallLoop(int *, int)
{
    __asm__ volatile("pushl %ebx\n\t"
                     "pushl %esi\n\t"
                     "pushl %edi\n\t"
                     "pushl %ebp\n\t"
                     "movl 20(%esp), %ebx\n\t"
                     "movl 24(%esp), %ebp\n\t"
                     "xorl %esi, %esi\n\t"
                     "movl $1, %edi\n\t"
                     "2:\n\t"
                     "jmp *_g_stallDetour\n\t"
                     ".globl _stall_skip\n"
                     "_stall_skip:\n\t"
                     "incl %edi\n\t"
                     "cmpl %ebp, %edi\n\t"
                     "jle 2b\n\t"
                     "movl %esi, %eax\n\t"
                     "popl %ebp\n\t"
                     "popl %edi\n\t"
                     "popl %esi\n\t"
                     "popl %ebx\n\t"
                     "ret\n\t");
}
}

// --- 0x50d723 in the middle of save_load: our detour with the function's stack (its second argument at [esp + 0x54]),
// registers and flags of a known value; what comes back in them
extern "C" {
void *g_loadDetour = reinterpret_cast<void *>(&zeus_load_blocks_detour);
void load_next(void);
__attribute__((naked)) int __cdecl LoadThrough(int, unsigned *)
{
    __asm__ volatile("pushl %ebp\n\t"
                     "pushl %ebx\n\t"
                     "pushl %esi\n\t"
                     "pushl %edi\n\t"
                     "movl 20(%esp), %eax\n\t"
                     "subl $0x58, %esp\n\t"
                     "movl $0x7777, 0x50(%esp)\n\t"
                     "movl %eax, 0x54(%esp)\n\t"
                     "movl $0x11, %ebx\n\t"
                     "movl $0x22, %esi\n\t"
                     "movl $0x33, %edi\n\t"
                     "movl $0x44, %ebp\n\t"
                     "movl $0x55, %ecx\n\t"
                     "movl $0x66, %edx\n\t"
                     "movl $0x99, %eax\n\t"
                     "stc\n\t"
                     "jmp *_g_loadDetour\n\t"
                     ".globl _load_next\n"
                     "_load_next:\n\t"
                     "pushfl\n\t"
                     "pushal\n\t"
                     "movl %esp, %esi\n\t"
                     "movl 148(%esp), %edi\n\t" // 36 pushed here, 0x58, 16, the return address, the first argument
                     "movl $9, %ecx\n\t"
                     "cld\n\t"
                     "rep movsl\n\t"
                     "addl $36, %esp\n\t"
                     "movl 0x54(%esp), %eax\n\t"
                     "addl $0x58, %esp\n\t"
                     "popl %edi\n\t"
                     "popl %esi\n\t"
                     "popl %ebx\n\t"
                     "popl %ebp\n\t"
                     "ret\n\t");
}
}

void LoadHook()
{
    larger_tables::SetLoadForTest(reinterpret_cast<void *>(&load_next));
    bool ok = true;
    for (const int firstOnly : {0, 1, 7}) {
        Figure(5000)[9] = 5;
        unsigned r[9] = {}; // pushal's order: edi esi ebp esp ebx edx ecx eax, then the flags
        const int back = LoadThrough(firstOnly, r);
        ok = ok && back == firstOnly && r[0] == 0x33 && r[1] == 0x22 && r[2] == 0x44 && r[4] == 0x11 && r[5] == 0x66 &&
             r[6] == 0x55 && r[7] == 0x99 && (r[8] & 1) == 1 && Figure(5000)[9] == (firstOnly ? 5 : 0);
    }
    Figure(5000)[9] = 0;
    g_check(ok, "loading: the hook inside save_load: its second argument read, every register and the flags kept");
}

void StackArrays()
{
    larger_tables::SetStoreForTest(reinterpret_cast<void *>(&stall_next), reinterpret_cast<void *>(&stall_skip));
    bool ok = true;
    for (const int count : {1, 3999, 4000, 4001, 8000}) {
        std::vector<int> array(8100, -5);
        const int stored = StallLoop(array.data(), count);
        const int want = count < 4000 ? count : 4000;
        ok = ok && stored == want;
        for (int i = 0; i < 8100; ++i) {
            ok = ok && array[i] == (i < want ? i + 1 : -5);
        }
    }
    g_check(ok, "stack arrays: 1, 3,999, 4,000, 4,001, 8,000 stalls: the first 4,000 stored, nothing past them");

    int n = 0;
    const Detour *list = larger_tables::Detours(&n);
    const auto nearest = DetourOf<int(__cdecl *)(int, int, int *, int *, int)>(list, n, 0x58aad0);
    Place(0x58aad0, reinterpret_cast<void *>(&Nearest));
    int tiles = 0, costs = 0;
    ok = nearest != nullptr;
    for (const int count : {-1, 0, 1, 3999, 4000, 4001, 8000}) {
        const int r = nearest(12, 34, &tiles, &costs, count);
        ok = ok && r == 12034 && g_nearestCount == (count < 4000 ? count : 4000);
    }
    g_check(ok, "stack arrays: the nearest of many: at most 4,000 candidates, the other arguments and the result kept");
}

// --- building_create's search (0x493e70 .. 0x493fdf), the game's own machine code on the image: its three absolute
// addresses made to name the image, 0x4a6f80 (is the number reserved) answers no, and its two ends come back here with
// the number found, or 0.
extern "C" {
void *g_rowLoop = nullptr; // 0x493f8f in the image
__attribute__((naked)) void RowNext(void) // the six bytes our hook replaces
{
    __asm__ volatile("leal 0x118(%ebx), %ecx\n\t"
                     "jmp *_g_rowLoop\n\t");
}
__attribute__((naked)) void RowFound(void) // 0x493eb7: the number is where the function keeps it, its fifth argument
{
    __asm__ volatile("movl 0x24(%esp), %eax\n\t"
                     "popl %edi\n\t"
                     "popl %esi\n\t"
                     "popl %ebp\n\t"
                     "popl %ebx\n\t"
                     "ret\n\t");
}
__attribute__((naked)) void RowNone(void) // 0x49442d: no room
{
    __asm__ volatile("xorl %eax, %eax\n\t"
                     "popl %edi\n\t"
                     "popl %esi\n\t"
                     "popl %ebp\n\t"
                     "popl %ebx\n\t"
                     "ret\n\t");
}
}

int __cdecl NotReserved(int)
{
    return 0;
}

void RowsOfNumbers()
{
    const int B = static_cast<int>(kBuildingTable.Count()); // the larger count
    const std::vector<unsigned char> buildings(Building(0), Building(B));
    const auto real = [](DWORD field) { // a 4-byte address in the code: the game's, made this program's
        DWORD v, old = 0;
        void *at = reinterpret_cast<void *>(field + g_imageShift);
        std::memcpy(&v, at, 4);
        v += g_imageShift;
        VirtualProtect(at, 4, PAGE_EXECUTE_READWRITE, &old);
        std::memcpy(at, &v, 4);
        VirtualProtect(at, 4, old, &old);
    };
    real(0x493e7c); // the byte 0xdb68b8 it sets
    real(0x493f54); // the first building's state
    real(0x493fcd); // the end of the table (the new one)
    Place(0x4a6f80, reinterpret_cast<void *>(&NotReserved));
    Place(0x493eb7, reinterpret_cast<void *>(&RowFound));
    Place(0x49442d, reinterpret_cast<void *>(&RowNone));
    g_rowLoop = reinterpret_cast<void *>(0x493f8f + g_imageShift);
    const auto search = [](int inARow) {
        return reinterpret_cast<int(__cdecl *)(int, int, int, int, int)>(0x493e70 + g_imageShift)(0x64, 10, 20, inARow, 0);
    };
    // Every number in use but those of the holes [from, to].
    const auto holes = [B](std::initializer_list<std::pair<int, int>> free) {
        for (int n = 0; n < B; ++n) {
            Building(n)[0] = 1;
        }
        for (const auto &f : free) {
            for (int n = f.first; n <= f.second; ++n) {
                Building(n)[0] = 0;
            }
        }
    };
    // What lies behind the table (0xa3fd58, the game's scratch counts and the first matrix) is zero, as it mostly is.
    std::memset(At<unsigned char>(0xa3fd58), 0, 0x6c);
    std::memset(At<unsigned char>(0xa3fdc4), 0, 16000);

    // The game's own search first: it takes a row that ends behind the table.
    holes({{B - 9, B - 1}});
    const int without = search(10);

    BYTE jump[6] = {0xe9, 0, 0, 0, 0, 0x90};
    BYTE *at = reinterpret_cast<BYTE *>(0x493f89 + g_imageShift);
    const DWORD rel = reinterpret_cast<DWORD>(&zeus_row_of_numbers_detour) - reinterpret_cast<DWORD>(at + 5);
    std::memcpy(jump + 1, &rel, 4);
    DWORD old = 0;
    VirtualProtect(at, 6, PAGE_EXECUTE_READWRITE, &old);
    std::memcpy(at, jump, 6);
    VirtualProtect(at, 6, old, &old);
    FlushInstructionCache(GetCurrentProcess(), at, 6);
    larger_tables::SetRowForTest(reinterpret_cast<void *>(&RowNext), reinterpret_cast<void *>(0x493fbf + g_imageShift));

    g_check(without == B - 9 && search(10) == 0, "a row of numbers: one too few at the end: refused (the game alone takes the last nine and the end of the table)");
    bool ok = search(9) == B - 9; // just enough
    holes({{B - 10, B - 1}});
    ok = ok && search(10) == B - 10 && search(11) == 0 && search(2) == B - 10;
    holes({{B - 1, B - 1}});
    ok = ok && search(2) == 0;
    g_check(ok, "a row of numbers: just enough at the end is taken, to the very last number");
    holes({{100, 109}, {B - 5, B - 1}});
    ok = search(10) == 100 && search(5) == 100 && search(11) == 0;
    holes({{50, 53}, {200, 209}, {3995, 4004}, {B - 1, B - 1}}); // too short, then long enough, also across 4,000
    ok = ok && search(10) == 200 && search(4) == 50;
    holes({{50, 53}, {3995, 4004}, {B - 5, B - 1}});
    ok = ok && search(10) == 3995;
    g_check(ok, "a row of numbers: an earlier row that is long enough is found, whatever the end has");
    holes({{B - 1, B - 1}});
    ok = search(0) == B - 1 && search(1) == B - 1;
    holes({});
    g_check(ok && search(0) == 0 && search(1) == 0 && search(10) == 0,
            "a row of numbers: one part only: the very last number is used; a full table has none");
    std::memcpy(Building(0), buildings.data(), buildings.size());
}

void LoadAndSave()
{
    int n = 0;
    const Detour *list = larger_tables::Detours(&n);
    const auto save = DetourOf<int(__cdecl *)(const char *, int)>(list, n, 0x50e2c0);
    Place(0x50e2c0, reinterpret_cast<void *>(&SaveWrite));
    const auto saves = [&] {
        g_saved.clear();
        g_notice.clear();
        const int r = save("a.sav", 1);
        return r == 7 && g_saved == "a.sav" && g_savedParent == 1 && g_notice.empty();
    };
    // A larger city goes the .svx way: the game is asked for its blocks in a part file, without the parent city (the
    // model returns 7, as a game that could not open the file: nothing more is written and the game's own message is
    // the player's).
    const auto refuses = [&] {
        g_saved.clear();
        g_notice.clear();
        const int r = save("a.sav", 1);
        return r == 1 && g_saved == "a.svx.part" && g_savedParent == 0 && g_notice.empty();
    };
    const auto fresh = [] {
        zeus_load_blocks(0);
        *kHighestEver = 100;
    };
    fresh();
    Building(3999)[0] = 1;
    Figure(1999)[0xe] = 1;
    Owner(999) = 5;
    g_check(saves(), "saving: a city with every one of the original's records in use is saved");
    const int B = static_cast<int>(kBuildingTable.Count()), F = static_cast<int>(kFigureTable.Count()),
              P = static_cast<int>(kRouteTable.Count()); // the larger counts
    bool ok = true;
    for (const int i : {4000, B - 1}) {
        Building(i)[0] = 3;
        ok = ok && refuses();
        fresh();
        ok = ok && saves();
    }
    for (const int i : {2000, F - 1}) {
        Figure(i)[0xe] = 2;
        ok = ok && refuses();
        fresh();
        ok = ok && saves();
    }
    for (const int i : {1000, P - 1}) {
        Owner(i) = 0x100; // only the high byte
        ok = ok && refuses();
        fresh();
        ok = ok && saves();
    }
    *kHighestEver = 4000;
    ok = ok && refuses();
    *kHighestEver = 3999;
    ok = ok && saves();
    // A building past the original's made and gone again before the game looked at its highest number.
    const auto create = DetourOf<int(__cdecl *)(int, int, int, int, int)>(list, n, 0x493e70);
    Place(0x493e70, reinterpret_cast<void *>(&BuildingCreate));
    ok = ok && create(2, 0, 0, 0, 3999) == 3999 && saves() && create(2, 0, 0, 0, B) == 0 && saves();
    ok = ok && create(2, 0, 0, 0, 4000) == 4000;
    std::memset(Building(4000), 0, kBuildingTable.size);
    ok = ok && larger_tables::Count().buildings == 0 && refuses();
    fresh();
    ok = ok && saves();
    larger_tables::ExtraFigureMade();
    ok = ok && refuses();
    // A new adventure after a larger city: nothing is loaded, the game only clears its records.
    const auto newCity = DetourOf<int(__cdecl *)(int)>(list, n, 0x5b0990);
    Place(0x5b0990, reinterpret_cast<void *>(&NewCity));
    At<unsigned short>(kBuildingListTable)[5000] = 4100;
    Owner(2000) = 4;
    ok = ok && newCity(4) == 5 && saves() && At<unsigned short>(kBuildingListTable)[5000] == 0 && Owner(2000) == 0;
    Building(3999)[0] = 1;
    Figure(1999)[0xe] = 1;
    Owner(999) = 5;
    g_check(ok && saves(), "saving: any extra building, figure or route, now or before: written as .svx, never in the game's own format");

    // Loading: the whole file clears the extra records, the first blocks only leave the running city alone.
    Building(4000)[7] = Building(B - 1)[279] = 9;
    Figure(2000)[3] = Figure(F - 1)[387] = 9;
    At<unsigned char>(kRouteTable)[1000 * 500] = At<unsigned char>(kRouteTable)[P * 500 - 1] = 9;
    Owner(1000) = Owner(P - 1) = 9;
    At<unsigned short>(kBuildingListTable)[4000] = At<unsigned short>(kBuildingListTable)[B - 1] = 9;
    At<unsigned short>(kBuildingListTable)[3999] = 77;
    zeus_load_blocks(1);
    ok = Building(B - 1)[279] == 9 && Owner(P - 1) == 9;
    zeus_load_blocks(0);
    const auto zero = [](const core::site::LimitTable &t) {
        const unsigned char *p = At<unsigned char>(t);
        for (DWORD i = t.count * t.size; i < t.Count() * t.size; ++i) {
            if (p[i]) {
                return false;
            }
        }
        return true;
    };
    ok = ok && zero(kBuildingTable) && zero(kFigureTable) && zero(kRouteTable) && zero(kRouteOwnerTable) &&
         zero(kBuildingListTable) && Building(3999)[0] == 1 && Figure(1999)[0xe] == 1 && Owner(999) == 5 &&
         At<unsigned short>(kBuildingListTable)[3999] == 77 && *At<BYTE>(0xa3fd58) == 0;
    g_check(ok, "loading: the extra records cleared, the original's kept; reading only the first blocks clears nothing");
}

void Numbers()
{
    int n = 0;
    const Detour *list = people_room::Detours(&n);
    const auto create = DetourOf<int(__cdecl *)(int, int, int, int, int, int)>(list, n, 0x4d9fd0);
    const auto remove = DetourOf<void(__cdecl *)(int)>(list, n, 0x4da250);
    const auto rebuild = DetourOf<void(__cdecl *)()>(list, n, 0x4d9f40);
    Place(0x4d9fd0, reinterpret_cast<void *>(&Create));
    Place(0x4da250, reinterpret_cast<void *>(&Delete));
    Place(0x4d9f40, reinterpret_cast<void *>(&Rebuild));
    Place(0x4e3420, reinterpret_cast<void *>(&SoldierCount));
    Place(0x410490, reinterpret_cast<void *>(&KindCount));
    const auto make = [&](int kind = 1) { return create(0, kind, 0, 0, 0, 0); };

    // Within the original's numbers: the same numbers and the same ring as the game alone, through a long random run.
    std::vector<std::vector<int>> logs;
    std::vector<int> rings[2];
    for (const bool ours : {false, true}) {
        Clear();
        std::vector<int> log, live;
        unsigned seed = 7;
        for (int step = 0; step < 60000; ++step) {
            seed = seed * 1103515245u + 12345u;
            const unsigned r = seed >> 16;
            if (live.size() < 1990 && (live.empty() || r % 5 < 3)) {
                const int m = ours ? make() : Create(0, 1, 0, 0, 0, 0);
                log.push_back(m);
                live.push_back(m);
            }
            else {
                const std::size_t k = r % live.size();
                ours ? remove(live[k]) : Delete(live[k]);
                log.push_back(-live[k]);
                live[k] = live.back();
                live.pop_back();
            }
        }
        for (int i = 0; i < 1999; ++i) {
            rings[ours].push_back(Slot(i));
        }
        rings[ours].insert(rings[ours].end(), {*kHead, *kTail, *kFree});
        logs.push_back(log);
    }
    g_check(logs[0] == logs[1] && rings[0] == rings[1] && people_room::ExtraNumbers() == 0,
            "numbers: up to 1,999 figures: the same numbers and the same ring as without us (60,000 steps)");

    // All of the original's used up, then across, to the very last, and one too many.
    Clear();
    bool ok = true;
    for (int i = 1; i < 2000; ++i) {
        ok = ok && make() == i;
    }
    ok = ok && *kFree == 0 && people_room::ExtraNumbers() == 0;
    const int F = static_cast<int>(kFigureTable.Count()); // the larger count
    for (int i = 2000; i < F; ++i) {
        ok = ok && make() == i && *kFree == 0 && *kHead == *kTail;
    }
    g_check(ok && make() == 0 && people_room::ExtraNumbers() == F - 2000,
            "numbers: 1 .. 1,999 from the ring, then 2,000 to the last of the larger table, then none");

    // Given back: an extra number never stays in the ring, the lowest free one is next.
    remove(2500);
    remove(2100);
    ok = *kFree == 0 && *kHead == *kTail && make() == 2100 && make() == 2500;
    remove(3000);
    remove(17);
    ok = ok && *kFree == 1 && make() == 17 && make() == 3000 && make() == 0;
    g_check(ok, "numbers: an extra number given back leaves the ring as it was; the original's come first again");

    // The ring full (every original figure gone) while extra ones are deleted: the head's number is not lost.
    for (int i = 1; i < 2000; ++i) {
        remove(i);
    }
    const std::vector<int> before(&Slot(0), &Slot(0) + 1999);
    ok = *kFree == 1999 && *kHead == *kTail;
    remove(4000);
    remove(2000);
    ok = ok && *kFree == 1999 && *kHead == *kTail && std::vector<int>(&Slot(0), &Slot(0) + 1999) == before;
    for (int i = 1; i < 2000; ++i) {
        ok = ok && make() == i;
    }
    g_check(ok && make() == 2000 && make() == 4000, "numbers: extra figures deleted while the ring is full: nothing lost");

    // Another figure deleted inside the delete: the ring is left as the game has it, and no number is handed out twice.
    g_deleteAlso = 5;
    remove(4500);
    ok = *kFree == 2 && make() == 5 && make() == 4500 && make() == 0;
    g_check(ok, "numbers: two deleted in one: both come back, neither twice");

    // After loading: the records decide. 2,000 in use (kind 6), 2,001 free, 2,002 to be removed, the last in use.
    zeus_load_blocks(0);
    std::memset(Figure(0), 0, 2000 * kFigureTable.size);
    for (int i = 1; i < 2000; ++i) {
        Figure(i)[0xe] = 1;
    }
    Figure(2000)[0xe] = 1;
    Figure(2000)[0xa] = 6;
    Figure(2002)[0xe] = 2;
    Figure(2002)[0xa] = 1;
    Figure(F - 1)[0xe] = 1;
    g_counted.clear();
    g_kind6 = 0;
    rebuild();
    ok = g_counted == std::vector<int>{F - 1, 2000} && g_kind6 == 1 && *kFree == 0 && larger_tables::TooLargeToSave();
    g_check(ok && make() == 2001 && make() == 2003, "numbers: after loading: the free ones by the records, the ones in use counted");
    zeus_load_blocks(0);
    Figure(1234)[0xe] = 0;
    *kHighestEver = 1;
    g_counted.clear();
    rebuild();
    ok = g_counted.empty() && !larger_tables::TooLargeToSave() && make() == 1234 && !larger_tables::TooLargeToSave() &&
         make() == 2000 && larger_tables::TooLargeToSave();
    remove(2000);
    g_check(ok && larger_tables::TooLargeToSave(),
            "numbers: a city of the original's size can be saved until an extra figure was made, even when it is gone");
}

} // namespace

void LargerTables(void (*check)(bool ok, const char *what))
{
    g_check = check;
    StackArrays();
    LoadHook();
    RowsOfNumbers(); // before the others put a model at 0x493e70
    LoadAndSave();
    Numbers();
    SvxFiles(g_check);
}
