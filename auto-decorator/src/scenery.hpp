#pragma once

#include "relief.hpp"

// Each patch represents one stretch of the material in level coordinates.
// The drawing surface clips the marks against the actual block, ramp or tooth.
namespace scenery {
    struct Site {
        int64_t column, row;
        float noise(unsigned salt) const { return relief::noise(column,row,salt); }
        unsigned pick(unsigned salt) const { return relief::sample(column,row,salt); }
    };

    template<class Canvas>
    void winter(Canvas& c, Site s, bool rooftop, bool street, styles::Theme const& t) {
        constexpr auto sky="-146a0.354a-0.624a1a1", distant="-147a0.287a-0.522a1a1", concrete="-143a0.358a-0.682a1a1", shade="-144a0.455a-0.784a1a1";
        constexpr auto pane="-147a0.248a-0.478a1a1", dim="-145a0.375a-0.624a1a1", warm="37a0.356a-0.294a1a1", snow="-156a0.067a-0.118a1a1";
        c.box(0,0,1,1,sky,0);
        if (rooftop) {
            for (int j=0;j<3;++j) {
                float left=j/3.f, high=.57f+.24f*s.noise(20+j);
                c.box(left,0,left+1.f/3,high,distant,1);
                if (j==1) c.box(left+.11f,high,left+.16f,high+.034f,distant,1);
            }
        }
        // Facades and their side returns stay in register on successive floors.
        float seam=.38f+.23f*relief::noise(s.column,0,61);
        for (int house=0;house<2;++house) {
            float left=house?seam:0.f, right=house?1.f:seam;
            float width=right-left;
            float roof=rooftop ? .34f+.37f*s.noise(73+house) : 1.f;
            c.box(left,0,right,roof,house?t.face:concrete,2);
            c.box(right-width*.15f,0,right,roof,shade,3);
            for (int floor=0;floor<4;++floor) {
                float y=.070f+floor*.238f;
                if (y+.125f>=roof) continue;
                for (int j=0;j<2;++j) {
                    float x=left+width*(.10f+j*.34f);
                    unsigned glass=s.pick(100+house*13+floor*3+j);
                    auto color=glass%7==0?t.accent:glass%7==1?warm:glass%3==0?pane:dim;
                    c.box(x,y,x+width*.19f,y+.100f,color,4);
                    if (glass%7==0) c.box(x+width*.083f,y,x+width*.10f,y+.10f,shade,5);
                }
                if (s.pick(130+floor+house*9)%5==0) {
                    c.box(left+width*.055f,y-.037f,right-width*.27f,y-.018f,shade,5);
                    c.stroke(left+width*.06f,y+.018f,right-width*.27f,y+.018f,.012f,pane,5);
                }
            }
            if ((s.pick(160+house)&3)==0) {
                float pipe=right-width*.116f;
                c.stroke(pipe,.02f,pipe,roof-.015f,.013f,pane,4);
                c.stroke(pipe-.023f,.012f,pipe,.04f,.014f,pane,4);
            }
            if (!rooftop) continue;
            c.box(left,roof-.018f,right,roof+.007f,t.glow,5);
            c.box(left+.018f,roof+.006f,left+width*.61f,roof+.023f,snow,6);
            float drift=left+width*(.14f+.23f*s.noise(166+house));
            c.poly({{drift-.09f*width,roof+.015f},{drift,roof+.039f},
                    {drift+.19f*width,roof+.032f},{drift+.28f*width,roof+.015f}},snow,6);
            if (s.pick(169+house)%3==0) {
                float x=left+width*.39f;
                c.box(x,roof+.012f,x+.036f,roof+.114f,shade,4);
                c.box(x-.009f,roof+.111f,x+.045f,roof+.128f,t.glow,5);
            } else if (!house) {
                float x=left+.13f;
                c.stroke(x,roof+.016f,x,roof+.15f,.012f,shade,4);
                c.stroke(x-.047f,roof+.114f,x+.041f,roof+.126f,.010f,t.glow,5);
            }
        }
        if (rooftop) {
            // A service wire hangs between buildings; adjacent spans meet at the same height.
            auto anchor=[&](int64_t col) { return .80f+.13f*relief::noise(col,s.row,288); };
            float a=anchor(s.column), b=anchor(s.column+1), sag=(a+b)*.5f-.092f;
            c.stroke(0,a,.5f,sag,.013f,shade,5);
            c.stroke(.5f,sag,1,b,.013f,shade,5);
            if(s.pick(284)%3==0) {
                c.stroke(.04f,a-.15f,.04f,a+.034f,.019f,shade,5);
                c.box(.023f,a-.012f,.056f,a+.011f,pane,6);
            }
        } else {
            // Recessed stairwell glass adds a vertical break between the apartment bays.
            float x=seam-.018f;
            c.box(x-.035f,0,x+.022f,1,shade,4);
            for(int j=0;j<3;++j) {
                float y=.15f+j*.29f;
                c.stroke(x-.030f,y,x+.012f,y+.05f,.013f,dim,5);
            }
        }
        if (street) {
            c.box(0,0,1,.080f,shade,4);
            c.box(0,.064f,1,.077f,t.glow,5);
            float door=.13f+.64f*s.noise(190);
            c.box(door-.045f,.078f,door+.045f,.211f,shade,5);
            c.box(door-.051f,.197f,door+.051f,.207f,pane,6);
            float x=.20f+.55f*s.noise(191);
            if (s.pick(192)%3!=0) {
                c.stroke(x,.07f,x,.336f,.015f,shade,5);
                c.stroke(x,.33f,x+.066f,.362f,.014f,shade,5);
                c.bloom(x+.074f,.348f,.21f,warm,5);
                c.box(x+.046f,.345f,x+.102f,.363f,t.accent,6);
            } else {
                c.stroke(x,.08f,x-.014f,.31f,.022f,shade,5);
                c.stroke(x-.01f,.22f,x-.081f,.283f,.016f,shade,5);
                c.stroke(x-.060f,.265f,x-.058f,.317f,.010f,shade,5);
                c.stroke(x-.013f,.256f,x+.074f,.350f,.013f,shade,5);
                c.stroke(x+.034f,.306f,x+.093f,.320f,.009f,shade,5);
            }
        }
        if (rooftop) for (int j=0;j<5;++j) {
            float x=.04f+.92f*s.noise(215+2*j), y=.46f+.47f*s.noise(216+2*j);
            c.dot(x,y,j==0?.028f:.014f,j<2?snow:t.glow,6);
        }
    }

