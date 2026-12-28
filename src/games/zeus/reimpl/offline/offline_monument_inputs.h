// The offline comparison's inputs for the parts of the monuments (building/monument_parts) and the soldiers the houses
// raise (city/soldiers_count); offline_inputs.cpp has the table that names them.
#pragma once

#include "core/reimpl/offline/offline.h"

namespace zeus::reimpl::offline {

// What a function is given.
enum MonumentInput {
    kMonumentTick,     // 0x534f60: this the models' manager; the monuments and the lifts of the ones that have them
    kMonumentModel,    // 0x542610: a building, this not read; its type's layout
    kMonumentEntrance, // 0x4ea3f0: a building; the same
    kMonumentAltar,    // 0x4ea450: a building and two buffers; the same, and the building 0
    kMonumentSoldiers, // 0x567910: this the city; the houses, the level table and the palace
};

void MonumentSynthetic(core::reimpl::offline::Feed &f, MonumentInput which);
void MonumentReal(core::reimpl::offline::Feed &f, MonumentInput which);
template <MonumentInput W> void MonumentSyntheticOf(core::reimpl::offline::Feed &f)
{
    MonumentSynthetic(f, W);
}
template <MonumentInput W> void MonumentRealOf(core::reimpl::offline::Feed &f)
{
    MonumentReal(f, W);
}

// The palace that 0x4a3d40 looks for a road beside, for the inputs of other functions that call it: a map, and parts
// that lead to a road, none that does, or no palace. The function needs the heap objects "monument_layouts". One of
// these for a generator's whole run (it takes scratch memory); Back() puts back what Make() changed.
class PalaceMaker {
public:
    explicit PalaceMaker(core::reimpl::offline::Feed &f, bool synthetic);
    ~PalaceMaker();
    PalaceMaker(const PalaceMaker &) = delete;
    PalaceMaker &operator=(const PalaceMaker &) = delete;
    bool Room() const;
    void Make(int first); // its parts are buildings from first on, kParts at most
    void Back();
    static constexpr int kParts = 40;

private:
    struct Inside;
    Inside *in_;
};

} // namespace zeus::reimpl::offline
