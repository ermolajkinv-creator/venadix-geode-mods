#pragma once
#include "../../editor-layout/motion-route.hpp"
#include <algorithm>
#include <cmath>
#include <iomanip>
#include <locale>
#include <sstream>
#include <vector>

namespace winterdash {
using wintertools::motion::Point;
using wintertools::motion::Step;
enum class Mode { Keyframes, Moves };
struct Path {
    std::string records;
    size_t count = 0;
};

inline Path generate(Point orb, std::vector<Step> const& steps, Mode mode, int layer, int target, int start,
                     int animation, std::vector<int> const& moveGroups, int launchGroup,
                     double travelSeconds = 1., double normalPace = 0) {
    if (!std::isfinite(normalPace) || normalPace < 0 || steps.empty() ||
        steps.size() > wintertools::motion::maxKeys || !std::isfinite(orb.x) || !std::isfinite(orb.y) ||
        target <= 0 || start <= 0 || target == start || launchGroup <= 0 || launchGroup == start ||
        launchGroup == target || (mode == Mode::Moves && moveGroups.size() != steps.size()))
        return {};
    for (auto s : steps)
        if (!wintertools::motion::valid(s, .05))
            return {};
    std::ostringstream out;
    out.imbue(std::locale::classic());
    out << std::fixed << std::setprecision(4);
    size_t count = 0;
    auto object = [&](int id, Point at) {
        out << "1," << id << ",2," << at.x << ",3," << at.y << ",20," << layer << ",36,1";
        ++count;
    };
    Point launch{orb.x, orb.y - 45.};
    // A non-claiming Trigger Orb can share a tap with the native dash ring.
    // This also leaves the orb animation playable in an unmodded copy of GD.
    object(1594, orb);
    out << ",57," << target << ",51," << launchGroup << ",56,1,504,1,135,1;";
    if (mode == Mode::Keyframes) {
        if (!std::isfinite(travelSeconds) || travelSeconds < .05 || travelSeconds > 60)
            return {};
        auto keys = wintertools::motion::distanceKeys(steps, travelSeconds, normalPace);
        Point p = orb;
        for (size_t i = 0; i <= steps.size(); ++i) {
            object(3032, p);
            out << ",373," << animation << ",374," << i << ",51," << target << ",524,1";
            if (!i)
                out << ",57," << start;
            if (i < steps.size()) {
                auto s = steps[i];
                auto const& timing = keys[i];
                out << ",10," << std::setprecision(9) << timing.seconds << std::setprecision(4) << ",379,"
                    << static_cast<int>(timing.mode);
                if (timing.referenceOnly)
                    out << ",375,1";
                if (s.curved)
                    out << ",378,1";
                p.x += s.dx * 30;
                p.y += s.dy * 30;
            }
            out << ';';
        }
        // 76 selects the animation by its first keyframe's ordinary group.
        object(3033, launch);
        out << ",76," << start << ",51," << target << ",520,1,521,1,545,1,522,1,523,1,546,1,62,1,57,"
            << launchGroup << ';';
    } else {
        object(1268, launch);
        out << ",51," << start << ",63,0,62,1,57," << launchGroup << ';';
        double delay = 0;
        for (size_t i = 0; i < steps.size(); ++i) {
            auto s = steps[i];
            auto dx = std::lround(s.dx * 30), dy = std::lround(s.dy * 30);
            double duration =
                normalPace > 0 && (dx || dy) ? std::hypot(dx, dy) / (30 * normalPace) : s.seconds;
            Point bank{orb.x + double(i) * 30., orb.y - 90.};
            object(1268, bank);
            out << ",57," << start << ",62,1,51," << moveGroups[i] << ",63," << std::setprecision(9) << delay
                << std::setprecision(4) << ';';
            object(901, {bank.x, bank.y - 30.});
            out << ",57," << moveGroups[i] << ",62,1,51," << target << ",10," << std::setprecision(9)
                << duration << std::setprecision(4) << ",28," << dx << ",29," << dy << ",30,"
                << (normalPace > 0 ? 0 : 13) << ';';
            delay += duration;
        }
    }
    return {out.str(), count};
}
} // namespace winterdash
