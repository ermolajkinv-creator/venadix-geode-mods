#include "../src/classic.hpp"
#include "../src/motifs.hpp"
#include "../src/slope-ribbons.hpp"
#include "../src/hill-fill.hpp"
#include "../src/trigger-record.hpp"
#include <cassert>
#include <map>

using namespace circles;

static std::map<int,std::string> parse(std::string record) {
    assert(record.back()==';');
    record.pop_back();
    std::istringstream scan(record);
    std::map<int,std::string> out;
    std::string key,value;
    while(std::getline(scan,key,',')) {
        assert(std::getline(scan,value,','));
        assert(out.emplace(std::stoi(key),value).second);
    }
    return out;
}

static bool near(Point a,Point b) {return std::hypot(a.x-b.x,a.y-b.y)<.001f;}

static void testOutlineBacking() {
    for(int shape:{blockFace,steepFace,shallowFace,8})for(bool flipX:{false,true})
    for(bool flipY:{false,true})for(float angle:{0.f,37.f,90.f,180.f}) {
        Face face{shape,{75,-130},{shape==shallowFace?84.f:30.f,24},angle,flipX,flipY};
        auto hull=modern::outline(face,shape==8);
        auto enlarged=modern::outline(outlineBacking(face,shape==8),shape==8);
        assert(enlarged.size()==hull.size());
        for(size_t i=0;i<hull.size();++i) {
            auto j=(i+1)%hull.size();
            auto e=modern::edge(hull[i],hull[j]);
            for(auto p:{enlarged[i],enlarged[j]}) {
                float distance=modern::dot(modern::delta(p,e.start),e.inward);
                assert(std::abs(distance+1.25f)<.001f);
            }
        }
    }
}

static void testModern() {
    using namespace circles::modern;
    Face ramp{700,{0,15},{60,30},0,false,false};
    auto hull=outline(ramp,false);
    auto base=edge(hull[0],hull[1]);
    Borders border;
    border.add(hull);
    border.add(outline(Face{266,{-15,-15},{30,30},0,false,false},false));
    border.finish();
    std::vector<Span> spans;
    border.exposed(base,[&](Span s){spans.push_back(s);});
    assert(spans.size()==1 && std::abs(spans[0].lo-30)<.001f && std::abs(spans[0].hi-60)<.001f);
    border.add(outline(Face{266,{15,-15},{30,30},0,false,false},false));
    border.finish();
    border.exposed(base,[](Span){assert(false);});

    // Two points on opposite sides of a tile seam follow the same strip and pulse.
    for(float seam:{-75.f,0.f,30.f,75.f}) {
        auto crest=[](float x){
            float t=std::fmod(x,150.f);if(t<0)t+=150.f;
            return .6f*std::min(t,150.f-t);
        };
        for(int side:{-1,1}) {
            auto cell=outline(Face{266,{seam+15*side,crest(seam)+5},{30,30},0,false,false},false);
            for(int thread:{0,1}) {
                float x=seam+.5f*side;
                Point sample{x,crest(x)+(thread?7.75f:2.35f)};
                bool hit=false;
                assert(ribbons(cell,693,[&](Face const& f,int phase,bool filament) {
                    auto tri=outline(f,false);
                    bool contains=true;
                    for(size_t i=0;i<tri.size();++i)
                        contains &= geometry::cross(tri[i],tri[(i+1)%tri.size()],sample)>=-.0001f;
                    if(contains) {assert(phase==thread && filament==bool(thread));hit=true;}
                    return true;
                }));
                assert(hit);
            }
        }
    }

    for(bool flip:{false,true})for(float angle:{0.f,33.f,90.f,180.f})for(int shape:{266,699,700,8}) {
        auto p=outline(Face{shape,{13,-16},{shape==700?60.f:30.f,30},angle,flip,false},shape==8);
        auto inside=[&](Point v){
            for(size_t i=0;i<p.size();++i)assert(geometry::cross(p[i],p[(i+1)%p.size()],v)>-.003f);
        };
        bool main=false,trim=false;
        bool fits=ribbons(p,693,[&](Face const& f,int phase,bool filament) {
            assert(phase>=0 && phase<4);
            if(filament)trim=true;else main=true;
            for(auto v:outline(f,false))inside(v);
            return true;
        });
        assert(fits && main && trim);
        assert(!ribbons(p,693,[](Face const&,int,bool){return false;}));
        for(size_t i=0;i<p.size();++i) {
            auto e=edge(p[i],p[(i+1)%p.size()]);
            auto strip=rail(p,e,{0,e.length},0,3,glowSprite);
            assert(strip && strip->id==503 && strip->size.width<=e.length+.001f);
            for(float u:{-.5f,.5f})for(float v:{-.5f,.5f})inside(strip->point(u,v));
        }
    }
}

