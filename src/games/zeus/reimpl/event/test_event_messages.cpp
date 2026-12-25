// Offline test of games/zeus/reimpl/event/event_messages (0x46fba0, 0x46fbc0, 0x474500, 0x475bf0, 0x476400), against
// what the disassembly of Zeus.exe 2.1.4.0 says they do, on a copy of the game's address range with fake callees (no
// game, no DLL). The test places its data at addresses it writes as literals, not the implementation's constants.
//
// The callees are fakes that record this and their arguments and answer with junk above al where only al counts. The
// two functions of the messages' numbers are run over every kind, every sort and every attitude their jump tables name,
// and the values just past them, against tables of the answers read from the disassembly; the others over random events
// against a second model: eax, all of the copy's memory, the calls, only the bytes named written, every branch mark
// reached. This checks our code against our reading of the original; that it is the same as the original is shown by
// the comparison with the exe's own code and in the game.
#include "games/zeus/reimpl/building/test_state_harness.h"
#include "games/zeus/reimpl/event/event_messages.h"

#include <map>

namespace {

using namespace state_test;
namespace zr = zeus::reimpl;

constexpr u32 kLitEvent = 0x9173f4 + 149 * 0x7c, kLitCities = 0x8fbac0, kLitCitySize = 0x23c;
constexpr u32 kLitMessage = 0x700010; // a place nothing else uses: the message is on the caller's stack
constexpr u32 kLitCityFn = 0x46e160, kLitStateFn = 0x42cf10, kLitNumberFn = 0x46d900, kLitKind7Fn = 0x469420;
constexpr u32 kLitMonthsFn = 0x472000, kLitAttitudeFn = 0x46fba0, kLitClassFn = 0x46fbc0;
constexpr u32 kLitBase3Fn = 0x4735c0, kLitBase15Fn = 0x4735e0;

// --- the callees; what they answer

u32 g_city = 0, g_other = 0;
int g_state = 0, g_attitude = 0, g_class = 0, g_months = 0;
bool g_kind7 = false;

int __thiscall FakeCity(void *self)
{
    Record(kLitCityFn, Where(self));
    return static_cast<int>(g_city);
}
void TouchState(u32 k) // as 0x42cf10 may
{
    Wr<u32>(kLitCities + 21 * kLitCitySize + 0xd4, Hash(k, 1));
}
int __thiscall FakeState(void *self)
{
    Record(kLitStateFn, Where(self));
    TouchState(1);
    return g_state;
}
int __thiscall FakeNumber(void *self, int number)
{
    Record(kLitNumberFn, Where(self), static_cast<u32>(number));
    return static_cast<int>(g_other);
}
int __thiscall FakeKind7(void *self)
{
    Record(kLitKind7Fn, Where(self));
    return static_cast<int>(AlIn(Hash(Where(self), 2) | 0x100u, g_kind7 ? 1 : 0));
}
int __thiscall FakeMonths(void *self)
{
    Record(kLitMonthsFn, Where(self));
    return g_months;
}
int __thiscall FakeAttitude(void *self)
{
    Record(kLitAttitudeFn, Where(self));
    TouchState(2);
    return g_attitude;
}
int __thiscall FakeClass(void *self)
{
    Record(kLitClassFn, Where(self));
    TouchState(3);
    return g_class;
}
int __cdecl FakeBase3(int number)
{
    Record(kLitBase3Fn, 0, static_cast<u32>(number));
    return static_cast<int>(Hash(static_cast<u32>(number), 3));
}
int __cdecl FakeBase15(int number)
{
    Record(kLitBase15Fn, 0, static_cast<u32>(number));
    return static_cast<int>(Hash(static_cast<u32>(number), 15));
}

// --- the models

int ModelAttitude()
{
    FakeCity(Self(kLitEvent));
    return g_city ? FakeState(Self(g_city)) : 2;
}
int ModelClass()
{
    const u32 v = static_cast<u32>(FakeAttitude(Self(kLitEvent)));
    static const int classes[6] = {0, 2, 1, 3, 2, 3};
    return v < 6 ? classes[v] : 0;
}

int ModelFill()
{
    const u32 e = kLitEvent, m = kLitMessage;
    const auto word = [](u32 to, u32 v) { Wr<u16>(to, static_cast<u16>(v)); };
    const auto byte = [](u32 to, u32 v) { Wr<u8>(to, static_cast<u8>(v)); };
    FakeCity(Self(e));
    const bool other = FakeNumber(Self(e), Rd<s16>(e + 0x34)) != 0;
    const u8 name = Rd<u8>(e + 0x63), good = Rd<u8>(e + 0x36);
    word(m + 0x04, 0xffff);
    word(m + 0x06, g_city ? Rd<u8>(g_city + 4) : 0);
    word(m + 0x08, Rd<u16>(e + 0x0c));
    word(m + 0x0a, Rd<u16>(e + 0x04));
    word(m + 0x0c, Rd<u16>(e + 0x2c));
    if (other && Rd<s16>(e + 0x64) >= 0) {
        word(m + 0x10, Rd<u16>(e + 0x64));
    }
    word(m + 0x12, other && name ? name : Rd<u16>(m + 0x06));
    word(m + 0x14, 0);
    word(m + 0x16, 0);
    word(m + 0x18, Rd<u16>(e + (other ? 0x68 : 0x0c)));
    word(m + 0x1a, Rd<u16>(e + (other ? 0x66 : 0x04)));
    byte(m + 0x1c, good);
    byte(m + 0x1d, Rd<u8>(e + (other ? 0x37 : 0x36)));
    byte(m + 0x1e, other && (FakeKind7(Self(e)) & 0xff) ? good : Rd<u8>(e + 0x6f));
    byte(m + 0x1f, Rd<u8>(e + 0x6f));
    byte(m + 0x20, good);
    word(m + 0x28, Rd<u16>(e));
    const u32 months = static_cast<u32>(FakeMonths(Self(e)));
    word(m + 0x0e, months);
    return static_cast<int>(AlIn(months, good));
}

// The numbers by the class 0 .. 3, by the attitude 0 .. 4 (-1: none).
struct ByClass {
    int v[4];
};
struct ByAttitude {
    int v[5];
};
struct Numbers {
    std::map<u32, ByClass> byClass;       // kind 1, by +0x60
    std::map<u32, ByAttitude> byAttitude; // kind 1, by +0x60
    std::map<u32, int> byKind;
    std::map<u32, int> kind13, kind1f; // by +0x60
};
const Numbers kTitle{
    {{0, {{0x6a, 0x75, 0x80, 0x8b}}},
     {3, {{0x11a, 0x125, 0x130, 0x13b}}},
     {4, {{0xc2, 0xcd, 0xd8, 0xe3}}},
     {5, {{0x12, 0x1d, 0x28, 0x33}}},
     {6, {{0x168, 0x173, 0x17e, 0x189}}}},
    {{1, {{0x1e0, 0x1f6, -1, 0x222, 0x20c}}},
     {2, {{0x238, 0x24e, -1, -1, -1}}},
     {7, {{0x886, 0x89c, -1, 0x8c8, 0x8b2}}}},
    {{2, 0x2db},     {8, 0x339},     {9, 0x341},    {0xd, 0x309},  {0xe, 0x311},  {0xf, 0x329},  {0x10, 0x331},
     {0x11, 0x388},  {0x12, 0x38e},  {0x15, 0x319}, {0x16, 0x321}, {0x17, 0x268}, {0x1d, 0x2a4}, {0x1e, 0x1ca},
     {0x20, 0x286},  {0x21, 0x3f4},  {0x22, 0x45e}, {0x23, 0x4b2}, {0x24, 0x4b8}},
    {{0, 0x2ec},   {1, 0x2f2},   {2, 0x2f9},   {3, 0x301},   {4, 0x348},   {5, 0x34e},
     {6, 0x354},   {7, 0x35a},   {8, 0x3e2},   {9, 0x3a0},   {0xa, 0x3a6}, {0xb, 0x3ac},
     {0xc, 0x3a6}, {0xe, 0x369}, {0xf, 0x371}, {0x10, 0x379}, {0x11, 0x381}},
    {{0, 0x400}, {1, 0x406}, {2, 0x40c}, {3, 0x412}, {4, 0x418}, {5, 0x41e}, {6, 0x424}, {7, 0x42a}, {8, 0x430},
     {9, 0x436}}};
const Numbers kFirst{
    {{0, {{0x67, 0x72, 0x7d, 0x88}}},
     {3, {{0x117, 0x122, 0x12d, 0x138}}},
     {4, {{0xbf, 0xca, 0xd5, 0xe0}}},
     {5, {{0x0f, 0x1a, 0x25, 0x30}}}},
    {{1, {{0x1dc, 0x1f2, -1, 0x21e, 0x208}}},
     {2, {{0x234, 0x24a, -1, -1, -1}}},
     {7, {{0x882, 0x898, -1, 0x8c4, 0x8ae}}}},
    {{2, 0x2da}, {0x17, 0x265}, {0x1d, 0x2a1}, {0x1e, 0x1c7}},
    {},
    {}};

int Find(const std::map<u32, int> &m, u32 key)
{
    const auto it = m.find(key);
    return it == m.end() ? -1 : it->second;
}
int ModelNumber(const Numbers &numbers, bool title)
{
    FakeCity(Self(kLitEvent));
    const u32 cls = static_cast<u32>(FakeClass(Self(kLitEvent)));
    const u32 attitude = static_cast<u32>(FakeAttitude(Self(kLitEvent)));
    const u32 kind = Rd<u8>(kLitEvent + 2), sort = Rd<u8>(kLitEvent + 0x60);
    if (kind == 1) {
        if (const auto c = numbers.byClass.find(sort); c != numbers.byClass.end()) {
            return cls < 4 ? c->second.v[cls] : -1;
        }
        const auto a = numbers.byAttitude.find(sort);
        return a != numbers.byAttitude.end() && attitude < 5 ? a->second.v[attitude] : -1;
    }
    if (title && kind == 0x13) {
        const int number = Rd<u8>(kLitEvent + 0x36);
        return sort == 0xd ? FakeBase3(number) : sort == 0x16 ? FakeBase15(number) : Find(numbers.kind13, sort);
    }
    if (title && kind == 0x14) {
        return sort == 0 ? 0x43d : -1;
    }
    return title && kind == 0x1f ? Find(numbers.kind1f, sort) : Find(numbers.byKind, kind);
}

// --- one call each

enum { kAttitude, kClass, kFill, kTitleOf, kFirstOf };

bool Attitude(const char *what = nullptr, const u32 *want = nullptr)
{
    return Compare(kAttitude, [] { return zr::EventCityAttitude(Self(kLitEvent)); },
                   [](u32) { return ModelAttitude(); }, what, want);
}
bool Class(const char *what = nullptr, const u32 *want = nullptr)
{
    return Compare(kClass, [] { return zr::EventCityAttitudeClass(Self(kLitEvent)); },
                   [](u32) { return ModelClass(); }, what, want);
}
bool FillMessage(const char *what = nullptr, const u32 *want = nullptr)
{
    return Compare(kFill, [] { return zr::EventFillMessage(Self(kLitEvent), Self(kLitMessage)); },
                   [](u32) { return ModelFill(); }, what, want, {{kLitMessage + 4, 0x1d}, {kLitMessage + 0x28, 2}});
}
bool Title(const char *what = nullptr, const u32 *want = nullptr)
{
    return Compare(kTitleOf, [] { return zr::EventMessageTitle(Self(kLitEvent)); },
                   [](u32) { return ModelNumber(kTitle, true); }, what, want);
}
bool First(const char *what = nullptr, const u32 *want = nullptr)
{
    return Compare(kFirstOf, [] { return zr::EventMessageFirst(Self(kLitEvent)); },
                   [](u32) { return ModelNumber(kFirst, false); }, what, want);
}

// --- the cases

void EveryNumber()
{
    for (u32 kind = 0; kind <= 0x29; ++kind) {
        for (u32 sort = 0; sort <= 0x18; ++sort) {
            Wr<u8>(kLitEvent + 2, static_cast<u8>(kind == 0x29 ? 0xff : kind));
            Wr<u8>(kLitEvent + 0x60, static_cast<u8>(sort == 0x18 ? 0xff : sort));
            Wr<u8>(kLitEvent + 0x36, static_cast<u8>(Pick({0, 0xd, 0x80, 0xff})));
            // Kind 1 by every class (4 never comes, but goes to "none" all the same) with every attitude.
            for (int k = 0; k < (kind == 1 ? 5 * 9 : 1); ++k) {
                g_class = kind == 1 ? k / 9 : Rnd(0, 3);
                g_attitude = kind == 1 ? k % 9 : Rnd(0, 7);
                g_attitude = g_attitude == 8 ? -1 : g_attitude;
                Title();
                First();
            }
        }
    }
}

void RandomCases()
{
    for (int round = 0; round < 2500; ++round) {
        g_salt = static_cast<u32>(g_rng());
        Fill(kLitEvent, 0x7c);
        Fill(kLitMessage, 0x40);
        g_city = OneIn(4) ? 0 : kLitCities + static_cast<u32>(Rnd(0, 21)) * kLitCitySize;
        if (g_city) {
            Wr<u8>(g_city + 4, static_cast<u8>(Pick({0, 1, 0x80, 0xff})));
        }
        g_state = Rnd(0, 7);
        g_attitude = Pick({0, 1, 2, 3, 4, 5, 6, 7, -1});
        g_other = OneIn(3) ? 0 : 0x91b7c4;
        g_kind7 = OneIn(2);
        g_months = static_cast<int>(g_rng());
        Wr<s16>(kLitEvent + 0x34, static_cast<s16>(Pick({-1, 0, 0x8c, -32768})));
        Wr<s16>(kLitEvent + 0x64, static_cast<s16>(Pick({-1, 0, 1, 300, 32767, -32768})));
        Wr<u8>(kLitEvent + 0x63, static_cast<u8>(Pick({0, 1, 0x80, 0xff})));
        Attitude();
        Class();
        FillMessage();
    }
}

void HandCases()
{
    std::memset(Mem(kLitEvent), 0, 0x7c);
    g_city = 0;
    u32 want = 2;
    Attitude("no city", &want);
    Check(g_made.size() == 1, "event_attitude: 0x42cf10 not called");
    g_city = kLitCities + kLitCitySize;
    g_state = 6;
    want = 6;
    Attitude("a city in state 6", &want);
    const u32 classes[8] = {0, 2, 1, 3, 2, 3, 0, 0};
    for (int k = 0; k < 8; ++k) {
        g_attitude = k;
        Class("each of the eight states", &classes[k]);
    }

    for (u32 f = 0; f < 0x7c; ++f) {
        Wr<u8>(kLitEvent + f, static_cast<u8>(0x80 + f)); // the word +0x64 is negative
    }
    std::memset(Mem(kLitMessage), 0x11, 0x40);
    Wr<u8>(g_city + 4, 0x99);
    g_other = 0x91b7c4;
    g_kind7 = true;
    g_months = 0x12345678;
    want = 0x123456b6;
    FillMessage("another event named, its amount negative", &want);
    static const u8 filled[0x2c] = {0x11, 0x11, 0x11, 0x11, 0xff, 0xff, 0x99, 0x00, 0x8c, 0x8d, 0x84,
                                    0x85, 0xac, 0xad, 0x78, 0x56, 0x11, 0x11, 0xe3, 0x00, 0x00, 0x00,
                                    0x00, 0x00, 0xe8, 0xe9, 0xe6, 0xe7, 0xb6, 0xb7, 0xb6, 0xef, 0xb6,
                                    0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x80, 0x81, 0x11, 0x11};
    Check(std::memcmp(Mem(kLitMessage), filled, sizeof filled) == 0, "event_fill_msg: every byte of the message");
    Check(g_made.size() == 4 && g_made[1] == Made{kLitNumberFn, kLitEvent, {0xffffb5b4u}},
          "event_fill_msg: the other event's number with its sign");

    Wr<u8>(kLitEvent + 2, 1);
    Wr<u8>(kLitEvent + 0x60, 1);
    g_attitude = 3;
    g_class = 3;
    want = 0x222;
    Title("a request of sort 1, attitude 3", &want);
    want = 0x21e;
    First("a request of sort 1, attitude 3", &want);
    g_attitude = 2;
    want = 0xffffffffu;
    Title("a request of sort 1, attitude 2: none", &want);
    Wr<u8>(kLitEvent + 2, 0x24);
    want = 0x4b8;
    Title("the last kind", &want);
}

} // namespace

