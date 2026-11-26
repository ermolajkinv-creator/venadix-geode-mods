#pragma once
#include <algorithm>
#include <cmath>

namespace winterdash {
// Both GD clocks are in simulation seconds. An editor or a simulated player can
// tick just one of them. Use absolute elapsed time to avoid counting a tick twice.
struct DashClock {
    double playerStart = 0, levelStart = 0, base = 0, elapsed = 0;
    void rebase(double player, double level) {
        playerStart = player;
        levelStart = level;
        base = elapsed;
    }
    double tick(double player, double level) {
        double next = elapsed;
        if (std::isfinite(player))
            next = std::max(next, base + (player - playerStart));
        if (std::isfinite(level))
            next = std::max(next, base + (level - levelStart));
        auto delta = next - elapsed;
        elapsed = next;
        return delta;
    }
};
// GJBaseGameLayer uses these PlayerObject speed values when writing a StartPos.
inline int speedPortal(float playerSpeed) {
    if (playerSpeed == .7f)
        return 1;
    if (playerSpeed == 1.1f)
        return 2;
    if (playerSpeed == 1.3f)
        return 3;
    if (playerSpeed == 1.6f)
        return 4;
    return 0;
}
} // namespace winterdash
