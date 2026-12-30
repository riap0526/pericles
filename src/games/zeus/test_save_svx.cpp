// Offline test of games/zeus/save_svx: see test_save_svx.h.
#include "games/zeus/test_save_svx.h"

#include "core/diag/guard.h"
#include "core/options/save_window.h"
#include "core/save/file_names.h"
#include "core/save/replace.h"
#include "core/save/svx.h"
#include "core/save/svx_files.h"
#include "core/ui/notice.h"
#include "games/zeus/larger_tables.h"
#include "games/zeus/limit_tables.h"
#include "games/zeus/save_svx.h"

#include <windows.h>
#include <sddl.h>

#include <algorithm>
#include <cstring>
#include <string>
#include <thread>
#include <utility>
#include <vector>

extern "C" void zeus_load_blocks(int firstBlocksOnly);
extern "C" void zeus_svx_after_blocks(void);
extern std::string g_told; // test_larger_tables

namespace {

using namespace zeus;
namespace svx = core::save::svx;
namespace rp = core::save::replace;

void (*g_check)(bool, const char *);

const Var<char> kWarnings{0xf2a7c9};
const Var<char> kAnySaves{0xf0e5c9}, kPlayer{0xf2a77c};
const Var<signed char> kChosenMission{0xf2a7b0};
const Var<int> kMission{0x902f78}, kHighestFigure{0xdbb83c}, kHighestBuildingEver{0x91ebf4};
const char kDir[] = "test_save_svx_tmp\\";
const char kMark[] = "PERICLES";
std::string g_recycled; // the last file the Recycle Bin was to take

void Recycle(const std::string &path)
{
    g_recycled = path;
}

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
    rp::Patience patience; // a virus scanner may look at a file just written
    rp::ReadAll(path, 1 << 28, &v, &why, &patience);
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
// save_game_write: a save of version 321 with 139 blocks; only block 9 (the scenario, of which only the mission's
// number is filled in) and block 35 (the buildings the game has room for), stored as they are (flag 0), have data. cut: the file ends early (the game does not check what it wrote).
constexpr size_t kScenarioSize = 2032;
std::string g_saved;
int g_savedParent = -1, g_saveResult = 0;
char g_warningsWhileSaving = -1;
bool g_cut = false, g_faultAfterWrite = false, g_faultOnce = false;
int g_savesAsked = 0;
int __cdecl SaveWrite(const char *path, int parent)
{
    g_saved = path;
    g_savedParent = parent;
    g_warningsWhileSaving = *kWarnings;
    ++g_savesAsked;
    if (std::exchange(g_faultOnce, false)) {
        *static_cast<volatile int *>(nullptr) = 1;
    }
    if (g_saveResult != 0 && std::strcmp(path, "NUL") != 0) {
        return g_saveResult; // the file cannot be opened
    }
    std::vector<unsigned char> f(8 + 300 * 20, 0);
    Put32(f, 0, 321);
    Put32(f, 4, 139);
    Put32(f, 8 + 20 * 9 + 8, kScenarioSize);
    Put32(f, 8 + 20 * 9 + 12, 1);
    f.resize(f.size() + kScenarioSize, 0);
    Put32(f, 8 + 300 * 20 + 0x650, static_cast<uint32_t>(*kMission));
    Put32(f, 8 + 20 * 35 + 8, kBuildingTable.size);
    Put32(f, 8 + 20 * 35 + 12, kBuildingTable.count);
    f.insert(f.end(), Building(0), Building(0) + kBuildingTable.count * kBuildingTable.size);
    if (g_cut) {
        f.resize(f.size() - 100);
    }
    // A colony's parent city: the first 500,000 bytes of parent.dat after the blocks (0x50e43d).
    if (parent && *kMission - 1 >= 10) {
        const std::vector<unsigned char> p = Get("parent.dat");
        f.insert(f.end(), p.begin(), p.begin() + std::min<size_t>(p.size(), 500000));
    }
    Put(path, f);
    if (g_faultAfterWrite) {
        *static_cast<volatile int *>(nullptr) = 1;
    }
    return 0;
}

// A save of the game's own of exactly this many bytes: 139 empty blocks but block 35, raw.
std::vector<unsigned char> SmallSave(size_t bytes, unsigned char fill)
{
    std::vector<unsigned char> f(8 + 300 * 20, 0);
    Put32(f, 0, 321);
    Put32(f, 4, 139);
    const size_t n = bytes - f.size();
    Put32(f, 8 + 20 * 35 + 8, 1);
    Put32(f, 8 + 20 * 35 + 12, static_cast<uint32_t>(n));
    f.resize(bytes, fill);
    return f;
}

std::vector<unsigned char> Ours(const std::vector<unsigned char> &blocks, uint32_t flags)
{
    svx::Header h;
    h.flags = flags;
    const svx::Section s = svx::Pack(svx::Kind::Blocks, 0, 0, 0, blocks.data(), blocks.size(), nullptr);
    return svx::Build("PERICLES", h, {s});
}

// A file of ours whose first bytes are not ours any more, in the ways a disk or a program that ended leaves one.
std::vector<std::pair<const char *, std::vector<unsigned char>>> SpoiltStarts(const std::vector<unsigned char> &good)
{
    std::vector<std::pair<const char *, std::vector<unsigned char>>> out;
    std::vector<unsigned char> b = good;
    std::fill(b.begin(), b.begin() + 12, static_cast<unsigned char>(0));
    out.emplace_back("its first 12 bytes 0", b);
    for (size_t i = 0; i < 12; ++i) {
        b[i] = static_cast<unsigned char>(0xa7 + 31 * i);
    }
    out.emplace_back("its first 12 bytes others", b);
    Put32(b, 0, 201);
    out.emplace_back("the number of a version the game does not read", b);
    Put32(b, 0, 322);
    out.emplace_back("the number after the game's last version", b);
    b = good;
    b[5] ^= 0x20;
    out.emplace_back("a letter of its mark another", b);
    out.emplace_back("nothing but 0", std::vector<unsigned char>(good.size(), 0));
    out.emplace_back("3 bytes long", std::vector<unsigned char>(good.begin(), good.begin() + 3));
    out.emplace_back("empty", std::vector<unsigned char>());
    return out;
}

// save_game_load: reads the blocks as the game does (save_load clears the extra records first, 0x50d723), then
// 0x50e66f, where save_svx puts the extra records in. Of a colony, asked with the parent city, the rest of the file (at
// most 500,000 bytes) then becomes parent.dat (0x50e698).
std::string g_loaded;
bool g_faultWhileLoading = false; // before the blocks are in
bool g_faultInRecords = false; // at the first of the extra records, a building
bool g_parentDatLocked = false; // it cannot write parent.dat, and does not say so
size_t g_homeAt = 0; // where the parent city begins in the file, when its city has more blocks than the tests' own
bool g_cannotOpen = false, g_doesNotRead = false; // it cannot open its file; it opens it and reads nothing of it
void (*g_whileReading)() = nullptr;
int __cdecl SaveLoad(const char *path, int parent)
{
    g_loaded = path;
    if (g_faultWhileLoading) {
        *static_cast<volatile int *>(nullptr) = 1;
    }
    if (g_cannotOpen || g_doesNotRead) {
        return g_cannotOpen ? 1 : 0;
    }
    if (g_whileReading) {
        g_whileReading();
    }
    const HANDLE once = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (once == INVALID_HANDLE_VALUE) {
        return 1; // the game does not try again
    }
    CloseHandle(once);
    const std::vector<unsigned char> f = Get(path);
    size_t head = 8 + 300 * 20;
    const size_t blocks = kBuildingTable.count * kBuildingTable.size;
    if (f.size() < head) {
        return 1;
    }
    if (f[8 + 20 * 9 + 12] != 0) {
        head += kScenarioSize; // its scenario: the tests set the mission themselves
    }
    zeus_load_blocks(0);
    head = std::min(head, f.size()); // cut short: as far as it goes
    std::memcpy(Building(0), f.data() + head, std::min(blocks, f.size() - head));
    DWORD access = 0;
    if (g_faultInRecords) {
        VirtualProtect(Building(4000), 1, PAGE_READONLY, &access);
    }
    zeus_svx_after_blocks();
    if (g_faultInRecords) {
        VirtualProtect(Building(4000), 1, access, &access);
    }
    if ((parent & 0xff) != 0 && *kMission - 1 >= 10 && !g_parentDatLocked) {
        const size_t from = std::min(g_homeAt ? g_homeAt : head + blocks, f.size());
        // As the game does: emptied by the opening, others may have it open.
        const HANDLE h = CreateFileA("parent.dat", GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, CREATE_ALWAYS,
                                     FILE_ATTRIBUTE_NORMAL, nullptr);
        DWORD n = 0;
        WriteFile(h, f.data() + from, static_cast<DWORD>(std::min<size_t>(f.size() - from, 500000)), &n, nullptr);
        CloseHandle(h);
    }
    return 0;
}

// Our messages since the last call, with a '|' between two.
std::string Told()
{
    return std::exchange(g_told, std::string());
}
bool ToldParentNotSaved()
{
    using namespace core::ui::notice;
    return Told() == std::string(kParentNotSaved.english) + "|" + kParentStayHere.english;
}

int g_warning = -1, g_warnings = 0;
bool g_faultInWarning = false;
void __cdecl WarningShow(int id, int, int)
{
    if (g_faultInWarning) {
        *static_cast<volatile int *>(nullptr) = 1;
    }
    if (*kWarnings == 0) { // the game's own first look (0x5231e0)
        return;
    }
    g_warning = id;
    ++g_warnings;
}

// adventure_final: the game found no "*.sav" in the player's folder.
void __cdecl AdventureFinal()
{
    *kAnySaves = 0;
}

int g_routeGiven = 0;
int __cdecl RouteSlot(int, int *route)
{
    *route = g_routeGiven;
    return 1;
}

// The Save window as the player has it, with this one file listed as the game layer lists it, and Enter pressed under the
// file's name: the name it asks the game to save under ("" when the Save button does nothing).
std::string SaveInWindow(const std::string &path, const std::string &name)
{
    core::options::save_files::Entry e = core::options::save_files::Named(std::wstring(name.begin(), name.end()) + L".svx", 50);
    e.size = Get(path).size();
    save_svx::Classify(path, &e);
    core::options::SaveWindow w;
    w.SetNameRules({}, 1252, 50, 0);
    w.Open(core::options::SaveMode::Save, {e}, core::options::save_files::Order::Newest, name);
    w.Key(VK_RETURN, false);
    const core::options::SaveRequest r = w.Take();
    return r.kind == core::options::SaveRequest::Confirm && r.mode == core::options::SaveMode::Save ? r.name : "";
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

// --- the parent city's file

const char kGameHome[] = "parent.dat", kOurHome[] = "parent.svc";
constexpr int kCityByte = 10; // the building whose first byte tells the cities apart (in the first 500,000 bytes)
constexpr DWORD kAfterColony = 0x52d4a5, kAfterMission = 0x52d2e0; // where the game's two writes of it return to

// A file nobody may read, though it can be renamed and replaced; and the same undone.
bool Deny(const std::string &path, bool deny)
{
    PSECURITY_DESCRIPTOR sd = nullptr;
    const bool ok = ConvertStringSecurityDescriptorToSecurityDescriptorA(
                        deny ? "D:P(D;;0x1;;;WD)(A;;FA;;;WD)" : "D:P(A;;FA;;;WD)", SDDL_REVISION_1, &sd, nullptr) &&
                    SetFileSecurityA(path.c_str(), DACL_SECURITY_INFORMATION, sd);
    LocalFree(sd);
    return ok;
}

void ClearHomes()
{
    for (const char *name : {kGameHome, kOurHome}) {
        for (const char *tail : {"", ".bak", ".bad", ".old", ".part", ".tmp"}) {
            const std::string p = std::string(name) + tail;
            RemoveDirectoryA(p.c_str());
            SetFileAttributesA(p.c_str(), FILE_ATTRIBUTE_NORMAL);
            DeleteFileA(p.c_str());
        }
    }
}

bool NoHomeLeftovers()
{
    for (const char *name : {kGameHome, kOurHome}) {
        for (const char *tail : {".part", ".tmp"}) {
            if (rp::Exists(std::string(name) + tail)) {
                return false;
            }
        }
    }
    return true;
}

void SetTime(const std::string &path, int secondsFromNow)
{
    FILETIME now{};
    GetSystemTimeAsFileTime(&now);
    ULARGE_INTEGER t{};
    t.LowPart = now.dwLowDateTime;
    t.HighPart = now.dwHighDateTime;
    t.QuadPart += static_cast<LONGLONG>(secondsFromNow) * 10000000;
    const FILETIME ft{t.LowPart, t.HighPart};
    const HANDLE h = CreateFileA(path.c_str(), FILE_WRITE_ATTRIBUTES, 7, nullptr, OPEN_EXISTING, 0, nullptr);
    SetFileTime(h, nullptr, nullptr, &ft);
    CloseHandle(h);
}

// A city of the game's size, told from others by one byte, as the game's own save.
std::vector<unsigned char> GameCity(unsigned char which)
{
    zeus_load_blocks(0);
    *kHighestBuildingEver = 100;
    Building(kCityByte)[0] = which;
    const int mission = *kMission;
    *kMission = 1;
    SaveWrite("test_save_svx_tmp\\city.tmpsave", 0);
    *kMission = mission;
    const std::vector<unsigned char> v = Get("test_save_svx_tmp\\city.tmpsave");
    DeleteFileA("test_save_svx_tmp\\city.tmpsave");
    return v;
}

using Game2_fn = int(__cdecl *)(const char *, int);

// The parent city the game gets when it asks for it, by that byte (0: none came in).
int HomeRead(Game2_fn load)
{
    zeus_load_blocks(0);
    *kHighestBuildingEver = 100;
    Building(kCityByte)[0] = 0;
    g_loaded.clear();
    return load(kGameHome, 0) == 0 ? Building(kCityByte)[0] : 0;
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

// Files whose own names the game cannot have: it knows each by a name that stands for it. Beside the one that is read and
// written there is another whose name differs in one letter; it keeps its bytes.
void OtherNames(Game2_fn save, Game2_fn load)
{
    namespace fn = core::save::file_names;
    namespace notice = core::ui::notice;
    const std::string dir = kDir;
    const std::wstring at = fn::FromAnsi(dir), own = L"\u0e01\U0001f3db", second = L"\u0e02\U0001f3db";
    const std::string in = fn::StandIn(dir, own), sav = dir + in + ".sav", larger = dir + in + ".svx",
                      beside = dir + fn::StandIn(dir, second) + ".sav";
    auto there = [&](const std::wstring &name) { return GetFileAttributesW((at + name).c_str()) != INVALID_FILE_ATTRIBUTES; };
    const std::vector<unsigned char> other = GameCity(8);
    Put(beside, other);
    g_check(!in.empty() && there(second + L".sav") && save_svx::StandIns(), "names: a file the game cannot name beside another");

    // Saved over a .sav of that name.
    Fresh();
    Put(sav, {1, 2, 3});
    Told();
    int r = save(sav.c_str(), 1);
    g_check(r == 0 && there(own + L".svx") && Get(sav) == std::vector<unsigned char>({1, 2, 3}) &&
                there(own + L".sav") && !there(fn::FromAnsi(in) + L".svx") &&
                !there(fn::FromAnsi(in) + L".sav") && NoLeftovers(in) && Get(beside) == other,
            "names: saved: the .svx has the file's own name; its .sav (no copy of it is anywhere) and the other file stay");
    r = load(sav.c_str(), 0);
    g_check(r == 0 && g_loaded == larger + ".part" && NoLeftovers(in), "names: the .svx read back");
    const std::vector<unsigned char> good = Get(larger);
    DeleteFileW((at + own + L".svx").c_str());

    // The game's own .sav: a copy for the game.
    const std::vector<unsigned char> games = GameCity(9);
    Put(sav, games);
    Fresh();
    r = load(sav.c_str(), 0);
    auto copyGone = [&] { return !rp::Exists(sav + ".part") && !rp::Exists(sav + ".part.tmp"); };
    g_check(r == 0 && g_loaded == sav + ".part" && Building(kCityByte)[0] == 9 && copyGone() && Get(sav) == games && there(own + L".sav"),
            "names: a .sav read by the game from a copy, which is gone after it; the file as it was");
    for (rp::Step step : {rp::Step::Create, rp::Step::ReadBack, rp::Step::Replace}) {
        Building(kCityByte)[0] = 0x77;
        g_loaded.clear();
        Told();
        rp::SetFailForTest(step);
        r = load(sav.c_str(), 0);
        rp::SetFailForTest(rp::Step::None);
        const std::string what = std::string("names: the copy fails at ") + rp::StepName(step) + ": not read, the city as it was, told";
        g_check(r == 1 && g_loaded.empty() && Building(kCityByte)[0] == 0x77 && copyGone() &&
                    Told() == notice::kSaveDiskFull.english, what.c_str());
    }
    {
        const HANDLE held = CreateFileW((at + own + L".sav").c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr);
        g_loaded.clear();
        Told();
        r = load(sav.c_str(), 0);
        CloseHandle(held);
        g_check(r == 1 && g_loaded.empty() && Told() == notice::kSaveInUse.english, "names: ... open in another program: told so");
    }

    // A colony's whose parent city in it is damaged: the city is read, parent.dat stays as it was.
    {
        const int mission = *kMission;
        const std::vector<unsigned char> home = GameCity(20);
        std::vector<unsigned char> colony = GameCity(43);
        colony.insert(colony.end(), home.begin(), home.end() - 100);
        ClearHomes();
        Put(kGameHome, home);
        Put(sav, colony);
        Fresh();
        *kMission = 11;
        Told();
        r = load(sav.c_str(), 1);
        g_check(r == 0 && g_loaded == sav + ".part" && Building(kCityByte)[0] == 43 && Get(kGameHome) == home &&
                    Told() == notice::kParentNotRead.english,
                "names: a colony's .sav, its parent city damaged: the city read, parent.dat as it was, told");
        Put(sav, games);
        *kMission = mission;
        load(sav.c_str(), 1);
        ClearHomes();
    }

    // A colony's: the parent city in it counts, as of any .sav, not the one of whatever was played before.
    {
        const int mission = *kMission;
        const std::vector<unsigned char> home = GameCity(20);
        std::vector<unsigned char> colony = GameCity(43);
        colony.insert(colony.end(), home.begin(), home.end());
        const std::vector<unsigned char> carried(home.begin(), home.begin() + std::min<size_t>(home.size(), 500000));
        ClearHomes();
        Fresh();
        Building(kCityByte)[0] = 33;
        *kMission = 1;
        save(kGameHome, 0);
        const bool before = rp::Exists(kOurHome) && HomeRead(load) == 33;
        Put(sav, colony);
        *kMission = 11;
        Told();
        r = load(sav.c_str(), 1);
        const bool ok = before && r == 0 && g_loaded == sav + ".part" && Building(kCityByte)[0] == 43 && Get(kGameHome) == carried &&
                        !rp::Exists(kOurHome) && Told().empty() && copyGone();
        g_check(ok && HomeRead(load) == 20, "names: a colony's .sav: its own parent city counts, though the game read a copy");
        *kMission = mission;
        ClearHomes();
        Put(sav, games);
    }

    // A file that has the name for the game as its own, come since: neither is read, nor given to the game.
    Put(dir + "own.sav", games);
    MoveFileA((dir + "own.sav").c_str(), sav.c_str());
    g_loaded.clear();
    Told();
    r = load(sav.c_str(), 0);
    g_check(there(fn::FromAnsi(in) + L".sav") && r == 1 && g_loaded.empty() && Told() == notice::kSaveRestart.english,
            "names: a file has it as its own name since: not read, the game is not given it");
    save_svx::SetReadsForTest(false);
    r = load(sav.c_str(), 0);
    g_check(r == 1 && g_loaded.empty() && Told() == notice::kSaveRestart.english, "names: ... nor with our reader off");
    save_svx::SetReadsForTest(true);
    DeleteFileA(sav.c_str());

    // Our writer off after a fault: neither a file of the game's name for it, nor the city lost without a word.
    Fresh();
    rp::SetFailForTest(rp::Step::Fault);
    save((dir + "x.sav").c_str(), 1);
    rp::SetFailForTest(rp::Step::None);
    Told();
    g_saved.clear();
    r = save(sav.c_str(), 1);
    g_check(!save_svx::StandIns() && r == 1 && g_saved.empty() && Told() == notice::kGameNotSaved.english && Get(sav) == games &&
                !there(fn::FromAnsi(in) + L".sav"), "names: our writer off: not saved under a name of ours, told so");
    g_loaded.clear();
    r = load(sav.c_str(), 0);
    g_check(r == 1 && g_loaded.empty() && Told() == notice::kSaveRestart.english, "names: our reader off: not read, told to restart");
    save_svx::SetOnForTest();
    save_svx::SetReadsForTest(false);
    g_check(!save_svx::StandIns(), "names: a hook our reader needs is missing: none are given");
    save_svx::SetReadsForTest(true);

    // The player deleted: what the game could not delete goes too.
    const std::string folder = dir + "Someone\\";
    CreateDirectoryA(folder.c_str(), nullptr);
    for (const wchar_t *tail : {L".sav", L".svx"}) {
        CloseHandle(CreateFileW((fn::FromAnsi(folder) + own + tail).c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr));
    }
    Put(folder + in + ".sav.part", {1});
    Put(folder + "b.sav.tmp", {1});
    Put(folder + in + ".sav.part.tmp", {1});
    save_svx::RemoveFolderForTest(folder.c_str()); // no player chosen in the list: the game's folder of all of them
    g_check(rp::Exists(folder + "b.sav.tmp") && rp::Exists(folder + in + ".sav.part"),
            "deleting a player, none chosen: the files in the folder of all players stay");
    g_check(save_svx::RemoveFolderForTest((dir + "Someone").c_str()) != 0, "names: deleting a player deletes these files too");
    DeleteFileW((at + own + L".sav").c_str());
    DeleteFileW((at + second + L".sav").c_str());
    Told();
}

// Another program that has a file open for so long.
class HeldFor {
public:
    HeldFor(const std::string &path, DWORD share, int ms)
        : h_(CreateFileA(path.c_str(), GENERIC_READ, share, nullptr, OPEN_EXISTING, 0, nullptr)), t_([this, ms] {
              for (const ULONGLONG end = GetTickCount64() + ms; GetTickCount64() < end && !done_;) {
                  Sleep(10);
              }
              CloseHandle(h_);
          })
    {
    }
    ~HeldFor()
    {
        done_ = true;
        t_.join();
    }
    bool Has() const { return h_ != INVALID_HANDLE_VALUE; }

private:
    volatile bool done_ = false;
    HANDLE h_;
    std::thread t_;
};

// Another program that takes a file for itself as soon as there is one, for so long.
class TakesNew {
public:
    TakesNew(const std::string &path, int ms) : t_([this, path, ms] {
        HANDLE h = INVALID_HANDLE_VALUE;
        while (!done_ && h == INVALID_HANDLE_VALUE) {
            h = CreateFileA(path.c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr);
        }
        if (h != INVALID_HANDLE_VALUE) {
            for (const ULONGLONG end = GetTickCount64() + ms; GetTickCount64() < end && !done_;) {
                Sleep(10);
            }
            CloseHandle(h);
        }
    })
    {
    }
    ~TakesNew()
    {
        done_ = true;
        t_.join();
    }

private:
    volatile bool done_ = false;
    std::thread t_;
};

// The home city read while another program has its file: ours (parent.svc) and the game's (parent.dat).
void HomeInUse(Game2_fn load, const std::vector<unsigned char> &ours, const std::vector<unsigned char> &games, int inOurs,
               int inGames)
{
    for (const bool svc : {true, false}) {
        const char *const file = svc ? kOurHome : kGameHome;
        const int city = svc ? inOurs : inGames;
        const auto fresh = [&] {
            ClearHomes();
            Put(file, svc ? ours : games);
            Told();
        };
        fresh();
        {
            const HeldFor alone(file, 0, 300);
            const DWORD start = GetTickCount();
            const int read = HomeRead(load);
            g_check(alone.Has() && read == city && Told().empty() && GetTickCount() - start >= 200 && NoHomeLeftovers(),
                    svc ? "svx home: another program has parent.svc for a moment: waited for, then read"
                        : "svx home: another program has parent.dat for a moment: waited for, then read");
        }
        {
            const HeldFor reader(file, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, 20000);
            const DWORD start = GetTickCount();
            const int read = HomeRead(load);
            g_check(reader.Has() && read == city && GetTickCount() - start < 900,
                    svc ? "svx home: ... that another program only reads: read at once"
                        : "svx home: ... parent.dat, that another program only reads: read at once");
        }
        {
            // It is written again while it is waited for: a part of it first, the rest later.
            const std::vector<unsigned char> &next = svc ? ours : games;
            const HANDLE h = CreateFileA(file, GENERIC_WRITE, 0, nullptr, TRUNCATE_EXISTING, 0, nullptr);
            DWORD done = 0;
            WriteFile(h, next.data(), static_cast<DWORD>(next.size() / 2), &done, nullptr);
            std::thread writer([&] {
                Sleep(200);
                DWORD rest = 0;
                WriteFile(h, next.data() + next.size() / 2, static_cast<DWORD>(next.size() - next.size() / 2), &rest, nullptr);
                CloseHandle(h);
            });
            const int read = HomeRead(load);
            writer.join();
            g_check(h != INVALID_HANDLE_VALUE && read == city && Get(file) == next,
                    svc ? "svx home: ... written again meanwhile: read when all of it is there"
                        : "svx home: ... parent.dat written again meanwhile: read when all of it is there");
        }
        fresh();
        {
            const HeldFor alone(file, 0, 20000);
            Fresh();
            Building(kCityByte)[0] = 77;
            const DWORD start = GetTickCount();
            const int r = load(kGameHome, 0);
            const DWORD ms = GetTickCount() - start;
            g_check(alone.Has() && r == 1 && Building(kCityByte)[0] == 77 && ms >= 900 && ms < 5000 && NoHomeLeftovers(),
                    svc ? "svx home: ... for long: about a second, then not read, the city in memory as it was"
                        : "svx home: ... parent.dat for long: about a second, then not read, the city in memory as it was");
            g_check(Told() == core::ui::notice::kSaveInUse.english, svc ? "svx home: ... and the player is told as before"
                                                                       : "svx home: ... and the player is told");
        }
    }
    // The other's format under either name: known only when it can be read.
    for (const bool svc : {true, false}) {
        const char *const file = svc ? kOurHome : kGameHome;
        ClearHomes();
        Put(file, svc ? games : ours);
        Told();
        const HeldFor alone(file, 0, 300);
        const int read = HomeRead(load);
        g_check(alone.Has() && read == (svc ? inGames : inOurs) && Told().empty() &&
                    g_loaded == (svc ? "parent.svc" : "parent.dat.part") && NoHomeLeftovers(),
                svc ? "svx home: another program has parent.svc, of the game's format, for a moment: read"
                    : "svx home: another program has parent.dat, of our format, for a moment: read");
    }
    // The file made of parent.svc for the game, taken before the game opens it (tried until the other program was first).
    const std::string made = std::string(kOurHome) + ".part";
    for (const bool moment : {true, false}) {
        bool right = true, first = false;
        for (int i = 0; i < 200 && right && !first; ++i) {
            ClearHomes();
            DeleteFileA(made.c_str());
            Put(kOurHome, ours);
            Told();
            Fresh();
            Building(kCityByte)[0] = 77;
            g_loaded.clear();
            const DWORD start = GetTickCount();
            const TakesNew other(made, moment ? 300 : 20000);
            const int r = load(kGameHome, 0);
            first = GetTickCount() - start >= (moment ? 200u : 900u);
            right = r == 0 ? Building(kCityByte)[0] == inOurs
                           : !moment && g_loaded.empty() && Building(kCityByte)[0] == 77 &&
                                 Told() == core::ui::notice::kSaveInUse.english;
        }
        g_check(right && first, moment ? "svx home: the file made for the game taken for a moment: waited for, then read"
                                       : "svx home: ... for long: not given to the game, the city in memory as it was, told so");
    }
    DeleteFileA(made.c_str());
    // While the game reads its own file, nobody writes it.
    ClearHomes();
    Put(kGameHome, games);
    static HANDLE s_writer;
    s_writer = INVALID_HANDLE_VALUE;
    g_whileReading = [] {
        s_writer = CreateFileA(kGameHome, GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
    };
    const int read = HomeRead(load);
    g_whileReading = nullptr;
    g_check(read == inGames && s_writer == INVALID_HANDLE_VALUE, "svx home: nobody writes parent.dat while the game reads it");
    if (s_writer != INVALID_HANDLE_VALUE) {
        CloseHandle(s_writer);
    }
    // A save that the player chose is not waited for: it can be chosen again.
    const std::string save = std::string(kDir) + "wait.svx";
    Put(save, ours);
    {
        const HeldFor alone(save, 0, 20000);
        const DWORD start = GetTickCount();
        const int r = load((std::string(kDir) + "wait.sav").c_str(), 0);
        g_check(alone.Has() && r == 1 && GetTickCount() - start < 700 && Told() == core::ui::notice::kSaveInUse.english,
                "svx: a save that another program has: told at once");
    }
    DeleteFileA(save.c_str());
    ClearHomes();
}

// Every way the parent city's file is written and read: which file there is after it, and which city the game gets.
void ParentCityFiles(Game2_fn save, Game2_fn load)
{
    const std::string dir = kDir, sav = dir + "h.sav", larger = dir + "h.svx";
    const int mission = *kMission;
    std::string why;
    svx::File f;
    auto city = [](unsigned char which) {
        Fresh();
        Building(kCityByte)[0] = which;
    };
    auto put = [&](const char *path, const std::vector<unsigned char> &bytes, int seconds) {
        Put(path, bytes);
        SetTime(path, seconds);
    };
    auto is = [](const char *path) { return svx::IsOurs(Get(path).data(), std::min<size_t>(Get(path).size(), 12), kMark); };
    auto off = [&] { // our reader and writer off after a fault (that save is not written)
        city(1);
        *kMission = 1;
        rp::SetFailForTest(rp::Step::Fault);
        save((dir + "x.sav").c_str(), 1);
        rp::SetFailForTest(rp::Step::None);
    };
    const std::vector<unsigned char> home20 = GameCity(20), home21 = GameCity(21), home22 = GameCity(22);
    ClearHomes();
    bool ok;
    int r;

    // A mission won: the parent city written.
    *kMission = 1;
    put(kGameHome, home20, -100);
    city(30);
    r = save(kGameHome, 0);
    const std::vector<unsigned char> first = Get(kOurHome);
    ok = r == 0 && is(kOurHome) && !rp::Exists(kGameHome) && Get("parent.dat.bak") == home20 && NoHomeLeftovers();
    g_check(ok && HomeRead(load) == 30 && g_loaded == "parent.svc.part" && NoHomeLeftovers(),
            "svx home: written as parent.svc; the game's parent.dat becomes parent.dat.bak; the game gets it back");
    city(31);
    r = save(kGameHome, 0);
    g_check(r == 0 && Get("parent.svc.bak") == first && HomeRead(load) == 31 && !rp::Exists(kGameHome),
            "svx home: written again: the one before is parent.svc.bak");
    for (const DWORD share : {0ul, static_cast<DWORD>(FILE_SHARE_READ)}) {
        put(kOurHome, first, -50);
        city(share ? 32 : 31);
        const HeldFor other(kOurHome, share, 300);
        r = save(kGameHome, 0);
        ok = r == 0 && Get("parent.svc.bak") == first && NoHomeLeftovers();
        g_check(ok && HomeRead(load) == (share ? 32 : 31),
                share ? "svx home: ... also while another program reads it for a moment"
                      : "svx home: ... and while another program has it for a moment, for itself alone");
    }
    {
        put(kOurHome, first, -50);
        const std::vector<unsigned char> before = Get("parent.svc.bak");
        city(31);
        const HeldFor other("parent.svc.bak", FILE_SHARE_READ, 4000);
        r = save(kGameHome, 0);
        g_check(r == 0 && Get("parent.svc.bad") == first && Get("parent.svc.bak") == before && HomeRead(load) == 31,
                "svx home: another program has parent.svc.bak: the new one is written, the one before it is parent.svc.bad");
    }

    // Failing writes: the one there is stays, whichever it is.
    for (const char *there : {kOurHome, kGameHome}) {
        ClearHomes();
        put(there, there == kOurHome ? first : home20, -100);
        const std::vector<unsigned char> before = Get(there);
        ok = true;
        for (rp::Step step : {rp::Step::Part, rp::Step::Create, rp::Step::Write, rp::Step::Flush, rp::Step::ReadBack,
                              rp::Step::Replace}) {
            city(32);
            rp::SetFailForTest(step);
            r = save(kGameHome, 0);
            rp::SetFailForTest(rp::Step::None);
            // The one there is of an earlier mission: not read in this run (the city just won stays in memory).
            ok = ok && r == 1 && Get(there) == before && NoHomeLeftovers() && HomeRead(load) == 0 && g_loaded.empty();
            save_svx::SetOnForTest(); // the game started again
            ok = ok && HomeRead(load) == (there == kOurHome ? 30 : 20);
        }
        g_check(ok, there == kOurHome ? "svx home: a write that fails at any step: parent.svc as it was, nothing left over"
                                      : "svx home: a write that fails at any step: parent.dat as it was, nothing left over");
    }

    ClearHomes();
    put(kOurHome, first, -100);
    city(32);
    g_faultAfterWrite = true;
    r = save(kGameHome, 0);
    g_faultAfterWrite = false;
    save_svx::SetOnForTest();
    g_check(r == 1 && Get(kOurHome) == first && NoHomeLeftovers() && HomeRead(load) == 30, // (the game started again)
            "svx home: a fault while the game writes: parent.svc as it was, nothing left over");

    // Which one is read.
    struct Which {
        const char *what;
        const std::vector<unsigned char> *game;
        int gameTime;
        const std::vector<unsigned char> *ours;
        int oursTime;
        int expect;
        const char *file;
    };
    city(33);
    ClearHomes();
    save(kGameHome, 0);
    const std::vector<unsigned char> ours33 = Get(kOurHome);
    const Which kWhich[] = {
        {"svx home: only the game's parent.dat: it", &home20, 0, nullptr, 0, 20, "parent.dat"},
        {"svx home: only parent.dat, in our format: it", &ours33, 0, nullptr, 0, 33, "parent.dat.part"},
        {"svx home: only parent.svc: it", nullptr, 0, &ours33, 0, 33, "parent.svc.part"},
        {"svx home: only parent.svc, holding the game's format: it", nullptr, 0, &home21, 0, 21, "parent.svc"},
        {"svx home: both, of the same second: parent.svc", &home20, -50, &ours33, -50, 33, "parent.svc.part"},
        {"svx home: both, parent.svc newer: it", &home20, -50, &ours33, -40, 33, "parent.svc.part"},
        {"svx home: both, parent.dat newer: it", &home20, -40, &ours33, -50, 20, "parent.dat"},
    };
    for (const Which &w : kWhich) {
        ClearHomes();
        if (w.game) {
            put(kGameHome, *w.game, w.gameTime);
        }
        if (w.ours) {
            put(kOurHome, *w.ours, w.oursTime);
        }
        g_check(HomeRead(load) == w.expect && g_loaded == w.file && NoHomeLeftovers(), w.what);
    }

    HomeInUse(load, ours33, home20, 33, 20);

    // A colony saved and read as .svx.
    *kMission = 12;
    ClearHomes();
    put(kOurHome, ours33, -50);
    put(kGameHome, home20, -60);
    city(40);
    r = save(sav.c_str(), 1);
    const std::vector<unsigned char> colony33 = Get(larger);
    ClearHomes();
    put(kGameHome, home22, 60); // of another adventure, and by its time newer than anything
    r += load(sav.c_str(), 1);
    ok = r == 0 && Building(kCityByte)[0] == 40 && Get(kOurHome) == ours33 && !rp::Exists(kGameHome) &&
         Get("parent.dat.bak") == home22 && NoHomeLeftovers();
    g_check(ok && HomeRead(load) == 33, "svx home: a colony's .svx carries parent.svc (not an older parent.dat); reading it "
                                        "writes parent.svc, another adventure's parent.dat becomes .bak");
    ClearHomes();
    put(kOurHome, ours33, -60);
    put(kGameHome, home20, -50);
    city(41);
    r = save(sav.c_str(), 1);
    const std::vector<unsigned char> colony20 = Get(larger);
    ClearHomes();
    r += load(sav.c_str(), 1);
    ok = r == 0 && Get(kOurHome) == home20 && !rp::Exists(kGameHome);
    g_check(ok && HomeRead(load) == 20 && g_loaded == kOurHome,
            "svx home: a colony with the game's parent.dat: carried whole; reading it writes parent.svc as it was");
    // Its parent city cannot be written: nothing read, nothing changed.
    ClearHomes();
    put(kOurHome, home21, -50);
    CreateDirectoryA("parent.svc.tmp", nullptr);
    city(42);
    g_loaded.clear();
    Told();
    r = load(sav.c_str(), 1);
    RemoveDirectoryA("parent.svc.tmp");
    ok = r == 1 && g_loaded.empty() && Building(kCityByte)[0] == 42 && Get(kOurHome) == home21 && !rp::Exists(larger + ".part");
    g_check(ok && Told() == core::ui::notice::kSaveDiskFull.english && HomeRead(load) == 21,
            "svx home: a colony's .svx whose parent city cannot be written: not read, the city and the files as they were");

    // A colony's .sav: the game writes parent.dat itself.
    std::vector<unsigned char> colonySav = GameCity(43);
    colonySav.insert(colonySav.end(), home20.begin(), home20.end());
    const std::vector<unsigned char> carried20(home20.begin(), home20.begin() + std::min<size_t>(home20.size(), 500000));
    DeleteFileA(larger.c_str());
    Put(sav, colonySav);
    for (int second = 0; second < 2; ++second) { // ours older, and ours by its time newer (as of the same second)
        ClearHomes();
        put(kOurHome, ours33, second ? 60 : -50);
        r = load(sav.c_str(), 1);
        ok = r == 0 && Building(kCityByte)[0] == 43 && Get(kGameHome) == carried20 && !rp::Exists(kOurHome) &&
             Get("parent.svc.bak") == ours33;
        g_check(ok && HomeRead(load) == 20,
                second ? "svx home: ... also when parent.svc is newer by its time"
                       : "svx home: a colony's .sav: its parent city counts, another adventure's parent.svc becomes .bak");
    }
    ClearHomes();
    put(kOurHome, ours33, 60);
    CreateDirectoryA("parent.svc.bak", nullptr); // it cannot be renamed
    r = load(sav.c_str(), 1);
    ok = r == 0 && rp::Exists(kOurHome);
    g_check(ok && HomeRead(load) == 20, "svx home: ... and when parent.svc cannot be renamed, it is not the one read");
    // Loads after which parent.svc still counts.
    ClearHomes();
    put(kOurHome, ours33, -50);
    ok = load((dir + "none.sav").c_str(), 1) != 0 && Get(kOurHome) == ours33;
    ok = load(sav.c_str(), 0) == 0 && Get(kOurHome) == ours33 && ok;
    *kMission = 2;
    ok = load(sav.c_str(), 1) == 0 && Get(kOurHome) == ours33 && ok;
    g_check(ok && HomeRead(load) == 33, "svx home: a .sav that is not there, read without its parent city, or not a colony's: parent.svc stays");

    // The parent city written while the game's parent.dat cannot be renamed.
    ClearHomes();
    *kMission = 1;
    put(kGameHome, home20, 60);
    CreateDirectoryA("parent.dat.bak", nullptr);
    city(34);
    r = save(kGameHome, 0);
    g_check(r == 0 && rp::Exists(kGameHome) && HomeRead(load) == 34,
            "svx home: written while parent.dat cannot be renamed: parent.svc is the one read");

    // A parent city that is not read: the game goes on with the colony and saves it as the parent city.
    ClearHomes();
    std::vector<unsigned char> bad = ours33;
    bad[bad.size() - 5] ^= 1;
    put(kOurHome, bad, -50);
    *kMission = 12;
    ok = HomeRead(load) == 0 && g_loaded.empty();
    city(44);
    Told();
    g_saved.clear();
    r = save_svx::SaveForTest(kGameHome, 0, kAfterColony);
    ok = ok && Told() == core::ui::notice::kParentNotRead.english;
    g_check(ok && r == 1 && g_saved.empty() && Get(kOurHome) == bad && !rp::Exists("parent.svc.bak"),
            "svx home: damaged: not read, and the colony is not written over it");
    for (const auto &s : SpoiltStarts(ours33)) {
        ClearHomes();
        put(kOurHome, s.second, -50);
        Told();
        ok = HomeRead(load) == 0 && g_loaded.empty() && Told() == core::ui::notice::kSaveDamaged.english;
        city(44);
        g_saved.clear();
        r = save_svx::SaveForTest(kGameHome, 0, kAfterColony);
        const std::string what = std::string("svx home: ") + s.first + ": not read, nor written over by the colony";
        g_check(ok && r == 1 && g_saved.empty() && Get(kOurHome) == s.second && !rp::Exists("parent.svc.bak"), what.c_str());
    }
    std::vector<unsigned char> older = home21; // the first version the game still reads
    Put32(older, 0, 202);
    ClearHomes();
    put(kOurHome, older, -50);
    g_check(HomeRead(load) == 21 && g_loaded == kOurHome, "svx home: parent.svc from an older version of the game: read");
    Told();
    ClearHomes();
    put(kOurHome, ours33, -50);
    ok = HomeRead(load) == 33;
    r = save_svx::SaveForTest(kGameHome, 0, kAfterColony);
    g_check(ok && r == 0 && Get("parent.svc.bak") == ours33 && HomeRead(load) == 33,
            "svx home: read: written back after the colony");
    put(kOurHome, bad, -50);
    HomeRead(load);
    *kMission = 1;
    city(45);
    r = save_svx::SaveForTest(kGameHome, 0, kAfterMission);
    g_check(r == 0 && HomeRead(load) == 45, "svx home: not read once, then a mission of a new adventure won: written");

    // The city in memory stays the colony in the missions after it too, until a save is read.
    ClearHomes();
    put(kOurHome, bad, -50);
    *kMission = 12;
    HomeRead(load); // the colony won: not read
    ok = save_svx::SaveForTest(kGameHome, 0, kAfterColony) == 1;
    ok = HomeRead(load) == 0 && ok; // the next mission of the parent city: not read either
    *kMission = 3;
    ok = save_svx::SaveForTest(kGameHome, 0, kAfterMission) == 1 && Get(kOurHome) == bad && ok;
    g_check(ok, "svx home: not read: nor written over when the mission after the colony is won");
    Put(dir + "m.sav", GameCity(49));
    ok = load((dir + "m.sav").c_str(), 1) == 0;
    ok = save_svx::SaveForTest(kGameHome, 0, kAfterMission) == 0 && ok;
    g_check(ok && HomeRead(load) == 49, "svx home: ... but after another save is read, it is written again");

    // The parent city not written: a colony founded after it does not take the older one along.
    ClearHomes();
    put(kOurHome, ours33, -50);
    *kMission = 2;
    city(50);
    rp::SetFailForTest(rp::Step::Create);
    Told();
    r = save(kGameHome, 0);
    rp::SetFailForTest(rp::Step::None);
    g_check(r == 1 && Told().empty(), "svx home: could not be written: nothing is said on the screens after a won mission");
    ok = HomeRead(load) == 0 && ToldParentNotSaved();
    g_check(ok, "svx home: ... the next mission goes on with that city: save it under a new name and do not go on");
    for (int next = 9; next <= 13; ++next) {
        *kChosenMission = static_cast<signed char>(next);
        const bool colony = next >= 10;
        ok = save_svx::ColonyIsNext() == colony && HomeRead(load) == 0 &&
             (colony ? Told() == core::ui::notice::kParentNotRead.english : ToldParentNotSaved());
        g_check(ok, colony ? "svx home: ... the next one is a colony, which clears it: only that it cannot be read"
                           : "svx home: ... the last mission that is not a colony");
    }
    *kChosenMission = 0;
    *kMission = 12;
    city(51);
    ok = r == 1 && save(sav.c_str(), 1) == 0 && Told() == core::ui::notice::kParentNotRead.english;
    const std::vector<unsigned char> alone = Get(larger);
    ok = ok && svx::Parse(alone.data(), alone.size(), kMark, &f, &why) == svx::Check::Ok && !(f.header.flags & svx::kHasParent);
    ok = ok && HomeRead(load) == 0 && save_svx::SaveForTest(kGameHome, 0, kAfterColony) == 1 && Get(kOurHome) == ours33;
    g_check(ok, "svx home: could not be written: a colony is saved without the older one, and won it is not written over it");
    save_svx::SetOnForTest();
    DeleteFileA(sav.c_str());
    ok = load(sav.c_str(), 1) == 0 && Building(kCityByte)[0] == 51 && HomeRead(load) == 0 && Get(kOurHome) == ours33;
    g_check(ok, "svx home: a colony's .svx without a parent city: another adventure's is not read for it");
    *kMission = 1;
    city(52);
    ok = save(kGameHome, 0) == 0;
    g_check(ok && HomeRead(load) == 52, "svx home: ... and a new adventure's is written and read again");

    // Not written when the mission was won: written again before the next one begins.
    using save_svx::HomeCity;
    const auto notWritten = [&](unsigned char which) {
        ClearHomes();
        put(kOurHome, ours33, -50);
        *kMission = 2;
        std::strcpy(At<char>(0xf2a992), "Perseus");
        city(which);
        rp::SetFailForTest(rp::Step::Write);
        const bool failed = save(kGameHome, 0) == 1 && Get(kOurHome) == ours33;
        Told();
        return failed;
    };
    ok = notWritten(61) && save_svx::SaveHomeAgain() == HomeCity::NotSaved && Told().empty() && Get(kOurHome) == ours33;
    ok = save_svx::SaveHomeAgain() == HomeCity::NotSaved && ok;
    g_check(ok, "svx home: written again: fails as before, as often as it is tried, and nothing is said");
    rp::SetFailForTest(rp::Step::None);
    ok = save_svx::SaveHomeAgain() == HomeCity::Safe && HomeRead(load) == 61 && Get("parent.svc.bak") == ours33;
    g_check(ok, "svx home: written again: the city in memory, and the next mission reads it");
    city(62);
    ok = save_svx::SaveHomeAgain() == HomeCity::Safe && HomeRead(load) == 61;
    g_check(ok, "svx home: ... only once: the city in memory is not written over it later");
    ok = notWritten(63);
    rp::SetFailForTest(rp::Step::None);
    std::strcpy(At<char>(0xf2a992), "Heracles");
    ok = ok && save_svx::SaveHomeAgain() == HomeCity::Safe && Get(kOurHome) == ours33;
    g_check(ok, "svx home: written again: not in another adventure");
    ok = notWritten(64);
    rp::SetFailForTest(rp::Step::None);
    *kMission = 3;
    ok = ok && save_svx::SaveHomeAgain() == HomeCity::Safe && Get(kOurHome) == ours33;
    g_check(ok, "svx home: written again: not when another mission is in memory");
    ok = notWritten(65);
    rp::SetFailForTest(rp::Step::None);
    save_svx::ForgetHome();
    ok = ok && save_svx::SaveHomeAgain() == HomeCity::Safe && Get(kOurHome) == ours33;
    g_check(ok, "svx home: written again: not after the next mission has begun");
    ok = notWritten(66);
    rp::SetFailForTest(rp::Step::None);
    ok = load((dir + "m.sav").c_str(), 1) == 0 && ok;
    *kMission = 2;
    ok = ok && save_svx::SaveHomeAgain() == HomeCity::Safe && Get(kOurHome) == ours33;
    g_check(ok, "svx home: written again: not after another save was read");
    ok = notWritten(67);
    rp::SetFailForTest(rp::Step::None);
    save_svx::SetWritableForTest(false);
    ok = ok && save_svx::SaveHomeAgain() == HomeCity::NeedsRestart && Told().empty() && Get(kOurHome) == ours33;
    ok = ok && HomeRead(load) == 0 && Told() == core::ui::notice::kGameNotSaved.english;
    save_svx::SetWritableForTest(true);
    g_check(ok, "svx home: written again: saves are off for this run: only after a restart, and no other name is asked for");
    // Our writer off after a fault: the game's own save of it, for a city of the game's size.
    const auto faulted = [&](unsigned char which, bool large) {
        off();
        const bool failed = notWritten(which);
        rp::SetFailForTest(rp::Step::None);
        ClearHomes();
        if (large) {
            MakeLarger();
        }
        return failed;
    };
    ok = faulted(68, false);
    CreateDirectoryA("parent.dat.part", nullptr);
    ok = ok && save_svx::SaveHomeAgain() == HomeCity::NotSaved && Told().empty() && !rp::Exists(kGameHome);
    RemoveDirectoryA("parent.dat.part");
    ok = ok && save_svx::SaveHomeAgain() == HomeCity::Safe && rp::Exists(kGameHome);
    save_svx::SetOnForTest();
    g_check(ok, "svx home: written again: our writer is off: by the game, once it can");
    ok = faulted(69, true) && save_svx::SaveHomeAgain() == HomeCity::NeedsRestart && Told().empty() &&
         !rp::Exists(kGameHome) && !rp::Exists(kOurHome);
    save_svx::SetOnForTest();
    Fresh();
    g_check(ok, "svx home: written again: our writer is off and the city larger than the game's: only after a restart");
    // A colony won: its results in the home city, which cannot be written; its number is in memory by then.
    ClearHomes();
    put(kOurHome, ours33, -50);
    *kMission = 12;
    ok = HomeRead(load) == 33;
    *kMission = 2;
    city(70);
    rp::SetFailForTest(rp::Step::Write);
    ok = save_svx::SaveForTest(kGameHome, 0, kAfterColony) == 1 && Told().empty() && ok;
    rp::SetFailForTest(rp::Step::None);
    ok = save_svx::SaveHomeAgain() == HomeCity::Safe && HomeRead(load) == 70 && ok;
    g_check(ok, "svx home: written again: after a won colony");
    // The home city of the won colony could not be read: the colony is never written as it.
    ClearHomes();
    put(kOurHome, bad, -50);
    *kMission = 12;
    ok = HomeRead(load) == 0 && save_svx::SaveForTest(kGameHome, 0, kAfterColony) == 1;
    ok = ok && save_svx::SaveHomeAgain() == HomeCity::Safe && Get(kOurHome) == bad;
    save_svx::SetOnForTest();
    g_check(ok, "svx home: written again: not a colony whose home city was not read");
    ok = notWritten(71);
    rp::SetFailForTest(rp::Step::None);
    Place(0x4fdef0, reinterpret_cast<void *>(&AdventureFinal));
    DetourOf<void(__cdecl *)()>(save_svx::Detours(&r), r, 0x4fdef0)();
    ok = ok && save_svx::SaveHomeAgain() == HomeCity::Safe && Get(kOurHome) == ours33;
    g_check(ok, "svx home: written again: not after the adventure's end");
    Told();
    save_svx::ForgetHome();
    *At<char>(0xf2a992) = 0;

    // The game cannot write parent.dat while it reads a colony's .sav: it does not say so.
    ClearHomes();
    put(kOurHome, ours33, -50);
    put(kGameHome, home22, -60);
    DeleteFileA(larger.c_str());
    Put(sav, colonySav);
    *kMission = 12;
    g_parentDatLocked = true;
    ok = load(sav.c_str(), 1) == 0;
    g_parentDatLocked = false;
    ok = ok && Get(kOurHome) == ours33 && Get(kGameHome) == home22 && HomeRead(load) == 0 && g_loaded.empty();
    g_check(ok, "svx home: a colony's .sav whose parent city the game could not write: no other one is read for it");
    save_svx::SetOnForTest();

    // Another program has parent.svc open: it is not given to the game unseen.
    ClearHomes();
    put(kOurHome, ours33, -50);
    {
        const HANDLE h = CreateFileA(kOurHome, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                                     OPEN_EXISTING, 0, nullptr);
        ok = HomeRead(load) == 0 && g_loaded.empty();
        off();
        ok = HomeRead(load) == 0 && g_loaded.empty() && ok;
        save_svx::SetOnForTest();
        CloseHandle(h);
    }
    g_check(ok && HomeRead(load) == 33, "svx home: open in another program: not read by the game, and read once it is free");

    // Only the hook that keeps ours from the game is there.
    save_svx::SetReadsForTest(false);
    *kMission = 1;
    ok = HomeRead(load) == 0 && g_loaded.empty();
    Put(larger, colony33);
    DeleteFileA(sav.c_str());
    ok = load(larger.c_str(), 1) == 1 && g_loaded.empty() && Get(kOurHome) == ours33 && ok;
    save_svx::SetReadsForTest(true);
    g_check(ok, "svx home: a hook missing: ours are kept from the game, a colony's .svx leaves the parent city as it was");
    Put(sav, colonySav);

    // Our reader and writer off after a fault.
    for (int withOld = 0; withOld < 2; ++withOld) {
        ClearHomes();
        put(kOurHome, ours33, -50);
        if (withOld) {
            put(kGameHome, home20, -60);
        }
        off();
        *kMission = 12;
        ok = HomeRead(load) == 0 && g_loaded.empty();
        city(46);
        g_saved.clear();
        r = save_svx::SaveForTest(kGameHome, 0, kAfterColony);
        save_svx::SetOnForTest();
        g_check(ok && r == 1 && g_saved.empty() && HomeRead(load) == 33,
                withOld ? "svx home: ... nor is an older parent.dat read instead"
                        : "svx home: off after a fault: parent.svc is kept from the game and the colony not written over it");
    }
    ClearHomes();
    put(kOurHome, home21, -50); // the game's format
    off();
    ok = HomeRead(load) == 21 && g_loaded == kOurHome;
    save_svx::SetOnForTest();
    g_check(ok, "svx home: off after a fault: parent.svc in the game's own format is read by the game");
    off();
    *kMission = 12;
    DeleteFileA(larger.c_str());
    DeleteFileA((dir + "k.sav").c_str());
    city(47);
    g_saved.clear();
    r = save((dir + "k.sav").c_str(), 1);
    save_svx::SetOnForTest();
    g_check(r == 1 && g_saved.empty() && !rp::Exists(dir + "k.sav"),
            "svx home: ... but a colony is not saved by the game then: it would append parent.dat, which is not there");
    ClearHomes();
    const std::vector<unsigned char> small1 = SmallSave(300000, 1), small2 = SmallSave(300000, 2);
    put(kOurHome, small1, -50);
    put(kGameHome, small2, -60);
    off();
    *kMission = 12;
    city(47);
    g_saved.clear();
    r = save((dir + "k.sav").c_str(), 1);
    save_svx::SetOnForTest();
    g_check(r == 1 && g_saved.empty() && !rp::Exists(dir + "k.sav"),
            "svx home: ... nor when an older parent.dat is there: the game would append that one");
    // The parent city in parent.dat, more than the game's own save of a colony can carry.
    for (int size : {500000, 500001}) {
        ClearHomes();
        Put(kGameHome, SmallSave(size, 0x24));
        off();
        *kMission = 12;
        city(47);
        g_saved.clear();
        r = save((dir + "k.sav").c_str(), 1);
        save_svx::SetOnForTest();
        ok = size == 500000 ? r == 0 && !g_saved.empty() : r == 1 && g_saved.empty();
        g_check(ok, size == 500000 ? "svx home: off after a fault: a colony with a parent city of 500,000 bytes: saved by the game"
                                   : "svx home: ... of 500,001 bytes: not saved (the game would cut it short)");
        DeleteFileA((dir + "k.sav").c_str());
    }
    ClearHomes();
    put(kOurHome, ours33, 60);
    off();
    *kMission = 12;
    r = load(sav.c_str(), 1);
    ok = r == 0 && Get(kGameHome) == carried20 && !rp::Exists(kOurHome) && HomeRead(load) == 20;
    save_svx::SetOnForTest();
    g_check(ok && HomeRead(load) == 20, "svx home: off after a fault: a colony's .sav: another adventure's parent.svc goes");
    for (int cut = 0; cut < 2; ++cut) {
        ClearHomes();
        put(kOurHome, ours33, 60);
        put(kGameHome, home20, -50);
        off();
        city(48);
        g_cut = cut != 0;
        g_saved.clear();
        r = save_svx::SaveForTest(kGameHome, 0, kAfterMission);
        g_cut = false;
        save_svx::SetOnForTest();
        if (cut) {
            ok = r == 1 && Get(kOurHome) == ours33 && Get(kGameHome) == home20 && HomeRead(load) == 33;
        }
        else {
            ok = r == 0 && !rp::Exists(kOurHome) && Get("parent.svc.bak") == ours33 && Get("parent.dat.bak") == home20 &&
                 HomeRead(load) == 48;
        }
        g_check(ok && !g_saved.empty() && NoHomeLeftovers(),
                cut ? "svx home: ... and when the game's file is cut short, the parent city there is stays"
                    : "svx home: off after a fault: a mission won: the game's parent.dat counts, parent.svc becomes .bak");
    }

    // A damaged parent city's file never takes the place of a good backup.
    std::vector<std::pair<const char *, std::vector<unsigned char>>> spoilt = SpoiltStarts(ours33);
    spoilt.emplace_back("a byte in it another", bad);
    const std::string svcBak = std::string(kOurHome) + ".bak", svcBad = std::string(kOurHome) + ".bad";
    const auto kept = [&](const std::vector<unsigned char> &was) {
        return Get(svcBak) == ours33 && Get(svcBad) == was && rp::Exists(svcBad);
    };
    for (const auto &s : spoilt) {
        const std::string what = std::string("svx home: ") + s.first + ": the good .bak stays, it becomes .bad: ";
        ClearHomes();
        put(kOurHome, s.second, -50);
        Put(svcBak, ours33);
        *kMission = 1;
        city(51);
        r = save(kGameHome, 0);
        ok = r == 0 && kept(s.second) && HomeRead(load) == 51 && NoHomeLeftovers();
        g_check(ok, (what + "a mission won").c_str());

        ClearHomes();
        *kMission = 12;
        put(kOurHome, s.second, -50);
        Put(svcBak, ours33);
        Put(larger, colony20);
        DeleteFileA(sav.c_str());
        r = load(sav.c_str(), 1);
        ok = r == 0 && kept(s.second) && Get(kOurHome) == home20 && NoHomeLeftovers();
        g_check(ok, (what + "a colony's .svx, which brings its own").c_str());

        ClearHomes();
        put(kOurHome, s.second, -50);
        Put(svcBak, ours33);
        DeleteFileA(larger.c_str());
        Put(sav, colonySav);
        r = load(sav.c_str(), 1);
        ok = r == 0 && kept(s.second) && !rp::Exists(kOurHome) && Get(kGameHome) == carried20 && NoHomeLeftovers();
        g_check(ok, (what + "a colony's .sav, of which the game writes parent.dat").c_str());
    }
    // Good ones become the .bak as before, whatever their format, also over a .bak that is good.
    std::vector<unsigned char> cutShort = home21;
    cutShort.resize(cutShort.size() - 100);
    struct Before {
        const char *what;
        const std::vector<unsigned char> *was, *bak;
        bool good;
    };
    std::vector<unsigned char> newer = ours33; // written by a later version that this one cannot read
    newer[14] = static_cast<unsigned char>(svx::kFormat + 1);
    uint32_t headerLength = 0;
    std::memcpy(&headerLength, newer.data() + 16, sizeof(headerLength));
    Put32(newer, headerLength - 4, svx::Crc32(newer.data(), headerLength - 4));
    const Before kBefore[] = {
        {"svx home: ... from a later version of ours", &newer, &home22, true},
        {"svx home: replaced: the .bak, ours", &ours33, &home22, true},
        {"svx home: ... the game's own", &home21, &ours33, true},
        {"svx home: ... of 500,000 bytes, as long as the game carries one", &carried20, &ours33, true},
        {"svx home: ... of an older version", &older, &ours33, true},
        {"svx home: ... damaged, over a damaged .bak", &bad, &cutShort, true},
        {"svx home: ... the game's own, cut short, over a good .bak: that one stays", &cutShort, &ours33, false},
    };
    for (const Before &b : kBefore) {
        ClearHomes();
        put(kOurHome, *b.was, -50);
        Put(svcBak, *b.bak);
        *kMission = 1;
        city(52);
        r = save(kGameHome, 0);
        g_check(r == 0 && Get(svcBak) == (b.good ? *b.was : *b.bak) && rp::Exists(svcBad) == !b.good && HomeRead(load) == 52,
                b.what);
    }
    *kMission = 12;
    for (const int own : {1, 0}) { // a colony's .svx, which brings its own; its .sav, of which the game writes parent.dat
        ClearHomes();
        put(kOurHome, ours33, -50);
        Put(svcBak, home22);
        DeleteFileA((own ? sav : larger).c_str());
        Put(own ? larger : sav, own ? colony20 : colonySav);
        r = load(sav.c_str(), 1);
        g_check(r == 0 && Get(svcBak) == ours33 && !rp::Exists(svcBad) && HomeRead(load) == 20,
                own ? "svx home: a good one replaced by a colony's .svx: the .bak, over a good one"
                    : "svx home: ... by a colony's .sav: the same");
    }
    *kMission = 1;
    ClearHomes(); // the game writes parent.dat while ours is off
    put(kGameHome, cutShort, -50);
    Put("parent.dat.bak", home20);
    off();
    city(53);
    r = save_svx::SaveForTest(kGameHome, 0, kAfterMission);
    save_svx::SetOnForTest();
    g_check(r == 0 && Get("parent.dat.bak") == home20 && Get("parent.dat.bad") == cutShort && HomeRead(load) == 53,
            "svx home: off after a fault: the game's parent.dat over a damaged one: the good .bak stays");

    // The copy of a damaged one cannot be made: the new one is written all the same.
    ClearHomes();
    put(kGameHome, cutShort, -50);
    Put("parent.dat.bak", home20);
    Put("parent.dat.bad", home21);
    SetFileAttributesA("parent.dat.bad", FILE_ATTRIBUTE_READONLY);
    off();
    city(54);
    r = save_svx::SaveForTest(kGameHome, 0, kAfterMission);
    save_svx::SetOnForTest();
    g_check(r == 0 && Get("parent.dat.bak") == home20 && Get("parent.dat.bad") == home21 && HomeRead(load) == 54,
            "svx home: ... and the damaged one cannot be copied: written, the good .bak stays");
    ClearHomes();
    put(kOurHome, bad, -50);
    CreateDirectoryA(svcBak.c_str(), nullptr);
    *kMission = 1;
    city(55);
    r = save(kGameHome, 0);
    g_check(r == 0 && !rp::Exists(svcBad) && HomeRead(load) == 55,
            "svx home: replaced: a damaged one that cannot be copied: written");
    const auto held = [](const std::string &p) {
        return CreateFileA(p.c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr);
    };
    // Another program has the .bak open, so nobody can say whether it is good: it is not touched for a damaged one.
    ClearHomes();
    put(kOurHome, bad, -50);
    Put(svcBak, ours33);
    city(56);
    HANDLE h = held(svcBak);
    r = save(kGameHome, 0);
    CloseHandle(h);
    g_check(r == 0 && h != INVALID_HANDLE_VALUE && kept(bad) && HomeRead(load) == 56,
            "svx home: replaced: the .bak open in another program: written, the damaged one becomes .bad");
    // It has the parent city's own file: nothing is written, and that stays.
    ClearHomes();
    put(kOurHome, ours33, -50);
    Put(svcBak, home20);
    city(57);
    Told();
    h = held(kOurHome);
    r = save(kGameHome, 0);
    CloseHandle(h);
    ok = Told().empty();
    save_svx::SetOnForTest(); // the game started again
    g_check(ok && r == 1 && h != INVALID_HANDLE_VALUE && Get(kOurHome) == ours33 && Get(svcBak) == home20 &&
                !rp::Exists(svcBad) && NoHomeLeftovers() && HomeRead(load) == 33,
            "svx home: the file itself open in another program: not written, both stay");
    // The same with files that open and cannot be read: nothing says that they are damaged.
    const auto locked = [](const std::string &p) {
        HANDLE f = CreateFileA(p.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                               OPEN_EXISTING, 0, nullptr);
        std::vector<unsigned char> d;
        const bool opens = f != INVALID_HANDLE_VALUE && LockFile(f, 0, 0, 0x7fffffff, 0);
        g_check(opens && !rp::ReadAll(p, 1 << 28, &d, nullptr) && GetLastError() == ERROR_LOCK_VIOLATION,
                "svx home: (a file that opens and cannot be read)");
        return f;
    };
    ClearHomes();
    put(kOurHome, bad, -50);
    Put(svcBak, ours33);
    city(58);
    h = locked(svcBak);
    r = save(kGameHome, 0);
    CloseHandle(h);
    g_check(r == 0 && kept(bad) && HomeRead(load) == 58,
            "svx home: replaced: the .bak opens and cannot be read: written, the damaged one becomes .bad");
    ClearHomes();
    put(kOurHome, ours33, -50);
    Put(svcBak, home20);
    city(59);
    h = locked(kOurHome);
    r = save(kGameHome, 0);
    CloseHandle(h);
    ok = Told().empty();
    save_svx::SetOnForTest();
    g_check(ok && r == 1 && Get(kOurHome) == ours33 && Get(svcBak) == home20 && !rp::Exists(svcBad) && NoHomeLeftovers() &&
                HomeRead(load) == 33,
            "svx home: the file itself opens and cannot be read: not written, both stay");
    // The good .bak stays whichever way the damaged one goes, and however the .bak cannot be read.
    const char *const kWays[] = {"a mission won", "a colony's .svx", "a colony's .sav", "the game's own parent.dat"};
    const char *const kUnread[] = {"is open elsewhere", "opens and cannot be read", "may not be read"};
    for (int way = 0; way < 4; ++way) {
        for (int unread = 0; unread < 3; ++unread) {
            const std::string home = way == 3 ? kGameHome : kOurHome;
            const std::vector<unsigned char> &was = way == 3 ? cutShort : bad, &good = way == 3 ? home20 : ours33;
            ClearHomes();
            put(home.c_str(), was, -50);
            Put(home + ".bak", good);
            DeleteFileA(larger.c_str());
            DeleteFileA(sav.c_str());
            if (way == 1 || way == 2) {
                Put(way == 1 ? larger : sav, way == 1 ? colony20 : colonySav);
            }
            if (way == 3) {
                off();
            }
            *kMission = way == 1 || way == 2 ? 12 : 1;
            city(61);
            ok = unread != 2 || Deny(home + ".bak", true);
            h = unread == 2 ? nullptr : unread == 1 ? locked(home + ".bak") : held(home + ".bak");
            r = way == 0   ? save(kGameHome, 0)
                : way == 3 ? save_svx::SaveForTest(kGameHome, 0, kAfterMission)
                           : load(sav.c_str(), 1);
            if (h) {
                CloseHandle(h);
            }
            else {
                ok = Deny(home + ".bak", false) && ok;
            }
            save_svx::SetOnForTest();
            g_check(ok && r == 0 && h != INVALID_HANDLE_VALUE && Get(home + ".bak") == good && Get(home + ".bad") == was &&
                        HomeRead(load) == (way == 1 || way == 2 ? 20 : 61),
                    (std::string("svx home: the good .bak ") + kUnread[unread] +
                     ": it stays, the damaged one becomes .bad: " + kWays[way]).c_str());
        }
    }
    // One that cannot be read but could be replaced: only our own look at it keeps the new one from taking its place.
    for (const int way : {0, 1, 3}) {
        const std::string home = way == 3 ? kGameHome : kOurHome;
        const std::vector<unsigned char> &there = way == 3 ? home21 : ours33;
        ClearHomes();
        put(home.c_str(), there, -50);
        Put(home + ".bak", home20);
        DeleteFileA(sav.c_str());
        Put(larger, colony20);
        if (way == 3) {
            off();
        }
        *kMission = way == 1 ? 12 : 1;
        city(62);
        Told();
        ok = Deny(home, true);
        r = way == 0   ? save(kGameHome, 0)
            : way == 3 ? save_svx::SaveForTest(kGameHome, 0, kAfterMission)
                       : load(sav.c_str(), 1);
        const std::string told = Told();
        ok = Deny(home, false) && ok && told.empty() == (way != 1); // a won mission: said later
        save_svx::SetOnForTest();
        g_check(ok && r == 1 && Get(home) == there && Get(home + ".bak") == home20 && !rp::Exists(home + ".bad") &&
                    NoHomeLeftovers(),
                (std::string("svx home: one that may not be read is not replaced: ") + kWays[way]).c_str());
    }
    // A colony's .svx, which brings its own.
    *kMission = 12;
    ClearHomes();
    DeleteFileA(sav.c_str());
    put(kOurHome, ours33, -50);
    Put(svcBak, home22);
    DeleteFileA(sav.c_str());
    Put(larger, colony20);
    g_loaded.clear();
    Told();
    h = locked(kOurHome);
    r = load(sav.c_str(), 1);
    CloseHandle(h);
    ok = Told() == core::ui::notice::kSaveInUse.english;
    g_check(ok && r == 1 && g_loaded.empty() && Get(kOurHome) == ours33 && Get(svcBak) == home22 && !rp::Exists(svcBad) &&
                NoHomeLeftovers(),
            "svx home: ... by a colony's .svx: not read, both stay, the player is told why");
    ClearHomes();
    put(kOurHome, bad, -50);
    CreateDirectoryA(svcBak.c_str(), nullptr);
    CreateDirectoryA(svcBad.c_str(), nullptr);
    r = load(sav.c_str(), 1);
    g_check(r == 0 && Get(kOurHome) == home20 && NoHomeLeftovers(),
            "svx home: a colony's .svx over a damaged one that cannot be copied: read, its own written");
    RemoveDirectoryA(svcBad.c_str());
    *kMission = 1;
    ClearHomes(); // the game's own file, given up for ours
    put(kGameHome, cutShort, -50);
    Put("parent.dat.bak", home20);
    city(60);
    r = save(kGameHome, 0);
    g_check(r == 0 && !rp::Exists(kGameHome) && Get("parent.dat.bak") == home20 && Get("parent.dat.bad") == cutShort &&
                HomeRead(load) == 60,
            "svx home: given up for ours: a damaged parent.dat: the good .bak stays, it becomes .bad");

    ClearHomes();
    for (const std::string &p : {sav, larger, dir + "x.sav", dir + "x.svx", dir + "m.sav"}) {
        DeleteFileA(p.c_str());
    }
    *kMission = mission;
}

// file_exists, as the game's: whether the file opens. A path of 4 is not looked at: it is not there.
int __cdecl FileExists(const char *path)
{
    if (path == reinterpret_cast<const char *>(4)) {
        return 0;
    }
    const HANDLE h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) {
        return 0;
    }
    CloseHandle(h);
    return 1;
}

// The save on the command line: what cmdline_parse takes with its two calls ours.
void StartFile()
{
    const std::string dir = kDir;
    const auto takes = [&](const char *name) { return save_svx::StartTakesForTest((dir + name).c_str()); };
    Place(0x50a800, reinterpret_cast<void *>(&FileExists));
    for (const char *name : {"s one.svx", "s two.sav", "s both.svx", "s both.sav", "s map.map", "s other.svc", "s.txt"}) {
        Put(dir + name, {1});
    }
    g_check(takes("s one.svx") && takes("S ONE.SVX") && takes("s one.sav") && takes("S One.SAV"),
            "svx start: a .svx is taken, and the .sav of which only the .svx is there; any case, spaces in the name");
    g_check(takes("s two.sav") && !takes("s two.svx"), "svx start: only the .sav there: it is taken, its .svx is not");
    g_check(takes("s both.sav") && takes("s both.svx"), "svx start: both there: either is taken");
    g_check(!takes("s none.sav") && !takes("s none.svx") && !takes("s map.map") && !takes("s other.svc") &&
                !takes("s other.sav") && !takes("s.txt") && !takes("s one") && !takes("s one.map"),
            "svx start: none there, another kind of file, a name without its extension: not taken");
    save_svx::SetLargerForTest(false);
    g_check(takes("s one.svx") && takes("s one.sav"), "svx start: the same with the game's own counts");
    save_svx::SetLargerForTest(true);

    save_svx::SetReadsForTest(false);
    g_check(takes("s two.sav") && takes("s both.sav") && !takes("s one.sav") && !takes("s one.svx") && !takes("s both.svx"),
            "svx start: a hook that reading ours needs is missing: the .sav only, as the game");
    save_svx::SetReadsForTest(true);
    const bool bad = save_svx::StartTakesForTest(reinterpret_cast<const char *>(4));
    g_check(!bad && takes("s two.sav") && !takes("s one.sav") && !takes("s one.svx") && !takes("s both.svx"),
            "svx start: a fault while looking: not taken, and from then on the .sav only, as the game");
    save_svx::SetOnForTest();
    g_check(takes("s one.sav"), "svx start: ... until the game is started again");
    for (const char *name : {"s one.svx", "s two.sav", "s both.svx", "s both.sav", "s map.map", "s other.svc", "s.txt"}) {
        DeleteFileA((dir + name).c_str());
    }
}

} // namespace

// The game's own save with one packed block (the year's, 5), a raw one behind the length's flag (6) and one of zeros
// that the game leaves out (7), before the buildings: where each starts in the file.
struct Blocks3 {
    std::vector<unsigned char> file;
    size_t packed = 0, raw = 0, zeros = 0, scenario = 0, buildings = 0;
};
Blocks3 WithBlocks(unsigned char which)
{
    const std::vector<unsigned char> plain = GameCity(which);
    const size_t head = 8 + 300 * 20;
    Blocks3 b;
    b.file.assign(plain.begin(), plain.begin() + head);
    auto entry = [&](uint32_t block, uint32_t size) {
        Put32(b.file, 8 + 20 * block, 1);
        Put32(b.file, 8 + 20 * block + 8, 1);
        Put32(b.file, 8 + 20 * block + 12, size);
    };
    auto add32 = [&](uint32_t v) {
        b.file.resize(b.file.size() + 4);
        Put32(b.file, b.file.size() - 4, v);
    };
    std::vector<unsigned char> data(3000);
    for (size_t i = 0; i < data.size(); ++i) {
        data[i] = static_cast<unsigned char>(i % 61 + i / 700);
    }
    const svx::Section s = svx::Pack(svx::Kind::Records, 5, 1, 0, data.data(), data.size(), &svx::Implode);
    g_check(s.packing == svx::Packing::Implode, "(the test's packed block is packed)");
    entry(5, 3000);
    b.packed = b.file.size();
    add32(static_cast<uint32_t>(s.stored.size()));
    b.file.insert(b.file.end(), s.stored.begin(), s.stored.end());
    entry(6, 100);
    b.raw = b.file.size();
    add32(0x80000000);
    b.file.insert(b.file.end(), data.begin(), data.begin() + 100);
    entry(7, 500);
    b.zeros = b.file.size();
    add32(0);
    b.scenario = b.file.size();
    b.file.insert(b.file.end(), plain.begin() + head, plain.end());
    b.buildings = b.scenario + kScenarioSize;
    return b;
}

// The file made this long (its new end is not written: no time and no room on most disks).
bool Lengthened(const std::string &path, LONG size)
{
    const HANDLE h = CreateFileA(path.c_str(), GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
    const bool ok = SetFilePointer(h, size, nullptr, FILE_BEGIN) == static_cast<DWORD>(size) && SetEndOfFile(h);
    CloseHandle(h);
    return ok;
}

bool ToldParentCut()
{
    using namespace core::ui::notice;
    return Told() == std::string(kParentIncomplete.english) + "|" + kParentLoadEarlier.english;
}

// A colony's save of the game's own whose parent city the game has cut (it carries 500,000 bytes of parent.dat). The game
// writes that part over parent.dat, which may still be the whole city, of this colony or of another. made: a city's
// blocks. reader: for the messages.
void ParentCityCut(Game2_fn load, const Blocks3 &made, const char *reader)
{
    using Bytes = std::vector<unsigned char>;
    const std::string sav = std::string(kDir) + "own.sav", svxFile = std::string(kDir) + "cut.svx",
                      datBak = std::string(kGameHome) + ".bak", datBad = std::string(kGameHome) + ".bad",
                      datOld = std::string(kGameHome) + ".old", ourBak = std::string(kOurHome) + ".bak";
    const std::string inUse = core::ui::notice::kSaveInUse.english, diskFull = core::ui::notice::kSaveDiskFull.english;
    Bytes good = made.file;
    Put32(good, made.scenario + 0x650, 11); // its mission: a colony
    const Bytes home = SmallSave(620000, 5), carried(home.begin(), home.begin() + 500000), small = SmallSave(300000, 9);
    Bytes other = home, third = home, halfDone = home, otherEnd = home;
    other[400000] ^= 1;                   // another city, or another save of it
    third[300000] ^= 1;
    halfDone.resize(600000);              // the same, itself not whole
    otherEnd.resize(500000);              // what the game has made of it already
    const auto colony = [&](const Bytes &carries) {
        Bytes c = good;
        c.insert(c.end(), carries.begin(), carries.end());
        return c;
    };
    const auto svxColony = [&](const Bytes &carries) {
        const svx::Section blocks = svx::Pack(svx::Kind::Blocks, 0, 0, 0, good.data(), good.size(), nullptr);
        const svx::Section parent = svx::Pack(svx::Kind::Parent, 0, 0, 0, carries.data(), carries.size(), nullptr);
        return svx::Build("PERICLES", svx::Header{}, {blocks, parent});
    };
    const int mission = *kMission;
    const Bytes none;
    const auto there = [&](const Bytes &dat, const Bytes &bak, const Bytes &bad) {
        ClearHomes();
        for (const auto &f : {std::make_pair(std::string(kGameHome), &dat), std::make_pair(datBak, &bak),
                              std::make_pair(datBad, &bad)}) {
            if (!f.second->empty()) {
                Put(f.first, *f.second);
            }
        }
    };
    const auto files = [&](const Bytes &dat, const Bytes &bak, const Bytes &bad, const Bytes &old = Bytes()) {
        return Get(kGameHome) == dat && Get(datBak) == bak && Get(datBad) == bad && Get(datOld) == old && NoHomeLeftovers();
    };
    const auto read = [&](const Bytes &save, int parent, rp::Step fail = rp::Step::None) {
        Put(sav, save);
        Fresh();
        int saved = 0;
        std::memcpy(&saved, save.data() + made.scenario + 0x650, sizeof(saved));
        *kMission = saved; // as the reader of the game does
        g_homeAt = good.size();
        g_loaded.clear();
        Told();
        rp::SetFailForTest(fail);
        const int r = load(sav.c_str(), parent);
        rp::SetFailForTest(rp::Step::None);
        g_homeAt = 0;
        return r == 0 && Get(sav) == save;
    };
    // Not read: the game was not even asked, and why is told.
    const auto refused = [&](const Bytes &save, const std::string &why, rp::Step fail = rp::Step::None) {
        return !read(save, 1, fail) && g_loaded.empty() && Get(sav) == save && Told() == why;
    };
    const auto check = [&](bool ok, const char *what) { g_check(ok, (std::string(what) + reader).c_str()); };
    struct Case {
        const char *what;
        const Bytes *dat, *bak, *bad;      // parent.dat, its .bak and its .bad before
        bool kept;                         // the whole city is parent.dat afterwards
        const Bytes *bakAfter, *badAfter;
    };
    const Case cases[] = {
        {"parent.dat is the whole one: it stays", &home, &none, &none, true, &none, &none},
        {"parent.dat.bak is the whole one, parent.dat a small one: it is parent.dat again", &small, &home, &none, true, &home,
         &none},
        {"parent.dat.bak is the whole one, parent.dat another whole one: both are kept", &other, &home, &none, true, &home,
         &other},
        {"there is no parent.dat, its .bak is the whole one: it is parent.dat again", &none, &home, &none, true, &home, &none},
        {"there is no parent.dat, its .bad is the whole one: it is parent.dat again", &none, &small, &home, true, &small, &home},
        {"parent.dat is a small one: read and told", &small, &none, &none, false, &none, &none},
        {"parent.dat is another whole one: read and told, a copy of that one", &other, &none, &none, false, &other, &none},
        {"... there is a copy already", &other, &other, &none, false, &other, &none},
        {"... over a small .bak", &other, &small, &none, false, &other, &none},
        {"... the .bak is a third one: both are kept", &other, &third, &none, false, &third, &other},
        {"parent.dat is not whole itself: read and told", &halfDone, &none, &none, false, &none, &none},
        {"parent.dat is as short: read and told", &otherEnd, &none, &none, false, &none, &none},
        {"there is no parent.dat: read and told", &none, &none, &none, false, &none, &none},
    };
    for (const Case &c : cases) {
        there(*c.dat, *c.bak, *c.bad);
        Put(kOurHome, Ours(good, 0)); // of whatever was played before
        const bool ok = read(colony(carried), 1) && (c.kept ? Told().empty() : ToldParentCut()) &&
                        files(c.kept ? home : carried, *c.bakAfter, *c.badAfter) && !rp::Exists(kOurHome) && rp::Exists(ourBak);
        g_loaded.clear();
        *kMission = mission; // the way back
        const bool back = load(kGameHome, 0) == 0 && g_loaded == kGameHome;
        check(ok && back, (std::string("a colony's parent city the game has cut, ") + c.what).c_str());
        Told();
    }
    // Asked for the city alone (a preview, the export's check): parent.dat is not touched, nothing is said.
    there(other, home, none); // the whole one, for a colony that is to be played
    check(read(colony(carried), 0) && files(other, home, none) && Told().empty(),
          "a colony's parent city the game has cut, the city alone asked for: parent.dat as it was");
    // Another colony is read, or a city that is none, while parent.dat is a whole one.
    there(home, none, none);
    bool ok = read(colony(small), 1) && files(small, home, none) && Told().empty();
    check(ok, "another colony's save: a copy of a parent.dat too large for its own colony's save");
    check(ok && read(colony(carried), 1) && files(home, home, none) && Told().empty(), "... and its own colony gets it back");
    there(home, none, none);
    Bytes city = good;
    Put32(city, made.scenario + 0x650, 10);
    check(read(city, 1) && files(home, none, none) && Told().empty(), "a save that is not a colony's: no copy, parent.dat as it was");
    there(small, none, none);
    check(read(colony(carried), 1) && files(carried, none, none), "a parent.dat that its colony's save has all of: no copy");
    there(small, none, small);
    ok = Lengthened(datBad, 512 * 1024 * 1024 + 1) && read(colony(carried), 1) && ToldParentCut() && Get(kGameHome) == carried;
    check(ok, "a colony's parent city the game has cut, a parent.dat.bad far longer than any city: not waited for");
    // Three whole ones: none is lost, also when the one put back comes from beside the others.
    there(other, third, home);
    check(read(colony(carried), 1) && files(home, third, home, other) && Told().empty(),
          "a colony's parent city the game has cut, parent.dat.bad is the whole one, two others are there: all three are kept");
    there(small, none, none);
    Put(datOld, home);
    check(read(colony(carried), 1) && files(home, none, none, home) && Told().empty(),
          "a colony's parent city the game has cut, parent.dat.old is the whole one: it is parent.dat again");
    // The .bak cannot be written: the next name.
    there(home, small, none);
    SetFileAttributesA(datBak.c_str(), FILE_ATTRIBUTE_READONLY);
    ok = read(colony(small), 1) && files(small, small, home) && Told().empty();
    SetFileAttributesA(datBak.c_str(), FILE_ATTRIBUTE_NORMAL);
    check(ok, "another colony's save, parent.dat.bak may not be written: the copy is parent.dat.bad");
    // It cannot be read, or not be kept, now: nothing is read, and the next load finds it.
    {
        there(home, none, none);
        bool first = false;
        double waited = 0;
        {
            const HeldFor held(kGameHome, FILE_SHARE_WRITE, 5000);
            const double from = rp::Now();
            first = refused(colony(carried), inUse);
            waited = rp::Now() - from;
        }
        first = first && files(home, none, none);
        check(first, "a colony's parent city the game has cut, another program has parent.dat: not read, told");
        check(waited < 1800, "... after a second, not one for each step");
        check(first && read(colony(carried), 1) && files(home, none, none) && Told().empty(), "... and read by the next load");
        {
            const HeldFor held(kGameHome, FILE_SHARE_WRITE, 5000);
            first = refused(colony(small), inUse);
        }
        first = first && files(home, none, none);
        check(first, "another colony's save, another program has a parent.dat that may be the only one: not read, told");
        check(first && read(colony(small), 1) && files(small, home, none) && Told().empty(), "... and read by the next load");
        there(small, home, none);
        {
            const HeldFor held(datBak, FILE_SHARE_WRITE, 5000);
            first = refused(colony(carried), inUse);
        }
        first = first && files(small, home, none);
        check(first, "a colony's parent city the game has cut, another program has parent.dat.bak: not read, told");
        check(first && read(colony(carried), 1) && files(home, home, none) && Told().empty(), "... and read by the next load");
        {
            there(home, none, none);
            const HeldFor held(kGameHome, FILE_SHARE_WRITE, 5000);
            first = read(colony(carried), 0) && read(city, 1);
        }
        check(first && files(home, none, none) && Told().empty(), "... the city alone asked for, or one that is no colony: read");
    }
    for (const rp::Step step : {rp::Step::Write, rp::Step::Replace}) {
        there(none, home, none);
        ok = refused(colony(carried), diskFull, step) && files(none, home, none);
        check(ok, "a colony's parent city the game has cut, the whole one cannot be put back: not read, told");
        check(ok && read(colony(carried), 1) && files(home, home, none) && Told().empty(), "... and put back by the next load");
        there(other, none, none);
        ok = refused(colony(small), diskFull, step) && files(other, none, none);
        check(ok, "another colony's save, no copy of parent.dat can be made: not read, told");
    }
    // Of our own format: it was saved again from such a colony.
    if (!*reader) {
        const auto readOurs = [&](const Bytes &carries) {
            Put(svxFile, svxColony(carries));
            Fresh();
            *kMission = 11;
            Told();
            return load(svxFile.c_str(), 1) == 0;
        };
        ClearHomes();
        g_check(readOurs(carried) && ToldParentCut() && Get(kOurHome) == carried,
                "a .svx of a colony with a parent city the game has cut: read and told");
        ClearHomes();
        const Bytes edge = SmallSave(500000, 3);
        g_check(readOurs(edge) && Told().empty() && Get(kOurHome) == edge,
                "a .svx of a colony with a whole parent city of just 500,000 bytes: read, nothing told");
        there(carried, home, none);
        g_check(readOurs(carried) && Told().empty() && Get(kOurHome) == home && files(none, home, carried),
                "a .svx of a colony with a parent city the game has cut, parent.dat.bak is the whole one: that one, nothing told");
        there(none, none, none);
        Put(kOurHome, home);
        g_check(read(colony(carried), 1) && Told().empty() && Get(kGameHome) == home,
                "a colony's parent city the game has cut, parent.svc is the whole one: it is parent.dat again");
        there(small, home, none);
        g_check(readOurs(small) && Told().empty() && files(none, home, small),
                "a small parent.dat is retired: not over a .bak that is too large for a colony's save");
        there(other, home, none);
        g_check(readOurs(small) && Told().empty() && files(none, home, other), "... nor is another one as large");
        there(home, home, small);
        g_check(readOurs(small) && Told().empty() && files(none, home, small), "... the same one: no second copy");
        there(small, home, other);
        g_check(readOurs(small) && Told().empty() && files(none, home, other, small), "... nor over a .bad that is another one");
        there(third, home, other);
        g_check(readOurs(small) && Told().empty() && files(none, home, other, third), "... nor is a third one lost");
        {
            there(home, none, none);
            bool first = false;
            {
                const HeldFor held(kGameHome, FILE_SHARE_WRITE, 5000);
                g_loaded.clear();
                first = !readOurs(carried) && g_loaded.empty() && Told() == inUse;
            }
            first = first && files(home, none, none) && !rp::Exists(kOurHome);
            g_check(first, "a .svx of a colony with a parent city the game has cut, another program has parent.dat: not read, told");
            g_check(first && readOurs(carried) && Told().empty() && Get(kOurHome) == home && files(none, home, none),
                    "... and read by the next load, with the whole one");
        }
        DeleteFileA(svxFile.c_str());
    }
    Put(sav, made.file);
    *kMission = mission;
    load(sav.c_str(), 1);
    ClearHomes();
    Told();
}

// A damaged save of the game's own: the game reads it as far as it goes, the city it had gone by then, and says nothing.
void GameOwnDamaged(Game2_fn load)
{
    namespace notice = core::ui::notice;
    const std::string sav = std::string(kDir) + "own.sav";
    const Blocks3 good = WithBlocks(44);
    using Bytes = std::vector<unsigned char>;
    auto cut = [&](size_t n) { return Bytes(good.file.begin(), good.file.begin() + static_cast<ptrdiff_t>(n)); };
    std::vector<std::pair<const char *, Bytes>> damaged;
    damaged.emplace_back("cut in the table of its blocks", cut(3000));
    damaged.emplace_back("cut after the table", cut(8 + 300 * 20));
    damaged.emplace_back("cut in a block's length", cut(good.packed + 2));
    damaged.emplace_back("cut in a packed block", cut(good.packed + 40));
    damaged.emplace_back("cut in a raw block", cut(good.raw + 40));
    damaged.emplace_back("its last byte missing", cut(good.file.size() - 1));
    Bytes b = good.file;
    std::fill_n(b.begin() + static_cast<ptrdiff_t>(good.packed) + 4, 200, static_cast<unsigned char>(0));
    damaged.emplace_back("bytes 0 in a packed block", b);
    b = good.file;
    Put32(b, 8 + 20 * 5 + 12, 2999);
    damaged.emplace_back("a packed block of another length than its table says", b);
    b.resize(500000); // the length at which the game cuts a parent city, not a city
    damaged.emplace_back("... of 500,000 bytes", b);
    b = good.file;
    Put32(b, 4, 138);
    damaged.emplace_back("another number of blocks", b);
    Bytes last = good.file; // its last block packed as well
    {
        const Bytes data(3000, 7);
        const svx::Section s = svx::Pack(svx::Kind::Records, 138, 1, 0, data.data(), data.size(), &svx::Implode);
        Put32(last, 8 + 20 * 138, 1);
        Put32(last, 8 + 20 * 138 + 8, 1);
        Put32(last, 8 + 20 * 138 + 12, 3000);
        last.resize(last.size() + 4);
        Put32(last, last.size() - 4, static_cast<uint32_t>(s.stored.size()));
        last.insert(last.end(), s.stored.begin(), s.stored.end());
        b = last;
        std::fill(b.end() - 10, b.end(), static_cast<unsigned char>(0));
        damaged.emplace_back("bytes 0 in its last block", b);
    }
    damaged.emplace_back("nothing but 0", Bytes(good.file.size(), 0));
    damaged.emplace_back("empty", Bytes());
    damaged.emplace_back("3 bytes long", cut(3));
    for (const uint32_t version : {201u, 322u}) {
        b = good.file;
        Put32(b, 0, version);
        damaged.emplace_back("of a version the game does not read", b);
    }
    // A colony's: after its last block the parent city's file, which the game writes over parent.dat.
    const Blocks3 home = WithBlocks(45);
    auto colony = [&](const Bytes &parent) {
        Bytes all = good.file;
        all.insert(all.end(), parent.begin(), parent.end());
        return all;
    };
    auto homeCut = [&](size_t n) { return Bytes(home.file.begin(), home.file.begin() + static_cast<ptrdiff_t>(n)); };
    std::vector<std::pair<const char *, Bytes>> colonies; // whole themselves, their parent city not
    colonies.emplace_back("2 bytes of its parent city", colony(homeCut(2)));
    colonies.emplace_back("cut in the table of its parent city", colony(homeCut(3000)));
    colonies.emplace_back("cut in a block of its parent city", colony(homeCut(home.packed + 40)));
    colonies.emplace_back("the last byte missing", colony(homeCut(home.file.size() - 1)));
    b = home.file;
    std::fill_n(b.begin() + static_cast<ptrdiff_t>(home.packed) + 4, 200, static_cast<unsigned char>(0));
    colonies.emplace_back("bytes 0 in its parent city", colony(b));
    b = home.file;
    b.push_back(7);
    colonies.emplace_back("more after its parent city", colony(b));
    const int mission = *kMission;
    for (const char *reader : {"", ", also without our reader", ", also with our reader off after a fault"}) {
        if (std::strstr(reader, "without")) {
            save_svx::SetReadsForTest(false);
        }
        else if (*reader) {
            save_svx::ReadingOffForTest();
        }
        for (const auto &d : damaged) {
            Put(sav, d.second);
            Fresh();
            Building(kCityByte)[0] = 0x77;
            g_loaded.clear();
            Told();
            const int r = load(sav.c_str(), 1);
            const std::string what = std::string("the game's own save, ") + d.first +
                                     ": refused as damaged, the city as it was" + reader;
            g_check(r == 1 && g_loaded.empty() && Building(kCityByte)[0] == 0x77 && Get(sav) == d.second &&
                        Told() == notice::kSaveDamaged.english, what.c_str());
        }
        // A colony's: the city is read, its parent city is not, and the one that is there stays.
        for (const auto &c : colonies) {
            ClearHomes();
            Put(sav, c.second);
            Put(kGameHome, home.file);
            Fresh();
            *kMission = 11;
            g_loaded.clear();
            Told();
            const int r = load(sav.c_str(), 1);
            const bool city = r == 0 && g_loaded == sav && Told() == notice::kParentNotRead.english &&
                              Get(kGameHome) == home.file && !rp::Exists(kOurHome);
            g_loaded.clear();
            const bool stays = load(kGameHome, 0) == 1 && g_loaded.empty() && Told() == notice::kParentNotRead.english;
            std::string why;
            g_check(city && stays && !save_svx::GameSaveUnpacks(c.second, &why),
                    (std::string("the game's own save of a colony, ") + c.first +
                     ": the city read, told that its parent city is not, parent.dat as it was" + reader).c_str());
            Put(sav, good.file); // a city without one, so that the next is not taken for that colony
            *kMission = mission;
            load(sav.c_str(), 1);
            ClearHomes();
        }
        // What must go on being read.
        std::vector<std::pair<const char *, Bytes>> whole;
        whole.emplace_back("whole, with packed, raw and left out blocks", good.file);
        whole.emplace_back("whole, its last block packed", last);
        whole.emplace_back("a colony's, with its parent city", colony(home.file));
        whole.emplace_back("a colony's, its parent city whole and of just 500,000 bytes", colony(SmallSave(500000, 3)));
        whole.emplace_back("a colony's, its parent city in our format", colony(Ours(home.file, 0)));
        b = homeCut(home.raw);
        Put32(b, 0, 235);
        whole.emplace_back("a colony's, its parent city of an older version", colony(b));
        for (const uint32_t version : {202u, 235u, 320u}) { // an older one's blocks are not known
            b = cut(good.raw);
            Put32(b, 0, version);
            whole.emplace_back("of an older version, whatever is in it", b);
        }
        whole.emplace_back("cut short, but under another extension", cut(good.raw));
        for (const auto &w : whole) {
            const std::string file = &w == &whole.back() ? std::string(kDir) + "own.pak" : sav;
            Put(file, w.second);
            Fresh();
            g_loaded.clear();
            Told();
            const int r = load(file.c_str(), 0);
            g_check(r == 0 && g_loaded == file && Told().empty(),
                    (std::string("the game's own save, ") + w.first + ": read" + reader).c_str());
            if (std::strncmp(w.first, "a colony's", 10) == 0) { // and with it its parent city
                ClearHomes();
                Fresh();
                *kMission = 11;
                g_homeAt = good.file.size();
                const auto carries = w.second.begin() + static_cast<ptrdiff_t>(good.file.size());
                const int colonyRead = load(file.c_str(), 1);
                g_homeAt = 0;
                g_check(colonyRead == 0 && Told().empty() &&
                            Get(kGameHome) == Bytes(carries, carries + std::min<ptrdiff_t>(w.second.end() - carries, 500000)),
                        (std::string("the game's own save, ") + w.first + ": that one becomes parent.dat" + reader).c_str());
                *kMission = mission;
                ClearHomes();
            }
        }
        DeleteFileA((std::string(kDir) + "own.pak").c_str());
        ParentCityCut(load, good, reader);
        save_svx::SetReadsForTest(true);
        save_svx::SetOnForTest();
    }
    Put(sav, good.file);
    save_svx::SetCheckFaultForTest(true);
    g_loaded.clear();
    Told();
    int r = load(sav.c_str(), 1);
    g_check(r == 0 && g_loaded == sav && Told().empty(), "the game's own save, a fault in the check: the game reads it");
    save_svx::SetCheckFaultForTest(false);
    save_svx::SetOnForTest();
    g_check(Lengthened(sav, 65 * 1024 * 1024), "(a file of 65 MB made)");
    g_loaded.clear();
    Told();
    r = load(sav.c_str(), 1);
    g_check(r == 1 && g_loaded.empty() && Told() == notice::kSaveDamaged.english,
            "the game's own save, 65 MB long: damaged, not read into memory");
    Put(sav, good.file);
    save_svx::SetCheckFaultForTest(true);
    load(sav.c_str(), 1);
    save_svx::SetCheckFaultForTest(false);
    const std::string svx = std::string(kDir) + "own.svx";
    Put(svx, Ours(good.file, 0));
    DeleteFileA(sav.c_str());
    r = load(sav.c_str(), 1);
    g_check(r == 0 && g_loaded == svx + ".part" && Told().empty(), "... after it ours are still read");
    save_svx::SetOnForTest();
    DeleteFileA(svx.c_str());
    // The parent city's file is left as it was: the game cuts it at 500,000 bytes itself.
    ClearHomes();
    Fresh();
    *kMission = 1;
    b = GameCity(45);
    b.resize(500000);
    Put(kGameHome, b);
    g_loaded.clear();
    Told();
    r = load(kGameHome, 0);
    g_check(r == 0 && g_loaded == kGameHome && Told().empty(), "the game's own parent city, cut at 500,000 bytes: read");
    ClearHomes();
    *kMission = mission;

    // Another program has it, or takes it before the game opens it.
    Put(sav, good.file);
    {
        const HANDLE held = CreateFileA(sav.c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr);
        Fresh();
        Building(kCityByte)[0] = 0x77;
        g_loaded.clear();
        Told();
        const int r = load(sav.c_str(), 1);
        CloseHandle(held);
        g_check(r == 1 && g_loaded.empty() && Building(kCityByte)[0] == 0x77 && Told() == notice::kSaveInUse.english,
                "the game's own save, another program has it: not given to the game, the player told");
    }
    g_cannotOpen = true;
    Told();
    r = load(sav.c_str(), 1);
    g_check(r == 1 && g_loaded == sav && Told() == notice::kSaveInUse.english,
            "... the game cannot open it: another program may be using it");
    ClearHomes();
    Fresh();
    *kMission = 1;
    Put(kGameHome, home.file);
    r = load(kGameHome, 0);
    g_check(r == 1 && Told().empty(), "... of the parent city: nothing of a save that the player did not choose");
    ClearHomes();
    *kMission = mission;
    Put(svx, Ours(good.file, 0));
    DeleteFileA(sav.c_str());
    r = load(sav.c_str(), 1);
    g_check(r == 1 && g_loaded == svx + ".part" && Told() == notice::kSaveInUse.english,
            "svx: the game cannot open what it was given: another program may be using it, not damaged");
    g_cannotOpen = false;
    g_doesNotRead = true;
    r = load(sav.c_str(), 1);
    g_check(r == 1 && Told() == notice::kSaveDamaged.english, "svx: the game opens it and does not read the city: damaged");
    g_doesNotRead = false;
    DeleteFileA(svx.c_str());
    g_loaded.clear();
    r = load(sav.c_str(), 1);
    g_check(r == 1 && g_loaded == sav && Told().empty(), "the game's own save that is not there: the game's to say");
}

void SvxFiles(void (*check)(bool ok, const char *what))
{
    g_check = check;
    core::diag::InstallExceptionLog(); // the guard catches the fault of the fallback's test, as in the DLL
    int n = 0;
    const Detour *list = larger_tables::Detours(&n);
    const auto routeSlot = DetourOf<int(__cdecl *)(int, int *)>(list, n, 0x4cc650);
    const Detour *svxList = save_svx::Detours(&n);
    const auto save = DetourOf<int(__cdecl *)(const char *, int)>(svxList, n, 0x50e2c0);
    const auto load = DetourOf<int(__cdecl *)(const char *, int)>(svxList, n, 0x50e610);
    const auto adventureFinal = DetourOf<void(__cdecl *)()>(svxList, n, 0x4fdef0);
    Place(0x50e2c0, reinterpret_cast<void *>(&SaveWrite));
    Place(0x50e610, reinterpret_cast<void *>(&SaveLoad));
    Place(0x5231e0, reinterpret_cast<void *>(&WarningShow));
    Place(0x4cc650, reinterpret_cast<void *>(&RouteSlot));
    save_svx::SetLargerForTest(true);
    CreateDirectoryA(kDir, nullptr);
    rp::SetRecycleForTest(&Recycle);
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
              *kWarnings == 1 && g_warnings == 1 && g_warning == 7 && NoLeftovers("c") &&
              svx::Parse(file.data(), file.size(), kMark, &f, &why) == svx::Check::Ok;
    g_check(ok, "svx: a larger city is written as .svx from the game's own blocks; \"Game saved\" once, after it");
    int records = 0;
    for (const svx::SectionView &s : f.sections) {
        records += s.kind == svx::Kind::Records;
    }
    g_check(ok && f.header.highest[0] == 4000 && f.header.highest[1] == 2000 && f.header.highest[2] == 1000 &&
                f.header.limits[0] == kBuildingTable.Count() && f.header.flags == svx::kStaysLarge && records == 4,
            "svx: ... its header (highest numbers, limits) and a section per table with records in use");
    g_check(g_recycled.empty() && Get(sav) == std::vector<unsigned char>({1, 2, 3}),
            "svx: ... the .sav of a fixed name stays: no copy of it is anywhere");
    // ... and it is not read in place of the new one, though the clock was put back after it was written.
    {
        HANDLE h = CreateFileA(sav.c_str(), FILE_WRITE_ATTRIBUTES, 0, nullptr, OPEN_EXISTING, 0, nullptr);
        FILETIME later{};
        later.dwHighDateTime = 0x01f00000; // 2043
        later.dwLowDateTime = 1;
        const bool set = SetFileTime(h, nullptr, nullptr, &later) != 0;
        CloseHandle(h);
        const int saved = save(sav.c_str(), 1);
        g_check(set && saved == 0 && rp::Exists(sav) && core::save::svx_files::Pick(sav, "", core::save::svx_files::Pair{".sav", ".svx"}) == larger,
                "svx: ... not read in place of the new one, though its time is later");
    }
    // The shell faults over the old .sav (a program that extends it): the save is done, and the next ones are.
    {
        namespace sf = core::options::save_files;
        constexpr DWORD kPlayersOwn = 0x401a7a;
        const std::vector<unsigned char> old = GameCity(3);
        Put(sav, old);
        MakeLarger();
        rp::SetRecycleForTest(nullptr);
        sf::SetShellForTest(+[](const wchar_t *) { *static_cast<volatile int *>(nullptr) = 1; });
        g_warnings = 0;
        Told();
        const int first = save_svx::SaveForTest(sav.c_str(), 1, kPlayersOwn), shown = g_warnings;
        const bool quiet = Told().empty() && Get(sav) == old;
        Fresh();
        g_loaded.clear();
        const bool readsNew = load(sav.c_str(), 0) == 0 && g_loaded == larger + ".part" && IsLargerCity();
        g_warnings = 0;
        const int second = save_svx::SaveForTest(sav.c_str(), 1, kPlayersOwn);
        g_check(first == 0 && shown == 1 && quiet && readsNew,
                "svx: Windows faults while the old .sav goes to the Recycle Bin: saved and said so; the .sav stays, the new one is read");
        g_check(second == 0 && g_warnings == 1 && g_saved == larger + ".part" && Told().empty(),
                "svx: ... the larger city can be saved again");
        sf::SetShellForTest(nullptr);
        rp::SetRecycleForTest(&Recycle);
    }
    Put(sav, {1, 2, 3});
    const std::string copy = dir + "c-old1.sav";
    Put(copy, {1, 2, 3});
    r = save(sav.c_str(), 1);
    g_check(r == 0 && !rp::Exists(sav) && g_recycled.empty(), "svx: ... for good when its newest copy is the same");
    DeleteFileA(copy.c_str());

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
    g_check(larger_tables::Count().Any() == false && larger_tables::Ever() == larger_tables::Fit::Larger,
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
    ok = ok && !e.openable && e.note == core::ui::notice::kSaveNeedsLargerLimits.english;
    save_svx::SetLargerForTest(true);
    e.openable = true;
    e.size -= 1;
    save_svx::Classify(larger, &e);
    g_check(ok && !e.openable && e.note == core::ui::notice::kSaveDamaged.english,
            "svx: the save window's line: readable; the larger tables off; a size that does not match: damaged");
    // Another program has it open: neither listed as damaged nor read, and told as such.
    {
        const HANDLE held = CreateFileA(larger.c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr);
        e.openable = true;
        e.size += 1;
        save_svx::Classify(larger, &e);
        g_loaded.clear();
        Told();
        r = load(larger.c_str(), 0);
        CloseHandle(held);
        g_check(!e.openable && e.note == core::ui::notice::kSaveInUse.english && r == 1 && g_loaded.empty() &&
                    Told() == core::ui::notice::kSaveInUse.english,
                "svx: open in another program: the window's line and the message say so, not \"damaged\"");
    }
    // The file for the game's reader cannot be written.
    CreateDirectoryA((larger + ".part").c_str(), nullptr);
    g_loaded.clear();
    r = load(larger.c_str(), 0);
    RemoveDirectoryA((larger + ".part").c_str());
    g_check(r == 1 && g_loaded.empty() && Told() == core::ui::notice::kSaveDiskFull.english,
            "svx: a file the reading needs cannot be written: told that the disk may be full");
    // More than the larger tables hold: only a newer version writes that.
    {
        const std::vector<unsigned char> was = Get(larger);
        svx::File big;
        svx::Parse(was.data(), was.size(), kMark, &big, &why);
        svx::Header head = big.header;
        head.highest[0] = kBuildingTable.Count();
        const std::vector<unsigned char> blocks(big.sections[0].data, big.sections[0].data + big.sections[0].size);
        Put(larger, svx::Build("PERICLES", head,
                               {svx::Pack(svx::Kind::Blocks, 0, 0, 0, blocks.data(), blocks.size(), nullptr)}));
        e.openable = true;
        e.size = Get(larger).size();
        save_svx::Classify(larger, &e);
        r = load(larger.c_str(), 0);
        ok = !e.openable && e.note == core::ui::notice::kSaveFromNewerVersion.english && r == 1 &&
             Told() == core::ui::notice::kSaveFromNewerVersion.english;
        save_svx::SetLargerForTest(false);
        r = load(larger.c_str(), 0);
        ok = ok && r == 1 && Told() == core::ui::notice::kSaveNeedsLargerLimits.english;
        save_svx::SetLargerForTest(true);
        Put(larger, was);
        g_check(ok, "svx: numbers past the larger tables: from a newer version; without them: too large now");
    }

    // Damaged: nothing read, the city as it was.
    const std::vector<unsigned char> good = Get(larger);
    std::vector<unsigned char> bad = good;
    bad[bad.size() - 3] ^= 0x10;
    Put(larger, bad);
    Fresh();
    Building(3999)[0] = 0x77;
    g_loaded.clear();
    r = load(sav.c_str(), 0);
    g_check(r == 1 && g_loaded.empty() && Building(3999)[0] == 0x77 && Building(4000)[0] == 0 &&
                Told() == core::ui::notice::kSaveDamaged.english,
            "svx: a damaged .svx is not read and the city stays as it was");
    for (const bool reads : {true, false}) { // false: a hook our reader needs is missing
        save_svx::SetReadsForTest(reads);
        for (const auto &s : SpoiltStarts(good)) {
            Put(larger, s.second);
            Fresh();
            Building(3999)[0] = 0x77;
            g_loaded.clear();
            Told();
            r = load(sav.c_str(), 0);
            core::options::save_files::Entry e;
            e.size = s.second.size();
            e.openable = true;
            save_svx::Classify(larger, &e);
            const std::string what = std::string("svx: ") + s.first +
                                     (reads ? ": not read, listed as damaged" : ": ... nor given to the game without our reader");
            const char *const text = reads ? core::ui::notice::kSaveDamaged.english : core::ui::notice::kSaveRestart.english;
            g_check(r == 1 && g_loaded.empty() && Building(3999)[0] == 0x77 && Told() == text && !e.openable &&
                        e.note == core::ui::notice::kSaveDamaged.english,
                    what.c_str());
        }
    }
    save_svx::SetReadsForTest(true);
    // A made file, every sum right, whose parent city says it unpacks to 2 GB: refused before the memory for it is asked
    // for (the process would end). And every table of the larger counts, whole, is far below the most that is unpacked.
    {
        svx::File f;
        svx::Parse(good.data(), good.size(), kMark, &f, &why);
        const std::vector<unsigned char> even(3000, 0);
        svx::Header head = f.header;
        head.flags |= svx::kHasParent;
        svx::Section huge = svx::Pack(svx::Kind::Parent, 0, 0, 0, even.data(), even.size(), &svx::Implode);
        ok = huge.packing == svx::Packing::Implode;
        huge.unpacked = 2147483520u;
        Put(larger, svx::Build("PERICLES", head,
                               {svx::Pack(svx::Kind::Blocks, 0, 0, 0, f.sections[0].data, f.sections[0].size, nullptr), huge}));
        Fresh();
        Building(3999)[0] = 0x77;
        g_loaded.clear();
        Told();
        r = load(larger.c_str(), 0);
        g_check(ok && r == 1 && g_loaded.empty() && Building(3999)[0] == 0x77 && Told() == core::ui::notice::kSaveDamaged.english,
                "svx: a parent city that says it unpacks to 2 GB: damaged, the city stays as it was");
        ok = true;
        for (const core::site::LimitTable *t :
             {&kBuildingTable, &kBuildingListTable, &kFigureTable, &kRouteTable, &kRouteOwnerTable}) {
            ok = ok && static_cast<uint64_t>(t->Count()) * t->size * 4 < svx::kMostUnpacked;
        }
        g_check(ok, "svx: the larger tables are each less than a quarter of the most a section may unpack to");
    }
    DeleteFileA(larger.c_str());
    Fresh();
    g_loaded.clear();
    Told();
    r = load(larger.c_str(), 0);
    g_check(r == 1 && g_loaded == larger && Told().empty(), "svx: one that is not there: the game's to say, not damaged");
    Put(larger, good);

    GameOwnDamaged(load);
    Put(larger, good);

    // Failing writes: the old file stays.
    for (rp::Step step : {rp::Step::Part, rp::Step::Create, rp::Step::ReadBack, rp::Step::Replace}) {
        MakeLarger();
        rp::SetFailForTest(step);
        r = save(sav.c_str(), 1);
        rp::SetFailForTest(rp::Step::None);
        const std::string what = std::string("svx: the write fails at ") + rp::StepName(step) +
                                 ": not saved, the old .svx as it was, nothing left over";
        g_check(r == 1 && Get(larger) == good && NoLeftovers("c") && Told() == core::ui::notice::kGameNotSaved.english,
                what.c_str());
    }
    MakeLarger();
    g_cut = true;
    r = save(sav.c_str(), 1);
    g_cut = false;
    g_check(r == 1 && Get(larger) == good && NoLeftovers("c"),
            "svx: the game's blocks cut short: not saved, the old .svx as it was");
    MakeLarger();
    g_saveResult = 1;
    g_warnings = g_savesAsked = 0;
    {
        const char was = std::exchange(*kWarnings.ptr(), char{1});
        r = save(sav.c_str(), 1);
        g_check(r == 1 && Get(larger) == good && g_warnings == 0,
                "svx: the game cannot write its blocks: not saved (its own message), the old .svx as it was");
        g_check(g_savesAsked == 2 && g_saved == "NUL" && g_savedParent == 0 && g_warningsWhileSaving == 0 &&
                    *kWarnings == 1,
                "svx: ... and its writer runs once more, into no file, for the routes it freed");
        *kWarnings = was;
    }
    g_saveResult = 0;

    // Both there: the newer is read; the same second: the .svx.
    MakeLarger();
    save(sav.c_str(), 1);
    Put(sav, GameCity(3));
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

    // A small city saved under the name: a .svx too, not marked; the .sav stays, no copy of it is anywhere.
    Fresh();
    Put(sav, {1, 2, 3});
    r = save(sav.c_str(), 1);
    file = Get(larger);
    ok = r == 0 && g_saved == larger + ".part" && g_savedParent == 0 && Get(sav).size() == 3 &&
         svx::Parse(file.data(), file.size(), kMark, &f, &why) == svx::Check::Ok && f.header.flags == 0 &&
         f.header.highest[0] == 0 && f.header.highest[1] == 0 && f.header.highest[2] == 0;
    g_check(ok, "svx: a city of the game's size is saved as .svx too, not marked as larger; the .sav stays");
    // Reading it: the city is not larger after it.
    MakeLarger(); // the city in memory had extra records: the load clears them
    r = load(sav.c_str(), 0);
    g_check(r == 0 && g_loaded == larger + ".part" && larger_tables::Ever() == larger_tables::Fit::Fits &&
                Building(4000)[0] == 0,
            "svx: a .svx not marked as larger reads back as a city of the game's size, the older .sav beside it");
    DeleteFileA(sav.c_str());

    // Our writer off after a fault: the save that faults is not written; after it, a city of the game's size is the
    // game's own .sav (the .svx of the name stays), a larger one is not saved.
    {
        const std::vector<unsigned char> before = Get(larger);
        Fresh();
        rp::SetFailForTest(rp::Step::Fault);
        g_saved.clear();
        r = save(sav.c_str(), 1);
        rp::SetFailForTest(rp::Step::None);
        ok = r == 1 && Get(larger) == before && !rp::Exists(sav) && NoLeftovers("c") && g_saved.empty();
        g_check(ok, "svx: a fault in our writer: that save is not written, the old file as it was");
        // The game's own save from now on; its file cannot be opened.
        for (const char *name : {sav.c_str(), kGameHome}) {
            g_saveResult = 1;
            g_savesAsked = 0;
            r = save(name, 0);
            g_saveResult = 0;
            g_check(r == 1 && g_savesAsked == 2 && g_saved == "NUL",
                    "svx: after it, the game cannot open the file: its writer runs once more, into no file");
        }
        save_svx::SetOnForTest();
        rp::SetFailForTest(rp::Step::Fault);
        save(sav.c_str(), 1); // off again, the parent city's file not taken for another one's
        rp::SetFailForTest(rp::Step::None);
        Told();
        const std::string asked = SaveInWindow(larger, "c");
        g_check(asked == "c", "svx: after it, the Save window still saves under the name of a .svx");
        r = save((dir + asked + ".sav").c_str(), 1);
        ok = r == 0 && g_saved == sav && g_savedParent == 1 && rp::Exists(sav) && Get(larger) == before;
        g_check(ok, "svx: after it, a city of the game's size is saved by the game as .sav; the .svx stays");
        DeleteFileA(sav.c_str());
        MakeLarger();
        g_saved.clear();
        r = save(sav.c_str(), 1);
        g_check(r == 1 && g_saved.empty() && !rp::Exists(sav) && Get(larger) == before,
                "svx: after it, a larger city is not saved at all (the game's own save would cut it short)");
        Told();
        g_loaded.clear();
        r = load(larger.c_str(), 0);
        g_check(r == 1 && g_loaded.empty() && Told() == core::ui::notice::kSaveRestart.english,
                "svx: after it, a .svx is not read: told to restart the game");
        save_svx::SetOnForTest();
    }
    // Without our reader the file that counts is still the one it would have read: ours is refused, and the other one of
    // the name, another city, is not read in its place.
    enum class Off { Fault, Hook, Now };
    for (const Off off : {Off::Fault, Off::Hook, Off::Now}) {
        const std::string when = off == Off::Fault  ? "svx: our reader off after a fault: "
                                 : off == Off::Hook ? "svx: a hook our reader needs is missing: "
                                                    : "svx: a fault while it looks at the file: ";
        const std::vector<unsigned char> games = GameCity(7);
        if (off == Off::Now) {
            save_svx::SetPrepareFaultForTest(true); // each load below is the first after a start
        }
        else if (off == Off::Fault) {
            Fresh();
            rp::SetFailForTest(rp::Step::Fault);
            save((dir + "x.sav").c_str(), 1);
            rp::SetFailForTest(rp::Step::None);
        }
        else {
            save_svx::SetReadsForTest(false);
        }
        auto refused = [&] {
            if (off == Off::Now) {
                save_svx::SetOnForTest();
            }
            Told();
            g_loaded.clear();
            const int got = load(sav.c_str(), 0);
            return got == 1 && g_loaded.empty() && Told() == core::ui::notice::kSaveRestart.english;
        };
        auto read = [&] {
            if (off == Off::Now) {
                save_svx::SetOnForTest();
            }
            Told();
            g_loaded.clear();
            const int got = load(sav.c_str(), 0);
            return got == 0 && g_loaded == sav && Told().empty();
        };
        DeleteFileA(sav.c_str());
        g_check(refused(), (when + "only the .svx there: refused, the game not sent to a file that is not there").c_str());
        Put(sav, games);
        SetTime(larger, -30);
        SetTime(sav, -60);
        g_check(refused(), (when + "the .svx the newer one: refused, not the .sav in its place").c_str());
        SetTime(sav, 0);
        save_svx::ChooseFile(larger);
        g_check(refused(), (when + "the player's choice of the .svx: refused, not the newer .sav").c_str());
        g_check(read(), (when + "... a choice is for one load: the newer .sav is read next").c_str());
        SetTime(sav, -60);
        save_svx::ChooseFile(sav);
        g_check(read(), (when + "the player's choice of the older .sav: read by the game").c_str());
        DeleteFileA(sav.c_str());
        save_svx::SetPrepareFaultForTest(false);
        save_svx::SetReadsForTest(true);
        save_svx::SetOnForTest();
    }
    // A load of ours that ends in an error halfway: the next city read does not get its extra records.
    {
        static Game2_fn s_load;
        static std::string s_path;
        static core::diag::Feature outer{"test: a load inside another guarded call"};
        s_load = load;
        s_path = larger;
        MakeLarger();
        save(sav.c_str(), 1);
        g_faultWhileLoading = true;
        const bool whole = core::diag::Guarded(outer, [](void *) { s_load(s_path.c_str(), 0); }, nullptr);
        g_faultWhileLoading = false;
        Fresh();
        Put(dir + "g.sav", GameCity(8));
        r = load((dir + "g.sav").c_str(), 0);
        g_check(!whole && r == 0 && Building(kCityByte)[0] == 8 && Building(4000)[0] == 0 && Figure(2000)[7] == 0,
                "svx: a load that ended in an error: its extra records do not go into the next city read");
        DeleteFileA((dir + "g.sav").c_str());
        DeleteFileA((larger + ".part").c_str());
        save_svx::SetOnForTest();
        Told();
    }
    // A fault while the extra records are put in: the city still counts as one the game's own save would cut short.
    {
        MakeLarger();
        save(sav.c_str(), 1);
        g_faultInRecords = true;
        r = load(sav.c_str(), 0);
        g_faultInRecords = false;
        g_check(Building(4000)[0] == 0 && Figure(2000)[7] == 0 && larger_tables::Ever() == larger_tables::Fit::Larger,
                "svx: a fault while the extra records are put in: the city stays one past the game's counts");
        save_svx::SetOnForTest();
        Fresh();
        Told();
    }
    // A fault in the game's own writing, which runs with its Warnings switch off: the switch is as the player has it.
    for (const char warnings : {1, 0}) {
        const char was = *kWarnings;
        *kWarnings = warnings;
        Fresh();
        g_faultOnce = true;
        g_warningsWhileSaving = -1;
        g_warnings = g_savesAsked = 0;
        r = save((dir + "x.sav").c_str(), 1);
        g_check(g_savesAsked == 2 && g_saved == "NUL" && g_warnings == 0,
                "svx: a fault in the game's own writing: it runs once more, into no file, for what it frees meanwhile");
        ok = r == 1 && g_warningsWhileSaving == 0 && *kWarnings == warnings && !rp::Exists(dir + "x.svx") && NoLeftovers("x");
        g_check(ok, warnings ? "svx: a fault in the game's own writing: not saved, the game's messages shown as before"
                             : "svx: ... and still not shown when the player has them off");
        g_faultAfterWrite = true; // the second time too
        save_svx::SetOnForTest();
        r = save((dir + "x.sav").c_str(), 1);
        g_faultAfterWrite = false;
        g_check(r == 1 && *kWarnings == warnings, "svx: ... and a fault that time too: the same");
        g_warnings = 0;
        save_svx::SetOnForTest();
        r = save((dir + "x.sav").c_str(), 1);
        g_check(r == 0 && g_warnings == warnings && *kWarnings == warnings,
                warnings ? "svx: a save says \"Game saved\"" : "svx: ... not when the player has the messages off");
        *kWarnings = was;
        DeleteFileA((dir + "x.svx").c_str());
        Told();
    }
    // A fault after our file has its name: it was read back before, so the city is saved.
    {
        const char was = std::exchange(*kWarnings.ptr(), char{1});
        g_faultInWarning = true;
        Fresh();
        r = save((dir + "x.sav").c_str(), 1);
        ok = r == 0 && Told().empty() && rp::Exists(dir + "x.svx") && NoLeftovers("x");
        save_svx::SetOnForTest();
        const int mission = std::exchange(*kMission.ptr(), 1);
        ClearHomes();
        Put(kGameHome, GameCity(20));
        SetTime(kGameHome, -60);
        Fresh();
        Building(kCityByte)[0] = 21;
        r = save_svx::SaveForTest(kGameHome, 0, kAfterMission);
        g_faultInWarning = false;
        g_check(ok && r == 0 && HomeRead(load) == 0 && Told() == core::ui::notice::kSaveRestart.english,
                "svx: a fault after the file is in place: saved, no word of a save that failed");
        // The game started again.
        g_check(rp::Exists(kOurHome), "svx: ... the parent city too");
        *kMission = mission;
        *kWarnings = was;
        save_svx::SetOnForTest();
        g_check(HomeRead(load) == 21, "svx: ... which is the one read");
        ClearHomes();
        DeleteFileA((dir + "x.svx").c_str());
        Told();
    }

    ParentCityFiles(save, load);
    StartFile();

    // A colony carries its parent city whole; reading it writes it back, as parent.svc.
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
    g_check(ok && r == 0 && Get("parent.svc") == parent && IsLargerCity(),
            "svx: a colony's .svx holds its parent city whole (700,000 bytes) and reading it writes parent.svc");
    DeleteFileA("parent.svc");
    // parent.dat in this format: a colony of the game's size is saved as .svx too, and the next write of the parent
    // city goes to parent.svc.
    Fresh();
    Put("parent.dat", file);
    r = save(sav.c_str(), 1);
    g_check(r == 0 && g_saved == larger + ".part" && rp::Exists(larger) && !rp::Exists(sav),
            "svx: a colony whose parent city is in this format is saved as .svx");
    MakeLarger();
    r = save("parent.dat", 0);
    g_check(r == 0 && Get("parent.dat.bak") == file && !rp::Exists("parent.dat") &&
                svx::IsOurs(Get("parent.svc").data(), 12, kMark),
            "svx: parent.dat in this format becomes parent.dat.bak when parent.svc is written");
    // Our writer off after a fault, a colony whose parent city is ours: not saved (the game's own save would carry a
    // parent city it cannot read).
    {
        Fresh();
        const std::vector<unsigned char> before = Get(larger), parentBefore = Get("parent.svc");
        rp::SetFailForTest(rp::Step::Fault);
        r = save(sav.c_str(), 1);
        rp::SetFailForTest(rp::Step::None);
        g_saved.clear();
        const int again = save(sav.c_str(), 1);
        ok = r == 1 && again == 1 && g_saved.empty() && !rp::Exists(sav) && Get(larger) == before &&
             Get("parent.svc") == parentBefore;
        g_check(ok, "svx: after a fault, a colony whose parent city is in this format is not saved");
        save_svx::SetOnForTest();
    }
    // A hook the larger tables need is missing: no save at all, the game's writer not called.
    {
        MakeLarger();
        const std::vector<unsigned char> before = Get(larger);
        save_svx::SetWritableForTest(false);
        g_saved.clear();
        r = save(sav.c_str(), 1);
        Fresh();
        const int small = save(sav.c_str(), 1);
        save_svx::SetWritableForTest(true);
        g_check(r == 1 && small == 1 && g_saved.empty() && Get(larger) == before && !rp::Exists(sav),
                "svx: a hook the larger tables need is missing: nothing is saved and the game's writer is not called");
    }
    ClearHomes();
    *kMission = mission;

    // Without the larger tables: a .svx of a city that was larger never reaches the game; one of a city of the game's
    // size is read; saves are .svx too.
    MakeLarger();
    save(sav.c_str(), 1);
    save_svx::SetLargerForTest(false);
    Fresh();
    Building(3999)[0] = 0x66;
    g_loaded.clear();
    r = load(larger.c_str(), 0);
    ok = r == 1 && g_loaded.empty() && Building(3999)[0] == 0x66 && rp::Exists(larger) && !rp::Exists(sav);
    e.openable = true;
    e.size = Get(larger).size();
    save_svx::Classify(larger, &e);
    g_check(ok && !e.openable && e.note == core::ui::notice::kSaveNeedsLargerLimits.english,
            "svx: without the larger tables a .svx marked as larger is not read, and listed as needing them");
    Fresh();
    Building(3999)[0] = 0x22;
    r = save(sav.c_str(), 1);
    file = Get(larger);
    ok = r == 0 && svx::Parse(file.data(), file.size(), kMark, &f, &why) == svx::Check::Ok && f.header.flags == 0;
    Building(3999)[0] = 0x66;
    g_loaded.clear();
    r = load(sav.c_str(), 0);
    ok = ok && r == 0 && g_loaded == larger + ".part" && Building(3999)[0] == 0x22;
    e.openable = true;
    e.note.clear();
    e.size = file.size();
    save_svx::Classify(larger, &e);
    g_check(ok && e.openable && e.note.empty(),
            "svx: without the larger tables a city of the game's size is saved as .svx and read back");
    save_svx::SetLargerForTest(true);

    // Back at the adventure's screen: the game found no "*.sav"; the player's .svx counts as a save.
    {
        kPlayer.ptr()[0] = 't';
        kPlayer.ptr()[1] = 0;
        const std::string folder = "save\\t\\";
        CreateDirectoryA("save", nullptr);
        CreateDirectoryA(folder.c_str(), nullptr);
        Place(0x4fdef0, reinterpret_cast<void *>(&AdventureFinal));
        adventureFinal();
        ok = *kAnySaves == 0;
        Put(folder + "x.svx.tmp", {1});
        adventureFinal();
        ok = ok && *kAnySaves == 0;
        Put(folder + "x.svx", {1});
        adventureFinal();
        g_check(ok && *kAnySaves == 1, "svx: the adventure's screen counts a player's .svx (not a .svx.tmp) as a save");
        rp::SetFailForTest(rp::Step::Fault);
        save((dir + "x.sav").c_str(), 1);
        rp::SetFailForTest(rp::Step::None);
        Told();
        adventureFinal();
        g_check(*kAnySaves == 1, "svx: ... also while our reader is off: the load window says why it is not read");
        save_svx::SetOnForTest();
        // Deleting the player: our files go with the game's, then the folder.
        Put(folder + "y-old1.svx", {1});
        Put(folder + "z.svx.part", {1});
        Put(folder + "keep.txt", {1});
        const BOOL removed = save_svx::RemoveFolderForTest(folder.substr(0, folder.size() - 1).c_str());
        ok = !removed && !rp::Exists(folder + "x.svx") && !rp::Exists(folder + "x.svx.tmp") &&
             !rp::Exists(folder + "y-old1.svx") && !rp::Exists(folder + "z.svx.part") && rp::Exists(folder + "keep.txt");
        DeleteFileA((folder + "keep.txt").c_str());
        g_check(ok && save_svx::RemoveFolderForTest(folder.substr(0, folder.size() - 1).c_str()) &&
                    !rp::Exists(folder + "keep.txt"),
                "svx: deleting a player deletes our files in the folder (not others), then the folder");
        RemoveDirectoryA(folder.c_str());
        RemoveDirectoryA("save");
        kPlayer.ptr()[0] = 0;
    }

    // The export: the bytes the game itself writes for the city, by the fallback's path (the game's own writer).
    {
        using X = core::options::save_host::Exportable;
        std::vector<unsigned char> out;
        // The game's own save of the same city: our writer off after a fault (that save not written, the next one the
        // game's own).
        auto gameSave = [&](std::vector<unsigned char> *bytes) {
            DeleteFileA(sav.c_str());
            rp::SetFailForTest(rp::Step::Fault);
            save(sav.c_str(), 1);
            rp::SetFailForTest(rp::Step::None);
            const int r = save(sav.c_str(), 1);
            save_svx::SetOnForTest();
            *bytes = Get(sav);
            DeleteFileA(sav.c_str());
            return r == 0 && !bytes->empty();
        };
        *kMission = 1;
        Fresh();
        Building(3999)[0] = 0x31;
        save(sav.c_str(), 1);
        const std::vector<unsigned char> small = Get(larger);
        std::vector<unsigned char> game;
        ok = gameSave(&game);
        g_check(ok && save_svx::ExportFromForTest(small, &out, &why) == X::Yes && out == game &&
                    save_svx::ExportCheck(larger) == X::Yes,
                "svx export: a city of the game's size: the game's own save of it, byte by byte");
        std::vector<unsigned char> fromDisk;
        g_check(save_svx::ExportBytes(larger, &fromDisk, &why) && fromDisk == game, "svx export: ... read from the file");
        MakeLarger();
        save(sav.c_str(), 1);
        g_check(save_svx::ExportFromForTest(Get(larger), &out, &why) == X::WentPast &&
                    save_svx::ExportCheck(larger) == X::WentPast,
                "svx export: a city marked as past the game's counts: not exported");
        // Not marked, but with records past the counts or a highest number past them (another writer): not exported.
        {
            svx::File pf;
            svx::Parse(small.data(), small.size(), kMark, &pf, &why);
            std::vector<unsigned char> blocks(pf.sections[0].data, pf.sections[0].data + pf.sections[0].size);
            std::vector<unsigned char> rec(kBuildingTable.size, 1);
            svx::Header h;
            const std::vector<svx::Section> secs = {
                svx::Pack(svx::Kind::Blocks, 0, 0, 0, blocks.data(), blocks.size(), nullptr),
                svx::Pack(svx::Kind::Records, 35, kBuildingTable.size, kBuildingTable.count, rec.data(), rec.size(),
                          nullptr)};
            const X withRecords = save_svx::ExportFromForTest(svx::Build("PERICLES", h, secs), &out, &why);
            h.highest[1] = kFigureTable.count;
            const X highest = save_svx::ExportFromForTest(svx::Build("PERICLES", h, {secs[0]}), &out, &why);
            std::vector<unsigned char> bad = small;
            bad[bad.size() - 5] ^= 1;
            g_check(withRecords == X::WentPast && highest == X::WentPast &&
                        save_svx::ExportFromForTest(bad, &out, &why) == X::Damaged &&
                        save_svx::ExportFromForTest(game, &out, &why) == X::Damaged,
                    "svx export: records or a number past the counts: not; damaged, or not ours: not");
        }

        // A colony: its parent city after its blocks, as the game's own save of it.
        *kMission = 12;
        struct Case {
            const char *what;
            std::vector<unsigned char> parentFile; // parent.dat when the colony is saved as .svx
            std::vector<unsigned char> gameParent; // ... when the game's own save is made (its blocks)
            X expect;
        };
        const std::vector<unsigned char> home = SmallSave(300000, 0x21), edge = SmallSave(500000, 0x22),
                                         over = SmallSave(500001, 0x23);
        const Case cases[] = {
            {"svx export: a colony, parent.dat the game's own: the game's own save of it", home, home, X::Yes},
            {"svx export: a colony, parent.dat ours: its blocks after the colony's, as the game's own save", Ours(home, 0),
             home, X::Yes},
            {"svx export: a colony whose parent city's blocks are 500,000 bytes: exported", Ours(edge, 0), edge, X::Yes},
            {"svx export: ... 500,001 bytes: not (the game's own save carries 500,000)", Ours(over, 0), over,
             X::HomeTooLarge},
            {"svx export: ... the game's own parent.dat of 500,001 bytes: not", over, over, X::HomeTooLarge},
            {"svx export: a colony whose parent city went past the counts: not", Ours(home, svx::kStaysLarge), home,
             X::HomeWentPast},
            {"svx export: a colony whose parent city is damaged: not", std::vector<unsigned char>(1000, 0x5a), home,
             X::Damaged},
        };
        for (const Case &c : cases) {
            Fresh();
            Building(3999)[0] = 0x32;
            Put("parent.dat", c.parentFile);
            save(sav.c_str(), 1);
            const std::vector<unsigned char> colony = Get(larger);
            Put("parent.dat", c.gameParent);
            // The game's own save of a colony whose parent city it would cut short is not made.
            const bool made = gameSave(&game) == (c.gameParent.size() <= 500000);
            const X got = save_svx::ExportFromForTest(colony, &out, &why);
            g_check(made && got == c.expect && (got != X::Yes || out == game), c.what);
        }
        ClearHomes();
        // Without its parent city: the scenario's block says that it is a colony, stored as it is or packed.
        save(sav.c_str(), 1);
        const std::vector<unsigned char> alone = Get(larger);
        out = {1};
        g_check(save_svx::ExportFromForTest(alone, &out, &why) == X::HomeMissing && out == std::vector<unsigned char>{1} &&
                    save_svx::ExportCheck(larger) == X::HomeMissing && !save_svx::ExportBytes(larger, &out, &why),
                "svx export: a colony without its parent city: not (the original game would have none to go back to)");
        auto packed = [&](int number) {
            std::vector<unsigned char> scenario(kScenarioSize, 0);
            Put32(scenario, 0x650, static_cast<uint32_t>(number));
            const svx::Section s = svx::Pack(svx::Kind::Blocks, 0, 0, 0, scenario.data(), scenario.size(), &svx::Implode);
            std::vector<unsigned char> b(8 + 300 * 20, 0);
            Put32(b, 0, 321);
            Put32(b, 4, 139);
            Put32(b, 8 + 20 * 9, 1);
            Put32(b, 8 + 20 * 9 + 8, kScenarioSize);
            Put32(b, 8 + 20 * 9 + 12, 1);
            b.resize(b.size() + 4);
            Put32(b, b.size() - 4, static_cast<uint32_t>(s.stored.size()));
            b.insert(b.end(), s.stored.begin(), s.stored.end());
            return s.packing == svx::Packing::Implode ? save_svx::ExportFromForTest(Ours(b, 0), &out, &why) : X::Damaged;
        };
        g_check(packed(11) == X::HomeMissing && packed(10) == X::Yes && packed(0) == X::Yes,
                "svx export: ... its mission's number read from the packed block: 11 a colony, 10 and 0 not");
        *kMission = mission;
    }

    // A route past the game's numbers makes the city larger.
    Fresh();
    g_routeGiven = 999;
    int route = 0;
    ok = routeSlot(5, &route) == 1 && route == 999 && larger_tables::Ever() == larger_tables::Fit::Fits;
    g_routeGiven = 1000;
    g_check(ok && routeSlot(5, &route) == 1 && larger_tables::Ever() == larger_tables::Fit::Larger,
            "svx: a route number past the game's makes the city larger, even when it is given back at once");

    OtherNames(save, load);
    for (const char *name : {"c.sav", "c.svx"}) {
        DeleteFileA((dir + name).c_str());
    }
    RemoveDirectoryA(kDir);
    Fresh();
}
