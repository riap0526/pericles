// Zeus's limit tables, moved to memory of our own (core/hook/relocate.h): the building list, the buildings and the
// tables after them, the armies, the figures' free list and the figures, the routes and their owners. One distance for
// all of them, so that every loop end that lies in the next table (a figure loop's end is in the routes, an army
// loop's in the free list) is right whichever table it is counted with. The number of records does not change: the
// game behaves exactly as without the move. Only a test asks for that.
//
// The larger layouts (relocation_enlarge.inc; games/zeus/larger_tables.h has what else they need) give each table its
// own distance and, unless only the layout is asked for, more records. A city that stays within the original's counts
// is still the same game, step by step. Every player gets the larger tables: there is no setting, and every save says
// whether its city needs them (games/zeus/save_svx). When they cannot be had (another Zeus.exe, no room for them in
// memory), the game runs with its own counts and a larger city's save is refused with the reason.
//
// Left where they are: the storage records between the building list and the buildings (their nine loop ends lie in
// the buildings and keep their value) and the seven variables between the armies and the free list (one of them is
// the first instruction of a function hooked here; the army loop end among them is an army field and moves). The
// 10000000 at 0x5085d2 is a number, not a building's address: it stays too.
#include "games/zeus/relocation.h"

#include "games/zeus/larger_tables.h"
#include "games/zeus/limit_tables.h"
#include "games/zeus/save_svx.h"
#include "games/zeus/zeus.h"

#include "core/diag/guard.h"
#include "core/hook/hook.h"
#include "core/log.h"
#include "core/platform/exe_identity.h"

#include <cstddef>
#include <cstdint>
#include <iterator>

namespace {

#include "games/zeus/relocation_list.inc"
#include "games/zeus/relocation_enlarge.inc"

constexpr int Count(std::size_t n)
{
    return static_cast<int>(n);
}

static_assert(std::size(kNewSizes) == std::size(kTables), "a new size for every table");

const core::relocate::Enlarge kEnlarge{kNewSizes,
                                       kGrowths,
                                       Count(std::size(kGrowths)),
                                       kGrownFields,
                                       Count(std::size(kGrownFields)),
                                       kNumbers,
                                       Count(std::size(kNumbers)),
                                       kRows,
                                       Count(std::size(kRows)),
                                       kCounts,
                                       Count(std::size(kCounts))};

const core::relocate::Plan kPlan{kTables,
                                 Count(std::size(kTables)),
                                 kFields,
                                 Count(std::size(kFields)),
                                 kValuesHash,
                                 kKept,
                                 Count(std::size(kKept)),
                                 kData,
                                 Count(std::size(kData)),
                                 kCodeLow,
                                 kCodeHigh,
                                 kSlack,
                                 &kEnlarge};

// The save file: save_game_write (0x50e2c0) first copies the whole save table (0x63c2d0, 139 records of 20 bytes)
// into the save's block 2 (0xf9c1d0, rep movsd at 0x50e3dd) and then writes every block, that one too. With the tables
// moved, six of the copied records hold the new addresses (each record's +4: the data words above). The game never
// reads +4 of that copy (loading compares +0, +8 and +0xc only, 0x50cbbc..0x50cc39), so the old addresses are written
// back into the copy before the blocks are written: the save file is then the same, byte for byte, as without the
// move. Right after the copy, at the next instruction (10 bytes, no moved field in it).
constexpr DWORD kSaveTable = 0x63c2d0, kSaveCopy = 0xf9c1d0;
const core::site::Site kAfterSaveCopy{"save_game_write after the save table's copy", 0x50e3df,
                                      {0xc7, 0x05, 0x44, 0xd9, 0xf9, 0x00, 0x8b, 0x00}};
core::diag::Feature g_saveCopyFeature{"save file: the save table's copy with the old addresses (games/zeus/relocation)"};

void PutOldAddresses(void *)
{
    for (const core::relocate::DataWord &d : kData) {
        volatile DWORD *copy = core::site::At<volatile DWORD>(kSaveCopy + (d.address - kSaveTable));
        if (*copy == core::site::Map(d.value)) {
            *copy = d.value;
        }
    }
}

} // namespace

extern "C" {
void *g_zeusAfterSaveCopy = nullptr;

__attribute__((used)) void zeus_after_save_copy(void)
{
    if (core::diag::Enabled(g_saveCopyFeature)) {
        core::diag::Guarded(g_saveCopyFeature, &PutOldAddresses, nullptr);
    }
}

// Every register and the flags kept: the game's code goes on at its own instruction (the trampoline).
__attribute__((naked)) void zeus_after_save_copy_detour(void)
{
    __asm__ volatile("pushal\n\t"
                     "pushfl\n\t"
                     "call _zeus_after_save_copy\n\t"
                     "popfl\n\t"
                     "popal\n\t"
                     "jmp *_g_zeusAfterSaveCopy\n\t");
}
}

namespace {

// Once the tables have moved: the hook above (none without the move: the copy then holds the old addresses itself).
void AttachSaveCopy()
{
    if (!core::site::Matches(kAfterSaveCopy)) {
        core_log("limit tables: %s at 0x%lx does not match: save files keep the new addresses in block 2 (the game "
                 "does not read them)",
                 kAfterSaveCopy.name, static_cast<unsigned long>(kAfterSaveCopy.address));
        return;
    }
    if (!core_hook_install(kAfterSaveCopy.name, reinterpret_cast<void *>(kAfterSaveCopy.address),
                           reinterpret_cast<void *>(&zeus_after_save_copy_detour), &g_zeusAfterSaveCopy)) {
        core_log("limit tables: %s not installed: save files keep the new addresses in block 2 (the game does not "
                 "read them)",
                 kAfterSaveCopy.name);
    }
}

} // namespace

namespace zeus::relocation {

const core::relocate::Plan &Plan()
{
    return kPlan;
}

} // namespace zeus::relocation

namespace {

// Moves the tables and attaches what goes with them. Whether the tables have more records now is LimitTable's to say.
void MoveTables(int at_exe_entry)
{
    const core::relocate::Mode mode = core::relocate::Requested(core::relocate::Mode::kEnlarged);
    const bool larger = core::relocate::Larger(mode);
    if (larger && at_exe_entry && core::exe::Tested() && !zeus::larger_tables::SitesMatch()) {
        core_log("limit tables: nothing moved: a place the larger tables need does not match");
        zeus::save_svx::Attach(false, true);
        return;
    }
    if (core::relocate::Run(kPlan, mode, at_exe_entry != 0, core::exe::Tested())) {
        AttachSaveCopy();
        if (larger) {
            const bool hooked = zeus::larger_tables::Attach();
            zeus::save_svx::Attach(true, hooked);
            return;
        }
    }
    // The game's own counts: saves in our format all the same; one of a larger city is not read.
    zeus::save_svx::Attach(false, true);
}

} // namespace

extern "C" void zeus_before_hooks(int at_exe_entry)
{
    MoveTables(at_exe_entry);
    const auto now = [](const core::site::LimitTable &t) { return static_cast<int>(t.Count()); };
    const auto own = [](const core::site::LimitTable &t) { return static_cast<int>(t.count); };
    core::relocate::LogLimits({now(zeus::kBuildingTable), now(zeus::kFigureTable), now(zeus::kRouteTable)},
                              {own(zeus::kBuildingTable), own(zeus::kFigureTable), own(zeus::kRouteTable)},
                              core::exe::Tested());
}
