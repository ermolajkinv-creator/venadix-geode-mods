#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <vector>

namespace circles {
    struct RGB { int r,g,b; };
    struct Trigger {
        int id, target; float x, y;
        int phaseGroup=0, runGroup=0;
        float delay=0, fadeIn=0, hold=0, fadeOut=0;
        RGB color{};
    };
    struct Circuit {
        std::array<int,4> channels, phases;
        int runGroup;
    };
    inline RGB shiftHue(RGB color,int degrees) {
        int hi=std::max({color.r,color.g,color.b}),lo=std::min({color.r,color.g,color.b});
        int chroma=hi-lo;
        if(chroma==0 || degrees==0)return color;
        float sector=color.r==hi?float(color.g-color.b)/chroma:
                     color.g==hi?2.f+float(color.b-color.r)/chroma:4.f+float(color.r-color.g)/chroma;
        sector=std::fmod(sector+6.f+degrees/60.f,6.f);
        int mid=lo+int(std::round(chroma*(1.f-std::abs(std::fmod(sector,2.f)-1.f))));
        switch(int(sector)) {
            case 0:return {hi,mid,lo};case 1:return {mid,hi,lo};case 2:return {lo,hi,mid};
            case 3:return {lo,mid,hi};case 4:return {mid,lo,hi};default:return {hi,lo,mid};
        }
    }
    inline float pulseStep(int speed,bool modern) {
        constexpr std::array classicSteps{.105f,.0641022f,.045f};
        constexpr std::array modernSteps{.18f,.105f,.07f};
        return (modern?modernSteps:classicSteps)[speed];
    }
    // Only the entry and exit depend on player X. The four Spawn triggers
    // advance on elapsed game time, including while the player stands still.
    inline std::vector<Trigger> sequence(Circuit c, RGB color, float step,float entry,std::optional<float> exit,float y,bool modern=true) {
        std::vector<Trigger> out;
        for(int i=0;i<4;++i) {
            if(modern || i<3) {
                float ambient=modern?.14f+.045f*i:0.f;
                Trigger base{899,c.channels[i],std::min(-30.f,entry-30.f),y+i*6.f};
                base.color={int(color.r*ambient),int(color.g*ambient),int(color.b*ambient)};
                out.push_back(base);
                Trigger pulse{1006,c.channels[i],entry+4.f*i,y+30.f,c.phases[i],c.runGroup};
                constexpr std::array hueOffsets{0,16,35};
                pulse.color=modern?color:shiftHue(color,hueOffsets[i]);
                pulse.fadeIn=modern?step*.35f:0.f;
                pulse.hold=modern?step*.50f:0.f;
                pulse.fadeOut=step*(modern?1.6f:4.68f);
                out.push_back(pulse);
            }
            Trigger next{1268,c.phases[(i+1)%4],entry+4.f*i,y+42.f,c.phases[i],c.runGroup};
            next.delay=step;
            out.push_back(next);
        }
        out.push_back({1268,c.phases[0],entry,y+54.f});
        if(exit)out.push_back({1049,c.runGroup,*exit,y+54.f});
        return out;
    }
}
