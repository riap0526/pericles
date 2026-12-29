// Offline test of games/zeus/player_names and core/lang/player_names: a player's name out of the game's list, shown in the
// language in use. The game's functions are made here, at their addresses in a copy of the game's address range, and work as
// the game's do (0x465b40, 0x508060, 0x409920, the text box 0x508140 .. 0x508480, text_draw's note of the cursor). What must
// hold: what is drawn changes; the player's name in memory, which is the name of the folder, only ever has the English letters
// or what the player typed.
#include "core/diag/guard.h"
#include "core/hook/site.h"
#include "core/lang/originals.h"
#include "core/lang/pack.h"
#include "core/lang/player_names.h"
#include "core/lang/setting.h"
#include "core/log.h"
#include "games/zeus/player_names.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <vector>

// What the modules ask of modules that are not in this test.
namespace core::lang {
std::string g_current;
const std::string &Current()
{
    return g_current;
}
} // namespace core::lang
namespace core::lang::setting {
std::vector<Language> g_offered;
const std::vector<Language> &Offered()
{
    return g_offered;
}
} // namespace core::lang::setting

namespace {

using zeus::At;
namespace pn = zeus::player_names;

int g_failures = 0;

void Check(bool ok, const char *what)
{
    std::printf("%-110s %s\n", what, ok ? "ok" : "FAILED");
    if (!ok) {
        ++g_failures;
    }
}

constexpr DWORD kImageBase = 0x400000, kImageSize = 0xd00000;
constexpr DWORD aName = 0xf2a77c, aTitle = 0x902f68, aTitled = 0x916d70, aSelected = 0xf13a60, aEditor = 0x665e2c;
constexpr DWORD aCursor = 0xf13ae8, aLength = 0xf13b9c, aInsert = 0xf13a93;
constexpr size_t kNameSize = 32;

const char *const kNames[42] = {
    "Male Names", "Glaukon", "Ikeni", "Roka", "Hemaka", "Manach", "Brigantes", "Kleanthes", "Aristides", "Chilon", "Theocritos",
    "Popadopolis", "Ordovices", "Stavros", "Yaitanes", "Kallistos", "Eurytos", "Akmon", "Dikaios", "Klymenos", "Thyreus",
    "Female Names", "Etana", "Lysia", "Iole", "Omphale", "Xenodike", "Deianeira", "Makaria", "Aithra", "Phaia", "Koryne",
    "Phaidra", "Isomache", "Ariadne", "Kainis", "Hippodameia", "Antiope", "Kleite", "Eidyia", "Neaira", "Asterodeia"};
const std::string kGlaukon = "\xe6\xa0\xbc\xe5\x8b\x9e\xe5\xad\x94"; // three characters

// The texts the game has loaded in each language; "": the English.
std::map<std::string, std::vector<std::string>> g_texts;
bool g_fault = false;
std::string g_loaded;
void Use(const std::string &language)
{
    core::lang::g_current = language;
    g_loaded = language;
}
const char *__cdecl GameString(int group, int index)
{
    if (g_fault) {
        return *reinterpret_cast<const char *const volatile *>(8);
    }
    const auto it = g_texts.find(g_loaded);
    if (group == 152) {
        return index == 2 ? "II" : "XXVIII";
    }
    return group == 197 && index >= 0 && index < 42 && it != g_texts.end() ? it->second[static_cast<size_t>(index)].c_str() : "";
}
void __cdecl GameSelect(int group, int index)
{
    *At<const char *>(aSelected) = GameString(group, index);
}

const char *__cdecl GameTag()
{
    const int title = *At<int>(aTitle);
    if (title == 0) {
        return At<char>(aName);
    }
    std::sprintf(At<char>(aTitled), "%s %s", At<char>(aName), GameString(152, title));
    return At<char>(aTitled);
}

void Thunk(DWORD address, const void *target)
{
    BYTE *p = At<BYTE>(address);
    p[0] = 0xe9;
    *reinterpret_cast<DWORD *>(p + 1) = reinterpret_cast<DWORD>(target) - reinterpret_cast<DWORD>(p + 5);
}

void SetName(const std::string &name)
{
    char *const at = At<char>(aName);
    std::memset(at, 0, kNameSize);
    name.copy(at, kNameSize - 1);
}
std::string Name()
{
    return At<char>(aName);
}

// The text for [player_name] when the player is called so; "(changed)": the name in memory, or what follows it, did.
std::string Tag(const std::string &name, int title = 0)
{
    SetName(name);
    *At<int>(aTitle) = title;
    char before[kNameSize + 4];
    std::memcpy(before, At<char>(aName), sizeof(before));
    int n = 0;
    const core::site::Detour *d = pn::Detours(&n);
    const std::string text = n == 1 && d[0].site->address == 0x465b40 ? reinterpret_cast<const char *(__cdecl *)()>(d[0].detour)() : "(none)";
    *At<int>(aTitle) = 0;
    return std::memcmp(before, At<char>(aName), sizeof(before)) == 0 ? text : "(changed)";
}

struct Row {
    std::string text;
    const void *at;
    int font, color, dx, dy, flag;
} g_row;
void __cdecl GameRow(const char *text, const void *at, int font, int color, int dx, int dy, int flag)
{
    g_row = Row{text ? text : "(none)", at, font, color, dx, dy, flag};
}

// text_draw: which byte has the cursor (-1: it is after the last one).
struct Drawn {
    std::string text;
    int cursorAt, x, y, font, color, flag;
} g_drawn;
int __cdecl GameDraw(const char *text, int x, int y, int font, int color, int flag)
{
    const int cursor = *At<int>(aCursor), n = static_cast<int>(std::strlen(text));
    g_drawn = Drawn{text, cursor >= 0 && cursor < n ? cursor : -1, x, y, font, color, flag};
    return 77;
}

template <typename F> F Target(DWORD call)
{
    BYTE *const at = At<BYTE>(call);
    int32_t to = 0;
    std::memcpy(&to, at + 1, sizeof(to));
    return reinterpret_cast<F>(at + 5 + to);
}

// --- The text box as the game has it (it starts overwriting, as the game does) ---

int &Cursor()
{
    return *At<int>(aCursor);
}
int &Length()
{
    return *At<int>(aLength);
}
void Activate() // 0x508480, once in each picture after the box was drawn
{
    Length() = static_cast<int>(std::strlen(At<char>(aName)));
}
void Clamp() // 0x5080a0
{
    if (Cursor() >= Length() + 1) {
        Cursor() = Length() + 1;
    }
}
void Type(char c) // 0x508380
{
    Clamp();
    if (*At<char>(aInsert)) {
        std::memmove(At<char>(aName) + Cursor() + 1, At<char>(aName) + Cursor(), static_cast<size_t>(Length() - Cursor() + 1));
        At<char>(aName)[Cursor()++] = c;
        return;
    }
    At<char>(aName)[Cursor()++] = c;
    At<char>(aName)[Cursor()] = 0;
    Clamp();
}
void Delete() // 0x508440
{
    char *const text = At<char>(aName);
    if (Cursor() < Length()) {
        std::memmove(text + Cursor(), text + Cursor() + 1, static_cast<size_t>(Length() - Cursor()));
    }
    else {
        text[Cursor()] = 0;
    }
    Clamp();
}
void Backspace() // 0x5082b0
{
    if (Cursor() > 0) {
        --Cursor();
        Delete();
    }
}
void Left()
{
    Cursor() -= Cursor() > 0 ? 1 : 0;
}
void Open() // 0x586690
{
    SetName("");
    Activate();
    Cursor() = 0;
}
void Click(int index) // 0x409920
{
    Target<void(__cdecl *)(int, int)>(0x40992d)(197, index);
    std::strcpy(At<char>(aName), *At<const char *>(aSelected));
    Activate();
    Cursor() = Length();
}
// A picture: what the box shows; "(moved)": not where the game draws it, or the cursor is not after it.
std::string Picture(bool cursorAfter = true)
{
    g_drawn = {};
    const int r = Target<int(__cdecl *)(const char *, int, int, int, int, int)>(0x590355)(At<char>(aName), 176, 216, 5, 0, 0);
    Activate();
    const bool place = r == 77 && g_drawn.x == 176 && g_drawn.y == 216 && g_drawn.font == 5 && g_drawn.color == 0 && g_drawn.flag == 0;
    return place && (g_drawn.cursorAt == -1) == cursorAfter ? g_drawn.text : "(moved)";
}
void Typed(const char *text)
{
    for (; *text; ++text) {
        Type(*text);
        Picture();
    }
}

void PutU32(std::string &s, size_t at, uint32_t v)
{
    std::memcpy(s.data() + at, &v, sizeof(v));
}

const std::string kBase = "test_player_names_tmp\\";

void WriteEnglish()
{
    std::string file(28 + 8000, '\0'), texts;
    texts += std::string("first\0", 6);
    PutU32(file, 28, 0);
    PutU32(file, 32, 1);
    PutU32(file, 28 + 8 * 197, static_cast<uint32_t>(texts.size()));
    PutU32(file, 28 + 8 * 197 + 4, 42);
    for (const char *n : kNames) {
        texts += n;
        texts += '\0';
    }
    CreateDirectoryA(kBase.c_str(), nullptr);
    if (std::FILE *f = std::fopen((kBase + "Zeus_Text.eng").c_str(), "wb")) {
        file += texts;
        std::fwrite(file.data(), 1, file.size(), f);
        std::fclose(f);
    }
}

void Sentences()
{
    Use("");
    Check(Tag("Glaukon") == "Glaukon" && Tag("Glaukon", 2) == "Glaukon II" && Tag("Alex") == "Alex", "no language: as the game has it");
    Use("zh");
    Check(Tag("Glaukon") == kGlaukon, "sentence: a name of the list in the language");
    Check(Tag("Glaukon", 2) == kGlaukon + " II" && Tag("Alex", 2) == "Alex II", "sentence: ... with its title after it");
    Check(std::strcmp(At<char>(aTitled), "Alex II") == 0, "sentence: ... the game's own text of both keeps the English");
    bool all = true;
    for (int i = 0; i < 42; ++i) {
        const bool title = i == 0 || i == 21;
        all = all && Tag(kNames[i]) == (title ? std::string(kNames[i]) : g_texts["zh"][static_cast<size_t>(i)]);
    }
    Check(all, "sentence: each of the 40 names; the two titles of the lists are none");
    Check(Tag("glaukon") == "glaukon" && Tag("Glaukon2") == "Glaukon2" && Tag("Glauko") == "Glauko" && Tag("") == "" && Tag(" Glaukon") == " Glaukon",
          "sentence: another spelling is the player's own name");
    Check(Tag(std::string(31, 'G')) == std::string(31, 'G') && Tag(std::string(31, 'G'), 3) == std::string(31, 'G') + " XXVIII",
          "sentence: the longest name there can be");
    // The final score puts the one who holds the record in the player's place, and back.
    SetName("Alex");
    const std::string record = Tag("Iole");
    Check(record == g_texts["zh"][24] && Tag("Alex") == "Alex", "sentence: the one who holds the record, and the player again");
    // At once with another language, and when a language does not have the name.
    Use("nl");
    Check(Tag("Glaukon") == "Glaukoon" && Tag("Roka") == "Roka", "change: the other language's name; one it leaves as it is");
    Check(Tag("Ikeni") == "Ikeni" && Tag("Lysia") == "Lysia", "change: two names with the same translation both stay English");
    Check(Tag("Iole") == "Iole", "change: an empty translation: the English");
    Use("");
    Check(Tag("Glaukon") == "Glaukon", "change: English again");
    Use("zh");
    *At<int>(aEditor) = 1;
    Check(Tag("Glaukon") == "Glaukon", "editor: as it is");
    *At<int>(aEditor) = 0;
}

void Roster()
{
    const BYTE original[8] = {0xe8, 0x30, 0x32, 0xf8, 0xff, 0x83, 0xc4, 0x1c};
    BYTE *const call = At<BYTE>(0x5861eb);
    std::memcpy(call, original, sizeof(original));
    Check(Target<BYTE *>(0x5861eb) == At<BYTE>(0x509420), "roster: (the call goes to the game's function)");
    Check(pn::TakeRosterCall(call) && call[0] == 0xe8 && Target<BYTE *>(0x5861eb) != At<BYTE>(0x509420) &&
              std::memcmp(call + 5, original + 5, 3) == 0,
          "roster: it goes to ours; the next instruction stays");
    const auto row = [](const char *text) {
        int here = 0;
        Target<void(__cdecl *)(const char *, const void *, int, int, int, int, int)>(0x5861eb)(text, &here, 1, 2, 3, 4, 5);
        return g_row.at == &here && g_row.font == 1 && g_row.color == 2 && g_row.dx == 3 && g_row.dy == 4 && g_row.flag == 5
                   ? g_row.text
                   : std::string("(moved)");
    };
    Use("zh");
    char file[] = "Glaukon"; // the list's own text: the name a click takes
    Check(row(file) == kGlaukon && std::strcmp(file, "Glaukon") == 0, "roster: a player with a name of the list; the list stays");
    Check(row("Alex") == "Alex" && row(nullptr) == "(none)" && row("") == "", "roster: any other player; no text");
    Use("");
    Check(row("Glaukon") == "Glaukon", "roster: English");
}

void TheBox()
{
    const BYTE original[8] = {0xe8, 0xa6, 0x84, 0xf7, 0xff, 0xa1, 0xa8, 0xa6};
    BYTE *const call = At<BYTE>(0x590355);
    std::memcpy(call, original, sizeof(original));
    Check(Target<BYTE *>(0x590355) == At<BYTE>(0x508800), "box: (the call goes to the game's function)");
    Check(pn::TakeBoxCall(call) && call[0] == 0xe8 && std::memcmp(call + 5, original + 5, 3) == 0, "box: it goes to ours; the next instruction stays");
    static const core::site::Site kClick{"click", 0x40992d, {0xe8, 0x2e, 0xe7, 0x0f, 0x00, 0x8b, 0x3d, 0x60}};
    std::memcpy(At<BYTE>(0x40992d), kClick.expect, sizeof(kClick.expect));
    Check(core::lang::originals::AttachName(kClick, aSelected), "box: (the call for a name taken from the list is ours)");

    for (const char *language : {"zh", "nl"}) {
        Use(language);
        const std::string shown = g_texts[language][1];
        Open();
        Check(Picture() == "", "box: empty");
        Click(1);
        Check(Picture() == shown && Name() == "Glaukon" && Cursor() == 7, "box: a name taken: in the language, the cursor after it; in memory English");
        Check(Picture() == shown && Picture() == shown && Name() == "Glaukon", "box: ... and so in every picture");
        Click(3);
        Click(1);
        Check(Picture() == shown && Name() == "Glaukon", "box: another one taken, and this one again");
        Backspace();
        Check(Name() == "Glauko" && Picture() == "" && Name() == "" && Cursor() == 0 && Length() == 0, "box: Backspace: all of it is gone");
        Typed("Ab");
        Check(Picture() == "Ab" && Name() == "Ab", "box: ... and what is typed then is as typed");
        Click(1);
        Picture();
        Type('N');
        Check(Picture() == "N" && Name() == "N" && Cursor() == 1, "box: a letter typed: a new name, which starts with it");
        Typed("eo");
        Check(Name() == "Neo", "box: ... and goes on");
        Click(1);
        Picture();
        Type('n'); // the last letter of the name again
        Check(Picture() == "n" && Name() == "n", "box: ... also with the letter the name ends with");
        Click(1);
        Picture();
        Backspace();
        Backspace();
        Check(Picture() == "" && Name() == "", "box: Backspace twice between two pictures");
        Click(1);
        Picture();
        Left();
        Left();
        Check(Picture() == shown && Cursor() == 7, "box: the cursor stays after it");
        Delete();
        Check(Name() == "Glaukon" && Picture() == shown, "box: Enter, which deletes the letter at the cursor first, or Delete: the whole name");
        Click(1);
        Picture();
        Left();
        Type('x');
        Check(Picture() == "x" && Name() == "x", "box: the cursor moved and a letter between two pictures");
        const auto taken = [] {
            Click(1);
            Picture();
        };
        const auto is = [](const std::string &text) {
            return Picture() == text && Name() == text && Cursor() == static_cast<int>(text.size()) && Length() == Cursor();
        };
        taken();
        Cursor() = 0;
        Delete(); // Enter does this as well before the player is made
        Check(is(""), "box: Home and Enter or Delete between two pictures: nothing of the name is left");
        taken();
        Left();
        Backspace();
        Check(is(""), "box: Left and Backspace between two pictures: nothing is left");
        taken();
        Cursor() = 0;
        Type('x');
        Check(is("x"), "box: Home and a letter between two pictures: the letter");
        *At<char>(aInsert) = 1;
        taken();
        Type('n');
        Check(is("n"), "box: inserting: a letter at the end");
        taken();
        Left();
        Type('x');
        Check(is("x"), "box: inserting: Left and a letter between two pictures");
        taken();
        Cursor() = 0;
        Type('x');
        Check(is("x"), "box: inserting: Home and a letter between two pictures");
        *At<char>(aInsert) = 0;
    }

    Use("zh");
    Open();
    Picture();
    Typed("Roka");
    Check(Picture() == "Roka" && Name() == "Roka", "box: a name of the list typed: its letters while it is typed");
    Typed("na");
    Check(Picture() == "Rokana" && Name() == "Rokana", "box: ... and the player can go on");
    Left();
    Check(Picture(false) == "Rokana" && Cursor() == 5, "box: ... the cursor moves in it as in the game");
    Check(Tag("Roka") == g_texts["zh"][3], "box: ... elsewhere it is in the language");
    // A name taken, the player made with it, and the box again for the next one.
    Open();
    Click(1);
    Picture();
    Open();
    Check(Picture() == "" && Name() == "", "box: opened again: empty");
    Typed("Glaukon");
    Check(Picture() == "Glaukon", "box: ... a name taken before is forgotten");
    // In English nothing is different, whatever was taken.
    Use("");
    Open();
    Click(1);
    Check(Picture() == "Glaukon" && Name() == "Glaukon", "English: a name taken is as in the game");
    Backspace();
    Check(Picture() == "Glauko" && Name() == "Glauko", "English: ... and so is Backspace");
    Left();
    Check(Picture(false) == "Glauko" && Cursor() == 5, "English: ... and the cursor");
    Use("zh");
    Click(1);
    Picture();
    Use(""); // while it is in the box
    Check(Picture() == "Glaukon" && Name() == "Glaukon", "change: to English while a name is in the box: its letters");
    Backspace();
    Check(Picture() == "Glauko", "change: ... one by one");
    Use("zh");
    Check(Picture() == "Glauko" && Name() == "Glauko", "change: ... and back: what is left stays");
    *At<int>(aEditor) = 1;
    Click(1);
    Check(Picture() == "Glaukon", "editor: as it is");
    *At<int>(aEditor) = 0;
    // The bytes after the name's 32 are another variable's.
    Open();
    std::memset(At<char>(aName + kNameSize), 0x5a, 4);
    Click(1);
    Picture();
    Backspace();
    Picture();
    Check(*At<uint32_t>(aName + kNameSize) == 0x5a5a5a5a, "box: nothing is written after the name's 32 bytes");
}

void Faults()
{
    Use("zh");
    g_fault = true;
    Check(Tag("Glaukon") == "Glaukon", "error: the English name");
    g_fault = false;
    Check(Tag("Glaukon") == "Glaukon", "error: ... from then on");
    Open();
    Click(1);
    Check(Picture() == "Glaukon" && Name() == "Glaukon", "error: ... in the box too");
    Backspace();
    Check(Picture() == "Glauko", "error: ... with the game's own Backspace");
}

// Attach itself, last: the function it takes is the game's own bytes here, not to be called.
void Installing()
{
    const BYTE tag[8] = {0xa1, 0x68, 0x2f, 0x90, 0x00, 0x85, 0xc0, 0x74}, row[8] = {0xe8, 0x30, 0x32, 0xf8, 0xff, 0x83, 0xc4, 0x1c},
               box[8] = {0xe8, 0xa6, 0x84, 0xf7, 0xff, 0xa1, 0xa8, 0xa6};
    BYTE *const at[3] = {At<BYTE>(0x465b40), At<BYTE>(0x5861eb), At<BYTE>(0x590355)};
    const BYTE *const known[3] = {tag, row, box};
    const auto put = [&](int i) { std::memcpy(at[i], known[i], 8); };
    const auto ours = [&](int i) { return std::memcmp(at[i], known[i], 5) != 0; };
    for (int i = 0; i < 3; ++i) {
        put(i);
    }
    core::lang::setting::g_offered.clear();
    pn::Attach();
    Check(!ours(0) && !ours(1) && !ours(2), "attach: no language to choose: the game's code stays");
    core::lang::setting::g_offered.resize(1);
    at[0][7] ^= 1;
    pn::Attach();
    Check(!ours(0) && ours(1) && ours(2), "attach: the function is not as known: it stays, the two calls are ours");
    for (int i = 0; i < 3; ++i) {
        put(i);
    }
    at[1][7] ^= 1;
    at[2][7] ^= 1;
    pn::Attach();
    Check(ours(0) && !ours(1) && !ours(2), "attach: the two calls are not as known: they stay, the function is ours");
}

} // namespace