int main()
{
    const ri::Conv T = ri::Conv::kThiscall;
    const ri::CalleeKind O = ri::CalleeKind::kOurs, W = ri::CalleeKind::kTwice;
    const std::vector<ri::Region> state{{0x8fbb94, 4, 0x23c, 22}}; // the first city's +0xd4
    g_functions = {
        {&zr::kEventCityAttitude, "event_attitude", 0x46fba0, {0xe8, 0xbb, 0xe5, 0xff, 0xff, 0x85, 0xc0, 0x74}, T, 0, 2,
         state, {{O, kLitCityFn}, {O, kLitStateFn}}},
        {&zr::kEventCityAttitudeClass, "event_att_class", 0x46fbc0, {0xe8, 0xdb, 0xff, 0xff, 0xff, 0x83, 0xf8, 0x05}, T,
         0, 6, state, {{O, kLitAttitudeFn}}},
        {&zr::kEventFillMessage, "event_fill_msg", 0x474500, {0x56, 0x57, 0x8b, 0xf9, 0xe8, 0x57, 0x9c, 0xff}, T, 1, 10,
         {}, {{O, kLitCityFn}, {O, kLitNumberFn}, {W, kLitKind7Fn}, {O, kLitMonthsFn}}},
        {&zr::kEventMessageTitle, "event_msg_title", 0x475bf0, {0x56, 0x57, 0x8b, 0xf1, 0xe8, 0x67, 0x85, 0xff}, T, 0,
         115, state,
         {{O, kLitCityFn}, {O, kLitClassFn}, {O, kLitAttitudeFn}, {W, kLitBase3Fn}, {W, kLitBase15Fn}}},
        {&zr::kEventMessageFirst, "event_msg_first", 0x476400, {0x56, 0x57, 0x8b, 0xf1, 0xe8, 0x57, 0x7d, 0xff}, T, 0,
         56, state, {{O, kLitCityFn}, {O, kLitClassFn}, {O, kLitAttitudeFn}}},
    };
    Begin(g_functions.size());
    g_parts = {{0x700000, 0x701000}, {0x8fb000, 0x8ff000}, {0x91b000, 0x91c000}};
    WriteJump(kLitCityFn, reinterpret_cast<const void *>(&FakeCity));
    WriteJump(kLitStateFn, reinterpret_cast<const void *>(&FakeState));
    WriteJump(kLitNumberFn, reinterpret_cast<const void *>(&FakeNumber));
    WriteJump(kLitKind7Fn, reinterpret_cast<const void *>(&FakeKind7));
    WriteJump(kLitMonthsFn, reinterpret_cast<const void *>(&FakeMonths));
    WriteJump(kLitAttitudeFn, reinterpret_cast<const void *>(&FakeAttitude));
    WriteJump(kLitClassFn, reinterpret_cast<const void *>(&FakeClass));
    WriteJump(kLitBase3Fn, reinterpret_cast<const void *>(&FakeBase3));
    WriteJump(kLitBase15Fn, reinterpret_cast<const void *>(&FakeBase15));
    FlushInstructionCache(GetCurrentProcess(), g_memory, kSize);
    CheckRegistrations();
    HandCases();
    EveryNumber();
    RandomCases();
    return Finish();
}
