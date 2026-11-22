#pragma once
#include <algorithm>
#include <cmath>
#include <limits>
#include <optional>
#include <vector>

namespace venadix::layout {
struct Shift {
    float x = 0, y = 0;
};
struct Rect {
    float left, bottom, right, top;
    bool operator==(Rect const&) const = default;
    Rect moved(Shift s) const { return {left+s.x, bottom+s.y, right+s.x, top+s.y}; }
    bool intersects(Rect b) const {
        return left<b.right && right>b.left && bottom<b.top && top>b.bottom;
    }
    bool contains(Rect b) const {
        return left<=b.left && bottom<=b.bottom && right>=b.right && top>=b.top;
    }
    Rect padded(float n) const { return {left-n, bottom-n, right+n, top+n}; }
    Rect merged(Rect b) const {
        return {std::min(left,b.left), std::min(bottom,b.bottom),
                std::max(right,b.right), std::max(top,b.top)};
    }
};

// The nearest clear position either uses the preferred coordinate or touches an edge.
inline std::optional<Shift> place(Rect wanted, Rect area, std::vector<Rect> const& blocked) {
    float minX=area.left-wanted.left, maxX=area.right-wanted.right;
    float minY=area.bottom-wanted.bottom, maxY=area.top-wanted.top;
    if (minX>maxX || minY>maxY) return {};
    auto clear = [&](Shift s) {
        auto r=wanted.moved(s);
        return std::none_of(blocked.begin(),blocked.end(),[&](Rect b){ return b.intersects(r); });
    };
    Shift nearest{std::clamp(0.f,minX,maxX),std::clamp(0.f,minY,maxY)};
    if (clear(nearest)) return nearest;
    std::vector<float> xs{nearest.x,minX,maxX}, ys{nearest.y,minY,maxY};
    for (auto b:blocked) {
        for (float x:{b.left-wanted.right,b.right-wanted.left})
            if (x>=minX && x<=maxX) xs.push_back(x);
        for (float y:{b.bottom-wanted.top,b.top-wanted.bottom})
            if (y>=minY && y<=maxY) ys.push_back(y);
    }
    auto unique=[](auto& coords) {
        std::sort(coords.begin(),coords.end());
        coords.erase(std::unique(coords.begin(),coords.end()),coords.end());
    };
    unique(xs); unique(ys);
    float best=std::numeric_limits<float>::infinity();
    std::optional<Shift> result;
    for (float y:ys) for (float x:xs) {
        float cost=x*x+4*y*y;
        if (cost<best && clear({x,y})) { best=cost; result=Shift{x,y}; }
    }
    return result;
}

// Keep the bank of shortcuts together when possible. In a crowded editor, fit
// each menu (including Decor's style selector) as a unit at its original size.
inline std::vector<Shift> arrange(std::vector<Rect> const& menus, Rect area, std::vector<Rect> blocked) {
    if (menus.empty()) return {};
    Rect bank=menus.front();
    bool separate=false;
    for (size_t i=1;i<menus.size();++i) {
        bank=bank.merged(menus[i]);
        for (size_t j=0;j<i;++j) if (menus[j].padded(1).intersects(menus[i])) separate=true;
    }
    if (!separate) if (auto shift=place(bank,area,blocked))
        return std::vector<Shift>(menus.size(),*shift);
    std::vector<Shift> shifts;
    for (auto r:menus) {
        auto shift=place(r,area,blocked);
        if (!shift) shift=place(r,area,{});
        auto offset=shift.value_or(Shift{});
        shifts.push_back(offset);
        blocked.push_back(r.moved(offset).padded(2));
    }
    return shifts;
}
}
