// Offline test of games/zeus/reimpl/record_inits (the queued record's and the event's initializers),
// bounded_writes (the foreign city's relation, the node pool's allocation, the text's upper-casing) and the matched
// trail decay (matched/) of Zeus.exe 2.1.4.0 (SHA256 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57):
// our functions against what the disassembly says they do, on a copy of the game's address range
// (core::site::g_imageShift; none of them calls anything, no game, no DLL). The test places its data at addresses it
// writes as literals (not the implementation's constants).
// Hand-written cases with the whole eax and the memory as literals; random states against a model written a second
// way (by what each function means, not instruction by instruction); after every call, every byte that changed in the
// watched ranges must be one the registration declares or one of the record the caller handed in (a buffer of the
// test's, standing for a record on the caller's stack); every branch mark reached. The trail decay is in this test only
// when the matched folder is (not in the public repository): the same cases and model, without branch marks.
#include "games/zeus/reimpl/bounded_writes.h"
#include "games/zeus/reimpl/record_inits.h"
#if defined(ZEUS_MATCHED_TESTS)
#include "games/zeus/reimpl/matched/matched.h"
#endif

#include "games/zeus/reimpl/test_query_harness.h"

namespace {

using namespace query_test;
namespace zr = zeus::reimpl;

// --- the game's addresses as the disassembly has them, written here again on purpose

constexpr u32 kLitYear = 0x91ec04, kLitMonth = 0x91ec08;
constexpr u32 kLitQueued = 0x7796d4;
constexpr u32 kLitEvents = 0x9173f4;
constexpr u32 kLitArray1 = 0x6b4350, kLitArray2 = 0x6e19e0;
constexpr u32 kLitCities = 0x8fbac0, kLitCitySize = 0x23c;
constexpr u32 kLitPoolA = 0xda2ff8, kLitPoolB = 0xdacc50;
constexpr u32 kLitText = 0xf2a3f0;
constexpr u32 kLitMarks = 0xb1e8f8, kLitMarkCount = 51984, kLitTick = 0xda2fe4, kLitHeight = 0xda2f7c;
constexpr u32 kLitRowStart = 0xda2bd0, kLitRowEnd = 0xda2840, kLitRowOffset = 0xda24b0;
// The record the test hands in as a caller's own (outside every table).
constexpr u32 kBuf = 0x1080100;

u32 CA(u32 c, u32 field)
{
    return kLitCities + c * kLitCitySize + field;
}
u32 PoolSlot(u32 pool, u32 index) // the node's slot: its flag is at +0x20
{
    return pool + index * 20;
}

enum Fn {
    kQueued,
    kEvent,
    kCity,
    kPool,
    kUpper,
    kTrail,
    kFnAll,
};
#if defined(ZEUS_MATCHED_TESTS)
constexpr int kFnCount = kFnAll;
#else
constexpr int kFnCount = kTrail; // the matched one comes last
#endif

const ri::Replaced *const kRegs[kFnAll] = {
    &zr::kQueuedRecordInit, &zr::kEventClearFields, &zr::kCityRelation, &zr::kNodePoolAlloc, &zr::kTextUpper,
#if defined(ZEUS_MATCHED_TESTS)
    &zr::kFigTrailDecay,
#else
    nullptr,
#endif
};
const char *const kNames[kFnAll] = {"queued_rec_init", "event_clear_fields", "city_relation",
                                    "node_pool_alloc", "text_upper",         "fig_trail_decay"};

// The arguments of one call: this (a game address), up to four arguments, and the record the caller handed in (its
// bytes may be written without being declared).
struct Args {
    u32 self = 0;
    s32 a[4] = {};
    u32 bufLow = 0, bufSize = 0;
};

int Ours(int f, const Args &x)
{
    switch (f) {
    case kQueued: return zr::QueuedRecordInit(Self(x.self));
    case kEvent: return zr::EventClearFields(Self(x.self));
    case kCity: return zr::CityRelation(Self(x.self));
    case kPool: return zr::NodePoolAlloc(Self(x.self), x.a[0], x.a[1], x.a[2], x.a[3]);
    case kUpper: return zr::TextUpper(x.a[0]);
#if defined(ZEUS_MATCHED_TESTS)
    case kTrail: zr::matched::fig_trail_decay(); return 0;
#endif
    default: return 0;
    }
}

// --- the model, written a second way

u32 ModelQueued(const Args &x)
{
    const u32 year = Rd<u32>(kLitYear);
    const u8 month = Rd<u8>(kLitMonth);
    Wr<u32>(x.self, year);
    const struct {
        u32 at;
        u8 v;
    } rest[] = {{4, month}, {5, 0xff}, {6, 0x91}, {7, 0xff}, {8, 0xff}, {9, 0xff},
                {0xa, 0xff}, {0xb, 0xff}, {0xc, 0xff}, {0xd, 1}};
    for (const auto &r : rest) {
        Wr<u8>(x.self + r.at, r.v);
    }
    return year | 0xffu;
}
u32 ModelEvent(const Args &x)
{
    for (u32 o = 0x3a; o < 0x4c; o += 2) {
        if (o != 0x48) {
            Wr<u16>(x.self + o, 0);
        }
    }
    return 0;
}
u32 ModelCity(const Args &x)
{
    const u8 kind = Rd<u8>(x.self + 2);
    const u32 state = Rd<u32>(x.self + 0xd4);
    switch (kind) {
    case 0: return 5;
    case 1: return state == 1 ? 2 : 4;
    case 2:
        if (state == 0) {
            return 0;
        }
        if (state == 1) {
            return 2;
        }
        if (state == 2) {
            return 1;
        }
        Wr<u32>(x.self + 0xd4, 1);
        return 2;
    case 3: return 3;
    case 4: return 6;
    default: return 7;
    }
}
u32 ModelPool(const Args &x)
{
    const u32 count = Rd<u32>(x.self + 0x9c50);
    if (count >= 2000) {
        return 0;
    }
    for (u32 k = 1; k < 2000; ++k) { // the slots after the count's, round to the one before it
        const u32 idx = (count + k) % 2000;
        if (Rd<u8>(PoolSlot(x.self, idx) + 0x20) == 0) {
            continue;
        }
        const u32 node = PoolSlot(x.self, idx) + 0x10; // the address the call returns
        Wr<u8>(node + 0x10, 0);
        Wr<u32>(node + 8, static_cast<u32>(x.a[3]));
        Wr<u32>(node + 0xc, static_cast<u32>(x.a[2]));
        Wr<u32>(node, static_cast<u32>(x.a[0]));
        Wr<u32>(node + 4, static_cast<u32>(x.a[1]));
        Wr<u32>(x.self + 0x9c50, count + 1);
        return node;
    }
    return 0;
}
u32 ModelUpper()
{
    for (u32 p = kLitText; Rd<u8>(p) != 0; ++p) {
        const u8 c = Rd<u8>(p);
        Wr<u8>(p, c >= 'a' && c <= 'z' ? static_cast<u8>(c - 32) : c);
    }
    return 0;
}
u32 ModelTrail()
{
    const s32 tick = Rd<s32>(kLitTick) + 1;
    Wr<s32>(kLitTick, tick);
    if (tick < 8) {
        return 0;
    }
    Wr<s32>(kLitTick, 0);
    const s32 height = Rd<s32>(kLitHeight);
    for (s32 r = 0; r < height; ++r) {
        const s32 start = Rd<s32>(kLitRowStart + 4 * static_cast<u32>(r));
        const s32 end = Rd<s32>(kLitRowEnd + 4 * static_cast<u32>(r));
        const s32 offset = Rd<s32>(kLitRowOffset + 4 * static_cast<u32>(r));
        for (s32 k = 0; k < end - start; ++k) {
            const u32 at = kLitMarks + 4 * static_cast<u32>(offset + k);
            const u32 v = Rd<u32>(at);
            const u32 nonzero = (v | (v >> 1)) & 0x555555u; // bit 2j: the j-th two-bit group (of 12) is above 0
            if (v != 0) {
                Wr<u32>(at, v - nonzero);
            }
        }
    }
    return 0;
}
u32 Model(int f, const Args &x)
{
    switch (f) {
    case kQueued: return ModelQueued(x);
    case kEvent: return ModelEvent(x);
    case kCity: return ModelCity(x);
    case kPool: return ModelPool(x);
    case kUpper: return ModelUpper();
    default: return ModelTrail();
    }
}

// --- the watched ranges: what a call may change is looked for in these

struct Range {
    u32 low, size;
};
const Range kWatched[] = {{0x6aa000, 0x4a000}, {0x779000, 0x9000}, {0x8fb000, 0x27000}, {0xb1e000, 0x34000},
                          {0xda2000, 0x15000}, {0xf2a000, 0x1000},  {0x1080000, 0x1000}};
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
// How many bytes changed that are neither declared by the registration nor in the record the caller handed in.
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
            bool in = a >= x.bufLow && a < x.bufLow + x.bufSize;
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
                      "the declared",
                      what ? what : "random", kNames[f], static_cast<unsigned>(x.self), x.a[0], x.a[1], x.a[2], x.a[3],
                      static_cast<unsigned>(got), static_cast<unsigned>(model),
                      want && ((got ^ *want) & mask) ? ", not the expected literal" : "",
                      sameMemory ? "as the model's" : "not the model's", outside);
        Check(ok, line);
    }
    return ok;
}
bool Present(int f)
{
    return f < kFnCount;
}
void Case(int f, const Args &x, u32 eax, const char *what)
{
    if (Present(f)) {
        Compare(f, x, what, &eax);
    }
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
Args Arg(u32 self, s32 a = 0, s32 b = 0, s32 c = 0, s32 d = 0)
{
    Args x;
    x.self = self;
    x.a[0] = a;
    x.a[1] = b;
    x.a[2] = c;
    x.a[3] = d;
    return x;
}
Args InBuffer(u32 size) // the record is the caller's own
{
    Args x = Arg(kBuf);
    x.bufLow = kBuf;
    x.bufSize = size;
    return x;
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

// --- hand-written cases

void QueuedCases()
{
    Clear();
    Wr<u32>(kLitYear, 0x7d0);
    Wr<u8>(kLitMonth, 5);
    std::memset(Mem(kBuf - 0x10), 0xaa, 0x40);
    Case(kQueued, InBuffer(16), 0x7ff, "queued record: year 2000, month 5, in the caller's own record");
    Bytes(kBuf, {0xd0, 0x07, 0x00, 0x00, 0x05, 0xff, 0x91, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0x01, 0xaa, 0xaa, 0xaa},
          "queued record: the bytes written, +0xe and +0xf and the byte after left alone");
    Wr<u32>(kLitYear, 0xfffffe00u);
    Wr<u8>(kLitMonth, 11);
    Case(kQueued, InBuffer(16), 0xfffffeffu, "queued record: year -512, month 11: eax is the year with al 0xff");
    Bytes(kBuf, {0x00, 0xfe, 0xff, 0xff, 0x0b, 0xff, 0x91}, "queued record: the year's four bytes, the month");
    // A record of the queued records (declared).
    std::memset(Mem(kLitQueued + 5 * 16), 0x5a, 16);
    Wr<u32>(kLitYear, 3);
    Wr<u8>(kLitMonth, 0);
    Case(kQueued, Arg(kLitQueued + 5 * 16), 0xff, "queued record: record 5 of the queued records");
    Bytes(kLitQueued + 5 * 16, {3, 0, 0, 0, 0, 0xff, 0x91, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 1, 0x5a, 0x5a},
          "queued record: record 5's bytes");
}

void EventCases()
{
    Clear();
    std::memset(Mem(kBuf - 0x10), 0xcc, 0x7c + 0x20);
    Case(kEvent, InBuffer(0x7c), 0, "event clear: a record of the caller's own");
    Bytes(kBuf + 0x39, {0xcc, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0xcc, 0xcc, 0, 0, 0xcc},
          "event clear: +0x3a .. +0x47 and +0x4a, +0x4b cleared, +0x39, +0x48, +0x49 and +0x4c left");
    std::memset(Mem(0x91b7c4), 0x77, 0x7c);
    Case(kEvent, Arg(0x91b7c4), 0, "event clear: the event at 0x91b7c4 (number 140 of the table)");
    Bytes(0x91b7c4 + 0x3a, {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0x77, 0x77, 0, 0},
          "event clear: the table's event 140: the same bytes cleared");
    std::memset(Mem(kLitEvents), 0x77, 0x7c);
    Case(kEvent, Arg(kLitEvents), 0, "event clear: the table's first event");
    Mem8(kLitEvents + 0x3a, 0, "event clear: event 0's +0x3a");
    Mem8(kLitEvents + 0x48, 0x77, "event clear: event 0's +0x48 left");
    std::memset(Mem(kLitArray1 + 1499 * 0x7c), 0x66, 0x7c);
    Case(kEvent, Arg(kLitArray1 + 1499 * 0x7c), 0, "event clear: the last event of the array of 1,500");
    Mem8(kLitArray1 + 1499 * 0x7c + 0x4b, 0, "event clear: its +0x4b");
    std::memset(Mem(kLitArray2 + 599 * 0x7c), 0x66, 0x7c);
    Case(kEvent, Arg(kLitArray2 + 599 * 0x7c), 0, "event clear: the last event of the array of 600");
    Mem8(kLitArray2 + 599 * 0x7c + 0x4c, 0x66, "event clear: its +0x4c left");
}

void CityCases()
{
    const u32 c = 3;
    Clear();
    const struct {
        u8 kind;
        u32 state;
        u32 eax;
        u32 after; // the dword at +0xd4 afterwards
    } cases[] = {{0, 7, 5, 7},          {1, 1, 2, 1}, {1, 0, 4, 0}, {1, 7, 4, 7}, {2, 0, 0, 0},
                 {2, 1, 2, 1},          {2, 2, 1, 2}, {2, 9, 2, 1}, {2, 0xffffffffu, 2, 1}, {3, 4, 3, 4},
                 {4, 0, 6, 0},          {5, 2, 7, 2}, {6, 3, 7, 3}, {7, 1, 7, 1}, {0xff, 2, 7, 2}};
    for (const auto &k : cases) {
        Wr<u8>(CA(c, 2), k.kind);
        Wr<u32>(CA(c, 0xd4), k.state);
        char what[100];
        std::snprintf(what, sizeof what, "city relation: kind %u, state 0x%x", k.kind, static_cast<unsigned>(k.state));
        Case(kCity, Arg(CA(c, 0)), k.eax, what);
        Mem32(CA(c, 0xd4), k.after, "city relation: the state afterwards");
    }
    Wr<u8>(CA(21, 2), 2);
    Wr<u32>(CA(21, 0xd4), 5);
    Case(kCity, Arg(CA(21, 0)), 2, "city relation: the last city, kind 2, state 5");
    Mem32(CA(21, 0xd4), 1, "city relation: the last city's state set to 1");
}

void PoolCases()
{
    Clear();
    const s32 a = 0x11111111, b = 0x22222222, c = 0x33333333, d = 0x44444444;
    Wr<u8>(0xda302c, 9); // pool A, slot 1's flag
    Case(kPool, Arg(kLitPoolA, a, b, c, d), 0xda301c, "pool: count 0, slot 1 has its flag: the node taken is slot 1");
    Mem32(0xda301c, 0x11111111, "pool: first argument");
    Mem32(0xda3020, 0x22222222, "pool: second argument");
    Mem32(0xda3024, 0x44444444, "pool: fourth argument");
    Mem32(0xda3028, 0x33333333, "pool: third argument");
    Mem8(0xda302c, 0, "pool: the flag cleared");
    Mem32(0xdacc48, 1, "pool A: count 1");

    Clear();
    Wr<u32>(0xdacc48, 2000);
    Wr<u8>(0xda3070, 5);
    Case(kPool, Arg(kLitPoolA, a, b, c, d), 0, "pool: full (count 2,000): 0, nothing written");
    Mem32(0xdacc48, 2000, "pool: count stays 2,000");

    Clear();
    Wr<u32>(0xdacc48, 1999);
    Wr<u8>(0xda3018, 1); // slot 0's flag
    Case(kPool, Arg(kLitPoolA, a, b, c, d), 0xda3008, "pool: count 1,999, the search wraps to slot 0");
    Mem32(0xda3008, 0x11111111, "pool: wrapped: first argument");
    Mem32(0xda300c, 0x22222222, "pool: wrapped: second argument");
    Mem32(0xda3010, 0x44444444, "pool: wrapped: fourth argument");
    Mem32(0xda3014, 0x33333333, "pool: wrapped: third argument");
    Mem8(0xda3018, 0, "pool: wrapped: flag cleared");
    Mem32(0xdacc48, 2000, "pool: wrapped: count 2,000");

    Clear();
    Wr<u32>(0xdacc48, 7);
    Case(kPool, Arg(kLitPoolA, a, b, c, d), 0, "pool: no flag anywhere: a full round, 0");
    Mem32(0xdacc48, 7, "pool: count unchanged");

    Clear();
    Wr<u32>(0xda2ff8 + 0x9c50, 3);
    Wr<u8>(0xda3054, 1); // slot 3's flag: the count's own slot is not looked at
    Case(kPool, Arg(kLitPoolA, a, b, c, d), 0, "pool: only the count's own slot has its flag: 0");

    Clear();
    Wr<u32>(0xdacc48, 5);
    Wr<u8>(0xdacc44, 3); // slot 1999's flag
    Case(kPool, Arg(kLitPoolA, a, b, c, d), 0xdacc34, "pool: count 5, only slot 1,999: the last slot");
    Mem32(0xdacc34, 0x11111111, "pool: last slot: first argument");
    Mem32(0xdacc38, 0x22222222, "pool: last slot: second argument");
    Mem32(0xdacc3c, 0x44444444, "pool: last slot: fourth argument");
    Mem32(0xdacc40, 0x33333333, "pool: last slot: third argument");
    Mem8(0xdacc44, 0, "pool: last slot: flag cleared");
    Mem32(0xdacc48, 6, "pool: last slot: count 6");

    Clear();
    Wr<u32>(0xdb68a0, 10);
    Wr<u8>(0xdace00, 0x80); // pool B, slot 20's flag
    Case(kPool, Arg(kLitPoolB, a, b, c, d), 0xdacdf0, "pool B: count 10, slot 20");
    Mem32(0xdacdf0, 0x11111111, "pool B: first argument");
    Mem32(0xdacdfc, 0x33333333, "pool B: third argument");
    Mem32(0xdb68a0, 11, "pool B: count 11");

    Clear();
    Wr<u32>(0xdacc48, 5);
    Wr<u8>(0xda2ff8 + 4 * 20 + 0x20, 1);
    Wr<u8>(0xda2ff8 + 6 * 20 + 0x20, 1);
    Case(kPool, Arg(kLitPoolA, a, b, c, d), 0xda3080, "pool: count 5, slots 4 and 6: the search starts at 6");
    Mem8(0xda2ff8 + 4 * 20 + 0x20, 1, "pool: slot 4's flag stays");

    Clear();
    Wr<u32>(0xdacc48, 1500);
    Wr<u8>(0xda2ff8 + 100 * 20 + 0x20, 2);
    Case(kPool, Arg(kLitPoolA, -1, 0, 0, -2), 0xda37d8, "pool: count 1,500, slot 100 after the wrap");
    Mem32(0xda37d8, 0xffffffffu, "pool: first argument -1");
    Mem32(0xda37e0, 0xfffffffeu, "pool: fourth argument -2");
}

void UpperCases()
{
    const auto put = [](u8 c0, u8 c1, u8 c2, u8 c3) {
        Clear();
        Wr<u8>(kLitText, c0);
        Wr<u8>(kLitText + 1, c1);
        Wr<u8>(kLitText + 2, c2);
        Wr<u8>(kLitText + 3, c3);
        Wr<u8>(kLitText + 4, 0x55);
    };
    put('a', 'b', 'c', 0);
    Case(kUpper, Arg(0, static_cast<s32>(kLitText)), 0, "text upper: abc");
    Bytes(kLitText, {'A', 'B', 'C', 0, 0x55}, "text upper: ABC, the byte after the 0 left");
    put('Z', 'y', '_', 0);
    Case(kUpper, Arg(0, static_cast<s32>(kLitText)), 0, "text upper: Zy_");
    Bytes(kLitText, {'Z', 'Y', '_', 0}, "text upper: ZY_");
    put(0x60, 0x7b, 0x80, 0);
    Case(kUpper, Arg(0, static_cast<s32>(kLitText)), 0, "text upper: the bytes next to a and z, and 0x80");
    Bytes(kLitText, {0x60, 0x7b, 0x80, 0}, "text upper: those three unchanged");
    put(0x61, 0x7a, 0xe1, 0);
    Case(kUpper, Arg(0, static_cast<s32>(kLitText)), 0, "text upper: a, z and 0xe1");
    Bytes(kLitText, {0x41, 0x5a, 0xe1, 0}, "text upper: A, Z, 0xe1 unchanged");
    put(0, 'q', 'q', 0);
    Case(kUpper, Arg(0, static_cast<s32>(kLitText)), 0, "text upper: empty text, nothing written");
    Bytes(kLitText, {0, 'q', 'q', 0}, "text upper: the bytes after the first 0 left");
    put('m', 0, 'q', 0);
    Case(kUpper, Arg(0, static_cast<s32>(kLitText)), 0, "text upper: one character");
    Bytes(kLitText, {'M', 0, 'q', 0}, "text upper: M");
}

void TrailCases()
{
#if defined(ZEUS_MATCHED_TESTS)
    Clear();
    Wr<s32>(kLitHeight, 2);
    Wr<s32>(kLitTick, 7);
    Wr<s32>(kLitRowStart + 0, 3);
    Wr<s32>(kLitRowEnd + 0, 6);
    Wr<s32>(kLitRowOffset + 0, 10);
    Wr<s32>(kLitRowStart + 4, 9); // reversed: not walked
    Wr<s32>(kLitRowEnd + 4, 4);
    Wr<s32>(kLitRowOffset + 4, 20);
    Wr<s32>(kLitRowStart + 8, 0); // a row at the height: not walked
    Wr<s32>(kLitRowEnd + 8, 3);
    Wr<s32>(kLitRowOffset + 8, 30);
    Wr<u32>(kLitMarks + 4 * 10, 0x00ffffffu);
    Wr<u32>(kLitMarks + 4 * 11, 0xab555555u);
    Wr<u32>(kLitMarks + 4 * 12, 0x00e4e4e4u);
    Wr<u32>(kLitMarks + 4 * 13, 0x00ffffffu); // past the run
    Wr<u32>(kLitMarks + 4 * 20, 0x00ffffffu);
    Wr<u32>(kLitMarks + 4 * 30, 0x00ffffffu);
    Case(kTrail, Arg(0), 0, "trail decay: the 8th call");
    Mem32(kLitMarks + 4 * 10, 0x00aaaaaau, "trail decay: all groups 3 become 2");
    Mem32(kLitMarks + 4 * 11, 0xab000000u, "trail decay: groups 1 become 0, the high byte left");
    Mem32(kLitMarks + 4 * 12, 0x00909090u, "trail decay: 0xe4 (groups 0, 1, 2, 3) becomes 0x90");
    Mem32(kLitMarks + 4 * 13, 0x00ffffffu, "trail decay: a mark past the run left");
    Mem32(kLitMarks + 4 * 20, 0x00ffffffu, "trail decay: a reversed run not walked");
    Mem32(kLitMarks + 4 * 30, 0x00ffffffu, "trail decay: a row at the height not walked");
    Mem32(kLitTick, 0, "trail decay: the counter back to 0");
    Wr<s32>(kLitTick, 6);
    Case(kTrail, Arg(0), 0, "trail decay: the 7th call only counts");
    Mem32(kLitTick, 7, "trail decay: the counter 7");
    Mem32(kLitMarks + 4 * 10, 0x00aaaaaau, "trail decay: the marks left");
    Wr<s32>(kLitTick, -1);
    Case(kTrail, Arg(0), 0, "trail decay: the counter -1 becomes 0 (below 8)");
    Mem32(kLitTick, 0, "trail decay: the counter 0");
    Wr<s32>(kLitTick, 100);
    Case(kTrail, Arg(0), 0, "trail decay: the counter above 8 decays and resets");
    Mem32(kLitMarks + 4 * 10, 0x00555555u, "trail decay: 2 become 1");
    Mem32(kLitTick, 0, "trail decay: reset");
#endif
}

// --- random states

void RandomRecord(Args &x, u32 size)
{
    FillAny(kBuf - 0x20, size + 0x40);
    x = InBuffer(size);
}
Args RandomEvent()
{
    Args x;
    switch (Rnd(0, 3)) {
    case 0: RandomRecord(x, 0x7c); return x;
    case 1: x.self = kLitEvents + static_cast<u32>(Rnd(0, 149)) * 0x7c; break;
    case 2: x.self = kLitArray1 + static_cast<u32>(Rnd(0, 1499)) * 0x7c; break;
    default: x.self = kLitArray2 + static_cast<u32>(Rnd(0, 599)) * 0x7c; break;
    }
    FillAny(x.self, 0x7c);
    return x;
}
Args RandomQueued()
{
    Wr<u32>(kLitYear, g_rng());
    Wr<u8>(kLitMonth, static_cast<u8>(Rnd(0, 255)));
    Args x;
    if (OneIn(2)) {
        RandomRecord(x, 16);
        return x;
    }
    x.self = kLitQueued + static_cast<u32>(Rnd(0, 1999)) * 16;
    FillAny(x.self, 16);
    return x;
}
Args RandomCity()
{
    Args x;
    x.self = CA(static_cast<u32>(Rnd(0, 21)), 0);
    Wr<u8>(x.self + 2, static_cast<u8>(Pick({0, 1, 2, 2, 2, 3, 4, 5, 6, 7, 0x80, 0xff, Rnd(0, 255)})));
    Wr<u32>(x.self + 0xd4, static_cast<u32>(Pick({0, 1, 2, 2, 3, -1, Rnd(0, 5), static_cast<int>(g_rng())})));
    return x;
}
Args RandomPool()
{
    Args x;
    x.self = OneIn(2) ? kLitPoolA : kLitPoolB;
    const int count = Pick({0, 1, 2, 1998, 1999, 2000, 2000, Rnd(0, 2000), Rnd(0, 2000)});
    if (OneIn(4)) {
        FillAny(x.self + 0x10, 40000);
    }
    const int mode = Pick({0, 0, 1, 2, 3, 4, 5, 6, 6});
    const int only = Pick({0, 1999, (count + 1) % 2000, (count + Rnd(2, 5)) % 2000, (count + 1999) % 2000,
                           Rnd(0, 1999), count % 2000});
    for (int i = 0; i < 2000; ++i) {
        u8 flag = 0;
        const u8 any = static_cast<u8>(Rnd(1, 255));
        switch (mode) {
        case 1: flag = any; break;
        case 2: flag = Rnd(0, 39) == 0 ? any : 0; break;
        case 3: flag = i == only ? any : 0; break;
        case 4: flag = i == count ? any : 0; break;
        case 5: flag = OneIn(2) ? any : 0; break;
        case 6: flag = i == only ? any : 0; break;
        default: break;
        }
        Wr<u8>(PoolSlot(x.self, static_cast<u32>(i)) + 0x20, flag);
    }
    Wr<u32>(x.self + 0x9c50, static_cast<u32>(count));
    for (int k = 0; k < 4; ++k) {
        x.a[k] = Pick({0, 1, -1, static_cast<int>(g_rng()), static_cast<int>(g_rng())});
    }
    return x;
}
Args RandomText()
{
    const int n = Rnd(0, 3);
    for (int k = 0; k < 3; ++k) {
        u8 c;
        if (k < n) {
            c = static_cast<u8>(Pick({0x60, 0x61, 0x7a, 0x7b, 0x40, 0x41, 0x5a, 0x5b, 0x20, 0x80, 0xe1, 0xff,
                                      Rnd(1, 255), Rnd(0x61, 0x7a), Rnd(0x61, 0x7a)}));
        }
        else {
            c = k == n ? 0 : static_cast<u8>(Rnd(0, 255));
        }
        Wr<u8>(kLitText + static_cast<u32>(k), c);
    }
    Wr<u8>(kLitText + 3, 0);
    for (u32 k = 4; k < 8; ++k) { // past the 0: any write there shows
        Wr<u8>(kLitText + k, static_cast<u8>(Rnd(1, 255)));
    }
    return Arg(0, static_cast<s32>(kLitText));
}
Args RandomTrail()
{
    const int height = Pick({0, 1, -1, 228, Rnd(2, 40), Rnd(100, 228)});
    Wr<s32>(kLitHeight, height);
    Wr<s32>(kLitTick, Pick({7, 7, 7, 0, 6, Rnd(0, 7), -1, 100}));
    for (int r = 0; r < 228; ++r) {
        const int start = Rnd(0, 227);
        int end = start;
        switch (Rnd(0, 5)) {
        case 0: break;
        case 1: end = start - Rnd(1, 5); break;
        default: end = start + Rnd(1, 228 - start); break;
        }
        const int len = end > start ? end - start : 0;
        const int offset = Rnd(0, static_cast<int>(kLitMarkCount) - len);
        Wr<s32>(kLitRowStart + 4 * static_cast<u32>(r), start);
        Wr<s32>(kLitRowEnd + 4 * static_cast<u32>(r), end);
        Wr<s32>(kLitRowOffset + 4 * static_cast<u32>(r), offset);
        for (int k = 0; k < len; ++k) {
            const u32 v = static_cast<u32>(g_rng());
            Wr<u32>(kLitMarks + 4 * static_cast<u32>(offset + k), OneIn(3) ? 0u : v & (OneIn(2) ? ~0u : 0x00ffffffu));
        }
    }
    return Arg(0);
}
Args RandomArgs(int f)
{
    switch (f) {
    case kQueued: return RandomQueued();
    case kEvent: return RandomEvent();
    case kCity: return RandomCity();
    case kPool: return RandomPool();
    case kUpper: return RandomText();
    default: return RandomTrail();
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
        u32 mask;
        int marks;
    };
    const auto cd = ri::Conv::kCdecl;
    const auto th = ri::Conv::kThiscall;
    const u32 all = 0xffffffffu;
    const R regs[kFnAll] = {
        {0x42ee10, {0xa1, 0x04, 0xec, 0x91, 0x00, 0x89, 0x01, 0x8a}, th, 0, all, 0},
        {0x467630, {0x33, 0xc0, 0x66, 0x89, 0x41, 0x3a, 0x66, 0x89}, th, 0, all, 0},
        {0x42cf10, {0x33, 0xc0, 0x8a, 0x41, 0x02, 0x83, 0xf8, 0x06}, th, 0, all, 14},
        {0x4ab9a0, {0x8b, 0x91, 0x50, 0x9c, 0x00, 0x00, 0x53, 0x81}, th, 4, all, 10},
        {0x507d30, {0x8b, 0x4c, 0x24, 0x04, 0x8a, 0x01, 0x84, 0xc0}, cd, 1, 0, 8},
        {0x4a3140, {0x51, 0xa1, 0xe4, 0x2f, 0xda, 0x00, 0x53, 0x40}, cd, 0, 0, 0},
    };
    // The declared writes: (address, size, stride, count).
    const std::vector<ri::Region> want[kFnAll] = {
        {{0x7796d4, 32000}},
        {ri::Region(0x91742e, 0x12, 0x7c, 150), ri::Region(0x6b438a, 0x12, 0x7c, 1500),
         ri::Region(0x6e1a1a, 0x12, 0x7c, 600)},
        {ri::Region(0x8fbb94, 4, 0x23c, 22)},
        {{0xda3008, 40000}, {0xdacc48, 4}, {0xdacc60, 40000}, {0xdb68a0, 4}},
        {{0xf2a3f0, 3}},
        {{0xb1e8f8, 207936}, {0xda2fe4, 4}},
    };
    for (int f = 0; f < kFnCount; ++f) {
        const ri::Replaced &r = *kRegs[f];
        const R &x = regs[f];
        bool ok = std::strcmp(r.name, kNames[f]) == 0 && r.address == x.address && std::memcmp(r.expect, x.bytes, 8) == 0 &&
                  r.convention.conv == x.conv && r.convention.args == x.args && r.impl.kind == ri::Kind::kStateful &&
                  r.compare.mask == x.mask && r.branches.count == x.marks && r.calls.count == 0 &&
                  r.impl.writeCount == static_cast<int>(want[f].size());
        for (std::size_t k = 0; ok && k < want[f].size(); ++k) {
            const ri::Region &a = r.impl.writes[k];
            ok = a.address == want[f][k].address && a.size == want[f][k].size && a.stride == want[f][k].stride &&
                 a.count == want[f][k].count;
        }
        char line[240];
        std::snprintf(line, sizeof line, "registration: %s 0x%lx, %s %d, stateful, mask 0x%x, %d marks, no callees; its first bytes and declared writes",
                      kNames[f], static_cast<unsigned long>(x.address), x.conv == cd ? "__cdecl" : "__thiscall", x.args,
                      static_cast<unsigned>(x.mask), x.marks);
        Check(ok, line);
        g_all.push_back({&r, nullptr, nullptr, kNames[f], x.address, x.conv, x.args, ri::Kind::kStateful, x.mask, x.marks});
    }

    QueuedCases();
    EventCases();
    CityCases();
    PoolCases();
    UpperCases();
    TrailCases();

    long compared = 0, wrong = 0;
    for (int round = 0; round < 1500; ++round) {
        for (int f = 0; f < kFnCount; ++f) {
            ++compared;
            wrong += !Compare(f, RandomArgs(f), nullptr);
        }
    }
    char line[200];
    std::snprintf(line, sizeof line,
                  "random states: %ld calls against the model (result, memory, only the declared bytes or the caller's record written), %ld wrong",
                  compared, wrong);
    Check(wrong == 0, line);

    // Every used count of a pool with no flag set: a full round each time (the jump at 0x4ab9be, the first slot to look
    // at being the count's own, is never taken for any count; the implementation has no marks for it).
    Clear();
    for (u32 count = 0; count <= 2000; ++count) {
        Wr<u32>(kLitPoolA + 0x9c50, count);
        Compare(kPool, Arg(kLitPoolA, 1, 2, 3, 4), nullptr);
    }
    return End(g_all);
}
