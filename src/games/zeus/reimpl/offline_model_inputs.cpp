// The offline comparison's inputs for games/zeus/reimpl/building/model_queries and event/god_sanctuary
// (offline_model_inputs.h). Zeus.exe 2.1.4.0, SHA-256 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57.
//
// The methods of a model object read the building its +4 names, that building's type and part, and the layout the
// models' manager keeps for the type (a heap object: the tool's made-up one, or the game's in a snapshot that kept
// them). The synthetic inputs set the object's building and the building's fields; a part is taken inside the layout
// mostly, now and then one past it or before it (the original does not check it). The part of a type 0x62 whose
// layout entry says 0x7a is told apart by the methods; made-up layouts rarely have one there, so a third of the inputs
// give the type a layout of the generator's own (in the tool's scratch memory, the pointer put back after the call)
// with 0x7a in about a third of its entries.
#include "games/zeus/reimpl/offline_model_inputs.h"

#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <vector>

namespace zeus::reimpl::offline {

using core::reimpl::offline::Feed;
using core::reimpl::offline::Input;
using core::reimpl::offline::kNoThis;

namespace {

using u8 = std::uint8_t;
using u16 = std::uint16_t;
using u32 = std::uint32_t;
using s8 = std::int8_t;
using s16 = std::int16_t;
using s32 = std::int32_t;

constexpr DWORD kModels = 0xfe5100, kObjects = 0xfe4638, kBuildings = 0x92e658, kHeights = 0x8e01fa;
constexpr DWORD kGods = 0xef5dd8, kScienceA = 0x6aa4e0, kScienceB = 0x902bb0;
constexpr DWORD kLayoutCells = kModels + 0x270, kPartCounts = kModels + 0x958;
constexpr int kObjectsAll = 170, kBuildingsAll = 4000, kGodsAll = 14, kTypesInTables = 0xdd, kTiles = 51984;
constexpr DWORD kPartBytes = 0x48;
constexpr int kOwnParts = 48; // a layout of the generator's own

int Choose(Feed &f, std::initializer_list<int> v)
{
    return v.begin()[f.Rnd(0, static_cast<int>(v.size()) - 1)];
}
// Any number, each size as likely, either sign.
s32 BySize(Feed &f)
{
    const int k = f.Rnd(0, 31);
    const u32 v = k == 0 ? 0 : (1u << (k - 1)) + (f.Bits() & ((1u << (k - 1)) - 1));
    return f.Rnd(0, 1) ? static_cast<s32>(v) : static_cast<s32>(0u - v);
}
template <typename V> void Put(Feed &f, DWORD address, V v)
{
    std::memcpy(f.At<u8>(address), &v, sizeof v);
}
template <typename V> V Get(Feed &f, DWORD address)
{
    V v;
    std::memcpy(&v, f.At<u8>(address), sizeof v);
    return v;
}
DWORD Field(int b, DWORD field) { return kBuildings + static_cast<DWORD>(b) * 0x118 + field; }

// A stage value: small ones (the game's), and the ends.
s32 Stage(Feed &f)
{
    return Choose(f, {f.Rnd(0, 40), f.Rnd(-40, 40), f.Rnd(0, 63), BySize(f), 0, 1, -1, 0x7fffffff,
                      static_cast<s32>(0x80000000u)});
}

// The number model_workers takes: small ones, any, and the ends.
s32 Number(Feed &f)
{
    return Choose(f, {f.Rnd(0, 200), f.Rnd(0, 200), f.Rnd(-50, 50), f.Rnd(-50, 50), BySize(f), BySize(f),
                      f.Rnd(0, 1) ? 0x7fffffff : static_cast<s32>(0x80000000u)});
}

// The types the methods are called for (their lookup gives a layout): the sanctuary-like ones (0x54 .. 0x62, 0x75)
// and 0x64 .. 0x72; now and then any other, one with 0x62 in its low byte only and one below 0 among them (no layout:
// what reads one faults on both sides, what answers without one does not).
int LaidOutType(Feed &f)
{
    return Choose(f, {f.Rnd(0x54, 0x62), 0x62, 0x62, f.Rnd(0x64, 0x72), f.Rnd(0x64, 0x72), 0x75,
                      Choose(f, {f.Rnd(0, 0xdc), f.Rnd(0, 0xdc), 0x162, f.Rnd(-0x8000, -1)})});
}

// The models' manager's four tables, any values: the lookups only return an entry. (The made-up layouts and their
// counts, in +0x270 and +0x958, are there only for the functions that declare the heap objects, the methods; in the
// exe's own data all four are 0.)
void Lookups(Feed &f)
{
    for (DWORD off : {0x270u, 0x5e4u, 0x958u, 0xcccu}) {
        for (int t = 0; t < kTypesInTables; ++t) {
            Put<s32>(f, kModels + off + static_cast<DWORD>(t) * 4, Choose(f, {f.Rnd(0, 300), BySize(f), 0}));
        }
        f.Commit(kModels + off, kTypesInTables * 4);
    }
}

void Gods(Feed &f)
{
    for (int g = 0; g < kGodsAll; ++g) {
        Put<s32>(f, kGods + static_cast<DWORD>(g) * 52 + 0x14, Choose(f, {f.Rnd(0, 13), f.Rnd(0, 13), f.Rnd(-2, 16), BySize(f)}));
    }
    f.Commit(kGods, 52 * kGodsAll);
    Put<s32>(f, kScienceA, Choose(f, {0, 1, 1, 2}));
    f.Commit(kScienceA, 4);
    Put<s16>(f, kScienceB, static_cast<s16>(Choose(f, {0, 1, 1, 2})));
    f.Commit(kScienceB, 2);
}

// A part of a layout of count parts: inside it mostly; for type 0x62 often one whose entry says 0x7a.
int Part(Feed &f, int type, DWORD layout, u32 count)
{
    if (count == 0 || count > 0x400) {
        return f.Rnd(-1, 3);
    }
    if (type == 0x62 && f.Rnd(0, 1) == 0) {
        std::vector<int> tops;
        for (u32 p = 0; p < count; ++p) {
            if (Get<u32>(f, layout + p * kPartBytes + 8) == 0x7a) {
                tops.push_back(static_cast<int>(p));
            }
        }
        if (!tops.empty()) {
            return tops[static_cast<std::size_t>(f.Rnd(0, static_cast<int>(tops.size()) - 1))];
        }
    }
    return Choose(f, {f.Rnd(0, static_cast<int>(count) - 1), f.Rnd(0, static_cast<int>(count) - 1),
                      static_cast<int>(count), -1});
}

// Bytes of the state as they were, to put back after a comparison.
class Kept {
public:
    explicit Kept(Feed &f) : f_(f) {}
    void Keep(DWORD address, DWORD n)
    {
        at_.push_back({address, {f_.At<u8>(address), f_.At<u8>(address) + n}});
    }
    void Back()
    {
        for (auto i = at_.rbegin(); i != at_.rend(); ++i) {
            std::memcpy(f_.At<u8>(i->address), i->bytes.data(), i->bytes.size());
            f_.Commit(i->address, static_cast<DWORD>(i->bytes.size()));
        }
        at_.clear();
    }

private:
    struct Part {
        DWORD address;
        std::vector<u8> bytes;
    };
    Feed &f_;
    std::vector<Part> at_;
};

// One input of a method: the object's building and that building's fields. own: a layout of the generator's own for
// the type (put back by the caller with the cell's old value, returned in oldCell). kept: gets the bytes of the state
// this changes, as they were.
Input Method(Feed &f, ModelInput w, bool own, DWORD scratch, int *ownType, u32 *oldCell, Kept *kept = nullptr)
{
    Input in;
    const int k = f.Rnd(0, kObjectsAll - 1);
    in.self = kObjects + static_cast<DWORD>(k) * 16;
    const int b = Choose(f, {f.Rnd(1, 40), f.Rnd(1, kBuildingsAll - 1), f.Rnd(1, kBuildingsAll - 1), f.Rnd(0, 3)});
    int type = LaidOutType(f);
    if (own) {
        type = Choose(f, {0x62, 0x62, f.Rnd(0x64, 0x72), f.Rnd(0x54, 0x61)});
    }
    const DWORD cell = kLayoutCells + static_cast<DWORD>(type) * 4; // (read only for a type in the tables)
    int part;
    if (own) {
        for (int p = 0; p < kOwnParts; ++p) {
            const DWORD e = scratch + static_cast<DWORD>(p) * kPartBytes;
            for (DWORD o = 0; o < kPartBytes; o += 4) {
                Put<u32>(f, e + o, f.Bits());
            }
            Put<u32>(f, e + 8, f.Rnd(0, 2) == 0 ? 0x7au : static_cast<u32>(Choose(f, {f.Rnd(0x70, 0x80), BySize(f)})));
            Put<s32>(f, e + 0x10, Stage(f));
        }
        f.Commit(scratch, kOwnParts * kPartBytes);
        *ownType = type;
        *oldCell = Get<u32>(f, cell);
        if (kept) {
            kept->Keep(cell, 4);
        }
        Put<u32>(f, cell, scratch);
        f.Commit(cell, 4);
        part = f.Rnd(0, kOwnParts - 1);
    }
    else {
        const bool inTables = type >= 0 && type < kTypesInTables;
        const DWORD layout = inTables ? Get<u32>(f, cell) : 0;
        const u32 count = inTables ? Get<u32>(f, kPartCounts + static_cast<DWORD>(type) * 4) : 0;
        part = layout ? Part(f, type, layout, count) : 0;
    }
    const s32 tile = Choose(f, {f.Rnd(0, kTiles - 1), f.Rnd(0, kTiles - 1), f.Rnd(0, 300)});
    if (kept) {
        kept->Keep(Field(b, 0), 0x118);
        kept->Keep(kHeights + static_cast<DWORD>(tile), 1);
        kept->Keep(in.self + 4, 4);
    }
    Put<s16>(f, Field(b, 0x10), static_cast<s16>(type));
    Put<s16>(f, Field(b, 0x12), static_cast<s16>(part));
    Put<s32>(f, Field(b, 0x0c), tile);
    Put<u8>(f, Field(b, 0x6c), static_cast<u8>(Choose(f, {0, 1, 2, 3, f.Rnd(0, 255)})));
    Put<u8>(f, Field(b, 0xb5), static_cast<u8>(f.Rnd(0, 255)));
    f.Commit(Field(b, 0), 0x118);
    Put<s8>(f, kHeights + static_cast<DWORD>(tile), static_cast<s8>(Choose(f, {f.Rnd(0, 40), f.Rnd(-128, 127)})));
    f.Commit(kHeights + static_cast<DWORD>(tile), 1);
    Put<u32>(f, in.self + 4, static_cast<u32>(b));
    f.Commit(in.self + 4, 4);
    if (w == kModelWorkers) {
        in.args[0] = Number(f);
    }
    return in;
}

Input Plain(Feed &f, ModelInput w)
{
    Input in;
    in.self = kNoThis;
    switch (w) {
    case kModelLookup:
        in.self = kModels;
        in.args[0] = Choose(f, {f.Rnd(0x50, 0x80), f.Rnd(-5, 0x3ff), BySize(f), 0x53, 0x54, 0x62, 0x63, 0x64, 0x72, 0x73,
                                0x75});
        break;
    case kModelFarm: in.args[0] = Choose(f, {f.Rnd(0, 0x100), f.Rnd(0x1e, 0xda), 0x1e, 0x1f, 0xd9, 0xda, BySize(f), 0x7fffffff,
                                              static_cast<s32>(0x80000000u)}); break;
    case kModelGod: in.self = kGods + static_cast<DWORD>(f.Rnd(0, kGodsAll - 1)) * 52; break;
    default: break;
    }
    return in;
}

bool IsMethod(ModelInput w)
{
    return w == kModelMethod || w == kModelWorkers;
}

} // namespace

namespace {

// One input of a method made by Method and compared; the cell of a layout of the generator's own put back after it.
bool CompareMade(Feed &f, ModelInput w, bool own, DWORD scratch)
{
    int type = 0;
    u32 oldCell = 0;
    const Input in = Method(f, w, own, scratch, &type, &oldCell);
    const bool ok = f.Compare(in);
    if (own) {
        Put<u32>(f, kLayoutCells + static_cast<DWORD>(type) * 4, oldCell);
        f.Commit(kLayoutCells + static_cast<DWORD>(type) * 4, 4);
    }
    return ok;
}

// The state the inputs leave behind: every model object with a building of its own, of a type that has a layout and
// with a part inside it. The game's end values are compared in that state (the tool feeds them after the generator's
// inputs); left as the last random inputs made it, an object could name a building whose layout is not there or whose
// part is past it, and its end values would only fault on both sides.
void LeaveLaidOut(Feed &f)
{
    std::vector<int> types;
    for (int t = 0; t < kTypesInTables; ++t) {
        const u32 count = Get<u32>(f, kPartCounts + static_cast<DWORD>(t) * 4);
        if (Get<u32>(f, kLayoutCells + static_cast<DWORD>(t) * 4) != 0 && count != 0 && count <= 0x400) {
            types.push_back(t);
        }
    }
    if (types.empty()) {
        return;
    }
    for (int k = 0; k < kObjectsAll; ++k) {
        const int b = 1 + k;
        const int type = types[static_cast<std::size_t>(f.Rnd(0, static_cast<int>(types.size()) - 1))];
        const u32 count = Get<u32>(f, kPartCounts + static_cast<DWORD>(type) * 4);
        const s32 tile = f.Rnd(0, kTiles - 1);
        Put<s16>(f, Field(b, 0x10), static_cast<s16>(type));
        Put<s16>(f, Field(b, 0x12), static_cast<s16>(f.Rnd(0, static_cast<int>(count) - 1)));
        Put<s32>(f, Field(b, 0x0c), tile);
        Put<u8>(f, Field(b, 0x6c), static_cast<u8>(f.Rnd(0, 3)));
        f.Commit(Field(b, 0), 0x118);
        const DWORD object = kObjects + static_cast<DWORD>(k) * 16;
        Put<u32>(f, object + 4, static_cast<u32>(b));
        f.Commit(object + 4, 4);
    }
}

} // namespace

void ModelSynthetic(Feed &f, ModelInput w)
{
    const DWORD scratch = IsMethod(w) ? f.Scratch(kOwnParts * kPartBytes) : 0;
    for (int s = 0; s < 12 * f.Scale(); ++s) {
        if (w == kModelLookup) {
            Lookups(f);
        }
        if (w == kModelGod) {
            Gods(f);
        }
        for (int i = 0; i < 600; ++i) {
            if (!IsMethod(w)) {
                if (!f.Compare(Plain(f, w))) {
                    return;
                }
                continue;
            }
            if (!CompareMade(f, w, scratch != 0 && f.Rnd(0, 2) == 0, scratch)) {
                return;
            }
        }
    }
    if (IsMethod(w)) {
        LeaveLaidOut(f);
    }
}

// On a snapshot: the state as it is, but for the model object's building (a building of the city with a laid-out
// type, seven times in eight) for the methods. A city with no such building (every call would read a layout that is not
// there, on both sides) gets one made as in the synthetic states, seven times in eight (a made-up input, not
// the city's). Whatever an input changed is put back after its comparison: the snapshot's state stays as it is.
void ModelReal(Feed &f, ModelInput w)
{
    std::vector<int> laidOut;
    const DWORD scratch = IsMethod(w) ? f.Scratch(kOwnParts * kPartBytes) : 0;
    if (IsMethod(w)) {
        for (int b = 1; b < kBuildingsAll; ++b) {
            const int type = Get<s16>(f, Field(b, 0x10));
            if (Get<u8>(f, Field(b, 0)) != 0 && type >= 0 && type < kTypesInTables &&
                Get<u32>(f, kLayoutCells + static_cast<DWORD>(type) * 4) != 0) {
                laidOut.push_back(b);
            }
        }
    }
    Kept kept(f);
    for (int i = 0; i < 1000 * f.Scale(); ++i) {
        if (IsMethod(w) && laidOut.empty() && f.Rnd(0, 7) != 0) {
            Input in;
            int type = 0;
            u32 oldCell = 0;
            const bool own = scratch != 0 && f.Rnd(0, 1) == 0;
            in = Method(f, w, own, scratch, &type, &oldCell, &kept);
            const bool ok = f.Compare(in);
            kept.Back();
            if (!ok) {
                return;
            }
            continue;
        }
        Input in = Plain(f, w);
        if (IsMethod(w)) {
            in.self = kObjects + static_cast<DWORD>(f.Rnd(0, kObjectsAll - 1)) * 16;
            if (!laidOut.empty() && f.Rnd(0, 7) != 0) {
                kept.Keep(in.self + 4, 4);
                Put<u32>(f, in.self + 4,
                         static_cast<u32>(laidOut[static_cast<std::size_t>(f.Rnd(0, static_cast<int>(laidOut.size()) - 1))]));
                f.Commit(in.self + 4, 4);
            }
            if (w == kModelWorkers) {
                in.args[0] = Number(f);
            }
        }
        const bool ok = f.Compare(in);
        kept.Back();
        if (!ok) {
            return;
        }
    }
}

} // namespace zeus::reimpl::offline
