// The offline comparison's inputs for what an agora's vendor takes and for its carriers (offline_vendor_inputs.h).
// Zeus.exe 2.1.4.0, SHA-256 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57.
//
// What the original trusts, and is kept here:
//   - The vendor follows no figure (+0x68 is 0): 0x4ce740 never comes back for one that does. Its state is not 0, so
//     that its own number is not handed out, and it stands on a tile of the map.
//   - The parts of a storage are buildings of the table, a part's tile is on the map, and what it holds is a good or
//     nothing: 0x488b20 takes the loads off a ledger's dword by the good.
//   - The first six words from +0x56 on of an armament's source are figures of the table: 0x4cf270 writes the state of
//     the one it lets go. The source is of the kind 0x85, whose words are renumbered with the figures in the larger
//     layout.
//   - A racetrack (the kind 0xc7) has four parts or more ([0x782f18]): with fewer 0x4ceb40 reads the address 0x10 and
//     faults, on both sides alike, so such an input would compare nothing. Homes of other kinds get the lower counts.
//
// The images of a storage's parts are read through two pointers to memory the game allocates: two small tables stand
// in for it, the same for both sides.
#include "games/zeus/reimpl/offline/offline_vendor_inputs.h"

#include "games/zeus/reimpl/offline/offline_people_state.h"

#include <algorithm>
#include <iterator>

