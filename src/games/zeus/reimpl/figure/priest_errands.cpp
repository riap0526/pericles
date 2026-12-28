// A sanctuary's priests of Zeus.exe 2.1.4.0 (SHA256
// 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57) sent out and arriving, written from the
// disassembly (0x4e97d0, 0x4e99f0).
//
// The code follows the original's instructions: every conditional jump has a mark on each side (the even one where the
// jump is taken), reads and writes have the original's width, order and number, and eax is returned whole, also where
// it is only what the last instruction left. The sides the original cannot reach have no mark (each says why); the
// other sides of those jumps have the last numbers. A number read from a record is used as it is. ecx, edx and the
// flags are not reproduced.
#include "games/zeus/reimpl/figure/priest_errands.h"

#include "games/zeus/reimpl/building/monument_parts.h"
#include "games/zeus/reimpl/event_shared_helpers.h"
#include "games/zeus/reimpl/figure/figure_making.h"
#include "games/zeus/reimpl/figure/figure_routes.h"
#include "games/zeus/reimpl/figure/priest_altar.h"
#include "games/zeus/reimpl/figure/record_access.h"
#include "games/zeus/reimpl/population_houses.h"

namespace zeus::reimpl {

using core::reimpl::Branch;
using core::reimpl::Branches;
using core::reimpl::Callee;
using core::reimpl::Calls;
using core::reimpl::Cdecl;
using core::reimpl::Function;
using core::reimpl::Ours;
using core::reimpl::Region;
using core::reimpl::Replaced;
using core::reimpl::Stateful;
using core::reimpl::Twice;
using core::site::Function;

namespace {

using namespace records;

using OneFn = int(__cdecl *)(int);
// 0x4d8990 reads only the figure; its callers here push a 1 after it.
using RouteRemoveFn = int(__cdecl *)(int figure, int unread);
// 0x4ea450 reads only the first three; its callers push the figure as well.
using RoadTileFn = int(__cdecl *)(int building, int *x, int *y, int unread);
using TakeFn = int(__cdecl *)(int building, int *good);

constexpr u32 kDayOfMonth = 0x91ec0c; // dword, 0 .. 15
constexpr int kPriest = 0x41, kCarrier = 4;
constexpr s32 kFirstStore = 0x39; // the kinds the jump table is for: 0x39 .. 0x3e

} // namespace

const core::site::Site kStorageTake400Site{"storage_take_400_any", 0x4e9e50,
                                           {0x83, 0xec, 0x08, 0x53, 0x55, 0x8b, 0x6c, 0x24}};

// 0x4e97d0. The countdown +0x32 is one byte: 0 less 1 is 255, and the next priest comes once it is below 20 again
// (by itself, or after 0x4e9750, which sets it to 0x16). A
// sanctuary without an entrance (0x4ea3f0 answers 0) uses the building 0's +0x26 and +0x28. Marks: 0, 1 no priest yet
// (0x4e97fa); 2, 3 not the month's first day (0x4e9808); 4, 5 the countdown is 20 or more (0x4e9811); 6, 7 no altar
// (0x4e9854); 8, 9 the altar is in use (0x4e985f); 10, 11 no more priests allowed (0x4e987a); 12, 13 workers missing
// (0x4e988b); 14, 15 no figure made (0x4e98b5); 16, 17 more may come (0x4e9908).
int __cdecl SanctuarySpawnPriest(int building)
{
    const u32 b = BuildingAt(building);
    u32 had = 0;                // the local at [esp + 0x13]
    if (Byte(b + 0x9e) == 0) { // 0x4e97f1
        Branch(0);
    }
    else {
        Branch(1);
        had = 1;
    }
    const u32 day = Dword(kDayOfMonth); // 0x4e9801
    if (day != 0) {
        Branch(2);
    }
    else {
        Branch(3);
        SetByte(b + 0x32, Byte(b + 0x32) - 1u); // 0x4e980a
    }
    if (Byte(b + 0x32) >= 0x14) { // 0x4e980d
        Branch(4);
        return S(WithLow(day, had));
    }
    Branch(5);
    const s32 altar = Function<OneFn>(kBuildingAltarPart)(building); // 0x4e9818
    const u32 a = BuildingAt(altar);
    const s32 entrance = Function<OneFn>(kSanctuaryEntrancePart)(building); // 0x4e9833, also without an altar
    const u32 e = BuildingAt(entrance);
    if (altar == 0) { // 0x4e9854
        Branch(6);
        return S(WithLow(e, had));
    }
    Branch(7);
    if (Word(a + 0x50) != 0) { // 0x4e985a
        Branch(8);
        return S(WithLow(e, had));
    }
    Branch(9);
    const s32 most = Function<OneFn>(kBuildingClass3Level)(building); // 0x4e9866
    if (static_cast<s32>(Byte(b + 0x9e)) >= most) {                   // 0x4e9878
        Branch(10);
        return S(WithLow(U(most), had));
    }
    Branch(11);
    const u32 full = U(Function<OneFn>(kBuildingWorkersFull)(building)); // 0x4e9881
    if ((full & 0xffu) == 0) {
        Branch(12);
        return S(WithLow(full, had));
    }
    Branch(13);
    const s32 y = SignedWord(e + 0x28); // 0x4e989b
    const s32 x = SignedWord(e + 0x26);
    const s32 made = Function<FigureCreateFn>(kFigureCreateSite)(Byte(b + 1), kPriest, x, y, 0, 1); // 0x4e98ab
    if (made == 0) {                                                                                // 0x4e98b5
        Branch(14);
        return S(had);
    }
    Branch(15);
    const u32 f = FigureAt(made);
    SetByte(f + 0x38, 6); // 0x4e98c8
    SetWord(f + 0x5a, U(building));
    SetWord(f + 0x36, 0xa);
    SetDword(f + 0x15c, Byte(b + 0x9e));    // 0x4e98dc
    SetByte(b + 0x9e, Byte(b + 0x9e) + 1u); // 0x4e98ea
    SetByte(a + 0xa1, Byte(a + 0xa1) + 1u); // 0x4e98fa
    if (Byte(b + 0x9e) != U(most)) {        // 0x4e9906
        Branch(16);
    }
    else {
        Branch(17);
        SetByte(a + 0x9f, 0); // 0x4e990a
    }
    return S(WithLow(f, 1)); // 0x4e9914
}

namespace {

// 0x4e9d55: the errand has come to nothing. eax: what it held at the jump there, al 0.
int BackToIdle(u32 p, u32 eax)
{
    SetByte(p + 0x38, 6);
    SetWord(p + 0x82, 0);
    SetWord(p + 0x5e, 0);
    SetWord(p + 0x36, 0);
    return S(eax & ~0xffu);
}

} // namespace

// 0x4e99f0. The way to the animal is written twice in the original, once for each group of kinds, and so it is here.
// The storage's 400 are taken before the carrier is made: without a free figure they are gone, and the priest, whose
// state stays, takes the next 400 at the next call.
// Marks: 0, 1 not the state 7 (0x4e9a14); 2, 3 the animal is not alive (0x4e9a39); 4, 5 it is of the kind 0x31
// (0x4e9a44); 6, 7 0x32 (0x4e9a4c); 8, 9 not 0x4c (0x4e9a54).
// The kind 0x4c: 10, 11 another has claimed it (0x4e9a60); 12, 13 its x is not where the priest goes (0x4e9a70); 14, 15
// its y is (0x4e9a7a); 16, 17 the priest's +0x39 is 0 (0x4e9a7f); 18, 19 its direction is below 8 (0x4e9a85); 20, 21
// they are not on one tile (0x4e9aa6); 22, 23 its +0xb is not 2 (0x4e9ab5).
// The other two: 24, 25 another has claimed it (0x4e9bab); 26, 27 x (0x4e9bbb); 28, 29 y (0x4e9bc5); 30, 31 +0x39
// (0x4e9bca); 32, 33 the direction (0x4e9bd0); 34, 35 the tile (0x4e9bf1).
// Not the state 7: 36, 37 not 8 either (0x4e9c26); 38, 39 the building's kind is outside 0x39 .. 0x3e (0x4e9c4c); 40,
// 41 the priest's direction is not 8 (0x4e9c67); 42, 43 the storage has not got 400 (0x4e9c85); 44, 45 no figure made
// (0x4e9cb0). The jump table at 0x4e9d74: 46 a storage (0x39, 0x3a, 0x3d, 0x3e: 0x4e9c63); 47 none (0x3b, 0x3c:
// 0x4e9c55).
// Four sides have no mark. 0x4e9ae3, 0x4e9b55 and 0x4e9d07 jump when 0x4ea450 answers 0, and it always answers 1 (its
// only way out sets al to 1 at 0x4ea488); where they do not jump: 48, 49, 50. 0x4e9c5d does not jump for the kind
// 0x39, which the table has sent to 0x4e9c63 before; where it jumps: 51.
int __cdecl PriestCollectOffering(int figure)
{
    const u32 p = FigureAt(figure);
    const u32 state = Byte(p + 0x38); // 0x4e9a0b
    if (state == 7) {
        Branch(1);
        const s32 target = SignedWord(p + 0x82); // 0x4e9a1a
        const u32 t = FigureAt(target);
        if (Byte(t + 0xe) != 1) { // 0x4e9a29
            Branch(2);
            return BackToIdle(p, U(target));
        }
        Branch(3);
        const u32 kind = Byte(t + 0xa); // 0x4e9a3f
        bool small = false;
        if (kind == 0x31) { // 0x4e9a42
            Branch(4);
            small = true;
        }
        else {
            Branch(5);
            if (kind == 0x32) { // 0x4e9a4a
                Branch(6);
                small = true;
            }
            else {
                Branch(7);
            }
        }
        if (!small) {
            if (kind != 0x4c) { // 0x4e9a52
                Branch(8);
                return BackToIdle(p, U(target));
            }
            Branch(9);
            if (Dword(t + 0x138) != U(figure)) { // 0x4e9a5a
                Branch(10);
                return BackToIdle(p, U(target));
            }
            Branch(11);
            const u16 toX = Word(t + 0x14); // 0x4e9a66
            bool there = false;             // the priest goes where the animal is
            if (Word(p + 0x24) != toX) {    // 0x4e9a6c
                Branch(12);
            }
            else {
                Branch(13);
                const u16 toY = Word(p + 0x26);
                if (toY == Word(t + 0x16)) { // 0x4e9a76
                    Branch(14);
                    there = true;
                }
                else {
                    Branch(15);
                }
            }
            if (!there) {
                bool anew = true;
                if (Byte(p + 0x39) == 0) { // 0x4e9a7c
                    Branch(16);
                }
                else {
                    Branch(17);
                    if (SignedByte(p + 0x11) < 8) { // 0x4e9a81
                        Branch(18);
                        anew = false;
                    }
                    else {
                        Branch(19);
                    }
                }
                if (anew) {
                    SetWord(p + 0x24, toX);                                    // 0x4e9a87
                    SetWord(p + 0x26, Word(t + 0x16));                         // 0x4e9a92
                    Function<RouteRemoveFn>(kFigureRouteRemove)(figure, 1); // 0x4e9a96
                }
            }
            const u32 tile = Dword(p + 0x20), itsTile = Dword(t + 0x20); // 0x4e9a9e
            if (tile != itsTile) {
                Branch(20);
                return S(itsTile & ~0xffu);
            }
            Branch(21);
            const u8 sub = Byte(t + 0xb);  // 0x4e9aac
            SetWord(t + 0x68, U(figure)); // 0x4e9aaf
            int x, y;                      // both only written by 0x4ea450
            u32 eax;
            if (sub != 2) { // 0x4e9ab5
                Branch(22);
                SetByte(t + 0x38, 0x14); // 0x4e9b31
                SetDword(t + 0x138, U(figure));
                eax = U(Function<RoadTileFn>(kSanctuaryAltarRoadTile)(SignedWord(p + 0x5a), &x, &y, figure));
                if ((eax & 0xffu) == 0) { // 0x4e9b55: never (no mark; kept as the original has it)
                    return S(eax & ~0xffu);
                }
                Branch(49);
                SetWord(p + 0x24, U(x)); // 0x4e9b68
                SetWord(p + 0x26, U(y));
                eax = U(Function<RouteRemoveFn>(kFigureRouteRemove)(figure, 1)); // 0x4e9b70
                const u16 link = Word(p + 0x82);
                const u8 facing = Byte(p + 0x12);
                SetByte(p + 0x38, 0xa); // 0x4e9b84
                SetWord(p + 0x5c, link);
                SetByte(p + 0x01, 0);
                SetByte(p + 0x11, facing);
                SetDword(p + 0x164, Byte(t + 0xa)); // 0x4e9b96
                return S((eax & 0xffff0000u) | (link & 0xff00u));
            }
            Branch(23);
            SetByte(t + 0x38, 0x15); // 0x4e9ab7
            SetDword(t + 0x138, U(figure));
            SetWord(t + 0x36, 0);
            const s32 home = SignedWord(p + 0x5a);
            SetByte(p + 0x38, 0xe);                                                                   // 0x4e9ad5
            eax = U(Function<RoadTileFn>(kSanctuaryAltarRoadTile)(home, &x, &y, figure)); // 0x4e9ad9
            if ((eax & 0xffu) != 0) { // 0x4e9ae3: always (no mark on the other side)
                Branch(48);
                SetWord(p + 0x24, U(x)); // 0x4e9af2
                SetWord(p + 0x26, U(y));
                eax = U(Function<RouteRemoveFn>(kFigureRouteRemove)(figure, 1)); // 0x4e9afa
                SetWord(p + 0x3e, 1);
            }
            const u8 facing = Byte(p + 0x12); // 0x4e9b08
            const u16 link = Word(p + 0x82);
            SetByte(p + 0x11, facing);
            SetByte(p + 0x01, 0);
            SetDword(p + 0x164, Byte(t + 0xa)); // 0x4e9b1d
            SetWord(p + 0x5c, link);
            return S((eax & 0xffff0000u) | (link & 0xff00u));
        }
        if (Dword(t + 0x138) != U(figure)) { // 0x4e9ba5
            Branch(24);
            return BackToIdle(p, U(target));
        }
        Branch(25);
        const u16 toX = Word(t + 0x14); // 0x4e9bb1
        bool there = false;
        if (Word(p + 0x24) != toX) { // 0x4e9bb7
            Branch(26);
        }
        else {
            Branch(27);
            const u16 toY = Word(p + 0x26);
            if (toY == Word(t + 0x16)) { // 0x4e9bc1
                Branch(28);
                there = true;
            }
            else {
                Branch(29);
            }
        }
        if (!there) {
            bool anew = true;
            if (Byte(p + 0x39) == 0) { // 0x4e9bc7
                Branch(30);
            }
            else {
                Branch(31);
                if (SignedByte(p + 0x11) < 8) { // 0x4e9bcc
                    Branch(32);
                    anew = false;
                }
                else {
                    Branch(33);
                }
            }
            if (anew) {
                SetWord(p + 0x24, toX);                                    // 0x4e9bd2
                SetWord(p + 0x26, Word(t + 0x16));                         // 0x4e9bdd
                Function<RouteRemoveFn>(kFigureRouteRemove)(figure, 1); // 0x4e9be1
            }
        }
        const u32 tile = Dword(p + 0x20), itsTile = Dword(t + 0x20); // 0x4e9be9
        if (tile != itsTile) {
            Branch(34);
            return S(tile & ~0xffu);
        }
        Branch(35);
        const u8 facing = Byte(p + 0x12); // 0x4e9bf7
        SetByte(p + 0x38, 9);
        SetByte(p + 0x01, 0);
        SetByte(p + 0x11, facing);
        SetDword(p + 0x164, Byte(t + 0xa)); // 0x4e9c09
        SetByte(t + 0x0e, 2);
        SetWord(p + 0x82, 0);
        return S(tile & ~0xffu);
    }
    Branch(0);
    if (state != 8) { // 0x4e9c24
        Branch(36);
        return BackToIdle(p, U(figure) * 97u); // 0x4e99fb .. 0x4e9a02
    }
    Branch(37);
    const s32 store = SignedWord(p + 0x5e); // 0x4e9c2c
    const u32 b = BuildingAt(store);
    const u32 place = U(SignedWord(b + 0x10)) - U(kFirstStore); // 0x4e9c3f
    bool storage = false;
    if (place > 5) { // 0x4e9c4c
        Branch(38);
    }
    else {
        Branch(39);
        switch (place) { // 0x4e9c4e
        case 2:
        case 3:
            Branch(47);
            break;
        default: // 0, 1, 4, 5
            Branch(46);
            storage = true;
            break;
        }
    }
    if (!storage) {
        if (Word(b + 0x10) != U(kFirstStore)) { // 0x4e9c5d: always (no mark on the other side)
            Branch(51);
            return BackToIdle(p, place);
        }
    }
    if (Byte(p + 0x11) != 8) { // 0x4e9c63
        Branch(40);
        return S(place & ~0xffu);
    }
    Branch(41);
    int good = 7;                                                                // 0x4e9c71: never read as such
    const u32 taken = U(Function<TakeFn>(kStorageTake400Site)(store, &good)); // 0x4e9c7b
    if ((taken & 0xffu) == 0) {
        Branch(42);
        return BackToIdle(p, taken);
    }
    Branch(43);
    const s32 fromY = SignedWord(p + 0x16); // 0x4e9c8b
    const s32 fromX = SignedWord(p + 0x14);
    const s32 made =
        Function<FigureCreateFn>(kFigureCreateSite)(Byte(b + 1), kCarrier, fromX, fromY, 4, 1); // 0x4e9ca4
    if (made == 0) {                                                                            // 0x4e9cb0
        Branch(44);
        return 0;
    }
    Branch(45);
    const u32 c = FigureAt(made);
    SetByte(c + 0x38, 0x12); // 0x4e9cc6
    SetWord(c + 0x74, 400);
    SetWord(c + 0x68, U(figure));
    SetByte(c + 0x0b, U(good)); // 0x4e9cd8
    const u8 facing = Byte(p + 0x12);
    SetDword(p + 0x128, U(made));
    SetByte(p + 0x11, facing);
    const s32 home = SignedWord(p + 0x5a); // 0x4e9ce7
    SetByte(p + 0x38, 0xb);
    SetByte(p + 0x01, 0);
    int x, y;
    const int found = Function<RoadTileFn>(kSanctuaryAltarRoadTile)(home, &x, &y, figure); // 0x4e9cfd
    if ((U(found) & 0xffu) != 0) { // 0x4e9d07: always (no mark on the other side)
        Branch(50);
        SetWord(p + 0x24, U(x)); // 0x4e9d16
        SetWord(p + 0x26, U(y));
        SetWord(p + 0x5e, 0);
    }
    else {
        SetWord(p + 0x26, 0); // 0x4e9d37
        SetWord(p + 0x24, 0);
        SetWord(p + 0x5e, 0);
    }
    return S(U(Function<RouteRemoveFn>(kFigureRouteRemove)(figure, 1)) & ~0xffu); // 0x4e9d22 (0x4e9d43)
}

namespace {

// What the search for the altar, for the entrance and the two questions about the sanctuary name in their
// registrations: which building each model object was last asked about, and a dword none of them writes.
constexpr Region kUnwritten{0x91ea0c, 4};

const Region kSpawnWrites[] = {ZEUS_FIGURE_CREATE_WRITES, BuildingField(0x32, 1), BuildingField(0x9e, 2),
                               BuildingField(0xa1, 1),    kModelBuildingWrites,   kUnwritten};
const Callee kSpawnCallees[] = {Ours(kBuildingAltarPart), Ours(kSanctuaryEntrancePart), Ours(kBuildingClass3Level),
                                Ours(kBuildingWorkersFull), Twice(kFigureCreateSite)};

// Besides the figures (every field it writes is in their records): the routes' owners, and what taking goods out of a
// storage writes: the room +0x56 and the goods +0x58 .. +0x67 of the kind 0x39, the loads +0x3c of the other kinds'
// spaces with their images on the map's tiles, and the city's stock (0x488b20's: two tables and the third behind the
// second, 36 goods each).
const Region kCollectWrites[] = {ZEUS_FIGURE_CREATE_WRITES,
                                 {::zeus::kRouteOwnerTable.address, 2, ::zeus::kRouteOwnerTable.size,
                                  ::zeus::kRouteOwnerTable.count},
                                 BuildingField(0x3c, 2),
                                 BuildingField(0x56, 18),
                                 {0xd4cfc8, 228 * 228 * 4},
                                 {0xfe9844, 36 * 4},
                                 {0xfeb2ac, 2 * 36 * 4},
                                 kModelBuildingWrites,
                                 kUnwritten};
const Callee kCollectCallees[] = {Ours(kFigureRouteRemove), Ours(kSanctuaryAltarRoadTile), Twice(kStorageTake400Site),
                                  Twice(kFigureCreateSite)};

} // namespace

const Replaced kSanctuarySpawnPriest{"priest_spawn", 0x4e97d0, {0x51, 0x53, 0x55, 0x8b, 0x6c, 0x24, 0x10, 0x56},
                                     Cdecl(1), Stateful(&SanctuarySpawnPriest, kSpawnWrites), Calls(kSpawnCallees),
                                     Branches(18)};
const Replaced kPriestCollectOffering{"priest_collect", 0x4e99f0, {0x83, 0xec, 0x08, 0x53, 0x55, 0x8b, 0x6c, 0x24},
                                      Cdecl(1), Stateful(&PriestCollectOffering, kCollectWrites),
                                      Calls(kCollectCallees), Branches(52)};

} // namespace zeus::reimpl
