// The offline comparison's inputs for the companies' recount and what hangs on it (the morale, the people who can
// work), and for the figures that fight: a monster's numbers, the fighters a monster lets go, the next house to attack,
// the way to it, the head of a chain of figures (offline_inputs.cpp has the table that names them).
#pragma once

#include "core/reimpl/offline/offline.h"

namespace zeus::reimpl::offline {

// What a function is given.
enum CompanyInput {
    kCompanyRecount,    // 0x4de210: the companies, the figures, the houses, the events
    kCompanyMoraleLoss, // 0x4ddff0: the same and a company
    kCompanyMoraleAdd,  // 0x4de080: a company and a change
    kCompanyMonster,    // 0x532290: this 0xfe43b0, a figure and a row of the monsters' table
    kCompanyRelease,    // 0x4d4960: two figures
    kCompanyNextHouse,  // 0x4cdc50: a soldier and three outputs; the houses
    kCompanyAttack,     // 0x4c8eb0: a figure and a building
    kCompanyLeader,     // 0x4c3660: a figure
    kCompanyLabor,      // 0x4865a0: the recount's state, the houses' people, the two kinds of building served first
};

void CompanySynthetic(core::reimpl::offline::Feed &f, CompanyInput which);
void CompanyReal(core::reimpl::offline::Feed &f, CompanyInput which);
template <CompanyInput W> void CompanySyntheticOf(core::reimpl::offline::Feed &f)
{
    CompanySynthetic(f, W);
}
template <CompanyInput W> void CompanyRealOf(core::reimpl::offline::Feed &f)
{
    CompanyReal(f, W);
}

// For the game's end values, on a state the function need not be called in: whether its writes stay in the tables.
// 0x4de080: the company is one of the table, or its +0x94 lets nothing be written; 0x4ddff0 the same after its recount
// (the recount's own writes are not looked at: one outside the tables makes the call invalid).
bool CompanyStateInDomain(core::reimpl::offline::Feed &f, const core::reimpl::offline::Input &in);
bool CompanyLossStateInDomain(core::reimpl::offline::Feed &f, const core::reimpl::offline::Input &in);
// 0x4d4960: the fighters it lets go and the companies figure_stat sets, on the way this state takes.
bool ReleaseStateInDomain(core::reimpl::offline::Feed &f, const core::reimpl::offline::Input &in);

} // namespace zeus::reimpl::offline
