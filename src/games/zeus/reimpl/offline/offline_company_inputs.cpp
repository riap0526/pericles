// The offline comparison's inputs for the companies made and taken away (offline_company_inputs.h).
// Zeus.exe 2.1.4.0, SHA-256 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57.
//
// A company's building is one of the table's, or -1: an enemy's has that, and 0x4de980 then writes a word before the
// building table. In the larger layout that word lies between two tables that moved, which the declared memory cannot
// say: there such an input is given out of the domain (the two sides are compared all the same, byte for byte).
//
// Of what a deleted figure's kind leads to, only a standard's (0xe) is made with care; the others are there because
// 0x4de980 does not look at whose the number in the company's record is by now.
#include "games/zeus/reimpl/offline/offline_company_inputs.h"

#include "games/zeus/reimpl/offline/offline_monument_inputs.h"
#include "games/zeus/reimpl/offline/offline_people_state.h"

namespace zeus::reimpl::offline {

namespace {

using namespace people;

constexpr DWORD kSelected = 0x7818e4, kSelectedCount = 0x782884; // 20 dwords (and the one after them, read); a dword
constexpr DWORD kAllCompanies = 0xfeb43c, kCounts = 0xfeb4f4, kKindCounts = 0xfeb538, kOther = 0xfe6a74;
constexpr int kForBuildings = 20, kInUse = 34, kStandard = 0xe;

void Counts(State &s)
{
    s.Noise(kAllCompanies, 16);
    s.Noise(kCounts, 4);
    s.Noise(kKindCounts, 12);
    s.Long(kOther, s.feed().Rnd(-5, 40));
}

// The companies 1 .. 34: in use or not, with members among the case's figures.
void Companies(State &s, int freeOne)
{
    Feed &f = s.feed();
    for (int n = 1; n <= kInUse; ++n) {
        s.Noise(Company(n, 0), ::zeus::kArmyTable.size);
        const bool used = n <= kForBuildings && freeOne > 0 ? n < freeOne || (n > freeOne && OneIn(f, 2)) : true;
        s.Byte(Company(n, 0), used ? Choose(f, {1, 1, 1, 0xff}) : 0);
        s.Word(Company(n, 4), Choose(f, {0xb, 0xc, 0xd, 3}));
        s.Word(Company(n, 6), n > kForBuildings ? -1 : f.Rnd(1, kGameBuildings - 1));
        s.Word(Company(n, 0x5e), Choose(f, {0, -1, 3}));
        s.Byte(Company(n, 0x90), f.Rnd(0, 1));
        for (DWORD k = 0; k < 8; ++k) {
            const int member = OneIn(f, 2) ? 0 : f.Rnd(1, kCaseFigures);
            s.Word(Company(n, 8 + k * 2), member);
            if (member != 0) {
                s.Byte(Figure(member, 0xe), f.Rnd(0, 2));
                s.Word(Figure(member, 0x14), f.Rnd(1, 100));
                s.Word(Figure(member, 0x16), f.Rnd(1, 100));
            }
        }
    }
}

bool CreateCase(Feed &f, PalaceMaker &palace)
{
    State s(f, true);
    const int first = f.Rnd(100, kGameBuildings - 1 - PalaceMaker::kParts);
    palace.Make(first);
    const int freeOne = OneIn(f, 5) ? 21 : OneIn(f, 6) ? 20 : OneIn(f, 6) ? 1 : f.Rnd(1, 20);
    Companies(s, freeOne);
    Counts(s);
    Input in;
    in.args[0] = OneIn(f, 3) ? f.Rnd(1, kGameBuildings - 1) : first;
    in.args[1] = Choose(f, {0xb, 0xc, 0xd, 0xb, 0x5a000c, -3});
    s.Byte(Building(in.args[0], 1), f.Rnd(0, 8));
    s.Word(Building(in.args[0], 6), f.Rnd(1, 60));
    s.Word(Building(in.args[0], 8), f.Rnd(1, 60));
    s.Noise(kFoundTile, 8);
    Random(s);
    in.asItIs = AnyFreeNumbers(s, 1);
    const bool on = f.Compare(in);
    s.Back();
    palace.Back();
    return on;
}

void Creates(Feed &f, int count)
{
    PalaceMaker palace(f, !f.Snapshot());
    if (!palace.Room()) {
        return; // (the run then says that it compared nothing)
    }
    if (f.Snapshot()) { // the city's own palace, for each kind
        for (const int kind : {0xb, 0xc, 0xd}) {
            State s(f, true);
            Random(s);
            Input in;
            in.args[0] = std::max(1, Get<s32>(f, 0xfe91e8));
            in.args[1] = kind;
            const bool on = f.Compare(in);
            s.Back();
            if (!on) {
                return;
            }
        }
    }
    for (int i = 0; i < count * f.Scale(); ++i) {
        if (!CreateCase(f, palace)) {
            return;
        }
    }
}

bool RemoveCase(Feed &f)
{
    State s(f, true);
    Companies(s, 0);
    Counts(s);
    const int n = OneIn(f, 12) ? Choose(f, {0, -1, -100}) : OneIn(f, 3) ? f.Rnd(1, 2) : f.Rnd(1, kInUse);
    Input in;
    in.args[0] = n;
    if (n > 0) {
        const int building = OneIn(f, 3) ? -1 : f.Rnd(0, kGameBuildings - 1);
        s.Byte(Company(n, 0), Choose(f, {1, 1, 1, 1, 0xff, 0}));
        s.Word(Company(n, 6), building);
        s.Word(Building(building, 0x50), f.Rnd(1, 30000));
        in.inDomain = !(Larger() && building < 0);
        const int standard = OneIn(f, 4) ? 0 : f.Rnd(1, kCaseFigures);
        s.Word(Company(n, 0x40), standard);
        if (standard != 0) {
            const int kind = OneIn(f, 4) ? f.Rnd(1, 0x4e) : kStandard;
            const int tile = f.Rnd(0, kTiles - 1);
            s.Zero(Figure(standard, 0), ::zeus::kFigureTable.size);
            s.Byte(Figure(standard, 0xa), kind);
            // What the deleting of some kinds picks a record by: a hero's, a city's of the world, a company's.
            s.Byte(Figure(standard, 0xb), f.Rnd(0, 7));
            s.Byte(Figure(standard, 0x6e), f.Rnd(0, 21));
            s.Byte(Figure(standard, 0x92), OneIn(f, 2) ? 0 : f.Rnd(1, 30));
            s.Byte(Figure(standard, 0xe), Choose(f, {1, 1, 1, 2, 0}));
            s.Long(Figure(standard, 0x20), tile);
            s.Word(Figure(standard, 0x5a), f.Rnd(1, kGameBuildings - 1));
            s.Word(Figure(standard, 0x60), OneIn(f, 3) ? f.Rnd(1, kInUse) : n);
            s.Byte(Figure(standard, 0x62), f.Rnd(0, 7));
            s.Long(Figure(standard, 0x10c), OneIn(f, 4) ? 0x12 : 0);
            s.Word(kTileFigures + static_cast<DWORD>(tile) * 2, OneIn(f, 4) ? 0 : standard);
            s.Long(kHighestFigure, OneIn(f, 2) ? standard : f.Rnd(standard, kGameFigures - 1));
        }
        s.Byte(Company(n, 0x92), f.Rnd(0, 2));
        // The list of the selected ones: the company at any place of it, past its end or nowhere.
        const int at = f.Rnd(0, 23);
        for (int k = 0; k < 21; ++k) {
            s.Long(kSelected + static_cast<DWORD>(k) * 4, k == at ? n : k < 12 ? 100 + k : 0);
        }
        s.Long(kSelectedCount, f.Rnd(0, 20));
    }
    FreeNumbers(s, {1500, 1501}, RingHead(f));
    const bool on = f.Compare(in);
    s.Back();
    return on;
}

} // namespace

void CompanyCreateSynthetic(Feed &f) { Creates(f, 500); }
void CompanyCreateReal(Feed &f) { Creates(f, 100); }

void CompanyRemoveSynthetic(Feed &f)
{
    for (int i = 0; i < 800 * f.Scale(); ++i) {
        if (!RemoveCase(f)) {
            return;
        }
    }
}

void CompanyRemoveReal(Feed &f)
{
    for (int n = 1; n < kCompanies; ++n) { // the ones there are
        Input in;
        in.args[0] = n;
        if (!f.Compare(in)) {
            return;
        }
    }
    for (int i = 0; i < 150 * f.Scale(); ++i) {
        if (!RemoveCase(f)) {
            return;
        }
    }
}

} // namespace zeus::reimpl::offline
