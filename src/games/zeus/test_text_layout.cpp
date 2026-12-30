// Offline test of games/zeus/text_layout on your own Zeus.exe 2.1.4.0 (--exe <path>; nothing of it is started): its image
// lies at its own address in this program, so the game's own code can draw the side panel's two lists, with fake
// functions for the text drawing and the city below it. No game, no DLL.
//
// What is checked: every row is the known instruction; for a language with fonts of its own the numbers are ours, in any
// other the image is the game's byte for byte; a changed instruction takes only its window out; no row lies in a place
// that something else of ours changes; the lists' texts do not touch, stay in the panel and are clicked where they are
// drawn, with every number of rows; a fault puts the game's own list back; every date is one text in the language's order
// where its month was to be, every sum has the language's word for the coins; a message's title is in the middle of its
// window in every language.
#include "games/zeus/text_layout.h"

#include "core/diag/guard.h"
#include "core/lang/font_text.h"
#include "core/log.h"
#include "core/platform/exe_identity.h"
#include "games/zeus/relocation.h"
#include "games/zeus/side_panel.h"
#include "games/zeus/text_order.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace zeus::side_panel {
bool g_active = false;
bool Active() { return g_active; }
} // namespace zeus::side_panel
// Linked for the list of the fields that move (games/zeus/relocation), never called.
namespace core::output {
void SetNoticeFromFirstFrame(const char *, unsigned) {}
} // namespace core::output
namespace core::relocate {
Mode Requested(Mode unset) { return unset; }
bool Larger(Mode) { return false; }
bool Run(const Plan &, Mode, bool, bool) { return false; }
void LogLimits(const Limits &, const Limits &, bool, const char *) {}
} // namespace core::relocate
namespace zeus::larger_tables {
bool SitesMatch() { return false; }
bool Attach() { return false; }
} // namespace zeus::larger_tables
namespace zeus::save_svx {
bool Attach(bool, bool) { return false; }
} // namespace zeus::save_svx
namespace core::lang::font_text {
const char *WhyNot() { return nullptr; }
int g_side = 0;
int g_size = -1; // of every font
bool g_works = true;
OnSide::OnSide() { ++g_side; }
OnSide::OnSide(cjk::Level all) : OnSide() { g_size = static_cast<int>(all); }
OnSide::~OnSide()
{
    --g_side;
    g_size = -1;
}
bool Works() { return g_works; }
bool g_ours = false;
bool Ours(const char *) { return g_ours; }
} // namespace core::lang::font_text
namespace core::lang {
std::string FromGameFile(std::string_view text) { return std::string(text); }
} // namespace core::lang
namespace core::options::save_host {
// As a translation may have it: the era, the year, the month; after the era the month in the middle.
std::string DateText(const std::string &month, int year, const std::string &before, const std::string &after)
{
    return year < 0 ? before + " " + std::to_string(-year) + " Y " + month : after + " " + month + " " + std::to_string(year) + " Y";
}
} // namespace core::options::save_host
int g_moreRows = 0; // in a narrower row than the panel's: as if a number were to stay together
namespace core::lang::text_lines {
int Count(const char *text, int width, int font, int lineHeight, int *pitch);
} // namespace core::lang::text_lines
namespace core::lang::cjk {
bool g_fonts = false;
bool LanguageHasFonts() { return g_fonts; }
} // namespace core::lang::cjk

namespace {

namespace tl = zeus::text_layout;
using core::layout::Row;
using core::layout::Window;

constexpr DWORD kImage = 0x400000, kImageSize = 0x1211000;

int g_failures = 0;
void Check(bool ok, const char *what)
{
    if (!ok) {
        ++g_failures;
    }
    std::printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
}

template <typename T> T &G(DWORD address)
{
    return *reinterpret_cast<T *>(address);
}

// ---- the image at its own address ----

// Memory at 0x400000 can be taken in a new process only before its first instruction: this program starts itself again.
int StartAgain(const wchar_t *how)
{
    std::wstring cmd = GetCommandLineW();
    cmd += how;
    wchar_t path[MAX_PATH];
    GetModuleFileNameW(nullptr, path, MAX_PATH);
    STARTUPINFOW si{};
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(path, cmd.data(), nullptr, nullptr, TRUE, CREATE_SUSPENDED, nullptr, nullptr, &si, &pi)) {
        std::printf("FAIL  could not start again: error %lu\n", GetLastError());
        return 3;
    }
    DWORD code = 3;
    if (VirtualAllocEx(pi.hProcess, reinterpret_cast<void *>(kImage), kImageSize, MEM_RESERVE | MEM_COMMIT,
                       PAGE_EXECUTE_READWRITE) != reinterpret_cast<void *>(kImage)) {
        std::printf("FAIL  the image's address is taken: error %lu\n", GetLastError());
        TerminateProcess(pi.hProcess, 3);
    }
    else {
        ResumeThread(pi.hThread);
        WaitForSingleObject(pi.hProcess, INFINITE);
        GetExitCodeProcess(pi.hProcess, &code);
    }
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return static_cast<int>(code);
}

bool LoadExe(const char *path)
{
    HANDLE f = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE) {
        return false;
    }
    std::vector<BYTE> file(GetFileSize(f, nullptr));
    DWORD got = 0;
    const bool ok = ReadFile(f, file.data(), static_cast<DWORD>(file.size()), &got, nullptr) && got == file.size();
    CloseHandle(f);
    char sha[65] = "";
    if (ok) {
        core::exe::Sha256(file.data(), file.size(), sha);
    }
    if (std::strcmp(sha, "382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57") != 0) {
        std::printf("not Zeus.exe 2.1.4.0: %s\n", sha);
        return false;
    }
    const auto *dos = reinterpret_cast<const IMAGE_DOS_HEADER *>(file.data());
    const auto *nt = reinterpret_cast<const IMAGE_NT_HEADERS32 *>(file.data() + dos->e_lfanew);
    if (nt->OptionalHeader.ImageBase != kImage || nt->OptionalHeader.SizeOfImage != kImageSize) {
        return false;
    }
    const auto *s = IMAGE_FIRST_SECTION(nt);
    for (int i = 0; i < nt->FileHeader.NumberOfSections; ++i) {
        const DWORD n = std::min<DWORD>(s[i].SizeOfRawData, s[i].Misc.VirtualSize);
        std::memcpy(reinterpret_cast<BYTE *>(kImage) + s[i].VirtualAddress, file.data() + s[i].PointerToRawData, n);
    }
    return true;
}

// ---- fake functions ----

