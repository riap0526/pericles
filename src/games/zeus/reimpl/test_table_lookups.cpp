// Offline test of games/zeus/reimpl/table_lookups (the trade flags from two percentages, the slot record's copy, the
// building's slot tile) and of the target object's constructor in record_inits, of Zeus.exe 2.1.4.0 (SHA256
// 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57): our functions against what the disassembly says
// they do, on a copy of the game's address range (core::site::g_imageShift; none of them calls anything, no game, no
// DLL). The test places its data at addresses it writes as literals (not the implementation's constants).
// Hand-written cases with the whole eax and the memory as literals; random states against a model written a second
// way (by what each function means, not instruction by instruction); after every call, every byte that changed in the
// watched ranges must be inside a buffer the caller handed in (the registrations declare no fixed memory: a variable
// or a record on the caller's stack, here a buffer of the test's); every branch mark reached.
#include "games/zeus/reimpl/record_inits.h"
#include "games/zeus/reimpl/table_lookups.h"

#include "games/zeus/reimpl/test_query_harness.h"

namespace {

using namespace query_test;
namespace zr = zeus::reimpl;

// --- the game's addresses as the disassembly has them, written here again on purpose

constexpr u32 kLitBuildings = 0x92e658, kLitBuildingSize = 0x118;
constexpr u32 kLitSlotRecords = 0x63b3d0, kLitCells = 0x642388, kLitTiles = 0x642888, kLitOrigin = 0xda2f80;
constexpr u32 kLitGlobal = 0x665e44, kLitHeroes = 0xf0e4e8, kLitHeroSize = 28;
// The three buffers the test hands in as a caller's own (outside every table), 0x10 apart.
constexpr u32 kBufA = 0x1080100, kBufB = 0x1080110, kBufC = 0x1080120;

u32 BA(u32 b, u32 field)
{
    return kLitBuildings + b * kLitBuildingSize + field;
}

enum Fn {
    kTrade,
    kCopy,
    kTile,
    kGoto,
    kFnCount,
};

const ri::Replaced *const kRegs[kFnCount] = {&zr::kTradeFlagsPct, &zr::kSlotRecordCopy, &zr::kBldSlotTile,
                                             &zr::kGotoTargetCtor};
const char *const kNames[kFnCount] = {"trade_flags_pct", "slot_record_copy", "bld_slot_tile", "goto_target_ctor"};

// The arguments of one call: this (a game address, for the copy), the plain arguments and the three pointers, each
// with the size of the buffer it points to (0: none). A buffer's bytes may be written without being declared.
struct Args {
    u32 self = 0;
    s32 a[4] = {};
    u32 p[3] = {};
    u32 psize[3] = {};
};

const u32 kNoSelf = 0x00000bad;

int Ours(int f, const Args &x)
{
    switch (f) {
    case kTrade: return zr::TradeFlagsPct(x.a[0], x.a[1], x.a[2], Self(x.p[0]), Self(x.p[1]), Self(x.p[2]));
    case kCopy: return zr::SlotRecordCopy(Self(x.self), Self(x.p[0]), x.a[0]);
    case kTile:
        return zr::BldSlotTile(Self(kNoSelf), Self(x.p[0]), x.a[2], x.a[0], Self(x.p[1]), Self(x.p[2]), x.a[3], x.a[1]);
    default: return zr::GotoTargetCtor(Self(x.p[0]), x.a[0], x.a[1], x.a[2], x.a[3]);
    }
}

// --- the model, written a second way

// The two percentages place the town on a band of three; every band has its flags and level.
u32 ModelTrade(const Args &x)
{
    const s32 pa = x.a[0], pb = x.a[1], mode = x.a[2];
    const u32 fa = x.p[0], fb = x.p[1], lv = x.p[2];
    const auto put = [&](u32 level, u8 b, u8 a) {
        Wr<u32>(lv, level);
        Wr<u8>(fb, b);
        Wr<u8>(fa, a);
    };
    if (mode == 0) {
        put(0, 0, 0);
        return lv;
    }
    if (mode == 1) {
        Wr<u8>(fb, 1);
        if (pa < 50) {
            Wr<u8>(fa, 1);
            Wr<u32>(lv, 2);
            return static_cast<u32>(pa);
        }
        Wr<u8>(fa, 0);
        Wr<u32>(lv, pa < 100 ? 1 : 0);
        return pa < 100 ? fa : lv;
    }
    if (pa > 100 && pb > 100) {
        put(0, 0, 0);
    }
    if (pa < 50 && pb > 100) {
        put(2, 1, 1);
    }
    if (pa >= 100) {
        return lv;
    }
    if (pb > 100) {
        put(1, 1, 0);
    }
    if (pb >= 100) {
        return lv;
    }
    put(2, 0, 1);
    return lv;
}
u32 ModelCopy(const Args &x)
{
    const u32 slot = 5 * Rd<u32>(x.self + 8) + static_cast<u32>(x.a[0]);
    std::memmove(Mem(x.p[0]), Mem(kLitSlotRecords + 24 * slot), 24);
    return x.p[0];
}
u32 ModelTile(const Args &x)
{
    const u32 rec = kLitBuildings + static_cast<u32>(x.a[0]) * kLitBuildingSize;
    const s32 type = Rd<s16>(rec + 0x12);
    const u32 tile = kLitTiles + static_cast<u32>(type) * 36;
    const u32 index = static_cast<u32>(x.a[1]);
    const u32 k = Rd<u32>(tile + 4 * index);
    Wr<u32>(x.p[1], Rd<u32>(tile + 0x10));
    Wr<u8>(x.p[2], Rd<u8>(tile + 0x14 + 4 * index));
    const s32 pos = static_cast<s32>(Rd<u32>(kLitCells + 4 * (k + static_cast<u32>(type) * 8)) + Rd<u32>(rec + 0xc) -
                                     Rd<u32>(kLitOrigin));
    Wr<s32>(x.p[0], pos % 228);
    Wr<s32>(x.p[0] + 4, pos / 228);
    return x.p[0];
}
u32 ModelGoto(const Args &x)
{
    const u32 t = x.p[0];
    Wr<u32>(t, 0x5d8384);
    Wr<s32>(t + 4, x.a[0]);
    Wr<u8>(t + 0x15, static_cast<u8>(x.a[1]));
    if (static_cast<u8>(x.a[1]) == 1) {
        Wr<u32>(t + 0x10, Rd<u32>(kLitGlobal));
        Wr<s32>(t + 8, x.a[2]);
        Wr<s32>(t + 0xc, x.a[3]);
    }
    else {
        const u32 rec = kLitBuildings + static_cast<u32>(x.a[0]) * kLitBuildingSize;
        Wr<u32>(t + 0x10, Rd<u8>(rec + 0xac));
        Wr<s32>(t + 8, Rd<s16>(rec + 6));
        Wr<s32>(t + 0xc, Rd<s16>(rec + 8));
    }
    return t;
}
u32 Model(int f, const Args &x)
{
    switch (f) {
    case kTrade: return ModelTrade(x);
    case kCopy: return ModelCopy(x);
    case kTile: return ModelTile(x);
    default: return ModelGoto(x);
    }
}

// --- the watched ranges: what a call may change is looked for in these

struct Range {
    u32 low, size;
};
const Range kWatched[] = {{0x63b000, 0x9000},  {0x665000, 0x1000}, {0x92e000, 0x5000}, {0xa3e000, 0x3000},
                          {0xda2000, 0x1000}, {0xf0e000, 0x1000}, {0x1080000, 0x1000}};
std::vector<u8> Save()
{
    std::vector<u8> s;
    for (const Range &r : kWatched) {
        s.insert(s.end(), Mem(r.low), Mem(r.low) + r.size);
    }
    return s;
}
void Load(const std::vector<u8> &s)
{
    std::size_t at = 0;
    for (const Range &r : kWatched) {
        std::memcpy(Mem(r.low), s.data() + at, r.size);
        at += r.size;
    }
}
// How many bytes changed that are neither declared by the registration (none is) nor in a buffer the caller handed in.
long OutsideDeclared(const std::vector<u8> &before, const std::vector<u8> &after, const ri::Replaced &reg,
                     const Args &x)
{
    long outside = 0;
    std::size_t at = 0;
    for (const Range &r : kWatched) {
        for (u32 i = 0; i < r.size; ++i, ++at) {
            if (before[at] == after[at]) {
                continue;
            }
            const u32 a = r.low + i;
            bool in = false;
            for (int k = 0; k < 3 && !in; ++k) {
                in = x.psize[k] != 0 && a >= x.p[k] && a < x.p[k] + x.psize[k];
            }
            for (int k = 0; k < reg.impl.writeCount && !in; ++k) {
                const ri::Region &w = reg.impl.writes[k];
                in = a >= w.address && a < w.address + w.stride * w.count && (a - w.address) % w.stride < w.size;
            }
            outside += !in;
        }
    }
    return outside;
}

std::vector<Entry> g_all;

// Ours against the model on the current state; the state is left as ours made it. want, when given, is the whole eax.
bool Compare(int f, const Args &x, const char *what, const u32 *want = nullptr)
{
    const ri::Replaced &reg = *kRegs[f];
    const std::vector<u8> before = Save();
    u32 got;
    {
        ri::BranchProbe probe(reg.branches.count);
        got = static_cast<u32>(Ours(f, x));
        g_marks[static_cast<std::size_t>(f)].resize(static_cast<std::size_t>(reg.branches.count), 0);
        for (int k = 0; k < reg.branches.count; ++k) {
            g_marks[static_cast<std::size_t>(f)][static_cast<std::size_t>(k)] += probe.Count(k);
        }
        g_marksOutOfRange = g_marksOutOfRange || probe.OutOfRange() != 0;
    }
    const std::vector<u8> after = Save();
    Load(before);
    const u32 model = Model(f, x);
    const std::vector<u8> modelled = Save();
    const bool sameMemory = after == modelled;
    if (!sameMemory) {
        std::size_t at = 0;
        for (const Range &r : kWatched) {
            for (u32 i = 0; i < r.size; ++i, ++at) {
                if (after[at] != modelled[at]) {
                    std::printf("     first difference at 0x%08x: ours 0x%02x, the model's 0x%02x\n",
                                static_cast<unsigned>(r.low + i), after[at], modelled[at]);
                    goto found;
                }
            }
        }
    found:;
    }
    Load(after);
    const long outside = OutsideDeclared(before, after, reg, x);
    const u32 mask = reg.compare.mask;
    const bool ok = ((got ^ model) & mask) == 0 && sameMemory && outside == 0 && (!want || ((got ^ *want) & mask) == 0);
    if (!ok || what) {
        char line[400];
        std::snprintf(line, sizeof line,
                      "%s: %s(this 0x%x, %d, %d, %d, %d) = 0x%08x (model 0x%08x%s); memory %s; %ld byte(s) outside "
                      "the caller's buffers",
                      what ? what : "random", kNames[f], static_cast<unsigned>(x.self), x.a[0], x.a[1], x.a[2], x.a[3],
                      static_cast<unsigned>(got), static_cast<unsigned>(model),
                      want && ((got ^ *want) & mask) ? ", not the expected literal" : "",
                      sameMemory ? "as the model's" : "not the model's", outside);
        Check(ok, line);
    }
    return ok;
}
void Case(int f, const Args &x, u32 eax, const char *what)
{
    Compare(f, x, what, &eax);
}
void Mem32(u32 address, u32 want, const char *what)
{
    char line[200];
    std::snprintf(line, sizeof line, "%s: [0x%x] = 0x%08x, expected 0x%08x", what, static_cast<unsigned>(address),
                  static_cast<unsigned>(Rd<u32>(address)), static_cast<unsigned>(want));
    Check(Rd<u32>(address) == want, line);
}
void Mem8(u32 address, u32 want, const char *what)
{
    char line[200];
    std::snprintf(line, sizeof line, "%s: [0x%x] = 0x%02x, expected 0x%02x", what, static_cast<unsigned>(address),
                  static_cast<unsigned>(Rd<u8>(address)), static_cast<unsigned>(want));
    Check(Rd<u8>(address) == want, line);
}
void Bytes(u32 address, std::initializer_list<u8> want, const char *what)
{
    u32 k = 0;
    bool ok = true;
    for (u8 v : want) {
        ok = ok && Rd<u8>(address + k) == v;
        ++k;
    }
    Check(ok, what);
}

// --- states

void Clear()
{
    for (const Range &r : kWatched) {
        std::memset(Mem(r.low), 0, r.size);
    }
}
void FillAny(u32 address, u32 size) // random bytes, rarely 0 (so that a cleared byte shows)
{
    u8 *p = Mem(address);
    for (u32 i = 0; i < size; ++i) {
        p[i] = static_cast<u8>(OneIn(8) ? 0 : Rnd(1, 255));
    }
}
void Guard(u32 low, u32 size, u8 v) // the buffer and 0x10 bytes each side
{
    std::memset(Mem(low - 0x10), v, size + 0x20);
}

Args TradeArgs(s32 pa, s32 pb, s32 mode)
{
    Args x;
    x.a[0] = pa;
    x.a[1] = pb;
    x.a[2] = mode;
    x.p[0] = kBufA;
    x.psize[0] = 1;
    x.p[1] = kBufB;
    x.psize[1] = 1;
    x.p[2] = kBufC;
    x.psize[2] = 4;
    return x;
}

// --- hand-written cases

void TradeCases()
{
    const u32 flagA = kBufA, level = kBufC, kept = 0xaa; // kept: what the buffer held before, where nothing is written
    const u32 keptDword = 0xaaaaaaaau;
    const struct {
        s32 pa, pb, mode;
        u32 eax;
        u32 fa, fb, lv; // the two bytes and the dword afterwards
    } cases[] = {
        {100, 100, 0, level, 0, 0, 0},
        {-5, 7, 0, level, 0, 0, 0},
        {10, 0, 1, 10, 1, 1, 2},
        {49, 0, 1, 49, 1, 1, 2},
        {-3, 0, 1, 0xfffffffdu, 1, 1, 2},
        {50, 0, 1, flagA, 0, 1, 1},
        {99, 0, 1, flagA, 0, 1, 1},
        {100, 0, 1, level, 0, 1, 0},
        {150, 0, 1, level, 0, 1, 0},
        {101, 101, 2, level, 0, 0, 0},
        {101, 100, 2, level, kept, kept, keptDword},
        {101, 5, 2, level, kept, kept, keptDword},
        {200, 50, 2, level, kept, kept, keptDword},
        {100, 100, 2, level, kept, kept, keptDword},
        {30, 150, 2, level, 0, 1, 1},
        {49, 101, 3, level, 0, 1, 1},
        {30, 100, 2, level, kept, kept, keptDword},
        {30, 60, 2, level, 1, 0, 2},
        {70, 60, 2, level, 1, 0, 2},
        {70, 150, 2, level, 0, 1, 1},
        {70, 100, 2, level, kept, kept, keptDword},
        {-5, -5, 3, level, 1, 0, 2},
        {20, 20, -1, level, 1, 0, 2},
        {0x7fffffff, static_cast<s32>(0x80000000u), 2, level, kept, kept, keptDword},
        {static_cast<s32>(0x80000000u), 0x7fffffff, 2, level, 0, 1, 1},
    };
    for (const auto &c : cases) {
        Clear();
        Guard(kBufA, 0x20, 0xaa);
        char what[120];
        std::snprintf(what, sizeof what, "trade flags: percentages %d and %d, mode %d", c.pa, c.pb, c.mode);
        Case(kTrade, TradeArgs(c.pa, c.pb, c.mode), c.eax, what);
        Mem8(kBufA, c.fa, "trade flags: the first byte");
        Mem8(kBufB, c.fb, "trade flags: the second byte");
        Mem32(kBufC, c.lv, "trade flags: the level");
        Mem8(kBufA + 1, 0xaa, "trade flags: the byte after the first left");
        Mem8(kBufC + 4, 0xaa, "trade flags: the byte after the level left");
    }
}

void CopyCases()
{
    const struct {
        u32 hero, group;
        s32 index;
        u32 from; // the record's address
    } cases[] = {{2, 3, 2, 0x63b568}, {0, 0, 0, 0x63b3d0}, {7, 200, 4, 0x6411f0}, {1, 1, 0, 0x63b448}};
    for (const auto &c : cases) {
        Clear();
        Guard(kBufA, 24, 0xcc);
        const u32 self = kLitHeroes + c.hero * kLitHeroSize;
        Wr<u32>(self + 8, c.group);
        for (u32 i = 0; i < 6; ++i) {
            Wr<u32>(c.from + 4 * i, 0x11111111u * (i + 1));
            Wr<u32>(c.from - 24 + 4 * i, 0xeeeeeeeeu); // the records on each side are not copied
            Wr<u32>(c.from + 24 + 4 * i, 0xdddddddu);
        }
        Args x;
        x.self = self;
        x.a[0] = c.index;
        x.p[0] = kBufA;
        x.psize[0] = 24;
        Case(kCopy, x, kBufA, "slot record copy: the record and eax");
        Bytes(kBufA, {0x11, 0x11, 0x11, 0x11, 0x22, 0x22, 0x22, 0x22, 0x33, 0x33, 0x33, 0x33, 0x44, 0x44, 0x44, 0x44,
                      0x55, 0x55, 0x55, 0x55, 0x66, 0x66, 0x66, 0x66},
              "slot record copy: six dwords, in order");
        Mem8(kBufA + 24, 0xcc, "slot record copy: the byte after left");
        Mem8(kBufA - 1, 0xcc, "slot record copy: the byte before left");
    }
}

void TileCases()
{
    struct Case1 {
        u32 building;
        s32 type;
        u32 cell, origin, tileAt, cellAt, cellValue;
        s32 index;
        u32 byteWant, x, y;
    };
    const auto place = [](const Case1 &c, const char *what) {
        Clear();
        Guard(kBufA, 0x30, 0xaa);
        Wr<u16>(BA(c.building, 0x12), static_cast<u16>(c.type));
        Wr<u32>(BA(c.building, 0xc), c.cell);
        Wr<u32>(kLitOrigin, c.origin);
        const u32 words[9] = {5, 6, 2, 1, 0xdeadbeefu, 0x11223344u, 0x55667788u, 0x99aabbccu, 0x01020304u};
        for (u32 i = 0; i < 9; ++i) {
            Wr<u32>(c.tileAt + 4 * i, words[i]);
        }
        Wr<u32>(c.cellAt, c.cellValue);
        Args x;
        x.a[0] = static_cast<s32>(c.building);
        x.a[1] = c.index;
        x.a[2] = 0x1234;
        x.a[3] = -7;
        x.p[0] = kBufA;
        x.psize[0] = 8;
        x.p[1] = kBufB;
        x.psize[1] = 4;
        x.p[2] = kBufC;
        x.psize[2] = 1;
        Case(kTile, x, kBufA, what);
        Mem32(kBufA, c.x, "slot tile: the remainder (x)");
        Mem32(kBufA + 4, c.y, "slot tile: the quotient (y)");
        Mem32(kBufB, 0xdeadbeefu, "slot tile: the fifth dword of the record");
        Mem8(kBufC, c.byteWant, "slot tile: the byte");
        Mem8(kBufA + 8, 0xaa, "slot tile: the byte after the position left");
        Mem8(kBufB + 4, 0xaa, "slot tile: the byte after the dword left");
        Mem8(kBufC + 1, 0xaa, "slot tile: the byte after the byte left");
    };
    // building 7 (0x92ee50), kind 3: its tile record at 0x6428f4; the cell number is the record's dword `index` plus 8 * 3
    place({7, 3, 1000, 100, 0x6428f4, 0x6423fc, 2000, 0, 0x44, 164, 12}, "slot tile: index 0, cell 2,900 on the map");
    place({7, 3, 1000, 100, 0x6428f4, 0x6423f0, 3000, 2, 0xcc, 24, 17}, "slot tile: index 2, cell 3,900");
    place({7, 3, 1000, 100, 0x6428f4, 0x6423ec, 5000, 3, 0x04, 200, 25}, "slot tile: index 3, cell 5,900");
    // kind -1 (the word 0xffff, taken as signed): the tile record before the first one's, the cells before the first's.
    {
        Clear();
        Guard(kBufA, 0x30, 0xaa);
        Wr<u16>(BA(0, 0x12), 0xffff);
        Wr<u32>(BA(0, 0xc), 0xfffffe0cu); // -500
        const u32 words[9] = {3, 0, 0, 0, 0xdeadbeefu, 0x0000007eu, 0, 0, 0};
        for (u32 i = 0; i < 9; ++i) {
            Wr<u32>(0x642864 + 4 * i, words[i]);
        }
        Wr<u32>(0x642374, 10); // 0x642388 + 4 * (3 - 8)
        Args x;
        x.a[2] = 9;
        x.a[3] = 9;
        x.p[0] = kBufA;
        x.psize[0] = 8;
        x.p[1] = kBufB;
        x.psize[1] = 4;
        x.p[2] = kBufC;
        x.psize[2] = 1;
        Case(kTile, x, kBufA, "slot tile: kind -1, position -490: the signed remainder and quotient");
        Mem32(kBufA, 0xffffffdeu, "slot tile: -34");
        Mem32(kBufA + 4, 0xfffffffeu, "slot tile: -2");
        Mem8(kBufC, 0x7e, "slot tile: the byte of the record before the first");
    }
    // the last building, kind 0, the last cell of the map
    {
        Clear();
        Guard(kBufA, 0x30, 0xaa);
        Wr<u32>(BA(3999, 0xc), 51983);
        Args x;
        x.a[0] = 3999;
        x.p[0] = kBufA;
        x.psize[0] = 8;
        x.p[1] = kBufB;
        x.psize[1] = 4;
        x.p[2] = kBufC;
        x.psize[2] = 1;
        Case(kTile, x, kBufA, "slot tile: building 3,999, kind 0, cell 51,983");
        Mem32(kBufA, 227, "slot tile: x 227");
        Mem32(kBufA + 4, 227, "slot tile: y 227");
        Mem32(kBufB, 0, "slot tile: the dword 0");
        Mem8(kBufC, 0, "slot tile: the byte 0");
    }
}

void GotoCases()
{
    const auto make = [](s32 building, s32 kind, s32 x, s32 y) {
        Guard(kBufA, 0x18, 0xaa);
        Args a;
        a.a[0] = building;
        a.a[1] = kind;
        a.a[2] = x;
        a.a[3] = y;
        a.p[0] = kBufA;
        a.psize[0] = 0x18;
        return a;
    };
    Clear();
    Wr<u32>(kLitGlobal, 0xcafef00du);
    Case(kGoto, make(77, 1, -5, 0x12345678), kBufA, "goto target: kind 1");
    Bytes(kBufA, {0x84, 0x83, 0x5d, 0x00, 0x4d, 0, 0, 0, 0xfb, 0xff, 0xff, 0xff, 0x78, 0x56, 0x34, 0x12, 0x0d, 0xf0, 0xfe,
                  0xca, 0xaa, 0x01, 0xaa, 0xaa},
          "goto target: kind 1: the vtable, the building, x, y, the global, the kind; +0x14, +0x16, +0x17 left");
    Case(kGoto, make(5, 0x101, 1, 2), kBufA, "goto target: kind 0x101 (the low byte is 1)");
    Bytes(kBufA, {0x84, 0x83, 0x5d, 0x00, 5, 0, 0, 0, 1, 0, 0, 0, 2, 0, 0, 0, 0x0d, 0xf0, 0xfe, 0xca, 0xaa, 0x01, 0xaa, 0xaa},
          "goto target: kind 0x101: the same as kind 1, the byte 1");
    Wr<u32>(kLitGlobal, 0x11111111u);
    Wr<u16>(BA(3, 6), 0xfff0);
    Wr<u16>(BA(3, 8), 0x7fff);
    Wr<u8>(BA(3, 0xac), 0xc5);
    Case(kGoto, make(3, 0, 9, 9), kBufA, "goto target: kind 0, building 3");
    Bytes(kBufA, {0x84, 0x83, 0x5d, 0x00, 3, 0, 0, 0, 0xf0, 0xff, 0xff, 0xff, 0xff, 0x7f, 0, 0, 0xc5, 0, 0, 0, 0xaa, 0x00,
                  0xaa, 0xaa},
          "goto target: kind 0: x -16 and y 32,767 from the building's words, the byte, kind 0");
    Wr<u16>(BA(3, 6), 0x8000);
    Case(kGoto, make(3, 0xff, 9, 9), kBufA, "goto target: kind 0xff, the word 0x8000");
    Bytes(kBufA + 8, {0x00, 0x80, 0xff, 0xff, 0xff, 0x7f, 0, 0, 0xc5, 0, 0, 0, 0xaa, 0xff, 0xaa, 0xaa},
          "goto target: kind 0xff: x -32,768 (sign extended), the kind byte 0xff");
    Case(kGoto, make(0, 2, 9, 9), kBufA, "goto target: kind 2, building 0 (zeros)");
    Bytes(kBufA + 8, {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0xaa, 2, 0xaa, 0xaa}, "goto target: kind 2: zeros, the byte 2");
    Case(kGoto, make(3999, 0, 9, 9), kBufA, "goto target: the last building");
}

// --- random states

Args RandomTrade()
{
    FillAny(kBufA - 0x20, 0x80);
    return TradeArgs(Pick({0, 1, 49, 50, 51, 99, 100, 101, 150, 200, -1, -50, 0x7fffffff, static_cast<int>(0x80000000u),
                           Rnd(0, 150), Rnd(0, 150), static_cast<int>(g_rng())}),
                     Pick({0, 1, 49, 50, 51, 99, 100, 101, 150, 200, -1, -50, 0x7fffffff, static_cast<int>(0x80000000u),
                           Rnd(0, 150), Rnd(0, 150), static_cast<int>(g_rng())}),
                     Pick({0, 0, 1, 1, 1, 2, 2, 2, 2, 2, 2, 3, -1, 0x100, static_cast<int>(g_rng())}));
}
Args RandomCopy()
{
    Args x;
    x.self = kLitHeroes + static_cast<u32>(Rnd(0, 7)) * kLitHeroSize;
    const int group = Pick({0, 1, 2, 7, 100, 150, 200, Rnd(0, 200), Rnd(0, 40)});
    const int index = Pick({0, 1, 2, 3, 4, 0, 4, Rnd(0, 4), 5, 9, -1});
    Wr<u32>(x.self + 8, static_cast<u32>(group));
    FillAny(kLitSlotRecords + (5u * static_cast<u32>(group) + static_cast<u32>(index)) * 24, 24);
    FillAny(kBufA - 0x20, 0x80);
    x.a[0] = index;
    x.p[0] = kBufA;
    x.psize[0] = 24;
    return x;
}
Args RandomTile()
{
    Args x;
    const int building = Pick({0, 1, 3999, Rnd(0, 60), Rnd(0, 60), 3999});
    const int type = Pick({0, 1, 2, 38, 39, Rnd(0, 39), Rnd(0, 39), Rnd(0, 39), -1, -2, -3});
    const int index = Pick({0, 0, 0, 0, 1, 2, 3});
    const u32 rec = BA(static_cast<u32>(building), 0);
    const auto cell = [] { return static_cast<u32>(Pick({0, Rnd(0, 51983), Rnd(0, 51983), -Rnd(1, 500), static_cast<int>(g_rng())})); };
    Wr<u16>(rec + 0x12, static_cast<u16>(type));
    Wr<u32>(rec + 0xc, cell());
    const u32 tile = kLitTiles + static_cast<u32>(type) * 36;
    FillAny(tile, 36);
    for (u32 i = 0; i < 4; ++i) {
        Wr<u32>(tile + 4 * i, static_cast<u32>(Rnd(0, 7)));
    }
    const u32 k = Rd<u32>(tile + 4 * static_cast<u32>(index));
    Wr<u32>(kLitCells + 4 * (k + static_cast<u32>(type) * 8), cell());
    Wr<u32>(kLitOrigin, cell());
    FillAny(kBufA - 0x20, 0x80);
    x.a[0] = building;
    x.a[1] = index;
    x.a[2] = static_cast<int>(g_rng());
    x.a[3] = static_cast<int>(g_rng());
    x.p[0] = kBufA;
    x.psize[0] = 8;
    x.p[1] = kBufB;
    x.psize[1] = 4;
    x.p[2] = kBufC;
    x.psize[2] = 1;
    return x;
}
Args RandomGoto()
{
    Args x;
    const int kind = Pick({1, 1, 1, 0, 0, 2, 0xff, 0x101, 0x1ff, -1, -255, 0x7f, Rnd(0, 255), static_cast<int>(g_rng())});
    const int building = Pick({0, 1, 3999, Rnd(0, 60), Rnd(0, 60)});
    const u32 rec = BA(static_cast<u32>(building), 0);
    Wr<u16>(rec + 6, static_cast<u16>(Pick({0, 1, 0x7fff, 0x8000, 0xffff, Rnd(0, 0xffff)})));
    Wr<u16>(rec + 8, static_cast<u16>(Pick({0, 1, 0x7fff, 0x8000, 0xffff, Rnd(0, 0xffff)})));
    Wr<u8>(rec + 0xac, static_cast<u8>(Pick({0, 1, 0x7f, 0x80, 0xff, Rnd(0, 255)})));
    Wr<u32>(kLitGlobal, static_cast<u32>(g_rng()));
    FillAny(kBufA - 0x20, 0x60);
    x.a[0] = static_cast<u8>(kind) == 1 ? Pick({0, 1, -1, static_cast<int>(g_rng()), building}) : building;
    x.a[1] = kind;
    x.a[2] = Pick({0, 1, -1, static_cast<int>(g_rng()), Rnd(0, 300)});
    x.a[3] = Pick({0, 1, -1, static_cast<int>(g_rng()), Rnd(0, 300)});
    x.p[0] = kBufA;
    x.psize[0] = 0x18;
    return x;
}
Args RandomArgs(int f)
{
    switch (f) {
    case kTrade: return RandomTrade();
    case kCopy: return RandomCopy();
    case kTile: return RandomTile();
    default: return RandomGoto();
    }
}

} // namespace

