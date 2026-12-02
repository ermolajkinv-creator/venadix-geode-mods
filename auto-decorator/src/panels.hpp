#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <map>
#include <tuple>
#include <vector>

namespace styles {
// Only merge full rectangular faces sharing an edge, editor layers and moving
// groups. Holes, slopes, and objects that can move independently keep their outline.
template<class Id> class Panels {
    using Unit = std::int64_t;
    struct Face {
        Id id;
        std::tuple<int,int,std::uint64_t> layers;
        Unit left, bottom, right, top;
    };
    std::vector<Face> faces;
public:
    struct Bounds {float left, bottom, right, top;};
private:
    // A zero-size entry is drawn by the leading face of the same panel.
    std::map<Id,Bounds> planned;
    void joinRows(bool vertical) {
        auto key=[vertical](Face const& f) {
            return vertical ? std::tuple{f.layers,f.left,f.right,f.bottom,f.top} :
                              std::tuple{f.layers,f.bottom,f.top,f.left,f.right};
        };
        std::stable_sort(faces.begin(),faces.end(),[&](auto const& a,auto const& b){return key(a)<key(b);});
        std::vector<Face> runs;
        runs.reserve(faces.size());
        for(auto const& f:faces) {
            if(!runs.empty() && runs.back().layers==f.layers) {
                auto& a=runs.back();
                bool touching=vertical ? a.left==f.left && a.right==f.right && a.top==f.bottom :
                                         a.bottom==f.bottom && a.top==f.top && a.right==f.left;
                if(touching && (vertical ? f.top-a.bottom<=3*(a.right-a.left) : f.right-a.left<=7*(a.top-a.bottom))) {
                    if(vertical) a.top=f.top; else a.right=f.right;
                    planned.emplace(f.id,Bounds{});
                    continue;
                }
            }
            runs.push_back(f);
        }
        faces.swap(runs);
    }
public:
    void add(Id id, Bounds b, int layer,int second,std::uint64_t group) {
        auto q=[](float v){return std::llround(double(v)*100.);};
        Face f{id,{layer,second,group},q(b.left),q(b.bottom),q(b.right),q(b.top)};
        if(f.right>f.left && f.top>f.bottom) faces.push_back(f);
    }
    void finish() {
        joinRows(false);
        joinRows(true);
        for(auto const& f:faces)
            planned.emplace(f.id,Bounds{float(f.left*.01),float(f.bottom*.01),float(f.right*.01),float(f.top*.01)});
        faces.clear();
    }
    Bounds const* get(Id id) const {
        auto it=planned.find(id);
        return it==planned.end()?nullptr:&it->second;
    }
};
}