struct Text {
    int x, y, width; // of its letters
    int font;
    bool line;
    std::string what;
};
std::vector<Text> g_drawn;
int g_letter = 14;     // a letter's width
int g_faults = 0;      // text_get_width faults the n-th time from now
char g_text[64];
std::string g_name; // the last one asked for, group/text

} // namespace
int core::lang::text_lines::Count(const char *text, int width, int, int, int *)
{
    const int row = std::max(width / g_letter, 1);
    return (static_cast<int>(std::strlen(text)) + row - 1) / row + (width < 122 ? g_moreRows : 0);
}
namespace {

// Every text of the lists: the letters' number by its group and number, as short as the real ones.
int Letters(int group, int text)
{
    switch (group) {
    case 56: return text;               // a sentence as long as asked for
    case 157: return 2 + text % 4;      // a god
    case 59: return text < 16 ? 4 : 6;  // a god's state, a heading
    case 190: return 4 + text % 3;      // a monster
    case 58: return text == 0 ? 1 : 4;  // none, the culture
    case 133: return text == 0x11 || text == 0x12 ? 2 : 6; // headings, before a number
    default: return 3;                  // goods
    }
}
int __cdecl SetText(int group, int text)
{
    std::memset(g_text, 'x', sizeof(g_text));
    g_text[Letters(group, text)] = 0;
    G<const char *>(0xf13a60) = g_text;
    g_name = std::to_string(group) + "/" + std::to_string(text);
    return 1;
}
int __cdecl TextWidth(const char *text, int)
{
    if (g_faults > 0 && --g_faults == 0) {
        *reinterpret_cast<volatile int *>(8) = 1;
    }
    return static_cast<int>(std::strlen(text)) * g_letter;
}
void Draw(int x, int y, int width, int letters, int font, std::string what)
{
    const int own = letters * g_letter;
    g_drawn.push_back({x + (width - own) / 2, y, own, font, false, std::move(what)});
}
// A text's name: of its group if it is the one asked for last.
std::string NameOf(const char *text)
{
    return text == g_text ? g_name : "text";
}
int __cdecl LangCentered(int group, int text, int x, int y, int width, int font, int)
{
    Draw(x, y, width, Letters(group, text), font, std::to_string(group) + "/" + std::to_string(text));
    return 0;
}
int __cdecl Centered(const char *text, int x, int y, int width, int font, int, int)
{
    Draw(x, y, width, static_cast<int>(std::strlen(text)), font, NameOf(text));
    return 0;
}
// One row of the game's wrapped texts: 16 to 0xf13a6c.
int __cdecl WrappedCentered(const char *text, int x, int y, int width, int font, int)
{
    Draw(x, y, width, static_cast<int>(std::strlen(text)), font, NameOf(text));
    G<int>(0xf13a6c) += 16;
    return 16;
}
int __cdecl Plain(const char *text, int x, int y, int font, int, int)
{
    const int own = static_cast<int>(std::strlen(text)) * g_letter;
    g_drawn.push_back({x, y, own, font, false, NameOf(text)});
    G<int>(0xf13a70) += own;
    return own;
}
int g_wrappedGroup = 0, g_wrappedWidth = 0;
int __cdecl LangWrapped(int group, int text, int x, int y, int width, int font, int)
{
    const int own = Letters(group, text) * g_letter;
    g_drawn.push_back({x, y, own, font, false, std::to_string(group) + "/" + std::to_string(text)});
    g_wrappedGroup = group * 1000 + text;
    g_wrappedWidth = width;
    return 6;
}
int g_wrapped[7];
int __cdecl Wrapped(const char *, int x, int y, int width, int font, int color)
{
    const int now[] = {0, x, y, width, font, color, 0};
    std::memcpy(g_wrapped, now, sizeof(now));
    return 5;
}
int __cdecl Line(int x, int y, int columns)
{
    g_drawn.push_back({x, y, columns * 16, 0, true, "line"});
    return 0;
}
// A text at a record's place, plus dx and dy; how far the pen went is added to 0xf13a70.
void AtRecord(const short *record, int letters, int font, int dx, int dy, std::string what)
{
    const int own = letters * g_letter;
    g_drawn.push_back({record[0] + dx, record[1] + dy, own, font, false, std::move(what)});
    G<int>(0xf13a70) += own;
}
int __cdecl RecordLang(int group, int text, const short *record, int font, int, int dx, int dy)
{
    AtRecord(record, 2, font, dx, dy, std::to_string(group) + "/" + std::to_string(text));
    return 0;
}
int __cdecl RecordNumber(int, int, const char *, const short *record, int font, int, int dx, int dy)
{
    AtRecord(record, 2, font, dx, dy, "number");
    return 0;
}
int __cdecl RecordText(const char *, const short *record, int font, int, int dx, int dy, int)
{
    AtRecord(record, 3, font, dx, dy, "text");
    return 0;
}
const char *__cdecl LangString(int, int) { return "xxx"; }
int __cdecl Nothing() { return 0; }

// The city: how much there is of everything.
int g_gods = 0, g_attackers = 0, g_monsters = 0;
int __fastcall GodPresent(DWORD self, int) { return static_cast<int>((self - 0xef5dd8) / 0x34) < g_gods; }
int g_state = 5;
int __fastcall GodState(DWORD self, int, int *font, int)
{
    *font = 10;
    return g_state + static_cast<int>((self - 0xef5dd8) / 0x34) % 4; // 5..8: two of them with a percentage
}
int __fastcall One(DWORD, int, int) { return 1; }
int __fastcall Percent(DWORD, int, int, int) { return 100; }
int __fastcall Attacks(DWORD, int, int god) { return god % 2 == 0 && god / 2 < g_attackers; }
int __fastcall Always(DWORD, int) { return 1; }
int __fastcall MonsterFigure(DWORD self, int, int)
{
    const int i = static_cast<int>((self - 0xfe43f0) / 0x20);
    return i % 2 == 1 && i / 2 < g_monsters ? 1 : 0;
}
int __cdecl Attacking(int, int) { return 8; }
int __cdecl Print(char *to, const char *, ...)
{
    std::strcpy(to, "100%xx");
    return 6;
}

int __cdecl Same(int index) { return index; }
int __fastcall FirstRecord(DWORD, int, int) { return 0x3d5; }
int __cdecl NameTo(char *to, int, const void *)
{
    std::strcpy(to, "xxxxxxxx");
    return 0;
}
int __cdecl CountedTo(int count, char *to, int)
{
    std::strcpy(to, "xxxxxx");
    return count;
}
int __fastcall Rating(DWORD, int, int kind) { return kind * 20; }
int __fastcall PlainFont(DWORD, int, int) { return 15; }

std::map<DWORD, std::array<BYTE, 5>> g_real; // what a fake is written over
void Real(DWORD address)
{
    const auto was = g_real.find(address);
    if (was != g_real.end()) {
        std::memcpy(reinterpret_cast<void *>(address), was->second.data(), was->second.size());
    }
}

template <typename F> void Fake(DWORD address, F *function)
{
    BYTE *at = reinterpret_cast<BYTE *>(address);
    std::array<BYTE, 5> was;
    std::memcpy(was.data(), at, was.size());
    g_real.emplace(address, was); // the first time only
    at[0] = 0xe9;
    const DWORD to = reinterpret_cast<DWORD>(function) - (address + 5);
    std::memcpy(at + 1, &to, 4);
}

void Fakes()
{
    Fake(0x508060, &SetText);
    Fake(0x507da0, &TextWidth);
    Fake(0x508d40, &LangCentered);
    Fake(0x508670, &Centered);
    Fake(0x509020, &LangWrapped);
    Fake(0x5090a0, &Wrapped);
    Fake(0x5086e0, &WrappedCentered);
    Fake(0x508800, &Plain);
    Fake(0x49b920, &Same);
    Fake(0x5875a0, &FirstRecord);
    Fake(0x587660, &Nothing);
    Fake(0x5876c0, &NameTo);
    Fake(0x51b980, &CountedTo);
    Fake(0x565d40, &Rating);
    Fake(0x40fd10, &PlainFont);
    Fake(0x59f600, &Line);
    Fake(0x5092d0, &RecordLang);
    Fake(0x509370, &RecordNumber);
    Fake(0x509420, &RecordText);
    Fake(0x507bf0, &LangString);
    Fake(0x5bb490, &Nothing);
    Fake(0x5baaf0, &Nothing);
    Fake(0x4e8bf0, &GodPresent);
    Fake(0x4f0130, &GodState);
    Fake(0x53eca0, &Percent);
    Fake(0x5cb68e, &Print);
    Fake(0x587000, &Attacks);
    Fake(0x586e50, &One);
    Fake(0x587080, &One);
    Fake(0x4ea490, &Always);
    Fake(0x52f1d0, &MonsterFigure);
    Fake(0x4e1b20, &Attacking);
    static DWORD fonts[64]; // a font's number is its place here
    for (DWORD i = 0; i < 32; ++i) {
        fonts[2 * i + 1] = i;
    }
    G<DWORD *>(0x12afbec) = fonts;
    G<int>(0x12bc820) = 17;
    G<int>(0x10dff34) = 1000; // sidebar_x
    G<BYTE>(0xffa52c) = 4;
    G<BYTE>(388 + 0xdbd796) = 1; // the monsters' figure
}

std::vector<BYTE> Image()
{
    return std::vector<BYTE>(reinterpret_cast<BYTE *>(0x401000), reinterpret_cast<BYTE *>(0x401000) + 0x24d000);
}

// ---- the lists as the game draws them ----

struct Panel {
    int end;       // the first row of its lower frame
    bool tall;
};
constexpr Panel kGame{297, false}, kPericles{329, true};
constexpr int kX = 1000;

void DrawList(DWORD function)
{
    g_drawn.clear();
    reinterpret_cast<void(__cdecl *)()>(function)();
}

// The rows a text's letters have: a font's from its y (first, the one after the last). A line has three.
constexpr int kLineRows = 3;
struct Letter {
    int from, to;
};
constexpr Letter kPlain{-1, 11}, kSmall{-3, 9};

Letter Ink(const Text &t)
{
    if (t.line) {
        return {0, kLineRows};
    }
    return t.font == 8 || (t.font >= 10 && t.font <= 14) ? kSmall : kPlain;
}

// No text touches another or a line, or leaves the panel; its first row for letters is 78, or the 20 more a button takes.
// joined: how far the game itself puts a text into the end of the one before it, in the same row.
bool Apart(int end, const char *where, int buttons = 1, int joined = 0)
{
    bool ok = true;
    for (size_t i = 0; i < g_drawn.size(); ++i) {
        const Text &a = g_drawn[i];
        const int aFrom = a.y + Ink(a).from, aTo = a.y + Ink(a).to;
        if (a.font == 0 && !a.line) {
            std::printf("  %s: %s has no font\n", where, a.what.c_str());
            ok = false;
        }
        if (aFrom < 58 + 20 * buttons || aTo > end || a.x < kX + 0x2d - 4 || a.x + a.width > kX + 0x2d + 144) {
            std::printf("  %s: %s at %d, %d (%d wide) is outside\n", where, a.what.c_str(), a.x - kX, a.y, a.width);
            ok = false;
        }
        for (size_t k = 0; k < i; ++k) {
            const Text &b = g_drawn[k];
            const int bFrom = b.y + Ink(b).from, bTo = b.y + Ink(b).to;
            const int over = a.y == b.y ? joined : 0;
            if (aFrom < bTo && bFrom < aTo && a.x + over < b.x + b.width && b.x + over < a.x + a.width) {
                std::printf("  %s: %s at %d and %s at %d touch\n", where, a.what.c_str(), a.y, b.what.c_str(), b.y);
                ok = false;
            }
        }
    }
    return ok;
}

// Which record (from 1) of the table the panel's input reads is under the mouse; the two reads name the same one.
int Clicked(DWORD push, DWORD pushClick, int count, int baseX, int baseY, int x, int y)
{
    G<int>(0xf2a738) = x;
    G<int>(0xf2a734) = y;
    const DWORD table = G<DWORD>(push + 1);
    if (table != G<DWORD>(pushClick + 1)) {
        return -1;
    }
    return reinterpret_cast<int(__cdecl *)(int, int, DWORD, int)>(0x432300)(baseX, baseY, table, count);
}

// n goods, a third of them of each kind, and one that the list leaves out.
void Goods(int n, const int (&kinds)[3], bool another)
{
    G<int>(0x10dfe3c) = n + another;
    G<int>(0x10dfe40 + 4 * n) = 0xf;
    G<int>(0x1607ec4 + 0xf * 0x60) = 5;
    for (int i = 0, id = 1; i < n; ++i, ++id) {
        while (id == 0xf || id == 0x16 || id == 0x10 || id == 0x19) {
            ++id;
        }
        G<int>(0x10dfe40 + 4 * i) = id;
        G<int>(0x1607ec4 + id * 0x60) = kinds[i * 3 / n];
    }
}

void GoodsList(Panel p, const int (&kinds)[3], bool another)
{
    zeus::side_panel::g_active = p.tall;
    tl::ApplyForTest(true);
    bool apart = true, clicked = true, most = true, first = true;
    std::string pitches;
    for (int n = 1; n <= 16; ++n) {
        Goods(n, kinds, another);
        g_letter = 9;
        DrawList(0x517f50);
        char where[32];
        std::snprintf(where, sizeof(where), "%d goods", n);
        // 16 goods in the shorter panel: the two lines have no room of their own, they lie under the letters' edges.
        const bool full = !p.tall && n == 16;
        if (full) {
            std::vector<Text> all = g_drawn;
            for (Text &t : g_drawn) {
                t.y += t.line ? 1 : 0;
            }
            std::erase_if(g_drawn, [](const Text &t) { return t.line; });
            apart = Apart(p.end, where) && apart;
            g_drawn = all;
        }
        else {
            apart = Apart(p.end, where) && apart;
        }
        std::vector<int> rows; // their y, one each
        int lines = 0;
        for (const Text &t : g_drawn) {
            if (t.line) {
                ++lines;
            }
            else if (rows.empty() || rows.back() != t.y) {
                rows.push_back(t.y);
            }
        }
        const int pitch = rows.size() > 1 ? rows[1] - rows[0] : 14; // the first two are the heading and a good
        const int below = !g_drawn.empty() && std::any_of(g_drawn.begin(), g_drawn.end(), [&](const Text &t) {
            return t.line && t.y > rows.back();
        });
        // A full panel: what is left for the lines, up to the last row's letters or the line below them.
        const int left = p.end - 81 - kSmall.to - 12 * static_cast<int>(rows.size() - 1) - 3 * below;
        const int withLine = full && lines > below ? 12 + std::clamp(left / (lines - below), 0, 3) : 15;
        pitches += " " + std::to_string(pitch);
        for (size_t i = 0; i < rows.size(); ++i) {
            for (int y = rows[i] + kSmall.from; y < rows[i] + kSmall.to; ++y) {
                const int r = Clicked(0x517705, 0x517732, 18, kX + 0x3b, G<BYTE>(0x51770e), kX + 0x60, y);
                clicked = clicked && r >= 1 && r <= 18 && (r == static_cast<int>(i) + 1);
            }
            const auto line = std::find_if(g_drawn.begin(), g_drawn.end(), [&](const Text &t) {
                return t.line && i > 0 && t.y > rows[i - 1] && t.y < rows[i];
            });
            most = most && (i == 0 || rows[i] - rows[i - 1] == (line != g_drawn.end() ? withLine : pitch));
        }
        if (pitch < 14) {
            const int inside = lines - below;
            const int last = rows.front() + static_cast<int>(rows.size() - 1 - inside) * (pitch + 1) + inside * 15 +
                             kSmall.to + 3 * below;
            most = most && last > p.end; // one more a row would not do
        }
        most = most && (n < 3 || kinds[1] == kinds[0] || lines == 2);
        // From 87 as the other panels' texts, higher (81 at most) only where the last row needs it.
        const int lastRow = rows.back() + kSmall.to + 3 * below;
        first = first && rows.front() >= 81 && rows.front() <= 87 && (rows.front() == 87 || full || lastRow == p.end);
    }
    std::printf("  %s panel, 1 to 16 goods of kinds %d, %d, %d: rows apart by%s\n", p.tall ? "longer" : "shorter", kinds[0],
                kinds[1], kinds[2], pitches.c_str());
    Check(apart, "goods: no text touches another or a line, none leaves the panel");
    Check(clicked, "goods: every row of a text's letters is its own row for the mouse");
    Check(most, "goods: the same distance everywhere (15 with a line between), the most there is room for");
    Check(first, "goods: the first row as far from the frame as there is room for, 87 at most");
}

void GodsList(Panel p, int buttons, bool print)
{
    zeus::side_panel::g_active = p.tall;
    tl::ApplyForTest(true);
    G<int>(0xf9fff8) = buttons;
    // The drawing's own start, and the two the mouse is compared with.
    const int start = G<signed char>(0x51a5ee), from = (buttons * 5 + start) * 4;
    bool apart = true, clicked = G<signed char>(0x517750) == start && G<signed char>(0x517784) == start, middle = true,
         names = true;
    for (g_letter = 10; g_letter <= 12; ++g_letter) {
        for (int all = 0; all < 5 * 5 * 4; ++all) {
            g_gods = all % 5;
            g_attackers = all / 5 % 5;
            g_monsters = all / 25;
            DrawList(0x51a5d0);
            char where[64];
            std::snprintf(where, sizeof(where), "%d gods, %d attack, %d monsters", g_gods, g_attackers, g_monsters);
            apart = Apart(p.end, where, buttons) && apart;
            if (print && all == 99 && g_letter == 12) {
                for (const Text &t : g_drawn) {
                    std::printf("  %-7s x %3d..%3d  y %d\n", t.what.c_str(), t.x - kX, t.x + t.width - kX, t.y);
                }
            }
            int name = 0, state = 0, attacker = 0, monster = 0, attackersFrom = 0, left = 0;
            for (const Text &t : g_drawn) {
                int row = 0;
                if (t.what == "59/16") {
                    attackersFrom = t.y;
                }
                if (t.what.rfind("157/", 0) == 0) {
                    names = names && t.what == "157/" + std::to_string(attackersFrom ? 2 * attacker : name);
                    left = t.x;
                    row = attackersFrom ? 9 + attacker++ : 1 + 2 * name++;
                }
                else if (t.what == "text" || t.what == "59/5" || t.what == "59/6") {
                    // Both together are in the middle.
                    middle = middle && (t.x + t.width - left > 140 || std::abs(left + t.x + t.width - 2 * (kX + 0x2d) - 140) <= 1);
                    row = 2 + 2 * state++;
                }
                else if (t.what.rfind("190/", 0) == 0) {
                    row = 13 + monster++;
                }
                else {
                    middle = middle && (t.line || std::abs(2 * t.x + t.width - 2 * (kX + 0x2d) - 140) <= 1);
                    continue;
                }
                for (int y = t.y + kSmall.from; y < t.y + kSmall.to; ++y) {
                    for (int x : {t.x, t.x + t.width - 1}) {
                        const int inside = std::clamp(x, kX + 0x37, kX + 0x37 + 122); // the records are 123 wide
                        clicked = clicked && Clicked(0x517753, 0x51777c, 15, kX + 0x37, from, inside, y) == row;
                    }
                }
            }
            clicked = clicked && name == g_gods && state == g_gods && attacker == g_attackers && monster == g_monsters;
        }
    }
    Check(apart, "gods: no text touches another or the line, none leaves the panel (100 cities, 3 letter widths)");
    Check(clicked, "gods: a name and its state are two places for the mouse, each where it is drawn; all others too");
    Check(middle, "gods: the headings are in the middle, a name and its state together too");
    Check(names, "gods: every god by its own name");
}

// The rows of the lists that only had their numbers changed, drawn by the game: n monuments (5 buttons' room at most).
void MonumentList(Panel p)
{
    zeus::side_panel::g_active = p.tall;
    tl::ApplyForTest(true);
    G<int>(0xf9fff8) = 1;
    g_letter = 9;
    bool apart = true, clicked = true;
    for (int n = 0; n <= 15; ++n) {
        BYTE *built = &G<BYTE>(0x665c7c);
        std::memset(built, 0, 75);
        for (int i = 0, left = n; left > 0; ++i) {
            if ((i < 10 || i >= 64) && i != 4 && i != 9) {
                built[i] = 1;
                --left;
            }
        }
        DrawList(0x51bee0);
        char where[32];
        std::snprintf(where, sizeof(where), "%d monuments", n);
        apart = Apart(p.end, where) && apart;
        const int base = 20 + G<int>(0x51782a);
        clicked = clicked && base == 20 + G<int>(0x51785b) && static_cast<int>(g_drawn.size()) == std::max(n, 1) + 1;
        for (int i = 1; i < static_cast<int>(g_drawn.size()) && n; ++i) {
            for (int y = g_drawn[i].y + kSmall.from; y < g_drawn[i].y + kSmall.to; ++y) {
                clicked = clicked && Clicked(0x517817, 0x517848, 15, kX + 0x35, base, kX + 0x60, y) == i;
            }
        }
    }
    Check(apart, "monuments, 0 to 15: no text touches another, none leaves the panel");
    Check(clicked, "monuments: every row of a text's letters is its own row for the mouse");
}

void PyramidList(Panel p)
{
    zeus::side_panel::g_active = p.tall;
    tl::ApplyForTest(true);
    G<int>(0xf9fff8) = 1;
    G<int>(0x6aa4e0) = 1; // the map of the pyramids (0x4200f0)
    G<short>(0x902bb0) = 1;
    g_letter = 9;
    bool apart = true, clicked = true;
    for (int n = 0; n <= 6; ++n) {
        G<int>(0x91ebf8) = n - 1;
        for (int i = 0; i < n; ++i) {
            G<BYTE>(0x92e658 + i * 0x118) = 1;
            G<short>(0x92e668 + i * 0x118) = 0x64;
        }
        DrawList(0x51c330);
        char where[32];
        std::snprintf(where, sizeof(where), "%d pyramids", n);
        apart = Apart(p.end, where) && apart;
        const int base = 20 + G<int>(0x5177c5);
        clicked = clicked && base == 20 + G<int>(0x5177fa) && static_cast<int>(g_drawn.size()) == 2 * n + 4;
        for (int i = 0; i < 2 * n && clicked; ++i) {
            const Text &t = g_drawn[1 + i];
            for (int y = t.y + kSmall.from; y < t.y + kSmall.to; ++y) {
                clicked = clicked && Clicked(0x5177b2, 0x5177e7, 6, kX + 0x35, base, kX + 0x60, y) == i / 2 + 1;
            }
        }
    }
    G<int>(0x6aa4e0) = 0;
    Check(apart, "pyramids, 0 to 6: no text touches another, none leaves the panel");
    Check(clicked, "pyramids: every row of their two texts is their own row for the mouse");
}

void CulturePanels()
{
    zeus::side_panel::g_active = false;
    tl::ApplyForTest(true);
    G<int>(0xf9fff8) = 5;
    g_letter = 9;
    G<int>(0x6aa4e0) = 0;
    G<short>(0x902c50) = -1;
    DrawList(0x519fa0);
    bool ok = Apart(kGame.end, "culture", 5) && g_drawn.size() == 10;
    G<short>(0x902c50) = 0; // each rating behind another text
    DrawList(0x519fa0);
    ok = Apart(kGame.end, "culture, two ratings", 5, 4) && g_drawn.size() == 14 && ok;
    DrawList(0x519d50);
    ok = Apart(kGame.end, "science", 5) && g_drawn.size() == 10 && ok;
    G<int>(0xf9fff8) = 1;
    Check(ok, "the culture and the science panels: no text touches another or the line, none leaves the panel");
}

// Ours are the game's records but for the rows' places.
void Copies()
{
    tl::ApplyForTest(true);
    const struct {
        DWORD game, push;
        int count;
    } tables[] = {{0x63da48, 0x517705, 18}, {0x63ee08, 0x517753, 15}, {0x63f058, 0x517817, 15}, {0x63efb0, 0x5177b2, 6}, {0x644c00, 0x596e0c, 16}};
    bool same = true;
    for (const auto &t : tables) {
        const DWORD ours = G<DWORD>(t.push + 1);
        same = same && ours != t.game;
        for (int i = 0; i < t.count; ++i) {
            const DWORD a = ours + 0x1c * i, b = t.game + 0x1c * i;
            const bool parted = t.game == 0x63ee08 && i < 8; // a god's name and state share a row
            same = same && std::memcmp(&G<BYTE>(a + 8), &G<BYTE>(b + 8), 0x14) == 0 &&
                   (parted || (G<short>(a) == G<short>(b) && G<short>(a + 4) == G<short>(b + 4)));
        }
    }
    Check(same, "the records of the mouse's rows: only their places are ours");
}

// ---- the rows ----

int g_windowCount = 0;
const Window *g_windows = nullptr;
int g_ofAllCount = 0;
const Window *g_ofAll = nullptr; // what every language gets
std::vector<Window> g_every;     // both
std::vector<BYTE> g_game;        // the game's bytes, before anything of ours

// An image with the game's own numbers in the rows that every language gets; how many rows.
int GamesNumbers(std::vector<BYTE> &image)
{
    int numbers = 0;
    for (int v = 0; v < g_ofAllCount; ++v) {
        for (int k = 0; k < g_ofAll[v].count; ++k, ++numbers) {
            const Row &o = g_ofAll[v].rows[k];
            for (DWORD a = o.address + o.size - o.width; a < o.address + o.size; ++a) {
                image[a - 0x401000] = g_game[a - 0x401000];
            }
        }
    }
    return numbers;
}

void AllRows()
{
    g_game = Image();
    const auto &t = tl::TheTable();
    const Row *wrong = t.Wrong();
    if (wrong) {
        std::printf("  0x%lx\n", static_cast<unsigned long>(wrong->address));
    }
    bool apart = !wrong && !tl::TableOfAll().Wrong();
    for (int w = 0; w < g_windowCount; ++w) {
        for (int i = 0; i < g_windows[w].count; ++i) {
            for (int v = 0; v < g_ofAllCount; ++v) {
                for (int k = 0; k < g_ofAll[v].count; ++k) {
                    const Row &r = g_windows[w].rows[i], &o = g_ofAll[v].rows[k];
                    apart = apart && (r.address >= o.address + o.size || o.address >= r.address + r.size);
                }
            }
        }
    }
    Check(apart, "no two rows share a byte");
    tl::Apply();
    // The game's bytes in such a language: all but the numbers of the rows that every language gets, five about the workers
    // of the stores and three about the titles.
    const std::vector<BYTE> plain = Image();
    std::vector<BYTE> but = plain;
    const int numbers = GamesNumbers(but);
    Check(but == g_game && plain != g_game && t.RowsChanged() == 0 && numbers == 8 && tl::TableOfAll().RowsChanged() == 8,
          "a language without fonts of its own: the game's bytes but for the workers of the stores and the titles");
    core::lang::cjk::g_fonts = true;
    bool all = true, same = true;
    for (int tall = 0; tall < 2; ++tall) {
        zeus::side_panel::g_active = tall != 0;
        core::lang::cjk::g_fonts = true;
        tl::Apply();
        for (int w = 0; w < g_windowCount; ++w) {
            if (!t.Written(w)) {
                std::printf("  not written: %s\n", g_windows[w].name);
                all = false;
            }
        }
        const std::vector<BYTE> ours = Image();
        tl::Apply();
        same = same && Image() == ours;
        int outside = 0;
        for (size_t i = 0; i < plain.size(); ++i) {
            if (ours[i] != plain[i]) {
                const DWORD a = 0x401000 + static_cast<DWORD>(i);
                bool named = false;
                for (int w = 0; w < g_windowCount && !named; ++w) {
                    for (int k = 0; k < g_windows[w].count && !named; ++k) {
                        const Row &r = g_windows[w].rows[k];
                        named = a >= r.address + r.size - r.width && a < r.address + r.size;
                    }
                }
                outside += !named;
            }
        }
        same = same && outside == 0;
        core::lang::cjk::g_fonts = false;
        tl::Apply();
        same = same && Image() == plain;
    }
    Check(all, "every window's instructions are the known ones: all written");
    Check(same, "again the same, only the rows' numbers changed, and back byte for byte");
}

void EachWindowAlone()
{
    bool only = true;
    int rows = 0;
    for (int w = 0; w < g_windowCount; ++w) {
        for (int i = 0; i < g_windows[w].count; ++i, ++rows) {
            for (int k = 0; k < g_windows[w].rows[i].size; ++k) {
                BYTE &b = G<BYTE>(g_windows[w].rows[i].address + k);
                b ^= 1;
                tl::ApplyForTest(true);
                for (int v = 0; v < g_windowCount; ++v) {
                    only = only && tl::TheTable().Written(v) == (v != w);
                }
                tl::ApplyForTest(false);
                b ^= 1;
            }
        }
    }
    std::printf("  %d rows in %d windows\n", rows, g_windowCount);
    Check(only, "an instruction that is not the known one: only its window stays the game's");
    // The windows every language gets are written already: only what stands before their numbers can be another here.
    const int every = tl::TableOfAll().RowsChanged();
    bool all = true;
    for (int w = 0; w < g_ofAllCount; ++w) {
        all = all && tl::TableOfAll().Written(w);
        for (int i = 0; i < g_ofAll[w].count; ++i) {
            const auto alone = [&] {
                bool others = tl::TableOfAll().RowsChanged() == every - g_ofAll[w].count;
                for (int v = 0; v < g_ofAllCount; ++v) {
                    others = others && tl::TableOfAll().Written(v) == (v != w);
                }
                return others;
            };
            BYTE &b = G<BYTE>(g_ofAll[w].rows[i].address);
            b ^= 1;
            tl::ApplyForTest(true);
            all = all && alone() && tl::TheTable().Written(0);
            tl::ApplyForTest(false);
            all = all && alone();
            b ^= 1;
            tl::ApplyForTest(false);
            all = all && tl::TableOfAll().Written(w) && tl::TableOfAll().RowsChanged() == every;
        }
    }
    Check(all, "the same for the windows that every language gets");
}

void Elsewhere()
{
    // The fields that the moved tables rewrite: not one of our numbers.
    const auto &p = zeus::relocation::Plan();
    int shared = 0;
    for (const Window &w : g_every) {
        for (int i = 0; i < w.count; ++i) {
            const Row &r = w.rows[i];
            for (int f = 0; f < p.fieldCount; ++f) {
                shared += p.fields[f].address < r.address + r.size && r.address < p.fields[f].address + 4;
            }
        }
    }
    Check(shared == 0, "no row lies on a field of the tables that move");
}

const void *Ours(DWORD address)
{
    for (const Window &w : g_every) {
        for (int i = 0; i < w.count; ++i) {
            if (w.rows[i].address == address) {
                return w.rows[i].ours;
            }
        }
    }
    return nullptr;
}

void Race()
{
    tl::ApplyForTest(true);
    using Text_fn = int(__cdecl *)(const char *, int, int, int, int, int);
    const auto f = reinterpret_cast<Text_fn>(const_cast<void *>(Ours(0x56eeff)));
    Check(f("a", 11, 12, 400, 14, 15) == 5 && g_wrapped[1] == 11 && g_wrapped[2] == 12 && g_wrapped[3] == 368 &&
              g_wrapped[4] == 14 && g_wrapped[5] == 15,
          "race track: a text wrapped 32 pixels earlier, all else as given");
    using Lang_fn = int(__cdecl *)(int, int, int, int, int, int, int);
    bool lang = true;
    for (DWORD a : {0x56ea83, 0x56ead9, 0x56eb39, 0x56ebaa, 0x56ec5e, 0x56ee87}) {
        g_drawn.clear();
        lang = lang && reinterpret_cast<Lang_fn>(const_cast<void *>(Ours(a)))(9, 7, 11, 12, 400, 14, 15) == 6 &&
               g_wrappedGroup == 9007 && g_wrappedWidth == 368 && g_drawn[0].x == 11 && g_drawn[0].y == 12 && g_drawn[0].font == 14;
    }
    Check(lang, "race track: the same for the texts of a group");
}

int g_panels = 0;
int __cdecl DrawPanel()
{
    ++g_panels;
    return 1;
}

void PanelChanges()
{
    Fake(0x517480, &DrawPanel);
    zeus::side_panel::g_active = false;
    core::lang::cjk::g_fonts = true;
    tl::Apply();
    const int before = G<signed char>(0x51c0f8);
    zeus::side_panel::g_active = true;
    const auto draw = reinterpret_cast<int(__cdecl *)()>(const_cast<void *>(Ours(0x517c99)));
    const bool drawn = draw() == 1 && g_panels == 1;
    Check(before == 13 && drawn && G<signed char>(0x51c0f8) == 14,
          "the side panel changed: the monuments' rows follow before it is drawn again");
}

std::vector<int> g_none;
int __cdecl NoneText(int a, int b, int c, int d, int e, int f, int g, int h, int i)
{
    g_none = {a, b, c, d, e, f, g, h, i};
    return 21;
}

// "None" of the military report's two lists: 4 lower, all else as given.
void NoCompany()
{
    Fake(0x512b50, &NoneText);
    tl::ApplyForTest(true);
    using Text_fn = int(__cdecl *)(int, int, int, int, int, int, int, int, int);
    bool good = true;
    for (DWORD a : {0x592d4a, 0x59301d}) {
        g_none.clear();
        const int back = reinterpret_cast<Text_fn>(const_cast<void *>(Ours(a)))(0x3a, 0x37, 11, 12, 13, 14, 15, 16, 17);
        good = good && back == 21 && g_none == std::vector<int>{0x3a, 0x37, 11, 16, 13, 14, 15, 16, 17};
    }
    Check(good, "military report: \"none\" 4 below its place, clear of the heading");
}

// What a function of ours handed on: its numbers in their order.
std::vector<int> g_given;
template <typename... T> int __cdecl Given(T... value)
{
    g_given = {static_cast<int>(value)...};
    return 21;
}
int __cdecl GivenText(const char *text, int x, int y, int width, int font, int color)
{
    g_given = {text[0], x, y, width, font, color};
    return 21;
}
int __cdecl GivenSigned(int number, int before, const char *after, int x, int y, int font, int color)
{
    g_given = {number, before, after[0], x, y, font, color};
    return 21;
}

template <typename... T> bool Hands(DWORD address, const std::vector<int> &expected, T... value)
{
    g_given.clear();
    const int back = reinterpret_cast<int(__cdecl *)(T...)>(const_cast<void *>(Ours(address)))(value...);
    if (back != 21 || g_given != expected) {
        std::printf("  0x%lx:", static_cast<unsigned long>(address));
        for (int v : g_given) {
            std::printf(" %d", v);
        }
        std::printf("\n");
        return false;
    }
    return true;
}

// The sentences of the side panel: inside its frame (sidebar_x + 0x36 .. + 0xb0), around the middle they have.
void SideSentences()
{
    Fake(0x5086e0, &GivenText);
    Fake(0x509060, &Given<int, int, int, int, int, int, int>);
    tl::ApplyForTest(true);
    bool good = true;
    for (DWORD a : {0x51855b, 0x5185cb, 0x518643, 0x51887c}) {
        good = Hands(a, {'a', 1054, 12, 122, 14, 15}, "a", 1045, 12, 140, 14, 15) && good;
        good = Hands(a, {'a', 1053, 12, 122, 14, 15}, "a", 1045, 12, 139, 14, 15) && good;
        good = Hands(a, {'a', 1070, 12, 96, 14, 15}, "a", 1070, 12, 96, 14, 15) && good;
    }
    for (DWORD a : {0x51961d, 0x5196b3, 0x5196f1, 0x519736, 0x51978f, 0x519812, 0x519aa5, 0x519ae0, 0x519b0b, 0x519b60,
                    0x518d11, 0x518da7, 0x518df6, 0x518e2f, 0x519bc1, 0x519da4, 0x51a041, 0x51bf5d}) {
        good = Hands(a, {9, 7, 1054, 12, 122, 14, 15}, 9, 7, 1045, 12, 140, 14, 15) && good;
        good = Hands(a, {9, 7, 1054, 12, 122, 14, 15}, 9, 7, 1055, 12, 120, 14, 15) && good;
        good = Hands(a, {9, 7, 1065, 12, 100, 14, 15}, 9, 7, 1065, 12, 100, 14, 15) && good;
    }
    Check(good, "the side panel's sentences: as wide as its frame, in the same middle; a narrower one as given");
    // Ten letters of 12 fit a row. Twelve: 7 and 5, not 10 and 2.
    g_letter = 12;
    const char *twelve = "abcdefghijkl", *thirty = "abcdefghijklmnopqrstuvwxyzabcd";
    good = Hands(0x51855b, {'a', 1072, 12, 86, 14, 15}, twelve, 1045, 12, 140, 14, 15);
    good = Hands(0x519aa5, {56, 12, 1072, 12, 86, 14, 15}, 56, 12, 1045, 12, 140, 14, 15) && good;
    good = Hands(0x519aa5, {56, 10, 1054, 12, 122, 14, 15}, 56, 10, 1045, 12, 140, 14, 15) && good; // one row
    good = Hands(0x519aa5, {56, 19, 1054, 12, 122, 14, 15}, 56, 19, 1045, 12, 140, 14, 15) && good; // two full ones
    good = Hands(0x51855b, {'a', 1054, 12, 122, 14, 15}, thirty, 1045, 12, 140, 14, 15) && good;
    g_moreRows = 1;
    good = Hands(0x51855b, {'a', 1054, 12, 122, 14, 15}, twelve, 1045, 12, 140, 14, 15) && good;
    g_moreRows = 0;
    Fake(0x5086e0, &WrappedCentered);
    Check(good, "a sentence of two rows: about as much in each, and never a third row for it");
}

// A text ends 8 pixels left of its button, however long it is. The buttons, from the window's corner: the game's records
// and the 2 empty columns of the arrow's picture.
void BesideButtons()
{
    Fake(0x508d90, &Given<int, int, int, int, int, int>);
    tl::ApplyForTest(true);
    const struct {
        DWORD address;
        int text, button; // where the game puts the text, where its button is
    } places[] = {{0x4247e1, 0x9a, 0xe2}, {0x424819, 0x54, 0xe2}, {0x424ffd, 0x174, 0x1d2}, {0x52ec78, 0x1d2, 0x236}};
    bool good = true;
    for (g_letter = 6; g_letter <= 14; g_letter += 4) {
        for (const auto &p : places) {
            for (int group : {157, 59}) { // 2 and 4 letters
                const int width = Letters(group, 0) * g_letter;
                good = Hands(p.address, {group, 0, p.button - 8 - width, 12, 14, 15}, group, 0, p.text, 12, 14, 15) && good;
            }
        }
    }
    Check(good, "a text beside its button ends 8 pixels before it, a short one too");
}

int g_needed = 0;
int __cdecl Model(int kind, int what) { return kind == 0x39 && what == 5 ? g_needed : 1000; }

// How many work in a store: in the middle beside the picture, or higher when the reason why they are too few is below.
void StoreWorkers()
{
    Fake(0x433d50, &Model);
    Fake(0x508dd0, &Given<int, int, int, int, int, int, int>);
    Fake(0x508f00, &GivenSigned);
    Fake(0x508d90, &Given<int, int, int, int, int, int>);
    BYTE *building = &G<BYTE>(0x92e668 + 3 * 0x118);
    G<int>(0xffa158) = 3;
    *reinterpret_cast<short *>(building) = 0x39;
    *reinterpret_cast<short *>(building + 0x30) = 7;
    bool good = true;
    const struct {
        int needed;
        BYTE none;
        int down;
    } cases[] = {{12, 0, 3}, {8, 0, 3}, {7, 0, 12}, {0, 0, 12}, {12, 1, 12}};
    for (bool ownFonts : {true, false}) {
        tl::ApplyForTest(ownFonts);
        for (const auto &c : cases) {
            g_needed = c.needed;
            building[0xca] = c.none;
            good = Hands(0x5b1f0e, {8, 12, 7, 11, 100 + c.down, 14, 15}, 8, 12, 7, 11, 100, 14, 15) && good;
            good = Hands(0x5b1f62, {7, 40, 'a', 11, 100 + c.down, 14, 15}, 7, 40, "a", 11, 100, 14, 15) && good;
            good = Hands(0x5b1f7a, {69, 0, 11, 100 + c.down, 14, 15}, 69, 0, 11, 100, 14, 15) && good;
        }
        good = good && G<signed char>(0x5b1f95) == 0x1a && G<signed char>(0x5b350a) == 0x15;
    }
    // The rows of the letters, from the frame's top at 0: the picture is in 6..38, the reason's text at 5 + 0x15 = 26.
    const int alone = 5 + 12, first = 5 + 3, reason = G<signed char>(0x5b1f95);
    good = good && alone - 2 + alone + 12 == 6 + 38 && first - 2 >= 6 && first + 12 < reason - 2;
    // The game's letters: brackets one row higher and lower.
    good = good && first - 3 >= 3 && first + 13 < reason - 2;
    building[0xca] = 0;
    Check(good, "a store's workers: beside the middle of the picture; above the reason when they are too few");
}

// text_get_width of the title's font: a letter as wide as text_draw goes on and 1 more, a blank 10; nothing for a sign
// without a letter. A text in a language's own font: as it is drawn.
int LetterWidth(char c) { return c == '~' ? 0 : 7 + c % 9; }
int __cdecl TitleWidth(const char *text, int)
{
    int all = 0;
    for (; *text; ++text) {
        all += core::lang::font_text::g_ours ? 24 : *text == ' ' ? 10 : LetterWidth(*text) ? LetterWidth(*text) + 1 : 0;
    }
    return all;
}
int DrawnTitle(const std::string &text)
{
    int all = 0;
    for (char c : text) {
        all += core::lang::font_text::g_ours ? 24 : c < ' ' ? 0 : c == ' ' || c == '_' || c == '#' || !LetterWidth(c) ? 8 : LetterWidth(c);
    }
    return all;
}
struct TitleCall {
    std::string text;
    int start, y, width, font, color, flag;
} g_title;
// text_draw_centered_str as the game has it, up to its text_draw.
int __cdecl CenteredTitle(const char *text, int x, int y, int width, int font, int color, int flag)
{
    g_title = {text, x + std::max((width - TitleWidth(text, font)) / 2, 0), y, width, font, color, flag};
    return 33;
}

// The title of a help page or a message: in the middle of its window, however long; one that is wider than the window where
// the game has it.
void Titles()
{
    Fake(0x507da0, &TitleWidth);
    Fake(0x508670, &CenteredTitle);
    using Title_fn = int(__cdecl *)(const char *, int, int, int, int, int, int);
    std::vector<std::string> texts = {"R", "Road", "Hermes' Refuge", "Commemorative Monument", "a_b#c", "Sign ~ sign", "a\2b",
                                      "", " ", "Tax  Office"};
    for (int n = 5; n < 60; n += 3) {
        texts.push_back(std::string(static_cast<size_t>(n), 'n'));
        texts.push_back(std::string(static_cast<size_t>(n), 'n').replace(static_cast<size_t>(n) / 2, 1, " "));
    }
    bool middle = true, rest = true, wide = true;
    int fits = 0, tooWide = 0;
    for (bool ownFonts : {false, true}) {
        tl::ApplyForTest(ownFonts);
        for (bool ours : {false, true}) {
            core::lang::font_text::g_ours = ours;
            for (DWORD address : {0x4f327au, 0x4f32c5u}) {
                const auto draw = reinterpret_cast<Title_fn>(const_cast<void *>(Ours(address)));
                for (int left : {0, 80, 641}) {
                    for (int window : {480, 481, 640, 2288}) {
                        for (const std::string &text : texts) {
                            const int back = draw(text.c_str(), left + 8, 50, window + 20, 6, 3, 0);
                            const int start = g_title.start, drawn = DrawnTitle(text);
                            rest = rest && back == 33 && g_title.text == text && g_title.y == 50 &&
                                   g_title.width == window + 20 && g_title.font == 6 && g_title.color == 3 && g_title.flag == 0;
                            if (drawn > window) {
                                CenteredTitle(text.c_str(), left + 8, 50, window + 20, 6, 3, 0);
                                wide = wide && start == g_title.start;
                                ++tooWide;
                                continue;
                            }
                            const int before = start - left, after = left + window - start - drawn;
                            middle = middle && before >= 0 && (after == before || after == before + 1);
                            ++fits;
                        }
                    }
                }
            }
        }
    }
    core::lang::font_text::g_ours = false;
    std::printf("  %d titles that fit, %d wider than the window\n", fits, tooWide);
    Check(middle && fits > 500, "a message's title: as much free at its left as at its right, in both kinds of fonts");
    Check(wide && tooWide > 20, "a title wider than the window: where the game has it");
    Check(rest, "a title's other numbers: the game's");
    // A pack with fewer fonts: the title is in another one, whose widths are not these.
    G<int>(0x12bc820) = 5;
    reinterpret_cast<Title_fn>(const_cast<void *>(Ours(0x4f32c5)))("Road", 108, 50, 500, 0, 3, 0);
    const int start = g_title.start;
    CenteredTitle("Road", 108, 50, 500, 0, 3, 0);
    G<int>(0x12bc820) = 17;
    Check(start == g_title.start, "without the title's font: where the game has it");
    // The game's own code hands on what is taken here: its frame, from the window's place and size.
    G<int>(0xef8c94) = 200; // left
    G<int>(0xef8c90) = 90;  // top
    G<int>(0xef8c88) = 480; // width
    G<short>(0xf13ccc) = 17;  // where the message has its title's y
    struct Place {
        DWORD from, end;
        int y;
    };
    // push ebp, esi, ebx; mov ebp, the text; mov esi, 6; xor eax, eax (the first message); jmp from
    BYTE enter[] = {0x55, 0x56, 0x53, 0x8b, 0x6c, 0x24, 0x10, 0xbe, 6, 0, 0, 0, 0x33, 0xc0, 0xe9, 0, 0, 0, 0};
    const BYTE leave[] = {0x5b, 0x5e, 0x5d, 0xc3}; // pop them; ret
    BYTE *const code = static_cast<BYTE *>(VirtualAlloc(nullptr, 0x1000, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE));
    bool frame = code != nullptr;
    for (const Place &p : {Place{0x4f323a, 0x4f3282, 90 + 17}, Place{0x4f3287, 0x4f32cd, 90 + 19}}) {
        BYTE *const end = reinterpret_cast<BYTE *>(p.end);
        std::array<BYTE, sizeof(leave)> was;
        std::memcpy(was.data(), end, was.size());
        std::memcpy(end, leave, sizeof(leave));
        const DWORD to = p.from - (reinterpret_cast<DWORD>(code) + sizeof(enter));
        std::memcpy(enter + sizeof(enter) - 4, &to, 4);
        std::memcpy(code, enter, sizeof(enter));
        for (const char *text : {"Road", "Commemorative Monument"}) {
            g_title = {};
            reinterpret_cast<void(__cdecl *)(const char *)>(code)(text);
            frame = frame && g_title.text == text && g_title.start == 200 + (480 - DrawnTitle(text)) / 2 && g_title.y == p.y &&
                    g_title.font == 6;
        }
        std::memcpy(end, was.data(), was.size());
    }
    Check(frame, "the game's own code with a window at 200, 480 wide: the title in its middle, 19 below its edge or where the message has it");
    Fakes();
}

// The headings of the two lists as far from the left as the lists (+5 more).
void Mythology()
{
    Fake(0x512bf0, &Given<int, int, int, int, int, int, int, int>);
    tl::ApplyForTest(true);
    bool good = true;
    for (DWORD a : {0x597146, 0x5973c3}) {
        good = Hands(a, {59, 18, 16, 12, 14, 15, 16, 17}, 59, 18, 11, 12, 14, 15, 16, 17) && good;
    }
    Check(good, "the mythology report: the headings of its two lists begin where the lists do");
    // The tutorials: a button is 0x50 left of its record (pushed before it is drawn), its text now too.
    Check(G<signed char>(0x5be9bb) == -0x50 && G<signed char>(0x5bea37) == -0x50, "the tutorials: a text in the middle of its button");
    good = true;
    for (DWORD a : {0x586241, 0x58627b, 0x5862b2, 0x5862ec, 0x5bcda0, 0x5bcdc4}) {
        good = good && G<signed char>(a) == 0; // the button itself is drawn at 0
    }
    Check(good, "the leaders' and the army's buttons: a text in the middle of its button");
}

int __cdecl GivenRow(int group, int text, const short *more, int font, int color, int x, int y)
{
    g_given = {group, text, more[0], font, color, x, y};
    return 21;
}

// "Selling" starts beside the first digit of the prices below it (0x518377: 0x91 right of the side panel's left edge, and a
// blank of 6), two letters of 12 inside the frame (0xb0), wherever "Exports" ends.
void SellingAbovePrices()
{
    Fake(0x5092d0, &GivenRow);
    tl::ApplyForTest(true);
    const int sidebar = G<int>(0x10dff34), corner = G<int>(0xf2a6ac);
    G<int>(0x10dff34) = 1000;
    G<int>(0xf2a6ac) = 30;
    const short more[2] = {5, 6};
    using Row_fn = int(__cdecl *)(int, int, const short *, int, int, int, int);
    bool good = G<int>(0x518379) == 0x91;
    for (int x : {900, 1300}) {
        g_given.clear();
        const int back = reinterpret_cast<Row_fn>(const_cast<void *>(Ours(0x5181fc)))(130, 13, more, 14, 15, x, 12);
        good = good && back == 21 && g_given == std::vector<int>{130, 13, 5, 14, 15, 1000 - 30 + 0x94, 12};
    }
    G<int>(0x10dff34) = sidebar;
    G<int>(0xf2a6ac) = corner;
    Check(good, "the goods: \"selling\" above the prices");
}

// Names right of a number: in one column, whatever the digits; a number wider than two digits moves its own.
void NamesInColumn()
{
    Fake(0x512bf0, &Given<int, int, int, int, int, int, int, int>);
    tl::ApplyForTest(true);
    const struct {
        DWORD address;
        int gap; // the game's, between the number and the name
        int column;
    } places[] = {{0x594e41, 0, 40}, {0x594aa1, 10, 40}, {0x5945a0, 0, 36}, {0x59463d, 0, 36}};
    bool good = true;
    for (const auto &p : places) {
        for (int number : {9, 28, p.column, p.column + 1, 52}) {
            G<int>(0xf13a70) = number;
            const int x = 100 + std::max(number, p.column);
            good = Hands(p.address, {58, 81, x, 12, 14, 15, 16, 17}, 58, 81, 100 + p.gap + number, 12, 14, 15, 16, 17) && good;
        }
    }
    Check(good, "the reports' names right of a number: in one column");
}

int g_worldSide = -1;
int __cdecl DrawWorld()
{
    g_worldSide = core::lang::font_text::g_side;
    return 3;
}

void WorldPanel()
{
    Fake(0x5980c0, &DrawWorld);
    tl::ApplyForTest(true);
    const int own = reinterpret_cast<int(__cdecl *)()>(0x597e55)();
    const bool on = own == 3 && g_worldSide == 1 && core::lang::font_text::g_side == 0;
    tl::ApplyForTest(false);
    reinterpret_cast<int(__cdecl *)()>(0x597e55)();
    Check(on && g_worldSide == 0, "the world map's panel is drawn in the side panels' letters, and only it");
}

// ---- dates and sums of money ----

struct Call {
    std::string what;
    int x, y, font, color, size, plain, outline, shadow;
    bool operator==(const Call &o) const
    {
        return what == o.what && x == o.x && y == o.y && font == o.font && color == o.color;
    }
};
std::vector<Call> g_calls;
int __cdecl DrawCall(const char *text, int x, int y, int font, int color, int)
{
    g_calls.push_back({text == g_text ? g_name : text, x, y, font, color, core::lang::font_text::g_size, G<int>(0xf13970), G<int>(0xf13978), G<int>(0xf13974)});
    G<int>(0xf13a70) += 7 * static_cast<int>(std::strlen(text));
    return 0;
}
int __cdecl CenteredCall(const char *text, int x, int y, int, int font, int color, int)
{
    return DrawCall(text, x, y, font, color, 0);
}
bool g_faultOnce = false; // the next word asked for
const char *__cdecl Words(int group, int text)
{
    static char number[8][16];
    static int next = 0;
    if (std::exchange(g_faultOnce, false)) {
        *reinterpret_cast<volatile int *>(8) = 1;
    }
    if (group == 20) {
        return text == 0 ? "Before" : "After";
    }
    if (group == 6 && text == 0) {
        return "coins";
    }
    char *out = number[next++ % 8];
    std::snprintf(out, sizeof(number[0]), "%d/%d", group, text);
    return out;
}

using Month_fn = int(__cdecl *)(int, int, int, int, int, int);
using Placed_fn = int(__cdecl *)(int, int, int, int, int, int, int, int);
template <typename F> F At(DWORD address)
{
    return reinterpret_cast<F>(const_cast<void *>(Ours(address)));
}

struct DatePlace {
    DWORD month, year;
    bool placed;
};
constexpr DatePlace kDates[] = {{0x463567, 0x463595, false}, {0x4f3831, 0x4f387b, false}, {0x4f45be, 0x4f460a, false},
                                {0x522893, 0x5228b6, false}, {0x58133a, 0x581375, true},  {0x58f090, 0x58f0b2, true},
                                {0x593ba4, 0x593bcc, true},  {0x593c04, 0x593c2b, true},  {0x5964e3, 0x59651d, true}};

void DrawDate(const DatePlace &d, int month, int year)
{
    if (d.placed) {
        At<Placed_fn>(d.month)(25, month, 11, 12, 13, 14, 15, 16);
    }
    else {
        At<Month_fn>(d.month)(25, month, 11, 12, 13, 14);
    }
    At<Month_fn>(d.year)(0, year, 91, 92, 13, 14);
}

void Dates()
{
    Fake(0x508800, &DrawCall);
    Fake(0x508670, &CenteredCall);
    Fake(0x507bf0, &Words);
    for (DWORD a : {0x508d90, 0x508dd0, 0x508f00, 0x512bf0}) {
        Real(a); // the game's functions for a date's parts are its own code here, on the fake ones
    }
    tl::ApplyForTest(true);
    bool ok = true, pen = true;
    // The end of the last date of the population's history is 44 right of the month's place.
    const auto start = [](const DatePlace &d, const char *date) { return d.year == 0x593c2b ? 11 + 44 - TextWidth(date, 13) : 11; };
    for (const DatePlace &d : kDates) {
        g_calls.clear();
        G<int>(0xf13a70) = 5;
        DrawDate(d, 10, -524);
        ok = ok && g_calls == std::vector<Call>{{"Before 524 Y 25/10", start(d, "Before 524 Y 25/10"), 12, 13, 14}};
        pen = pen && G<int>(0xf13a70) == 7 * 18 - TextWidth("25/10", 13);
        g_calls.clear();
        DrawDate(d, 0, 33);
        ok = ok && g_calls == std::vector<Call>{{"After 25/0 33 Y", start(d, "After 25/0 33 Y"), 12, 13, 14}};
    }
    Check(ok, "every date: one text in the language's order, where the month was to be; the last of a graph ends with it");
    Check(pen, "and the pen: what follows is as far from the date as in the game's order");
    const int sidebar = G<int>(0x10dff34), wide = TextWidth("Before 524 Y 25/10", 13);
    bool moved = true;
    for (const DatePlace &d : kDates) {
        for (int room : {wide, wide - 1, wide - 30}) {
            G<int>(0x10dff34) = 11 + room + 4;
            g_calls.clear();
            DrawDate(d, 10, -524);
            const int x = d.year == 0x58f0b2 ? 11 + room - wide : start(d, "Before 524 Y 25/10");
            moved = moved && g_calls == std::vector<Call>{{"Before 524 Y 25/10", x, 12, 13, 14}};
        }
    }
    G<int>(0x10dff34) = sidebar;
    Check(moved, "only the top bar's date: it ends before the side panel");
    g_calls.clear();
    At<Month_fn>(0x42f54e)(1, -1200, 21, 22, 23, 24);
    Check(g_calls == std::vector<Call>{{"Before 1200 Y", 21, 22, 23, 24}}, "a year alone, without a blank behind it");
    G<int>(0xfe42b8) = -480;
    const auto text = reinterpret_cast<const char *(__cdecl *)()>(0x466500);
    const bool before = std::strcmp(text(), "Before 480 Y") == 0;
    G<int>(0xfe42b8) = 7;
    Check(before && std::strcmp(text(), "After 7 Y") == 0, "the year in a sentence");

    using Subject_fn = int(__cdecl *)(const char *, int, int, int, int, int);
    g_calls.clear();
    At<Subject_fn>(0x4635c5)("subject", 125, 2, 3, 4, 0);
    Check(g_calls == std::vector<Call>{{"subject", 177, 2, 3, 4}}, "the short list of messages: the subject right of a date");

    char out[1000];
    using Sum_fn = int(__cdecl *)(char *, const char *, const char *, int);
    using First_fn = int(__cdecl *)(char *, const char *, int, const char *);
    bool money = true;
    for (DWORD a : {0x51868d, 0x518705}) {
        At<Sum_fn>(a)(out, "%s %d dr", "Out", 11874);
        money = money && std::strcmp(out, "Out 11874 coins") == 0;
    }
    At<Sum_fn>(0x51883f)(out, "%s %d dr", "Wages", -3);
    money = money && std::strcmp(out, "Wages\n-3 coins") == 0;
    At<First_fn>(0x518605)(out, "%d dr %s", 5, "to come");
    money = money && std::strcmp(out, "5 coins to come") == 0;
    Check(money, "sums of money: the language's word for the coins; the wages' below their name");
    core::lang::font_text::g_works = false;
    money = true;
    for (DWORD a : {0x518605, 0x51883f}) {
        At<Sum_fn>(a)(out, "%s %d dr", "Out", 11874);
        money = money && std::strcmp(out, "Out 11874 dr") == 0;
    }
    At<First_fn>(0x518705)(out, "%d dr %s", 5, "to come");
    money = money && std::strcmp(out, "5 dr to come") == 0;
    core::lang::font_text::g_works = true;
    Check(money, "... the language's font switched off: the game's own");
    std::string longest(2000, 'x');
    std::memset(out, 1, sizeof(out));
    At<Sum_fn>(0x51868d)(out, "%s %d dr", longest.c_str(), 1);
    Check(std::memchr(out, 0, 900) != nullptr && out[901] == 1, "a name that is too long is cut where the game's buffer ends");

    // In English the game puts them together itself.
    tl::ApplyForTest(false);
    g_calls.clear();
    reinterpret_cast<Month_fn>(0x508e50)(0, -524, 91, 92, 13, 14);
    Check(g_calls.size() == 2 && g_calls[1].what == "20/0" && std::strcmp(text(), "Before 480 Y") != 0,
          "another language: the game's own year");
}

void Sizes()
{
    tl::ApplyForTest(true);
    using Centered_fn = int(__cdecl *)(const char *, int, int, int, int, int, int);
    using Text_fn = int(__cdecl *)(const char *, int, int, int, int, int);
    g_calls.clear();
    At<Centered_fn>(0x424a16)("name", 1, 2, 3, 4, 5, 6);
    Check(g_calls == std::vector<Call>{{"name", 1, 2, 4, 5}} && g_calls[0].size == static_cast<int>(core::lang::cjk::Level::Text) &&
              core::lang::font_text::g_size == -1,
          "the name of an adventure in the size of its description");
    G<int>(0xf13970) = 3;
    G<int>(0xf13978) = 4;
    G<int>(0xf13974) = 0;
    g_calls.clear();
    At<Text_fn>(0x4220e2)("city", 1, 2, 3, 4, 5);
    Check(g_calls == std::vector<Call>{{"city", 1, 2, 3, 4}} && g_calls[0].plain == 0 && g_calls[0].outline == 0 &&
              g_calls[0].shadow == 1 && G<int>(0xf13970) == 3 && G<int>(0xf13978) == 4 && G<int>(0xf13974) == 0,
          "the map of the colonies: a city's name with a shadow, and only it");
}

// Without the language's font, or after an error: the month and the year as the game draws them, none left out.
void DatesInTheGamesOrder()
{
    tl::ApplyForTest(true);
    const auto drawn = [](const DatePlace &d) {
        g_calls.clear();
        DrawDate(d, 10, -524);
        return g_calls.size() == 3 && g_calls[0].what == "25/10" && g_calls[0].x == 11 && g_calls[2].what == "20/0";
    };
    core::lang::font_text::g_works = false;
    bool off = true;
    for (const DatePlace &d : kDates) {
        off = off && drawn(d);
    }
    core::lang::font_text::g_works = true;
    Check(off, "the language's font switched off: the month, the number, the era");
    At<Month_fn>(0x463567)(25, 10, 11, 12, 13, 14);
    core::lang::font_text::g_works = false;
    SetText(25, 10);
    const std::string month = g_text;
    g_calls.clear();
    At<Month_fn>(0x463595)(0, -524, 91, 92, 13, 14);
    Check(g_calls.size() == 3 && g_calls[0].what == "25/10" && g_calls[1].x == 11 + 7 * static_cast<int>(month.size()),
          "switched off between the two: the month that was kept, and the year right of it");
    core::lang::font_text::g_works = true;
    At<Month_fn>(0x463567)(25, 10, 11, 12, 13, 14);
    g_faultOnce = true;
    g_calls.clear();
    At<Month_fn>(0x463595)(0, -524, 91, 92, 13, 14);
    const bool first = g_calls.size() == 3 && g_calls[0].what == "25/10" && g_calls[2].what == "20/0";
    Check(first && drawn(kDates[0]), "a fault: this date and the next ones in the game's order");
}

// The language changed before the game has made its list of goods (all of it 0), with any number of messages behind it, and
// lists with numbers that are no good's: nothing is read where there are no records.
void ListsNotMade()
{
    zeus::side_panel::g_active = true;
    const int noGood[] = {36, 387, 1000, 20000, 300000, -4, -5000, -300000};
    int *const list = &G<int>(0xf9fd28);
    int &messages = list[18];
    Goods(16, {5, 5, 5}, true);
    bool all = true;
    const auto good = [&all] {
        tl::ApplyForTest(false);
        tl::ApplyForTest(true);
        for (int w = 0; w < g_windowCount; ++w) {
            all = all && tl::TheTable().Written(w);
        }
    };
    for (int count : {0, 1, 15, 16, 17, 18, 1000, -5}) {
        G<int>(0x10dfe3c) = count;
        for (int behind : noGood) {
            std::fill_n(list, 18, 0);
            messages = behind;
            good();
        }
    }
    G<int>(0x10dfe3c) = 16;
    for (int number : noGood) {
        for (int row : {0, 7, 16, 17}) {
            std::fill_n(list, 18, 1);
            list[row] = number;
            messages = 1000;
            good();
        }
    }
    Check(all, "the goods' list not made yet, or with numbers that are no good's: every window is written");

    // A full list, all of one kind: the line below the last row has its room whatever is behind the list, but for a good of
    // this kind. The records around the 36 are given the same kind: they are not looked at.
    const int around[] = {36, -4};
    for (int number : around) {
        G<int>(0x1607ec4 + number * 0x60) = 5;
    }
    const auto places = [&](int behind) {
        std::fill_n(list, 18, 1);
        messages = behind;
        tl::ApplyForTest(false);
        tl::ApplyForTest(true);
        const BYTE *table = G<const BYTE *>(0x517706);
        return std::vector<BYTE>(table, table + 18 * 0x1c);
    };
    G<int>(0x1607ec4 + 35 * 0x60) = 5;
    const std::vector<BYTE> none = places(1), line = places(0);
    bool same = none != line && places(35) == none;
    for (int number : noGood) {
        same = same && places(number) == line;
    }
    Check(same, "18 rows: room for the line below the last, whatever number is behind the list");
    for (int number : around) {
        G<int>(0x1607ec4 + number * 0x60) = 0;
    }
    G<int>(0x1607ec4 + 35 * 0x60) = 0;
    messages = 0;
}

// The image as it was, with the game's own numbers in one window.
std::vector<BYTE> WithoutWindow(std::vector<BYTE> image, const char *name)
{
    int found = 0;
    for (const Window &w : g_every) {
        if (std::strcmp(w.name, name) != 0) {
            continue;
        }
        ++found;
        for (int i = 0; i < w.count; ++i) {
            const Row &r = w.rows[i];
            for (DWORD a = r.address + r.size - r.width; a < r.address + r.size; ++a) {
                image[a - 0x401000] = g_game[a - 0x401000];
            }
        }
    }
    return found == 1 ? image : std::vector<BYTE>();
}

bool SameDrawing(const std::vector<Text> &own)
{
    bool same = g_drawn.size() == own.size() && !own.empty();
    for (size_t i = 0; same && i < own.size(); ++i) {
        same = g_drawn[i].x == own[i].x && g_drawn[i].y == own[i].y && g_drawn[i].what == own[i].what;
        if (!same) {
            std::printf("  %s at %d, %d; the game: %s at %d, %d\n", g_drawn[i].what.c_str(), g_drawn[i].x - kX, g_drawn[i].y,
                        own[i].what.c_str(), own[i].x - kX, own[i].y);
        }
    }
    return same;
}

void Faults()
{
    // Last: each part is off for the rest of the run.
    zeus::side_panel::g_active = true;
    tl::ApplyForTest(false);
    G<int>(0xf9fff8) = 1;
    g_gods = 4;
    g_attackers = 4;
    g_monsters = 3;
    g_letter = 6;
    Goods(10, {5, 7, 9}, false);
    std::vector<BYTE> game = Image();
    DrawList(0x51a5d0);
    const std::vector<Text> gods = g_drawn;
    DrawList(0x517f50);
    std::vector<Text> goods = g_drawn;
    for (Text &t : goods) {
        t.x = t.what == "130/13" ? kX + 0x94 : t.x; // "Selling" stays above its prices: a window of its own
    }
    tl::ApplyForTest(true);
    std::vector<BYTE> now = WithoutWindow(Image(), "the gods");
    g_faults = 3;
    DrawList(0x51a5d0);
    Check(Image() == now, "a fault in the gods' list: only this list is the game's again");
    DrawList(0x51a5d0);
    Check(SameDrawing(gods), "and the next one is drawn as the game draws it");

    now = WithoutWindow(now, "the goods");
    DWORD old = 0;
    VirtualProtect(reinterpret_cast<void *>(0xf9f000), 0x1000, PAGE_NOACCESS, &old);
    tl::ApplyForTest(true);
    VirtualProtect(reinterpret_cast<void *>(0xf9f000), 0x1000, PAGE_EXECUTE_READWRITE, &old);
    Check(Image() == now, "a fault in the goods' list when the language changes: only this list, too");
    DrawList(0x517f50);
    Check(SameDrawing(goods), "and it is drawn as the game draws it, \"Selling\" where it was");

    now = WithoutWindow(now, "the side panel's sentences");
    using Wrapped_fn = int(__cdecl *)(const char *, int, int, int, int, int);
    const std::string sentence(30, 'x'); // two rows of 20 letters
    g_faults = 1;
    reinterpret_cast<Wrapped_fn>(const_cast<void *>(Ours(0x51855b)))(sentence.c_str(), 10, 20, 140, 14, 15);
    Check(g_faults == 0 && Image() == now, "a fault in a sentence: only the sentences");

    now = WithoutWindow(now, "the workers of the storage windows");
    G<int>(0xffa158) = -7000000; // no building
    using Word_fn = int(__cdecl *)(int, int, int, int, int, int);
    reinterpret_cast<Word_fn>(const_cast<void *>(Ours(0x5b1f7a)))(69, 0, 11, 100, 14, 15);
    G<int>(0xffa158) = 3;
    Check(Image() == now, "a fault in a store's workers: only these");

    now = WithoutWindow(now, "the titles of messages");
    using Title_fn = int(__cdecl *)(const char *, int, int, int, int, int, int);
    g_faults = 1;
    g_drawn.clear();
    reinterpret_cast<Title_fn>(const_cast<void *>(Ours(0x4f32c5)))("Road", 108, 50, 500, 6, 3, 0);
    Check(g_faults == 0 && Image() == now && g_drawn.size() == 1 && g_drawn[0].x == 108 + (500 - 4 * g_letter) / 2,
          "a fault in a title: only these are the game's again, and it is drawn where the game has it");

    tl::ApplyForTest(true);
    const bool stays = Image() == now && tl::TheTable().RowsChanged() > 150;
    GamesNumbers(game);
    tl::ApplyForTest(false);
    Check(stays && Image() == game, "and stays so; a language without fonts of its own has the game's");
}

// The rows' own tables cannot be read: a run of its own, for everything is off after it.
void TablesFault()
{
    g_game = Image();
    zeus::side_panel::g_active = true;
    DWORD old = 0;
    VirtualProtect(reinterpret_cast<void *>(0x63d000), 0x1000, PAGE_NOACCESS, &old);
    tl::ApplyForTest(true);
    VirtualProtect(reinterpret_cast<void *>(0x63d000), 0x1000, PAGE_EXECUTE_READWRITE, &old);
    const bool back = Image() == g_game;
    tl::ApplyForTest(true);
    const bool stays = Image() == g_game;
    tl::ApplyForTest(false);
    Check(back && stays && Image() == g_game, "a fault in the lists' tables: everything is the game's, in every language");
}

// --rows: every number as it is for a language with fonts of its own (the longer panel), for tools.
int PrintRows()
{
    zeus::side_panel::g_active = true;
    tl::ApplyForTest(true);
    for (const Window &w : g_every) {
        for (int i = 0; i < w.count; ++i) {
            const Row &r = w.rows[i];
            const DWORD at = r.address + r.size - r.width;
            DWORD v = 0;
            std::memcpy(&v, reinterpret_cast<const void *>(at), r.width);
            std::printf("row %lx %d %lx %s\n", static_cast<unsigned long>(at), r.width, static_cast<unsigned long>(v),
                        r.is == Row::Is::Number ? "-" : "ours");
        }
    }
    return tl::TheTable().RowsChanged() > 0 ? 0 : 1;
}

} // namespace