    template<class Canvas>
    void harbor(Canvas& c, Site s, bool open, styles::Theme const& t) {
        constexpr auto mist="-175a0.288a-0.455a1a1", steel="-165a0.406a-0.729a1a1", rust="22a0.602a-0.290a1a1", water="-165a0.534a-0.655a1a1", green="-176a0.288a-0.537a1a1";
        c.box(0,0,1,1,open?mist:t.face,0);
        if (!open) {
            c.box(0,0,1,1,water,1);
            c.box(.116f,0,.196f,1,steel,2);
            c.box(.736f,0,.817f,1,steel,2);
            c.box(.116f,0,.133f,1,green,3);
            c.stroke(.172f,.045f,.775f,.961f,.046f,steel,3);
            c.box(.10f,.68f,.215f,.74f,rust,4);
            if ((s.pick(6)&1)==0) {
                c.stroke(.588f,.03f,.588f,.97f,.016f,green,3);
                c.stroke(.704f,.03f,.704f,.97f,.016f,green,3);
                for (int j=0;j<5;++j) c.stroke(.588f,.12f+j*.17f,.704f,.12f+j*.17f,.015f,green,3);
            }
            // Steel gusset, bolt heads and rust runoff on the submerged pile.
            c.poly({{.116f,.68f},{.116f,.52f},{.26f,.68f}},steel,4);
            c.dot(.145f,.644f,.033f,t.glow,5);
            c.stroke(.151f,.615f,.145f,.474f,.017f,rust,4);
            for (int j=0;j<4;++j) {
                float x=.08f+.62f*s.noise(16+j),y=.12f+.78f*s.noise(56+j);
                c.stroke(x,y,x+.064f,y+.004f,.012f,t.secondary,4);
            }
            return;
        }
        {
            float boom=.81f+.12f*s.noise(18), mast=.16f+.29f*s.noise(25);
            c.box(0,.35f,1,.46f,green,1);
            if (s.pick(28)%3!=1) {
                c.stroke(mast-.046f,.36f,mast,boom,.033f,steel,2);
                c.stroke(mast+.075f,.36f,mast+.027f,boom,.026f,steel,2);
                c.stroke(mast-.11f,boom-.12f,.90f,boom+.024f,.034f,steel,2);
                c.stroke(mast,boom,mast-.11f,boom-.12f,.016f,steel,2);
                c.stroke(mast,boom,.90f,boom+.024f,.014f,steel,2);
                c.stroke(.79f,boom,.79f,.55f,.012f,steel,3);
                c.stroke(.79f,.55f,.75f,.53f,.016f,t.accent,4);
                c.box(mast-.071f,boom-.20f,mast+.035f,boom-.127f,rust,3);
            } else {
                c.poly({{0,.41f},{.01f,.61f},{.34f,.77f},{.68f,.61f},{1,.66f},{1,.41f}},steel,2);
                for (int j=0;j<4;++j)
                    c.box(.10f+j*.20f,.51f,.19f+j*.20f,.56f,j==2?t.accent:green,3);
            }
        }
        constexpr float deck=.39f;
        for (int j=0;j<2;++j) {
            float x=.03f+.48f*j, h=.11f+.075f*s.noise(41+j);
            c.box(x,deck,x+.43f,deck+h,(s.pick(44+j)&1)?rust:green,3);
            c.box(x+.35f,deck,x+.43f,deck+h,t.face,4);
            for (int k=0;k<4;++k) c.box(x+.038f+k*.076f,deck+.014f,x+.05f+k*.076f,deck+h-.014f,steel,4);
        }
        c.box(0,deck-.068f,1,deck,t.secondary,4);
        c.box(0,0,1,deck-.068f,water,2);
        for (float x : {.12f,.68f}) {
            c.box(x,.06f,x+.065f,deck-.05f,steel,4);
            c.stroke(x+.03f,.14f,x+.20f,deck-.055f,.027f,steel,4);
        }
        if ((s.pick(129)&1)==0) {
            float x=.29f+.34f*s.noise(128);
            c.box(x-.023f,deck,x+.023f,deck+.07f,steel,5);
            c.bloom(x,deck+.082f,.16f,t.accent,5);
            c.box(x-.018f,deck+.071f,x+.018f,deck+.093f,t.accent,6);
            // The same lamp appears as broken, widening streaks on the water.
            for(int i=0;i<3;++i) {
                float y=.22f-i*.061f, w=.026f+i*.023f;
                c.stroke(x-w,y,x+w,y+.003f,.013f,i==0?t.accent:rust,6);
            }
        }
        c.wash(.02f,.26f,.98f,deck-.071f,steel,3,true);
        for (int j=0;j<7;++j) {
            float x=.025f+.73f*s.noise(60+j*2), y=.035f+(deck-.15f)*s.noise(61+j*2);
            c.box(x,y,x+.054f+.17f*s.noise(117+j),y+(j==0?.018f:.010f),j==0?t.accent:t.secondary,5);
        }
        for (int j=0;j<3;++j) {
            float x=.03f+.84f*s.noise(90+j*2),y=.63f+.27f*s.noise(91+j*2);
            c.stroke(x,y,x+.029f,y+.067f,.008f,t.glow,5);
        }
    }

