// [video] colorblind_mode in Zeus (preview_colors.h). The colors, the setting and the drawing are the core's; here are
// Zeus's addresses. Evidence: Zeus.exe 2.1.4.0, SHA-256 382bcd28...0a57, read from the disassembly (every ret of each
// function and its callers).
//
// The tint mask 0x78c570 (a word): the preview functions set it (0x1fe3 or 0x7e0, green) before they draw a building and
// clear it after; the four drawing functions below read it. The marked tiles go through the tint-only function, whose mask
// is an argument (0x1fe3, 0xf863). Zeus has no feng shui: nothing here is yellow, and no drawing function changes the mask.
#include "games/zeus/preview_colors.h"

#include "core/diag/guard.h"
#include "core/display/preview_colors.h"

namespace zeus::preview_colors {
namespace {

namespace pc = core::display::preview_colors;

// Both __cdecl, no arguments, called only by city_render (0x44a8d8, 0x44a8ce). The second one marks the tiles of the
// editor's area tools.
const Site kPreview{"building_preview_draw", 0x451820, {0xa1, 0xa8, 0x2f, 0xda, 0x00, 0x83, 0xec, 0x18}};
const Site kMarkers{"city_render_markers", 0x44ad70, {0xa1, 0x80, 0xac, 0x60, 0x01, 0x83, 0xec, 0x08}};
// The city's ground and buildings, drawn before those two: __cdecl, 1 argument, ret (called at 0x44a8c9 and 0x44a97e).
const Site kGround{"city_draw_tiles", 0x458170, {0x83, 0xec, 0x3c, 0xa1, 0xbc, 0x3b, 0x7d, 0x00}};
// All on the image manager 0x12aebe8 in ecx (__thiscall); the arguments start with (image, x, y).
// image_draw: 6 arguments, ret 0x18.
const Site kDraw{"image_draw", 0x5acf50, {0x81, 0xec, 0x14, 0x01, 0x00, 0x00, 0x8b, 0x84}};
// The upper part of a building, as it is and mirrored; a whole picture mirrored: 3 arguments, ret 0xc.
const Site kDrawTop{"image_draw_top", 0x5adf00, {0x56, 0x8b, 0x74, 0x24, 0x08, 0x8b, 0xc6, 0x99}};
const Site kDrawTopMirrored{"image_draw_top_mirrored", 0x5ae1b0, {0x56, 0x8b, 0x74, 0x24, 0x08, 0x8b, 0xc6, 0x99}};
const Site kDrawMirrored{"image_draw_mirrored", 0x5ae9f0, {0x81, 0xec, 0x10, 0x01, 0x00, 0x00, 0x8b, 0x84}};
// image_tint_only: 4 arguments (the last one the mask), ret 0x10.
const Site kTint{"image_tint_only", 0x5ae460, {0x56, 0x8b, 0x74, 0x24, 0x08, 0x8b, 0xc6, 0x99}};

// image_get_size: __thiscall on the image manager, (image, int *w, int *h), ret 0xc (called, not hooked).
const Site kImageSize{"image_get_size", 0x5aceb0, {0x53, 0x56, 0x8b, 0x74, 0x24, 0x0c, 0x8b, 0x5c}};
constexpr DWORD kImageManager = 0x12aebe8;

core::diag::Feature g_feature{"colorblind mode (games/zeus/preview_colors)"};

const pc::Layout kLayout{"zeus",
                         &g_feature,
                         kPreview,
                         kMarkers,
                         kGround,
                         kDraw,
                         kDrawTop,
                         kDrawTopMirrored,
                         kDrawMirrored,
                         kTint,
                         kImageSize,
                         kImageManager,
                         Var<WORD>{0x78c570},   // the tint mask
                         Var<BYTE *>{0xf9c100}, // draw_buffer
                         Var<int>{0xf2a698},    // dd_pitch
                         Var<int>{0xf139bc},    // the drawing clip: left, top, right, bottom
                         Var<int>{0xf139b4},
                         Var<int>{0xf139b8},
                         Var<int>{0xf139b0},
                         Var<short>{0xf13a1e}, // the picture drawn last
                         Var<short>{0xf13a1c},
                         nullptr,
                         nullptr};

} // namespace

void RegisterSettings()
{
    pc::RegisterSettings("Colors that are easier to tell apart with color blindness, for the building preview while you "
                         "place a building. off: green, you can build here; red, you can't build here. on: blue, you can "
                         "build here; dark gray, you can't build here.");
}

void Attach()
{
    pc::Attach(kLayout);
}

} // namespace zeus::preview_colors
