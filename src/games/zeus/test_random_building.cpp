// Offline test of the building a monster picks at random, 0x532d80 of Zeus.exe 2.1.4.0 (SHA256
// 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57), called by test_relocation on its copies of the
// exe's image: the exe's own code runs, on made-up cities. The function is not one of the replaced ones, and the shift
// test cannot show it right: it divides by the highest building number in use, so a renumbered city picks others.
//
//   0x532d80 (__thiscall, ecx not read; the building in and out, its x, its y; ret 0xc; al): steps the game's random
//            numbers, start = building + random (15 bits) % highest in use + 1, then 0x568700(start, &building, 0, 5);
//            none found: building = 0, al = 0
//   0x568700 the first building from start to the highest in use that is in use and is its own main part (0x49b920)
//
// The copy of the image is not at the exe's own place, so the addresses in the three functions' code are made to name
// the copy's for the test, and put back after it.
#include "games/zeus/test_random_building.h"

#include "core/hook/site.h"
#include "games/zeus/limit_tables.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <random>
#include <vector>

namespace {

namespace cs = core::site;
using zeus::kBuildingTable;

constexpr DWORD kPick = 0x532d80, kHighest = 0x91ebf8;
constexpr DWORD kInUse = 0, kX = 0x26, kY = 0x28, kPreviousPart = 0x38;
constexpr DWORD kRandomState = 0xf13620, kRandomStateSize = 0x1d0; // the kept numbers, the two registers, the results
constexpr DWORD kRandom15 = 0xf137d0, kRegisterA = 0xf137e0, kRegisterB = 0xf137e4, kRandomIndex = 0xf13624;

// Every address in the three functions: where it stands in the code, its value; table: a building's field, which the
// move of the tables rewrites (then it is a real address already).
struct Operand {
    DWORD at, value;
    bool table;
};
constexpr Operand kOperands[] = {
    {0x532d81, 0xf13624, false}, {0x532d87, 0xf137d4, false}, {0x532d8e, 0xf13628, false}, {0x532d97, 0xf13624, false},
    {0x532d9f, 0xf13624, false}, {0x532da9, 0xf137e4, false}, {0x532daf, 0xf137e0, false}, {0x532df6, 0xf137e4, false},
    {0x532e03, 0xf137d8, false}, {0x532e16, 0xf137c4, false}, {0x532e20, 0xf137d0, false}, {0x532e26, 0xf137c8, false},
    {0x532e30, 0x91ebf8, false}, {0x532e36, 0xf137e0, false}, {0x532e3c, 0xf137d4, false}, {0x532e49, 0xf137cc, false},
    {0x532e94, 0x92e67e, true},  {0x532e9d, 0x92e680, true},  {0x56870e, 0x91ebf8, false}, {0x568734, 0x92e698, true},
    {0x56877b, 0x91ebf8, false}, {0x49b936, 0x92e690, true},
};
constexpr int kOperandCount = static_cast<int>(sizeof kOperands / sizeof kOperands[0]);

DWORD &Code(DWORD at)
{
    return *reinterpret_cast<DWORD *>(at + cs::g_imageShift);
}

void Writable(bool on)
{
    static DWORD old[3];
    const DWORD functions[3][2] = {{0x532d80, 0x12c}, {0x568700, 0x9e}, {0x49b920, 0x2e}};
    for (int i = 0; i < 3; ++i) {
        DWORD was = 0;
        VirtualProtect(reinterpret_cast<void *>(functions[i][0] + cs::g_imageShift), functions[i][1],
                       on ? PAGE_EXECUTE_READWRITE : old[i], &was);
        if (on) {
            old[i] = was;
        }
    }
    FlushInstructionCache(GetCurrentProcess(), nullptr, 0);
}

struct Outcome {
    char found;
    int building, x, y;
    std::uint8_t random[kRandomStateSize];
    bool operator==(const Outcome &o) const
    {
        return found == o.found && building == o.building && x == o.x && y == o.y &&
               std::memcmp(random, o.random, sizeof random) == 0;
    }
};

Outcome Pick(int from)
{
    using PickFn = char(__fastcall *)(void *, void *, int *, int *, int *);
    Outcome r{};
    r.building = from;
    r.x = r.y = -12345;
    r.found = reinterpret_cast<PickFn>(kPick + cs::g_imageShift)(nullptr, nullptr, &r.building, &r.x, &r.y);
    std::memcpy(r.random, cs::At<std::uint8_t>(kRandomState), sizeof r.random);
    return r;
}

template <typename T> T &Of(int building, DWORD field)
{
    return *cs::At<T>(kBuildingTable + static_cast<DWORD>(building) * kBuildingTable.size + field);
}

// A city up to `highest`: most records in use, some buildings of several parts (a part names the one before it), a
// few chains longer than the 500 steps the game follows, each record its own place.
void City(std::mt19937 &rng, int highest, bool full)
{
    std::memset(cs::At<std::uint8_t>(kBuildingTable), 0, kBuildingTable.Count() * kBuildingTable.size);
    const int use = full ? 100 : 5 + static_cast<int>(rng() % 96), parts = full ? 0 : static_cast<int>(rng() % 60);
    for (int b = 1; b <= highest; ++b) {
        const int roll = static_cast<int>(rng() % 100);
        Of<std::uint8_t>(b, kInUse) = static_cast<std::uint8_t>(roll < use ? 1 : rng() % 4 == 0 ? 2 : 0);
        Of<std::int16_t>(b, kX) = static_cast<std::int16_t>(b * 7 % 228);
        Of<std::int16_t>(b, kY) = static_cast<std::int16_t>(b);
        const bool part = b > 1 && static_cast<int>(rng() % 100) < parts;
        Of<std::int16_t>(b, kPreviousPart) = static_cast<std::int16_t>(part ? b - 1 : rng() % 50 == 0 ? -1 : 0);
    }
    *cs::At<int>(kHighest) = highest;
}

void Seed(std::mt19937 &rng)
{
    for (DWORD i = 0; i < kRandomStateSize; i += 4) {
        *cs::At<DWORD>(kRandomState + i) = rng() & 0x7fffffff;
    }
    *cs::At<DWORD>(kRandomIndex) = rng() % 100;
}

// What the disassembly says, from the random number the call left.
bool AsRead(const Outcome &r, int from, int highest)
{
    DWORD random15;
    std::memcpy(&random15, r.random + (kRandom15 - kRandomState), 4);
    int want = 0;
    for (int b = from + static_cast<int>(random15) % highest + 1; b <= highest; ++b) {
        int main = b, steps = 0;
        while (Of<std::int16_t>(main, kPreviousPart) > 0) {
            main = Of<std::int16_t>(main, kPreviousPart);
            if (++steps == 500) {
                main = 0;
                break;
            }
        }
        if (Of<std::uint8_t>(b, kInUse) == 1 && main == b) {
            want = b;
            break;
        }
    }
    return want ? r.found == 1 && r.building == want && r.x == Of<std::int16_t>(want, kX) && r.y == want
                : r.found == 0 && r.building == 0 && r.x == -12345 && r.y == -12345;
}

struct Totals {
    int calls = 0, found = 0, past = 0, wrong = 0;
};

// `cities` made-up cities with their highest number in low .. high, 200 picks each.
Totals Run(unsigned seed, int cities, int low, int high, std::vector<Outcome> *out)
{
    std::mt19937 rng(seed);
    Totals t;
    for (int c = 0; c < cities; ++c) {
        const int highest = c == 0 ? high : c == 1 ? low : low + static_cast<int>(rng() % static_cast<unsigned>(high - low + 1));
        City(rng, highest, false);
        for (int i = 0; i < 200; ++i) {
            Seed(rng);
            const int from = i % 4 == 0 ? 0 : static_cast<int>(rng() % static_cast<unsigned>(highest + 1));
            const Outcome r = Pick(from);
            ++t.calls;
            t.found += r.found != 0;
            t.past += r.found && r.building >= static_cast<int>(kBuildingTable.count);
            t.wrong += !AsRead(r, from, highest);
            if (out) {
                out->push_back(r);
            }
        }
    }
    return t;
}

std::vector<Outcome> g_plain; // the picks with the tables where the game has them

} // namespace

