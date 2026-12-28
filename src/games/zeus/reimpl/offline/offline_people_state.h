// What the offline comparison's inputs for the functions that make figures share: the state changed and put back, the
// random numbers, the ring of free numbers and the tables' records.
// Zeus.exe 2.1.4.0, SHA-256 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57.
//
// figure_create (0x4d9fd0) can fail in three ways, and each caller goes on differently after a failure: the ring is
// empty (nothing changes), the number at its head is 0 or less, or the figure of that number is still in use (the
// number is taken from the ring in both). FreeNumbers makes any order of these and of numbers that can be had. In the
// larger layout the game does not stop at an empty ring: its hook hands out a number past the game's own 1,999
// (PastTheCount; the input must then be given as it is, Input::asItIs, or the comparison renumbers the state).
#pragma once

#include "core/reimpl/offline/offline.h"
#include "games/zeus/limit_tables.h"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <vector>

namespace zeus::reimpl::offline::people {

using core::reimpl::offline::Feed;
using core::reimpl::offline::Input;

using u8 = std::uint8_t;
using u16 = std::uint16_t;
using u32 = std::uint32_t;
using s8 = std::int8_t;
using s16 = std::int16_t;
using s32 = std::int32_t;

constexpr int kGameBuildings = 4000, kGameFigures = 2000, kCompanies = 100;
constexpr int kRow = 228, kTiles = kRow * kRow;
constexpr DWORD kMapWidth = 0xda2f78, kMapHeight = 0xda2f7c, kMapFirst = 0xda2f80, kMapTurn = 0xda2f88;
constexpr DWORD kTerrain = 0xcce128;         // a dword a tile
constexpr DWORD kTileBuildings = 0xd26e98;   // a word a tile
constexpr DWORD kTileFigures = 0xd0d878;     // a word a tile: the first figure there
constexpr DWORD kHighestBuilding = 0x91ebf8; // dword
constexpr DWORD kCurrentFigure = 0xef57ec;   // dword
constexpr DWORD kRing = 0xdbb84c, kRingHead = 0xdbb840, kRingTail = 0xdbb844, kRingCount = 0xdbb848;
constexpr DWORD kHighestFigureEver = 0xdbb838, kHighestFigure = 0xdbb83c;
constexpr DWORD kFoundTile = 0xf13940; // two dwords: the square a search found, y and x
constexpr int kRingSize = 1999;
constexpr DWORD kNextTrader = 0x8f9858; // dword, 0 .. 99

inline int Choose(Feed &f, std::initializer_list<int> v)
{
    return v.begin()[f.Rnd(0, static_cast<int>(v.size()) - 1)];
}
inline bool OneIn(Feed &f, int n) { return f.Rnd(1, n) == 1; }
// 0 .. most, each size (0, 1, 2 .. 3, 4 .. 7, ...) as likely: the ranges the comparison counts its calls by.
inline int Spread(Feed &f, int most)
{
    int bits = 0;
    while ((most >> bits) != 0) {
        ++bits;
    }
    const int k = f.Rnd(0, bits);
    const int v = k == 0 ? 0 : static_cast<int>((1u << (k - 1)) | (f.Bits() & ((1u << (k - 1)) - 1u)));
    return std::min(v, most);
}
template <typename V> V Get(Feed &f, DWORD address)
{
    V v;
    std::memcpy(&v, f.At<u8>(address), sizeof v);
    return v;
}

// Fields of records, counted from where the table is now.
inline DWORD Building(int n, DWORD field)
{
    return ::zeus::kBuildingTable.Start() + static_cast<DWORD>(n) * ::zeus::kBuildingTable.size + field;
}
inline DWORD Figure(int n, DWORD field)
{
    return ::zeus::kFigureTable.Start() + static_cast<DWORD>(n) * ::zeus::kFigureTable.size + field;
}
inline DWORD Company(int n, DWORD field)
{
    return ::zeus::kArmyTable.Start() + static_cast<DWORD>(n) * ::zeus::kArmyTable.size + field;
}

inline bool Larger() { return ::zeus::kFigureTable.Count() > ::zeus::kFigureTable.count; }

// The state's changes, committed as they are made. On a snapshot (or when asked to) what was there is put back by
// Back().
class State {
public:
    explicit State(Feed &f, bool keep = false) : f_(f), keep_(keep || f.Snapshot()) {}
    Feed &feed() { return f_; }
    void Bytes(DWORD address, const void *from, DWORD n)
    {
        if (keep_) {
            at_.push_back({address, {f_.At<u8>(address), f_.At<u8>(address) + n}});
        }
        std::memcpy(f_.At<u8>(address), from, n);
        f_.Commit(address, n);
    }
    void Byte(DWORD address, int v) { Set(address, static_cast<u8>(v)); }
    void Word(DWORD address, int v) { Set(address, static_cast<s16>(v)); }
    void Long(DWORD address, s32 v) { Set(address, v); }
    void Zero(DWORD address, DWORD n)
    {
        const std::vector<u8> v(n);
        Bytes(address, v.data(), n);
    }
    // Bytes at random, none of them 0: what a function writes holds something else before the call.
    void Noise(DWORD address, DWORD n)
    {
        std::vector<u8> v(n);
        for (u8 &b : v) {
            b = static_cast<u8>(f_.Rnd(1, 255));
        }
        Bytes(address, v.data(), n);
    }
    void Back()
    {
        for (auto i = at_.rbegin(); i != at_.rend(); ++i) {
            std::memcpy(f_.At<u8>(i->address), i->bytes.data(), i->bytes.size());
            f_.Commit(i->address, static_cast<DWORD>(i->bytes.size()));
        }
        at_.clear();
    }

private:
    template <typename V> void Set(DWORD address, V v) { Bytes(address, &v, sizeof v); }
    struct Part {
        DWORD address;
        std::vector<u8> bytes;
    };
    Feed &f_;
    bool keep_;
    std::vector<Part> at_;
};

// --- the random numbers

// The first register after so many turns (the second one turns the same way).
inline u32 Turned(u32 r, int turns)
{
    for (int i = 0; i < turns * 31; ++i) {
        const u32 into = ((r >> 4) ^ r) & 1u;
        r = (r >> 1) | (into << 30);
    }
    return r;
}
// The state before a call: the place in the list (0 .. 99), the two registers; the values taken from them hold
// something else than a turn would leave.
inline void Random(State &s, int place, u32 a, u32 b)
{
    s.Noise(0xf13628, 0xf137e0 - 0xf13628);
    s.Long(0xf137d4, s.feed().Rnd(0, 0x7f));
    s.Long(0xf13624, place);
    s.Long(0xf137e0, static_cast<s32>(b));
    s.Long(0xf137e4, static_cast<s32>(a));
}
// A place: often one of the last ones, so that every turn of a function with several comes to the list's end.
inline int RandomPlace(Feed &f) { return OneIn(f, 2) ? f.Rnd(94, 99) : f.Rnd(0, 99); }
inline void Random(State &s)
{
    Feed &f = s.feed();
    Random(s, RandomPlace(f), f.Bits() & 0x7fffffffu, f.Bits() & 0x7fffffffu);
}
// The same with the wanted property of the number drawn by the turn-th turn (1: the first): wanted gets its 15 bits
// ([0xf137d0]). For one in a hundred or so.
template <typename P> void RandomFor(State &s, int turn, P wanted)
{
    Feed &f = s.feed();
    u32 a = 0;
    for (int tries = 0; tries < 100000; ++tries) {
        a = f.Bits() & 0x7fffffffu;
        if (wanted(static_cast<s32>(Turned(a, turn) & 0x7fffu))) {
            break;
        }
    }
    Random(s, RandomPlace(f), a, f.Bits() & 0x7fffffffu);
}

// --- making figures

// The ring of free numbers holds exactly these, in this order, from head on: above 0 a number that can be had (its
// record gets the state 0), 0 or less as it is when it is no number, and Taken(n) the figure n still in use.
constexpr int kTakenBase = 0x10000;
constexpr int Taken(int n) { return kTakenBase + n; }
inline void FreeNumbers(State &s, const std::vector<int> &numbers, int head)
{
    int at = head;
    for (const int n : numbers) {
        const int number = n >= kTakenBase ? n - kTakenBase : n;
        s.Long(kRing + static_cast<DWORD>(at) * 4, number);
        if (number > 0) {
            s.Byte(Figure(number, 0xe), n >= kTakenBase ? 1 : 0);
        }
        at = (at + 1) % kRingSize;
    }
    s.Long(kRingHead, head);
    s.Long(kRingTail, at);
    s.Long(kRingCount, static_cast<s32>(numbers.size()));
}
// A head: now and then the ring's last places, so that taking a number wraps it.
inline int RingHead(Feed &f) { return OneIn(f, 3) ? f.Rnd(kRingSize - 3, kRingSize - 1) : f.Rnd(0, kRingSize - 1); }

// What else a new figure is made from: the numbers in turn, the traders' next record, the highest numbers.
inline void MakingState(State &s)
{
    Feed &f = s.feed();
    s.Long(0xef57f0, f.Rnd(1, 0x20000));
    s.Long(kNextTrader, OneIn(f, 4) ? 99 : f.Rnd(0, 99));
    s.Long(kHighestFigure, f.Rnd(1, kGameFigures - 1));
    s.Long(kHighestFigureEver, f.Rnd(1, kGameFigures - 1));
}

// The larger layout with the game's own 1,999 figures all in use and the ring empty: the next figure gets a number from
// 2,000 up. allTaken: those too, so that there is none at all. The input must be given as it is (Input::asItIs). Call
// it after the function's own figures are made: it only takes the records that are free.
inline void PastTheCount(State &s, bool allTaken)
{
    Feed &f = s.feed();
    const int count = allTaken ? static_cast<int>(::zeus::kFigureTable.Count()) : kGameFigures;
    for (int n = 1; n < count; ++n) {
        if (Get<u8>(f, Figure(n, 0xe)) == 0) {
            s.Byte(Figure(n, 0xe), 1);
        }
    }
    const int head = RingHead(f);
    s.Long(kRingHead, head);
    s.Long(kRingTail, head);
    s.Long(kRingCount, 0);
}

// The figures a case makes itself have the numbers 1 .. kCaseFigures; the free ones come from the numbers after them.
constexpr int kCaseFigures = 999;

// A ring for a function that makes up to most figures: often enough free numbers, else one of the ways it runs out or
// a number fails. True when the input must be given as it is (only in the larger layout, when numbers past the game's
// own count come into it).
inline bool AnyFreeNumbers(State &s, int most)
{
    Feed &f = s.feed();
    MakingState(s);
    const int way = f.Rnd(0, 15);
    if (Larger() && way >= 13) {
        PastTheCount(s, way == 15);
        return true;
    }
    const int first = f.Rnd(kCaseFigures + 1, kGameFigures - 1 - 2 * (most + 2));
    std::vector<int> numbers;
    for (int i = 0; i < most + 1; ++i) {
        numbers.push_back(first + i * 2);
    }
    const std::size_t at = static_cast<std::size_t>(f.Rnd(0, most - 1)); // which one fails, or after how many it ends
    switch (way) {
    case 0: numbers.clear(); break;
    case 1: numbers.resize(at); break;
    case 2: numbers[at] = 0; break;
    case 3: numbers[at] = -f.Rnd(1, 5); break;
    case 4:
    case 5: numbers[at] = Taken(numbers[at]); break;
    default: break;
    }
    FreeNumbers(s, numbers, RingHead(f));
    return false;
}

} // namespace zeus::reimpl::offline::people
