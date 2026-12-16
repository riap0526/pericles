// Offline test of games/zeus/reimpl/adventure_queries: our queries of the adventure's gods, monsters and heroes, the
// heroes' halls, the building menu, orchards and a few others against what the disassembly of Zeus.exe 2.1.4.0 says
// they do (test_query_harness.h). The test writes the game's addresses as literals of its own. This checks our code
// against our reading of the original; that it is the same as the original is shown by the comparison with the
// exe's own code and in the game.
#include "games/zeus/reimpl/adventure_queries.h"

#include "games/zeus/reimpl/test_query_harness.h"

#include <map>

namespace {

using namespace query_test;
namespace zr = zeus::reimpl;

constexpr u32 kLitAdventure = 0xffa450, kLitHeroes = 0xf0e4e8, kLitMonsters = 0xfe43f0, kLitMenu = 0x5f27d8;
constexpr u32 kLitMenuCounts = 0x787178, kLitTrack = 0x642388;
u32 B(int building, u32 field) { return 0x92e658 + static_cast<u32>(building) * 0x118 + field; }
u32 Fig(int figure, u32 field) { return 0xdbd788 + static_cast<u32>(figure) * 0x184 + field; }
u32 Hero(int i) { return kLitHeroes + static_cast<u32>(i) * 28; }
u32 GodRecord(int i) { return 0xef5dd8 + static_cast<u32>(i) * 52; }

// --- the models (the second way: the original's tables as data)

int Lookup(const std::map<int, int> &t, int k, int other)
{
    const auto it = t.find(k);
    return it == t.end() ? other : it->second;
}
const std::map<int, int> kHostile = {{0, 3}, {1, 1}, {2, 5}, {3, 10}, {4, 6}, {5, 7}, {6, 9},
                                     {7, 4}, {8, 0}, {9, 8}, {10, 11}, {11, 2}, {12, 12}, {13, 13}};
const std::map<int, int> kFriendly = {{1, 1}, {5, 7}, {9, 8}, {11, 2}};
const std::map<int, int> kHeroOf = {{0, 1}, {1, 4}, {2, 1}, {3, 3}, {4, 5}, {5, 4}, {6, 5}, {7, 2},
                                    {8, 2}, {9, 0}, {10, 3}, {11, 0}, {12, 6}, {13, 7}, {14, 6}, {15, 7}};

int MGodAt(u32 s, int i, int) { return Rd<s32>(s + static_cast<u32>(i) * 4); }
int __thiscall FGodAt(void *s, int i)
{
    g_calls.push_back({0x586b30, Where(s), i, 0});
    return MGodAt(Where(s), i, 0);
}
int MHostile(u32, int god, int) { return Lookup(kHostile, god, -1); }
int __thiscall FHostile(void *s, int god)
{
    g_calls.push_back({0x586c90, Where(s), god, 0});
    return MHostile(0, god, 0);
}
int MFriendly(u32, int god, int) { return Lookup(kFriendly, god, -1); }
int __thiscall FFriendly(void *s, int god)
{
    g_calls.push_back({0x586d50, Where(s), god, 0});
    return MFriendly(0, god, 0);
}
int MHeroOf(u32, int monster, int) { return Lookup(kHeroOf, monster, -1); }
int __thiscall FHeroOf(void *s, int monster)
{
    g_calls.push_back({0x586db0, Where(s), monster, 0});
    return MHeroOf(0, monster, 0);
}
int MMonsterAt(u32 s, int place, int)
{
    if (place == 0 || place == 1) {
        return FHostile(Self(s), FGodAt(Self(s), place));
    }
    if (place == 2) {
        return Rd<s32>(s + 96);
    }
    return place >= 3 && place <= 8 ? FFriendly(Self(s), FGodAt(Self(s), place + 9)) : -1;
}
int __thiscall FMonsterAt(void *s, int place)
{
    g_calls.push_back({0x586b40, Where(s), place, 0});
    return MMonsterAt(Where(s), place, 0);
}
int MHeroAt(u32 s, int place, int)
{
    if (place == 2) {
        return FHeroOf(Self(s), Rd<s32>(s + 96));
    }
    return place == 0 || place == 1 ? FHeroOf(Self(s), FHostile(Self(s), FGodAt(Self(s), place))) : -1;
}
int __thiscall FHeroAt(void *s, int place)
{
    g_calls.push_back({0x586c40, Where(s), place, 0});
    return MHeroAt(Where(s), place, 0);
}
int MGodSlot(u32 s, int god, int)
{
    int found = -1;
    for (int i = 23; i >= 0; --i) {
        found = Rd<s32>(s + static_cast<u32>(i) * 4) == god ? i : found;
    }
    return found;
}
int MMonsterSlot(u32 s, int monster, int)
{
    for (int i = 0; i <= 8; ++i) {
        if (FMonsterAt(Self(s), i) == monster) {
            return i;
        }
    }
    return -1;
}
int __thiscall FMonsterSlot(void *s, int monster)
{
    g_calls.push_back({0x586e70, Where(s), monster, 0});
    return MMonsterSlot(Where(s), monster, 0);
}
int MHeroSlot(u32 s, int hero, int)
{
    for (int i = 0; i <= 2; ++i) {
        if (FHeroAt(Self(s), i) == hero) {
            return i;
        }
    }
    return -1;
}
int __thiscall FHeroSlot(void *s, int hero)
{
    g_calls.push_back({0x586ea0, Where(s), hero, 0});
    return MHeroSlot(Where(s), hero, 0);
}
int MMonsterFriendly(u32 s, int monster, int)
{
    const int place = FMonsterSlot(Self(s), monster);
    return place < 0 ? static_cast<int>(0xffffff00u) : place >= 3;
}
int MSide(u32, int place, int)
{
    if (place < 0 || place > 23) {
        return 2;
    }
    return place / 4 == 0 || (place >= 12 && place < 18);
}
int MHall(u32 h, int, int)
{
    const s32 b = Rd<s32>(h + 4);
    return b != 0 && Rd<u16>(B(b, 16)) == 125 && Rd<s16>(B(b, 18)) == Rd<s32>(h + 8) && Rd<u8>(B(b, 0)) ? b : 0;
}
int __thiscall FHall(void *s)
{
    g_calls.push_back({0x4fa5d0, Where(s), 0, 0});
    return MHall(Where(s), 0, 0);
}
int MCanBuild(u32 h, int, int)
{
    if (Rd<s32>(0x665df0) == 1) {
        return 1;
    }
    const int place = FHeroSlot(Self(kLitAdventure), Rd<s32>(h + 8));
    if (place < 0 || Rd<u8>(h + 12) == 0) {
        return place < 0 ? static_cast<int>(0xffffff00u) : 0;
    }
    const u32 hall = static_cast<u32>(FHall(Self(h)));
    return static_cast<int>(AlIn(hall, hall == 0));
}
int __thiscall FCanBuild(void *s)
{
    g_calls.push_back({0x4fa620, Where(s), 0, 0});
    return MCanBuild(Where(s), 0, 0);
}
int g_cityFree[40] = {}; // foreign_city_chk's answers (al), by its argument
int __cdecl FCityCheck(int v)
{
    g_calls.push_back({0x5b9410, 0, v, 0});
    return 0x5a5a5a00 | (v >= 0 && v < 40 ? g_cityFree[v] : 0);
}
int __cdecl FCategory(int type)
{
    g_calls.push_back({0x403f00, 0, type, 0});
    return type % 3 == 0 ? -1 : type % 7 == 5 ? 0x1ff : type % 7; // 0x1ff: only its low byte is -1's
}
int MMenu(u32, int category, int)
{
    bool found = false;
    u32 last = 0;
    for (int i = 0; i < 75; ++i) {
        const u32 off = static_cast<u32>(category * 75 + i) * 4;
        const s32 item = Rd<s32>(kLitMenu + off);
        last = static_cast<u32>(item);
        if (item == 0) {
            break;
        }
        bool one = false;
        if (category == 22) {
            one = !found && Rd<u8>(0x665cc8 + static_cast<u32>(item)) != 0;
        }
        else if (category == 23) {
            if (!found) {
                last = static_cast<u32>(FCanBuild(Self(Hero(item - 1))));
                one = (last & 0xff) != 0;
            }
        }
        else if (category == 11) {
            if (!found) {
                last = static_cast<u32>(FCityCheck(item - 1));
                one = (last & 0xff) != 0;
            }
        }
        else {
            last = static_cast<u32>(FCategory(item));
            if (last == 0xffffffffu && !found) {
                last = Rd<u32>(kLitMenuCounts + off);
                one = last != 0;
            }
        }
        found = found || one;
    }
    return static_cast<int>(AlIn(last, found));
}
int MEnemies(u32, int which, int)
{
    const s32 b = Rd<s32>(0xfeb3e8), c = Rd<s32>(0xfeb3ec);
    const s32 others = static_cast<s32>(Rd<u32>(0xfeb084) - static_cast<u32>(b) - static_cast<u32>(c));
    const s32 v = (which & 0xff) ? (c > 0 ? c : b) : others;
    return static_cast<int>(AlIn(static_cast<u32>(v), v > 0));
}
int MTrack(u32, int tile, int building)
{
    const s32 want = static_cast<s32>(static_cast<u32>(tile) - Rd<u32>(B(building, 12)));
    for (u32 i = 0; i < 8; ++i) {
        const s32 v = Rd<s32>(kLitTrack + static_cast<u32>(Rd<s16>(B(building, 18))) * 32 + i * 4);
        if (v && v == want) {
            return 1;
        }
    }
    return 0;
}
int MTypeGod(u32, int type, int) { return type == 0x62 ? 1 : type >= 0x54 && type <= 0x61 ? type - 0x54 : -1; }
int MOnLand(u32 m, int, int)
{
    const u32 kind = Rd<u32>(m);
    return static_cast<int>(AlIn(kind, kind != 1 && kind != 10));
}
int MIsTree(u32, int b, int)
{
    const s32 t = Rd<s16>(B(b, 16));
    return static_cast<int>(AlIn(static_cast<u32>(t), t == 35 || t == 36 || t == 217));
}
int __thiscall FIsTree(void *s, int b)
{
    g_calls.push_back({0x4a96e0, Where(s), b, 0});
    return MIsTree(0, b, 0);
}
int MTree(u32, int b, int whole)
{
    const int age = Rd<u8>(B(b, 0xb6));
    return (whole & 0xff) || age > 80 ? 19 : age ? 8 : 0;
}
int __thiscall FTree(void *s, int b, int whole)
{
    g_calls.push_back({0x4aa780, Where(s), b, whole});
    return MTree(0, b, whole);
}
int g_cost[8] = {}; // building_cost's answers, by type
int __cdecl FCost(int type, int kind)
{
    g_calls.push_back({0x433d50, 0, type, kind});
    return g_cost[static_cast<u32>(type) % 8];
}
int MYield(u32 s, int b, int whole)
{
    if (FIsTree(Self(s), b) & 0xff) {
        return FTree(Self(s), b, whole);
    }
    s32 share = 100;
    if ((whole & 0xff) == 0) {
        const s32 cost = FCost(Rd<s16>(B(b, 16)), 5);
        share = cost ? Rd<s16>(B(b, 0x40)) * 100 / cost : 0;
    }
    return share * 10 / 100 * (Rd<u8>(B(b, 0xab)) ? 2 : 1);
}
int MFind(u32, int figure, int first)
{
    const int type = Rd<u16>(B(Rd<s16>(Fig(figure, 0x5a)), 16));
    for (s32 i = first; i <= Rd<s32>(0x91ebf8); ++i) {
        const int t = Rd<u16>(B(i, 16));
        const bool kind = type == 214 ? t == 217 && !Rd<u16>(0xfe931e)
                                      : (t == 35 && !Rd<u16>(0xfe9326)) || (t == 36 && !Rd<u16>(0xfe9328));
        if (kind && Rd<u8>(B(i, 0)) == 1 && !Rd<u8>(0xef60b0 + static_cast<u32>(t)) && Rd<s16>(B(i, 0x2a)) == figure) {
            return i;
        }
    }
    return 0;
}
int MField(u32, int b, int)
{
    const s32 t = Rd<s16>(B(b, 16));
    return static_cast<int>(AlIn(static_cast<u32>(t - 31), t >= 31 && t <= 33));
}

int g_sanctuary[14] = {}; // god_sanctuary_get's answers, by god
int __thiscall FSanctuary(void *s)
{
    g_calls.push_back({0x4e8bf0, Where(s), 0, 0});
    return g_sanctuary[(Where(s) - 0xef5dd8) / 52 % 14];
}
int g_active = 0; // god_sanctuary_active's answer (al)
int __thiscall FActive(void *s)
{
    g_calls.push_back({0x4e9440, Where(s), 0, 0});
    return static_cast<int>(AlIn(0x5a5a5a00, static_cast<u32>(g_active)));
}
int MCanBuildSanctuary(u32 god, int, int)
{
    if (Rd<u8>(god + 1) != 1 || Rd<u8>(god) != 0) {
        return 0;
    }
    return FSanctuary(Self(god)) == 0 && Rd<u8>(god + 0x21) != 0;
}
int MEstimate(u32, int which, int)
{
    const auto v = [](u32 at) { return static_cast<s64>(Rd<s32>(at)); };
    const auto wrap = [](s64 x) { return static_cast<s64>(static_cast<s32>(static_cast<u32>(x))); };
    const s64 first = v(0x91ea74) / 4 + v(0x7829bc) + v(0x7829cc);
    const s64 second = v(0x91ea78) / 4 + 5 * v(0x7829c8) + v(0x7829c4);
    const s64 third = v(0x91ea7c) / 4 + v(0x7829c0) + v(0x7829d0);
    const s64 extra = (FActive(Self(GodRecord(3))) & 0xff) ? 20 : 0;
    switch (which) {
    case 0: return static_cast<int>(wrap(wrap(first + second + third) / 3 + extra + 4 * v(0x7829c8)));
    case 1: return static_cast<int>(wrap(first + extra));
    case 2: return static_cast<int>(wrap(second + extra));
    case 3: return static_cast<int>(wrap(third + extra));
    default: return 0;
    }
}
int MWaiting(u32, int good, int)
{
    const std::map<int, int> gods = {{8, 12}, {10, 9}, {12, 10}, {21, 10}, {13, 8}, {20, 8}};
    const int god = Lookup(gods, good, -1);
    if (god < 0) {
        return static_cast<int>(AlIn(static_cast<u32>(good - 8), 0));
    }
    const int b = FSanctuary(Self(GodRecord(god)));
    if (b == 0) {
        return 0;
    }
    return static_cast<int>(AlIn(static_cast<u32>(god == 8 ? b * 35 : b), Rd<u8>(B(b, 0xda)) == 0));
}

// --- the functions

template <int(__thiscall *F)(void *)> int Method(u32 s, int, int) { return F(Self(s)); }
template <int(__thiscall *F)(void *, int)> int MethodOne(u32 s, int a, int) { return F(Self(s), a); }
template <int(__thiscall *F)(void *, int, int)> int MethodTwo(u32 s, int a, int b) { return F(Self(s), a, b); }
template <int(__cdecl *F)(int)> int FunctionOne(u32, int a, int) { return F(a); }

constexpr ri::Conv T = ri::Conv::kThiscall, C = ri::Conv::kCdecl;
constexpr ri::Kind P = ri::Kind::kPure, St = ri::Kind::kStateful;
enum Fn {
    kGodAt, kMonsterAt, kHeroAt, kHostileMonster, kFriendlyMonster, kHeroOfMonster, kGodSlot, kMonsterSlot, kHeroSlot,
    kMonsterFriendly, kSide, kHall, kCanBuild, kMenu, kEnemies, kTrack, kTypeGod, kOnLand, kIsTree, kYield, kTree,
    kFind, kField, kCanBuildSanctuary, kEstimate, kWaiting,
};
const std::vector<Entry> kAll = {
    {&zr::kAdventureGodAt, MethodOne<zr::AdventureGodAt>, MGodAt, "adv_god_at", 0x586b30, T, 1, P, ~0u, 0},
    {&zr::kAdventureMonsterAt, MethodOne<zr::AdventureMonsterAt>, MMonsterAt, "adv_monster_at", 0x586b40, T, 1, P, ~0u, 11},
    {&zr::kAdventureHeroAt, MethodOne<zr::AdventureHeroAt>, MHeroAt, "adv_hero_at", 0x586c40, T, 1, P, ~0u, 6},
    {&zr::kGodHostileMonster, MethodOne<zr::GodHostileMonster>, MHostile, "god_hostile_mon", 0x586c90, T, 1, P, ~0u, 16},
    {&zr::kGodFriendlyMonster, MethodOne<zr::GodFriendlyMonster>, MFriendly, "god_friendly_mon", 0x586d50, T, 1, P, ~0u, 7},
    {&zr::kMonsterHero, MethodOne<zr::MonsterHero>, MHeroOf, "monster_hero", 0x586db0, T, 1, P, ~0u, 10},
    {&zr::kAdventureGodSlot, MethodOne<zr::AdventureGodSlot>, MGodSlot, "adv_god_slot", 0x586e50, T, 1, P, ~0u, 4},
    {&zr::kAdventureMonsterSlot, MethodOne<zr::AdventureMonsterSlot>, MMonsterSlot, "adv_monster_slot", 0x586e70, T, 1, P,
     ~0u, 4},
    {&zr::kAdventureHeroSlot, MethodOne<zr::AdventureHeroSlot>, MHeroSlot, "adv_hero_slot", 0x586ea0, T, 1, P, ~0u, 4},
    {&zr::kAdventureMonsterFriendly, MethodOne<zr::AdventureMonsterFriendly>, MMonsterFriendly, "adv_mon_friendly", 0x587020,
     T, 1, P, ~0u, 3},
    {&zr::kAdventureSlotSide, MethodOne<zr::AdventureSlotSide>, MSide, "adv_slot_side", 0x587080, T, 1, P, ~0u, 4},
    {&zr::kHeroHall, Method<zr::HeroHall>, MHall, "hero_hall", 0x4fa5d0, T, 0, P, ~0u, 6},
    {&zr::kHeroCanBuildHall, Method<zr::HeroCanBuildHall>, MCanBuild, "hero_can_build", 0x4fa620, T, 0, P, ~0u, 6},
    {&zr::kBuildMenuHasItem, FunctionOne<zr::BuildMenuHasItem>, MMenu, "menu_has_item", 0x403d40, C, 1, St, ~0u, 28},
    {&zr::kEnemiesPresent, MethodOne<zr::EnemiesPresent>, MEnemies, "enemies_present", 0x4ac7c0, T, 1, P, ~0u, 4},
    {&zr::kTrackTileListed, MethodTwo<zr::TrackTileListed>, MTrack, "track_tile", 0x56f3b0, T, 2, P, ~0u, 6},
    {&zr::kBuildingTypeGod, MethodOne<zr::BuildingTypeGod>, MTypeGod, "type_god", 0x546db0, T, 1, P, ~0u, 16},
    {&zr::kMonsterWalksOnLand, Method<zr::MonsterWalksOnLand>, MOnLand, "monster_on_land", 0x52f190, T, 0, P, ~0u, 4},
    {&zr::kBuildingIsOrchardTree, MethodOne<zr::BuildingIsOrchardTree>, MIsTree, "bld_is_orchard", 0x4a96e0, T, 1, P, ~0u, 6},
    {&zr::kOrchardYieldPercent, MethodTwo<zr::OrchardYieldPercent>, MYield, "orchard_yield", 0x4a9720, T, 2, St, ~0u, 8},
    {&zr::kOrchardTreeYield, MethodTwo<zr::OrchardTreeYield>, MTree, "orchard_tree", 0x4aa780, T, 2, P, ~0u, 4},
    {&zr::kBuildingFindForFigure, MethodTwo<zr::BuildingFindForFigure>, MFind, "bld_for_figure", 0x4aa7d0, T, 2, P, ~0u, 29},
    {&zr::kBuildingIsField, MethodOne<zr::BuildingIsField>, MField, "bld_is_field", 0x4ab100, T, 1, P, ~0u, 4},
    {&zr::kGodCanBuildSanctuary, Method<zr::GodCanBuildSanctuary>, MCanBuildSanctuary, "god_can_build", 0x4e6010, T, 0, St,
     0xff, 6},
    {&zr::kClassCostEstimate, MethodOne<zr::ClassCostEstimate>, MEstimate, "class_cost", 0x565d40, T, 1, St, ~0u, 8},
    {&zr::kGoodsGodWaiting, FunctionOne<zr::GoodsGodWaiting>, MWaiting, "goods_god_wait", 0x5ba890, C, 1, St, ~0u, 23},
};

// As the disassembly gives them: the first eight bytes, the functions called, the memory declared.
const std::vector<Literal> kLiterals = {
    {0x586b30, {0x8b, 0x44, 0x24, 0x04, 0x8b, 0x04, 0x81, 0xc2}, {}, {}},
    {0x586b40, {0x8b, 0x44, 0x24, 0x04, 0x56, 0x83, 0xf8, 0x08}, {0x586b30, 0x586c90, 0x586d50}, {}},
    {0x586c40, {0x8b, 0x44, 0x24, 0x04, 0x56, 0x83, 0xe8, 0x00}, {0x586b30, 0x586c90, 0x586db0}, {}},
    {0x586c90, {0x8b, 0x44, 0x24, 0x04, 0x83, 0xf8, 0x0d, 0x77}, {}, {}},
    {0x586d50, {0x8b, 0x44, 0x24, 0x04, 0x48, 0x83, 0xf8, 0x0a}, {}, {}},
    {0x586db0, {0x8b, 0x44, 0x24, 0x04, 0x83, 0xf8, 0x0f, 0x77}, {}, {}},
    {0x586e50, {0x8b, 0x54, 0x24, 0x04, 0x33, 0xc0, 0x39, 0x11}, {}, {}},
    {0x586e70, {0x53, 0x8b, 0x5c, 0x24, 0x08, 0x56, 0x57, 0x8b}, {0x586b40}, {}},
    {0x586ea0, {0x53, 0x8b, 0x5c, 0x24, 0x08, 0x56, 0x57, 0x8b}, {0x586c40}, {}},
    {0x587020, {0x8b, 0x44, 0x24, 0x04, 0x50, 0xe8, 0x46, 0xfe}, {0x586e70}, {}},
    {0x587080, {0x8b, 0x44, 0x24, 0x04, 0x83, 0xf8, 0x17, 0x77}, {}, {}},
    {0x4fa5d0, {0x8b, 0x51, 0x04, 0x85, 0xd2, 0x75, 0x03, 0x33}, {}, {}},
    {0x4fa620, {0x56, 0x8b, 0xf1, 0x8b, 0x0d, 0xf0, 0x5d, 0x66}, {0x4fa5d0, 0x586ea0}, {}},
    {0x403d40, {0x53, 0x55, 0x56, 0x57, 0x8b, 0x7c, 0x24, 0x14}, {0x403f00, 0x4fa620, 0x5b9410}, {{0x903128, 4}, {0x91ea0c, 4}}},
    {0x4ac7c0, {0x8a, 0x44, 0x24, 0x04, 0x84, 0xc0, 0x74, 0x1b}, {}, {}},
    {0x56f3b0, {0x8b, 0x4c, 0x24, 0x08, 0x8b, 0x54, 0x24, 0x04}, {}, {}},
    {0x546db0, {0x8b, 0x44, 0x24, 0x04, 0x83, 0xc0, 0xac, 0x83}, {}, {}},
    {0x52f190, {0x8b, 0x01, 0x83, 0xf8, 0x11, 0x77, 0x12, 0x33}, {}, {}},
    {0x4a96e0, {0x8b, 0x4c, 0x24, 0x04, 0x8d, 0x04, 0xcd, 0x00}, {}, {}},
    {0x4a9720, {0x56, 0x57, 0x8b, 0x7c, 0x24, 0x0c, 0x8b, 0xf1}, {0x433d50, 0x4a96e0, 0x4aa780}, {{0x91ea0c, 4}}},
    {0x4aa780, {0x8a, 0x44, 0x24, 0x08, 0x84, 0xc0, 0x74, 0x08}, {}, {}},
    {0x4aa7d0, {0x53, 0x56, 0x8b, 0x74, 0x24, 0x0c, 0x57, 0x8d}, {}, {}},
    {0x4ab100, {0x8b, 0x4c, 0x24, 0x04, 0x8d, 0x04, 0xcd, 0x00}, {}, {}},
    {0x4e6010, {0x56, 0x8b, 0xf1, 0x80, 0x7e, 0x01, 0x01, 0x74}, {0x4e8bf0}, {{0x91ea0c, 4}}},
    {0x565d40, {0xa1, 0x74, 0xea, 0x91, 0x00, 0x8b, 0x0d, 0xbc}, {0x4e9440}, {{0x91ea0c, 4}}},
    {0x5ba890, {0x8b, 0x44, 0x24, 0x04, 0x83, 0xc0, 0xf8, 0x83}, {0x4e8bf0}, {{0x91ea0c, 4}}},
};

void Case(Fn f, u32 self, int a, int b, u32 eax, const char *what)
{
    ReadOnly(true);
    Against(kAll, static_cast<std::size_t>(f), self, a, b, what, &eax);
    ReadOnly(false);
}

void Clear()
{
    const struct {
        u32 low, size;
    } parts[] = {{kLitAdventure, 300}, {kLitHeroes - 28, 28 * 9}, {kLitMonsters, 32 * 18}, {kLitMenu, 300 * 39},
                 {kLitMenuCounts, 300 * 39}, {kLitTrack, 32 * 16}, {0x665c00, 0x200}, {0xfeb000, 0x400},
                 {0xfe9300, 0x40}, {0xef5dd8, 52 * 14}, {0x91ea74, 12}, {0x7829bc, 24}, {0xef60b0, 367}, {0x91ebf0, 0x10}, {0x92e658, 4000 * 0x118},
                 {0xdbd788, 2000 * 0x184}};
    for (const auto &p : parts) {
        std::memset(Mem(p.low), 0, p.size);
    }
    Wr<s32>(0x91ebf8, 20);
    for (int &v : g_cityFree) {
        v = 0;
    }
    for (int &v : g_cost) {
        v = 0;
    }
    for (int &v : g_sanctuary) {
        v = 0;
    }
    g_active = 0;
}

void HandCases()
{
    Clear();
    const u32 s = kLitAdventure;
    const int gods[24] = {5, 3, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, 1, 5, 9, 11, 2, -1, 8, -1, -1, -1, -1, 12};
    for (int i = 0; i < 24; ++i) {
        Wr<s32>(s + static_cast<u32>(i) * 4, gods[i]);
    }
    Wr<s32>(s + 96, 13);
    Case(kGodAt, s, 23, 0, 12, "the god in a place");
    Case(kGodAt, s, 24, 0, 13, "the monster after the gods");
    const int at[11] = {-1, 7, 10, 13, 1, 7, 8, 2, -1, -1, -1};
    for (int place = -1; place < 10; ++place) {
        Case(kMonsterAt, s, place, 0, static_cast<u32>(at[place + 1]), "the monster in a place");
    }
    const int heroes[5] = {-1, 2, 3, 7, -1};
    for (int place = -1; place < 4; ++place) {
        Case(kHeroAt, s, place, 0, static_cast<u32>(heroes[place + 1]), "the hero in a place");
    }
    // Every entry of the tables, and the numbers beside them.
    const int hostile[14] = {3, 1, 5, 10, 6, 7, 9, 4, 0, 8, 11, 2, 12, 13};
    const int friendly[12] = {-1, 1, -1, -1, -1, 7, -1, -1, -1, 8, -1, 2};
    const int hero[16] = {1, 4, 1, 3, 5, 4, 5, 2, 2, 0, 3, 0, 6, 7, 6, 7};
    const int side[24] = {1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0};
    for (int k = -1; k <= 24; ++k) {
        Case(kHostileMonster, kNoSelf, k, 0, static_cast<u32>(k >= 0 && k < 14 ? hostile[k] : -1), "a hostile god");
        Case(kFriendlyMonster, kNoSelf, k, 0, static_cast<u32>(k >= 0 && k < 12 ? friendly[k] : -1), "a friendly god");
        Case(kHeroOfMonster, kNoSelf, k, 0, static_cast<u32>(k >= 0 && k < 16 ? hero[k] : -1), "a monster");
        Case(kSide, kNoSelf, k, 0, static_cast<u32>(k >= 0 && k < 24 ? side[k] : 2), "a place's side");
    }
    for (int t = 0x52; t <= 0x64; ++t) {
        const int god = t == 0x62 ? 1 : t >= 0x54 && t < 0x62 ? t - 0x54 : -1;
        Case(kTypeGod, kNoSelf, t, 0, static_cast<u32>(god), "a building type");
    }
    for (int kind = -1; kind < 20; ++kind) {
        Wr<s32>(kLitMonsters, kind);
        Case(kOnLand, kLitMonsters, 0, 0, kind == -1 ? 0xffffff01 : kind != 1 && kind != 10, "a monster's kind");
    }
    Case(kGodSlot, s, 5, 0, 0, "the first of two places");
    Case(kGodSlot, s, 12, 0, 23, "the last place");
    Case(kGodSlot, s, 13, 0, 0xffffffff, "a god that is not there");
    Case(kMonsterSlot, s, 7, 0, 0, "the first place");
    Case(kMonsterSlot, s, 8, 0, 5, "a friendly god's");
    Case(kMonsterSlot, s, 6, 0, 0xffffffff, "a monster that is not there");
    Case(kMonsterSlot, s, -1, 0, 7, "-1 is a place without a monster");
    Case(kHeroSlot, s, 7, 0, 2, "the adventure's own monster's hero");
    Case(kHeroSlot, s, 0, 0, 0xffffffff, "a hero that is not there");
    Case(kMonsterFriendly, s, 7, 0, 0, "a hostile god's monster");
    Case(kMonsterFriendly, s, 8, 0, 1, "a friendly god's");
    Case(kMonsterFriendly, s, 6, 0, 0xffffff00, "none: eax is -1, al 0");

    Wr<s32>(Hero(2) + 4, 9);
    Wr<s32>(Hero(2) + 8, 2);
    Wr<u16>(B(9, 16), 0x7d);
    Wr<s16>(B(9, 18), 2);
    Wr<u8>(B(9, 0), 1);
    Case(kHall, Hero(2), 0, 0, 9, "the hall");
    Wr<u8>(B(9, 0), 0);
    Case(kHall, Hero(2), 0, 0, 0, "a hall not in use");
    Wr<s16>(B(9, 18), 3);
    Case(kHall, Hero(2), 0, 0, 0, "another hero's hall");
    Wr<u16>(B(9, 16), 0x7e);
    Case(kHall, Hero(2), 0, 0, 0, "another building");
    Case(kHall, Hero(3), 0, 0, 0, "no building");
    Case(kCanBuild, Hero(2), 0, 0, 0, "the hero may not be called");
    Wr<u8>(Hero(2) + 12, 1);
    Case(kCanBuild, Hero(2), 0, 0, 1, "no hall yet");
    Wr<u16>(B(9, 16), 0x7d);
    Wr<s16>(B(9, 18), 2);
    Wr<u8>(B(9, 0), 1);
    Case(kCanBuild, Hero(2), 0, 0, 0, "the hall is there");
    Wr<s32>(Hero(4) + 8, 0);
    Case(kCanBuild, Hero(4), 0, 0, 0xffffff00, "not a hero of this adventure: eax is -1, al 0");
    Wr<s32>(0x665df0, 1);
    Case(kCanBuild, Hero(4), 0, 0, 1, "every building may be built");
    Wr<s32>(0x665df0, 0);

    const auto menu = [](int category, std::initializer_list<int> items) {
        u32 at2 = kLitMenu + static_cast<u32>(category) * 300;
        for (int v : items) {
            Wr<s32>(at2, v);
            at2 += 4;
        }
    };
    menu(22, {5, 6, 7});
    Case(kMenu, 0, 22, 0, 0, "the sanctuaries: none free");
    Wr<u8>(0x665cc8 + 6, 1);
    Case(kMenu, 0, 22, 0, 1, "one free, and the rest not asked");
    menu(23, {5, 3, 4});
    Case(kMenu, 0, 23, 0, 0, "the heroes: none");
    Wr<u8>(B(9, 0), 0);
    Case(kMenu, 0, 23, 0, 1, "hero 3 (the third record)");
    menu(11, {8, 9, 10});
    Case(kMenu, 0, 11, 0, 0, "the foreign cities: none");
    g_cityFree[8] = 1;
    Case(kMenu, 0, 11, 0, 1, "one (asked for with one less)");
    menu(5, {1, 3, 6, 2});
    Case(kMenu, 0, 5, 0, 0, "other buildings: none counted");
    Wr<s32>(kLitMenuCounts + 5 * 300 + 4, 7);
    Case(kMenu, 0, 5, 0, 1, "one counted");
    Case(kMenu, 0, 6, 0, 0, "an empty category");
    for (int i = 0; i < 75; ++i) {
        Wr<s32>(kLitMenu + 7 * 300 + static_cast<u32>(i) * 4, 3);
        Wr<s32>(kLitMenuCounts + 7 * 300 + static_cast<u32>(i) * 4, i == 74 ? 0x1200 : 0);
    }
    Case(kMenu, 0, 7, 0, 0x1201, "a full row: eax keeps the last value, al the answer");

    Wr<s32>(0xfeb084, 0x305);
    Wr<s32>(0xfeb3e8, 3);
    Wr<s32>(0xfeb3ec, 0);
    Case(kEnemies, kNoSelf, 0, 0, 0x301, "others are there");
    Case(kEnemies, kNoSelf, 1, 0, 1, "of the second group");
    Case(kEnemies, kNoSelf, 0x100, 0, 0x301, "the argument's low byte counts");
    Wr<s32>(0xfeb3ec, 0x302);
    Case(kEnemies, kNoSelf, 0, 0, 0, "no others");
    Case(kEnemies, kNoSelf, 1, 0, 0x301, "of the first group");
    Wr<s32>(0xfeb3ec, -1);
    Wr<s32>(0xfeb3e8, -1);
    Case(kEnemies, kNoSelf, 1, 0, 0xffffff00, "below 0");

    Wr<s32>(kLitTrack + 2 * 32 + 4, -229);
    Wr<s32>(kLitTrack + 2 * 32 + 28, 12);
    Wr<s16>(B(4, 18), 2);
    Wr<s32>(B(4, 12), 1000);
    Case(kTrack, kNoSelf, 771, 4, 1, "an offset of the list");
    Case(kTrack, kNoSelf, 1012, 4, 1, "the last one");
    Case(kTrack, kNoSelf, 1000, 4, 0, "an empty place is not the building's own tile");
    Case(kTrack, kNoSelf, 1001, 4, 0, "another tile");

    const int types[] = {0x22, 0x23, 0x24, 0x25, 0xd8, 0xd9, 0xda, -1, 0x1e, 0x1f, 0x20, 0x21};
    const u32 tree[] = {0, 1, 1, 0, 0, 1, 0, 0xffffff00, 0, 0, 0, 0};
    const u32 field[] = {0, 0, 0, 0, 0, 0, 0, 0xffffff00, 0xffffff00, 1, 1, 1};
    for (int i = 0; i < 12; ++i) {
        Wr<s16>(B(5, 16), static_cast<s16>(types[i]));
        Case(kIsTree, kNoSelf, 5, 0, tree[i], "a tree of an orchard");
        Case(kField, kNoSelf, 5, 0, field[i], "a field");
    }
    Wr<s16>(B(5, 16), 0x120);
    Case(kIsTree, kNoSelf, 5, 0, 0x100, "a type above 0xff: eax keeps it");
    Case(kField, kNoSelf, 5, 0, 0x100, "past the table: eax is the type less 0x1f, al 0");
    Wr<u16>(B(5, 0xb6), 0x7f00);
    Case(kTree, kNoSelf, 5, 0, 0, "a young tree (the low byte)");
    Wr<u16>(B(5, 0xb6), 1);
    Case(kTree, kNoSelf, 5, 0, 8, "a growing one");
    Wr<u16>(B(5, 0xb6), 0x50);
    Case(kTree, kNoSelf, 5, 0x100, 8, "0x50 is growing");
    Wr<u16>(B(5, 0xb6), 0x51);
    Case(kTree, kNoSelf, 5, 0, 0x13, "a grown one");
    Wr<u16>(B(5, 0xb6), 0);
    Case(kTree, kNoSelf, 5, 1, 0x13, "whole");
    Wr<s16>(B(5, 16), 0x23);
    Case(kYield, kNoSelf, 5, 0, 0, "a young tree");
    Case(kYield, kNoSelf, 5, 1, 0x13, "a whole tree");
    Wr<s16>(B(5, 16), 0x1a);
    Case(kYield, kNoSelf, 5, 0, 0, "a building without a cost");
    Case(kYield, kNoSelf, 5, 1, 10, "whole: ten hundredths of 100");
    g_cost[2] = 40;
    Wr<s16>(B(5, 0x40), 30);
    Case(kYield, kNoSelf, 5, 0, 7, "30 of 40: 75, a tenth of it");
    Wr<u8>(B(5, 0xab), 2);
    Case(kYield, kNoSelf, 5, 0, 14, "twice as much");
    Wr<s16>(B(5, 0x40), -30);
    Case(kYield, kNoSelf, 5, 0, static_cast<u32>(-14), "towards 0 below 0");

    const int figure = 44;
    const auto tree2 = [](int b, int type, int worker) {
        Wr<u8>(B(b, 0), 1);
        Wr<u16>(B(b, 16), static_cast<u16>(type));
        Wr<s16>(B(b, 0x2a), static_cast<s16>(worker));
    };
    Wr<s16>(Fig(figure, 0x5a), 30);
    Wr<u16>(B(30, 16), 0x22);
    tree2(12, 0x23, 43);
    tree2(13, 0x24, figure);
    tree2(14, 0x23, figure);
    tree2(15, 0xd9, figure);
    Case(kFind, kNoSelf, figure, 1, 13, "the first building the figure works at");
    Case(kFind, kNoSelf, figure, 14, 14, "from a number on");
    Case(kFind, kNoSelf, figure, 15, 0, "another orchard's tree is not its own");
    Case(kFind, kNoSelf, figure, 21, 0, "past the highest building");
    Wr<u16>(0xfe9328, 1);
    Case(kFind, kNoSelf, figure, 1, 14, "type 0x24 left out");
    Wr<u16>(0xfe9326, 1);
    Case(kFind, kNoSelf, figure, 1, 0, "both left out");
    Wr<u16>(0xfe9326, 0);
    Wr<u8>(0xef60b0 + 0x23, 1);
    Case(kFind, kNoSelf, figure, 1, 0, "the type is off");
    Wr<u16>(B(30, 16), 0xd6);
    Case(kFind, kNoSelf, figure, 1, 15, "the other orchard's figure");
    Wr<u16>(0xfe931e, 1);
    Case(kFind, kNoSelf, figure, 1, 0, "its type left out");

    Clear();
    Case(kCanBuildSanctuary, GodRecord(5), 0, 0, 0, "a god who is not in the adventure");
    Wr<u8>(GodRecord(5) + 1, 1);
    Case(kCanBuildSanctuary, GodRecord(5), 0, 0, 0, "the last flag not set");
    Wr<u8>(GodRecord(5) + 0x21, 4);
    Case(kCanBuildSanctuary, GodRecord(5), 0, 0, 1, "may be built");
    g_sanctuary[5] = 0x100;
    Case(kCanBuildSanctuary, GodRecord(5), 0, 0, 0, "stands already (a number whose low byte is 0)");
    g_sanctuary[5] = 0;
    Wr<u8>(GodRecord(5), 1);
    Case(kCanBuildSanctuary, GodRecord(5), 0, 0, 0, "the first flag set");

    const int settings[6] = {10, 20, 30, 2, 40, 50};
    for (int i = 0; i < 6; ++i) {
        Wr<s32>(0x7829bc + static_cast<u32>(i) * 4, settings[i]);
    }
    Wr<s32>(0x91ea74, 103);
    Wr<s32>(0x91ea78, -7);
    Wr<s32>(0x91ea7c, 8);
    Case(kEstimate, kNoSelf, 1, 0, 75, "the first: 25 and 10 and 40");
    Case(kEstimate, kNoSelf, 2, 0, 39, "the second: -1 (towards 0) and five times 2 and 30");
    Case(kEstimate, kNoSelf, 3, 0, 72, "the third: 2 and 20 and 50");
    Case(kEstimate, kNoSelf, 0, 0, 70, "the average, 62, and four times 2");
    Case(kEstimate, kNoSelf, 4, 0, 0, "no other estimate");
    Case(kEstimate, kNoSelf, -1, 0, 0, "none below 0");
    g_active = 1;
    Case(kEstimate, kNoSelf, 1, 0, 95, "the sanctuary's surcharge");
    Case(kEstimate, kNoSelf, 0, 0, 90, "the surcharge on the average");

    const struct {
        int good, god;
    } wants[] = {{8, 12}, {10, 9}, {12, 10}, {21, 10}, {13, 8}, {20, 8}};
    for (const auto &w : wants) {
        Case(kWaiting, kNoSelf, w.good, 0, 0, "no sanctuary");
        g_sanctuary[w.god] = 300;
        const u32 eax = w.god == 8 ? 300 * 35 : 300;
        Case(kWaiting, kNoSelf, w.good, 0, (eax & ~0xffu) | 1, "the sanctuary waits");
        Wr<u8>(B(300, 0xda), 1);
        Case(kWaiting, kNoSelf, w.good, 0, eax & ~0xffu, "it does not");
        Wr<u8>(B(300, 0xda), 0);
        g_sanctuary[w.god] = 0;
    }
    for (int good : {7, 9, 11, 14, 15, 16, 17, 18, 19, 22}) { // the rest of the table, and both ends
        Case(kWaiting, kNoSelf, good, 0, good == 7 ? 0xffffff00u : 0u, "a good of no god");
    }

    // Every entry of the field table, and one to each side.
    for (int type = 0x1e; type <= 0xda; ++type) {
        Wr<s16>(B(5, 16), static_cast<s16>(type));
        const u32 left = static_cast<u32>(type - 0x1f);
        const u32 want = (left & ~0xffu) | (type >= 0x1f && type <= 0x21 ? 1u : 0u);
        if (!Against(kAll, kField, kNoSelf, 5, 0, nullptr, &want)) {
            Check(false, "an entry of the field table");
        }
    }
    // The ends of the numbers: every table's bound is unsigned.
    for (int end : {static_cast<int>(0x80000000u), 0x7fffffff}) {
        Case(kMonsterAt, s, end, 0, 0xffffffff, "no place");
        Case(kHeroAt, s, end, 0, 0xffffffff, "no place");
        Case(kHostileMonster, kNoSelf, end, 0, 0xffffffff, "no god");
        Case(kFriendlyMonster, kNoSelf, end, 0, 0xffffffff, "no god");
        Case(kHeroOfMonster, kNoSelf, end, 0, 0xffffffff, "no monster");
        Case(kSide, kNoSelf, end, 0, 2, "no place");
        Case(kTypeGod, kNoSelf, end, 0, 0xffffffff, "no sanctuary");
        Case(kEstimate, kNoSelf, end, 0, 0, "no estimate");
        Case(kWaiting, kNoSelf, end, 0, (static_cast<u32>(end) - 8u) & ~0xffu, "no good");
    }

    Clear();
    Wr<s32>(kLitAdventure, 1); // god 1: monster 1, hero 4
    Wr<s32>(Hero(3) + 4, 0x234);
    Wr<s32>(Hero(3) + 8, 4);
    Wr<u8>(Hero(3) + 12, 0x80);
    Wr<u16>(B(0x234, 16), 0x7d);
    Wr<s16>(B(0x234, 18), 4);
    for (int use : {2, 0x80, 0xff}) {
        Wr<u8>(B(0x234, 0), static_cast<u8>(use));
        Case(kHall, Hero(3), 0, 0, 0x234, "in use: any byte but 0");
    }
    Case(kCanBuild, Hero(3), 0, 0, 0x200, "the hall is there: eax its number, al 0");
    for (int mode : {2, -1, 0x101}) {
        Wr<s32>(0x665df0, mode);
        Case(kCanBuild, Hero(3), 0, 0, 0x200, "only 1 lets every building be built");
    }
    Wr<s32>(Hero(3) + 8, 0x10004);
    Case(kHall, Hero(3), 0, 0, 0, "the hero's number is a dword");
    Wr<s32>(Hero(3) + 8, -4);
    Wr<s16>(B(0x234, 18), -4);
    Case(kHall, Hero(3), 0, 0, 0x234, "a number below 0");

    const auto item = [](int category, int place, int v) {
        Wr<s32>(kLitMenu + static_cast<u32>(category * 75 + place) * 4, v);
    };
    item(22, 0, 6);
    Wr<u8>(0x665cc8 + 6, 0x80);
    Case(kMenu, 0, 22, 0, 1, "a sanctuary's byte: any but 0");
    item(5, 0, 5); // the category 0x1ff
    Wr<s32>(kLitMenuCounts + 5 * 300, 9);
    Case(kMenu, 0, 5, 0, 0, "the category is a dword: 0x1ff is not -1");
    item(-1, 0, 3);
    Wr<s32>(kLitMenuCounts - 300, 9);
    Case(kMenu, 0, -1, 0, 1, "a category before the first");
    item(-1, 0, 0);
    Wr<s32>(kLitMenuCounts - 300, 0);
    item(39, 0, 3);
    Wr<s32>(kLitMenuCounts + 39 * 300, 9);
    Case(kMenu, 0, 39, 0, 1, "a category past the last");
    item(39, 0, 0);
    Wr<s32>(kLitMenuCounts + 39 * 300, 0);

    Wr<s32>(0xfeb084, static_cast<s32>(0x80000000u));
    Wr<s32>(0xfeb3e8, 1);
    Wr<s32>(0xfeb3ec, 0);
    Case(kEnemies, kNoSelf, 0, 0, 0x7fffff01, "the difference wraps around");

    Wr<s16>(B(4, 18), -1);
    Wr<s32>(B(4, 12), 1000);
    Wr<s32>(kLitTrack - 32 + 8, 5);
    Case(kTrack, kNoSelf, 1005, 4, 1, "a list before the first");
    Wr<s32>(kLitTrack - 32 + 8, 0);
    Wr<s16>(B(4, 18), 40);
    Wr<s32>(kLitTrack + 40 * 32, static_cast<s32>(0x80000000u));
    Wr<s32>(B(4, 12), 1);
    Case(kTrack, kNoSelf, static_cast<int>(0x80000001u), 4, 1, "a list past the known ones; the difference wraps");
    Wr<s32>(kLitTrack + 40 * 32, 0);

    Wr<s16>(Fig(figure, 0x5a), 30);
    Wr<u16>(B(30, 16), 0x22);
    tree2(12, 0x23, figure);
    tree2(13, 0x24, figure);
    Wr<u16>(0xfe9326, 0x100);
    Case(kFind, kNoSelf, figure, 1, 13, "the rule for type 0x23 is a word");
    Wr<u16>(0xfe9328, 0x100);
    Case(kFind, kNoSelf, figure, 1, 0, "the rule for type 0x24 is a word");
    Wr<u16>(0xfe9326, 0);
    Wr<u16>(0xfe9328, 0);
    tree2(0, 0x24, figure);
    Case(kFind, kNoSelf, figure, 0, 0, "building 0 is found as 0");
    Case(kFind, kNoSelf, figure, -2, 0, "from below 0: building 0 is found first");
    tree2(0, 0, 0);
    Wr<u8>(B(0, 0), 0);
    Case(kFind, kNoSelf, figure, -2, 12, "from below 0");
    Wr<s16>(Fig(figure, 0x5a), -2); // a place of work before the first building
    tree2(14, 0xd9, figure);
    Wr<u16>(B(-2, 16), 0xd6);
    Case(kFind, kNoSelf, figure, 1, 14, "a figure whose place of work is below 0");
    Wr<u16>(0xfe931e, 0x100);
    Case(kFind, kNoSelf, figure, 1, 0, "the rule for type 0xd9 is a word");
    Wr<u16>(B(-2, 16), 0);
    Wr<u16>(0xfe931e, 0);

    Wr<s32>(0x91ea74, 0x7fffffff);
    Wr<s32>(0x7829bc, 0x70000000);
    Case(kEstimate, kNoSelf, 1, 0, 0x8fffffff, "a sum that wraps around");
    Case(kEstimate, kNoSelf, 0, 0, 0xdaaaaaab, "the average of one that does");
    Wr<s32>(0x7829c8, 0x40000001);
    Case(kEstimate, kNoSelf, 2, 0, 0x40000005, "five times the setting wraps around");
}

void RandomState()
{
    Clear();
    for (u32 i = 0; i < 25; ++i) {
        Wr<s32>(kLitAdventure + i * 4, Pick({-1, Rnd(0, 13), Rnd(0, 13), 1, 5, 9, 11, Rnd(-2, 20)}));
    }
    Wr<s32>(0x665df0, OneIn(6) ? Pick({1, 1, 2, -1}) : 0);
    for (int i = -1; i < 8; ++i) {
        Wr<s32>(Hero(i) + 4, Pick({0, Rnd(1, 40), Rnd(1, 40), Rnd(256, 3999)}));
        Wr<s32>(Hero(i) + 8, i);
        Wr<u8>(Hero(i) + 12, static_cast<u8>(Rnd(0, 2)));
        const s32 b = Rd<s32>(Hero(i) + 4);
        if (b && !OneIn(4)) {
            Wr<u16>(B(b, 16), 0x7d);
            Wr<s16>(B(b, 18), static_cast<s16>(i));
            Wr<u8>(B(b, 0), static_cast<u8>(Pick({0, 1, 1, 2, 0x80, 0xff})));
        }
    }
    for (u32 i = 0; i < 18; ++i) {
        Wr<s32>(kLitMonsters + i * 32, Pick({static_cast<int>(i), 1, 10, 17, 18, -1}));
    }
    for (int c = 0; c < 39; ++c) {
        const int n = Pick({0, 1, 5, 20, 74, 75});
        for (int i = 0; i < n; ++i) {
            const u32 off = static_cast<u32>(c * 75 + i) * 4;
            Wr<s32>(kLitMenu + off, c == 23 ? Rnd(1, 8) : Rnd(1, 40));
            Wr<s32>(kLitMenuCounts + off, OneIn(8) ? Rnd(1, 900) : 0);
        }
    }
    for (int i = 0; i < 41; ++i) {
        Wr<u8>(0x665cc8 + static_cast<u32>(i), static_cast<u8>(OneIn(8) ? Pick({1, 0x80}) : 0));
    }
    for (int &v : g_cityFree) {
        v = OneIn(8);
    }
    for (int &v : g_cost) {
        v = Pick({0, 1, 40, 100, -7, 333});
    }
    Wr<s32>(0xfeb084, Rnd(-3, 600));
    Wr<s32>(0xfeb3e8, Rnd(-3, 300));
    Wr<s32>(0xfeb3ec, Pick({-1, 0, Rnd(0, 300)}));
    for (u32 i = 0; i < 16 * 8; ++i) {
        Wr<s32>(kLitTrack + i * 4, Pick({0, Rnd(-5, 5), Rnd(-5, 5)}));
    }
    for (u32 a : {0xfe931eu, 0xfe9326u, 0xfe9328u}) {
        Wr<u16>(a, static_cast<u16>(OneIn(4) ? Pick({1, 0x100}) : 0));
    }
    for (u32 t : {0x23u, 0x24u, 0xd9u}) {
        Wr<u8>(0xef60b0 + t, OneIn(5) ? 200 : 0);
    }
    Wr<s32>(0x91ebf8, Pick({0, 60, 99}));
    for (int b = 1; b < 100; ++b) {
        if (Rd<u16>(B(b, 16)) == 0x7d) {
            continue;
        }
        Wr<u8>(B(b, 0), static_cast<u8>(Pick({0, 1, 1, 1, 2})));
        Wr<s16>(B(b, 16), static_cast<s16>(Pick({0x23, 0x24, 0xd9, 0xd6, 0x1f, 0x20, 0x21, Rnd(-3, 366)})));
        Wr<s16>(B(b, 18), static_cast<s16>(Rnd(0, 15)));
        Wr<s32>(B(b, 12), Rnd(300, 900));
        Wr<s16>(B(b, 0x2a), static_cast<s16>(Rnd(0, 6)));
        Wr<s16>(B(b, 0x40), static_cast<s16>(Rnd(-300, 3000)));
        Wr<u8>(B(b, 0xab), static_cast<u8>(Rnd(0, 1)));
        Wr<u16>(B(b, 0xb6), static_cast<u16>(Pick({0, 1, 0x50, 0x51, 0xff, 0x7f00, Rnd(0, 65535)})));
    }
    for (int f = 0; f < 7; ++f) {
        Wr<s16>(Fig(f, 0x5a), static_cast<s16>(Rnd(1, 99)));
    }
    for (int i = 0; i < 14; ++i) {
        Wr<u8>(GodRecord(i), static_cast<u8>(Pick({0, 0, 1, 2})));
        Wr<u8>(GodRecord(i) + 1, static_cast<u8>(Pick({0, 1, 1, 1, 2})));
        Wr<u8>(GodRecord(i) + 0x21, static_cast<u8>(Pick({0, 1, 0x80})));
        g_sanctuary[i] = Pick({0, Rnd(1, 99), 256, 3999});
    }
    g_active = Pick({0, 1});
    for (int b = 1; b < 4000; ++b) {
        Wr<u8>(B(b, 0xda), static_cast<u8>(Pick({0, 0, 1, 0x80})));
    }
    for (u32 i = 0; i < 6; ++i) {
        Wr<s32>(0x7829bc + i * 4, Pick({0, Rnd(0, 60), Rnd(-900, 900)}));
    }
    for (u32 i = 0; i < 3; ++i) {
        Wr<s32>(0x91ea74 + i * 4, Pick({Rnd(0, 9), Rnd(-9, 0), Rnd(-90000, 90000)}));
    }
}

} // namespace

