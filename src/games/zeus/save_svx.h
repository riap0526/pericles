// Every save is written as ".svx" (core/save/svx) and read back from it, with or without the larger tables; a file
// the game wrote (".sav") is read as before. The header marks a city that ever had more records than the game's own
// counts (games/zeus/larger_tables): such a file is never read with the game's own counts. Zeus.exe 2.1.4.0 (SHA256
// 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57).
//
// When our writer is off after a fault, a city that always fitted the game's counts is saved by the game as ".sav" (a
// ".svx" of the same name stays and is read only while it is the newer); any other save is not written, the player is
// told: the game's own save would cut such a city short.
//
// Writing (a hook of save_game_write 0x50e2c0, the game's only writer of saves):
// - The game's own save_game_write writes its 139 blocks into "<file>.svx.part", with no parent city: everything it
//   changes in the city while saving (it frees and rebuilds some route data around the write) is what it changes for
//   any save. Its "Game saved" (city_warning_show 7, which it shows before we know whether our file is written) is
//   held back while it writes and shown by us once the file is in place. The game does not check what it wrote, so the
//   part is walked block by block and must end exactly where its last block does.
// - The records past the game's counts, up to the highest one that is not all zeros, are copied into sections of at
//   most 4000 records each (packed when that is smaller), with the parent city's whole file in a colony.
// - The file goes through core/save/replace (temporary file, read back, one-step replace). Then the save of the other
//   format under the same name goes: a name the game writes by itself (autosaves) is deleted, or stays while there is no
//   copy of it (core/save/autosave); a name the player gave is moved into the Recycle Bin (kept on a drive without one).
// - The parent city of an adventure (the game's parent.dat, in the game's folder) is written as parent.svc, a name the
//   original game never looks for; the one it replaces is kept as parent.svc.bak (as parent.svc.bad when
//   another program has the .bak, and a damaged one when the .bak there is good, which stays).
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
//   as larger (games/zeus/larger_tables). A colony's parent city is written as parent.svc before all that; when it
//   cannot be, nothing is read. The highest figure number (0xdbb83c) is not in the save and is left as the game leaves
//   it after its own load.
//
// The parent city's file: parent.svc or parent.dat, whichever was written last (the game writes parent.dat itself when
// it reads a colony's ".sav", 0x50e698, and when our writer is off after a fault). Whoever writes one, the other is
// renamed to "<file>.bak" (or .bad, as above), so that a parent city of an earlier mission or another adventure is not
// read. When the
// parent city could not be written, or a colony's save has none, the file there is not this adventure's: it is not read
// until a save is read or the parent city is written. When the parent city is not read, the game goes on with the city
// in memory; when that is the colony, it is not written as the parent city, and the file stays.
//
// file_dialog_confirm (0x401860) checks that "<name>.sav" is there before it loads, and opens it to ask before saving
// over it: those two calls (0x40196e, 0x401a18) also find the ".svx". So do the other places the game opens a save of a
// fixed name only to see whether it is there: the replay of a lost mission (0x421693, 0x421834) and the last saved game
// at the adventure's screen (0x4fdf34). There, adventure_final (0x4fdef0) also counts a player's ".svx" files as saves.
// Deleting a player deletes our files in the player's folder too, as the game deletes its "*.sav" there (0x5869df).
//
// A file whose own name the game cannot have (core/save/file_names, StandIn) is ours to read and write: the game gets
//   its ".sav" as a copy, "<name>.sav.part", as it gets the game's save in a ".svx". Without our reader or writer such
//   a file is not read, and nothing is saved under such a name.
//
// "/sg=<file>" on the command line: cmdline_parse (0x5c32e0) leaves a file out that is not there or is no ".sav". It
// takes a ".svx" too, and a ".sav" of which only the ".svx" is there (0x5c338b, 0x5c33a8), while our reader is on.
//
// Game thread.
#pragma once

#include "games/zeus/site.h"

#include "core/options/save_files.h"
#include "core/options/save_host.h"

#include <string>
#include <vector>

