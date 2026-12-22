// Offline test of games/zeus/reimpl/figure_army_counts (the figure chain's leader, the three counts of the figures by
// kind, the companies' totals and the first target near a figure) of Zeus.exe 2.1.4.0 (SHA256
// 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57): our functions against what the disassembly says
// they do, on a copy of the game's address range (core::site::g_imageShift; none of them calls anything, no game, no
// DLL). The test places its data at addresses it writes as literals (not the implementation's constants).
// Hand-written cases with the whole eax and the memory as literals; random states against a model written a second
// way (by what each function means, not instruction by instruction); after every call, every byte that changed in the
// watched ranges must be inside a buffer the caller handed in (a buffer of the test's, standing for a caller's local:
// none of the five declares any memory of its own); every branch mark reached.
#include "games/zeus/reimpl/figure_army_counts.h"

#include "games/zeus/reimpl/test_query_harness.h"

namespace {

using namespace query_test;
namespace zr = zeus::reimpl;

// --- the game's addresses as the disassembly has them, written here again on purpose

constexpr u32 kLitFigures = 0xdbd788, kLitFigureSize = 0x184;
constexpr u32 kLitArmies = 0xdb7b40, kLitArmySize = 0x9c;
constexpr u32 kLitGrid = 0xd0d878, kLitTiles = 228 * 228, kLitMapFirst = 0xda2f80;
constexpr u32 kLitRing = 0x5f07f4, kLitOffsets = 0x78ad6c;
// The buffers the test hands in as a caller's own (outside every table): up to six of 4 bytes, 0x40 apart.
constexpr u32 kBuf = 0x1080100, kBufStep = 0x40;

u32 FA(u32 n, u32 field)
{
    return kLitFigures + n * kLitFigureSize + field;
}
u32 AA(u32 n, u32 field)
{
    return kLitArmies + n * kLitArmySize + field;
}

enum Fn {
    kChain,
    kType,
    kThree,
    kTotals,
    kRing,
    kFnAll,
};

const ri::Replaced *const kRegs[kFnAll] = {&zr::kFigureChainLeader, &zr::kFigureCountType, &zr::kFigureCountThree,
                                           &zr::kMilitaryTotals, &zr::kFigureRingTarget};
const char *const kNames[kFnAll] = {"fig_chain_leader", "fig_count_type", "fig_count_three", "military_totals",
                                    "fig_ring_target"};

// The arguments of one call: the six stack arguments (the buffers' addresses among them) and the buffers' places.
struct Args {
    s32 a[6] = {};
    int bufferCount = 0;
    u32 bufferAt[6] = {};
};

int Ours(int f, const Args &x)
{
    switch (f) {
    case kChain: return zr::FigureChainLeader(x.a[0], x.a[1]);
    case kType: return zr::FigureCountType(Self(kNoSelf), x.a[0], x.a[1], x.a[2], x.a[3]);
    case kThree: return zr::FigureCountThree(x.a[0], x.a[1], x.a[2], x.a[3], x.a[4], x.a[5]);
    case kTotals: return zr::MilitaryTotals(Self(kNoSelf), x.a[0], x.a[1], x.a[2]);
    default: return zr::FigureRingTarget(Self(kNoSelf), x.a[0], x.a[1], x.a[2]);
    }
}

// --- the model, written a second way

u32 ModelChain(const Args &x)
{
    // The figures along the chain, nearest first; at most eight are looked at.
    s32 node = Rd<s16>(FA(static_cast<u32>(x.a[0]), 0x68));
    for (u32 look = 1; look <= 8; ++look) {
        const u8 kind = Rd<u8>(FA(static_cast<u32>(node), 0xa));
        if (kind == 4 || kind == 9 || kind == 0x24) {
            Wr<u32>(static_cast<u32>(x.a[1]), look);
            return static_cast<u32>(node);
        }
        node = Rd<s16>(FA(static_cast<u32>(node), 0x68));
    }
    Wr<u32>(static_cast<u32>(x.a[1]), 9);
    return 0;
}
u32 ModelType(const Args &x)
{
    u32 withHundred = 0, matching = 0;
    for (u32 n = 1; n < 2000; ++n) {
        if (Rd<u8>(FA(n, 0xe)) != 1 || Rd<u8>(FA(n, 0x38)) == 4) {
            continue;
        }
        if (static_cast<s32>(Rd<u8>(FA(n, 0xa))) != x.a[0]) {
            continue;
        }
        if (x.a[1] != -1 && static_cast<s32>(Rd<u8>(FA(n, 0xb))) != x.a[1]) {
            continue;
        }
        ++matching;
        withHundred += Rd<u8>(FA(n, 0x92)) == 100;
    }
    Wr<u32>(static_cast<u32>(x.a[2]), withHundred);
    Wr<u32>(static_cast<u32>(x.a[3]), matching);
    const u32 sum = withHundred + matching;
    return (sum & 0xffffff00u) | (sum > 0 ? 1u : 0u);
}
u32 ModelThree(const Args &x)
{
    u32 count[3] = {0, 0, 0}, last[3] = {0, 0, 0};
    bool seen[3] = {false, false, false};
    for (u32 n = 1; n < 2000; ++n) {
        if (Rd<u8>(FA(n, 0xe)) != 1 || Rd<u8>(FA(n, 0x38)) == 4) {
            continue;
        }
        const u8 kind = Rd<u8>(FA(n, 0xa));
        const int slot = kind == 0x32 ? 0 : kind == 0x31 ? 1 : kind == 0x4c ? 2 : -1; // the three kinds' counters
        if (slot >= 0) {
            ++count[slot];
            last[slot] = n;
            seen[slot] = true;
        }
    }
    for (int k = 0; k < 3; ++k) {
        Wr<u32>(static_cast<u32>(x.a[k]), count[k]);
        if (seen[k]) {
            Wr<u32>(static_cast<u32>(x.a[3 + k]), last[k]);
        }
    }
    return count[0] + count[1] + count[2] > 0 ? 1u : 0u;
}
u32 ModelTotals(const Args &x)
{
    // Strength of the companies that are in use, have people and are below 0 in +0x82, by group.
    u32 reserve = 0, second = 0, pikes = 0, horses = 0, other = 0, ships = 0;
    for (u32 n = 1; n <= 34; ++n) {
        if (Rd<u8>(AA(n, 0)) != 1 || Rd<u8>(AA(n, 0x28)) == 0 || Rd<s16>(AA(n, 0x82)) >= 0) {
            continue;
        }
        const u32 count = Rd<u8>(AA(n, 0x28));
        const u16 type = Rd<u16>(AA(n, 4));
        if (n == 33 || n == 34) {
            reserve += count;
        }
        else if (n == 31 || n == 32) {
            second += count;
        }
        else if (type == 0xd) {
            pikes += count;
        }
        else if (type == 0xc) {
            horses += count;
        }
        else {
            other += count;
        }
    }
    u32 wounded = 0; // figures of kind 0x39 at +0xf 1, not dead, with +0x132 below 0
    for (u32 n = 1; n < 2000; ++n) {
        wounded += Rd<u8>(FA(n, 0xe)) != 0 && Rd<u8>(FA(n, 0xa)) == 0x39 && Rd<u8>(FA(n, 0xf)) == 1 &&
                   Rd<s16>(FA(n, 0x132)) < 0;
    }
    ships = 2 * (pikes + reserve);
    const u32 out1 = ships + second + horses;
    const u32 out2 = out1 + 3 * wounded;
    const u32 out0 = other / 2 + out2;
    Wr<u32>(static_cast<u32>(x.a[0]), out0);
    Wr<u32>(static_cast<u32>(x.a[1]), out1);
    Wr<u32>(static_cast<u32>(x.a[2]), out2);
    return static_cast<u32>(x.a[1]);
}
// The figures on a tile, first to last.
std::vector<u32> Chain(s32 tile)
{
    std::vector<u32> ids;
    s32 id = Rd<s16>(kLitGrid + 2 * static_cast<u32>(tile));
    while (id != 0) {
        ids.push_back(static_cast<u32>(id));
        id = Rd<s16>(FA(static_cast<u32>(id), 8));
    }
    return ids;
}
u32 ModelRing(const Args &x)
{
    const u32 out1 = static_cast<u32>(x.a[1]), out2 = static_cast<u32>(x.a[2]);
    Wr<u32>(out2, 0);
    Wr<u32>(out1, 0);
    const u32 me = static_cast<u32>(x.a[0]);
    const s32 tile = Rd<s32>(kLitMapFirst) + Rd<s16>(FA(me, 0x14)) + Rd<s16>(FA(me, 0x16)) * 228;
    const auto found = [&](u32 id) {
        Wr<u32>(out1, id);
        return (out1 & 0xffffff00u) | 1u;
    };
    for (u32 id : Chain(tile)) { // the figure's own tile: the three that are at once the target
        const u8 kind = Rd<u8>(FA(id, 0xa));
        if (Rd<u8>(FA(id, 0xe)) != 0 && Rd<u8>(FA(id, 0x38)) != 4 &&
            (kind == 0x1e || kind == 0x1f || (kind == 0x4c && Rd<u8>(FA(id, 0xb)) == 2))) {
            return found(id);
        }
    }
    for (u32 k = 0; k < 7; ++k) { // the seven ranges of the ring
        const s32 low = Rd<s16>(kLitRing + 2 * k), high = Rd<s16>(kLitRing + 2 * k + 2);
        for (s32 i = low; i < high; ++i) {
            for (u32 id : Chain(tile + Rd<s16>(kLitOffsets + 2 * static_cast<u32>(i)))) {
                const u8 kind = Rd<u8>(FA(id, 0xa)), sub = Rd<u8>(FA(id, 0xb)), state = Rd<u8>(FA(id, 0xe));
                const bool moving = state == 1 && Rd<u8>(FA(id, 0x38)) != 4;
                if (moving && (kind == 0x1e || kind == 0x1f)) {
                    return found(id);
                }
                if (state != 0 && kind == 0x4c && sub == 2 && Rd<u8>(FA(id, 0x38)) != 4) {
                    return found(id);
                }
                if (moving && ((kind >= 0x31 && kind <= 0x32) || (kind == 0x4c && sub != 2)) && Rd<u32>(out2) == 0) {
                    Wr<u32>(out2, id);
                }
            }
        }
    }
    const u32 v = Rd<u32>(out2);
    return (v & 0xffffff00u) | (v != 0 ? 1u : 0u);
}
u32 Model(int f, const Args &x)
{
    switch (f) {
    case kChain: return ModelChain(x);
    case kType: return ModelType(x);
    case kThree: return ModelThree(x);
    case kTotals: return ModelTotals(x);
    default: return ModelRing(x);
    }
}

// --- the watched ranges: what a call may change is looked for in these

struct Range {
    u32 low, size;
};
const Range kWatched[] = {{0x5f0000, 0x1000},  {0x78a000, 0x1000},  {0xd0d000, 0x1b000},
                          {0xda2000, 0x1000},  {0xdb7000, 0xc4000}, {0x1080000, 0x1000}};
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
// How many bytes changed that are not in a buffer the caller handed in (the registrations declare no memory).
long OutsideDeclared(const std::vector<u8> &before, const std::vector<u8> &after, const Args &x)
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
            for (int k = 0; k < x.bufferCount && !in; ++k) {
                in = a >= x.bufferAt[k] && a < x.bufferAt[k] + 4;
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
    const long outside = OutsideDeclared(before, after, x);
    const u32 mask = reg.compare.mask;
    const bool ok = ((got ^ model) & mask) == 0 && sameMemory && outside == 0 && (!want || ((got ^ *want) & mask) == 0);
    if (!ok || what) {
        char line[400];
        std::snprintf(line, sizeof line, "%s: %s(%d, %d, %d, %d, %d, %d) = 0x%08x (model 0x%08x%s); memory %s; %ld byte(s) outside the buffers",
                      what ? what : "random", kNames[f], x.a[0], x.a[1], x.a[2], x.a[3], x.a[4], x.a[5],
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

// The arguments of a call of function f: the values v0 (a figure or a kind), v1 (a sub-kind), and the buffers, each
// filled with a number the function should overwrite (or leave, where it does not write).
Args Make(int f, s32 v0 = 0, s32 v1 = 0)
{
    Args x;
    const auto buffer = [&x](int arg) {
        x.bufferAt[x.bufferCount] = kBuf + kBufStep * static_cast<u32>(x.bufferCount);
        x.a[arg] = static_cast<s32>(x.bufferAt[x.bufferCount]);
        Wr<u32>(x.bufferAt[x.bufferCount], 0x77777777u);
        ++x.bufferCount;
    };
    switch (f) {
    case kChain:
        x.a[0] = v0;
        buffer(1);
        break;
    case kType:
        x.a[0] = v0;
        x.a[1] = v1;
        buffer(2);
        buffer(3);
        break;
    case kThree:
        for (int k = 0; k < 6; ++k) {
            buffer(k);
        }
        break;
    case kTotals:
        for (int k = 0; k < 3; ++k) {
            buffer(k);
        }
        break;
    default:
        x.a[0] = v0;
        buffer(1);
        buffer(2);
        break;
    }
    return x;
}

// --- states

void Clear()
{
    for (const Range &r : kWatched) {
        std::memset(Mem(r.low), 0, r.size);
    }
}
void Fig(u32 n, u32 kind, u32 state, u32 action, u32 sub = 0)
{
    Wr<u8>(FA(n, 0xa), static_cast<u8>(kind));
    Wr<u8>(FA(n, 0xb), static_cast<u8>(sub));
    Wr<u8>(FA(n, 0xe), static_cast<u8>(state));
    Wr<u8>(FA(n, 0x38), static_cast<u8>(action));
}

// --- hand-written cases

void ChainCases()
{
    Clear();
    Wr<s16>(FA(5, 0x68), 7);
    Wr<u8>(FA(7, 0xa), 4);
    Case(kChain, Make(kChain, 5), 7, "chain: the first leader is of kind 4");
    Mem32(0x1080100, 1, "chain: the counter 1");

    Clear();
    Wr<s16>(FA(5, 0x68), 10);
    Wr<u8>(FA(10, 0xa), 1);
    Wr<s16>(FA(10, 0x68), 11);
    Wr<u8>(FA(11, 0xa), 9);
    Case(kChain, Make(kChain, 5), 11, "chain: the second leader is of kind 9");
    Mem32(0x1080100, 2, "chain: the counter 2");

    Clear();
    Wr<s16>(FA(5, 0x68), 20);
    Wr<u8>(FA(20, 0xa), 3);
    Wr<s16>(FA(20, 0x68), 21);
    Wr<u8>(FA(21, 0xa), 3);
    Wr<s16>(FA(21, 0x68), 22);
    Wr<u8>(FA(22, 0xa), 0x24);
    Case(kChain, Make(kChain, 5), 22, "chain: the third leader is of kind 0x24");
    Mem32(0x1080100, 3, "chain: the counter 3");

    Clear();
    Wr<s16>(FA(5, 0x68), 5);
    Wr<u8>(FA(5, 0xa), 0x10);
    Case(kChain, Make(kChain, 5), 0, "chain: a figure that is its own leader: eight steps, 0");
    Mem32(0x1080100, 9, "chain: the counter 9");

    Clear();
    Wr<s16>(FA(5, 0x68), 30);
    for (u32 n = 30; n < 37; ++n) {
        Wr<s16>(FA(n, 0x68), static_cast<s16>(n + 1));
        Wr<u8>(FA(n, 0xa), 0x10);
    }
    Wr<u8>(FA(37, 0xa), 4);
    Case(kChain, Make(kChain, 5), 37, "chain: the eighth leader is of kind 4");
    Mem32(0x1080100, 8, "chain: the counter 8");
    Wr<u8>(FA(37, 0xa), 0x10);
    Wr<u8>(FA(38, 0xa), 4);
    Wr<s16>(FA(37, 0x68), 38);
    Case(kChain, Make(kChain, 5), 0, "chain: the ninth leader is not looked at");
    Mem32(0x1080100, 9, "chain: the counter 9 again");

    Clear();
    Wr<s16>(FA(0, 0x68), 3);
    Wr<u8>(FA(3, 0xa), 0x24);
    Case(kChain, Make(kChain, 0), 3, "chain: figure 0");
    Wr<s16>(FA(1999, 0x68), 1999);
    Wr<u8>(FA(1999, 0xa), 4);
    Case(kChain, Make(kChain, 1999), 1999, "chain: the last figure, its own leader of kind 4");
    Mem32(0x1080100, 1, "chain: the counter 1 for the last figure");
}

void TypeCases()
{
    Clear();
    Fig(3, 0x31, 1, 0, 5);
    Wr<u8>(FA(3, 0x92), 0x64);
    Fig(4, 0x31, 1, 0, 6);
    Wr<u8>(FA(4, 0x92), 0);
    Fig(5, 0x31, 0, 0, 5);  // dead
    Fig(6, 0x31, 1, 4, 5);  // at action 4
    Fig(7, 0x32, 1, 0, 5);  // another kind
    Fig(8, 0x31, 2, 0, 5);  // state 2
    Wr<u8>(FA(8, 0x92), 0x64);
    Case(kType, Make(kType, 0x31, -1), 1, "count type: kind 0x31, any sub-kind: 2 of them, 1 at 100");
    Mem32(0x1080100, 1, "count type: one at 100");
    Mem32(0x1080140, 2, "count type: two");
    Case(kType, Make(kType, 0x31, 5), 1, "count type: kind 0x31, sub-kind 5: 1 of them, at 100");
    Mem32(0x1080100, 1, "count type, sub-kind 5: one at 100");
    Mem32(0x1080140, 1, "count type, sub-kind 5: one");
    Case(kType, Make(kType, 0x31, 7), 0, "count type: no figure of sub-kind 7");
    Mem32(0x1080100, 0, "count type: none at 100");
    Mem32(0x1080140, 0, "count type: none");
    Case(kType, Make(kType, 0x131, -1), 0, "count type: a kind above 255 never matches");
    Case(kType, Make(kType, 0x31, 0x105), 0, "count type: a sub-kind above 255 never matches");

    Clear();
    for (u32 n = 1; n < 300; ++n) {
        Fig(n, 0x4c, 1, 0, 2);
        Wr<u8>(FA(n, 0x92), 0x64);
    }
    Fig(0, 0x4c, 1, 0, 2); // figure 0 and the one after the last are not looked at
    Wr<u8>(FA(0, 0x92), 0x64);
    Fig(2000, 0x4c, 1, 0, 2);
    Wr<u8>(FA(2000, 0x92), 0x64);
    Fig(1999, 0x4c, 1, 0, 2);
    Wr<u8>(FA(1999, 0x92), 0x64);
    Case(kType, Make(kType, 0x4c, 2), 0x201, "count type: 300 figures at 100: 600 in all, eax keeps its high bytes");
    Mem32(0x1080100, 300, "count type: 300 at 100");
    Mem32(0x1080140, 300, "count type: 300");
}

void ThreeCases()
{
    Clear();
    Fig(10, 0x32, 1, 0);
    Fig(11, 0x31, 1, 0);
    Fig(12, 0x4c, 1, 0);
    Fig(13, 0x32, 1, 0);
    Fig(14, 0x32, 1, 4); // at action 4
    Fig(15, 0x31, 0, 0); // dead
    Fig(16, 0x30, 1, 0); // another kind
    Case(kThree, Make(kThree), 1, "count three: two of 0x32, one of 0x31, one of 0x4c");
    Mem32(0x1080100, 2, "count three: 0x32 twice");
    Mem32(0x1080140, 1, "count three: 0x31 once");
    Mem32(0x1080180, 1, "count three: 0x4c once");
    Mem32(0x10801c0, 13, "count three: the last of 0x32");
    Mem32(0x1080200, 11, "count three: the last of 0x31");
    Mem32(0x1080240, 12, "count three: the last of 0x4c");

    Clear();
    Fig(20, 0x4b, 1, 0);
    Case(kThree, Make(kThree), 0, "count three: none: eax 0");
    Mem32(0x1080100, 0, "count three: none: the first count 0");
    Mem32(0x1080180, 0, "count three: none: the third count 0");
    Mem32(0x10801c0, 0x77777777, "count three: none: the last number left alone");
    Mem32(0x1080240, 0x77777777, "count three: none: the last 0x4c left alone");

    Clear();
    Fig(0, 0x32, 1, 0); // figure 0 is not looked at
    Fig(1999, 0x4c, 1, 0);
    Fig(2000, 0x31, 1, 0); // nor the one after the last
    Case(kThree, Make(kThree), 1, "count three: the last figure only");
    Mem32(0x1080100, 0, "count three: figure 0 not counted");
    Mem32(0x1080140, 0, "count three: figure 2000 not counted");
    Mem32(0x1080180, 1, "count three: the last figure counted");
    Mem32(0x1080240, 1999, "count three: its number 1999");
}

// A company in use with n people (the byte at +0x28), the word at +0x82 below 0, of the type.
void Company(u32 n, u32 type, u32 people)
{
    Wr<u8>(AA(n, 0), 1);
    Wr<u16>(AA(n, 4), static_cast<u16>(type));
    Wr<u8>(AA(n, 0x28), static_cast<u8>(people));
    Wr<s16>(AA(n, 0x82), -1);
}
void Wounded(u32 n)
{
    Wr<u8>(FA(n, 0xa), 0x39);
    Wr<u8>(FA(n, 0xe), 1);
    Wr<u8>(FA(n, 0xf), 1);
    Wr<s16>(FA(n, 0x132), -1);
}

void TotalsCases()
{
    Clear();
    Case(kTotals, Make(kTotals), 0x1080140, "totals: nothing: 0, 0, 0 and the second pointer");
    Mem32(0x1080100, 0, "totals: out 0");
    Mem32(0x1080140, 0, "totals: out 1");
    Mem32(0x1080180, 0, "totals: out 2");

    Clear();
    Company(1, 0xd, 10);
    Company(2, 0xc, 7);
    Company(3, 5, 9);
    Company(33, 0xd, 4);
    Company(34, 0xc, 6);
    Company(31, 5, 3);
    Company(32, 0xd, 2);
    Company(35, 0xd, 100); // after the 34th: not looked at
    Company(0, 0xd, 100);  // before the first
    Wounded(1);
    Wounded(1999);
    Wounded(0);    // figure 0 and the one after the last are not looked at
    Wounded(2000);
    Wr<s16>(FA(5, 0x132), 0); // not below 0
    Wounded(6);
    Wr<u8>(FA(6, 0xe), 0);    // dead
    Wounded(7);
    Wr<u8>(FA(7, 0xa), 0x38); // another kind
    Wounded(8);
    Wr<u8>(FA(8, 0xf), 2);    // +0xf not 1
    Case(kTotals, Make(kTotals), 0x1080140, "totals: the groups and two figures");
    Mem32(0x1080100, 62, "totals: out 0 = 9 / 2 + 58");
    Mem32(0x1080140, 52, "totals: out 1 = 2 * (10 + 10) + 5 + 7");
    Mem32(0x1080180, 58, "totals: out 2 = 52 + 6");

    Clear();
    Wr<u8>(AA(4, 0), 2);
    Wr<u8>(AA(4, 0x28), 50);
    Wr<s16>(AA(4, 0x82), -1); // not in use
    Wr<u8>(AA(5, 0), 1);
    Wr<s16>(AA(5, 0x82), -1); // nobody in it
    Company(6, 0xd, 40);
    Wr<s16>(AA(6, 0x82), 0); // +0x82 not below 0
    Company(7, 0xd, 40);
    Wr<s16>(AA(7, 0x82), 1);
    Case(kTotals, Make(kTotals), 0x1080140, "totals: companies that are not counted");
    Mem32(0x1080100, 0, "totals: skipped: out 0");
    Mem32(0x1080180, 0, "totals: skipped: out 2");

    Clear();
    Company(8, 7, 255);
    Case(kTotals, Make(kTotals), 0x1080140, "totals: other type, 255 people");
    Mem32(0x1080100, 127, "totals: 255 / 2 = 127");
    Mem32(0x1080140, 0, "totals: out 1");

    Clear();
    for (u32 n = 1; n <= 30; ++n) {
        Company(n, 0xd, 255);
    }
    Case(kTotals, Make(kTotals), 0x1080140, "totals: thirty companies of 255 pikes");
    Mem32(0x1080100, 15300, "totals: out 0 = 2 * 7650");
    Mem32(0x1080140, 15300, "totals: out 1");
    Mem32(0x1080180, 15300, "totals: out 2");
}

// A figure on a tile of the grid, in front of the ones there.
void OnTile(u32 tile, u32 id)
{
    Wr<s16>(FA(id, 8), Rd<s16>(kLitGrid + 2 * tile));
    Wr<s16>(kLitGrid + 2 * tile, static_cast<s16>(id));
}
// The ring's words and tiles as the game's setup gives them (eight words; ring r has 8 * r tiles around the middle in
// the order of their rows), the map's first tile 0, and figure 5 on tile 6860 (x 20, y 30).
void RingBase()
{
    Clear();
    const s16 words[8] = {0, 8, 24, 48, 80, 120, 168, 224};
    for (u32 k = 0; k < 8; ++k) {
        Wr<s16>(kLitRing + 2 * k, words[k]);
    }
    u32 at = 0;
    for (int r = 1; r <= 7; ++r) {
        for (int dy = -r; dy <= r; ++dy) {
            for (int dx = -r; dx <= r; ++dx) {
                if (std::abs(dx) == r || std::abs(dy) == r) {
                    Wr<s16>(kLitOffsets + 2 * at++, static_cast<s16>(dy * 228 + dx));
                }
            }
        }
    }
    Wr<s16>(FA(5, 0x14), 20);
    Wr<s16>(FA(5, 0x16), 30);
}

void RingCases()
{
    RingBase();
    Case(kRing, Make(kRing, 5), 0, "ring: nobody anywhere: eax 0");
    Mem32(0x1080100, 0, "ring: out 1 0");
    Mem32(0x1080140, 0, "ring: out 2 0");

    RingBase();
    Fig(9, 0x1e, 1, 0);
    OnTile(6860, 9);
    Case(kRing, Make(kRing, 5), 0x1080101, "ring: kind 0x1e on the figure's own tile");
    Mem32(0x1080100, 9, "ring: out 1 = 9");
    Mem32(0x1080140, 0, "ring: out 2 0");

    RingBase();
    Fig(8, 0x4c, 1, 0, 2);
    Fig(7, 0x1e, 0, 0); // dead: next on the tile is looked at
    OnTile(6860, 8);
    OnTile(6860, 7);
    Case(kRing, Make(kRing, 5), 0x1080101, "ring: the second figure on the tile, kind 0x4c sub-kind 2");
    Mem32(0x1080100, 8, "ring: out 1 = 8");

    RingBase();
    Fig(9, 0x1e, 2, 0);
    OnTile(6860, 9);
    Case(kRing, Make(kRing, 5), 0x1080101, "ring: state 2 counts on the own tile");
    Mem32(0x1080100, 9, "ring: own tile, state 2: out 1 = 9");

    RingBase();
    Fig(7, 0x1f, 1, 4);      // at action 4: not a target
    Fig(6, 0x4c, 1, 4, 2);   // the same
    OnTile(6860, 7);
    OnTile(6860, 6);
    Fig(11, 0x1f, 1, 3);
    OnTile(6861, 11); // ring 1, offset +1
    Case(kRing, Make(kRing, 5), 0x1080101, "ring: nothing on the own tile, kind 0x1f on a ring tile");
    Mem32(0x1080100, 11, "ring: out 1 = 11");

    RingBase();
    Fig(300, 0x31, 1, 0);
    Fig(301, 0x32, 1, 0);
    OnTile(6859, 301);
    OnTile(6859, 300); // 300 first, then 301
    Fig(302, 0x4c, 1, 0, 3);
    OnTile(6861, 302);
    Case(kRing, Make(kRing, 5), 0x101, "ring: three candidates: the first is kept, eax is its number with al 1");
    Mem32(0x1080100, 0, "ring: candidates only: out 1 0");
    Mem32(0x1080140, 300, "ring: out 2 = 300");

    RingBase();
    Fig(21, 0x32, 1, 0);
    OnTile(6860 - 228, 21);
    Fig(20, 0x4c, 2, 0, 2);
    OnTile(6860 + 228, 20);
    Case(kRing, Make(kRing, 5), 0x1080101, "ring: a candidate, then a kind 0x4c sub-kind 2 of state 2");
    Mem32(0x1080100, 20, "ring: out 1 = 20");
    Mem32(0x1080140, 21, "ring: out 2 = 21 (set before the target was found)");

    RingBase();
    Fig(30, 0x1e, 2, 0);
    OnTile(6861, 30);
    Case(kRing, Make(kRing, 5), 0, "ring: kind 0x1e of state 2 is nothing on a ring tile");

    RingBase();
    Fig(31, 0x4c, 1, 4, 2);
    OnTile(6861, 31);
    Fig(32, 0x4c, 1, 4, 0);
    OnTile(6859, 32);
    Case(kRing, Make(kRing, 5), 0, "ring: kind 0x4c at action 4 is nothing");

    RingBase();
    Fig(40, 0x30, 1, 0);
    OnTile(6861, 40);
    Fig(41, 0x4d, 1, 0);
    OnTile(6861, 41);
    Fig(42, 0x4c, 1, 0, 0);
    OnTile(6861, 42);
    Case(kRing, Make(kRing, 5), 1, "ring: kinds 0x30 and 0x4d are not candidates, 0x4c sub-kind 0 is");
    Mem32(0x1080140, 42, "ring: out 2 = 42");

    RingBase();
    Fig(50, 0x1f, 1, 0);
    OnTile(6860 + 1603, 50);
    Case(kRing, Make(kRing, 5), 0x1080101, "ring: the last tile of ring 7");
    Mem32(0x1080100, 50, "ring: out 1 = 50");
    RingBase();
    Fig(51, 0x1f, 1, 0);
    OnTile(6860 + 8 * 228, 51);
    Case(kRing, Make(kRing, 5), 0, "ring: a tile of ring 8 is not looked at");

    RingBase();
    Wr<s16>(kLitRing, 8); // the first range, 8 .. 8, is empty: ring 1's tiles are not looked at (the game's never is)
    Fig(52, 0x1f, 1, 0);
    OnTile(6861, 52);
    Case(kRing, Make(kRing, 5), 0, "ring: an empty range is not looked at");

    RingBase();
    Wr<u32>(kLitMapFirst, 100);
    Fig(54, 0x1e, 1, 0);
    OnTile(6960, 54);
    Fig(55, 0x1f, 1, 0);
    OnTile(6860, 55);
    Case(kRing, Make(kRing, 5), 0x1080101, "ring: the map's first tile 100 moves the middle");
    Mem32(0x1080100, 54, "ring: out 1 = 54");

    RingBase();
    Wr<s16>(FA(5, 0x14), -3); // x below 0: the word is sign-extended
    Fig(56, 0x1e, 1, 0);
    OnTile(6837, 56);
    Case(kRing, Make(kRing, 5), 0x1080101, "ring: a negative x");
    Mem32(0x1080100, 56, "ring: out 1 = 56");
}

// --- random states

void FillAny(u32 address, u32 size) // random bytes, rarely 0 (so that a cleared byte shows)
{
    u8 *p = Mem(address);
    for (u32 i = 0; i < size; ++i) {
        p[i] = static_cast<u8>(OneIn(8) ? 0 : Rnd(1, 255));
    }
}
Args Randomise(Args x) // the buffers and what is around them: any bytes
{
    FillAny(kBuf - 0x20, 6 * kBufStep + 0x40);
    return x;
}

Args RandomChain()
{
    const int rate = Pick({0, 3, 10, 30, 70});
    for (int n = 0; n < 2000; ++n) {
        const u32 u = static_cast<u32>(n);
        Wr<u8>(FA(u, 0xa), static_cast<u8>(Rnd(0, 99) < rate ? Pick({4, 9, 0x24}) : Pick({0, 1, 3, 5, 8, 0x23, 0x25, Rnd(0, 255)})));
        Wr<s16>(FA(u, 0x68), static_cast<s16>(Pick({n, (n + 1) % 2000, n ? n - 1 : 0, Rnd(0, 1999), Rnd(0, 1999), 0, 1999})));
    }
    return Randomise(Make(kChain, Pick({0, 1, 1999, Rnd(0, 1999), Rnd(0, 1999)})));
}
Args RandomType()
{
    const int kind = Pick({0x31, 0x32, 0x4c, 0x4c, 0x1e, Rnd(0, 255), 256, -1});
    const int sub = Pick({-1, -1, 2, 3, 0, Rnd(0, 255), 256, -2});
    for (u32 n = 0; n < 2000; ++n) {
        Wr<u8>(FA(n, 0xe), static_cast<u8>(Pick({1, 1, 1, 1, 0, 2, Rnd(0, 255)})));
        Wr<u8>(FA(n, 0x38), static_cast<u8>(Pick({4, 0, 0, 5, Rnd(0, 255)})));
        Wr<u8>(FA(n, 0xa), static_cast<u8>(Pick({kind & 0xff, kind & 0xff, kind & 0xff, 0x31, 0x32, 0x4c, Rnd(0, 255)})));
        Wr<u8>(FA(n, 0xb), static_cast<u8>(Pick({sub & 0xff, sub & 0xff, 2, 3, 0, Rnd(0, 255)})));
        Wr<u8>(FA(n, 0x92), static_cast<u8>(Pick({0x64, 0x64, 0x63, 0x65, 0, Rnd(0, 255)})));
    }
    return Randomise(Make(kType, kind, sub));
}
Args RandomThree()
{
    const bool sparse = OneIn(6);
    for (u32 n = 0; n < 2000; ++n) {
        Wr<u8>(FA(n, 0xe), static_cast<u8>(sparse && !OneIn(50) ? 0 : Pick({1, 1, 1, 1, 0, 2, Rnd(0, 255)})));
        Wr<u8>(FA(n, 0x38), static_cast<u8>(Pick({4, 0, 0, 5, Rnd(0, 255)})));
        Wr<u8>(FA(n, 0xa), static_cast<u8>(Pick({0x31, 0x32, 0x4c, 0x31, 0x32, 0x4c, 0x30, 0x33, 0x4b, 0x4d, Rnd(0, 255)})));
    }
    return Randomise(Make(kThree));
}
Args RandomTotals()
{
    for (u32 n = 0; n < 100; ++n) {
        Wr<u8>(AA(n, 0), static_cast<u8>(Pick({1, 1, 1, 1, 0, 2, Rnd(0, 255)})));
        Wr<u16>(AA(n, 4), static_cast<u16>(Pick({0xd, 0xc, 0xd, 0xc, 0, 1, Rnd(0, 40), Rnd(0, 65535)})));
        Wr<u8>(AA(n, 0x28), static_cast<u8>(Pick({0, 1, 2, 5, Rnd(1, 255), Rnd(0, 255), 255})));
        Wr<s16>(AA(n, 0x82), static_cast<s16>(Pick({-1, -5, Rnd(-32768, -1), 0, 1, Rnd(1, 32767), Rnd(-32768, 32767)})));
    }
    for (u32 n = 0; n < 2000; ++n) {
        Wr<u8>(FA(n, 0xe), static_cast<u8>(Pick({1, 1, 0, 2, Rnd(0, 255)})));
        Wr<u8>(FA(n, 0xa), static_cast<u8>(Pick({0x39, 0x39, 0x39, 0x38, Rnd(0, 255)})));
        Wr<u8>(FA(n, 0xf), static_cast<u8>(Pick({1, 1, 0, 2, Rnd(0, 255)})));
        Wr<s16>(FA(n, 0x132), static_cast<s16>(Pick({-1, -7, Rnd(-32768, -1), 0, 1, Rnd(-32768, 32767)})));
    }
    return Randomise(Make(kTotals));
}
Args RandomRing()
{
    const bool shuffled = OneIn(4);
    u32 at = 0;
    for (int r = 1; r <= 7; ++r) {
        for (int dy = -r; dy <= r; ++dy) {
            for (int dx = -r; dx <= r; ++dx) {
                if (std::abs(dx) == r || std::abs(dy) == r) {
                    Wr<s16>(kLitOffsets + 2 * at++, static_cast<s16>(shuffled ? Rnd(-7, 7) * 228 + Rnd(-7, 7) : dy * 228 + dx));
                }
            }
        }
    }
    const s16 words[8] = {0, 8, 24, 48, 80, 120, 168, 224};
    const bool anyWords = OneIn(6); // the game's never are: a range empty or reversed
    for (u32 k = 0; k < 8; ++k) {
        Wr<s16>(kLitRing + 2 * k, anyWords ? static_cast<s16>(Rnd(0, 224)) : words[k]);
    }
    const int first = Pick({0, 0, 228, 229, Rnd(0, 200)});
    Wr<s32>(kLitMapFirst, first);
    const int palette = Rnd(0, 3);
    for (u32 n = 0; n < 2000; ++n) {
        Wr<s16>(FA(n, 0x14), static_cast<s16>(Rnd(-4, 231)));
        Wr<s16>(FA(n, 0x16), static_cast<s16>(Rnd(8, 219)));
        const int sub = Pick({2, 2, 0, 3, Rnd(0, 255)});
        int action = Pick({4, 0, 0, 5, Rnd(0, 255)});
        int kind = palette == 0 ? Pick({0x1e, 0x1f, 0x4c, 0x31, 0x32, 0x30, 0x33, 0x4b, Rnd(0, 255)})
                                : Pick({0x4c, 0x31, 0x32, 0x30, 0x33, 0x4b, 0x4d, Rnd(0, 255)});
        if (palette == 2 && kind == 0x4c && sub == 2) {
            action = 4;
        }
        if (palette == 2 && (kind == 0x1e || kind == 0x1f)) {
            kind = 0x31;
        }
        Wr<u8>(FA(n, 0xe), static_cast<u8>(palette == 3 ? Pick({0, 0, 0, 0, 1, 2}) : Pick({1, 1, 1, 0, 2, Rnd(0, 255)})));
        Wr<u8>(FA(n, 0x38), static_cast<u8>(action));
        Wr<u8>(FA(n, 0xa), static_cast<u8>(kind));
        Wr<u8>(FA(n, 0xb), static_cast<u8>(sub));
        Wr<s16>(FA(n, 8), 0);
    }
    const int own = Pick({0, 1, 1999, Rnd(1, 1999), Rnd(1, 1999)});
    const int cell = first + Rd<s16>(FA(static_cast<u32>(own), 0x14)) + Rd<s16>(FA(static_cast<u32>(own), 0x16)) * 228;
    std::memset(Mem(kLitGrid), 0, 2 * kLitTiles);
    const int placed = Pick({0, 2, 8, 30, 120, 600, 1999});
    for (u32 n = 1; n < 2000; ++n) {
        if (Rnd(0, 1999) >= placed) {
            continue;
        }
        const int mode = Rnd(0, 9);
        int tile = cell;
        if (mode >= 2 && mode < 8) {
            tile = cell + Rd<s16>(kLitOffsets + 2 * static_cast<u32>(Rnd(0, 223)));
        }
        else if (mode == 8) {
            tile = cell + Rnd(-1700, 1700);
        }
        else if (mode == 9) {
            tile = Rnd(0, static_cast<int>(kLitTiles) - 1);
        }
        tile = std::max(0, std::min(tile, static_cast<int>(kLitTiles) - 1));
        OnTile(static_cast<u32>(tile), n);
    }
    return Randomise(Make(kRing, own));
}
Args RandomArgs(int f)
{
    switch (f) {
    case kChain: return RandomChain();
    case kType: return RandomType();
    case kThree: return RandomThree();
    case kTotals: return RandomTotals();
    default: return RandomRing();
    }
}

} // namespace

int main()
{
    Begin(static_cast<std::size_t>(kFnAll));

    // The registrations, as the disassembly gives them. None declares memory of its own.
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
    const auto sd = ri::Conv::kStdcall;
    const u32 all = 0xffffffffu;
    const R regs[kFnAll] = {
        {0x4c3600, {0x8b, 0x44, 0x24, 0x04, 0x56, 0x57, 0x8b, 0x7c}, cd, 2, all, 8},
        {0x4f7b20, {0x8b, 0x4c, 0x24, 0x10, 0x53, 0x55, 0x8b, 0x6c}, th, 4, all, 14},
        {0x4f7ba0, {0x53, 0x8b, 0x5c, 0x24, 0x1c, 0x55, 0x8b, 0x6c}, sd, 6, all, 12},
        {0x568540, {0x83, 0xec, 0x08, 0x53, 0x55, 0x56, 0x57, 0x33}, th, 3, all, 30},
        {0x56a9f0, {0x51, 0x8b, 0x44, 0x24, 0x10, 0x8b, 0x4c, 0x24}, th, 3, all, 56},
    };
    for (int f = 0; f < kFnAll; ++f) {
        const ri::Replaced &r = *kRegs[f];
        const R &x = regs[f];
        const bool ok = std::strcmp(r.name, kNames[f]) == 0 && r.address == x.address && std::memcmp(r.expect, x.bytes, 8) == 0 &&
                        r.convention.conv == x.conv && r.convention.args == x.args && r.impl.kind == ri::Kind::kStateful &&
                        r.compare.mask == x.mask && r.branches.count == x.marks && r.calls.count == 0 &&
                        r.impl.writeCount == 0;
        char line[260];
        std::snprintf(line, sizeof line, "registration: %s 0x%lx, %s %d, stateful, mask 0x%x, %d marks, no callees, no declared memory; its first bytes",
                      kNames[f], static_cast<unsigned long>(x.address),
                      x.conv == cd ? "__cdecl" : x.conv == sd ? "__stdcall" : "__thiscall", x.args,
                      static_cast<unsigned>(x.mask), x.marks);
        Check(ok, line);
        g_all.push_back({&r, nullptr, nullptr, kNames[f], x.address, x.conv, x.args, ri::Kind::kStateful, x.mask, x.marks});
    }

    ChainCases();
    TypeCases();
    ThreeCases();
    TotalsCases();
    RingCases();

    long compared = 0, wrong = 0;
    for (int round = 0; round < 500; ++round) {
        for (int f = 0; f < kFnAll; ++f) {
            ++compared;
            const Args x = RandomArgs(f);
            wrong += !Compare(f, x, nullptr);
        }
    }
    char line[220];
    std::snprintf(line, sizeof line,
                  "random states: %ld calls against the model (result, memory, only the callers' buffers written), %ld wrong",
                  compared, wrong);
    Check(wrong == 0, line);
    return End(g_all);
}
