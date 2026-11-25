#pragma once
#include "gradient.hpp"
#include <iomanip>
#include <locale>
#include <sstream>
#include <string>

namespace winterrainbow {
struct AreaPlan {
    std::string records;
    size_t count = 0;
};

class AreaWriter {
    std::ostringstream out;
    size_t count = 0;
    int layer;
    void object(int id, Point at) {
        out << "1," << id << ",2," << at.x << ",3," << at.y << ",20," << layer;
        ++count;
    }

public:
    explicit AreaWriter(int layer) : layer(layer) {
        out.imbue(std::locale::classic());
        out << std::fixed << std::setprecision(3);
    }
    void anchor(Point at, int group) {
        object(3638, at);
        out << ",57," << group << ",274," << group << ",135,1,64,1,67,1;"; // Invisible non-solid centre.
    }
    void colour(Point at, int channel, RGB rgb) {
        object(899, at);
        out << ",36,1,23," << channel << ",7," << int(rgb.r) << ",8," << int(rgb.g) << ",9," << int(rgb.b)
            << ",10,0,35,1,115,0;";
    }
    void tint(Point at, int target, int center, int channel, Axis axis, int length, bool sweep) {
        // GD multiplies distance on each side by ModFront/ModBack. Zero distance
        // in inward mode gives every member its full band colour, even after a Move.
        object(3010, at);
        out << ",36,1,51," << target << ",71," << center << ",260," << channel << ",262,"
            << (axis == Axis::Across ? 1 : 2) << ",222," << length << ",263," << int(sweep) << ",264,"
            << int(sweep) << ",265,1,276,1,283,1,280,1,281,1,115,1";
        out << ';';
    }
    void move(Point at, int center, Axis axis, int distance) {
        object(901, at);
        out << ",36,1,51," << center << ",10,1.5," << (axis == Axis::Across ? 28 : 29) << ',' << distance
            << ",115,2;";
    }
    AreaPlan finish() { return {out.str(), count}; }
};
} // namespace winterrainbow
