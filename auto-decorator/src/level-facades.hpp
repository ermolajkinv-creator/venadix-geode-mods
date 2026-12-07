#pragma once
#include "material-sheet.hpp"

namespace styles::art::reference {
inline void griefRavine(Design& d,float v) {
    // Recessed red brick, layered pit slopes and isolated hot spots in a predominantly dark field.
    for(int j=0;j<5;++j) for(int i=-1;i<8;++i) {
        float x=.54f*(i+.48f*(j%2)),y=.20f+j*.30f;
        d.rect(x,y,x+.51f,y+.275f,(i+2*j+9)%4?Dusk:Mist,2);
        if((2*i+j+6)%3==0)d.rect(x+.06f,y+.23f,x+.45f,y+.254f,Haze,2);
    }
    for(int i=0;i<3;++i) {
        float x=-.25f+1.62f*i;
        d.line({x,.13f},{x+.64f,1.56f},.12f,Shadow,2);
        d.line({x+.64f,1.56f},{x+1.28f,.22f},.12f,Shadow,2);
        d.line({x+.63f,1.50f},{x+1.03f,.64f},.027f,Pigment,3);
    }
    constexpr float ridge[]{.26f,.49f,.31f,.68f,.39f,.53f,.21f,.38f,.62f,.34f,.49f,.23f,.26f};
    for(int i=0;i<12;++i){
        float x=i/3.f,u=(i+1)/3.f,h=ridge[i],k=ridge[i+1];
        d.shape({{x,0},{u,0},{u,k},{x,h}},Recess,4);
        d.line({x,h},{u,k},i%3?.030f:.055f,i%4?Plane:Ember,4);
        float ceiling=2-ridge[(i+7)%12]*.70f;
        d.shape({{x-.04f,2},{u+.09f,2},{x+.20f,ceiling}},Shadow,4);
        if(i%3==0)d.line({u+.06f,1.97f},{x+.20f,ceiling},.022f,Pigment,5);
    }
    // Fine shales follow the pit lip. Each vein branches once beneath the cap.
    for(int i=0;i<12;++i){
        float x=i/3.f+.075f,h=ridge[i]*.80f;
        d.shape({{x-.06f,.04f},{x+.21f,.14f},{x+.11f,h}},i%3?Dusk:Haze,4);
        d.line({x+.09f,h},{x+.07f,h-.09f},.019f,Plane,5);
        d.line({x+.07f,h-.09f},{x+.19f,h-.17f},.015f,i%4?Plane:Pigment,5);
    }
    for(int j=0;j<3;++j) {
        float x=.70f+j*1.24f+v,y=.75f+.26f*(j%2);
        d.disc({x,y},.34f,.23f,10,Mist,3);
        d.disc({x,y},.24f,.17f,9,Bloom,3);
        d.line({x-.29f,y-.036f},{x+.20f,y+.024f},.015f,Pigment,4);
        d.disc({x,y},.097f,.089f,6,Pigment,4);
        d.shape({{x-.036f,y-.025f},{x+.075f,y+.081f},{x+.015f,y-.055f}},Light,5);
    }
    for(int i=0;i<16;++i){
        float x=.13f+.25f*i,y=.55f+((i*7)%13)*.076f;
        d.line({x,y},{x+.032f,y+.072f},.018f,i%4?Plane:Ember,4);
    }
}
inline void cosmos(Design& d,float v) {
    Point star{2.29f+v,1.06f};
    for(int i=0;i<5;++i){
        float r=.95f-i*.145f;
        d.disc(star,r,r*.79f,16,std::array{Dusk,Mist,Bloom,Pigment,Edge}[i],2);
    }
    d.disc(star,.39f,.25f,14,Shadow,3);
    for(int i=0;i<15;++i){
        float a=.13f+i*.184f,b=a+.185f;
        auto at=[&](float t){return star+Point{1.15f*std::cos(t)-.28f*std::sin(t),.27f*std::sin(t)+.37f*std::cos(t)};};
        d.line(at(a),at(b),i%4?.043f:.061f,i>6?Edge:Light,4);
    }
    for(int i=0;i<6;++i) {
        float x=-.23f+i*.82f,h=.45f+.24f*((i*3)%4);
        Point tip{x+.53f,2-h};
        d.shape({{x,2},{x+.76f,2},tip},Plane,3);
        d.shape({{x+.51f,2},{x+.76f,2},tip},Edge,4);
        d.line({x+.12f,1.97f},tip,.018f,Cool,4);
    }
    for(int i=0;i<28;++i) {
        float x=.09f+((i*43)%97)*.04f,y=.12f+((i*29)%47)*.035f;
        d.disc({x,y},i%7?.019f:.048f,i%7?.027f:.095f,4,i%5?Cool:Spark,5);
    }
}
inline void limboRoom(Design& d,float v) {
    for(int i=0;i<10;++i){
        float x=i*.49f-.48f;
        d.line({x,-.12f},{x+1.21f,2.13f},.06f,Haze,2);
    }
    for(int j=0;j<2;++j)for(int i=0;i<4;++i){
        float x=.17f+i*.97f,y=.29f+j*.86f+v*.45f;
        d.rect(x-.08f,y-.15f,x+.73f,y+.42f,Shadow,2);
        d.rect(x-.08f,y+.39f,x+.73f,y+.42f,Plane,3);
        Tone ink=std::array{Ember,Gold,Lime,Aqua,Cool,Violet,Pigment,Light}[4*j+i];
        Point p{x+.11f,y+.17f};
        d.link(p,.112f,.112f,ink,Recess,4);
        d.line({x+.20f,y+.12f},{x+.54f,y-.026f},.049f,ink,4);
        d.line({x+.47f,y+.004f},{x+.51f,y+.10f},.055f,ink,4);
        d.line({x+.54f,y-.026f},{x+.58f,y+.06f},.045f,ink,4);
    }
}
inline void hellVault(Design& d,float v,bool cataclysm) {
    if(cataclysm){
        for(int i=0;i<7;++i){
            float x=i*.71f-.80f;
            d.line({x,-.12f},{x+1.03f,2.1f},.38f,i%3?Plane:Pigment,2);
            d.line({x-.14f,-.12f},{x+.89f,2.1f},.042f,i%3?Ember:Gold,3);
        }
        for(int i=0;i<6;++i){
            float x=i*.69f,h=.32f+.31f*((i+1)%3)+v*.42f;
            d.shape({{x-.19f,0},{x+.43f,0},{x+.35f,h}},Recess,4);
            d.line({x-.19f,0},{x+.35f,h},.026f,Edge,5);
        }
    } else {
        for(int j=0;j<6;++j)for(int i=-1;i<8;++i){
            float x=(i+.52f*(j%2))*.61f,y=j*.34f;
            d.rect(x,y,x+.58f,y+.31f,(i+j+8)%3?Plane:Haze,2);
        }
        for(float x:{.12f,1.16f,2.95f}){
            float b=x>2?1.19f:1.04f,w=x>2?.69f:.86f;
            d.rect(x,b,x+w,2,Shadow,3);d.rect(x,b,x+.028f,2,Light,4);
            d.rect(x+w-.028f,b,x+w,2,Edge,4);d.rect(x,b,x+w,b+.032f,Edge,4);
            for(int j=0;j<3;++j) {
                float a=x+j*w/3;Point tip{a+w/6,b-.28f-v*.40f};
                d.line({a,b},tip,.026f,Light,5);d.line(tip,{a+w/3,b},.026f,Edge,5);
            }
        }
        for(int i=0;i<6;++i)d.link({2.27f+i*.073f,1.86f-i*.23f},i%2?.056f:.086f,.13f,Pigment,Recess,3);
    }
}
inline void mechanical(Design& d) {
    for(int j=0;j<2;++j)for(int i=0;i<3;++i){
        float x=1.38f*i-.12f,y=j*.98f;
        d.rect(x,y,x+1.30f,y+.93f,Plane,2);
        d.rect(x+.06f,y+.055f,x+1.23f,y+.86f,Shadow,3);
        for(int k=0;k<4;++k){
            float u=x+.19f+k*.20f;d.line({u,y+.22f},{u+.16f,y+.50f},.044f,Haze,4);
        }
        d.rect(x+.12f,y+.73f,x+.57f,y+.77f,j?Aqua:Lime,4);
    }
    for(auto o:{Point{1.12f,.72f},Point{2.18f,1.14f}}) {
        float r=o.x>2?.44f:.63f;
        d.disc(o,r,r,14,Plane,4);
        for(int i=0;i<10;++i) {
            float a=i*.628319f;Point dir{std::cos(a),std::sin(a)},p{-dir.y,dir.x};
            d.shape({o+dir*(r-.04f)+p*.075f,o+dir*(r+.10f)+p*.055f,o+dir*(r+.10f)+p*(-.055f),o+dir*(r-.04f)+p*(-.075f)},Edge,4);
        }
        d.disc(o,r*.80f,r*.80f,12,Recess,4);d.disc(o,r*.42f,r*.42f,10,Haze,5);d.disc(o,r*.23f,r*.23f,8,Aqua,5);
    }
}
inline void spectrum(Design& d) {
    for(int j=0;j<6;++j)for(int i=-1;i<7;++i){
        float x=(i+(j%2)*.5f)*.65f,y=.33f*j;
        d.rect(x,y,x+.62f,y+.30f,Plane,2);
        d.rect(x+.03f,y+.255f,x+.59f,y+.28f,Haze,3);
    }
    for(float x:{.23f,2.28f}){
        d.rect(x,.19f,x+1.53f,1.73f,Recess,3);
        for(int i=0;i<5;++i){
            Tone ink=std::array{Gold,Lime,Aqua,Cool,Violet}[i];
            float y=.43f+i*.22f;
            for(int j=0;j<3;++j) {
                float u=x+.14f+j*.405f;
                d.rect(u,y,u+.39f,y+.12f,ink,4);
                d.rect(u,y+.12f,u+.39f,y+.145f,Light,5);
            }
        }
    }
}
inline void blizzardStorm(Design& d) {
    for(int i=0;i<5;++i){
        float x=i*.95f-.48f;
        d.shape({{x,0},{x+1.15f,0},{x+.80f,1.60f-.18f*(i%3)}},Haze,2);
        d.shape({{x+.80f,1.60f-.18f*(i%3)},{x+1.15f,0},{x+.50f,.46f}},Shadow,3);
    }
    for(int i=0;i<6;++i) {
        float x=.72f*i-.25f;
        d.shape({{x,.06f},{x+.68f,.06f},{x+.45f,.49f+.18f*(i%2)}},Recess,3);
        d.line({x+.45f,.49f+.18f*(i%2)},{x+.59f,.27f},.023f,Mist,4);
    }
    for(int j=0;j<4;++j)for(int i=0;i<9;++i){
        float x=i*.51f-.32f+j*.083f,y=.17f+j*.49f+.09f*((i*3)%4);
        d.line({x,y},{x+.26f+(i%3)*.10f,y+.11f},i%4?.023f:.044f,i%4?Plane:Edge,4);
        if((j+i)%4==0)d.disc({x+.11f,y+.20f},.04f,.068f,4,Light,5);
    }
}
}

