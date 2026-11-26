#pragma once
#include "../../editor-layout/motion-route.hpp"
#include <iomanip>
#include <locale>
#include <sstream>

namespace winterlift {
using wintertools::motion::Step;
struct Lift {
    std::string records;
    size_t count = 0;
};
// The contact sensor stays at the boarding point. Only the cap and the
// selected object travel. Each spawned leg starts its successor after its duration.
inline Lift generate(float x, float top, float width, std::vector<Step> const& steps, bool classic, int layer,
                     int group, std::vector<int> const& legGroups) {
    if (!std::isfinite(x) || !std::isfinite(top) || !std::isfinite(width) || width <= 0 || steps.empty() ||
        steps.size() > wintertools::motion::maxKeys || group <= 0 ||
        legGroups.size() != (steps.size() == 1 ? 0 : steps.size()))
        return {};
    bool followX = classic;
    bool travels = false;
    for (auto s : steps) {
        if (!wintertools::motion::valid(s, .1))
            return {};
        bool horizontal = std::lround(s.dx * 30) != 0;
        if (horizontal)
            followX = false;
        travels |= horizontal || std::lround(s.dy * 30) != 0;
    }
    if (!travels)
        return {};
    auto w = std::clamp(width, 30.f, 120.f);
    std::ostringstream out;
    out.imbue(std::locale::classic());
    out << std::fixed << std::setprecision(4);
    out << "1,1,2," << x << ",3," << top + 1.5f << ",20," << layer << ",57," << group << ",128," << w / 30.f
        << ",129,0.1,135,1,495,1,496,1;";
    size_t count = 1;
    auto trigger = [&](int id, double tx, double ty) {
        out << "1," << id << ",2," << tx << ",3," << ty << ",20," << layer << ",36,1";
        ++count;
    };
    // A narrow sensor meets the feet at the lip of the cap.
    auto touch = [&] { out << ",11,1,128," << w / 30.f << ",129,0.1"; };
    if (steps.size() > 1) {
        trigger(1268, x, top + 4.5f);
        touch();
        out << ",51," << legGroups.front() << ",63,0;";
    }
    for (size_t i = 0; i < steps.size(); ++i) {
        auto s = steps[i];
        auto tx = x + 30. * i;
        if (steps.size() == 1) {
            trigger(901, x, top + 4.5f);
            touch();
        } else {
            trigger(901, tx, top - 60.f);
            out << ",62,1,57," << legGroups[i];
        }
        out << ",51," << group << ",10," << s.seconds << ",28," << std::lround(s.dx * 30) << ",29,"
            << std::lround(s.dy * 30) << ",30,13,58," << followX << ';';
        if (i + 1 < steps.size()) {
            trigger(1268, tx, top - 90.f);
            out << ",62,1,57," << legGroups[i] << ",51," << legGroups[i + 1] << ",63," << s.seconds << ';';
        }
    }
    return {out.str(), count};
}
} // namespace winterlift
