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
        if (lights) {
            for (auto const& stripe : stripes) {
                for (int dx : {0,22}) {
                    float x = (stripe.left + dx - 5444) / 56.f;
                    stamp(gradientID,x,(stripe.lower+17)/96.f,30.f/56,30.f/96,180.f,true,stripe.tint,2);
                    stamp(gradientID,x,(stripe.upper+17)/96.f,30.f/56,30.f/96,0.f,false,stripe.tint,2);
                }
            }
        } else {
            for (auto tile : bricks) {
                float x=(tile.x-435)/84.f, y=(tile.y-174)/132.f;
                c.box(x-14/84.f,y-14/132.f,x+14/84.f,y+14/132.f,theme.frame,1);
                c.stroke(x-13/84.f,y+12/132.f,x+13/84.f,y+12/132.f,.015f,theme.glow,2);
            }
            for (auto point : glints)
                stamp(glintID,(point.x-1800)/90,(point.y-150)/90,15.f/90,15.f/90,
                      0.f,false,theme.secondary,3);
        }
    }
}