    template<class Canvas>
    void sandstone(Canvas& c, Site s, bool surface, styles::Theme const& t) {
        constexpr std::array beds{"12a0.590a-0.475a1a1","16a0.607a-0.322a1a1","11a0.609a-0.478a1a1","22a0.563a-0.220a1a1","16a0.610a-0.357a1a1"};
        c.box(0,0,1,1,t.face,0);
        for (int bed=0;bed<5;++bed) {
            float base=.055f+.181f*bed;
            auto boundary=[&](int64_t col){return base+.082f*relief::noise(col,s.row,340+bed);};
            float left=boundary(s.column), right=boundary(s.column+1), mid=(left+right)*.5f+.08f*(s.noise(365+bed)-.5f);
            c.poly({{0,left},{.5f,mid},{1,right},{1,right+.16f},{.5f,mid+.16f},{0,left+.16f}},beds[bed],2);
            if (bed%2) {
                c.stroke(.03f,left+.10f,.49f,mid+.10f,.016f,t.secondary,3);
                c.stroke(.49f,mid+.10f,.72f,(mid+right)*.5f+.10f,.011f,t.secondary,3);
            }
        }
        float x=.24f+.45f*s.noise(402), y=.24f+.45f*s.noise(403);
        c.stroke(x-.095f,y+.16f,x,y+.06f,.021f,t.face,4);
        c.stroke(x,y+.06f,x-.023f,y-.04f,.019f,t.face,4);
        c.stroke(x-.023f,y-.04f,x+.065f,y-.10f,.013f,t.face,4);
        for (int j=0;j<4;++j) {
            float px=.04f+.82f*s.noise(430+j*2),py=.06f+.78f*s.noise(431+j*2);
            c.stroke(px,py,px+.047f,py+.008f,.012f,j%2?t.frame:t.glow,4);
        }
        if (s.pick(451)%4==0) {
            float v=.17f+.24f*s.noise(452);
            c.poly({{.10f,v},{.18f,v+.11f},{.31f,v+.15f},{.275f,v+.042f},{.23f,v}},t.frame,3);
            c.stroke(.18f,v+.11f,.31f,v+.15f,.015f,t.glow,4);
        }
        // An undercut shelf casts a broad shadow along one continuous sediment bed.
        float a=.43f+.082f*relief::noise(s.column,s.row,342), b=.43f+.082f*relief::noise(s.column+1,s.row,342);
        float m=(a+b)*.5f-.035f*s.noise(491);
        c.poly({{0,a},{.5f,m},{1,b},{1,b-.045f},{.56f,m-.079f},{.19f,a-.038f},{0,a-.045f}},t.face,4);
        c.stroke(.04f,a+.005f,.49f,m+.005f,.014f,t.accent,5);
        c.stroke(x-.023f,y-.04f,x-.084f,y-.067f,.012f,t.face,5);
        if(surface && s.pick(467)%3!=0) {
            float b=.25f+.49f*s.noise(468);
            c.poly({{b-.105f,.88f},{b-.055f,.949f},{b+.037f,.961f},{b+.11f,.88f}},t.frame,4);
            c.stroke(b-.053f,.945f,b+.035f,.956f,.018f,t.accent,5);
        }
    }
    template<class Canvas>
    void foundry(Canvas& c, Site s, bool rooftop, styles::Theme const& t) {
        constexpr auto mortar="-128a0.12a-0.81a1a1", steel="-142a0.13a-0.72a1a1";
        c.box(0,0,1,1,t.face,0);
        float roof=rooftop?.61f+.19f*s.noise(631):1.f;
        if(rooftop) {
            c.wash(0,.48f,1,1,t.frame,1);
            float stack=.14f+.42f*s.noise(634);
            c.box(stack,.48f,stack+.115f,.91f,steel,1);
            c.box(stack-.014f,.87f,stack+.13f,.90f,t.secondary,2);
            c.box(stack+.085f,.49f,stack+.116f,.87f,t.face,2);
        }
        c.box(0,0,1,roof,mortar,2);
        // Expose irregular patches of brick around the recess rather than tiling the whole wall.
        for(int course=0;course<4;++course) {
            float y=.08f+course*.142f;
            for(int j=0;j<3;++j) {
                float x=.015f+.33f*j+(course%2)*.075f;
                if(s.pick(641+course*3+j)%4==0)continue;
                c.box(x,y,x+.24f,y+.107f,s.pick(667+course*3+j)%3==0?t.frame:t.secondary,3);
            }
        }
        c.box(0,roof-.082f,1,roof,t.face,4);
        c.stroke(.02f,roof-.014f,.98f,roof-.014f,.017f,t.glow,5);
        bool shutter=(s.pick(683)%3)!=0;
        float x=shutter?.14f:.38f,y=.17f+.045f*s.noise(684),w=shutter?.53f:.43f;
        c.box(x-.024f,y-.031f,x+w+.025f,y+.34f,steel,4);
        c.box(x,y,x+w,y+.306f,t.face,5);
        if(shutter) {
            for(int i=0;i<4;++i) {
                float v=y+.043f+i*.065f;
                c.stroke(x+.025f,v,x+w-.024f,v+.014f,.029f,i==3?t.frame:steel,6);
            }
        } else {
            c.box(x+.049f,y+.18f,x+w-.059f,y+.244f,t.accent,6);
            c.box(x+w*.52f,y+.175f,x+w*.58f,y+.252f,t.face,6);
        }
        float pier=shutter?.83f:.08f;
        c.box(pier,0,pier+.087f,roof,t.face,5);
        c.stroke(pier+.019f,.016f,pier+.019f,roof-.045f,.014f,t.frame,6);
        for(float v:{.16f,.49f})c.dot(pier+.052f,v,.030f,t.glow,6);
    }

