// Frames, the simulation's pace and the figures' animation timing in Zeus.
//
//   game_frame     0x513580  one frame (counted; drives the rate log). While our panel is open it is not run: the
//                            game is paused (no simulation, drawing or input), as in Emperor's layer. With present =
//                            display / cap60 it runs at most twice per screen refresh (the main loop never rests).
//   screen_present 0x50c1b0  the game's presentation (__cdecl, 1 argument): it presents only when more than 49 ms
//                            have accumulated, redraw_request is set or the argument is 1. When the output thread
//                            wants a new frame the call is made with 1, so every frame the game draws can reach the
//                            screen. Frames the game itself insists on are held for the 50 ms the game would have
//                            shown them. Hooked only for present = display / cap60.
//   sim_tick_due   0x5168a0  whether a tick runs in this frame: gameplay.keep_speed makes up the ticks owed after a
//                            slow frame, gameplay.full_speed gives 100% a steady pace, gameplay.simulate_while_scrolling
//                            lets the city go on while the view scrolls at the screen edge (as Emperor's layer).
//   sim_tick       0x513a30  one tick: the ticks made up run right after the game's own one; every tick runs with the
//                            animation flags of the game's time (games/zeus/anim_clock.h).
//   city_render    0x44a830, 0x44a930  the city drawing: drawn on every frame, but only one drawing every 50 ms counts
//                            for the animations that move on each drawing; after the others the tile animation bytes,
//                            buildings, one figure field and the drawing counters are put back (timing.cpp). The
//                            drawing itself goes through smooth scrolling's picture (games/zeus/scroll) inside that.
// Trace mode (only when the smoke test's script asks for a tick trace; games/zeus/trace.h): a fixed number of ticks a
// frame, no frame cap, no drawing counts, the simulation's own rand sequence; each tick recorded (timing.cpp).
#pragma once

#include "games/zeus/site.h"

namespace zeus::timing {

// From zeus_register_settings: [gameplay] keep_speed, full_speed, simulate_while_scrolling.
void RegisterSettings();

// From zeus_attach after the exe check. Installs the hooks above; logs what is not installed and why.
void Attach();

// The game's tick counter (game_frame counts each tick there before sim_tick).
long GameTicks();

// The number of game_frame runs so far (game thread): changes once per frame, never reset.
unsigned FrameNumber();

// Whether screen_present is hooked (Attach; present = display / cap60): our pause menu is drawn there.
bool PresentHooked();

// Whether city_render is hooked (Attach): the menus' city background is taken there (games/zeus/fullscreen).
bool CityDrawingHooked();

// For games/zeus/scroll (smooth scrolling's picture): the game's own city_render, as the drawing of the frame (inside
// city_render's detour, which keeps the drawn-frame state), and as an extra drawing that never counts (after smooth
// scrolling's drawing was abandoned: its animations and counters are put back even in a counting frame).
void DrawCityOriginal(int x, int y, int z);
void DrawCityNotCounting(int x, int y, int z);

// For games/zeus/city_picture: a picture's drawing can be made now (the put-back works and this frame's
// drawing counts, so the copy buffer is free), and fn(ctx) as one drawing that never counts and puts itself back.
// False (fn not called) when it cannot be made now, or (fn called) when the put-back was switched off by a fault in it.
bool PictureDrawingNow();
bool PutBackDrawing(void (*fn)(void *), void *ctx);

// For games/zeus/display_options (the city drawn again behind the Display options dialog, outside the frame's own
// city drawing): fn(ctx) as one drawing that never counts and puts itself back, in any frame. False (fn not called)
// when the put-back is not working or a city drawing is under way, or (fn called) when a fault in the put-back
// switched it off.
bool PutBackDrawingOutside(void (*fn)(void *), void *ctx);

// Offline tests only (src/games/zeus/test_restore.cpp): the detours above by site name; the copy buffer of the
// drawn-frame animations without the site checks of Attach; whether each feature is still on.
const Detour *Detours(int *count);
bool PrepareForTest();
bool PaceWorking();
bool AnimWorking();
bool DrawnWorking();

} // namespace zeus::timing