static void testMotifs() {
    using geometry::Polygon;
    auto corners=[](Face f) {
        assert(f.id==motifs::triangle || f.id==motifs::panel || f.id==motifs::disc);
        if(f.id==motifs::disc) {
            Polygon rim;
            for(int i=0;i<16;++i) {
                float a=i*2.f*std::numbers::pi_v<float>/16;
                rim.push_back(f.point(.5f*std::cos(a),.5f*std::sin(a)));
            }
            return rim;
        }
        f.id=f.id==motifs::panel?blockFace:steepFace;
        return modern::outline(f,false);
    };
    auto measure=[&](Style style,Polygon const& hull,bool sideways=false) {
        std::array<double,12> ink{};
        modern::RibbonGuide guide{-35,85,12,52,-1,3,sideways};
        auto accent=[&](Face f,int phase,motifs::Tone tone) {
            assert(phase>=0 && phase<4);
            for(auto p:corners(f)) {
                if(sideways)p={p.y,-p.x};
                for(size_t i=0;i<hull.size();++i)
                    assert(geometry::cross(hull[i],hull[(i+1)%hull.size()],p)>-.015f);
                float depth=std::fmod(guide.height(p.x)-p.y-guide.inset,modern::ribbonPitch);
                if(depth<0)depth+=modern::ribbonPitch;
                assert(depth>8.35f && depth<modern::ribbonPitch);
            }
            ink[phase*3+static_cast<int>(tone)]+=double(f.size.width)*f.size.height*(f.id==motifs::disc?2.*std::sin(std::numbers::pi/8.):f.id==motifs::panel?1.:.5);
            return true;
        };
        assert(motifs::betweenRibbons(style,hull,guide,-140,140,accent));
        return ink;
    };
    // A full Star Map has three links, a brighter central star and one planet.
    // Its ring is tilted, and the planet stays circular even on a sloped guide.
    Polygon sky{{-60,-60},{60,-60},{60,60},{-60,60}};
    int links=0,rings=0,planets=0,nodes=0;
    assert(motifs::accent(Style::Stars,sky,{{0,0},.5f,1,-1},0,1,[&](Face f,int phase,motifs::Tone tone) {
        if(f.id==motifs::panel && tone==motifs::Tone::Mid)++links;
        if(f.id==motifs::disc && f.size.width>4*f.size.height) {
            ++rings;assert(std::abs(f.angle)>.1f && phase==2);
        }
        if(f.id==motifs::disc && tone!=motifs::Tone::Shadow) {
            assert(f.size.width==f.size.height);
            if(f.size.width>5)++planets;else if(f.size.width>2)++nodes;
        }
        return true;
    }));
    assert(links==3 && rings==1 && planets==1 && nodes==3);
    Polygon block{{-35,-55},{85,-55},{85,83},{-35,83}};
    Polygon a{block[0],block[1],block[2]},b{block[0],block[2],block[3]};
    for(auto style:{Style::Stars,Style::Circuit,Style::Prism,Style::Winter}) {
        auto whole=measure(style,block),left=measure(style,a),right=measure(style,b);
        assert(whole==measure(style,block,true));
        for(size_t key=0;key<whole.size();++key)assert(std::abs(whole[key]-left[key]-right[key])<.18);
        for(int phase=0;phase<4;++phase)assert(whole[3*phase+2]>0);
        double area=(block[1].x-block[0].x)*(block[2].y-block[1].y);
        assert(std::accumulate(whole.begin(),whole.end(),0.)<area*.08);
        assert(!motifs::betweenRibbons(style,block,{-35,85,12,52,-1,3},-140,140,[](Face,int,motifs::Tone){return false;}));
        for(bool spike:{false,true})for(int angle:{0,37,90,180})for(bool mirror:{false,true}) {
            Face f{shallowFace,{-28,60},{30,15},float(angle),mirror,true};
            auto hull=modern::outline(f,spike);
            auto field=motifs::Field::forSingle(hull);
            assert(field);
            bool painted=false;
            assert(motifs::accent(style,hull,*field,0,2,[&](Face detail,int,motifs::Tone tone){
                for(auto p:corners(detail))for(size_t i=0;i<hull.size();++i)
                    assert(geometry::cross(hull[i],hull[(i+1)%hull.size()],p)>-.015f);
                painted|=tone==motifs::Tone::Light;
                return true;
            }));
            assert(painted);
        }
    }
}

