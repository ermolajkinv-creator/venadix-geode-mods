#include "../src/video-record.hpp"
#include <cassert>
#include <fstream>
#include <map>
#include <set>

using namespace mosaic;
using namespace mosaic::video;

std::map<int,std::string> properties(std::string record) {
    assert(record.back()==';');
    record.pop_back();
    std::istringstream stream(record);
    std::map<int,std::string> result;
    std::string key, value;
    while (std::getline(stream,key,',')) {
        assert(std::getline(stream,value,','));
        assert(result.emplace(std::stoi(key),value).second);
    }
    return result;
}

void checkPlayback(Clip const& clip) {
    std::vector<int> art, events;
    std::set<int> visible;
    for (size_t i=0; i<clip.frames.size(); ++i) {
        art.push_back(11+3*i);
        events.push_back(12+3*i);
        visible.insert(art.back());
    }
    events.push_back(1500);
    std::map<Time,int> schedule;
    std::multimap<int,std::pair<int,bool>> toggles;
    auto commands=controls(clip,art,events);
    assert(commands.size()==clip.controls());
    for (auto const& c : commands) {
        auto r=properties(record(c,c.atOrigin?0.f:370.f,90.f,4));
        assert(r.at(20)=="4" && r.at(36)=="1");
        int target=std::stoi(r.at(51));
        if (r.at(1)=="1268") {
            assert(!r.contains(62) && !r.contains(57) && std::stof(r.at(2))==370.f);
            assert(schedule.emplace(std::llround(std::stod(r.at(63))*second),target).second);
        } else {
            assert(r.at(1)=="1049");
            if (r.contains(62)) {
                assert(r.at(62)=="1");
                toggles.emplace(std::stoi(r.at(57)),std::pair{target,r.at(56)=="1"});
            } else {
                assert(r.at(56)=="0" && std::stof(r.at(2))==0.f);
                assert(visible.erase(target)==1);
            }
        }
    }
    assert(visible.empty());
    size_t i=0;
    for (auto [when,group] : schedule) {
        auto [first,last]=toggles.equal_range(group);
        for (; first!=last; ++first) {
            auto [target,on]=first->second;
            if (on) visible.insert(target); else visible.erase(target);
        }
        if (i<art.size()) {
            assert(when==clip.frames[i].start && visible==std::set<int>{art[i]});
        } else assert(when==clip.duration && visible.empty());
        ++i;
    }
    assert(i==clip.frames.size()+1);
}

int main(int argc,char** argv) {
    std::atomic_bool stop=false;
    Image red{3,2,std::vector<Pixel>(6,{255,0,0,255})};
    Image blue{3,2,std::vector<Pixel>(6,{0,0,255,255})};
    Settings s{24,4,3};
    std::vector<Time> sampled;
    auto clip=sample(1'125'000,s,stop,[&](Time t) {
        sampled.push_back(t); return t<500'000 || t>=1'000'000 ? red : blue;
    });
    assert((sampled==std::vector<Time>{0,250000,500000,750000,1000000}));
    assert(clip.frames.size()==3 && clip.frames[1].start==500000 && clip.duration==1125000);
    assert(clip.tiles==3 && clip.objectCount(true)==17 && clip.objectCount(false)==16);
    checkPlayback(clip);
    auto still=sample(900*second,s,stop,[&](Time) {return red;});
    assert(still.frames.size()==1 && still.duration==3*second && still.objectCount(false)==6);
    checkPlayback(still);
    auto full=sample(20*second,{16,4,0},stop,[&](Time t) {return t<15*second ? red : blue;});
    assert(full.duration==20*second && full.frames.size()==2 && full.frames.back().start==15*second);
    checkPlayback(full);
    assert(!sample(0,s,stop,[&](Time){return red;}).error.empty());
    assert(!sample(second,s,stop,[&](Time){return Image{};}).error.empty());
    assert(!sample(second,s,stop,[&](Time t){return t?Image{1,1,{{}}}:red;}).error.empty());
    assert(!sample(second,s,stop,[&](Time){stop=true;return red;}).error.empty());
    stop=false;
    Image noise{48,48,std::vector<Pixel>(48*48)};
    auto excess=sample(10*second,{48,12,10},stop,[&](Time t) {
        for (size_t i=0;i<noise.pixels.size();++i) {
            auto c=uint8_t(((i+i/48+t/80000)%2)*255);
            noise.pixels[i]={c,c,c,255};
        }
        return noise;
    });
    assert(!excess.error.empty() && excess.frames.empty());
    if (argc==2) {
        // Raw RGB frames decoded from the MP4 fixture by FFmpeg, sampled at 8 Hz.
        std::ifstream in(argv[1],std::ios::binary);
        auto real=sample(second,{32,8,3},stop,[&](Time) {
            Image grid{32,18,std::vector<Pixel>(32*18)};
            for (auto& p : grid.pixels) {
                char rgb[3];
                if (!in.read(rgb,3)) return Image{};
                p={uint8_t(rgb[0]),uint8_t(rgb[1]),uint8_t(rgb[2]),255};
            }
            return grid;
        });
        assert(real.error.empty() && in.peek()==EOF && real.frames.size()==2);
        assert(real.frames[1].start==500000 && real.tiles==2);
        auto first=real.frames[0].art.tiles[0].color,last=real.frames[1].art.tiles[0].color;
        assert(first.r>first.b && last.b>last.r);
        checkPlayback(real);
    }
}
