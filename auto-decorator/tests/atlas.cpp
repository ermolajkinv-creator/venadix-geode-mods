#include "../src/atlas.hpp"
#include "polygon.hpp"
#include <cassert>
#include <set>

// The editor rediscovers generated pieces in the eight z-orders of the face.
// Check each generator against that contract, also on very short or long faces.
struct AtlasProbe {
    using Tint = std::string_view;
    float width, height;
    std::array<int,8> layers{};
    geometry::Polygon mask;
    int visibleFacets=0;

    void mark(Tint color,int layer,std::initializer_list<float> coordinates) {
        assert(!color.empty() && layer>=0 && layer<int(layers.size()));
        for(float n:coordinates) assert(std::isfinite(n));
        ++layers[layer];
    }
    void countVisibleFacets(geometry::Polygon points) {
        for(auto p:points) assert(std::isfinite(p.x) && std::isfinite(p.y));
        auto clipped=geometry::clip(std::move(points),mask);
        for(size_t i=2;i<clipped.size();++i)
            if(std::abs(geometry::cross(clipped[0],clipped[i-1],clipped[i]))>1e-6f)
                ++visibleFacets;
    }
    void poly(geometry::Polygon points,Tint color,int layer) {
        mark(color,layer,{});
        countVisibleFacets(std::move(points));
    }
    void box(float x,float y,float u,float v,Tint color,int layer) {
        assert(x<u && y<v);
        mark(color,layer,{x,y,u,v});
        if(layer>1) countVisibleFacets({{x,y},{u,y},{u,v},{x,v}});
    }
    void wash(float x,float y,float u,float v,Tint color,int layer,bool=false) {
        box(x,y,u,v,color,layer);
    }
    void stroke(float x,float y,float u,float v,float w,Tint color,int layer) {
        assert(w>0);
        mark(color,layer,{x,y,u,v,w});
    }
    void ellipse(float x,float y,float w,float h,Tint color,int layer) {
        assert(w>0 && h>0);
        mark(color,layer,{x,y,w,h});
    }
    void dot(float x,float y,float d,Tint color,int layer) { ellipse(x,y,d,d,color,layer); }
    void bloom(float x,float y,float d,Tint color,int layer) { dot(x,y,d,color,layer); }
};

int main() {
    std::set<int> orders;
    for(auto id:styles::atlasStyles) {
        auto const& theme=styles::themes[size_t(id)];
        assert(styles::resolve(theme.name).style==id);
        assert(theme.frameOrder>2698); // Must cover an existing 1.36 face and its lighting.
        for(int layer=0;layer<=7;++layer) assert(orders.insert(theme.frameOrder+layer).second);
        for(int layer=0;layer<=8;++layer) assert(orders.insert(theme.effectOrder()+layer).second);
        for(float aspect:{.25f,1.f,3.f,24.f}) {
            for(auto mask:{geometry::Polygon{{0,0},{1,0},{1,1},{0,1}},
                           geometry::Polygon{{0,0},{1,0},{1,1}},
                           geometry::Polygon{{0,0},{1,0},{.5f,1}}}) {
                AtlasProbe probe{aspect,1.f,{},mask};
                styles::drawAtlas(probe,theme);
                assert(probe.layers[0] && probe.layers[7] && probe.visibleFacets);
            }
        }
    }
}