    template<class Canvas>
    void dusk(Canvas& c, Site s, styles::Theme const& t) {
        constexpr auto shadow="-116a0.49a-0.94a1a1", plum="-43a0.54a-0.64a1a1";
        c.box(0,0,1,1,t.face,0);
        // Adjacent spans share their end heights, like one girder behind several machines.
        auto joint=[&](int64_t column){return .25f+.54f*relief::noise(column,s.row,702);};
        float left=joint(s.column), right=joint(s.column+1);
        float mid=(left+right)*.5f+.16f*(s.noise(703)-.5f);
        c.poly({{0,left},{.5f,mid},{1,right},{1,right+.17f},{.5f,mid+.17f},{0,left+.17f}},t.secondary,1);
        c.stroke(.04f,left+.024f,.5f,mid+.024f,.023f,t.frame,2);
        float a=.14f+.33f*s.noise(704);
        if(s.pick(706)%3==0) {
            c.poly({{a,mid},{a+.12f,mid},{.90f,1},{.59f,1}},plum,2);
            c.stroke(a+.14f,mid+.09f,.57f,.92f,.013f,t.glow,3);
        }
        bool iris=s.pick(705)%3!=0;
        float x=.34f+.29f*s.noise(708),y=.36f+.20f*s.noise(709);
        if(iris) {
            c.wash(x-.26f,y-.29f,x+.26f,y+.03f,shadow,2);
            c.dot(x,y,.46f,shadow,3);
            c.dot(x,y,.333f,t.frame,4);
            c.dot(x,y,.258f,t.face,5);
            for(int i=0;i<5;++i) {
                float v=i*1.256637f+.48f;
                c.stroke(x+.066f*std::cos(v),y+.066f*std::sin(v),
                         x+.115f*std::cos(v+.45f),y+.115f*std::sin(v+.45f),.025f,plum,6);
            }
            c.dot(x,y,.047f,t.accent,6);
        } else {
            c.poly({{x-.21f,y},{x,y+.24f},{x+.21f,y},{x,y-.24f}},shadow,3);
            c.stroke(x-.15f,y,x,y+.17f,.035f,t.glow,5);
            c.stroke(x,y+.17f,x+.09f,y+.072f,.022f,t.secondary,5);
        }
        float v=.10f+.07f*s.noise(720), lamp=.17f+.46f*s.noise(721);
        c.bloom(lamp+.12f,v+.055f,.23f,plum,4);
        c.stroke(lamp,v,lamp+.19f,v+.11f,.035f,t.accent,6);
        c.stroke(lamp+.22f,v+.13f,lamp+.29f,v+.17f,.018f,plum,6);
    }

