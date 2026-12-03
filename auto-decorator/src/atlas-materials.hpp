#pragma once

#include "styles.hpp"
#include <algorithm>
#include <cmath>
#include <numbers>

namespace styles::atlas {
// Dimensions are fractions of the joined platform. Round fittings use the shorter
// side as their unit so a three-block platform doesn't stretch bolts into ovals.
template<class Canvas>
struct Block {
    Canvas& c;
    Theme const& t;
    float ux, uy;
    int bays;
    enum class Material { Metal, Rock, Masonry, Wood, Glass };
    Material material = Material::Metal;
    using Tint = std::string_view;

    Block(Canvas& canvas, Theme const& theme) : c(canvas), t(theme),
        ux(std::min(c.width,c.height)/c.width), uy(std::min(c.width,c.height)/c.height),
        bays(int(std::clamp(std::round(1.7f*c.width/c.height),2.f,8.f))) {}

    void ground() {
        c.box(0,0,1,1,t.frame,0);
        c.wash(0,0,1,1,t.secondary,1,true);
    }

    void plate(float x,float y,float u,float v,Tint body,int z) {
        float lip=std::min({.037f,(u-x)/(4*ux),(v-y)/(4*uy)});
        float dx=lip*ux, dy=lip*uy;
        c.box(x,y,u,v,t.frame,z);
        c.box(x+dx,y+dy,u-dx,v-dy,body,z+1);
        c.poly({{x,y},{x+dx,y+dy},{x+dx,v-dy},{x,v}},t.secondary,z+1);
        c.poly({{x,v},{x+dx,v-dy},{u-dx,v-dy},{u,v}},material == Material::Masonry ? t.secondary : t.glow,z+1);
        c.wash(x+dx,y+dy,u-dx,v-dy,t.frame,z+1);
    }

    void bolt(float x,float y,float size,int z) {
        c.dot(x,y,size,t.frame,z);
        c.dot(x-.09f*size*ux,y+.10f*size*uy,size*.56f,t.secondary,z+1);
    }

    void lamp(float x,float y,float size) {
        c.bloom(x,y,size*3.1f,t.glow,5);
        c.dot(x,y,size,t.glow,6);
        c.dot(x-size*.055f*ux,y+size*.09f*uy,size*.43f,t.accent,7);
    }

    // A ribbed casting. Stepped cutouts leave deep shadows behind the faceplates.
    void metal() {
        ground();
        for(int i=0;i<bays;++i) {
            float x=float(i)/bays, u=float(i+1)/bays, w=u-x;
            float a=x+.02f*w,b=u-.03f*w;
            c.poly({{a,.12f},{b-.12f*w,.12f},{b,.27f},{b,.87f},{a+.14f*w,.87f},{a,.72f}},t.face,1);
            c.stroke(a,.72f,a+.14f*w,.87f,.019f,t.secondary,2);
            c.stroke(a+.14f*w,.87f,b,.87f,.015f,t.secondary,2);
            c.stroke(b-.12f*w,.12f,b,.27f,.019f,t.frame,2);
            c.wash(a+.16f*w,.25f,b-.10f*w,.83f,t.secondary,2,true);
            bolt(a+.17f*w,.78f,.047f,2);
            if(i%2==0) {
                c.box(a+.21f*w,.42f,b-.11f*w,.61f,t.frame,2);
                for(int j=0;j<3;++j) {
                    float y=.45f+j*.059f;
                    c.stroke(a+.23f*w,y,b-.14f*w,y,.014f,t.secondary,3);
                }
            } else {
                c.stroke(a+.12f*w,.44f,a+.31f*w,.64f,.020f,t.frame,2);
                c.stroke(a+.31f*w,.64f,b-.16f*w,.64f,.019f,t.frame,2);
                c.stroke(a+.31f*w,.659f,b-.19f*w,.659f,.007f,t.glow,3);
                c.box(b-.19f*w,.36f,b-.13f*w,.54f,t.secondary,2);
            }
            for(int j=0;j<3;++j) {
                float v=a+(.15f+.13f*j)*w;
                c.stroke(v,.18f,v+.07f*w,.27f,.019f,t.frame,2);
            }
        }
    }

