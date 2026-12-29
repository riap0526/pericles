// Offline test of games/zeus/save_preview (no DLL, no game): a save made here (a few blocks packed with the same
// PKWARE DCL code the reader unpacks with) read back; the file cut short at many places, wrong versions, sizes and
// lengths refused without reading past the end.
//
//   test_save_preview                        the checks above
//   test_save_preview --dump <dir> <file...> each file's preview as text into <dir>\<name>.tiles.txt (compared with
//                                            the reference reader's by hand; not part of the checks)
//   test_save_preview --minimap <dir> <game dir> <exe> <file...>  each file's minimap drawn with the game's pictures
//                                            (core/options/save_preview_dump.h MinimapFiles)
#include "games/zeus/save_preview.h"
#include "core/save/svx.h"

#include "core/options/save_preview_dump.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

extern "C" {
#include "core/zip.h"
}

namespace {

namespace sp = core::options::save_preview;
using Bytes = std::vector<unsigned char>;

int g_failed = 0;

void Check(bool ok, const char *what)
{
    std::printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
    if (!ok) {
        ++g_failed;
    }
}

constexpr int kTiles = 228 * 228;

void Put32(Bytes &b, size_t at, uint32_t v)
{
    std::memcpy(&b[at], &v, 4);
}

void Add32(Bytes &b, uint32_t v)
{
    b.resize(b.size() + 4);
    Put32(b, b.size() - 4, v);
}

// The element size and count of every block as the game has them (the preview's blocks; the others 4 x 1).
void SizeOf(int block, uint32_t *size, uint32_t *count)
{
    *size = 4;
    *count = 1;
    switch (block) {
    case 4: *size = 19184; break;
    case 7: *size = 572; *count = 22; break;
    case 9: *size = 2032; break;
    case 15: case 20: case 21: case 22: case 99: case 102: case 109: *size = 1; *count = kTiles; break;
    case 16: *size = 2; *count = kTiles; break;
    case 17: *size = 4; *count = kTiles; break;
    case 35: *size = 280; *count = 4000; break;
    default: break;
    }
}

struct Made {
    Bytes file;
    std::vector<size_t> blockAt; // where each block's data (or length) starts
};

// A save: block contents given for some blocks (packed), all others zeros.
Made MakeSave(const std::vector<std::pair<int, Bytes>> &contents, uint32_t version = 321)
{
    Made m;
    Bytes &f = m.file;
    f.assign(8 + 300 * 20, 0);
    Put32(f, 0, version);
    Put32(f, 4, 139);
    m.blockAt.assign(139, 0);
    for (int b = 3; b < 139; ++b) {
        uint32_t size, count;
        SizeOf(b, &size, &count);
        const size_t d = 8 + 20 * static_cast<size_t>(b);
        Put32(f, d, 1); // flagged: a length first
        Put32(f, d + 8, size);
        Put32(f, d + 12, count);
        m.blockAt[b] = f.size();
        const Bytes *body = nullptr;
        for (const auto &c : contents) {
            if (c.first == b) {
                body = &c.second;
            }
        }
        if (!body) {
            Add32(f, 0); // all zeros
            continue;
        }
        Bytes packed(body->size() + 4096);
        int len = static_cast<int>(packed.size());
        if (!zip_compress(body->data(), static_cast<int>(body->size()), packed.data(), &len)) {
            std::printf("FAIL: could not pack block %d\n", b);
            ++g_failed;
            Add32(f, 0);
            continue;
        }
        Add32(f, static_cast<uint32_t>(len));
        f.insert(f.end(), packed.begin(), packed.begin() + len);
    }
    return m;
}

Bytes Block(int block)
{
    uint32_t size, count;
    SizeOf(block, &size, &count);
    return Bytes(static_cast<size_t>(size) * count, 0);
}

// number: the building on the map (from 4000 up only a larger city's save has it).
Made Sample(int number = 5)
{
    Bytes c4 = Block(4), c5 = Block(5), c6 = Block(6), c7 = Block(7), c9 = Block(9), c16 = Block(16), c17 = Block(17),
          c15 = Block(15), c20 = Block(20), c35 = Block(35), c22 = Block(22);
    Put32(c4, 0xc, 12345);
    Put32(c4, 0x24, 678);
    Put32(c5, 0, static_cast<uint32_t>(-584));
    Put32(c6, 0, 10);
    // City 2 is the player's (+0 != 0, +2 == 0), named by its string; city 1 is not (+2 != 0).
    c7[572 * 1 + 0] = 1;
    c7[572 * 1 + 2] = 1;
    c7[572 * 2 + 0] = 1;
    c7[572 * 2 + 3] = 0xff;
    std::memcpy(&c7[572 * 2 + 0x1f9], "Sparta", 6);
    std::memcpy(&c9[0x6a1], "#Zeus and Europa", 16);
    Put32(c9, 0x650, 7);
    Put32(c9, 0x2c, 4); // a 4 x 2 map: x 112..115, y 113..114
    Put32(c9, 0x30, 2);
    const int ox = 112, oy = 113;
    auto g = [&](int x, int y) { return (oy + y) * 228 + ox + x; };
    Put32(c17, 4 * g(0, 0), 0x80000);           // outside the edge
    Put32(c17, 4 * g(1, 0), 8);                 // a building's main tile
    c16[2 * g(1, 0)] = static_cast<unsigned char>(number);
    c16[2 * g(1, 0) + 1] = static_cast<unsigned char>(number >> 8);
    c15[g(1, 0)] = 0x40;
    c20[g(1, 0)] = 2;
    c35[280 * 5 + 0x10] = 0x23;
    c35[280 * 5 + 0x4a] = 1;
    Put32(c17, 4 * g(2, 0), 8);                 // a building's other tile
    c16[2 * g(2, 0)] = 5;
    Put32(c17, 4 * g(3, 0), 1);                 // rule 8
    c22[g(3, 0)] = 2;
    Put32(c17, 4 * g(0, 1), 0x300000);          // rule 13: a picture of the Poseidon pack
    Put32(c17, 4 * g(1, 1), 0x2000000 | 0x800); // rule 23 (0x2000000 is outside the rules' mask 0x15374ae7)
    return MakeSave({{4, c4}, {5, c5}, {6, c6}, {7, c7}, {9, c9}, {15, c15}, {16, c16}, {17, c17}, {20, c20},
                     {22, c22}, {35, c35}});
}

bool Read(const Bytes &f, sp::Preview *p, std::string *why)
{
    return zeus::save_preview::Read(f.data(), f.size(), p, why);
}

void Checks()
{
    const Made m = Sample();
    sp::Preview p;
    std::string why;
    const bool ok = Read(m.file, &p, &why);
    Check(ok, ("the made save is read (" + why + ")").c_str());
    if (!ok) {
        return;
    }
    Check(p.funds == 12345 && p.population == 678, "funds and population from block 4");
    Check(p.year == -584 && p.month == 10, "year and month from blocks 5 and 6");
    Check(p.cityText < 0 && p.city == "Sparta", "the first city with +0 set and +2 clear, by its string");
    Check(p.campaign == "#Zeus and Europa" && p.mission == 7, "adventure and mission from block 9");
    Check(p.mapWidth == 4 && p.mapHeight == 2 && p.tiles.size() == 8, "the map's size and one tile each");
    if (p.tiles.size() == 8) {
        const sp::Tile *t = p.tiles.data();
        Check(t[0].kind == sp::Tile::Group && t[0].rule == 1 && t[0].value == 0x97, "outside the edge: group 0x97");
        Check(t[1].kind == sp::Tile::Building && t[1].value == 0x23 && t[1].size == 2 && t[1].flags == sp::Tile::Tint,
              "a building's main tile: its type, size and tint");
        Check(t[2].kind == sp::Tile::None && t[2].rule == 32, "a building's other tile: nothing");
        Check(t[3].kind == sp::Tile::Group && t[3].rule == 8 && t[3].value == 0x8e && t[3].add == 2,
              "rule 8 with the random byte");
        Check(t[4].kind == sp::Tile::Group && t[4].rule == 13 && t[4].value == (52 << 9 | 0x66),
              "rule 13: group 0x66 of pack 52 (Poseidon)");
        Check(t[6].rule == 3 && t[6].value == 0x8c, "plain ground: rule 3");
    }

    // Cut short anywhere: refused (each cut is a buffer of its own size, so a read past its end would read memory the
    // file does not have; every cut must fail).
    int accepted = 0;
    for (size_t n = 0; n < m.file.size(); n += (n < 8 + 300 * 20 ? 997 : 13)) {
        sp::Preview q;
        if (Read(Bytes(m.file.begin(), m.file.begin() + n), &q, &why)) {
            ++accepted;
        }
    }
    Check(accepted == 0, "a file cut short at any place is refused");

    Bytes bad = m.file;
    Put32(bad, 0, 320);
    Check(!Read(bad, &p, &why), "another version is refused");
    bad = m.file;
    Put32(bad, 4, 138);
    Check(!Read(bad, &p, &why), "another number of blocks is refused");
    bad = m.file;
    Put32(bad, 8 + 20 * 35 + 12, 3999);
    Check(!Read(bad, &p, &why), "a block of another size is refused (block 35)");
    bad = m.file;
    Put32(bad, m.blockAt[17], 0x7ffffff0);
    Check(!Read(bad, &p, &why), "a packed length past the end is refused");
    bad = m.file;
    Put32(bad, m.blockAt[17], 20);
    Check(!Read(bad, &p, &why), "a packed block that does not unpack to its size is refused");
    bad = m.file;
    Put32(bad, 8 + 20 * 8 + 12, 0x40000000);
    Check(!Read(bad, &p, &why), "a block too large is refused");
    Check(!Read(Bytes(), &p, &why) && !zeus::save_preview::Read(nullptr, 100, &p, &why), "no data is refused");

    // A larger city's save: the game's blocks from their section, building 4100 from the buildings' section.
    {
        namespace svx = core::save::svx;
        const Made big = Sample(4100);
        sp::Preview q;
        Check(Read(big.file, &q, &why) && q.tiles.size() == 8 && q.tiles[1].rule == 34,
              "a .sav with building 4100 on the map: not a building's number");
        Bytes records(280 * 101, 0);
        records[280 * 100 + 0x10] = 0x29;
        std::vector<svx::Section> sections;
        sections.push_back(svx::Pack(svx::Kind::Blocks, 0, 0, 0, big.file.data(), big.file.size(), nullptr));
        sections.push_back(svx::Pack(svx::Kind::Records, 35, 280, 4000, records.data(), records.size(), &svx::Implode));
        const Bytes larger = svx::Build(zeus::save_preview::kLargerMark, svx::Header{}, sections);
        q = sp::Preview{};
        Check(Read(larger, &q, &why) && q.city == "Sparta" && q.tiles.size() == 8 &&
                  q.tiles[1].kind == sp::Tile::Building && q.tiles[1].value == 0x29,
              "a larger city's save (.svx): read; building 4100 from its section on the minimap");
        // A made one, every sum right: the list shows a preview of it by itself, so it must not end the game.
        std::printf("(a section of 2 GB: without the check this program ends here)\n");
        sections[1].unpacked = 2147483520u;
        Check(!Read(svx::Build(zeus::save_preview::kLargerMark, svx::Header{}, sections), &q, &why),
              "a larger city's save whose records say they unpack to 2 GB: refused");
        Bytes cut = larger;
        cut[cut.size() - 2] ^= 1;
        Check(!Read(cut, &q, &why), "a larger city's save that does not check out: refused");
    }

    using zeus::save_preview::AdventureName;
    Check(AdventureName("#Zeus and Europa") == "Zeus and Europa" && AdventureName("^Atlantis") == "Atlantis" &&
              AdventureName("&a") == "a" && AdventureName("@a") == "a" && AdventureName("[a") == "a" &&
              AdventureName("]a") == "a",
          "an adventure's name: one leading mark of # & @ [ ] ^ left out");
    Check(AdventureName("##a") == "#a" && AdventureName("Zeus#") == "Zeus#" && AdventureName("").empty() &&
              AdventureName("-a") == "-a",
          "an adventure's name: only one mark, only at the start, no other character");
}

int DumpFiles(int argc, char **argv)
{
    const std::string dir = argv[2];
    int bad = 0;
    for (int i = 3; i < argc; ++i) {
        FILE *in = std::fopen(argv[i], "rb");
        if (!in) {
            std::printf("%s: cannot open\n", argv[i]);
            ++bad;
            continue;
        }
        Bytes data;
        unsigned char buf[65536];
        size_t n;
        while ((n = std::fread(buf, 1, sizeof buf, in)) > 0) {
            data.insert(data.end(), buf, buf + n);
        }
        std::fclose(in);
        std::string name = argv[i];
        const size_t slash = name.find_last_of("/\\");
        name = name.substr(slash == std::string::npos ? 0 : slash + 1);
        name = name.substr(0, name.rfind('.'));
        sp::Preview p;
        std::string why;
        if (!Read(data, &p, &why)) {
            std::printf("%s: no preview (%s)\n", name.c_str(), why.c_str());
            ++bad;
            continue;
        }
        FILE *out = std::fopen((dir + "\\" + name + ".tiles.txt").c_str(), "wb");
        if (!out) {
            ++bad;
            continue;
        }
        sp::Dump(p, out);
        std::fclose(out);
        std::printf("%s: %d x %d\n", name.c_str(), p.mapWidth, p.mapHeight);
    }
    return bad == 0 ? 0 : 1;
}

} // namespace

int main(int argc, char **argv)
{
    if (argc >= 3 && std::strcmp(argv[1], "--dump") == 0) {
        return DumpFiles(argc, argv);
    }
    if (argc >= 2 && std::strcmp(argv[1], "--minimap") == 0) {
        return sp::MinimapFiles(argc, argv, &zeus::save_preview::Read, &zeus::save_preview::MinimapSetup, 1);
    }
    Checks();
    std::printf(g_failed ? "%d FAILED\n" : "all passed\n", g_failed);
    return g_failed ? 1 : 0;
}