    template<class Canvas>
    void noir(Canvas& c, Site s, styles::Theme const& t) {
        constexpr auto black="0a0a-0.985a1a1", graphite="-135a0.08a-0.84a1a1";
        c.box(0,0,1,1,black,0);
        float x=.16f+.22f*s.noise(733), y=.31f+.28f*s.noise(734);
        bool reverse=(s.pick(736)&1)!=0;
        auto at=[&](float u){return reverse?1.f-u:u;};
        auto box=[&](float l,float d,float r,float u,auto color,int z) {
            c.box(std::min(at(l),at(r)),d,std::max(at(l),at(r)),u,color,z);
        };
        // A lit vertical jamb meets a recessed lintel. Leave the opening almost black.
        box(x-.09f,0,x+.015f,1,graphite,1);
        box(x+.015f,y,.96f,y+.16f,t.secondary,2);
        c.wash(std::min(at(x+.015f),at(.96f)),y+.022f,std::max(at(x+.015f),at(.96f)),y+.15f,t.frame,3);
        c.stroke(at(x),.04f,at(x),.89f,.018f,t.frame,3);
        c.stroke(at(x+.02f),y+.018f,at(.91f),y+.018f,.025f,t.glow,4);
        c.stroke(at(x+.019f),y+.021f,at(x+.019f),y+.195f,.025f,t.accent,4);
        if(s.pick(741)%3==0) {
            c.dot(at(.73f),.19f,.149f,t.frame,3);
            c.dot(at(.73f),.19f,.106f,black,4);
        } else {
            for(int i=0;i<3;++i)box(.60f+i*.070f,.13f,.621f+i*.070f,.21f,graphite,3);
        }
        c.bloom(at(x+.045f),y+.047f,.21f,t.secondary,4);
        box(x+.023f,y+.021f,x+.16f,y+.046f,t.accent,6);
    }

}
