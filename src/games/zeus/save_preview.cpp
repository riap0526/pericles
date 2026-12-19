// The preview of a Zeus save: see save_preview.h.
//
// Evidence (Zeus.exe 2.1.4.0, SHA256 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57): the blocks'
// variables from the game's own block table (the address of each block in the save's descriptor table); the minimap's
// rules from minimap_draw 0x454980, the branch taken outside the editor (0x454f2e onwards).
#include "games/zeus/save_preview.h"

#include "core/save/svx.h"

#include <cstdint>
#include <cstring>
#include <vector>

extern "C" {
#include "core/zip.h" // Julius's PKWARE DCL decompressor (third_party/julius)
}

namespace zeus::save_preview {
namespace {

namespace sp = core::options::save_preview;
using sp::Tile;

constexpr uint32_t kVersion = 321;
constexpr int kBlocks = 139, kTableSize = 300, kTableEntry = 20;
constexpr int kGrid = 228, kTiles = kGrid * kGrid;
constexpr uint32_t kRaw = 0x80000000;

uint32_t U32(const unsigned char *p)
{
    uint32_t v;
    std::memcpy(&v, p, 4);
    return v;
}

int32_t I32(const unsigned char *p)
{
    return static_cast<int32_t>(U32(p));
}

int16_t I16(const unsigned char *p)
{
    int16_t v;
    std::memcpy(&v, p, 2);
    return v;
}

// The blocks the preview reads, with the element size and count the game itself has for them.
struct Want {
    int block;
    uint32_t size, count;
};
const Want kWant[] = {
    {4, 19184, 1},     // city_money +0xc, city_population +0x24 (0xfe6a58)
    {5, 4, 1},         // year (0x91ec04), negative before the common era
    {6, 4, 1},         // month (0x91ec08), 0..11
    {7, 572, 22},      // the world's cities (0x8fbac0)
    {9, 2032, 1},      // the scenario (0x902928): map size +0x2c / +0x30, +0x288, mission +0x650, adventure +0x6a1
    {15, 1, kTiles},   // edge_grid (0xd404b8): & 0x40 a building's drawn tile
    {16, 2, kTiles},   // building_grid (0xd26e98): the building's number
    {17, 4, kTiles},   // terrain_grid (0xcce128)
    {20, 1, kTiles},   // bitfields_grid (0xd00d68): & 0xf a building's drawn size
    {21, 1, kTiles},   // tile_anim (0xcb4b08)
    {22, 1, kTiles},   // random_grid (0xca7ff8)
    {35, 280, 4000},   // buildings (0x92e658): type +0x10, tint +0x4a
    {36, 4, 1},        // the view's direction (0xfa05e8): 0, 2, 4, 6
    {99, 1, kTiles},   // 0xc35c68
    {102, 1, kTiles},  // 0xc1c648
    {109, 1, kTiles},  // 0xc29158
    {138, 4, 1},       // 0x6aa4e0 (science_names' other half)
};
constexpr int kWanted = sizeof kWant / sizeof kWant[0];

// Poseidon_Loaded.sg3 is the game's pack 52 (the pack loader 0x5c3e80's names by number).
constexpr int kPoseidonPack = 52;

int WantIndex(int block)
{
    for (int i = 0; i < kWanted; ++i) {
        if (kWant[i].block == block) {
            return i;
        }
    }
    return -1;
}

bool Fail(std::string *why, const std::string &text)
{
    if (why) {
        *why = text;
    }
    return false;
}

// The blocks the preview needs, unpacked; every block's length checked against the file on the way.
bool ReadBlocks(const unsigned char *data, size_t size, std::vector<unsigned char> *blocks, std::string *why)
{
    const size_t head = 8 + static_cast<size_t>(kTableSize) * kTableEntry;
    if (size < head) {
        return Fail(why, "shorter than the block table");
    }
    if (U32(data) != kVersion) {
        return Fail(why, "version " + std::to_string(U32(data)) + ", not 321");
    }
    if (U32(data + 4) != kBlocks) {
        return Fail(why, std::to_string(U32(data + 4)) + " blocks, not 139");
    }
    size_t pos = head;
    for (int b = 3; b < kBlocks; ++b) {
        const unsigned char *d = data + 8 + static_cast<size_t>(kTableEntry) * b;
        const uint32_t flag = U32(d), esize = U32(d + 8), count = U32(d + 12);
        const int w = WantIndex(b);
        if (w >= 0 && (esize != kWant[w].size || count != kWant[w].count)) {
            return Fail(why, "block " + std::to_string(b) + " is " + std::to_string(esize) + " x " +
                                 std::to_string(count));
        }
        const uint64_t bytes = static_cast<uint64_t>(esize) * count;
        if (bytes > 16u * 1024 * 1024) {
            return Fail(why, "block " + std::to_string(b) + " too large");
        }
        const size_t want = static_cast<size_t>(bytes);
        const unsigned char *body = nullptr;
        size_t packed = 0;
        bool zeros = false;
        if (flag == 0) {
            if (size - pos < want) {
                return Fail(why, "cut short in block " + std::to_string(b));
            }
            body = data + pos;
            pos += want;
        }
        else {
            if (size - pos < 4) {
                return Fail(why, "cut short in block " + std::to_string(b));
            }
            const uint32_t length = U32(data + pos);
            pos += 4;
            if (length == kRaw) {
                if (size - pos < want) {
                    return Fail(why, "cut short in block " + std::to_string(b));
                }
                body = data + pos;
                pos += want;
            }
            else if (length == 0) {
                zeros = true;
            }
            else {
                if (size - pos < length) {
                    return Fail(why, "cut short in block " + std::to_string(b));
                }
                body = data + pos;
                packed = length;
                pos += length;
            }
        }
        if (w < 0) {
            continue;
        }
        std::vector<unsigned char> &out = blocks[w];
        out.assign(want, 0);
        if (zeros || want == 0) {
            continue;
        }
        if (packed == 0) {
            std::memcpy(out.data(), body, want);
            continue;
        }
        if (packed > 0x7fffffff || want > 0x7fffffff) {
            return Fail(why, "block " + std::to_string(b) + " too large");
        }
        int got = static_cast<int>(want);
        if (!zip_decompress(body, static_cast<int>(packed), out.data(), &got) || got != static_cast<int>(want)) {
            return Fail(why, "block " + std::to_string(b) + " does not unpack");
        }
    }
    return true;
}

// The terrain's picture for a tile without a building: the chain at 0x455130..0x4558f0 (the tile's terrain flags T,
// its random byte r and three more grids).
Tile Terrain(uint32_t T, unsigned r, unsigned anim, unsigned g99, unsigned g102, unsigned g109)
{
    auto group = [](int rule, int grp, int add) {
        Tile t;
        t.kind = Tile::Group;
        t.rule = static_cast<uint8_t>(rule);
        t.value = static_cast<uint16_t>(grp);
        t.add = static_cast<uint8_t>(add);
        return t;
    };
    auto none = [](int rule) {
        Tile t;
        t.rule = static_cast<uint8_t>(rule);
        return t;
    };
    const uint32_t m = T & 0x15374ae7;
    if (m == 0) {
        return group(3, 0x8c, r & 6);
    }
    if (m == 0x80) {
        const int v = static_cast<int>(g109 >> 4) - 1;
        return group(4, 0xb6, static_cast<int>(r & 1) + (v > 0 ? v : 0));
    }
    if (T & 4) {
        if (!(T & 0x40) || anim == 0) {
            return (T & 0x4000000) ? group(6, 0x8d, r & 3) : group(7, 0xb7, r & 3);
        }
        return group(5, 0x92, 0);
    }
    if (T & 1) {
        return group(8, 0x8e, r & 3);
    }
    if (T & 0x20000) {
        if ((T & 0x300002) == 0) {
            return group(9, 0x74, static_cast<int>(r & 1) + (g102 == 0xff ? 0 : g102 < 100 ? 4 : 3));
        }
        return group(10, 0x74, g102 == 0xff ? 3 : g102 < 100 ? 5 : 4);
    }
    const uint32_t u = T & 0x300002;
    if (u == 0x100002) {
        return group(11, 0xb8, r & 3);
    }
    if (u == 0x200002) {
        return group(12, 0xb9, r & 3);
    }
    if (u == 0x300000) {
        return group(13, kPoseidonPack << 9 | 0x66, r & 3); // Poseidon's pack: its group table's 0x66
    }
    if (u != 0) {
        return group(14, 0x90, r & 3);
    }
    if (T & 0x10000) {
        return group(15, 0x7c, r & 7);
    }
    if (T & 0x40000) {
        return group(16, 0x8e, r & 4);
    }
    if (T & 0x1000000) {
        // The growth comes from objects the game rebuilds when it reads a save (not in the file): taken as grown
        // (100: + 100 * 6 / 100), as most such tiles are.
        return group(17, 0xbb, static_cast<int>(r & 1) + 6);
    }
    if (T & 0x4000) {
        return group(18, 0x51, 0x3c);
    }
    if (T & 0x200) {
        return group(19, 0xba, r & 3);
    }
    if (T & 0x40) {
        return group(20, 0x92, 0);
    }
    if (T & 0x20) {
        return group(21, 0x51, 0x32);
    }
    if (T & 0x10000000) {
        return group(22, 0x51, 0x37);
    }
    if (T & 0x800) {
        return group(23, 0x91, g99 >> 5);
    }
    return none(24);
}

} // namespace

bool Read(const unsigned char *data, size_t size, sp::Preview *out, std::string *why)
{
    std::vector<unsigned char> blocks[kWanted];
    std::vector<unsigned char> extra; // a larger city's buildings from 4000 up, as its save holds them
    if (data && core::save::svx::IsOurs(data, size, kLargerMark)) {
        namespace svx = core::save::svx;
        svx::File f;
        std::string w;
        if (svx::Parse(data, size, kLargerMark, &f, &w) != svx::Check::Ok) {
            return Fail(why, "a larger city's save that does not check out: " + w);
        }
        data = nullptr;
        for (const svx::SectionView &s : f.sections) {
            if (s.kind == svx::Kind::Blocks) {
                data = s.data;
                size = s.size;
            }
            else if (s.kind == svx::Kind::Records && s.table == 35 && s.recordSize == 280 && s.first >= 4000 &&
                     s.first < 64000) {
                std::vector<unsigned char> u;
                if (!svx::Unpack(s, &u, &w)) {
                    return Fail(why, w);
                }
                const size_t at = static_cast<size_t>(s.first - 4000) * 280;
                if (extra.size() < at + u.size()) {
                    extra.resize(at + u.size(), 0);
                }
                std::memcpy(extra.data() + at, u.data(), u.size());
            }
        }
    }
    if (!data || !ReadBlocks(data, size, blocks, why)) {
        return false;
    }
    const int extraBuildings = static_cast<int>(extra.size() / 280);
    auto block = [&](int b) { return blocks[WantIndex(b)].data(); };
    sp::Preview p;
    const unsigned char *c4 = block(4), *c7 = block(7), *c9 = block(9);
    p.funds = I32(c4 + 0xc);
    p.population = I32(c4 + 0x24);
    p.year = I32(block(5));
    p.month = I32(block(6));
    if (p.month < 0 || p.month > 11) {
        return Fail(why, "month " + std::to_string(p.month));
    }
    // The player's city: the first with +0 != 0 and +2 == 0 (player_city_index 0x4621e0); its name is text +3 of
    // group 21, or the string at +0x1f9 when +3 is 0xff.
    bool found = false;
    for (int i = 0; i < 22 && !found; ++i) {
        const unsigned char *r = c7 + 572 * i;
        if (r[0] != 0 && r[2] == 0) {
            found = true;
            if (r[3] == 0xff) {
                p.city.assign(reinterpret_cast<const char *>(r + 0x1f9), strnlen(reinterpret_cast<const char *>(r + 0x1f9), 32));
            }
            else {
                p.cityText = r[3];
            }
        }
    }
    p.campaign.assign(reinterpret_cast<const char *>(c9 + 0x6a1), strnlen(reinterpret_cast<const char *>(c9 + 0x6a1), 64));
    p.mission = I32(c9 + 0x650);
    if (U32(block(138)) == 1 && I16(c9 + 0x288) == 1) {
        p.gameFlags |= kScienceNames;
    }
    const int32_t rotation = I32(block(36));
    p.rotation = (rotation == 2 || rotation == 4 || rotation == 6) ? rotation : 0;
    p.mapWidth = I32(c9 + 0x2c);
    p.mapHeight = I32(c9 + 0x30);
    if (p.mapWidth < 1 || p.mapWidth > kGrid || p.mapHeight < 1 || p.mapHeight > kGrid) {
        return Fail(why, "map " + std::to_string(p.mapWidth) + " x " + std::to_string(p.mapHeight));
    }

    // The minimap: the map centred in the 228 x 228 grid, row by row as the game draws it.
    const unsigned char *edge = block(15), *bgrid = block(16), *terrain = block(17), *bits = block(20),
                        *anim = block(21), *rnd = block(22), *b35 = block(35), *g99 = block(99), *g102 = block(102),
                        *g109 = block(109);
    const int ox = (kGrid - p.mapWidth) / 2, oy = (kGrid - p.mapHeight) / 2;
    p.tiles.reserve(static_cast<size_t>(p.mapWidth) * p.mapHeight);
    for (int y = oy; y < oy + p.mapHeight; ++y) {
        for (int x = ox; x < ox + p.mapWidth; ++x) {
            const int g = y * kGrid + x;
            const uint32_t T = U32(terrain + 4 * g);
            Tile t;
            if (T & 0x80000) { // outside the map's edge
                t.kind = Tile::Group;
                t.rule = 1;
                t.value = 0x97;
            }
            else if (const int b = I16(bgrid + 2 * g); b != 0 && (T & 8)) {
                if (!(edge[g] & 0x40)) {
                    t.rule = 32; // a building's other tile: its main tile's picture covers it
                }
                else if (b < 0 || b >= 4000 + extraBuildings) {
                    t.rule = 34; // not a building's number
                }
                else {
                    t.kind = Tile::Building;
                    t.rule = 30;
                    const unsigned char *rec = b < 4000 ? b35 + 280 * b : extra.data() + 280 * (b - 4000);
                    t.value = static_cast<uint16_t>(I16(rec + 0x10));
                    t.size = bits[g] & 0xf;
                    t.flags = static_cast<uint8_t>((I16(rec + 0x4a) != 0 ? Tile::Tint : 0) |
                                                   ((T & 0x10000000) ? Tile::NoPicture : 0));
                }
            }
            else {
                t = Terrain(T, rnd[g], anim[g], g99[g], g102[g], g109[g]);
            }
            p.tiles.push_back(t);
        }
    }
    *out = std::move(p);
    return true;
}

// The minimap's pictures (minimap_draw 0x454980): a group n is the n-th entry of pak 1's group table, which is
// Zeus_Interface.sg3's header group n + 1 (0x12bc830); a building type's picture is the table at 0x5f6384 + type x
// 0x20 (0..0xdc: pak << 9 | group, < 1 or from 0x80000000 none; 0x4548c0), whose group is the header's group as it
// is; a type without one draws group 0x51 + 0x37 or + 0x3c.
core::options::save_minimap::Sg3Setup MinimapSetup(const std::wstring &gameDir, uint32_t (*read32)(uint32_t address))
{
    constexpr uint32_t kTypes = 0x5f6384;
    constexpr int kTypeCount = 0xdd;
    std::vector<uint32_t> types(kTypeCount);
    for (int t = 0; t < kTypeCount; ++t) {
        types[t] = read32(kTypes + 0x20u * t);
    }
    // Poseidon's maps (science_names 0x4200f0) draw the types whose value is 0x26e / 0x23b with pack 52's header
    // groups 0x68 / 0x69 (0x4548c0); terrain rule 13 draws pack 52's pictures too.
    using S = core::options::save_minimap::Sg3Setup;
    return S(gameDir + L"DATA\\Zeus_Interface.sg3", 1, 0x51, 1, std::move(types),
             {S::Pack{kPoseidonPack, gameDir + L"DATA\\Poseidon_Loaded.sg3"}},
             {S::Swap{kScienceNames, 0x26e, kPoseidonPack << 9 | 0x68},
              S::Swap{kScienceNames, 0x23b, kPoseidonPack << 9 | 0x69}});
}

std::string AdventureName(const std::string &stored)
{
    if (!stored.empty() && std::strchr("#&@[]^", stored[0])) {
        return stored.substr(1);
    }
    return stored;
}

} // namespace zeus::save_preview
