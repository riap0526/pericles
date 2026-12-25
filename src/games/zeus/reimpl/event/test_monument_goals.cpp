// Offline test of games/zeus/reimpl/event/monument_goals (0x525ef0, 0x5875a0, 0x587660), against what the disassembly
// of Zeus.exe 2.1.4.0 says they do, on a copy of the game's address range with fake callees (no game, no DLL). The test
// places its data at addresses it writes as literals, not the implementation's constants.
//
// The callees are fakes that record this and their arguments and answer with junk above al where only al counts.
// Hand-written cases with literals; random states against a second model: eax, all of the copy's memory, the calls,
// only declared bytes written, every branch mark reached. Every state runs a second time with the building table at
// another place, its old place filled with rubbish. This checks our code against our reading of the original; that it
// is the same as the original is shown by the comparison with the exe's own code and in the game.
#include "games/zeus/reimpl/building/test_state_harness.h"
#include "games/zeus/reimpl/event/monument_goals.h"

namespace {

using namespace state_test;
namespace zr = zeus::reimpl;

constexpr u32 kLitBuildings = 0x92e658, kLitBuildingSize = 0x118, kLitTableSize = 4000 * 0x118;
constexpr u32 kLitNewPlace = 0x700000; // where the table goes in the moved runs
constexpr u32 kLitHighest = 0x91ebf8, kLitFound = 0xfe428c, kLitNone = 0xfe32ec, kLitModels = 0xfe5100;
constexpr u32 kLitSettings = 0xffa450, kLitEntries = 0xffa534;
constexpr u32 kLitSlotFn = 0x5875a0, kLitPartsFn = 0x540020, kLitVariantFn = 0x587660;

u32 g_table = kLitBuildings; // where the building table is now
u32 Bld(int n, u32 field)
{
    return g_table + static_cast<u32>(n) * kLitBuildingSize + field;
}

const core::site::MovedRange kMoved[] = {{kLitBuildings, kLitBuildings + kLitTableSize, kLitNewPlace - kLitBuildings}};
void MoveTable(bool there)
{
    const u32 from = g_table, to = there ? kLitNewPlace : kLitBuildings;
    if (from == to) {
        return;
    }
    std::memcpy(Mem(to), Mem(from), kLitTableSize);
    std::memset(Mem(from), 0x6c, kLitTableSize);
    g_table = to;
    core::site::g_moved = there ? kMoved : nullptr;
    core::site::g_movedCount = there ? 1 : 0;
    core::site::g_movedLow = there ? kLitBuildings : 0;
    core::site::g_movedHigh = there ? kLitBuildings + kLitTableSize : 0;
}

// --- the callees

bool g_change = false; // they change the building's type and the highest number, so that a value read once shows

int __thiscall FakeSlot(void *self, int building)
{
    Record(kLitSlotFn, Where(self), static_cast<u32>(building));
    const u32 h = Hash(static_cast<u32>(building), 1) % 7;
    if (g_change) {
        Wr<u16>(Bld(building, 0x10), static_cast<u16>(0x8000u + static_cast<u32>(building)));
    }
    return h == 6 ? 0 : static_cast<int>(1000 + h);
}
int __thiscall FakeParts(void *self, int type)
{
    Record(kLitPartsFn, Where(self), static_cast<u32>(type));
    if (g_change) {
        Wr<s32>(kLitHighest, Rd<s32>(kLitHighest) - 1);
    }
    return static_cast<int>(Hash(static_cast<u32>(type), Rd<u32>(kLitHighest)) % 5) + 1;
}
// this is the caller's own copy of an entry: a pointer of this process, not an address of the game.
int __thiscall FakeVariant(void *self)
{
    u32 copy[3];
    std::memcpy(copy, self, sizeof copy);
    Record(kLitVariantFn, 0, copy[0], copy[1], copy[2]);
    return static_cast<int>(AlIn(Hash(copy[0], 2) | 0x100u, copy[0] >= 0x6b && copy[0] <= 0x6d ? 1 : 0));
}

// --- the models

int ModelLocate()
{
    std::memset(Mem(kLitFound), 0, 24);
    for (int n = 0; n <= Rd<s32>(kLitHighest); ++n) {
        const int type = Rd<s16>(Bld(n, 0x10));
        if (Rd<u8>(Bld(n, 0)) && type >= 0x64 && type <= 0x72) {
            const int slot = FakeSlot(Self(kLitSettings), n);
            Wr<int>(slot ? kLitFound + 4u * static_cast<u32>(slot - 1000) : kLitNone, n);
            n += FakeParts(Self(kLitModels), Rd<s16>(Bld(n, 0x10))) - 1;
        }
    }
    return Rd<int>(kLitHighest);
}
int ModelSlot(int building)
{
    const int type = Rd<s16>(Bld(building, 0x10));
    const u32 sort = Rd<u8>(Bld(building, 0xb4));
    for (u32 k = 0; k < 6; ++k) {
        const u32 entry = kLitEntries + 12 * k;
        if (Rd<int>(entry) != type) {
            continue;
        }
        // 0x587604: al of 0 goes straight to the answer; only with al of 1 is the variant compared.
        const bool variant = (FakeVariant(Mem(entry)) & 0xff) != 0;
        if (!variant || Rd<u32>(entry + 4) == sort) {
            return static_cast<int>(1000 + k);
        }
    }
    return 0;
}
int ModelVariant(u32 entry)
{
    const s32 type = Rd<s32>(entry);
    return static_cast<int>(AlIn(static_cast<u32>(type), type >= 0x6b && type <= 0x6d ? 1 : 0));
}

// --- one call each

enum { kLocate, kSlot, kVariant };

bool Locate(const char *what = nullptr, const u32 *want = nullptr)
{
    // The buildings and the highest number are the fakes' to change.
    return Compare(kLocate, [] { return zr::ObjectiveMonumentsLocate(); }, [](u32) { return ModelLocate(); }, what,
                   want, {{g_table, kLitTableSize}, {kLitHighest, 4}});
}
bool Slot(int building, const char *what = nullptr, const u32 *want = nullptr)
{
    return Compare(kSlot, [=] { return zr::AdventureMonumentSlot(Self(kLitSettings), building); },
                   [=](u32) { return ModelSlot(building); }, what, want);
}
bool HasVariant(u32 entry, const char *what = nullptr, const u32 *want = nullptr)
{
    return Compare(kVariant, [=] { return zr::MonumentKindHasVariant(Self(entry)); },
                   [=](u32) { return ModelVariant(entry); }, what, want);
}

// --- the cases

void RandomCases()
{
    for (int round = 0; round < 600; ++round) {
        MoveTable(false);
        g_salt = static_cast<u32>(g_rng());
        const s32 highest = round % 50 == 0 ? 3999 : Pick({-1, 0, 1, 5, 60, 60, 20});
        g_change = highest != 3999 && OneIn(3); // only the first buildings are put back between two runs
        for (int n = 0; n <= std::max(highest, 60) + 6 && n < 4000; ++n) {
            Wr<u8>(Bld(n, 0), static_cast<u8>(Pick({0, 1, 2, 0xff})));
            const int type = Pick({0, 0x63, 0x64, 0x6a, 0x6b, 0x6d, 0x6e, 0x72, 0x73, -0x70, 0x164});
            Wr<s16>(Bld(n, 0x10), static_cast<s16>(type));
            Wr<u8>(Bld(n, 0xb4), static_cast<u8>(Pick({0, 1, 2, 0xff})));
        }
        for (u32 k = 0; k < 6; ++k) {
            Wr<s32>(kLitEntries + 12 * k, Pick({0, 0x64, 0x6a, 0x6b, 0x6d, 0x6e, 0x72, -0x70, 0x1006b, 0xff64}));
            Wr<u32>(kLitEntries + 12 * k + 4, static_cast<u32>(Pick({0, 1, 2, 0xff, 0x101, -1})));
            Wr<u32>(kLitEntries + 12 * k + 8, static_cast<u32>(g_rng()));
        }
        Fill(kLitFound, 24);
        for (const bool moved : {false, true}) {
            MoveTable(moved);
            for (int k = 0; k < 6; ++k) {
                Slot(Pick({0, 0, Rnd(0, 60), Rnd(0, 60), 3999, 4000, -1}));
            }
            HasVariant(kLitEntries + 12 * static_cast<u32>(Rnd(0, 5)));
            // A run changes the state: put it back before the second place.
            const std::vector<u8> kept(Mem(g_table), Mem(g_table) + 80 * kLitBuildingSize);
            Wr<s32>(kLitHighest, highest);
            Locate();
            std::memcpy(Mem(g_table), kept.data(), kept.size());
        }
    }
    MoveTable(false);
}

void HandCases()
{
    std::memset(Mem(kLitBuildings), 0, kLitTableSize);
    g_change = false;
    g_salt = 0;
    std::memset(Mem(kLitFound), 0x77, 24);
    Wr<u32>(kLitNone, 0x77777777u);
    Wr<s32>(kLitHighest, -1);
    u32 want = 0xffffffffu;
    Locate("no buildings", &want);
    Check(Rd<u32>(kLitFound) == 0 && Rd<u32>(kLitFound + 20) == 0 && Rd<u32>(kLitNone) == 0x77777777u,
          "obj_monuments: the six numbers cleared, 0xfe32ec left alone");

    Wr<u8>(Bld(0, 0), 1);
    Wr<s16>(Bld(0, 0x10), 0x64);
    Wr<s32>(kLitHighest, 0);
    want = 0;
    Locate("building 0 alone", &want);
    Check(g_made.size() == 2 && g_made[0] == Made{kLitSlotFn, 0xffa450, {0}} &&
              g_made[1] == Made{kLitPartsFn, 0xfe5100, {0x64}},
          "obj_monuments: building 0 is looked at too");
    // Salts until building 0 has no entry: its number goes to the dword 1,000 entries before the list.
    while (Hash(0, 1) % 7 != 6) {
        ++g_salt;
    }
    Locate("a building without an entry", &want);
    Check(Rd<u32>(kLitNone) == 0 && Rd<u32>(kLitFound) == 0, "obj_monuments: written to 0xfe32ec");

    const u32 entries[6][2] = {{0x65, 3}, {0x64, 1}, {0x64, 2}, {0x6c, 9}, {0x6c, 5}, {0x6c, 9}};
    for (u32 k = 0; k < 6; ++k) {
        Wr<u32>(kLitEntries + 12 * k, entries[k][0]);
        Wr<u32>(kLitEntries + 12 * k + 4, entries[k][1]);
    }
    Wr<s16>(Bld(7, 0x10), 0x64);
    Wr<u8>(Bld(7, 0xb4), 2);
    want = 1001;
    Slot(7, "a type without a variant: its first entry, whose second value is another", &want);
    Check(g_made.size() == 1, "adv_monument: one entry asked about, the search over");
    Wr<u8>(Bld(7, 0xb4), 0x77);
    Slot(7, "a type without a variant: +0xb4 like no entry's, the first entry all the same", &want);
    Wr<s16>(Bld(7, 0x10), 0x6c);
    want = 0;
    Slot(7, "a type with a variant: +0xb4 like no entry's", &want);
    Check(g_made.size() == 3, "adv_monument: all three entries of the type asked about");
    Wr<u8>(Bld(7, 0xb4), 5);
    want = 1004;
    Slot(7, "a type with a variant: the later entry with its +0xb4", &want);
    Wr<u8>(Bld(7, 0xb4), 9);
    want = 1003;
    Slot(7, "a type with a variant: the first of two entries with its +0xb4", &want);
    // Both ends of the types with a variant, and the types beside them.
    const u32 ends[4][2] = {{0x6a, 1000}, {0x6b, 0}, {0x6d, 0}, {0x6e, 1000}};
    for (const auto &e : ends) {
        Wr<u32>(kLitEntries, e[0]);
        Wr<s16>(Bld(7, 0x10), static_cast<s16>(e[0]));
        Slot(7, "the same type, another +0xb4", &e[1]);
    }

    const u32 types[][2] = {{0x6a, 0x00},          {0x6b, 0x01},          {0x6d, 0x01},
                            {0x6e, 0x00},          {0x16b, 0x100},        {0xffffff6bu, 0xffffff00u},
                            {0x80000000u, 0x80000000u}, {0x7fffffffu, 0x7fffff00u}};
    for (const auto &t : types) {
        Wr<u32>(kLitEntries, t[0]);
        HasVariant(kLitEntries, "a type at an end, or with bits above al", &t[1]);
    }
}

// A pure registration: what the harness checks for those that write.
void CheckPure(const Function &f)
{
    const ri::Replaced &r = *f.reg;
    bool ok = std::strcmp(r.name, f.name) == 0 && r.address == f.address && std::memcmp(r.expect, f.first, 8) == 0 &&
              r.convention.conv == f.conv && r.convention.args == f.args && r.impl.kind == ri::Kind::kPure &&
              r.impl.writeCount == 0 && r.compare.mask == 0xffffffffu && r.compare.edxMask == 0 &&
              r.branches.count == f.marks && static_cast<std::size_t>(r.calls.count) == f.callees.size();
    for (std::size_t k = 0; ok && k < f.callees.size(); ++k) {
        const ri::Callee &c = r.calls.list[k]; // a pure one may only call pure ones
        ok = c.kind == ri::CalleeKind::kOurs && c.replaced->address == f.callees[k].second &&
             c.replaced->impl.kind == ri::Kind::kPure;
    }
    char line[200];
    std::snprintf(line, sizeof line, "registration: %s 0x%lx, %d arguments, pure, the whole eax, %d marks", f.name,
                  static_cast<unsigned long>(f.address), f.args, f.marks);
    Check(ok, line);
}

} // namespace

