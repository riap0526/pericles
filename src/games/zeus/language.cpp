// See language.h. The two functions are the same code in Emperor.exe (core/lang/hooks.h has their conventions,
// checked by disassembly: lang_load's callers add esp, 8; keyed_text_load ends in ret 8 and returns ecx).
#include "games/zeus/language.h"

#include "core/lang/glyphs.h"
#include "core/lang/hooks.h"
#include "core/lang/pack.h"
#include "core/lang/setting.h"

namespace zeus::language {
namespace {

// lang_load(text, messages): game_main passes Zeus_Text.eng and Zeus_MM.eng; entering the editor
// Zeus_Editor_Text.eng, leaving it Zeus_Text.eng (the messages file an empty name, which fails to open and keeps
// the loaded messages).
const Site kLangLoad{"lang_load", 0x50ada0, {0x8b, 0x44, 0x24, 0x04, 0x56, 0x57, 0x68, 0x00}};
// keyed_text_load(this = 0x916bc0, "Model\Zeus eventmsg.txt", the names at 0x5fbc38), from the C runtime's start.
const Site kKeyedLoad{"keyed_text_load", 0x505770, {0x8b, 0x44, 0x24, 0x08, 0x83, 0xec, 0x0c, 0x53}};

using core::lang::FileKind;
using core::lang::GameFile;
const GameFile kFiles[] = {
    {"Zeus_Text.eng", FileKind::Text},
    {"Zeus_Editor_Text.eng", FileKind::Text},
    {"Zeus_MM.eng", FileKind::Messages},
    {"Model\\Zeus eventmsg.txt", FileKind::Keyed},
};
constexpr DWORD kGlyphMap = 0x63be2c; // the letter table (below)
const core::lang::GameFiles kGameFiles{"zeus", kFiles, static_cast<int>(sizeof(kFiles) / sizeof(kFiles[0])),
                                       kGlyphMap};

// The accented letters (core/lang/glyphs.h). The four functions, __cdecl, the font being its first image's number
// (a letter's image = font + table value - 1): text_draw_glyph(font, character - 0x20, x, y) and
// rich_text_draw_glyph(font, character - 0x20, x, y, measure only), the callers add esp, 0x10 / 0x14;
// text_get_width(text, font) and text_char_width(character, font), add esp, 8.
const Site kDrawGlyph{"text_draw_glyph", 0x508b50, {0x51, 0x8b, 0x44, 0x24, 0x0c, 0x33, 0xc9, 0x25}};
const Site kRichDrawGlyph{"rich_text_draw_glyph", 0x4f59b0, {0x53, 0x8b, 0x5c, 0x24, 0x0c, 0x81, 0xe3, 0xff}};
const Site kTextWidth{"text_get_width", 0x507da0, {0x83, 0xec, 0x08, 0x8b, 0x15, 0x20, 0xc8, 0x2b}};
const Site kCharWidth{"text_char_width", 0x507f20, {0x8b, 0x44, 0x24, 0x04, 0x84, 0xc0, 0x75, 0x03}};
const core::lang::glyphs::Sites kGlyphSites{kDrawGlyph, kRichDrawGlyph, kTextWidth, kCharWidth};

// font_glyph_map 0x63be2c (character - 0x20). Seven letters go to the wrong image in every font; the right images
// are 81 ä, 83 à, 103 æ, 109 Æ, 110 Œ, 111 œ, 128 ¿ (the fonts' common order, before a font's switches; Emperor's
// table, for the same order of images, has these values).
using core::lang::glyphs::Fix;
const Fix kFixes[] = {{0xe0, 83}, {0xe4, 81}, {0xe6, 103}, {0xc6, 109}, {0x8c, 110}, {0x9c, 111}, {0xbf, 128}};

// The fonts: the font pack's groups (Zeus_Fonts), 8 bytes each with the first image's number at +4, from the pointer
// at 0x12afbec, their count at 0x12bc820 (text_draw compares its font with these). Which pairs each of the 17 has the
// other way round, judged by the accents' shapes: the circumflex is the image whose accent rises to a point in the
// middle. In the small fonts (8, 10, 11, 13, 16) the accents are a few pixels, read pixel by pixel.
const Var<DWORD> kFontGroups{0x12afbec};
const Var<int> kFontGroupCount{0x12bc820};
using core::lang::glyphs::kCapitalE;
using core::lang::glyphs::kCapitalO;
using core::lang::glyphs::kLower;
constexpr unsigned L = kLower, E = kCapitalE, O = kCapitalO;
constexpr unsigned kFontSwitches[17] = {
    L | E, 0, L | E, 0, L, 0, L | E, L | E, L | E, L, L | E, L | E | O, L | E | O, L | E | O, L | E | O, 0, L, // 0 .. 16
};

unsigned FontSwitches(int font)
{
    static int lastFont = -1;
    static DWORD lastGroups = 0;
    static unsigned last = 0;
    const DWORD groups = *kFontGroups;
    if (font == lastFont && groups == lastGroups) {
        return last;
    }
    unsigned s = 0;
    const int count = *kFontGroupCount;
    for (int n = 0; groups && n < count && n < 17; ++n) {
        if (*reinterpret_cast<const int *>(groups + 8 * static_cast<DWORD>(n) + 4) == font) {
            s = kFontSwitches[n];
            break;
        }
    }
    lastFont = font;
    lastGroups = groups;
    last = s;
    return s;
}

// The heights, as text_draw_glyph and rich_text_draw_glyph read them (disassembly 0x508b74 .. 0x508c88 and
// 0x4f59d3 .. 0x4f5ae4): image n of the packs at 0x12afbe8 (0xcc44 bytes a pack, n >> 14 the pack; its entries'
// pointer first, their count at +0xcc34; past the count the first entry), 72-byte entries, the height a 16-bit
// value at +0x16. text_draw_glyph's line height is text_line_height 0xf13960 (text_draw sets it for the font),
// rich_text_draw_glyph's 11; both move up 2 the characters in kFixedTwo (Windows-1250's Polish letters).
constexpr DWORD kImagePaks = 0x12afbe8, kPakSize = 0xcc44, kPakCount = 0xcc34;
const Var<int> kLineHeight{0xf13960};
constexpr unsigned char kFixedTwo[] = {0xb9, 0xa5, 0xea, 0xca, 0xe6, 0xc6, 0xf1, 0xd1, 0xb3,
                                       0xa3, 0xf3, 0xd3, 0x9f, 0x8f, 0xbf, 0xaf, 0x9c, 0x8c};

int ImageHeight(int image)
{
    if (image < 0 || (image >> 14) >= 16) {
        return -1;
    }
    const DWORD pak = kImagePaks + kPakSize * static_cast<DWORD>(image >> 14);
    const DWORD entries = *core::site::At<DWORD>(pak);
    const int count = *core::site::At<int>(pak + kPakCount);
    if (entries == 0) {
        return -1;
    }
    const int index = image & 0x3fff;
    const DWORD entry = index > count ? entries : entries + 72 * static_cast<DWORD>(index);
    return *reinterpret_cast<const short *>(entry + 0x16);
}

int DrawLineHeight()
{
    return *kLineHeight;
}

// The English edition (core/lang/glyphs.h English): the table as the English Zeus.exe (SHA-256 382bcd28...) has it at
// kGlyphMap, and its font files (the same in every English release). The Polish edition runs this exe with its own Zeus_Fonts (about twenty images redrawn as Polish letters, for this same table and its 18 fixed lifts).
constexpr unsigned char kEnglishTable[224] = {
    0x00, 0x3f, 0x40, 0x00, 0x00, 0x41, 0x00, 0x4a, 0x43, 0x44, 0x42, 0x46, 0x4e, 0x45, 0x4f, 0x4d,
    0x3e, 0x35, 0x36, 0x37, 0x38, 0x39, 0x3a, 0x3b, 0x3c, 0x3d, 0x48, 0x49, 0x00, 0x47, 0x00, 0x4b,
    0x00, 0x1b, 0x1c, 0x1d, 0x1e, 0x1f, 0x20, 0x21, 0x22, 0x23, 0x24, 0x25, 0x26, 0x27, 0x28, 0x29,
    0x2a, 0x2b, 0x2c, 0x2d, 0x2e, 0x2f, 0x30, 0x31, 0x32, 0x33, 0x34, 0x00, 0x4c, 0x00, 0x00, 0x50,
    0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0a, 0x0b, 0x0c, 0x0d, 0x0e, 0x0f,
    0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17, 0x18, 0x19, 0x1a, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x65, 0x61, 0x56, 0x54, 0x70, 0x53, 0x65, 0x67, 0x5b, 0x55, 0x57, 0x59, 0x7e, 0x7c, 0x69, 0x7c,
    0x6a, 0x67, 0x6d, 0x60, 0x5d, 0x5f, 0x64, 0x7e, 0x58, 0x7b, 0x6b, 0x00, 0x52, 0x76, 0x00, 0x56,
    0x52, 0x7f, 0x5e, 0x76, 0x70, 0x70, 0x00, 0x0f, 0x73, 0x55, 0x00, 0x56, 0x00, 0x00, 0x00, 0x7d,
    0x82, 0x00, 0x00, 0x5b, 0x00, 0x00, 0x00, 0x00, 0x00, 0x51, 0x00, 0x00, 0x00, 0x7d, 0x57, 0x5d,
    0x72, 0x70, 0x71, 0x71, 0x69, 0x83, 0x82, 0x65, 0x74, 0x6a, 0x73, 0x73, 0x77, 0x75, 0x76, 0x76,
    0x00, 0x6c, 0x7a, 0x78, 0x79, 0x79, 0x7b, 0x00, 0x84, 0x7e, 0x7c, 0x7d, 0x6b, 0x33, 0x00, 0x68,
    0x78, 0x52, 0x54, 0x71, 0x66, 0x85, 0x65, 0x65, 0x57, 0x56, 0x58, 0x55, 0x5b, 0x5a, 0x5c, 0x59,
    0x00, 0x66, 0x5f, 0x5e, 0x60, 0x60, 0x5d, 0x00, 0x86, 0x63, 0x62, 0x64, 0x61, 0x19, 0x00, 0x19,
};
const core::lang::glyphs::FontFile kEnglishFonts[] = {
    {L"DATA\\Zeus_Fonts.sg3", "a43a608634abf354fe16df72b723522b8116a0711a4e13a6c78d8db1373f18aa"},
    {L"DATA\\Zeus_Fonts.555", "9530c2d54e395ed7f68b6b337aab1be16f13059defe829329290f3d8a2134a11"},
};

const core::lang::glyphs::Game kGlyphGame{
    kGlyphMap, kFixes, static_cast<int>(sizeof(kFixes) / sizeof(kFixes[0])), &FontSwitches,
    core::lang::glyphs::Heights{&ImageHeight, &DrawLineHeight, 11, kFixedTwo, static_cast<int>(sizeof(kFixedTwo))},
    core::lang::glyphs::English{kEnglishFonts, static_cast<int>(sizeof(kEnglishFonts) / sizeof(kEnglishFonts[0])),
                                kEnglishTable}};

// The texts that are names to the game: 9: its window's title, by which it finds itself already running, the name a new
// player starts with (a folder's name later), names of files, a web address; 53: the autosaves; 95: the fields of an
// adventure's text file (0x428a30); 96: the file a new one is copied from.
constexpr core::lang::originals::NameText kNames[] = {{9, 0},  {9, 5},   {9, 7},   {9, 10},
                                                      {9, 11}, {53, -1}, {95, -1}, {96, 0}};

} // namespace

void RegisterSettings()
{
    core::lang::setting::Register(kGameFiles);
}

void Attach()
{
    core::lang::hooks::Attach(kLangLoad, kKeyedLoad, kGameFiles);
}

void AttachGlyphs()
{
    core::lang::glyphs::Attach(kGlyphSites, kGlyphGame);
}

const core::lang::glyphs::English &GlyphEnglish()
{
    return kGlyphGame.english;
}

const Detour *GlyphDetours(int *count)
{
    return core::lang::glyphs::Detours(kGlyphSites, kGlyphGame, count);
}

const Detour *Detours(int *count)
{
    return core::lang::hooks::Detours(kLangLoad, kKeyedLoad, count);
}

const core::lang::GameFiles &Files()
{
    return kGameFiles;
}

core::lang::originals::Names Names()
{
    return {kNames, static_cast<int>(sizeof(kNames) / sizeof(kNames[0]))};
}

} // namespace zeus::language
