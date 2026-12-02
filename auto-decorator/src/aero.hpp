#pragma once
#include "styles.hpp"
#include <cmath>

// All shapes use the same clipped canvas as the other landscape styles.
namespace styles {
template<class Canvas>
void drawAero(Canvas& c, Theme const& t) {
    using enum Style;
    c.box(0,0,1,1,t.frame,0);
    c.box(.025f,.03f,.975f,.97f,t.face,1);
    c.wash(.035f,.04f,.965f,.53f,t.frame,2);
    c.wash(.035f,.45f,.965f,.965f,t.glow,2,true);
    auto bubble=[&](float x,float y,float d) {
        c.dot(x,y,d,t.secondary,3);
        c.dot(x,y,d*.86f,t.frame,4);
        c.dot(x-d*.045f,y+d*.085f,d*.72f,t.glow,5);
        c.dot(x-d*.11f,y+d*.21f,d*.33f,t.secondary,6);
        c.dot(x-d*.18f,y+d*.25f,d*.16f,t.accent,7);
        c.dot(x+d*.18f,y-d*.22f,d*.10f,t.secondary,6);
    };
    auto leaf=[&](float x,float y,float w,float h) {
        c.poly({{x,y},{x+.12f*w,y+.60f*h},{x+.58f*w,y+.92f*h},{x+w,y+h},
                {x+.86f*w,y+.42f*h},{x+.43f*w,y+.12f*h}},t.secondary,3);
        c.stroke(x,y,x+w*.82f,y+h*.83f,.023f,t.accent,4);
    };
    auto swell=[&](float y,float h,auto col,int layer) {
        c.poly({{0,0},{1,0},{1,y+h*.42f},{.78f,y+h},{.56f,y+h*.68f},
                {.27f,y},{0,y+.34f*h}},col,layer);
    };
    switch (t.style) {
        case AeroAquarium:
            swell(.16f,.12f,t.glow,2);
            bubble(.22f,.39f,.20f); bubble(.54f,.65f,.35f); bubble(.80f,.32f,.14f); break;
        case AeroMeadow:
            c.dot(.77f,.69f,.32f,t.accent,3);
            swell(.36f,.25f,t.glow,3); swell(.20f,.22f,t.secondary,4); break;
        case AeroOrbit:
            for (int i=0;i<20;++i) {
                float a=i*.3141593f,b=(i+1)*.3141593f;
                auto x=[](float v){return .5f+.41f*std::cos(v);};
                auto y=[](float v){return .5f+.17f*std::sin(v)+.20f*std::cos(v);};
                c.stroke(x(a),y(a),x(b),y(b),.028f,t.secondary,3);
            }
            bubble(.51f,.51f,.31f); c.dot(.15f,.39f,.09f,t.accent,5); break;
        case AeroReef:
            swell(.12f,.09f,t.glow,2);
            for (int i=0;i<3;++i) {
                float x=.22f+.24f*i, h=i==1 ? .75f : .52f;
                c.stroke(x,.11f,x+.06f,h,.055f,t.secondary,3);
                c.stroke(x+.03f,.31f,x-.09f,.47f,.04f,t.secondary,3);
                c.stroke(x+.05f,.39f,x+.15f,.53f,.04f,t.secondary,3);
            } break;
        case AeroMetro:
            for (int i=0;i<5;++i) {
                float x=.09f+i*.17f, y=.28f+.14f*((2*i+1)%4);
                c.box(x,.13f,x+.135f,y,t.secondary,3);
                for(float h=.22f;h<y-.03f;h+=.12f) c.box(x+.03f,h,x+.093f,h+.035f,t.accent,4);
            } break;
        case AeroCanopy:
            leaf(.12f,.17f,.52f,.61f); leaf(.42f,.16f,.45f,.40f); break;
        case AeroTide:
            swell(.51f,.22f,t.glow,3); swell(.33f,.21f,t.secondary,4); swell(.15f,.16f,t.frame,5); break;
        case AeroCirrus:
            for (int i=0;i<2;++i) {
                float x=.11f+i*.35f,y=.35f+i*.25f;
                c.dot(x+.09f,y,.17f,t.secondary,3); c.dot(x+.19f,y+.05f,.24f,t.secondary,3);
                c.dot(x+.30f,y,.16f,t.secondary,3); c.box(x+.08f,y-.08f,x+.30f,y+.03f,t.secondary,3);
            } break;
        case AeroPrism:
            for (int i=0;i<3;++i) {
                float x=.06f+i*.25f;
                c.poly({{x,.18f},{x+.24f,.75f},{x+.40f,.81f},{x+.15f,.26f}},i==1?t.accent:t.secondary,3);
            } break;
        case AeroLagoon:
            swell(.32f,.11f,t.glow,2);
            leaf(.14f,.24f,.37f,.33f); bubble(.70f,.63f,.28f);
            c.stroke(.43f,.14f,.86f,.14f,.021f,t.accent,5); break;
        default: break;
    }
    c.stroke(.10f,.92f,.62f,.92f,.026f,t.accent,6);
    c.stroke(.66f,.92f,.72f,.92f,.014f,t.accent,6);
}
}
