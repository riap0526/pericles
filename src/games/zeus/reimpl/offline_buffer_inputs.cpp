// The offline comparison's inputs for the functions that write into a record or variables their callers hand in, and
// for the bounded writers compared with them.
#include "games/zeus/reimpl/offline_buffer_inputs.h"

#include <cstdint>
#include <initializer_list>

namespace zeus::reimpl::offline {

using core::reimpl::offline::Feed;
using core::reimpl::offline::Input;

namespace {

using u8 = std::uint8_t;
using u32 = std::uint32_t;
using s32 = std::int32_t;

s32 Choose(Feed &f, std::initializer_list<s32> values)
{
    const int k = f.Rnd(0, static_cast<int>(values.size()) - 1);
    return values.begin()[k];
}

// Any number, each size as likely, either sign.
s32 BySize(Feed &f)
{
    const int k = f.Rnd(0, 31);
    const u32 v = k == 0 ? 0 : (1u << (k - 1)) + (f.Bits() & ((1u << (k - 1)) - 1));
    return f.Rnd(0, 1) ? static_cast<s32>(v) : static_cast<s32>(0u - v);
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

void SetDword(Feed &f, DWORD address, u32 v)
{
    *f.At<u32>(address) = v;
    f.Commit(address, 4);
}

// The current year and month (0x91ec04, 0x91ec08).
void RandomDate(Feed &f)
{
    SetDword(f, 0x91ec04, static_cast<u32>(Choose(f, {0, 1, -1, -2000, 2000, f.Rnd(-3000, 3000), static_cast<s32>(f.Bits())})));
    *f.At<u8>(0x91ec08) = static_cast<u8>(Choose(f, {0, 11, f.Rnd(0, 11), f.Rnd(0, 255)}));
    f.Commit(0x91ec08, 1);
}

// The trail marks (0xb1e8f8, 228 by 228 dwords), the counter (0xda2fe4), the map's height (0xda2f7c) and its rows'
// runs: start (0xda2bd0), end (0xda2840) and the offset of the run's first mark (0xda24b0), 228 each. The map's setup
// fills the runs so that every one lies inside the marks; the runs here do too (empty and reversed ones included).
constexpr DWORD kTrailMarks = 0xb1e8f8, kTrailCount = 228 * 228, kTrailTick = 0xda2fe4, kMapHeight = 0xda2f7c;
constexpr DWORD kRowStart = 0xda2bd0, kRowEnd = 0xda2840, kRowOffset = 0xda24b0;

void RandomTrail(Feed &f)
{
    const s32 height = Choose(f, {0, 1, -1, 228, f.Rnd(2, 40), f.Rnd(100, 228)});
    SetDword(f, kMapHeight, static_cast<u32>(height));
    SetDword(f, kTrailTick, static_cast<u32>(Choose(f, {7, 7, 7, 0, 6, f.Rnd(0, 7), -1})));
    for (s32 r = 0; r < 228; ++r) {
        s32 start = f.Rnd(0, 227), end = start;
        switch (f.Rnd(0, 5)) {
        case 0: end = start; break;            // empty
        case 1: end = start - f.Rnd(1, 5); break; // reversed: not walked
        default: end = start + f.Rnd(1, 228 - start); break;
        }
        const s32 len = end > start ? end - start : 0;
        const s32 offset = f.Rnd(0, static_cast<int>(kTrailCount) - len);
        SetDword(f, kRowStart + 4 * r, static_cast<u32>(start));
        SetDword(f, kRowEnd + 4 * r, static_cast<u32>(end));
        SetDword(f, kRowOffset + 4 * r, static_cast<u32>(offset));
        if (r < height) {
            for (s32 k = 0; k < len; ++k) {
                const DWORD at = kTrailMarks + 4 * static_cast<DWORD>(offset + k);
                *f.At<u32>(at) = f.Rnd(0, 2) == 0 ? 0u : f.Bits() & (f.Rnd(0, 1) ? 0xffffffffu : 0x00ffffffu);
                f.Commit(at, 4);
            }
        }
    }
}

// The foreign cities (0x23c bytes from 0x8fbac0): the kind byte at +2 and the dword at +0xd4 are all the function
// reads; the only write is that dword, which is inside the declared memory for every city.
constexpr DWORD kCityKind = 2, kCityState = 0xd4;

void RandomCity(Feed &f, DWORD city)
{
    *f.At<u8>(city + kCityKind) = static_cast<u8>(Choose(f, {0, 1, 2, 2, 2, 3, 4, 5, 6, 7, 0x80, 0xff, f.Rnd(0, 255)}));
    f.Commit(city + kCityKind, 1);
    SetDword(f, city + kCityState, static_cast<u32>(Choose(f, {0, 1, 2, 2, 3, -1, f.Rnd(0, 5), static_cast<s32>(f.Bits())})));
}

// The two node pools (0xda2ff8, 0xdacc50): a used count at +0x9c50 (0 .. 2,000, as the game keeps it: its only writers
// set 0 or add 1 below 2,000, which also keeps every write inside the declared nodes) and 2,000 nodes of 20 bytes from
// +0x10; a node's flag is the byte at +0x20 of its slot (pool + 20 * index + 0x20).
constexpr DWORD kPoolCount = 0x9c50, kPoolNodes = 0x10, kPoolNodeSize = 20, kPoolCapacity = 2000;

void RandomPool(Feed &f, DWORD pool)
{
    const s32 count = Choose(f, {0, 1, 2, 1998, 1999, 2000, 2000, f.Rnd(0, 2000), f.Rnd(0, 2000), f.Rnd(0, 2000)});
    // The bytes of the nodes (and the flags' neighbours): any value now and then.
    if (f.Rnd(0, 3) == 0) {
        for (DWORD o = kPoolNodes; o < kPoolNodes + kPoolCapacity * kPoolNodeSize; ++o) {
            *f.At<u8>(pool + o) = static_cast<u8>(f.Rnd(0, 255));
        }
    }
    const int mode = Choose(f, {0, 0, 1, 2, 3, 4, 5, 6, 6});
    const s32 only = Choose(f, {0, 1999, (count + 1) % 2000, (count + f.Rnd(2, 5)) % 2000, (count + 1999) % 2000,
                                f.Rnd(0, 1999), count % 2000});
    for (s32 i = 0; i < static_cast<s32>(kPoolCapacity); ++i) {
        u8 flag = 0;
        switch (mode) {
        case 0: flag = 0; break;
        case 1: flag = static_cast<u8>(f.Rnd(1, 255)); break;
        case 2: flag = f.Rnd(0, 39) == 0 ? static_cast<u8>(f.Rnd(1, 255)) : 0; break;
        case 3: flag = i == only ? static_cast<u8>(f.Rnd(1, 255)) : 0; break;
        case 4: flag = i == count ? static_cast<u8>(f.Rnd(1, 255)) : 0; break;
        case 5: flag = f.Rnd(0, 1) ? static_cast<u8>(f.Rnd(1, 255)) : 0; break;
        default: flag = i == only ? static_cast<u8>(f.Rnd(1, 255)) : 0; break;
        }
        *f.At<u8>(pool + kPoolNodeSize * static_cast<DWORD>(i) + 0x20) = flag;
    }
    *f.At<u32>(pool + kPoolCount) = static_cast<u32>(count);
    f.Commit(pool + kPoolNodes, kPoolCount + 4 - kPoolNodes);
}

// The text at 0xf2a3f0: the three characters of a file name's extension and a 0 after them (0xf2a3f3), which keeps
// every write inside the declared three bytes. Up to three characters of any value, a 0 after them; what follows that
// 0 inside the three is any byte.
constexpr DWORD kText = 0xf2a3f0;

void RandomText(Feed &f)
{
    const int n = f.Rnd(0, 3);
    for (int k = 0; k < 3; ++k) {
        u8 c;
        if (k < n) {
            c = static_cast<u8>(Choose(f, {0x60, 0x61, 0x7a, 0x7b, 0x40, 0x41, 0x5a, 0x5b, 0x20, 0x30, 0x80, 0xe1, 0xff,
                                           f.Rnd(1, 255), f.Rnd(0x61, 0x7a), f.Rnd(0x61, 0x7a)}));
        }
        else {
            c = k == n ? 0 : static_cast<u8>(f.Rnd(0, 255));
        }
        *f.At<u8>(kText + k) = c;
    }
    *f.At<u8>(kText + 3) = 0;
    f.Commit(kText, 4);
}

void Arguments(Feed &f, BufferInput which, Input &in)
{
    switch (which) {
    case kBufferQueuedRecord:
    case kBufferEventClear: f.Buffers(in); break;
    case kBufferCityRelation:
    case kBufferNodePool:
        if (in.self == 0) {
            in.self = f.Object(f.Rnd(0, f.Objects() - 1));
        }
        if (which == kBufferNodePool) {
            for (int k = 0; k < 4; ++k) {
                in.args[k] = Choose(f, {0, 1, -1, BySize(f), static_cast<s32>(f.Bits()), Spread(f, 0, 1 << 24),
                                        Spread(f, 0, 1 << 24), Spread(f, 0, 1 << 24), Spread(f, 0, 1 << 24)});
            }
        }
        break;
    case kBufferTextUpper: in.args[0] = static_cast<s32>(kText); break;
    default: break;
    }
}

void RandomState(Feed &f, BufferInput which, int i, const Input &in)
{
    switch (which) {
    case kBufferQueuedRecord: RandomDate(f); break;
    case kBufferTrailDecay:
        if (i % 4 == 0) {
            RandomTrail(f);
        }
        else {
            SetDword(f, kTrailTick, static_cast<u32>(Choose(f, {7, 6, f.Rnd(0, 7)})));
        }
        break;
    case kBufferCityRelation: RandomCity(f, in.self); break;
    case kBufferNodePool: RandomPool(f, in.self); break;
    case kBufferTextUpper: RandomText(f); break;
    default: break;
    }
}

} // namespace

void BufferBytesFill(Feed &f, DWORD address, DWORD size)
{
    for (DWORD o = 0; o < size; ++o) {
        *f.At<u8>(address + o) = static_cast<u8>(f.Rnd(0, 7) ? f.Rnd(1, 255) : 0);
    }
}

void BufferSynthetic(Feed &f, BufferInput which)
{
    for (int i = 0; i < 300 * f.Scale(); ++i) {
        Input in;
        if (which == kBufferCityRelation || which == kBufferNodePool) {
            in.self = f.Object(f.Rnd(0, f.Objects() - 1)); // the state is made for the object the call is on
        }
        RandomState(f, which, i, in);
        Arguments(f, which, in);
        if (!f.Compare(in)) {
            return;
        }
    }
}

void BufferReal(Feed &f, BufferInput which)
{
    // The state is the game's: a few inputs for a function without arguments, more where the object, the buffer's
    // bytes or the arguments vary.
    const bool varies = which == kBufferNodePool || which == kBufferCityRelation || which == kBufferEventClear;
    for (int i = 0; i < (varies ? 100 : 3) * f.Scale(); ++i) {
        Input in;
        Arguments(f, which, in);
        if (!f.Compare(in)) {
            return;
        }
    }
}

} // namespace zeus::reimpl::offline
