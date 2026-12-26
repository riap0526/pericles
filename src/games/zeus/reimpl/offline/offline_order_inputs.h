// The offline comparison's inputs for the figures' routes, errands and targets (figure/figure_routes, hero_targets,
// priest_altar, walker_orders and company_orders; offline_inputs.cpp has the table that names them).
#pragma once

#include "core/reimpl/offline/offline.h"

namespace zeus::reimpl::offline {

// What a function is given: a figure and the state it looks at, unless said otherwise.
enum OrderInput {
    kOrderRoute,         // 0x4d8990: its route and the route's owner
    kOrderDirection,     // 0x4d8b10: the same and its place on it
    kOrderMove,          // 0x4d9750: and steps; the figures on a few tiles
    kOrderPlace,         // 0x4e3220: and a tile; the same
    kOrderHeads,         // 0x4cc850: nothing; the same and the map's rows
    kOrderNearTile,      // 0x4d1ef0: and a tile; which tiles are free
    kOrderUnlink,        // 0x4e32c0: 0 and the number after the last too
    kOrderAttack,        // 0x4d2260: the figures to attack
    kOrderMonster,       // 0x4f1a60: the monsters
    kOrderMonsterTile,   // 0x4f1b50: a tile; the same
    kOrderGod,           // 0x4fc5f0: and a distance; the gods, the ways there
    kOrderHero,          // 0x4fc870, 0x4fca60: and three kinds; the monsters and their hunters
    kOrderHeroOther,     // 0x4fca00: the same, the gods and the figures of three kinds
    kOrderHeroKinds,     // 0x4fcca0: the same without the kinds
    kOrderErrand,        // 0x4e9930: the animals and the storages
    kOrderAltar,         // 0x4ea140, 0x4ea1a0, 0x4ea2b0: a sanctuary's parts
    kOrderAltarPart,     // 0x4ea390: a building; the same
    kOrderCarrier,       // 0x4ab640, 0x4ab770: the buildings sent to it
    kOrderTurnBack,      // 0x4b5eb0: a flag
    kOrderFire,          // 0x4cd450: the burning buildings, the idle ones of its kind
    kOrderIntruder,      // 0x4cd5b0: the intruders, the idle ones, the ways there
    kOrderVendor,        // 0x4ce220, 0x4ce2d0, 0x4ce400: what it carries
    kOrderFree33,        // 0x4d05f0: a tile, steps, a kind and a flag; the figures of the kind 0x33
    kOrderAccepts,       // 0x4e9310: and a building
    kOrderOwned,         // 0x4f7c40: the animals it has claimed
    kOrderReady,         // 0x4f7ce0: the same
    kOrderHome,          // 0x4f7ff0: and an action
    kOrderCompanies,     // 0x4df410: nothing; the companies
    kOrderSoldiers,      // 0x4ef770: a god; the soldiers, the ones that follow it
    kOrderNibble,        // 0x569e10: and a place and an amount
};

void OrderSynthetic(core::reimpl::offline::Feed &f, OrderInput which);
void OrderReal(core::reimpl::offline::Feed &f, OrderInput which);
template <OrderInput W> void OrderSyntheticOf(core::reimpl::offline::Feed &f)
{
    OrderSynthetic(f, W);
}
template <OrderInput W> void OrderRealOf(core::reimpl::offline::Feed &f)
{
    OrderReal(f, W);
}

} // namespace zeus::reimpl::offline
