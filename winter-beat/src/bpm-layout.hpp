#pragma once
#include <algorithm>
#include <cmath>
#include <optional>
#include <vector>

namespace winterbeat::layout {
struct Beat {
    double time;
    bool downbeat;
    int spikes;
    bool pad;
};

inline std::optional<std::vector<Beat>> plan(double bpm, int bars, double firstBeat, double songOffset) {
    if (!std::isfinite(bpm) || bpm<40 || bpm>300 || bars<1 || bars>64 ||
        !std::isfinite(firstBeat) || std::abs(firstBeat)>3600 ||
        !std::isfinite(songOffset) || std::abs(songOffset)>86400) return {};
    const double interval=60/bpm, origin=firstBeat-songOffset;
    // Keep bar accents relative to the song when a level starts midway through a measure.
    int first=std::max(0,int(std::ceil((1.-origin)/interval-1.e-9)));
    std::vector<Beat> result;
    // Each four-bar phrase has a different rhythm. Let the cube land before asking for another jump.
    constexpr unsigned phrases[]{
        0b0101001001010001u, 0b1001000100100101u, 0b0010100101010001u
    };
    double nextJump=0;
    for (int i=0;i<bars*4;++i) {
        int n=first+i, phase=n%16;
        double t=origin+n*interval;
        bool accent=(phrases[(n/16)%3] & (1u<<phase))!=0;
        bool pad=false;
        int spikes=0;
        if (accent && t>=nextJump) {
            spikes=(phase==7 || phase==12) ? 2 : 1;
            pad=phase==0 && n>=16 && (n/16)%3==1;
            nextJump=t+(pad ? 1.15 : .75);
        }
        result.push_back({t,n%4==0,spikes,pad});
    }
    return result;
}
}