int main()
{
    Begin(kAll.size());
    const struct {
        DWORD at;
        const void *to;
    } jumps[] = {
        {0x586b30, reinterpret_cast<const void *>(&FGodAt)},    {0x586c90, reinterpret_cast<const void *>(&FHostile)},
        {0x586d50, reinterpret_cast<const void *>(&FFriendly)}, {0x586db0, reinterpret_cast<const void *>(&FHeroOf)},
        {0x586b40, reinterpret_cast<const void *>(&FMonsterAt)}, {0x586c40, reinterpret_cast<const void *>(&FHeroAt)},
        {0x586e70, reinterpret_cast<const void *>(&FMonsterSlot)},
        {0x586ea0, reinterpret_cast<const void *>(&FHeroSlot)}, {0x4fa5d0, reinterpret_cast<const void *>(&FHall)},
        {0x4fa620, reinterpret_cast<const void *>(&FCanBuild)}, {0x5b9410, reinterpret_cast<const void *>(&FCityCheck)},
        {0x403f00, reinterpret_cast<const void *>(&FCategory)}, {0x4a96e0, reinterpret_cast<const void *>(&FIsTree)},
        {0x4aa780, reinterpret_cast<const void *>(&FTree)},     {0x433d50, reinterpret_cast<const void *>(&FCost)},
        {0x4e8bf0, reinterpret_cast<const void *>(&FSanctuary)}, {0x4e9440, reinterpret_cast<const void *>(&FActive)},
    };
    for (const auto &j : jumps) {
        WriteJump(j.at, j.to);
    }
    Registrations(kAll, kLiterals);
    HandCases();

    long compared = 0, wrong = 0;
    for (int state = 0; state < 60; ++state) {
        RandomState();
        ReadOnly(true);
        for (std::size_t f = 0; f < kAll.size(); ++f) {
            for (int i = 0; i < 150; ++i) {
                u32 self = kNoSelf;
                int a = Rnd(-2, 25), b = 0;
                switch (static_cast<Fn>(f)) {
                case kGodAt: case kMonsterAt: case kHeroAt: case kGodSlot: case kMonsterSlot: case kHeroSlot:
                case kMonsterFriendly: self = kLitAdventure; break;
                case kHall: case kCanBuild: self = Hero(Rnd(0, 7)); break;
                case kMenu: a = Pick({Rnd(0, 38), 11, 22, 23}); break;
                case kTrack: b = Rnd(1, 99); a = Rd<s32>(B(b, 12)) + Rnd(-6, 6); break;
                case kTypeGod: a = Rnd(0x50, 0x66); break;
                case kOnLand: self = kLitMonsters + static_cast<u32>(Rnd(0, 17)) * 32; break;
                case kIsTree: case kField: a = Rnd(0, 99); break;
                case kYield: case kTree: a = Rnd(0, 99); b = Pick({0, 0, 1, 0x100}); break;
                case kFind: a = Rnd(0, 6); b = Rnd(1, 110); break;
                case kCanBuildSanctuary: self = GodRecord(Rnd(0, 13)); break;
                case kEstimate: a = Rnd(-1, 5); break;
                case kWaiting: a = Pick({Rnd(6, 23), 8, 10, 12, 13, 20, 21}); break;
                default: break;
                }
                ++compared;
                wrong += !Against(kAll, f, self, a, b, nullptr);
            }
        }
        ReadOnly(false);
    }
    char line[160];
    std::snprintf(line, sizeof line, "random states: %ld calls against the model (result, callees' calls; nothing "
                  "written), %ld wrong", compared, wrong);
    Check(wrong == 0, line);
    return End(kAll);
}