static void testSlopeRibbons() {
    using namespace circles::modern;
    struct Piece {Polygon hull;int phase;bool filament;};
    auto paint=[](std::vector<Face> const& faces) {
        Borders border;
        for(auto f:faces)border.add(outline(f,false));
        border.finish();
        SlopeProfile profile;
        for(auto f:faces)if(f.id!=blockFace)profile.observe(f,border);
        for(auto f:faces)profile.add(outline(f,false),border);
        profile.finish();
        assert(profile.active());
        std::vector<Piece> result;
        for(auto f:faces) {
            auto hull=outline(f,false);
            assert(profile.draw(hull,693,[&](Face const& piece,int phase,bool filament) {
                auto tri=outline(piece,false);
                for(auto v:tri)for(size_t i=0;i<hull.size();++i)
                    assert(geometry::cross(hull[i],hull[(i+1)%hull.size()],v)>-.015f);
                result.push_back({std::move(tri),phase,filament});
                return true;
            }));
        }
        return result;
    };
    auto phaseAtSample=[](auto const& pieces,Point p) {
        for(auto const& piece:pieces)if(classic::inside(piece.hull,p))
            return piece.phase+(piece.filament?4:0);
        return -1;
    };
    auto expect=[&](auto const& pieces,Point p,int row,bool filament) {
        assert(phaseAtSample(pieces,p)==(row+int(filament))%4+(filament?4:0));
    };

    // Equivalent to the screenshot: shallow ramps and several rows of separate fill blocks.
    std::vector<Face> pieces;
    for(int i=0;i<5;++i) {
        pieces.push_back({shallowFace,{30.f+60*i,15.f+30*i},{60,30},0,false,false});
        for(int j=0;j<i;++j)for(int k:{0,1})
            pieces.push_back({blockFace,{15.f+30*k+60*i,15.f+30*j},{30,30},0,false,false});
    }
    auto tiled=paint(pieces);
    auto plain=paint({Face{shallowFace,{150,75},{300,150},0,false,false}});
    for(float x:{45.f,59.93f,60.07f,74.6f,119.7f,151.9f,221.1f,295.f}) {
        for(int row=0;28*row+16<x*.5f;++row) {
            for(bool thread:{false,true}) {
                Point p{x,x*.5f-28*row-(thread?10.75f:5.3f)};
                expect(tiled,p,row,thread);expect(plain,p,row,thread);
            }
            assert(phaseAtSample(tiled,{x,x*.5f-28*row-14})==-1);
        }
    }
    // The only fold occurs at the actual apex, even with different flank angles.
    for(bool ceiling:{false,true}) {
        auto pair=paint({{shallowFace,{-120,0},{240,120},0,false,ceiling},
                         {steepFace,{60,0},{120,120},0,true,ceiling}});
        float sign=ceiling?-1:1;
        for(float x:{-174.2f,-.4f,.4f,80.2f}) {
            float roof=x<0?60+x*.5f:60-x;
            expect(pair,{x,sign*(roof-5.3f)},0,false);
            expect(pair,{x,sign*(roof-10.75f)},0,true);
        }
    }
    for(bool fx:{false,true})for(bool fy:{false,true}) {
        auto steep=paint({Face{steepFace,{0,0},{120,240},0,fx,fy}});
        for(float y:{-47.f,2.5f,68.f}) {
            float slopeX=(fy?-y:y)*.5f;
            expect(steep,{(fx?-1.f:1.f)*(slopeX+5.3f),y},0,false);
            expect(steep,{(fx?-1.f:1.f)*(slopeX+10.75f),y},0,true);
        }
    }
    // Two active contours can meet inside a tile. Follow the nearest face on
    // either side of the centerline, including at the diamond's widest point.
    auto diamond=paint({{steepFace,{-60,60},{120,120},0,false,false},
                        {steepFace,{60,60},{120,120},0,true,false},
                        {steepFace,{-60,-60},{120,120},0,false,true},
                        {steepFace,{60,-60},{120,120},0,true,true}});
    for(float x:{-65.f,-.3f,.3f,78.f})for(int side:{-1,1}) {
        float h=120-std::abs(x);
        expect(diamond,{x,side*(h-5.3f)},0,false);
        expect(diamond,{x,side*(h-38.75f)},1,true);
    }
    // A quarter turn, or a freely rotated ramp, must use the transformed diagonal.
    for(float angle:{33.f,90.f,201.f}) {
        Face f{shallowFace,{135,91},{120,60},angle,false,false};
        auto rotated=paint({f});
        auto a=f.point(-.5f,-.5f),b=f.point(.5f,.5f),corner=f.point(.5f,-.5f);
        for(float u:{.35f,.69f}) {
            auto p=a+delta(b,a)*u;
            if(std::abs(b.x-a.x)>=std::abs(b.y-a.y))
                p.y+=std::copysign(5.3f,corner.y-(a.y+(corner.x-a.x)*(b.y-a.y)/(b.x-a.x)));
            else p.x+=std::copysign(5.3f,corner.x-(a.x+(corner.y-a.y)*(b.x-a.x)/(b.y-a.y)));
            expect(rotated,p,0,false);
        }
    }
    // An internal diagonal shared by two triangles is not an exposed guide.
    Face a{steepFace,{0,0},{30,30},0,false,false},b=a;b.flipX=b.flipY=true;
    Borders border;border.add(outline(a,false));border.add(outline(b,false));border.finish();
    SlopeProfile buried;buried.observe(a,border);buried.observe(b,border);
    buried.add(outline(a,false),border);buried.add(outline(b,false),border);buried.finish();
    assert(!buried.active());
}

