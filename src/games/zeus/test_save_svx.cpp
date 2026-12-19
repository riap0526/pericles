// Offline test of games/zeus/save_svx: see test_save_svx.h.
#include "games/zeus/test_save_svx.h"

#include "core/save/replace.h"
#include "core/save/svx.h"
#include "core/ui/notice.h"
#include "games/zeus/larger_tables.h"
#include "games/zeus/limit_tables.h"
#include "games/zeus/save_svx.h"

#include <windows.h>

#include <cstring>
#include <string>
#include <vector>

extern "C" void zeus_load_blocks(int firstBlocksOnly);
extern "C" void zeus_svx_after_blocks(void);

namespace {

using namespace zeus;
namespace svx = core::save::svx;
namespace rp = core::save::replace;

void (*g_check)(bool, const char *);

const Var<char> kWarnings{0xf2a7c9};
const Var<int> kMission{0x902f78}, kHighestFigure{0xdbb83c}, kHighestBuildingEver{0x91ebf4};
const char kDir[] = "test_save_svx_tmp\\";
const char kMark[] = "PERICLES";

unsigned char *Building(int n)
{
    return At<unsigned char>(kBuildingTable) + n * kBuildingTable.size;
}

unsigned char *Figure(int n)
{
    return At<unsigned char>(kFigureTable) + n * kFigureTable.size;
}

unsigned short &Owner(int n)
{
    return At<unsigned short>(kRouteOwnerTable)[n];
}

void Place(DWORD address, void *fn)
{
    BYTE *at = reinterpret_cast<BYTE *>(address + g_imageShift);
    DWORD old = 0;
    VirtualProtect(at, 5, PAGE_EXECUTE_READWRITE, &old);
    const DWORD rel = reinterpret_cast<DWORD>(fn) - reinterpret_cast<DWORD>(at + 5);
    at[0] = 0xe9;
    std::memcpy(at + 1, &rel, 4);
    VirtualProtect(at, 5, old, &old);
    FlushInstructionCache(GetCurrentProcess(), at, 5);
}

template <typename F> F DetourOf(const Detour *list, int count, DWORD address)
{
    for (int i = 0; i < count; ++i) {
        if (list[i].site->address == address) {
            return reinterpret_cast<F>(list[i].detour);
        }
    }
    return nullptr;
}

std::vector<unsigned char> Get(const std::string &path)
{
    std::vector<unsigned char> v;
    std::string why;
    rp::ReadAll(path, 1 << 28, &v, &why);
    return v;
}

void Put(const std::string &path, const std::vector<unsigned char> &bytes)
{
    std::string why;
    rp::Write(path, bytes, false, &why);
}

void Put32(std::vector<unsigned char> &v, size_t at, uint32_t x)
{
    std::memcpy(v.data() + at, &x, 4);
}

// --- the game, models
// save_game_write: a save of version 321 with 139 blocks; only block 35 (the buildings the game has room for, stored
// as they are, flag 0) has data. cut: the file ends early (the game does not check what it wrote).
std::string g_saved;
int g_savedParent = -1, g_saveResult = 0;
char g_warningsWhileSaving = -1;
bool g_cut = false;
int __cdecl SaveWrite(const char *path, int parent)
{
    g_saved = path;
    g_savedParent = parent;
    g_warningsWhileSaving = *kWarnings;
    if (g_saveResult != 0) {
        return g_saveResult;
    }
    std::vector<unsigned char> f(8 + 300 * 20, 0);
    Put32(f, 0, 321);
    Put32(f, 4, 139);
    Put32(f, 8 + 20 * 35 + 8, kBuildingTable.size);
    Put32(f, 8 + 20 * 35 + 12, kBuildingTable.count);
    f.insert(f.end(), Building(0), Building(0) + kBuildingTable.count * kBuildingTable.size);
    if (g_cut) {
        f.resize(f.size() - 100);
    }
    Put(path, f);
    return 0;
}

// save_game_load: reads the blocks as the game does (save_load clears the extra records first, 0x50d723), then
// 0x50e66f, where save_svx puts the extra records in.
std::string g_loaded;
int __cdecl SaveLoad(const char *path, int)
{
    g_loaded = path;
    const std::vector<unsigned char> f = Get(path);
    if (f.size() < 8 + 300 * 20) {
        return 1;
    }
    zeus_load_blocks(0);
    std::memcpy(Building(0), f.data() + 8 + 300 * 20, kBuildingTable.count * kBuildingTable.size);
    zeus_svx_after_blocks();
    return 0;
}

int g_warning = -1, g_warnings = 0;
void __cdecl WarningShow(int id, int, int)
{
    g_warning = id;
    ++g_warnings;
}

int g_routeGiven = 0;
int __cdecl RouteSlot(int, int *route)
{
    *route = g_routeGiven;
    return 1;
}

void Fresh()
{
    zeus_load_blocks(0); // the extra records cleared, the city not larger any more
    *kHighestBuildingEver = 100;
}

void MakeLarger()
{
    Fresh();
    Building(3999)[0] = 1;
    Building(4000)[0] = 3;
    Building(4000)[200] = 0x44;
    Figure(2000)[0xe] = 1;
    Figure(2000)[7] = 0x55;
    Owner(1000) = 2000;
    At<unsigned short>(kBuildingListTable)[4000] = 4000;
}

bool IsLargerCity()
{
    return Building(4000)[0] == 3 && Building(4000)[200] == 0x44 && Figure(2000)[7] == 0x55 && Owner(1000) == 2000 &&
           At<unsigned short>(kBuildingListTable)[4000] == 4000 && Building(3999)[0] == 1;
}

bool NoLeftovers(const std::string &name)
{
    for (const char *tail : {".part", ".tmp", ".svx.part", ".svx.tmp"}) {
        if (rp::Exists(std::string(kDir) + name + tail)) {
            return false;
        }
    }
    return true;
}

} // namespace