    // Offset courses, with individual returns and a broken edge on occasional stones.
    void masonry() {
        material = Material::Masonry;
        ground();
        for(int row=0; row<3; ++row) {
            float y=.105f+row*.263f, v=y+.248f;
            for(int i=-(row%2); i<bays; ++i) {
                float x=std::max(0.f,(i+.50f*(row%2))/bays);
                float u=std::min(1.f,(i+1+.50f*(row%2))/bays);
                float pad=.018f/bays;
                plate(x+pad,y,u-pad,v,(i+row)%3==0?t.secondary:t.face,1);
                float w=u-x;
                if((row+i)%2==0) {
                    for(int mark=0;mark<3;++mark) {
                        float a=x+(.13f+.11f*mark)*w;
                        float b=y+.061f+.017f*mark;
                        c.stroke(a,b,a+.08f*w,b+.030f,.007f,t.secondary,3);
                    }
                }
                if((i+row+4)%3==0) {
                    float m=x+.70f*(u-x);
                    c.stroke(m,v-.02f,m-.12f*(u-x),v-.075f,.013f,t.frame,3);
                    c.stroke(m-.12f*(u-x),v-.075f,m-.07f*(u-x),v-.125f,.011f,t.frame,3);
                }
            }
        }
    }

    void rock() {
        material = Material::Rock;
        ground();
        // Both walls of the cut have the same fracture line on adjacent slabs.
        for(int i=0;i<bays;++i) {
            float x=float(i)/bays,u=float(i+1)/bays,w=u-x;
            auto fracture=[](int j){return .36f+.075f*((j*7+2)%5);};
            float a=fracture(i), b=fracture(i+1);
            c.poly({{x,a},{u,b},{u,.91f},{x,.91f}},t.face,1);
            c.poly({{x,.09f},{u,.09f},{u,b-.035f},{x,a-.035f}},t.secondary,1);
            c.poly({{x,a},{x+.64f*w,a+(b-a)*.64f},{x+.26f*w,.88f}},t.secondary,2);
            c.poly({{x,.09f},{u,.09f},{x+.76f*w,b-.14f}},t.face,2);
            c.stroke(x,a,u,b,.028f,t.glow,2);
            c.stroke(x+.26f*w,.88f,x+.08f*w,a+.08f,.013f,t.glow,2);
            c.stroke(x+.18f*w,.18f,x+.57f*w,.24f,.013f,t.frame,2);
            for(int j=0;j<3;++j) {
                float d=.044f+j*.055f;
                c.stroke(x,a-d,u,b-d,.009f,j==1?t.frame:t.face,3);
            }
            float joint=x+.35f*w;
            c.stroke(joint,a-.05f,joint+.17f*w,a-.16f,.011f,t.frame,3);
            c.stroke(joint+.17f*w,a-.16f,joint+.12f*w,.13f,.010f,t.frame,3);
            c.poly({{x+.51f*w,.78f},{x+.78f*w,.85f},{x+.67f*w,.79f}},t.secondary,3);
        }
    }

    void wood() {
        material = Material::Wood;
        ground();
        for(int i=0;i<bays;++i) {
            float x=float(i)/bays,u=float(i+1)/bays,w=u-x;
            c.box(x+.015f*w,.09f,u-.014f*w,.90f,t.face,1);
            c.wash(x+.045f*w,.10f,u-.035f*w,.88f,t.secondary,2,true);
            if(i%2==0) {
                float k=x+.60f*w,y=i%4==0?.58f:.36f;
                c.ellipse(k,y,.25f*w,.19f,t.frame,2);
                c.ellipse(k,y,.18f*w,.13f,t.secondary,2);
                c.ellipse(k,y,.09f*w,.09f,t.face,2);
            }
            for(int j=0;j<3;++j) {
                float x0=x+(.13f+.27f*j)*w;
                c.stroke(x0,.16f,x0+.10f*w,.39f,.014f,t.frame,2);
                c.stroke(x0+.10f*w,.39f,x0+.04f*w,.76f,.012f,t.frame,2);
            }
        }
        c.stroke(.01f,.22f,.99f,.22f,.047f,t.frame,3);
        c.stroke(.01f,.77f,.99f,.77f,.036f,t.secondary,3);
    }

    void glass() {
        material = Material::Glass;
        ground();
        for(int i=0;i<bays;++i) {
            float x=float(i)/bays,u=float(i+1)/bays,w=u-x;
            c.box(x+.023f*w,.10f,u-.023f*w,.90f,t.face,1);
            c.wash(x+.035f*w,.11f,u-.045f*w,.89f,t.secondary,2,true);
            c.poly({{x+.05f*w,.49f},{x+.05f*w,.73f},{x+.32f*w,.87f},{x+.66f*w,.87f}},t.secondary,2);
            c.stroke(x+.05f*w,.43f,x+.71f*w,.87f,.013f,t.glow,2);
            c.stroke(u-.08f*w,.12f,u-.08f*w,.88f,.022f,t.frame,2);
            c.stroke(x+.10f*w,.18f,x+.45f*w,.30f,.010f,t.secondary,2);
            c.stroke(x+.10f*w,.15f,x+.28f*w,.213f,.009f,t.secondary,2);
            c.stroke(x+.06f*w,.81f,x+.24f*w,.867f,.011f,t.accent,2);
            c.bloom(x+w*.70f,.68f,.24f,t.glow,2);
        }
    }

