// Which mission a saved city belongs to, and the save of that mission's start. The game keeps one such save for the
// replay, autosave_replay, of the mission begun last; a player who loads another game needs another one. Here: the
// mission read from a save (or from memory), a copy of the start of every mission that goes on from an earlier city,
// kept beside the saves, and the start of a given mission looked for in all of them. No game address; the paths are the
// game's (ANSI). Zeus.exe 2.1.4.0 (SHA256 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57).
#pragma once

#include <cstddef>
#include <string>
#include <vector>

namespace zeus::mission_start {

// The scenario, block 9 of a save and 0x902928 in memory.
constexpr std::size_t kScenarioSize = 2032;

// Where a mission's city comes from (its record's +0x58).
constexpr int kOwnMap = 0, kColony = 1, kHomeCity = 2;

struct Mission {
    std::string adventure; // the adventure's file without ".pak"
    int number = 0;        // from 1; the colonies from 11
    int record = 0;        // the first number of its record
    int opening = 0;       // kOwnMap, kColony, kHomeCity
    int year = 0;          // the year it began in, negative before the common era
    int funds = 0;         // the money it began with
};

// From the scenario's bytes (kScenarioSize of them).
Mission Read(const unsigned char *scenario);

// Whether other is a start of the mission being played. A mission on its own map always begins the same; one that goes
// on from an earlier city begins with that city's year and money, so another run of the same mission is told apart.
bool Same(const Mission &playing, const Mission &other);

// A save as the reader of saves (games/zeus/save_svx) sees it, checked to its end.
struct File {
    std::vector<unsigned char> bytes;
    std::vector<unsigned char> scenario; // empty: it could not be read that far
    bool ours = false;                   // our format, not the game's own
    const char *refusal = nullptr;       // why it cannot be read now, a sentence for the player; nullptr: it can
};
// False: no such file.
using Read_fn = bool (*)(const std::string &path, File *out);

struct Found {
    bool found = false;
    std::string path;
    File file;
    bool current = false;          // the very file the game's own replay reads
    bool kept = false;             // the copy we keep of this mission's start
    const char *refusal = nullptr; // not found, but there is a file of it that cannot be read: why
};

// folder: the player's saves, with the '\' at the end; replay: the game's own name of the start's save
// ("autosave_replay.sav"). In this order: that file, our copy, the older ones ("autosave_replay-old1" and so on).
Found Find(const std::string &folder, const std::string &replay, const Mission &playing, Read_fn read);

// The name of our copy: it says the mission, and what is in the file decides.
std::string KeptName(const Mission &m);

// Keeps file as the start of m (a newer one of the same name replaces it). False: why.
bool Keep(const std::string &folder, const Mission &m, const File &file, std::string *why);

// Puts file in place as the start the game's replay reads: the one there moves on to "-old1", as when a mission
// begins (keep: how many older ones stay). path: what was written. False with why: the one there is as it was.
bool PutInPlace(const std::string &folder, const std::string &replay, const File &file, int keep, std::string *path,
                std::string *why);

} // namespace zeus::mission_start