int main(int argc, char **argv)
{
    const char *exe = nullptr;
    bool child = false, rows = false, tables = false;
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--exe") == 0 && i + 1 < argc) {
            exe = argv[++i];
        }
        else if (std::strcmp(argv[i], "--child") == 0) {
            child = true;
        }
        else if (std::strcmp(argv[i], "--tables") == 0) {
            tables = true;
        }
        else if (std::strcmp(argv[i], "--rows") == 0) {
            rows = true;
        }
    }
    if (!exe) {
        std::printf("test_text_layout --exe <Zeus.exe> [--rows]\n");
        return 2;
    }
    if (!child) {
        const int first = rows ? 0 : StartAgain(L" --child --tables");
        const int rest = StartAgain(L" --child");
        return first ? first : rest;
    }
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    DeleteFileW(L"test_text_layout.log");
    core_log_open(GetModuleHandleW(nullptr), "test_text_layout.log");
    core::diag::InstallExceptionLog();
    if (!LoadExe(exe)) {
        Check(false, "Zeus.exe 2.1.4.0 read");
        return 1;
    }
    g_windows = tl::Windows(&g_windowCount);
    g_ofAll = tl::WindowsOfAll(&g_ofAllCount);
    g_every.assign(g_windows, g_windows + g_windowCount);
    g_every.insert(g_every.end(), g_ofAll, g_ofAll + g_ofAllCount);
    if (rows) {
        return PrintRows();
    }
    if (tables) {
        TablesFault();
        core_log_close();
        return g_failures ? 1 : 0;
    }
    AllRows();
    EachWindowAlone();
    Elsewhere();
    Fakes();
    G<int>(0xf9fff8) = 1;
    for (Panel p : {kGame, kPericles}) {
        GoodsList(p, {5, 7, 9}, false);
        GoodsList(p, {5, 7, 9}, true);
        GoodsList(p, {5, 7, 7}, false); // a line below the last row
        GoodsList(p, {5, 5, 5}, false);
        GoodsList(p, {9, 9, 9}, false);
    }
    GodsList(kGame, 1, true);
    GodsList(kGame, 0, false);
    GodsList(kPericles, 1, false);
    GodsList(kPericles, 2, false);
    G<int>(0xf9fff8) = 1;
    for (Panel p : {kGame, kPericles}) {
        MonumentList(p);
        PyramidList(p);
    }
    CulturePanels();
    Copies();
    Race();
    PanelChanges();
    NoCompany();
    SideSentences();
    BesideButtons();
    StoreWorkers();
    Titles();
    Mythology();
    SellingAbovePrices();
    NamesInColumn();
    WorldPanel();
    Dates();
    Sizes();
    DatesInTheGamesOrder();
    Fakes();
    ListsNotMade();
    Faults();
    core_log_close();
    std::printf("%s (%d failure(s))\n", g_failures ? "FAILED" : "PASSED", g_failures);
    return g_failures ? 1 : 0;
}
