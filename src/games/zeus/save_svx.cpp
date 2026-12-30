// A larger city's save file: see save_svx.h.
#include "games/zeus/save_svx.h"

#include "core/diag/guard.h"
#include "core/hook/hook.h"
#include "core/lang/strings.h"
#include "core/log.h"
#include "core/save/autosave.h"
#include "core/save/file_names.h"
#include "core/save/replace.h"
#include "core/save/svx.h"
#include "core/save/svx_files.h"
#include "core/ui/notice.h"
#include "games/zeus/larger_tables.h"
#include "games/zeus/limit_tables.h"
#include "games/zeus/save_preview.h"

#include <windows.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

namespace zeus::save_svx {
namespace {

namespace svx = core::save::svx;
namespace rp = core::save::replace;
namespace files = core::save::svx_files;
namespace notice = core::ui::notice;
using core::lang::Tr;
using core::save::file_names::IsStandIn;
using core::save::file_names::Unclear;

const char (&kMark)[9] = zeus::save_preview::kLargerMark;
const files::Pair kSaveNames{".sav", files::kSave};

// save_game_load(path, with the parent city), __cdecl, ret: mov eax, 0x7a120; call (the stack probe). Returns 1 when
// the file cannot be opened, else what the rest returns.
const Site kSaveLoad{"save_game_load", 0x50e610, {0xb8, 0x20, 0xa1, 0x07, 0x00, 0xe8, 0xb6, 0xd6}};
// In save_game_load, right after save_load read the blocks (0x50e66a) and before the parent city and city_loaded_setup:
// mov al, [esp + 0x7a13c] (7 bytes, no jump goes into it).
const Site kAfterBlocks{"save_game_load after its blocks", 0x50e66f, {0x8a, 0x84, 0x24, 0x3c, 0xa1, 0x07, 0x00, 0x83}};
// file_dialog_confirm: call file_exists 0x50a800 (the file to load or delete); add esp, 4.
const Site kExistsCall{"file_dialog_confirm: is the file there", 0x40196e, {0xe8, 0x8d, 0x8e, 0x10, 0x00, 0x83, 0xc4, 0x04}};
// file_dialog_confirm: call fopen 0x5cb67b (the file to save over, "rb"); add esp, 8.
const Site kOpenCall{"file_dialog_confirm: is there one to save over", 0x401a18, {0xe8, 0x5e, 0x9c, 0x1c, 0x00, 0x83, 0xc4, 0x08}};
// cmdline_parse 0x5c32e0, of "/sg=<file>": call file_exists 0x50a800; add esp, 4, then of its extension and ".sav"
// (0x66152c) call _stricmp 0x5cc640; add esp, 8. A file either call turns down is left out without a word.
const Site kStartExistsCall{"cmdline_parse: is the save there", 0x5c338b,
                            {0xe8, 0x70, 0x74, 0xf4, 0xff, 0x83, 0xc4, 0x04}};
const Site kStartExtensionCall{"cmdline_parse: is it a save", 0x5c33a8,
                               {0xe8, 0x93, 0x92, 0x00, 0x00, 0x83, 0xc4, 0x08}};
// file_exists(path) 0x50a800 and the C library's fopen(path, mode) 0x5cb67b: __cdecl, ret.
const Site kFileExists{"file_exists", 0x50a800, {0x56, 0x8b, 0x74, 0x24, 0x08, 0x57, 0x68, 0x00}};
const Site kFopen{"fopen", 0x5cb67b, {0x6a, 0x40, 0xff, 0x74, 0x24, 0x0c, 0xff, 0x74}};
// save_game_write(path, with the parent city), __cdecl, ret: mov eax, 0x7a160; call (the stack probe). Returns 1 also
// when the file cannot be opened (0x50e3b0, after its message). The game's only writer of saves.
const Site kSaveWrite{"save_game_write", 0x50e2c0, {0xb8, 0x60, 0xa1, 0x07, 0x00, 0xe8, 0x06, 0xda}};
// The other places the game opens a save of a fixed name with fopen(path, "rb") only to see whether it is there:
// call fopen; add esp, 0x10 (the replay button of a lost mission, 0x4215e0; replaying, 0x421730) and add esp, 8 (the
// last saved game, back at the adventure's screen, adventure_final 0x4fdef0).
const Site kReplayCheckCall{"replay_available: is the replay save there", 0x421693,
                            {0xe8, 0xe3, 0x9f, 0x1a, 0x00, 0x83, 0xc4, 0x10}};
const Site kReplayOpenCall{"replaying: is the replay save there", 0x421834, {0xe8, 0x42, 0x9e, 0x1a, 0x00, 0x83, 0xc4, 0x10}};
const Site kLastSavedCall{"adventure_final: is the last saved game there", 0x4fdf34,
                          {0xe8, 0x42, 0xd7, 0x0c, 0x00, 0x83, 0xc4, 0x08}};
// adventure_final(), __cdecl without arguments, ret (it reads neither ecx nor edx): back at the adventure's screen it
// sets [0xf0e5c9] to 1 when the player's save folder has any "*.sav" (0x4fdfbb..0x4fe050), which only code outside it
// reads.
const Site kAdventureFinal{"adventure_final", 0x4fdef0, {0x64, 0xa1, 0x00, 0x00, 0x00, 0x00, 0x6a, 0xff}};
const Var<char> kAnySaves{0xf0e5c9};
const Var<char> kPlayerName{0xf2a77c}; // the player's save folder is "save\<name>" (0x586410)
// Deleting a player (0x586860): after each "*.sav" of the player's folder is deleted, call [RemoveDirectoryA]; then
// lea ecx, [esp + 0xc]. Six bytes: a call of ours and a nop.
const Site kRemoveFolderCall{"deleting a player: the folder", 0x5869df, {0xff, 0x15, 0xd4, 0x80, 0x5d, 0x00, 0x8d, 0x4c}};
// city_warning_show(id, a value, ?), __cdecl, ret: 7 is "Game saved", as save_game_write shows it (0x50e47d).
const Site kWarningShow{"city_warning_show", 0x5231e0, {0xa0, 0xc9, 0xa7, 0xf2, 0x00, 0x81, 0xec, 0xf4}};
constexpr int kGameSaved = 7;
const Var<char> kWarnings{0xf2a7c9};      // the Warnings switch: city_warning_show shows nothing while it is 0
const Var<int> kMission{0x902f78};        // mission_number: a colony from 11 on (save_game_write 0x50e431)
// The mission chosen, from 0 (the colonies 10 to 13), and its adventure's name: set before the briefing, when the city in
// memory and its mission_number are still the last mission's (0x420dfe sets that after the parent city was read).
const Var<signed char> kChosenMission{0xf2a7b0};
constexpr DWORD kAdventure = 0xf2a992;
// file_dialog_confirm's call of save_game_write (the player's save) returns to 0x401a7a; parent.dat (0x5eb97c) is
// written at 0x52d2db and 0x52d4a0. Every other caller writes a fixed name (autosaves, last.sav).
// mission_won_finish 0x52d2b0, a colony won: it reads the parent city (0x52d39f), does not look at what the load
// returns, puts the colony's results into the city in memory and writes that as the parent city (0x52d4a0, which
// returns to 0x52d4a5).
constexpr DWORD kPlayerSave = 0x401a7a, kParentName = 0x5eb97c;
const char kParentFile[] = "parent.dat"; // the game's name of the parent city's file; ours is parent.svc
const files::Pair kParentNames{".dat", files::kLinkedCity};

// The tables of the extra records, with their block numbers in the save.
struct Table {
    const core::site::LimitTable *t;
    uint32_t block;
};
const Table kTables[] = {{&kBuildingTable, 35}, {&kBuildingListTable, 73}, {&kFigureTable, 28}, {&kRouteTable, 30},
                         {&kRouteOwnerTable, 29}};
constexpr uint32_t kSectionRecords = 4000;
constexpr size_t kMostFile = 512u * 1024 * 1024;
constexpr size_t kMostGameSave = 64u * 1024 * 1024; // the game's own are below 2 MB

core::diag::Feature g_feature{"larger saves: .svx written and read (games/zeus/save_svx)"};
// Its own: a fault in it leaves our own saves written and read, and the game's read as without it.
core::diag::Feature g_checkFeature{"the game's own saves checked before it reads them (games/zeus/save_svx)"};
core::diag::Feature g_menuFeature{"larger saves: .svx counted for the adventure's screen (games/zeus/save_svx)"};
core::diag::Feature g_repairFeature{"larger saves: the route paths freed by an unfinished save made again "
                                    "(games/zeus/save_svx)"};

using SaveLoad_fn = int(__cdecl *)(const char *, int);
using Warning_fn = void(__cdecl *)(int, int, int);
using AdventureFinal_fn = void(__cdecl *)();
SaveLoad_fn o_SaveLoad;
SaveWrite_fn o_SaveWrite;
AdventureFinal_fn o_AdventureFinal;
bool g_larger = false;  // the larger tables are in (else the game's own counts)
bool g_writable = true; // false: a hook the larger tables need is missing, no game is saved
std::string g_chosen;   // the save window's choice for the next load
bool g_loads = true;    // false: the hook that keeps ours from the game is missing
bool g_faultForTest = false, g_checkFaultForTest = false;
bool g_reads = true;    // false: a hook that reading or writing ours needs is missing, ours are only kept from the game
// The parent city's file is not the one of the adventure in memory: it could not be written when its mission was won,
// or a colony was read whose save has none. It is not read, and no colony's save takes it along.
bool g_parentStale = false;
// The city in memory is not the parent city although the game takes it for that: the colony is still there because the
// parent city was not read. It is not written as the parent city.
bool g_notParent = false;
// The city in memory should be the parent city and could not be written: of this adventure and mission.
struct UnsavedHome {
    bool is = false;
    std::string adventure;
    int mission = 0;
};
UnsavedHome g_unsavedHome;
bool g_recordsFault = false; // a fault while the extra records of the city being read went in

// What the next pass of 0x50e66f puts into the tables.
struct Pending {
    bool active = false, done = false;
    bool stays = false; // the file says the city had more than the game's counts
    std::vector<svx::SectionView> records; // views into data
    std::vector<std::vector<unsigned char>> unpacked;
};
Pending g_pending;

std::string SvxName(const std::string &path)
{
    return files::OursName(path, kSaveNames);
}

bool IsParent(const char *path)
{
    return GameAddress(path) == kParentName || _stricmp(path, kParentFile) == 0;
}

bool IsOurs(const std::string &path)
{
    return files::IsOurs(path, kMark);
}

std::string OurParentFile()
{
    return files::OursName(kParentFile, kParentNames);
}

// The parent city's file as it is now: ours or the game's own, whichever was written last. Its name does not say its
// format: ours holds a parent city as the save it came from had it, also in the game's own format.
std::string ParentFile()
{
    return files::Pick(kParentFile, "", kParentNames);
}

// The game's own saves start with their version: it writes 321, and reads none below 202 (0x50d0db).
bool GameVersion(uint32_t first)
{
    return first >= 202 && first <= 321;
}

// Never for the game.
bool MayBeOurs(const std::string &path)
{
    return files::MayBeOurs(path, kMark, &GameVersion);
}

// The file a save with the game's name goes to.
std::string OurName(const char *path)
{
    return IsParent(path) ? OurParentFile() : SvxName(path);
}

std::string BackupOf(const std::string &file, rp::Patience *patience);

// One parent city's file counts, the one just written (kept). The other one, of an earlier mission or another
// adventure, becomes "<file>.bak" (BackupOf); when it cannot be renamed, its time goes back, so that it is not the one read (of
// the same second ours would be).
void RetireParent(const std::string &other, const std::string &kept, rp::Patience *patience)
{
    if (!rp::Exists(other)) {
        return;
    }
    const std::string bak = BackupOf(other, patience);
    if (MoveFileExA(other.c_str(), bak.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        core_log("larger saves: \"%s\" is the parent city's file now; \"%s\" renamed to \"%s\"", kept.c_str(),
                 other.c_str(), bak.c_str());
        return;
    }
    const DWORD error = GetLastError();
    bool older = false;
    WIN32_FILE_ATTRIBUTE_DATA a{};
    if (GetFileAttributesExA(kept.c_str(), GetFileExInfoStandard, &a)) {
        ULARGE_INTEGER t{};
        t.LowPart = a.ftLastWriteTime.dwLowDateTime;
        t.HighPart = a.ftLastWriteTime.dwHighDateTime;
        t.QuadPart -= 10 * 10000000ull; // ten seconds: past what any drive rounds to
        const FILETIME ft{t.LowPart, t.HighPart};
        const HANDLE h = CreateFileA(other.c_str(), FILE_WRITE_ATTRIBUTES,
                                     FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
                                     FILE_ATTRIBUTE_NORMAL, nullptr);
        if (h != INVALID_HANDLE_VALUE) {
            older = SetFileTime(h, nullptr, nullptr, &ft) != 0;
            CloseHandle(h);
        }
    }
    core_log("larger saves: \"%s\" is the parent city's file now; \"%s\" could not be renamed (error %lu), %s",
             kept.c_str(), other.c_str(), static_cast<unsigned long>(error),
             older ? "its time set back" : "nor its time set back");
}

bool Colony()
{
    return *kMission - 1 >= 10;
}

// The records of a table past the game's count, up to the last one that is not all zeros: how many.
uint32_t ExtraInUse(const core::site::LimitTable &t)
{
    const unsigned char *p = At<const unsigned char>(t);
    for (size_t i = static_cast<size_t>(t.Count()) * t.size; i > static_cast<size_t>(t.count) * t.size; --i) {
        if (p[i - 1]) {
            return static_cast<uint32_t>((i - 1) / t.size + 1 - t.count);
        }
    }
    return 0;
}

// A save of the game's own (version 321, 139 blocks after a table of 300 entries of 20 bytes; a block with its flag set
// starts with a DWORD: 0x80000000 raw bytes follow, 0 all zeros, else that many packed bytes): where its last block
// ends, each block's length checked against the data on the way. The game reads them so (save_read_chunk 0x50cb80);
// it does not check what it wrote.
// one, found: this block as a section to unpack (of no length when the game left it out as all zeros).
bool WalkBlocks(const unsigned char *data, size_t size, size_t *end, std::string *why, uint32_t one,
                svx::SectionView *found)
{
    constexpr uint32_t kVersion = 321, kBlocks = 139, kRaw = 0x80000000;
    constexpr size_t kHead = 8 + 300 * 20;
    auto u32 = [](const unsigned char *p) {
        return static_cast<uint32_t>(p[0]) | static_cast<uint32_t>(p[1]) << 8 | static_cast<uint32_t>(p[2]) << 16 |
               static_cast<uint32_t>(p[3]) << 24;
    };
    if (!data || size < kHead || u32(data) != kVersion || u32(data + 4) != kBlocks) {
        *why = "not a save of version 321 with 139 blocks";
        return false;
    }
    size_t pos = kHead;
    for (uint32_t b = 3; b < kBlocks; ++b) { // blocks 0..2 are the version, the count and the table themselves
        const unsigned char *d = data + 8 + 20 * b;
        const uint64_t bytes = static_cast<uint64_t>(u32(d + 8)) * u32(d + 12);
        uint64_t length = bytes;
        bool raw = true;
        if (u32(d) != 0) {
            if (size - pos < 4) {
                *why = "cut short in block " + std::to_string(b);
                return false;
            }
            const uint32_t packed = u32(data + pos);
            pos += 4;
            raw = packed == kRaw;
            length = raw ? bytes : packed;
        }
        if (size - pos < length) {
            *why = "cut short in block " + std::to_string(b);
            return false;
        }
        if (found && b == one) {
            found->packing = raw ? svx::Packing::Raw : svx::Packing::Implode;
            found->data = data + pos;
            found->size = static_cast<uint32_t>(length);
            found->unpacked = length ? static_cast<uint32_t>(bytes) : 0;
        }
        pos += static_cast<size_t>(length);
    }
    *end = pos;
    return true;
}

bool BlocksEnd(const unsigned char *data, size_t size, size_t *end, std::string *why)
{
    return WalkBlocks(data, size, end, why, 0, nullptr);
}

// One block of these (they check out), of this length; false when it is not that.
bool OneBlock(const unsigned char *data, size_t size, uint32_t block, uint32_t length, std::vector<unsigned char> *out)
{
    svx::SectionView s;
    size_t end = 0;
    std::string why;
    return WalkBlocks(data, size, &end, &why, block, &s) && s.unpacked == length && svx::Unpack(s, out, &why) &&
           out->size() == length;
}

// The original game's save_game_write appends a colony's parent city as the first 500,000 bytes of parent.dat
// (0x50e43d: _read of at most 0x7a120 bytes, then the count read written).
constexpr size_t kParentMost = 500000;

// Every block of a save of the game's own is there and unpacks to its length (the game's packing has no sum). More after
// the last one is a colony's parent city, a save like it. *homeWhy: why that one is not good, else "" (nullptr: this is
// the parent city). The blocks of the older versions the game reads are not known: taken as good. *cut: the parent city is
// not whole and has just the length at which the game cuts one; it is good then, as the game reads it.
bool Unpacks(const unsigned char *d, size_t size, std::string *homeWhy, std::string *why, bool *cut)
{
    const bool parent = homeWhy == nullptr;
    const auto notWhole = [&] {
        if (!parent || size != kParentMost) {
            return false;
        }
        *cut = true;
        why->clear();
        return true;
    };
    if (parent && svx::IsOurs(d, size, kMark)) {
        svx::File f;
        return svx::Parse(d, size, kMark, &f, why) != svx::Check::Damaged || notWhole();
    }
    uint32_t version = 0;
    if (size >= sizeof(version)) {
        std::memcpy(&version, d, sizeof(version));
    }
    if (!GameVersion(version)) {
        *why = "it does not start as a save of the game does";
        return false;
    }
    if (version != 321) {
        return true;
    }
    std::vector<unsigned char> out;
    size_t end = 0;
    for (uint32_t b = 3; b < 139; ++b) {
        svx::SectionView s;
        if (!WalkBlocks(d, size, &end, why, b, &s)) {
            return notWhole();
        }
        if (s.packing == svx::Packing::Implode && s.unpacked != 0 && !svx::Unpack(s, &out, why)) {
            *why = "block " + std::to_string(b) + ": " + *why;
            return notWhole();
        }
    }
    if (end == size) {
        return true;
    }
    if (parent) {
        *why = "more after its last block";
        return notWhole();
    }
    std::string home;
    if (!Unpacks(d + end, size - end, nullptr, &home, cut)) {
        *homeWhy = home;
    }
    return true;
}

// Whether a parent city is only the part of one that the game's own save of a colony carries.
bool CutByTheGame(const std::vector<unsigned char> &home)
{
    std::string why;
    bool cut = false;
    return home.size() == kParentMost && Unpacks(home.data(), home.size(), nullptr, &why, &cut) && cut;
}

// A parent city too large for a colony's save of the game's own: the file may be the only one that has all of it.
enum class Large { No, Whole, Unknown }; // Unknown: it is that long, and cannot be read now

Large LargeCity(const std::string &file, std::vector<unsigned char> *d, rp::Patience *patience)
{
    std::string why;
    bool cut = false;
    if (!rp::LongerThan(file, kParentMost)) {
        return Large::No;
    }
    if (rp::LongerThan(file, kMostFile)) { // no city, and never read: not one to wait for
        return Large::No;
    }
    if (!rp::ReadAll(file, kMostFile, d, &why, patience)) {
        return Large::Unknown;
    }
    return !svx::IsOurs(d->data(), d->size(), kMark) && Unpacks(d->data(), d->size(), nullptr, &why, &cut) ? Large::Whole
                                                                                                         : Large::No;
}

// Beside parent.dat, where such a city is kept when another one takes its place: the first of these names that has none.
constexpr const char *kKeptTails[] = {".bak", ".bad", ".old"};

// Where the whole city is of which the game's own save of a colony carries only the first part. The game wrote it as
// parent.dat when the colony began, and its first load of such a save by the game puts the part there instead; what we
// replace or retire is kept beside it.
struct Rest {
    std::string file; // "": none has it
    std::vector<unsigned char> data; // what is in it
    std::string unread; // none has it, but this one may, and it cannot be read now
};

Rest WholeOf(const unsigned char *part, rp::Patience *patience)
{
    Rest rest;
    const std::string dat = kParentFile, ours = OurParentFile();
    for (const std::string &file : {dat, dat + ".bak", dat + ".bad", dat + ".old", ours, ours + ".bak"}) {
        std::vector<unsigned char> d;
        const Large is = LargeCity(file, &d, patience);
        if (is == Large::Unknown) {
            rest.unread = file;
        }
        if (is == Large::Whole && std::memcmp(d.data(), part, kParentMost) == 0) {
            rest.file = file;
            rest.data.swap(d);
            rest.unread.clear();
            break;
        }
    }
    return rest;
}

constexpr uint32_t kScenarioBlock = 9, kScenarioSize = 2032; // 0x902928
constexpr uint32_t kFinanceBlock = 4, kFinanceSize = 19184, kMoneyAt = 0xc; // 0xfe6a58; city_money 0xfe6a64
constexpr uint32_t kYearBlock = 5;                                         // 0x91ec04, 4 bytes

// Whether the city of these blocks (they check out) is a colony: its mission number, in the scenario's block
// (kMission is its +0x650), as Colony() asks of the city in memory.
bool ColonyBlocks(const unsigned char *data, size_t size)
{
    constexpr uint32_t kMissionAt = 0x650;
    std::vector<unsigned char> scenario;
    if (!OneBlock(data, size, kScenarioBlock, kScenarioSize, &scenario)) {
        return false;
    }
    int32_t mission = 0;
    std::memcpy(&mission, scenario.data() + kMissionAt, sizeof mission);
    return mission - 1 >= 10;
}

// --- the export (a file of ours as the game's own save)

namespace sh = core::options::save_host;

// Whether this parent city's file can still bring a city back, as far as can be told without the game: ours with every
// sum right; the game's own with its last block at the file's end, or as long as it carries one with a colony. The
// blocks of its older versions are not known: taken as good. Damaged is only said of one that was read to its end: any
// other may be good (another program has it, a drive that does not answer now).
enum class Condition { Good, Damaged, Unknown };

bool Sound(const std::vector<unsigned char> &d)
{
    constexpr uint32_t kVersion = 321, kOldest = 202;
    std::string why;
    if (d.size() < sizeof(uint32_t)) {
        return false;
    }
    if (svx::IsOurs(d.data(), d.size(), kMark)) {
        svx::File f;
        return svx::Parse(d.data(), d.size(), kMark, &f, &why) != svx::Check::Damaged;
    }
    uint32_t version = 0;
    size_t end = 0;
    std::memcpy(&version, d.data(), sizeof(version));
    return version >= kOldest && version <= kVersion &&
           (version != kVersion || d.size() == kParentMost ||
            (BlocksEnd(d.data(), d.size(), &end, &why) && end == d.size()));
}

Condition ConditionOf(const std::string &file, rp::Patience *patience = nullptr)
{
    std::vector<unsigned char> d;
    std::string why;
    if (!rp::ReadAll(file, kMostFile, &d, &why, patience)) {
        return Condition::Unknown;
    }
    return Sound(d) ? Condition::Good : Condition::Damaged;
}

// Where a parent city's file goes that another one replaces: "<file>.bak"; one that is not known to be good "<file>.bad"
// when the .bak may be, which would else be lost for it. So does parent.dat over a whole city too large for a colony's
// save: that file may be the only one that has all of it. When the .bad is such a one, too: "<file>.old".
std::string BackupOf(const std::string &file, rp::Patience *patience)
{
    const std::string bak = file + ".bak", bad = file + ".bad";
    const auto another = [&](const std::string &name) {
        std::vector<unsigned char> d, old;
        if (!IsParent(file.c_str()) || LargeCity(name, &old, patience) == Large::No ||
            (LargeCity(file, &d, patience) == Large::Whole && d == old)) {
            return false;
        }
        core_log("larger saves: \"%s\" is a whole city too large for a colony's save: it stays as it is", name.c_str());
        return true;
    };
    if (!another(bak)) {
        if (!rp::Exists(bak) || ConditionOf(file) == Condition::Good || ConditionOf(bak) == Condition::Damaged) {
            return bak;
        }
        core_log("larger saves: \"%s\" is damaged or cannot be read: \"%s\" stays as it is", file.c_str(), bak.c_str());
    }
    return another(bad) ? file + ".old" : bad;
}

// Before a parent city's file is replaced. A good one: *backup, the one who replaces it makes the .bak and does not go on
// without. Any other, and one that must not become the .bak (BackupOf), is copied here; when that fails, a damaged one is
// not worth keeping the new one out. False: it is good, or may be, and there is no copy of it. patience: as for ReadAll.
bool KeepBefore(const std::string &file, bool *backup, std::string *why, rp::Patience *patience)
{
    *backup = true;
    if (!rp::Exists(file)) {
        return true;
    }
    const Condition was = ConditionOf(file, patience);
    const std::string to = BackupOf(file, patience);
    *backup = was == Condition::Good && to == file + ".bak";
    if (*backup) {
        return true;
    }
    if (CopyFileA(file.c_str(), to.c_str(), FALSE)) {
        core_log("larger saves: \"%s\", about to be replaced, copied to \"%s\"", file.c_str(), to.c_str());
        return true;
    }
    *why = "cannot copy \"" + file + "\" to \"" + to + "\" (error " + std::to_string(GetLastError()) + ")";
    if (was != Condition::Damaged) {
        return false;
    }
    core_log("larger saves: %s: it is damaged, and replaced without a copy", why->c_str());
    return true;
}

// A file of ours, or one of the game's own (a parent city saved before our format): the game's blocks, checked; a file
// of ours that ever went past the game's counts says so.
sh::Exportable GameBlocks(const unsigned char *data, size_t size, const unsigned char **blocks, size_t *length,
                          bool *parent, std::vector<unsigned char> *parentBytes, std::string *why)
{
    const files::GameFormat format(kMark, kBuildingTable.count, kFigureTable.count, kRouteTable.count, &BlocksEnd);
    files::GameSave g;
    const files::Contents c = files::FindGameSave(format, data, size, &g, parentBytes, why);
    *blocks = g.data;
    *length = g.size;
    *parent = g.hasParent;
    switch (c) {
    case files::Contents::GameSave: return sh::Exportable::Yes;
    case files::Contents::WentPast: return sh::Exportable::WentPast;
    default: return sh::Exportable::Damaged;
    }
}

// The bytes the game would have written for the city in this file (out may be null: only whether it can be done).
sh::Exportable ExportFrom(const unsigned char *data, size_t size, std::vector<unsigned char> *out, std::string *why)
{
    const unsigned char *blocks = nullptr;
    size_t length = 0;
    bool hasParent = false;
    std::vector<unsigned char> parent;
    sh::Exportable r = GameBlocks(data, size, &blocks, &length, &hasParent, &parent, why);
    if (r != sh::Exportable::Yes) {
        return r;
    }
    if (!svx::IsOurs(data, size, kMark)) {
        *why = "not a file of ours";
        return sh::Exportable::Damaged;
    }
    const unsigned char *home = nullptr;
    size_t homeLength = 0;
    if (hasParent) {
        bool nested = false;
        r = GameBlocks(parent.data(), parent.size(), &home, &homeLength, &nested, nullptr, why);
        if (r == sh::Exportable::WentPast) {
            *why = "parent city: " + *why;
            return sh::Exportable::HomeWentPast;
        }
        if (r != sh::Exportable::Yes) {
            *why = "parent city: " + *why;
            return sh::Exportable::Damaged;
        }
        if (homeLength > kParentMost) {
            *why = "parent city's blocks " + std::to_string(homeLength) + " bytes, the game takes " +
                   std::to_string(kParentMost);
            return sh::Exportable::HomeTooLarge;
        }
    }
    else if (ColonyBlocks(blocks, length)) {
        // The game's own load of it would empty parent.dat (0x50e698), and the way back would have no city.
        *why = "a colony without its parent city";
        return sh::Exportable::HomeMissing;
    }
    if (out) {
        out->assign(blocks, blocks + length);
        if (home) {
            out->insert(out->end(), home, home + homeLength);
        }
    }
    return sh::Exportable::Yes;
}

// --- writing

// A save that was not written. Of the parent city nothing is said yet: it is written again before the next mission begins
// (SaveHomeAgain), and what the player can do depends on that mission (ParentNotRead).
void NotSaved(const char *path)
{
    if (!IsParent(path)) {
        notice::Post(notice::kGameNotSaved, true);
    }
}

// No try can save the city in memory before the game is started again.
bool SavesNothing()
{
    return !g_writable || (!core::diag::Enabled(g_feature) && g_larger &&
                           zeus::larger_tables::Ever() != zeus::larger_tables::Fit::Fits);
}

// The parent city could not be written and the next mission has begun (shown in the city). A colony: the game clears the
// city in memory next, only an earlier save has it. Else it is the city in memory: saved under a name of its own it is not
// lost, if anything can be saved.
void ParentNotSaved()
{
    if (ColonyIsNext()) {
        notice::Post(notice::kParentNotRead, true);
        return;
    }
    if (SavesNothing()) {
        notice::Post(notice::kGameNotSaved, true);
        return;
    }
    notice::Post(notice::kParentNotSaved, true);
    notice::Post(notice::kParentStayHere, true);
}

// The game's writer frees the paths of its 232 routes before it opens the file (0x50e340) and makes them again at its end
// (0x50e492): not when the file cannot be opened (0x50e3bf), and not when it is left halfway. A route without its path is
// read through a null pointer (0x599740), so then the writer is run once more, into the null device.
void RoutesAgainBody(void *game)
{
    (*static_cast<SaveWrite_fn *>(game))("NUL", 0);
}

void RoutesAgain(SaveWrite_fn game, const char *why)
{
    core::diag::Restore quiet;
    quiet.Set(kWarnings.ptr(), 0); // no "Game saved"
    const bool made = core::diag::Guarded(g_repairFeature, &RoutesAgainBody, &game, &quiet);
    quiet.Undo();
    core_log("larger saves: %s: %s", why,
             made ? "the game's save was run once more, into no file, to make the route paths again"
                  : "the game's save could not be run once more, the route paths may be missing");
}

// The game's own save, for when our writer is off.
int GameWrite(const char *path, int parent)
{
    const SaveWrite_fn game = Original(o_SaveWrite, kSaveWrite);
    const int wrote = game(path, parent);
    if (wrote != 0) {
        RoutesAgain(game, "the game could not open the file of its save");
    }
    return wrote;
}

struct WriteArgs {
    const char *path = "";
    int parent = 0;
    DWORD caller = 0;
    SaveWrite_fn game = nullptr;
    core::diag::Restore *undo = nullptr; // the game's values put back when the write is abandoned
    bool stays = false; // the city has or had more than the game's counts (or that is not known)
    int result = 1;
    bool inGame = false; // the game's own writer runs
    bool placed = false; // our file has its name; it was read back before that
    bool told = false; // the game showed its own message already
    std::string why;
};

bool WriteFail(WriteArgs *a, const std::string &why)
{
    a->why = why;
    return false;
}

bool WriteSteps(WriteArgs *a)
{
    if (rp::Failing(rp::Step::Fault)) {
        // A test of what follows a fault in here: the feature is switched off as by any other fault.
        *static_cast<volatile int *>(nullptr) = 1;
    }
    const bool parentFile = IsParent(a->path);
    const std::string target = OurName(a->path);
    const std::string part = target + ".part";
    rp::Patience patience; // of this save, all its steps together
    rp::ClearAway(part, &patience);

    // Each step's time, for the log (what a save costs beside the game's own writing of its blocks).
    double ms[5] = {}; // the game's blocks, reading them, checking and packing, building the file, the other file
    double at = rp::Now();
    auto lap = [&at](double *into) {
        const double now = rp::Now();
        *into = now - at;
        at = now;
    };

    // The game's 139 blocks, without the parent city and without its "Game saved".
    a->undo->Set(kWarnings.ptr(), 0);
    a->inGame = true;
    const int wrote = a->game(part.c_str(), 0);
    a->inGame = false;
    a->undo->Undo();
    lap(&ms[0]);
    std::vector<unsigned char> blocks;
    std::string why;
    const bool read = wrote == 0 && !rp::Failing(rp::Step::Part) &&
                      rp::ReadAll(part, kMostFile, &blocks, &why, &patience);
    DeleteFileA(part.c_str());
    lap(&ms[1]);
    if (wrote != 0) {
        a->told = true;
        return WriteFail(a, "the game could not write " + part);
    }
    if (!read) {
        return WriteFail(a, "part: " + (why.empty() ? std::string("made to fail") : why));
    }
    size_t end = 0;
    if (!BlocksEnd(blocks.data(), blocks.size(), &end, &why) || end != blocks.size()) {
        return WriteFail(a, "part: the game's blocks do not check out (" +
                                (why.empty() ? std::to_string(end) + " of " + std::to_string(blocks.size()) + " bytes"
                                             : why) +
                                ")");
    }

    svx::Header h;
    h.flags = a->stays ? svx::kStaysLarge : 0;
    h.limits[0] = kBuildingTable.Count();
    h.limits[1] = kFigureTable.Count();
    h.limits[2] = kRouteTable.Count();
    // The extra records are always packed with the faster compression: the game's own takes about a second on a city
    // past its counts, and the file reads back the same either way (the game's blocks keep the game's compression).
    const svx::Compress_fn compress = &core::save::autosave::FastImplode;
    std::vector<svx::Section> sections;
    sections.push_back(svx::Pack(svx::Kind::Blocks, 0, 0, 0, blocks.data(), blocks.size(), nullptr));
    uint32_t inUse[5] = {};
    for (size_t k = 0; k < 5; ++k) {
        const core::site::LimitTable &t = *kTables[k].t;
        inUse[k] = ExtraInUse(t);
        const unsigned char *first = At<const unsigned char>(t) + static_cast<size_t>(t.count) * t.size;
        for (uint32_t done = 0; done < inUse[k]; done += kSectionRecords) {
            const uint32_t n = inUse[k] - done < kSectionRecords ? inUse[k] - done : kSectionRecords;
            sections.push_back(svx::Pack(svx::Kind::Records, kTables[k].block, t.size, t.count + done,
                                         first + static_cast<size_t>(done) * t.size, static_cast<size_t>(n) * t.size,
                                         compress));
        }
    }
    auto highest = [](const core::site::LimitTable &t, uint32_t n) { return n ? t.count + n - 1 : 0; };
    h.highest[0] = highest(kBuildingTable, inUse[0]);
    h.highest[1] = highest(kFigureTable, inUse[2]);
    h.highest[2] = std::max(highest(kRouteTable, inUse[3]), highest(kRouteOwnerTable, inUse[4]));
    const std::string from = ParentFile();
    if (TakesParent(a->parent) && (g_parentStale || !rp::Exists(from))) {
        core_log("larger saves: a colony saved without its parent city: %s",
                 g_parentStale ? "the file there is another one's" : "there is no file of it");
        notice::Post(notice::kParentNotRead, true);
    }
    else if (TakesParent(a->parent)) {
        std::vector<unsigned char> parent;
        if (!rp::ReadAll(from, kMostFile, &parent, &why, &patience)) {
            return WriteFail(a, "parent city: " + why);
        }
        sections.push_back(svx::Pack(svx::Kind::Parent, 0, 0, 0, parent.data(), parent.size(), nullptr));
        h.flags |= svx::kHasParent;
    }
    lap(&ms[2]);
    const std::vector<unsigned char> file = svx::Build(kMark, h, sections);
    lap(&ms[3]);
    rp::Times wt;
    bool backup = false;
    if ((parentFile && !KeepBefore(target, &backup, &why, &patience)) ||
        !rp::Write(target, file, backup, &why, &wt, &patience)) {
        return WriteFail(a, why);
    }
    a->placed = true;
    if (parentFile) {
        g_parentStale = g_notParent = false;
    }
    at = rp::Now();
    std::string other = "none";
    if (parentFile) {
        RetireParent(kParentFile, target, &patience);
    }
    else if (target != a->path) {
        const bool player = a->caller == kPlayerSave;
        if (player || core::save::autosave::MayGo(a->path)) {
            other = rp::RemoveOther(a->path, player);
        }
        else if (rp::Exists(a->path)) {
            // Nothing else holds that city: it stays, the older of the two, until the next autosave has made its copy.
            // (Not into the Recycle Bin: Windows may handle messages meanwhile, in the middle of a save the player did not ask for.)
            other = "kept (there is no copy of it)";
        }
        if (rp::Exists(a->path) && !files::MakeNewer(target, a->path)) {
            other += "; it is the later of the two and may be read instead";
        }
    }
    lap(&ms[4]);
    const double ours = ms[1] + ms[2] + ms[3] + wt.write + wt.flush + wt.readBack + wt.replace + ms[4];
    core_log("larger saves: times (ms) for \"%s\": the game's blocks %.1f; ours %.1f: reading them %.1f, checking and "
             "packing %.1f, building %.1f, writing %.1f, flushing %.1f, reading back %.1f, putting in place %.1f, the "
             "other file %.1f",
             target.c_str(), ms[0], ours, ms[1], ms[2], ms[3], wt.write, wt.flush, wt.readBack, wt.replace, ms[4]);
    core_log("larger saves: \"%s\" saved (%lu bytes, %u sections; extra records in use: buildings %u, building list "
             "%u, figures %u, routes %u, route owners %u; highest numbers %lu, %lu, %lu%s%s); \"%s\": %s",
             target.c_str(), static_cast<unsigned long>(file.size()), static_cast<unsigned>(sections.size()), inUse[0],
             inUse[1], inUse[2], inUse[3], inUse[4], static_cast<unsigned long>(h.highest[0]),
             static_cast<unsigned long>(h.highest[1]), static_cast<unsigned long>(h.highest[2]),
             (h.flags & svx::kHasParent) ? "; with the parent city" : "",
             a->stays ? "; marked as past the game's counts" : "", a->path, other.c_str());
    Function<Warning_fn>(kWarningShow)(kGameSaved, 0, 0);
    a->result = 0;
    return true;
}

void WriteBody(void *p)
{
    WriteArgs *a = static_cast<WriteArgs *>(p);
    if (!WriteSteps(a)) {
        a->result = 1;
    }
}

// --- reading

// LimitsOff: the larger tables are not there in this run. DiskFull: a file the reading writes first could not be
// written. InUse: the file could not be opened or read. Restart: our reader is off in this run.
enum class Refusal { None, LimitsOff, Newer, Damaged, DiskFull, InUse, Restart };

const core::lang::Str &RefusalText(Refusal r)
{
    switch (r) {
    case Refusal::LimitsOff: return notice::kSaveNeedsLargerLimits;
    case Refusal::Newer: return notice::kSaveFromNewerVersion;
    case Refusal::DiskFull: return notice::kSaveDiskFull;
    case Refusal::InUse: return notice::kSaveInUse;
    case Refusal::Restart: return notice::kSaveRestart;
    default: return notice::kSaveDamaged;
    }
}

struct LoadArgs {
    std::string path; // the file read (after the choice between the game's own and ours)
    std::string chosen; // the player's choice for this load (files::Pick)
    bool ours = false;
    bool home = false; // the parent city's file, whichever of the two: held until the game has read it
    rp::Held held;
    Refusal refusal = Refusal::None;
    std::string why;
    std::vector<unsigned char> data;
    svx::File file;
    std::vector<unsigned char> parent;
    bool hasParent = false, parentCut = false; // parentCut: the game had cut it when this colony was read
    std::string parentUnread; // cut, and this file may have all of it, but cannot be read now
};

const core::site::LimitTable *TableOf(uint32_t block)
{
    for (const Table &t : kTables) {
        if (t.block == block) {
            return t.t;
        }
    }
    return nullptr;
}

Refusal Refuse(LoadArgs *a, Refusal r, const std::string &why)
{
    a->refusal = r;
    a->why = why;
    return r;
}

// The home city is read once, when the colony is won, and nobody can ask for it again: a file in use is waited for, before
// its format is looked at. (A save that the player chose can be chosen again.)
Refusal HoldHome(LoadArgs *a)
{
    rp::Patience patience;
    std::string why;
    const bool held = !rp::Exists(a->path) ||
                      patience.Try([&] { return a->held.Open(a->path, false, &why) == rp::Held::State::Open; });
    if (patience.Waited() > 0) {
        core_log("larger saves: \"%s\" was in use by another program: waited %.0f ms", a->path.c_str(), patience.Waited());
    }
    return held ? Refusal::None : Refuse(a, Refusal::InUse, why);
}

// Everything checked and unpacked; nothing of the game touched.
Refusal Prepare(LoadArgs *a)
{
    std::string why;
    if (!rp::ReadAll(a->path, kMostFile, &a->data, &why)) {
        return Refuse(a, Refusal::InUse, why);
    }
    switch (svx::Parse(a->data.data(), a->data.size(), kMark, &a->file, &why)) {
    case svx::Check::Ok: break;
    case svx::Check::Newer: return Refuse(a, Refusal::Newer, why);
    default: return Refuse(a, Refusal::Damaged, why);
    }
    // A city that ever had more than the game's counts may still name such a number somewhere: never into tables of
    // the game's own size, even when its highest numbers in use are within them.
    if (!g_larger && (a->file.header.flags & svx::kStaysLarge)) {
        return Refuse(a, Refusal::LimitsOff, "the city had more than the game's counts; the larger tables are off");
    }
    g_pending.stays = (a->file.header.flags & svx::kStaysLarge) != 0;
    const uint32_t counts[3] = {kBuildingTable.Count(), kFigureTable.Count(), kRouteTable.Count()};
    for (int i = 0; i < 3; ++i) {
        if (a->file.header.highest[i] >= counts[i]) {
            // More than the larger tables hold: written by a version with larger ones.
            return Refuse(a, g_larger ? Refusal::Newer : Refusal::LimitsOff,
                          "highest number " + std::to_string(a->file.header.highest[i]) + " of kind " +
                              std::to_string(i) + ", the table has " + std::to_string(counts[i]));
        }
    }
    int blocks = 0;
    g_pending.records.clear();
    g_pending.unpacked.clear();
    for (const svx::SectionView &s : a->file.sections) {
        if (s.kind == svx::Kind::Blocks) {
            ++blocks;
            size_t end = 0;
            if (s.packing != svx::Packing::Raw || !BlocksEnd(s.data, s.size, &end, &why) ||
                end != s.size) {
                return Refuse(a, Refusal::Damaged, "the game's blocks do not check out (" + why + ")");
            }
        }
        else if (s.kind == svx::Kind::Parent) {
            if (!svx::Unpack(s, &a->parent, &why)) {
                return Refuse(a, Refusal::Damaged, "parent city: " + why);
            }
            a->hasParent = true;
            a->parentCut = CutByTheGame(a->parent);
            rp::Patience patience;
            Rest rest = a->parentCut ? WholeOf(a->parent.data(), &patience) : Rest{};
            a->parentUnread = rest.unread;
            if (!rest.file.empty()) {
                core_log("larger saves: \"%s\": the game had cut the parent city of this colony; \"%s\" has all of it",
                         a->path.c_str(), rest.file.c_str());
                a->parent.swap(rest.data);
                a->parentCut = false;
            }
        }
        else if (s.kind == svx::Kind::Records) {
            const core::site::LimitTable *t = TableOf(s.table);
            const uint64_t n = s.recordSize ? s.unpacked / s.recordSize : 0;
            if (!t || s.recordSize != t->size || s.first < t->count || s.first + n > t->Count()) {
                return Refuse(a, !t ? Refusal::Damaged : g_larger ? Refusal::Newer : Refusal::LimitsOff,
                              "records of block " + std::to_string(s.table) + " from " + std::to_string(s.first) +
                                  " do not fit");
            }
            std::vector<unsigned char> u;
            if (!svx::Unpack(s, &u, &why)) {
                return Refuse(a, Refusal::Damaged, why);
            }
            g_pending.records.push_back(s);
            g_pending.unpacked.push_back(std::move(u));
        }
        // Other kinds: from a newer writer that this one may read (its oldest reader says so); left out.
    }
    if (blocks != 1) {
        return Refuse(a, Refusal::Damaged, std::to_string(blocks) + " sections of the game's blocks");
    }
    return Refusal::None;
}

void PrepareBody(void *p)
{
    LoadArgs *a = static_cast<LoadArgs *>(p);
    if (g_faultForTest) {
        *static_cast<volatile int *>(nullptr) = 1;
    }
    a->home = IsParent(a->path.c_str());
    const std::string path = a->home ? ParentFile() : files::Pick(a->path, a->chosen, kSaveNames);
    a->path = path;
    if (a->home && HoldHome(a) != Refusal::None) {
        return;
    }
    a->ours = MayBeOurs(path);
    if (a->ours) {
        Prepare(a);
    }
}

// What ReadSave gives out of the game's blocks (left out where a block is not as the game writes it).
void TakeBlocks(const unsigned char *data, size_t size, Blocks *out)
{
    std::vector<unsigned char> block;
    OneBlock(data, size, kScenarioBlock, kScenarioSize, &out->scenario);
    if (OneBlock(data, size, kFinanceBlock, kFinanceSize, &block)) {
        std::memcpy(&out->money, block.data() + kMoneyAt, sizeof(out->money));
    }
    if (OneBlock(data, size, kYearBlock, sizeof(out->year), &block)) {
        std::memcpy(&out->year, block.data(), sizeof(out->year));
    }
    if (out->scenario.size() != kScenarioSize) {
        out->scenario.clear();
        if (!out->refusal) {
            out->refusal = &notice::kSaveDamaged;
        }
    }
}

void AfterBlocksBody(void *)
{
    // A city saved as having had more than the game's counts goes on as one; any other was cleared by the load. First: a
    // fault below must not let it go for one of the game's size, which the game's own save would then cut short.
    if (g_pending.stays) {
        zeus::larger_tables::MarkLarger();
    }
    for (size_t i = 0; i < g_pending.records.size(); ++i) {
        const svx::SectionView &s = g_pending.records[i];
        const core::site::LimitTable *t = TableOf(s.table);
        std::memcpy(At<unsigned char>(*t) + static_cast<size_t>(s.first) * t->size, g_pending.unpacked[i].data(),
                    g_pending.unpacked[i].size());
    }
    // The highest figure number (0xdbb83c) is left as the game leaves it: it is not in the save, and city_loaded_setup
    // looks for it from the value before the load downwards (0 in a game just started, so -1 after the load). Raising
    // it to the file's would make the loops bounded by it (0x4118a0, 0x4118e0) reach figures they do not reach when
    // the game reads the same city from its own save.
}

// HoldRefusal: asked for the next read; holding during that read; what it left.
bool g_holdNext = false, g_holding = false, g_refused = false;
RefusedSave g_refusal;
// The command line's file (cmdline_file): game_frame passes this very buffer to save_game_load (0x5136f3), once.
constexpr DWORD kStartFile = 0x160ab24;
bool g_startRefused = false;
RefusedSave g_startRefusal;

// Why a save was not read: kept for who asked for the read, else a notice.
void TellRefusal(const std::string &path, const core::lang::Str &why)
{
    if (g_holding) {
        g_refused = true;
        g_refusal.path = path;
        g_refusal.why = &why;
        return;
    }
    notice::Post(why, true);
}

int Refused(const LoadArgs &a)
{
    core_log("larger saves: \"%s\" not read: %s; the city is as it was", a.path.c_str(), a.why.c_str());
    TellRefusal(a.path, RefusalText(a.refusal));
    return 1;
}

// Whether parent.dat is the parent city at the end of the colony's save the game has just read: the game does not check
// that it could open or write it. A save of another version than BlocksEnd knows: taken as written.
bool ParentTaken(const std::string &save)
{
    std::vector<unsigned char> all, home;
    std::string why;
    size_t end = 0;
    if (!rp::ReadAll(save, kMostFile, &all, &why) || !BlocksEnd(all.data(), all.size(), &end, &why)) {
        return true;
    }
    const size_t length = std::min(all.size() - end, kParentMost);
    return length > 0 && rp::ReadAll(kParentFile, kMostFile, &home, &why) && home.size() == length &&
           std::memcmp(home.data(), all.data() + end, length) == 0;
}

// Of a colony, the parent city in the game's own save of it. The game appends what parent.dat holds to each save of a colony,
// at most kParentMost bytes, and writes it back over parent.dat when it reads one.
struct CarriedHome {
    bool good = true; // false: damaged. The colony is good, only that part must not be taken.
    bool cut = false; // the game has cut it: read as it is, and the player told, unless a file has all of it
    Rest rest; // of a cut one: that file is the parent city
    std::vector<unsigned char> keep; // parent.dat when it is another whole one, too large for a colony's save
    std::string unread; // a file that may have all of it, or be such another one, and cannot be read now
    rp::Patience patience; // for all that this load does with these files
};

// What the game would read of a damaged save of its own is a part of a city, without a word, and its autosaves then
// push the good ones out: so every block is unpacked before the game clears the city it has.
struct GameSaveCheck {
    std::string path;
    Refusal refusal = Refusal::None;
    std::string why, homeWhy; // homeWhy: of a colony, why its parent city is not read
    CarriedHome home;
    double ms = 0;
};

void CheckGamesBody(void *p)
{
    GameSaveCheck &c = *static_cast<GameSaveCheck *>(p);
    CarriedHome &home = c.home;
    const double start = rp::Now();
    if (g_checkFaultForTest) {
        *static_cast<volatile int *>(nullptr) = 1;
    }
    std::vector<unsigned char> d;
    if (rp::LongerThan(c.path, kMostGameSave)) {
        c.refusal = Refusal::Damaged;
        c.why = "far longer than any save of the game";
    }
    else if (!rp::ReadAll(c.path, kMostGameSave, &d, &c.why)) {
        c.refusal = Refusal::InUse;
    }
    else if (!Unpacks(d.data(), d.size(), &c.homeWhy, &c.why, &home.cut)) {
        c.refusal = Refusal::Damaged;
    }
    else {
        home.good = c.homeWhy.empty();
        uint32_t version = 0;
        std::memcpy(&version, d.data(), sizeof(version));
        // (The blocks of the older versions are not known: taken for a colony.)
        const bool large = home.cut || rp::LongerThan(kParentFile, kParentMost);
        if (large && home.good && (version != 321 || ColonyBlocks(d.data(), d.size()))) {
            if (home.cut) {
                home.rest = WholeOf(d.data() + d.size() - kParentMost, &home.patience);
                home.unread = home.rest.unread;
            }
            // Too large for its own colony's save, which is not this one: the only copy of it, maybe.
            if (home.rest.file != kParentFile) {
                std::vector<unsigned char> there;
                const Large is = LargeCity(kParentFile, &there, &home.patience);
                if (is == Large::Unknown) {
                    home.unread = kParentFile;
                }
                else if (is == Large::Whole) {
                    home.keep.swap(there);
                }
            }
        }
    }
    c.ms = rp::Now() - start;
}

Refusal CheckGames(const std::string &path, CarriedHome *home, std::string *why)
{
    *home = CarriedHome{};
    const bool save = files::EndsWith(path, kSaveNames.game) || files::EndsWith(path, kSaveNames.ours);
    if (!save || !core::diag::Enabled(g_checkFeature) || !rp::Exists(path)) {
        return Refusal::None;
    }
    GameSaveCheck c;
    c.path = path;
    if (!core::diag::Guarded(g_checkFeature, &CheckGamesBody, &c)) {
        return Refusal::None; // the game's to read, as it was before
    }
    if (c.refusal == Refusal::None) {
        core_log("larger saves: \"%s\", the game's own save, unpacks (checked in %.1f ms)%s%s", path.c_str(), c.ms,
                 c.homeWhy.empty() ? "" : "; its parent city does not: ", c.homeWhy.c_str());
        *home = std::move(c.home);
    }
    *why = c.why;
    return c.refusal;
}

// The parent city of the colony just read is only a part of one: the way back leads to a city with wrong land and gods. Said at
// each load, so that it is known before the colony is played to its end.
void TellParentCut()
{
    notice::Post(notice::kParentIncomplete, true);
    notice::Post(notice::kParentLoadEarlier, true);
}

// parent.dat holds d, a whole city too large for its colony's save, and is about to be replaced: a copy of it beside it,
// not over another one like it. False: none could be made.
bool KeepLarge(const std::vector<unsigned char> &d, rp::Patience *patience, std::string *why)
{
    const std::string dat = kParentFile;
    std::vector<std::string> names;
    for (const char *tail : kKeptTails) {
        std::vector<unsigned char> kept;
        const Large is = LargeCity(dat + tail, &kept, patience);
        if (is == Large::Whole && kept == d) {
            return true;
        }
        if (is == Large::No) {
            names.push_back(dat + tail);
        }
    }
    if (names.empty()) {
        names.push_back(dat + kKeptTails[std::size(kKeptTails) - 1]);
    }
    for (const std::string &name : names) {
        if (rp::Write(name, d, false, why, nullptr, patience)) {
            core_log("larger saves: \"%s\" is another whole city, too large for a colony's save: copied to \"%s\"", dat.c_str(),
                     name.c_str());
            return true;
        }
    }
    return false;
}

// Before the game reads a colony's save of its own with the parent city: another whole one in parent.dat has a copy, and
// the whole one of a cut one is parent.dat. Not None: that could not be done, or a file that matters cannot be read now.
// Then nothing is read: the city in memory stays, and the save read again later finds everything. The colony without its parent
// city would be saved without it, over the save that has it.
Refusal HomeReady(CarriedHome *home, std::string *why)
{
    if (!home->unread.empty()) {
        *why = "\"" + home->unread + "\" may be the only file with all of a parent city, and cannot be read now";
        return Refusal::InUse;
    }
    const auto notWritten = [&] {
        return home->patience.Waited() > 0 ? Refusal::InUse : Refusal::DiskFull;
    };
    if (!home->keep.empty() && !KeepLarge(home->keep, &home->patience, why)) {
        *why = "parent.dat is another whole parent city, and no copy of it can be made: " + *why;
        return notWritten();
    }
    const Rest &rest = home->rest;
    if (rest.file.empty() || rest.file == kParentFile) {
        return Refusal::None;
    }
    if (!rp::Write(kParentFile, rest.data, false, why, nullptr, &home->patience)) {
        *why = "\"" + rest.file + "\" has the whole parent city, but cannot be put back: " + *why;
        return notWritten();
    }
    g_parentStale = true; // of the colony still to be read, not of the city in memory
    core_log("larger saves: \"%s\" is \"%s\" again: the whole parent city", rest.file.c_str(), kParentFile);
    return Refusal::None;
}

// The game's own load, of a file of its own. Of a colony (parent set) it writes the end of the file as parent.dat
// itself (0x50e698), so ours, of whatever was played before, is not the parent city any more. It returns 0 once it has
// opened the file.
// home: the parent city in it. Not given to the game when it is damaged, or when parent.dat has all of it.
int GameLoad(const char *path, int parent, CarriedHome *home, const char *of = nullptr)
{
    const bool asked = (parent & 0xff) != 0, whole = asked && !home->rest.file.empty();
    if (asked && home->good) {
        LoadArgs a;
        a.path = of ? of : path; // of: the file that this one is a copy of
        a.refusal = HomeReady(home, &a.why);
        if (a.refusal != Refusal::None) {
            return Refused(a);
        }
    }
    const bool takes = asked && home->good && !whole;
    const int r = Original(o_SaveLoad, kSaveLoad)(path, takes ? parent : 0);
    if (r != 0 && !IsParent(path) && rp::Exists(path)) {
        core_log("larger saves: \"%s\": the game could not open it, and has emptied some of its map already", path);
        TellRefusal(of ? of : path, notice::kSaveInUse);
    }
    if (r != 0 || !asked) {
        return r;
    }
    g_parentStale = g_notParent = false;
    if (Colony()) {
        if (whole || (takes && ParentTaken(path))) {
            RetireParent(OurParentFile(), kParentFile, &home->patience);
            if (home->cut) {
                core_log("larger saves: \"%s\": the game has cut the parent city of this colony at %u bytes; %s", path,
                         static_cast<unsigned>(kParentMost),
                         whole ? (home->rest.file + " has all of it and is not written over").c_str() : "no file has the rest");
            }
            if (home->cut && !whole) {
                TellParentCut();
            }
        }
        else {
            g_parentStale = true;
            core_log("larger saves: \"%s\": the parent city of this colony is not in parent.dat", path);
            notice::Post(notice::kParentNotRead, true);
        }
    }
    return r;
}

// Without our reader (off after a fault, or a fault while it decided): a file of ours must still not reach the game, nor
// the other file of its name in its place, which is another city (files::Pick).
// Of the parent city it is the file that counts, not the name the game asks for: an older parent.dat, or none at all,
// is another city or an empty one.
int LoadWithoutUs(const char *path, int parent, const std::string &chosen, const char *why)
{
    const std::string file = path && IsParent(path) ? ParentFile() : files::Pick(path ? path : "", chosen, kSaveNames);
    if (MayBeOurs(file) || Unclear(file) || (IsStandIn(file) && rp::Exists(file))) {
        LoadArgs a;
        a.path = file;
        a.refusal = Refusal::Restart;
        a.why = why;
        return Refused(a);
    }
    CarriedHome home;
    if (path && !IsParent(path)) {
        LoadArgs a;
        a.path = file;
        a.refusal = CheckGames(file, &home, &a.why);
        if (a.refusal != Refusal::None) {
            return Refused(a);
        }
    }
    return GameLoad(file.c_str(), parent, &home);
}

// The game's own save under a name that stands for it: the game reads a copy.
int LoadCopy(LoadArgs *a, int parent, CarriedHome *home)
{
    const std::string part = a->path + ".part";
    bool read = false;
    if (!rp::Copy(a->path, part, kMostFile, &read, &a->why)) {
        a->refusal = read ? Refusal::DiskFull : Refusal::InUse;
        return Refused(*a);
    }
    const int r = GameLoad(part.c_str(), parent, home, a->path.c_str());
    DeleteFileA(part.c_str());
    core_log("larger saves: \"%s\" given to the game as a copy (it returned %d)", a->path.c_str(), r);
    return r;
}

int Load(const char *path, int parent)
{
    LoadArgs a;
    const std::string chosen = std::exchange(g_chosen, std::string()); // for this load only, whatever comes of it
    g_pending = Pending{}; // what a load that ended in an error left is not this city's
    if (!g_reads) {
        return LoadWithoutUs(path, parent, chosen, "a hook that reading .svx files needs is missing");
    }
    if (!core::diag::Enabled(g_feature)) {
        return LoadWithoutUs(path, parent, chosen, "reading .svx files is off after a fault");
    }
    a.path = path ? path : "";
    a.chosen = chosen;
    if (!core::diag::Guarded(g_feature, &PrepareBody, &a)) {
        g_pending = Pending{};
        return LoadWithoutUs(path, parent, chosen, "a fault while checking it");
    }
    if (Unclear(a.path)) { // whichever file it is, it may not be the player's
        a.refusal = Refusal::Restart;
        a.why = "its name for the game is not that of one file only";
        return Refused(a);
    }
    if (a.home && a.refusal != Refusal::None) {
        return Refused(a);
    }
    if (!a.ours) {
        // Not the parent city: the game itself cuts that file short, at 500,000 bytes.
        CarriedHome home;
        if (!a.home) {
            a.refusal = CheckGames(a.path, &home, &a.why);
            if (a.refusal != Refusal::None) {
                return Refused(a);
            }
        }
        return IsStandIn(a.path) && rp::Exists(a.path) ? LoadCopy(&a, parent, &home)
                                                        : GameLoad(a.path.c_str(), parent, &home);
    }
    if (a.refusal == Refusal::None && (parent & 0xff) != 0 && !a.parentUnread.empty()) {
        g_pending = Pending{};
        Refuse(&a, Refusal::InUse, "\"" + a.parentUnread + "\" may have all of its parent city, and cannot be read now");
    }
    if (a.refusal != Refusal::None) {
        return Refused(a);
    }
    // The game's blocks as a file of their own for the game's reader.
    const std::string part = a.path + ".part";
    std::vector<unsigned char> blocks;
    for (const svx::SectionView &s : a.file.sections) {
        if (s.kind == svx::Kind::Blocks) {
            blocks.assign(s.data, s.data + s.size);
        }
    }
    std::string why;
    rp::Patience patience;
    if (!rp::Write(part, blocks, false, &why, nullptr, &patience)) {
        a.refusal = Refusal::DiskFull;
        a.why = "cannot write " + part + ": " + why;
        return Refused(a);
    }
    // The home city, as its own file: the game tries once, and has emptied the map by then.
    rp::Held held;
    if (a.home && !patience.Try([&] { return held.Open(part, false, &why) == rp::Held::State::Open; })) {
        DeleteFileA(part.c_str());
        a.refusal = Refusal::InUse;
        a.why = "cannot open " + part + ": " + why;
        return Refused(a);
    }
    // A colony's parent city goes first: when it cannot be written, nothing is read. A colony with the parent city of
    // whatever was played before would lose its own at the next save.
    std::string parentWritten = "no parent city";
    if ((parent & 0xff) != 0 && a.hasParent) {
        const std::string target = OurParentFile();
        bool backup = false;
        const bool readable = KeepBefore(target, &backup, &why, &patience);
        if (!readable || !rp::Write(target, a.parent, backup, &why, nullptr, &patience)) {
            DeleteFileA(part.c_str());
            g_pending = Pending{};
            a.refusal = readable ? Refusal::DiskFull : Refusal::InUse;
            a.why = "its parent city cannot be written: " + why;
            return Refused(a);
        }
        RetireParent(kParentFile, target, &patience);
        parentWritten = target + " written";
        g_parentStale = true; // of the colony still to be read, not of the city in memory
    }
    g_pending.active = true;
    g_pending.done = false;
    const int r = Original(o_SaveLoad, kSaveLoad)(part.c_str(), 0);
    held.Close();
    DeleteFileA(part.c_str());
    const bool done = g_pending.done;
    g_pending = Pending{};
    if (!done) {
        core_log("larger saves: \"%s\": the game did not read its blocks (it returned %d)", a.path.c_str(), r);
        TellRefusal(a.path, r != 0 ? notice::kSaveInUse : notice::kSaveDamaged); // some of its map is emptied already
        return r != 0 ? r : 1;
    }
    if ((parent & 0xff) != 0) {
        // Another adventure's parent city is never this colony's.
        g_parentStale = Colony() && !a.hasParent;
        g_notParent = false;
        if (Colony() && a.parentCut) {
            core_log("larger saves: \"%s\": the parent city of this colony is one that the game had cut", a.path.c_str());
            TellParentCut();
        }
    }
    core_log("larger saves: \"%s\" read (extra records: %u sections; highest numbers %lu, %lu, %lu); %s",
             a.path.c_str(), static_cast<unsigned>(a.file.sections.size()),
             static_cast<unsigned long>(a.file.header.highest[0]), static_cast<unsigned long>(a.file.header.highest[1]),
             static_cast<unsigned long>(a.file.header.highest[2]), parentWritten.c_str());
    return r;
}

int __cdecl SaveLoad_detour(const char *path, int parent)
{
    g_holding = false; // also what a read that ended in an error left
    if (!path || !IsParent(path)) {
        ForgetHome();
        const bool start = path == At<char>(kStartFile);
        g_holding = std::exchange(g_holdNext, false) || start;
        if (start) {
            g_refused = false;
        }
        const int r = Load(path, parent);
        g_holding = false;
        if (start && g_refused) {
            g_refused = false;
            g_startRefused = true;
            g_startRefusal = std::exchange(g_refusal, RefusedSave{});
        }
        return r;
    }
    // When the parent city is not read, the city in memory stays (the game looks at no result): it is the parent city
    // itself when that has just been won, and not when the colony has.
    const bool colony = Colony();
    if (g_parentStale) {
        core_log("larger saves: the parent city is not read: \"%s\" is not the one of this adventure",
                 ParentFile().c_str());
        if (colony) {
            notice::Post(notice::kParentNotRead, true);
        }
        else {
            ParentNotSaved();
        }
        g_notParent = g_notParent || colony;
        return 1;
    }
    g_recordsFault = false;
    const int r = Load(path, parent);
    g_notParent = r == 0 ? g_recordsFault : g_notParent || colony;
    return r;
}

int __cdecl Exists_either(const char *path)
{
    return files::ExistsEither(path, Function<files::Exists_fn>(kFileExists), kSaveNames);
}

// The two calls of the command line. Without our reader (a hook missing, or off after a fault) only the game's own
// answer: a file it cannot read is left out, as a file that is not there is.
bool StartTakesOurs()
{
    return g_reads && core::diag::Enabled(g_feature);
}

struct StartExists {
    const char *path;
    int there = 0;
};

void StartExistsBody(void *p)
{
    StartExists *s = static_cast<StartExists *>(p);
    const std::string ours = SvxName(s->path);
    s->there = files::EndsWith(ours, files::kSave) && rp::Exists(ours) ? 1 : 0;
}

int __cdecl Start_exists(const char *path)
{
    const int there = Function<files::Exists_fn>(kFileExists)(path);
    StartExists s{path};
    if (there != 0 || !StartTakesOurs() || !core::diag::Guarded(g_feature, &StartExistsBody, &s)) {
        return there;
    }
    return s.there;
}

int __cdecl Start_extension(const char *extension, const char *wanted)
{
    return StartTakesOurs() ? files::CompareEither(extension, wanted, kSaveNames) : _stricmp(extension, wanted);
}

void *__cdecl Open_either(const char *path, const char *mode)
{
    // The game's own FILE, also of ours: it closes it itself (0x401a25).
    return files::OpenEither(path, mode, Function<files::Open_fn>(kFopen), kSaveNames);
}

std::string PlayerFolder()
{
    std::string name;
    for (int i = 0; i < 64 && kPlayerName.ptr()[i] != 0; ++i) {
        name += kPlayerName.ptr()[i];
    }
    return "save\\" + name + "\\";
}

void AdventureFinalBody(void *)
{
    if (*kAnySaves == 0 && files::AnyWith(PlayerFolder(), files::kSave)) {
        *kAnySaves = 1;
    }
}

void __cdecl AdventureFinal_detour()
{
    Original(o_AdventureFinal, kAdventureFinal)();
    ForgetHome(); // no mission follows; the same adventure may be started again
    // The game looked for "*.sav" only; a player whose saves are all ours has saves too. Also while our reader is off: the
    // load window then says why they are not read.
    if (g_loads && core::diag::Enabled(g_menuFeature)) {
        core::diag::Guarded(g_menuFeature, &AdventureFinalBody, nullptr);
    }
}

// The files of ours in a player's folder that is being deleted: as the game deletes its "*.sav" there (for good, the
// player having said so), so that the folder can go.
void RemoveOursBody(void *p)
{
    const std::string folder = static_cast<const char *>(p);
    // Also what is left of the game's own: those whose names it could not have.
    const files::Removed r = files::RemoveOurs(folder, {".svx", ".svx.tmp", ".svx.part", ".svx.part.tmp", ".sav",
                                                        ".sav.tmp", ".sav.part", ".sav.part.tmp", ".svc", ".svc.tmp"});
    if (!r.deleted && !r.kept) {
        return;
    }
    core_log("larger saves: the player's folder \"%s\" is deleted: %d file(s) the game left deleted%s", folder.c_str(),
             r.deleted, r.kept ? ", some could not be" : "");
}

BOOL __stdcall RemoveFolder_also_ours(const char *folder)
{
    if (folder && core::diag::Enabled(g_feature)) {
        core::diag::Guarded(g_feature, &RemoveOursBody, const_cast<char *>(folder));
    }
    return RemoveDirectoryA(folder);
}

// The parent city written by the game itself (our writer is off after a fault), beside the one there is and checked
// before it takes its place: the game empties the file first and does not check what it wrote.
int GameParentSave()
{
    const std::string part = std::string(kParentFile) + ".part";
    rp::Patience patience;
    rp::ClearAway(part, &patience);
    const int written = GameWrite(part.c_str(), 0);
    std::string why = "the game could not write " + part;
    std::vector<unsigned char> bytes;
    size_t end = 0;
    bool ok = written == 0 && rp::ReadAll(part, kMostFile, &bytes, &why, &patience) &&
              BlocksEnd(bytes.data(), bytes.size(), &end, &why);
    if (ok && end != bytes.size()) {
        why = "the game's blocks do not end with the file";
        ok = false;
    }
    bool backup = false;
    ok = ok && KeepBefore(kParentFile, &backup, &why, &patience);
    if (ok && backup && rp::Exists(kParentFile)) {
        ok = rp::KeepCopy(kParentFile, &patience, &why);
    }
    if (ok && !patience.Try([&] {
            return MoveFileExA(part.c_str(), kParentFile, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
        })) {
        why = "it cannot take its place (error " + std::to_string(GetLastError()) + ")";
        ok = false;
    }
    if (!ok) {
        DeleteFileA(part.c_str());
        core_log("larger saves: the parent city was not saved by the game: %s; the one there was stays", why.c_str());
        return 1;
    }
    RetireParent(OurParentFile(), kParentFile, &patience);
    g_parentStale = g_notParent = false;
    return 0;
}

// Writing a save when our writer is off after a fault: the game's own save for a city that always fitted the game's
// counts (and not a colony whose parent city the game cannot append whole from parent.dat); else nothing.
bool GameTakesParent()
{
    WIN32_FILE_ATTRIBUTE_DATA a{};
    return !g_parentStale && !ParentIsOurs() && GetFileAttributesExA(kParentFile, GetFileExInfoStandard, &a) &&
           a.nFileSizeHigh == 0 && a.nFileSizeLow <= kParentMost;
}

int GameSave(const char *path, int parent, zeus::larger_tables::Fit ever)
{
    if (path && IsStandIn(path)) { // the game would write a file of that name
        core_log("larger tables: \"%s\" was not saved: our writer is off after a fault, and the game cannot write a file of "
                 "that file's own name", path);
        NotSaved(path);
        return 1;
    }
    if (ever == zeus::larger_tables::Fit::Fits && (!TakesParent(parent) || GameTakesParent())) {
        const double start = rp::Now();
        const bool home = path && IsParent(path);
        const int written = home ? GameParentSave() : GameWrite(path, parent);
        if (written == 0) {
            core_log("larger tables: \"%s\" saved (the game's own save; %.1f ms; our writer is off after a fault%s)",
                     path ? path : "", rp::Now() - start, home ? "" : ", a file of ours of that name stays");
        }
        return written;
    }
    core_log("larger tables: \"%s\" was not saved: our writer is off after a fault and the city %s; a file of that "
             "name stays as it was",
             path ? path : "",
             ever == zeus::larger_tables::Fit::Fits ? "is a colony whose parent city the game would not save whole with it"
                                                    : "had more than the game's counts (or that is not known)");
    NotSaved(path ? path : "");
    return 1;
}

std::string AdventureName()
{
    constexpr size_t kRoom = 260;
    const char *name = At<char>(kAdventure);
    return std::string(name, strnlen(name, kRoom));
}

int SaveAny(const char *path, int parent, DWORD caller)
{
    if (!g_writable) {
        core_log("larger tables: \"%s\" was not saved: a hook the larger tables need is missing in this run",
                 path ? path : "");
        NotSaved(path ? path : "");
        return 1;
    }
    const zeus::larger_tables::Fit ever = g_larger ? zeus::larger_tables::Ever() : zeus::larger_tables::Fit::Fits;
    if (!core::diag::Enabled(g_feature)) {
        return GameSave(path, parent, ever);
    }
    // A fault while writing reports this save as not saved (the game's own save_game_write may have been halfway);
    // the saves after it take the path above.
    return Write(path, parent, caller, Original(o_SaveWrite, kSaveWrite), ever != zeus::larger_tables::Fit::Fits);
}

int Save(const char *path, int parent, DWORD caller)
{
    if (!path || !IsParent(path)) {
        return SaveAny(path, parent, caller);
    }
    if (g_notParent && *kMission != 1) { // the first mission of an adventure is a new city's
        // The parent city's file stays as it was before the colony.
        core_log("larger saves: the parent city was not read, so the city in memory is not written as \"%s\": \"%s\" "
                 "stays as it was",
                 path, ParentFile().c_str());
        notice::Post(notice::kParentNotRead, true);
        return 1;
    }
    const int r = SaveAny(path, parent, caller);
    ForgetHome();
    if (r != 0) {
        g_parentStale = true; // the file there is of an earlier mission or another adventure
        g_notParent = false;
        g_unsavedHome.is = true;
        g_unsavedHome.adventure = AdventureName();
        g_unsavedHome.mission = *kMission;
    }
    return r;
}

int __cdecl SaveWrite_detour(const char *path, int parent)
{
    return Save(path, parent, GameAddress(__builtin_return_address(0)));
}

bool PatchCall(const Site &s, const void *target)
{
    BYTE code[5] = {0xe8, 0, 0, 0, 0};
    BYTE *at = Function<BYTE *>(s);
    const DWORD rel = reinterpret_cast<DWORD>(target) - reinterpret_cast<DWORD>(at + 5);
    std::memcpy(code + 1, &rel, 4);
    return core::site::PatchCode(reinterpret_cast<DWORD>(at), code, sizeof(code));
}

} // namespace
} // namespace zeus::save_svx

extern "C" {
void *g_zeusAfterBlocks = nullptr;

__attribute__((used)) void zeus_svx_after_blocks(void)
{
    namespace z = zeus::save_svx;
    if (!z::g_pending.active || z::g_pending.done) {
        return; // a file of the game's own (or ours was read already)
    }
    z::g_pending.done = true;
    if (!core::diag::Guarded(z::g_feature, &z::AfterBlocksBody, nullptr)) {
        z::g_recordsFault = true;
        core_log("larger saves: a fault while putting the extra records into the tables: the city may lack some");
    }
}

// Every register and the flags kept; the game's own instruction runs next (the trampoline).
__attribute__((naked)) void zeus_svx_after_blocks_detour(void)
{
    __asm__ volatile("pushal\n\t"
                     "pushfl\n\t"
                     "call _zeus_svx_after_blocks\n\t"
                     "popfl\n\t"
                     "popal\n\t"
                     "jmp *_g_zeusAfterBlocks\n\t");
}
}

namespace zeus::save_svx {

bool SitesMatch()
{
    for (const Site *s : {&kSaveLoad, &kAfterBlocks, &kExistsCall, &kOpenCall, &kFileExists, &kFopen, &kWarningShow,
                          &kSaveWrite, &kReplayCheckCall, &kReplayOpenCall, &kLastSavedCall, &kAdventureFinal,
                          &kRemoveFolderCall, &kStartExistsCall, &kStartExtensionCall}) {
        if (!Matches(*s)) {
            core_log("larger saves: %s at 0x%lx does not match the known Zeus.exe", s->name,
                     static_cast<unsigned long>(s->address));
            return false;
        }
    }
    return true;
}

// Whether the parent city's file, one of ours, can be read in this run (not damaged, not newer, its city fits the
// tables).
bool ParentReadable()
{
    std::vector<unsigned char> data;
    std::string why;
    svx::File f;
    if (!rp::ReadAll(ParentFile(), kMostFile, &data, &why) ||
        svx::Parse(data.data(), data.size(), kMark, &f, &why) != svx::Check::Ok) {
        return false;
    }
    if (!g_larger && (f.header.flags & svx::kStaysLarge)) {
        return false;
    }
    return f.header.highest[0] < kBuildingTable.Count() && f.header.highest[1] < kFigureTable.Count() &&
           f.header.highest[2] < kRouteTable.Count();
}

bool Attach(bool larger, bool writable)
{
    g_larger = larger;
    g_writable = writable;
    g_reads = false;
    if (!SitesMatch()) {
        // Only the hook that keeps a file of ours from the game, when its own place matches.
        if (!Matches(kSaveLoad) || !Install(kSaveLoad, &SaveLoad_detour, o_SaveLoad)) {
            core_log("larger saves: %s not hooked: a .svx file would reach the game (it reads it as a very old save)",
                     kSaveLoad.name);
        }
        else {
            core_log("larger saves: only kept from the game (a place does not match): saves are the game's own");
        }
        return false;
    }
    const bool loads = Install(kSaveLoad, &SaveLoad_detour, o_SaveLoad);
    g_loads = loads;
    bool ok = loads;
    ok = core_hook_install(kAfterBlocks.name, reinterpret_cast<void *>(kAfterBlocks.address),
                           reinterpret_cast<void *>(&zeus_svx_after_blocks_detour), &g_zeusAfterBlocks) != 0 && ok;
    const bool writes = ok && Install(kSaveWrite, &SaveWrite_detour, o_SaveWrite);
    g_reads = writes; // a city read from ours and then saved by the game alone could lose its parent city
    if (!writes && larger) {
        // A larger city must never reach the game's own writer, which would cut it short.
        const BYTE never[] = {0xb8, 1, 0, 0, 0, 0xc3}; // mov eax, 1; ret
        const bool patched = core::site::PatchCode(kSaveWrite.address, never, sizeof(never));
        core_log("larger saves: the save hook could not be installed: this run %s",
                 patched ? "never saves a game" : "must not be used to save a game");
    }
    ok = writes && ok;
    if (loads) { // without it, a name of which only ours is there would send the game to a file that is not there
        for (const Site *s : {&kOpenCall, &kReplayCheckCall, &kReplayOpenCall, &kLastSavedCall}) {
            ok = PatchCall(*s, reinterpret_cast<const void *>(&Open_either)) && ok;
        }
        ok = PatchCall(kExistsCall, reinterpret_cast<const void *>(&Exists_either)) && ok;
        // The extension first: while only one of the two is in, a ".svx" is still left out.
        ok = PatchCall(kStartExtensionCall, reinterpret_cast<const void *>(&Start_extension)) &&
             PatchCall(kStartExistsCall, reinterpret_cast<const void *>(&Start_exists)) && ok;
    }
    ok = Install(kAdventureFinal, &AdventureFinal_detour, o_AdventureFinal) && ok;
    {
        BYTE code[6] = {0xe8, 0, 0, 0, 0, 0x90}; // call ours; nop (the call it replaces is six bytes)
        BYTE *at = Function<BYTE *>(kRemoveFolderCall);
        const DWORD rel = reinterpret_cast<DWORD>(&RemoveFolder_also_ours) - reinterpret_cast<DWORD>(at + 5);
        std::memcpy(code + 1, &rel, 4);
        ok = core::site::PatchCode(reinterpret_cast<DWORD>(at), code, sizeof(code)) && ok;
    }
    rp::SetFailForTest(rp::FailFromEnvironment());
    if (rp::FailFromEnvironment() != rp::Step::None) {
        core_log("larger saves: IMPRESSIONS_SAVE_FAIL: every .svx write fails at step %s",
                 rp::StepName(rp::FailFromEnvironment()));
    }
    if (MayBeOurs(ParentFile()) && !ParentReadable()) {
        // Only in the log: whatever the player goes on with (a save, a new adventure) writes the file anew.
        core_log("larger saves: the parent city's file (\"%s\", ours) cannot be read in this run", ParentFile().c_str());
    }
    core_log("larger saves: %s (%s)",
             ok ? "every save is written as .svx and read back" : "a hook or patch could not be installed",
             larger ? "the larger tables" : "the game's own counts");
    return ok;
}

bool ParentIsOurs()
{
    const std::string file = ParentFile();
    return _stricmp(file.c_str(), kParentFile) != 0 || IsOurs(file);
}

bool TakesParent(int parent)
{
    return (parent & 0xff) != 0 && Colony();
}

HomeCity SaveHomeAgain()
{
    if (!g_unsavedHome.is || g_unsavedHome.mission != *kMission || g_unsavedHome.adventure != AdventureName()) {
        return HomeCity::Safe;
    }
    core_log("larger saves: the parent city was not saved when its mission was won: written again before the next one");
    if (Save(kParentFile, 0, 0) == 0) {
        return HomeCity::Safe;
    }
    return SavesNothing() ? HomeCity::NeedsRestart : HomeCity::NotSaved;
}

void ForgetHome()
{
    g_unsavedHome = UnsavedHome{};
}

bool ColonyIsNext()
{
    return *kChosenMission >= 10;
}

int Write(const char *path, int parent, DWORD caller, SaveWrite_fn game, bool stays)
{
    WriteArgs a;
    a.path = path ? path : "";
    a.parent = parent;
    a.caller = caller;
    a.game = game;
    a.stays = stays;
    core::diag::Restore undo;
    a.undo = &undo;
    if (!core::diag::Enabled(g_feature) || !core::diag::Guarded(g_feature, &WriteBody, &a, &undo)) {
        a.result = a.placed ? 0 : 1; // in place it was read back before, so it is this city
        a.told = false;
        a.why = "the .svx writer is off after a fault";
        if (a.placed) {
            core_log("larger saves: \"%s\" saved; a fault after its file was in place", a.path);
        }
        if (a.inGame) {
            RoutesAgain(game, "the game's save was left unfinished (its .part file may stay until the next save of that "
                              "name)");
        }
    }
    else if (a.told) {
        RoutesAgain(game, "the game could not open the file of its save");
    }
    if (a.result != 0) {
        core_log("larger saves: \"%s\" NOT saved: %s; a file of that name stays as it was", a.path, a.why.c_str());
        if (!a.told) {
            NotSaved(a.path);
        }
        DeleteFileA((OurName(a.path) + ".part").c_str());
    }
    return a.result;
}

void HoldRefusal()
{
    g_holdNext = true;
    g_refused = false;
    g_refusal = RefusedSave{};
}

bool TakeRefusal(RefusedSave *out)
{
    g_holdNext = false;
    if (!g_refused) {
        return false;
    }
    g_refused = false;
    *out = std::exchange(g_refusal, RefusedSave{});
    return true;
}

bool TakeStartRefusal(RefusedSave *out)
{
    if (!g_startRefused) {
        return false;
    }
    g_startRefused = false;
    *out = std::exchange(g_startRefusal, RefusedSave{});
    return true;
}

void ChooseFile(const std::string &path)
{
    g_chosen = path;
}

bool ReadSave(const std::string &path, Blocks *out)
{
    if (!rp::Exists(path)) {
        return false;
    }
    LoadArgs a;
    a.path = path;
    std::string why;
    size_t end = 0;
    if (MayBeOurs(path)) {
        out->ours = true;
        Refusal r = Prepare(&a);
        g_pending = Pending{}; // Prepare is also a load's first step: nothing of this may reach the next load
        if (r == Refusal::None && (!g_reads || !core::diag::Enabled(g_feature))) {
            r = Refuse(&a, Refusal::Restart, "reading .svx files is off in this run");
        }
        if (r != Refusal::None) {
            out->refusal = &RefusalText(r);
        }
        for (const svx::SectionView &s : a.file.sections) {
            if (s.kind == svx::Kind::Blocks && s.packing == svx::Packing::Raw) {
                TakeBlocks(s.data, s.size, out);
                break;
            }
        }
        if (out->scenario.empty() && !out->refusal) {
            out->refusal = &notice::kSaveDamaged;
        }
    }
    else if (!rp::ReadAll(path, kMostFile, &a.data, &why)) {
        out->refusal = &notice::kSaveInUse;
        a.why = why;
    }
    else if (!BlocksEnd(a.data.data(), a.data.size(), &end, &a.why)) {
        out->refusal = &notice::kSaveDamaged;
    }
    else {
        TakeBlocks(a.data.data(), a.data.size(), out);
    }
    if (out->refusal) {
        core_log("larger saves: \"%s\" is not readable (only looked at): %s", path.c_str(), a.why.c_str());
    }
    out->bytes = std::move(a.data);
    return true;
}

bool ReadParent(Blocks *out)
{
    return !g_parentStale && ReadSave(ParentFile(), out);
}

bool StandIns()
{
    return g_reads && g_loads && g_writable && core::diag::Enabled(g_feature);
}

void Classify(const std::string &path, core::options::save_files::Entry *e)
{
    std::vector<unsigned char> start;
    svx::File f;
    std::string why;
    svx::Check c = svx::Check::Damaged;
    const bool opened = rp::ReadStart(path, 256 * 1024, &start);
    if (opened) {
        c = svx::ParseHeader(start.data(), start.size(), e->size, kMark, &f, &why);
    }
    const char *note = nullptr; // a save that can be read needs no line: every save with larger limits on is one
    if (!opened) {
        note = Tr(notice::kSaveInUse);
    }
    else if (c == svx::Check::Newer) {
        note = Tr(notice::kSaveFromNewerVersion);
    }
    else if (c != svx::Check::Ok) {
        note = Tr(notice::kSaveDamaged);
    }
    else if (!g_larger && (f.header.flags & svx::kStaysLarge)) {
        note = Tr(notice::kSaveNeedsLargerLimits);
    }
    else if (f.header.highest[0] >= kBuildingTable.Count() || f.header.highest[1] >= kFigureTable.Count() ||
             f.header.highest[2] >= kRouteTable.Count()) {
        note = Tr(g_larger ? notice::kSaveFromNewerVersion : notice::kSaveNeedsLargerLimits);
    }
    e->note = note ? note : "";
    e->openable = e->openable && !note;
}

sh::Exportable ExportCheck(const std::string &path)
{
    std::vector<unsigned char> data;
    std::string why;
    if (!rp::ReadAll(path, kMostFile, &data, &why)) {
        core_log("larger saves: \"%s\" cannot be read for the export: %s", path.c_str(), why.c_str());
        return sh::Exportable::Damaged;
    }
    const sh::Exportable r = ExportFrom(data.data(), data.size(), nullptr, &why);
    if (r != sh::Exportable::Yes) {
        core_log("larger saves: \"%s\" cannot be exported: %s", path.c_str(), why.c_str());
    }
    return r;
}

bool ExportBytes(const std::string &path, std::vector<unsigned char> *out, std::string *why)
{
    std::vector<unsigned char> data;
    if (!rp::ReadAll(path, kMostFile, &data, why)) {
        return false;
    }
    return ExportFrom(data.data(), data.size(), out, why) == sh::Exportable::Yes;
}

sh::Exportable ExportFromForTest(const std::vector<unsigned char> &file, std::vector<unsigned char> *out,
                                 std::string *why)
{
    return ExportFrom(file.data(), file.size(), out, why);
}

bool ExportCheckRun(ExportFile_fn exportFile, char *why, int size)
{
    if (!core::diag::Enabled(g_feature) || o_SaveWrite == nullptr) {
        std::snprintf(why, size, "our writer is not installed or is off after a fault");
        return false;
    }
    const std::string folder = PlayerFolder(), stem = folder + "export_check";
    const std::string sav = stem + ".sav", larger = stem + ".svx", game = stem + "_game.sav";
    for (const std::string &f : {sav, larger, game}) {
        DeleteFileA(f.c_str());
    }
    // A player's save of the city now, as the File menu's Save writes it (through our writer: a .svx).
    const int wrote = Function<SaveWrite_fn>(kSaveWrite)(sav.c_str(), 1);
    if (wrote != 0 || !rp::Exists(larger)) {
        std::snprintf(why, size, "the save as .svx was not written (%d)", wrote);
        return false;
    }
    std::string reason;
    const sh::Exportable can = ExportCheck(larger);
    bool exported = false;
    if (can == sh::Exportable::Yes) {
        exported = exportFile(larger, sav, &reason);
    }
    // The same city written by the game's own writer, as our fallback calls it (the colony's parent city appended by
    // the game itself from parent.dat: when the parent city's file is ours, its game blocks are put there meanwhile).
    const char aside[] = "parent.dat.check";
    bool parentOurs = TakesParent(1) && ParentIsOurs(), parentPlaced = false, parentAside = false;
    if (parentOurs) {
        std::vector<unsigned char> bytes, nested;
        const unsigned char *blocks = nullptr;
        size_t length = 0;
        bool more = false;
        std::string no;
        if (rp::ReadAll(ParentFile(), kMostFile, &bytes, &no) &&
            GameBlocks(bytes.data(), bytes.size(), &blocks, &length, &more, &nested, &no) == sh::Exportable::Yes) {
            parentAside = MoveFileExA(kParentFile, aside, MOVEFILE_REPLACE_EXISTING) != 0;
            parentPlaced = rp::Write(kParentFile, std::vector<unsigned char>(blocks, blocks + length), false, &no);
        }
        if (!parentPlaced) {
            core_log("save export check: the parent city's blocks could not be put into parent.dat: %s", no.c_str());
        }
        parentOurs = !parentPlaced;
    }
    const char warnings = *kWarnings;
    *kWarnings = 0;
    const int gameWrote = Original(o_SaveWrite, kSaveWrite)(game.c_str(), 1);
    *kWarnings = warnings;
    if (parentPlaced) {
        DeleteFileA(kParentFile);
    }
    if (parentAside) {
        MoveFileExA(aside, kParentFile, MOVEFILE_REPLACE_EXISTING);
    }
    std::vector<unsigned char> a, b;
    std::string whyA, whyB;
    const bool readA = exported && rp::ReadAll(sav, kMostFile, &a, &whyA);
    const bool readB = gameWrote == 0 && rp::ReadAll(game, kMostFile, &b, &whyB);
    if (can != sh::Exportable::Yes) {
        core_log("save export check: \"%s\": not exported (%d); the game's own save %lu bytes", larger.c_str(),
                 static_cast<int>(can), static_cast<unsigned long>(b.size()));
    }
    else if (!readA || !readB) {
        core_log("save export check: \"%s\": FAILED (export %s%s, the game's own save %d %s)", larger.c_str(),
                 exported ? "written" : "not written: ", reason.c_str(), gameWrote, whyB.c_str());
    }
    else if (parentOurs) {
        core_log("save export check: \"%s\": a colony whose parent city the game cannot append: "
                 "not compared (export %lu bytes, CRC32 %08lx)",
                 larger.c_str(), static_cast<unsigned long>(a.size()),
                 static_cast<unsigned long>(svx::Crc32(a.data(), a.size())));
    }
    else {
        size_t differing = 0, first = 0;
        for (size_t i = 0; i < std::min(a.size(), b.size()); ++i) {
            if (a[i] != b[i] && differing++ == 0) {
                first = i;
            }
        }
        const bool same = a == b;
        WIN32_FILE_ATTRIBUTE_DATA ta{}, tb{};
        const bool timeSame = GetFileAttributesExA(sav.c_str(), GetFileExInfoStandard, &ta) &&
                              GetFileAttributesExA(larger.c_str(), GetFileExInfoStandard, &tb) &&
                              CompareFileTime(&ta.ftLastWriteTime, &tb.ftLastWriteTime) == 0;
        core_log("save export check: \"%s\": %s (export %lu bytes, the game's own save %lu bytes, %lu bytes differ, "
                 "first at %lu; CRC32 %08lx and %08lx); the export's time %s the .svx's",
                 larger.c_str(), same ? "SAME" : "DIFFERENT", static_cast<unsigned long>(a.size()),
                 static_cast<unsigned long>(b.size()), static_cast<unsigned long>(differing),
                 static_cast<unsigned long>(first), static_cast<unsigned long>(svx::Crc32(a.data(), a.size())),
                 static_cast<unsigned long>(svx::Crc32(b.data(), b.size())), timeSame ? "is" : "is NOT");
        if (!same) { // kept for a look at what differs
            CopyFileA(sav.c_str(), (stem + "_export_kept.sav").c_str(), FALSE);
            CopyFileA(game.c_str(), (stem + "_game_kept.sav").c_str(), FALSE);
        }
    }
    for (const std::string &f : {sav, larger, game}) {
        DeleteFileA(f.c_str());
    }
    return true;
}

const Detour *Detours(int *count)
{
    static const Detour kDetours[] = {
        {&kSaveLoad, reinterpret_cast<void *>(&SaveLoad_detour)},
        {&kAfterBlocks, reinterpret_cast<void *>(&zeus_svx_after_blocks_detour)},
        {&kSaveWrite, reinterpret_cast<void *>(&SaveWrite_detour)},
        {&kAdventureFinal, reinterpret_cast<void *>(&AdventureFinal_detour)},
    };
    *count = static_cast<int>(sizeof(kDetours) / sizeof(kDetours[0]));
    return kDetours;
}

bool StartTakesForTest(const char *path)
{
    char extension[_MAX_EXT] = "";
    if (!Start_exists(path)) {
        return false;
    }
    _splitpath(path, nullptr, nullptr, nullptr, extension);
    return Start_extension(extension, kSaveNames.game) == 0;
}

void SetAfterBlocksForTest(void *next)
{
    g_zeusAfterBlocks = next;
}

void SetLargerForTest(bool larger)
{
    g_larger = larger;
}

void SetPrepareFaultForTest(bool fault)
{
    g_faultForTest = fault;
}

void SetCheckFaultForTest(bool fault)
{
    g_checkFaultForTest = fault;
}

bool GameSaveUnpacks(const std::vector<unsigned char> &file, std::string *why)
{
    std::string home;
    bool cut = false;
    if (!Unpacks(file.data(), file.size(), &home, why, &cut)) {
        return false;
    }
    *why = home.empty() ? "" : "its parent city: " + home;
    return home.empty();
}

void ReadingOffForTest()
{
    core::diag::Disable(g_feature, "an offline test");
}

void SetOnForTest()
{
    g_feature.off = false;
    g_checkFeature.off = false;
    g_repairFeature.off = false;
    g_parentStale = g_notParent = false;
}

void SetReadsForTest(bool reads)
{
    g_reads = reads;
}

void SetWritableForTest(bool writable)
{
    g_writable = writable;
}

int SaveForTest(const char *path, int parent, DWORD caller)
{
    return Save(path, parent, caller);
}

BOOL __stdcall RemoveFolderForTest(const char *folder)
{
    return RemoveFolder_also_ours(folder);
}

} // namespace zeus::save_svx
