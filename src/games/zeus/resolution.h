// The logical resolution in Zeus (resolution.cpp lists the hooks and what each part falls back to).
#pragma once

#include "core/config.h"
#include "games/zeus/site.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

namespace zeus::resolution {

// Checks the sites and installs the hooks (emulated DirectDraw only: the real one cannot set arbitrary modes).
// Returns false (nothing installed) if anything does not match the known build.
bool Attach(const core_config *cfg);

// [ui] info_window, remove_top_bar_strip: registered before the settings file is loaded (games/zeus/zeus.cpp).
void RegisterSettings();

// The video.resolution or video.scale setting changed (game thread): the next OnLoop switches to it. False when it
// cannot be applied (resolution switching was switched off after an error).
bool SettingsChanged(const core_config *cfg);

// From game_frame's detour, before the game's frame: switches between the 1024x768 frame of the front-end screens and
// the configured resolution when the screen changes.
void OnLoop();

// From jpeg_draw_background's detour (games/zeus/diag), before the picture is drawn: a full-screen picture outside
// the city screens starts the 1024x768 frame.
void OnBackground();

// For games/zeus/world_map: after the campaign map's sidebar (the world map's own picture, drawn by the campaign
// map itself), the filler below and right of it as on the world map; wider than 1024, the top bar tiled from the
// sidebar to the left edge (the campaign map's background draws the bar only at 800 and 1024 wide). Each under its
// own guard (sidebar filler, top bar). MarkWorldSidebar before the campaign map's drawing: the filler runs only when
// the drawing drew the sidebar (it does not when the adventure's record is missing).
struct SidebarMark {
    bool set;
    WORD saved;
};
SidebarMark MarkWorldSidebar();
void WorldSidebarFiller(const SidebarMark &mark);
void WideTopBar();

// For games/zeus/world_map: the first row of the map area on the screen, the same as the city's (30, or 25 without the
// light strip under the top bar).
int MapTop();
// ... and that area at a size of the game: left of the sidebar, below the top bar.
SIZE MapArea(int screenW, int screenH);
// A size the game lays out itself; 1024x768 only while the strip under the top bar stays.
bool GameSize(int w, int h);

// Called each time a sidebar has been drawn and the space on it filled (nullptr: nothing): where the inset panel is
// (empty: none), and whether it is the sidebar of a city being played (not the campaign map's, not an editor's).
void SetAfterSidebar(void (*after)(const RECT &panel, bool controls));

// The key filter's part (games/zeus/zeus.cpp): Shift+F7 cycles the resolution until the game ends. True when the key
// is ours (the game does not see it).
bool KeyFilter(UINT message, WPARAM key, LPARAM l);

// config_load (it reads Zeus.inf) is hooked here; then after calls the given function after the original returns
// (options_original: a new player's speeds). Start-up.
bool ConfigLoadHooked();
void SetAfterConfigLoad(void (*after)());

// For the offline tests (src/games/zeus/test_restore.cpp): the detours by site; the state Attach would set (without
// hooks).
const Detour *Detours(int *count);
void InstalledForTest(const core_config *cfg);
bool FrontEndForTest();
void HideStripForTest(bool hide); // [ui] remove_top_bar_strip
void LookBelowBarForTest();       // OnLoop's look at the screen, alone

} // namespace zeus::resolution
