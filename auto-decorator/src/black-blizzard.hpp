#pragma once

#include "styles.hpp"
#include <array>
#include <cstdint>
#include <span>

namespace styles::blizzard {
    struct Glint {
        int col, row, turns;
    };

    // Three consecutive patches of sprite 504 on channel 7 from Black Blizzard 2.
    // The source is spaced 10 units across and 20 up. Rotations are clockwise.
    inline constexpr std::array west{
        Glint{0,0,3}, Glint{4,0,2}, Glint{6,0,3}, Glint{0,2,0},
        Glint{4,2,1}, Glint{6,2,0}, Glint{3,3,3}, Glint{7,3,2}
    };
    inline constexpr std::array middle{
        Glint{2,0,2}, Glint{4,0,3}, Glint{2,2,1}, Glint{4,2,0},
        Glint{1,3,3}, Glint{5,3,2}, Glint{7,3,3}
    };
    inline constexpr std::array east{
        Glint{0,0,2}, Glint{2,0,3}, Glint{6,0,2}, Glint{0,2,1},
        Glint{2,2,0}, Glint{6,2,1}, Glint{3,3,2}, Glint{5,3,3}
    };
    inline constexpr std::array<std::span<Glint const>,3> patches{west, middle, east};

    constexpr int patchIndex(std::int64_t col, std::int64_t row) {
        auto value = (col % 3 + 2 * (row % 3)) % 3;
        return static_cast<int>(value < 0 ? value + 3 : value);
    }

    template<class Canvas, class Corner>
    void draw(Canvas& c, Theme const& t, int patch, Corner corner) {
        c.box(0, 0, 1, 1, t.face, 0);
        // A recessed, dark panel with staggered structural ribs. The silver rail
        // tracks an angular break in the casing, like the narrow 468/503 trims.
        constexpr std::array<float,8> ridge{.27f,.43f,.36f,.59f,.34f,.49f,.31f,.40f};
        for(int i=0;i<7;++i) {
            float x=i/7.f,u=(i+1)/7.f;
            float y=ridge[(i+patch)%ridge.size()],v=ridge[(i+1+patch)%ridge.size()];
            c.poly({{x,0},{u,0},{u,v},{x,y}},t.frame,1);
            c.poly({{x,y-.08f},{u,v-.08f},{u,v},{x,y}},t.secondary,2);
            c.stroke(x,y,u,v,.013f,t.accent,3);
            c.stroke(x,y-.13f,u,v-.13f,.017f,t.face,3);
            if(i%3!=1) {
                c.box(x+.024f,.062f,u-.026f,.15f,t.face,2);
                c.stroke(x+.029f,.156f,u-.028f,.156f,.008f,t.secondary,3);
                for(int j=0;j<3;++j) {
                    float vent=x+.032f+j*.018f;
                    c.stroke(vent,.078f,vent+.008f,.13f,.009f,t.frame,3);
                }
            }
        }
        c.wash(0,0,1,.20f,t.face,3);
        for(int i=0;i<3;++i) {
            float x=(i+.08f)/3;
            c.box(x,.65f,x+.275f,.88f,t.frame,1);
            c.box(x+.006f,.67f,x+.27f,.865f,t.face,2);
            c.stroke(x,.90f,x+.22f,.90f,.010f,t.secondary,3);
        }
        // Keep the source rotations and relative spacing across three patches.
        int count=c.width>1.8f*c.height ? 3 : 1;
        for(int i=0;i<count;++i) for(auto g:patches[(patch+i)%3]) {
            float x=(i+.10f+.80f*(g.col+.5f)/8)/count;
            float y=.52f+.42f*(g.row+.5f)/4;
            corner(x,y,.085f,g.turns*90.f,t.glow,4);
        }
    }
}
