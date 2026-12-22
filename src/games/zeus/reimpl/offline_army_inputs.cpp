// The offline comparison's inputs for the five counts over the figures and the companies. All five write only into
// buffers their callers hand in (the tool makes and fills them, Feed::Buffers), so an input is in the domain whatever the
// tables hold; what the generators keep is the reads: every figure number a table's word gives stays inside the figure
// table, and every tile the ring reads stays inside the grid of figures, so that no read leaves the game's memory.
#include "games/zeus/reimpl/offline_army_inputs.h"

#include <cstdint>
#include <initializer_list>

namespace zeus::reimpl::offline {

using core::reimpl::offline::Feed;
using core::reimpl::offline::Input;

namespace {

using u8 = std::uint8_t;
using s16 = std::int16_t;
using u32 = std::uint32_t;
using s32 = std::int32_t;

s32 Choose(Feed &f, std::initializer_list<s32> values)
{
    const int k = f.Rnd(0, static_cast<int>(values.size()) - 1);
    return values.begin()[k];
}

template <typename T> void Put(Feed &f, DWORD address, T v)
{
    *f.At<T>(address) = v;
}
template <typename T> T Get(Feed &f, DWORD address)
{
    return *f.At<T>(address);
}

// The figures (2000 of 0x184 from 0xdbd788) and the companies (100 of 0x9c from 0xdb7b40).
constexpr DWORD kFigures = 0xdbd788, kFigureSize = 0x184, kFigureCount = 2000;
constexpr DWORD kArmies = 0xdb7b40, kArmySize = 0x9c, kArmyCount = 100;
DWORD Figure(DWORD n)
{
    return kFigures + n * kFigureSize;
}
DWORD Army(DWORD n)
{
    return kArmies + n * kArmySize;
}
constexpr DWORD kNext = 0x08, kKind = 0x0a, kSub = 0x0b, kState = 0x0e, kFlagF = 0x0f, kX = 0x14, kY = 0x16;
constexpr DWORD kAction = 0x38, kLeader = 0x68, kHundred = 0x92, kWord132 = 0x132; // of a figure
constexpr DWORD kArmyState = 0x00, kArmyType = 0x04, kArmyCount28 = 0x28, kArmy82 = 0x82; // of a company

void CommitFigures(Feed &f)
{
    f.Commit(kFigures, kFigureCount * kFigureSize);
}

// A value from lo .. hi (lo >= 0) spread evenly over the power-of-two buckets the offline comparison counts the game's
// range in (0, 1, 2 .. 3, 4 .. 7, ...): each bucket of the range gets about the same share of the calls.
s32 Spread(Feed &f, s32 lo, s32 hi)
{
    int bits = 0;
    while (bits < 31 && (static_cast<u32>(hi) >> bits) != 0) {
        ++bits;
    }
    const int k = f.Rnd(0, bits);
    s32 v = k == 0 ? 0 : static_cast<s32>((1u << (k - 1)) + (f.Bits() & ((1u << (k - 1)) - 1)));
    v = v < lo ? lo : v;
    return v > hi ? hi : v;
}

// --- fig_chain_leader: the kind and the leader word of every figure

// Every leader is a figure number (0 .. 1999: the game's chain never leaves the table); how soon a kind ends the chain
// is one of five rates, from never (the walk gives up after eight steps) to nearly at once.
void ChainState(Feed &f)
{
    const s32 terminal = Choose(f, {0, 3, 10, 30, 70});
    for (s32 n = 0; n < static_cast<s32>(kFigureCount); ++n) {
        const bool ends = f.Rnd(0, 99) < terminal;
        Put<u8>(f, Figure(n) + kKind,
                static_cast<u8>(ends ? Choose(f, {4, 9, 0x24}) : Choose(f, {0, 1, 3, 5, 8, 0x0a, 0x23, 0x25, 0x48, f.Rnd(0, 255)})));
        Put<s16>(f, Figure(n) + kLeader,
                 static_cast<s16>(Choose(f, {n, (n + 1) % 2000, n > 0 ? n - 1 : 0, f.Rnd(0, 1999), f.Rnd(0, 1999), f.Rnd(0, 1999),
                                              0, 1999})));
    }
    CommitFigures(f);
}

// --- fig_count_type: two values and the figures that match, nearly match or do not

void CountTypeState(Feed &f, Input &in)
{
    const s32 kind = Choose(f, {0x31, 0x32, 0x4c, 0x4c, 0x1e, f.Rnd(0, 255), 256, -1});
    const s32 sub = Choose(f, {-1, -1, 2, 3, 0, f.Rnd(0, 255), 256, -2});
    in.args[0] = kind;
    in.args[1] = sub;
    const s32 k8 = kind & 0xff, s8 = sub & 0xff;
    for (DWORD n = 0; n < kFigureCount; ++n) {
        Put<u8>(f, Figure(n) + kState, static_cast<u8>(Choose(f, {1, 1, 1, 1, 0, 2, f.Rnd(0, 255)})));
        Put<u8>(f, Figure(n) + kAction, static_cast<u8>(Choose(f, {4, 0, 0, 5, f.Rnd(0, 255)})));
        Put<u8>(f, Figure(n) + kKind, static_cast<u8>(Choose(f, {k8, k8, k8, 0x31, 0x32, 0x4c, f.Rnd(0, 255)})));
        Put<u8>(f, Figure(n) + kSub, static_cast<u8>(Choose(f, {s8, s8, 2, 3, 0, f.Rnd(0, 255)})));
        Put<u8>(f, Figure(n) + kHundred, static_cast<u8>(Choose(f, {0x64, 0x64, 0x63, 0x65, 0, f.Rnd(0, 255)})));
    }
    CommitFigures(f);
}

// --- fig_count_three: kinds 0x31, 0x32 and 0x4c among the others, alive or not, at action 4 or not

void CountThreeState(Feed &f)
{
    const bool sparse = f.Rnd(0, 5) == 0; // now and then nearly no figure is alive: the sum can be 0
    for (DWORD n = 0; n < kFigureCount; ++n) {
        Put<u8>(f, Figure(n) + kState,
                static_cast<u8>(sparse && f.Rnd(0, 49) ? 0 : Choose(f, {1, 1, 1, 1, 0, 2, f.Rnd(0, 255)})));
        Put<u8>(f, Figure(n) + kAction, static_cast<u8>(Choose(f, {4, 0, 0, 5, f.Rnd(0, 255)})));
        Put<u8>(f, Figure(n) + kKind,
                static_cast<u8>(Choose(f, {0x31, 0x32, 0x4c, 0x31, 0x32, 0x4c, 0x30, 0x33, 0x4b, 0x4d, f.Rnd(0, 255)})));
    }
    CommitFigures(f);
}

// --- military_totals: the companies 1 .. 100 (the first 34 are looked at) and the figures

void MilitaryState(Feed &f)
{
    for (DWORD n = 0; n < kArmyCount; ++n) {
        Put<u8>(f, Army(n) + kArmyState, static_cast<u8>(Choose(f, {1, 1, 1, 1, 0, 2, f.Rnd(0, 255)})));
        Put<s16>(f, Army(n) + kArmyType,
                 static_cast<s16>(Choose(f, {0xd, 0xc, 0xd, 0xc, 0, 1, f.Rnd(0, 40), f.Rnd(-32768, 32767)})));
        Put<u8>(f, Army(n) + kArmyCount28, static_cast<u8>(Choose(f, {0, 1, 2, 5, f.Rnd(1, 255), f.Rnd(0, 255), 255})));
        Put<s16>(f, Army(n) + kArmy82,
                 static_cast<s16>(Choose(f, {-1, -5, f.Rnd(-32768, -1), 0, 1, f.Rnd(1, 32767), f.Rnd(-32768, 32767)})));
    }
    f.Commit(kArmies, kArmyCount * kArmySize);
    for (DWORD n = 0; n < kFigureCount; ++n) {
        Put<u8>(f, Figure(n) + kState, static_cast<u8>(Choose(f, {1, 1, 0, 2, f.Rnd(0, 255)})));
        Put<u8>(f, Figure(n) + kKind, static_cast<u8>(Choose(f, {0x39, 0x39, 0x39, 0x38, f.Rnd(0, 255)})));
        Put<u8>(f, Figure(n) + kFlagF, static_cast<u8>(Choose(f, {1, 1, 0, 2, f.Rnd(0, 255)})));
        Put<s16>(f, Figure(n) + kWord132, static_cast<s16>(Choose(f, {-1, -7, f.Rnd(-32768, -1), 0, 1, f.Rnd(-32768, 32767)})));
    }
    CommitFigures(f);
}

// --- fig_ring_target: the grid of figures on the tiles (228 by 228 words from 0xd0d878), the grid offset of the map's
// first tile (0xda2f80), the ring's seven ranges (eight words from 0x5f07f4) and the tile offsets they index (224 words
// from 0x78ad6c, which the game's setup fills)

constexpr DWORD kGrid = 0xd0d878, kGridTiles = 228 * 228, kMapFirst = 0xda2f80;
constexpr DWORD kRingWords = 0x5f07f4, kRingOffsets = 0x78ad6c, kRingEntries = 224;

// The figures' own tile is at least 1,820 tiles from the grid's start and 1,620 from its end, the ring's offsets reach
// 7 rows and 7 columns (1,603 tiles) and the first tile's offset adds at most 200: every tile the function reads
// is in the grid.
void RingState(Feed &f, Input &in)
{
    // The offsets: the game's (the tiles of ring 1 .. 7 around a tile, in order, 8 * ring of them) or a window's tiles
    // in any order.
    s16 offsets[kRingEntries];
    DWORD k = 0;
    const bool shuffled = f.Rnd(0, 3) == 0;
    for (s32 r = 1; r <= 7; ++r) {
        for (s32 dy = -r; dy <= r; ++dy) {
            for (s32 dx = -r; dx <= r; ++dx) {
                if ((dx < 0 ? -dx : dx) == r || (dy < 0 ? -dy : dy) == r) {
                    offsets[k++] = static_cast<s16>(dy * 228 + dx);
                }
            }
        }
    }
    for (DWORD i = 0; i < kRingEntries; ++i) {
        if (shuffled) {
            offsets[i] = static_cast<s16>(f.Rnd(-7, 7) * 228 + f.Rnd(-7, 7));
        }
        Put<s16>(f, kRingOffsets + 2 * i, offsets[i]);
    }
    f.Commit(kRingOffsets, 2 * kRingEntries);
    // The ranges: the game's (0, 8, 24, 48, 80, 120, 168, 224), or now and then any eight numbers up to 224 (a range may
    // then be empty or reversed, which the game's never is).
    s16 words[8] = {0, 8, 24, 48, 80, 120, 168, 224};
    if (f.Rnd(0, 5) == 0) {
        for (s16 &w : words) {
            w = static_cast<s16>(f.Rnd(0, static_cast<int>(kRingEntries)));
        }
    }
    for (DWORD i = 0; i < 8; ++i) {
        Put<s16>(f, kRingWords + 2 * i, words[i]);
    }
    f.Commit(kRingWords, 16);

    const s32 first = Choose(f, {0, 0, 228, 229, f.Rnd(0, 200)});
    Put<u32>(f, kMapFirst, static_cast<u32>(first));
    f.Commit(kMapFirst, 4);

    // Every figure has a place (x from -4 to 231, y from 8 to 219: a tile of the grid whatever the first tile), a kind, a
    // state, an action and a sub-kind from one of four sets: any, none that is found at once but the 0x4c, none at all
    // that is found at once, and mostly dead.
    const s32 palette = f.Rnd(0, 3);
    for (DWORD n = 0; n < kFigureCount; ++n) {
        Put<s16>(f, Figure(n) + kX, static_cast<s16>(f.Rnd(-4, 231)));
        Put<s16>(f, Figure(n) + kY, static_cast<s16>(f.Rnd(8, 219)));
        const s32 state = palette == 3 ? Choose(f, {0, 0, 0, 0, 1, 2}) : Choose(f, {1, 1, 1, 0, 2, f.Rnd(0, 255)});
        s32 action = Choose(f, {4, 0, 0, 5, f.Rnd(0, 255)});
        const s32 sub = Choose(f, {2, 2, 0, 3, f.Rnd(0, 255)});
        s32 kind;
        if (palette == 0) {
            kind = Choose(f, {0x1e, 0x1f, 0x4c, 0x31, 0x32, 0x30, 0x33, 0x4b, f.Rnd(0, 255)});
        }
        else {
            kind = Choose(f, {0x4c, 0x31, 0x32, 0x30, 0x33, 0x4b, 0x4d, f.Rnd(0, 255)});
            if (palette == 2) {
                if (kind == 0x1e || kind == 0x1f) {
                    kind = 0x31;
                }
                if (kind == 0x4c && sub == 2) {
                    action = 4;
                }
            }
        }
        Put<u8>(f, Figure(n) + kState, static_cast<u8>(state));
        Put<u8>(f, Figure(n) + kAction, static_cast<u8>(action));
        Put<u8>(f, Figure(n) + kKind, static_cast<u8>(kind));
        Put<u8>(f, Figure(n) + kSub, static_cast<u8>(sub));
        Put<s16>(f, Figure(n) + kNext, 0);
    }
    // The argument: a figure (its place is the middle of the ring).
    const s32 own = Choose(f, {0, 1, 1999, f.Rnd(1, 1999), f.Rnd(1, 1999), f.Rnd(1, 1999), Spread(f, 1, 1999),
                               Spread(f, 1, 1999), Spread(f, 1, 1999)});
    in.args[0] = own;
    const s32 cell = first + Get<s16>(f, Figure(own) + kX) + Get<s16>(f, Figure(own) + kY) * 228;
    // The grid: empty, then some figures put on tiles around the middle (on its tile, on the ring's, on any within
    // 1,700 tiles, anywhere), each in front of the figures already on its tile, so that no chain is a loop.
    for (DWORD t = 0; t < kGridTiles; ++t) {
        Put<s16>(f, kGrid + 2 * t, 0);
    }
    const s32 placed = Choose(f, {0, 2, 8, 30, 120, 600, 1999});
    for (s32 n = 1; n < static_cast<s32>(kFigureCount); ++n) {
        if (f.Rnd(0, 1999) >= placed) {
            continue;
        }
        const s32 mode = f.Rnd(0, 9);
        s32 tile = cell;
        if (mode >= 2 && mode < 8) {
            tile = cell + Get<s16>(f, kRingOffsets + 2 * static_cast<DWORD>(f.Rnd(0, 223)));
        }
        else if (mode == 8) {
            tile = cell + f.Rnd(-1700, 1700);
        }
        else if (mode == 9) {
            tile = f.Rnd(0, static_cast<int>(kGridTiles) - 1);
        }
        tile = tile < 0 ? 0 : tile > static_cast<s32>(kGridTiles) - 1 ? static_cast<s32>(kGridTiles) - 1 : tile;
        Put<s16>(f, Figure(n) + kNext, Get<s16>(f, kGrid + 2 * static_cast<DWORD>(tile)));
        Put<s16>(f, kGrid + 2 * static_cast<DWORD>(tile), static_cast<s16>(n));
    }
    CommitFigures(f);
    f.Commit(kGrid, 2 * kGridTiles);
}

// --- the inputs

void State(Feed &f, ArmyInput which, Input &in)
{
    switch (which) {
    case kArmyChainLeader:
        ChainState(f);
        in.args[0] = Choose(f, {0, 1, 1999, f.Rnd(0, 1999), f.Rnd(0, 1999), f.Rnd(0, 1999), Spread(f, 1, 1999),
                                Spread(f, 1, 1999), Spread(f, 1, 1999)});
        break;
    case kArmyCountType: CountTypeState(f, in); break;
    case kArmyCountThree: CountThreeState(f); break;
    case kArmyMilitaryTotals: MilitaryState(f); break;
    case kArmyRingTarget: RingState(f, in); break;
    }
}

// A living figure found by trying a few numbers (the snapshot's own); any figure number when none is found.
s32 LivingFigure(Feed &f, bool chainInTable)
{
    for (int k = 0; k < 40; ++k) {
        const s32 n = f.Rnd(1, static_cast<int>(kFigureCount) - 1);
        const s32 leader = Get<s16>(f, Figure(static_cast<DWORD>(n)) + kLeader);
        if (Get<u8>(f, Figure(static_cast<DWORD>(n)) + kState) == 1 &&
            (!chainInTable || (leader >= 0 && leader < static_cast<s32>(kFigureCount)))) {
            return n;
        }
    }
    return f.Rnd(1, static_cast<int>(kFigureCount) - 1);
}

// The arguments of the snapshot's inputs: the figure (a living one mostly, the game's call sites give figures that
// move) or the kind and sub-kind of the three call sites' pairs and now and then any.
void RealArguments(Feed &f, ArmyInput which, Input &in)
{
    switch (which) {
    case kArmyChainLeader:
        in.args[0] = f.Rnd(0, 3) ? LivingFigure(f, true)
                                 : Choose(f, {0, 1, 1999, f.Rnd(1, 1999), Spread(f, 1, 1999), Spread(f, 1, 1999),
                                              Spread(f, 1, 1999)});
        break;
    case kArmyRingTarget:
        in.args[0] = f.Rnd(0, 3) ? LivingFigure(f, false)
                                 : Choose(f, {0, 1, 1999, f.Rnd(1, 1999), Spread(f, 1, 1999), Spread(f, 1, 1999),
                                              Spread(f, 1, 1999)});
        break;
    case kArmyCountType:
        switch (f.Rnd(0, 7)) {
        case 0: in.args[0] = 0x31, in.args[1] = -1; break;
        case 1: in.args[0] = 0x32, in.args[1] = -1; break;
        case 2: in.args[0] = 0x4c, in.args[1] = -1; break;
        case 3: in.args[0] = 0x4c, in.args[1] = 2; break;
        case 4: in.args[0] = 0x4c, in.args[1] = 3; break;
        default:
            in.args[0] = f.Rnd(0, 255);
            in.args[1] = f.Rnd(0, 1) ? -1 : f.Rnd(0, 255);
            break;
        }
        break;
    default: break;
    }
}

} // namespace

void ArmySynthetic(Feed &f, ArmyInput which)
{
    // The ring has 58 marks and a 51,984-tile grid: the most inputs; the others 400 or 600 (the figures are all
    // written for every input, so the table is a different one each time).
    const int base = which == kArmyRingTarget ? 1200 : which == kArmyMilitaryTotals ? 600 : 400;
    for (int i = 0; i < base * f.Scale(); ++i) {
        Input in;
        State(f, which, in);
        f.Buffers(in); // the buffers last: they are filled after the arguments are set
        if (!f.Compare(in)) {
            return;
        }
    }
}

void ArmyReal(Feed &f, ArmyInput which)
{
    // The state is the game's: arguments only. A few inputs for the functions without a value argument (the buffers'
    // bytes are the only variation), a few hundred for the others.
    const bool values = which == kArmyChainLeader || which == kArmyRingTarget || which == kArmyCountType;
    for (int i = 0; i < (values ? 200 : 3) * f.Scale(); ++i) {
        Input in;
        RealArguments(f, which, in);
        f.Buffers(in);
        if (!f.Compare(in)) {
            return;
        }
    }
}

} // namespace zeus::reimpl::offline
