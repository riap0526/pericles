// Offline test of games/zeus/language_names, core/lang/names and the city names of core/lang/text_cut: the names and texts of
// adventures in the language in use. The functions they take the place of are made here, at their addresses in a copy of the
// game's address range, and work as the game's do (which bytes they read, what they allocate and free). What must hold: what is
// shown changes, what is stored (the city table, the names of files) never does; the editors get what is stored.
#include "core/hook/site.h"
#include "core/lang/names.h"
#include "core/lang/pack.h"
#include "core/lang/setting.h"
#include "core/lang/strings.h"
#include "core/lang/text_cut.h"
#include "core/lang/game_texts.h"
#include "core/log.h"
#include "games/zeus/language_names.h"
#include "games/zeus/save_preview.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <vector>

// core/lang/glyphs.cpp's Attach hashes the font files; this test never attaches it.
namespace core::exe {
bool Sha256File(const wchar_t *, char *, std::uint64_t *)
{
    return false;
}
} // namespace core::exe

// What the module asks of modules that are not in this test.
namespace core::lang::setting {
std::vector<Language> g_offered;
const std::vector<Language> &Offered()
{
    return g_offered;
}
} // namespace core::lang::setting
namespace zeus::save_preview {
std::string AdventureName(const std::string &stored)
{
    return !stored.empty() && std::strchr("#&@[]^", stored[0]) ? stored.substr(1) : stored;
}
} // namespace zeus::save_preview

