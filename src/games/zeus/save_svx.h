// A city larger than the game's save file holds is saved as ".svx" (core/save/svx) and read back from it; with the
// larger tables only. Zeus.exe 2.1.4.0 (SHA256 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57).
//
// Writing (from games/zeus/larger_tables's hook of save_game_write 0x50e2c0, once it decided the city needs it):
// - The game's own save_game_write writes its 139 blocks into "<file>.svx.part", with no parent city: everything it
//   changes in the city while saving (it frees and rebuilds some route data around the write) is what it changes for
//   any save. Its "Game saved" (city_warning_show 7, which it shows before we know whether our file is written) is
//   held back while it writes and shown by us once the file is in place. The game does not check what it wrote, so the
//   part is walked block by block and must end exactly where its last block does.
// - The records past the game's counts, up to the highest one that is not all zeros, are copied into sections of at
//   most 4000 records each (packed when that is smaller), with the parent city's whole file in a colony.
// - The file goes through core/save/replace (temporary file, read back, one-step replace). Then the save of the other
//   format under the same name goes: a name the game writes by itself (autosaves) is deleted, a name the player gave is
//   moved into the Recycle Bin (kept on a drive without one). parent.dat keeps its name; the one it replaces is kept as
//   parent.dat.bak when it was in this format.
// - Any failure: the file that was there stays, the player is told, the function returns what the game returns when it
//   cannot open the file. A failure is never followed by the game's own (truncating) save.
//
// Reading (a hook of save_game_load 0x50e610, installed also without the larger tables, so that such a file never
// reaches the game, which would take its first DWORD 0 for a very old version):
// - A path ending in ".sav" whose file is not there, or is older than the ".svx" of the same name, reads the ".svx"
//   (the game reads its autosaves and the last saved game by fixed names). The save window's choice of one of the two
//   goes first.
// - The file's start, not its name, says whether it is ours. Ours: without the larger tables, or when it does not
//   check out (any length or CRC32, a newer format, more records than the tables have), nothing is read and the city is
//   as it was; the player is told. Else the 139 blocks are written to "<file>.part", the game's own save_game_load
//   reads them (its second argument 0: the parent city is ours to write), and right after its blocks (0x50e66f, before
//   city_loaded_setup rebuilds what depends on them) the extra records are put into the tables and the city is marked
//   as larger (games/zeus/larger_tables). A colony's parent city is then written as parent.dat. The highest figure
//   number (0xdbb83c) is not in the save and is left as the game leaves it after its own load.
//
// file_dialog_confirm (0x401860) checks that "<name>.sav" is there before it loads, and opens it to ask before saving
// over it: those two calls (0x40196e, 0x401a18) also find the ".svx".
//
// Game thread.
#pragma once

#include "games/zeus/site.h"

#include "core/options/save_files.h"

#include <string>

namespace zeus::save_svx {

using SaveWrite_fn = int(__cdecl *)(const char *, int);

// The places hooked or patched here have their known bytes (before anything moves).
bool SitesMatch();
// With the larger tables: false when a hook could not be installed (games/zeus/larger_tables then never saves).
bool Attach();
// Without them: only the hook that keeps such a file from the game.
void AttachGuard();

// Whether the parent city's file (parent.dat) is in this format: a colony's save must then be one too.
bool ParentIsOurs();
// Whether a save with these arguments takes the parent city along (a colony, parent set).
bool TakesParent(int parent);

// The city needs this format: writes it (see above); returns what save_game_write returns. game: the game's own
// save_game_write; caller: the return address in the game.
int Write(const char *path, int parent, DWORD caller, SaveWrite_fn game);
// Before and after the game's own save with these arguments (it returned written).
void BeforeGameSave(const char *path);
void AfterGameSave(const char *path, DWORD caller, int written);

// The save window's choice: the next load of this name reads this file (with its extension) and not the newer of the
// two. Used once.
void ChooseFile(const std::string &path);

// The save window's line for a .svx file (path: the folder and the file) and whether it can be read: from its header
// and size only (the whole file is checked when it is read).
void Classify(const std::string &path, core::options::save_files::Entry *e);

// For the offline tests.
const Detour *Detours(int *count);
void SetAfterBlocksForTest(void *next);
void SetLargerForTest(bool larger); // as Attach (true) or AttachGuard (false) would

} // namespace zeus::save_svx
