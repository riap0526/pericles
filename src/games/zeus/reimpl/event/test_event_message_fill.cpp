// Offline test of games/zeus/reimpl/event/event_message_fill (0x4745e0, 0x5bad20, 0x4e6780), against what the
// disassembly of Zeus.exe 2.1.4.0 says they do, on a copy of the game's address range with fake callees (no game, no
// DLL). The test places its data at addresses it writes as literals, not the implementation's constants.
//
// The callees are fakes that record their arguments, write some of what the real ones may write and answer with amounts
// around every limit (all four are looked at as a whole eax). Now and then a fake also changes a field of the record
// that the original reads again after the call. The real ones never do that; it only tells a value read again from one
// that was kept. The cases by hand have the texts, the states and the calls as literals; the random ones run
// against a second model: eax, all of the copy's memory, the calls, only the bytes named written, every branch mark
// reached. This checks our code against our reading of the original; that it is the same as the original is shown by
// the comparison with the exe's own code and in the game.
#include "games/zeus/reimpl/building/test_state_harness.h"
#include "games/zeus/reimpl/event/event_message_fill.h"

namespace {

using namespace state_test;
namespace zr = zeus::reimpl;

constexpr u32 kLitEvents = 0x9173f4, kLitEventSize = 0x7c, kLitLastEvent = 0x91bc20; // 150 of them
constexpr u32 kLitGods = 0xef5dd8, kLitGodSize = 0x34, kLitLastGod = 0xef607c;       // 14 of them
constexpr u32 kLitMessage = 0x700010; // a place nothing else uses, for a message on the caller's stack
constexpr u32 kLitListed = 0xfd3848, kLitListedSize = 0x3c, kLitListedCount = 1000; // the ones in the city's list
constexpr u32 kLitList = 0x10dfe3c; // the list's count, then its 36 entries
constexpr u32 kLitStates = 0x1607ec4, kLitStateSize = 0x60;
constexpr u32 kLitRoomFn = 0x488a60, kLitAddFn = 0x489230, kLitAny3cFn = 0x460e30, kLitAny18Fn = 0x460f10;

enum { kFill, kDrop, kDeliver };

// The goods' states lie past the end of the harness's copy: the block goes on up to there, and the calls that use them
// compare that part themselves.
constexpr u32 kFarLow = 0x1607000, kFarHigh = 0x1609000;

u8 *Far(u32 address)
{
    if (address < kFarLow || address >= kFarHigh) {
        std::printf("FAIL the test touched 0x%08x, outside the goods' states\n", static_cast<unsigned>(address));
        std::exit(1);
    }
    return g_memory + (address - kLow);
}
u32 StateOf(int good)
{
    u32 v;
    std::memcpy(&v, Far(kLitStates + static_cast<u32>(good) * kLitStateSize), 4);
    return v;
}
void SetStateOf(int good, u32 v)
{
    std::memcpy(Far(kLitStates + static_cast<u32>(good) * kLitStateSize), &v, 4);
}
std::vector<u8> FarBytes()
{
    return {Far(kFarLow), Far(kFarLow) + (kFarHigh - kFarLow)};
}
void BeginWithFar(std::size_t functions)
{
    g_memory = static_cast<u8 *>(
        VirtualAlloc(nullptr, kFarHigh - kLow, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE));
    if (!g_memory) {
        std::printf("FAIL no memory for the copy of the game's range\n");
        std::exit(1);
    }
    core::site::g_imageShift = reinterpret_cast<DWORD>(g_memory) - kLow;
    g_marks.assign(functions, {});
}

// --- the callees; what they answer and what they change

u32 g_event = kLitEvents, g_god = kLitGods, g_message = kLitMessage;
int g_room = 0;
int g_newEventState = -1; // the event's state after the call; -1: left alone
u32 g_any3c = 0, g_any18 = 0;
int g_newGoodState = -1;
int g_stored[8] = {};      // how the n-th call of a case answers
bool g_godChanges[8] = {}; // and whether it changes the god's amounts

int __cdecl FakeRoom(int good)
{
    Record(kLitRoomFn, 0, static_cast<u32>(good));
    Wr<u32>(0x91ea0c, Hash(static_cast<u32>(good), 1)); // the dword its registration names
    if (g_newEventState >= 0) {
        Wr<u16>(g_event + 0x30, static_cast<u16>(g_newEventState));
    }
    return g_room;
}
int AnyCity(u32 who, int good, int flag, u32 answer)
{
    Record(who, 0, static_cast<u32>(good), static_cast<u32>(flag));
    if (g_newGoodState >= 0) {
        SetStateOf(good, static_cast<u32>(g_newGoodState));
    }
    return static_cast<int>(answer);
}
int __cdecl FakeAny3c(int good, int flag)
{
    return AnyCity(kLitAny3cFn, good, flag, g_any3c);
}
int __cdecl FakeAny18(int good, int flag)
{
    return AnyCity(kLitAny18Fn, good, flag, g_any18);
}
int __cdecl FakeAdd(int good, int amount, int takersFirst, int countOnly)
{
    Record(kLitAddFn, 0, static_cast<u32>(good), static_cast<u32>(amount), static_cast<u32>(takersFirst),
           static_cast<u32>(countOnly));
    const u32 h = Hash(static_cast<u32>(good), static_cast<u32>(amount));
    // A space's good and loads, the pools of a storage of its own kind, the two ledgers, the tiles' image cache; the
    // first or the last record of each.
    const bool last = (h & 1) != 0;
    const u32 space = last ? 0x92e658 + 3999 * 0x118 : 0x92e658;
    Wr<u16>(space + 0x12, static_cast<u16>(h));
    Wr<u16>(space + 0x3c, static_cast<u16>(h >> 7));
    Wr<u16>(space + (last ? 0x66 : 0x56), static_cast<u16>(h >> 3));
    Wr<u32>(last ? 0xfe98d0 : 0xfe9844, h * 3);
    Wr<u32>(last ? 0xfeb3c8 : 0xfeb2ac, h * 5);
    Wr<u32>(last ? 0xd7fc04 : 0xd4cfc8, h * 7);
    const std::size_t n = (g_made.size() - 1) % 8;
    if (g_godChanges[n]) {
        Wr<s32>(g_god + 0x28, static_cast<s32>(h % 41) - 8);
        Wr<s32>(g_god + 0x2c, static_cast<s32>(h % 37) - 8);
    }
    switch (g_stored[n]) {
    case 0: return 0;
    case 1: return amount;
    case 2: return amount / 2;
    case 3: return amount - 1;
    case 4: return amount + 1;
    case 5: return -7;
    default: return static_cast<int>(h);
    }
}

// --- the models

// The texts by how much there is room for and by the sort of event: the kind 0x17 with its flag, the kind 0x1d, the
// kind 0x20 without its flag, the kind 0x20 with it, any other.
enum { kAllOf17, kAll, kHalfLate, kHalf, kLessLate, kLess };
struct Answer {
    u16 texts[5], choices;
};
constexpr Answer kAnswers[6] = {
    {{0x2b6, 0x298, 0x27a, 0xbaa, 0x25c}, 5}, {{0x2b5, 0x297, 0x279, 0xba9, 0x25b}, 5},
    {{0x2b9, 0x29b, 0x27d, 0xbad, 0x25f}, 5}, {{0x2b7, 0x299, 0x27b, 0xbab, 0x25d}, 7},
    {{0x2ba, 0x29c, 0x27e, 0xbae, 0x260}, 0}, {{0x2b8, 0x29a, 0x27c, 0xbac, 0x25e}, 3},
};

int ModelFill(u32 message, u32 eax)
{
    const u32 e = g_event;
    const u16 before = Rd<u16>(e + 0x30);
    if (before == 6 || before == 7 || before == 8 || before == 10) {
        Wr<u16>(message + 0x16, 0);
        return static_cast<int>(eax);
    }
    const int good = Rd<s16>(e + 4), amount = Rd<s16>(e + 0x0c);
    if (good == 0x18) {
        Wr<u16>(message, 0x463);
        Wr<u16>(message + 2, 0x462);
        Wr<u16>(message + 0x10, 0x464);
        Wr<u16>(message + 0x16, 5);
        return static_cast<int>(message);
    }
    const u8 kind = Rd<u8>(e + 2);
    const u32 flags = Rd<u32>(e + 0x28);
    const int sort = kind == 0x17 && (flags & 0x10) ? 0
                     : kind == 0x1d                 ? 1
                     : kind == 0x20                 ? ((flags & 0x4000) ? 3 : 2)
                                                    : 4;
    const int room = good == 0x17 ? amount : FakeRoom(good) / (good == 0x13 ? 400 : 100);
    if (sort == 1 && Rd<u16>(e + 0x30) <= 3) {
        Wr<u16>(e + 0x30, 4);
    }
    const bool late = sort == 1 || before == 4 || before == 5;
    const int half = sort == 1 ? 1 : (amount + 1) / 2;
    const int row = amount <= room ? (good == 0x17 ? kAllOf17 : kAll)
                    : half <= room ? (late ? kHalfLate : kHalf)
                                   : (late ? kLessLate : kLess);
    const u16 choices = kAnswers[row].choices;
    Wr<u16>(message, kAnswers[row].texts[sort]);
    Wr<u16>(message + 0x16, choices);
    const u16 state = Rd<u16>(e + 0x30);
    if (state <= 1) {
        const u16 next = choices ? 1 : 2;
        Wr<u16>(e + 0x30, next);
        return next;
    }
    if (state <= 3) {
        Wr<u16>(e + 0x30, choices ? 3 : 4);
    }
    else if (state <= 5) {
        Wr<u16>(e + 0x30, choices ? 5 : 8);
        return static_cast<int>(e);
    }
    return static_cast<int>(message + 0x16);
}

int ModelDrop(int good)
{
    u32 eax = StateOf(good);
    for (const u32 state : {5u, 7u}) {
        if (StateOf(good) != state) {
            continue;
        }
        eax = static_cast<u32>(state == 5 ? FakeAny3c(good, 0) : FakeAny18(good, 0));
        if (eax == 0) {
            SetStateOf(good, 9);
            return 1;
        }
    }
    return static_cast<int>(AlIn(eax, 0));
}

int ModelDeliver(u32 eax)
{
    const u32 g = g_god;
    const auto amount = [g] { return Rd<s32>(g + 0x28); };
    const auto add = [&](int good) {
        const int stored = FakeAdd(good, amount(), 0, 0);
        Wr<u32>(g + 0x28, Rd<u32>(g + 0x28) - static_cast<u32>(stored));
    };
    const u8 pending = Rd<u8>(g + 0x30);
    if (!pending) {
        return static_cast<int>(AlIn(eax, 0));
    }
    const bool any = amount() > 0 || Rd<s32>(g + 0x2c) > 0;
    const int entries = Rd<s32>(kLitList);
    const auto entry = [](int k) { return Rd<s32>(kLitList + 4 + 4 * static_cast<u32>(k)); };
    if (any) {
        switch (Rd<s32>(g + 0x14)) {
        case 1:
            for (const int good : {1, 2}) {
                bool listed = false;
                for (int k = 0; k < entries; ++k) {
                    listed = listed || entry(k) == good;
                }
                if (listed && amount() > 0) {
                    add(good);
                }
            }
            break;
        case 2:
            for (int k = 0; k < entries; ++k) {
                const int good = entry(k);
                if (good >= 5 && good <= 7) {
                    add(good);
                }
                if (amount() <= 0) {
                    break;
                }
            }
            break;
        case 4: FakeAdd(3, amount(), 0, 0); break;
        case 8:
            FakeAdd(0x14, amount(), 0, 0);
            FakeAdd(0xd, Rd<s32>(g + 0x2c), 0, 0);
            break;
        case 10: FakeAdd(0x15, amount(), 0, 0); break;
        default: break;
        }
    }
    Wr<u32>(g + 0x28, 0);
    Wr<u32>(g + 0x2c, 0);
    Wr<u8>(g + 0x30, 0);
    return any ? 0 : static_cast<int>(AlIn(eax, pending));
}

// --- one call each

bool FillMessage(const char *what = nullptr, const u32 *want = nullptr)
{
    const u32 m = g_message;
    std::vector<ri::Region> buffers;
    if (m == kLitMessage) { // the ones in the list have to be declared
        buffers = {{m, 4}, {m + 0x10, 2}, {m + 0x16, 2}};
    }
    return Compare(kFill, [] { return zr::EventMessageFill(Self(g_event), Self(g_message)); },
                   [](u32 eax) { return ModelFill(g_message, eax); }, what, want, buffers);
}
bool Drop(int good, const char *what = nullptr, const u32 *want = nullptr)
{
    const std::vector<u8> before = FarBytes();
    std::vector<u8> model;
    bool ok = Compare(kDrop, [=] { return zr::ResourceTradeStateDrop(good); },
                      [&](u32) {
                          const int v = ModelDrop(good);
                          model = FarBytes();
                          std::memcpy(Far(kFarLow), before.data(), before.size());
                          return v;
                      },
                      what, want);
    const std::vector<u8> after = FarBytes();
    bool same = after == model;
    for (u32 k = 0; same && k < after.size(); ++k) {
        same = after[k] == before[k] || Declared(g_functions[kDrop], kFarLow + k, {});
    }
    if (!same) {
        ++g_wrong;
        ok = false;
    }
    if (what || (!same && g_wrong <= 10)) {
        Check(same, "trade_state_drop: the goods' states as the model leaves them, only the declared bytes written");
    }
    return ok;
}
bool Deliver(const char *what = nullptr, const u32 *want = nullptr)
{
    return Compare(kDeliver, [] { return zr::GodDeliverPendingGoods(Self(g_god)); },
                   [](u32 eax) { return ModelDeliver(eax); }, what, want);
}

// --- the cases by hand

void Quiet()
{
    g_newEventState = g_newGoodState = -1;
    std::fill(std::begin(g_stored), std::end(g_stored), 0);
    std::fill(std::begin(g_godChanges), std::end(g_godChanges), false);
}

struct FillCase {
    const char *what;
    u32 event;
    int state, kind;
    u32 flags;
    int good, amount, room;
    u32 eax; // 0: the caller's, checked against the model alone
    int text, choices, after;
};
constexpr u32 kEaxOwn = 0;
constexpr FillCase kFillCases[] = {
    {"room for all, the limit itself", kLitEvents, 0, 1, 0, 5, 8, 800, 1, 0x25b, 5, 1},
    {"one short of all", kLitEvents, 1, 1, 0, 5, 8, 799, 1, 0x25d, 7, 1},
    {"room for half, the limit itself (an odd amount rounded up)", kLitEvents, 2, 1, 0, 5, 7, 400, kLitMessage + 0x16,
     0x25d, 7, 3},
    {"one short of half", kLitEvents, 3, 1, 0, 5, 7, 399, kLitMessage + 0x16, 0x25e, 3, 3},
    {"the good 0x13 is counted by 400", kLitEvents, 0, 1, 0, 0x13, 2, 800, 1, 0x25b, 5, 1},
    {"the good 0x13, one short", kLitEvents, 0, 1, 0, 0x13, 2, 799, 1, 0x25d, 7, 1},
    {"less than 100 below 0 is 0", kLitEvents, 0, 1, 0, 5, 0, -99, 1, 0x25b, 5, 1},
    {"the good 0x17 asks nobody", kLitLastEvent, 4, 1, 0, 0x17, 32767, -1, kLitLastEvent, 0x25c, 5, 5},
    {"late, for half", kLitLastEvent, 5, 0x17, 0x10, 5, 8, 400, kLitLastEvent, 0x2b9, 5, 5},
    {"late, for less: nothing to choose, the event is over", kLitLastEvent, 4, 0x17, 0x10, 5, 8, 399, kLitLastEvent,
     0x2ba, 0, 8},
    {"the kind 0x17 without its flag", kLitEvents, 0, 0x17, 0xffffffef, 5, 8, 800, 1, 0x25b, 5, 1},
    {"the kind 0x1d: half of it is 1, it is late, a state 2 goes to 4 and on", kLitEvents, 2, 0x1d, 0, 5, 50, 100,
     kLitEvents, 0x29b, 5, 5},
    {"the kind 0x1d without room for 1", kLitEvents, 0, 0x1d, 0, 5, 50, 99, kLitEvents, 0x29c, 0, 8},
    {"the kind 0x1d in a state past 3 keeps it", kLitEvents, 9, 0x1d, 0, 5, 1, 100, kLitMessage + 0x16, 0x297, 5, 9},
    {"the kind 0x20 without its flag", kLitEvents, 0, 0x20, 0xffffbfff, 5, 8, 800, 1, 0x279, 5, 1},
    {"the kind 0x20 with its flag", kLitEvents, 0, 0x20, 0x4000, 5, 8, 800, 1, 0xba9, 5, 1},
    {"the state 6 only clears the choices", kLitEvents, 6, 1, 0, 0x18, 8, 800, kEaxOwn, 0x1111, 0, 6},
    {"the state 7", kLitEvents, 7, 1, 0, 5, 8, 800, kEaxOwn, 0x1111, 0, 7},
    {"the state 8", kLitEvents, 8, 1, 0, 5, 8, 800, kEaxOwn, 0x1111, 0, 8},
    {"the state 0xa", kLitEvents, 10, 1, 0, 5, 8, 800, kEaxOwn, 0x1111, 0, 10},
    {"the state 0xb is not over and stays", kLitEvents, 11, 1, 0, 5, 8, 800, kLitMessage + 0x16, 0x25b, 5, 11},
    {"the good 0x18 leaves the state alone", kLitEvents, 0, 0x1d, 0, 0x18, 8, 800, kLitMessage, 0x463, 5, 0},
};

void SetEvent(int state, int kind, u32 flags, int good, int amount)
{
    Wr<u16>(g_event + 0x30, static_cast<u16>(state));
    Wr<u8>(g_event + 2, static_cast<u8>(kind));
    Wr<u32>(g_event + 0x28, flags);
    Wr<s16>(g_event + 4, static_cast<s16>(good));
    Wr<s16>(g_event + 0x0c, static_cast<s16>(amount));
}

void HandFill()
{
    Quiet();
    // The first and the last message of the city's list: the good 0x18 writes all four words, room for all the third.
    for (const u32 at : {0xfd3848u, 0xfe226cu}) {
        g_message = at;
        g_event = kLitEvents;
        std::memset(Mem(at), 0x11, 0x3c);
        SetEvent(0, 0x1d, 0, 0x18, 8);
        u32 want = at;
        FillMessage("a message of the list, the good 0x18", &want);
        Check(Rd<u16>(at) == 0x463 && Rd<u16>(at + 2) == 0x462 && Rd<u16>(at + 0x10) == 0x464 &&
                  Rd<u16>(at + 0x16) == 5 && Rd<u16>(at + 4) == 0x1111 && Rd<u16>(at + 0x12) == 0x1111 &&
                  Rd<u16>(at + 0x18) == 0x1111,
              "its four words and no other");
    }
    g_message = kLitMessage;
    for (const FillCase &c : kFillCases) {
        g_event = c.event;
        SetEvent(c.state, c.kind, c.flags, c.good, c.amount);
        std::memset(Mem(kLitMessage), 0x11, 0x40);
        g_room = c.room;
        FillMessage(c.what, c.eax == kEaxOwn ? nullptr : &c.eax);
        const bool good18 = c.good == 0x18 && c.state != 6;
        const bool asks = c.eax != kEaxOwn && c.good != 0x17 && c.good != 0x18;
        const std::vector<Made> calls =
            asks ? std::vector<Made>{{kLitRoomFn, 0, {static_cast<u32>(c.good)}}} : std::vector<Made>{};
        Check(Rd<u16>(kLitMessage) == c.text && Rd<u16>(kLitMessage + 2) == (good18 ? 0x462 : 0x1111) &&
                  Rd<u16>(kLitMessage + 0x10) == (good18 ? 0x464 : 0x1111) &&
                  Rd<u16>(kLitMessage + 0x16) == c.choices && Rd<u16>(g_event + 0x30) == c.after && g_made == calls,
              "event_msg_fill: its text, title, number, choices, the event's state and the call as literals");
    }
}

void HandDrop()
{
    Quiet();
    static const struct {
        int good;
        u32 state, any3c, any18;
        int newState;
        u32 eax, after;
        std::vector<Made> calls;
    } cases[] = {
        {0, 5, 0, 1, -1, 1, 9, {{kLitAny3cFn, 0, {0, 0}}}},
        {35, 7, 1, 0, -1, 1, 9, {{kLitAny18Fn, 0, {35, 0}}}},
        {35, 5, 0x100, 0, -1, 0x100, 5, {{kLitAny3cFn, 0, {35, 0}}}}, // the whole of eax is the answer
        {0, 7, 0, 0x12345678, -1, 0x12345600, 7, {{kLitAny18Fn, 0, {0, 0}}}},
        {1, 0x80000005, 0, 0, -1, 0x80000000, 0x80000005, {}},
        {1, 9, 0, 0, -1, 0, 9, {}},
        // The state is read again after the first question.
        {1, 5, 1, 0, 7, 1, 9, {{kLitAny3cFn, 0, {1, 0}}, {kLitAny18Fn, 0, {1, 0}}}},
    };
    for (const auto &c : cases) {
        SetStateOf(c.good, c.state);
        g_any3c = c.any3c;
        g_any18 = c.any18;
        g_newGoodState = c.newState;
        Drop(c.good, "a good's state", &c.eax);
        Check(StateOf(c.good) == c.after && g_made == c.calls, "trade_state_drop: the state and the calls as literals");
    }
}

void SetGod(int kind, int amount, int second, int pending)
{
    Wr<s32>(g_god + 0x14, kind);
    Wr<s32>(g_god + 0x28, amount);
    Wr<s32>(g_god + 0x2c, second);
    Wr<u8>(g_god + 0x30, static_cast<u8>(pending));
}
void SetList(std::initializer_list<int> goods)
{
    Wr<s32>(kLitList, static_cast<s32>(goods.size()));
    u32 at = kLitList;
    for (const int good : goods) {
        Wr<s32>(at += 4, good);
    }
}
struct Added {
    int good, amount;
};
void DeliverCase(const char *what, const u32 *want, const std::vector<Added> &calls)
{
    std::vector<Made> made;
    for (const Added &a : calls) {
        made.push_back({kLitAddFn, 0, {static_cast<u32>(a.good), static_cast<u32>(a.amount), 0, 0}});
    }
    Deliver(what, want);
    Check(g_made == made && Rd<u32>(g_god + 0x28) == 0 && Rd<u32>(g_god + 0x2c) == 0 && Rd<u8>(g_god + 0x30) == 0,
          "god_goods: the calls as literals, nothing pending afterwards");
}

void HandDeliver()
{
    const u32 zero = 0;
    for (const u32 god : {kLitGods, kLitLastGod}) {
        g_god = god;
        Quiet();
        SetList({1, 2, 5, 6, 7});
        for (const int kind : {0, 3, 5, 6, 7, 9, 11, -1, static_cast<int>(0x80000000)}) {
            SetGod(kind, 10, 20, 1);
            DeliverCase("a kind that gives nothing", &zero, {});
        }
        SetGod(4, 10, 20, 1);
        DeliverCase("the kind 4", &zero, {{3, 10}});
        SetGod(10, 10, 20, 1);
        DeliverCase("the kind 10", &zero, {{0x15, 10}});
        SetGod(8, 10, 20, 1);
        DeliverCase("the kind 8, both goods", &zero, {{0x14, 10}, {0xd, 20}});
        SetGod(8, -3, 1, 1);
        DeliverCase("an amount below 0 with a second one goes on as it is", &zero, {{0x14, -3}, {0xd, 1}});

        g_stored[0] = 2; // half of what is offered
        SetList({2, 3, 1});
        SetGod(1, 10, 0, 1);
        DeliverCase("the kind 1: the good 1 first, whatever the list's order", &zero, {{1, 10}, {2, 5}});
        g_stored[0] = 1;
        SetGod(1, 10, 0, 1);
        DeliverCase("the kind 1, all of it stored as the good 1", &zero, {{1, 10}});
        SetList({2, 0x101});
        SetGod(1, 10, 0, 1);
        DeliverCase("the kind 1 with only the good 2", &zero, {{2, 10}});
        SetGod(1, 0, 5, 1);
        DeliverCase("the kind 1 with only a second amount", &zero, {});

        g_stored[0] = 2;
        g_stored[1] = 3; // all but one
        SetList({6, 4, 8, 7, 5});
        SetGod(2, 10, 0, 1);
        DeliverCase("the kind 2: its three goods in the list's order", &zero, {{6, 10}, {7, 5}, {5, 1}});
        g_stored[1] = 4; // one more than there is
        SetGod(2, 10, 0, 1);
        DeliverCase("the kind 2 stops when nothing is left", &zero, {{6, 10}, {7, 5}});
        SetGod(2, 0, 5, 1);
        DeliverCase("the kind 2 with only a second amount asks once", &zero, {{6, 0}});
        SetList({4, 6});
        SetGod(2, 0, 5, 1);
        DeliverCase("the kind 2 with only a second amount, the first good not its own", &zero, {});
        SetList({});
        Wr<s32>(kLitList + 4, 6);
        for (const int kind : {1, 2}) {
            SetGod(kind, 10, 0, 1);
            DeliverCase("no goods in the list", &zero, {});
        }

        SetGod(4, 0, 0, 0x80);
        DeliverCase("nothing above 0: cleared, the flag left in al", nullptr, {});
        SetGod(4, 10, 20, 0);
        Deliver("nothing pending");
        Check(g_made.empty() && Rd<s32>(g_god + 0x28) == 10 && Rd<s32>(g_god + 0x2c) == 20,
              "god_goods: nothing pending leaves the amounts");
    }
}

// --- the random cases

void RandomFill()
{
    g_event = kLitEvents + kLitEventSize * static_cast<u32>(Pick({0, 1, 77, 148, 149}));
    Fill(g_event, kLitEventSize);
    g_message = OneIn(3) ? kLitListed + kLitListedSize * static_cast<u32>(Pick({0, 1, 500, 998, 999})) : kLitMessage;
    Fill(g_message, kLitListedSize);
    const int state = OneIn(20) ? Pick({-1, 0x100, 0x7fff}) : OneIn(3) ? Rnd(6, 11) : Rnd(0, 5);
    const int kind = Pick({0x17, 0x17, 0x1d, 0x1d, 0x20, 0x20, 0x16, 0x18, 0x1c, 0x1e, 0x1f, 0x21, 1, 0x97});
    const int good = Pick({0x17, 0x17, 0x13, 0x13, 0x12, 0x14, 0x16, 0x18, 0x19, 0, 5, 35, -1});
    const int amount = OneIn(3) ? Pick({0, 1, 2, 3, -1, -2, 32767, -32768}) : Rnd(1, 60);
    const u32 flags = static_cast<u32>(g_rng());
    SetEvent(state, kind, flags, good, amount);
    // Around the amount, its half and the 1 the kind 0x1d takes for it, and between two of the units.
    const int unit = good == 0x13 ? 400 : 100;
    const int middle = Pick({amount, (amount + 1) / 2, (amount + 1) / 2, 1});
    g_room = OneIn(10) ? static_cast<int>(g_rng())
                       : (middle + Rnd(-1, 1)) * unit + Pick({0, 0, -1, 1, unit - 1, 1 - unit});
    g_newEventState = OneIn(8) ? Rnd(0, 11) : -1;
    FillMessage();
}
void RandomDrop()
{
    for (int good = 0; good < 36; ++good) {
        SetStateOf(good, static_cast<u32>(Pick({5, 7, 9, 0, 1, 0x105, 0x10007})));
    }
    const int good = Pick({0, 1, 34, 35, Rnd(0, 35)});
    SetStateOf(good, OneIn(10) ? static_cast<u32>(g_rng())
                               : static_cast<u32>(Pick({5, 5, 5, 7, 7, 7, 4, 6, 8, 9, 0x105, 0x107})));
    const auto answer = [] { return OneIn(2) ? 0u : static_cast<u32>(Pick({1, 0x100, 0x10000, -256, -1})); };
    g_any3c = answer();
    g_any18 = answer();
    g_newGoodState = OneIn(4) ? Pick({5, 7, 9}) : -1;
    Drop(good);
}
void RandomDeliver()
{
    g_god = kLitGods + kLitGodSize * static_cast<u32>(Pick({0, 1, 6, 12, 13}));
    Fill(g_god, kLitGodSize);
    const auto amount = [] { return OneIn(3) ? Pick({0, 1, -1, 0x7fffffff, -0x7fffffff - 1}) : Rnd(-3, 40); };
    const int kind = OneIn(12) ? Pick({0, 11, -1, 0x101, 0x7fffffff, -0x7fffffff - 1})
                               : Pick({1, 1, 1, 1, 2, 2, 2, 2, 3, 4, 5, 6, 7, 8, 8, 9, 10});
    SetGod(kind, amount(), amount(), OneIn(12) ? 0 : Pick({1, 2, 0x80, 0xff}));
    // Now and then a full list of the 36 goods; an entry past the count is one of theirs too, and is not to be read.
    const int entries = OneIn(10) ? Pick({0, -1, -0x7fffffff - 1}) : Pick({1, 2, 3, 6, 36});
    Wr<s32>(kLitList, entries);
    for (int k = 0; k < 40; ++k) {
        Wr<s32>(kLitList + 4 + 4 * static_cast<u32>(k), Pick({1, 2, 5, 6, 7, 4, 8, 3, 0, 9, 0x101, -1}));
    }
    for (int k = 0; k < 8; ++k) {
        g_stored[k] = Pick({0, 0, 1, 2, 2, 3, 4, 5, 6});
        g_godChanges[k] = OneIn(5);
    }
    Deliver();
}

void RandomCases()
{
    for (int round = 0; round < 700; ++round) {
        g_salt = static_cast<u32>(g_rng());
        RandomFill();
        RandomFill();
        RandomDrop();
        RandomDeliver();
    }
}

} // namespace

