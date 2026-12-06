#pragma once
#include <cmath>
#include <initializer_list>
#include <numbers>

namespace winter::world {
struct Point { float x, y; };

// Each insignia is drawn in local block coordinates, both in the picker and on geometry.
template<class Stroke, class Dot>
void engrave(unsigned style, bool large, bool mirror, Stroke stroke, Dot dot) {
    unsigned edition = style % 10;
    float angle = float(int(edition % 5) - 2) * .085f;
    float scale = large ? 1.f : .68f;
    auto transform = [&](Point p) {
        float x = p.x * (mirror ? -1.f : 1.f);
        return Point{scale*(x*std::cos(angle)-p.y*std::sin(angle)),
                     scale*(x*std::sin(angle)+p.y*std::cos(angle))};
    };
    float width = .023f + .003f * float(edition % 4);
    auto path = [&](int ink, std::initializer_list<Point> points) {
        auto it = points.begin();
        auto a = transform(*it++);
        for (; it != points.end(); ++it) {
            auto b = transform(*it);
            stroke(a.x,a.y,b.x,b.y,width,ink);
            a=b;
        }
    };
    auto spot = [&](Point p, float size, int ink) {
        auto q = transform(p);
        dot(q.x,q.y,size*scale,ink);
    };
    switch (style/10) {
        case 0: // Folded crystal
            path(0, {{-.25f,-.09f},{-.13f,.19f},{.10f,.26f},{.25f,.03f},{.01f,-.26f},{-.25f,-.09f}});
            path(1, {{-.13f,.19f},{-.02f,-.03f},{.10f,.26f}});
            path(0, {{-.02f,-.03f},{.01f,-.26f}}); break;
        case 1: // Offset cards and a sun
            path(1, {{-.29f,.08f},{.08f,.08f},{.08f,-.19f},{-.29f,-.19f},{-.29f,.08f}});
            path(0, {{-.16f,.12f},{-.16f,.19f},{.23f,.19f},{.23f,-.07f},{.13f,-.07f}});
            spot({.22f,-.17f},.10f,0); break;
        case 2: // Fractured CRT trace
            path(0, {{-.29f,-.12f},{-.16f,-.12f},{-.16f,.13f},{-.04f,.13f},{-.04f,-.04f},{.16f,-.04f},{.16f,.16f},{.29f,.16f}});
            path(1, {{-.23f,-.19f},{.12f,-.19f}}); break;
        case 3: // Split thorn
            path(0, {{-.26f,-.21f},{-.05f,.04f},{-.11f,.03f},{.10f,.26f},{.04f,.07f},{.18f,.15f},{-.02f,-.12f}});
            path(1, {{-.14f,-.08f},{-.24f,.08f},{-.06f,.01f}}); break;
        case 4: // Paired fangs
            for (float side : {-1.f,1.f})
                path(0, {{side*.27f,.21f},{side*.18f,-.17f},{side*.06f,.09f},{side*.27f,.21f}});
            spot({0,-.19f},.07f,1); break;
        case 5: // Silver fan
            for (int i=0;i<5;++i) {
                float a=(.14f+float(i)*.18f)*std::numbers::pi_v<float>;
                path(i%2, {{0,-.18f},{.31f*std::cos(a),-.18f+.36f*std::sin(a)}});
            }
            break;
        case 6: // Orbital ellipse
            for (int i=0;i<10;++i) {
                float a=i*.2f*std::numbers::pi_v<float>, b=(i+1)*.2f*std::numbers::pi_v<float>;
                path(1, {{.28f*std::cos(a),.12f*std::sin(a)+.045f*std::cos(a)},
                         {.28f*std::cos(b),.12f*std::sin(b)+.045f*std::cos(b)}});
            }
            spot({-.04f,.02f},.12f,0); break;
        case 7: // Circuit key
            path(0, {{-.27f,.11f},{-.17f,.20f},{-.07f,.11f},{-.17f,.02f},{-.27f,.11f}});
            path(1, {{-.10f,.04f},{.15f,-.20f},{.24f,-.12f},{.19f,-.07f}}); break;
        case 8: // Chain links
            for (float x : {-.11f,.11f})
                path(x>0, {{x-.14f,-.01f},{x-.04f,.12f},{x+.12f,.09f},{x+.13f,-.04f},{x+.02f,-.13f},{x-.14f,-.01f}});
            break;
        default: // Magma fissure
            path(0, {{-.28f,.15f},{-.08f,.02f},{-.12f,-.10f},{.06f,-.03f},{.12f,-.21f},{.28f,-.24f}});
            path(1, {{.06f,-.03f},{.14f,.10f},{.23f,.15f}}); break;
    }
    if (large) {
        for (unsigned i=0; i<1+edition%3; ++i)
            path(1, {{-.29f+.085f*i,-.29f},{-.24f+.085f*i,-.29f}});
        if (edition>=5) spot({.25f,.24f},.06f,0);
    }
}
}
