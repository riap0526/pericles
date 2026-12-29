// See language.h. The two functions are the same code in Emperor.exe (core/lang/hooks.h has their conventions,
// checked by disassembly: lang_load's callers add esp, 8; keyed_text_load ends in ret 8 and returns ecx).
#include "games/zeus/language.h"

#include "core/lang/font_text.h"
#include "core/lang/game_texts.h"
#include "core/lang/glyphs.h"
#include "core/lang/hooks.h"
#include "core/lang/pack.h"
#include "core/lang/setting.h"
#include "core/lang/text_record.h"
#include "games/zeus/english_messages.h"
#include "games/zeus/english_texts.h"
#include "games/zeus/language_names.h"
#include "games/zeus/text_rooms.h"

#include <iterator>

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
                                       kGlyphMap, true, &kTextRooms};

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
// at 0x12afbec, their count at 0x12bc820 (text_draw compares its font with these): font n is group n + 1 of the file.
// Which images each has in another order, judged by looking at every one of them and by the accents' pixels.
const Var<DWORD> kFontGroups{0x12afbec};
const Var<int> kFontGroupCount{0x12bc820};
constexpr int kFontCount = 17;
constexpr unsigned L = core::lang::glyphs::kLower, E = core::lang::glyphs::kCapitalE, O = core::lang::glyphs::kCapitalO,
                   P = core::lang::glyphs::kPlainE, D = core::lang::glyphs::kDark;
constexpr unsigned kFontSwitches[kFontCount + 1] = {
    0,                                                                   // 0: not a font
    L | E, D, L | E, 0, L, D, L | E | D, L | E, L | E | D, L, L | E | D, // 1 .. 0xb
    L | E | O, L | E | O, L | E | O, L | E | O, 0, L | E | O | P,        // 0xc .. 0x11
};

// Which of the 17 a font is, -1: none.
int FontNumber(int font)
{
    static int lastFont = -1, last = -1;
    static DWORD lastGroups = 0;
    const DWORD groups = *kFontGroups;
    if (font == lastFont && groups == lastGroups) {
        return last;
    }
    int number = -1;
    const int count = *kFontGroupCount;
    for (int n = 0; groups && n < count && n < kFontCount; ++n) {
        if (*reinterpret_cast<const int *>(groups + 8 * static_cast<DWORD>(n) + 4) == font) {
            number = n;
            break;
        }
    }
    lastFont = font;
    lastGroups = groups;
    last = number;
    return number;
}

