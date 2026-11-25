#pragma once

#include <monster-finish.hpp>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <numbers>
#include <utility>
#include <vector>

namespace monsters {
    constexpr int block=1, spike=8, jumpOrb=36, square=3638, circle=3637, tooth=3628, gradient=503, halo=3828;
    constexpr int classicEdge=2, classicCorner=3, classicRail=7, shortSpike=39, smallSpike=103;
    constexpr int gravityOrb=84, pinkOrb=141, greenOrb=1022, redOrb=1333;
    constexpr bool isOrb(int id) {
        return id==jumpOrb || id==gravityOrb || id==pinkOrb || id==greenOrb || id==redOrb;
    }
    constexpr int rightTriangle=693; // Opaque below its rising diagonal.
    constexpr float socketShade=.028f;
    constexpr float pi=std::numbers::pi_v<float>;
    struct Palette { char const* name; int hue; float saturation; };
    inline constexpr std::array<Palette,9> palettes{{
        {"Violet",-88,.89f},{"Ruby",-7,.91f},{"Amber",37,.95f},{"Lime",92,.89f},
        {"Cyan",177,.86f},{"Azure",-139,.91f},{"Rose",-38,.81f},{"Silver",0,0.f},{"Winter",-159,.55f}
    }};
    inline constexpr std::array presets{"Chain Maw","Iron Idol","Gatekeeper","Twin Fangs","Split Gaze","Crooked Maw"};
    struct Part { int id; float x,y,w,h,angle,light; int z; bool flipY=false; };
    struct Bounds {
        float left=0,right=0,bottom=0,top=0;
        explicit Bounds(std::vector<Part> const& parts) {
            if(parts.empty())return;
            left=right=parts[0].x; bottom=top=parts[0].y;
            for(auto const& p:parts) {
                float r=p.angle*pi/180.f, c=std::abs(std::cos(r)),s=std::abs(std::sin(r));
                float dx=(c*p.w+s*p.h)/2,dy=(s*p.w+c*p.h)/2;
                left=std::min(left,p.x-dx); right=std::max(right,p.x+dx);
                bottom=std::min(bottom,p.y-dy); top=std::max(top,p.y+dy);
            }
        }
    };
    inline float saturation(Palette p,float light) {
        return p.saturation*(1.f-.68f*std::clamp((light-.62f)/.38f,0.f,1.f));
    }

