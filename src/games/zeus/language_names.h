// The names an adventure's author gave (cities, leaders, the adventure's own) and the texts of a custom adventure, shown in
// the language in use (core/lang/names.h). Only what is drawn changes: the city table, the maps, the saves and the names of
// files keep the English, and in the editors everything is as it is stored.
//
// Also the "Yes" and "No" below "Exhibits" (sciences) and "Competitions" (culture) in the side panel: the game takes the
// words its editors answer their questions with, but here they say whether there are any, for which a language may have
// other words.
#pragma once

#include "core/lang/names.h"
#include "games/zeus/site.h"

#include <string>

namespace zeus::language_names {

// After language::Attach. Nothing without a language to choose.
void Attach();

// The name a city has of its own, to show (core/lang/text_cut.h Game::shown), or nullptr.
const char *City(const char *name);

// An adventure's name as the game's file has it (with the mark of its difficulty, or without), to show: UTF-8.
std::string AdventureForUs(const std::string &stored);
std::string CityForUs(const std::string &stored);

// The offline tests: the detours, and what the list's call was made to call.
const Detour *Detours(int *count);
using DrawRow_fn = void(__cdecl *)(const char *text, const void *at, int font, int color, int dx, int dy, int flag);
DrawRow_fn RowForTest(DrawRow_fn original);
// The call at `at` (5 bytes, to the function that draws the list's rows) made one of ours, which calls that function.
bool TakeRowCall(BYTE *at);
// The same for one of the calls that draw "Yes" or "No" in the side panel.
bool TakeAnswerCall(BYTE *at);

} // namespace zeus::language_names