// Its group in the font file, 0: none.
int FontGroup(int font)
{
    return FontNumber(font) + 1;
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

unsigned char *ImageEntry(int image)
{
    if (image < 0 || (image >> 14) >= 16) {
        return nullptr;
    }
    const DWORD pak = kImagePaks + kPakSize * static_cast<DWORD>(image >> 14);
    const DWORD entries = *core::site::At<DWORD>(pak);
    const int count = *core::site::At<int>(pak + kPakCount);
    if (entries == 0) {
        return nullptr;
    }
    const int index = image & 0x3fff;
    const DWORD entry = index > count ? entries : entries + 72 * static_cast<DWORD>(index);
    return reinterpret_cast<unsigned char *>(entry);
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
    kGlyphMap, kFixes, static_cast<int>(sizeof(kFixes) / sizeof(kFixes[0])),
    core::lang::glyphs::Fonts{kFontSwitches, kFontCount + 1, &FontGroup},
    core::lang::glyphs::Heights{&ImageEntry, &DrawLineHeight, 11, kFixedTwo, static_cast<int>(sizeof(kFixedTwo))},
    core::lang::glyphs::English{kEnglishFonts, static_cast<int>(sizeof(kEnglishFonts) / sizeof(kEnglishFonts[0])),
                                kEnglishTable}};

// The fonts for texts in a language's own font (core/lang/font_text.h). Dark letters with a light edge are for the blue
// panels and buttons (1, 5, 6, 8, 10); the others are light with a dark edge; 0 is a mask in the caller's color.
using core::lang::cjk::Level;
using core::lang::font_text::GameFont;
using core::lang::font_text::Main;
constexpr GameFont kFonts[17] = {
    {Level::Side, Main::Mask, 4, 0}, {Level::Normal, Main::Darker, 6, 0}, {Level::Normal, Main::Lighter, 6, 0}, // 0
    {Level::Normal, Main::Lighter, 6, 0}, {Level::Normal, Main::Lighter, 6, 0}, {Level::Normal, Main::Darker, 6, 0}, // 3
    {Level::Title, Main::Darker, 8, 0, 1}, {Level::Title, Main::Lighter, 8, 0, 1}, {Level::Side, Main::Darker, 6, 0}, // 6
    {Level::Normal, Main::Lighter, 6, 0}, {Level::Side, Main::Darker, 6, 0}, {Level::Side, Main::Lighter, 6, 0}, // 9
    {Level::Side, Main::Lighter, 6, 0}, {Level::Side, Main::Lighter, 6, 0}, {Level::Side, Main::Lighter, 6, 0}, // 0xc
    {Level::Normal, Main::Lighter, 6, 0}, {Level::Side, Main::Lighter, 4, 2}, // 0xf
};
// text_draw 0x508800, __cdecl (text, x, y, font, color, flag): returns 0; a flag that is not 0 only calls a function that
// does nothing (0x401000). Its variables and those of the letters' drawing: 0xf13960 .. 0xf13aa0 (the clip at 0xf139b0;
// the pen 0xf13a70, the characters 0xf13a7c; how a mask is drawn 0xf13970, 0xf13978, 0xf13974).
const Site kTextDraw{"text_draw", 0x508800, {0x51, 0x8a, 0x44, 0x24, 0x1c, 0x84, 0xc0, 0x74}};
const core::lang::font_text::Game kFontGame{kTextDraw, kTextWidth, &FontNumber, kFonts, 17,
                                            0xf13960,  0x140,      0xf139b0,    0xf9c100, 0xf2a698, 0xf9c0e4,
                                            0xf13a70,  0xf13a7c,   0xf13970,    0xf13978, 0xf13974};

// The paragraphs (core/lang/text_lines.h), checked by disassembly: text_draw_wrapped 0x5090a0 (text, x, y, width, font,
// color) and 0x5086e0, the same code with every line drawn by text_draw_centered_str 0x508670 (text, x, y, width, font,
// color, flag) instead of text_draw; all __cdecl, their callers add esp, 0x18 / 0x18 / 0x1c, nothing returned is used.
// Before every line they set 0xf13a78 = 1, 0xf13a70 = 0 and the byte 0xf13a91 = 1; after it 0xf13a64 = the larger of it
// and 0xf13a70, and 0xf13a6c and y go on by 0xf13960 + 5.
const Site kWrapped{"text_draw_wrapped", 0x5090a0, {0x51, 0x53, 0x8b, 0x5c, 0x24, 0x14, 0x55, 0x8b}};
const Site kWrappedCentered{"text_draw_wrapped_centered", 0x5086e0, {0x51, 0x8b, 0x44, 0x24, 0x10, 0x53, 0x8b, 0x5c}};
const Site kDrawCentered{"text_draw_centered_str", 0x508670, {0x8a, 0x44, 0x24, 0x1c, 0x84, 0xc0, 0x74, 0x12}};
const core::lang::text_lines::Game kLinesGame{kWrapped, kWrappedCentered, kTextDraw, kDrawCentered, 0xf13960,
                                              0xf13a70, 0xf13a64,         0xf13a6c,  0xf13a78,      0xf13a91};

// The messages' text (core/lang/message_text.h), checked by disassembly: 0x4f5300 (text, x, y, width, mode; __cdecl, its
// callers add esp, 0x14). Mode 1 sets the count of rows 0xef8c60 to 0 and adds one per line (0x4f533e, 0x4f5759); mode 0
// draws those from 0xef8c58 on, 0xef8c64 of them (0x4f556d .. 0x4f558c), 16 pixels each (0x4f5771). The fonts of the text and of a
// link: 0xef8c9c, 0xef8c98 (0x4f593f, 0x4f594c). A link: 0x4f5260, five numbers from 0xef8220 on, at most 50. A picture
// (0x4f5495 .. 0x4f5720): group 1 of the pack at 0x12c9474, from Poseidon's data on (0x12d60a8, 9 groups or more) its
// group 18, and the number less 1; in the middle of the 0xef8c74 tiles of the frame.
const Site kMessage{"rich_text", 0x4f5300, {0x83, 0xec, 0x28, 0x8b, 0x44, 0x24, 0x34, 0x53}};
const Site kImageDraw{"image_draw", 0x5acf50, {0x81, 0xec, 0x14, 0x01, 0x00, 0x00, 0x8b, 0x84}};
using ImageDraw_fn = void(__thiscall *)(void *images, int id, int x, int y, int a, int b, int c);

int MessagePicture(int number)
{
    const DWORD groups = *core::site::At<DWORD>(0x12c9474); // a pointer
    const DWORD group = groups + 4 + (*core::site::At<int>(0x12d60a8) < 9 ? 0 : 0x48);
    return groups ? *reinterpret_cast<const int *>(group) + 0x8000 + number - 1 : -1;
}

bool MessagePictureSize(int number, int *width, int *height)
{
    const int image = MessagePicture(number);
    if (number <= 0 || image < 0 || (image >> 14) >= 16) {
        return false;
    }
    const DWORD pak = kImagePaks + kPakSize * static_cast<DWORD>(image >> 14);
    const DWORD entries = *core::site::At<DWORD>(pak);
    const int index = image & 0x3fff;
    if (entries == 0) {
        return false;
    }
    const DWORD entry = entries + 72 * static_cast<DWORD>(index <= *core::site::At<int>(pak + kPakCount) ? index : 0);
    *width = *reinterpret_cast<const short *>(entry + 0x14);
    *height = *reinterpret_cast<const short *>(entry + 0x16);
    return *width > 0 && *height > 0;
}

void DrawMessagePicture(int number, int x, int y)
{
    core::site::Function<ImageDraw_fn>(kImageDraw)(core::site::At<void>(0x12aebe8), MessagePicture(number), x, y, 0, 0, 0);
}

// Boxes and lines, for the tests' record (core/lang/text_record.h), by disassembly: a button 0x59f6e0 (a number, x, y,
// width, height, a number); a dialog's ground 0x59ee90 and a sunken panel 0x59f2a0 (x, y, width, height) and a line
// 0x59f600 (x, y, width) in tiles of 16 pixels; a frame 0x509870 (x, y, width, height, color).
const Site kButtonDraw{"button_frame_draw", 0x59f6e0, {0x53, 0x55, 0x56, 0x8b, 0x74, 0x24, 0x1c, 0x8b}};
const Site kDialogDraw{"panel_draw_tiles", 0x59ee90, {0x83, 0xec, 0x08, 0x8b, 0x4c, 0x24, 0x18, 0x55}};
const Site kSunkenDraw{"inner_panel_draw", 0x59f2a0, {0x83, 0xec, 0x08, 0x8b, 0x4c, 0x24, 0x18, 0x55}};
const Site kLineDraw{"separator_draw", 0x59f600, {0x8b, 0x44, 0x24, 0x08, 0x56, 0x57, 0x8b, 0x7c}};
const Site kFrameDraw{"rect_draw", 0x509870, {0x53, 0x55, 0x56, 0x57, 0x8b, 0x7c, 0x24, 0x14}};
const core::lang::text_record::Shape kShapes[] = {
    {kButtonDraw, 'B', 1, 2, 3, 4, 1}, {kDialogDraw, 'P', 0, 1, 2, 3, 16}, {kSunkenDraw, 'P', 0, 1, 2, 3, 16},
    {kLineDraw, 'L', 0, 1, 2, -1, 16}, {kFrameDraw, 'R', 0, 1, 2, 3, 1}};

const core::lang::message_text::Game kMessageGame{
    kMessage, 0xef8c9c, 0xef8c98, 0xef8c58, 0xef8c64, 0xef8c60, 0xef8c74, 0xf13a6c, 0xf13a70,
    0xf13a78, 0xf13a91, 0xef8218, 0xef821c, 0xef8220, &MessagePictureSize, &DrawMessagePicture};

// Where a text is cut at a number of bytes (core/lang/text_cut.h), checked by disassembly. text_length 0x507f00 (text;
// __cdecl): only city_warning_show 0x5231e0 calls it, at 0x523304, and copies that many bytes (0x523383) into a notice
// of 0x78 bytes whose text starts at +0x12, after setting its first 100 bytes to 0 (0x523371): 99 have an end.
// keyed_text_expand 0x505690 (this 0x916bd4; sentence, buffer, size; ret 0xc): full, a '[' without its ']' or an
// unknown tag: al = 0 and no end written (0x505758). city_name_get 0x42e2d0 (this: the city; font, width; ret 8): a
// city whose byte +3 is 0xff has its own name at +0x1f9; it comes back at 0x7773a0, whose next used byte is 0x7773c0.
const Site kTextLength{"text_length", 0x507f00, {0x56, 0x8b, 0x74, 0x24, 0x08, 0xba, 0x10, 0x27}};
const Site kExpand{"keyed_text_expand", 0x505690, {0x51, 0x53, 0x55, 0x56, 0x57, 0x8b, 0x7c, 0x24}};
const Site kCityName{"city_name_get", 0x42e2d0, {0x56, 0x8b, 0xf1, 0x57, 0x8a, 0x46, 0x03, 0x3c}};
const core::lang::text_cut::Game kCutGame{kTextLength, 99, kExpand, kTextWidth, &kCityName, 3, 0x1f9, 0x7773a0,
                                         &language_names::City};

// The texts that are names to the game: 9: its window's title, by which it finds itself already running, the name a new
// player starts with (a folder's name later), names of files, a web address; 53: the autosaves; 95: the fields of an
// adventure's text file (0x428a30); 96: the file a new one is copied from.
constexpr core::lang::originals::NameText kNames[] = {{9, 0},  {9, 5},   {9, 7},   {9, 10},
                                                      {9, 11}, {53, -1}, {95, -1}, {96, 0}};
// The editor of the world map copies the name of a city (group 21, short 331), of a leader (139) and of a place (196) into its
// box; when something is typed there, the box is stored in the map (0x5c2d78, 0x5c2e15, 0x5c2f64). A new map gets texts 37 and
// 38 of group 44 as its description (0x51d04e, 0x51d07f).
constexpr core::lang::originals::NameText kEditorNames[] = {{21, -1}, {331, -1}, {139, -1}, {196, -1}, {44, 37}, {44, 38}};
constexpr core::lang::game_texts::SameTexts kSame[] = {
#include "games/zeus/same_texts.inc"
};
// lang_load reads the text file's start (0x1c bytes) and index (0x1f40) into one place, the messages' index into another,
// and the texts into two buffers it allocates. An event message's title or reason goes into 200 bytes (0x4f2e26, 0x4f2e5b,
// 0x5228f9), the others into 1000 (0x4f2df1).
constexpr core::lang::game_texts::Game kTextsGame{
    0xf29f64, 0xf27f30, 0xf29f68, 0xf13c98, kNames, static_cast<int>(std::size(kNames)), 19, 99, 199, 999,
    {kWrong, static_cast<int>(std::size(kWrong))}, {kWrongTexts, static_cast<int>(std::size(kWrongTexts))},
    {kWrongPages, static_cast<int>(std::size(kWrongPages))}, {kWrongAdventures, static_cast<int>(std::size(kWrongAdventures))},
    "Zeus_Editor_Text.eng", kEditorNames, static_cast<int>(std::size(kEditorNames)), &kTextRooms,
    kSame, static_cast<int>(std::size(kSame))};

} // namespace

