#include "../src/scene.hpp"
#include <cassert>
#include <set>

using namespace background;
void checkFootprint(Piece const& p,float width,float height) {
    float a=-p.angle*std::numbers::pi_v<float>/180.f;
    for(float u:{-.5f,.5f})for(float v:{-.5f,.5f}) {
        if(v>0 && ((p.shape==Shape::Rise && u<0) || (p.shape==Shape::Fall && u>0)))continue;
        float x=p.x+p.w*u*std::cos(a)-p.h*v*std::sin(a);
        float y=p.y+p.w*u*std::sin(a)+p.h*v*std::cos(a);
        assert(x>=-.02f && x<=width+.02f && y>=-.02f && y<=height+.02f);
    }
}

int main() {
    Bounds small=frame({30,30,60,60},false);
    assert(small.width()==510 && small.height()==390);
    Bounds strip=frame({30,-30,7530,1110},false);
    assert(strip.left==30 && strip.right==7530 && strip.bottom<-30 && strip.top>1110);
    assert(tileCount(strip)>1 && tileCount({4,5,3,7})==0);
    assert(tileCount({0,0,INFINITY,300})==0);
    assert(tileCount({0,0,1e9f,300})==0);
    assert(frame(strip,true).width()>strip.width());

    for(Theme t:{Theme::Alpine,Theme::City,Theme::Orbit}) {
        auto palette=palettes[int(t)];
        for(unsigned seed:{0u,1u,23u,41u,999999u}) {
            Scene scene(t,palette,seed);
            auto single=scene.generate(1), whole=scene.generate(3);
            assert(!single.empty() && !whole.empty());
            assert(single==scene.generate(1));
            assert(single!=Scene(t,palette,seed+1).generate(1));
            assert(scene.generate(0).empty() && scene.generate(Scene::maxTiles+1).empty());
            assert(scene.generate(Scene::maxTiles).empty());
            std::vector<Piece> prefix;
            std::set<int> depths;
            int previous=-1, tiles=0;
            for(auto const& p:whole) {
                assert(p.depth>=previous);previous=p.depth;depths.insert(p.depth);
                assert(p.w>0 && p.h>0 && std::isfinite(p.x) && std::isfinite(p.y));
                assert(std::isfinite(p.angle) && p.depth<=lastDepth);
                checkFootprint(p,1440,240);
                if(p.depth==0){assert(p.w==480 && p.h==240 && p.y==120 && p.x==240+480*tiles);++tiles;}
                if(p.x<480)prefix.push_back(p);
            }
            assert(tiles==3 && prefix==single && depths.size()>=7);
            assert(std::any_of(single.begin(),single.end(),[](auto& p){return p.shape==Shape::Wash;}));
            assert(std::any_of(single.begin(),single.end(),[](auto& p){return p.shape==Shape::Halo;}));
            assert(std::any_of(single.begin(),single.end(),[](auto& p){return std::abs(p.angle)>5.f;}));
            auto stretched=Scene(t,palette,seed,2.f,.75f).generate(3);
            assert(!stretched.empty());
            for(auto& p:stretched)checkFootprint(p,2880,180);
            auto alt=Scene(t,{{12,149,40},{130,30,200}},seed).generate(1);
            assert(alt.size()==single.size() && alt!=single && alt.front().color==(Color{12,149,40}));
        }
    }
    // Check the join between two independently drawn mountain panels across every ridge layer.
    auto range=Scene(Theme::Alpine,palettes[0],2).generate(2);
    for(int depth:{4,11,14}) {
        float fromLeft=-1,fromRight=-2;
        for(auto const& p:range)if(p.depth==depth && (p.shape==Shape::Rise || p.shape==Shape::Fall)) {
            bool rises=p.shape==Shape::Rise;
            if(std::abs(p.x+p.w*.5f-480)<.01f)fromLeft=p.y+(rises?.5f:-.5f)*p.h;
            if(std::abs(p.x-p.w*.5f-480)<.01f)fromRight=p.y+(rises?-.5f:.5f)*p.h;
        }
        assert(fromLeft>0 && std::abs(fromRight-fromLeft)<.001f);
    }
}
