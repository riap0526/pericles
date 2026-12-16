// The offline comparison's inputs for games/zeus/reimpl/event_queries and adventure_queries (offline_query_inputs.h).
//
// The synthetic states fill the records these functions read: events (and how many are in use, the date, the filter),
// foreign cities, the world map's objects and routes, goals, companies, the adventure's gods and monster, heroes,
// monsters, the building menu's rows and counts, buildings. The values lie around the ones the functions tell apart.
// On a snapshot the state is the game's and only this and the arguments are chosen. Object numbers and arguments are
// drawn half of the time by size (0, 1, 2 .. 3, 4 .. 7 ...), because the game's arguments are checked against the
// compared ones by size.
#include "games/zeus/reimpl/offline_query_inputs.h"

#include <cstdint>
#include <cstring>
#include <initializer_list>

namespace zeus::reimpl::offline {

using core::reimpl::offline::Feed;
using core::reimpl::offline::Input;
using core::reimpl::offline::kNoThis;

namespace {

using u8 = std::uint8_t;
using u16 = std::uint16_t;
using u32 = std::uint32_t;
using s16 = std::int16_t;
using s32 = std::int32_t;

constexpr DWORD kList = 0x9173f0, kEventAt = 0x9173f4, kCityAt = 0x8fbac0, kObjectAt = 0x8febe8, kGoalAt = 0xfe2774;
constexpr DWORD kRouteAt = 0x9034f8, kAdventureAt = 0xffa450, kHeroAt = 0xf0e4e8, kMonsterAt = 0xfe43f0;
constexpr DWORD kCompanyAt = 0xdb7b40, kBuildingAt = 0x92e658, kFigureAt = 0xdbd790, kMenuAt = 0x5f27d8;
constexpr DWORD kMenuCountAt = 0x787178, kTrackAt = 0x642388, kFilterAt = 0x632708, kDateYear = 0x91ec04;
constexpr int kEventsAll = 150, kCitiesAll = 22, kObjectsAll = 200, kRoutesAll = 232, kCompaniesAll = 100;
constexpr int kBuildingsAll = 4000, kFiguresAll = 2000, kMenuAll = 39, kGodsAll = 14;
constexpr DWORD kGodAt = 0xef5dd8;

int Choose(Feed &f, std::initializer_list<int> v)
{
    return v.begin()[f.Rnd(0, static_cast<int>(v.size()) - 1)];
}
// 0 .. n - 1: even, or by size.
int Index(Feed &f, int n)
{
    if (f.Rnd(0, 1) == 0) {
        return f.Rnd(0, n - 1);
    }
    int bits = 0;
    while ((1 << bits) < n) {
        ++bits;
    }
    const int k = f.Rnd(0, bits);
    const int v = k == 0 ? 0 : f.Rnd(1 << (k - 1), (1 << k) - 1);
    return v < n ? v : n - 1;
}
// Any number, each size as likely, either sign.
s32 BySize(Feed &f)
{
    const int k = f.Rnd(0, 31);
    const u32 v = k == 0 ? 0 : (1u << (k - 1)) + (f.Bits() & ((1u << (k - 1)) - 1));
    return f.Rnd(0, 1) ? static_cast<s32>(v) : static_cast<s32>(0u - v);
}
template <typename V> void Put(Feed &f, DWORD address, V v)
{
    std::memcpy(f.At<u8>(address), &v, sizeof v);
}
template <typename V> V Get(Feed &f, DWORD address)
{
    V v;
    std::memcpy(&v, f.At<u8>(address), sizeof v);
    return v;
}
void Noise(Feed &f, DWORD address, DWORD size) // random bytes, most of them 0
{
    u8 *p = f.At<u8>(address);
    for (DWORD i = 0; i < size; ++i) {
        p[i] = f.Rnd(0, 2) ? 0 : static_cast<u8>(f.Bits());
    }
}
DWORD BuildingField(int b, DWORD field) { return kBuildingAt + static_cast<DWORD>(b) * 0x118 + field; }

int EventNumber(Feed &f)
{
    return Choose(f, {f.Rnd(-3, 160), Index(f, kEventsAll), Index(f, kEventsAll), 140, 139});
}

void Events(Feed &f)
{
    for (int i = 0; i < kEventsAll; ++i) {
        const DWORD e = kEventAt + static_cast<DWORD>(i) * 124;
        Noise(f, e, 124);
        Put<s16>(f, e, static_cast<s16>(f.Rnd(0, 4) ? i : f.Rnd(-2, 160)));
        Put<u8>(f, e + 2, static_cast<u8>(Choose(f, {0, 1, 1, 1, 2, 2, 3, 4, 4, 5, 26, 30, f.Rnd(0, 40), f.Rnd(0, 255)})));
        Put<u8>(f, e + 3, static_cast<u8>(f.Rnd(0, 7) ? f.Rnd(0, 12) : f.Rnd(0, 255)));
        Put<u16>(f, e + 4, static_cast<u16>(Choose(f, {0x18, 0x18, f.Rnd(0, 30), 0x118})));
        Put<s16>(f, e + 0xc, static_cast<s16>(Choose(f, {f.Rnd(0, 60), f.Rnd(-2000, 2000), static_cast<int>(f.Bits())})));
        Put<s16>(f, e + 0x14, static_cast<s16>(f.Rnd(0, 7) ? f.Rnd(0, 9) : f.Rnd(-600, 600)));
        Put<s16>(f, e + 0x1c, static_cast<s16>(f.Rnd(0, 7) ? f.Rnd(-2, 24) : f.Rnd(-600, 600)));
        Put<u32>(f, e + 0x28, f.Rnd(0, 2) ? static_cast<u32>(Choose(f, {0, 0, 1, 4, 5, 0x40, 0x100, 0x20000, 0x20001}))
                                          : f.Bits() & 0x0003ffffu);
        Put<s16>(f, e + 0x2c, static_cast<s16>(f.Rnd(0, 7) ? f.Rnd(-2, 40) : f.Rnd(-600, 600)));
        Put<s16>(f, e + 0x2e, static_cast<s16>(f.Rnd(0, 7) ? f.Rnd(-2, 40) : f.Rnd(-600, 600)));
        Put<s16>(f, e + 0x30, static_cast<s16>(Choose(f, {0, 1, 2, 9, 10, 11, 0x100, 0x101, 0x10a})));
        Put<u8>(f, e + 0x32, static_cast<u8>(Choose(f, {0, 1, 9})));
        Put<s16>(f, e + 0x58, static_cast<s16>(f.Rnd(0, 7) ? f.Rnd(-2, 24) : f.Rnd(-600, 600)));
        Put<u8>(f, e + 0x60, static_cast<u8>(Choose(f, {0, 1, 2, 3, 6, 7, 8, 9, 9, 255})));
    }
    Put<s32>(f, kList, Choose(f, {-1, 0, 1, f.Rnd(1, 150), f.Rnd(1, 150), 139, 150}));
    f.Commit(kList, 4 + 124 * kEventsAll);
    Put<s32>(f, kFilterAt, Choose(f, {-1, -1, 0, 0, f.Rnd(0, 150), 140}));
    f.Commit(kFilterAt, 4);
    Put<u8>(f, 0x91bcb4, static_cast<u8>(Choose(f, {0, 1, 0x40})));
    Put<u8>(f, 0x91bcbb, static_cast<u8>(Choose(f, {0, 1, 0x40})));
    f.Commit(0x91bcb4, 8);
    const int first = Choose(f, {-1200, -700, 0, 100});
    Put<s16>(f, 0x902928, static_cast<s16>(first));
    f.Commit(0x902928, 2);
    Put<s32>(f, kDateYear, first + f.Rnd(0, 9));
    Put<s32>(f, kDateYear + 4, Choose(f, {f.Rnd(0, 11), f.Rnd(0, 11), f.Rnd(0, 11), -2, 0x105}));
    f.Commit(kDateYear, 8);
    for (int kind = 0; kind < 40; ++kind) { // the table's kinds; what follows it stays the exe's
        if (f.Rnd(0, 2) == 0) {
            Put<u8>(f, 0x632710 + static_cast<DWORD>(kind) * 20, static_cast<u8>(Choose(f, {0, 1, 0x80})));
            Put<u8>(f, 0x632711 + static_cast<DWORD>(kind) * 20, static_cast<u8>(Choose(f, {0, 0, 1, 0x80})));
        }
    }
    f.Commit(0x632710, 40 * 20);
    for (int i = 0; i < kCompaniesAll; ++i) {
        Put<s16>(f, kCompanyAt + static_cast<DWORD>(i) * 0x9c + 0x78, static_cast<s16>(EventNumber(f)));
    }
    f.Commit(kCompanyAt, 0x9c * kCompaniesAll);
    for (DWORD i = 0; i < 6; ++i) {
        Put<s32>(f, kGoalAt + i * 76, Choose(f, {EventNumber(f), f.Rnd(-2, 23), f.Rnd(0, 21), BySize(f)}));
    }
    f.Commit(kGoalAt, 76 * 6 - 4);
}

void Cities(Feed &f)
{
    for (int i = 0; i < kCitiesAll; ++i) {
        const DWORD c = kCityAt + static_cast<DWORD>(i) * 572;
        Noise(f, c, 572);
        Put<u8>(f, c, static_cast<u8>(f.Rnd(0, 3) != 0));
        Put<u8>(f, c + 2, static_cast<u8>(Choose(f, {0, 1, 2, 3, 4, 5, 6, 7, 8, f.Rnd(9, 255)})));
        Put<u8>(f, c + 5, static_cast<u8>(Choose(f, {0, 1, 1, 0x80})));
        Put<s32>(f, c + 0xd4, Choose(f, {0, 1, 2, 3, 0x101, 0x102}));
        Put<s32>(f, c + 0x170, Choose(f, {0, 1, 1, 1, 0x100, -1}));
        Put<u8>(f, c + 0x174, static_cast<u8>(Choose(f, {0, 0, 4, 0xfb, 0xff})));
        for (DWORD k = 0; k < 36; ++k) { // the lists +0xa8 .. +0xcb, many of them goods
            Put<u8>(f, c + 0xa8 + k, static_cast<u8>(Choose(f, {0, f.Rnd(1, 24), f.Rnd(1, 24), f.Rnd(0, 255)})));
        }
        for (DWORD k = 0; k < 4; ++k) {
            Put<s32>(f, c + 0x1e8 + k * 4, Choose(f, {f.Rnd(0, 60), f.Rnd(-900, 900), BySize(f)}));
        }
    }
    f.Commit(kCityAt, 572 * kCitiesAll);
    for (int i = 0; i < kObjectsAll; ++i) {
        const DWORD o = kObjectAt + static_cast<DWORD>(i) * 72;
        Noise(f, o, 72);
        Put<u8>(f, o, static_cast<u8>(Choose(f, {0, 1, 1, 1, 1, 2})));
        Put<u8>(f, o + 0x18, static_cast<u8>(Choose(f, {f.Rnd(0, 21), f.Rnd(0, 21), f.Rnd(0, 21), 22, 255})));
    }
    f.Commit(kObjectAt, 72 * kObjectsAll);
    for (int i = 0; i < kRoutesAll; ++i) {
        const DWORD r = kRouteAt + static_cast<DWORD>(i) * 324;
        Put<u8>(f, r, static_cast<u8>(Choose(f, {f.Rnd(0, 255), f.Rnd(0, 20), 100})));
        Put<s32>(f, r + 0x134, Choose(f, {f.Rnd(0, 900), f.Rnd(-900, 900), BySize(f)}));
    }
    f.Commit(kRouteAt, 324 * kRoutesAll);
}

void Adventure(Feed &f)
{
    for (DWORD i = 0; i < 24; ++i) {
        Put<s32>(f, kAdventureAt + i * 4, Choose(f, {-1, f.Rnd(0, 13), f.Rnd(0, 13), Choose(f, {1, 5, 9, 11}), f.Rnd(-3, 30)}));
    }
    Put<s32>(f, kAdventureAt + 96, Choose(f, {-1, f.Rnd(0, 15), f.Rnd(0, 15), f.Rnd(-3, 20)}));
    f.Commit(kAdventureAt, 300);
    Put<s32>(f, 0x665df0, Choose(f, {0, 0, 0, 1, 2, -1}));
    f.Commit(0x665df0, 4);
    for (int i = 0; i < 18; ++i) {
        Put<s32>(f, kMonsterAt + static_cast<DWORD>(i) * 32, Choose(f, {i, i, 1, 10, 17, 18, -1}));
    }
    f.Commit(kMonsterAt, 32 * 18);
    // The buildings: a few types these functions ask for, others at random.
    for (int b = 1; b < kBuildingsAll; ++b) {
        Put<u8>(f, BuildingField(b, 0), static_cast<u8>(Choose(f, {0, 1, 1, 1, 1, 2, 0x80})));
        Put<s16>(f, BuildingField(b, 0x10), static_cast<s16>(Choose(f, {0x23, 0x24, 0xd9, 0xd6, 0x1f, 0x20, 0x21, 0x7d,
                                                                        0x22, 0x25, f.Rnd(0, 250), f.Rnd(-3, 600)})));
        Put<s16>(f, BuildingField(b, 0x12), static_cast<s16>(f.Rnd(0, 12)));
        Put<s32>(f, BuildingField(b, 0xc), f.Rnd(229, 51754));
        Put<s16>(f, BuildingField(b, 0x2a), static_cast<s16>(f.Rnd(0, 1) ? f.Rnd(0, 9) : f.Rnd(0, 1999)));
        Put<u8>(f, BuildingField(b, 0x32), static_cast<u8>(f.Rnd(0, 1)));
        Put<s16>(f, BuildingField(b, 0x40), static_cast<s16>(Choose(f, {0, f.Rnd(0, 900), static_cast<int>(f.Bits())})));
        Put<u8>(f, BuildingField(b, 0xab), static_cast<u8>(Choose(f, {0, 1, 0x80})));
        Put<u16>(f, BuildingField(b, 0xb6), static_cast<u16>(Choose(f, {0, 1, 0x50, 0x51, 0x100, 0x7f00,
                                                                        static_cast<int>(f.Bits() & 0xffff)})));
        Put<u8>(f, BuildingField(b, 0xda), static_cast<u8>(Choose(f, {0, 1, 0x80})));
    }
    for (int i = 0; i < kGodsAll; ++i) {
        // The sanctuary's type is 0x54 plus the god's number (god 1's may be 0x62), by 0x4e8b40.
        const DWORD g = kGodAt + static_cast<DWORD>(i) * 52;
        const int b = Choose(f, {0, f.Rnd(1, 3999), f.Rnd(1, 3999), 256, 3840});
        Put<u8>(f, g, static_cast<u8>(Choose(f, {0, 0, 0, 1, 0x80})));
        Put<u8>(f, g + 1, static_cast<u8>(Choose(f, {1, 1, 1, 0, 2})));
        Put<s32>(f, g + 8, b);
        Put<s32>(f, g + 0x14, f.Rnd(0, 9) ? i : f.Rnd(-1, 14));
        Put<u8>(f, g + 0x21, static_cast<u8>(Choose(f, {0, 1, 0x80})));
        if (b && f.Rnd(0, 4)) {
            Put<s16>(f, BuildingField(b, 0x10), static_cast<s16>(i == 1 && f.Rnd(0, 1) ? 0x62 : 0x54 + i));
            Put<u8>(f, BuildingField(b, 0), static_cast<u8>(f.Rnd(0, 5) != 0));
        }
    }
    for (int god : {3, 8, 9, 10, 12}) { // the sanctuaries class_cost and goods_god_wait ask about: there, or not
        const DWORD g = kGodAt + static_cast<DWORD>(god) * 52;
        const int kind = f.Rnd(0, 3);
        if (kind == 0) {
            Put<s32>(f, g + 8, 0);
        }
        else if (kind < 3) {
            const int b = f.Rnd(1, 3999);
            Put<s32>(f, g + 8, b);
            Put<s32>(f, g + 0x14, god);
            Put<s16>(f, BuildingField(b, 0x10), static_cast<s16>(0x54 + god));
            Put<u8>(f, BuildingField(b, 0), 1);
            Put<u8>(f, BuildingField(b, 0x32), static_cast<u8>(Choose(f, {0, 1, 0x80})));
            Put<u8>(f, BuildingField(b, 0xda), static_cast<u8>(Choose(f, {0, 0, 1, 0x80})));
        }
    }
    f.Commit(kGodAt, 52 * kGodsAll);
    for (DWORD i = 0; i < 6; ++i) {
        Put<s32>(f, 0x7829bc + i * 4, Choose(f, {0, f.Rnd(0, 60), f.Rnd(0, 60), f.Rnd(-900, 900), BySize(f)}));
    }
    f.Commit(0x7829bc, 24);
    for (DWORD i = 0; i < 3; ++i) {
        Put<s32>(f, 0x91ea74 + i * 4, Choose(f, {f.Rnd(-9, 9), f.Rnd(0, 90000), f.Rnd(0, 90000), BySize(f)}));
    }
    f.Commit(0x91ea74, 12);
    for (int i = -1; i < 8; ++i) { // the record before the first is the menu's hero 0
        const DWORD h = kHeroAt + static_cast<DWORD>(i) * 28;
        const int b = Choose(f, {0, f.Rnd(1, 3999), f.Rnd(1, 3999), f.Rnd(1, 3999)});
        Put<s32>(f, h + 4, b);
        Put<s32>(f, h + 8, f.Rnd(0, 5) ? (i < 0 ? 0 : i) : f.Rnd(-1, 9));
        Put<u8>(f, h + 12, static_cast<u8>(f.Rnd(0, 2)));
        if (b && f.Rnd(0, 3)) {
            Put<s16>(f, BuildingField(b, 0x10), 0x7d);
            Put<s16>(f, BuildingField(b, 0x12), static_cast<s16>(Get<s32>(f, h + 8)));
        }
    }
    f.Commit(kBuildingAt, 0x118 * kBuildingsAll);
    f.Commit(kHeroAt - 28, 28 * 9);
    Put<s32>(f, 0x91ebf8, Choose(f, {0, 1, 40, 400, 3999}));
    f.Commit(0x91ebf8, 4);
    for (DWORD a : {0xfe931eu, 0xfe9326u, 0xfe9328u}) {
        Put<u16>(f, a, static_cast<u16>(Choose(f, {0, 0, 0, 1, 0x100})));
    }
    f.Commit(0xfe931e, 12);
    for (DWORD t : {0x23u, 0x24u, 0xd9u}) {
        Put<u8>(f, 0xef60b0 + t, static_cast<u8>(Choose(f, {0, 0, 0, 1, 0x80})));
    }
    f.Commit(0xef60b0, 0x100);
    for (int i = 0; i < kFiguresAll; ++i) {
        Put<s16>(f, kFigureAt + static_cast<DWORD>(i) * 0x184 + 0x52, static_cast<s16>(f.Rnd(0, 3999)));
    }
    f.Commit(kFigureAt, 0x184 * kFiguresAll);
    Put<s32>(f, 0xfeb084, Choose(f, {0, f.Rnd(0, 9), f.Rnd(-3, 900), BySize(f)}));
    f.Commit(0xfeb084, 4);
    Put<s32>(f, 0xfeb3e8, Choose(f, {0, f.Rnd(0, 9), f.Rnd(-3, 900)}));
    Put<s32>(f, 0xfeb3ec, Choose(f, {0, 0, f.Rnd(0, 9), f.Rnd(-3, 900)}));
    f.Commit(0xfeb3e8, 8);
    for (DWORD i = 0; i < 13 * 8; ++i) { // the rows the buildings above name
        if (f.Rnd(0, 1)) {
            Put<s32>(f, kTrackAt + i * 4, Choose(f, {0, f.Rnd(-3, 3), f.Rnd(-700, 700)}));
        }
    }
    f.Commit(kTrackAt, 13 * 32);
    for (DWORD t = 0; t <= 250; ++t) { // what building_cost gives for (type, 5); the exe's own table is empty
        Put<s32>(f, 0x782f70 + (t * 10 + 5) * 4, Choose(f, {0, 1, 40, f.Rnd(1, 900), -7}));
    }
    f.Commit(0x782f70, 251 * 40);
}

void Menu(Feed &f)
{
    f.Reset(); // the exe's own rows
    Cities(f);
    Adventure(f);
    Put<u16>(f, 0x902d44, static_cast<u16>(f.Rnd(0, 3) != 0)); // whether the foreign cities are asked for at all
    f.Commit(0x902d44, 2);
    for (DWORD i = 0; i < 0x60; ++i) {
        Put<u8>(f, 0x665cc8 + i, static_cast<u8>(f.Rnd(0, 7) ? 0 : Choose(f, {1, 0x80})));
    }
    f.Commit(0x665cc8, 0x60);
    for (int c = 0; c < kMenuAll; ++c) {
        for (int i = 0; i < 75; ++i) {
            const DWORD off = static_cast<DWORD>(c * 75 + i) * 4;
            Put<s32>(f, kMenuCountAt + off, f.Rnd(0, 5) ? 0 : f.Rnd(1, 900));
        }
        // Some rows of other contents: short ones, and ones without a 0 (the loop then ends by its count). The rows
        // of cities, sanctuaries and heroes keep numbers that stay in their records, and the cities' row (0xb) keeps
        // a 0: after a whole row the original's eax is foreign_city_chk's, of which only al is its own (the exe's row
        // ends after 30 places, and no instruction of the exe writes the table).
        if (f.Rnd(0, 2) == 0) {
            const int n = c == 0xb ? Choose(f, {1, 4, 20, 74}) : Choose(f, {1, 4, 20, 74, 75, 75});
            for (int i = 0; i < 75; ++i) {
                const DWORD off = static_cast<DWORD>(c * 75 + i) * 4;
                const int v = c == 0x17 ? f.Rnd(1, 8) : c == 0x16 ? f.Rnd(1, 80) : c == 0xb ? f.Rnd(1, 30)
                                                                                 : f.Rnd(1, f.Rnd(0, 1) ? 25 : 210);
                Put<s32>(f, kMenuAt + off, i < n ? v : 0);
            }
        }
    }
    f.Commit(kMenuCountAt, 300 * kMenuAll);
    f.Commit(kMenuAt, 300 * kMenuAll);
}

bool NeedsAdventure(QueryInput w)
{
    return w >= kQueryAdventure;
}
void RandomState(Feed &f, QueryInput w)
{
    if (w == kQueryMenu) {
        Menu(f);
    }
    else if (NeedsAdventure(w)) {
        Adventure(f);
    }
    else {
        Events(f);
        Cities(f);
    }
}

// The number whose event's address, 0x9173f4 + 124 times it, is 0 in 32 bits: 124 * n = -0x9173f4.
s32 WrappingNumber()
{
    u32 inverse = 1; // of 31 modulo 2^30 (the address is a multiple of 4)
    for (int i = 0; i < 5; ++i) {
        inverse *= 2u - 31u * inverse;
    }
    return static_cast<s32>(((0u - kEventAt) / 4u * inverse) & 0x3fffffffu);
}

Input Make(Feed &f, QueryInput w)
{
    Input in;
    in.self = kNoThis;
    const auto object = [&f](DWORD base, DWORD size, int n) {
        return static_cast<u32>(base + static_cast<DWORD>(Index(f, n)) * size);
    };
    const auto flag = [&f] { return Choose(f, {0, 0, 1, 255, 0x100, BySize(f)}); };
    const auto building = [&f] { return Choose(f, {f.Rnd(1, 40), Index(f, kBuildingsAll), Index(f, kBuildingsAll)}); };
    switch (w) {
    case kQueryEvent: in.self = object(kEventAt, 124, kEventsAll); break;
    case kQueryEventNumber:
        in.self = object(kEventAt, 124, kEventsAll);
        in.args[0] = Choose(f, {EventNumber(f), EventNumber(f), Get<s16>(f, in.self), BySize(f)});
        break;
    case kQueryEventFlag:
        in.self = object(kEventAt, 124, kEventsAll);
        in.args[0] = flag();
        break;
    case kQueryEventGood:
        in.self = object(kEventAt, 124, kEventsAll);
        in.args[0] = Choose(f, {f.Rnd(0, 40), 0x13, 0x17, 0x18, BySize(f)});
        break;
    case kQueryNumber: in.args[0] = Choose(f, {EventNumber(f), EventNumber(f), BySize(f)}); break;
    case kQueryListNumber:
        in.self = kList;
        in.args[0] = Choose(f, {EventNumber(f), EventNumber(f), EventNumber(f), BySize(f)});
        break;
    case kQueryListMessage:
        in.self = kList;
        f.Buffers(in);
        break;
    case kQueryCompany: in.args[0] = Choose(f, {Index(f, kCompaniesAll), Index(f, kCompaniesAll), f.Rnd(-2, 120)}); break;
    case kQueryCity: in.self = object(kCityAt, 572, kCitiesAll); break;
    case kQueryCityGood:
        in.self = object(kCityAt, 572, kCitiesAll);
        in.args[0] = Choose(f, {f.Rnd(0, 40), Get<u8>(f, in.self + 0xa8 + static_cast<DWORD>(f.Rnd(0, 35))), f.Rnd(-2, 300),
                                BySize(f)});
        break;
    case kQueryMapValue: {
        const int o = Index(f, kObjectsAll);
        const int c = Get<u8>(f, kObjectAt + static_cast<DWORD>(o) * 72 + 0x18) % kCitiesAll;
        in.args[0] = o;
        in.args[1] = Choose(f, {f.Rnd(0, 40), Get<u8>(f, kCityAt + static_cast<DWORD>(c) * 572 + 0xa8 +
                                                             static_cast<DWORD>(f.Rnd(0, 35))),
                                f.Rnd(-2, 300), BySize(f)});
        break;
    }
    case kQueryMapObject: in.self = object(kObjectAt, 72, kObjectsAll); break;
    case kQueryGoal: in.self = object(kGoalAt, 76, 6); break;
    case kQueryRoute: in.self = object(kRouteAt, 324, kRoutesAll); break;
    case kQueryAdventure:
        in.self = kAdventureAt;
        in.args[0] = Choose(f, {f.Rnd(-2, 12), f.Rnd(0, 8), f.Rnd(-2, 30), BySize(f)});
        break;
    case kQueryPlain: in.args[0] = Choose(f, {f.Rnd(-2, 30), f.Rnd(0, 16), BySize(f)}); break;
    case kQueryHero: in.self = object(kHeroAt, 28, 8); break;
    case kQueryMonster: in.self = object(kMonsterAt, 32, 18); break;
    case kQueryMenu: in.args[0] = Choose(f, {Index(f, kMenuAll), Index(f, kMenuAll), 0xb, 0x16, 0x17}); break;
    case kQueryFlag: in.args[0] = flag(); break;
    case kQueryTile: {
        const int b = building();
        const DWORD row = kTrackAt + static_cast<DWORD>(Get<s16>(f, BuildingField(b, 0x12))) * 32;
        const bool known = Get<s16>(f, BuildingField(b, 0x12)) >= 0 && Get<s16>(f, BuildingField(b, 0x12)) < 13;
        const int off = known ? Get<s32>(f, row + static_cast<DWORD>(f.Rnd(0, 7)) * 4) : 0;
        in.args[0] = Choose(f, {Get<s32>(f, BuildingField(b, 0xc)) + off, Get<s32>(f, BuildingField(b, 0xc)) + off,
                                Index(f, 51984), BySize(f)});
        in.args[1] = b;
        break;
    }
    case kQueryType: in.args[0] = Choose(f, {f.Rnd(0x50, 0x66), f.Rnd(-2, 400), BySize(f)}); break;
    case kQueryBuilding: in.args[0] = building(); break;
    case kQueryBuildingFlag:
        in.args[0] = building();
        in.args[1] = flag();
        break;
    case kQueryFigureFirst: {
        // Often a building that names a figure, asked for from a little before it.
        const int b = building();
        const int worker = Get<s16>(f, BuildingField(b, 0x2a));
        const bool close = f.Rnd(0, 1) && worker >= 0 && worker < kFiguresAll;
        in.args[0] = close ? worker : Index(f, kFiguresAll);
        in.args[1] = close ? (b > 3 ? b - f.Rnd(0, 3) : 1) : Index(f, kBuildingsAll);
        break;
    }
    case kQueryGod: in.self = object(kGodAt, 52, kGodsAll); break;
    case kQueryEstimate: in.args[0] = Choose(f, {f.Rnd(-1, 5), f.Rnd(0, 3), BySize(f)}); break;
    case kQueryGood: in.args[0] = Choose(f, {f.Rnd(-2, 40), f.Rnd(8, 21), Choose(f, {8, 10, 12, 13, 20, 21}), BySize(f)}); break;
    }
    return in;
}

} // namespace

void QueryMessageFill(Feed &f, DWORD address, DWORD size)
{
    Noise(f, address, size);
    Put<s16>(f, address + 0x28, static_cast<s16>(EventNumber(f)));
}

void QuerySynthetic(Feed &f, QueryInput w)
{
    const int states = w == kQueryMenu || w >= kQueryGod ? 24 : 12, each = w == kQueryMenu ? 120 : 700;
    for (int s = 0; s < states * f.Scale(); ++s) {
        RandomState(f, w);
        for (int i = 0; i < each; ++i) {
            if (!f.Compare(Make(f, w))) {
                return;
            }
        }
        // A number so large that its event's address wraps around to 0: only with that many events in use.
        if (w == kQueryListNumber || w == kQueryGoal) {
            Put<s32>(f, kList, 0x7fffffff);
            f.Commit(kList, 4);
            Put<s32>(f, kFilterAt, 0);
            f.Commit(kFilterAt, 4);
            Put<s32>(f, kGoalAt, WrappingNumber());
            f.Commit(kGoalAt, 4);
            Input in;
            in.self = w == kQueryGoal ? kGoalAt : kList;
            in.args[0] = WrappingNumber();
            if (!f.Compare(in)) {
                return;
            }
        }
    }
}

void QueryReal(Feed &f, QueryInput w)
{
    for (int i = 0; i < 1000 * f.Scale(); ++i) {
        if (!f.Compare(Make(f, w))) {
            return;
        }
    }
}

} // namespace zeus::reimpl::offline
