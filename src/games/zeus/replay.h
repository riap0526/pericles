// Replay map starts the mission of the city in memory again, whatever was played since: the game itself reads
// autosave_replay, the start of the mission begun last. When the mission cannot be started again, the player is told
// what is missing and stays where they are.
//
// The start of a mission, in this order:
// 1. A save of it (games/zeus/mission_start): autosave_replay when it is this mission's, the copy we keep of each
//    mission that goes on from an earlier city, or an older autosave_replay. One that is not autosave_replay is put in
//    its place first; the game then reads it its own way.
// 2. The adventure's file, for a mission with a map of its own: the first one, or a colony whose home city is still in
//    the parent city's file. The game's own calls between two missions do it: the briefing comes first.
// 3. Else it cannot be replayed. A mission that goes on in the home city needs that city as it was then.
// A tutorial and a city from a map file are started again as the game does it (their own files), only looked for
// first.
//
// Three hooks: the replay itself (0x421730: the File menu, our pause menu and the button after a lost mission), the
// question whether that button is there (0x4215e0: always, so that it can say why not), and the button (0x5678c0,
// which fades the music out before the replay: not when there will be none). A start that cannot be read leaves the
// player at the screen they were on, with the reason; the game itself would go on to the city.
//
// Failures: an error while looking leaves the game's own replay; one while the start is put in its place leaves
// the player where they are. Either way the feature is off for the rest of the run. Game thread.
#pragma once

#include "games/zeus/site.h"

namespace zeus::replay {

// After game_menu (its box, and its check of 0x421730's first bytes) and save_svx.
void Attach();

const Detour *Detours(int *count);

// For the offline test: attached on the test's fake functions, and what the autosave calls after a mission's start.
void AttachForTest();
void MissionSavedForTest();

} // namespace zeus::replay