static void testHillFill() {
    using hills::Fill;
    auto ridge=[](int height,float width,bool broken,bool ceiling=false) {
        std::vector<Face> result;
        for(int side:{-1,1})for(int i=0;i<height;++i) {
            if(broken && ((side<0 && (i==3 || i==4)) || (side>0 && (i==2 || i==3))))continue;
            Point p{417+side*(i+.5f)*width,285+(ceiling?-1:1)*(height-i-.5f)*30};
            result.push_back({width==60?shallowFace:steepFace,p,{width,30},0,side>0,ceiling});
        }
        return result;
    };
    auto generate=[](auto source,Fill mode) {
        std::vector<Face> fill;
        std::reverse(source.begin(),source.end());
        assert(hills::fill(source,mode,[&](Face f){fill.push_back(f);return true;}));
        return fill;
    };
    for(float width:{30.f,60.f})for(bool ceiling:{false,true}) {
        auto whole=ridge(5,width,false,ceiling);
        auto body=generate(whole,Fill::Hills);
        assert(body.size()==size_t(20*width/30));
        for(auto f:body) {
            assert(f.id==blockFace && f.size.width==30 && f.size.height==30);
            float x=std::abs(f.center.x-417)+15;
            float y=(ceiling?-1.f:1.f)*(f.center.y-285)+15;
            assert(y>=30 && y<=150-x*30/width+.001f);
        }
        assert(generate(whole,Fill::Outline).empty());
        assert(!hills::fill(whole,Fill::Hills,[](Face){return false;}));

        auto split=ridge(6,width,true,ceiling);
        auto fake=generate(split,Fill::FakePass);
        assert(fake.size()==size_t(30*width/30+4));
        int missing=0;
        for(auto f:fake)if(f.id!=blockFace) {
            ++missing;
            assert(std::none_of(split.begin(),split.end(),[&](Face known){return near(f.center,known.center);}));
        }
        assert(missing==4);
        assert(generate(split,Fill::Hills).empty());
        split.erase(std::remove_if(split.begin(),split.end(),[](Face f){return f.flipX;}),split.end());
        assert(generate(split,Fill::FakePass).empty());
    }
    auto bad=ridge(5,30,false);
    for(auto& f:bad)if(f.flipX)f.center.x+=2;
    assert(generate(bad,Fill::FakePass).empty());
    auto floating=ridge(5,30,false);
    auto second=floating;for(auto& f:second)f.center.x+=420;
    floating.insert(floating.end(),second.begin(),second.end());
    assert(generate(floating,Fill::FakePass).size()==40);
}

