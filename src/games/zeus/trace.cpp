// Zeus's part of the tick trace (trace.h).
#include "games/zeus/trace.h"

#include "core/diag/trace.h"
#include "core/game.h"
#include "core/log.h"
#include "core/platform/files.h"
#include "games/zeus/heap_rows.h"
#include "games/zeus/limit_shift.h"
#include "games/zeus/site.h"

#include <iterator>
#include <string>
#include <vector>

namespace {

using zeus::At;
using zeus::g_imageShift;
using zeus::Matches;
using zeus::Site;

// save_game_table: the descriptors save_load 0x50d6e0 reads (flag, address, record size, records, conversion);
// entries 101..138 are filled at run time, so the table is read from memory, not from the exe.
constexpr DWORD kTable = 0x63c2d0;
constexpr int kDescriptors = 0x8b;
struct Descriptor {
    DWORD flag, address, size, count, conversion;
};
static_assert(sizeof(Descriptor) == 20, "the game's descriptor");

// The exe's .data as its section table has it (Zeus.exe 2.1.4.0); checked against the loaded image.
constexpr DWORD kDataLow = 0x5e8000, kDataSize = 0x1025608; // 16,930,312 bytes

// The C runtime's rand (0x5cc7a2: mov eax, [0x662e30]; imul eax, eax, 0x343fd; add eax, 0x269ec3; store; >> 16 &
// 0x7fff): the figures' choices inside the tick use it, and so do the sounds outside it.
const Site kCrtRand{"rand", 0x5cc7a2, {0xa1, 0x30, 0x2e, 0x66, 0x00, 0x69, 0xc0, 0xfd}};
constexpr DWORD kCrtRandState = 0x662e30;
bool g_crtOk = false;

// Fields of the save that differ from run to run for reasons outside the game, set when the game is loaded and not
// hashed (every other byte of these blocks is):
//   block 54 (the message list, 1,000 records of 60 bytes) +0x31: the byte after the one-byte field at +0x30 of a
//     message's 42 bytes of content (+0x10). No instruction of the game writes or reads it: the content is built on
//     the caller's stack and copied in whole when the message is posted (0x521a70), and the list's clearing
//     (0x521840) sets every field of it but this byte, so it keeps whatever that stack held;
//   block 67 (the city's ambient sounds, 70 records of 128 bytes) +0x50: when each sound last played, the real time
//     in ms (set to the time of loading; Julius's city sound channels save last_played_time at the same offset);
//   block 101 (232 records of 324 bytes) +0x4: an address of memory allocated at run time (it moves with the heap);
//   block 134 (2,000 records of 16 bytes at 0x7796d4) +0xe: the two bytes after each record's last field. No
//     instruction of the game writes or reads them: a record is built on the caller's stack (0x42ee10 sets
//     +0x0 .. +0xd) and copied in whole by 0x42eec0, so they keep whatever that stack held.
constexpr DWORD kFrameTime = 0xf9c0f4; // frame_time: timeGetTime() at the start of game_frame
const core::diag::trace::Mask kMasks[] = {
    {54, 0x31, 1, "padding", 0, "a byte of padding in each message's content, never written or read by the game"},
    {67, 0x50, 4, "time", kFrameTime, "when each city sound last played (real time, set when the game is loaded)"},
    {101, 0x4, 4, "pointer", 0, "an address of memory allocated at run time"},
    {134, 0xe, 2, "padding", 0, "the two bytes after each record's last field, never written or read by the game"},
};

const char kOptions[] = "fixed step (k ticks a frame, no frame cap, the ticks' animation clock on game time); every "
                        "city drawing put back (the random number state too); the C runtime's rand inside sim_tick is "
                        "a sequence of its own from the seed; wall-clock reads in the simulation left as they are";

int Blocks(core::diag::trace::Block *out, int max)
{
    const Descriptor *d = At<const Descriptor>(kTable);
    int n = 0;
    for (int i = 0; i < kDescriptors && n < max; ++i, ++n) {
        out[n] = core::diag::trace::Block{d[i].address + g_imageShift, d[i].size, d[i].count};
    }
    return n;
}

} // namespace

namespace zeus::trace {

bool Attach(bool drawnOk, long (*ticks)(), int (*screen)(), unsigned (*frame)(), int (*speed)())
{
    namespace tr = core::diag::trace;
    if (!tr::Requested()) {
        return false;
    }
    if (!Matches(kCrtRand)) {
        tr::Refuse("zeus: rand at 0x5cc7a2 is not the known one");
        return false;
    }
    if (!drawnOk) {
        tr::Refuse("zeus: the city drawing cannot be put back (drawn-frame animations off or the random number state "
                   "not put back)");
        return false;
    }
    unsigned long low = 0, size = 0;
    if (!tr::ExeDataSection(&low, &size) || low != kDataLow || size != kDataSize) {
        core_log("zeus: trace: the exe's .data is 0x%lx + %lu, not 0x%lx + %lu", low, size,
                 static_cast<unsigned long>(kDataLow), static_cast<unsigned long>(kDataSize));
        tr::Refuse("zeus: the exe's .data is not the known one");
        return false;
    }
    g_crtOk = true;
    std::wstring settings = core_files_folder();
    settings += core_game()->ini_file ? core_game()->ini_file : L"";
    tr::Game g{"zeus", kOptions, &Blocks, low, size, ticks, screen, frame, speed, settings,
               std::vector<tr::Mask>(std::begin(kMasks), std::end(kMasks))};
    g.view = zeus::limit_shift::View(); // the shift test: the city renumbered back (nullptr otherwise)
    g.heap.assign(std::begin(zeus::heap::kRows), std::end(zeus::heap::kRows)); // kept with every snapshot
    return tr::Attach(g);
}

volatile unsigned long *CrtRandState()
{
    return g_crtOk && core::diag::trace::Active() ? At<volatile unsigned long>(kCrtRandState) : nullptr;
}

bool AttachForTest(long ticks, long perFrame, unsigned long seed, const wchar_t *path, long (*gameTicks)(),
                   int (*screen)(), unsigned (*frame)(), int (*speed)())
{
    namespace tr = core::diag::trace;
    tr::Config c;
    c.on = true;
    c.ticks = ticks;
    c.perFrame = perFrame;
    c.seed = seed;
    c.pagesEvery = 1000000;
    g_crtOk = true;
    return tr::AttachForTest(c, tr::Game{"zeus", kOptions, &Blocks, kDataLow + g_imageShift, kDataSize, gameTicks,
                                         screen, frame, speed, L"", {}},
                             path);
}

} // namespace zeus::trace
