// See replay.h. Zeus.exe 2.1.4.0, SHA256 382bcd28...0a57, disassembled.
#include "games/zeus/replay.h"

#include "core/diag/autorun.h"
#include "core/diag/guard.h"
#include "core/lang/strings.h"
#include "core/log.h"
#include "core/options/menu_text.h"
#include "core/options/named_text.h"
#include "core/options/replay.h"
#include "core/save/autosave.h"
#include "core/save/replace.h"
#include "core/save/svx_files.h"
#include "core/ui/notice.h"
#include "games/zeus/adventure_files.h"
#include "games/zeus/autosave.h"
#include "games/zeus/before_read.h"
#include "games/zeus/game_menu.h"
#include "games/zeus/mission_start.h"
#include "games/zeus/options_text.h"
#include "games/zeus/save_svx.h"

#include <cstdio>
#include <cstring>
#include <string>

namespace zeus::replay {
namespace {

namespace af = zeus::adventure_files;
namespace ms = zeus::mission_start;
namespace files = core::save::svx_files;
using Answer = core::options::replay::Answer;

// Replay episode: no arguments, ret. A tutorial reads the save that comes with it; else, by the kind of game, the map
// file, "autosave_replay.sav" (through file_dialog_confirm 0x401860) or the mission's record in the save.
const Site kReplay{"file_menu_replay_episode", 0x421730, {0x83, 0xec, 0x64, 0x53, 0x56, 0x57, 0x68, 0x92}};
// Whether there is something to replay: no arguments, returns al, ret; its one caller (0x567900) keeps the answer for
// the lost mission's buttons.
const Site kAvailable{"replay_available", 0x4215e0, {0xa1, 0xc4, 0xa7, 0xf2, 0x00, 0x83, 0xec, 0x64}};
// The lost mission's button: fades the music out, then jumps to 0x421730. No arguments, ret; called through its button
// table (0x5eefac).
const Site kLostButton{"lost_mission_replay", 0x5678c0, {0xb9, 0xa0, 0xbe, 0xf9, 0x00, 0xe8, 0xd6, 0x0d}};
// (mission from 0, 1: read the adventure's file again): the mission's record or 0; __cdecl, 2 arguments, ret.
const Site kRecord{"adventure_mission_record", 0x42b480, {0x8a, 0x44, 0x24, 0x08, 0x84, 0xc0, 0x74, 0x1d}};
// (record): the mission's briefing, screen 0x35, whose button starts it; __cdecl, 1 argument, ret.
const Site kBriefing{"mission_briefing", 0x420370, {0xe8, 0x8b, 0xdf, 0x10, 0x00, 0x8b, 0x4c, 0x24}};
// The two clears of the go-to records of a city that is left (New adventure 0x401170 and a load call both): no
// arguments, ret.
const Site kClearGoTo1{"goto_records_clear", 0x40ffb0, {0x56, 0x57, 0x33, 0xff, 0xbe, 0x48, 0x5e, 0x66}};
const Site kClearGoTo2{"goto_records_clear_2", 0x40ffd0, {0x56, 0x57, 0x33, 0xff, 0xbe, 0x48, 0x5e, 0x66}};
// The menus' music, as New adventure and the game between two missions start it: __thiscall (0xf97000), no
// arguments, ret.
const Site kMenuMusic{"music_play_menu", 0x5a3170, {0x81, 0xec, 0x04, 0x01, 0x00, 0x00, 0x8d, 0x44}};
constexpr DWORD kMusicState = 0xf97000;
// The folder of the map files, with the '\' at the end: no arguments, ret (it reads ecx only as a counter).
const Site kMapFolder{"map_folder", 0x423350, {0xa0, 0xdd, 0xa6, 0xf2, 0x00, 0x56, 0x3c, 0x3d}};
// "save\<player>": no arguments, ret.
const Site kSaveDir{"save_dir_path", 0x586410, {0x56, 0x57, 0xbf, 0x1c, 0xb9, 0x63, 0x00, 0x83}};

using Void_fn = void(__cdecl *)();
using Available_fn = bool(__cdecl *)();
using Record_fn = void *(__cdecl *)(int, int);
using Briefing_fn = void(__cdecl *)(void *);
using Music_fn = void(__thiscall *)(void *);
using Text_fn = const char *(__cdecl *)();

Void_fn o_Replay = nullptr, o_LostButton = nullptr;
Available_fn o_Available = nullptr;

constexpr DWORD kName = 0xf2a992;      // the current adventure's name
constexpr DWORD kMapName = 0xf2a258;   // the map file's name, without ".map"
constexpr std::size_t kNameRoom = 260;
constexpr DWORD kScenario = 0x902928;
const Var<int> kFromMap{0xf2a7c4};             // not 0: the city is from a map file
const Var<unsigned char> kGameKind{0x6a9c9c};  // 1: an adventure
const Var<signed char> kEpisode{0xf2a7b0};     // the mission, from 0; the colonies 10 to 13
const Var<signed char> kHomeEpisode{0xf2a7b2}; // the mission before it, whose city is a colony's home
const Var<unsigned char> kLastKind{0x6f3c80};  // the adventure's kind as last read (the game asks it without a file)
const Var<unsigned char> kScreen{0xf2a6dd};
const Var<char> kSidebarDialog{0xfa0428};
const Var<char> kRedraw{0xf2a6ce};
// What the game sets to 0 between two missions (0x4219f3) and in New adventure: the city governed on after its mission
// was won (it could not be won or lost any more), the building tool, the overlay and what it was before.
const Var<int> kGovernedOn{0xfeaf28}, kGovernedOn2{0xfeaf2c}, kBuildTool{0x665dcc}, kPlacing{0xda2374},
    kOverlay{0xfa05f0}, kOverlayBefore{0xfa05f4};
// Whether the city is one of Atlantis (Poseidon): of the city, set when its mission begins, and of the adventure's file
// as last read. The files of the first game (version below 0x15) do not have it, and the game keeps what the file read
// before said (0x426186): their missions would begin again with the value of any adventure looked at in between.
const Var<short> kCityAtlantis{0x902bb0};
const Var<int> kFileAtlantis{0x776f28};
// The tutorials' files and the saves that come with them: two groups of eight names, 0x104 bytes each.
constexpr DWORD kTutorialFiles[] = {0x65c508, 0x65cd28}, kTutorialSaves[] = {0x65d548, 0x65dd68};
constexpr int kTutorials = 8, kTutorialSize = 0x104;

const char kReplayFile[] = "autosave_replay.sav"; // text group 53, 0

core::diag::Feature g_feature{"Replay map of the saved mission (games/zeus/replay)"};
core::diag::Feature g_boxFeature{"the box that says why a mission can't be replayed (games/zeus/replay)"};
bool g_attached = false;

bool On()
{
    // Without the game's box a mission that cannot be replayed would do nothing at all: the game's own way then.
    return g_attached && core::diag::Enabled(g_feature) && core::diag::Enabled(g_boxFeature) && game_menu::Available();
}

std::string Text(DWORD address, std::size_t room = kNameRoom)
{
    const char *s = At<char>(address);
    return std::string(s, strnlen(s, room));
}

std::string Folder()
{
    return core::save::autosave::Join(Function<Text_fn>(kSaveDir)(), "");
}

bool ReadSave(const std::string &path, ms::File *out)
{
    save_svx::Blocks b;
    if (!save_svx::ReadSave(path, &b)) {
        return false;
    }
    out->bytes = std::move(b.bytes);
    out->scenario = std::move(b.scenario);
    out->ours = b.ours;
    out->refusal = b.refusal;
    return true;
}

ms::Mission Playing()
{
    return ms::Read(At<unsigned char>(kScenario));
}

enum class Way {
    Game,      // as the game does it
    Start,     // the save of the mission's start
    Adventure, // from the adventure's file
    None,
};

struct Plan {
    Way way = Way::Game;
    Answer answer = Answer::Yes();
    const char *why = ""; // for the log
    ms::Mission mission;
    ms::Found start;
    af::State pak = af::State::Ok;
};

void Cannot(Plan *p, Answer answer)
{
    p->way = Way::None;
    p->answer = std::move(answer);
}

// A tutorial: the save that comes with it, looked for as the game does (0x5be5f0: the file's name in its tables).
void Tutorial(Plan *p, const std::string &name)
{
    p->why = "a tutorial";
    for (int group = 0; group < 2; ++group) {
        for (int i = 0; i < kTutorials; ++i) {
            if (Text(kTutorialFiles[group] + i * kTutorialSize) != name + ".pak") {
                continue;
            }
            const std::string save = Text(kTutorialSaves[group] + i * kTutorialSize);
            if (!core::save::replace::Exists(af::kBase + save)) {
                Cannot(p, Answer::MissingFile(save, "Adventures"));
            }
            return;
        }
    }
}

// The name of a folder's last part, as Windows shows it (the game's own text for the maps' folder is in lower case).
std::string FolderName(std::string path)
{
    while (!path.empty() && path.back() == '\\') {
        path.pop_back();
    }
    const std::size_t cut = path.rfind('\\');
    path = cut == std::string::npos ? path : path.substr(cut + 1);
    if (!path.empty() && path[0] >= 'a' && path[0] <= 'z') {
        path[0] = static_cast<char>(path[0] - 0x20);
    }
    return path;
}

void FromMapFile(Plan *p)
{
    p->why = "a city from a map file";
    if (!Original(o_Available, kAvailable)()) {
        const char *folder = Function<Text_fn>(kMapFolder)();
        Cannot(p, Answer::MissingFile(Text(kMapName, 64) + ".map", FolderName(folder ? folder : "")));
    }
}

Answer Damaged(const std::string &name)
{
    return Answer::Other(core::options::NamedText(options_text::kAdventureDamaged, name));
}

// The parent city's file holds the city this colony was founded from: the same adventure, the mission before it, and
// the year and money the colony began with, which the game took from that city.
bool HomeIsThere(const ms::Mission &colony, const char **refusal)
{
    save_svx::Blocks b;
    if (!save_svx::ReadParent(&b)) {
        return false;
    }
    if (b.scenario.size() != ms::kScenarioSize) {
        *refusal = b.refusal;
        return false;
    }
    const ms::Mission home = ms::Read(b.scenario.data());
    const bool same = _stricmp(home.adventure.c_str(), colony.adventure.c_str()) == 0 &&
                      home.number - 1 == *kHomeEpisode && b.year == colony.year && b.money == colony.funds;
    if (!same) {
        core_log("replay: the parent city's file is of \"%s\", mission %d, year %d, money %d: not this colony's home "
                 "(mission %d, year %d, money %d)",
                 home.adventure.c_str(), home.number, b.year, b.money, *kHomeEpisode + 1, colony.year, colony.funds);
        return false;
    }
    *refusal = b.refusal;
    return b.refusal == nullptr;
}

void Decide(Plan *p)
{
    const std::string name = Text(kName);
    const int episode = *kEpisode;
    const af::Episode pak = af::ReadEpisode(af::kBase, name, episode);
    p->pak = pak.state;
    // In the game's own order (0x421730).
    if (pak.state == af::State::Ok && pak.kind == af::kTutorial) {
        Tutorial(p, name);
        return;
    }
    if (*kFromMap != 0) {
        FromMapFile(p);
        return;
    }
    if (*kGameKind != 1) {
        p->why = "not an adventure's mission";
        return;
    }
    p->mission = Playing();
    p->start = ms::Find(Folder(), kReplayFile, p->mission, &ReadSave);
    if (p->start.found) {
        p->way = Way::Start;
        return;
    }
    const char *refusal = p->start.refusal;
    const bool colony = p->mission.opening == ms::kColony;
    if (p->mission.opening == ms::kOwnMap || colony) {
        const bool inFile = pak.state == af::State::Ok && pak.map && pak.number == p->mission.number &&
                            pak.opening == p->mission.opening && episode == p->mission.number - 1;
        const char *homeRefusal = nullptr;
        if (inFile && (!colony || HomeIsThere(p->mission, &homeRefusal))) {
            p->way = Way::Adventure;
        }
        else if (refusal || homeRefusal) {
            Cannot(p, Answer::Other(refusal ? refusal : homeRefusal));
        }
        else if (inFile) {
            Cannot(p, Answer::MissingCity());
        }
        else if (pak.state == af::State::Missing) {
            Cannot(p, Answer::MissingFile(p->mission.adventure + ".pak", "Adventures"));
        }
        else {
            Cannot(p, Damaged(p->mission.adventure));
        }
        return;
    }
    Cannot(p, refusal ? Answer::Other(refusal) : Answer::MissingCity());
}

void DecideBody(void *p)
{
    Decide(static_cast<Plan *>(p));
}

// ---- what the player sees

struct Say {
    const core::options::NamedText &text;
};

void SayNow(void *p)
{
    game_menu::ShowMessage(core::lang::Tr(core::options::menu_text::kReplayCant), static_cast<Say *>(p)->text);
}

// An automatic run has nobody to close the box: only the log, unless it asks for the box (to take its picture).
bool BoxAllowed()
{
    char v[8] = "";
    return !core::diag::autorun::Requested() ||
           (GetEnvironmentVariableA("IMPRESSIONS_REPLAY_BOX", v, sizeof(v)) != 0 && std::strcmp(v, "show") == 0);
}

void Tell(const core::options::NamedText &text)
{
    core_log("replay: not possible: %s", text.ForLog().c_str());
    if (!BoxAllowed()) {
        return;
    }
    Say say{text};
    core::diag::Restore undo;
    undo.Save(kScreen.ptr()); // the box runs on a screen of its own
    if (!core::diag::Guarded(g_boxFeature, &SayNow, &say, &undo)) {
        *kRedraw = 1;
    }
}

// ---- the replays

// The game's own replay; a save that our reader refuses leaves the player where they were (false).
bool GameReplay()
{
    const BeforeRead before;
    save_svx::HoldRefusal();
    Original(o_Replay, kReplay)();
    save_svx::RefusedSave r;
    if (save_svx::TakeRefusal(&r)) {
        before.PutBack();
        core_log("replay: \"%s\" not read; still at screen 0x%02x", r.path.c_str(), before.screen);
        Tell(r.text);
        return false;
    }
    return true;
}

struct Put {
    const Plan *plan;
    std::string path, why;
    bool done = false;
};

void PutBody(void *p)
{
    Put &a = *static_cast<Put *>(p);
    const ms::Found &s = a.plan->start;
    const std::string folder = Folder();
    if (a.plan->mission.opening != ms::kOwnMap && !s.kept) {
        // Found elsewhere: from now on this start is kept too.
        std::string why;
        if (!core::save::replace::Exists(folder + ms::KeptName(a.plan->mission)) &&
            !ms::Keep(folder, a.plan->mission, s.file, &why)) {
            core_log("replay: the start is not kept: %s", why.c_str());
        }
    }
    if (s.current) {
        a.path = s.path;
        a.done = true;
        return;
    }
    const int keep = core::save::autosave::Now().keep;
    a.done = ms::PutInPlace(folder, kReplayFile, s.file, keep, &a.path, &a.why);
    if (a.done) {
        core_log("replay: \"%s\" put in place as \"%s\"%s%s", s.path.c_str(), a.path.c_str(), a.why.empty() ? "" : "; ",
                 a.why.c_str());
    }
}

void FromStart(const Plan &p)
{
    Put a{&p, {}, {}};
    if (!core::diag::Guarded(g_feature, &PutBody, &a)) {
        core_log("replay: an error while the start was put in place: nothing replayed");
        return;
    }
    if (!a.done) {
        core_log("replay: \"%s\" could not be put in place: %s", p.start.path.c_str(), a.why.c_str());
        Tell(core::lang::Tr(core::ui::notice::kSaveDiskFull));
        return;
    }
    // Without the adventure's file the game takes the kind of the adventure it read last: not for a tutorial's.
    if (p.pak == af::State::Missing && *kLastKind == af::kTutorial) {
        *kLastKind = 1;
    }
    core_log("replay: \"%s\", mission %d (year %d, money %d): from its start \"%s\"", p.mission.adventure.c_str(),
             p.mission.number, p.mission.year, p.mission.funds, a.path.c_str());
    save_svx::ChooseFile(a.path); // this one of the two of its name
    const bool read = GameReplay();
    save_svx::ChooseFile("");
    if (read) {
        const ms::Mission now = Playing();
        core_log("replay: the city now: \"%s\", mission %d (year %d, money %d)%s", now.adventure.c_str(), now.number,
                 now.year, now.funds, ms::Same(p.mission, now) ? "" : ": NOT the mission asked for");
    }
}

struct Reopen {
    int episode;
    core::diag::Restore *undo;
    bool done = false;
};

void ReopenBody(void *p)
{
    Reopen &a = *static_cast<Reopen *>(p);
    a.undo->Set(kFileAtlantis.ptr(), *kCityAtlantis); // stays only where the file does not say it
    void *record = Function<Record_fn>(kRecord)(a.episode, 1);
    if (!record) {
        return;
    }
    a.undo->Save(kScreen.ptr());
    a.undo->Set(kSidebarDialog.ptr(), 0);
    for (const Var<int> *v : {&kGovernedOn, &kGovernedOn2, &kBuildTool, &kPlacing, &kOverlay, &kOverlayBefore}) {
        a.undo->Set(v->ptr(), 0);
    }
    Function<Void_fn>(kClearGoTo1)();
    Function<Void_fn>(kClearGoTo2)();
    Function<Briefing_fn>(kBriefing)(record);
    Function<Music_fn>(kMenuMusic)(At<void>(kMusicState));
    *kRedraw = 1;
    a.done = true;
}

void FromAdventure(const Plan &p)
{
    core_log("replay: \"%s\", mission %d: no save of its start; from the adventure's file", p.mission.adventure.c_str(),
             p.mission.number);
    core::diag::Restore undo;
    Reopen a{p.mission.number - 1, &undo};
    if (!core::diag::Guarded(g_feature, &ReopenBody, &a, &undo)) {
        *kRedraw = 1;
        core_log("replay: an error while the mission was opened again: nothing replayed");
        return;
    }
    if (!a.done) {
        Tell(Damaged(p.mission.adventure).Text());
    }
}

void __cdecl Replay_detour()
{
    Plan p;
    if (!On() || !core::diag::Guarded(g_feature, &DecideBody, &p)) {
        Original(o_Replay, kReplay)();
        return;
    }
    switch (p.way) {
    case Way::Game:
        core_log("replay: the game's own (%s)", p.why);
        GameReplay();
        break;
    case Way::Start: FromStart(p); break;
    case Way::Adventure: FromAdventure(p); break;
    case Way::None: Tell(p.answer.Text()); break;
    }
}

bool __cdecl Available_detour()
{
    return On() || Original(o_Available, kAvailable)();
}

void __cdecl LostButton_detour()
{
    Plan p;
    if (On() && core::diag::Guarded(g_feature, &DecideBody, &p) && p.way == Way::None) {
        Tell(p.answer.Text());
        return;
    }
    Original(o_LostButton, kLostButton)();
}

// Replay map, before its question.
Answer Check()
{
    Plan p;
    if (!On() || !core::diag::Guarded(g_feature, &DecideBody, &p)) {
        return Answer::Yes();
    }
    return p.answer;
}

// ---- the start kept

void KeepBody(void *)
{
    const ms::Mission m = Playing();
    if (*kFromMap != 0 || m.adventure.empty() || m.opening == ms::kOwnMap) {
        return; // a map of its own is always in the adventure's file
    }
    const std::string folder = Folder();
    const std::string path = files::Pick(folder + kReplayFile, "", files::Pair(".sav", files::kSave));
    ms::File file;
    std::string why = "it is not there";
    bool ok = ReadSave(path, &file);
    if (ok && (file.refusal || file.scenario.size() != ms::kScenarioSize ||
               !ms::Same(m, ms::Read(file.scenario.data())))) {
        ok = false;
        why = file.refusal ? file.refusal : "it is another mission's (it was not written now)";
    }
    ok = ok && ms::Keep(folder, m, file, &why);
    core_log("replay: the start of \"%s\", mission %d (year %d, money %d) %s%s", m.adventure.c_str(), m.number,
             m.year, m.funds, ok ? "kept as " : "NOT kept: ", ok ? ms::KeptName(m).c_str() : why.c_str());
}

void MissionSaved()
{
    if (On()) {
        core::diag::Guarded(g_feature, &KeepBody, nullptr);
    }
}

} // namespace

void Attach()
{
    if (!game_menu::Available()) {
        core_log("replay: the game menu (its box) is not available: Replay map as the game has it");
        return;
    }
    // 0x421730's first bytes were checked by the game menu too, before this hook.
    const Site *sites[] = {&kReplay,     &kAvailable,  &kLostButton, &kRecord,  &kBriefing,
                           &kClearGoTo1, &kClearGoTo2, &kMenuMusic,  &kMapFolder, &kSaveDir};
    for (const Site *s : sites) {
        if (!Matches(*s)) {
            core::diag::Disable(g_feature, "a function of the game does not match");
            core_log("replay: %s at 0x%lx does not match: Replay map as the game has it", s->name,
                     static_cast<unsigned long>(s->address));
            return;
        }
    }
    // One that fails leaves the feature off: the hooks before it only call the game's functions.
    if (!Install(kReplay, &Replay_detour, o_Replay) || !Install(kAvailable, &Available_detour, o_Available) ||
        !Install(kLostButton, &LostButton_detour, o_LostButton)) {
        core::diag::Disable(g_feature, "a hook could not be installed");
        return;
    }
    AttachForTest();
    core_log("replay: Replay map starts the mission of the city again, or says what is missing");
}

void AttachForTest()
{
    g_attached = true;
    game_menu::SetReplayCheck(&Check);
    zeus::autosave::OnMissionSaved(&MissionSaved);
}

void MissionSavedForTest()
{
    MissionSaved();
}

const Detour *Detours(int *count)
{
    static const Detour kDetours[] = {
        {&kReplay, reinterpret_cast<void *>(&Replay_detour)},
        {&kAvailable, reinterpret_cast<void *>(&Available_detour)},
        {&kLostButton, reinterpret_cast<void *>(&LostButton_detour)},
    };
    *count = static_cast<int>(sizeof(kDetours) / sizeof(kDetours[0]));
    return kDetours;
}

} // namespace zeus::replay
