// The offline comparison in the larger layout (offline_larger.h).
//
// The tables are moved as the game moves them with the larger counts (relocation.cpp, Mode::kEnlarged), into memory the
// comparison watches. Before each compared call the state is renumbered as the shift test renumbers a city
// (limit_shift.h: buildings and figures by 4,000, routes by 2,000; done twice it gives back what was there) and each
// argument listed below is moved the same way, so that the original and ours work on records past the original's
// counts. A replaced function that computes a record's address from the table's old place ("old start + number *
// size") then lands in another table, which the comparison shows; one that takes the table's place now
// (games/zeus/limit_tables.h) does not.
#include "games/zeus/reimpl/offline_larger.h"

#include "core/hook/limit_table.h"
#include "core/hook/relocate.h"
#include "core/hook/site.h"
#include "games/zeus/limit_shift.h"
#include "games/zeus/limit_tables.h"
#include "games/zeus/relocation.h"

#include <cstdint>
#include <iterator>

namespace zeus::reimpl::offline {
namespace {

using core::reimpl::offline::LargerArg;
using core::site::LimitTable;

constexpr limit_shift::Shift kShift{};

// A registration on this list is compared in the larger layout; each row names one stack argument that is a record
// number of a larger table, with that table's own count and the renumbering's distance.
const LargerArg kArgs[] = {
    // 0x4aa690, __thiscall: its one argument is a building.
    {"orchard_age_dec", 0, static_cast<std::int32_t>(kBuildingTable.count), kShift.buildings},
};

// The tables whose counts must have grown once moved, and the records each must have room for: the renumbering moves
// records 1 .. count-1 to shift+1 .. shift+count-1.
struct Grown {
    const LimitTable *table;
    DWORD need;
};
const Grown kGrown[] = {
    {&kBuildingTable, kBuildingTable.count + kShift.buildings},
    {&kBuildingListTable, kBuildingListTable.count + 1},
    {&kFigureTable, kFigureTable.count + kShift.figures},
    {&kRouteTable, kRouteTable.count + kShift.routes},
    {&kRouteOwnerTable, kRouteOwnerTable.count + kShift.routes},
};

DWORD Bytes()
{
    return core::relocate::SpanBytes(relocation::Plan(), true);
}

bool Prepare(std::string *why)
{
    if (!core::relocate::Run(relocation::Plan(), core::relocate::Mode::kEnlarged, true, true)) {
        *why = "the tables could not be moved into the larger layout";
        return false;
    }
    for (const Grown &g : kGrown) {
        if (g.table->Count() < g.need) {
            *why = "the table at " + std::to_string(g.table->address) + " has room for " +
                   std::to_string(g.table->Count()) + " records once moved, not " + std::to_string(g.need);
            return false;
        }
    }
    return true;
}

unsigned char *(*g_at)(DWORD) = nullptr;

unsigned char *Table(const LimitTable &t)
{
    return g_at(t.Start());
}

unsigned char *Data(unsigned long address)
{
    return g_at(core::site::Map(static_cast<DWORD>(address)));
}

void Renumber(unsigned char *(*at)(DWORD))
{
    g_at = at;
    limit_shift::Renumber(limit_shift::Memory{&Table, &Data}, kShift);
    g_at = nullptr;
}

} // namespace

const core::reimpl::offline::Larger kLarger{&Bytes, &Prepare, &Renumber, kArgs, static_cast<int>(std::size(kArgs))};

} // namespace zeus::reimpl::offline
