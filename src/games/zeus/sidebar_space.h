// The space below 768 on Zeus's sidebars (and, on those with their picture at the screen's bottom, between row 600 and the
// picture): what is there when the panel of [ui] side_extras is not (games/zeus/side_extras): stone of the game's own
// pictures, so that the sidebar goes on down. games/zeus/resolution and games/zeus/side_panel draw the space and ask here.
//
// Every pixel is one of the player's own DATA\Zeus_Interface.sg3 (read in memory only; nothing is brightened or blended):
//   City    the flattest piece of the marble (entry 1752, columns 84..180 of rows 444..551), too small for the space:
//           40 x 40 pieces of it laid with 14 px over each other, each cut where it differs least from what is there, so
//           that no join shows and nothing is mirrored. Which piece goes where is a fixed table (the same marble every
//           time, the same from any first row)
//   World   the world map sidebar's own stone under its picture (entry 1600, rows 564..602 without the light spot left of
//           column 42), there and back
//   Editor  the editors' own marble (entry 1675, rows 440..551), there and back
// The Poseidon pack's sidebars have the same marble around their pictures.
#pragma once

#include "core/display/moved_rect.h"

#include <vector>

namespace zeus::sidebar_space {

enum class Place { City, World, Editor };

constexpr int kStoneLeft = 11;       // the sidebars' left edge (columns 0..10) is the caller's
constexpr int kCityRight = 181;      // City: up to the right edge's 5 columns, which are the caller's too
constexpr int kSidebarRight = 186;   // World, Editor: the whole width

// Whether the panel is wanted (nullptr: it is not). Start-up.
void SetPanelWanted(bool (*wanted)());
bool PanelWanted();

// The stone on rows [top, bottom) of the sidebar at x. False: the picture could not be read (logged once; the caller draws
// the game's inset panel, as when the panel is wanted).
bool Stone(const core::display::Surface16 &s, int x, int top, int bottom, Place place);

// City's marble: source is entry 1752's 97 x 108 piece (RGB565); rows of 170 pixels.
constexpr int kMarbleW = kCityRight - kStoneLeft, kPieceW = 97, kPieceH = 108;
std::vector<unsigned short> LayMarble(const unsigned short *source, int rows);

// Offline tests: the pack at another place (nullptr: next to the exe), everything read again.
void SetPackForTest(const wchar_t *path);

} // namespace zeus::sidebar_space
