#pragma once
#include "styles.hpp"
#include <algorithm>
#include <cmath>

namespace styles {
// Each scene uses the full joined face; all shapes become ordinary GD decorations.
template<class Canvas>
void drawAtlas(Canvas& c, Theme const& t) {
    using enum Style;
    const float unit=std::min(c.width,c.height),ux=unit/c.width,uy=unit/c.height;
    auto land=[&](auto heights,auto tint,int z) {
        size_t last=heights.size()-1;
        for(size_t i=0;i<last;++i){
            float a=float(i)/last,b=float(i+1)/last;
            c.poly({{a,0},{b,0},{b,heights[i+1]},{a,heights[i]}},tint,z);
        }
    };
    auto ridge=[&](std::array<float,7> h,auto col,int z){land(h,col,z);};
    auto stars=[&]{
        for(int i=0;i<18;++i){
            float x=.045f+.91f*((i*19+3)%37)/37.f,y=.43f+.50f*((i*13+1)%31)/31.f;
            c.dot(x,y,i%4==0?.021f:.010f,i%4==0?t.accent:t.secondary,2);
        }
    };
    auto orb=[&](float x,float y,float d){
        c.bloom(x,y,d*1.95f,t.glow,2);c.dot(x,y,d,t.accent,3);
    };
    auto pine=[&](float x,float y,float h,auto tint,int z){
        float w=h*ux*.48f;h*=uy;
        c.box(x-w*.08f,y,x+w*.08f,y+h*.54f,tint,z);
        for(int n=0;n<3;++n){
            float k=1-n*.23f,base=y+h*(.12f+.20f*n);
            c.poly({{x-w*k,base},{x+w*k,base},{x,base+.49f*h}},tint,z);
        }
    };
    auto water=[&](float h) {
        c.box(0,0,1,h,t.frame,4);c.wash(0,0,1,h,t.secondary,4);
        for(int i=0;i<15;++i){
            float x=.06f+.86f*((i*17+2)%31)/31.f,y=h*(.12f+.76f*((i*7)%17)/17.f);
            c.ellipse(x,y,.035f+.012f*(i%4),.009f,i%4==0?t.accent:t.glow,5);
        }
    };
    auto girder=[&](float x,float u,float y,float h,int n) {
        c.stroke(x,y,u,y,.034f,t.frame,5);c.stroke(x,y+h,u,y+h,.022f,t.accent,5);
        for(int i=0;i<n;++i){
            float a=x+(u-x)*i/n,b=x+(u-x)*(i+1)/n;
            c.stroke(a,y,(a+b)*.5f,y+h,.018f,t.secondary,5);
            c.stroke((a+b)*.5f,y+h,b,y,.018f,t.secondary,5);
        }
    };
    auto sill=[&](float x,float y,float u,float v) {
        c.box(x,y,u,v,t.frame,4);
        c.stroke(x,v,u,v,.017f,t.glow,5);
        c.stroke(x,y,x,v,.012f,t.secondary,5);
    };
    auto dome=[&](float x,float y,float r,auto col,int z){
        for(int i=0;i<10;++i){
            float a=3.141593f*i/10,b=3.141593f*(i+1)/10;
            c.poly({{x,y},{x+r*ux*std::cos(a),y+r*uy*std::sin(a)},
                            {x+r*ux*std::cos(b),y+r*uy*std::sin(b)}},col,z);
        }
    };
    auto gem=[&](float x,float y,float w,float h) {
        c.poly({{x,y},{x+w*.21f,y+h*.72f},{x+w*.66f,y+h},{x+w,y+h*.62f},{x+w*.79f,y+.08f*h}},t.secondary,4);
        c.poly({{x,y},{x+w*.47f,y+h*.62f},{x+w*.66f,y+h}},t.glow,5);
        c.poly({{x+w*.47f,y+h*.62f},{x+w*.66f,y+h},{x+w,y+h*.62f}},t.accent,5);
        c.stroke(x+w*.47f,y+h*.62f,x+w*.40f,y+h*.16f,.011f,t.glow,6);
    };
    c.box(0,0,1,1,t.face,0);c.wash(0,.09f,1,1,t.secondary,1,true);
    switch(t.style){
        case AtlasBeacon:
            orb(.23f,.72f,.13f);
            ridge({.18f,.31f,.23f,.14f,.22f,.33f,.22f},t.secondary,2);water(.24f);
            c.poly({{.58f,.20f},{.88f,.20f},{.79f,.34f},{.66f,.31f}},t.frame,5);
            c.poly({{.67f,.28f},{.765f,.28f},{.744f,.72f},{.70f,.72f}},t.accent,5);
            c.poly({{.682f,.42f},{.756f,.42f},{.750f,.51f},{.686f,.51f}},t.frame,6);
            c.box(.694f,.72f,.751f,.79f,t.glow,6);c.bloom(.722f,.755f,.21f,t.accent,6);
            c.poly({{.681f,.80f},{.764f,.80f},{.722f,.89f}},t.frame,7);break;
        case AtlasAlpine:
            ridge({.40f,.63f,.44f,.83f,.52f,.74f,.43f},t.secondary,2);
            c.poly({{.28f,.47f},{.53f,.90f},{.77f,.35f}},t.frame,3);
            c.poly({{.40f,.68f},{.53f,.90f},{.64f,.65f},{.56f,.71f},{.51f,.66f}},t.accent,4);
            ridge({.23f,.32f,.11f,.22f,.19f,.32f,.20f},t.glow,5);
            for(int i=0;i<8;++i)pine(.04f+i*.096f,.02f,.14f+.065f*(i%3),t.frame,6);
            break;
        case AtlasObservatory:
            stars();orb(.24f,.77f,.13f);
            ridge({.18f,.23f,.19f,.36f,.42f,.34f,.23f},t.frame,3);
            sill(.52f,.22f,.82f,.47f);dome(.67f,.47f,.27f,t.secondary,4);
            c.stroke(.63f,.49f,.69f,.70f,.026f,t.frame,5);
            c.stroke(.68f,.65f,.82f,.82f,.045f,t.frame,6);c.dot(.82f,.82f,.070f,t.accent,7);
            for(int i=0;i<4;++i)c.box(.55f+i*.06f,.30f,.58f+i*.06f,.38f,t.glow,6);
            break;
        case AtlasLantern:
            ridge({.24f,.42f,.37f,.52f,.33f,.46f,.29f},t.secondary,2);
            for(int i=0;i<7;++i)pine(.08f+i*.14f,.05f,.37f+.10f*(i%3),t.frame,3);
            for(int i=0;i<5;++i){
                float x=.08f+i*.21f,y=.55f+.24f*std::abs(i-2)/2;
                if(i<4)c.stroke(x,y+.12f,x+.21f,.67f+.24f*std::abs(i-1)/2,.012f,t.frame,5);
                c.stroke(x,y,x,y+.12f,.011f,t.accent,5);c.bloom(x,y-.035f,.25f,t.glow,5);
                c.ellipse(x,y-.03f,.085f*ux,.13f*uy,t.glow,6);c.dot(x,y-.028f,.052f,t.accent,7);
            }break;
        case AtlasBridge:
            ridge({.31f,.42f,.22f,.31f,.23f,.40f,.29f},t.secondary,2);water(.28f);
            for(float x:{.29f,.71f}) {
                sill(x-.014f,.19f,x+.014f,.76f);
                for(float dx:{-.21f,-.13f,-.06f,.06f,.13f,.21f})
                    c.stroke(x,.75f,x+dx,.37f,.010f,t.accent,5);
            }
            girder(.02f,.98f,.30f,.07f,14);break;
        case AtlasCave:
            for(int i=0;i<11;++i){
                float x=i/11.f,u=(i+1)/11.f,y=.84f-.08f*(i*3%5);
                c.poly({{x,.99f},{u,.99f},{x+.045f,y}},t.secondary,3);
                c.poly({{x,.99f},{x+.032f,.97f},{x+.045f,y}},t.glow,4);
            }
            ridge({.16f,.23f,.11f,.22f,.08f,.18f,.13f},t.frame,4);
            gem(.12f,.08f,.15f,.47f);gem(.64f,.06f,.11f,.41f);gem(.76f,.07f,.13f,.57f);break;
        case AtlasOrbital:
            stars();orb(.20f,.68f,.35f);
            c.stroke(.07f,.60f,.34f,.76f,.024f,t.secondary,4);
            girder(.41f,.93f,.25f,.095f,8);
            for(float x:{.48f,.78f}){
                sill(x,.30f,x+.07f,.63f);c.box(x+.013f,.46f,x+.054f,.52f,t.glow,6);
                c.stroke(x+.034f,.63f,x+.034f,.79f,.015f,t.accent,6);
            }break;
        case AtlasDistrict:
            for(int i=0;i<10;++i){
                float x=.015f+.10f*i,h=.29f+.10f*((i*3)%6);
                sill(x,.15f,x+.085f,h);
                for(int j=0;j<int((h-.2f)/.095f);++j){
                    c.box(x+.010f,.21f+.095f*j,x+.025f,.24f+.095f*j,t.glow,5);
                    if((i+j)%3)c.box(x+.050f,.21f+.095f*j,x+.070f,.24f+.095f*j,t.accent,5);
                }
            }
            for(int i=0;i<15;++i){float x=.04f+i*.064f,y=.35f+.16f*(i%4);c.stroke(x,y,x-.015f,y-.065f,.006f,t.secondary,6);}
            break;
        case AtlasSignal:
            for(int i=0;i<5;++i){
                float y=.15f+i*.16f,k=.25f+.076f*(i%3);
                c.stroke(.04f,y,k,y,.020f,t.secondary,3);c.stroke(k,y,k+.075f,y+.10f,.020f,t.secondary,3);
                c.stroke(k+.075f,y+.10f,.65f,y+.10f,.020f,t.glow,4);c.dot(.055f,y,.040f,t.accent,5);
            }
            sill(.61f,.18f,.90f,.83f);c.box(.64f,.25f,.87f,.75f,t.secondary,5);
            for(int j=0;j<3;++j)for(int i=0;i<3;++i)c.dot(.68f+i*.075f,.35f+j*.14f,.050f,(i+j)%2?t.frame:t.accent,6);
            break;
        case AtlasLava:
            orb(.77f,.77f,.17f);
            ridge({.30f,.53f,.32f,.72f,.39f,.50f,.29f},t.secondary,2);
            ridge({.20f,.26f,.48f,.65f,.28f,.39f,.20f},t.frame,4);
            c.poly({{.48f,.65f},{.51f,.62f},{.46f,.45f},{.43f,.43f}},t.glow,5);
            c.poly({{.43f,.43f},{.46f,.45f},{.62f,.24f},{.59f,.24f}},t.glow,5);
            c.poly({{.59f,.24f},{.62f,.24f},{.47f,.04f},{.37f,.03f}},t.accent,6);
            for(int i=0;i<7;++i)c.dot(.43f+.025f*i,.71f+.04f*((i*3)%5),.016f,t.glow,5);
            break;
        case AtlasWind:
            ridge({.30f,.38f,.26f,.39f,.42f,.36f,.30f},t.secondary,2);
            ridge({.18f,.24f,.21f,.29f,.18f,.24f,.18f},t.glow,3);
            for(int i=0;i<3;++i){
                float x=.20f+.30f*i,y=.54f+.10f*(i%2);
                c.stroke(x,.18f,x,y,.026f,t.frame,4);
                for(int j=0;j<3;++j){
                    float a=2.0944f*j+.30f*i;
                    c.poly({{x,y},{x+.23f*ux*std::cos(a),y+.23f*uy*std::sin(a)},
                          {x+.068f*ux*std::cos(a+.29f),y+.068f*uy*std::sin(a+.29f)}},t.accent,5);
                }c.dot(x,y,.045f,t.frame,6);
            }break;
        case AtlasRuins:
            orb(.18f,.72f,.19f);
            ridge({.29f,.39f,.24f,.43f,.30f,.39f,.31f},t.glow,2);
            for(int i=0;i<5;++i){
                float x=.31f+i*.123f,h=i==2?.43f:.65f;
                sill(x,.19f,x+.056f,h);c.box(x-.015f,h-.04f,x+.071f,h,t.secondary,5);
                c.stroke(x+.018f,.22f,x+.018f,h-.06f,.010f,t.accent,6);
            }
            sill(.285f,.66f,.51f,.72f);sill(.65f,.67f,.87f,.74f);
            ridge({.19f,.23f,.15f,.18f,.12f,.20f,.14f},t.secondary,6);break;
        case AtlasPools:
            water(.87f);
            for(int i=0;i<5;++i){
                float x=.12f+.185f*i,y=.25f+.10f*(i*3%5);
                c.ellipse(x,y,.21f,.19f,t.secondary,5);
                c.ellipse(x,y+.018f,.17f,.13f,t.face,6);
                c.ellipse(x-.008f,y+.018f,.115f,.075f,t.glow,6);
                c.ellipse(x-.014f,y+.026f,.066f,.016f,t.accent,7);
            }break;
        case AtlasRelay:
            stars();orb(.20f,.70f,.20f);
            ridge({.19f,.25f,.21f,.33f,.22f,.36f,.19f},t.secondary,3);
            for(float x:{.47f,.77f}){
                c.poly({{x-.055f,.17f},{x+.055f,.17f},{x,.49f}},t.frame,4);
                c.poly({{x-.085f,.61f},{x+.095f,.46f},{x+.044f,.41f},{x-.035f,.45f}},t.glow,5);
                c.stroke(x,.49f,x+.045f,.66f,.018f,t.accent,6);c.dot(x+.045f,.66f,.038f,t.accent,7);
            }break;
        case AtlasGlasshouse:
            ridge({.27f,.43f,.29f,.41f,.36f,.45f,.31f},t.frame,2);
            for(int j=0;j<3;++j){
                float x=.08f+j*.29f;
                sill(x,.14f,x+.255f,.48f);
                c.poly({{x,.48f},{x+.127f,.73f},{x+.255f,.48f}},t.secondary,4);
                c.stroke(x,.48f,x+.127f,.73f,.016f,t.accent,5);
                for(int i=1;i<=3;++i){float u=x+.061f*i;c.stroke(u,.16f,u,.47f,.011f,t.glow,5);
                    c.ellipse(u,.24f+.034f*(i%2),.034f,.15f,t.secondary,5);}
            }break;
        case AtlasPagoda:
            orb(.72f,.70f,.32f);
            ridge({.27f,.41f,.28f,.45f,.35f,.48f,.28f},t.secondary,2);
            for(int j=0;j<3;++j){
                float y=.19f+.18f*j,w=.18f-.039f*j,x=.40f;
                c.box(x-w*.50f,y,x+w*.50f,y+.16f,t.frame,4);
                c.poly({{x-w,y+.11f},{x+w,y+.11f},{x+w*.40f,y+.22f},{x-w*.40f,y+.22f}},t.frame,5);
                c.stroke(x-w,y+.11f,x+w,y+.11f,.014f,t.glow,6);
                c.box(x-.022f,y+.025f,x+.022f,y+.085f,t.accent,6);
            }c.stroke(.40f,.74f,.40f,.84f,.012f,t.frame,5);break;
        case AtlasAurora:
            stars();
            for(int j=0;j<3;++j) for(int i=0;i<16;++i){
                auto h=[&](int k){return .57f+.13f*std::sin(k*.37f+j*.7f)+.048f*j;};
                float x=i/16.f,u=(i+1)/16.f,y=h(i),v=h(i+1);
                c.poly({{x,y},{u,v},{u,v+.035f},{x,y+.035f}},j==1?t.glow:t.secondary,3);
            }
            ridge({.15f,.33f,.19f,.38f,.21f,.42f,.17f},t.frame,4);
            for(int i=0;i<8;++i)pine(.04f+i*.127f,.01f,.14f+.05f*(i%3),t.secondary,5);
            break;
        case AtlasVault:
            for(int i=0;i<4;++i){
                float x=.13f+.19f*i,y=.09f+.03f*(i%2);
                c.bloom(x+.08f,.37f,.52f,t.glow,2);
                gem(x,y,.13f+.015f*(i%2),.34f+.12f*(i*3%4));
            }
            ridge({.10f,.15f,.08f,.13f,.07f,.15f,.08f},t.frame,6);break;
        case AtlasTram:
            ridge({.22f,.65f,.38f,.74f,.31f,.52f,.25f},t.secondary,2);
            ridge({.17f,.32f,.18f,.38f,.21f,.35f,.15f},t.frame,3);
            c.stroke(.02f,.92f,.98f,.60f,.016f,t.accent,4);
            for(float x:{.24f,.67f}){
                float y=.92f-.32f*x;
                c.stroke(x,y,x,y-.12f,.018f,t.frame,5);
                sill(x-.062f,y-.30f,x+.062f,y-.12f);
                c.box(x-.051f,y-.22f,x-.007f,y-.15f,t.glow,6);
                c.box(x+.007f,y-.22f,x+.051f,y-.15f,t.glow,6);
            }break;
        case AtlasHall:
            for(int i=0;i<5;++i){
                float x=.06f+.20f*i;
                sill(x,.16f,x+.042f,.73f);
                c.box(x-.012f,.70f,x+.054f,.77f,t.glow,5);
                if(i<4){
                    c.stroke(x+.04f,.70f,x+.122f,.85f,.045f,t.secondary,4);
                    c.stroke(x+.122f,.85f,x+.20f,.70f,.045f,t.secondary,4);
                }
            }
            water(.22f);
            for(int i=0;i<9;++i)c.dot(.12f+.09f*i,.29f+((i*3)%7)*.055f,.018f+.01f*(i%3),t.accent,6);
            break;
        default: break;
    }
}
}
