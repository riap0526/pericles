// What an event asks of the city put into its message, a good nobody trades any more, and the goods a god has promised,
// of Zeus.exe 2.1.4.0, our own implementation (core/reimpl). Without the environment variables core/reimpl reads, none
// of this runs.
#pragma once

#include "core/hook/site.h"
#include "core/reimpl/reimpl.h"

namespace zeus::reimpl {

// 0x4745e0 (event, message content): by the event's kind, its good and amount and how much of the good the city's
// storages have room for, the number of the text (+0) and the choices the player gets (+0x16) written into the content;
// for the good 0x18 the title and the third number (+2, +0x10) too. The event's state (+0x30) goes one step on. self is
// the event in ecx (0x7c bytes; 150 of them from 0x9173f4), the content 42 bytes: a local of the caller's, or one in
// the city's list of messages (1,000 records of 0x3c bytes, the first content at 0xfd3848).
int __thiscall EventMessageFill(void *self, void *message);

// 0x5bad20 (good): a good in the state 5 for which 0x460e30 finds no city any more, or in the state 7 for which
// 0x460f10 finds none, gets the state 9; al is 1 when it did.
int __cdecl ResourceTradeStateDrop(int good);

// 0x4e6780 (god): the goods a god has promised (+0x28, for one god also +0x2c) go into the city's storages, which ones
// by the god (+0x14); what does not fit is lost. self is the god in ecx (0x34 bytes; 14 of them from 0xef5dd8).
int __thiscall GodDeliverPendingGoods(void *self);

extern const core::reimpl::Replaced kEventMessageFill, kResourceTradeStateDrop, kGodDeliverPendingGoods;

// 0x460e30, 0x460f10 (good, flag): 1 when one of the 22 foreign cities has the good's byte from +0x3c (from +0x18) at 1
// and some of it left, else 0. With the flag 0 they write nothing.
extern const core::site::Site kTradeCityAny3cSite, kTradeCityAny18Site;

} // namespace zeus::reimpl
