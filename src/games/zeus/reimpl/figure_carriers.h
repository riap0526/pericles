// Helpers of Zeus.exe 2.1.4.0 that single kinds of figure use, our own implementation (core/reimpl): the grower's
// harvest, unloading and two of its action steps, the shearer's and milker's arrival at the animal and the goods they
// bring home, the cart's arrival, the storehouseman's facing, the caravan donkey's caravan and pace, the vendor's
// assistant's image and vendor, the figure on a tile that may be attacked (the player's missile's target), and two
// helpers of the hippodrome horse. Without the environment variables core/reimpl reads, none of this runs.
//
// Six of them are member functions of the original (__thiscall): their callers set ecx to a fixed object, and none of
// them reads it (the first instruction that touches ecx overwrites it). They take it as self and leave it unused,
// except grower_return_home, which hands it on to grower_unload as the original's ecx is handed on.
#pragma once

#include "core/hook/site.h"
#include "core/reimpl/reimpl.h"
#include "games/zeus/reimpl/agora_vendor.h"
#include "games/zeus/reimpl/figure_errands.h"
#include "games/zeus/reimpl/trade_helpers.h"

namespace zeus::reimpl {

// The fields of a figure record these functions read or write (from kFigureRecords; the others are in
// agora_vendor.h, trade_helpers.h and figure_errands.h).
constexpr DWORD kFigureRecNextOnTile = 0x08; // word, signed: the next figure on the same tile (0 or less: none)
constexpr DWORD kFigureRecSavedAction = 0x10; // byte: the animal's action kept while a herder works on it
constexpr DWORD kFigureRecByte12 = 0x12;     // byte, signed: the direction the horse uses from 8 up
constexpr DWORD kFigureRecGridOffset = 0x20; // dword: the tile's offset in the map's grids
constexpr DWORD kFigureRecWait = 0x36;       // word, signed: a countdown of the figure's action
constexpr DWORD kFigureRecFormation = 0x60;  // word, signed: the figure's company (0: none; read by figure_stat)
constexpr DWORD kFigureRecByte62 = 0x62;     // byte: the horse's column in its turn tables (0: none)
constexpr DWORD kFigureRecByte65 = 0x65;     // byte: not 0 for a figure that may not be attacked
constexpr DWORD kFigureRecLeader = 0x68;     // word, signed: the figure this one follows
constexpr DWORD kFigureRecByte6e = 0x6e;     // byte: 8 for a figure of kind 0x3f that may not be attacked
constexpr DWORD kFigureRecLoad = 0x6f;       // byte: what a grower or herder carries
constexpr DWORD kFigureRecByte77 = 0x77;     // byte: 0 for the vendor's assistant's first image
constexpr DWORD kFigureRecByte78 = 0x78;     // byte
constexpr DWORD kFigureRecByte79 = 0x79;     // byte
constexpr DWORD kFigureRecKey7a = 0x7a;      // byte: what the storehouseman carries when +0xb is 0
constexpr DWORD kFigureRecTarget = 0x82;     // word, signed: the animal the herder works on
constexpr DWORD kFigureRecByte92 = 0x92;     // byte: cleared on the animal by the herder
constexpr DWORD kFigureRecPace = 0x160;      // byte: what the donkey's pace is read from
constexpr DWORD kFigureRecTurn = 0x164;      // dword, signed: the horse's turn
constexpr DWORD kFigureRecDword168 = 0x168;  // dword: cleared on the animal by the herder

// The fields of a building record these functions read or write (besides those in building_day.h,
// building_queries.h, day_slot_helpers.h, figure_services.h, storage_goods.h, trade_helpers.h, agora_vendor.h and
// figure_errands.h).
constexpr DWORD kBuildingWord12 = 0x12;     // word, signed: for a part, how far back its main building is; for a
                                            // piece of the hippodrome, which piece (0 .. 7)
constexpr DWORD kBuildingWord2a = 0x2a;     // word: cleared when a field is harvested
constexpr DWORD kBuildingStock3c = 0x3c;    // word, signed: what a farm or a pen holds (500 at most for crops)
constexpr DWORD kBuildingFieldFlags = 0xb6; // word: bit 15 set while a field is ripe
constexpr DWORD kBuildingByteDb = 0xdb;     // byte: not 0 when the cart has arrived

// The city's harvest totals (dwords): crops of buildings of type 0x24, of type 0xd9, of any other.
constexpr DWORD kGrowerTotal24 = 0xfe97e8;
constexpr DWORD kGrowerTotalD9 = 0xfe97d4;
constexpr DWORD kGrowerTotalOther = 0xfe97e4;

// The map's word grid of the first figure on each tile (by the tile's grid offset).
constexpr DWORD kFigureGrid = 0xd0d878;
// The view's direction (dword, 0 .. 7).
constexpr DWORD kViewDirection = 0xda2f88;

// The companies: 100 records of 0x9c bytes. figure_stat writes the byte +0x6a.
constexpr DWORD kFormations = 0xdb7b40;
constexpr DWORD kFormationSize = 0x9c;
constexpr DWORD kFormationCount = 100;
constexpr DWORD kFormationByte6a = 0x6a;

// The hippodrome's tables in the exe: each piece's two exits (dwords, 2 a piece, into the 64 tile steps that follow)
// and the horse's two turn tables (16 dwords each).
constexpr DWORD kHorseExitPieces = 0x6429a8;
constexpr DWORD kHorseExitSteps = 0x642388;
constexpr DWORD kHorseTurnA = 0x642a74;
constexpr DWORD kHorseTurnB = 0x642ab4;

// 0x4aaf60 (figure, building): the grower's load added to the building's word +0x3c (type 0x24 or 0xd9 of the
// figure's home building) or +0xdc (any other), capped at 500, and to the city's total for that type. eax is the load.
int __thiscall GrowerAddHarvest(void *self, int figure, int building);
// 0x4ab080 (building, figure): when bit 15 of the building's +0xb6 is set, it is cleared, the figure's load becomes
// the building's +0x54 times 100 / 1920 and +0x54 and +0x2a are cleared (eax 0); else nothing (eax what the original
// leaves: building * 7 with its low half the word +0xb6).
int __thiscall GrowerUnload(void *self, int building, int figure);
// 0x4ab6f0 (figure): the current figure's countdown lowered; when it is no more above 0, the figure's action set to 6
// and its home building's +0xb6 and +0x2a set.
int __thiscall GrowerFinishWork(void *self, int figure);
// 0x4ab830 (figure): the same countdown; when it ends, grower_unload of the home building, the destination set to
// the road tile of the figure's building +0x5a and the action to 0xd.
int __thiscall GrowerReturnHome(void *self, int figure);
// 0x4f7f60 (figure): the herder set to action 0xd (countdown 20, load 100), its animal's +0x92 and +0x168 cleared, its
// action kept in +0x10 and set to 9. eax is the animal's number.
int __thiscall HerderReachedAnimal(void *self, int figure);
// 0x4f8050 (figure, building): the figure's load added to the building's word +0x3c (16 bits), capped by the
// building's type. eax is building * 0x118.
int __thiscall HerderDepositGoods(void *self, int figure, int building);
// 0x4ae100 (figure): a cart in action 0x13 whose building's main building has +0xdb set goes to action 0x17.
int __cdecl CartCheckArrival(int figure);
// 0x4adaa0 (figure): a storehouseman or deliveryman carrying goods 9, 11, 16 or 19 is turned to face the first road
// tile of the four around it, from its direction on.
int __cdecl StoremanFacing(int figure);
// 0x4cde40 (figure): the caravan of a donkey (its leader of kind 0x13, or the leader's leader when the leader is a
// donkey), or 0.
int __cdecl DonkeyCaravanOf(int figure);
// 0x4d1530 (figure, value): 1 .. 3 by the value (0 .. 0x11) and the figure's byte +0x160.
int __cdecl DonkeyLoadLevel(int figure, int value);
// 0x4ada60 (figure): the vendor's assistant's image, 0x6a79 .. 0x6a7b.
int __cdecl AssistantImage(int figure);
// 0x4d05b0 (figure): the first figure of kind 0x25 along the chain of leaders (8 steps at most), or 0.
int __cdecl AssistantVendorOf(int figure);
// 0x4dcd30 (grid offset): the first figure on the tile that may be attacked, or 0; kinds 0x43 and 0x44 are asked of
// the original's figure_stat (which may write the company's +0x6a).
int __cdecl FigureAttackableAt(int grid);
// 0x4dce00 (figure): figure_attackable_at of the figure's own tile.
int __cdecl MissileTargetHere(int figure);
// 0x56f8e0 (building, grid offset): whether the tile is one of the two exits of the hippodrome piece (al 1 or 0; the
// rest of eax is left from the building's grid offset).
int __cdecl HorseTileIsExit(int building, int grid);
// 0x56fe40 (figure): the horse's image direction (0 .. 15) from its direction and the view, turned by the tables on
// the hippodrome's corner pieces.
int __cdecl HorseImageDirection(int figure);

// Still the original's (called through its address).
extern const core::site::Site kFigureStatSite; // 0x4e1b20 (figure, item): one value of a figure

extern const core::reimpl::Replaced kGrowerAddHarvest;
extern const core::reimpl::Replaced kGrowerUnload;
extern const core::reimpl::Replaced kGrowerFinishWork;
extern const core::reimpl::Replaced kGrowerReturnHome;
extern const core::reimpl::Replaced kHerderReachedAnimal;
extern const core::reimpl::Replaced kHerderDepositGoods;
extern const core::reimpl::Replaced kCartCheckArrival;
extern const core::reimpl::Replaced kStoremanFacing;
extern const core::reimpl::Replaced kDonkeyCaravanOf;
extern const core::reimpl::Replaced kDonkeyLoadLevel;
extern const core::reimpl::Replaced kAssistantImage;
extern const core::reimpl::Replaced kAssistantVendorOf;
extern const core::reimpl::Replaced kFigureAttackableAt;
extern const core::reimpl::Replaced kMissileTargetHere;
extern const core::reimpl::Replaced kHorseTileIsExit;
extern const core::reimpl::Replaced kHorseImageDirection;

} // namespace zeus::reimpl
