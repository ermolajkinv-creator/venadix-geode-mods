#pragma once

#include "atlas-materials.hpp"

namespace styles {
template<class Canvas>
void drawAtlas(Canvas& c, Theme const& t) {
    using enum Style;
    atlas::Block<Canvas> block(c,t);
    const float ux=block.ux, uy=block.uy;
    constexpr float tau=2*std::numbers::pi_v<float>;

    switch(t.style) {
        case AtlasBeacon: {
            block.metal();
            // The brass Fresnel lens sits in a bolted recess. Its beam falls over louvres.
            const float x=.26f,y=.52f;
            block.dial(x,y,.70f,12);
            for(int i=0;i<3;++i) {
                c.dot(x,y,(.39f-.092f*i),i%2?t.face:t.glow,6);
            }
            for(int i=0;i<5;++i) {
                float a=tau*(i+.33f)/5;
                c.stroke(x+.20f*ux*std::cos(a),y+.20f*uy*std::sin(a),
                         x+.245f*ux*std::cos(a),y+.245f*uy*std::sin(a),.017f,t.glow,7);
            }
            block.lamp(x,y,.105f);
            for(int i=0;i<4;++i) {
                float a=.49f+.115f*i;
                c.box(a,.30f,a+.080f,.74f,t.frame,3);
                c.wash(a+.008f,.32f,a+.069f,.72f,t.glow,4,true);
                c.stroke(a,.72f,a+.058f,.72f,.016f,t.accent,5);
                c.stroke(a+.015f,.33f,a+.066f,.59f,.024f,t.secondary,5);
            }
            c.stroke(.43f,.52f,.94f,.64f,.018f,t.glow,5);
            break;
        }
        case AtlasAlpine: {
            block.rock();
            constexpr std::array<float,9> peaks{.43f,.56f,.48f,.78f,.56f,.84f,.47f,.69f,.50f};
            for(int i=0;i<8;++i) {
                float x=i/8.f,u=(i+1)/8.f,m=(x+u)*.5f,y=peaks[i],v=peaks[i+1];
                c.poly({{x,y},{u,v},{m,.20f}},i%2?t.face:t.frame,3);
                c.poly({{x,y},{u,v},{m,.5f*(y+v)-.13f}},i%2?t.glow:t.secondary,4);
                c.stroke(x,y,u,v,.021f,t.accent,5);
                c.stroke(m,.20f,u,v-.065f,.013f,t.secondary,5);
                c.stroke(m+.013f,.26f,u-.009f,v-.10f,.008f,t.secondary,5);
                c.stroke(x+.015f,y-.07f,m,y*.55f+.20f*.45f,.013f,t.face,5);
            }
            for(int i=0;i<3;++i) block.shard(.10f+i*.29f,.09f,.07f,.15f+.05f*(i%2));
            break;
        }
        case AtlasObservatory: {
            block.metal();
            block.dial(.62f,.50f,.76f,24);
            c.ellipse(.62f,.50f,.54f*ux,.17f*uy,t.glow,6);
            c.ellipse(.62f,.50f,.48f*ux,.12f*uy,t.face,6);
            c.stroke(.62f-.20f*ux,.50f-.22f*uy,.62f+.18f*ux,.50f+.24f*uy,.026f,t.glow,6);
            block.lamp(.62f,.50f,.10f);
            constexpr std::array<float,5> chart{.43f,.61f,.52f,.67f,.60f};
            for(int i=0;i<5;++i) {
                float x=.065f+.063f*i;
                if(i<4)c.stroke(x,chart[i],x+.063f,chart[i+1],.012f,t.secondary,4);
                c.dot(x,chart[i],i==2?.048f:.026f,t.accent,6);
            }
            c.stroke(.07f,.30f,.34f,.30f,.012f,t.glow,5);
            break;
        }
        case AtlasLantern: {
            block.wood();
            for(int i=0;i<3;++i) {
                float x=.20f+.30f*i, y=i==1?.44f:.54f;
                c.stroke(x-.10f,.83f,x,.76f,.030f,t.secondary,4);
                c.stroke(x,.76f,x,y+.16f,.027f,t.frame,4);
                c.bloom(x,y,.47f,t.glow,4);
                c.ellipse(x,y,.20f*ux,.34f*uy,t.frame,5);
                c.ellipse(x,y,.16f*ux,.27f*uy,t.glow,6);
                c.wash(x-.052f*ux,y-.10f*uy,x+.052f*ux,y+.10f*uy,t.accent,6);
                c.stroke(x,y-.13f*uy,x,y+.13f*uy,.012f,t.face,7);
                c.stroke(x-.073f*ux,y,x+.073f*ux,y,.012f,t.face,7);
                c.stroke(x,y-.18f*uy,x+.015f*ux,y-.24f*uy,.019f,t.accent,6);
            }
            break;
        }
        case AtlasBridge: {
            block.metal();
            constexpr int spans=6;
            for(int i=0;i<spans;++i) {
                float x=.035f+i*.93f/spans,u=x+.93f/spans,y=i%2?.76f:.29f,v=i%2?.29f:.76f;
                c.stroke(x,y,u,v,.087f,t.frame,3);
                c.stroke(x,y+.012f,u,v+.012f,.049f,t.secondary,4);
                c.stroke(x,y+.022f,u,v+.022f,.016f,t.glow,5);
                block.bolt(x,y,.087f,5);
                c.stroke(x,.26f,x,.80f,.023f,t.face,4);
            }
            for(float y:{.247f,.79f}) {
                c.box(.024f,y-.028f,.976f,y+.028f,t.frame,4);
                c.stroke(.024f,y+.025f,.976f,y+.025f,.019f,t.glow,5);
            }
            break;
        }
        case AtlasCave: {
            block.rock();
            for(int i=0;i<6;++i) {
                float x=.045f+.153f*i,h=.26f+.064f*((i*3)%5);
                c.poly({{x,.90f},{x+.12f,.90f},{x+.085f,.90f-h}},t.secondary,3);
                c.poly({{x,.90f},{x+.055f,.86f},{x+.085f,.90f-h}},t.glow,4);
                c.stroke(x+.085f,.90f-h,x+.108f,.79f,.013f,t.accent,5);
            }
            block.shard(.055f,.09f,.124f,.44f);
            block.shard(.19f,.09f,.13f,.29f);
            block.shard(.57f,.10f,.10f,.30f);
            block.shard(.73f,.09f,.18f,.51f);
            break;
        }
        case AtlasOrbital: {
            block.metal();
            for(float x:{.23f,.69f}) {
                block.dial(x,.49f,.65f,12);
                c.dot(x,.49f,.37f,t.frame,5);
                for(int i=0;i<7;++i) {
                    float a=tau*i/7;
                    auto px=[&](float r,float turn){return x+r*ux*std::cos(a+turn);};
                    auto py=[&](float r,float turn){return .49f+r*uy*std::sin(a+turn);};
                    c.poly({{px(.07f,0),py(.07f,0)},{px(.18f,.14f),py(.18f,.14f)},
                            {px(.20f,.68f),py(.20f,.68f)},{px(.11f,.52f),py(.11f,.52f)}},t.glow,6);
                }
                block.lamp(x,.49f,.13f);
            }
            break;
        }
        case AtlasDistrict: {
            block.masonry();
            constexpr std::array heights{.62f,.80f,.49f,.74f,.60f,.84f,.53f};
            for(size_t i=0;i<heights.size();++i) {
                float x=.025f+i*.137f,u=x+.124f,h=heights[i];
                c.box(x,.13f,u,h,t.frame,3);
                c.wash(x+.009f,.15f,u-.014f,h-.025f,t.secondary,4,true);
                c.box(x+.012f,h-.032f,u-.004f,h,t.glow,5);
                for(int row=0; row<3; ++row) for(int col=0;col<2;++col) {
                    float y=.21f+.12f*row,a=x+.021f+.046f*col;
                    if(y+.043f<h-.045f)
                        c.box(a,y,a+.024f,y+.043f,(i+row+col)%3==0?t.accent:t.secondary,5);
                }
                if(i==1 || i==5) {
                    c.box(u-.023f,.27f,u+.007f,h-.10f,t.glow,6);
                    c.bloom(u-.009f,.40f,.17f,t.glow,6);
                }
            }
            break;
        }
        case AtlasSignal: {
            block.metal();
            for(int i=0;i<5;++i) {
                float y=.26f+i*.113f, k=.20f+.029f*i;
                c.stroke(.05f,y,k,y,.024f,t.secondary,4);
                c.stroke(k,y,k+.075f,y+.087f,.022f,t.glow,4);
                c.stroke(k+.075f,y+.087f,.57f,y+.087f,.017f,t.glow,4);
                c.dot(.052f,y,.057f,t.glow,5);c.dot(.052f,y,.028f,t.frame,6);
            }
            for(int j=0;j<6;++j) {
                float x=.52f+.055f*j;
                c.box(x,.18f,x+.020f,.32f,t.glow,4);
                c.box(x,.70f,x+.020f,.83f,t.secondary,4);
            }
            block.plate(.49f,.27f,.85f,.74f,t.face,4);
            c.poly({{.55f,.49f},{.65f,.65f},{.77f,.49f},{.65f,.38f}},t.secondary,6);
            c.stroke(.55f,.49f,.65f,.65f,.019f,t.accent,7);
            block.lamp(.65f,.50f,.092f);
            break;
        }
        case AtlasLava: {
            block.rock();
            constexpr std::array<float,9> fissure{.30f,.42f,.34f,.60f,.43f,.64f,.46f,.58f,.52f};
            for(int i=0;i<8;++i) {
                float x=i/8.f,u=(i+1)/8.f,y=fissure[i],v=fissure[i+1];
                c.stroke(x,y,u,v,.116f,t.frame,3);
                c.stroke(x,y,u,v,.070f,t.glow,4);
                c.stroke(x,y,u,v,.022f,t.accent,5);
                if(i%2==1) {
                    float end=y+(i%4==1?.20f:-.17f);
                    c.stroke(x,y,x-.035f,end,.022f,t.glow,5);
                    c.bloom(x,y,.28f,t.glow,5);
                }
            }
            break;
        }
        case AtlasWind: {
            block.metal();
            for(float x:{.29f,.74f}) {
                float y=.51f;
                block.dial(x,y,.72f,12);
                for(int i=0;i<3;++i) {
                    float a=tau*i/3+.40f;
                    auto px=[&](float r,float turn){return x+ux*r*std::cos(a+turn);};
                    auto py=[&](float r,float turn){return y+uy*r*std::sin(a+turn);};
                    c.poly({{x,y},{px(.21f,-.12f),py(.21f,-.12f)},{px(.32f,.22f),py(.32f,.22f)},
                            {px(.12f,.43f),py(.12f,.43f)}},t.secondary,6);
                    c.stroke(px(.05f,.32f),py(.05f,.32f),px(.32f,.22f),py(.32f,.22f),.021f,t.accent,7);
                }
                block.lamp(x,y,.077f);
            }
            break;
        }
        case AtlasRuins: {
            block.masonry();
            for(int i=0;i<4;++i) {
                float x=.08f+i*.235f;
                block.plate(x,.18f,x+.13f,.72f,t.face,3);
                c.box(x-.015f,.70f,x+.145f,.78f,t.secondary,5);
                c.box(x-.012f,.167f,x+.141f,.205f,t.secondary,5);
                for(int j=0;j<3;++j) {
                    float a=x+.025f+.036f*j;
                    c.stroke(a,.23f,a,.65f,.019f,t.secondary,5);
                }
                c.stroke(x-.013f,.776f,x+.14f,.776f,.023f,t.accent,6);
                c.box(x+.033f,.41f,x+.10f,.57f,t.face,6);
                c.stroke(x+.041f,.48f,x+.068f,.53f,.012f,t.glow,7);
                c.stroke(x+.068f,.53f,x+.091f,.48f,.012f,t.glow,7);
                c.stroke(x+.068f,.52f,x+.068f,.435f,.012f,t.glow,7);
            }
            c.poly({{.31f,.81f},{.48f,.90f},{.65f,.81f}},t.glow,5);
            c.stroke(.31f,.81f,.65f,.81f,.023f,t.frame,6);
            break;
        }
        case AtlasPools: {
            block.glass();
            // The tide sweeps through a band of raised, overlapping scales.
            for(int row=0;row<2;++row) for(int i=0;i<5;++i) {
                float x=.09f+i*.19f+(row?.035f:0),y=.32f+.28f*row+.045f*((i+row)%2);
                c.ellipse(x,y,.170f,.25f,t.frame,3+row);
                c.ellipse(x,y+.014f,.151f,.205f,t.secondary,4+row);
                c.ellipse(x+.005f,y+.031f,.117f,.132f,t.face,5+row);
                // Break the inner ring with foam following the swirl.
                for(int j=0;j<4;++j) {
                    float a=.35f+j*.58f,b=a+.46f;
                    c.stroke(x+.045f*std::cos(a),y+.059f*std::sin(a),
                             x+.045f*std::cos(b),y+.059f*std::sin(b),.012f,t.glow,7);
                }
                c.dot(x+.054f,y+.038f,.022f,t.accent,7);
            }
            for(int i=0;i<4;++i) block.lamp(.18f+.21f*i,.44f+.047f*(i%2),.044f);
            break;
        }
        case AtlasRelay: {
            block.metal();
            for(int i=0;i<2;++i) {
                float x=.16f+i*.47f;
                c.poly({{x,.22f},{x+.19f,.22f},{x+.11f,.52f}},t.frame,3);
                c.stroke(x+.018f,.225f,x+.108f,.49f,.029f,t.secondary,4);
                // Metal ribs converge onto the hinged receiver.
                c.poly({{x-.055f,.71f},{x+.24f,.46f},{x+.17f,.38f},{x+.065f,.44f}},t.secondary,4);
                for(int j=0;j<5;++j) {
                    float k=j/4.f;
                    c.stroke(x+.12f,.43f,x-.055f+k*.295f,.71f-k*.25f,.010f,t.face,5);
                }
                c.stroke(x-.055f,.71f,x+.24f,.46f,.028f,t.accent,6);
                c.stroke(x+.105f,.49f,x+.16f,.74f,.020f,t.glow,6);
                block.lamp(x+.16f,.74f,.055f);
            }
            break;
        }
        case AtlasGlasshouse: {
            block.glass();
            for(int i=0;i<3;++i) {
                float x=.17f+i*.325f;
                c.stroke(x-.125f,.58f,x,.84f,.030f,t.frame,4);
                c.stroke(x,.84f,x+.125f,.58f,.023f,t.glow,5);
                c.stroke(x,.15f,x,.76f,.021f,t.secondary,5);
                for(int j=0;j<4;++j) {
                    float y=.24f+.11f*j,dx=(j%2?1.f:-1.f)*(.095f-.009f*j);
                    c.poly({{x,y},{x+.63f*dx,y+.018f},{x+dx,y+.13f},{x+.32f*dx,y+.093f}},
                           j%2?t.glow:t.secondary,5);
                    c.stroke(x,y,x+dx,y+.13f,.010f,t.accent,6);
                }
            }
            break;
        }
        case AtlasPagoda: {
            block.wood();
            for(int i=0;i<3;++i) {
                float x=.18f+i*.32f;
                c.box(x-.09f,.25f,x+.09f,.67f,t.frame,4);
                c.wash(x-.075f,.28f,x+.075f,.64f,t.glow,5,true);
                for(int j=-1;j<=1;++j)c.stroke(x+j*.043f,.29f,x+j*.043f,.64f,.020f,t.face,6);
                c.stroke(x-.073f,.47f,x+.073f,.47f,.024f,t.face,6);
                for(int j=0;j<2;++j) {
                    float y=.64f+.12f*j,w=.135f-.033f*j;
                    c.poly({{x-w,y+.065f},{x-.63f*w,y+.027f},{x,y+.12f},{x,y}},t.frame,5);
                    c.poly({{x,y},{x,y+.12f},{x+.63f*w,y+.027f},{x+w,y+.065f}},t.secondary,5);
                    c.stroke(x-w,y+.065f,x-.63f*w,y+.027f,.017f,t.accent,6);
                    c.stroke(x-.63f*w,y+.027f,x,y+.062f,.016f,t.glow,6);
                }
            }
            break;
        }
        case AtlasAurora: {
            block.glass();
            for(int band=0;band<3;++band) for(int i=0;i<12;++i) {
                auto curve=[&](int k){return .47f+.12f*std::sin(k*.56f+band*.66f)+.078f*band;};
                float x=i/12.f,u=(i+1)/12.f,y=curve(i),v=curve(i+1);
                auto depth=[&](int k){return .045f+.085f*(.5f+.5f*std::cos(k*.71f+band));};
                c.poly({{x,y-depth(i)},{u,v-depth(i+1)},{u,v+.025f},{x,y+.025f}},
                       band==1?t.glow:t.secondary,3+band);
                if(band==1 && i%2==0) {
                    c.stroke(x,y,x,y-depth(i)*1.5f,.013f,t.glow,6);
                    c.stroke(x+.012f,y,x+.012f,y-depth(i)*1.15f,.008f,t.secondary,6);
                }
                if(band==1 && i%3==0)c.bloom((x+u)*.5f,(y+v)*.5f,.29f,t.glow,5);
                if(band==2 || i%3==0)c.stroke(x,y+.025f,u,v+.025f,.014f,t.accent,6);
            }
            for(int i=0;i<6;++i) {
                float x=.08f+.16f*i,y=.19f+.057f*(i%3);
                c.stroke(x-.025f*ux,y,x+.025f*ux,y,.009f,t.accent,6);
                c.stroke(x,y-.037f*uy,x,y+.037f*uy,.011f,t.glow,6);
            }
            break;
        }
        case AtlasVault: {
            block.rock();
            constexpr std::array heights{.35f,.57f,.43f,.68f,.53f,.36f};
            for(int i=0;i<6;++i) {
                float x=.034f+i*.153f,h=heights[i];
                block.shard(x,.15f,.17f,h);
                c.stroke(x+.087f,.15f+h*.74f,x+.105f,.15f+h*.58f,.014f,t.accent,6);
            }
            c.stroke(.035f,.17f,.96f,.17f,.037f,t.frame,6);
            break;
        }
        case AtlasTram: {
            block.metal();
            c.stroke(.025f,.69f,.975f,.48f,.048f,t.frame,4);
            c.stroke(.025f,.72f,.975f,.51f,.020f,t.accent,5);
            c.stroke(.025f,.41f,.975f,.20f,.033f,t.secondary,4);
            for(float x:{.23f,.72f}) {
                float y=.66f-.21f*x;
                block.dial(x,y,.34f,10);
                c.dot(x,y,.12f,t.secondary,6);
                c.stroke(x,y,x+.06f,y-.17f,.036f,t.glow,6);
                block.plate(x+.016f,y-.35f,x+.18f,y-.155f,t.face,4);
                c.box(x+.036f,y-.30f,x+.09f,y-.19f,t.glow,6);
                c.box(x+.103f,y-.30f,x+.16f,y-.19f,t.secondary,6);
                c.stroke(x+.025f,y-.32f,x+.17f,y-.32f,.016f,t.accent,7);
            }
            break;
        }
        case AtlasHall: {
            block.masonry();
            for(int i=0;i<3;++i) {
                float x=.07f+i*.31f,u=x+.25f,m=(x+u)*.5f;
                c.poly({{x,.15f},{u,.15f},{u,.55f},{m,.81f},{x,.55f}},t.frame,4);
                c.wash(x+.012f,.17f,u-.012f,.53f,t.secondary,5);
                c.stroke(x,.55f,m,.81f,.057f,t.secondary,5);
                c.stroke(m,.81f,u,.55f,.051f,t.glow,5);
                c.stroke(x+.019f,.53f,m,.743f,.012f,t.accent,6);
                c.stroke(x,.16f,x,.55f,.052f,t.secondary,5);
                c.box(x-.018f,.53f,x+.022f,.59f,t.glow,6);
                c.stroke(m,.23f,m,.59f,.015f,t.secondary,6);
                block.lamp(m,.42f,.055f);
            }
            break;
        }
        default: return;
    }
    block.rail();
}
}
