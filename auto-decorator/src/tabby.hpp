#pragma once

#include "styles.hpp"
#include <array>
#include <cstdint>

namespace styles::tabby {
    inline constexpr int gradientID = 1012;
    inline constexpr int glintID = 1158;

    // Tabby (27478528): source colours 20, 19, 18, 17 and 16, bottom to top.
    // These are the upright and reflected gradients around x=5461, group 9.
    struct Stripe {
        int left, lower, upper;
        std::string_view tint;
    };
    inline constexpr std::array stripes{
        Stripe{5459,-2,28,"30.5882a1a0a1a1"},
        Stripe{5461,6,36,"80a1a0a1a1"},
        Stripe{5461,14,44,"134.1176a1a0a1a1"},
        Stripe{5461,22,52,"172a1a0a1a1"},
        Stripe{5461,34,64,"-156.2353a1a0a1a1"}
    };

    constexpr bool rainbow(std::int64_t col, std::int64_t row) {
        return col % 2 == 0 ? row % 2 != 0 : row % 2 == 0;
    }

    struct Point { float x, y; };
    // Six tiles of object 1186, followed by four small highlights of object 1158.
    inline constexpr std::array bricks{Point{465,195}, Point{465,225}, Point{465,255},
                                       Point{465,285}, Point{495,195}, Point{495,285}};
    inline constexpr std::array glints{Point{1837.5f,172.5f}, Point{1867.5f,232.5f},
                                       Point{1822.5f,232.5f}, Point{1837.5f,187.5f}};

    template<class Canvas, class Stamp>
    void draw(Canvas& c, Theme const& theme, bool lights, Stamp stamp) {
        c.box(0,0,1,1,theme.face,0);
        // Give the original lamps one recessed bay across a span of masonry.
        // Mirroring swaps bays between platforms without breaking up the spectrum.
        auto side=[&](float x){return lights?x:1.f-x;};
        auto panel=[&](float a,float b,float u,float v,auto tint,int z) {
            if(lights) c.box(a,b,u,v,tint,z); else c.box(1-u,b,1-a,v,tint,z);
        };
        for(auto tile:bricks) {
            float x=.045f+.38f*(tile.x-435)/84.f, y=.06f+.88f*(tile.y-174)/132.f;
            panel(x-.060f,y-.088f,x+.060f,y+.088f,theme.frame,1);
            panel(x-.057f,y-.081f,x+.056f,y-.055f,theme.face,2);
            panel(x-.056f,y-.032f,x-.050f,y+.035f,theme.secondary,2);
            panel(x-.060f,y+.065f,x+.060f,y+.088f,theme.glow,2);
        }
        panel(.465f,.09f,.477f,.90f,theme.frame,2);
        panel(.493f,.09f,.95f,.106f,theme.frame,2);
        panel(.51f,.88f,.936f,.892f,theme.frame,2);
        for(int i=0;i<7;++i) {
            float x=.52f+i*.055f;
            panel(x,.053f,x+.026f,.069f,i==0 || i==4 ? theme.glow:theme.frame,2);
        }
        for(auto const& stripe:stripes) for(int dx:{0,22}) {
            float x=.50f+.435f*(stripe.left+dx-5444)/56.f;
            float w=.435f*30.f/56, h=.78f*30.f/96;
            stamp(gradientID,side(x),.12f+.78f*(stripe.lower+17)/96.f,w,h,180.f,true,stripe.tint,3);
            stamp(gradientID,side(x),.12f+.78f*(stripe.upper+17)/96.f,w,h,0.f,false,stripe.tint,3);
        }
        for(auto glint:glints)
            stamp(glintID,side(.06f+.38f*(glint.x-1800)/90),.10f+.79f*(glint.y-150)/90,
                  .047f,.08f,0.f,false,theme.secondary,4);
    }
}
