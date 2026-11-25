#pragma once

#include "terrain-outline.hpp"
#include <algorithm>
#include <cmath>
#include <map>
#include <numbers>
#include <tuple>
#include <vector>

namespace classic {
    // Opposing faces share a line key and use opposite directions on that line.
    class Edges {
        using Key = std::tuple<int, long long, int, int>;
        std::map<Key, std::vector<Span>> intervals;

        struct Projection {
            Key key;
            double start, end;
        };

        static Projection project(double x, double y, double tx, double ty, double nx, double ny,
                                  double length, int layer, int layer2, bool opposite) {
            int facing = (static_cast<int>(std::lround(std::atan2(ny, nx) * 18000. / std::numbers::pi)) + 36000) % 36000;
            double const axis = (facing % 18000) * std::numbers::pi / 18000.;
            double const c = std::cos(axis), s = std::sin(axis);
            // A rounded direction is adequate for ordering spans, but it would move the
            // endpoints of a long diagonal onto different parallel lines.
            double const normalLength = std::hypot(nx, ny);
            double const sign = nx*c + ny*s < 0. ? -1. : 1.;
            double const distance = (x*nx + y*ny) * sign / normalLength;
            if (opposite) facing = (facing + 18000) % 36000;
            double const start = -x * s + y * c;
            return {{facing, std::llround(distance * 100.), layer, layer2}, start,
                    start + length * (-tx * s + ty * c)};
        }

    public:
        TerrainOutline terrain;

        void add(double x, double y, double tx, double ty, double nx, double ny,
                 double length, int layer, int layer2) {
            auto [key, a, b] = project(x, y, tx, ty, nx, ny, length, layer, layer2, false);
            intervals[key].push_back({std::min(a,b), std::max(a,b)});
        }

        void merge() {
            terrain.prepare();
            for (auto& [key, spans] : intervals) {
                std::sort(spans.begin(), spans.end(), [](Span a, Span b) { return a.from < b.from; });
                std::size_t used = 0;
                for (auto s : spans) {
                    if (used && spans[used-1].to + 0.001 >= s.from) {
                        spans[used-1].to = std::max(spans[used-1].to, s.to);
                    } else spans[used++] = s;
                }
                spans.resize(used);
            }
        }

        std::vector<Span> exposed(double x, double y, double tx, double ty, double nx, double ny,
                                  double length, int layer, int layer2) const {
            if (!terrain.empty()) return terrain.exposed(x,y,tx,ty,nx,ny,length);
            auto [key, a, b] = project(x, y, tx, ty, nx, ny, length, layer, layer2, true);
            auto found = intervals.find(key);
            if (found == intervals.end()) return {{0., length}};
            auto const& covers = found->second;
            double lo = std::min(a,b), hi = std::max(a,b);
            auto it = std::lower_bound(covers.begin(), covers.end(), lo,
                [](Span span, double p) { return span.to < p; });
            std::vector<Span> result;
            auto emit = [&](double first, double last) {
                if (last - first < 0.001) return;
                double const scale = length / (b - a);
                auto t0 = std::clamp((first - a) * scale, 0., length);
                auto t1 = std::clamp((last - a) * scale, 0., length);
                result.push_back({std::min(t0,t1), std::max(t0,t1)});
            };
            for (; it != covers.end() && it->from < hi; ++it) {
                emit(lo, std::min(hi, it->from));
                lo = std::max(lo, it->to);
            }
            emit(lo, hi);
            if (a > b) std::reverse(result.begin(), result.end());
            return result;
        }
    };
}