namespace zeus::save_svx {

using SaveWrite_fn = int(__cdecl *)(const char *, int);

// As things are now, files known to the game by a name that stands for them are read and written.
bool StandIns();

// The places hooked or patched here have their known bytes (before anything moves).
bool SitesMatch();
// Every save is written in this format from then on, and every place the game looks for a save of a fixed name or for
// any save of the player also finds ours. larger: the larger tables are in (else the game's own counts: a file of a
// city that ever had more is not read). writable false: a hook the larger tables need is missing, so no game is saved.
// When a place does not match, only the hook that keeps a file of ours from the game is installed (the game then saves
// its own way: the city cannot be larger). False: something could not be installed.
bool Attach(bool larger, bool writable);

// Whether the parent city's file is ours (parent.svc, or in this format): the game's own save of a colony, which
// appends parent.dat, would lack it.
bool ParentIsOurs();
// Whether a save with these arguments takes the parent city along (a colony, parent set).
bool TakesParent(int parent);

// Writes the save in this format (see above); returns what save_game_write returns. game: the game's own
// save_game_write; caller: the return address in the game; stays: the city has or had more than the game's counts
// (marked in the file: it is never exported, and the game's own counts do not read it).
int Write(const char *path, int parent, DWORD caller, SaveWrite_fn game, bool stays);

// A mission was won and its city could not be written as the parent city (no notice of ours then: the screens after it show
// none). SaveHomeAgain, before the next mission begins, writes it once more when it is still the city in memory.
// Safe: written now, or there was nothing to write; NeedsRestart: this city cannot be saved before the game is started again.
enum class HomeCity { Safe, NotSaved, NeedsRestart };
HomeCity SaveHomeAgain();
// The next mission has begun: the city in memory may be another one.
void ForgetHome();
// On a mission's briefing, and until the mission has begun: whether it is a colony.
bool ColonyIsNext();

// The save window's choice: the next load of this name reads this file (with its extension) and not the newer of the
// two. Used once.
void ChooseFile(const std::string &path);

// A save refused at a menu: the game looks at no result of save_game_load and goes to the city, and our notices show
// only there. Whoever starts such a read calls HoldRefusal just before it and TakeRefusal after: true when the read was
// refused, with the file and the reason for the player, which was then not posted as a notice. It holds for the next
// read only (a read that never came leaves nothing behind once TakeRefusal is called).
struct RefusedSave {
    std::string path; // the folder and the file that was to be read (its own extension)
    const core::lang::Str *why = nullptr; // core/ui/notice_text
};
void HoldRefusal();
bool TakeRefusal(RefusedSave *out);
// The same for the save the game was started with (/sg= on its command line), which game_frame reads itself: held
// without being asked for. True once.
bool TakeStartRefusal(RefusedSave *out);

// The save window's line for a .svx file (path: the folder and the file) and whether it can be read: from its header
// and size only (the whole file is checked when it is read).
void Classify(const std::string &path, core::options::save_files::Entry *e);

// The save window's export (core/options/save_host ExportGame), path: the folder and the file. A file can be exported
// when it is not marked as past the game's counts, has no records past them and its highest numbers are within them;
// a colony's also when its parent city's file (our format or the game's own) is such a city and the game's blocks of
// it are at most 500,000 bytes (the game's own save of a colony carries only that much of parent.dat, 0x50e43d); a
// colony saved without its parent city cannot (the original game would have no city to go back to). The
// bytes are the file's game blocks as they are (the game's own save_game_write wrote them), with a colony's parent
// city's game blocks after them, as the game's own save of that city is.
core::options::save_host::Exportable ExportCheck(const std::string &path);
bool ExportBytes(const std::string &path, std::vector<unsigned char> *out, std::string *why);

// An automatic run's check of the export (autorun action): the city saved now as the File menu's Save does (a .svx),
// exported, and written by the game's own writer as our fallback calls it; the two .sav compared byte by byte and the
// export's time with the .svx's, in the log ("save export check: ..."). The files are removed after it (kept under
// other names when they differ). exportFile: core/options/save_host ExportFile (the window's own export). False with
// why: it could not be run.
using ExportFile_fn = bool (*)(const std::string &path, const std::string &target, std::string *why);
bool ExportCheckRun(ExportFile_fn exportFile, char *why, int size);

// A save read from the file alone, checked to its end as a load would check it (nothing of the game's is touched).
struct Blocks {
    std::vector<unsigned char> bytes;    // the whole file
    std::vector<unsigned char> scenario; // 0x902928, 2032 bytes; empty when it cannot be read that far
    int year = 0, money = 0;             // of the city in it (0x91ec04, 0xfe6a64)
    bool ours = false;                   // our format
    const core::lang::Str *refusal = nullptr; // why a load would not take it (core/ui/notice_text); nullptr: it would
};
// False: there is no such file.
bool ReadSave(const std::string &path, Blocks *out);
// The parent city's file, whichever of the two counts. False: there is none, or it is known not to be of the
// adventure in memory.
bool ReadParent(Blocks *out);

// For the offline tests.
const Detour *Detours(int *count);
void SetAfterBlocksForTest(void *next);
void SetLargerForTest(bool larger); // as Attach with the larger tables (true) or without (false) would
void SetOnForTest();                // the writer and reader on again after a test's fault
void ReadingOffForTest();           // off, as after a fault
void SetCheckFaultForTest(bool fault); // true: the look at the game's own save before the game reads it faults
bool GameSaveUnpacks(const std::vector<unsigned char> &file, std::string *why); // what that look asks
void SetPrepareFaultForTest(bool fault); // true: a load faults while it is decided what to read
void SetReadsForTest(bool reads);   // false: as when a hook that reading ours needs is missing
void SetWritableForTest(bool writable); // as Attach's writable: false when a hook the larger tables need is missing
int SaveForTest(const char *path, int parent, DWORD caller); // the hook of save_game_write, called from there
// Whether cmdline_parse takes "/sg=<path>", with its two calls ours: the file is there, then its extension.
bool StartTakesForTest(const char *path);
// What the patched call in deleting a player (0x5869df) runs: our files in the folder go, then RemoveDirectoryA.
BOOL __stdcall RemoveFolderForTest(const char *folder);
core::options::save_host::Exportable ExportFromForTest(const std::vector<unsigned char> &file,
                                                       std::vector<unsigned char> *out, std::string *why);

} // namespace zeus::save_svx