void SvxFiles(void (*check)(bool ok, const char *what))
{
    g_check = check;
    int n = 0;
    const Detour *list = larger_tables::Detours(&n);
    const auto save = DetourOf<int(__cdecl *)(const char *, int)>(list, n, 0x50e2c0);
    const auto routeSlot = DetourOf<int(__cdecl *)(int, int *)>(list, n, 0x4cc650);
    const Detour *svxList = save_svx::Detours(&n);
    const auto load = DetourOf<int(__cdecl *)(const char *, int)>(svxList, n, 0x50e610);
    Place(0x50e2c0, reinterpret_cast<void *>(&SaveWrite));
    Place(0x50e610, reinterpret_cast<void *>(&SaveLoad));
    Place(0x5231e0, reinterpret_cast<void *>(&WarningShow));
    Place(0x4cc650, reinterpret_cast<void *>(&RouteSlot));
    save_svx::SetLargerForTest(true);
    CreateDirectoryA(kDir, nullptr);
    const std::string dir = kDir, sav = dir + "c.sav", larger = dir + "c.svx";
    const int mission = *kMission;
    *kMission = 1;

    // Writing.
    MakeLarger();
    Put(sav, {1, 2, 3});
    *kWarnings = 1;
    g_warnings = 0;
    int r = save(sav.c_str(), 1);
    svx::File f;
    std::string why;
    std::vector<unsigned char> file = Get(larger);
    bool ok = r == 0 && g_saved == larger + ".part" && g_savedParent == 0 && g_warningsWhileSaving == 0 &&
              *kWarnings == 1 && g_warnings == 1 && g_warning == 7 && !rp::Exists(sav) && NoLeftovers("c") &&
              svx::Parse(file.data(), file.size(), kMark, &f, &why) == svx::Check::Ok;
    g_check(ok, "svx: a larger city is written as .svx from the game's own blocks; the .sav of a fixed name goes; "
                "\"Game saved\" once, after it");
    int records = 0;
    for (const svx::SectionView &s : f.sections) {
        records += s.kind == svx::Kind::Records;
    }
    g_check(ok && f.header.highest[0] == 4000 && f.header.highest[1] == 2000 && f.header.highest[2] == 1000 &&
                f.header.limits[0] == kBuildingTable.Count() && f.header.flags == svx::kStaysLarge && records == 4,
            "svx: ... its header (highest numbers, limits) and a section per table with records in use");

    // Reading it back into another city.
    Fresh();
    Building(3999)[0] = 9;
    *kHighestFigure = 5;
    g_loaded.clear();
    r = load(sav.c_str(), 0);
    ok = r == 0 && g_loaded == larger + ".part" && IsLargerCity() && *kHighestFigure == 5 && NoLeftovers("c");
    g_check(ok, "svx: c.sav asked, only c.svx there: c.svx read; the extra records back, the highest figure as the game "
                "left it");
    std::memset(Building(4000), 0, kBuildingTable.size);
    Figure(2000)[0xe] = 0;
    Owner(1000) = 0;
    g_check(larger_tables::Count().Any() == false && larger_tables::Decide(0) == larger_tables::Fit::Larger,
            "svx: a city read from .svx stays larger with every extra record empty again");

    // The save window's line for it.
    core::options::save_files::Entry e;
    e.openable = true;
    e.size = Get(larger).size();
    save_svx::Classify(larger, &e);
    ok = e.openable && e.note.empty();
    save_svx::SetLargerForTest(false);
    e.openable = true;
    save_svx::Classify(larger, &e);
    ok = ok && !e.openable && e.note == core::ui::notice::kSaveNeedsLargerLimits;
    save_svx::SetLargerForTest(true);
    e.openable = true;
    e.size -= 1;
    save_svx::Classify(larger, &e);
    g_check(ok && !e.openable && e.note == core::ui::notice::kSaveDamaged,
            "svx: the save window's line: readable; the larger tables off; a size that does not match: damaged");

    // Damaged: nothing read, the city as it was.
    const std::vector<unsigned char> good = Get(larger);
    std::vector<unsigned char> bad = good;
    bad[bad.size() - 3] ^= 0x10;
    Put(larger, bad);
    Fresh();
    Building(3999)[0] = 0x77;
    g_loaded.clear();
    r = load(sav.c_str(), 0);
    g_check(r == 1 && g_loaded.empty() && Building(3999)[0] == 0x77 && Building(4000)[0] == 0,
            "svx: a damaged .svx is not read and the city stays as it was");
    Put(larger, good);

    // Failing writes: the old file stays.
    for (rp::Step step : {rp::Step::Part, rp::Step::Create, rp::Step::ReadBack, rp::Step::Replace}) {
        MakeLarger();
        rp::SetFailForTest(step);
        r = save(sav.c_str(), 1);
        rp::SetFailForTest(rp::Step::None);
        const std::string what = std::string("svx: the write fails at ") + rp::StepName(step) +
                                 ": not saved, the old .svx as it was, nothing left over";
        g_check(r == 1 && Get(larger) == good && NoLeftovers("c"), what.c_str());
    }
    MakeLarger();
    g_cut = true;
    r = save(sav.c_str(), 1);
    g_cut = false;
    g_check(r == 1 && Get(larger) == good && NoLeftovers("c"),
            "svx: the game's blocks cut short: not saved, the old .svx as it was");
    MakeLarger();
    g_saveResult = 1;
    g_warnings = 0;
    r = save(sav.c_str(), 1);
    g_saveResult = 0;
    g_check(r == 1 && Get(larger) == good && g_warnings == 0,
            "svx: the game cannot write its blocks: not saved (its own message), the old .svx as it was");

    // Both there: the newer is read; the same second: the .svx.
    MakeLarger();
    save(sav.c_str(), 1);
    Put(sav, std::vector<unsigned char>(8 + 300 * 20 + kBuildingTable.count * kBuildingTable.size, 0));
    {
        std::vector<unsigned char> v = Get(sav);
        Put32(v, 0, 321);
        Put32(v, 4, 139);
        Put(sav, v);
    }
    HANDLE h = CreateFileA(larger.c_str(), FILE_WRITE_ATTRIBUTES, 0, nullptr, OPEN_EXISTING, 0, nullptr);
    FILETIME old{};
    old.dwHighDateTime = 0x01d00000; // 2014
    SetFileTime(h, nullptr, nullptr, &old);
    CloseHandle(h);
    g_loaded.clear();
    load(sav.c_str(), 0);
    ok = g_loaded == sav;
    save_svx::ChooseFile(larger);
    g_loaded.clear();
    load(sav.c_str(), 0);
    g_check(ok && g_loaded == larger + ".part" && IsLargerCity(),
            "svx: both there: the newer .sav read; the save window's choice of the .svx goes first");

    // A small city saved under the name: its .svx goes.
    Fresh();
    r = save(sav.c_str(), 1);
    g_check(r == 0 && g_saved == sav && g_savedParent == 1 && !rp::Exists(larger) && rp::Exists(sav),
            "svx: a city of the game's size is saved by the game as before; the .svx of a fixed name goes");

    // A colony carries its parent city whole; reading it writes parent.dat back.
    *kMission = 12;
    const std::vector<unsigned char> parent(700000, 0x5a);
    Put("parent.dat", parent);
    MakeLarger();
    r = save(sav.c_str(), 1);
    file = Get(larger);
    ok = r == 0 && svx::Parse(file.data(), file.size(), kMark, &f, &why) == svx::Check::Ok &&
         (f.header.flags & svx::kHasParent);
    DeleteFileA("parent.dat");
    Fresh();
    r = load(sav.c_str(), 1);
    g_check(ok && r == 0 && Get("parent.dat") == parent && IsLargerCity(),
            "svx: a colony's .svx holds its parent city whole (700,000 bytes) and reading it writes parent.dat");
    // parent.dat in this format: a colony of the game's size is saved as .svx too, and parent.dat's next write keeps
    // a .bak.
    Fresh();
    Put("parent.dat", file);
    r = save(sav.c_str(), 1);
    g_check(r == 0 && g_saved == larger + ".part" && rp::Exists(larger) && !rp::Exists(sav),
            "svx: a colony whose parent city is in this format is saved as .svx");
    MakeLarger();
    r = save("parent.dat", 0);
    g_check(r == 0 && Get("parent.dat.bak") == file && svx::IsOurs(Get("parent.dat").data(), 12, kMark),
            "svx: parent.dat keeps its name; the one it replaces is kept as parent.dat.bak");
    for (const char *p : {"parent.dat", "parent.dat.bak"}) {
        DeleteFileA(p);
    }
    *kMission = mission;

    // Without the larger tables: a .svx never reaches the game; a .sav is the game's as before (not swapped for the
    // .svx of the same name).
    save_svx::SetLargerForTest(false);
    Fresh();
    Building(3999)[0] = 0x66;
    g_loaded.clear();
    r = load(larger.c_str(), 0);
    ok = r == 1 && g_loaded.empty() && Building(3999)[0] == 0x66 && rp::Exists(larger) && !rp::Exists(sav);
    g_loaded.clear();
    load(sav.c_str(), 0);
    g_check(ok && g_loaded == sav, "svx: without the larger tables a .svx is not read; c.sav goes to the game as it is");
    save_svx::SetLargerForTest(true);

    // A route past the game's numbers makes the city larger.
    Fresh();
    g_routeGiven = 999;
    int route = 0;
    ok = routeSlot(5, &route) == 1 && route == 999 && larger_tables::Decide(0) == larger_tables::Fit::Fits;
    g_routeGiven = 1000;
    g_check(ok && routeSlot(5, &route) == 1 && larger_tables::Decide(0) == larger_tables::Fit::Larger,
            "svx: a route number past the game's makes the city larger, even when it is given back at once");

    for (const char *name : {"c.sav", "c.svx"}) {
        DeleteFileA((dir + name).c_str());
    }
    RemoveDirectoryA(kDir);
    Fresh();
}
