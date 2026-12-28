// Two buildings of Zeus.exe 2.1.4.0 (SHA256 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57) that
// send somebody out for goods or with them, our own implementation (core/reimpl). Without the environment variables
// core/reimpl reads, none of this runs.
//
// Both take a building, whose number is not checked.
#pragma once

#include "core/hook/site.h"
#include "core/reimpl/reimpl.h"

namespace zeus::reimpl {

// 0x4f70b0: a cart (kind 4) with 100 of the building's good (+0x43), or 400 once when +0xdb says so (which it then
// takes back), put on the map at +0x26, +0x28; +0x3c lowered by 100 and the good's year counted. Of the good 4 the
// amount is also counted when no figure could be made. ecx is set by the caller and never read.
int __thiscall CorralSendCart(void *unused, int building);
// 0x495b20: the chariot factory's man (kind 0x25) who goes for the good 15, every so many days while its stock (+0x74)
// is 200 or less, one at a time (+0x2c), to the building 0x40ead0 finds. +0xe0 is 2 while the city has the good and no
// building of it can be reached, 0 after one was found.
int __cdecl ChariotFactorySendBuyer(int building);

// Still the original's.
extern const core::site::Site kGoodTotalOrMarketSite; // 0x40f890 (good): the city's stock of it, 0 while forbidden

extern const core::reimpl::Replaced kCorralSendCart;
extern const core::reimpl::Replaced kChariotFactorySendBuyer;

} // namespace zeus::reimpl
