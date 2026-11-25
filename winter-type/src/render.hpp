#pragma once
#include "../../image-importer/src/image.hpp"
#include <span>

namespace wintertype {
enum class Direction { Across, Down, Solid };
struct Lettering { mosaic::Plan plan; std::string error; };
Lettering render(std::span<const uint8_t> font, std::string const& text,
                 mosaic::Pixel from, mosaic::Pixel to, Direction direction);
}
