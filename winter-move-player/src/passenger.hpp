#pragma once
#include <algorithm>
#include <cmath>

namespace winterlift {
// Compare the foot with the old support face, including the three-unit lip on older lifts.
inline bool onLift(double left, double right, double foot, double capLeft, double capRight, double face,
                   bool inverted, bool grounded, double aboveFace = 1.) {
    if (std::min(right, capRight) <= std::max(left, capLeft))
        return false;
    double gap = inverted ? face - foot : foot - face;
    return gap >= (grounded ? -3.5 : -.5) && gap <= aboveFace;
}

// Ground flags can still describe the previous tick at takeoff.
inline bool canBoard(bool grounded, bool rising, bool movingUp, bool pending, bool departed) {
    if (pending || (rising && (!grounded || movingUp)))
        return false;
    return !departed || (grounded && !movingUp);
}

// Coordinates are relative to the actual moving cap, including the player's foot offset.
struct Seat {
    double x, y;
    bool nativeFollowX;

    struct Position {
        double x, y;
    };
    Position position(double capX, double capY, double playerX) const {
        return {nativeFollowX ? playerX : capX + x, capY + y};
    }
};
} // namespace winterlift