int main()
{
    const ri::Conv C = ri::Conv::kCdecl, T = ri::Conv::kThiscall;
    const ri::CalleeKind O = ri::CalleeKind::kOurs, W = ri::CalleeKind::kTwice;
    g_functions = {
        {&zr::kEventMessageFill, "event_msg_fill", 0x4745e0, {0x83, 0xec, 0x08, 0x53, 0x55, 0x56, 0x8b, 0xf1}, T, 1, 96,
         {{0x917424, 2, 0x7c, 150},
          {0xfd3848, 4, 0x3c, 1000},
          {0xfd3858, 2, 0x3c, 1000},
          {0xfd385e, 2, 0x3c, 1000},
          {0x91ea0c, 4}},
         {{O, kLitRoomFn}}},
        {&zr::kResourceTradeStateDrop, "trade_state_drop", 0x5bad20, {0x56, 0x8b, 0x74, 0x24, 0x08, 0x57, 0x8d, 0x04},
         C, 1, 8, {{0x1607ec4, 4, 0x60, 36}}, {{W, kLitAny3cFn}, {W, kLitAny18Fn}}},
        {&zr::kGodDeliverPendingGoods, "god_goods", 0x4e6780, {0x83, 0xec, 0x18, 0x53, 0x55, 0x56, 0x8b, 0xf1}, T, 0,
         42,
         {{0xef5e00, 9, 0x34, 14},
          {0x92e66a, 2, 0x118, 4000},
          {0x92e694, 2, 0x118, 4000},
          {0x92e6ae, 0x12, 0x118, 4000},
          {0xfe9844, 0x90},
          {0xfeb2ac, 0x120},
          {0xd4cfc8, 0x32c40}},
         {{W, kLitAddFn}}},
    };
    BeginWithFar(g_functions.size());
    g_parts = {{0x700000, 0x701000}, {0x917000, 0x91f000},   {0x92e000, 0x92f000},  {0xa3f000, 0xa41000},
               {0xd4c000, 0xd4e000}, {0xd7f000, 0xd80000},   {0xef5000, 0xef9000},  {0xfe9000, 0xfec000},
               {0xfd3000, 0xfd4000}, {0xfda000, 0xfdc000},   {0xfe2000, 0xfe3000},  {0x10df000, 0x10e0000}};
    WriteJump(kLitRoomFn, reinterpret_cast<const void *>(&FakeRoom));
    WriteJump(kLitAddFn, reinterpret_cast<const void *>(&FakeAdd));
    WriteJump(kLitAny3cFn, reinterpret_cast<const void *>(&FakeAny3c));
    WriteJump(kLitAny18Fn, reinterpret_cast<const void *>(&FakeAny18));
    FlushInstructionCache(GetCurrentProcess(), g_memory, kSize);
    CheckRegistrations();
    HandFill();
    HandDrop();
    HandDeliver();
    RandomCases();
    return Finish();
}
