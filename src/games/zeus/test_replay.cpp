// Offline test of games/zeus/replay, mission_start and adventure_files' missions (not the game): real saves in both
// formats and real adventure files below the test's own folder, and the real detours on a copy of the game's address
// range. The game's functions are fakes with the original's calling conventions that read and write as it does: its
// replay reads "autosave_replay.sav" through the real hook of save_game_load.
#include "games/zeus/adventure_files.h"
#include "games/zeus/autosave.h"
#include "games/zeus/game_menu.h"
#include "games/zeus/larger_tables.h"
#include "games/zeus/mission_start.h"
#include "games/zeus/options_text.h"
#include "games/zeus/replay.h"
#include "games/zeus/save_svx.h"

#include "core/diag/autorun.h"
#include "core/diag/guard.h"
#include "core/log.h"
#include "core/options/menu_text.h"
#include "core/options/replay.h"
#include "core/save/autosave.h"
#include "core/save/replace.h"
#include "core/save/svx.h"
#include "core/ui/notice.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <string>
#include <vector>

namespace af = zeus::adventure_files;
namespace ms = zeus::mission_start;
namespace mt = core::options::menu_text;
namespace nt = core::ui::notice;
namespace rp = core::save::replace;
namespace svx = core::save::svx;
using zeus::At;
using Bytes = std::vector<unsigned char>;

extern "C" void zeus_svx_after_blocks(void);

// What the modules call elsewhere in the DLL.
namespace {
std::vector<std::string> g_messages;
bool g_menuAvailable = true, g_automatic = false, g_messageFaults = false;
core::options::replay::ReplayGame::Check_fn g_check = nullptr;
} // namespace

namespace zeus::game_menu {
bool Available()
{
    return g_menuAvailable;
}
bool ShowMessage(const char *title, const core::options::NamedText &text)
{
    if (g_messageFaults) {
        *static_cast<volatile int *>(nullptr) = 1;
    }
    g_messages.push_back(std::string(title) + "|" + text.Whole());
    return true;
}
void SetReplayCheck(core::options::replay::ReplayGame::Check_fn check)
{
    g_check = check;
}
} // namespace zeus::game_menu

namespace zeus::larger_tables {
Fit Ever()
{
    return Fit::Fits;
}
void MarkLarger() {}
} // namespace zeus::larger_tables

namespace core::diag::autorun {
bool Requested()
{
    return g_automatic;
}
} // namespace core::diag::autorun

namespace core::ui::notice {
void Post(const char *, bool) {}
void Post(const core::lang::Str &, bool) {}
} // namespace core::ui::notice

namespace core::options::pause_menu {
bool Reopen()
{
    return true;
}
void AfterConfirm(bool, bool, void (*)(), const char *, const char *) {}
} // namespace core::options::pause_menu