int main()
{
    const ri::Conv C = ri::Conv::kCdecl, T = ri::Conv::kThiscall;
    const ri::CalleeKind O = ri::CalleeKind::kOurs;
    g_functions = {
        {&zr::kObjectiveMonumentsLocate, "obj_monuments", 0x525ef0, {0x56, 0x57, 0xb9, 0x06, 0x00, 0x00, 0x00, 0x33}, C,
         0, 10, {{kLitFound, 24}, {kLitNone, 4}, {0x91ea0c, 4}}, {{O, kLitSlotFn}, {O, kLitPartsFn}}},
    };
    CheckRegistrations(); // of those that write
    g_functions.push_back({&zr::kAdventureMonumentSlot, "adv_monument", 0x5875a0,
                           {0x6a, 0xff, 0x68, 0xa8, 0x70, 0x5d, 0x00, 0x64}, T, 1, 8, {}, {{O, kLitVariantFn}}});
    g_functions.push_back({&zr::kMonumentKindHasVariant, "monument_variant", 0x587660,
                           {0x8b, 0x01, 0x83, 0xf8, 0x6b, 0x7c, 0x08, 0x83}, T, 0, 4, {}, {}});
    CheckPure(g_functions[kSlot]);
    CheckPure(g_functions[kVariant]);
    Begin(g_functions.size());
    // The first 80 buildings at both places, the variables, the lists.
    g_parts = {{0x700000, 0x706000}, {0x91e000, 0x91f000}, {0x92e000, 0x934000}, {0xfe3000, 0xfe6000},
               {0xffa000, 0xffb000}};
    WriteJump(kLitSlotFn, reinterpret_cast<const void *>(&FakeSlot));
    WriteJump(kLitPartsFn, reinterpret_cast<const void *>(&FakeParts));
    WriteJump(kLitVariantFn, reinterpret_cast<const void *>(&FakeVariant));
    FlushInstructionCache(GetCurrentProcess(), g_memory, kSize);
    HandCases();
    RandomCases();
    return Finish();
}
