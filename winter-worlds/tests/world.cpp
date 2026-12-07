#include "../generation.hpp"
#include "../../auto-decorator/src/accents.hpp"
#include <cassert>
#include <set>
#include <string>
using namespace winter::world;

int main() {
    static_assert(!jumpOrb(3027) && orbSwatches.size()==10);
    auto isTeleportPiece=[](Piece const& p) {
        return p.id==3027 || (p.id==1764 && p.link==GroupRole::Member);
    };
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
    assert(names.size()==100 && styles::levelStyles.size()==106);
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
    std::set<std::vector<float>> medievalMarks;
    for(unsigned site=0;site<winter::medieval::locations.size();++site) {
        auto theme=styles::medievalTheme(site);
        assert(theme.medieval() && !theme.world() && styles::resolve(theme.name).style==theme.style);
        assert(styles::tabFor(theme.style)==styles::Tab::Medieval);
        std::set<unsigned> skies;
        for(unsigned light=0;light<winter::medieval::lighting.size();++light) {
            assert(winter::medieval::lightIndex(winter::medieval::lighting[light].name)==light);
            auto const& p=winter::medieval::paints[site][light];
            skies.insert(p.sky);
            auto t=styles::medievalTheme(site,light);
            assert(t.face.data()==p.ink[1].data() && t.face.ends_with("a1a1") && t.accentRGB==p.accent && t.frameOrder==theme.frameOrder);
        }
        assert(skies.size()==5);
        std::vector<float> marks;
        winter::medieval::engrave(site,true,false,
            [&](float a,float b,float c,float d,float w,int){marks.insert(marks.end(),{a,b,c,d,w});},
            [&](float x,float y,float w,int){marks.insert(marks.end(),{x,y,w});});
        assert(!marks.empty() && medievalMarks.insert(marks).second);
        Options opt{42,3,2,0,int(site+100)};
        auto both=generate(Tool::Route,opt);assert(!both.empty());
        auto one=opt;one.count=1;
        auto left=generate(Tool::Route,one);++one.first;auto right=generate(Tool::Route,one);
        left.insert(left.end(),right.begin(),right.end());assert(left==both);
        for(auto p:both)assert(p.palette==100+site && p.id!=8);
        assert(generate(Tool::Skyline,opt).empty());
    }
    for(Layout layout:{Layout::Classic,Layout::GoldenBrown,Layout::RicochetLove,Layout::WavePassage,Layout::OrbRuns,Layout::Mixed}) {
        for(int difficulty=0;difficulty<=2;++difficulty) {
            Options o{8235,3,4,difficulty,-1,layout,true};
            auto base=generate(Tool::Route,o);
            assert(!base.empty() && base==generate(Tool::Route,o));
            assert(std::none_of(base.begin(),base.end(),isTeleportPiece));
            for(auto p:base) assert(gameplayPiece(p));
            auto one=o;
            one.count=1;
            std::vector<Piece> joined;
            for(int c=o.first;c<o.first+o.count;++c) {
                one.first=c;auto chunk=generate(Tool::Route,one);joined.insert(joined.end(),chunk.begin(),chunk.end());
            }
            assert(joined==base);
            for(int palette:{0,99,100,110,111,112,113,114}) {
                o.palette=palette;o.bare=false;
                auto decorated=generate(Tool::Route,o);
                assert(decorated.size()>base.size());
                assert(std::none_of(decorated.begin(),decorated.end(),isTeleportPiece));
                std::erase_if(decorated,[](auto p){return !gameplayPiece(p);});
                auto expected=base;
                for(auto& p:expected)p.palette=palette;
                assert(decorated==expected);
            }
        }
    }

    std::set<std::vector<float>> stairs,rooms;
    bool referenceSpacing=false;
    for(uint32_t seed=0;seed<128;++seed) {
        Options o{seed,0,1,2,-1,Layout::Mixed,true};
        assert(layoutForChunk(o,0)!=layoutForChunk(o,1));
        for(auto kind:{Layout::GoldenBrown,Layout::RicochetLove}) {
            o.layout=kind;
            std::vector<float> silhouette;
            float lastX=-1,lastY=0;
            int piers=0,orbs=0,overhead=0;
            for(int x=0;x<chunkWidth;++x) {
                auto p=kind==Layout::GoldenBrown ? stairColumn(seed,0,x,2) : corridorColumn(seed,0,x,2);
                if(x==0 || x==chunkWidth-1) assert(p.platform && p.floor==0 && !p.ceiling && !p.floorSpike);
                if(p.ceiling)assert(p.ceiling-p.floor>=6 && !p.orb);
                if(p.orb) {++orbs;assert(!p.platform && !p.ceiling);}
                if(p.overheadSpike)++overhead;
                if(p.pier) {
                    if(piers) {
                        auto separation=x+p.offset-lastX;
                        assert((separation==2.f || separation==2.5f) && p.floor==lastY-1);
                        if(piers==4 && separation==2.5f)referenceSpacing=true;
                    }
                    ++piers;lastX=x+p.offset;lastY=p.floor;
                }
                silhouette.insert(silhouette.end(),{p.platform?float(p.floor):-1.f,p.offset,float(p.ceiling)});
            }
            if(kind==Layout::GoldenBrown) {
                assert(piers>=3 && piers<=5 && lastY==0 && orbs==1);
                stairs.insert(silhouette);
            } else {
                assert(orbs==1 && overhead>0 && !piers);
                rooms.insert(silhouette);
            }
            o.difficulty=2;
            auto dense=generate(Tool::Route,o);
            if(kind==Layout::GoldenBrown) {
                std::vector<Piece> landings;
                for(int x=0;x<chunkWidth;++x) if(stairColumn(seed,0,x,2).pier) {
                    auto pier=std::find_if(dense.begin(),dense.end(),[x](Piece p){
                        return p.id==1 && int(p.x)==x;
                    });
                    assert(pier!=dense.end());landings.push_back(*pier);
                }
                auto ring=std::find_if(dense.begin(),dense.end(),[](Piece p){return p.id==pinkOrb;});
                assert(ring!=dense.end() && ring->x==(landings[0].x+landings[1].x)*.5f);
                assert(ring->y>landings[0].y+1 && ring->y<landings[0].y+2);
            }
            if(kind==Layout::RicochetLove) {
                assert(std::count_if(dense.begin(),dense.end(),[](Piece p){return p.id==36;})==1);
                assert(std::any_of(dense.begin(),dense.end(),[](Piece p){return p.id==8 && p.angle==180;}));
            }
            o.difficulty=0;
            for(auto p:generate(Tool::Route,o))assert(p.id==1);
        }
    }
    std::set<std::vector<int>> waveProfiles;
    for(uint32_t seed=0;seed<512;++seed) {
        Options mix{seed,0,1,1,-1,Layout::Mixed,true};
        for(int group=0;group<8;++group) {
            std::set<Layout> shapes;
            for(int i=group*4;i<group*4+4;++i) {
                auto shape=layoutForChunk(mix,i);
                shapes.insert(shape);
                if(shape==Layout::WavePassage) assert(layoutForChunk(mix,i+1)!=shape);
            }
            assert(shapes.size()==4);
        }
        for(int difficulty=0;difficulty<=2;++difficulty) {
            int chunk=int(seed%13);
            auto column=[&](int x){return waveColumn(seed,chunk,x,difficulty);};
            int in=-1,out=-1,ring=-1;
            std::vector<int> profile;
            for(int x=0;x<chunkWidth;++x) {
                auto p=column(x);
                if(p.portal==wavePortal) {assert(in<0);in=x;}
                if(p.portal==cubePortal) {assert(out<0);out=x;}
                if(p.orb) {assert(p.orb==yellowOrb && ring<0 && !p.ceiling);ring=x;}
                profile.insert(profile.end(),{p.floor,p.ceiling,p.orb});
            }
            assert(in>=2 && out-in>=14 && ring-out>=8);
            int minGap=column(in).ceiling;
            unsigned reachable=1u<<2; // The cube enters at one tile above the floor.
            for(int x=in+1;x<=out;++x) {
                auto prev=column(x-1),p=column(x);
                assert(std::abs(prev.floor-p.floor)<=1 && std::abs(prev.ceiling-p.ceiling)<=1);
                minGap=std::min(minGap,p.ceiling-p.floor);
                // Normal wave travels on 45-degree diagonals. Sample twice per tile
                // with a half-tile margin from both walls, including vertical steps.
                int low=2*std::max(prev.floor,p.floor)+2,high=2*std::min(prev.ceiling,p.ceiling)-2;
                unsigned free=0;
                for(int y=low;y<=high;++y) free|=1u<<y;
                for(int half=0;half<2;++half) reachable=((reachable<<1)|(reachable>>1))&free;
            }
            assert(minGap>=4 && minGap<column(in).ceiling && minGap<column(out).ceiling);
            assert(reachable&0x7cu); // An exit path between one and three tiles high.
            int width=2+(difficulty==2);
            for(int x=out;x<ring;++x) assert(column(x).platform && !column(x).floorSpike);
            for(int x=ring;x<ring+width;++x) assert(column(x).platform==(difficulty==0));
            for(int x=ring+width;x<chunkWidth;++x) assert(column(x).platform && !column(x).ceiling);
            assert(chunkWidth-ring-width>=2);
            if(difficulty==1) waveProfiles.insert(profile);
            Options w{seed,chunk,1,difficulty,-1,Layout::WavePassage,true};
            int portals=0,rings=0;
            for(auto piece:generate(Tool::Route,w)) {
                if(modePortal(piece.id)) {
                    assert(piece.x==chunk*chunkWidth+(piece.id==wavePortal?in:out));
                    assert(piece.scaleX==1 && piece.scaleY>1);
                    ++portals;
                }
                if(jumpOrb(piece.id)) {
                    assert(piece.id==yellowOrb && piece.x==chunk*chunkWidth+ring+(width-1)*.5f);
                    ++rings;
                }
            }
            assert(portals==2 && rings==1);
        }
    }
    for(uint32_t seed=0;seed<128;++seed) {
        for(int difficulty=0;difficulty<=2;++difficulty) {
            Options o{seed,int(seed%900),6,difficulty,110,Layout::OrbRuns,true};
            std::set<int> orbIDs;
            std::set<Exercise> stations;
            for(int chunk=o.first;chunk<o.first+o.count;++chunk) {
                auto one=o;one.first=chunk;one.count=1;
                auto exercise=exerciseForChunk(one,chunk);
                assert(stations.insert(exercise).second);
                auto pieces=generate(Tool::Route,one);
                assert(std::none_of(pieces.begin(),pieces.end(),isTeleportPiece));
                std::vector<Piece> orbs,members;
                int stop=-1,reset=-1;
                auto tile=[&](float x,float y) {
                    return std::any_of(pieces.begin(),pieces.end(),[&](Piece p){
                        return p.id==1 && p.x==x && p.y==y;
                    });
                };
                for(auto p:pieces) {
                    assert(gameplayPiece(p) && p.x>=chunk*chunkWidth && p.x<(chunk+1)*chunkWidth);
                    if(jumpOrb(p.id)) {orbIDs.insert(p.id);orbs.push_back(p);}
                    if(p.link==GroupRole::Member) members.push_back(p);
                    if(p.id==stopDashBlock) {stop=int(p.x);assert(p.scaleY>=4);}
                    if(p.id==normalGravityPortal) {reset=int(p.x);assert(p.scaleY>=2.5f);}
                }
                assert(!orbs.empty());
                auto first=orbs.front();
                if(exercise==Exercise::Gate) {
                    assert(orbs.size()==1 && first.link==GroupRole::Target);
                    assert(gameplayProperties(first,417)==",11,1,36,1,56,0,51,417" && !members.empty());
                    for(auto m:members) assert(m.x>first.x && gameplayProperties(m,417)==",57,417");
                } else {
                    assert(members.empty() && gameplayProperties(first,0)==",11,1,36,1");
                }
                switch(exercise) {
                case Exercise::BoostDrop:
                    assert(orbs.size()==2 && first.id==redOrb && orbs[1].id==blackOrb);
                    assert(tile(first.x+4,2) && tile(orbs[1].x,0));
                    for(auto p:pieces) if(p.id==1)assert(p.y<=2);
                    break;
                case Exercise::Gravity: case Exercise::Spider:
                    assert(orbs.size()==2 && first.id==(exercise==Exercise::Spider?spiderOrb:blueOrb));
                    assert(orbs[1].id==(exercise==Exercise::Spider?spiderOrb:greenOrb));
                    for(int x=int(first.x)-1;x<=reset;++x)assert((tile(x,5)||tile(x,6)) && tile(x,0));
                    assert(reset>orbs[1].x+3);break;
                case Exercise::Dash: case Exercise::GravityDash:
                    assert(first.id==(exercise==Exercise::Dash?dashOrb:gravityDashOrb));
                    assert(stop>first.x+5 && tile(stop,0) && first.angle==0);
                    if(exercise==Exercise::GravityDash)assert(reset>stop);
                    for(int x=int(first.x)+1;x<stop-1;++x)assert(tile(x,0)==(difficulty==0));
                    break;
                case Exercise::Gate:
                    assert(first.id==toggleOrb && members.size()==(difficulty==0?2u:3u));
                    for(auto m:members)assert(m.id==1 && m.x==first.x+6 && m.y>=1);
                    break;
                }
            }
            assert(orbIDs.size()==8);
            o.layout=Layout::Mixed;stations.clear();
            for(int chunk=0;chunk<24;++chunk)
                if(layoutForChunk(o,chunk)==Layout::OrbRuns)stations.insert(exerciseForChunk(o,chunk));
            assert(stations.size()==6);
        }
    }
    assert(waveProfiles.size()>=16);
    assert(referenceSpacing && stairs.size()>10 && rooms.size()>10);
    assert(winter::medieval::paints[10][0].sky==0x287dff);
    assert(winter::medieval::paints[10][0].frame==0xc69500);
    assert(sawHazard);
}
