// The texts the game puts together itself in the order of English, for a language with fonts of its own: dates ("Nov 524
// BC", a month and a year drawn one after the other) and sums of money ("Expenses 120 dr"). The order of a date is the
// language's, as in our own windows (save.date_before and save.date_after in its strings).
//
// The functions here take the place of the ones the game calls; games/zeus/text_layout leads its calls to them while such
// a language is in use. In English, and in every language the game's fonts can show, none of them is called.
//
// Failure: an error in putting a date together leaves the dates in the game's order for the rest of the run.
//
// Threads: the game thread.
#pragma once

#include <string>

namespace zeus::text_order {

// The month of a date: kept until its year is drawn, which draws both where the month was to be. MonthPlaced: the function
// that looks the place up in the game's list of moved texts first; that list is a tool of its makers, and not used here.
int __cdecl Month(int group, int text, int x, int y, int font, int color);
int __cdecl MonthPlaced(int group, int text, int x, int y, int font, int color, int fromX, int fromY);
// The year after it, or a year alone.
int __cdecl Year(int style, int year, int x, int y, int font, int color);
// The year in the top bar: a date that would reach the side panel starts further left.
int __cdecl YearInTopBar(int style, int year, int x, int y, int font, int color);
// The year at the right end of the population's history: the date ends where the graph does, however long it is.
int __cdecl YearAtGraphEnd(int style, int year, int x, int y, int font, int color);
// The year a sentence names (the word finish_date in the game's texts).
const char *__cdecl YearInText();

// A name and an amount, an amount and what it is: the game's sprintf with "dr" in its format. The coins have the name
// here that the language's texts have for them. MoneyBelow: the amount on a line of its own.
int __cdecl Money(char *to, const char *format, const char *name, int amount);
int __cdecl MoneyBelow(char *to, const char *format, const char *name, int amount);
int __cdecl MoneyFirst(char *to, const char *format, int amount, const char *name);

// A date in the language's order; no month: the year alone. A year before 0 is before the era.
std::string Date(const std::string &month, int year, const std::string &before, const std::string &after);

} // namespace zeus::text_order
