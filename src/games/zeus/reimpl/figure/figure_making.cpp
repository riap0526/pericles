// The original functions that make, delete and send off a figure, for the replaced functions that call them
// (figure_making.h). Zeus.exe 2.1.4.0, SHA256 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57.
#include "games/zeus/reimpl/figure/figure_making.h"

namespace zeus::reimpl {

const core::site::Site kFigureCreateSite{"figure_create", 0x4d9fd0, {0xa1, 0x48, 0xb8, 0xdb, 0x00, 0x53, 0x33, 0xdb}};
const core::site::Site kFigureDeleteSite{"figure_delete", 0x4da250, {0x8b, 0x44, 0x24, 0x04, 0x83, 0xec, 0x0c, 0x53}};
const core::site::Site kFigureStartRoamingSite{"figure_start_roaming", 0x4d6630,
                                               {0x83, 0xec, 0x18, 0x53, 0x55, 0x56, 0x57, 0x8b}};
const core::site::Site kEffectCreateSite{"effect_figure_create", 0x4104d0,
                                         {0xa1, 0x08, 0x68, 0x66, 0x00, 0x53, 0x55, 0x56}};

} // namespace zeus::reimpl
