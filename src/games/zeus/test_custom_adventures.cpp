// Offline test of games/zeus/custom_adventures and adventure_files (not the game): real folders and files below the
// test's own folder, and the real detours on a copy of the game's address range where the game's functions are fakes
// that build the paths and read the files as the original does.
#include "games/zeus/adventure_files.h"
#include "games/zeus/custom_adventures.h"
#include "games/zeus/game_menu.h"
#include "games/zeus/options_text.h"

#include "core/diag/guard.h"
#include "core/log.h"
#include "core/options/menu_text.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace af = zeus::adventure_files;
using zeus::At;

// What the module calls elsewhere in the DLL.
namespace zeus::options_text {
const core::lang::Str kAdventureCantStart{"t.title", "title"};
const core::lang::Str kAdventureMissing{"t.missing", "missing {0}"};
} // namespace zeus::options_text

namespace {
std::vector<std::string> g_messages;
bool g_messageShows = true;
} // namespace

namespace zeus::game_menu {
bool ShowMessage(const char *title, const core::options::NamedText &text)
{
    g_messages.push_back(std::string(title) + "|" + text.Whole());
    return g_messageShows;
}
} // namespace zeus::game_menu

namespace {

int g_failures = 0;
std::string g_root; // the test's own folder, the current folder during the test

void Check(bool ok, const char *what)
{
    std::printf("  %-90s %s\n", what, ok ? "ok" : "FAILED");
    if (!ok) {
        ++g_failures;
    }
}

// ---------------------------------------------------------------------------------------------------------------
// Files

std::vector<std::string> g_made; // in the order they were made: removed the other way round

void RemoveMade()
{
    while (!g_made.empty()) {
        const std::string p = g_made.back();
        g_made.pop_back();
        if (!DeleteFileA(p.c_str())) {
            RemoveDirectoryA(p.c_str());
        }
    }
}

void Folder(const std::string &path)
{
    if (CreateDirectoryA(path.c_str(), nullptr)) {
        g_made.push_back(path);
    }
}

// An adventure file as far as the game's quick checks go: the head, the kind and the first map's offset.
std::vector<char> Pak(int kind, DWORD version = 0x1a, DWORD magic = 0x22a7, DWORD firstMap = 0)
{
    const DWORD kindAt = version < 0x17 ? 0x49530 - 0x428 : 0x49530;
    std::vector<char> d(kindAt + 0x40);
    if (!firstMap) {
        firstMap = kindAt + 0x30;
    }
    std::memcpy(&d[0], &magic, 4);
    std::memcpy(&d[4], &version, 4);
    d[kindAt] = static_cast<char>(kind);
    std::memcpy(&d[kindAt + 5], &firstMap, 4);
    return d;
}

void File(const std::string &path, const std::vector<char> &data)
{
    FILE *f = std::fopen(path.c_str(), "wb");
    if (!f) {
        std::printf("cannot write %s\n", path.c_str());
        RemoveMade();
        std::exit(3);
    }
    if (!data.empty()) {
        std::fwrite(data.data(), 1, data.size(), f);
    }
    std::fclose(f);
    g_made.push_back(path);
}

void Text(const std::string &path)
{
    File(path, {'x'});
}

bool Exists(const std::string &path)
{
    return GetFileAttributesA(path.c_str()) != INVALID_FILE_ATTRIBUTES;
}

// ---------------------------------------------------------------------------------------------------------------
// The game

constexpr DWORD kImageBase = 0x400000, kImageSize = 0xd00000;
constexpr DWORD aName = 0xf2a992, aEditor = 0x665e2c, aListKind = 0x6aa4cc, aLastKind = 0x6f3c80, aScreen = 0xf2a6dd;
constexpr DWORD aList = 0x6a9ff8;
int g_allocs = 0, g_frees = 0, g_ownLists = 0, g_reads = 0, g_begins = 0, g_allocFails = 0;
char g_path[300], g_setPath[300];

void Thunk(DWORD address, const void *target)
{
    BYTE *p = At<BYTE>(address);
    p[0] = 0xe9;
    *reinterpret_cast<DWORD *>(p + 1) = reinterpret_cast<DWORD>(target) - reinterpret_cast<DWORD>(p + 5);
}

char *Build(char *to, const char *name, bool ownFolder, const char *end)
{
    if (!name) {
        name = At<char>(aName);
    }
    std::snprintf(to, 300, "Adventures\\%s%s%s%s", name, ownFolder ? "\\" : "", ownFolder ? name : "", end);
    return to;
}

char *__cdecl FakePak(const char *name, int own) { return Build(g_path, name, (own & 0xff) != 0, ".pak"); }
char *__cdecl FakeSet(const char *name) { return Build(g_setPath, name, true, ".set"); }
char *__cdecl FakeTxt(const char *name) { return Build(g_path, name, true, ".txt"); }
char *__fastcall FakeEpisodeVoice(void *, void *, int episode, int won, const char *name)
{
    char end[32];
    std::snprintf(end, sizeof(end), "_episode%d_%c.mp3", episode + 1, won ? 'v' : 'i');
    return Build(g_path, name, true, end);
}
char *__fastcall FakeStartVoice(void *, void *, const char *name) { return Build(g_path, name, true, "_A_v.mp3"); }
void __cdecl FakeList() { ++g_ownLists; }
void __cdecl FakeBegin() { ++g_begins; }
void *__cdecl FakeNew(unsigned size)
{
    if (g_allocFails > 0 && --g_allocFails == 0) {
        return nullptr;
    }
    ++g_allocs;
    return std::malloc(size);
}
void __cdecl FakeDelete(void *p)
{
    ++g_frees;
    std::free(p);
}

template <typename F> F Detour(const char *name)
{
    int n = 0;
    const zeus::Detour *d = zeus::custom_adventures::Detours(&n);
    for (int i = 0; i < n; ++i) {
        if (std::strcmp(d[i].site->name, name) == 0) {
            return reinterpret_cast<F>(d[i].detour);
        }
    }
    std::printf("no detour %s\n", name);
    std::exit(3);
}

using Pak_fn = char *(__cdecl *)(const char *, int);
using NamePath_fn = char *(__cdecl *)(const char *);
using EpisodeVoice_fn = char *(__fastcall *)(void *, void *, int, int, const char *);
using StartVoice_fn = char *(__fastcall *)(void *, void *, const char *);
using Void_fn = void(__cdecl *)();
using Kind_fn = unsigned(__cdecl *)(const char *, int);
using Read_fn = char(__fastcall *)(void *, void *, const char *);

// The file the original opens for an adventure's information (0x426660): the .set, the .pak beside the folders, the
// .pak in its own; the paths come through the detours, as the game's calls do.
std::string Opened(const char *name)
{
    if (*At<int>(aEditor) == 0) {
        const std::string set = Detour<NamePath_fn>("adventure_set_path")(name);
        if (Exists(set)) {
            return set;
        }
    }
    for (int own = 0; own < 2; ++own) {
        const std::string pak = Detour<Pak_fn>("adventure_pak_path")(name, own);
        if (Exists(pak)) {
            return pak;
        }
    }
    return {};
}

unsigned __cdecl FakeKind(const char *name, int)
{
    const std::string path = Opened(name);
    if (!path.empty()) {
        FILE *f = std::fopen(path.c_str(), "rb");
        DWORD head[2] = {0, 0};
        if (std::fread(head, 4, 2, f) == 2) {
            std::fseek(f, head[1] < 0x17 ? 0x49530 - 0x428 : 0x49530, SEEK_SET);
            const int kind = std::fgetc(f);
            if (kind != EOF) {
                *At<unsigned char>(aLastKind) = static_cast<unsigned char>(kind);
            }
        }
        std::fclose(f);
    }
    return *At<unsigned char>(aLastKind);
}

char __fastcall FakeRead(void *, void *, const char *name)
{
    ++g_reads;
    return Opened(name).empty() ? 0 : 1;
}

// adventure_kind called as the list's count of the kinds calls it: from 0x423cc1, so it returns to 0x423cc6.
unsigned KindFromList(const char *name)
{
    BYTE *p = At<BYTE>(0x423cb8);
    // push 1; push [esp + 8]; call; add esp, 8; ret -- with the call at 0x423cc1
    const BYTE before[] = {0x90, 0x90, 0x90, 0x6a, 0x01, 0xff, 0x74, 0x24, 0x08};
    std::memcpy(p, before, sizeof(before));
    BYTE *call = At<BYTE>(0x423cc1);
    call[0] = 0xe8;
    const DWORD rel = reinterpret_cast<DWORD>(Detour<Kind_fn>("adventure_kind")) - reinterpret_cast<DWORD>(call + 5);
    std::memcpy(call + 1, &rel, 4);
    const BYTE after[] = {0x83, 0xc4, 0x08, 0xc3};
    std::memcpy(call + 5, after, sizeof(after));
    return reinterpret_cast<unsigned(__cdecl *)(const char *)>(p)(name);
}

void Setup()
{
    BYTE *block = static_cast<BYTE *>(
        VirtualAlloc(nullptr, kImageSize, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
    if (!block) {
        std::exit(3);
    }
    zeus::g_imageShift = reinterpret_cast<DWORD>(block) - kImageBase;
    Thunk(0x426b10, reinterpret_cast<void *>(&FakePak));
    Thunk(0x4263b0, reinterpret_cast<void *>(&FakeSet));
    Thunk(0x4264b0, reinterpret_cast<void *>(&FakeTxt));
    Thunk(0x5a8240, reinterpret_cast<void *>(&FakeEpisodeVoice));
    Thunk(0x5a84a0, reinterpret_cast<void *>(&FakeStartVoice));
    Thunk(0x423d80, reinterpret_cast<void *>(&FakeList));
    Thunk(0x42b8e0, reinterpret_cast<void *>(&FakeKind));
    Thunk(0x426700, reinterpret_cast<void *>(&FakeRead));
    Thunk(0x4235d0, reinterpret_cast<void *>(&FakeBegin));
    Thunk(0x5cbcb5, reinterpret_cast<void *>(&FakeNew));
    Thunk(0x5cbcaa, reinterpret_cast<void *>(&FakeDelete));
}

std::vector<std::string> GameList()
{
    const int *l = At<int>(aList); // vtable, index, count, index room, text, text room, used
    std::vector<std::string> out;
    const int *index = reinterpret_cast<const int *>(l[1]);
    const char *text = reinterpret_cast<const char *>(l[4]);
    for (int i = 0; i < l[2]; ++i) {
        out.emplace_back(text + index[i]);
    }
    return out;
}

bool Has(const std::vector<std::string> &v, const char *s)
{
    for (const std::string &x : v) {
        if (x == s) {
            return true;
        }
    }
    return false;
}

const std::string A = "Adventures\\";

std::string PakPath(const char *name, int own = 1)
{
    return Detour<Pak_fn>("adventure_pak_path")(name, own);
}

// ---------------------------------------------------------------------------------------------------------------

void MakeFiles()
{
    Folder("Adventures");
    for (const char *f : {"Same", "0223_Wav", "AAA first", "zz later", "Dots", "St. Dot", "Game copy", "Broken"}) {
        Folder(A + f);
    }
    for (const char *e : {".txt", "_A_v.mp3", "_episode1_i.mp3"}) {
        Text(A + "Same\\Same" + e);
        Text(A + "0223_Wav\\Waverunner" + e);
    }
    File(A + "Same\\Same.pak", Pak(1));
    File(A + "0223_Wav\\Waverunner.pak", Pak(4));
    File(A + "0223_Wav\\Waverunner.set", Pak(4)); // the game reads the .set first
    File(A + "0223_Wav\\Second.PAK", Pak(1, 5));
    File(A + "0223_Wav\\notes.pakold", Pak(1));
    File(A + "AAA first\\Twice.pak", Pak(1));
    File(A + "zz later\\twice.pak", Pak(1));
    File(A + "zz later\\Same.pak", Pak(1)); // the one in its own folder counts
    File(A + "AAA first\\SAME.pak", Pak(1));
    File(A + "Dots\\Name v1.2.pak", Pak(1));
    File(A + "St. Dot\\St. Dot.pak", Pak(1));
    File(A + "Big.pak", Pak(0));               // one of the game's own
    File(A + "Game copy\\Big.pak", Pak(0));    // a copy of it someone keeps
    Text(A + "Game copy\\Big.txt");
    File(A + "Loose.pak", Pak(1));
    File(A + "Broken\\Empty.pak", {});
    File(A + "Broken\\Text.pak", std::vector<char>(400000, 'a'));
    File(A + "Broken\\Future.pak", Pak(1, 0x1b));
    File(A + "Broken\\Old.pak", Pak(1, 1));
    File(A + "Broken\\Other.pak", Pak(1, 0x1a, 0x1234));
    std::vector<char> cut = Pak(1);
    cut.resize(0x49530);
    File(A + "Broken\\Cut.pak", cut);
    File(A + "Broken\\No map.pak", Pak(1, 0x1a, 0x22a7, 0x00ffffff));
}

void Files()
{
    std::printf("the files\n");
    Check(af::Find(A, "Same").where == af::Where::Usual, "the same name: where the game looks");
    Check(af::Find(A, "Big").where == af::Where::Usual, "one of the game's own: where the game looks");
    af::Found f = af::Find(A, "Waverunner");
    Check(f.where == af::Where::Folder && f.folder == "0223_Wav", "another folder name: found");
    f = af::Find(A, "Twice");
    Check(f.where == af::Where::Folder && f.folder == "AAA first", "in two folders: the first by name");
    Check(af::Find(A, "Nowhere").where == af::Where::None && af::Find(A, "").where == af::Where::None,
          "not there, no name: none");
    Check(af::Check(A, "Same") == af::State::Ok && af::Check(A, "Waverunner") == af::State::Ok &&
              af::Check(A, "Second") == af::State::Ok && af::Check(A, "Big") == af::State::Ok,
          "good files, both layouts: ok");
    Check(af::Check(A, "Nowhere") == af::State::Missing, "not there: missing");
    for (const char *n : {"Empty", "Text", "Other", "Future", "Old", "Cut", "No map"}) {
        const std::string what = std::string("damaged: ") + n;
        Check(af::Check(A, n) == af::State::Damaged, what.c_str());
    }
}

void Paths()
{
    std::printf("the paths\n");
    const std::string w = A + "0223_Wav\\Waverunner";
    char name[] = "Waverunner";
    Check(PakPath(name) == w + ".pak", "the .pak from the other folder");
    Check(PakPath(name, 0) == A + "Waverunner.pak", "beside the folders: the game's path");
    Check(PakPath(name, 0x7700) == A + "Waverunner.pak", "only the argument's low byte counts, as in the game");
    Check(Detour<NamePath_fn>("adventure_set_path")(name) == w + ".set", "the .set");
    Check(Detour<NamePath_fn>("adventure_txt_path")(name) == w + ".txt", "the .txt");
    Check(Detour<StartVoice_fn>("adventure_start_voice_path")(nullptr, nullptr, name) == w + "_A_v.mp3", "the voice");
    Check(Detour<EpisodeVoice_fn>("adventure_episode_voice_path")(nullptr, nullptr, 0, 0, name) == w + "_episode1_i.mp3",
          "an episode's voice");
    Check(Detour<EpisodeVoice_fn>("adventure_episode_voice_path")(nullptr, nullptr, 1, 0, name) ==
              A + "Waverunner\\Waverunner_episode2_i.mp3",
          "a voice file the adventure does not have: the game's path");
    std::strcpy(At<char>(aName), "Waverunner");
    Check(Detour<NamePath_fn>("adventure_txt_path")(nullptr) == w + ".txt", "no name given: the current adventure's");
    Check(Detour<StartVoice_fn>("adventure_start_voice_path")(nullptr, nullptr, nullptr) == w + "_A_v.mp3",
          "no name given: the voice too");
    Check(PakPath("Name v1.2") == A + "Dots\\Name v1.2.pak", "a name with a dot");
    Check(PakPath("Same") == A + "Same\\Same.pak", "the same name: the game's path");
    Check(PakPath("Nowhere") == A + "Nowhere\\Nowhere.pak", "not there: the game's path");
    Check(PakPath("Big") == A + "Big\\Big.pak" &&
              Detour<NamePath_fn>("adventure_txt_path")("Big") == A + "Big\\Big.txt",
          "one of the game's own with a copy in a folder: the game's paths");
    *At<int>(aEditor) = 1;
    Check(PakPath(name) == A + "Waverunner\\Waverunner.pak", "the editor: the game's path");
    *At<int>(aEditor) = 0;
    // The folder renamed while the game runs: found again (nothing old is kept).
    MoveFileA((A + "0223_Wav").c_str(), (A + "0999_Wav").c_str());
    Check(PakPath(name) == A + "0999_Wav\\Waverunner.pak", "the folder renamed meanwhile");
    MoveFileA((A + "0999_Wav").c_str(), (A + "0223_Wav").c_str());
    // Names in the system's own code page (two Chinese characters, or an accented letter where it has none of them).
    std::string native;
    for (const wchar_t *w : {L"\x4e2d\x6587", L"\xe9"}) {
        char out[16] = {};
        BOOL lost = FALSE;
        if (native.empty() && WideCharToMultiByte(CP_ACP, 0, w, -1, out, sizeof(out), nullptr, &lost) > 0 && !lost) {
            native = out;
        }
    }
    if (native.empty()) {
        std::printf("  note: no name beyond ASCII in this system's code page: not tested\n");
    }
    else {
        Folder(A + native);
        File(A + native + "\\" + native + "x.pak", Pak(1));
        Check(PakPath((native + "x").c_str()) == A + native + "\\" + native + "x.pak" &&
                  Has(af::List(A, nullptr), (native + "x").c_str()),
              "a folder and a name beyond ASCII: found and listed");
    }
    const std::string longName(60, 'n'), longFolder(60, 'f');
    Folder(A + longFolder);
    File(A + longFolder + "\\" + longName + ".pak", Pak(1));
    Check(PakPath(longName.c_str()) == A + longFolder + "\\" + longName + ".pak", "a long name in a long folder");
}

void Lists()
{
    std::printf("the list\n");
    int *l = At<int>(aList);
    const int allocs = g_allocs, frees = g_frees;
    Detour<Void_fn>("custom_adventures_list")();
    std::vector<std::string> v = GameList();
    Check(g_ownLists == 0 && g_allocs == allocs + 2 && g_frees == frees, "made by us, in the game's memory");
    Check(Has(v, "Same") && Has(v, "Waverunner") && Has(v, "Second") && Has(v, "Name v1.2") && Has(v, "St. Dot"),
          "every folder's adventures, names with dots whole");
    Check(Has(v, "Twice") && !Has(v, "twice"), "a name in two folders once");
    Check(Has(v, "Same") && !Has(v, "SAME"), "... the one in the folder of its name");
    Check(!Has(v, "Big") && !Has(v, "Loose") && !Has(v, "notes") && !Has(v, "notes.pak"),
          "not the copy of the game's own, nor a loose file, nor another extension");
    bool sorted = true;
    for (std::size_t i = 1; i < v.size(); ++i) {
        sorted = sorted && _stricmp(v[i - 1].c_str(), v[i].c_str()) < 0;
    }
    Check(sorted, "in the game's order");
    Check(l[6] <= l[5] && l[2] <= l[3], "the room as the object says");
    Detour<Void_fn>("custom_adventures_list")();
    Check(GameList() == v && g_frees == frees + 2, "again: the same, the old memory given back");

    for (int fail = 1; fail <= 2; ++fail) { // no memory for the text, for the index
        const int own = g_ownLists, a = g_allocs, f = g_frees;
        g_allocFails = fail;
        Detour<Void_fn>("custom_adventures_list")();
        Check(g_ownLists == own + 1 && GameList() == v && g_allocs - a == g_frees - f,
              "no memory: the game's own list, nothing changed or lost");
        g_allocFails = 0;
    }
    *At<int>(aEditor) = 1;
    const int own = g_ownLists;
    Detour<Void_fn>("custom_adventures_list")();
    Check(g_ownLists == own + 1, "the editor: the game's own");
    *At<int>(aEditor) = 0;
}

void Counts()
{
    std::printf("many adventures\n");
    for (int n : {0, 40, 45, 1000, 1001}) {
        const std::string base = "Many" + std::to_string(n);
        Folder(base);
        Folder(base + "\\Adventures");
        for (int i = 0; i < n; ++i) {
            char name[64];
            std::snprintf(name, sizeof(name), "Custom adventure %04d", i);
            Folder(base + "\\Adventures\\f" + std::to_string(i));
            Text(base + "\\Adventures\\f" + std::to_string(i) + "\\" + name + ".pak");
        }
        SetCurrentDirectoryA(base.c_str());
        Detour<Void_fn>("custom_adventures_list")();
        const DWORD t = GetTickCount();
        const std::vector<std::string> v = GameList();
        bool all = static_cast<int>(v.size()) == n;
        for (const std::string &s : v) { // each opened as the game does right after
            all = all && Exists(PakPath(s.c_str()));
        }
        SetCurrentDirectoryA("..");
        const std::string what = std::to_string(n) + ": all in the list and found";
        Check(all, what.c_str());
        Check(GetTickCount() - t < 3000, "... within 3 seconds");
    }
}

void Kinds()
{
    std::printf("the kinds\n");
    *At<int>(aListKind) = 1;
    *At<unsigned char>(aLastKind) = 1;
    Check(KindFromList("Waverunner") == 4, "another folder name: its own kind, not the last one's");
    Check(KindFromList("Second") == 1, "a kind of the old layout");
    *At<unsigned char>(aLastKind) = 4;
    Check(KindFromList("Text") == 1 && *At<unsigned char>(aLastKind) == 1, "damaged: on the list that is shown");
    *At<int>(aListKind) = 4;
    Check(KindFromList("Empty") == 4, "damaged: on Poseidon's list too");
    *At<unsigned char>(aLastKind) = 1;
    Check(Detour<Kind_fn>("adventure_kind")("Empty", 1) == 1, "another caller: the game's answer");
    *At<int>(aListKind) = 0;
    *At<unsigned char>(aLastKind) = 2;
    Check(KindFromList("Empty") == 2, "the game's own lists: the game's answer");
}

void ReadAndBegin()
{
    std::printf("selecting and starting\n");
    const Read_fn read = Detour<Read_fn>("adventure_read_file");
    g_reads = 0;
    Check(read(nullptr, nullptr, "Waverunner") == 1 && g_reads == 1, "another folder name: read");
    Check(read(nullptr, nullptr, "Text") == 0 && g_reads == 1, "damaged: not read");
    Check(read(nullptr, nullptr, "Nowhere") == 0 && g_reads == 2, "missing: the game finds out itself");
    const Void_fn begin = Detour<Void_fn>("adventure_begin");
    const auto start = [&](const char *name) {
        std::strcpy(At<char>(aName), name);
        g_messages.clear();
        g_begins = 0;
        begin();
    };
    start("Waverunner");
    Check(g_begins == 1 && g_messages.empty(), "a good file: started");
    start("");
    Check(g_begins == 1 && g_messages.empty(), "nothing selected: the game's own message");
    start("Nowhere");
    Check(g_begins == 0 && g_messages.size() == 1 && g_messages[0] == "title|missing Nowhere", "missing: said, not started");
    start("Caf\xe9");
    Check(g_messages.size() == 1 && g_messages[0] == "title|missing Caf\xc3\xa9", "missing: a name with an accent: UTF-8");
    start(std::string(60, 'n').append("x").c_str());
    Check(g_messages.size() == 1 && g_messages[0] == "title|missing " + std::string(60, 'n') + "x",
          "missing: a long name handed on whole");
    start("Cut");
    Check(g_begins == 0 && g_messages.size() == 1 && g_messages[0] == "title|" + core::lang::Format(core::options::menu_text::kCampaignDamaged, "Cut"), "damaged: said, not started");
    g_messageShows = false;
    start("Cut");
    Check(g_begins == 1, "the box cannot be shown: the game's own way");
    g_messageShows = true;
    *At<int>(aEditor) = 1;
    start("Cut");
    Check(g_begins == 1 && g_messages.empty(), "the editor: the game's own way");
    *At<int>(aEditor) = 0;
}

// A fault in our code: the feature off, the game's own way from then on. Last: it stays off.
void AfterFault()
{
    std::printf("a fault\n");
    int *l = At<int>(aList);
    l[4] = 0x10; // the old text, given back: the fake's free faults (a page that is not there)
    Thunk(0x5cbcaa, reinterpret_cast<void *>(+[](void *p) { *static_cast<volatile char *>(p) = 0; }));
    Detour<Void_fn>("custom_adventures_list")();
    Check(!GameList().empty(), "a fault giving the old memory back: the list whole all the same");
    Check(PakPath("Waverunner") == A + "Waverunner\\Waverunner.pak", "afterwards: the game's paths");
    const int own = g_ownLists;
    Detour<Void_fn>("custom_adventures_list")();
    Check(g_ownLists == own + 1, "afterwards: the game's own list");
}

} // namespace

int main()
{
    char self[MAX_PATH];
    GetModuleFileNameA(nullptr, self, MAX_PATH);
    std::string here = self;
    here.resize(here.find_last_of('\\'));
    g_root = here + "\\test_custom_adventures_files";
    if (!CreateDirectoryA(g_root.c_str(), nullptr) || !SetCurrentDirectoryA(g_root.c_str())) {
        std::printf("cannot make %s (left from a run that was stopped?)\n", g_root.c_str());
        return 3;
    }
    core_log_open(GetModuleHandleW(nullptr), "test_custom_adventures.log");
    core::diag::InstallExceptionLog();
    Setup();
    MakeFiles();
    Files();
    Paths();
    Lists();
    Counts();
    Kinds();
    ReadAndBegin();
    AfterFault();
    RemoveMade();
    SetCurrentDirectoryA(here.c_str());
    if (!RemoveDirectoryA(g_root.c_str())) {
        std::printf("note: %s not removed (error %lu)\n", g_root.c_str(), GetLastError());
    }
    std::printf("RESULT: %s (%d failed)\n", g_failures ? "FAIL" : "PASS", g_failures);
    return g_failures ? 1 : 0;
}
