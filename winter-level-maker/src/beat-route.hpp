#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>
#include <vector>

namespace winter::clicks {
struct Point { float x, y; };
struct Beat {
    Point press;
    double time;
    bool groundJump;
    int up;
    std::optional<Point> obstacle;
    std::optional<Point> apex, rising, clearEnd;
    std::optional<double> landed;
    float landingX = 0;
    bool regularCube = true;
};

// Keep just the first clear obstacle position after each individual press.
struct Take {
    std::vector<Beat> beats;
    double lastTime = -1;
    bool held = false;
    bool finished = false;
    std::optional<size_t> flight;

    bool observe(double time, Point pos) {
        if (finished || !std::isfinite(time) || !std::isfinite(pos.x) || !std::isfinite(pos.y))
            return false;
        if (time + 0.0001 < lastTime && !beats.empty()) {
            finished = true; // Returning to a checkpoint starts a different take.
            return false;
        }
        lastTime = time;
        if (flight) {
            auto& jump=beats[*flight];
            float height=pos.y-jump.press.y;
            if (!jump.apex || pos.y>jump.apex->y) jump.apex=pos;
            if (height>=34.f) {
                if (!jump.rising) jump.rising=pos;
                jump.clearEnd=pos;
            }
            if (jump.rising && height<=2.f) {
                jump.landed=time;
                jump.landingX=pos.x;
                flight.reset();
            }
        }
        if (beats.empty()) return true;
        auto& beat = beats.back();
        if (beat.obstacle) return true;
        float dx = std::abs(pos.x - beat.press.x);
        if (beat.groundJump) {
            // The spike is half-size, on the takeoff surface, below the recorded arc.
            if (time - beat.time <= .6 && dx >= 25.f && (pos.y - beat.press.y) * beat.up >= 32.f)
                beat.obstacle = Point{pos.x, beat.press.y - beat.up * 7.5f};
        } else if (std::hypot(pos.x - beat.press.x, pos.y - beat.press.y) >= 55.f) {
            beat.obstacle = pos;
        }
        return true;
    }

    void input(bool down, double time, Point pos, bool groundJump, bool inverted, bool regularCube=true) {
        if (!observe(time, pos) || down == held) return;
        held = down;
        if (down) {
            Beat beat{};
            beat.press=pos; beat.time=time; beat.groundJump=groundJump;
            beat.up=inverted ? -1 : 1; beat.regularCube=regularCube;
            beats.push_back(beat);
            if(groundJump && !inverted) flight=beats.size()-1;
        }
    }

    // Only procedural decoration and subsequent template chunks use this value.
    // Beat objects themselves always use the full recorded coordinates.
    uint32_t pattern() const {
        uint32_t hash = 2166136261u;
        double previous = beats.empty() ? 0 : beats.front().time;
        for (auto const& beat : beats) {
            auto interval = static_cast<uint32_t>(std::llround((beat.time - previous) * 1000));
            hash = (hash ^ interval) * 16777619u;
            previous = beat.time;
        }
        return hash;
    }
};
struct Platform { float left, right, top; };
struct Section {
    float offset=0;
    std::vector<Platform> platforms;
    std::vector<Point> spikes;
};

// Keep every input at its recorded X. A higher landing starts only after the
// front of the cube has cleared it. Keep the runway through the next takeoff.
inline std::vector<Section> terraces(Take const& take) {
    auto const& beats=take.beats;
    std::vector<Section> result(beats.size());
    std::vector<size_t> jumps;
    for(size_t i=0;i<beats.size();++i) {
        auto const& b=beats[i];
        if(!b.regularCube || b.up<0 || (i && b.press.x<beats[i-1].press.x)) return result;
        if(!b.groundJump) continue;
        if(!jumps.empty() && std::abs(b.press.y-beats[jumps.front()].press.y)>3.f) return result;
        jumps.push_back(i);
    }
    float elevation=0;
    for(size_t j=0;j<jumps.size();++j) {
        size_t index=jumps[j], next=j+1<jumps.size()?jumps[j+1]:beats.size();
        auto const& b=beats[index];
        auto& section=result[index];
        section.offset=elevation;
        float start=b.apex ? b.apex->x : b.press.x+30.f;
        if(b.rising) start=std::max(start,b.rising->x+18.f);
        bool hasAir=next>index+1;
        bool lateAir=hasAir && (!b.apex || beats[next-1].press.x>=b.apex->x-16.f);
        bool clears=b.rising && b.clearEnd && b.clearEnd->x>=start+3.f;
        bool nextKnown=next<beats.size();
        float end=nextKnown ? beats[next].press.x+7.f :
            std::max(b.landingX,start)+65.f;
        // A short unfinished hop has no safe gap. Extend the incoming shelf.
        if(!clears || end<start+22.f) start=b.press.x+7.f;
        float floor=b.press.y-15.f;
        bool canDrop=!hasAir && elevation>=30.f && b.landed && nextKnown &&
                     beats[next].time-*b.landed>.32 && end-b.landingX>85.f;
        if(canDrop) {
            float edge=std::max(start+20.f,b.landingX);
            section.platforms.push_back({start,edge,floor+elevation});
            elevation-=30.f;
            start=edge;
        } else if(lateAir && b.rising && b.clearEnd && b.clearEnd->x-b.rising->x>42.f) {
            // A short island below the mid-air input leaves its recorded flight clear.
            start=b.rising->x+17.f;
            section.platforms.push_back({start,b.clearEnd->x-17.f,floor+elevation+15.f});
            start=b.clearEnd->x-17.f;
        } else if(!lateAir && clears && start>b.press.x+7.f && elevation<60.f) {
            elevation+=30.f;
        }
        // Split very long waits in the renderer; the take remains proportional to clicks.
        if(elevation>0 && end>start) section.platforms.push_back({start,end,floor+elevation});
        if(b.rising && b.clearEnd) {
            float gapEnd=section.platforms.empty()?b.clearEnd->x:section.platforms.front().left;
            float left=b.rising->x+12.f;
            float right=std::min(b.clearEnd->x-12.f,gapEnd-11.f);
            if(right>=left) {
                if(right-left>=28.f) section.spikes.push_back({left,floor+11.25f});
                section.spikes.push_back({right-left>=28.f?right:(left+right)*.5f,floor+11.25f});
            }
        }
        for(size_t i=index+1;i<next;++i) result[i].offset=section.offset;
    }
    return result;
}

}
