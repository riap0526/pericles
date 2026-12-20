// The figures' animation timing inside a simulation tick (anim_clock.h).
#include "games/zeus/anim_clock.h"

namespace zeus::anim {

void Advance(Clock &c, std::uint32_t stepMs, unsigned char due[kTimers])
{
    c.now += stepMs;
    for (int i = 0; i < kTimers; ++i) {
        // Unsigned difference: correct across the clock's wrap-around (after about 49 days of game time).
        if (c.now - c.last[i] >= static_cast<std::uint32_t>(i) * kStepMs) {
            due[i] = 1;
            c.last[i] = c.now;
        }
        else {
            due[i] = 0;
        }
    }
}

GodSite ClassifyGodSite(const unsigned char found[kGodSiteBytes], const unsigned char expect[kGodSiteBytes])
{
    bool original = true;
    bool perTick = true;
    for (int i = 0; i < kGodSiteBytes; ++i) {
        original = original && found[i] == expect[i];
        perTick = perTick && found[i] == (i == kGodRatioAt ? 0 : expect[i]);
    }
    if (original) {
        return GodSite::Original;
    }
    return perTick ? GodSite::PerTick : GodSite::Other;
}

GodPlan PlanGodSites(GodSite first, GodSite second)
{
    if (first == GodSite::Original && second == GodSite::Original) {
        return GodPlan::Write;
    }
    if (first == GodSite::PerTick && second == GodSite::PerTick) {
        return GodPlan::AlreadyPerTick;
    }
    return GodPlan::Leave;
}

} // namespace zeus::anim