int main()
{
    std::remove("test_player_names.log");
    core_log_open(GetModuleHandleW(nullptr), "test_player_names.log");
    core::diag::InstallExceptionLog();
    void *block = VirtualAlloc(nullptr, kImageSize, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!block) {
        std::printf("no memory\n");
        return 1;
    }
    zeus::g_imageShift = reinterpret_cast<DWORD>(block) - kImageBase;
    Thunk(0x465b40, reinterpret_cast<const void *>(&GameTag));
    Thunk(0x507bf0, reinterpret_cast<const void *>(&GameString));
    Thunk(0x508060, reinterpret_cast<const void *>(&GameSelect));
    Thunk(0x508800, reinterpret_cast<const void *>(&GameDraw));
    Thunk(0x509420, reinterpret_cast<const void *>(&GameRow));
    for (const char *n : kNames) {
        g_texts[""].push_back(n);
        g_texts["zh"].push_back("\xe4\xb8\x80" + std::string(n)); // each its own
        g_texts["nl"].push_back(n);
    }
    g_texts["zh"][1] = kGlaukon;
    g_texts["nl"][1] = "Glaukoon";
    g_texts["nl"][2] = g_texts["nl"][23] = "Zelfde"; // in two lists
    g_texts["nl"][24] = "";
    WriteEnglish();
    core::lang::originals::Attach("Zeus_Text.eng", 0, 0, {nullptr, 0}, kBase);
    pn::PrepareForTest();
    Sentences();
    Roster();
    TheBox();
    Faults();
    Installing();
    DeleteFileA((kBase + "Zeus_Text.eng").c_str());
    RemoveDirectoryA(kBase.c_str());
    std::printf("\n%s (%d failure(s))\n", g_failures ? "FAILED" : "ALL PASSED", g_failures);
    return g_failures ? 1 : 0;
}
