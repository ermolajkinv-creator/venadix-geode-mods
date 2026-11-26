#pragma once
#include <algorithm>
#include <cmath>

namespace winterlift {
// Compare the foot with the old support face, including the three-unit lip on older lifts.
inline bool onLift(double left, double right, double foot, double capLeft, double capRight, double face,
                   bool inverted, bool grounded) {
    if (std::min(right, capRight) <= std::max(left, capLeft))
        return false;
    double gap = inverted ? face - foot : foot - face;
    return gap >= (grounded ? -3.5 : -.5) && gap <= 1.;
}

// Only supply the vertical travel the native collision pass has not already applied.
inline double remainingTravel(double platformDelta, double playerDelta) {
    return platformDelta - std::clamp(playerDelta, std::min(0., platformDelta), std::max(0., platformDelta));
}
} // namespace winterlift
