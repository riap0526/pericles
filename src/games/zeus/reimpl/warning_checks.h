// Five checks of Zeus.exe 2.1.4.0 that post a city warning (the line of text above the city) when their condition
// holds, our own implementation (core/reimpl). Each one is registered once-only: posting a warning cannot be run a
// second time, so the game never compares these call by call; the function that posts (0x5231e0) stays the
// original's and each call to it is recorded. Without the environment variables core/reimpl reads, none of this runs.
#pragma once

#include "core/hook/site.h"
#include "core/reimpl/reimpl.h"

namespace zeus::reimpl {

// The names food, unrest, hygiene and popularity are taken from the texts of the warnings the functions post (group
// 0x13 of the game's text file: 0x91 "The city doesn't have enough food", ...); what the numbers they read mean is
// presumed from the same texts.
//
// The game's addresses these functions read and write (the image is at 0x400000, no relocations).
constexpr DWORD kEditorMode = 0x665e2c;       // dword: 1 in the editor
constexpr DWORD kCityPopulation = 0xfe6a7c;   // dword
constexpr DWORD kFoodNeeded = 0xfeaffc;       // dword: the food check compares the stock with half of it
constexpr DWORD kFoodStock = 0xfe93c4;        // dword
constexpr DWORD kUnrestLevel = 0xfeb544;      // dword: 0x8a .. 0x8f
constexpr DWORD kHygiene = 0xfe6a70;          // dword
constexpr DWORD kPopularityBefore = 0xfeaf88; // dword
constexpr DWORD kPopularity = 0xfe6a68;       // dword
constexpr DWORD kPopularityReason = 0xfeaf90; // dword: 1 .. 6
constexpr DWORD kScreenRedraw = 0xf2a6ce;     // byte, not in the saved game: the background is drawn again
constexpr DWORD kEncounterType = 0xdbd792;       // byte of figure 0; a record is 0x184 bytes
constexpr DWORD kEncounterSubtype = 0xdbd793;    // the byte after it
constexpr DWORD kEncounterRecord = 0x184;

// 0x523710 (n): nothing in the editor, with fewer than 300 people, or when the stock is above half of the need;
// else n = 0 posts warning 0x91, n = 2 posts 0x90, any other n nothing.
int __cdecl CityWarningCheckFood(int n);
// 0x5247a0 (before): the unrest level 0x8a .. 0x8d posts 0xa9 .. 0xac; 0x8e posts 0xad and 0x8f posts 0xae unless
// `before` is that same level; any other level nothing.
int __cdecl CityWarningCheckUnrest(int before);
// 0x5246b0 (before, improving): hygiene crossing a multiple of ten with more than 300 people posts a warning (improving:
// (now - 1) / 10 + 0x9d, none below 10; worsening: (now - 1) / 10 + 0x93, and below 20 always); the redraw byte is set
// whenever the posting part is reached. Only the low byte of `improving` is read.
int __cdecl CityWarningCheckHygiene(int before, int improving);
// 0x524580 (): popularity crossing a multiple of ten posts one warning (rising: now / 10 + 0x63; falling with more than
// 350 people: now / 10 + 0x59 from 50 up, else one chosen by the reason), then sets the redraw byte.
int __cdecl CityWarningCheckPopularity();
// 0x4e3310 (a, b): two figures of types 0x43 / 0x43, 0x43 / 0x45 or 0x44 / 0x45 post warning 0x3e9 with a text number
// made of the byte after each type.
int __cdecl FigureWarningEncounter(int a, int b);

// 0x5231e0 (id, value, 0), still the original's: puts the warning's text into a free slot above the city.
extern const core::site::Site kCityWarningShow;
// Still the original's, no arguments: whether a reason for falling popularity still holds (al).
extern const core::site::Site kPopularityReasonCheck1; // 0x518a50
extern const core::site::Site kPopularityReasonCheck2; // 0x518a70
extern const core::site::Site kPopularityReasonCheck3; // 0x518a10
extern const core::site::Site kPopularityReasonCheck4; // 0x518a20
extern const core::site::Site kPopularityReasonCheck5; // 0x518a40
extern const core::site::Site kPopularityReasonCheck6; // 0x518a30

extern const core::reimpl::Replaced kCityWarningCheckFood;
extern const core::reimpl::Replaced kCityWarningCheckUnrest;
extern const core::reimpl::Replaced kCityWarningCheckHygiene;
extern const core::reimpl::Replaced kCityWarningCheckPopularity;
extern const core::reimpl::Replaced kFigureWarningEncounter;

} // namespace zeus::reimpl