static void testClassic() {
    using geometry::Polygon;
    // A peak, a ceiling and a separate diamond in one selection have distinct axes.
    Polygon hill{{-150,0},{150,0},{0,150}};
    Polygon ceiling{{250,300},{400,150},{550,300}};
    Polygon diamond{{600,150},{720,30},{840,150},{720,270}};
    auto frames=classic::frames({hill,ceiling,diamond});
    assert(near(frames[0].center,{0,0}) && near(frames[1].center,{400,300}));
    assert(near(frames[2].center,{720,150}));
    for(auto const& hull:{hill,ceiling,diamond}) {
        auto f=classic::frames({hull}).front();
        std::vector<std::pair<Polygon,int>> light;
        assert(classic::bands(hull,f,[&](Face const& face,int phase) {
            assert(phase>=0 && phase<3 && isLightFace(face.id));
            auto polygon=modern::outline(face,false);
            for(auto p:polygon)assert(classic::inside(hull,p));
            light.emplace_back(polygon,phase);return true;
        }));
        assert(!classic::bands(hull,f,[](Face const&,int){return false;}));
        // Raster samples from the serialized triangle geometry must either carry
        // the whole ring's phase or fall in the black band, on both sides of a fold.
        for(float u=-4.93f;u<5;u+=.29f)for(float v=-4.82f;v<5;v+=.37f) {
            float d=std::abs(u)+std::abs(v);
            if(std::abs(d-std::round(d))<.003f)continue;
            Point p{f.center.x+u*f.tile.width,f.center.y+v*f.tile.height};
            if(!classic::inside(hull,p))continue;
            int band=f.depth-1-int(std::floor(d)),phase=-1;
            for(auto const& [tri,ch]:light)if(classic::inside(tri,p)){phase=ch;break;}
            assert(phase==(band%2==0?(band/2%3+3)%3:-1));
        }
    }
    auto tiles=classic::frames({{{0,0},{60,0},{60,30},{0,30}},{{10,30},{30,30},{10,60}}});
    assert(near(tiles[0].center,tiles[1].center) && tiles[0].depth==tiles[1].depth);

    Circuit circuit{{81,82,83,0},{1,2,3,4},5};
    for(int speed:{0,1,2}) {
        float step=pulseStep(speed,false);
        auto events=sequence(circuit,{255,58,19},step,30,630,120,false);
        int bases=0,pulses=0,spawns=0;
        for(auto t:events) {
            if(t.id==899){++bases;assert(t.color.r==0 && t.color.g==0 && t.color.b==0);}
            if(t.id==1006) {
                assert(t.target==81+pulses && t.phaseGroup==1+pulses);
                constexpr std::array greens{58,121,196};
                assert(t.color.r==255 && t.color.g==greens[pulses] && t.color.b==19);
                assert(t.fadeIn==0 && t.hold==0 && std::abs(t.fadeOut-step*4.68f)<.0001f);
                ++pulses;
            }
            if(t.id==1268 && t.phaseGroup) {assert(t.target==t.phaseGroup%4+1 && t.delay==step);++spawns;}
        }
        assert(bases==3 && pulses==3 && spawns==4);
    }
    assert((shiftHue({77,77,77},35).b==77));
}

