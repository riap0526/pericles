// See text_order.h.
#include "games/zeus/text_order.h"

#include "core/diag/guard.h"
#include "core/lang/convert.h"
#include "core/lang/font_text.h"
#include "core/options/save_host.h"
#include "games/zeus/site.h"

#include <algorithm>
#include <cstdio>
#include <limits>
#include <utility>

// Evidence (Zeus.exe 2.1.4.0, SHA256 382bcd28...0a57), all by disassembly; all __cdecl, the callers pop.
//
// lang_text_draw 0x508d90 (group, text, x, y, font, color): text_draw 0x508800 (text, x, y, font, color, 0) with the text of
// the group. 0x512bf0 (the same six, then two numbers it takes off x and y to look the place up and adds again). The year,
// 0x508e50 (style, year, x, y, font, color): the pen 0xf13a70 to 0, then the number and text 0 of group 20 ("BC") when the
// year is below 0, else text 1 ("AD") and the number; style 1 and 2 move the second one left. Nothing uses what they return.
// The year as a text, 0x527840 (no arguments; the year at 0xfe42b8): "%d %s" with the same two words, into 0xfe2668.
// lang_get_string 0x507bf0 (group, text). The sums: sprintf 0x5cb68e with "%s %d dr" 0x63f1fc and "%d dr %s" 0x63f208, into
// 1000 bytes of the stack (sub esp, 0x3e8 in 0x518420 and 0x518750). The width of a text 0x507da0 (text, font).
// The city a message is for is put right of its date by the pen (0x4f397f, 0x4f4673): the year's width alone by then.
// The date in the top bar (0x58f090, 0x58f0b2) starts 0x6e left of the side panel (0x10dff34).
// The population's history: its frame goes from 0x2f to 0x1dd of its window (seen in the game); the first date starts at
// 0x28 (0x593b9c), the last one at 0x1b8 (0x593bf9): to end as far beyond the frame as the first one starts, 0x1e4.
namespace zeus::text_order {
namespace {

using DrawLang_fn = int(__cdecl *)(int group, int text, int x, int y, int font, int color);
using DrawPlaced_fn = int(__cdecl *)(int group, int text, int x, int y, int font, int color, int fromX, int fromY);
using Draw_fn = int(__cdecl *)(const char *text, int x, int y, int font, int color, int flag);
using Year_fn = int(__cdecl *)(int style, int year, int x, int y, int font, int color);
using YearText_fn = const char *(__cdecl *)();
using Lang_fn = const char *(__cdecl *)(int group, int text);
using Width_fn = int(__cdecl *)(const char *text, int font);

constexpr DWORD kDrawLang = 0x508d90, kDrawPlaced = 0x512bf0, kDraw = 0x508800, kDrawYear = 0x508e50, kYearText = 0x527840,
                kLang = 0x507bf0, kWidth = 0x507da0;
constexpr int kEra = 20, kBefore = 0, kAfter = 1; // the texts "BC" and "AD"
constexpr int kCoins = 6;                         // text 0: the coins' name
constexpr int kMostMoney = 900;                   // bytes
const Var<int> kPen{0xf13a70};
const Var<int> kFinishYear{0xfe42b8};
const Var<int> kSidebarX{0x10dff34};
constexpr int kBeforeSidebar = 4; // from the end of the top bar's date to the side panel
constexpr int kGraphEnd = 44;     // from the place of the last date of the population's history to where it ends

core::diag::Feature g_feature{"dates in the language's order (games/zeus/text_order)"};

template <typename F> F Game(DWORD address)
{
    return reinterpret_cast<F>(address + g_imageShift);
}

const char *Lang(int group, int text)
{
    const char *t = Game<Lang_fn>(kLang)(group, text);
    return t ? t : "";
}

// The dates are ours to draw: without the language's font the words of a sentence would not be found in English again.
bool On()
{
    return core::diag::Enabled(g_feature) && core::lang::font_text::Works();
}

struct Kept {
    bool there;
    int group, text, x, y, font, color;
} g_month{};

struct Job {
    bool month;
    int group, text, year;
    char out[160];
};

void PutTogether(void *p)
{
    Job &job = *static_cast<Job *>(p);
    const auto words = [](int group, int text) { return core::lang::FromGameFile(Lang(group, text)); };
    const std::string date =
        Date(job.month ? words(job.group, job.text) : std::string(), job.year, words(kEra, kBefore), words(kEra, kAfter));
    std::snprintf(job.out, sizeof(job.out), "%s", date.c_str());
}

int Sum(char *to, const char *between, const char *name, int amount)
{
    return std::snprintf(to, kMostMoney, "%s%s%d %s", name ? name : "", between, amount, Lang(kCoins, 0));
}

} // namespace

std::string Date(const std::string &month, int year, const std::string &before, const std::string &after)
{
    const std::string all = core::options::save_host::DateText(month, year, before, after);
    std::string out; // without the blanks a missing month leaves
    for (const char c : all) {
        if (c != ' ' || (!out.empty() && out.back() != ' ')) {
            out += c;
        }
    }
    if (!out.empty() && out.back() == ' ') {
        out.pop_back();
    }
    return out;
}

int __cdecl Month(int group, int text, int x, int y, int font, int color)
{
    if (!On()) {
        g_month.there = false;
        return Game<DrawLang_fn>(kDrawLang)(group, text, x, y, font, color);
    }
    g_month = Kept{true, group, text, x, y, font, color};
    return 0;
}

int __cdecl MonthPlaced(int group, int text, int x, int y, int font, int color, int fromX, int fromY)
{
    if (!On()) {
        g_month.there = false;
        return Game<DrawPlaced_fn>(kDrawPlaced)(group, text, x, y, font, color, fromX, fromY);
    }
    return Month(group, text, x, y, font, color);
}

// end: a date that would go on further starts so much earlier.
int YearUpTo(int end, int style, int year, int x, int y, int font, int color)
{
    const Kept month = std::exchange(g_month, Kept{});
    Job job{month.there, month.group, month.text, year, {}};
    if (!On() || !core::diag::Guarded(g_feature, &PutTogether, &job)) {
        if (month.there) { // the month that was kept, and the year right of it
            *kPen = 0;
            Game<DrawLang_fn>(kDrawLang)(month.group, month.text, month.x, month.y, month.font, month.color);
            x = month.x + *kPen;
        }
        return Game<Year_fn>(kDrawYear)(style, year, x, y, font, color);
    }
    *kPen = 0;
    if (month.there) {
        x = std::min(month.x, end - Game<Width_fn>(kWidth)(job.out, month.font));
        const int r = Game<Draw_fn>(kDraw)(job.out, x, month.y, month.font, month.color, 0);
        // What follows a date is put as far from the month's place as the year alone was wide.
        *kPen -= Game<Width_fn>(kWidth)(Lang(month.group, month.text), month.font);
        return r;
    }
    return Game<Draw_fn>(kDraw)(job.out, x, y, font, color, 0);
}

int __cdecl Year(int style, int year, int x, int y, int font, int color)
{
    return YearUpTo(std::numeric_limits<int>::max(), style, year, x, y, font, color);
}

int __cdecl YearInTopBar(int style, int year, int x, int y, int font, int color)
{
    return YearUpTo(*kSidebarX - kBeforeSidebar, style, year, x, y, font, color);
}

int __cdecl YearAtGraphEnd(int style, int year, int x, int y, int font, int color)
{
    return YearUpTo((g_month.there ? g_month.x : x) + kGraphEnd, style, year, x, y, font, color);
}

const char *__cdecl YearInText()
{
    static Job job;
    job = Job{false, 0, 0, *kFinishYear, {}};
    if (!On() || !core::diag::Guarded(g_feature, &PutTogether, &job)) {
        return Game<YearText_fn>(kYearText)();
    }
    return job.out;
}

int __cdecl Money(char *to, const char *format, const char *name, int amount)
{
    if (!On()) {
        return std::snprintf(to, kMostMoney, format, name, amount);
    }
    return Sum(to, " ", name, amount);
}

int __cdecl MoneyBelow(char *to, const char *format, const char *name, int amount)
{
    if (!On()) {
        return std::snprintf(to, kMostMoney, format, name, amount);
    }
    return Sum(to, "\n", name, amount);
}

int __cdecl MoneyFirst(char *to, const char *format, int amount, const char *name)
{
    if (!On()) {
        return std::snprintf(to, kMostMoney, format, amount, name);
    }
    return std::snprintf(to, kMostMoney, "%d %s %s", amount, Lang(kCoins, 0), name ? name : "");
}

} // namespace zeus::text_order
