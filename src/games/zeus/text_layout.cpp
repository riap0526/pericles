// See text_layout.h.
#include "games/zeus/text_layout.h"

#include "core/diag/guard.h"
#include "core/lang/cjk/font_set.h"
#include "core/lang/font_text.h"
#include "core/lang/text_lines.h"
#include "core/log.h"
#include "games/zeus/side_panel.h"
#include "games/zeus/site.h"
#include "games/zeus/text_order.h"

#include <algorithm>
#include <cstring>

// Evidence (Zeus.exe 2.1.4.0, SHA256 382bcd28...0a57), all by disassembly.
//
// The rows a letter covers, from the y its text is drawn at, edge included: the game's plain fonts (1..5, 9, 15) in a
// language's 14 px font -2..12 (first row .. the one after the last), in the side panels' 12 px font -1..11; the small
// fonts (8, 10..14) in 12 px -3..9; the titles (6, 7) in 24 px 1..24. The game's capitals: -3..11, -2..7 and -2..24.
// A separator is 3 rows high (Zeus_Interface.sg3, the interface group 0x1b).
//
// The functions called, all __cdecl (the callers pop): lang_text_centered 0x508d40 (group, text, x, y, width, font,
// color), text_centered 0x508670 (text, x, y, width, font, color, flag), lang_text_wrapped 0x509020 (group, text, x, y,
// width, font, color), text_wrapped 0x5090a0 (text, x, y, width, font, color), text_get_width 0x507da0 (text, font),
// lang_set_current_text 0x508060 (group, text: the text's address to 0xf13a60), separator 0x59f600 (x, y, columns of 16),
// goods_list_make 0x517e30 (no arguments), lang_text_draw 0x508d90 (group, text, x, y, font, color), and the same from a
// window's corner 0x512bf0 (.., fromX, fromY), a number with a word of the language 0x508dd0 (group, text, number, x, y,
// font, color), a number between two signs 0x508f00 (number, before, after, x, y, font, color), text_wrapped_centered
// 0x5086e0 (as text_wrapped) and lang_text_wrapped_centered 0x509060 (as lang_text_wrapped): both add the rows they took
// to 0xf13a6c; building_model 0x433d50 (kind, what; 5: the workers it needs); a text in a row of a list 0x5092d0 (group,
// text, two shorts it adds to the place, font, color, x, y; also the window's corner 0xf2a6ac, 0xf2a6a8, which its callers
// take off before).
//
// The side panel's lists. A list's rows are clicked by a table of 0x1c-byte records that start with the row's rectangle
// (x1, y1, x2, y2 as shorts); buttons_mouse_over 0x432300 and buttons_handle_click 0x4321e0 (__cdecl x, y, table, count)
// add x and y to it. sidebar_category_panel_input 0x517650 gives both the same.
// - The goods, 0x517f50: the list made by 0x517e30 at 0xf9fd28 (18 ints: a good, -1 and -2 the two headings, -3 nothing);
//   every text's place is 0x55 + the y1 of the record of its row (table 0x63da48, its end 0x63dc40 compared at 0x517ff0);
//   the lines below row n at 0x5d + 12 n (0x517f75, 0x517fcd), before the texts: where n is a good of another kind than
//   the next row (0x1607ec4 + 0x60 a good; also read for the headings and nothing, 0x517f87..0x517fad), but not of kind 9.
//   There are 36 records, from 0x1607e68 (made 0 at 0x5bb490). The list is made only when it is drawn: 0 before.
// - The gods, 0x51a5d0: y from (0xf9fff8 * 5 + 15) * 4 (0xf9fff8: the overlay buttons above) in esi, 12 more after every
//   text; a god is its name (0x51a697) and then its state (0x51a6fa a text of group 59, 0x51a74e with a percentage), both
//   centered in 140 pixels from sidebar_x + 0x2d; clicked by table 0x63ee08 from sidebar_x + 0x37 and the same y: 4 gods
//   (name, state), 4 attacking gods, 3 monsters. The room of the attacking gods not there: (4 - n) * 12 at 0x51a8ec.
// - The monuments, 0x51bee0: from (0xf9fff8 * 5) * 4 + 0x3e + 0x22, at most 15; table 0x63f058. The pyramids, 0x51c330: six
//   records of two texts; table 0x63efb0. The beauty report's monuments 0x596180: two columns of 8; table 0x644c00.
// Nothing else in the exe names these tables, and nothing points to the functions but the jumps of
// sidebar_category_panel_draw 0x517000.
//
// The information panel these are in goes from row 76 (one overlay button) to 300, with [ui] side_panel = pericles to 332.
// The last three rows are its frame, the first three its shadow (Zeus_Interface.sg3 484..486, 526..528); the game's own
// headings start in the lightest of them, row 78.
namespace zeus::text_layout {
namespace {

using core::layout::Address;
using core::layout::Byte;
using core::layout::Chosen;
using core::layout::Dword;
using core::layout::Jump;
using core::layout::Row;
using core::layout::Short;
using core::layout::Table;
using core::layout::Window;

core::diag::Feature g_feature{"the places of the windows' texts for the language (games/zeus/text_layout)"};

// The parts that read the game's memory while it runs, each switched off alone.
enum class Part { Goods, Gods, Sentences, Workers, Titles };
core::diag::Feature g_parts[] = {
    {"the goods in the side panel for the language (games/zeus/text_layout)"},
    {"the gods in the side panel for the language (games/zeus/text_layout)"},
    {"the sentences in the side panel for the language (games/zeus/text_layout)"},
    {"the workers in a store's window (games/zeus/text_layout)"},
    {"the titles of messages (games/zeus/text_layout)"},
};

bool g_on = false;   // as asked for last
bool g_tall = false; // the information panel is the longer one

bool Tall()
{
    return side_panel::Active();
}

void Drop(Part part);

// After a fault the game's own code for this part is back at once (its instructions have the same places and lengths, so the
// function that called us goes on).
bool Safely(Part part, void (*run)(void *), void *what)
{
    core::diag::Feature &feature = g_parts[static_cast<int>(part)];
    if (core::diag::Enabled(feature) && core::diag::Guarded(feature, run, what)) {
        return true;
    }
    Drop(part);
    return false;
}

// ---- the game's functions ----

using LangText_fn = int(__cdecl *)(int group, int text, int x, int y, int width, int font, int color);
using Centered_fn = int(__cdecl *)(const char *text, int x, int y, int width, int font, int color, int flag);
using LangDraw_fn = int(__cdecl *)(int group, int text, int x, int y, int font, int color);
using Wrapped_fn = int(__cdecl *)(const char *text, int x, int y, int width, int font, int color);
using Width_fn = int(__cdecl *)(const char *text, int font);
using Draw_fn = int(__cdecl *)(const char *text, int x, int y, int font, int color, int flag);
using SetText_fn = int(__cdecl *)(int group, int text);
using Line_fn = int(__cdecl *)(int x, int y, int columns);
using Void_fn = void(__cdecl *)();

template <typename F> F Game(DWORD address)
{
    return reinterpret_cast<F>(address + g_imageShift);
}
constexpr DWORD kLangCentered = 0x508d40, kCentered = 0x508670, kLangWrapped = 0x509020, kWrapped = 0x5090a0,
                kTextWidth = 0x507da0, kDraw = 0x508800, kSetText = 0x508060, kDrawLine = 0x59f600, kMakeGoods = 0x517e30,
                kLangDraw = 0x508d90, kLangDrawFrom = 0x512bf0, kLangNumber = 0x508dd0, kSignedNumber = 0x508f00,
                kWrappedCentered = 0x5086e0, kLangWrappedCentered = 0x509060, kBuildingModel = 0x433d50,
                kLangInRow = 0x5092d0;

const Var<const char *> kCurrentText{0xf13a60};
const Var<int> kOverlayButtons{0xf9fff8};
const Var<int> kPen{0xf13a70}; // how far the texts drawn since it was made 0 went to the right
const Var<int> kSidebarX{0x10dff34}, kCornerX{0xf2a6ac};

int LangWidth(int group, int text, int font)
{
    Game<SetText_fn>(kSetText)(group, text);
    return Game<Width_fn>(kTextWidth)(*kCurrentText, font);
}

// ---- the rows' records ----

struct Cell {
    short x1, y1, x2, y2;
    BYTE rest[0x14];
};
static_assert(sizeof(Cell) == 0x1c);

// The first row of the letters of all these lists, from the y of their text, and the one after the last: small fonts.
constexpr int kSmallInk = -3, kSmallEnd = 9;

constexpr int kMostGoods = 18, kGodCells = 15, kMonuments = 15, kPyramids = 6, kReportCells = 16;
Cell g_goods[kMostGoods], g_gods[kGodCells], g_monuments[kMonuments], g_pyramids[kPyramids], g_report[kReportCells];

template <int N> void Copy(Cell (&to)[N], DWORD from)
{
    std::memcpy(to, core::site::At<const BYTE>(from), sizeof(to));
}

// A row of the mouse from its letters' first row on.
void Rows(Cell &c, int y, int pitch)
{
    c.y1 = static_cast<short>(y);
    c.y2 = static_cast<short>(y + pitch);
}

// ---- the titles of the messages ----
//
// city_message_layout 0x4f2d80 (screen 5: the help pages, and the messages without a large picture) has the title drawn by
// text_draw_centered_str 0x508670 when the message gives it no x of its own (0x4f3225), from two places: 0x4f327a for the
// messages of kind 4, 0x4f32c5 for all others. The frame it is centered in begins 8 right of the window's left edge
// (0x4f3274, 0x4f32be) and is 20 wider than the window (0x4f326e, 0x4f32bb), so its middle is 18 right of the window's. And
// text_get_width counts a letter of the title's font 1 wider and a blank 2 wider (0x507dd9, 0x507de1) than text_draw goes on
// (0x508840), so a title is about half of all that further left: a long one looks right, a short one does not. A text in a
// language's own font is measured as it is drawn. A title that has its own x stays there.
//
// Its y is 14 below the window's upper edge (0x4f32b8), but the one the message gives for kind 4. The frame's dashed line is in
// the rows 7 and 8, the field below the title begins at 48. A capital's accent reaches 10 above the y: at 14 it lies on that
// line, at 19 it is free, and so is a letter's tail above the field.

constexpr int kTitleIn = 8, kTitleWider = 20; // the game's frame
constexpr int kTitleBlank = 8, kTitleOver = 1;
constexpr int kTitleFont = 6; // of the game's fonts (0x4f3240, 0x4f3287); a pack with fewer has the first one there
const Var<int> kFontCount{0x12bc820};

struct Title {
    const char *text;
    int x, width, font;
};

// How far text_draw goes on over it.
int DrawnWidth(const char *text, int font)
{
    const auto width = Game<Width_fn>(kTextWidth);
    if (core::lang::font_text::Ours(text)) {
        return width(text, font);
    }
    int all = 0;
    for (; *text; ++text) {
        if (static_cast<BYTE>(*text) < ' ') {
            continue; // not drawn
        }
        const char one[2] = {*text, 0};
        const bool blank = *text == ' ' || *text == '_' || *text == '#';
        const int letter = blank ? 0 : width(one, font); // 0: no letter in the font
        all += letter > 0 ? letter - kTitleOver : kTitleBlank;
    }
    return all;
}

// The x that puts the title in the middle of the window. One that is wider than the window stays where the game has it.
void PlaceTitle(void *p)
{
    Title &t = *static_cast<Title *>(p);
    if (*kFontCount < kTitleFont) {
        return;
    }
    const int window = t.width - kTitleWider, drawn = DrawnWidth(t.text, t.font);
    if (drawn > window) {
        return;
    }
    const int gamesPart = std::max((t.width - Game<Width_fn>(kTextWidth)(t.text, t.font)) / 2, 0);
    t.x += (window - drawn) / 2 - kTitleIn - gamesPart;
}

int __cdecl MessageTitle(const char *text, int x, int y, int width, int font, int color, int flag)
{
    Title t{text, x, width, font};
    Safely(Part::Titles, &PlaceTitle, &t);
    return Game<Centered_fn>(kCentered)(text, t.x, y, width, font, color, flag);
}

// ---- the goods ----

constexpr int kGoodsY = 0x55;   // what the game adds to every record
constexpr int kGoodsFirst = -4; // 81: the letters from row 78 on, where a long list needs it
constexpr int kGoodsDown = 6;   // a shorter list so much lower, as far from the frame as the other panels' first texts
constexpr int kLine = 3;        // a separator's height
constexpr int kGoodsList = 0xf9fd28, kGoodsKind = 0x1607ec4, kGoodsKinds = 36, kNothing = -3, kLastKind = 9;
const Var<int> kGoodsCount{0x10dfe3c};

// The game's rule for a line below the row. For the last of 18 it compares with the int behind the list, which is not of the
// list (how many messages there are, up to 1000): one without a record counts as of another kind here, not read.
bool LineBelow(const int *list, int row)
{
    const int good = list[row], next = list[row + 1];
    if (good < 0 || good >= kGoodsKinds) {
        return false;
    }
    const auto kind = [](int of) { return *core::site::At<const int>(kGoodsKind + of * 0x60); };
    if (kind(good) == kLastKind) {
        return false;
    }
    return next < kNothing || next >= kGoodsKinds || kind(next) != kind(good);
}

// As far apart as there is room for, 14 at most, a row with a line below it so much more that the line is free.
void PlaceGoods(void *)
{
    const int *list = core::site::At<const int>(kGoodsList);
    const int most = std::clamp(*kGoodsCount + 2, 0, kMostGoods);
    int end = (g_tall ? 329 : 297) - kGoodsY - kGoodsFirst - kSmallEnd; // the last row's most, from the first
    int last = 0, lines = 0;
    for (int i = 0; i < most; ++i) {
        if (list[i] != kNothing) {
            last = i;
        }
    }
    for (int i = 0; i < last; ++i) {
        lines += LineBelow(list, i);
    }
    end -= LineBelow(list, last) ? kLine : 0; // the game has one below the last row too
    constexpr int kLetters = kSmallEnd - kSmallInk;
    int pitch = 14, more = 0;
    for (; pitch >= 12; --pitch) {
        more = kLetters + kLine - pitch;
        if (last * pitch + lines * more <= end) {
            break;
        }
    }
    if (pitch < 12) {
        pitch = 12;
        more = lines ? std::clamp((end - last * pitch) / lines, 0, kLine) : 0;
    }
    const int down = std::clamp(end - last * pitch - lines * more, 0, kGoodsDown);
    for (int i = 0, y = kGoodsFirst + down; i < kMostGoods; ++i) {
        const int own = pitch + (i < most && LineBelow(list, i) ? more : 0);
        Rows(g_goods[i], y, own);
        y += own;
    }
}

void __cdecl MakeGoods()
{
    Game<Void_fn>(kMakeGoods)();
    Safely(Part::Goods, &PlaceGoods, nullptr);
}

// The line below row n, which the game puts at 0x5d + 12 n: in the middle of what is free between the two rows' letters.
int __cdecl GoodsLine(int x, int y, int columns)
{
    const Cell &row = g_goods[std::clamp((y - 0x5d) / 12, 0, kMostGoods - 1)];
    const int from = row.y1 + kSmallEnd, to = row.y2 + kSmallInk;
    return Game<Line_fn>(kDrawLine)(x, kGoodsY + from + (to - from - kLine) / 2, columns);
}

// "Selling", above the prices of what is sold: they start in one column (0x518377: 0x91, their first digit 6 further), and so
// does this, as near to it as the frame lets a word of two letters. The game puts it right of "Exports", where the English
// word has more room.
constexpr int kSellingX = 0x94;
int __cdecl Selling(int group, int text, const short *more, int font, int color, int, int y)
{
    using Row_fn = int(__cdecl *)(int, int, const short *, int, int, int, int);
    return Game<Row_fn>(kLangInRow)(group, text, more, font, color, *kSidebarX - *kCornerX + kSellingX, y);
}

// ---- the gods ----

constexpr int kGodPitch = 14;
constexpr int kGap = 6;     // between a god's name and its state
constexpr int kCellsX = 10; // the records' x is this much right of the texts'
struct Name {
    int group, text, x, font, color;
} g_name;

constexpr int kGodsFrom = 16; // the game: 15, four rows higher
int GodsY()
{
    return (*kOverlayButtons * 5 + kGodsFrom) * 4;
}

// The records of a list that is full; a god's two are parted where its texts are as soon as they are drawn.
void PlaceGods()
{
    constexpr int kAttackers = 90, kMonsters = 164; // the headings at 1, 76 and 150, the line at 69
    for (int i = 0; i < 4; ++i) {
        Cell &name = g_gods[2 * i], &state = g_gods[2 * i + 1];
        Rows(name, (i + 1) * kGodPitch + kSmallInk, kGodPitch);
        Rows(state, (i + 1) * kGodPitch + kSmallInk, kGodPitch);
        name.x2 = state.x1 = static_cast<short>((name.x1 + state.x2) / 2);
        Rows(g_gods[8 + i], kAttackers + i * kGodPitch + kSmallInk, kGodPitch);
    }
    for (int i = 0; i < 3; ++i) {
        Rows(g_gods[12 + i], kMonsters + i * kGodPitch + kSmallInk, kGodPitch);
    }
}

int __cdecl GodName(int group, int text, int x, int, int, int font, int color)
{
    g_name = Name{group, text, x, font, color};
    return 0;
}

struct Pair {
    const char *state; // nullptr: the text of the group
    int group, text, y, width, font;
    int nameX, nameWidth, stateX, stateWidth;
};

void PlacePair(void *p)
{
    Pair &pair = *static_cast<Pair *>(p);
    const int state = pair.state ? Game<Width_fn>(kTextWidth)(pair.state, pair.font) : LangWidth(pair.group, pair.text, pair.font);
    const int name = LangWidth(g_name.group, g_name.text, g_name.font);
    pair.nameX = g_name.x + std::max(0, (pair.width - name - kGap - state) / 2);
    pair.nameWidth = name;
    pair.stateX = pair.nameX + name + kGap;
    pair.stateWidth = state;
    const int row = (pair.y - GodsY()) / kGodPitch - 1;
    if (row >= 0 && row < 4) {
        Cell &left = g_gods[2 * row], &right = g_gods[2 * row + 1];
        const int part = pair.stateX - kGap / 2 - g_name.x - kCellsX;
        left.x2 = right.x1 = static_cast<short>(std::clamp<int>(part, left.x1, right.x2));
    }
}

// The name, and where the state goes: each is centered in just its own width.
Pair DrawName(const char *state, int group, int text, int y, int width, int font)
{
    Pair pair{state, group, text, y, width, font, g_name.x, width, g_name.x, width};
    Safely(Part::Gods, &PlacePair, &pair);
    Game<LangText_fn>(kLangCentered)(g_name.group, g_name.text, pair.nameX, y, pair.nameWidth, g_name.font, g_name.color);
    return pair;
}

int __cdecl GodState(int group, int text, int, int y, int width, int font, int color)
{
    const Pair pair = DrawName(nullptr, group, text, y, width, font);
    return Game<LangText_fn>(kLangCentered)(group, text, pair.stateX, y, pair.stateWidth, font, color);
}

int __cdecl GodStateText(const char *text, int, int y, int width, int font, int color, int flag)
{
    const Pair pair = DrawName(text, 0, 0, y, width, font);
    return Game<Centered_fn>(kCentered)(text, pair.stateX, y, pair.stateWidth, font, color, flag);
}

// "Monsters attacking", which the game puts at the left: centered as the other two headings, and a little below the gods.
constexpr int kMonstersDown = 4;
int __cdecl MonstersHeading(int group, int text, int x, int y, int, int font, int color)
{
    return Game<LangText_fn>(kLangCentered)(group, text, x - kCellsX, y + kMonstersDown, 140, font, color);
}

// ---- the other lists ----

int MonumentPitch()
{
    return g_tall ? 14 : 13;
}

void PlaceOthers()
{
    for (int i = 0; i < kMonuments; ++i) {
        Rows(g_monuments[i], i * MonumentPitch() + kSmallInk, MonumentPitch());
    }
    for (int i = 0; i < kPyramids; ++i) {
        Rows(g_pyramids[i], 1 + i * 26 + kSmallInk, 26);
    }
    for (int i = 0; i < kReportCells; ++i) {
        Rows(g_report[i], i % 8 * 13 + kSmallInk, 13);
    }
}

void PlaceAll(void *)
{
    Copy(g_goods, 0x63da48);
    Copy(g_gods, 0x63ee08);
    Copy(g_monuments, 0x63f058);
    Copy(g_pyramids, 0x63efb0);
    Copy(g_report, 0x644c00);
    PlaceGods();
    PlaceOthers();
}

// ---- texts that are wrapped wider than their window ----

// The race track's window wraps its texts in its whole width, from 15 pixels right of its left edge.
constexpr int kRaceNarrower = 32;
int __cdecl RaceText(const char *text, int x, int y, int width, int font, int color)
{
    return Game<Wrapped_fn>(kWrapped)(text, x, y, width - kRaceNarrower, font, color);
}

int __cdecl RaceLangText(int group, int text, int x, int y, int width, int font, int color)
{
    return Game<LangText_fn>(kLangWrapped)(group, text, x, y, width - kRaceNarrower, font, color);
}

// The side panel's sentences are centered in 140 pixels, some in 120; its frame has 122: the English breaks between words
// before it comes to the frame, a language that breaks anywhere does not, and ten of its letters do not fit 120. All get
// the frame's width, around the same middle.
//
// One that is a little longer than a row would leave a letter or two alone in the second: its rows get half of it each and
// a letter more, if it still has two of them so (numbers and signs that stay together may need more room).
constexpr int kSideWidth = 122, kSideLeast = 120, kSideLetter = 14; // a letter and what a row needs beside it
struct Sentence {
    const char *text;
    int x, width, font;
    void Resize(int to)
    {
        x += (width - to) / 2;
        width = to;
    }
};

void Halve(void *p)
{
    Sentence &s = *static_cast<Sentence *>(p);
    int pitch = 0;
    if (core::lang::text_lines::Count(s.text, s.width, s.font, 0, &pitch) != 2) {
        return;
    }
    const int half = Game<Width_fn>(kTextWidth)(s.text, s.font) / 2 + kSideLetter;
    if (half < s.width && core::lang::text_lines::Count(s.text, half, s.font, 0, &pitch) == 2) {
        s.Resize(half);
    }
}

Sentence Placed(const char *text, int x, int width, int font)
{
    Sentence s{text, x, width, font};
    if (width >= kSideLeast) {
        s.Resize(kSideWidth);
    }
    Safely(Part::Sentences, &Halve, &s);
    return s;
}

int __cdecl SideText(const char *text, int x, int y, int width, int font, int color)
{
    const Sentence s = Placed(text, x, width, font);
    return Game<Wrapped_fn>(kWrappedCentered)(text, s.x, y, s.width, font, color);
}

int __cdecl SideLangText(int group, int text, int x, int y, int width, int font, int color)
{
    Game<SetText_fn>(kSetText)(group, text);
    const Sentence s = Placed(*kCurrentText, x, width, font);
    return Game<LangText_fn>(kLangWrappedCentered)(group, text, s.x, y, s.width, font, color);
}

// ---- a text to the left of its button ----

// The game puts these at a place of their own from which the English comes near the button; a shorter text ends as near.
// kButton: from the text's place to the button's first column that is not empty (the arrow's picture has two before it).
constexpr int kToButton = 8;
template <int kButton> int __cdecl LangBeside(int group, int text, int x, int y, int font, int color)
{
    return Game<LangDraw_fn>(kLangDraw)(group, text, x + kButton - kToButton - LangWidth(group, text, font), y, font, color);
}

// ---- the workers of the storage windows ----

// How many work there is beside the picture of a worker, 32 rows from row 6 of the frame; below it why there are not more,
// only when there are too few. The game puts it 5 rows below the frame's edge either way: here in the middle beside the
// picture when it is alone, else both of them. The building: 0x118 bytes from 0x92e668, its kind +0, workers +0x30, +0xca
// not 0: it needs none (0x5b1e2a..0x5b1e77); 0xffa158 has its number by then, for a part of a larger one the whole's.
constexpr int kAloneDown = 12, kFirstDown = 3;
void FewWorkers(void *few)
{
    const BYTE *b = core::site::At<const BYTE>(0x92e668) + *core::site::At<const int>(0xffa158) * 0x118;
    const auto word = [b](int at) { return *reinterpret_cast<const short *>(b + at); };
    const int needed = b[0xca] ? 0 : Game<int(__cdecl *)(int, int)>(kBuildingModel)(word(0), 5);
    *static_cast<bool *>(few) = needed > word(0x30);
}

int WorkersDown()
{
    bool few = true;
    Safely(Part::Workers, &FewWorkers, &few);
    return few ? kFirstDown : kAloneDown;
}

int __cdecl WorkersNumber(int group, int text, int number, int x, int y, int font, int color)
{
    using Number_fn = int(__cdecl *)(int, int, int, int, int, int, int);
    return Game<Number_fn>(kLangNumber)(group, text, number, x, y + WorkersDown(), font, color);
}

int __cdecl WorkersNeeded(int number, int before, const char *after, int x, int y, int font, int color)
{
    using Number_fn = int(__cdecl *)(int, int, const char *, int, int, int, int);
    return Game<Number_fn>(kSignedNumber)(number, before, after, x, y + WorkersDown(), font, color);
}

int __cdecl WorkersWord(int group, int text, int x, int y, int font, int color)
{
    return Game<LangDraw_fn>(kLangDraw)(group, text, x, y + WorkersDown(), font, color);
}

// ---- the mythology report ----

// The headings of the city's gods and of its heroes: as far from the left as the lists below them and the other two
// headings.
int __cdecl ListHeading(int group, int text, int x, int y, int font, int color, int fromX, int fromY)
{
    using Text_fn = int(__cdecl *)(int, int, int, int, int, int, int, int);
    return Game<Text_fn>(kLangDrawFrom)(group, text, x + 5, y, font, color, fromX, fromY);
}

// ---- names right of a number ----

// Lists with a number in front of each name: the game puts the name right of the number, so the names are in a column only
// where the numbers are equally wide (a 1 is a third as wide as a 2). Here as if every number had the two widest digits; a
// longer number still moves its name. kNumber: how far such a number takes the pen, the blanks before and behind it
// included. kLess: what the game leaves between the two besides.
constexpr int kReportNumber = 40, kSmallNumber = 36;
template <int kNumber, int kLess>
int __cdecl NameInColumn(int group, int text, int x, int y, int font, int color, int fromX, int fromY)
{
    using Text_fn = int(__cdecl *)(int, int, int, int, int, int, int, int);
    return Game<Text_fn>(kLangDrawFrom)(group, text, x + std::max(kNumber - *kPen, 0) - kLess, y, font, color, fromX, fromY);
}

// ---- the military report ----

// "None" below the heading of a list without a company: as far down as a company's name is in its row.
int __cdecl NoCompany(int group, int text, int x, int y, int width, int font, int color, int fromX, int fromY)
{
    using Text_fn = int(__cdecl *)(int, int, int, int, int, int, int, int, int);
    return Game<Text_fn>(0x512b50)(group, text, x, y + 4, width, font, color, fromX, fromY);
}

// ---- the side panel's drawing ----

// Draws the panel; first the lists for the information panel as long as it is now ([ui] side_panel changed).
int __cdecl SidePanel()
{
    if (Tall() != g_tall) {
        Apply();
    }
    return Game<int(__cdecl *)()>(0x517480)();
}

// The texts of the world map's side panel 0x5980c0 (no arguments; the only way to it is this jump), in the side panel's
// size of letters as the other panels' are (games/zeus/side_panel). The call before the jump, the first instruction of
// 0x597e50, may have the hook of games/zeus/resolution; the jump runs after it either way.
int __cdecl WorldPanel()
{
    const core::lang::font_text::OnSide side;
    return Game<int(__cdecl *)()>(0x5980c0)();
}

// ---- texts in another size, with a shadow, or further right ----

// The name of the adventure above its description, whose letters are a message's: as large.
int __cdecl AdventureName(const char *text, int x, int y, int width, int font, int color, int flag)
{
    const core::lang::font_text::InSize size(core::lang::cjk::Level::Text);
    return Game<Centered_fn>(kCentered)(text, x, y, width, font, color, flag);
}

// The names of the cities on the map to choose a colony from. The game's letters are bold enough for the map without
// anything around them; the language's thin ones get the shadow the names on the world map have.
const Var<int> kMaskPlain{0xf13970}, kMaskShadow{0xf13974}, kMaskOutline{0xf13978};
int __cdecl ColonyName(const char *text, int x, int y, int font, int color, int flag)
{
    const int plain = *kMaskPlain, shadow = *kMaskShadow, outline = *kMaskOutline;
    *kMaskPlain = 0;
    *kMaskShadow = 1;
    *kMaskOutline = 0;
    const int r = Game<Draw_fn>(kDraw)(text, x, y, font, color, flag);
    *kMaskPlain = plain;
    *kMaskShadow = shadow;
    *kMaskOutline = outline;
    return r;
}

// What a message is about, in the short list of messages: right of the date, whose year may have five digits.
constexpr int kSubjectRight = 52;
int __cdecl MessageSubject(const char *text, int x, int y, int font, int color, int flag)
{
    return Game<Draw_fn>(kDraw)(text, x + kSubjectRight, y, font, color, flag);
}

// ---- the table ----

template <typename F> const void *To(F *function)
{
    return reinterpret_cast<const void *>(function);
}

const Row kGoodsRows[] = {
    Jump(0x517f5a, {0xe8, 0xd1, 0xfe, 0xff, 0xff}, To(&MakeGoods)),
    Jump(0x517fbc, {0xe8, 0x3f, 0x76, 0x08, 0x00}, To(&GoodsLine)),
    Address(0x517fe8, {0xc7, 0x44, 0x24, 0x14, 0x48, 0xda, 0x63, 0x00}, g_goods),
    Address(0x517ff0, {0x81, 0x7c, 0x24, 0x14, 0x40, 0xdc, 0x63, 0x00}, g_goods + kMostGoods),
    Address(0x517705, {0x68, 0x48, 0xda, 0x63, 0x00}, g_goods),
    Byte(0x51770d, {0x6a, 0x55}, kGoodsY + kSmallInk),
    Address(0x517732, {0x68, 0x48, 0xda, 0x63, 0x00}, g_goods),
    Byte(0x51773a, {0x6a, 0x55}, kGoodsY + kSmallInk),
};
const Row kSellingRows[] = {
    Jump(0x5181fc, {0xe8, 0xcf, 0x10, 0xff, 0xff}, To(&Selling)),
};

// From 84 with one overlay button: the heading, the gods from 98, the line 153, the heading 160, those attacking from 174,
// the heading 234, the monsters from 248; the last letter ends at 285.
const Row kGodsRows[] = {
    Byte(0x51a5eb, {0x8d, 0x74, 0xb6, 0x0f}, kGodsFrom),
    Byte(0x51774d, {0x8d, 0x44, 0x80, 0x0f}, kGodsFrom),
    Byte(0x517781, {0x8d, 0x54, 0x80, 0x0f}, kGodsFrom),
    Byte(0x51a62a, {0x83, 0xc6, 0x0c}, 14),
    Jump(0x51a697, {0xe8, 0xa4, 0xe6, 0xfe, 0xff}, To(&GodName)),
    Byte(0x51a6b7, {0x83, 0xc6, 0x0c}, 0), // the state in its god's row
    Jump(0x51a6fa, {0xe8, 0x41, 0xe6, 0xfe, 0xff}, To(&GodState)),
    Jump(0x51a74e, {0xe8, 0x1d, 0xdf, 0xfe, 0xff}, To(&GodStateText)),
    Byte(0x51a75e, {0x83, 0xc6, 0x0c}, 14),
    Dword(0x51a7aa, {0x8d, 0x34, 0x8d, 0xac, 0x00, 0x00, 0x00}, 0x8c),
    Byte(0x51a7b1, {0x8d, 0x56, 0xf8}, -7),
    Byte(0x51a7f1, {0x83, 0xc6, 0x0c}, 14),
    Byte(0x51a887, {0x83, 0xc6, 0x0c}, 14),
    Byte(0x51a8dd, {0x83, 0xc6, 0x0c}, 14),
    // lea eax, [eax+eax*2]; lea esi, [esi+eax*4] (12 a row) -> imul eax, eax, 14; add esi, eax; nop
    Dword(0x51a8ec, {0x8d, 0x04, 0x40, 0x8d}, 0x010ec06b),
    Short(0x51a8f0, {0x34, 0x86}, static_cast<short>(0x90c6)),
    Jump(0x51a921, {0xe8, 0xfa, 0xe6, 0xfe, 0xff}, To(&MonstersHeading)),
    Byte(0x51a929, {0x83, 0xc6, 0x0c}, 14 + kMonstersDown),
    Byte(0x51a9e0, {0x83, 0xc6, 0x0c}, 14),
    Address(0x517753, {0x68, 0x08, 0xee, 0x63, 0x00}, g_gods),
    Address(0x51777c, {0x68, 0x08, 0xee, 0x63, 0x00}, g_gods),
};

// The heading has one row (the game leaves room for two): the list 16 higher, and all of it 3 lower.
const Row kMonumentRows[] = {
    Dword(0x51bf01, {0x8d, 0x2c, 0x8d, 0x3e, 0x00, 0x00, 0x00}, 0x41),
    Byte(0x51bff6, {0x83, 0xc5, 0x22}, 0x12),
    Chosen(Byte(0x51c0f6, {0x83, 0xc5, 0x0c}, 0), &MonumentPitch),
    Chosen(Byte(0x51c133, {0x83, 0xc5, 0x0c}, 0), &MonumentPitch),
    Chosen(Byte(0x51c185, {0x83, 0xc5, 0x0c}, 0), &MonumentPitch),
    Chosen(Byte(0x51c1f5, {0x83, 0xc5, 0x0c}, 0), &MonumentPitch),
    Address(0x517817, {0x68, 0x58, 0xf0, 0x63, 0x00}, g_monuments),
    Dword(0x517827, {0x8d, 0x14, 0x8d, 0x60, 0x00, 0x00, 0x00}, 0x53),
    Address(0x517848, {0x68, 0x58, 0xf0, 0x63, 0x00}, g_monuments),
    Dword(0x517858, {0x8d, 0x14, 0x8d, 0x60, 0x00, 0x00, 0x00}, 0x53),
};

// Thirteen a row: the heading 85, six pyramids from 98, the heading 254, the two last rows 270 and 284.
const Row kPyramidRows[] = {
    Dword(0x51c349, {0x8d, 0x34, 0x8d, 0x3e, 0x00, 0x00, 0x00}, 0x41),
    Dword(0x5177c2, {0x8d, 0x14, 0x8d, 0x49, 0x00, 0x00, 0x00}, 0x4d),
    Dword(0x5177f7, {0x8d, 0x14, 0x8d, 0x49, 0x00, 0x00, 0x00}, 0x4d),
    Dword(0x51c350, {0x8d, 0x96, 0x9c, 0x00, 0x00, 0x00}, 0xa9),
    Byte(0x51c3f8, {0x83, 0xc6, 0x0b}, 13),
    Byte(0x51c4f5, {0x83, 0xc6, 0x0c}, 13),
    Byte(0x51c69e, {0x83, 0xc6, 0x0c}, 13),
    Byte(0x51c71b, {0x83, 0xc6, 0x1e}, 16),
    Byte(0x51c77e, {0x83, 0xc6, 0x0c}, 14),
    Address(0x5177b2, {0x68, 0xb0, 0xef, 0x63, 0x00}, g_pyramids),
    Address(0x5177e7, {0x68, 0xb0, 0xef, 0x63, 0x00}, g_pyramids),
};

// Fourteen a row for both of a pair (the game: 12, then 14), from 10 higher.
const Row kCultureRows[] = {
    Byte(0x51a057, {0x8d, 0x4c, 0x30, 0xf8}, -5), Byte(0x51a069, {0x83, 0xc6, 0x20}, 22),
    Byte(0x51a0a3, {0x83, 0xc6, 0x0c}, 14),       Byte(0x51a172, {0x83, 0xc6, 0x0c}, 14),
    Byte(0x51a237, {0x83, 0xc6, 0x0c}, 14),       Byte(0x51a30b, {0x83, 0xc6, 0x0c}, 14),
};
const Row kScienceRows[] = {
    Byte(0x519db9, {0x8d, 0x54, 0x31, 0xf8}, -5), Byte(0x519dcc, {0x83, 0xc6, 0x20}, 22),
    Byte(0x519dff, {0x83, 0xc6, 0x0c}, 14),       Byte(0x519e64, {0x83, 0xc6, 0x0c}, 14),
    Byte(0x519ec9, {0x83, 0xc6, 0x0c}, 14),       Byte(0x519f25, {0x83, 0xc6, 0x0c}, 14),
};

// The list 3 lower, away from its heading; its rows thirteen apart.
const Row kBeautyRows[] = {
    Byte(0x596a52, {0x83, 0xc3, 0x0e}, 17),       Byte(0x596b63, {0x83, 0xc3, 0x0c}, 13),
    Byte(0x596bb6, {0x83, 0xc3, 0x0c}, 13),       Byte(0x596c1e, {0x83, 0xc3, 0x0c}, 13),
    Byte(0x596ca0, {0x83, 0xc3, 0x0c}, 13),       Byte(0x596dfe, {0x8d, 0x7c, 0x11, 0x86}, -0x77),
    Address(0x596e0c, {0x68, 0x00, 0x4c, 0x64, 0x00}, g_report),
    Address(0x596e1e, {0x68, 0x00, 0x4c, 0x64, 0x00}, g_report),
    Address(0x596e38, {0x68, 0x00, 0x4c, 0x64, 0x00}, g_report),
};

// What the panels say in sentences: administration, industry, husbandry, hygiene and safety; population, culture, sciences
// and monuments.
const Row kSideTextRows[] = {
    Jump(0x51855b, {0xe8, 0x80, 0x01, 0xff, 0xff}, To(&SideText)),
    Jump(0x5185cb, {0xe8, 0x10, 0x01, 0xff, 0xff}, To(&SideText)),
    Jump(0x518643, {0xe8, 0x98, 0x00, 0xff, 0xff}, To(&SideText)),
    Jump(0x51887c, {0xe8, 0x5f, 0xfe, 0xfe, 0xff}, To(&SideText)),
    Jump(0x518d11, {0xe8, 0x4a, 0x03, 0xff, 0xff}, To(&SideLangText)),
    Jump(0x518da7, {0xe8, 0xb4, 0x02, 0xff, 0xff}, To(&SideLangText)),
    Jump(0x518df6, {0xe8, 0x65, 0x02, 0xff, 0xff}, To(&SideLangText)),
    Jump(0x518e2f, {0xe8, 0x2c, 0x02, 0xff, 0xff}, To(&SideLangText)),
    Jump(0x51961d, {0xe8, 0x3e, 0xfa, 0xfe, 0xff}, To(&SideLangText)),
    Jump(0x5196b3, {0xe8, 0xa8, 0xf9, 0xfe, 0xff}, To(&SideLangText)),
    Jump(0x5196f1, {0xe8, 0x6a, 0xf9, 0xfe, 0xff}, To(&SideLangText)),
    Jump(0x519736, {0xe8, 0x25, 0xf9, 0xfe, 0xff}, To(&SideLangText)),
    Jump(0x51978f, {0xe8, 0xcc, 0xf8, 0xfe, 0xff}, To(&SideLangText)),
    Jump(0x519812, {0xe8, 0x49, 0xf8, 0xfe, 0xff}, To(&SideLangText)),
    Jump(0x519aa5, {0xe8, 0xb6, 0xf5, 0xfe, 0xff}, To(&SideLangText)),
    Jump(0x519ae0, {0xe8, 0x7b, 0xf5, 0xfe, 0xff}, To(&SideLangText)),
    Jump(0x519b0b, {0xe8, 0x50, 0xf5, 0xfe, 0xff}, To(&SideLangText)),
    Jump(0x519b60, {0xe8, 0xfb, 0xf4, 0xfe, 0xff}, To(&SideLangText)),
    Jump(0x519bc1, {0xe8, 0x9a, 0xf4, 0xfe, 0xff}, To(&SideLangText)),
    Jump(0x519da4, {0xe8, 0xb7, 0xf2, 0xfe, 0xff}, To(&SideLangText)),
    Jump(0x51a041, {0xe8, 0x1a, 0xf0, 0xfe, 0xff}, To(&SideLangText)),
    Jump(0x51bf5d, {0xe8, 0xfe, 0xd0, 0xfe, 0xff}, To(&SideLangText)),
};
// The tutorials' buttons are drawn from 80 left of their records, their texts from 65 and 67: in the middle of the button.
const Row kTutorialRows[] = {
    Byte(0x5be9ba, {0x6a, 0xbf}, -0x50),
    Byte(0x5bea36, {0x6a, 0xbd}, -0x50),
};
// The four buttons below the leaders, and those of the window that calls the army: 4 and 6 right of the middle.
const Row kLeaderButtonRows[] = {
    Byte(0x586240, {0x6a, 0x04}, 0),
    Byte(0x58627a, {0x6a, 0x04}, 0),
    Byte(0x5862b1, {0x6a, 0x04}, 0),
    Byte(0x5862eb, {0x6a, 0x04}, 0),
};
const Row kArmyButtonRows[] = {
    Byte(0x5bcd9f, {0x6a, 0x06}, 0),
    Byte(0x5bcdc3, {0x6a, 0x06}, 0),
};
// "Proceed" and "Begin adventure", "Continue" below a name, "To the city".
const Row kBesideButtonRows[] = {
    Jump(0x4247e1, {0xe8, 0xaa, 0x45, 0x0e, 0x00}, To(&LangBeside<72>)),
    Jump(0x424819, {0xe8, 0x72, 0x45, 0x0e, 0x00}, To(&LangBeside<142>)),
    Jump(0x424ffd, {0xe8, 0x8e, 0x3d, 0x0e, 0x00}, To(&LangBeside<94>)),
    Jump(0x52ec78, {0xe8, 0x13, 0xa1, 0xfd, 0xff}, To(&LangBeside<100>)),
};
const Row kMythologyRows[] = {
    Jump(0x597146, {0xe8, 0xa5, 0xba, 0xf7, 0xff}, To(&ListHeading)),
    Jump(0x5973c3, {0xe8, 0x28, 0xb8, 0xf7, 0xff}, To(&ListHeading)),
};
// The names of the reports on culture and on the sciences, and the two lines on safety.
const Row kCultureNameRows[] = {
    Jump(0x594e41, {0xe8, 0xaa, 0xdd, 0xf7, 0xff}, To(&NameInColumn<kReportNumber, 0>)),
};
const Row kScienceNameRows[] = {
    Jump(0x594aa1, {0xe8, 0x4a, 0xe1, 0xf7, 0xff}, To(&NameInColumn<kReportNumber, 10>)),
};
const Row kSafetyNameRows[] = {
    Jump(0x5945a0, {0xe8, 0x4b, 0xe6, 0xf7, 0xff}, To(&NameInColumn<kSmallNumber, 0>)),
    Jump(0x59463d, {0xe8, 0xae, 0xe5, 0xf7, 0xff}, To(&NameInColumn<kSmallNumber, 0>)),
};

const Row kSidePanelRows[] = {
    Jump(0x517c99, {0xe8, 0xe2, 0xf7, 0xff, 0xff}, To(&SidePanel)),
};
// The name bar under the panel (the game's own side panel only), its letters inside its frame.
const Row kNameBarRows[] = {
    Dword(0x517289, {0x68, 0x34, 0x01, 0x00, 0x00}, 0x133),
    Dword(0x5172c8, {0x68, 0x34, 0x01, 0x00, 0x00}, 0x133),
    Dword(0x51736c, {0x68, 0x34, 0x01, 0x00, 0x00}, 0x133),
    Dword(0x517469, {0x68, 0x36, 0x01, 0x00, 0x00}, 0x133),
};
const Row kOverlayRows[] = {Byte(0x517134, {0x83, 0xc5, 0x26}, 0x24)};
// The number below the text before it.
const Row kPopulationRows[] = {Byte(0x518ba5, {0x8d, 0x4e, 0x0a}, 13)};
const Row kOverviewRows[] = {Byte(0x5b7626, {0x83, 0xc6, 0xfb}, -2)}; // "(more)" below the last request
const Row kShipRows[] = {Byte(0x52596a, {0x8d, 0x57, 0x07}, 5)};      // the ship's name above its state
// The world map: the panel's size of letters; the tribute below six goods.
const Row kWorldRows[] = {
    Jump(0x597e55, {0xe9, 0x66, 0x02, 0x00, 0x00}, To(&WorldPanel)),
    Dword(0x598fe8, {0x68, 0x9c, 0x01, 0x00, 0x00}, 0x1a1), Dword(0x599030, {0x68, 0xa8, 0x01, 0x00, 0x00}, 0x1ad),
    Dword(0x5990cb, {0x68, 0xa8, 0x01, 0x00, 0x00}, 0x1ad), Dword(0x599065, {0x68, 0xac, 0x01, 0x00, 0x00}, 0x1b1),
    Dword(0x5990af, {0x68, 0xac, 0x01, 0x00, 0x00}, 0x1b1), Dword(0x599113, {0x68, 0xac, 0x01, 0x00, 0x00}, 0x1b1),
    Dword(0x599156, {0x68, 0xac, 0x01, 0x00, 0x00}, 0x1b1), Dword(0x599189, {0x68, 0xac, 0x01, 0x00, 0x00}, 0x1b1),
    Dword(0x5991d2, {0x68, 0xbc, 0x01, 0x00, 0x00}, 0x1c0),
};

// What a house says about itself, below the window's title (0x57fc25 is a text's number, not a place).
const Row kHouseRows[] = {
    Byte(0x57fa74, {0x83, 0xc1, 0x24}, 0x2c), Byte(0x57fad0, {0x83, 0xc1, 0x24}, 0x2c),
    Byte(0x57fc15, {0x83, 0xc2, 0x24}, 0x2c), Byte(0x57fc78, {0x83, 0xc1, 0x24}, 0x2c),
    Byte(0x57fd0f, {0x83, 0xc0, 0x24}, 0x2c), Byte(0x57fd57, {0x83, 0xc1, 0x24}, 0x2c),
    Byte(0x57fd9e, {0x83, 0xc0, 0x24}, 0x2c), Byte(0x57fde8, {0x83, 0xc1, 0x34}, 0x3c),
};
const Row kWatchtowerRows[] = {Byte(0x579fd7, {0x83, 0xc1, 0x24}, 0x2c)};
const Row kTaxOfficeRows[] = {
    Byte(0x57d379, {0x83, 0xc1, 0x38}, 0x48),
    Byte(0x57d3ca, {0x83, 0xc1, 0x38}, 0x48),
    Byte(0x57d418, {0x83, 0xc1, 0x38}, 0x48),
};
const Row kMintRows[] = {
    Byte(0x58341a, {0x83, 0xc1, 0x39}, 0x3c),
    Byte(0x583452, {0x83, 0xc1, 0x39}, 0x3c),
    Byte(0x5834d8, {0x83, 0xc1, 0x39}, 0x3c),
};
const Row kHeroHallRows[] = {Byte(0x57c9e1, {0x8d, 0x7b, 0x40}, 0x3e)};
const Row kEmptyLandRows[] = {Byte(0x57ff58, {0x83, 0xc1, 0x08}, 10)}; // the title as in every other window
// The granary and the storehouse: the title up from the state below it, the two lines down from the text above them.
const Row kStorageRows[] = {
    Byte(0x5b2c60, {0x83, 0xc1, 0x0a}, 8),
    Byte(0x5b2e93, {0x8d, 0x44, 0x30, 0x0a}, 11),
    Byte(0x5b2fba, {0x8d, 0x44, 0x30, 0x0a}, 11),
};
// The agora: what a vendor says of its goods, below why there are too few workers; its goods' picture with it.
const Row kAgoraRows[] = {
    Dword(0x57ab7b, {0x81, 0xc1, 0x1a, 0x01, 0x00, 0x00}, 0x11d), Dword(0x57acf6, {0x81, 0xc1, 0x1a, 0x01, 0x00, 0x00}, 0x11d),
    Dword(0x57ad67, {0x81, 0xc1, 0x1a, 0x01, 0x00, 0x00}, 0x11d), Dword(0x57adc4, {0x81, 0xc1, 0x1a, 0x01, 0x00, 0x00}, 0x11d),
    Dword(0x57af03, {0x05, 0x1a, 0x01, 0x00, 0x00}, 0x11d),       Dword(0x57af50, {0x81, 0xc1, 0x1a, 0x01, 0x00, 0x00}, 0x11d),
    Dword(0x57b058, {0x81, 0xc1, 0x1a, 0x01, 0x00, 0x00}, 0x11d), Dword(0x57b0a0, {0x05, 0x1a, 0x01, 0x00, 0x00}, 0x11d),
    Dword(0x57b0fd, {0x81, 0xc2, 0x1a, 0x01, 0x00, 0x00}, 0x11d),
};
// The state of a building that makes something, below its stock: a place of its own for each state.
const Row kMakerRows[] = {
    Byte(0x58353f, {0x83, 0xc1, 0x4b}, 0x4d), Byte(0x583592, {0x83, 0xc1, 0x4b}, 0x4d),
    Byte(0x5835e0, {0x83, 0xc1, 0x4b}, 0x4d), Byte(0x583638, {0x83, 0xc1, 0x4b}, 0x4d),
    Byte(0x583689, {0x83, 0xc1, 0x4b}, 0x4d), Byte(0x5836e5, {0x83, 0xc1, 0x4b}, 0x4d),
    Byte(0x583737, {0x83, 0xc1, 0x4b}, 0x4d), Byte(0x5838d3, {0x83, 0xc1, 0x4b}, 0x4d),
    Byte(0x583927, {0x83, 0xc1, 0x4b}, 0x4d), Byte(0x583974, {0x83, 0xc1, 0x4b}, 0x4d),
    Byte(0x5839c1, {0x83, 0xc1, 0x4b}, 0x4d), Byte(0x583a0f, {0x83, 0xc1, 0x4b}, 0x4d),
    Byte(0x583a50, {0x83, 0xc1, 0x4b}, 0x4d),
};
// How many work in a granary, a storehouse or a trading post, why they are too few, and what they do below the picture. In
// every language: the brackets of the game's fonts touch the frame too, and their letters are about as high as ours.
const Row kStoreWorkerRows[] = {
    Jump(0x5b1f0e, {0xe8, 0xbd, 0x6e, 0xf5, 0xff}, To(&WorkersNumber)),
    Jump(0x5b1f62, {0xe8, 0x99, 0x6f, 0xf5, 0xff}, To(&WorkersNeeded)),
    Jump(0x5b1f7a, {0xe8, 0x11, 0x6e, 0xf5, 0xff}, To(&WorkersWord)),
    Byte(0x5b1f93, {0x83, 0xc5, 0x14}, 0x1a),
    Byte(0x5b3508, {0x83, 0xe9, 0x18}, 0x15),
};
// The title of a help page or a message without a picture. In every language.
const Row kMessageTitleRows[] = {
    Byte(0x4f32b8, {0x83, 0xc1, 0x0e}, 19),
    Jump(0x4f327a, {0xe8, 0xf1, 0x53, 0x01, 0x00}, To(&MessageTitle)),
    Jump(0x4f32c5, {0xe8, 0xa6, 0x53, 0x01, 0x00}, To(&MessageTitle)),
};
const Row kTradingPostRows[] = {Byte(0x5b3fe5, {0x83, 0xc3, 0xf5}, -9)}; // "nothing" below "imports"
const Row kPriceRows[] = {Byte(0x5baed1, {0x83, 0xc0, 0x27}, 0x25)};     // "prices" above the list's frame
// "Right-click to continue" away from the seam at the lower edge.
const Row kEmptyWindowRows[] = {
    Byte(0x5731b4, {0x8d, 0x4c, 0x08, 0xea}, -0x18),
    Byte(0x57ffac, {0x8d, 0x4c, 0x08, 0xea}, -0x18),
};
// A company or a figure: three lines, one pixel more between them; the kind away from the number before it.
const Row kFigureRows[] = {
    Byte(0x524f26, {0x8d, 0x43, 0x28}, 0x2a),
    Byte(0x524f4c, {0x8d, 0x43, 0x28}, 0x2a),
    Byte(0x52503f, {0x83, 0xc3, 0x19}, 0x1a),
    Byte(0x52506c, {0x8d, 0x54, 0x39, 0xf4}, -8),
};
// The goals, the victory and a mission's introduction: the names up from the line below them, the headings up from the
// frame below them.
const Row kGoalRows[] = {
    Byte(0x52c14c, {0x8d, 0x56, 0x2a}, 0x27), Byte(0x52c2fe, {0x83, 0xc2, 0x40}, 0x3e),
    Byte(0x52c32b, {0x83, 0xc1, 0x40}, 0x3e), Byte(0x52c377, {0x8d, 0x71, 0x40}, 0x3e),
    Byte(0x52caed, {0x8d, 0x4b, 0x2a}, 0x27),
};
const Row kIntroductionRows[] = {
    Byte(0x52e5ad, {0x8d, 0x55, 0x40}, 0x3e),
    Byte(0x52e900, {0x8d, 0x43, 0x2a}, 0x27),
};
const Row kRaceRows[] = {
    Jump(0x56ea83, {0xe8, 0x98, 0xa5, 0xf9, 0xff}, To(&RaceLangText)),
    Jump(0x56ead9, {0xe8, 0x42, 0xa5, 0xf9, 0xff}, To(&RaceLangText)),
    Jump(0x56eb39, {0xe8, 0xe2, 0xa4, 0xf9, 0xff}, To(&RaceLangText)),
    Jump(0x56ebaa, {0xe8, 0x71, 0xa4, 0xf9, 0xff}, To(&RaceLangText)),
    Jump(0x56ec5e, {0xe8, 0xbd, 0xa3, 0xf9, 0xff}, To(&RaceLangText)),
    Jump(0x56ee87, {0xe8, 0x94, 0xa1, 0xf9, 0xff}, To(&RaceLangText)),
    Jump(0x56eeff, {0xe8, 0x9c, 0xa1, 0xf9, 0xff}, To(&RaceText)),
};

// The names in the build menu one lower, level with their prices.
const Row kBuildMenuRows[] = {
    Byte(0x58f76d, {0x8d, 0x54, 0x0e, 0x71}, 0x72), Byte(0x58f808, {0x8d, 0x44, 0x16, 0x71}, 0x72),
    Byte(0x58f8b7, {0x8d, 0x54, 0x0e, 0x71}, 0x72), Byte(0x58fa4a, {0x8d, 0x4c, 0x06, 0x71}, 0x72),
    Byte(0x58fcc9, {0x8d, 0x4c, 0x06, 0x71}, 0x72), Byte(0x58fe31, {0x8d, 0x4c, 0x06, 0x71}, 0x72),
};
// The headings of the lists of soldiers to send, up from their first rows.
const Row kMusterRows[] = {
    Byte(0x5bc7e2, {0x83, 0xc2, 0x0b}, 7), Byte(0x5bc83c, {0x83, 0xc2, 0x0b}, 7),
    Byte(0x5bc889, {0x83, 0xc2, 0x0b}, 7), Byte(0x5bc8e2, {0x83, 0xc2, 0x0b}, 7),
    Byte(0x5bc97f, {0x83, 0xc0, 0x0b}, 7), Byte(0x5bc9ca, {0x83, 0xc0, 0x0b}, 7),
    Byte(0x5bca15, {0x83, 0xc0, 0x0b}, 7), Byte(0x5bca6c, {0x83, 0xc0, 0x0b}, 7),
    // "None" in the two lists on the left: with the other one full, an empty one is two tiles high, and the game's place
    // is on its frame. The lists on the right have a height of their own, with room for it.
    Byte(0x5bcaff, {0x83, 0xc2, 0x1d}, 20), Byte(0x5bcb4e, {0x83, 0xc2, 0x1d}, 20),
};
// The heading and "none" of the two lists of other troops; the first list has its heading above the panel.
const Row kMilitaryRows[] = {
    Jump(0x592d4a, {0xe8, 0x01, 0xfe, 0xf7, 0xff}, To(&NoCompany)),
    Jump(0x59301d, {0xe8, 0x2e, 0xfb, 0xf7, 0xff}, To(&NoCompany)),
};
const Row kIndustryRows[] = {Dword(0x5908c1, {0x05, 0xf4, 0x00, 0x00, 0x00}, 0xf0)};
// The City Overview report: its list of requests a tile longer, "(more)" away from the last one.
const Row kCityReportRows[] = {
    Byte(0x5b7f19, {0x6a, 0x0c}, 13),
    Byte(0x5b85d8, {0x83, 0xc6, 0xfb}, -2),
};
const Row kAdventureRows[] = {Byte(0x424545, {0x83, 0xc1, 0x52}, 0x4f)};
// The list of messages: what the mouse does below the frame; its second column and that one's heading away from a date
// whose year has five digits.
const Row kMessageListRows[] = {
    Byte(0x522554, {0x8d, 0x54, 0x08, 0x03}, 5),
    Dword(0x522507, {0x05, 0xaa, 0x00, 0x00, 0x00}, 0xcc),
    Jump(0x522893, {0xe8, 0xf8, 0x64, 0xfe, 0xff}, To(&text_order::Month)),
    Jump(0x5228b6, {0xe8, 0x95, 0x65, 0xfe, 0xff}, To(&text_order::Year)),
    Dword(0x522924, {0x81, 0xc1, 0xb4, 0x00, 0x00, 0x00}, 0xd6),
};
// Dates (games/zeus/text_order): the month and the year that is drawn after it.
const Row kShortMessageListRows[] = {
    Jump(0x463567, {0xe8, 0x24, 0x58, 0x0a, 0x00}, To(&text_order::Month)),
    Jump(0x463595, {0xe8, 0xb6, 0x58, 0x0a, 0x00}, To(&text_order::Year)),
    Jump(0x4635c5, {0xe8, 0x36, 0x52, 0x0a, 0x00}, To(&MessageSubject)),
};
const Row kMessageDateRows[] = {
    Jump(0x4f3831, {0xe8, 0x5a, 0x55, 0x01, 0x00}, To(&text_order::Month)),
    Jump(0x4f387b, {0xe8, 0xd0, 0x55, 0x01, 0x00}, To(&text_order::Year)),
};
const Row kPictureMessageDateRows[] = {
    Jump(0x4f45be, {0xe8, 0xcd, 0x47, 0x01, 0x00}, To(&text_order::Month)),
    Jump(0x4f460a, {0xe8, 0x41, 0x48, 0x01, 0x00}, To(&text_order::Year)),
};
const Row kTopBarDateRows[] = {
    Jump(0x58f090, {0xe8, 0x5b, 0x3b, 0xf8, 0xff}, To(&text_order::MonthPlaced)),
    Jump(0x58f0b2, {0xe8, 0x99, 0x9d, 0xf7, 0xff}, To(&text_order::YearInTopBar)),
};
const Row kPopulationDateRows[] = {
    Jump(0x593ba4, {0xe8, 0x47, 0xf0, 0xf7, 0xff}, To(&text_order::MonthPlaced)),
    Jump(0x593bcc, {0xe8, 0x7f, 0x52, 0xf7, 0xff}, To(&text_order::Year)),
    Jump(0x593c04, {0xe8, 0xe7, 0xef, 0xf7, 0xff}, To(&text_order::MonthPlaced)),
    Jump(0x593c2b, {0xe8, 0x20, 0x52, 0xf7, 0xff}, To(&text_order::YearAtGraphEnd)),
};
const Row kWindowDateRows[] = {
    Jump(0x58133a, {0xe8, 0xb1, 0x18, 0xf9, 0xff}, To(&text_order::MonthPlaced)),
    Jump(0x581375, {0xe8, 0xd6, 0x7a, 0xf8, 0xff}, To(&text_order::Year)),
};
const Row kReportDateRows[] = {
    Jump(0x5964e3, {0xe8, 0x08, 0xc7, 0xf7, 0xff}, To(&text_order::MonthPlaced)),
    Jump(0x59651d, {0xe8, 0x2e, 0x29, 0xf7, 0xff}, To(&text_order::Year)),
};
const Row kYearAloneRows[] = {
    Jump(0x42f54e, {0xe8, 0xfd, 0x98, 0x0d, 0x00}, To(&text_order::Year)),
};
const Row kYearInTextRows[] = {
    Jump(0x466500, {0xe9, 0x3b, 0x13, 0x0c, 0x00}, To(&text_order::YearInText)),
};
// Sums of money on the side panel.
const Row kTaxMoneyRows[] = {
    Jump(0x518605, {0xe8, 0x84, 0x30, 0x0b, 0x00}, To(&text_order::MoneyFirst)),
    Jump(0x51868d, {0xe8, 0xfc, 0x2f, 0x0b, 0x00}, To(&text_order::Money)),
    Jump(0x518705, {0xe8, 0x84, 0x2f, 0x0b, 0x00}, To(&text_order::Money)),
};
const Row kWageMoneyRows[] = {
    Jump(0x51883f, {0xe8, 0x4a, 0x2e, 0x0b, 0x00}, To(&text_order::MoneyBelow)),
};
const Row kAdventureNameRows[] = {
    Jump(0x424a16, {0xe8, 0x55, 0x3c, 0x0e, 0x00}, To(&AdventureName)),
};
const Row kColonyRows[] = {
    Jump(0x4220e2, {0xe8, 0x19, 0x67, 0x0e, 0x00}, To(&ColonyName)),
};
// A message with a large picture: its text as wide as the frame it is in.
const Row kPictureMessageRows[] = {Dword(0x4f4749, {0x68, 0xe0, 0x01, 0x00, 0x00}, 448)};
// A question's buttons share its width: wide enough for theirs also when the question is short.
const Row kQuestionRows[] = {Byte(0x5a0598, {0x8d, 0x58, 0x14}, 0x24)};

template <int N> constexpr Window Of(const char *name, const Row (&rows)[N])
{
    return Window{name, rows, N};
}
const Window kWindows[] = {
    Of("the side panel", kSidePanelRows),
    Of("the side panel's sentences", kSideTextRows),
    Of("the tutorials", kTutorialRows),
    Of("the buttons below the leaders", kLeaderButtonRows),
    Of("the buttons below the army", kArmyButtonRows),
    Of("texts beside buttons", kBesideButtonRows),
    Of("the mythology report", kMythologyRows),
    Of("the names of the culture report", kCultureNameRows),
    Of("the names of the science report", kScienceNameRows),
    Of("the lines on safety", kSafetyNameRows),
    Of("the goods", kGoodsRows),
    Of("what is sold", kSellingRows),
    Of("the gods", kGodsRows),
    Of("the monuments", kMonumentRows),
    Of("the pyramids", kPyramidRows),
    Of("the culture panel", kCultureRows),
    Of("the science panel", kScienceRows),
    Of("the name bar", kNameBarRows),
    Of("the overlay buttons", kOverlayRows),
    Of("the population panel", kPopulationRows),
    Of("the overview panel", kOverviewRows),
    Of("the ship panel", kShipRows),
    Of("the world map's panel", kWorldRows),
    Of("the house window", kHouseRows),
    Of("the watchtower window", kWatchtowerRows),
    Of("the tax office window", kTaxOfficeRows),
    Of("the mint window", kMintRows),
    Of("the hero hall window", kHeroHallRows),
    Of("the empty land window", kEmptyLandRows),
    Of("the storage windows", kStorageRows),
    Of("the agora window", kAgoraRows),
    Of("the windows of what makes something", kMakerRows),
    Of("the trading post window", kTradingPostRows),
    Of("the prices", kPriceRows),
    Of("the empty windows", kEmptyWindowRows),
    Of("companies and figures", kFigureRows),
    Of("the goals", kGoalRows),
    Of("the introduction", kIntroductionRows),
    Of("the race track window", kRaceRows),
    Of("the build menu", kBuildMenuRows),
    Of("the muster window", kMusterRows),
    Of("the military report", kMilitaryRows),
    Of("the industry report", kIndustryRows),
    Of("the beauty report", kBeautyRows),
    Of("the city report", kCityReportRows),
    Of("the list of adventures", kAdventureRows),
    Of("the list of messages", kMessageListRows),
    Of("messages with a large picture", kPictureMessageRows),
    Of("questions", kQuestionRows),
    Of("the short list of messages", kShortMessageListRows),
    Of("the date of a message", kMessageDateRows),
    Of("the date of a message with a large picture", kPictureMessageDateRows),
    Of("the date above the city", kTopBarDateRows),
    Of("the dates of the population report", kPopulationDateRows),
    Of("the date in a building's window", kWindowDateRows),
    Of("the date in a report", kReportDateRows),
    Of("a year alone", kYearAloneRows),
    Of("the year in a sentence", kYearInTextRows),
    Of("the money of the tax panel", kTaxMoneyRows),
    Of("the wages", kWageMoneyRows),
    Of("the name of an adventure", kAdventureNameRows),
    Of("the map of the colonies", kColonyRows),
};
constexpr int kWindowCount = static_cast<int>(sizeof(kWindows) / sizeof(kWindows[0]));
Table g_table(kWindows, kWindowCount);
const Window kWindowsOfAll[] = {
    Of("the workers of the storage windows", kStoreWorkerRows),
    Of("the titles of messages", kMessageTitleRows),
};
constexpr int kWindowOfAllCount = static_cast<int>(sizeof(kWindowsOfAll) / sizeof(kWindowsOfAll[0]));
Table g_tableOfAll(kWindowsOfAll, kWindowOfAllCount);

void Drop(core::layout::Table &table, const Window *windows, int count, const Row *rows)
{
    for (int w = 0; w < count; ++w) {
        if (windows[w].rows == rows) {
            table.Drop(w);
        }
    }
}

void Drop(Part part)
{
    switch (part) {
    case Part::Goods: Drop(g_table, kWindows, kWindowCount, kGoodsRows); break;
    case Part::Gods: Drop(g_table, kWindows, kWindowCount, kGodsRows); break;
    case Part::Sentences: Drop(g_table, kWindows, kWindowCount, kSideTextRows); break;
    case Part::Workers: Drop(g_tableOfAll, kWindowsOfAll, kWindowOfAllCount, kStoreWorkerRows); break;
    case Part::Titles: Drop(g_tableOfAll, kWindowsOfAll, kWindowOfAllCount, kMessageTitleRows); break;
    }
}

void PutAllBack()
{
    g_tableOfAll.Set({});
    if (g_on) {
        g_on = false;
        g_table.Set({});
    }
}

void Set(bool ownFonts)
{
    if (!core::diag::Enabled(g_feature)) {
        PutAllBack();
        return;
    }
    core::layout::Want want;
    want.values = true;
    g_tableOfAll.Set(want);
    if (!ownFonts) {
        if (g_on) {
            g_on = false;
            g_table.Set({});
        }
        return;
    }
    g_tall = Tall();
    if (!core::diag::Guarded(g_feature, &PlaceAll, nullptr)) {
        PutAllBack();
        return;
    }
    Safely(Part::Goods, &PlaceGoods, nullptr); // from the list as it is now; made anew each time it is drawn
    const bool first = !g_on;
    g_on = true;
    g_table.Set(want);
    if (first) {
        core_log("layout: %d places of the game's windows set for the language", g_table.RowsChanged());
    }
}

} // namespace

void Apply()
{
    Set(!core::lang::font_text::WhyNot() && core::lang::cjk::LanguageHasFonts());
}

void ApplyForTest(bool ownFonts)
{
    Set(ownFonts);
}

const Table &TheTable()
{
    return g_table;
}

const Window *Windows(int *count)
{
    *count = kWindowCount;
    return kWindows;
}

const Table &TableOfAll()
{
    return g_tableOfAll;
}

const Window *WindowsOfAll(int *count)
{
    *count = kWindowOfAllCount;
    return kWindowsOfAll;
}

} // namespace zeus::text_layout