    void rail() {
        c.box(0,.925f,1,1,t.frame,6);
        c.box(0,0,1,.065f,t.frame,6);
        for(int i=0; i<bays; ++i) {
            float x=float(i)/bays,w=1.f/bays,u=x+w;
            switch(material) {
                case Material::Metal:
                    c.poly({{x,.93f},{u-.18f*w,.93f},{u-.05f*w,.985f},{x+.065f*w,.985f}},t.secondary,6);
                    c.stroke(x+.065f*w,.984f,u-.055f*w,.984f,.014f,t.glow,7);
                    c.box(x+.15f*w,.946f,x+.29f*w,.959f,t.accent,7);
                    c.box(x+.12f*w,.019f,u-.21f*w,.036f,t.secondary,7);
                    break;
                case Material::Rock: {
                    float split=x+(.32f+.11f*(i%3))*w;
                    c.poly({{x,.94f},{split,.86f},{u,.932f},{u,.985f},{x,.985f}},t.secondary,6);
                    c.poly({{x,.961f},{split,.91f},{u,.982f},{x,.985f}},t.glow,7);
                    c.stroke(x,.984f,split,.977f,.012f,t.accent,7);
                    c.stroke(x,.034f,split,.065f,.019f,t.secondary,7);
                    break;
                }
                case Material::Masonry:
                    c.box(x+.017f*w,.909f,u-.023f*w,.985f,t.secondary,6);
                    c.wash(x+.02f*w,.911f,u-.026f*w,.979f,t.face,6);
                    c.stroke(x+.022f*w,.982f,u-.023f*w,.982f,.017f,t.glow,7);
                    c.stroke(x+.04f*w,.044f,u-.046f*w,.044f,.017f,t.secondary,7);
                    break;
                case Material::Wood:
                    c.box(x,.934f,u,.962f,t.secondary,6);
                    c.box(x+.04f*w,.902f,x+.14f*w,.985f,t.frame,7);
                    c.dot(x+.09f*w,.944f,.021f,t.accent,7);
                    c.box(x+.14f*w,.025f,u-.02f*w,.04f,t.secondary,7);
                    break;
                case Material::Glass:
                    c.poly({{x,.936f},{u-.18f*w,.936f},{u,.985f},{x+.18f*w,.985f}},t.secondary,6);
                    c.stroke(x+.18f*w,.98f,u-.02f*w,.98f,.016f,t.glow,7);
                    c.stroke(x+.35f*w,.952f,x+.48f*w,.974f,.014f,t.accent,7);
                    c.stroke(x+.02f*w,.04f,u-.10f*w,.04f,.012f,t.glow,7);
                    break;
            }
        }
    }

    void dial(float x,float y,float d,int teeth) {
        c.dot(x,y,d,t.frame,3);
        c.dot(x,y,d*.91f,t.secondary,4);
        c.dot(x,y,d*.79f,t.face,5);
        for(int j=0;j<teeth;++j) {
            float a=2*std::numbers::pi_v<float>*j/teeth;
            float dx=std::cos(a)*d*ux, dy=std::sin(a)*d*uy;
            c.stroke(x+.31f*dx,y+.31f*dy,x+.41f*dx,y+.41f*dy,
                     j%3==0?.019f:.009f,j%3==0?t.accent:t.glow,6);
        }
    }

    void shard(float x,float y,float w,float h) {
        c.poly({{x,y},{x+w*.15f,y+h*.63f},{x+w*.58f,y+h},{x+w,y+h*.66f},{x+w*.83f,y+h*.08f}},t.frame,3);
        c.poly({{x+w*.06f,y+h*.05f},{x+w*.19f,y+h*.62f},{x+w*.56f,y+h*.92f},{x+w*.43f,y+h*.38f}},t.glow,4);
        c.poly({{x+w*.43f,y+h*.38f},{x+w*.56f,y+h*.92f},{x+w*.91f,y+h*.66f},{x+w*.77f,y+h*.14f}},t.secondary,4);
        c.stroke(x+w*.19f,y+h*.62f,x+w*.56f,y+h*.92f,.017f,t.accent,5);
        c.stroke(x+w*.56f,y+h*.92f,x+w*.43f,y+h*.38f,.013f,t.accent,5);
        c.bloom(x+w*.53f,y+h*.72f,.24f,t.glow,5);
    }
};
}
