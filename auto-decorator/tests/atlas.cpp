#include "../src/accents.hpp"
#include "../src/relief.hpp"
#include <cassert>
#include <set>

// Ignore tint so a new palette can be compared with its original General motif.
static auto ornament(styles::Theme const& theme, bool spike, bool focal, bool reverse) {
    std::vector<std::array<float, 6>> pieces;
    auto line = [&](float x, float y, float u, float v, float width, std::string_view tint, int layer = 0) {
        assert(width > 0 && !tint.empty());
        pieces.push_back({x, y, u, v, width, static_cast<float>(layer)});
    };
    auto disc = [&](float x, float y, float size, std::string_view tint, int layer = 0) {
        assert(size > 0 && !tint.empty());
        pieces.push_back({x, y, x, y, size, static_cast<float>(layer)});
    };
    if (spike) accents::spike(theme, reverse, line, disc);
    else accents::emblem(theme, focal, reverse, line, disc);
    return pieces;
}

int main() {
    std::set<std::pair<styles::Style, styles::Style>> families;
    std::set<int> orders;
    for (auto id : styles::atlasStyles) {
        auto const& theme = styles::themes[static_cast<size_t>(id)];
        auto const& pattern = styles::themes[static_cast<size_t>(theme.pattern)];
        auto const& emblem = styles::themes[static_cast<size_t>(theme.emblem)];
        assert(styles::resolve(theme.name).style == id && styles::tabFor(id) == styles::Tab::Atlas);
        assert(pattern.style <= styles::Style::Copper && emblem.style <= styles::Style::Copper);
        assert(families.emplace(pattern.style, emblem.style).second);
        assert(!theme.usesLandscape() && theme.rim == pattern.rim && theme.depth == pattern.depth);
        assert(relief::material(id).lift == relief::material(pattern.style).lift);

        // A saved level may already contain the previous release's artwork.
        assert(theme.frameOrder > 3498);
        for (int z = theme.frameOrder; z <= theme.effectOrder() + 8; ++z) {
            assert(orders.insert(z).second);
        }
        for (int z : {theme.spikeOrder(), theme.accentOrder(), theme.pulseOrder(), theme.sideOrder()}) {
            assert(z >= theme.frameOrder && z < theme.effectOrder());
        }
        int facets = 0;
        auto paint = [&](relief::Polygon points, std::string_view tint) {
            assert(points.size() >= 3 && !tint.empty());
            for (auto point : points) assert(std::isfinite(point.x) && std::isfinite(point.y));
            ++facets;
        };
        for (int row = -2; row <= 2; ++row) {
            relief::columnSurface(theme, 1, row, paint);
            relief::surface(theme, 1, row, false, paint);
            relief::surface(theme, 1, row, true, paint);
        }
        assert(facets > 0);
        for (bool spike : {false, true}) for (bool focal : {false, true}) for (bool reverse : {false, true}) {
            auto geometry = ornament(theme, spike, focal, reverse);
            auto expected = ornament(emblem, spike, focal, reverse);
            if (focal && !spike) {
                // In General the final three marks identify the frame's material.
                auto frame = ornament(pattern, false, true, reverse);
                assert(expected.size() >= 3 && frame.size() >= 3);
                std::copy(frame.end() - 3, frame.end(), expected.end() - 3);
            }
            assert(!geometry.empty() && geometry == expected);
        }
    }
}