    struct Brush {
        std::vector<Part> parts;
        editortools::MonsterFinish finish;
        void put(int id,float x,float y,float w,float h,float angle,float light,int z,bool flipY=false) {
            parts.push_back({id,x,y,w,h,angle,light,z,flipY});
        }
        void rect(float x,float y,float w,float h,float light,int z,float turn=0) {
            put(square,x,y,w,h,turn,light,z);
        }
        void ellipse(float x,float y,float w,float h,float light,int z) {
            put(circle,x,y,w,h,0,light,z);
        }
        void stroke(float x,float y,float u,float v,float width,float light,int z) {
            rect((x+u)/2,(y+v)/2,std::hypot(u-x,v-y),width,light,z,
                 std::atan2(y-v,u-x)*180.f/pi);
        }
        void frame(float x,float y,float w,float h,float thickness,float l,int z,float turn=0) {
            float a=-turn*pi/180.f,c=std::cos(a),s=std::sin(a);
            auto edge=[&](float u,float v,float W,float H) {
                rect(x+u*c-v*s,y+u*s+v*c,W,H,l,z,turn);
            };
            for(float sign:{-1.f,1.f}) {
                edge(0,sign*(h-thickness)/2,w,thickness);
                edge(sign*(w-thickness)/2,0,thickness,h-2*thickness);
            }
        }
        void stamp(float x,float y,float w,float h,bool fang,bool focal,bool mirror) {
            struct Target { Brush* b; float x,y,w,h; };
            // For a tooth, y is its base and positive normalized Y points toward its tip.
            Target dest{this,x,y,w,h};
            editortools::Ink ink{&dest,
                +[](void* ctx,float a,float b,float c,float d,float width,float light) {
                    auto& t=*static_cast<Target*>(ctx);
                    t.b->stroke(t.x+a*t.w,t.y+b*t.h,t.x+c*t.w,t.y+d*t.h,
                                width*std::min(t.w,std::abs(t.h)),light,16);
                },
                +[](void* ctx,float a,float b,float diameter,float light) {
                    auto& t=*static_cast<Target*>(ctx);
                    float size=diameter*std::min(t.w,std::abs(t.h));
                    t.b->ellipse(t.x+a*t.w,t.y+b*t.h,size,size,light,17);
                }};
            finish.paint(finish.style,fang,focal,mirror,ink);
        }
        // Two opposed gradients share a bright seam. Object 503 fades along local +Y.
        void seam(float x1,float y1,float x2,float y2,float depth,float light,int z) {
            float dx=x2-x1,dy=y2-y1,len=std::hypot(dx,dy);
            if(len<=.01f)return;
            float nx=-dy/len,ny=dx/len,x=(x1+x2)*.5f,y=(y1+y2)*.5f;
            float turn=std::atan2(-dy,dx)*180.f/pi;
            for(int sign:{-1,1})
                put(gradient,x+sign*nx*depth*.5f,y+sign*ny*depth*.5f,
                    len,depth,turn+(sign<0?180.f:0.f),light,z);
            stroke(x1,y1,x2,y2,.023f,light,z+1);
        }
        void panel(float x,float y,float w,float h,float light,int z) {
            // Broad upper-left bevel and a recessed face establish a single light direction.
            rect(x,y,w,h,.10f,z);
            put(gradient,x,y,w,h,180,light*.88f,z+1);
            rect(x+.016f,y-.016f,w-.15f,h-.15f,.16f,z+2);
            put(gradient,x+.016f,y-.016f,h-.15f,w-.15f,90,light*.75f,z+3);
            stroke(x-w*.5f+.04f,y+h*.5f-.02f,x-w*.10f,y+h*.5f-.02f,.023f,light,z+4);
            stroke(x-w*.5f+.02f,y-h*.16f,x-w*.5f+.02f,y+h*.5f-.04f,.022f,light*.87f,z+4);
        }
        void plate(float x,float y,int motif,int side) {
            panel(x,y,.995f,.995f,.62f,3);
            if(motif==0) {
                for(int i=0;i<2;++i){
                    float s=.66f-i*.27f;
                    frame(x,y,s,s,i?.039f:.050f,i?.38f:.56f,8);
                    seam(x-s/2,y+s/2,x+s*.28f,y+s/2,.055f,.69f,9);
                }
            } else if(motif==1) {
                for(int i=-1;i<=1;++i) {
                    float d=i*.22f, x1=x+side*(-.33f+std::max(d,0.f)), y1=y-.33f+std::max(-d,0.f);
                    float x2=x+side*(.33f+std::min(d,0.f)),y2=y+.33f+std::min(-d,0.f);
                    stroke(x1,y1,x2,y2,i==0?.15f:.070f,i==0?.59f:.29f,8);
                    if(i==0)seam(x1,y1+.04f,x2,y2+.04f,.046f,.78f,9);
                }
            } else if(motif==2) {
                rect(x,y,.54f,.54f,.51f,8,45);rect(x+.018f,y-.018f,.45f,.45f,.18f,9,45);
                put(gradient,x+.018f,y-.018f,.45f,.45f,45,.47f,10);
                stroke(x-.33f,y,x,y+.33f,.030f,.89f,11);
            } else {
                put(gradient,x,y,.76f,.65f,180,.31f,8);
                stroke(x-.31f,y-.23f,x+.21f,y-.23f,.047f,.37f,9);
            }
        }
        void fang(float x,float y,float w,float h,bool down,bool mark) {
            float turn=down?180.f:0.f, sign=down?-1.f:1.f;
            put(spike,x,y+sign*h*.5f,w,h,turn,.09f,1);
            put(tooth,x,y+sign*h*.5f,w,h,turn,.58f,9);
            // Both triangles share their base. A slim facet follows the taper to the tip.
            put(tooth,x,y+sign*h*.469f,w*.92f,h*.938f,turn,.036f,10);
            float depth=finish.glow?.085f:.041f;
            seam(x-w*.47f,y+sign*h*.025f,x-w*.013f,y+sign*h*.95f,depth,.60f,11);
            if(mark)stamp(x,y,w*.62f,h*.52f*sign,true,false,down);
        }
        void eye(float x,float y,int side,bool framed,int variant,int orb=jumpOrb) {
            float size=framed?1.04f:1.f;
            // Glow behind the opening leaves the native ring and the lid in front.
            float bloom=finish.glow?1.52f:1.22f;
            put(halo,x,y,bloom,bloom,0,.72f,17);
            rect(x,y,size,size,framed?.83f:.51f,18);
            rect(x,y,size-.075f,size-.075f,.055f,19);
            if(framed) {
                for(int i=0;i<6;++i) {
                    float a=(i+.25f)*pi/3;
                    stroke(x+.23f*std::cos(a),y+.23f*std::sin(a),
                           x+.455f*std::cos(a),y+.455f*std::sin(a),.079f,.59f,20);
                }
            } else {
                put(gradient,x,y,.92f,.92f,0,.25f,20);
            }
            float diameter=framed?.72f:.91f;
            put(orb,x,y,diameter,diameter,0,1.f,21);

            if(variant==1) {
                // Both upper lids descend toward the nose. Cover the rings and their
                // square frame with the same material as the surrounding face.
                constexpr float outer=.28f, inner=-.26f;
                rect(x,y+(.5f+outer)/2,1.f,.5f-outer,socketShade,26);
                float middle=y+(outer+inner)/2;
                if(side<0)put(rightTriangle,x,middle,outer-inner,1.f,-90.f,socketShade,26);
                else put(rightTriangle,x,middle,1.f,outer-inner,180.f,socketShade,26);
                stroke(x+side*.5f,y+outer,x-side*.5f,y+inner,.022f,.19f,27);
            } else if(variant==2 && side<0) {
                rect(x,y+.25f,1.f,.50f,socketShade,26);
                rect(x,y,1.f,.028f,.45f,27);
            }
        }
        void chain(float x,float top,float bottom) {
            int count=std::max(2,static_cast<int>(std::round((top-bottom)/.30f)));
            float step=(top-bottom)/count;
            for(int i=0;i<count;++i) {
                float y=top-(i+.5f)*step,w=i%2?.13f:.24f;
                ellipse(x,y,w,step*1.24f,.62f,8);
                ellipse(x,y,w*.45f,step*.67f,.075f,9);
            }
        }
    };

