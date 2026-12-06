#include "../generation.hpp"
#include "../../auto-decorator/src/accents.hpp"
#include <cassert>
#include <set>
#include <string>
using namespace winter::world;

int main() {
    std::set<std::string_view> names;
    std::set<std::vector<float>> insignias;
    for(unsigned i=0;i<100;++i) {
        auto const& t=styles::themes[size_t(styles::Style::WorldFirst)+i];
        assert(names.insert(t.name).second && t.worldIndex()==i);
        assert(styles::resolve(t.name).style==t.style && styles::tabFor(t.style)==styles::Tab::Levels);
        std::vector<float> drawing;
        auto stroke=[&](float x,float y,float endX,float endY,float width,int) {
            assert(width>0); drawing.insert(drawing.end(),{x,y,endX,endY,width});
        };
        auto dot=[&](float x,float y,float radius,int) { drawing.insert(drawing.end(),{x,y,radius}); };
        engrave(i,true,false,stroke,dot);
        assert(!drawing.empty() && insignias.insert(drawing).second);
        assert(t.frameOrder+47<10000);
    }
    assert(names.size()==100 && styles::levelStyles.size()==102);
    for(auto seed:{0u,42u,99991u,UINT32_MAX}) for(unsigned i=0;i<titles.size();++i) {
        auto tool=static_cast<Tool>(i);
        Options all{seed,3,8,2,-1};
        auto whole=generate(tool,all);
        auto single=all; single.count=1;
        std::vector<Piece> joined;
        for(int chunk=3;chunk<11;++chunk) {
            single.first=chunk;
            auto batch=generate(tool,single); joined.insert(joined.end(),batch.begin(),batch.end());
        }
        assert(whole==joined && whole==generate(tool,all));
        for(auto p:whole) {
            assert(p.x>=3*chunkWidth && p.x<11*chunkWidth);
            assert(p.palette<100 && p.scaleX>0 && p.scaleY>0 && std::isfinite(p.y));
            if(tool!=Tool::Route) assert(p.id!=8 && p.id!=1);
        }
        auto end=all;end.first=999;assert(generate(tool,end).empty());
        auto other=all;other.seed=seed^19;
        assert(whole!=generate(tool,other));
    }
    bool sawHazard=false;
    for(unsigned seed=0;seed<100;++seed) {
        Options o{seed,0,1,2,-1};
        int previous=-20;
        for(int x=0;x<512;++x) {
            assert(std::abs(height(seed,x+1)-height(seed,x))<=1);
            if(!spike(o,x)) continue;
            assert(x-previous>=6 && x>=12);
            for(int dx=-3;dx<=3;++dx) assert(height(seed,x+dx)==height(seed,x));
            previous=x;sawHazard=true;
        }
        o.difficulty=0;o.palette=99;
        for(auto p:generate(Tool::Route,o)) assert(p.id!=8 && p.palette==99);
    }
    assert(sawHazard);
}