namespace {

int g_failures = 0;

void Check(bool ok, const char *what)
{
    std::printf("  %-100s %s\n", what, ok ? "ok" : "FAILED");
    if (!ok) {
        ++g_failures;
    }
}

// ---------------------------------------------------------------------------------------------------------------
// The game's memory and functions

constexpr DWORD kImageBase = 0x400000, kImageSize = 0x1300000;
constexpr DWORD aScenario = 0x902928, aName = 0xf2a992, aMapName = 0xf2a258, aLastName = 0xf2a324;
constexpr DWORD aFromMap = 0xf2a7c4, aKind = 0x6a9c9c, aEpisode = 0xf2a7b0, aHomeEpisode = 0xf2a7b2, aLastKind = 0x6f3c80;
constexpr DWORD aScreen = 0xf2a6dd, aSidebar = 0xfa0428, aYear = 0x91ec04, aMoney = 0xfe6a64, aRequest = 0xfeb16c;
constexpr DWORD aEditor = 0x665e2c, aGoverned = 0xfeaf28, aGoverned2 = 0xfeaf2c, aBuildTool = 0x665dcc;
constexpr DWORD aPlacing = 0xda2374, aOverlay = 0xfa05f0, aOverlayBefore = 0xfa05f4;
const char kFolder[] = "save\\Someone\\";
const char kReplay[] = "save\\Someone\\autosave_replay";

struct City {
    std::string adventure = "&Perseus and Medusa";
    int number = 1, opening = 0, year = -3000, funds = 10000;
    int money = 10000, yearNow = -3000, home = 0; // home: the mission before it, from 0
};

Bytes Scenario(const City &c)
{
    Bytes b(ms::kScenarioSize, 0);
    const short year = static_cast<short>(c.year);
    const int record = 1;
    std::memcpy(&b[0], &year, 2);
    std::memcpy(&b[0x20], &c.funds, 4);
    std::memcpy(&b[0x644], &record, 4);
    std::memcpy(&b[0x650], &c.number, 4);
    std::memcpy(&b[0x69c], &c.opening, 4);
    std::memcpy(&b[0x6a1], c.adventure.c_str(), c.adventure.size() + 1);
    return b;
}

void InMemory(const City &c)
{
    const Bytes b = Scenario(c);
    std::memcpy(At<unsigned char>(aScenario), b.data(), b.size());
    std::strcpy(At<char>(aName), c.adventure.c_str());
    *At<signed char>(aEpisode) = static_cast<signed char>(c.number - 1);
    *At<signed char>(aHomeEpisode) = static_cast<signed char>(c.home);
    *At<int>(aYear) = c.yearNow;
    *At<int>(aMoney) = c.money;
}

City Now()
{
    const ms::Mission m = ms::Read(At<unsigned char>(aScenario));
    City c;
    c.adventure = m.adventure;
    c.number = m.number;
    c.opening = m.opening;
    c.year = m.year;
    c.funds = m.funds;
    c.money = *At<int>(aMoney);
    return c;
}

void Put32(Bytes &v, std::size_t at, unsigned x)
{
    std::memcpy(v.data() + at, &x, 4);
}

// A save of the game's own (version 321, 139 blocks) with the blocks that say whose it is.
Bytes GameSave(const City &c)
{
    Bytes f(8 + 300 * 20, 0);
    Put32(f, 0, 321);
    Put32(f, 4, 139);
    const auto block = [&f](int n, const Bytes &data) {
        Put32(f, 8 + 20 * static_cast<std::size_t>(n) + 8, static_cast<unsigned>(data.size()));
        Put32(f, 8 + 20 * static_cast<std::size_t>(n) + 12, 1);
        f.insert(f.end(), data.begin(), data.end());
    };
    block(3, Bytes{static_cast<unsigned char>(c.home)});
    Bytes finance(19184, 0);
    std::memcpy(&finance[0xc], &c.money, 4);
    block(4, finance);
    Bytes year(4, 0);
    std::memcpy(&year[0], &c.yearNow, 4);
    block(5, year);
    block(9, Scenario(c));
    block(20, Bytes(100, 7)); // as in the game's, more follows
    return f;
}

Bytes Ours(const Bytes &save, unsigned flags = 0, const Bytes *home = nullptr)
{
    svx::Header h;
    h.flags = flags | (home ? svx::kHasParent : 0);
    std::vector<svx::Section> s;
    s.push_back(svx::Pack(svx::Kind::Blocks, 0, 0, 0, save.data(), save.size(), nullptr));
    if (home) {
        s.push_back(svx::Pack(svx::Kind::Parent, 0, 0, 0, home->data(), home->size(), nullptr));
    }
    return svx::Build("PERICLES", h, s);
}

Bytes Get(const std::string &path)
{
    Bytes v;
    std::string why;
    rp::ReadAll(path, 1 << 28, &v, &why);
    return v;
}

void Put(const std::string &path, const Bytes &bytes)
{
    std::string why;
    if (!rp::Write(path, bytes, false, &why)) {
        std::printf("cannot write %s: %s\n", path.c_str(), why.c_str());
        std::exit(3);
    }
}

bool Exists(const std::string &path)
{
    return rp::Exists(path);
}

// The files of a folder of the test's go before the next case.
void Empty(const std::string &folder)
{
    WIN32_FIND_DATAA d;
    const HANDLE h = FindFirstFileA((folder + "*").c_str(), &d);
    if (h == INVALID_HANDLE_VALUE) {
        return;
    }
    do {
        if ((d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0) {
            DeleteFileA((folder + d.cFileName).c_str());
        }
    } while (FindNextFileA(h, &d));
    FindClose(h);
}

// The file's time, seconds from now.
void SetTime(const std::string &path, int seconds)
{
    FILETIME now{};
    GetSystemTimeAsFileTime(&now);
    ULARGE_INTEGER t{};
    t.LowPart = now.dwLowDateTime;
    t.HighPart = now.dwHighDateTime;
    t.QuadPart += static_cast<LONGLONG>(seconds) * 10000000;
    const FILETIME ft{t.LowPart, t.HighPart};
    const HANDLE h = CreateFileA(path.c_str(), FILE_WRITE_ATTRIBUTES, 7, nullptr, OPEN_EXISTING, 0, nullptr);
    SetFileTime(h, nullptr, nullptr, &ft);
    CloseHandle(h);
}

void Thunk(DWORD address, const void *target)
{
    BYTE *p = At<BYTE>(address);
    p[0] = 0xe9;
    *reinterpret_cast<DWORD *>(p + 1) = reinterpret_cast<DWORD>(target) - reinterpret_cast<DWORD>(p + 5);
}

template <typename F> F DetourIn(const zeus::Detour *(*list)(int *), DWORD address)
{
    int n = 0;
    const zeus::Detour *d = list(&n);
    for (int i = 0; i < n; ++i) {
        if (d[i].site->address == address) {
            return reinterpret_cast<F>(d[i].detour);
        }
    }
    std::printf("no detour at 0x%lx\n", static_cast<unsigned long>(address));
    std::exit(3);
}

using Void_fn = void(__cdecl *)();
using Bool_fn = bool(__cdecl *)();
using Load_fn = int(__cdecl *)(const char *, int);

int g_loads = 0, g_replays = 0, g_availables = 0, g_fades = 0, g_records = 0, g_briefings = 0, g_music = 0, g_clears = 0;
int g_recordIndex = -1, g_recordRead = -1, g_recordAtlantis = -1;
void *g_briefingRecord = nullptr, *g_musicThis = nullptr;
bool g_mapThere = true, g_recordFaults = false, g_noRecord = false, g_folderFaults = false, g_loadPartFails = false;
bool g_briefingFaults = false;
std::string g_loaded;
char g_record[0x164];

// save_game_load, past our hook: the blocks into memory, then where our reader puts its records in.
int __cdecl FakeLoad(const char *path, int)
{
    ++g_loads;
    g_loaded = path;
    const Bytes f = Get(path);
    std::size_t at = 8 + 300 * 20;
    if (f.size() < at) {
        return 1;
    }
    City c;
    for (int b = 3; b < 139; ++b) {
        int size = 0, count = 0;
        std::memcpy(&size, &f[8 + 20 * static_cast<std::size_t>(b) + 8], 4);
        std::memcpy(&count, &f[8 + 20 * static_cast<std::size_t>(b) + 12], 4);
        const unsigned char *d = f.data() + at;
        if (b == 3) {
            c.home = d[0];
        }
        else if (b == 4) {
            std::memcpy(&c.money, d + 0xc, 4);
        }
        else if (b == 5) {
            std::memcpy(&c.yearNow, d, 4);
        }
        else if (b == 9) {
            const ms::Mission m = ms::Read(d);
            c.adventure = m.adventure;
            c.number = m.number;
            c.opening = m.opening;
            c.year = m.year;
            c.funds = m.funds;
        }
        at += static_cast<std::size_t>(size) * static_cast<std::size_t>(count);
    }
    InMemory(c);
    zeus_svx_after_blocks();
    return 0;
}

int Load(const std::string &path)
{
    return DetourIn<Load_fn>(&zeus::save_svx::Detours, 0x50e610)(path.c_str(), 1);
}

const char *__cdecl FakeSaveDir()
{
    if (g_folderFaults) {
        *static_cast<volatile int *>(nullptr) = 1;
    }
    return "save\\Someone";
}

// Replay episode 0x421730, by the kind of game; a load's end goes on to the city whatever it returned.
void __cdecl FakeReplay()
{
    ++g_replays;
    if (*At<int>(aFromMap) == 0 && *At<unsigned char>(aKind) == 1 && *At<unsigned char>(aLastKind) != 2) {
        if (g_loadPartFails) {
            rp::SetFailForTest(rp::Step::Create);
        }
        std::strcpy(At<char>(aLastName), "autosave_replay");
        Load("save\\Someone\\autosave_replay.sav");
        rp::SetFailForTest(rp::Step::None);
        *At<int>(0x65e68c) = -1;
    }
    *At<unsigned char>(aScreen) = 1;
    *At<char>(aSidebar) = 0;
}

bool __cdecl FakeAvailable()
{
    ++g_availables;
    return *At<int>(aFromMap) != 0 ? g_mapThere : false;
}

void __cdecl FakeLostButton()
{
    ++g_fades;
    DetourIn<Void_fn>(&zeus::replay::Detours, 0x421730)();
}

void *__cdecl FakeRecord(int index, int read)
{
    ++g_records;
    g_recordIndex = index;
    g_recordRead = read;
    g_recordAtlantis = *At<int>(0x776f28);
    if (g_recordFaults) {
        *static_cast<volatile int *>(nullptr) = 1;
    }
    return g_noRecord ? nullptr : g_record;
}

void __cdecl FakeBriefing(void *record)
{
    ++g_briefings;
    g_briefingRecord = record;
    *At<unsigned char>(aScreen) = 0x35;
    if (g_briefingFaults) {
        *static_cast<volatile int *>(nullptr) = 1;
    }
}

void __cdecl FakeClear()
{
    ++g_clears;
}

void __thiscall FakeMusic(void *self)
{
    ++g_music;
    g_musicThis = self;
}

const char *__cdecl FakeMapFolder()
{
    return "maps\\";
}

const char *__cdecl FakeLang(int group, int index)
{
    static const char *const kNames[] = {"autosave_replay.sav", "autosave_history.sav", "autosave.sav"};
    return group == 53 && index >= 0 && index < 3 ? kNames[index] : "";
}

bool g_saveOnTick = true;

// sim_after_tick: the start of a mission saved, as our writer would (an adventure's as autosave_replay).
void __cdecl FakeAfterTick()
{
    if (*At<int>(aEditor) == 1 || *At<int>(aRequest) == 1) {
        return;
    }
    if (g_saveOnTick) {
        City c = Now();
        c.home = *At<signed char>(aHomeEpisode);
        c.yearNow = *At<int>(aYear);
        const bool start = *At<int>(aRequest) == 0;
        Put(std::string(kFolder) + (start ? "autosave_replay.svx" : "autosave_history.svx"), Ours(GameSave(c)));
    }
    *At<int>(aRequest) = 1;
}

void Setup()
{
    BYTE *block =
        static_cast<BYTE *>(VirtualAlloc(nullptr, kImageSize, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
    if (!block) {
        std::exit(3);
    }
    zeus::g_imageShift = reinterpret_cast<DWORD>(block) - kImageBase;
    Thunk(0x50e610, reinterpret_cast<void *>(&FakeLoad));
    Thunk(0x586410, reinterpret_cast<void *>(&FakeSaveDir));
    Thunk(0x421730, reinterpret_cast<void *>(&FakeReplay));
    Thunk(0x4215e0, reinterpret_cast<void *>(&FakeAvailable));
    Thunk(0x5678c0, reinterpret_cast<void *>(&FakeLostButton));
    Thunk(0x42b480, reinterpret_cast<void *>(&FakeRecord));
    Thunk(0x420370, reinterpret_cast<void *>(&FakeBriefing));
    Thunk(0x40ffb0, reinterpret_cast<void *>(&FakeClear));
    Thunk(0x40ffd0, reinterpret_cast<void *>(&FakeClear));
    Thunk(0x5a3170, reinterpret_cast<void *>(&FakeMusic));
    Thunk(0x423350, reinterpret_cast<void *>(&FakeMapFolder));
    Thunk(0x507bf0, reinterpret_cast<void *>(&FakeLang));
    Thunk(0x5123d0, reinterpret_cast<void *>(&FakeAfterTick));
    std::strcpy(At<char>(0x65c508), "housing.pak");
    std::strcpy(At<char>(0x65d548), "tutorial00.sav");
    std::strcpy(At<char>(0x65cd28 + 2 * 0x104), "colony.pak");
    std::strcpy(At<char>(0x65dd68 + 2 * 0x104), "tutorial10.sav");
}

// An adventure file: the kind, the five maps' offsets and the 14 missions' numbers and openings.
Bytes Pak(int kind, unsigned version = 0x1a, int colonyMaps = 2)
{
    const std::size_t kindAt = version < 0x17 ? 0x49530 - 0x428 : 0x49530;
    Bytes d(kindAt + 0x400, 0);
    Put32(d, 0, 0x22a7);
    Put32(d, 4, version);
    d[kindAt] = static_cast<unsigned char>(kind);
    for (int i = 0; i <= colonyMaps; ++i) {
        Put32(d, kindAt + 5 + 4 * static_cast<std::size_t>(i), static_cast<unsigned>(kindAt + 0x100));
    }
    for (int i = 0; i < 14; ++i) {
        const std::size_t at = 0x1be4 + static_cast<std::size_t>(i) * 0x7f0;
        Put32(d, at + 0x650, static_cast<unsigned>(i + 1));
        Put32(d, at + 0x69c, i == 0 ? 0 : i < 10 ? 2 : 1);
    }
    return d;
}

const char kPerseus[] = "&Perseus and Medusa";
const std::string kPerseusPak = std::string("Adventures\\") + kPerseus + ".pak";

// Everything as at the start of a case: the city c on the screen, no saves, Perseus's file there.
void Fresh(const City &c)
{
    Empty(kFolder);
    Empty("Adventures\\");
    Empty(".\\");
    Put(kPerseusPak, Pak(0, 5));
    InMemory(c);
    *At<int>(aFromMap) = 0;
    *At<unsigned char>(aKind) = 1;
    *At<unsigned char>(aLastKind) = 0;
    *At<unsigned char>(aScreen) = 1;
    *At<int>(aEditor) = 0;
    *At<int>(aRequest) = 1;
    for (const DWORD a : {aGoverned, aGoverned2, aBuildTool, aPlacing, aOverlay, aOverlayBefore}) {
        *At<int>(a) = 7;
    }
    *At<char>(aSidebar) = 3;
    std::strcpy(At<char>(aLastName), "my city");
    g_messages.clear();
    g_loaded.clear();
    g_loads = g_replays = g_availables = g_fades = g_records = g_briefings = g_music = g_clears = 0;
    zeus::save_svx::SetOnForTest();
    zeus::save_svx::SetReadsForTest(true);
    zeus::save_svx::SetLargerForTest(true);
}

void Replay()
{
    DetourIn<Void_fn>(&zeus::replay::Detours, 0x421730)();
}

bool Said(const char *text)
{
    const std::string want = std::string(zeus::options_text::kReplayCant.english) + "|" + text;
    return g_messages.size() == 1 && g_messages[0] == want;
}

// Nothing of the game was called and the city is as it was.
bool Untouched(const City &c)
{
    return g_replays == 0 && g_loads == 0 && g_records == 0 && g_briefings == 0 && *At<unsigned char>(aScreen) == 1 &&
           ms::Same(ms::Read(Scenario(c).data()), ms::Read(At<unsigned char>(aScenario))) &&
           *At<int>(aBuildTool) == 7;
}

City Mission(int number, int year = -2990, int funds = 9840)
{
    City c;
    c.number = number;
    c.opening = number == 1 ? 0 : number > 10 ? 1 : 2;
    c.year = number == 1 ? -3000 : year;
    c.funds = number == 1 ? 10000 : funds;
    c.money = c.funds;
    c.yearNow = c.year;
    c.home = number > 10 ? 1 : number - 2;
    return c;
}

City Later(City c) // some years into it
{
    c.yearNow += 5;
    c.money += 1234;
    return c;
}

// ---------------------------------------------------------------------------------------------------------------

void Rules()
{
    std::printf("which mission\n");
    const City two = Mission(2), one = Mission(1);
    const ms::Mission m = ms::Read(Scenario(two).data());
    Check(m.adventure == kPerseus && m.number == 2 && m.opening == 2 && m.year == -2990 && m.funds == 9840 && m.record == 1,
          "read from the scenario's bytes");
    const auto same = [&](const City &a, const City &b) {
        return ms::Same(ms::Read(Scenario(a).data()), ms::Read(Scenario(b).data()));
    };
    City other = two;
    Check(same(two, other), "the same mission");
    other.year = -2989;
    Check(!same(two, other), "another year: another run of it");
    other = two;
    other.funds = 9841;
    Check(!same(two, other), "other money: another run of it");
    other = two;
    other.number = 3;
    Check(!same(two, other), "another mission");
    other = two;
    other.adventure = "&Perseus and Medusa 2";
    Check(!same(two, other), "another adventure");
    other = one;
    other.year = -1;
    other.funds = 5;
    Check(same(one, other), "on its own map: the year and money do not count (the difficulty changes the money)");
    City nameless = two;
    nameless.adventure = "";
    Check(!same(nameless, nameless), "without an adventure's name: none");

    const std::string kept = ms::KeptName(m);
    Check(kept.rfind("start_PerseusandMedusa_2_-2990_9840_", 0) == 0 && kept.size() > 4 &&
              kept.substr(kept.size() - 4) == ".svc",
          "the copy's name says the mission");
    ms::Mission n = m;
    n.adventure = "#Perseus and Medusa";
    Check(ms::KeptName(n) != kept, "a name that differs in a sign only: another file");
    n.adventure = "&PERSEUS and Medusa";
    Check(_stricmp(ms::KeptName(n).c_str(), kept.c_str()) == 0, "the case does not count, as in a file's name");
    n.adventure = std::string(200, 'x');
    Check(ms::KeptName(n).size() < 80, "a long name is cut");
}

void Episodes()
{
    std::printf("the missions in an adventure's file\n");
    Fresh(Mission(1));
    for (const unsigned version : {5u, 0x1au}) {
        Put(kPerseusPak, Pak(version == 5 ? 0 : 3, version));
        const af::Episode first = af::ReadEpisode(af::kBase, kPerseus, 0);
        const af::Episode second = af::ReadEpisode(af::kBase, kPerseus, 1);
        const af::Episode colony = af::ReadEpisode(af::kBase, kPerseus, 11);
        const af::Episode none = af::ReadEpisode(af::kBase, kPerseus, 12);
        Check(first.state == af::State::Ok && first.number == 1 && first.opening == 0 && first.map &&
                  first.kind == (version == 5 ? 0 : 3),
              version == 5 ? "the older layout: the first mission" : "the newer layout: the first mission");
        Check(second.state == af::State::Ok && second.number == 2 && second.opening == 2 && !second.map,
              "... the second one has no map of its own");
        Check(colony.number == 12 && colony.opening == 1 && colony.map && none.number == 13 && !none.map,
              "... a colony with a map, one without");
        Check(!af::ReadEpisode(af::kBase, kPerseus, 9).map, "... the tenth mission has none either");
    }
    Bytes out = Pak(0, 5);
    Put32(out, 0x49530 - 0x428 + 5 + 4, static_cast<unsigned>(out.size() + 10));
    Put(kPerseusPak, out);
    Check(!af::ReadEpisode(af::kBase, kPerseus, 10).map, "a map's place outside the file: no map");
    Check(af::ReadEpisode(af::kBase, "nobody", 0).state == af::State::Missing, "no such file");
    Put(kPerseusPak, Bytes(100, 1));
    Check(af::ReadEpisode(af::kBase, kPerseus, 0).state == af::State::Damaged, "a damaged file");
}

void Starts()
{
    std::printf("the save of the start\n");
    const City one = Mission(1), two = Mission(2), three = Mission(3, -2980, 500);

    Fresh(Later(two));
    Put(std::string(kReplay) + ".svx", Ours(GameSave(two)));
    const Bytes was = Get(std::string(kReplay) + ".svx");
    Replay();
    Check(g_replays == 1 && g_loads == 1 && Now().money == two.money && g_messages.empty(),
          "autosave_replay is this mission's: read");
    Check(Get(std::string(kReplay) + ".svx") == was && !Exists(std::string(kReplay) + "-old1.svx"),
          "... and nothing moves on");
    const std::string kept = kFolder + ms::KeptName(ms::Read(Scenario(two).data()));
    Check(Get(kept) == was, "... it is kept from now on");
    Replay();
    Check(g_replays == 2 && !Exists(std::string(kReplay) + "-old1.svx"), "... and again");

    for (const bool ours : {true, false}) {
        Fresh(Later(two));
        Put(std::string(kReplay) + ".svx", Ours(GameSave(three)));
        Put(kept, ours ? Ours(GameSave(two)) : GameSave(two));
        Replay();
        Check(g_replays == 1 && Now().number == 2 && Now().money == two.money,
              ours ? "another mission begun since: our copy is read" : "... our copy in the game's own format");
        Check(Get(std::string(kReplay) + "-old1.svx") == Ours(GameSave(three)), "... the one there is \"-old1\"");
        Check(Exists(std::string(kReplay) + ".svx") == ours && Exists(std::string(kReplay) + ".sav") == !ours,
              "... one autosave_replay, in the copy's format");
        Check(Exists(kept), "... our copy stays");
        Check(*At<unsigned char>(aScreen) == 1 && std::strcmp(At<char>(aLastName), "autosave_replay") == 0,
              "... the city, as the game's own replay");
    }

    Fresh(Later(one));
    Put(std::string(kReplay) + ".svx", Ours(GameSave(two)));
    Put(std::string(kReplay) + "-old1.svx", Ours(GameSave(three)));
    Put(std::string(kReplay) + "-old2.sav", GameSave(one));
    Replay();
    Check(g_replays == 1 && Now().number == 1 && g_records == 0, "the first mission, its start among the older ones");
    Check(Get(std::string(kReplay) + ".sav") == GameSave(one) && !Exists(std::string(kReplay) + ".svx"),
          "... in the game's own format, the .svx of the name gone");
    Check(!Exists(kFolder + ms::KeptName(ms::Read(Scenario(one).data()))), "... a mission on its own map is not kept");

    Fresh(Later(two));
    Put(std::string(kReplay) + ".svx", Ours(GameSave(three)));
    Put(std::string(kReplay) + "-old1.svx", Ours(GameSave(two)));
    Replay();
    Check(g_replays == 1 && Now().number == 2 && Exists(kept), "an older start of a later mission: read and kept");

    // Two files of the name: the game reads the newer one (ours of the same second).
    Fresh(Later(two));
    Put(std::string(kReplay) + ".svx", Ours(GameSave(three)));
    Put(std::string(kReplay) + ".sav", GameSave(two));
    SetTime(std::string(kReplay) + ".sav", -100);
    Replay();
    Check(g_replays == 1 && Now().number == 2, "an older .sav of the name is this mission's, the .svx is not");
    Check(Get(std::string(kReplay) + ".sav") == GameSave(two) && !Exists(std::string(kReplay) + ".svx") &&
              Exists(std::string(kReplay) + "-old1.svx"),
          "... it takes the place, the other is \"-old1\"");
    Fresh(Later(two));
    Put(std::string(kReplay) + ".svx", Ours(GameSave(two)));
    Put(std::string(kReplay) + ".sav", GameSave(three));
    SetTime(std::string(kReplay) + ".svx", 0);
    SetTime(std::string(kReplay) + ".sav", 0);
    Replay();
    Check(Now().number == 2 && !Exists(std::string(kReplay) + "-old1.svx"), "both of the same second: ours");

    // Another run of the same mission.
    Fresh(Later(two));
    Put(std::string(kReplay) + ".svx", Ours(GameSave(Mission(2, -2990, 9841))));
    Put(std::string(kReplay) + "-old1.svx", Ours(GameSave(Mission(2, -2991, 9840))));
    Replay();
    Check(Untouched(two) && Said(zeus::options_text::kReplayMissingCity.english), "only starts of other runs of it: none is taken for it");

    Fresh(Later(two));
    Put(kept, Ours(GameSave(three)));
    Replay();
    Check(Untouched(two) && Said(zeus::options_text::kReplayMissingCity.english), "a copy whose content is another mission's is not used");
}

std::string g_recycled; // the last file the Recycle Bin was to take

void Recycle(const std::string &path)
{
    g_recycled = path;
}

// The start put in place is the game's own, and ours stands beside it: ours goes, for good only when it has a copy.
void PutInPlace()
{
    std::printf("the other file of a start put in place\n");
    const std::string ours = std::string(kReplay) + ".svx", copy = std::string(kReplay) + "-old1.svx";
    const City two = Mission(2), three = Mission(3);
    Fresh(two);
    ms::File file;
    file.bytes = GameSave(two);
    std::string path, why;
    for (const bool blocked : {true, false}) { // a folder of its name: the copy cannot be made
        Put(ours, Ours(GameSave(three)));
        if (blocked) {
            CreateDirectoryA(copy.c_str(), nullptr);
        }
        g_recycled.clear();
        const bool done = ms::PutInPlace(kFolder, "autosave_replay.sav", file, 2, &path, &why);
        if (blocked) {
            RemoveDirectoryA(copy.c_str());
        }
        Check(done && path == std::string(kReplay) + ".sav" && Get(path) == file.bytes && !Exists(ours) &&
                  (blocked ? g_recycled == ours && !Exists(copy) : g_recycled.empty() && Get(copy) == Ours(GameSave(three))),
              blocked ? "no copy of it could be made: into the Recycle Bin" : "its copy is there: for good");
        DeleteFileA(path.c_str());
    }
}

void Unreadable()
{
    std::printf("a start that cannot be read\n");
    const City one = Mission(1), two = Mission(2);
    const std::string file = std::string(kReplay) + ".svx";
    const std::string kept = kFolder + ms::KeptName(ms::Read(Scenario(two).data()));
    Bytes bad = Ours(GameSave(two));
    bad[bad.size() / 2] ^= 0x55;

    Fresh(Later(two));
    Put(file, bad);
    Replay();
    Check(Untouched(two) && Said(nt::kSaveDamaged.english), "damaged: says so, the city as it was");
    Check(Get(file) == bad, "... the file as it was");

    Fresh(Later(two));
    Put(file, bad);
    Put(kept, Ours(GameSave(two)));
    Replay();
    Check(g_replays == 1 && Now().money == two.money && g_messages.empty(), "damaged, but our copy is good: read");

    Put(file, bad);
    const ms::Found found = ms::Find(kFolder, "autosave_replay.sav", ms::Read(Scenario(two).data()),
                                     [](const std::string &path, ms::File *out) {
                                         zeus::save_svx::Blocks b;
                                         const bool there = zeus::save_svx::ReadSave(path, &b);
                                         out->bytes = b.bytes;
                                         out->mission = b.scenario;
                                         out->ours = b.ours;
                                         out->refusal = b.refusal;
                                         return there;
                                     });
    Check(found.found && found.kept && !found.refusal, "... found, and no reason given along with it");

    Fresh(Later(two));
    Put(kept, bad);
    Replay();
    Check(Untouched(two) && Said(nt::kSaveDamaged.english), "our copy damaged: says so");

    Fresh(Later(two));
    Put(kept, GameSave(two));
    Replay();
    Check(g_replays == 1 && Now().money == two.money && g_messages.empty(), "our copy in the game's own format: read");

    Fresh(Later(two));
    Put(kept, Bytes(bad.size(), 0));
    Replay();
    Check(Untouched(two) && Said(nt::kSaveDamaged.english), "our copy holds nothing but 0: says so");

    Fresh(Later(two));
    Put(std::string(kReplay) + "-old1.svx", bad);
    Replay();
    Check(Untouched(two) && Said(zeus::options_text::kReplayMissingCity.english), "an older one damaged (of whatever mission): not the reason");

    Fresh(Later(two));
    Bytes cut = GameSave(two);
    cut.resize(cut.size() - 10);
    Put(std::string(kReplay) + ".sav", cut);
    Replay();
    Check(Untouched(two) && Said(nt::kSaveDamaged.english), "the game's own format cut short: not read either");

    Fresh(Later(one));
    Put(file, bad);
    Replay();
    Check(g_replays == 0 && g_briefings == 1 && g_messages.empty(), "the first mission: from the adventure's file");

    Fresh(Later(two));
    zeus::save_svx::SetLargerForTest(false);
    Put(file, Ours(GameSave(two), svx::kStaysLarge));
    Replay();
    Check(Untouched(two) && Said(nt::kSaveNeedsLargerLimits.english), "a city past the game's limits without the larger ones");

    Fresh(Later(two));
    zeus::save_svx::SetLargerForTest(false);
    Put(file, Ours(GameSave(Mission(3)), svx::kStaysLarge));
    Replay();
    Check(Untouched(two) && Said(zeus::options_text::kReplayMissingCity.english), "... of another mission: not the reason");

    Fresh(Later(two));
    zeus::save_svx::SetReadsForTest(false);
    Put(file, Ours(GameSave(two)));
    Replay();
    Check(Untouched(two) && Said(nt::kSaveRestart.english), "our format while our reader is off");

    // Good when it was looked at, and refused when the game reads it.
    Fresh(Later(two));
    *At<unsigned char>(aScreen) = 0x33;
    *At<int>(0x65e68c) = 5;
    Put(file, Ours(GameSave(two)));
    g_loadPartFails = true;
    DetourIn<Void_fn>(&zeus::replay::Detours, 0x5678c0)();
    g_loadPartFails = false;
    Check(g_replays == 1 && g_loads == 0 && Said(nt::kSaveDiskFull.english), "the disk full at the read: says so");
    Check(*At<unsigned char>(aScreen) == 0x33 && *At<char>(aSidebar) == 3 && *At<int>(0x65e68c) == 5 &&
              std::strcmp(At<char>(aLastName), "my city") == 0,
          "... still at the lost mission's screen, everything as it was");

    Fresh(Later(two));
    Put(file, Ours(GameSave(Mission(3))));
    Put(kept, Ours(GameSave(two)));
    rp::SetFailForTest(rp::Step::Replace);
    Replay();
    rp::SetFailForTest(rp::Step::None);
    Check(Untouched(two) && Said(nt::kSaveDiskFull.english), "the copy cannot be put in place: says so, nothing read");
    Check(Get(file) == Ours(GameSave(Mission(3))) && Exists(kept), "... autosave_replay as it was, our copy too");
}

void FromTheAdventure()
{
    std::printf("from the adventure's file\n");
    const City one = Mission(1), two = Mission(2);
    Fresh(Later(one));
    Replay();
    Check(g_replays == 0 && g_records == 1 && g_recordIndex == 0 && g_recordRead == 1 && g_briefings == 1 &&
              g_briefingRecord == g_record && *At<unsigned char>(aScreen) == 0x35 && g_messages.empty(),
          "the first mission: its record read again, its briefing");
    bool cleared = *At<char>(aSidebar) == 0;
    for (const DWORD a : {aGoverned, aGoverned2, aBuildTool, aPlacing, aOverlay, aOverlayBefore}) {
        cleared = cleared && *At<int>(a) == 0;
    }
    Check(cleared && g_clears == 2 && g_music == 1 && g_musicThis == At<void>(0xf97000),
          "... governing on, the tool, the overlay cleared; the menus' music");

    for (const int atlantis : {0, 1}) {
        Fresh(Later(one));
        *At<short>(0x902bb0) = static_cast<short>(atlantis);
        *At<int>(0x776f28) = 1 - atlantis; // of another adventure looked at since
        Replay();
        Check(g_briefings == 1 && g_recordAtlantis == atlantis,
              atlantis ? "... a city of Atlantis stays one when the file does not say it" : "... and another does not become one");
    }

    Fresh(Later(one));
    Put(std::string(kReplay) + ".svx", Ours(GameSave(two)));
    Replay();
    Check(g_briefings == 1 && Get(std::string(kReplay) + ".svx") == Ours(GameSave(two)),
          "another mission's autosave_replay stays where it is");

    Fresh(Later(one));
    Empty("Adventures\\");
    Replay();
    Check(Untouched(one) && Said("The file \"Perseus and Medusa.pak\" is missing from the Adventures folder."),
          "the file missing: named without the sign the game cannot draw");

    Fresh(Later(one));
    Put(kPerseusPak, Bytes(100, 1));
    Replay();
    Check(Untouched(one) && Said("The game can't read the file \"Perseus and Medusa.pak\". It may be damaged."),
          "the file damaged");

    Fresh(Later(one));
    g_noRecord = true;
    Replay();
    g_noRecord = false;
    Check(g_briefings == 0 && *At<unsigned char>(aScreen) == 1 && *At<int>(aBuildTool) == 7 && g_messages.size() == 1,
          "the game gives no record: the city as it was, says so");

    // Kept separate from the file's own numbers.
    Fresh(Later(one));
    *At<signed char>(aEpisode) = 3;
    Replay();
    Check(g_briefings == 0 && g_messages.size() == 1, "the mission's number and its place do not fit: not opened");
}

void Colonies()
{
    std::printf("a colony\n");
    const City colony = Mission(11, -2990, 9840);
    City home = Mission(2, -2999, 10000);
    home.yearNow = -2990;
    home.money = 9840;

    Fresh(Later(colony));
    Put("parent.dat", GameSave(home));
    Replay();
    Check(g_briefings == 1 && g_recordIndex == 10 && g_messages.empty(), "its home city there: from the adventure's file");
    Fresh(Later(colony));
    Put("parent.svc", Ours(GameSave(home)));
    Replay();
    Check(g_briefings == 1 && g_messages.empty(), "... in our format");

    struct Case {
        const char *what;
        std::function<void(City *)> change;
    };
    const Case cases[] = {
        {"another adventure's city", [](City *c) { c->adventure = "The Odyssey"; }},
        {"the city of another mission", [](City *c) { c->number = 3; }},
        {"the city in another year", [](City *c) { c->yearNow = -2989; }},
        {"the city with other money", [](City *c) { c->money = 10000; }},
    };
    for (const Case &k : cases) {
        City h = home;
        k.change(&h);
        Fresh(Later(colony));
        Put("parent.dat", GameSave(h));
        Replay();
        Check(Untouched(colony) && Said(zeus::options_text::kReplayMissingCity.english), k.what);
    }
    Fresh(Later(colony));
    Replay();
    Check(Untouched(colony) && Said(zeus::options_text::kReplayMissingCity.english), "no home city's file");

    Fresh(Later(colony));
    Bytes bad = Ours(GameSave(home));
    bad[bad.size() / 2] ^= 0x55;
    Put("parent.svc", bad);
    Replay();
    Check(Untouched(colony) && Said(nt::kSaveDamaged.english), "the home city's file damaged");

    // Known to be another adventure's: a colony was read whose save has no home city.
    Fresh(colony);
    Put("parent.svc", Ours(GameSave(home)));
    Put("save\\Someone\\alone.svx", Ours(GameSave(Later(colony))));
    Load("save\\Someone\\alone.svx");
    Replay();
    Check(g_briefings == 0 && Said(zeus::options_text::kReplayMissingCity.english), "the file there is not this colony's (its save had none)");

    Fresh(Later(colony));
    Put("parent.dat", GameSave(home));
    Empty("Adventures\\");
    Replay();
    Check(Untouched(colony) && Said("The file \"Perseus and Medusa.pak\" is missing from the Adventures folder."),
          "the adventure's file missing");
    Fresh(Later(colony));
    const Bytes parent = GameSave(home);
    Put(std::string(kReplay) + ".svx", Ours(GameSave(colony), 0, &parent));
    Empty("Adventures\\");
    Replay();
    Check(g_replays == 1 && Now().number == 11 && Get("parent.svc") == parent,
          "with a save of its start: neither is needed, and the home city comes back with it");

    // A file whose record there has another number than its place: the briefing would be another mission's.
    Fresh(Later(colony));
    Put("parent.dat", GameSave(home));
    Bytes odd = Pak(0, 5);
    Put32(odd, 0x1be4 + 11 * 0x7f0 + 0x650, 11);
    Put(kPerseusPak, odd);
    *At<signed char>(aEpisode) = 11;
    Replay();
    Check(g_briefings == 0 && g_messages.size() == 1, "the mission's number and its place in the file differ: not opened");

    City mapless = Mission(13);
    Fresh(Later(mapless));
    City h = home;
    Put("parent.dat", GameSave(h));
    Replay();
    Check(g_briefings == 0 && g_messages.size() == 1, "a colony without a map in the file: not opened");
}

void OtherGames()
{
    std::printf("the other kinds of game\n");
    City t = Mission(1);
    t.adventure = "housing";
    Fresh(Later(t));
    Put("Adventures\\housing.pak", Pak(2, 5));
    *At<unsigned char>(aLastKind) = 2;
    Put("Adventures\\tutorial00.sav", Bytes(10, 1));
    Replay();
    Check(g_replays == 1 && g_messages.empty(), "a tutorial whose save is there: the game's own");
    Fresh(Later(t));
    Put("Adventures\\housing.pak", Pak(2, 5));
    Replay();
    Check(Untouched(t) && Said("The file \"tutorial00.sav\" is missing from the Adventures folder."), "... is missing");
    t.adventure = "colony";
    Fresh(Later(t));
    Put("Adventures\\colony.pak", Pak(2, 5));
    Replay();
    Check(Untouched(t) && Said("The file \"tutorial10.sav\" is missing from the Adventures folder."),
          "... of the second group");

    const City one = Mission(1), two = Mission(2);
    for (const bool there : {true, false}) {
        Fresh(one);
        *At<int>(aFromMap) = 1;
        std::strcpy(At<char>(aMapName), "Rome");
        g_mapThere = there;
        Replay();
        Check(there ? g_replays == 1 && g_messages.empty()
                    : Untouched(one) && Said("The file \"Rome.map\" is missing from the Maps folder."),
              there ? "a city from a map file: the game's own" : "... whose map is missing");
    }
    g_mapThere = true;
    Fresh(two);
    *At<unsigned char>(aKind) = 3;
    Replay();
    Check(g_replays == 1 && g_messages.empty(), "another kind of game: the game's own");

    // The adventure's file missing: the game would go by the kind of the one it read last.
    Fresh(Later(two));
    Empty("Adventures\\");
    *At<unsigned char>(aLastKind) = 2;
    Put(std::string(kReplay) + ".svx", Ours(GameSave(two)));
    Replay();
    Check(g_loads == 1 && Now().money == two.money, "after a tutorial, without the adventure's file: still its start");
    // There, but the kind cannot be read from it.
    for (const std::size_t size : {std::size_t{0}, std::size_t{100}}) {
        Fresh(Later(two));
        Put(kPerseusPak, Bytes(size, 1));
        *At<unsigned char>(aLastKind) = 2;
        Put(std::string(kReplay) + ".svx", Ours(GameSave(two)));
        Replay();
        Check(g_loads == 1 && Now().money == two.money,
              size == 0 ? "... with an empty one: too" : "... with one cut short: too");
    }
    {
        Fresh(Later(two));
        const HANDLE held = CreateFileA(kPerseusPak.c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr);
        *At<unsigned char>(aLastKind) = 2;
        Put(std::string(kReplay) + ".svx", Ours(GameSave(two)));
        Replay();
        CloseHandle(held);
        Check(held != INVALID_HANDLE_VALUE && g_loads == 1 && Now().money == two.money,
              "... with one another program has open: too");
    }
}

void Kept()
{
    std::printf("the start kept\n");
    const auto tick = [] { DetourIn<Void_fn>(&zeus::autosave::Detours, 0x5123d0)(); };
    const City one = Mission(1), two = Mission(2), colony = Mission(11);
    const auto name = [](const City &c) { return kFolder + ms::KeptName(ms::Read(Scenario(c).data())); };
    for (const City &c : {two, colony}) {
        Fresh(c);
        *At<int>(aRequest) = 0;
        tick();
        Check(Get(name(c)) == Get(std::string(kReplay) + ".svx") && !Get(name(c)).empty(),
              c.number == 2 ? "a mission in the home city" : "a colony");
    }
    Fresh(one);
    *At<int>(aRequest) = 0;
    tick();
    Check(!Exists(name(one)) && Exists(std::string(kReplay) + ".svx"), "a mission on its own map: not needed");
    Fresh(two);
    Put(std::string(kReplay) + ".svx", Ours(GameSave(two)));
    *At<int>(aRequest) = 2;
    tick();
    Check(!Exists(name(two)), "a later autosave: not");
    Fresh(two);
    *At<int>(aRequest) = 0;
    *At<int>(aEditor) = 1;
    tick();
    Check(!Exists(name(two)), "in the editor: not");
    Fresh(two);
    *At<int>(aRequest) = 0;
    *At<int>(aFromMap) = 1;
    tick();
    Check(!Exists(name(two)), "a city from a map file: not");
    Fresh(two);
    Put(std::string(kReplay) + ".svx", Ours(GameSave(Mission(3))));
    *At<int>(aRequest) = 0;
    g_saveOnTick = false;
    tick();
    g_saveOnTick = true;
    Check(!Exists(name(two)), "the game wrote nothing: another mission's autosave_replay is not kept for it");

    Fresh(two);
    Put(name(two), Ours(GameSave(two)));
    Put(name(two) + ".tmp", Bytes(3, 1));
    Put("save\\Someone\\mine.sav", GameSave(two));
    zeus::save_svx::RemoveFolderForTest("save\\Someone");
    Check(!Exists(name(two)) && !Exists(name(two) + ".tmp"), "deleting the player deletes the kept starts too");
    CreateDirectoryA("save\\Someone", nullptr);
}

void Menu()
{
    std::printf("the ways in\n");
    const City one = Mission(1), two = Mission(2);
    Fresh(two);
    core::options::replay::Answer a = g_check();
    Check(a.What() == core::options::replay::Answer::Kind::MissingCity && Untouched(two) && g_messages.empty(),
          "the menu's look: what is missing, nothing done");
    Put(std::string(kReplay) + ".svx", Ours(GameSave(two)));
    Check(g_check().Can() && Untouched(two), "... or that it can be replayed");

    const Bool_fn available = DetourIn<Bool_fn>(&zeus::replay::Detours, 0x4215e0);
    const Void_fn button = DetourIn<Void_fn>(&zeus::replay::Detours, 0x5678c0);
    Fresh(two);
    Check(available() && g_availables == 0, "a lost mission: the button is always there");
    *At<unsigned char>(aScreen) = 0x33;
    button();
    Check(g_fades == 0 && g_replays == 0 && Said(zeus::options_text::kReplayMissingCity.english) && *At<unsigned char>(aScreen) == 0x33,
          "... pressed when it cannot be: the music goes on, says why");
    Put(std::string(kReplay) + ".svx", Ours(GameSave(two)));
    g_messages.clear();
    button();
    Check(g_fades == 1 && g_replays == 1 && *At<unsigned char>(aScreen) == 1 && g_messages.empty(), "... when it can be");

    Fresh(two);
    g_automatic = true;
    Replay();
    Check(Untouched(two) && g_messages.empty(), "an automatic run: no box");
    SetEnvironmentVariableA("IMPRESSIONS_REPLAY_BOX", "show");
    Replay();
    SetEnvironmentVariableA("IMPRESSIONS_REPLAY_BOX", nullptr);
    g_automatic = false;
    Check(Said(zeus::options_text::kReplayMissingCity.english), "... unless it asks for one");

    Fresh(two);
    g_menuAvailable = false;
    Check(!available() && g_availables == 1, "without the game menu's box: the game's own answer");
    Replay();
    Check(g_replays == 1, "... and its own replay");
    g_menuAvailable = true;
    (void)one;
}

// Each ends with the feature switched off: one per run of the test (the argument).
int Fault(const std::string &which)
{
    const City one = Mission(1), two = Mission(2);
    if (which == "look") {
        Fresh(two);
        g_folderFaults = true;
        Replay();
        g_folderFaults = false;
        Check(g_replays == 1 && g_messages.empty(), "a fault while looking: the game's own replay");
        const Bool_fn available = DetourIn<Bool_fn>(&zeus::replay::Detours, 0x4215e0);
        Check(!available() && g_availables == 1, "... from then on the game's own answer");
        Check(g_check().Can(), "... and the menu asks as before");
    }
    else if (which == "open") {
        Fresh(Later(one));
        g_recordFaults = true;
        Replay();
        Check(g_replays == 0 && g_briefings == 0 && *At<unsigned char>(aScreen) == 1 && *At<int>(aBuildTool) == 7,
              "a fault while the mission is opened: the city as it was");
    }
    else if (which == "briefing") {
        Fresh(Later(one));
        g_briefingFaults = true;
        Replay();
        bool back = *At<char>(aSidebar) == 3 && *At<unsigned char>(aScreen) == 1;
        for (const DWORD a : {aGoverned, aGoverned2, aBuildTool, aPlacing, aOverlay, aOverlayBefore}) {
            back = back && *At<int>(a) == 7;
        }
        Check(back && g_replays == 0, "a fault in the briefing: every value back");
    }
    else if (which == "box") {
        Fresh(two);
        g_messageFaults = true;
        Replay();
        g_messageFaults = false;
        Check(Untouched(two), "a fault in the box: the city as it was");
        Replay();
        Check(g_replays == 1, "... from then on the game's own replay");
    }
    else {
        return 3;
    }
    return g_failures ? 1 : 0;
}

void Remove(const std::string &root)
{
    Empty(kFolder);
    Empty("Adventures\\");
    Empty(".\\");
    RemoveDirectoryA("save\\Someone");
    RemoveDirectoryA("save");
    RemoveDirectoryA("Adventures");
    SetCurrentDirectoryA("..");
    if (!RemoveDirectoryA(root.c_str())) {
        std::printf("note: %s not removed (error %lu)\n", root.c_str(), GetLastError());
    }
}

} // namespace

int main(int argc, char **argv)
{
    const std::string fault = argc > 2 && std::strcmp(argv[1], "--fault") == 0 ? argv[2] : "";
    char self[MAX_PATH];
    GetModuleFileNameA(nullptr, self, MAX_PATH);
    std::string here = self;
    here.resize(here.find_last_of('\\'));
    const std::string root = here + "\\test_replay_files" + fault;
    if (!CreateDirectoryA(root.c_str(), nullptr) || !SetCurrentDirectoryA(root.c_str()) ||
        !CreateDirectoryA("save", nullptr) || !CreateDirectoryA("save\\Someone", nullptr) ||
        !CreateDirectoryA("Adventures", nullptr)) {
        std::printf("cannot make %s (left from a run that was stopped?)\n", root.c_str());
        return 3;
    }
    core_log_open(GetModuleHandleW(nullptr), ("test_replay" + fault + ".log").c_str());
    core::diag::InstallExceptionLog();
    Setup();
    zeus::replay::AttachForTest();
    core::save::replace::SetRecycleForTest(&Recycle);
    int result = 0;
    if (!fault.empty()) {
        result = Fault(fault);
    }
    else {
        Rules();
        Episodes();
        Starts();
        PutInPlace();
        Unreadable();
        FromTheAdventure();
        Colonies();
        OtherGames();
        Kept();
        Menu();
        // Every fault switches the feature off: each in a process of its own.
        std::printf("faults\n");
        std::fflush(stdout);
        for (const char *f : {"look", "open", "briefing", "box"}) {
            std::string line = "\"" + std::string(self) + "\" --fault " + f;
            STARTUPINFOA si{};
            si.cb = sizeof(si);
            PROCESS_INFORMATION pi{};
            DWORD code = 99;
            if (CreateProcessA(self, line.data(), nullptr, nullptr, TRUE, 0, nullptr, nullptr, &si, &pi)) {
                WaitForSingleObject(pi.hProcess, 60000);
                GetExitCodeProcess(pi.hProcess, &code);
                CloseHandle(pi.hProcess);
                CloseHandle(pi.hThread);
            }
            Check(code == 0, f);
        }
        result = g_failures ? 1 : 0;
    }
    Remove(root);
    if (fault.empty()) {
        std::printf("RESULT: %s (%d failed)\n", g_failures ? "FAIL" : "PASS", g_failures);
    }
    return result;
}
