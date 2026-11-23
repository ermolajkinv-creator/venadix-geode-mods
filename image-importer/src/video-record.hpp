#pragma once
#include "video.hpp"
#include <iomanip>
#include <locale>
#include <sstream>

namespace mosaic::video {
inline std::string record(Control const& c, float x, float y, int layer) {
    std::ostringstream out;
    out.imbue(std::locale::classic());
    out << std::fixed << std::setprecision(6) << "1," << c.id << ",2," << x << ",3," << y
        << ",36,1,20," << layer << ",51," << c.target;
    if (c.id == 1049) out << ",56," << int(c.on);
    if (c.id == 1268) out << ",63," << c.time/double(second);
    if (c.member) out << ",57," << c.member << ",62,1";
    return out.str()+";";
}
}