    struct Dice {
        std::uint32_t state;
        int pick(int limit) {
            state^=state<<13; state^=state>>17; state^=state<<5;
            return static_cast<int>(state%static_cast<unsigned>(limit));
        }
    };

    // Coordinates in the three studies come from "clubstep monsters 2". One cell is 30 units.
    inline void levelEye(Brush& b,int side,float y,int id) {
        float x=float(side);
        float bloom=b.finish.glow?1.32f:1.10f;
        b.put(halo,x,y,bloom,bloom,0,.66f,17);
        b.put(id,x,y,1,1,0,1.f,21);
    }

    inline void suspendedHead(Brush& b,bool split) {
        // Two empty cells between the bridge and the temples form the actual eye sockets.
        for(int row=0;row<3;++row)for(int col=-2;col<=2;++col) {
            if(row==1 && std::abs(col)==1)continue;
            int tile=classicRail;
            float turn=0;
            bool flip=false;
            if(row!=1) {
                tile=col==0?classicEdge:std::abs(col)==2?classicCorner:classicRail;
                if(tile==classicCorner) {
                    turn=row==0?270.f:90.f;
                    flip=(row==0 && col>0)||(row==2 && col<0);
                }else if(tile==classicEdge)turn=row==0?180.f:0.f;
                else turn=row==0?-90.f:90.f;
            }
            b.put(tile,float(col),row+.5f,1,1,turn,split?.45f:.80f,4,flip);
        }
        for(int side:{-1,1}) {
            float x=side*2.f;
            b.put(spike,x,3.5f,1,1,0,.78f,8);
            b.seam(x-.42f,3.03f,x,3.88f,b.finish.glow?.10f:.045f,.59f,10);
            b.stamp(x,2.55f,.57f,.35f,false,false,side<0);
            levelEye(b,side,1.5f,split && side>0?gravityOrb:jumpOrb);
            if(split) {
                // The reference offsets the lid of the blue eye upward by a quarter cell.
                b.rect(float(side),side>0?1.96f:2.02f,1.f,side>0?.42f:.60f,socketShade,26);
                b.seam(x-side*.44f,.04f,x+side*.42f,.04f,.10f,.55f,11);
            }
        }
        int supportRows=split?4:5;
        int supportWidth=split?3:2;
        for(int row=0;row<supportRows;++row)for(int c=0;c<supportWidth;++c) {
            float x=c-(supportWidth-1)*.5f;
            int tile=(split && c==1)?block:classicEdge;
            b.put(tile,x,3.5f+row,1,1,x<0?-90.f:90.f,split?.36f:.65f,4);
        }
        if(split) {
            for(int c=-2;c<=2;++c)b.fang(float(c),0,1,1,true,false);
            for(auto [x,y] : std::array<std::pair<float,float>,3>{{
                    {-82.25f,26.25f},{-86.f,60.f},{84.f,45.f}}})
                b.put(shortSpike,x/30.f,y/30.f,.64f,.48f,x<0?-90.f:90.f,.62f,9);
        }else{
            // Original centers and sizes of the two long and two short inverted teeth.
            for(int side:{-1,1}) {
                b.put(spike,side*.5f,-13.5f/30.f,1,1,0,.86f,9,true);
                b.put(smallSpike,side*37.f/30.f,-9.5f/30.f,20.f/30.f,19.f/30.f,0,.74f,9,true);
                b.seam(side*.5f-.43f,0,side*.5f,-.90f,b.finish.glow?.09f:.04f,.62f,11);
            }
        }
    }

