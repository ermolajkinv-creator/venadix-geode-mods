#include "../src/pattern.hpp"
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

static float area(Polygon const& hull,Point origin) {
    float sum=0;
    bool ok=bands(hull,origin,[&](int ring,Point a,Point b,Point c) {
        assert(ring>=0 && ring<4);
        for(auto p:{a,b,c})for(size_t i=0;i<hull.size();++i)
            assert(geometry::cross(hull[i],hull[(i+1)%hull.size()],p)>-.02f);
        float total=0;
        for(auto [p,pose]:geometry::trianglePieces<Pose>(a,b,c,Size{30,30})) {
            assert(std::isfinite(p.x+p.y+pose.angle));
            total+=.5f*pose.sx*pose.sy*900;
        }
        assert(std::abs(total-.5f*geometry::cross(a,b,c))<.03f);
        sum+=total;return true;
    });
    assert(ok);
    return sum;
}

int main() {
    Point origin{1437,21};
    Polygon tile{{1410,-30},{1470,-30},{1470,30},{1410,30}};
    float full=area(tile,origin);
    float halves=area({tile[0],tile[1],tile[2]},origin)+area({tile[0],tile[2],tile[3]},origin);
    assert(full>1400 && full<2200 && std::abs(full-halves)<.03f);
    assert(area({{0,4},{20,0},{16,35}},origin)>80);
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
