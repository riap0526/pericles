// Our save window in Pericles (core/options/save_host): the File menu's Load / Save / Delete (also from our pause
// menu and the adventure menu's Load button) open it in place of the game's file dialog; the chosen name goes to the
// game's own dialog code. As Yongle's games/emperor/save_window.
#pragma once

#include "core/options/save_window.h"

namespace zeus::save_window {

// After the game menu (its pause menu's painter and the options window's input). false: the game's own dialog stays.
bool Attach();

// The game's File menu functions are the ones this exe has (their first bytes; the pause menu calls them only then).
bool FileMenuMatches();

// The game's File menu functions, as the menus call them (through our hook when attached).
void MenuLoad();
void MenuSave();
void MenuDelete();

// For the offline test (src/games/zeus/test_restore.cpp): the city's name for a save, and the hand-over to the game's
// dialog code.
std::string CityNameForTest();
bool ConfirmForTest(core::options::SaveMode mode, const char *name);
bool RefusedForTest(std::string *why); // what the save window asks after it
void ResumeForTest();                  // the hook of the adventure screen's "Resume Adventure" button

// The start of each game loop pass: a chosen name handed to the game.
void OnLoop();

} // namespace zeus::save_window
