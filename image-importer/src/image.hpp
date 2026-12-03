#pragma once
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace mosaic {
struct Pixel {
    std::uint8_t r, g, b, a;
    bool operator==(Pixel const&) const = default;
};
static_assert(sizeof(Pixel) == 4);
struct Image {
    int width = 0, height = 0;
    std::vector<Pixel> pixels;
};
struct Loaded {
    Image image;
    std::string error;
    Image source;
    int originalWidth = 0, originalHeight = 0;
};
struct Tile { int x, y, width, height; Pixel color; };
enum class Palette { Original, Arcade16, Pocket4, Winter };
struct Plan {
    Image preview;
    std::vector<Tile> tiles;
    // Dimensions in editor pixels before reducing detail to meet the object limit.
    int canvasWidth = 0, canvasHeight = 0;
    std::vector<std::uint8_t> opacityLevels;
    bool sourceColors = false;
    std::size_t objectCount() const { return tiles.size()+opacityLevels.size(); }
};
constexpr int maxSide = 128;
constexpr int sourceSide = 512;
Image resized(Image const& image, int longestSide);
Loaded load(std::filesystem::path const& path);
Plan plan(Image const& image, int longestSide, Palette palette = Palette::Original,
          std::size_t objectLimit = 0);
Plan sourcePlan(Image const& source, std::size_t objectLimit);
// Preserve the full raster grid for lettering that is already sized for the editor.
Plan nativePlan(Image const& image);
}
