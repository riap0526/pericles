#include "games/zeus/side_info.h"

#include "games/zeus/limit_tables.h"

#include "core/lang/strings.h"
#include "core/log.h"
#include "core/options/menu_text.h"
#include "games/zeus/keys.h"
#include "games/zeus/site.h"

#include <algorithm>

// Evidence (Zeus.exe 2.1.4.0, SHA256 382bcd28...0a57):
// - Labor: labor_allocate 0x487750 writes the unemployed 0xfe9650, their percentage 0xfe9654 (0 when nobody can work) and
//   the workers needed 0xfe965c; the side panel's Industry page 0x518750 shows the same three.
// - The events: the count 0x9173f0 and the records from 0x9173f4, 0x7c bytes each (the fixed record 140 is not walked).
//   +2 the kind (2: an invasion), +3 the month and +0x14 the year (after the first year 0x902928) it leaves, +0x2c the
//   months it travels, +0x28 the flags (0x20001: no event of its own; 4: over or called off), +0x57 the messages already
//   sent (0x476e20: 1, 2, 4, 8 and 0x10 say how many months; 0x40 is a landing, when the event is over).
// - The months left: 0x472000; under way: 0x471f90 with 0x471f60. The messages go out at the month's end, before the month
//   goes up (sim_day 0x483ccb, 0x483d0c), and the army comes at the end of the month in which 0x472000 is 0: the number the
//   message said is one more than 0x472000 gives from the next day on. So one is added.
// - The enemy's soldiers in the city: 0xfeb084, counted as they come and go (0x4e3420).
// - The gods: 14 records from 0xef5dd8, 0x34 bytes each, in the order of texts 157: +8 the sanctuary's building, there when
//   that building is in use and of the god's kind (0x4e8bf0, 0x4e8b40: 0x54 + the god; Poseidon's large one 0x62 when
//   0x4200f0(0) is true); +0xc the months until the god is willing, with each god's own base (0x4e6040) taken off.
// - A sanctuary is parts placed one after the other: the main one less its +0x12 is the first. 0x53eca0 (which goes through
//   0x53c200 and so writes into the building models) adds up the weights, all above 0, of the stages each part has
//   reached, from 1 to one less than the model's number of stages: 100% is every part at its last stage or past it
//   (buildings +0x58). A part's model and elevation: the layout's table [0xfe5100 + 0x270 + kind x 4], 0x48 bytes a part,
//   +8 and +0x10; the parts' number: 0xfe5100 + 0x958 + kind x 4 (0x53c200, 0x540020). The number of stages is virtual
//   function +8 of the 171 models; its base (0x5358e0) is 0 but for model 0x7a of the kind 0x62.
// - The words for a complete one, 0x4f0130: no priests (buildings +0x40, a word) first; then, sacrificing (+0x32), how
//   willing the god is (0x4f00a0); else +0xa8: waiting for the sacrifice, or without one.
// - The heroes: 8 records from 0xf0e4e8, 0x1c bytes each, in the order of texts 185: +0 the figure, +4 the hall's building,
//   +8 the hero's number, +0xc the game has asked for the hero, +0x12 every condition is met, +0x18 sent for. The Mythology
//   report (0x596fb0, from 0x597405) lists those of this adventure that were asked for, and says how they are only when
//   their hall stands (0x4fa5d0: the building is in use, of the kind 0x7d, its +0x12 the hero); those are listed here.
// - The heroes of the adventure: 0x586c40's three places at 0xffa450, +4 and +0x60; the first two are hostile gods, each with
//   a monster (0x586c90), the third a monster; a monster has its hero (0x586db0).
// - The status: 0x57c630's order of questions. A figure (0xdbd788 + 0x184 x number) is the hero's own when +0xe is 1, +0xa is
//   0x45 and +0xb the hero (0x4fa4a0). +0x132 its event (0x8c: the fixed record 0x91b7c4), +0x38 what it does, +0x82 whom it
//   fights.
namespace zeus::side_info {
namespace {

namespace sr = core::ui::side_rows;
namespace mt = core::options::menu_text;

const Var<int> kUnemployed{0xfe9650}, kUnemployedPercent{0xfe9654}, kWorkersNeeded{0xfe965c};
const Var<int> kEnemySoldiers{0xfeb084};
const Var<int> kEventCount{0x9173f0};
constexpr DWORD kEvents = 0x9173f4, kEventSize = 0x7c;
constexpr int kMostEvents = 140;
const Var<short> kFirstYear{0x902928};
const Var<int> kYear{0x91ec04}, kMonth{0x91ec08};
constexpr unsigned kNotAnEvent = 0x20001, kOver = 4, kSaidMonths = 0x1f;

constexpr DWORD kGods = 0xef5dd8, kGodSize = 0x34;
constexpr int kGodCount = 14, kPoseidon = 1;
constexpr int kFirstSanctuary = 0x54, kLastSanctuary = 0x62, kLargePoseidon = 0x62;
const Var<int> kPoseidonSet{0x6aa4e0};
const Var<short> kAtlantis{0x902bb0};
constexpr DWORD kLayouts = 0xfe5100 + 0x270, kLayoutParts = 0xfe5100 + 0x958, kPartSize = 0x48;
constexpr int kMostParts = 400; // the largest has 197
constexpr int kTextGods = 157; // Zeus_Text.eng: 0 "Zeus" ... 13 "Atlas"
// 0x4e6040, in the gods' order.
constexpr int kWillingBase[kGodCount] = {26, 14, 14, 14, 14, 122, 20, 32, 20, 32, 26, 20, 20, 14};

constexpr DWORD kHeroes = 0xf0e4e8, kHeroSize = 0x1c;
constexpr int kHeroCount = 8;
constexpr int kHall = 0x7d, kHeroFigure = 0x45, kMonsterFigure = 0x44;
constexpr DWORD kSpecialEvent = 0x91b7c4;
constexpr int kSpecialEventNumber = 0x8c, kQuest = 4;
constexpr DWORD kPlaces = 0xffa450;
constexpr int kTextHeroes = 185; // Zeus_Text.eng: 0 "Achilles" ... 7 "Bellerophon"
constexpr int kMonsterOfGod[kGodCount] = {3, 1, 5, 10, 6, 7, 9, 4, 0, 8, 11, 2, 12, 13}; // 0x586c90
constexpr int kMonsterCount = 16;
constexpr int kHeroOfMonster[kMonsterCount] = {1, 4, 1, 3, 5, 4, 5, 2, 2, 0, 3, 0, 6, 7, 6, 7}; // 0x586db0

void Once(bool *said, const char *what, int a, int b)
{
    if (!*said) {
        *said = true;
        core_log("zeus: side extras: not shown: %s (%d, %d)", what, a, b);
    }
}

template <typename T> T Field(const unsigned char *record, int at)
{
    return *reinterpret_cast<const volatile T *>(record + at);
}

// How many records the two tables have now (games/zeus/limit_tables.h).
int BuildingCount()
{
    return static_cast<int>(kBuildingTable.Count());
}
int FigureCount()
{
    return static_cast<int>(kFigureTable.Count());
}

const unsigned char *Building(int id)
{
    return At<unsigned char>(kBuildingTable + id * kBuildingTable.size);
}

// The months until the nearest army the game has told of, as its messages say them (0: none); -1: no such numbers.
int ArmyMonths()
{
    const int count = *kEventCount;
    if (count < 0 || count > kMostEvents) {
        return -1;
    }
    int nearest = 0;
    for (int i = 0; i < count; ++i) {
        const unsigned char *e = At<unsigned char>(kEvents + i * kEventSize);
        if (Field<unsigned char>(e, 2) != 2 || (Field<unsigned>(e, 0x28) & (kNotAnEvent | kOver)) != 0 ||
            (Field<unsigned char>(e, 0x57) & kSaidMonths) == 0) {
            continue;
        }
        const int travels = Field<short>(e, 0x2c);
        const int gone = (*kYear - *kFirstYear - Field<short>(e, 0x14)) * 12 + *kMonth - Field<unsigned char>(e, 3);
        if (gone < 0 || gone > travels) {
            continue;
        }
        const int months = travels - gone + 1;
        nearest = nearest == 0 ? months : std::min(nearest, months);
    }
    return nearest;
}

// The number of stages of a part's model (virtual function +8 with the base of 0x5358e0).
int Stages(int model, int elevation, int kind)
{
    const int base = kind == kLargePoseidon && model == 0x7a ? (elevation - 1) / 2 * 4 : 0;
    if (model == 123 || model >= 1000) {
        return 1;
    }
    if (model == 0 || model == 1 || model == 110 || model == 151 || model == 158 || model == 159) {
        return base + 4;
    }
    if (model >= 3 && model <= 6) {
        return base + 1;
    }
    if ((model >= 61 && model <= 108) || (model >= 124 && model <= 132) || (model >= 145 && model <= 148)) {
        return base + 3;
    }
    return base + 2;
}

// Whether every part of the sanctuary that main is a part of has reached its last stage; -1: no such sanctuary.
int Complete(int main)
{
    const unsigned char *b = Building(main);
    const int kind = Field<short>(b, 0x10), first = main - Field<short>(b, 0x12);
    const int parts = *At<int>(kLayoutParts + kind * 4);
    if (parts < 1 || parts > kMostParts || first < 1 || first + parts > BuildingCount()) {
        return -1;
    }
    for (int i = first; i < first + parts; ++i) {
        const unsigned char *p = Building(i);
        const int of = Field<short>(p, 0x10), k = Field<short>(p, 0x12);
        if (of < kFirstSanctuary || of > kLastSanctuary || k < 0 || k >= *At<int>(kLayoutParts + of * 4)) {
            continue; // as 0x53c200: a part without a model counts for nothing
        }
        const auto *layout = *At<const unsigned char *>(kLayouts + of * 4);
        if (!layout) {
            return -1;
        }
        const unsigned char *part = layout + k * kPartSize;
        if (Field<int>(p, 0x58) < Stages(Field<int>(part, 8), Field<int>(part, 0x10), of) - 1) {
            return 0;
        }
    }
    return 1;
}

const core::lang::Str &Willing(int months) // 0x4f00a0
{
    return months > 36   ? mt::kSideJustBlessed
           : months > 24 ? mt::kSideWithOthers
           : months > 12 ? mt::kSideTooBusy
           : months > 6  ? mt::kSideNotYet
           : months > 3  ? mt::kSideFinishingUp
           : months > 0  ? mt::kSideAlmostReady
                         : mt::kSideWillHelp;
}

// False: something there makes no sense; the block is left out.
bool Sanctuaries(sr::Block *out)
{
    static bool said = false;
    for (int g = 0; g < kGodCount; ++g) {
        const unsigned char *god = At<unsigned char>(kGods + g * kGodSize);
        const int main = Field<int>(god, 8);
        if (main == 0) {
            continue;
        }
        if (main < 0 || main >= BuildingCount()) {
            Once(&said, "the gods: no such building for a sanctuary", g, main);
            return false;
        }
        const unsigned char *b = Building(main);
        const bool large = g == kPoseidon && *kPoseidonSet == 1 && *kAtlantis == 1;
        const int kind = large ? kLargePoseidon : kFirstSanctuary + g;
        if (Field<short>(b, 0x10) != kind || Field<unsigned char>(b, 0) == 0) {
            continue;
        }
        const int complete = Complete(main);
        const std::string name = keys::Words(kTextGods, g);
        if (complete < 0 || name.empty()) {
            Once(&said, "the gods: no parts or no text for a sanctuary", g, main);
            return false;
        }
        const core::lang::Str &word = complete == 0                        ? mt::kSideBeingBuilt
                           : Field<short>(b, 0x40) <= 0         ? mt::kSideNeedsPriests
                           : Field<unsigned char>(b, 0x32) != 0 ? Willing(Field<int>(god, 0xc) - kWillingBase[g])
                           : Field<unsigned char>(b, 0xa8) != 0 ? mt::kSideAwaitingSacrifice
                                                                : mt::kSideNeedsSacrifice;
        out->rows.push_back(sr::Named(name, word));
    }
    out->title = core::lang::Tr(mt::kSideGods);
    out->englishTitle = mt::kSideGods.english;
    return true;
}

bool InAdventure(int hero)
{
    const int *places = At<int>(kPlaces);
    for (int i = 0; i < 3; ++i) {
        int monster = i < 2 ? places[i] : places[0x60 / 4];
        if (i < 2) {
            monster = monster >= 0 && monster < kGodCount ? kMonsterOfGod[monster] : -1;
        }
        if (monster >= 0 && monster < kMonsterCount && kHeroOfMonster[monster] == hero) {
            return true;
        }
    }
    return false;
}

const unsigned char *Figure(int number)
{
    return At<unsigned char>(kFigureTable + number * kFigureTable.size);
}

const core::lang::Str &HeroStatus(const unsigned char *record, int hero) // 0x57c630
{
    const int number = Field<int>(record, 0);
    const unsigned char *f = number != 0 ? Figure(number) : nullptr;
    if (!f || Field<unsigned char>(f, 0xa) != kHeroFigure || Field<unsigned char>(f, 0xb) != hero || Field<unsigned char>(f, 0xe) != 1) {
        return Field<unsigned char>(record, 0x18) != 0   ? mt::kSideTraveling
               : Field<unsigned char>(record, 0x12) != 0 ? mt::kSideCanCome
                                                         : mt::kSideNotReady;
    }
    const int event = Field<short>(f, 0x132);
    if (event >= 0) {
        if (event != kSpecialEventNumber && event >= std::min(static_cast<int>(*kEventCount), kMostEvents)) {
            return mt::kSideInCity;
        }
        const unsigned char *e = At<unsigned char>(event == kSpecialEventNumber ? kSpecialEvent : kEvents + event * kEventSize);
        return Field<unsigned char>(e, 2) == kQuest ? mt::kSideOnQuest : mt::kSideAtWar;
    }
    const int does = Field<unsigned char>(f, 0x38);
    const int other = Field<short>(f, 0x82);
    if (does == 5 && other >= 0 && other < FigureCount() && Field<unsigned char>(Figure(other), 0xa) == kMonsterFigure) {
        return mt::kSideFighting;
    }
    return does == 6 || does == 7 ? mt::kSideResting : mt::kSideInCity;
}

// False: something there makes no sense; the block is left out.
bool Heroes(sr::Block *out)
{
    static bool said = false;
    for (int h = 0; h < kHeroCount; ++h) {
        const unsigned char *record = At<unsigned char>(kHeroes + h * kHeroSize);
        if (Field<unsigned char>(record, 0xc) == 0 || !InAdventure(h)) {
            continue;
        }
        const int hall = Field<int>(record, 4), number = Field<int>(record, 0);
        if (hall == 0) {
            continue;
        }
        if (hall < 0 || hall >= BuildingCount() || number < 0 || number >= FigureCount()) {
            Once(&said, "the heroes: no such building or figure", hall, number);
            return false;
        }
        const unsigned char *b = Building(hall);
        if (Field<short>(b, 0x10) != kHall || Field<short>(b, 0x12) != h || Field<unsigned char>(b, 0) == 0) {
            continue;
        }
        const std::string name = keys::Words(kTextHeroes, h);
        if (name.empty()) {
            Once(&said, "the heroes: no text for a hero", h, 0);
            return false;
        }
        out->rows.push_back(sr::Named(name, HeroStatus(record, h)));
    }
    out->title = core::lang::Tr(mt::kSideHeroes);
    out->englishTitle = mt::kSideHeroes.english;
    return true;
}

} // namespace

void Read(sr::Data *out)
{
    static bool saidLabor = false, saidArmy = false;
    if (!sr::Unemployed(*kUnemployed, *kUnemployedPercent, *kWorkersNeeded, &out->unemployed)) {
        Once(&saidLabor, "the unemployed: not numbers the game uses", *kUnemployed, *kUnemployedPercent);
    }
    const int months = ArmyMonths();
    if (!sr::Army(*kEnemySoldiers, months, &out->army)) {
        Once(&saidArmy, "the enemy's army: not numbers the game uses", *kEnemySoldiers, months);
    }
    sr::Block gods;
    if (Sanctuaries(&gods) && !gods.rows.empty()) {
        out->blocks.push_back(std::move(gods));
    }
    sr::Block heroes;
    if (Heroes(&heroes) && !heroes.rows.empty()) {
        out->blocks.push_back(std::move(heroes));
    }
}

} // namespace zeus::side_info
