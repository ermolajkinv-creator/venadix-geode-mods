#include "../src/pulse.hpp"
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
    auto level=fieldFor(std::nullopt);
    assert(level.origin.x+panelWidth*.5f==60 && level.origin.y==0 && level.entry==0 && !level.exit);
    auto small=fieldFor(Bounds{900,10,930,40});
    auto wide=fieldFor(Bounds{900,90,99900,810});
    assert(small.entry==900 && *small.exit>=930 && *small.exit-small.entry==540);
    assert(wide.entry==900 && wide.exit==99900);
    assert(defaultMoveTime==50 && sliderTime(0)==0 && sliderTime(1)==maxMoveTime);
    int previousTime=-1;
    for(int step=0;step<=10000;++step) {
        int time=sliderTime(step/10000.f);
        assert(time>=previousTime && time==sliderTime(sliderPosition(time)));
        previousTime=time;
    }
    assert(sliderTime(sliderPosition(defaultMoveTime))==defaultMoveTime);
    for(auto field:{level,small,wide}) {
        assert(field.origin.x+panelWidth*.5f==field.entry+60 && field.origin.y>=0);
        auto controls=followRecords(field,12,7,defaultMoveTime);
        assert(controls.size()==(field.exit?4u:1u));
        assert(std::count_if(controls.begin(),controls.end(),[](auto const& record){
            return record.starts_with("1,901,");
        })==1);
        auto at=controls.back();
        assert(at==controlRecord(901,field.entry,field.origin.y+150,7,12,",58,1,143,1,29,0,30,0,10,0.50"));
        assert(playerMove(field,12,7,0).ends_with(",10,0.00;"));
        assert(playerMove(field,12,7,1234).ends_with(",10,12.34;"));
        assert(playerMove(field,12,7,maxMoveTime).ends_with(",10,120.00;"));
        if(field.exit) {
            float y=std::max(0.f,field.origin.y-60);
            assert(controls[0]==controlRecord(1007,-30,y,7,12,",10,0,35,0"));
            assert(controls[1]==controlRecord(1007,field.entry,y,7,12,",10,0,35,1"));
            assert(controls[2]==controlRecord(1007,*field.exit,y,7,12,",10,0,35,0"));
        }
    }
    for(Theme t:{Theme::Alpine,Theme::City,Theme::Orbit,Theme::Inferno,Theme::Aurora,Theme::Abyss,Theme::Winter}) {
        auto palette=palettes[int(t)];
        for(unsigned seed:{0u,1u,23u,41u,999999u}) {
            for(bool pulses:{false,true}) {
                auto panel=panelArt(t,palette,seed,pulses);
                assert(!panel.empty() && panel.front().shape==Shape::Box);
                auto const& sky=panel.front();
                assert(sky.x==270 && sky.y==172.5f && sky.w==540 && sky.h==345);
                assert(std::count_if(panel.begin(),panel.end(),[](auto& p){return p.depth==0;})==1);
                for(auto const& piece:panel)checkFootprint(piece,540,345);
                auto colors=groundColors(panel);
                assert(colors[0]!=colors[1]);
                auto recolored=panelArt(t,{{230,96,35},{161,20,220}},seed,pulses);
                assert(groundColors(recolored)!=colors);
                assert(groundColors(panelArt(t,palette,seed,!pulses))==colors);
                auto full=groundRecords(level,7,colors,0), section=groundRecords(small,7,colors,22);
                assert(full.size()==2 && section.size()==4);
                for(int i=0;i<2;++i) {
                    auto c=colors[i];
                    auto rgb=",7,"+std::to_string(c.r)+",8,"+std::to_string(c.g)+",9,"+std::to_string(c.b);
                    auto channel=std::to_string(i?1009:1001);
                    assert(full[i].starts_with("1,899,2,0.0000,") && full[i].ends_with(rgb+",23,"+channel+",10,0,35,1;"));
                    assert(section[i].starts_with("1,1006,2,900.0000,") &&
                           section[i].ends_with(rgb+",51,"+channel+",52,0,48,0,45,0,46,99999,47,0,62,1,57,22;"));
                }
                assert(section[2]==controlRecord(1268,900,small.origin.y+120,7,22,",63,0"));
                assert(section[3]==controlRecord(1616,1440,small.origin.y+120,7,22,""));
                auto original=Scene(t,palette,seed,540.f/480,300.f/240).generate(1,pulses);
                assert(panel.size()==original.size() && std::equal(panel.begin()+1,panel.end(),original.begin()+1));
            }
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
                // A rotated triangle's sprite center can lie exactly on a tile boundary.
                float cx=p.x;
                if(p.shape==Shape::Rise || p.shape==Shape::Fall) {
                    float a=-p.angle*std::numbers::pi_v<float>/180.f;
                    cx+=((p.shape==Shape::Rise?p.w:-p.w)*std::cos(a)+p.h*std::sin(a))/6;
                }
                if(cx<480)prefix.push_back(p);
            }
            assert(tiles==3 && prefix==single && depths.size()>=7);
            assert(std::any_of(single.begin(),single.end(),[](auto& p){return p.shape==Shape::Wash;}));
            assert(std::any_of(single.begin(),single.end(),[](auto& p){return p.shape==Shape::Halo;}));
            assert(std::any_of(single.begin(),single.end(),[](auto& p){return std::abs(p.angle)>5.f;}));
            auto stretched=Scene(t,palette,seed,2.f,.75f).generate(3);
            assert(!stretched.empty());
            for(auto& p:stretched)checkFootprint(p,2880,180);
            auto animated=Scene(t,palette,seed,2.f,.75f).generate(3,true);
            std::array<int,4> phases{};
            std::erase_if(animated,[&](Piece const& p) {
                if(p.phase<0)return false;
                assert(p.phase<4 && p.depth==2);
                ++phases[p.phase];
                checkFootprint(p,2880,180);
                return true;
            });
            assert(animated==stretched);
            for(int count:phases)assert(count>0);
            auto alt=Scene(t,{{12,149,40},{130,30,200}},seed).generate(1);
            assert(alt.size()==single.size() && alt!=single && alt.front().color==(Color{12,149,40}));
        }
    }
    PulsePlan effect{{{990,991,992,993},{17,18,19,20},21},{}};
    effect.build(palettes[3],{{120,0},120,1920},7);
    assert(effect.records.size()==14);
    for(int i=0;i<4;++i) {
        auto const& pulse=effect.records[3*i+1];
        assert(pulse.starts_with("1,1006,"));
        assert(pulse.find(",51,"+std::to_string(990+i)+",")!=pulse.npos);
        assert(pulse.find(",57,"+std::to_string(17+i)+".21,62,1,87,1")!=pulse.npos);
        assert(effect.records[3*i+2].find(",63,0.1050,")!=pulse.npos);
        assert(phaseColor(palettes[3],i,(i+.5f)*pulseStep())==pulsePeak(palettes[3]));
        assert(phaseColor(palettes[3],i,(i+3.f)*pulseStep())!=pulsePeak(palettes[3]));
    }
    assert(effect.records[12].starts_with("1,1268,2,120.0000,"));
    assert(effect.records[13].starts_with("1,1049,2,1920.0000,"));
    PulsePlan fullEffect{effect.circuit,{}};
    fullEffect.build(palettes[3],level,7);
    assert(fullEffect.records.size()==13 && fullEffect.records.back().starts_with("1,1268,2,0.0000,"));
    for(auto& record:fullEffect.records)assert(!record.starts_with("1,1049,"));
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