namespace zeus::reimpl::offline {

namespace {

using namespace people;

constexpr DWORD kNotMoved = 0xfe94dc;   // a dword a good from the good -1 on: the city does not move it
constexpr DWORD kTrackParts = 0x782f18; // dword: how many parts of a racetrack there are
constexpr DWORD kStorageRecords = 0x9214f8, kStorageRecordSize = 0x10c, kGoodStates = 0xc4;
constexpr DWORD kGranaryLedger = 0xfeb088, kOtherLedger = 0xfe9844, kStoreLedgers = 0xfeb2ac;
constexpr DWORD kFoodCount = 0x10dfda8, kFoodList = 0x10dfdac; // a dword; the dwords after it
constexpr DWORD kTileImages = 0xd4cfc8;                        // a dword a tile
constexpr int kVendorKind = 0x25, kGranaryKind = 0x39, kArmamentKind = 0x85, kTrackKind = 0xc7;
constexpr int kStockSlots = 20;

enum class Kind { kFood, kGoods, kArmament, kArms };
Kind KindOf(VendorCartInput which)
{
    switch (which) {
    case kVendorCartFoodSlot:
    case kVendorCartFoodTake:
    case kVendorCartFoodMake: return Kind::kFood;
    case kVendorCartGoodsSlot:
    case kVendorCartGoodsTake:
    case kVendorCartGoodsMake: return Kind::kGoods;
    case kVendorCartArmamentSlot:
    case kVendorCartArmamentTake:
    case kVendorCartArmamentMake: return Kind::kArmament;
    default: return Kind::kArms;
    }
}
bool Makes(VendorCartInput which) { return which >= kVendorCartArmsMake; }

// The good of a stock slot, as the four tables of the exe have it.
constexpr int kGoodOf[kStockSlots] = {7,   6,    5,  4,  3,  1,   2,  8,  0x15, 0x14,
                                      0xe, 0x12, -1, -1, -1, 0xf, -1, -1, -1,   0x16};
int GoodOf(int stockSlot) { return stockSlot >= 0 && stockSlot < kStockSlots ? kGoodOf[stockSlot] : -1; }

// A word of a building, k words from a field on (k may be below 0).
DWORD WordAt(int n, DWORD field, int k) { return Building(n, field) + static_cast<DWORD>(k) * 2u; }

void ImageTables(Feed &f)
{
    constexpr struct {
        DWORD pointer, size, first;
    } kTables[] = {{0x15479bc, 0x120, 0x01000000}, {0x12e2cfc, 0x400, 0x02000000}};
    for (const auto &t : kTables) {
        const DWORD at = f.Scratch(t.size);
        if (!at) {
            f.Note("vendor: no scratch memory for the image tables (the image paths fault in both sides)");
            return;
        }
        for (DWORD i = 0; i < t.size; i += 4) {
            *f.At<u32>(at + i) = t.first + i * 0x10u;
        }
        f.Commit(at, t.size);
        *f.At<u32>(t.pointer) = at;
        f.Commit(t.pointer, 4);
    }
}

// The slot of the case: every one of the table and those around it in turn, and as often one the function gets.
int StockSlot(Feed &f, Kind kind, int i)
{
    if (i % 2 == 0) {
        return i / 2 % (kStockSlots + 4) - 2; // -2 .. 0x15
    }
    switch (kind) {
    case Kind::kFood: return f.Rnd(0, 7);
    case Kind::kGoods: return f.Rnd(8, 0xb);
    case Kind::kArmament: return 0xf;
    default: return 0x13;
    }
}
// The same for a good given by its number.
int AnyGood(Feed &f, Kind kind, int i)
{
    return i % 2 == 0 ? i / 2 % 26 - 1 : GoodOf(StockSlot(f, kind, 1)); // -1 .. 0x18
}

int Amount(Feed &f, Kind kind)
{
    return kind == Kind::kFood ? Choose(f, {0, 0, 0, 100, 300, 700, 799, 800, 1000, 1099, 1100, -50, f.Rnd(0, 1200), Spread(f, 1200)})
                               : Choose(f, {0, 0, 0, 100, 250, 300, 399, 400, 401, -100, f.Rnd(0, 500), Spread(f, 500), Spread(f, 500)});
}

// The five slots of a figure: this one of them buys for stockSlot and has so much; the others hold something else.
void Slots(State &s, int figure, int which, int stockSlot, int amount)
{
    Feed &f = s.feed();
    for (int k = 0; k < 5; ++k) {
        s.Long(Figure(figure, 0x9c + static_cast<DWORD>(k) * 4), k == which ? stockSlot : f.Rnd(-1, kStockSlots - 1));
        s.Long(Figure(figure, 0xc4 + static_cast<DWORD>(k) * 4), k == which ? amount : f.Rnd(1, 700));
    }
}

// A vendor on a tile of the map, the last one now and then; half the time it is the first figure there.
void MakeVendor(State &s, int n)
{
    Feed &f = s.feed();
    const int first = std::clamp(Get<s32>(f, kMapFirst), 0, kTiles - 1);
    const int most = kTiles - 1 - first;
    int x = f.Rnd(0, 59), y = f.Rnd(0, 59);
    if (OneIn(f, 8) || y * kRow + x > most) {
        x = most % kRow;
        y = most / kRow;
    }
    const int tile = first + y * kRow + x;
    s.Byte(Figure(n, 0xa), kVendorKind);
    s.Byte(Figure(n, 0xe), 1);
    s.Word(Figure(n, 0x14), x);
    s.Word(Figure(n, 0x16), y);
    s.Word(Figure(n, 0x5a), OneIn(f, 12) ? kGameBuildings - 1 : f.Rnd(1, kGameBuildings - 1));
    s.Word(Figure(n, 0x68), 0);
    if (OneIn(f, 2)) {
        s.Long(Figure(n, 0x20), tile);
        s.Word(Figure(n, 0x08), 0);
        s.Word(kTileFigures + static_cast<DWORD>(tile) * 2, n);
    }
}

// What the home has of each slot, and what else says how much more it takes.
void MakeHome(State &s, Kind kind, int n)
{
    Feed &f = s.feed();
    const bool track = kind == Kind::kArmament && OneIn(f, 2);
    s.Byte(Building(n, 0), 1);
    s.Word(Building(n, 0x10), track ? kTrackKind : Choose(f, {0x45, 0x49, 0x10, 0xc6, 0xc8}));
    s.Long(kTrackParts, track ? Choose(f, {4, 11, 12, 23, 24, 35, 36, 59, 60, 99, 100, 199, 200, 1000})
                              : Choose(f, {0, 1, 3, 4, 200}));
    for (int slot = -2; slot < kStockSlots + 2; ++slot) {
        s.Word(WordAt(n, 0x56, slot), Choose(f, {0, 0, 0, 1, 50, 100, 200, 300, 399, 400}));
    }
    if (kind == Kind::kFood) { // what 0x40cac0 sums up
        s.Long(kFoodCount, f.Rnd(0, 9));
        for (DWORD k = 0; k < 10; ++k) {
            s.Long(kFoodList + k * 4, OneIn(f, 5) ? Choose(f, {0, 9, 0x15, -1}) : f.Rnd(1, 8));
        }
    }
}

// A storage and its parts, often with less than all it has room for of the good, now and then with too few parts.
// The parts are neither the storage nor the vendor's home.
void MakeStorage(State &s, int n, int good, int home)
{
    Feed &f = s.feed();
    const int kind = OneIn(f, 20) ? 0x10 : Choose(f, {0x3a, 0x3d, 0x3e});
    const int parts = kind == 0x3d || kind == 0x3e ? 15 : 8;
    const int length = OneIn(f, 15) ? f.Rnd(0, parts - 1) : parts;
    int first = 0;
    do {
        first = f.Rnd(2000, kGameBuildings - 20);
    } while ((n >= first && n < first + parts) || (home >= first && home < first + parts));
    const int rare = f.Rnd(1, 8);
    const int record = OneIn(f, 8) ? 199 : f.Rnd(0, 199);
    s.Word(Building(n, 0x10), kind);
    s.Word(Building(n, 0x38), 0);
    s.Byte(Building(n, 0xd1), record);
    for (int g = 0; g < 23; ++g) {
        s.Byte(kStorageRecords + static_cast<DWORD>(record) * kStorageRecordSize + kGoodStates + static_cast<DWORD>(g),
               Choose(f, {5, 6, 7, 8, 9}));
    }
    int at = n;
    for (int k = 0; k < length; ++k) {
        const int part = first + k, tile = OneIn(f, 20) ? kTiles - 1 : f.Rnd(0, kTiles - 1);
        const bool same = good > 0 && OneIn(f, rare);
        s.Word(Building(at, 0x3a), part);
        s.Byte(Building(part, 0), 1);
        s.Word(Building(part, 0x10), 0x3b);
        s.Word(Building(part, 0x38), n);
        s.Long(Building(part, 0x0c), tile);
        s.Word(Building(part, 0x12), same ? good : f.Rnd(0, 0x16));
        s.Word(Building(part, 0x3c), Choose(f, {0, 1, 50, 100, 100, 200, 300, 399, 400}));
        s.Noise(kTileImages + static_cast<DWORD>(tile) * 4, 4);
        at = part;
    }
    s.Word(Building(at, 0x3a), 0);
    s.Noise(kOtherLedger, 36 * 4);
    s.Noise(kStoreLedgers, 2 * 36 * 4);
}

void MakeSource(State &s, Kind kind, int n, int good, int vendor, int home)
{
    Feed &f = s.feed();
    s.Byte(Building(n, 0), 1);
    switch (kind) {
    case Kind::kFood:
        if (OneIn(f, 2)) {
            MakeStorage(s, n, good, home);
            break;
        }
        s.Word(Building(n, 0x10), kGranaryKind);
        for (int g = -1; g < 0x1a; ++g) { // the pool at the good 0
            s.Word(WordAt(n, 0x56, g),
                   Choose(f, {0, 1, 99, 100, 199, 200, 300, 400, 500, 600, 700, 799, 800, 801, 900, -1}));
        }
        s.Noise(kGranaryLedger, 0x40);
        break;
    case Kind::kGoods: MakeStorage(s, n, good, home); break;
    case Kind::kArmament: {
        s.Word(Building(n, 0x10), kArmamentKind);
        s.Noise(Building(n, 0xa8), 1);
        const int rare = f.Rnd(1, 8), rarer = OneIn(f, 2) ? 8 : f.Rnd(1, 4);
        for (int k = 0; k < 36; ++k) { // 0x40f630 counts them all, 0x4cf270 lets go one of the first six
            int v = OneIn(f, k < 6 ? rare : rarer) ? f.Rnd(1, kCaseFigures) : 0;
            v = v == vendor ? 0 : v;
            s.Word(WordAt(n, 0x56, k), v);
            if (v != 0) {
                s.Byte(Figure(v, 0xe), Choose(f, {1, 1, 1, 2, 2, 0, 3}));
            }
        }
        break;
    }
    default:
        for (const DWORD field : {DWORD{0x74}, DWORD{0xdc}}) {
            s.Word(Building(n, field),
                   Choose(f, {0, 1, 99, 100, 100, 199, 200, 300, 300, 400, 499, 2000, -100, 32767}));
        }
        break;
    }
}

// The goods that stand still: the case's own seldom, the others often, so that another one's dword would show.
void MakeStill(State &s, int good)
{
    Feed &f = s.feed();
    for (int g = -1; g < 0x18; ++g) {
        s.Long(kNotMoved + static_cast<DWORD>(g + 1) * 4,
               g == good ? (OneIn(f, 6) ? Choose(f, {1, 0x100, -1}) : 0) : f.Rnd(0, 1));
    }
}

// The number the vendor's record will have when the larger layout's run renumbers the state, for a pointer to it,
// which nothing renumbers (the shift as limit_shift::Widest takes it). In the game's own layout the number itself.
int Renumbered(int n)
{
    const int shift = (static_cast<int>(::zeus::kFigureTable.Count()) - kGameFigures) / 16 * 16;
    return n >= 1 && n < kGameFigures ? n + shift : n;
}

bool OneCase(Feed &f, VendorCartInput which, int i)
{
    const Kind kind = KindOf(which);
    State s(f, true);
    Random(s);
    Input in;
    in.asItIs = AnyFreeNumbers(s, kind == Kind::kFood || kind == Kind::kArms ? 8 : 4);
    // The free numbers lie after kCaseFigures and end before the game's last figure.
    const int figures = static_cast<int>(::zeus::kFigureTable.Count());
    const int buildings = static_cast<int>(::zeus::kBuildingTable.Count());
    const int vendor = in.asItIs && OneIn(f, 2) ? f.Rnd(kGameFigures, figures - 1)
                       : OneIn(f, 12)           ? kGameFigures - 1
                       : OneIn(f, 12)           ? 1
                                                : 1 + Spread(f, kCaseFigures - 1);
    const int home = OneIn(f, 12) ? kGameBuildings - 1 : 1 + Spread(f, kGameBuildings - 2);
    int source = in.asItIs && OneIn(f, 2) ? f.Rnd(kGameBuildings, buildings - 1)
                 : OneIn(f, 12)           ? kGameBuildings - 2
                                          : 1 + Spread(f, kGameBuildings - 2);
    while (source == home) {
        source = 1 + Spread(f, kGameBuildings - 2);
    }
    MakeVendor(s, vendor);
    MakeHome(s, kind, home);
    if (Makes(which)) {
        int good = AnyGood(f, kind, i);
        MakeSource(s, kind, source, good, vendor, home);
        if (OneIn(f, 30) && Get<s16>(f, Building(source, 0x10)) != kGranaryKind) {
            good = Choose(f, {-5, 1000, static_cast<int>(0x80000000u)});
        }
        int loads = 0;
        switch (kind) {
        case Kind::kFood: loads = Choose(f, {1, 2, 3, 4, 5, 6, 7, 8, 8, 8, 8, 0, -1, 9, 100}); break;
        case Kind::kArms: // twice the last two in 32 bits is below 0, and 2
            loads = Choose(f, {1, 2, 3, 4, 1, 2, 0, -1, 5, 0x40000000, static_cast<int>(0x80000001u)});
            break;
        default: loads = Choose(f, {1, 2, 3, 4, 2, 3, 4, 4, 0, -1, 5, 100}); break;
        }
        const int before = OneIn(f, 4) ? Choose(f, {0, -1, 0x12345}) : vendor;
        const int args[] = {good, loads, vendor, home, source, before};
        std::copy(std::begin(args), std::end(args), in.args);
    }
    else {
        const int slot = f.Rnd(0, 4), stockSlot = StockSlot(f, kind, i), amount = Amount(f, kind);
        const int good = GoodOf(stockSlot);
        MakeSource(s, kind, source, good, vendor, home);
        MakeStill(s, good);
        Slots(s, vendor, slot, stockSlot, amount);
        // The figure whose turn it is: another one often, with slots of its own, which 0x4ce590 and 0x4ce5e0 look at.
        int turn = vendor;
        if (OneIn(f, 3)) {
            turn = vendor == 1 ? 2 : OneIn(f, 2) ? 1 : vendor - 1;
            if (which == kVendorCartGoodsSlot || which == kVendorCartArmamentSlot) {
                Slots(s, turn, slot, stockSlot, amount);
                Slots(s, vendor, slot, f.Rnd(-1, kStockSlots - 1), f.Rnd(1, 700));
            }
        }
        s.Long(kCurrentFigure, turn);
        if (kind == Kind::kFood) { // counted in the first of the five, whatever the slot
            s.Long(Figure(vendor, 0xc4), OneIn(f, 3) ? Choose(f, {799, 800, 801, -1}) : amount);
        }
        in.args[0] = vendor;
        in.args[1] = home;
        in.args[2] = source;
        switch (which) {
        case kVendorCartFoodTake:
            in.args[3] = stockSlot;
            in.args[4] = static_cast<int>(Figure(in.asItIs ? vendor : Renumbered(vendor), 0xc4));
            in.args[5] = slot;
            break;
        case kVendorCartGoodsTake:
        case kVendorCartArmamentTake: // what it is told the vendor has need not be what it has
            in.args[3] = stockSlot;
            in.args[4] = i % 2 == 0 ? Spread(f, 500) : OneIn(f, 3) ? Amount(f, kind) : amount;
            in.args[5] = slot;
            break;
        default: in.args[3] = slot; break;
        }
    }
    const bool on = f.Compare(in);
    s.Back();
    return on;
}

bool SixFigures(Feed &f, int source)
{
    if (source < 0 || source >= static_cast<int>(::zeus::kBuildingTable.Count())) {
        return false;
    }
    for (int k = 0; k < 6; ++k) {
        const int n = Get<s16>(f, WordAt(source, 0x56, k));
        if (n < 0 || n >= static_cast<int>(::zeus::kFigureTable.Count())) {
            return false;
        }
    }
    return true;
}
bool TrackFaults(Feed &f, int home)
{
    return Get<s16>(f, Building(home, 0x10)) == kTrackKind && Get<s32>(f, kTrackParts) < 4;
}

// The vendors of a real city, each at the building it goes to, as if it had come there: its own slots, the city's own
// free numbers and random numbers.
bool CitysVendors(Feed &f, VendorCartInput which)
{
    const Kind kind = KindOf(which);
    int left = 60 * f.Scale();
    for (int n = 1; n < kGameFigures && left > 0; ++n) {
        const int home = Get<s16>(f, Figure(n, 0x5a)), source = Get<s16>(f, Figure(n, 0x5e));
        if (Get<u8>(f, Figure(n, 0xa)) != kVendorKind || Get<u8>(f, Figure(n, 0xe)) == 0 ||
            Get<s16>(f, Figure(n, 0x68)) != 0 || home <= 0 || home >= kGameBuildings || source <= 0 ||
            source >= kGameBuildings || (kind == Kind::kArmament && (!SixFigures(f, source) || TrackFaults(f, home)))) {
            continue;
        }
        for (int slot = 0; slot < 5 && left > 0; ++slot, --left) {
            const int stockSlot = Get<s32>(f, Figure(n, 0x9c + static_cast<DWORD>(slot) * 4));
            const int amount = Get<s32>(f, Figure(n, 0xc4 + static_cast<DWORD>(slot) * 4));
            Input in;
            if (Makes(which)) {
                const int args[] = {GoodOf(stockSlot), f.Rnd(1, kind == Kind::kFood ? 8 : 4), n, home, source, n};
                std::copy(std::begin(args), std::end(args), in.args);
            }
            else {
                in.args[0] = n;
                in.args[1] = home;
                in.args[2] = source;
                in.args[3] = slot;
                if (which == kVendorCartFoodTake) {
                    in.args[3] = stockSlot;
                    in.args[4] = static_cast<int>(Figure(Renumbered(n), 0xc4));
                    in.args[5] = slot;
                }
                else if (which == kVendorCartGoodsTake || which == kVendorCartArmamentTake) {
                    in.args[3] = stockSlot;
                    in.args[4] = amount;
                    in.args[5] = slot;
                }
            }
            if (!f.Compare(in)) {
                return false;
            }
        }
    }
    return true;
}

// The game's end values come after the inputs, on the state these leave, and name any figure of the city as the vendor.
// 0x4ce740 never comes back for one whose +0x68 is not 0, which a vendor's never is: here no figure's is.
void NoFigureFollowed(Feed &f)
{
    for (int n = 0; n <= kGameFigures; ++n) {
        if (Get<s16>(f, Figure(n, 0x68)) != 0) {
            *f.At<s16>(Figure(n, 0x68)) = 0;
            f.Commit(Figure(n, 0x68), 2);
        }
    }
}

} // namespace

void VendorCartSynthetic(Feed &f, VendorCartInput which)
{
    ImageTables(f);
    const int count = which == kVendorCartGoodsTake ? 900 : which == kVendorCartFoodMake ? 800 : 600;
    for (int i = 0; i < count * f.Scale(); ++i) {
        if (!OneCase(f, which, i)) {
            return;
        }
    }
}

void VendorCartReal(Feed &f, VendorCartInput which)
{
    ImageTables(f);
    if (!CitysVendors(f, which)) {
        return;
    }
    for (int i = 0; i < 120 * f.Scale(); ++i) {
        if (!OneCase(f, which, i)) {
            return;
        }
    }
    if (!Makes(which)) {
        NoFigureFollowed(f);
    }
}

} // namespace zeus::reimpl::offline