void RandomBuilding(void (*check)(bool ok, const char *what), bool larger)
{
    // The state is put back after the test: the building table, the highest number, the random numbers.
    const DWORD bytes = kBuildingTable.Count() * kBuildingTable.size;
    std::vector<std::uint8_t> table(bytes), random(kRandomStateSize);
    std::memcpy(table.data(), cs::At<std::uint8_t>(kBuildingTable), bytes);
    std::memcpy(random.data(), cs::At<std::uint8_t>(kRandomState), kRandomStateSize);
    const int highest = *cs::At<int>(kHighest);

    DWORD was[kOperandCount];
    bool known = true;
    Writable(true);
    for (int i = 0; i < kOperandCount; ++i) {
        const Operand &o = kOperands[i];
        was[i] = Code(o.at);
        const DWORD want = o.table ? kBuildingTable + (o.value - kBuildingTable.address) : o.value;
        known = known && was[i] == want;
        Code(o.at) = reinterpret_cast<DWORD>(cs::At<void>(was[i]));
    }
    FlushInstructionCache(GetCurrentProcess(), nullptr, 0);
    check(known, larger ? "a monster's random building, larger: its code names the table's new place"
                        : "a monster's random building: the addresses in its code");
    if (known) {
        const int last = static_cast<int>(kBuildingTable.count) - 1;
        if (!larger) {
            g_plain.clear();
            const Totals t = Run(20, 300, 1, last, &g_plain);
            std::printf("  %d picks, %d found a building, %d not as read\n", t.calls, t.found, t.wrong);
            check(t.wrong == 0 && t.found > t.calls / 4 && t.found < t.calls,
                  "a monster's random building: a building in use, as the code was read");
        }
        else {
            std::vector<Outcome> now;
            Run(20, 300, 1, last, &now);
            check(!g_plain.empty() && now == g_plain,
                  "a monster's random building, larger: the same cities, the same picks as not moved");
            const int end = static_cast<int>(kBuildingTable.Count()) - 1;
            const Totals t = Run(21, 300, last + 1, end, nullptr);
            std::printf("  highest %d .. %d: %d picks, %d found a building, %d of them past %d, %d not as read\n", last + 1,
                        end, t.calls, t.found, t.past, last, t.wrong);
            check(t.wrong == 0 && t.past > t.calls / 8,
                  "a monster's random building, larger: past the game's count, a building in use");
            // Every number can be picked: a full city, from 0.
            std::mt19937 rng(22);
            City(rng, end, true);
            std::vector<int> times(static_cast<std::size_t>(end) + 1);
            for (int i = 0; i < 600000; ++i) {
                *cs::At<DWORD>(kRegisterA) = rng() & 0x7fffffff;
                *cs::At<DWORD>(kRegisterB) = rng() & 0x7fffffff;
                const Outcome r = Pick(0);
                times[static_cast<std::size_t>(r.found ? r.building : 0)]++;
            }
            int never = 0, most = 0;
            for (int b = 1; b <= end; ++b) {
                never += times[static_cast<std::size_t>(b)] == 0;
                most = times[static_cast<std::size_t>(b)] > most ? times[static_cast<std::size_t>(b)] : most;
            }
            std::printf("  a full city of %d: %d never picked in 600000, the most often %d times\n", end, never, most);
            check(never == 0 && times[0] == 0, "a monster's random building, larger: every building can be picked");
            // The test sees a wrong place: the search's address back at the table's old one.
            Code(0x568734) = 0x92e698 + cs::g_imageShift;
            FlushInstructionCache(GetCurrentProcess(), nullptr, 0);
            const Totals bad = Run(21, 3, last + 1, end, nullptr);
            check(bad.wrong > 0, "a monster's random building, larger: the search in the old table is seen");
        }
    }
    for (int i = 0; i < kOperandCount; ++i) {
        Code(kOperands[i].at) = was[i];
    }
    Writable(false);
    std::memcpy(cs::At<std::uint8_t>(kBuildingTable), table.data(), bytes);
    std::memcpy(cs::At<std::uint8_t>(kRandomState), random.data(), kRandomStateSize);
    *cs::At<int>(kHighest) = highest;
}
