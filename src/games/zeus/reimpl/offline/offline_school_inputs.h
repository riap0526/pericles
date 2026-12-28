// The offline comparison's inputs for the walkers the buildings of learning send out (figure/school_walkers;
// offline_inputs.cpp has the table that names them), and what the buildings that send somebody share with the ones of
// offline_cart_sender_inputs.cpp.
#pragma once

#include "core/reimpl/offline/offline.h"
#include "games/zeus/reimpl/offline/offline_people_state.h"

namespace zeus::reimpl::offline {

// Each: a building; its road, its workers, its count of days, what keeps it from sending, the free numbers.
// 0x432960
void ScholarSendSynthetic(core::reimpl::offline::Feed &f);
void ScholarSendReal(core::reimpl::offline::Feed &f);
// 0x432b00
void AstronomerSendSynthetic(core::reimpl::offline::Feed &f);
void AstronomerSendReal(core::reimpl::offline::Feed &f);
// 0x432cb0
void TraineesSendSynthetic(core::reimpl::offline::Feed &f);
void TraineesSendReal(core::reimpl::offline::Feed &f);
// 0x432e60
void InventorSendSynthetic(core::reimpl::offline::Feed &f);
void InventorSendReal(core::reimpl::offline::Feed &f);
// 0x433010
void WorkshopTraineeSynthetic(core::reimpl::offline::Feed &f);
void WorkshopTraineeReal(core::reimpl::offline::Feed &f);
// 0x433170
void CuratorSendSynthetic(core::reimpl::offline::Feed &f);
void CuratorSendReal(core::reimpl::offline::Feed &f);

namespace senders {

// The map: the snapshot's own, or a square one in the middle of the tables.
struct Ground {
    int width, height, first;
    int Tile(int x, int y) const { return first + y * people::kRow + x; }
};
Ground GroundOf(people::State &s);
// Nobody stands anywhere. On a snapshot the figures of the city would else be met on the tile a new one is put on,
// among them some whose numbers the case hands out again.
void NobodyOnTheMap(people::State &s);
// A square for a building of up to 7 tiles a side whose neighbours, and theirs, lie on the map.
struct Square {
    int x, y;
};
Square AnySquare(people::Feed &f, const Ground &g);
// The tiles around a square of size tiles a side, as 0x4a3b40 looks at them: none of them a road, then so many made
// one (or one that is closed), each with 0 to 4 roads around it for who starts to roam there.
void RoadsBeside(people::State &s, const Ground &g, const Square &at, int size, int roads);
// A building whose bytes are all something, with those fields set that hold another record's number, its place, its
// type, its size, and a type whose dword of needed workers is cost and whose byte (0xef60b0) is forbidden.
void SenderBuilding(people::State &s, int building, int type, const Square &at, int size, int cost, int forbidden);
// A type the tables of the types have, but neither an agora (0x3f, 0x40) nor 0xb3, whose byte is asked by itself.
int AnyType(people::Feed &f);
// The workers needed, 0 and less now and then; and the workers there are, around each of the five steps.
int AnyCost(people::Feed &f);
int AnyWorkers(people::Feed &f, int cost);
// The limit of days for so many workers (limits: for 100, 75, 50, 25 and 1 percent), 0 below 1 percent.
int LimitOf(int workers, int cost, const int (&limits)[5]);
// The count of days before the call: mostly one that ends the wait, else one around the limit or the byte's end.
int AnyDays(people::Feed &f, int limit);

} // namespace senders

} // namespace zeus::reimpl::offline
