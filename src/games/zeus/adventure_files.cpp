// See adventure_files.h. The file's layout (Zeus.exe 2.1.4.0: adventure_read 0x425d00, the quick read of the kind
// 0x426340, the start of an adventure 0x42b230): 0x22a7, the version (4 bytes each), then blocks of fixed sizes; the
// kind at 0x49530 (0x428 less before version 0x17), 4 bytes, then five offsets of the maps in the same file, the first
// one the parent city's, the others the colonies'. Each mission's scenario is at 0x1be4 + index * 0x7f0, laid out as
// the block at 0x902928 in memory: the mission's record at +0x644.
#include "games/zeus/adventure_files.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <algorithm>
#include <cstring>
#include <map>

namespace zeus::adventure_files {
namespace {

constexpr DWORD kMagic = 0x22a7;
constexpr DWORD kFirstVersion = 2, kLastVersion = 0x1a; // adventure_read reads nothing below 2; 0x1a is what it writes
constexpr DWORD kKindAt = 0x49530, kOldShift = 0x428, kNewLayout = 0x17;
constexpr DWORD kEpisodesAt = 0x1be4, kEpisodeSize = 0x7f0, kNumberAt = 0x650, kOpeningAt = 0x69c;
constexpr int kEpisodes = 14, kFirstColony = 10;

// Folders found before, by base + name in lower case: the list's many names are looked up one by one right after it is
// made. An entry counts only while its file is there. The game calls from one thread.
std::map<std::string, std::string> g_folders;

std::string Lower(std::string s)
{
    for (char &c : s) {
        if (c >= 'A' && c <= 'Z') { // as the game compares names
            c = static_cast<char>(c + 0x20);
        }
    }
    return s;
}

bool Less(const std::string &a, const std::string &b)
{
    return Lower(a) < Lower(b);
}

bool FileThere(const std::string &path)
{
    const DWORD a = GetFileAttributesA(path.c_str());
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY) == 0;
}

// The entries matching pattern: the folders (without those whose name starts with a dot, as the game) or the files.
std::vector<std::string> Entries(const std::string &pattern, bool folders)
{
    std::vector<std::string> out;
    WIN32_FIND_DATAA d;
    const HANDLE h = FindFirstFileA(pattern.c_str(), &d);
    if (h == INVALID_HANDLE_VALUE) {
        return out;
    }
    do {
        const bool isFolder = (d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
        if (isFolder == folders && d.cFileName[0] != '.') {
            out.emplace_back(d.cFileName);
        }
    } while (FindNextFileA(h, &d));
    FindClose(h);
    std::sort(out.begin(), out.end(), &Less);
    return out;
}

bool UsualPlace(const std::string &base, const std::string &name)
{
    return FileThere(base + name + "\\" + name + ".pak") || FileThere(base + name + ".pak");
}

} // namespace

Found Find(const std::string &base, const std::string &name)
{
    Found f;
    if (name.empty()) {
        return f;
    }
    if (UsualPlace(base, name)) {
        f.where = Where::Usual;
        return f;
    }
    const std::string key = Lower(base + name);
    const auto it = g_folders.find(key);
    if (it != g_folders.end()) {
        if (FileThere(base + it->second + "\\" + name + ".pak")) {
            f.where = Where::Folder;
            f.folder = it->second;
            return f;
        }
        g_folders.erase(it);
    }
    for (const std::string &folder : Entries(base + "*", true)) {
        if (FileThere(base + folder + "\\" + name + ".pak")) {
            f.where = Where::Folder;
            f.folder = folder;
            g_folders[key] = folder;
            return f;
        }
    }
    return f;
}

std::string Redirect(const std::string &base, const std::string &name, const std::string &path)
{
    const std::string start = base + name + "\\" + name;
    if (name.empty() || path.size() <= start.size() || path.compare(0, start.size(), start) != 0 || FileThere(path)) {
        return {};
    }
    const Found f = Find(base, name);
    if (f.where != Where::Folder) {
        return {};
    }
    const std::string there = base + f.folder + "\\" + name + path.substr(start.size());
    return FileThere(there) ? there : std::string();
}

namespace {

// index -1: only the file's state.
State ReadPak(const std::string &path, int index, Episode *e)
{
    if (!FileThere(path)) {
        return State::Missing;
    }
    const HANDLE h = CreateFileA(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING,
                                 FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) {
        return State::Damaged;
    }
    const auto read = [h](DWORD at, void *to, DWORD size) {
        DWORD got = 0;
        return SetFilePointer(h, static_cast<LONG>(at), nullptr, FILE_BEGIN) == at &&
               ReadFile(h, to, size, &got, nullptr) && got == size;
    };
    DWORD head[2] = {0, 0};
    DWORD firstMap = 0;
    bool ok = read(0, head, sizeof(head)) && head[0] == kMagic && head[1] >= kFirstVersion && head[1] <= kLastVersion;
    if (ok) {
        const DWORD kindAt = head[1] < kNewLayout ? kKindAt - kOldShift : kKindAt;
        const DWORD size = GetFileSize(h, nullptr);
        ok = read(kindAt + 5, &firstMap, sizeof(firstMap)) && firstMap > kindAt && size != INVALID_FILE_SIZE &&
             firstMap < size;
        if (ok && index >= 0 && index < kEpisodes) {
            const DWORD at = kEpisodesAt + static_cast<DWORD>(index) * kEpisodeSize;
            unsigned char kind = 0;
            LONG map = 0;
            ok = read(kindAt, &kind, 1) && read(at + kNumberAt, &e->number, 4) &&
                 read(at + kOpeningAt, &e->opening, 4);
            const int slot = index == 0 ? 0 : index >= kFirstColony ? index - kFirstColony + 1 : -1; // of the five maps
            if (ok && slot >= 0) {
                ok = read(kindAt + 5 + 4 * static_cast<DWORD>(slot), &map, 4);
            }
            e->kind = kind;
            e->map = map > 0 && static_cast<DWORD>(map) > kindAt && static_cast<DWORD>(map) < size;
        }
    }
    CloseHandle(h);
    return ok ? State::Ok : State::Damaged;
}

// Where the game reads it from; empty: nowhere.
std::string PakPath(const std::string &base, const std::string &name)
{
    const Found f = Find(base, name);
    if (f.where == Where::None) {
        return {};
    }
    if (f.where == Where::Folder) {
        return base + f.folder + "\\" + name + ".pak";
    }
    const std::string own = base + name + "\\" + name + ".pak";
    return FileThere(own) ? own : base + name + ".pak";
}

} // namespace

State CheckFile(const std::string &path)
{
    return ReadPak(path, -1, nullptr);
}

Episode ReadEpisode(const std::string &base, const std::string &name, int index)
{
    Episode e;
    const std::string path = PakPath(base, name);
    e.state = path.empty() ? State::Missing : ReadPak(path, index, &e);
    return e;
}

State Check(const std::string &base, const std::string &name)
{
    const std::string path = PakPath(base, name);
    return path.empty() ? State::Missing : CheckFile(path);
}

std::vector<std::string> List(const std::string &base, std::vector<std::string> *notes)
{
    struct Place {
        std::string name, folder;
        bool own; // the folder has the adventure's name
        int more = 0;
    };
    std::map<std::string, Place> places; // by the name in lower case
    for (const std::string &folder : Entries(base + "*", true)) {
        for (const std::string &file : Entries(base + folder + "\\*.pak", false)) {
            if (file.size() <= 4 || Lower(file.substr(file.size() - 4)) != ".pak") {
                continue; // the pattern also finds longer extensions (by the short name)
            }
            const std::string name = file.substr(0, file.size() - 4);
            const bool own = Lower(name) == Lower(folder);
            const auto [it, fresh] = places.try_emplace(Lower(name), Place{name, folder, own});
            if (!fresh) {
                Place &p = it->second;
                ++p.more;
                if (own) {
                    p.name = name;
                    p.folder = folder;
                    p.own = true;
                }
            }
        }
    }
    std::vector<std::string> out;
    for (const auto &[key, p] : places) { // the map's order is the game's (stricmp)
        if (!p.own && FileThere(base + p.name + ".pak")) {
            if (notes) {
                notes->push_back("\"" + p.name + "\" in the folder \"" + p.folder +
                                 "\" is not listed: the game has an adventure of that name");
            }
            continue;
        }
        if (p.more > 0 && notes) {
            notes->push_back("\"" + p.name + "\" is in " + std::to_string(p.more + 1) + " folders: the one in \"" +
                             p.folder + "\" is used");
        }
        if (!p.own) {
            g_folders[Lower(base + p.name)] = p.folder;
        }
        out.push_back(p.name);
    }
    return out;
}

std::string ShownName(const std::string &name)
{
    constexpr std::size_t kLongest = 40;
    std::string s;
    for (char c : name) {
        if (!std::strchr("#&@[]^{}", c)) {
            s += c;
        }
    }
    if (s.size() > kLongest) {
        s = s.substr(0, kLongest - 3) + "...";
    }
    return s;
}

} // namespace zeus::adventure_files
