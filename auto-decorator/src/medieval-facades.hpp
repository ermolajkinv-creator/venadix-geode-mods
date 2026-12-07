#pragma once
#include "material-sheet.hpp"

namespace styles::art::reference {
// A bay occupies four editor blocks. All masonry and timber stays within the
// selected collision silhouette, including the spaces seen through an arcade.
inline void masonry(Design& d,float l,float b,float r,float t,int courses,int z) {
    d.rect(l,b,r,t,Shadow,z);
    float h=(t-b)/courses, step=h*2.15f;
    for(int j=0;j<courses;++j) for(int i=-1;;++i) {
        float a=l+(i+(j%2)*.49f)*step, x=std::max(l,a), u=std::min(r,a+step);
        if(x>=r) break;
        if(u-x<.035f) continue;
        float y=b+h*j;
        d.rect(x+.012f,y+.014f,u-.008f,y+h-.012f,(i+j+6)%4==0?Haze:Plane,z);
        if((i+2*j+6)%3==0) d.rect(x+.015f,y+h-.036f,u-.015f,y+h-.014f,Edge,z);
    }
}
inline void arch(Design& d,float x,float spring,float radius,float thickness,Tone opening) {
    constexpr int n=9;
    d.rect(x-radius,0,x+radius,spring,opening,3);
    auto point=[&](int i,float r){float a=i*std::numbers::pi_v<float>/n;
        return Point{x+r*std::cos(a),spring+r*std::sin(a)};};
    for(int i=0;i<n;++i){
        auto a=point(i,radius),b=point(i+1,radius);
        d.shape({{x,spring},a,b},opening,3);
        float out=radius+thickness+(i==n/2?.045f:0.f);
        auto u=point(i,out),v=point(i+1,out);
        d.shape({a,b,v,u},i==n/2?Light:(i%3?Edge:Haze),4);
        d.line(b,v,.018f,Shadow,5);
    }
    for(int sign:{-1,1}) {
        float l=sign<0?x-radius-thickness:x+radius;
        d.rect(l,0,l+thickness,spring,Haze,4);
        d.rect(l-.035f,spring-.08f,l+thickness+.035f,spring+.02f,Edge,5);
    }
}
inline void battlement(Design& d,float x,float w,float h,int n) {
    masonry(d,x,0,x+w,h,4,2);
    float step=w/n;
    for(int i=0;i<n;++i) {
        float a=x+step*i;
        d.rect(a,h,a+step*.60f,h+.20f,Plane,3);
        d.rect(a-.015f,h+.16f,a+step*.60f+.015f,h+.21f,Edge,4);
    }
    d.rect(x,h-.16f,x+w,h-.10f,Edge,4);
    d.rect(x,h-.22f,x+w,h-.16f,Shadow,4);
}
inline void banner(Design& d,float x,float y,float width) {
    float w=width*.5f;
    d.rect(x-w-.05f,y,x+w+.05f,y+.04f,Light,5);
    d.shape({{x-w,y},{x+w,y},{x+w,y-.45f},{x,y-.60f},{x-w,y-.45f}},Pigment,4);
    d.line({x,y-.08f},{x,y-.41f},.036f,Light,5);
    d.line({x-w*.52f,y-.21f},{x+w*.52f,y-.21f},.031f,Light,5);
}
inline void gable(Design& d,float x,float w,float eave,float peak) {
    float mid=x+w*.5f;
    d.rect(x,0,x+w,eave,Light,2);
    d.shape({{x,eave},{x+w,eave},{mid,peak}},Light,2);
    for(float a:{x+.05f,mid,x+w-.05f})
        d.rect(a-.048f,0,a+.048f,a==mid?peak-.09f:eave,Recess,3);
    for(float y:{eave*.46f,eave}) d.rect(x,y-.04f,x+w,y+.045f,Recess,3);
    for(int i=0;i<2;++i){
        float a=x+w*.5f*i+.08f,b=a+w*.5f-.16f;
        d.line({a,eave*.48f},{b,eave-.07f},.085f,Recess,3);
        d.rect(a+.05f,.08f,b-.06f,eave*.37f,Shadow,3);
    }
    // Shutters, sill and exposed joist ends give the plaster bays a human scale.
    for(float a:{x+w*.21f,x+w*.72f}) {
        d.rect(a-.095f,.13f,a+.10f,.35f,Haze,4);
        d.rect(a-.009f,.13f,a+.014f,.35f,Recess,4);
        d.rect(a-.12f,.101f,a+.12f,.132f,Edge,4);
        d.rect(a-.063f,eave-.085f,a-.005f,eave+.025f,Ember,4);
    }
    for(float t:{.24f,.45f,.68f}){
        float px=mid+t*(w*.48f),py=peak+t*(eave-peak);
        d.line({px,py-.035f},{px, eave+.045f},.036f,Ember,3);
    }
    d.line({x-.09f,eave-.01f},{mid,peak},.14f,Recess,4);
    d.line({mid,peak},{x+w+.09f,eave-.01f},.14f,Recess,4);
    d.line({x-.09f,eave+.045f},{mid,peak+.05f},.047f,Ember,5);
}
inline void lancet(Design& d,float x,float y,float w,float h,Tone glass) {
    float side=h*.65f;
    auto window=[&](float a,float b,float bottom,float top,Tone ink,int z) {
        d.shape({{x-a,bottom},{x+a,bottom},{x+a,b},{x,top},{x-a,b}},ink,z);
    };
    window(w*.5f,y+side,y,y+h,Haze,3);
    window(w*.5f-.055f,y+side-.02f,y+.06f,y+h-.10f,glass,4);
    d.line({x,y+.065f},{x,y+h-.12f},.035f,Shadow,5);
    d.rect(x-w*.5f+.055f,y+side*.56f,x+w*.5f-.055f,y+side*.56f+.036f,Shadow,5);
}
inline void waterWheel(Design& d,Point o,float r) {
    for(int i=0;i<12;++i) {
        float a=i*std::numbers::pi_v<float>/6;
        Point dir{std::cos(a),std::sin(a)},cross{-dir.y,dir.x};
        d.line(o,o+dir*r,.061f,Recess,4);
        d.line(o+dir*r+cross*(-.10f),o+dir*r+cross*.10f,.112f,Ember,5);
        float b=a+std::numbers::pi_v<float>/6;
        d.line(o+dir*(r*.86f),o+Point{std::cos(b),std::sin(b)}*(r*.86f),.095f,Edge,5);
    }
    d.disc(o,.145f,.145f,8,Recess,5);d.disc(o,.075f,.075f,6,Light,5);
}
inline void fire(Design& d,float x,float base,float size) {
    for(int j=0;j<3;++j) {
        float a=x+size*(j-1)*.31f;
        d.shape({{a-size*.24f,base},{a+size*.22f,base},{a+size*(j%2?.28f:-.11f),base+size*(j==1?1.f:.61f)}},Ember,4);
    }
    d.shape({{x-size*.19f,base},{x+size*.19f,base},{x+.07f,base+size*.55f}},Light,5);
}
inline Sheet facade(int site,float scale=1.f) {
    Design d; d.scale=scale;
    d.rect(0,0,4,2,Cool,1);
    // Distant towers through gaps between the near buildings.
    for(int i=0;i<5;++i){
        float x=.83f*i+.08f,h=.51f+.13f*((i+site)%4);
        d.rect(x,0,x+.36f,h,Mist,1);
        d.shape({{x-.06f,h},{x+.42f,h},{x+.18f,h+.28f}},Mist,1);
    }
    switch(site){
    case 0: case 9: {
        bool gate=site==9;
        battlement(d,-.05f,1.07f,1.57f,3);
        battlement(d,2.96f,1.10f,1.57f,3);
        battlement(d,.96f,2.07f,gate?1.54f:1.26f,5);
        arch(d,1.99f,.38f,gate?.71f:.56f,.16f,Recess);
        if(gate) {
            for(int j=-3;j<=3;++j){
                float x=1.99f+j*.16f,h=.37f+std::sqrt(.70f*.70f-(x-1.99f)*(x-1.99f));
                d.rect(x-.025f,.24f,x+.025f,h,Edge,5);
                d.shape({{x-.025f,.24f},{x+.025f,.24f},{x,.13f}},Edge,5);
            }
            d.rect(1.37f,.50f,2.61f,.555f,Haze,5); d.rect(1.45f,.77f,2.53f,.82f,Haze,5);
        }
        for(float x:{.45f,3.54f}) {
            d.rect(x-.045f,.74f,x+.045f,1.12f,Recess,4);
            d.rect(x-.105f,.94f,x+.105f,1.01f,Recess,4);
        }
        banner(d,gate?2.89f:1.0f,1.24f,.28f);break;
    }
    case 1: {
        masonry(d,0,0,4,1.65f,6,2);
        for(float x:{.48f,1.40f,2.60f,3.52f})lancet(d,x,.12f,.64f,1.30f,Pigment);
        d.shape({{1.30f,1.48f},{2.70f,1.48f},{2,1.96f}},Plane,3);
        Point o{2,1.25f};
        d.disc(o,.39f,.39f,12,Edge,4);d.disc(o,.32f,.32f,12,Shadow,4);
        for(int i=0;i<6;++i) {
            float a=i*std::numbers::pi_v<float>/3;
            d.disc(o+Point{std::cos(a),std::sin(a)}*.185f,.095f,.095f,6,i%2?Pigment:Cool,5);
        }
        d.disc(o,.075f,.075f,8,Light,5);
        for(float x:{.04f,.93f,2.99f,3.95f})d.shape({{x-.13f,0},{x+.09f,0},{x+.065f,1.39f},{x,1.54f}},Edge,4);
        break;
    }
    case 2: gable(d,-.12f,1.89f,1.0f,1.83f);gable(d,1.74f,2.39f,.95f,1.68f);break;
    case 3: case 10: {
        bool golden=site==10;
        masonry(d,0,0,4,golden?1.38f:1.48f,5,2);
        for(int i=0;i<(golden?3:2);++i){
            float w=4.f/(golden?3:2);
            arch(d,(i+.5f)*w,golden?.59f:.40f,golden?.46f:.72f,.13f,Cool);
        }
        float h=golden?1.36f:1.47f;
        d.rect(0,h,4,h+.105f,Edge,4);
        for(int i=0;i<12;++i){
            float x=i/3.f;
            if(golden)d.rect(x,h+.10f,x+.08f,h+.30f,Plane,3);
            else if(i%3)d.shape({{x,h-.04f},{x+.19f,h-.04f},{x+.08f,h-.23f}},Pigment,5);
        }
        if(golden)d.rect(0,h+.29f,4,h+.35f,Light,4);
        else for(int i=0;i<9;++i) {
            float x=.08f+i*.47f,y=.055f+.026f*(i%3);
            d.line({x,y},{x+.27f,y+.014f},.027f,Edge,5);
        }
        break;
    }
    case 4: {
        gable(d,-.05f,2.34f,.93f,1.78f);
        d.rect(0,0,4,.19f,Haze,3);
        d.line({1.82f,.16f},{4.03f,.16f},.044f,Cool,4);
        waterWheel(d,{2.81f,.78f},.68f);break;
    }
    case 5: {
        gable(d,-.09f,2.29f,1.12f,1.78f);
        masonry(d,2.11f,0,3.64f,1.13f,4,2);
        masonry(d,2.84f,1.10f,3.43f,1.91f,4,2);
        arch(d,2.83f,.34f,.40f,.12f,Recess);fire(d,2.83f,.08f,.52f);
        d.rect(.70f,.06f,1.24f,.15f,Recess,5);d.rect(.86f,.13f,1.11f,.36f,Recess,5);
        d.shape({{.50f,.54f},{1.37f,.54f},{1.31f,.37f},{.79f,.37f}},Shadow,5);
        break;
    }
    case 6: {
        gable(d,-.12f,1.44f,1.0f,1.6f);
        for(float x:{1.23f,3.57f})d.rect(x,.05f,x+.09f,1.35f,Recess,3);
        for(int i=0;i<8;++i){
            float x=1.08f+i*.34f;Tone cloth=i%2?Light:Pigment;
            d.shape({{x,1.08f},{x+.34f,1.08f},{x+.23f,1.49f},{x-.11f,1.49f}},cloth,4);
            d.shape({{x,1.08f},{x+.34f,1.08f},{x+.28f,.94f},{x+.08f,.94f}},cloth,4);
        }
        d.rect(1.20f,.06f,3.72f,.50f,Ember,3);d.rect(1.13f,.46f,3.79f,.54f,Edge,4);
        for(int i=0;i<8;++i)d.disc({1.46f+.26f*i,.59f},.10f,.09f,7,i%3?Pigment:Light,4);
        break;
    }
    case 7: {
        masonry(d,1.0f,0,2.95f,.77f,3,2);
        masonry(d,1.40f,.73f,2.53f,1.30f,3,2);
        d.rect(1.30f,1.21f,2.63f,1.34f,Edge,3);
        fire(d,1.95f,1.44f,.53f);
        d.shape({{1.49f,1.58f},{2.43f,1.58f},{2.25f,1.34f},{1.68f,1.34f}},Recess,5);
        lancet(d,1.96f,.02f,.41f,.59f,Recess);banner(d,1.05f,.73f,.23f);
        break;
    }
    case 8: {
        gable(d,-.14f,1.52f,.78f,1.39f);
        d.rect(0,0,4,.23f,Ember,3);d.rect(0,.23f,4,.29f,Edge,4);
        d.line({2.0f,.26f},{2.0f,1.82f},.14f,Recess,3);
        d.line({1.77f,1.63f},{3.59f,1.63f},.11f,Ember,4);
        d.line({2.02f,.76f},{3.22f,1.63f},.12f,Recess,4);
        d.line({3.46f,1.61f},{3.46f,.81f},.032f,Shadow,4);
        d.rect(3.21f,.43f,3.71f,.82f,Ember,4);
        d.line({3.23f,.47f},{3.68f,.78f},.052f,Light,5);break;
    }}
    return std::move(d.tiles);
}
}