    inline void steppedHead(Brush& b) {
        // Absolute Y values keep the four-unit eye offset and the teeth aligned with both jaws.
        auto local=[](float y){return (y-182.f)/30.f;};
        auto pillar=[&](int c,float bottom,float top) {
            float x=float(c), y=local((bottom+top)*.5f), h=(top-bottom)/30.f;
            b.put(block,x,y,1,h,0,.05f,0);
            b.rect(x,y,1,h,socketShade,4);
        };
        float band=b.finish.glow?.16f:.075f;
        for(int c=-2;c<=2;++c) {
            int i=std::abs(c);
            constexpr float bottom[]{184,188,202}, top[]{280,284,288}, lowerLip[]{87,91,97};
            float x=float(c), lip=lowerLip[i];
            if(i==1) {
                pillar(c,bottom[i],218);pillar(c,254,top[i]);
            }else pillar(c,bottom[i],top[i]);
            pillar(c,lip-60,lip);
            b.seam(x-.5f,local(bottom[i]),x+.5f,local(bottom[i]),band,.68f,11);
            b.seam(x-.5f,local(lip),x+.5f,local(lip),band,.73f,11);
            b.stroke(x-.5f,local(top[i]),x+.5f,local(top[i]),.038f,.46f,9);
            b.stroke(x-.5f,local(lip-60),x+.5f,local(lip-60),.038f,.43f,9);
            if(i>0) {
                float edge=x-(c<0?-.5f:.5f);
                b.stroke(edge,local(bottom[i]),edge,local(bottom[i-1]),.037f,.64f,10);
                b.stroke(edge,local(lip),edge,local(lowerLip[i-1]),.037f,.67f,10);
            }
            if(i==2) {
                float edge=x+(c<0?-.48f:.48f);
                b.seam(edge,local(bottom[i]),edge,local(top[i]),band,.54f,11);
                b.seam(edge,local(lip-60),edge,local(lip),band,.52f,11);
                b.stamp(x,local(250),.68f,.41f,false,false,c<0);
            }
            float toothY=i==2?187.f:i==1?182.f:178.f;
            b.put(i==2?spike:shortSpike,x,local(toothY),1,i==2?1.f:14.f/30.f,180,.81f,10);
            b.put(spike,x,local(lip+15),1,1,0,.83f,10);
        }
        for(int side:{-1,1})levelEye(b,side,local(side<0?227.f:231.f),jumpOrb);
        // The original has narrow supports continuing above and below the mouth.
        b.put(block,0,local(301),2,1.4f,0,.12f,0);
        b.put(block,0,local(4.5f),2,1.5f,0,.12f,0);
    }

