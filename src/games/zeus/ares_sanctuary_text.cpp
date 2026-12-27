#include "games/zeus/ares_sanctuary_text.h"

#include "core/diag/guard.h"
#include "core/lang/convert.h"
#include "core/log.h"
#include "games/zeus/ares_defends.h"
#include "games/zeus/options_text.h"

#include <cstring>

// Evidence (Zeus.exe 2.1.4.0, SHA256 382bcd28...0a57), read by disassembly:
//   0x582627: the god's number + 0x50 and 0x84 (132) pushed, call lang_get_string, add esp 8: __cdecl, the answer in eax.
//     One god has another index there at times (0x582620), by the same call.
//   The paragraph's buffer: esp + 0x248 of a frame of 0xa08 bytes (0x5813f0) and four pushes, so 2000 bytes; nothing checks it.
namespace zeus::ares_sanctuary_text {
namespace {

const Site kCall{"sanctuary_window_text_call", 0x582634, {0xe8, 0xb7, 0x55, 0xf8, 0xff, 0x8b, 0xf8, 0x83}};
constexpr DWORD kLangString = 0x507bf0; // hooked by games/zeus/keys: called at its address, so that hook is asked as well
constexpr int kGroup = 132, kAresDoes = 5 + 0x42, kAresGives = 5 + 0x50, kAresPrayer = 5 + 0x5e;
constexpr size_t kParagraph = 2000; // the paragraph's buffer: all three texts, ours, the spaces and the end
constexpr size_t kRoom = 1000;      // the game's second text and ours, with a space between them and the end

using LangString_fn = const char *(__cdecl *)(int, int);

core::diag::Feature g_feature{"Ares's sanctuary says that he fights invaders (games/zeus/ares_sanctuary_text)"};
char g_text[kRoom];

const char *GameText(int group, int index)
{
    return reinterpret_cast<LangString_fn>(kLangString + g_imageShift)(group, index);
}

struct Joining {
    size_t others; // the first and the third text
    const char *game;
    const char *joined;
};

// Before the second text is asked for: a text need not stay where it is when the next one is.
void Measure(void *p)
{
    const char *does = GameText(kGroup, kAresDoes);
    size_t n = does ? std::strlen(does) : 0;
    const char *prayer = GameText(kGroup, kAresPrayer);
    n += prayer ? std::strlen(prayer) : 0;
    static_cast<Joining *>(p)->others = n;
}

void Join(void *p)
{
    Joining &j = *static_cast<Joining *>(p);
    const core::lang::ForGame ours(core::lang::Tr(options_text::kAresFightsInvaders));
    const size_t a = std::strlen(j.game), b = std::strlen(ours.Get());
    if (a == 0 || b == 0 || a + 1 + b + 1 > kRoom || j.others + 2 + a + 1 + b + 1 > kParagraph) {
        return; // the game's own rather than a part of ours
    }
    std::memcpy(g_text, j.game, a);
    g_text[a] = ' ';
    std::memcpy(g_text + a + 1, ours.Get(), b + 1);
    j.joined = g_text;
}

const char *__cdecl Text(int group, int index)
{
    if (group != kGroup || index != kAresGives || !ares_defends::Active()) {
        return GameText(group, index);
    }
    Joining j{kParagraph, nullptr, nullptr};
    core::diag::Guarded(g_feature, &Measure, &j);
    j.game = GameText(group, index);
    if (j.game) {
        core::diag::Guarded(g_feature, &Join, &j);
    }
    return j.joined ? j.joined : j.game;
}

bool Redirect()
{
    BYTE code[5] = {0xe8, 0, 0, 0, 0};
    const DWORD at = kCall.address + g_imageShift;
    const DWORD rel = reinterpret_cast<DWORD>(&Text) - (at + 5);
    std::memcpy(code + 1, &rel, sizeof(rel));
    return core::site::PatchCode(at, code, sizeof(code));
}

} // namespace

void Attach()
{
    if (!Matches(kCall)) {
        core_log("zeus: Ares's sanctuary: %s does not match: the game's own text", kCall.name);
        core::diag::Disable(g_feature, "a site does not match");
        return;
    }
    if (!Redirect()) {
        core_log("zeus: Ares's sanctuary: the call could not be changed: the game's own text");
        core::diag::Disable(g_feature, "the call could not be changed");
    }
}

const char *__cdecl TextForTest(int group, int index)
{
    return Text(group, index);
}

bool RedirectForTest()
{
    return Redirect();
}

} // namespace zeus::ares_sanctuary_text
