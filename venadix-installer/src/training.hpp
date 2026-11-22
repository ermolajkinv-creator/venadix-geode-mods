#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <cstdint>
#include <optional>
#include <limits>
#include <random>
#include <sstream>
#include <string>
#include <vector>

namespace training {
enum Reason : unsigned { noclip=1, speed=2, replay=4, route=8, startPos=16, hitboxView=32, mirror=64, visiblePlayer=128, gravityGuide=256, autoClick=512, manual=1024 };
enum class Mode { off, record, play, search };

struct Attempt {
    unsigned used=0;
    bool protectedRun=false;
    void note(unsigned reasons, bool autoSafe) {
        used |= reasons;
        protectedRun |= autoSafe && used!=0;
    }
    void restart(bool fromCheckpoint) {
        if (!fromCheckpoint) *this={};
    }
};

inline std::string reasons(unsigned flags) {
    std::string result;
    for (auto [flag,name] : std::array<std::pair<Reason,char const*>,11>{{
            {noclip,"Noclip"},{speed,"Speedhack"},{replay,"Replay"},{route,"Auto Route"},{startPos,"StartPos"},{hitboxView,"Hitboxes"},{mirror,"Mirror"},{visiblePlayer,"Show Player"},{gravityGuide,"Gravity"},{autoClick,"Auto Clicker"},{manual,"Manual Safe"}}}) {
        if (!(flags & flag)) continue;
        if (!result.empty()) result += " + ";
        result += name;
    }
    return result;
}

struct Input {
    unsigned tick;
    int button;
    bool down, p1;
    bool operator==(Input const&) const = default;
};
using Tape=std::vector<Input>;
constexpr size_t maxInputs=500000;
constexpr size_t maxRecordingBytes=16*1024*1024;
constexpr unsigned manualSlots=3;
inline std::string tapeSuffix(bool route, unsigned slot) {
    if (route) return "route.vnr";
    if (slot==0) return "manual.vnr"; // Slot 1 uses the 2.0.0 filename.
    return "manual-"+std::to_string(slot+1)+".vnr";
}

inline size_t cycleIndex(size_t index,size_t last,int direction) {
    if (direction<0) return index==0 ? last : index-1;
    return index>=last ? 0 : index+1;
}
inline std::optional<int> startPercent(float x,float length,bool platformer) {
    if (platformer || !std::isfinite(x) || !std::isfinite(length) || length<=0) return {};
    return static_cast<int>(std::lround(std::clamp(x/length,0.f,1.f)*100.f));
}

struct RecordingInfo {
    unsigned duration;
    size_t count;
};
inline std::optional<RecordingInfo> readRecordingInfo(std::istream& in) {
    std::string version;
    int64_t duration, count;
    if (!(in>>version>>duration>>count) || version!="V1" ||
        duration<0 || duration>std::numeric_limits<unsigned>::max() ||
        count<0 || count>int64_t(maxInputs)) return {};
    return RecordingInfo{static_cast<unsigned>(duration),static_cast<size_t>(count)};
}
struct SavedTake {
    bool exists=false;
    std::optional<RecordingInfo> info;
};
inline SavedTake inspectTake(std::filesystem::path const& path) {
    std::error_code ec;
    auto size=std::filesystem::file_size(path,ec);
    if (ec) return {ec!=std::errc::no_such_file_or_directory,{}};
    if (size>maxRecordingBytes) return {true,{}};
    std::ifstream in(path,std::ios::binary);
    char first[96]{};
    if (!in.getline(first,sizeof(first))) return {true,{}};
    std::istringstream header(first);
    auto info=readRecordingInfo(header);
    if (info && info->count>size/7) info.reset();
    return {true,info};
}

struct Recording {
    unsigned duration=0;
    Tape events;
};
inline std::string encode(Recording const& r) {
    std::ostringstream out;
    out<<"V1 "<<r.duration<<' '<<r.events.size()<<'\n';
    for (auto e:r.events) out<<e.tick<<' '<<e.button<<' '<<e.down<<' '<<e.p1<<'\n';
    return out.str();
}
inline std::optional<Recording> decode(std::string const& text) {
    std::istringstream in(text);
    Recording r;
    auto info=readRecordingInfo(in);
    if (!info || info->count>text.size()/7) return {};
    r.duration=info->duration;
    unsigned last=0;
    for (size_t i=0;i<info->count;++i) {
        Input e{};
        if (!(in>>e.tick>>e.button>>e.down>>e.p1) || e.tick<last || e.tick>r.duration || e.button<1 || e.button>3) return {};
        r.events.push_back(e);
        last=e.tick;
    }
    in>>std::ws;
    if (!in.eof()) return {};
    return r;
}
template<class Send>
void advance(Tape const& tape,size_t& cursor,unsigned tick,Send send) {
    while (cursor<tape.size() && tape[cursor].tick<=tick) send(tape[cursor++]);
}

// Retry a promising sequence, changing inputs near the last failure. Occasional
// longer rewinds can escape a route that went wrong several obstacles earlier.
class RouteSearch {
    std::mt19937 random;
    Tape best, prefix;
    size_t cursor=0;
    unsigned bestTick=0, nextChange=0;
    int held=0;
    bool platformer=false;
    unsigned between(unsigned lo,unsigned hi) { return std::uniform_int_distribution<unsigned>(lo,hi)(random); }
    void apply(Input e) {
        int bit=1<<e.button;
        held=e.down ? held|bit : held&~bit;
        current.push_back(e);
    }
public:
    unsigned trial=0;
    double bestScore=-std::numeric_limits<double>::infinity();
    Tape current;
    explicit RouteSearch(unsigned seed=77123) : random(seed) {}
    void begin(bool platform) {
        platformer=platform;
        ++trial;
        unsigned rewind=trial%7==0 ? between(180,850) : between(15,150);
        unsigned keep=bestTick>rewind ? bestTick-rewind : 0;
        auto end=std::lower_bound(best.begin(),best.end(),keep,[](Input e,unsigned t){return e.tick<t;});
        prefix.assign(best.begin(),end);
        current.clear(); cursor=0; held=0;
        nextChange=trial==1 ? 0 : keep;
    }
    template<class Send> void step(unsigned tick,Send send) {
        advance(prefix,cursor,tick,[&](Input e){apply(e);send(e);});
        if (tick<nextChange || current.size()+3>maxInputs) return;
        int buttons=0;
        // First attempt walks the simple route and measures where it fails.
        if (trial>1 && between(0,99)<52) buttons |= 1<<1;
        if (platformer) buttons |= 1<<(trial>1 && between(0,99)<15 ? 2 : 3);
        for (int b=1;b<=3;++b) {
            int bit=1<<b;
            if ((held ^ buttons)&bit) {
                Input e{tick,b,(buttons&bit)!=0,true};
                apply(e); send(e);
            }
        }
        nextChange=tick+between(5,42);
    }
    void finish(double score,unsigned bestAt) {
        if (score<=bestScore) return;
        bestScore=score;
        bestTick=bestAt;
        best=current;
    }
};
}
