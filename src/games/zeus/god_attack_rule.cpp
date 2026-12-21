#include "games/zeus/god_attack_rule.h"

namespace zeus::god_attack {

Shot Decide(const GodState &before, const GodState &after, int launchFrame)
{
    if (!after.god || (after.action != kAttackAction && after.action != kVolleyAction) || after.counter == 0) {
        return Shot::None;
    }
    const bool confirmed = !before.god || before.action != after.action || before.counter != after.counter;
    if (!confirmed) {
        return Shot::None;
    }
    if (after.frame == 0) {
        return Shot::Game;
    }
    if (launchFrame >= 0 && after.frame > launchFrame) {
        return Shot::NoMissile;
    }
    return Shot::Ours;
}

} // namespace zeus::god_attack
