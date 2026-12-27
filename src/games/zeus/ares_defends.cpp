#include "games/zeus/ares_defends.h"

#include "core/diag/guard.h"
#include "core/log.h"
#include "core/settings/settings.h"
#include "games/zeus/god_appear_sound.h"
#include "games/zeus/limit_tables.h"

#include <cstdlib>
#include <cstring>

// Evidence (Zeus.exe 2.1.4.0, SHA256 382bcd28...0a57), read by disassembly:
//   god_walk_check_enemies 0x4eba10: __thiscall (the gods' object 0xef5dd4), the figure and its side (9: the city's own
//     god), ret 8, the answer in al only. Called each tick a god walks through the city (0x4c6145) or walks home
//     (0x4c6227). For Athena and Hera with an active sanctuary and enemies on land it changes the action to 0x51 (the one
//     to go back to: the action now) and answers 1, and the caller does nothing more this tick. Never for Ares.
//   god_engage_enter 0x4eaf90, for action 0x51: picks the nearest enemy (none: action 0xb, the god disappears), the place
//     to go to (+0x24, +0x26), and when that is more than 5 tiles away begins a teleport: bit 4 of +0x10c (bit 8 off) and
//     the flag 0xef618d. Up to 5 tiles: both bits off, and the god walks (figure_move 0x4d1170, any distance).
//   god_engage_action 0x4eb180: __thiscall (the gods' object), the figure and a number for the walk, ret 8, called only by
//     0x4c8174, each tick of action 0x51. It walks (or teleports: bits 4 and 8 of +0x10c), and hits an enemy it meets
//     (0x4d5330: action 5, then 0x5b and back to 8). At the end of the way, 5 tiles or less from the enemy, it throws: action
//     0x52, to go back to 0x51 (0x4eb34b). It counts +0x100; past 50, with the enemy 6 or more tiles away, it enters 0x51
//     again (0x4eb43c), without setting +0x100 back: a god that stays on foot has to have it set back, or it would look for
//     its way again on every tile. That happens only when a tick ends with the step +0x39 at 0 or past 14, which a god's
//     steps of 1 and 2 can miss for a whole walk: on foot it would pass enemies on its way to an old place of another one.
//     No way there (direction 10): it teleports (0x4eb39c), left as it is. Blocked (direction 9): only the way is dropped
//     (0x4eb376), and it would look for the same one again for ever.
//     Entering again it takes the enemy nearest in a straight line, which may be another one each time he goes round
//     something: with bit 0x400 of +0x10c set god_engage_enter keeps the target it has (0x4eafad), and clears the bit.
//   A new way begins in the middle of the tile (0x4d892c sets +0x39 to 15), and a throw turns the figure, which is drawn
//     beside the middle by its direction and +0x39 (0x4502bb): both only near the middle, or the picture jumps.
//   god_chase_action 0x4eb7a0: called as god_engage_action, only by 0x4c8195, each tick of action 0x53: the enemy went
//     farther away. It walks after it; no way (direction 10): it appears on the enemy's own tile (0x4eb8c4).
//   The way of a figure with 3 in +0x72, as the gods (0x4d8587): none, whatever is around, when the tile to go to has no
//     bit of 0x11c in the word grid 0x105fe40. An enemy can stand on such a tile with open ground beside it, so a god
//     that stays on foot has to go to a tile next to it.
//   route_flood_b 0x588920: __cdecl, from x, y to x, y; the steps to every tile reached with a bit of 0x11d, the most the
//     search above allows, in 0x1079460 (0: not reached); a goal outside the map is never found, so all are reached. The
//     searches clear the grid first, each.
//   figure_link_target 0x4e3280: __cdecl (the figure, its target): +0x82, and a bit in the target's record that has +0x82
//     cleared when the target is gone.
//   god_attack_enter 0x4eb4a0, for action 0x52: the target in +0x82 has to be there and within 5 tiles.
//   figure_route_remove 0x4d8990: __cdecl (the figure, 1).
//   dragon_follow_ares 0x533670: __thiscall (the monsters' object 0xfe43b0), the figure, ret 4; the monsters' action 0x12,
//     called only by 0x4c8bbc. For the first 800 ticks it only follows the god in +0x68; then with enemies on land it
//     changes the action to 0xf, to go on with 0x10 (0x5336ae). It takes the Dragon away when that god is hidden (+0x65),
//     disappears (action 4 or 0xb) or is gone: asked here first, so the game still does that.
//   god_set_action 0x4abaf0: __thiscall (the gods' or the monsters' object), the figure, the action, the one after it,
//     ret 0xc.
//   enemies_present 0x4ac7c0: __thiscall (ecx not read), 0 for land, ret 4, the answer in al only.
//   nearest_land_enemy 0x4ac570: __thiscall (ecx not read), the figure and 0 for land, ret 8: a figure or 0. 0 with enemies
//     present too, when each of them stands where it may not be picked: entering 0x51 then would make Ares disappear.
//   god_sanctuary_active 0x4e9440: __thiscall (one god's record), ret, the answer in al only: the sanctuary stands and
//     its +0x32, the days its last sacrifice still counts, is not 0. The original asks it for Athena and Hera too.
// The gods' records: 0x34 bytes each from 0xef5dd8, Ares is the 6th; +0 is 1 for a god hostile to the city (0x4e1b91).
// Figure record (0x184 bytes from 0xdbd788): +0xa kind, +0xb which god, +0xe state, +0x14 and +0x16 tile, +0x24 and
// +0x26 the tile it goes to, +0x38 action, +0x3a its way (0: none), +0x65 hidden, +0x68 the god followed, +0x72 the kind
// of way, +0x82 the target, +0x100, +0x10c as above. Actions 0xf to 0x35: the god is helping elsewhere (0x4e75e0), as
// with the army.
namespace zeus::ares_defends {
namespace {

const Site kWalkCheck{"god_walk_check_enemies", 0x4eba10, {0x8b, 0x44, 0x24, 0x08, 0x53, 0x56, 0x83, 0xf8}};
const Site kEngageAction{"god_engage_action", 0x4eb180, {0x51, 0x53, 0x8b, 0x5c, 0x24, 0x0c, 0x55, 0x56}};
const Site kChaseAction{"god_chase_action", 0x4eb7a0, {0x51, 0x53, 0x55, 0x8b, 0x6c, 0x24, 0x10, 0x56}};
const Site kDragonFollow{"dragon_follow_ares", 0x533670, {0x53, 0x8b, 0x5c, 0x24, 0x08, 0x56, 0x57, 0x8d}};
const Site kSetAction{"god_set_action", 0x4abaf0, {0x53, 0x55, 0x56, 0x57, 0x8b, 0x7c, 0x24, 0x14}};
const Site kEnemiesPresent{"enemies_present", 0x4ac7c0, {0x8a, 0x44, 0x24, 0x04, 0x84, 0xc0, 0x74, 0x1b}};
const Site kNearestEnemy{"nearest_land_enemy", 0x4ac570, {0x83, 0xec, 0x0c, 0x8a, 0x44, 0x24, 0x14, 0x53}};
const Site kSanctuaryActive{"god_sanctuary_active", 0x4e9440, {0xe8, 0xab, 0xf7, 0xff, 0xff, 0x85, 0xc0, 0x74}};

const Site kRouteRemove{"figure_route_remove", 0x4d8990, {0x8b, 0x44, 0x24, 0x04, 0x8d, 0x0c, 0x40, 0xc1}};

const Site kReach{"route_flood_b", 0x588920, {0x53, 0x56, 0x57, 0xb9, 0x10, 0xcb, 0x00, 0x00}};
const Site kLink{"figure_link_target", 0x4e3280, {0x8b, 0x44, 0x24, 0x04, 0x85, 0xc0, 0x7e, 0x33}};

// __thiscall: ecx, edx unused.
using WalkCheck_fn = unsigned char(__fastcall *)(void *, void *, int figure, int side);
using EngageAction_fn = void(__fastcall *)(void *, void *, int figure, int walk);
using DragonFollow_fn = void(__fastcall *)(void *, void *, int figure);
using SetAction_fn = void(__fastcall *)(void *, void *, int figure, int action, int after);
using EnemiesPresent_fn = unsigned char(__fastcall *)(void *, void *, int sea);
using NearestEnemy_fn = int(__fastcall *)(void *, void *, int figure, int sea);
using SanctuaryActive_fn = unsigned char(__fastcall *)(void *, void *);

using RouteRemove_fn = void(__cdecl *)(int figure, int);
using Reach_fn = int(__cdecl *)(int x, int y, int toX, int toY);
using Link_fn = void(__cdecl *)(int figure, int target);

WalkCheck_fn o_WalkCheck = nullptr;
EngageAction_fn o_EngageAction = nullptr;
EngageAction_fn o_ChaseAction = nullptr;
DragonFollow_fn o_DragonFollow = nullptr;

constexpr DWORD kGods = 0xef5dd4;    // the object the gods' functions are called with
constexpr DWORD kAresGod = 0xef5edc; // Ares's record
const Var<unsigned char> kAresSide{kAresGod};
const Var<unsigned char> kAppearFlag{0xef618d};
const Var<int> kMapWidth{0xda2f78};
const Var<int> kMapHeight{0xda2f7c};
const Var<int> kMapStart{0xda2f80};
constexpr DWORD kPassable = 0x105fe40; // a word a tile: who may walk there
constexpr DWORD kSteps = 0x1079460;    // an int a tile: the last search's steps
constexpr int kGridWidth = 228;
constexpr unsigned short kGoalBits = 0x11c;

constexpr unsigned char kGodKind = 67, kMonsterKind = 68, kAres = 5, kHostile = 1, kInUse = 1;
constexpr int kOwnGod = 9;
constexpr DWORD kKind = 0xa, kWhich = 0xb, kState = 0xe, kX = 0x14, kY = 0x16, kToX = 0x24, kToY = 0x26,
                kAction = 0x38, kStep = 0x39, kRoute = 0x3a, kHidden = 0x65, kFollows = 0x68, kWay = 0x72,
                kTarget = 0x82, kSinceEntering = 0x100, kBits = 0x10c;
constexpr unsigned char kWalk = 8, kFight = 0x51, kThrow = 0x52, kChase = 0x53, kGodsWay = 3, kMonsterFight = 0xf, kMonsterFightOn = 0x10;
constexpr int kThrowRange = 5;   // tiles, the game's own (0x4eb34b, 0x4eb54c)
constexpr int kStillTicks = 100; // on foot and on the same tile (one takes about 12): blocked
constexpr unsigned char kTeleportBits = 4 | 8;
constexpr unsigned kKeepTarget = 0x400;

core::diag::Feature g_feature{"Ares defends the city (games/zeus/ares_defends)"};
bool g_attached = false;
bool g_setting = false; // the setting's value

struct Counts {
    long ares = 0, dragon = 0, onFoot = 0, throws = 0, stays = 0, blocked = 0, beside = 0;
} g_counts;

int g_walking = 0; // the figure whose tick of action 0x51 the game does now

// How long he has not moved. Not saved: after loading it counts anew.
struct Still {
    int figure = 0, ticks = 0;
    short x = 0, y = 0;
} g_still;

bool On()
{
    return g_setting && g_attached && core::diag::Enabled(g_feature);
}

unsigned char *Record(int figure)
{
    return At<unsigned char>(kFigureTable) + static_cast<DWORD>(figure) * kFigureTable.size;
}

bool Valid(int figure)
{
    return figure > 0 && static_cast<DWORD>(figure) < kFigureTable.Count();
}

// The city's own Ares, in the city.
bool OwnAres(int figure)
{
    if (!Valid(figure)) {
        return false;
    }
    const unsigned char *r = Record(figure);
    return r[kKind] == kGodKind && r[kWhich] == kAres && r[kState] == kInUse && *kAresSide != kHostile;
}

template <typename T> T Get(const unsigned char *record, DWORD field)
{
    T v;
    std::memcpy(&v, record + field, sizeof(v));
    return v;
}

// 0: none, or the nearest is hidden (0x4ac570 does not ask), and the game drops a hidden target at once.
int NearestEnemy(int figure)
{
    const int enemy = Function<NearestEnemy_fn>(kNearestEnemy)(At<void>(kGods), nullptr, figure, 0);
    return Valid(enemy) && Record(enemy)[kHidden] == 0 ? enemy : 0;
}

// Near the middle of a tile. A tick moves a god 1 or 2 of the 15 steps, so on each tile he is.
bool InTheMiddle(int figure)
{
    const unsigned char step = Record(figure)[kStep];
    return step <= 1 || step >= 14;
}

bool EnemiesOnLand()
{
    return Function<EnemiesPresent_fn>(kEnemiesPresent)(At<void>(kGods), nullptr, 0) != 0;
}

// There is somebody for this figure to fight, and Ares's sanctuary works.
bool Called(int figure)
{
    return EnemiesOnLand() && Function<SanctuaryActive_fn>(kSanctuaryActive)(At<void>(kAresGod), nullptr) != 0 &&
           NearestEnemy(figure) != 0;
}

struct Going {
    void *object = nullptr;
    int figure = 0;
    bool went = false; // set before the action changes: an abandoned call that changed it must not be walked on
};

void AresGoes(void *p)
{
    Going &g = *static_cast<Going *>(p);
    if (!OwnAres(g.figure) || !InTheMiddle(g.figure) || !Called(g.figure)) {
        return;
    }
    g.went = true;
    Function<SetAction_fn>(kSetAction)(g.object, nullptr, g.figure, kFight, Record(g.figure)[kAction]);
    if (++g_counts.ares == 1) {
        core_log("zeus: Ares defends the city: he goes to fight for the first time (figure %d)", g.figure);
    }
}

void DragonGoes(void *p)
{
    Going &g = *static_cast<Going *>(p);
    if (!Valid(g.figure) || Record(g.figure)[kKind] != kMonsterKind) {
        return;
    }
    const int followed = Get<short>(Record(g.figure), kFollows);
    if (!OwnAres(followed)) {
        return;
    }
    const unsigned char *ares = Record(followed);
    const unsigned char action = ares[kAction];
    if (ares[kHidden] != 0 || action == 4 || action == 0xb || (action >= 0xf && action <= 0x35) || !Called(g.figure)) {
        return;
    }
    g.went = true;
    Function<SetAction_fn>(kSetAction)(g.object, nullptr, g.figure, kMonsterFight, kMonsterFightOn);
    if (++g_counts.dragon == 1) {
        core_log("zeus: Ares defends the city: the Dragon goes to fight for the first time (figure %d)", g.figure);
    }
}

unsigned char __fastcall WalkCheck_detour(void *gods, void *edx, int figure, int side)
{
    const unsigned char goes = Original(o_WalkCheck, kWalkCheck)(gods, edx, figure, side);
    if (goes != 0 || side != kOwnGod || !On()) {
        return goes;
    }
    Going g{gods, figure};
    core::diag::Guarded(g_feature, &AresGoes, &g);
    return g.went ? 1 : 0;
}

// After a search from where he is.
bool GoodGoal(int x, int y)
{
    if (x < 0 || y < 0 || x >= *kMapWidth || y >= *kMapHeight) {
        return false;
    }
    const int tile = *kMapStart + y * kGridWidth + x;
    return (At<unsigned short>(kPassable)[tile] & kGoalBits) != 0 && At<int>(kSteps)[tile] != 0;
}

// Before a tick in which he looks for a way: to a tile he can go to, the nearest to the enemy's within reach of a throw.
void Beside(void *p)
{
    Going &g = *static_cast<Going *>(p);
    if (!OwnAres(g.figure)) {
        return;
    }
    unsigned char *r = Record(g.figure);
    if ((r[kAction] != kFight && r[kAction] != kChase) || (r[kBits] & kTeleportBits) != 0 || r[kWay] != kGodsWay ||
        Get<short>(r, kRoute) > 0) {
        return;
    }
    const int x = Get<short>(r, kToX), y = Get<short>(r, kToY), ownX = Get<short>(r, kX), ownY = Get<short>(r, kY);
    Function<Reach_fn>(kReach)(ownX, ownY, -2, -2);
    if (GoodGoal(x, y)) {
        return;
    }
    for (int ring = 1; ring < kThrowRange; ++ring) {
        int best = 0;
        short to[2] = {};
        for (int b = y - ring; b <= y + ring; ++b) {
            for (int a = x - ring; a <= x + ring; ++a) {
                if ((std::abs(a - x) != ring && std::abs(b - y) != ring) || !GoodGoal(a, b)) {
                    continue;
                }
                const int off = 1 + (a - ownX) * (a - ownX) + (b - ownY) * (b - ownY);
                if (best == 0 || off < best) {
                    best = off;
                    to[0] = static_cast<short>(a);
                    to[1] = static_cast<short>(b);
                }
            }
        }
        if (best != 0) {
            std::memcpy(r + kToX, to, sizeof(to));
            ++g_counts.beside;
            return;
        }
    }
}

// After the game's own tick of his way to the enemy, when he met nobody to hit: throws at one within reach, and teleports
// when something has blocked him for long.
void OnTheWay(void *p)
{
    Going &g = *static_cast<Going *>(p);
    if (!OwnAres(g.figure)) {
        return;
    }
    unsigned char *r = Record(g.figure);
    if ((r[kAction] != kFight && r[kAction] != kChase) || (r[kBits] & kTeleportBits) != 0) {
        g_still = {};
        return;
    }
    const short x = Get<short>(r, kX), y = Get<short>(r, kY);
    const int enemy = NearestEnemy(g.figure);
    if (enemy != 0 && InTheMiddle(g.figure) && std::abs(Get<short>(Record(enemy), kX) - x) <= kThrowRange &&
        std::abs(Get<short>(Record(enemy), kY) - y) <= kThrowRange) {
        g_still = {};
        Function<Link_fn>(kLink)(g.figure, enemy);
        ++g_counts.throws;
        Function<SetAction_fn>(kSetAction)(g.object, nullptr, g.figure, kThrow, kFight);
        return;
    }
    if (g_still.figure != g.figure || g_still.x != x || g_still.y != y) {
        g_still = {g.figure, 0, x, y};
        return;
    }
    if (++g_still.ticks >= kStillTicks) {
        g_still = {};
        ++g_counts.blocked;
        if (r[kAction] == kChase) {
            Function<SetAction_fn>(kSetAction)(g.object, nullptr, g.figure, kFight, kFight);
            if (r[kAction] != kFight) {
                return;
            }
        }
        r[kBits] = static_cast<unsigned char>((r[kBits] & ~kTeleportBits) | 4); // as the game with no way (0x4eb39c)
        *kAppearFlag = 1;
    }
}

void __fastcall EngageAction_detour(void *gods, void *edx, int figure, int walk)
{
    Going g{gods, figure};
    if (On()) {
        core::diag::Guarded(g_feature, &Beside, &g);
    }
    g_walking = figure;
    Original(o_EngageAction, kEngageAction)(gods, edx, figure, walk);
    g_walking = 0;
    if (On()) {
        core::diag::Guarded(g_feature, &OnTheWay, &g);
    }
}

void __fastcall ChaseAction_detour(void *gods, void *edx, int figure, int walk)
{
    Going g{gods, figure};
    if (On()) {
        core::diag::Guarded(g_feature, &Beside, &g);
    }
    Original(o_ChaseAction, kChaseAction)(gods, edx, figure, walk);
    if (On()) {
        core::diag::Guarded(g_feature, &OnTheWay, &g);
    }
}

void __fastcall DragonFollow_detour(void *monsters, void *edx, int figure)
{
    if (On()) {
        Going g{monsters, figure};
        core::diag::Guarded(g_feature, &DragonGoes, &g);
        if (g.went) {
            return;
        }
    }
    Original(o_DragonFollow, kDragonFollow)(monsters, edx, figure);
}

void ReadEntering(void *p)
{
    Entering &e = *static_cast<Entering *>(p);
    e.appear = *kAppearFlag;
    e.ares = OwnAres(e.figure);
    if (e.ares && e.figure == g_walking && Get<short>(Record(e.figure), kTarget) > 0) {
        const unsigned bits = Get<unsigned>(Record(e.figure), kBits) | kKeepTarget; // on his way, the target still there
        std::memcpy(Record(e.figure) + kBits, &bits, sizeof(bits));
        return;
    }
    if (e.ares && EnemiesOnLand() && NearestEnemy(e.figure) == 0) {
        // Enemies, but none he may pick now (on a building, for example): the game would make him disappear, and the
        // Dragon with him. He walks on instead, as after a hit, and is asked again each tick.
        e.stays = true;
        ++g_counts.stays;
        Function<RouteRemove_fn>(kRouteRemove)(e.figure, 1);
        Record(e.figure)[kAction] = kWalk;
    }
}

void OnFoot(void *p)
{
    const Entering &e = *static_cast<const Entering *>(p);
    unsigned char *r = Record(e.figure);
    if (r[kAction] != kFight || (r[kBits] & 4) == 0) {
        return; // nobody to fight, or near enough: he walks already
    }
    r[kBits] = static_cast<unsigned char>(r[kBits] & ~kTeleportBits);
    std::memset(r + kSinceEntering, 0, 4);
    *kAppearFlag = e.appear;
    ++g_counts.onFoot;
}

bool Apply(int, const char *v, bool initial)
{
    const bool on = std::strcmp(v, "on") == 0;
    if (!initial && on != g_setting) {
        core_log("zeus: Ares defends the city: %s (so far: Ares went %ld times, stayed on foot %ld times, threw on his "
                 "way %ld times, walked on %ld times, was blocked %ld times, went beside an enemy %ld times, the Dragon "
                 "went %ld times)",
                 on ? "on" : "off", g_counts.ares, g_counts.onFoot, g_counts.throws, g_counts.stays, g_counts.blocked,
                 g_counts.beside, g_counts.dragon);
    }
    g_setting = on;
    return true;
}

} // namespace

void RegisterSettings()
{
    using core::settings::Effect;
    using core::settings::Item;
    using core::settings::Type;
    const int i = core::settings::Register(Item{
        "gameplay", "ares_defends", "Ares defends the city",
        "on: when enemy soldiers are on land in your city, your Ares walks to them and fights until none are left, or "
        "teleports if there is no way on foot. The Dragon attacks them right away too when it walks with him. If Ares is "
        "in his sanctuary, he joins the fight the next time he comes out, within a month. Ares kills an ordinary soldier "
        "with one hit and soldiers can't hurt him, so invasions become much easier to beat. off (default): Ares only "
        "fights enemies he runs into on his way, as in the original game. It needs a finished sanctuary to Ares with "
        "priests and regular sacrifices.",
        Type::Bool, "off", Effect::Live, true, true, 0, 0, 0, nullptr, nullptr, nullptr, 0});
    core::settings::OnChange(i, &Apply);
}

void Attach()
{
    const char *why = nullptr;
    for (const Site *s : {&kWalkCheck, &kEngageAction, &kChaseAction, &kDragonFollow, &kSetAction, &kEnemiesPresent,
                          &kNearestEnemy, &kSanctuaryActive, &kRouteRemove, &kReach, &kLink}) {
        if (!Matches(*s)) {
            why = s->name;
            break;
        }
    }
    if (why) {
        core_log("zeus: Ares defends the city: %s does not match: as in the original", why);
        core::diag::Disable(g_feature, "a site does not match");
        return;
    }
    if (!god_appear_sound::EngageEnterHooked() || !Install(kWalkCheck, &WalkCheck_detour, o_WalkCheck) ||
        !Install(kEngageAction, &EngageAction_detour, o_EngageAction) ||
        !Install(kChaseAction, &ChaseAction_detour, o_ChaseAction) ||
        !Install(kDragonFollow, &DragonFollow_detour, o_DragonFollow)) {
        core_log("zeus: Ares defends the city: not every hook could be installed: as in the original");
        core::diag::Disable(g_feature, "a hook could not be installed");
        return;
    }
    g_attached = true;
    core_log("zeus: Ares defends the city: %s", g_setting ? "on" : "off (as in the original)");
}

bool Active()
{
    return On();
}

bool BeforeEnter(Entering &e, int figure)
{
    if (!On()) {
        return false;
    }
    e.figure = figure;
    core::diag::Guarded(g_feature, &ReadEntering, &e);
    return e.stays;
}

void AfterEnter(Entering &e)
{
    if (e.ares && On()) {
        core::diag::Guarded(g_feature, &OnFoot, &e);
    }
}

const Detour *Detours(int *count)
{
    static const Detour kDetours[] = {
        {&kWalkCheck, reinterpret_cast<void *>(&WalkCheck_detour)},
        {&kEngageAction, reinterpret_cast<void *>(&EngageAction_detour)},
        {&kChaseAction, reinterpret_cast<void *>(&ChaseAction_detour)},
        {&kDragonFollow, reinterpret_cast<void *>(&DragonFollow_detour)},
    };
    *count = static_cast<int>(sizeof(kDetours) / sizeof(kDetours[0]));
    return kDetours;
}

bool Attached()
{
    return g_attached;
}

void SetForTest(bool on)
{
    g_attached = true;
    Apply(0, on ? "on" : "off", false);
}

} // namespace zeus::ares_defends