namespace {

using namespace core::lang;
using zeus::At;
namespace ln = zeus::language_names;

int g_failures = 0;

void Check(bool ok, const char *what)
{
    std::printf("%-100s %s\n", what, ok ? "ok" : "FAILED");
    if (!ok) {
        ++g_failures;
    }
}

void Write(const std::string &path, const std::string &data)
{
    if (std::FILE *f = std::fopen(path.c_str(), "wb")) {
        std::fwrite(data.data(), 1, data.size(), f);
        std::fclose(f);
    }
}

constexpr DWORD kImageBase = 0x400000, kImageSize = 0xd00000, aEditor = 0x665e2c, aNameBuffer = 0x7773a0;
constexpr size_t kCitySize = 572;
BYTE g_cities[2][kCitySize];

void Thunk(DWORD address, const void *target)
{
    BYTE *p = At<BYTE>(address);
    p[0] = 0xe9;
    *reinterpret_cast<DWORD *>(p + 1) = reinterpret_cast<DWORD>(target) - reinterpret_cast<DWORD>(p + 5);
}

std::map<void *, size_t> g_live; // the game's memory: what is allocated
int g_badFrees = 0;
bool g_noMemory = false;
int g_newsLeft = -1; // how many more succeed; -1: all
void *__cdecl GameNew(unsigned size)
{
    if (g_noMemory || g_newsLeft == 0) {
        return nullptr;
    }
    g_newsLeft -= g_newsLeft > 0 ? 1 : 0;
    void *p = std::malloc(size);
    g_live[p] = size;
    return p;
}
void __cdecl GameDelete(void *p)
{
    if (!g_live.erase(p)) {
        ++g_badFrees;
    }
    std::free(p);
}

const char *__fastcall GameLeader(void *city, void *)
{
    const BYTE *c = static_cast<const BYTE *>(city);
    return *reinterpret_cast<const DWORD *>(c + 0xd0) == 0xff ? reinterpret_cast<const char *>(c + 0x219) : "of the game";
}

std::map<std::string, std::string> g_fields; // of the text file that is there
void __cdecl GameField(const char *path, const char *field, char **text)
{
    if (*text) {
        GameDelete(*text);
    }
    *text = nullptr;
    const auto it = g_fields.find(field);
    const std::string s = path && field && it != g_fields.end() ? it->second : "n/a";
    if (g_noMemory) {
        return;
    }
    *text = static_cast<char *>(GameNew(static_cast<unsigned>(s.size() + 1)));
    std::memcpy(*text, s.c_str(), s.size() + 1);
}

// city_name_get as in 0x42e2d0: the name into the buffer, its first 4 bytes when it is as wide as the column.
int __cdecl GameWidth(const char *text, int)
{
    return static_cast<int>(std::strlen(text)) * 10;
}
const char *__fastcall GameCity(void *city, void *, int font, int width)
{
    const BYTE *c = static_cast<const BYTE *>(city);
    if (c[3] != 0xff) {
        return "of the game";
    }
    const char *name = reinterpret_cast<const char *>(c + 0x1f9);
    char *buffer = At<char>(aNameBuffer);
    std::strcpy(buffer, name);
    if (font == -100 || width == -100 || (font > 0 && width > 0 && GameWidth(name, font) >= width)) {
        std::strncpy(buffer, name, 4);
        buffer[4] = '\0';
    }
    return buffer;
}
// As 0x505690: every byte until the buffer is full, then 0 and no end.
unsigned char __fastcall GameExpand(void *, void *, const char *sentence, char *buffer, int size)
{
    for (int i = 0; i < size; ++i) {
        buffer[i] = sentence[i];
        if (!sentence[i]) {
            return 1;
        }
    }
    return 0;
}
int __cdecl GameLength(const char *text)
{
    return static_cast<int>(std::strlen(text));
}

const core::site::Site kLength{"length", 0x507f00, {}}, kExpand{"expand", 0x505690, {}}, kWidth{"width", 0x507da0, {}},
    kCity{"city", 0x42e2d0, {}};
const text_cut::Game kCut{kLength, 99, kExpand, kWidth, &kCity, 3, 0x1f9, aNameBuffer, &ln::City};

struct Row {
    std::string text;
    const void *at;
    int font, color, dx, dy, flag;
} g_row;
void __cdecl GameRow(const char *text, const void *at, int font, int color, int dx, int dy, int flag)
{
    g_row = Row{text ? text : "(none)", at, font, color, dx, dy, flag};
}

template <typename F> F DetourAt(const core::site::Detour *d, int n, DWORD address)
{
    for (int i = 0; i < n; ++i) {
        if (d[i].site->address == address) {
            return reinterpret_cast<F>(d[i].detour);
        }
    }
    return nullptr;
}

std::string City(int font, int width, int city = 0)
{
    int n = 0;
    const core::site::Detour *d = text_cut::Detours(kCut, &n);
    return DetourAt<const char *(__fastcall *)(void *, void *, int, int)>(d, n, 0x42e2d0)(g_cities[city], nullptr, font, width);
}

std::string Expanded(const char *sentence, int size)
{
    int n = 0;
    const core::site::Detour *d = text_cut::Detours(kCut, &n);
    char buffer[32];
    std::memset(buffer, 'z', sizeof(buffer) - 1);
    buffer[31] = '\0';
    DetourAt<unsigned char(__fastcall *)(void *, void *, const char *, char *, int)>(d, n, 0x505690)(nullptr, nullptr, sentence, buffer, size);
    return buffer;
}

std::string Leader(int city = 0)
{
    int n = 0;
    const core::site::Detour *d = ln::Detours(&n);
    return DetourAt<const char *(__fastcall *)(void *, void *)>(d, n, 0x42e3a0)(g_cities[city], nullptr);
}

char *g_text = nullptr; // where the game keeps the field it asked for
std::string Field(const char *path, const char *field)
{
    int n = 0;
    const core::site::Detour *d = ln::Detours(&n);
    DetourAt<void(__cdecl *)(const char *, const char *, char **)>(d, n, 0x428a30)(path, field, &g_text);
    return g_text ? g_text : "(none)";
}

// "Yes" and "No" in the side panel: what the game's functions were asked to draw.
std::string g_answered;
int __cdecl GameLangDraw(int group, int text, int x, int y, int font, int color)
{
    g_answered = "game " + std::to_string(group) + "." + std::to_string(text) + " " + std::to_string(x) + "," + std::to_string(y) + " " +
                 std::to_string(font) + " " + std::to_string(color);
    return 11;
}
int __cdecl GameDraw(const char *text, int x, int y, int font, int color, int flag)
{
    g_answered = std::string(text) + " " + std::to_string(x) + "," + std::to_string(y) + " " + std::to_string(font) + " " +
                 std::to_string(color) + " " + std::to_string(flag);
    return 12;
}
const char *Answers(const Str &s)
{
    return std::strcmp(s.key, "side_panel.there_is") == 0 ? "D\xc3\xa9j\xc3\xa0" : std::strcmp(s.key, "side_panel.there_is_none") == 0 ? "Geen" : s.english;
}
const char *OtherTexts(const Str &s)
{
    return s.english;
}

std::string DrawRow(const char *text)
{
    int here = 0;
    ln::RowForTest(&GameRow)(text, &here, 5, 6, -40, 98, 7);
    return g_row.at == &here && g_row.font == 5 && g_row.color == 6 && g_row.dx == -40 && g_row.dy == 98 && g_row.flag == 7 ? g_row.text
                                                                                                                             : "(moved)";
}

void NameCity(int city, const char *name, const char *leader)
{
    std::memset(g_cities[city], 0, kCitySize);
    g_cities[city][3] = 0xff;
    g_cities[city][0xd0] = 0xff;
    std::strncpy(reinterpret_cast<char *>(g_cities[city] + 0x1f9), name, 32);
    std::strncpy(reinterpret_cast<char *>(g_cities[city] + 0x219), leader, 32);
}

std::string Line(const char *kind, const std::string &english, const std::string &text)
{
    return std::string(kind) + "." + Fingerprint(english) + " " + Fingerprint(english) + " = " + text + "\n";
}

std::string Field(const char *field, const std::string &english, const std::string &text)
{
    return std::string(field) + " " + Fingerprint(english) + " = " + text + "\n";
}

const std::string kBase = "test_language_names_tmp\\";

void RemoveFolder()
{
    for (const char *f : {"nl\\pack.ini", "nl\\names.txt", "nl\\text.txt", "nl\\adventures\\My Trip.txt", "de\\pack.ini", "de\\names.txt", "de\\text.txt"}) {
        DeleteFileA((kBase + "languages\\" + f).c_str());
    }
    for (const char *d : {"languages\\nl\\adventures", "languages\\nl", "languages\\de", "languages", ""}) {
        RemoveDirectoryA((kBase + d).c_str());
    }
}

const GameFile kFiles[] = {{"Game_Text.eng", FileKind::Text}};
const GameFiles kGame{"zeus", kFiles, 1, 0, true};
const game_texts::Game kTexts{0, 0, 0, 0, nullptr, 0, 19, 99, 199, 999};

void Everything()
{
    RemoveFolder();
    for (const char *d : {"", "languages", "languages\\nl", "languages\\nl\\adventures", "languages\\de"}) {
        CreateDirectoryA((kBase + d).c_str(), nullptr);
    }
    const std::string nl = kBase + "languages\\nl\\", de = kBase + "languages\\de\\";
    Write(nl + "pack.ini", "[pack]\nformat = 1\n");
    Write(nl + "text.txt", "0.0 - = x\n");
    Write(nl + "names.txt", Line("city", "Aville", "A\xc3\xa9stad") + Line("leader", "Bob", "Koning Bob") + Line("leader", "Longman", std::string(40, 'y')) +
                                Line("adventure", "My Trip", "Mijn reis") +
                                Line("adventure", "Zeus and Europa", "Zeus en Europa") + Line("city", "Longtown", std::string(40, 'x')) +
                                Line("city", "Chinatown", "\xe6\x9a\xab") + "city." + Fingerprint("Wrong") + " 00000000 = Fout\n");
    Write(nl + "adventures\\My Trip.txt", Field("Adventure_Title", "My trip", "Mijn reis") + Field("Parent_Episode_1_Title", "One\r\ntwo", "Een\\ntwee") +
                                              Field("Colony_1_Title", "Another", "Fout") + Field("Adventure_Complete", "n/a", "n.v.t."));
    Write(de + "pack.ini", "[pack]\nformat = 1\n");
    Write(de + "text.txt", "0.0 - = x\n");
    Write(de + "names.txt", Line("city", "Aville", "Stadt"));
    g_fields = {{"Adventure_Title", "My trip"}, {"Parent_Episode_1_Title", "One\r\ntwo"}, {"Colony_1_Title", "Colony"}, {"Colony_2_Title", ""}};
    NameCity(0, "Aville", "Bob");
    NameCity(1, "Typed", "Me");
    std::string stored(reinterpret_cast<const char *>(g_cities), sizeof(g_cities));
    const char *path = "Adventures\\0223_trip\\My Trip.txt";
    game_texts::Attach(kTexts);

    // Nothing without a language.
    Setup(kGame, kBase, kEnglish, "", nullptr);
    Check(City(101, 500) == "Aville" && City(101, 60) == "Avil" && Leader() == "Bob" && Field(path, "Adventure_Title") == "My trip" &&
              DrawRow("#Zeus and Europa") == "#Zeus and Europa" && ln::CityForUs("Aville") == "Aville" &&
              ln::AdventureForUs("#Zeus and Europa") == "Zeus and Europa",
          "no language: all as the game has it");
    Check(Expanded("Treasury", 4) == "Trea" + std::string(27, 'z'), "no language: a sentence that is too long: the game's way, without an end");

    Setup(kGame, kBase, "nl", "", nullptr);
    Check(City(101, 500) == "A\xe9stad", "city: its name in the language, as the game's fonts have it");
    Check(City(101, 60) == "A\xe9st" && City(-100, 0) == "A\xe9st" && City(0, 0) == "A\xe9stad" && City(101, -1) == "A\xe9stad",
          "city: too wide for its column, or the short one asked for: the first four letters");
    Check(Expanded("Sch\xe9ts", 4) == "Sch" && Expanded("Schat", 6) == "Schat", "sentence: too long, in a language without fonts: an end");
    Check(City(101, 500, 1) == "Typed" && City(101, 50, 1) == "Type", "city: a name the language does not have: the game's way");
    g_cities[1][3] = 4;
    Check(City(101, 500, 1) == "of the game", "city: one of the game's own names: its function");
    g_cities[1][3] = 0xff;
    Check(Leader() == "Koning Bob" && Leader(1) == "Me", "leader: in the language; one it does not have as it is");
    g_cities[0][0xd0] = 9; // the name the language has is still there
    Check(Leader() == "of the game", "leader: one of the game's own");
    g_cities[0][0xd0] = 0xff;
    Check(std::memcmp(stored.data(), g_cities, sizeof(g_cities)) == 0, "stored: the city table is as it was, byte for byte");
    NameCity(1, "Longtown", "Me");
    Check(City(101, -1, 1) == std::string(31, 'x'), "city: a longer name than the game has room for: cut");
    NameCity(1, "Typed", "Longman");
    Check(Leader(1) == std::string(31, 'y'), "leader: a longer name than the game has room for: cut");
    NameCity(1, "Chinatown", "Me");
    Check(City(101, 500, 1) == "Chinatown", "city: letters the fonts do not have: as it is");
    NameCity(1, "Wrong", "Me");
    Check(City(101, 500, 1) == "Wrong", "city: a line for another name: as it is");
    NameCity(1, "Typed", "Me");

    Check(DrawRow("#Zeus and Europa") == " Zeus en Europa", "list: a standard adventure: a blank for its mark");
    Check(DrawRow("My Trip") == "Mijn reis" && DrawRow("Your Trip") == "Your Trip" && DrawRow("#") == "#" && DrawRow("") == "",
          "list: a custom one; one the language does not have; no name");
    Check(DrawRow(nullptr) == "(none)", "list: no text");
    Check(ln::AdventureForUs("#Zeus and Europa") == "Zeus en Europa" && ln::AdventureForUs("#Other") == "Other" &&
              ln::CityForUs("Aville") == "A\xc3\xa9stad" && ln::CityForUs("Caf\xe9") == "Caf\xc3\xa9",
          "our windows: the same names, in UTF-8");

    Check(Field(path, "Adventure_Title") == "Mijn reis" && Field(path, "ADVENTURE_TITLE") == "n/a", "field: in the language (the game finds the name)");
    Check(Field(path, "Parent_Episode_1_Title") == "Een\ntwee", "field: more than a line");
    Check(Field(path, "Colony_1_Title") == "Colony" && Field(path, "Colony_2_Title").empty(), "field: another English text, or none: as it is");
    Check(Field(path, "Adventure_Complete") == "n.v.t." && Field("Adventures\\Other\\Other.txt", "Adventure_Title") == "My trip",
          "field: one that is not there; another adventure");
    Check(Field("My Trip.txt", "Adventure_Title") == "Mijn reis" && Field("..", "Adventure_Title") == "My trip" && Field(nullptr, "Adventure_Title") == "n/a",
          "field: paths of other forms");
    const std::string key = "city." + Fingerprint("Aville");
    Check(names::AdventureText("My Trip", "Adventure_Title", "My trip") && !names::AdventureText("..\\names", key, "Aville") &&
              !names::AdventureText("../names", key, "Aville"),
          "field: no file outside of the folder of the adventures");
    Check(g_live.size() == 1 && g_badFrees == 0, "field: every text is freed once, by the game's own function");
    g_noMemory = true;
    Check(Field(path, "Adventure_Title") == "(none)" && g_live.empty(), "field: no memory: as the game leaves it");
    g_noMemory = false;
    g_newsLeft = 1; // enough for the game's text, not for ours
    Check(Field(path, "Adventure_Title") == "My trip" && g_live.size() == 1 && g_badFrees == 0, "field: no memory for ours: the game's text stays");
    g_newsLeft = -1;

    // The call in the list, as in the game: to 0x509420, and then to ours with the same arguments.
    BYTE *const call = At<BYTE>(0x4246c5);
    const BYTE original[] = {0xe8, 0x56, 0x4d, 0x0e, 0x00, 0x8b, 0x15, 0xcc};
    std::memcpy(call, original, sizeof(original));
    const auto called = [call] {
        int32_t to = 0;
        std::memcpy(&to, call + 1, sizeof(to));
        return reinterpret_cast<ln::DrawRow_fn>(call + 5 + to);
    };
    Check(reinterpret_cast<BYTE *>(called()) == At<BYTE>(0x509420), "list: (the call goes to the game's function)");
    Thunk(0x509420, reinterpret_cast<void *>(&GameRow));
    const bool taken = ln::TakeRowCall(call);
    int here = 0;
    called()("My Trip", &here, 1, 2, 3, 4, 5);
    Check(taken && call[0] == 0xe8 && reinterpret_cast<BYTE *>(called()) != At<BYTE>(0x509420) && std::memcmp(call + 5, original + 5, 3) == 0 &&
              g_row.text == "Mijn reis" && g_row.at == &here && g_row.flag == 5,
          "list: the call goes to ours, and from there to the game's function; the next instruction stays");

    // The two calls in the side panel, as in the game.
    const struct {
        DWORD address;
        BYTE code[8];
    } answers[] = {{0x519f85, {0xe8, 0x06, 0xee, 0xfe, 0xff, 0x83, 0xc4, 0x18}}, {0x51a3c8, {0xe8, 0xc3, 0xe9, 0xfe, 0xff, 0x83, 0xc4, 0x18}}};
    Thunk(0x508d90, reinterpret_cast<void *>(&GameLangDraw));
    Thunk(0x508800, reinterpret_cast<void *>(&GameDraw));
    int *const space = At<int>(0xf13964);
    for (const auto &a : answers) {
        BYTE *const at = At<BYTE>(a.address);
        std::memcpy(at, a.code, sizeof(a.code));
        const auto target = [at] {
            int32_t to = 0;
            std::memcpy(&to, at + 1, sizeof(to));
            return at + 5 + to;
        };
        Check(target() == At<BYTE>(0x508d90), "yes and no: (the call goes to the game's function)");
        Check(ln::TakeAnswerCall(at) && target() != At<BYTE>(0x508d90) && at[0] == 0xe8 && std::memcmp(at + 5, a.code + 5, 3) == 0,
              "yes and no: it goes to ours; the next instruction stays");
        const auto ask = [&](int group, int text) {
            *space = 5;
            g_answered.clear();
            return reinterpret_cast<int(__cdecl *)(int, int, int, int, int, int)>(target())(group, text, 40, 270, 8, 3);
        };
        const Lookup before = g_lookup.load();
        g_lookup = nullptr;
        Check(ask(18, 1) == 11 && g_answered == "game 18.1 40,270 8 3" && ask(18, 0) == 11 && g_answered == "game 18.0 40,270 8 3",
              "yes and no: in English the game's own");
        g_lookup = &OtherTexts;
        Check(ask(18, 1) == 11 && g_answered == "game 18.1 40,270 8 3" && *space == 5, "yes and no: a language without words for it: the game's own");
        g_lookup = &Answers;
        Check(ask(18, 1) == 12 && g_answered == "D\xe9j\xe0 40,270 8 3 0" && *space == 0, "yes and no: the language's word for yes, in the game's letters");
        Check(ask(18, 0) == 12 && g_answered == "Geen 40,270 8 3 0" && *space == 0, "yes and no: ... and for no");
        Check(ask(18, 2) == 11 && ask(17, 1) == 11 && g_answered == "game 17.1 40,270 8 3", "yes and no: any other text: the game's own");
        g_lookup = before;
    }

    *At<int>(aEditor) = 1;
    Check(City(101, 500) == "Aville" && Leader() == "Bob" && Field(path, "Adventure_Title") == "My trip" && DrawRow("My Trip") == "My Trip",
          "editor: everything as it is stored");
    *At<int>(aEditor) = 0;

    // Another language, and back: nothing is kept from the one before, and what was handed out stays.
    const char *before = names::Shown(names::Kind::Leader, "Bob");
    Setup(kGame, kBase, "de", "", nullptr);
    Check(City(101, 500) == "Stadt" && Leader() == "Bob" && DrawRow("My Trip") == "My Trip" && Field(path, "Adventure_Title") == "My trip",
          "change: the other language's names; none of the one before");
    Check(before && std::strcmp(before, "Koning Bob") == 0, "change: a name that was handed out stays");
    Setup(kGame, kBase, kEnglish, "", nullptr);
    Check(City(101, 500) == "Aville" && Leader() == "Bob" && Field(path, "Adventure_Title") == "My trip", "change: English again");

    // The mistakes in the English of an adventure's text file.
    static const std::string print = Fingerprint("My trip");
    static const game_texts::Wrong wrong[] = {{"My Trip:Adventure_Title", print.c_str(), 7, "trip", "journey"}};
    game_texts::Game texts = kTexts;
    texts.wrongAdventures = {wrong, 1};
    game_texts::Attach(texts);
    Check(Field(path, "Adventure_Title") == "My journey" && Field(path, "Colony_1_Title") == "Colony" &&
              Field("Adventures\\Other\\Other.txt", "Adventure_Title") == "My trip" && g_live.size() == 1 && g_badFrees == 0,
          "mistakes: put right in English; another field or adventure as it is");
    *At<int>(aEditor) = 1;
    Check(Field(path, "Adventure_Title") == "My trip", "mistakes: ... not in the editor, which stores it");
    *At<int>(aEditor) = 0;
    Setup(kGame, kBase, "nl", "", nullptr);
    Check(Field(path, "Adventure_Title") == "Mijn reis", "mistakes: a translation of the wrong English: used");
    Setup(kGame, kBase, "de", "", nullptr);
    Check(Field(path, "Adventure_Title") == "My journey", "mistakes: a language without this adventure: the English, put right");
    game_texts::Attach(kTexts);
    RemoveFolder();
}

} // namespace

int main()
{
    std::remove("test_language_names.log");
    core_log_open(GetModuleHandleW(nullptr), "test_language_names.log");
    void *block = VirtualAlloc(nullptr, kImageSize, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!block) {
        std::printf("no memory\n");
        return 1;
    }
    zeus::g_imageShift = reinterpret_cast<DWORD>(block) - kImageBase;
    Thunk(0x5cbcb5, reinterpret_cast<void *>(&GameNew));
    Thunk(0x5cbcaa, reinterpret_cast<void *>(&GameDelete));
    Thunk(0x42e3a0, reinterpret_cast<void *>(&GameLeader));
    Thunk(0x428a30, reinterpret_cast<void *>(&GameField));
    Thunk(0x42e2d0, reinterpret_cast<void *>(&GameCity));
    Thunk(0x507da0, reinterpret_cast<void *>(&GameWidth));
    Thunk(0x507f00, reinterpret_cast<void *>(&GameLength));
    Thunk(0x505690, reinterpret_cast<void *>(&GameExpand));
    Everything();
    std::printf("\n%s (%d failure(s))\n", g_failures ? "FAILED" : "ALL PASSED", g_failures);
    return g_failures ? 1 : 0;
}
