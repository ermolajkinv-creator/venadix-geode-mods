#include "../../winter-cable-bridge/src/design.hpp"
#include "../../winter-pine-grove/src/design.hpp"
#include "../../winter-circuit-weaver/src/design.hpp"
#include "../../winter-star-chart/src/design.hpp"
#include "../../winter-waterfall/src/design.hpp"
#include "../../winter-rail-track/src/design.hpp"
#include "../../winter-city-facades/src/design.hpp"
#include "../../winter-gear-forge/src/design.hpp"
#include "../../winter-aurora-loom/src/design.hpp"
#include "../../winter-mosaic-tiles/src/design.hpp"
#include "../../winter-density-map/src/analysis.hpp"
#include "../../winter-gap-finder/src/analysis.hpp"
#include "../../winter-group-inspector/src/analysis.hpp"
#include "../../winter-layer-ledger/src/analysis.hpp"
#include "../../winter-grid-check/src/analysis.hpp"
#include "../../winter-overlap-finder/src/analysis.hpp"
#include "../../winter-rotation-meter/src/analysis.hpp"

#include <cassert>
#include <set>
using namespace winter::workshop;

int main() {
    using Design = Drawing (*)(int);
    std::array<Design, 10> designs{cable_bridge::paint, pine_grove::paint, circuit_weaver::paint,
                                   star_chart::paint,   waterfall::paint,  rail_track::paint,
                                   city_facades::paint, gear_forge::paint, aurora_loom::paint,
                                   mosaic_tiles::paint};
    std::set<std::vector<double>> signatures;
    for (auto paint : designs) {
        size_t last = 0;
        for (int density : {4, 7, 10}) {
            auto d = paint(density);
            assert(d.marks.size() > last && d.marks.size() < 1024);
            last = d.marks.size();
            std::vector<double> signature;
            for (auto const& m : d.marks) {
                for (auto p : {m.a, m.b}) {
                    assert(std::isfinite(p.x) && std::isfinite(p.y));
                    assert(std::abs(p.x) < 2 && std::abs(p.y) < 2);
                }
                assert(m.ink >= 0 && m.ink < 3 && m.width > 0);
                assert(m.round || std::hypot(m.b.x - m.a.x, m.b.y - m.a.y) > .00001);
                signature.insert(signature.end(), {m.a.x, m.a.y, m.b.x, m.b.y, m.width, double(m.ink)});
            }
            assert(signatures.insert(signature).second);
        }
    }
    Axis axis{{15, 15}, {15, 375}};
    assert(axis.valid() && axis.project({1, 0}, false).y == 375);
    assert(axis.project({.5, .1}, false).x < 15 && axis.project({.5, .1}, true).x > 15);
    assert((!Axis{{0, 0}, {29, 0}}.valid() && !Axis{{0, 0}, {1921, 0}}.valid()));

    std::vector<Record> rows(5);
    rows[0].x = -1;
    rows[1].x = -2;
    rows[2].x = 240;
    rows[3].x = 480;
    rows[4].x = 480;
    rows[0].groups = {5, 2};
    rows[1].groups = {2};
    rows[2].groups = {2, 5};
    rows[0].layer = 3;
    rows[1].layer = 3;
    rows[0].secondary = 3;
    rows[2].secondary = 3;
    rows[2].trigger = true;
    rows[3].trigger = true;
    rows[3].angle = 360.;
    rows[4].angle = 0;
    using List = std::vector<size_t>;
    // Negative grid cells stay distinct from positive cells; ties are stable.
    assert(density_map::inspect(rows, 0).matches == List({0, 1}));
    assert(gap_finder::inspect(rows, 0).matches == List({0, 2}));
    assert(gap_finder::inspect(rows, 2).matches == List({2, 3}));
    assert(group_inspector::inspect(rows, 0).matches == List({0, 1, 2}));
    assert(group_inspector::inspect(rows, 1).matches == List({0, 2}));
    assert(group_inspector::inspect(rows, 2).matches.empty());
    assert(layer_ledger::inspect(rows, 0).matches == List({2, 3, 4}));
    assert(layer_ledger::inspect(rows, 1).matches == List({0, 2}));
    assert(overlap_finder::inspect(rows, 0).matches == List({4}));
    rows[4].flipX = true;
    assert(overlap_finder::inspect(rows, 0).matches.empty() &&
           overlap_finder::inspect(rows, 1).matches == List({4}));
    rows[4].id = 8;
    assert(overlap_finder::inspect(rows, 1).matches.empty() &&
           overlap_finder::inspect(rows, 2).matches == List({4}));
    rows[0].angle = -15.;
    rows[1].angle = 46.;
    assert(rotation_meter::inspect(rows, 0).matches == List({0, 1}));
    assert(rotation_meter::inspect(rows, 1).matches == List({0}));
    assert(rotation_meter::inspect(rows, 2).matches.empty());
    rows.resize(3);
    rows[0].x = 15;
    rows[1].x = 30;
    rows[2].x = 45;
    assert(grid_check::inspect(rows, 0).matches == List({1}));
    assert(grid_check::inspect(rows, 1).matches.empty());
    std::array<Analyzer, 7> analyzers{density_map::tool,   gap_finder::tool, group_inspector::tool,
                                      layer_ledger::tool,  grid_check::tool, overlap_finder::tool,
                                      rotation_meter::tool};
    for (auto tool : analyzers)
        for (int mode = 0; mode < 3; ++mode) {
            auto empty = tool.inspect({}, mode);
            assert(empty.matches.empty() && !empty.summary.empty());
            auto r = tool.inspect(rows, mode);
            for (auto index : r.matches)
                assert(index < rows.size());
        }
}
