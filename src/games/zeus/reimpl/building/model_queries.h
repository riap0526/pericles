// The buildings' models of Zeus.exe 2.1.4.0: four lookups in the models' manager (0xfe5100), five methods of a
// building's model object, and the farm-like test of a building type, our own implementation (core/reimpl). None of
// them writes anything. Without the environment variables core/reimpl reads, none of this runs.
//
// The manager holds four tables by building type, a dword each: at +0x270 the pointer to the layout of a monument or
// sanctuary (one entry of 0x48 bytes for each of its parts, made by the game when a city is loaded), at +0x958 how many
// parts it has, and two more at +0x5e4 and +0xccc. A model object is 16 bytes (from 0xfe4638, 170 of them); +4 holds
// the building it is answering for.
#pragma once

#include "core/reimpl/reimpl.h"

namespace zeus::reimpl {

// 0x53c2c0, 0x53c330, 0x540020, 0x540090 (manager, building type): the entry at +0x270, +0x5e4, +0x958, +0xccc of the
// manager for a sanctuary-like type (0x5344a0) or a type 0x64 .. 0x72; 0 for every other type.
int __thiscall ModelLayoutTable(void *self, int type);
int __thiscall ModelTable5e4(void *self, int type);
int __thiscall BuildingPartCount(void *self, int type);
int __thiscall ModelTableCcc(void *self, int type);

// 0x5358e0 (model object): 0 for no building; else the stage of the building's part (its layout's +0x10, one less on
// the 0x7a part of a type 0x62), halved toward 0 and times 4; 0 for a sanctuary-like type but the 0x7a part of 0x62.
int __thiscall ModelStageIndex(void *self);
// 0x535600 (model object): the tile's height is at least the part's +0x10 plus the building's +0x6c; al. al 1 for a
// sanctuary-like type but the 0x7a part of 0x62.
int __thiscall ModelIsTopPart(void *self);
// 0x5356b0 (model object, n): the part's +0x10 or n / 4 * 2, the smaller; 0 for a sanctuary-like type but the 0x7a
// part of 0x62.
int __thiscall ModelWorkersCap(void *self, int n);
// 0x53a3d0, 0x55bf30 (model object): the bit of the building's +0xb5 that the part's +0x10 / 2 names is set (only the
// low byte of the bit is tested); al. 0x55bf30 answers 0 at once for a type 0x62.
int __thiscall ModelLayerShownA(void *self);
int __thiscall ModelLayerShownB(void *self);

// 0x4a9590 (building type), this not read: a field or an orchard (types 0x1f, 0x20, 0x21, 0x23, 0x24, 0xd9); al, the
// rest of eax the type less 0x1f.
int __thiscall BuildingTypeFarmlike(void *self, int type);

extern const core::reimpl::Replaced kModelLayoutTable;
extern const core::reimpl::Replaced kModelTable5e4;
extern const core::reimpl::Replaced kBuildingPartCount;
extern const core::reimpl::Replaced kModelTableCcc;
extern const core::reimpl::Replaced kModelStageIndex;
extern const core::reimpl::Replaced kModelIsTopPart;
extern const core::reimpl::Replaced kModelWorkersCap;
extern const core::reimpl::Replaced kModelLayerShownA;
extern const core::reimpl::Replaced kModelLayerShownB;
extern const core::reimpl::Replaced kBuildingTypeFarmlike;

// 0x5344a0 (building type), still the original's: types 0x54 .. 0x62 and 0x75; al, the rest of eax the type. It does
// not read ecx.
extern const core::site::Site kTypeIsSanctuarySite;

} // namespace zeus::reimpl
