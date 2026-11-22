#pragma once

#include "scene.hpp"
#include "../../nine-circles/src/trigger-record.hpp"

namespace background {
inline float pulseStep() {return circles::pulseStep(1,true);}
inline Color pulsePeak(Palette p) {return mix(p.sky,p.accent,.73f);}

// Sample the same four Pulse trigger envelopes for the popup's running preview.
inline Color phaseColor(Palette p,int phase,float seconds) {
    auto peak=pulsePeak(p);
    float base=.14f+.045f*phase;
    Color rest{int(peak.r*base),int(peak.g*base),int(peak.b*base)};
    float t=std::fmod(seconds/pulseStep()+4-phase,4.f);
    float strength=std::clamp(std::min(t/.35f,(2.45f-t)/1.6f),0.f,1.f);
    return mix(rest,peak,strength);
}

struct PulsePlan {
    circles::Circuit circuit{};
    std::vector<std::string> records;
    void build(Palette palette,Bounds fileBounds,int layer) {
        auto c=pulsePeak(palette);
        float entry=std::max(1.f,fileBounds.left);
        float stop=std::max(entry+30.f,fileBounds.right);
        float y=std::max(0.f,fileBounds.bottom-75);
        for(auto const& t:circles::sequence(circuit,{c.r,c.g,c.b},pulseStep(),entry,stop,y))
            records.push_back(circles::record(t,layer,0));
    }
};
}