int main()
{
    Begin(static_cast<std::size_t>(kFnCount));

    // The registrations, as the disassembly gives them.
    struct R {
        DWORD address;
        u8 bytes[8];
        ri::Conv conv;
        int args;
        int marks;
    };
    const auto cd = ri::Conv::kCdecl;
    const auto th = ri::Conv::kThiscall;
    const R regs[kFnCount] = {
        {0x48ca00, {0x8b, 0x44, 0x24, 0x0c, 0x57, 0x83, 0xe8, 0x00}, cd, 6, 22},
        {0x4faa40, {0x8b, 0x41, 0x08, 0x8b, 0x4c, 0x24, 0x08, 0x56}, th, 2, 0},
        {0x56f940, {0x8b, 0x4c, 0x24, 0x0c, 0x83, 0xec, 0x24, 0x8b}, th, 7, 0},
        {0x40bc20, {0x8b, 0x54, 0x24, 0x04, 0x8b, 0xc1, 0x8a, 0x4c}, th, 4, 2},
    };
    for (int f = 0; f < kFnCount; ++f) {
        const ri::Replaced &r = *kRegs[f];
        const R &x = regs[f];
        const bool ok = std::strcmp(r.name, kNames[f]) == 0 && r.address == x.address &&
                        std::memcmp(r.expect, x.bytes, 8) == 0 && r.convention.conv == x.conv &&
                        r.convention.args == x.args && r.impl.kind == ri::Kind::kStateful && r.impl.writeCount == 0 &&
                        r.impl.writes == nullptr && r.compare.mask == 0xffffffffu && r.branches.count == x.marks &&
                        r.calls.count == 0;
        char line[240];
        std::snprintf(line, sizeof line,
                      "registration: %s 0x%lx, %s %d, stateful with no declared memory, whole eax, %d marks, no callees; "
                      "its first bytes",
                      kNames[f], static_cast<unsigned long>(x.address), x.conv == cd ? "__cdecl" : "__thiscall", x.args,
                      x.marks);
        Check(ok, line);
        g_all.push_back({&r, nullptr, nullptr, kNames[f], x.address, x.conv, x.args, ri::Kind::kStateful, 0xffffffffu, x.marks});
    }

    TradeCases();
    CopyCases();
    TileCases();
    GotoCases();

    long compared = 0, wrong = 0;
    for (int round = 0; round < 1500; ++round) {
        for (int f = 0; f < kFnCount; ++f) {
            ++compared;
            wrong += !Compare(f, RandomArgs(f), nullptr);
        }
    }
    char line[200];
    std::snprintf(line, sizeof line,
                  "random states: %ld calls against the model (result, memory, only the caller's buffers written), %ld wrong",
                  compared, wrong);
    Check(wrong == 0, line);
    return End(g_all);
}
