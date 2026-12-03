// The stone below the sidebars when there is no panel (sidebar_space.h).
#include "games/zeus/sidebar_space.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include "core/assets/sg3.h"
#include "core/log.h"

#include <algorithm>
#include <cstring>
#include <cwchar>

namespace zeus::sidebar_space {
namespace {

constexpr wchar_t kPack[] = L"DATA\\Zeus_Interface.sg3"; // next to Zeus.exe
constexpr int kEntryW = 186, kEntryH = 768;              // all three entries
constexpr int kPieceEntry = 1752, kPieceX = 84, kPieceY = 444;
constexpr int kWorldEntry = 1600, kWorldFirst = 564, kWorldRows = 39, kWorldAxis = 42;
constexpr int kEditorEntry = 1675, kEditorFirst = 440, kEditorRows = 112;

// The marble's pieces: kTile wide and high, kOver of it over the one before.
constexpr int kTile = 40, kOver = 14, kStep = kTile - kOver, kAcross = 7, kDown = 54;
// Two letters for each piece ('A' + its column / 3, 'A' + its row / 4 in the source), 7 pieces a row, 54 rows (down to a
// screen 2160 high; a higher one starts again).
const char kPieces[] =
    "AIJDSDAGIERENCAOIQRKMIIQQKNIAPIPRLMIJRQKLRAPIQPLMILQQKMIAQIRPLJQKOQKMIBRJRQKLHLQRNMICQKRQJMILRRIMI"
    "CRLRRNNKLRSJOIDRLRRNNJLQRMNIDRKRQJNKLRRJNNDRJRRKNHLRRJNNDQLQQKNNLRRLMIDQLQRINHKRRMNNCQLRRNNIKRQJNN"
    "BQJRRNNIKORNLQAQIQPKMILQRMLRBQJQRKNLLQQJKRBQIRRKNLLRRJJRAQIRPOKOJRQKJQBQIQRLNJIRPMJRAQIRPOLRKNRNKR"
    "BPJRRMKRJQRNLRCPKRRNJQJQQKLQCRLQRIMIKRRJLRDRKRRKNKJQRNLQCRJRQKNNJQRKLQCRLQQKLQIQQKLQBRKRQKKOJQRLMI"
    "BRLQRKLRJQSMMIAQLQSOLQJQRKNHBPKORKLRKOQKNNBRLQRNNHLQRMNJCPLQQJNJMIJQOOBPJQRNMIMHLQQJBRIRPLPKLRLQRM"
    "AQIQPLPOLRJQSMAQJQRNNKKOSOPKAQIQPONNLQRIOKAPJQPKNKLRRKOMAQJQRNOPJRRMNHAQIQQKNMKRQJNMBQIRQKMIJRQJLR"
    "BQIQQKLQKRQJMHAQJQQKLQKOSMNHAPHQRLLRJQRMNHAQIRQKMHJRRNNKAPIRQKNKJQRKNNBPIPQJOPJRRLNJBPIQQKOKLQPOLR"
    "BPIRQKNKKORJJRBQIQQKOOJRRLKRAQIRQKMIKOSMKRBRLQRKNLLQRILQBQJRRNNKMHRKKR";
static_assert(sizeof(kPieces) - 1 == 2 * kAcross * kDown);

struct Stones {
    bool tried = false, ok = false;
    std::vector<unsigned short> px;
};
Stones g_piece, g_world, g_editor; // kPieceW x kPieceH; the rows used, whole width
std::vector<unsigned short> g_marble; // as many rows as were needed so far
bool (*g_wanted)() = nullptr;
const wchar_t *g_packForTest = nullptr;

// Part of an entry, read once.
bool Read(Stones *out, int entry, int x, int y, int w, int h, const char *what)
{
    if (out->tried) {
        return out->ok;
    }
    out->tried = true;
    wchar_t path[MAX_PATH];
    if (g_packForTest) {
        std::wcsncpy(path, g_packForTest, MAX_PATH - 1);
        path[MAX_PATH - 1] = 0;
    }
    else {
        DWORD len = GetModuleFileNameW(nullptr, path, MAX_PATH);
        while (len > 0 && path[len - 1] != L'\\') {
            --len;
        }
        path[len] = 0;
        if (len + sizeof(kPack) / sizeof(wchar_t) >= MAX_PATH) {
            return false;
        }
        std::wcscat(path, kPack);
    }
    core::assets::Sg3Pack pack;
    std::vector<WORD> whole;
    int ew = 0, eh = 0;
    if (!pack.Open(path) || !pack.Size(entry, &ew, &eh) || ew != kEntryW || eh != kEntryH ||
        !pack.Decode565(entry, 0, &whole)) {
        core_log("zeus: below the sidebar: %s (Zeus_Interface entry %d, %dx%d) not read: the inset panel instead", what,
                 entry, ew, eh);
        return false;
    }
    out->px.resize(static_cast<size_t>(w) * h);
    for (int j = 0; j < h; ++j) {
        std::memcpy(&out->px[static_cast<size_t>(j) * w], &whole[static_cast<size_t>(y + j) * kEntryW + x],
                    static_cast<size_t>(w) * sizeof(WORD));
    }
    out->ok = true;
    core_log("zeus: below the sidebar: %s read (Zeus_Interface entry %d, in memory only)", what, entry);
    return true;
}

// How far apart two of the pack's colors are (5 bits each, widened to 8).
int Apart(unsigned short a, unsigned short b)
{
    const auto part = [](unsigned short v, int shift) { return (v >> shift & 31) * 255 / 31; };
    int sum = 0;
    for (const int shift : {11, 6, 0}) { // 565 from the pack's 555: green's lowest bit carries nothing
        const int d = part(a, shift) - part(b, shift);
        sum += d * d;
    }
    return sum;
}

// The path from end to end of the strip where two pieces lie over each other (kTile long, kOver wide) along which they
// differ least: at(a, b) is their difference at step a, b across. path[a]: the first b that is the new piece's.
template <typename At>
void Cut(At at, int path[kTile])
{
    int sum[kTile][kOver];
    signed char from[kTile][kOver];
    for (int b = 0; b < kOver; ++b) {
        sum[0][b] = at(0, b);
    }
    for (int a = 1; a < kTile; ++a) {
        for (int b = 0; b < kOver; ++b) {
            int best = std::max(0, b - 1);
            for (int t = best + 1; t <= std::min(kOver - 1, b + 1); ++t) {
                if (sum[a - 1][t] < sum[a - 1][best]) {
                    best = t;
                }
            }
            sum[a][b] = sum[a - 1][best] + at(a, b);
            from[a][b] = static_cast<signed char>(best);
        }
    }
    int b = 0;
    for (int t = 1; t < kOver; ++t) {
        if (sum[kTile - 1][t] < sum[kTile - 1][b]) {
            b = t;
        }
    }
    for (int a = kTile - 1; a >= 0; --a) {
        path[a] = b;
        if (a > 0) {
            b = from[a][b];
        }
    }
}

// A row of stone that goes down through `rows` rows and back up, the last one next to the top.
int ThereAndBack(int j, int rows)
{
    j %= 2 * rows;
    return j < rows ? rows - 1 - j : j - rows;
}

} // namespace

std::vector<unsigned short> LayMarble(const unsigned short *source, int rows)
{
    constexpr int kW = (kAcross - 1) * kStep + kTile; // the last piece reaches past the marble's width
    const int down = (std::max(rows, 1) + kStep - 1) / kStep;
    std::vector<unsigned short> laid(static_cast<size_t>(kW) * ((down - 1) * kStep + kTile));
    for (int gy = 0; gy < down; ++gy) {
        for (int gx = 0; gx < kAcross; ++gx) {
            const char *piece = &kPieces[2 * (gy % kDown * kAcross + gx)];
            const unsigned short *from = source + (piece[1] - 'A') * 4 * kPieceW + (piece[0] - 'A') * 3;
            unsigned short *to = &laid[static_cast<size_t>(gy * kStep) * kW + gx * kStep];
            int left[kTile] = {}, top[kTile] = {}; // the first column and row of the new piece, along each
            if (gx > 0) {
                Cut([&](int a, int b) { return Apart(to[a * kW + b], from[a * kPieceW + b]); }, left);
            }
            if (gy > 0) {
                Cut([&](int a, int b) { return Apart(to[b * kW + a], from[b * kPieceW + a]); }, top);
            }
            for (int j = 0; j < kTile; ++j) {
                for (int i = 0; i < kTile; ++i) {
                    if (i >= left[j] && j >= top[i]) {
                        to[j * kW + i] = from[j * kPieceW + i];
                    }
                }
            }
        }
    }
    std::vector<unsigned short> out(static_cast<size_t>(kMarbleW) * std::max(rows, 0));
    for (int y = 0; y < rows; ++y) {
        std::memcpy(&out[static_cast<size_t>(y) * kMarbleW], &laid[static_cast<size_t>(y) * kW],
                    kMarbleW * sizeof(unsigned short));
    }
    return out;
}

void SetPanelWanted(bool (*wanted)())
{
    g_wanted = wanted;
}

bool PanelWanted()
{
    return g_wanted && g_wanted();
}

bool Stone(const core::display::Surface16 &s, int x, int top, int bottom, Place place)
{
    const int right = place == Place::City ? kCityRight : kSidebarRight;
    if (!s.px || x < 0 || x + right > s.w || top < 0 || bottom > s.h || s.pitch < s.w * 2) {
        return false;
    }
    const int rows = bottom - top;
    if (rows <= 0) {
        return true;
    }
    if (place == Place::City) {
        if (!Read(&g_piece, kPieceEntry, kPieceX, kPieceY, kPieceW, kPieceH, "the marble")) {
            return false;
        }
        if (g_marble.size() < static_cast<size_t>(kMarbleW) * rows) {
            LARGE_INTEGER hz, t0, t1;
            QueryPerformanceFrequency(&hz);
            QueryPerformanceCounter(&t0);
            g_marble = LayMarble(g_piece.px.data(), rows);
            QueryPerformanceCounter(&t1);
            core_log("zeus: below the sidebar: %d rows of marble laid in %.2f ms", rows,
                     static_cast<double>(t1.QuadPart - t0.QuadPart) * 1000.0 / static_cast<double>(hz.QuadPart));
        }
    }
    else if (place == Place::World
                 ? !Read(&g_world, kWorldEntry, 0, kWorldFirst, kEntryW, kWorldRows, "the world map's stone")
                 : !Read(&g_editor, kEditorEntry, 0, kEditorFirst, kEntryW, kEditorRows, "the editors' marble")) {
        return false;
    }
    for (int j = 0; j < rows; ++j) {
        unsigned short *to = reinterpret_cast<unsigned short *>(s.px + static_cast<size_t>(top + j) * s.pitch) + x;
        if (place == Place::City) {
            std::memcpy(to + kStoneLeft, &g_marble[static_cast<size_t>(j) * kMarbleW], kMarbleW * sizeof(unsigned short));
        }
        else if (place == Place::Editor) {
            std::memcpy(to + kStoneLeft,
                        &g_editor.px[static_cast<size_t>(ThereAndBack(j, kEditorRows)) * kEntryW + kStoneLeft],
                        (kEntryW - kStoneLeft) * sizeof(unsigned short));
        }
        else {
            const unsigned short *from = &g_world.px[static_cast<size_t>(ThereAndBack(j, kWorldRows)) * kEntryW];
            for (int c = kStoneLeft; c < kEntryW; ++c) {
                to[c] = from[c >= kWorldAxis ? c : 2 * kWorldAxis - c];
            }
        }
    }
    return true;
}

void SetPackForTest(const wchar_t *path)
{
    g_packForTest = path;
    g_piece = g_world = g_editor = Stones{};
    g_marble.clear();
}

} // namespace zeus::sidebar_space
