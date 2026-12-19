// A larger city's save file: see save_svx.h.
#include "games/zeus/save_svx.h"

#include "core/diag/guard.h"
#include "core/hook/hook.h"
#include "core/log.h"
#include "core/save/autosave.h"
#include "core/save/replace.h"
#include "core/save/svx.h"
#include "core/ui/notice.h"
#include "games/zeus/larger_tables.h"
#include "games/zeus/limit_tables.h"
#include "games/zeus/save_preview.h"

#include <windows.h>

#include <algorithm>
#include <cstring>
#include <string>
#include <vector>

namespace zeus::save_svx {
namespace {

namespace svx = core::save::svx;
namespace rp = core::save::replace;
namespace notice = core::ui::notice;

const char (&kMark)[9] = zeus::save_preview::kLargerMark;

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
// file_exists(path) 0x50a800 and the C library's fopen(path, mode) 0x5cb67b: __cdecl, ret.
const Site kFileExists{"file_exists", 0x50a800, {0x56, 0x8b, 0x74, 0x24, 0x08, 0x57, 0x68, 0x00}};
const Site kFopen{"fopen", 0x5cb67b, {0x6a, 0x40, 0xff, 0x74, 0x24, 0x0c, 0xff, 0x74}};
// city_warning_show(id, a value, ?), __cdecl, ret: 7 is "Game saved", as save_game_write shows it (0x50e47d).
const Site kWarningShow{"city_warning_show", 0x5231e0, {0xa0, 0xc9, 0xa7, 0xf2, 0x00, 0x81, 0xec, 0xf4}};
constexpr int kGameSaved = 7;
const Var<char> kWarnings{0xf2a7c9};      // the Warnings switch: city_warning_show shows nothing while it is 0
const Var<int> kMission{0x902f78};        // mission_number: a colony from 11 on (save_game_write 0x50e431)
// file_dialog_confirm's call of save_game_write (the player's save) returns to 0x401a7a; parent.dat (0x5eb97c) is
// written at 0x52d2db and 0x52d4a0. Every other caller writes a fixed name (autosaves, last.sav).
constexpr DWORD kPlayerSave = 0x401a7a, kParentName = 0x5eb97c;
const char kParentFile[] = "parent.dat";

// The tables of the extra records, with their block numbers in the save.
struct Table {
    const core::site::LimitTable *t;
    uint32_t block;
};
const Table kTables[] = {{&kBuildingTable, 35}, {&kBuildingListTable, 73}, {&kFigureTable, 28}, {&kRouteTable, 30},
                         {&kRouteOwnerTable, 29}};
constexpr uint32_t kSectionRecords = 4000;
constexpr size_t kMostFile = 512u * 1024 * 1024;

core::diag::Feature g_feature{"larger saves: .svx written and read (games/zeus/save_svx)"};

using SaveLoad_fn = int(__cdecl *)(const char *, int);
using Exists_fn = int(__cdecl *)(const char *);
using Fopen_fn = void *(__cdecl *)(const char *, const char *);
using Warning_fn = void(__cdecl *)(int, int, int);
SaveLoad_fn o_SaveLoad;
bool g_larger = false; // the larger tables are in (else only the guard)
std::string g_chosen;  // the save window's choice for the next load

// What the next pass of 0x50e66f puts into the tables.
struct Pending {
    bool active = false, done = false;
    std::vector<svx::SectionView> records; // views into data
    std::vector<std::vector<unsigned char>> unpacked;
};
Pending g_pending;

bool EndsWith(const std::string &s, const char *tail)
{
    const size_t n = std::strlen(tail);
    return s.size() >= n && _stricmp(s.c_str() + s.size() - n, tail) == 0;
}

std::string SvxName(const std::string &path)
{
    return EndsWith(path, ".sav") ? path.substr(0, path.size() - 4) + ".svx" : path;
}

std::string Stem(const std::string &path)
{
    return EndsWith(path, ".sav") || EndsWith(path, ".svx") ? path.substr(0, path.size() - 4) : path;
}

bool IsParent(const char *path)
{
    return GameAddress(path) == kParentName || _stricmp(path, kParentFile) == 0;
}

bool IsOurs(const std::string &path)
{
    std::vector<unsigned char> start;
    return rp::ReadStart(path, 12, &start) && svx::IsOurs(start.data(), start.size(), kMark);
}

bool Colony()
{
    return *kMission - 1 >= 10;
}

uint64_t WriteTime(const std::string &path)
{
    WIN32_FILE_ATTRIBUTE_DATA a{};
    if (!GetFileAttributesExA(path.c_str(), GetFileExInfoStandard, &a)) {
        return 0;
    }
    return (static_cast<uint64_t>(a.ftLastWriteTime.dwHighDateTime) << 32 | a.ftLastWriteTime.dwLowDateTime) /
           10000000u; // whole seconds: a FAT drive keeps two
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
bool BlocksEnd(const unsigned char *data, size_t size, size_t *end, std::string *why)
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
        if (u32(d) != 0) {
            if (size - pos < 4) {
                *why = "cut short in block " + std::to_string(b);
                return false;
            }
            const uint32_t packed = u32(data + pos);
            pos += 4;
            length = packed == kRaw ? bytes : packed;
        }
        if (size - pos < length) {
            *why = "cut short in block " + std::to_string(b);
            return false;
        }
        pos += static_cast<size_t>(length);
    }
    *end = pos;
    return true;
}

// --- writing

struct WriteArgs {
    const char *path = "";
    int parent = 0;
    DWORD caller = 0;
    SaveWrite_fn game = nullptr;
    int result = 1;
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
    const bool parentFile = IsParent(a->path);
    const std::string target = parentFile ? std::string(a->path) : SvxName(a->path);
    const std::string part = target + ".part";
    DeleteFileA(part.c_str());

