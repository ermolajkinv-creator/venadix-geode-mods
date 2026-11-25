#pragma once
#include <algorithm>
#include <cmath>
#include <iomanip>
#include <locale>
#include <sstream>

namespace winterlift {
// All dimensions in level units. A block is 30 units. The contact sensor sits
// above the thin solid so an approaching player can step onto the lift.
inline std::string generate(float x, float top, float width, double blocks, double seconds, bool followX,
                            int layer, int group) {
    if (!std::isfinite(x) || !std::isfinite(top) || !std::isfinite(width) || width <= 0 ||
        !std::isfinite(blocks) || std::abs(blocks) < .04 || std::abs(blocks) > 100 ||
        !std::isfinite(seconds) || seconds < .1 || seconds > 60 || group <= 0)
        return {};
    auto w = std::clamp(width, 30.f, 120.f);
    std::ostringstream out;
    out.imbue(std::locale::classic());
    out << std::fixed << std::setprecision(4);
    out << "1,1,2," << x << ",3," << top + 1.5f << ",20," << layer << ",57," << group << ",128," << w / 30.f
        << ",129,0.1,135,1,495,1,496,1;";
    out << "1,901,2," << x << ",3," << top + 23.f << ",20," << layer << ",36,1,11,1,51," << group << ",128,"
        << w / 30.f << ",10," << seconds << ",29," << std::lround(blocks * 30) << ",30,13,58," << followX
        << ';';
    return out.str();
}
} // namespace winterlift
