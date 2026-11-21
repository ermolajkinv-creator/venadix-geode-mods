#pragma once

#include <array>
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
    // Only the entry and exit depend on player X. The four Spawn triggers
    // advance on elapsed game time, including while the player stands still.
    inline std::vector<Trigger> sequence(Circuit c, RGB color, float step,float entry,float exit,float y) {
        std::vector<Trigger> out;
        for(int i=0;i<4;++i) {
            float ambient=.14f+.045f*i;
            Trigger base{899,c.channels[i],std::min(-30.f,entry-30.f),y+i*6.f};
            base.color={int(color.r*ambient),int(color.g*ambient),int(color.b*ambient)};
            out.push_back(base);
            Trigger pulse{1006,c.channels[i],entry+4.f*i,y+30.f,c.phases[i],c.runGroup};
            pulse.color=color;
            pulse.fadeIn=step*.35f; pulse.hold=step*.50f; pulse.fadeOut=step*1.6f;
            out.push_back(pulse);
            Trigger next{1268,c.phases[(i+1)%4],entry+4.f*i,y+42.f,c.phases[i],c.runGroup};
            next.delay=step;
            out.push_back(next);
        }
        out.push_back({1268,c.phases[0],entry,y+54.f});
        out.push_back({1049,c.runGroup,exit,y+54.f});
        return out;
    }
}
