// What a figure of Zeus.exe 2.1.4.0 (SHA256
// 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57) sends off or takes along, our own implementation
// (core/reimpl): a missile, something thrown at a building, the carts behind a carrier. Without the environment
// variables core/reimpl reads, none of this runs.
#pragma once

#include "core/reimpl/reimpl.h"

namespace zeus::reimpl {

// 0x4d9d70 (figure, x, y, target x, target y, kind): a missile (a figure of that kind: 0x2d or 0x34 at every call
// site) from the tile (x, y) to the target's. Its number, or 0 when no figure could be made; the callers that keep it
// keep all of it.
int __cdecl FigureLaunchMissile(int shooter, int x, int y, int targetX, int targetY, int kind);

// 0x4adf30 (state, only its low byte): the present figure (0xef57ec) gets a train of 2 .. 5 carts (figures of the kind
// 0x1c) for what it carries (+0x74) and goes into that state. When a cart cannot be made, the present figure is taken
// off the map and the carts made so far stay behind.
int __cdecl CartTrainCreate(int state);

// 0x4127e0 (figure, building): the effect 0xb from where the figure is to the building. The address of the effect's
// figure record, where it is now, or 0.
int __cdecl EffectShootAtBuilding(int figure, int building);

extern const core::reimpl::Replaced kFigureLaunchMissile;
extern const core::reimpl::Replaced kCartTrainCreate;
extern const core::reimpl::Replaced kEffectShootAtBuilding;

} // namespace zeus::reimpl
