// Offline test of the game's own texts in the check of a language (core/lang/check.h), with this game's real data and the
// player's own files: every text is listed, a file that is put back as it was written gives the same again, and nothing that
// has a translation is lost. The English of the game is only in memory, and in the folder given to "write".
//
//   test_language_sheets <the game's folder>
//   test_language_sheets write <the game's folder> <language folder> <out> [<letters>]
//       what the game would write into check\ for that language (report.txt, text.txt, ..., share\text.txt, ...), for
//       comparing with files made in another way. letters: a file with the game's letter table: as for a language without fonts
//       of its own
#include "core/lang/check.h"
#include "core/lang/convert.h"
#include "core/lang/strings.h"
#include "core/log.h"
#include "games/zeus/language.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

// core/lang/glyphs.cpp's Attach hashes the font files; this test never attaches it.
namespace core::exe {
bool Sha256File(const wchar_t *, char *, std::uint64_t *)
{
    return false;
}
} // namespace core::exe

// games/zeus/language_names asks it for an adventure's name; there are none here.
namespace zeus::save_preview {
std::string AdventureName(const std::string &stored)
{
    return stored;
}
} // namespace zeus::save_preview

namespace {

using namespace core::lang;
using core::lang::check::Given;
using core::lang::check::Made;

int g_failures = 0;
const unsigned char *g_table = nullptr;

void Check(bool ok, const char *what)
{
    std::printf("%-100s %s\n", what, ok ? "ok" : "FAILED");
    g_failures += ok ? 0 : 1;
}

std::string Read(const std::string &path)
{
    std::string all;
    if (std::FILE *f = std::fopen(path.c_str(), "rb")) {
        char part[65536];
        for (size_t n; (n = std::fread(part, 1, sizeof(part), f)) > 0;) {
            all.append(part, n);
        }
        std::fclose(f);
    }
    return all;
}

bool Write(const std::string &path, const std::string &data)
{
    std::FILE *f = std::fopen(path.c_str(), "wb");
    if (!f) {
        return false;
    }
    const bool ok = std::fwrite(data.data(), 1, data.size(), f) == data.size();
    return std::fclose(f) == 0 && ok;
}

bool Shown(std::string *text)
{
    char32_t missing = 0;
    return Showable(text, g_table, &missing);
}

const check::GameTexts kNoTexts{nullptr, 0, core::lang::originals::Names{nullptr, 0}};

// lines: the language's three files in the order text.txt, mm.txt, eventmsg.txt.
Given About(const std::string &game, const std::vector<std::string> &lines, bool ownFonts)
{
    constexpr struct {
        const char *name, *from;
        FileKind kind;
    } kFiles[] = {{"text.txt", "Zeus_Text.eng", FileKind::Text},
                  {"mm.txt", "Zeus_MM.eng", FileKind::Messages},
                  {"eventmsg.txt", "Model\\Zeus eventmsg.txt", FileKind::Keyed}};
    Given g(kNoTexts);
    g.product = "Test";
    g.version = "1";
    g.folder = "xx";
    g.info.ok = true;
    g.showable = &Shown;
    g.game = &zeus::language::TextsGame();
    g.letters = game_texts::Letters{ownFonts, g_table};
    for (size_t i = 0; i < 3; ++i) {
        g.gameLines.push_back(check::GameLines{{kFiles[i].name, !lines[i].empty(), lines[i]}, kFiles[i].kind, kFiles[i].from,
                                               Read(game + "\\" + kFiles[i].from), false});
    }
    return g;
}

std::vector<std::string> Sheets(const Made &m, bool share = false)
{
    std::vector<std::string> out;
    for (const check::GameSheet &s : m.gameSheets) {
        out.push_back(share ? s.share : s.text);
    }
    return out;
}

// The lines of a file that are no comments, with the English above each as its translation.
std::string Filled(const std::string &sheet)
{
    std::string out, english;
    for (size_t at = 0; at < sheet.size();) {
        const size_t end = sheet.find("\r\n", at);
        const std::string line = sheet.substr(at, end - at);
        at = end + 2;
        if (line.compare(0, 11, "# English: ") == 0) {
            english = line.substr(11);
        }
        out += line + (line.size() > 3 && line[0] != '#' && line.compare(line.size() - 3, 3, " = ") == 0 ? english : "") + "\r\n";
    }
    return out;
}

int Lines(const std::string &sheet) // with a translation
{
    int n = 0;
    for (size_t at = 0; at < sheet.size();) {
        const size_t end = std::min(sheet.find('\n', at), sheet.size());
        Line l;
        std::string line = sheet.substr(at, end - at);
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        n += ReadLine(line, &l) == LineKind::Text && !l.text.empty() ? 1 : 0;
        at = end + 1;
    }
    return n;
}

void Whole(const std::string &game)
{
    const std::vector<std::string> none(3);
    const Made empty = check::Make(About(game, none, false));
    std::printf("%d texts of the game\n", empty.gameNotTranslated);
    Check(empty.gameSheets.size() == 3 && empty.gameNotTranslated > 13000 && empty.gameShown == 0 && empty.gameNotUsed == 0,
          "a language without a line: every text is listed");
    const std::vector<std::string> sheets = Sheets(empty);
    const Made again = check::Make(About(game, sheets, false));
    const auto said = [](const Made &m) { return m.report.substr(m.report.find("\r\n\r\n")); }; // after what it says at its start
    Check(Sheets(again) == sheets && again.gameNotTranslated == empty.gameNotTranslated && said(again) == said(empty) &&
              again.report.find("have the game's English in them: text.txt, mm.txt, eventmsg.txt.") != std::string::npos,
          "... put into the language as they are: the same again");

    std::vector<std::string> filled;
    int lines = 0;
    for (const std::string &s : sheets) {
        filled.push_back(Filled(s));
        lines += Lines(filled.back());
    }
    Check(lines == empty.gameNotTranslated, "... filled in: as many lines as texts");
    for (const bool ownFonts : {false, true}) {
        const Made all = check::Make(About(game, filled, ownFonts));
        std::printf("filled in: %d shown, %d not used, %d not translated\n", all.gameShown, all.gameNotUsed, all.gameNotTranslated);
        if (all.gameNotUsed > 0) {
            std::printf("%s\n", all.report.substr(0, 3000).c_str());
        }
        Check(all.gameShown == lines && all.gameNotUsed == 0 && all.gameNotTranslated == 0,
              "... every one is used, also where the game's own English is put right");
        Check(Sheets(all) == filled, "... and comes back as it was");
        const std::vector<std::string> share = Sheets(all, true);
        int shared = 0;
        bool english = false;
        for (const std::string &s : share) {
            shared += Lines(s);
            english = english || s.find("# English") != std::string::npos;
        }
        Check(shared == lines && !english, "the files to share: every line, and no English of the game");
        const Made fromShare = check::Make(About(game, share, ownFonts));
        Check(Sheets(fromShare) == filled && Sheets(fromShare, true) == share, "... put into the language: the same again");
    }
}

int WriteFor(int argc, char **argv)
{
    const std::string game = argv[2], language = std::string(argv[3]) + "\\", out = std::string(argv[4]) + "\\";
    static const std::string table = argc > 5 ? Read(argv[5]) : std::string();
    if (argc > 5 && table.size() != 224) {
        std::printf("no letter table: %s\n", argv[5]);
        return 1;
    }
    g_table = argc > 5 ? reinterpret_cast<const unsigned char *>(table.data()) : nullptr;
    const DWORD start = GetTickCount();
    const Made m = check::Make(About(game, {Read(language + "text.txt"), Read(language + "mm.txt"), Read(language + "eventmsg.txt")},
                                     argc <= 5));
    const DWORD took = GetTickCount() - start;
    CreateDirectoryA((out + "share").c_str(), nullptr);
    bool ok = m.gameSheets.size() == 3 && Write(out + "report.txt", m.report);
    for (const check::GameSheet &s : m.gameSheets) {
        ok = ok && Write(out + s.name, s.text) && Write(out + "share\\" + s.name, s.share);
    }
    std::printf("%d %d %d\n%lu ms\n", m.gameShown, m.gameNotUsed, m.gameNotTranslated, took);
    return ok ? 0 : 1;
}

} // namespace

int main(int argc, char **argv)
{
    std::remove("test_language_sheets.log");
    core_log_open(GetModuleHandleW(nullptr), "test_language_sheets.log");
    if ((argc == 5 || argc == 6) && std::strcmp(argv[1], "write") == 0) {
        return WriteFor(argc, argv);
    }
    if (argc != 2) {
        std::printf("test_language_sheets <the game's folder>\n");
        return 2;
    }
    Whole(argv[1]);
    std::printf("\n%s (%d failure(s))\n", g_failures ? "FAILED" : "ALL PASSED", g_failures);
    return g_failures ? 1 : 0;
}
