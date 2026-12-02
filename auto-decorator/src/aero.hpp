#pragma once
#include "styles.hpp"
#include <algorithm>
#include <cmath>
#include <utility>

namespace styles {
// Coordinates span the whole panel. Circular details keep their physical aspect
// ratio even on a seven-block ledge or a tall narrow pillar.
template<class Canvas>
void drawAero(Canvas& c, Theme const& t) {
    using enum Style;
    const float unit=std::min(c.width,c.height);
    const float ux=unit/c.width, uy=unit/c.height;
    auto pearl=[&](float x,float y,float d) {
        auto spot=[&](float dx,float dy,float size,auto tint,int z) {
            c.dot(x+dx*d*ux,y+dy*d*uy,d*size,tint,z);
        };
        spot(0,0,1,t.frame,3);
        spot(0,.006f,.966f,"179a0.16a-0.02a1a1",4);
        spot(.015f,.025f,.900f,t.face,5);
        c.bloom(x+.045f*d*ux,y-.09f*d*uy,d*.78f,t.glow,6);
        c.bloom(x-.14f*d*ux,y+.22f*d*uy,d*.42f,"179a0.13a-0.015a1a1",6);
        c.ellipse(x-.077f*d*ux,y+.26f*d*uy,.52f*d*ux,.17f*d*uy,"178a0.10a-0.01a1a1",7);
        c.ellipse(x-.15f*d*ux,y+.30f*d*uy,.26f*d*ux,.07f*d*uy,"0a0a0a1a1",7);
        c.ellipse(x+.028f*d*ux,y-.34f*d*uy,.31f*d*ux,.025f*d*uy,"167a0.21a-0.03a1a1",7);
        spot(.25f,-.24f,.08f,t.accent,7);
    };
    auto hill=[&](float base,float amplitude,float phase,auto tint,int layer) {
        auto height=[&](float x){return base+amplitude*std::sin(6.2831853f*x+phase);};
        // Convex strips work with the editor's clipped-triangle renderer on slopes.
        for(int i=0;i<10;++i) {
            float a=i*.1f,b=(i+1)*.1f;
            c.poly({{a,0},{b,0},{b,height(b)},{a,height(a)}},tint,layer);
        }
    };
    auto leaf=[&](float x,float y,float w,float h) {
        auto edge=[&](float f,int side) {
            float bow=std::sin(f*3.14159265f);
            return std::pair{x+w*(f-side*.095f*bow),y+h*(f+side*.24f*bow+.075f*bow)};
        };
        for(int i=0;i<8;++i) {
            float a=i/8.f,b=(i+1)/8.f;
            auto [ax,ay]=edge(a,0); auto [bx,by]=edge(b,0);
            auto [al,at]=edge(a,1); auto [bl,bt]=edge(b,1);
            auto [ar,ab]=edge(a,-1); auto [br,bb]=edge(b,-1);
            c.poly({{ax,ay},{bx,by},{bl,bt},{al,at}},t.glow,4);
            c.poly({{ar,ab},{br,bb},{bx,by},{ax,ay}},t.secondary,4);
            c.stroke(ax,ay,bx,by,.013f,t.accent,5);
            if(i%2==1 && i<6) {
                auto [lx,ly]=edge(b,1); auto [rx,ry]=edge(b,-1);
                c.stroke(ax,ay,lx,ly,.007f,t.secondary,5);
                c.stroke(ax,ay,rx,ry,.007f,t.glow,5);
            }
        }
    };
    auto cloud=[&](float x,float y,float d) {
        c.ellipse(x,y-.04f*d*uy,1.30f*d*ux,.40f*d*uy,"-152a0.25a-0.12a1a1",3);
        for(int i=0;i<5;++i){
            constexpr float offsets[]{-.43f,-.21f,.02f,.25f,.46f};
            constexpr float lifts[]{.00f,.073f,.14f,.09f,-.01f};
            constexpr float radii[]{.37f,.55f,.70f,.51f,.31f};
            auto px=x+offsets[i]*d*ux,py=y+lifts[i]*d*uy,r=radii[i]*d;
            c.dot(px,py,r,"-165a0.09a-0.014a1a1",3);
            c.bloom(px,py+r*.16f*uy,r*.71f,"0a0a0a1a1",4);
        }
    };
    auto ripple=[&](float x,float y,float w) {
        c.ellipse(x,y,w,.014f,t.secondary,6);
        c.ellipse(x+w*.16f,y-.035f*uy,w*.49f,.008f,t.glow,6);
    };
    auto sun=[&](float x,float y,float d) {
        c.bloom(x,y,d*2.7f,t.accent,2);
        c.dot(x,y,d,t.accent,3);
        c.bloom(x-.08f*d*ux,y+.07f*d*uy,d*.83f,"0a0a0a1a1",4);
    };
    auto reeds=[&](float x,float y,float size,auto tint,int z) {
        for(int i=-2;i<=2;++i) {
            float dx=i*.06f*size*ux, h=size*(.95f-.20f*std::abs(i))*uy;
            c.poly({{x-.025f*size*ux,y},{x+.027f*size*ux,y},
                    {x+dx*.61f,y+h*.68f},{x+dx*1.8f,y+h}},tint,z);
        }
    };
    c.box(0,0,1,1,t.face,0);
    c.wash(0,0,1,1,t.frame,1,true);
    c.wash(0,.28f,1,1,t.style==AeroMeadow?"-161a0.53a-0.05a1a1":t.glow,2,false);
    switch(t.style) {
        case AeroAquarium:
            c.bloom(.30f,.70f,.56f,t.glow,2);
            hill(.18f,.08f,.3f,t.frame,2);
            pearl(.67f,.54f,.66f); pearl(.32f,.31f,.23f);
            pearl(.24f,.63f,.12f); pearl(.87f,.30f,.11f);
            reeds(.13f,.035f,.25f,t.face,4); reeds(.19f,.04f,.17f,t.secondary,4);
            ripple(.42f,.12f,.17f); break;
        case AeroMeadow:
            sun(.76f,.72f,.24f);
            cloud(.29f,.75f,.30f);
            hill(.46f,.13f,.6f,"76a0.45a-0.015a1a1",4);
            hill(.38f,.115f,.69f,"87a0.57a-0.15a1a1",4);
            hill(.27f,.12f,3.8f,"93a0.77a-0.18a1a1",5);
            hill(.19f,.095f,3.87f,"102a0.80a-0.35a1a1",5);
            hill(.095f,.05f,4.0f,"121a0.76a-0.55a1a1",6);
            for(int i=0;i<8;++i) reeds(.045f+i*.048f,.010f,.06f+.025f*(i%3),"88a0.65a-0.18a1a1",7);
            break;
        case AeroOrbit: {
            auto ring=[&](float a,float b,int z,auto tint) {
                for(int i=0;i<12;++i) {
                    auto point=[](float v){return std::pair{.50f+.43f*std::cos(v),
                        .49f+.15f*std::sin(v)+.20f*std::cos(v)};};
                    auto [x,y]=point(a+(b-a)*i/12);
                    auto [u,v]=point(a+(b-a)*(i+1)/12);
                    c.stroke(x,y,u,v,.018f,tint,z);
                }
            };
            for(int i=0;i<13;++i) {
                float x=.05f+.9f*((i*17)%29)/29.f,y=.20f+.70f*((i*19+5)%31)/31.f;
                c.dot(x,y,.012f+.006f*(i%3),t.secondary,2);
            }
            ring(0,3.141593f,2,t.glow); pearl(.50f,.49f,.65f);
            ring(3.141593f,6.283185f,7,t.accent); pearl(.83f,.73f,.11f); break;
        }
        case AeroReef:
            hill(.12f,.07f,.4f,t.frame,3);
            for(int i=0;i<3;++i) {
                float x=.25f+.18f*i, h=i==1?.72f:.40f;
                c.stroke(x,.09f,x+.035f,.09f+h,.045f,t.secondary,4);
                for(int j=1;j<=3;++j) {
                    float y=.09f+j*h*.20f, dx=(j%2?.09f:-.07f);
                    c.stroke(x+.02f,y,x+dx,y+.13f,.027f,t.secondary,4);
                    c.stroke(x+dx,y+.13f,x+dx*1.1f,y+.20f,.018f,t.glow,5);
                }
            }
            pearl(.82f,.62f,.22f); pearl(.78f,.82f,.08f);
            for(int i=0;i<4;++i){
                float x=.12f+.064f*i,y=.60f+.05f*(i%3);
                c.ellipse(x,y,.085f*ux,.043f*uy,t.glow,4);
                c.poly({{x-.027f*ux,y},{x-.062f*ux,y+.030f*uy},{x-.064f*ux,y-.032f*uy}},t.glow,4);
            } break;
        case AeroMetro:
            for(int i=0;i<9;++i) {
                float x=.04f+.105f*i,y=.32f+.09f*((i*5+2)%6);
                c.box(x,.12f,x+.067f,y,t.frame,3);
                c.box(x+.008f,.12f,x+.024f,y-.025f,t.glow,4);
                for(float h=.23f;h<y-.03f;h+=.12f)
                    c.box(x+.037f,h,x+.056f,h+.022f,t.accent,5);
            }
            c.stroke(.493f,.41f,.493f,.64f,.012f,t.secondary,5);
            hill(.14f,.06f,1.f,t.secondary,6);
            ripple(.63f,.08f,.18f);break;
        case AeroCanopy:
            leaf(.10f,.12f,.50f,.66f); leaf(.42f,.10f,.47f,.44f);
            pearl(.38f,.46f,.23f); pearl(.64f,.31f,.12f); break;
        case AeroTide:
            hill(.64f,.12f,.3f,t.glow,3); hill(.54f,.14f,.55f,t.secondary,4);
            hill(.34f,.15f,3.1f,t.frame,5); hill(.18f,.09f,3.55f,t.glow,6);
            for(int i=0;i<5;++i) ripple(.10f+i*.18f,.31f+.065f*(i%3),.12f-.01f*i);
            pearl(.78f,.71f,.20f); break;
        case AeroCirrus:
            sun(.74f,.70f,.28f);
            cloud(.28f,.54f,.50f); cloud(.66f,.32f,.33f);
            hill(.13f,.08f,.8f,t.glow,5); break;
        case AeroPrism:
            c.bloom(.51f,.51f,.92f,t.glow,2);
            for(int i=0;i<3;++i) {
                float x=.06f+i*.21f;
                c.poly({{x,.12f},{x+.19f,.68f},{x+.30f,.85f},{x+.16f,.29f}},
                       i==1?t.glow:t.secondary,3);
                c.poly({{x+.16f,.29f},{x+.30f,.85f},{x+.34f,.61f}},t.frame,4);
                c.poly({{x+.08f,.20f},{x+.21f,.54f},{x+.25f,.59f},{x+.13f,.27f}},
                       i==1?t.secondary:t.glow,4);
                c.stroke(x+.19f,.68f,x+.30f,.85f,.016f,t.accent,5);
            } break;
        case AeroLagoon:
            hill(.38f,.06f,.5f,t.glow,3); hill(.21f,.05f,2.1f,t.frame,4);
            leaf(.09f,.19f,.38f,.28f); pearl(.69f,.60f,.45f);
            ripple(.72f,.22f,.23f); ripple(.53f,.12f,.15f);
            reeds(.91f,.04f,.22f,t.secondary,6); break;
        default: break;
    }
}
}