int main() {
    testClassic();
    auto alpha=parse(edgeAlphaRecord(23,45.f,2,7));
    assert(alpha.at(1)=="1007" && alpha.at(51)=="23" && std::stof(alpha.at(35))==.55f);
    assert(alpha.at(10)=="0" && alpha.at(2)=="0" && alpha.at(20)=="2" && alpha.at(61)=="7" && !alpha.contains(62));
    auto migrated=parse(withEdgeAlpha("1,503,57,3.17,21,991,22,11,41,1,42,1,43,old,44,old,6,45,96,1;",23));
    assert(migrated.at(57)=="3.17.23" && migrated.at(21)=="991" && migrated.at(22)=="11" && migrated.at(96)=="1");
    assert(!migrated.contains(41) && !migrated.contains(44));
    assert(parse(withEdgeAlpha("1,503",11)).at(57)=="11");
    assert(withEdgeAlpha("1,503,6",11).empty());
    testOutlineBacking();
    testModern();
    testSlopeRibbons();
    testMotifs();
    testHillFill();
    static_assert(isLightFace(266) && isLightFace(699) && isLightFace(700));
    static_assert(!isLightFace(693) && !isLightFace(3638));
    assert(slopeFace({30,30})==699 && slopeFace({60,30})==700);
    for(int cell=-12;cell<=12;++cell) {
        Point p{30.f*cell+15,45};
        auto phase=phaseAt(p);
        assert(phase>=0 && phase<4);
        assert(phase!=phaseAt({p.x+30,p.y}) && phase!=phaseAt({p.x,p.y+30}));
        assert(phase==phaseAt({p.x+240,p.y}));
    }
    for(bool fx:{false,true})for(bool fy:{false,true})for(float angle:{0.f,90.f,217.f}) {
        for(int id:{266,699,700}) {
            Face face{id,{135,-45},{id==700?90.f:33.f,24},angle,fx,fy};
            int count=0;
            faces(face,false,[&](Face const& f) {
                assert(f.id==id && near(f.center,face.center) && f.angle==angle);
                assert(f.size.width==face.size.width && f.size.height==24 && f.flipX==fx && f.flipY==fy);
                ++count;
            });
            assert(count==1);
        }
        Face spike{699,{30,45},{48,27},angle,fx,fy};
        int halves=0;
        faces(spike,true,[&](Face const& half) {
            assert(half.id==699 && half.size.width==24 && half.size.height==27);
            assert(near(half.point(.5f,.5f),spike.point(0,.5f)));
            assert(near(half.point(-.5f,-.5f),spike.point(halves==0?-.5f:.5f,-.5f)));
            assert(near(half.point(.5f,-.5f),spike.point(0,-.5f)));
            ++halves;
        });
        assert(halves==2);
    }
    Circuit ids{{973,971,970,967},{4,8,9,15},16};
    for(float step:{.18f,.105f,.07f}) {
        auto triggers=sequence(ids,{255,128,47},step,30,630,150);
        std::map<int,std::map<int,std::string>> pulses,spawns,defaults;
        int start=0,stop=0;
        for(auto const& t:triggers) {
            auto r=parse(record(t,3,12));
            assert(r.at(36)=="1" && r.at(20)=="3" && r.at(61)=="12");
            if(t.phaseGroup) {
                assert(r.at(57)==std::to_string(t.phaseGroup)+".16" && r.at(62)=="1" && r.at(87)=="1");
                (t.id==1006?pulses:spawns).emplace(t.phaseGroup,r);
            } else if(t.id==899) {
                assert(std::stof(r.at(2))<30 && r.at(35)=="1");
                defaults.emplace(std::stoi(r.at(23)),r);
            } else if(t.id==1268) {
                assert(std::stof(r.at(2))==30);start=std::stoi(r.at(51));
            } else {
                assert(t.id==1049 && std::stof(r.at(2))==630 && r.at(56)=="0");stop=std::stoi(r.at(51));
            }
        }
        assert(start==4 && stop==16 && spawns.size()==4 && pulses.size()==4 && defaults.size()==4);
        int phase=start;
        for(int tick=0;tick<20;++tick) {
            auto const& r=pulses.at(phase);
            assert(r.at(52)=="0" && r.at(48)=="0" && r.at(7)=="255" && r.at(8)=="128" && r.at(9)=="47");
            int channel=std::stoi(r.at(51));
            assert(channel==ids.channels[tick%4] && std::stoi(defaults.at(channel).at(7))<75);
            float envelope=std::stof(r.at(45))+std::stof(r.at(46))+std::stof(r.at(47));
            assert(envelope>step && envelope<4*step);
            assert(std::abs(std::stof(spawns.at(phase).at(63))-step)<.0001f);
            phase=std::stoi(spawns.at(phase).at(51));
        }
    }
}