    inline std::vector<Part> head(int preset,bool random,Dice& dice,editortools::MonsterFinish finish) {
        Brush b{{},finish};
        if(!random && preset>=3) {
            if(preset==5)steppedHead(b);
            else suspendedHead(b,preset==4);
            return std::move(b.parts);
        }
        // Chain Maw is the scale reference. Random changes armor inside the same jaw opening.
        constexpr int cols=5,rows=3,tower=2;
        bool tiled=random||preset!=0;
        int crown=random?dice.pick(3):preset;
        int gaze=random?dice.pick(3):preset;
        constexpr float half=cols*.5f;
        constexpr float eyeY=1.5f;
        constexpr int eyeCol=1;
        for(int row=0;row<rows;++row)
            for(int col=-2;col<=2;++col) {
                if(row!=1 || std::abs(col)!=eyeCol)b.put(block,float(col),row+.5f,1,1,0,.04f,0);
            }

        // The face reads as a single silhouette between the crown and the teeth.
        b.rect(0,rows*.5f,cols,rows,socketShade,3);
        const float band=finish.glow?.18f:.085f;
        float rim=tiled?.44f:.89f;
        b.frame(0,rows*.5f,cols,rows,tiled?.027f:.054f,rim,7);
        b.seam(-half+.04f,.026f,half-.04f,.026f,band,rim,12);
        for(int side:{-1,1}) {
            float x=side*(half-.03f);
            b.seam(x,.04f,x,rows-.04f,band*.7f,rim*.74f,11);
            if(!tiled) {
                b.stamp(side*(half-.32f),rows-.28f,.48f,.36f,false,false,side<0);
                for(int n=0;n<4;++n) {
                    float y=.42f+n*.72f,w=n%2?.80f:.50f;
                    b.put(spike,side*(half+w*.5f),y,.34f,w,side*90.f,.10f,1);
                    b.put(tooth,side*(half+w*.5f),y,.34f,w,side*90.f,.60f,9);
                    b.ellipse(side*(half+.22f),y,.10f,.10f,.04f,10);
                }
            } else {
                // Paired triangular cheek spurs continue the outline around the eyes.
                for(float y:{1.05f,1.86f}) {
                    float w=y>1.5f?.80f:.48f, h=y>1.5f?.70f:.45f;
                    b.put(spike,side*(half+w*.5f),y,h,w,side*90.f,.09f,1);
                    b.put(tooth,side*(half+w*.5f),y,h,w,side*90.f,.28f,9);
                    b.put(tooth,side*(half+w*.44f),y,h*.92f,w*.88f,side*90.f,socketShade,10);
                }
                if(random)b.plate(side*2,2.50f,dice.pick(4),side);
                else b.stamp(side*2,2.55f,.52f,.31f,false,false,side<0);
            }
            float horn=crown==1?1.23f:.87f;
            b.fang(side*(half-.48f),rows,.88f,horn,false,false);
        }
        for(int j=0;j<tower;++j) {
            int wide=tiled && (j==0 || crown==1)?3:1;
            float y=rows+j+.5f;
            for(int k=-wide/2;k<=wide/2;++k)b.put(block,k,y,1,1,0,.04f,0);
            b.rect(0,y,wide,1,socketShade,4);
            for(int side:{-1,1}) {
                float x=side*(wide*.5f-.018f);
                b.rect(x,y,.036f,1,tiled?.27f:.61f,6);
            }
            if(random)b.plate(0,y,dice.pick(4),j?-1:1);
        }
        constexpr std::array<std::pair<int,int>,5> eyePairs{{
            {jumpOrb,jumpOrb},{gravityOrb,gravityOrb},{jumpOrb,gravityOrb},
            {redOrb,pinkOrb},{greenOrb,greenOrb}
        }};
        auto [leftEye,rightEye]=eyePairs[random?dice.pick(eyePairs.size()):0];
        b.eye(-eyeCol,eyeY,-1,!tiled,gaze,leftEye);
        b.eye(eyeCol,eyeY,1,!tiled,gaze,rightEye);
        // The long teeth frame the mouth; the short ones leave the throat open.
        float longFang=random?.95f+.07f*dice.pick(5):1.11f;
        float shortFang=random?.48f+.065f*dice.pick(5):.65f;
        for(int c=-2;c<=2;++c) {
            bool longTooth=(c%2==0);
            if(crown==2 && c==0)longTooth=false;
            b.fang(float(c),0,longTooth?.99f:.85f,longTooth?longFang:shortFang,true,!tiled && c==0);
        }

        constexpr float gap=4.2f;
        constexpr int jawCols=cols-2;
        for(int c=-1;c<=1;++c) {
            b.put(block,float(c),-gap-.5f,1,1,0,.04f,0);
            b.fang(float(c),-gap,.95f,c==0?.72f:.97f,false,false);
        }
        b.rect(0,-gap-.5f,jawCols,1,socketShade,5);
        b.frame(0,-gap-.5f,jawCols,1,.040f,rim*.78f,8);
        b.seam(-jawCols*.5f+.035f,-gap-.035f,jawCols*.5f-.035f,-gap-.035f,band,rim,12);
        if(random)b.stamp(0,-gap-.50f,.84f,.43f,false,true,false);
        if(!tiled || crown==2) {
            for(int side:{-1,1}) {
                float cx=side*(half-.23f);
                b.chain(cx,0,-gap-.50f);
                b.stroke(cx,-gap-.5f,side*(jawCols*.5f),-gap-.5f,.08f,.49f,8);
            }
        }
        return std::move(b.parts);
    }

    inline std::vector<Part> cluster(int preset,bool random,int count,std::uint32_t seed,editortools::MonsterFinish finish) {
        Dice dice{seed?seed:1u};
        auto parts=head(preset,random,dice,finish);
        Bounds center(parts);
        for(int i=1;i<count;++i) {
            int nextPreset=(preset/3)*3+(preset+i)%3;
            auto next=head(nextPreset,random,dice,finish);
            Bounds edge(next);
            float dx=i==1?center.right+.75f-edge.left:center.left-.75f-edge.right;
            float dy=i==1?1.f:-1.f;
            for(auto p:next) {
                p.x+=dx;p.y+=dy;
                parts.push_back(p);
            }
        }
        return parts;
    }
}
