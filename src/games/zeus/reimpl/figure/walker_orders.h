// Where a walking figure is sent next, of Zeus.exe 2.1.4.0, our own implementation (core/reimpl). Without the
// environment variables core/reimpl reads, none of this runs.
//
// Each sets the figure's destination (+0x24, +0x26) and action (+0x38) and gives its route back. The names of the
// callings are guesses from the callers. No method here reads this; four hand it on.
#pragma once

#include "core/hook/site.h"
#include "core/reimpl/reimpl.h"

namespace zeus::reimpl {

// 0x4ab640 (figure): on to the next building kept for it (after its +0x5e), or home. 0x4ab770: to the first one.
int __thiscall CarrierGoNextBuilding(void *self, int figure);
int __thiscall CarrierGoFirstBuilding(void *self, int figure);

// 0x4b5eb0 (figure): while the word 0xfe9312 is not 0 it turns back to where it came from. al is 1 then.
int __cdecl FigureTurnBackIfFlag(int figure);

// 0x4cd450 (figure): from the 20th time on, with a fire in the city: the nearest one gets the nearest idle
// superintendent, and the count starts again. 0x4cd5b0 (figure): every 10th time the same for an intruder less than 30
// away, where 0x4cd710 counts the distance twice or three times by the intruder's kind. 1 when somebody was sent.
int __cdecl SuperintendentSeekFire(int figure);
int __cdecl SuperintendentSeekIntruder(int figure);

// 0x4ce220 (figure): back to where it came from. 0x4ce2d0 and 0x4ce400: that with something left to carry, else done.
int __cdecl VendorGoHome(int figure);
int __cdecl VendorHomeOrDone(int figure);
int __cdecl VendorHomeOrDoneB(int figure);

// 0x4d05f0 (x, y, most steps, +0xb or -1, flag): the figure of the kind 0x33 nearest by road that is free for the
// present figure's building; with the flag also one that a building of the type 0x2e has claimed. Every one of those
// loses its claim, whether it is the one returned or not. The route of the one returned is not touched, the present
// figure's is given back.
int __cdecl FindFreeKind33(int x, int y, int steps, int kind, int flag);

// 0x4e9310 (figure, building): al is 1 when this kind of walker has something to do at this building.
int __cdecl WalkerAcceptsBuilding(int figure, int building);

// 0x4f7c40 (figure): to the next animal that is already its own, or home. 0x4f7ce0 (figure): to the first of its own
// that is ready (+0x92 at 100), or home.
int __thiscall HunterGoOwnedAnimal(void *self, int figure);
int __thiscall HunterGoReadyAnimal(void *self, int figure);

// 0x4f7ff0 (figure, action): to its building's road tile, with that action.
int __thiscall FigureGoHomeWithAction(void *self, int figure, int action);

extern const core::reimpl::Replaced kCarrierGoNextBuilding, kCarrierGoFirstBuilding, kFigureTurnBackIfFlag,
    kSuperintendentSeekFire, kSuperintendentSeekIntruder, kVendorGoHome, kVendorHomeOrDone, kVendorHomeOrDoneB,
    kFindFreeKind33, kWalkerAcceptsBuilding, kHunterGoOwnedAnimal, kHunterGoReadyAnimal, kFigureGoHomeWithAction;

// Functions of the game these call.
extern const core::site::Site kClosestIntruderSite; // 0x4cd710 (x, y, most steps): a figure or 0
// Each (building): al is 1 for a building with that service. One of them answers for two kinds.
extern const core::site::Site kServiceAnySite;  // 0x4e9160
extern const core::site::Site kServiceSite2;    // 0x4e8f80
extern const core::site::Site kServiceSite4;    // 0x4e8fe0
extern const core::site::Site kServiceNoneSite; // 0x469300: always 0
extern const core::site::Site kServiceSite9;    // 0x4e90d0
extern const core::site::Site kServiceSiteA;    // 0x4e9140
extern const core::site::Site kServiceSiteB;    // 0x4e8f50
extern const core::site::Site kServiceSiteC;    // 0x4e9230
extern const core::site::Site kServiceSiteD;    // 0x4e9260

} // namespace zeus::reimpl