    // The game's 139 blocks, without the parent city and without its "Game saved".
    const char warnings = *kWarnings;
    *kWarnings = 0;
    const int wrote = a->game(part.c_str(), 0);
    *kWarnings = warnings;
    std::vector<unsigned char> blocks;
    std::string why;
    const bool read = wrote == 0 && !rp::Failing(rp::Step::Part) && rp::ReadAll(part, kMostFile, &blocks, &why);
    DeleteFileA(part.c_str());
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
    h.flags = svx::kStaysLarge;
    h.limits[0] = kBuildingTable.Count();
    h.limits[1] = kFigureTable.Count();
    h.limits[2] = kRouteTable.Count();
    // An autosave with the faster compression on packs the extra records as the game's blocks are packed then.
    const svx::Compress_fn compress =
        core::save::autosave::Autosaving() ? &core::save::autosave::FastImplode : &svx::Implode;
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
    if (TakesParent(a->parent) && rp::Exists(kParentFile)) {
        std::vector<unsigned char> parent;
        if (!rp::ReadAll(kParentFile, kMostFile, &parent, &why)) {
            return WriteFail(a, "parent city: " + why);
        }
        sections.push_back(svx::Pack(svx::Kind::Parent, 0, 0, 0, parent.data(), parent.size(), nullptr));
        h.flags |= svx::kHasParent;
    }
    const std::vector<unsigned char> file = svx::Build(kMark, h, sections);
    if (!rp::Write(target, file, parentFile && IsOurs(target), &why)) {
        return WriteFail(a, why);
    }
    std::string other = "none";
    if (!parentFile && target != a->path) {
        other = rp::RemoveOther(a->path, a->caller == kPlayerSave);
    }
    core_log("larger saves: \"%s\" saved (%lu bytes, %u sections; extra records in use: buildings %u, building list "
             "%u, figures %u, routes %u, route owners %u; highest numbers %lu, %lu, %lu%s); \"%s\": %s",
             target.c_str(), static_cast<unsigned long>(file.size()), static_cast<unsigned>(sections.size()), inUse[0],
             inUse[1], inUse[2], inUse[3], inUse[4], static_cast<unsigned long>(h.highest[0]),
             static_cast<unsigned long>(h.highest[1]), static_cast<unsigned long>(h.highest[2]),
             (h.flags & svx::kHasParent) ? "; with the parent city" : "", a->path, other.c_str());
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

enum class Refusal { None, LimitsOff, Newer, TooLarge, Damaged };

const char *RefusalText(Refusal r)
{
    switch (r) {
    case Refusal::LimitsOff: return notice::kSaveNeedsLargerLimits;
    case Refusal::Newer: return notice::kSaveFromNewerVersion;
    case Refusal::TooLarge: return notice::kSaveLargerThanLimits;
    default: return notice::kSaveDamaged;
    }
}

struct LoadArgs {
    std::string path; // the file read (after the choice of .sav or .svx)
    bool ours = false;
    Refusal refusal = Refusal::None;
    std::string why;
    std::vector<unsigned char> data;
    svx::File file;
    std::vector<unsigned char> parent;
    bool hasParent = false;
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

// Everything checked and unpacked; nothing of the game touched.
Refusal Prepare(LoadArgs *a)
{
    if (!g_larger) {
        return Refuse(a, Refusal::LimitsOff, "the larger tables are off");
    }
    std::string why;
    if (!rp::ReadAll(a->path, kMostFile, &a->data, &why)) {
        return Refuse(a, Refusal::Damaged, why);
    }
    switch (svx::Parse(a->data.data(), a->data.size(), kMark, &a->file, &why)) {
    case svx::Check::Ok: break;
    case svx::Check::Newer: return Refuse(a, Refusal::Newer, why);
    default: return Refuse(a, Refusal::Damaged, why);
    }
    const uint32_t counts[3] = {kBuildingTable.Count(), kFigureTable.Count(), kRouteTable.Count()};
    for (int i = 0; i < 3; ++i) {
        if (a->file.header.highest[i] >= counts[i]) {
            return Refuse(a, Refusal::TooLarge, "highest number " + std::to_string(a->file.header.highest[i]) +
                                                    " of kind " + std::to_string(i) + ", the table has " +
                                                    std::to_string(counts[i]));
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
        }
        else if (s.kind == svx::Kind::Records) {
            const core::site::LimitTable *t = TableOf(s.table);
            const uint64_t n = s.recordSize ? s.unpacked / s.recordSize : 0;
            if (!t || s.recordSize != t->size || s.first < t->count || s.first + n > t->Count()) {
                return Refuse(a, t ? Refusal::TooLarge : Refusal::Damaged,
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
    std::string path = a->path;
    if (!g_chosen.empty() && _stricmp(Stem(g_chosen).c_str(), Stem(path).c_str()) == 0) {
        path = g_chosen; // the save window's choice
    }
    else if (g_larger && EndsWith(path, ".sav")) { // without the larger tables the game reads the .sav as it is
        const std::string other = SvxName(path);
        const bool sav = rp::Exists(path), larger = rp::Exists(other);
        if (larger && (!sav || WriteTime(other) >= WriteTime(path))) {
            path = other;
        }
    }
    g_chosen.clear();
    a->path = path;
    a->ours = IsOurs(path);
    if (a->ours) {
        Prepare(a);
    }
}

void AfterBlocksBody(void *)
{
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
    zeus::larger_tables::MarkLarger();
}

int Refused(const LoadArgs &a)
{
    core_log("larger saves: \"%s\" not read: %s; the city is as it was", a.path.c_str(), a.why.c_str());
    notice::Post(RefusalText(a.refusal), true);
    return 1;
}

int __cdecl SaveLoad_detour(const char *path, int parent)
{
    LoadArgs a;
    if (!core::diag::Enabled(g_feature)) { // off after a fault: ours are still kept from the game
        if (path && IsOurs(path)) {
            a.path = path;
            a.refusal = Refusal::Damaged;
            a.why = "reading .svx files is off after a fault";
            return Refused(a);
        }
        return Original(o_SaveLoad, kSaveLoad)(path, parent);
    }
    a.path = path ? path : "";
    if (!core::diag::Guarded(g_feature, &PrepareBody, &a)) {
        // A fault while deciding: a file of ours must still not reach the game.
        g_pending = Pending{};
        if (IsOurs(path ? path : "")) {
            a.path = path;
            a.refusal = Refusal::Damaged;
            a.why = "a fault while checking it";
            return Refused(a);
        }
        return Original(o_SaveLoad, kSaveLoad)(path, parent);
    }
    if (!a.ours) {
        return Original(o_SaveLoad, kSaveLoad)(a.path.c_str(), parent);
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
    if (!rp::Write(part, blocks, false, &why)) {
        a.refusal = Refusal::Damaged;
        a.why = "cannot write " + part + ": " + why;
        return Refused(a);
    }
    g_pending.active = true;
    g_pending.done = false;
    const int r = Original(o_SaveLoad, kSaveLoad)(part.c_str(), 0);
    DeleteFileA(part.c_str());
    const bool done = g_pending.done;
    g_pending = Pending{};
    if (!done) {
        core_log("larger saves: \"%s\": the game did not read its blocks (it returned %d)", a.path.c_str(), r);
        return r;
    }
    std::string parentWritten = "no parent city";
    if (parent && Colony() && a.hasParent) {
        if (rp::Write(kParentFile, a.parent, IsOurs(kParentFile), &why)) {
            parentWritten = "parent.dat written";
        }
        else {
            parentWritten = "parent.dat NOT written: " + why;
            notice::Post(notice::kParentNotSaved, true);
        }
    }
    core_log("larger saves: \"%s\" read (extra records: %u sections; highest numbers %lu, %lu, %lu); %s",
             a.path.c_str(), static_cast<unsigned>(a.file.sections.size()),
             static_cast<unsigned long>(a.file.header.highest[0]), static_cast<unsigned long>(a.file.header.highest[1]),
             static_cast<unsigned long>(a.file.header.highest[2]), parentWritten.c_str());
    return r;
}

int __cdecl Exists_either(const char *path)
{
    if (Function<Exists_fn>(kFileExists)(path)) {
        return 1;
    }
    return path && EndsWith(path, ".sav") && rp::Exists(SvxName(path)) ? 1 : 0;
}

void *__cdecl Open_either(const char *path, const char *mode)
{
    const Fopen_fn open = Function<Fopen_fn>(kFopen);
    void *f = open(path, mode);
    if (!f && path && EndsWith(path, ".sav")) {
        const std::string other = SvxName(path);
        if (rp::Exists(other)) {
            f = open(other.c_str(), mode); // the game's own FILE: it closes it itself (0x401a25)
        }
    }
    return f;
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
    for (const Site *s : {&kSaveLoad, &kAfterBlocks, &kExistsCall, &kOpenCall, &kFileExists, &kFopen, &kWarningShow}) {
        if (!Matches(*s)) {
            core_log("larger saves: %s at 0x%lx does not match the known Zeus.exe", s->name,
                     static_cast<unsigned long>(s->address));
            return false;
        }
    }
    return true;
}

bool Attach()
{
    g_larger = true;
    bool ok = Install(kSaveLoad, &SaveLoad_detour, o_SaveLoad);
    ok = core_hook_install(kAfterBlocks.name, reinterpret_cast<void *>(kAfterBlocks.address),
                           reinterpret_cast<void *>(&zeus_svx_after_blocks_detour), &g_zeusAfterBlocks) != 0 && ok;
    ok = ok && PatchCall(kExistsCall, reinterpret_cast<const void *>(&Exists_either)) &&
         PatchCall(kOpenCall, reinterpret_cast<const void *>(&Open_either));
    rp::SetFailForTest(rp::FailFromEnvironment());
    if (rp::FailFromEnvironment() != rp::Step::None) {
        core_log("larger saves: IMPRESSIONS_SAVE_FAIL: every .svx write fails at step %s",
                 rp::StepName(rp::FailFromEnvironment()));
    }
    core_log("larger saves: %s", ok ? "a larger city is saved as .svx and read back" : "a hook could not be installed");
    return ok;
}

void AttachGuard()
{
    g_larger = false;
    if (!Matches(kSaveLoad) || !Install(kSaveLoad, &SaveLoad_detour, o_SaveLoad)) {
        core_log("larger saves: %s not hooked: a .svx file would reach the game (it reads it as a very old save)",
                 kSaveLoad.name);
        return;
    }
    if (IsOurs(kParentFile)) {
        core_log("larger saves: parent.dat is a larger city's, and the larger tables are off: it cannot be read");
        notice::Post(notice::kParentNeedsLargerLimits, true);
    }
}

bool ParentIsOurs()
{
    return IsOurs(kParentFile);
}

bool TakesParent(int parent)
{
    return (parent & 0xff) != 0 && Colony();
}

int Write(const char *path, int parent, DWORD caller, SaveWrite_fn game)
{
    WriteArgs a;
    a.path = path ? path : "";
    a.parent = parent;
    a.caller = caller;
    a.game = game;
    if (!core::diag::Enabled(g_feature) || !core::diag::Guarded(g_feature, &WriteBody, &a)) {
        a.result = 1;
        a.why = "the .svx writer is off after a fault";
    }
    if (a.result != 0) {
        core_log("larger saves: \"%s\" NOT saved: %s; a file of that name stays as it was", a.path, a.why.c_str());
        if (!a.told) {
            notice::Post(IsParent(a.path) ? notice::kParentNotSaved : notice::kGameNotSaved, true);
        }
        DeleteFileA((SvxName(a.path) + ".part").c_str());
    }
    return a.result;
}

void BeforeGameSave(const char *path)
{
    if (path && IsParent(path) && IsOurs(kParentFile)) {
        const bool copied = CopyFileA(kParentFile, "parent.dat.bak", FALSE) != 0;
        core_log("larger saves: parent.dat (a larger city's) is replaced by the game's own save: %s",
                 copied ? "kept as parent.dat.bak" : "parent.dat.bak NOT made");
    }
}

void AfterGameSave(const char *path, DWORD caller, int written)
{
    if (written != 0 || !path || !EndsWith(path, ".sav")) {
        return;
    }
    const std::string other = SvxName(path);
    if (rp::Exists(other)) {
        core_log("larger saves: \"%s\" saved in the game's own format; \"%s\": %s", path, other.c_str(),
                 rp::RemoveOther(other, caller == kPlayerSave).c_str());
    }
}

void ChooseFile(const std::string &path)
{
    g_chosen = path;
}

void Classify(const std::string &path, core::options::save_files::Entry *e)
{
    std::vector<unsigned char> start;
    svx::File f;
    std::string why;
    svx::Check c = svx::Check::Damaged;
    if (rp::ReadStart(path, 256 * 1024, &start)) {
        c = svx::ParseHeader(start.data(), start.size(), e->size, kMark, &f, &why);
    }
    const char *note = nullptr; // a save that can be read needs no line: every save with larger limits on is one
    if (c == svx::Check::Newer) {
        note = notice::kSaveFromNewerVersion;
    }
    else if (c != svx::Check::Ok) {
        note = notice::kSaveDamaged;
    }
    else if (!g_larger) {
        note = notice::kSaveNeedsLargerLimits;
    }
    else if (f.header.highest[0] >= kBuildingTable.Count() || f.header.highest[1] >= kFigureTable.Count() ||
             f.header.highest[2] >= kRouteTable.Count()) {
        note = notice::kSaveLargerThanLimits;
    }
    e->note = note ? note : "";
    e->openable = e->openable && !note;
}

const Detour *Detours(int *count)
{
    static const Detour kDetours[] = {
        {&kSaveLoad, reinterpret_cast<void *>(&SaveLoad_detour)},
        {&kAfterBlocks, reinterpret_cast<void *>(&zeus_svx_after_blocks_detour)},
    };
    *count = static_cast<int>(sizeof(kDetours) / sizeof(kDetours[0]));
    return kDetours;
}

void SetAfterBlocksForTest(void *next)
{
    g_zeusAfterBlocks = next;
}

void SetLargerForTest(bool larger)
{
    g_larger = larger;
}

} // namespace zeus::save_svx
