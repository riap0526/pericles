// Custom adventures' files, found by the adventure's name alone (a saved game keeps only the name). The game expects
// Adventures\<name>\<name>.pak; adventures from other players often come in a folder with another name, and the
// original then finds nothing. Here: the game's own two places first, then every folder of Adventures. No game address;
// the names and paths are the game's (the system's ANSI code page), relative to the current folder as the game's.
#pragma once

#include <string>
#include <vector>

namespace zeus::adventure_files {

inline constexpr char kBase[] = "Adventures\\";

enum class Where {
    None,   // no such .pak anywhere
    Usual,  // where the game looks: <base><name>.pak or <base><name>\<name>.pak
    Folder, // in a folder with another name
};

struct Found {
    Where where = Where::None;
    std::string folder; // Folder: the folder's name
};

// Where the adventure's .pak is. In several folders: the first one in the order of the names (whatever their case).
Found Find(const std::string &base, const std::string &name);

// The path the game built (<base><name>\<name><rest>, any rest) with the folder the adventure is really in; empty
// when the game's own path is to be used: the file is there, the .pak is where the game looks or nowhere, or the other
// folder has no such file either.
std::string Redirect(const std::string &base, const std::string &name, const std::string &path);

enum class State {
    Ok,
    Missing,
    Damaged, // cannot be opened, not an adventure file, a version the game cannot read, or cut off before its first map
};

// The adventure's .pak as the game would read it at the start of the adventure.
State Check(const std::string &base, const std::string &name);
State CheckFile(const std::string &path);

// One of the adventure's 14 missions as its .pak has it (index from 0; the colonies are 10 to 13), read from the file
// alone. A mission with a map of its own is the first one or a colony.
struct Episode {
    State state = State::Missing; // of the file, as Check
    int kind = 0;                 // the adventure's kind: 2 is a tutorial
    int number = 0;               // the mission's number in its record: index + 1
    int opening = 0;              // where its city comes from: 0 its own map, 1 a colony, 2 the city of an earlier one
    bool map = false;             // its own map is in the file
};
constexpr int kTutorial = 2;
Episode ReadEpisode(const std::string &base, const std::string &name, int index);

// The names of the adventures in the folders of base, without ".pak", in the order the game sorts them, each once.
// notes: one line for each name that is in several folders or that hides behind a file of the game.
std::vector<std::string> List(const std::string &base, std::vector<std::string> *notes);

// The name for a message box: the characters the game's text drawing takes as codes left out, a long name cut.
std::string ShownName(const std::string &name);

} // namespace zeus::adventure_files
