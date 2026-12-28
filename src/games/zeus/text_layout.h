// Where the game's own windows put their texts, for a language with fonts of its own (Chinese: letters as wide as they are
// high). The game's rows and frames are made for Latin capitals; most of them have room for such letters, and the ones
// that do not are here: numbers of the game's code (core/hook/layout_table), and two lists of the side panel laid out by
// us, the goods (rows 14, 13 or 12 apart, by how many there are) and the gods (a god's name and its state in one row).
// A row that moves is clicked where it is drawn.
//
// In English, and in every language the game's fonts can show, all of it is the game's own, byte for byte, but for two
// things: how many work in a granary, a storehouse or a trading post, which the game puts on its frame's edge, and what is
// below; and the titles of the help pages and of the messages without a picture, which it puts right of the middle.
// Nothing is made smaller or cut: a text that is still too wide is one for the translation to shorten.
//
// Failure: a window whose code is not the known one stays as the game has it; an error in one of the parts that read the
// game's memory (the goods, the gods, the sentences of the side panel, the workers of a store, the titles) puts that part
// back for the rest of the run, the others stay.
//
// Threads: the game thread.
#pragma once

#include "core/hook/layout_table.h"

namespace zeus::text_layout {

// Makes the game's code what the language in use needs. At start-up once the fonts can be used, and after every change of
// language.
void Apply();

// The offline tests: as Apply for a language with fonts of its own (or for one without). The tables: what such a language
// gets, and what every language gets.
void ApplyForTest(bool ownFonts);
const core::layout::Table &TheTable();
const core::layout::Window *Windows(int *count);
const core::layout::Table &TableOfAll();
const core::layout::Window *WindowsOfAll(int *count);

} // namespace zeus::text_layout