void RegisterSettings()
{
    core::lang::game_texts::Attach(kTextsGame); // before the languages are looked at
    core::lang::setting::Register(kGameFiles);
}

void Attach()
{
    core::lang::UseLetters(core::lang::glyphs::Prepare(kGlyphSites, kGlyphGame));
    core::lang::font_text::Offer(kFontGame); // before a language with fonts of its own is read
    core::lang::hooks::Attach(kLangLoad, kKeyedLoad, kGameFiles);
}

void AttachGlyphs()
{
    core::lang::glyphs::Attach(kGlyphSites, kGlyphGame);
    namespace font = core::lang::font_text;
    bool all = font::Attach(core::lang::FontsNamed());
    const bool fonts = all && !font::WhyNot();
    all = (!fonts || (core::lang::text_lines::Attach(kLinesGame) && core::lang::message_text::Attach(kMessageGame))) && all;
    if (!core::lang::text_cut::Attach(kCutGame, fonts && all, !core::lang::setting::Offered().empty())) {
        font::Refuse("the game's functions that cut a text could not be hooked");
        all = false;
    }
    if (!all) {
        core::lang::FontsFailed();
    }
    core::lang::text_record::Attach(kShapes, static_cast<int>(std::size(kShapes)), 0xf2a6dd);
}

const core::lang::game_texts::Game &TextsGame()
{
    return kTextsGame;
}

const core::lang::font_text::Game &FontGame()
{
    return kFontGame;
}

const core::lang::text_lines::Game &LinesGame()
{
    return kLinesGame;
}

const core::lang::text_cut::Game &CutGame()
{
    return kCutGame;
}

const core::lang::message_text::Game &MessageGame()
{
    return kMessageGame;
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
