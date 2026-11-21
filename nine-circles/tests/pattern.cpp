#include "../src/modern.hpp"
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

int main() {
    testModern();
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
