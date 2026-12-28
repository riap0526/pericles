// The offline comparison's inputs for the companies made and taken away (figure/company_making; offline_inputs.cpp has
// the table that names them).
#pragma once

#include "core/reimpl/offline/offline.h"

namespace zeus::reimpl::offline {

// 0x4dda00: a building and a kind; the companies in use, the palace, the free numbers.
void CompanyCreateSynthetic(core::reimpl::offline::Feed &f);
void CompanyCreateReal(core::reimpl::offline::Feed &f);
// 0x4de980: a company; its building (an enemy's has -1), its standard, the list of the selected ones.
void CompanyRemoveSynthetic(core::reimpl::offline::Feed &f);
void CompanyRemoveReal(core::reimpl::offline::Feed &f);

} // namespace zeus::reimpl::offline
