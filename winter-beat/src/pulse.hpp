#pragma once
#include "take.hpp"
#include <iomanip>
#include <ostream>

namespace winterbeat {
inline void writePulse(std::ostream& out, float x, float y, int layer, unsigned red, unsigned green, unsigned blue,
                       int group, int channel) {
    // Native group-targeted RGB Pulse with exclusive envelopes for closely spaced beats.
    out << std::fixed << std::setprecision(4) << "1,1006,2," << x << ",3," << y << ",36,1,20," << layer << ",7,"
        << red << ",8," << green << ",9," << blue << std::setprecision(3) << ",45," << Take::attack / 1000.0
        << ",46," << Take::hold / 1000.0 << ",47," << Take::release / 1000.0 << ",48,0,51," << group
        << ",52,1,86,1,170," << channel << ';';
}
} // namespace winterbeat
