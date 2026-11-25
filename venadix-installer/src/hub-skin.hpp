#pragma once

#include "hub-model.hpp"
#include "suite.hpp"
#include <Geode/Geode.hpp>

namespace hub::skin {
using namespace cocos2d;

inline ccColor4F ink(unsigned rgb) {
    return {((rgb>>16)&255)/255.f,((rgb>>8)&255)/255.f,(rgb&255)/255.f,1.f};
}

inline void polygon(CCDrawNode* n,std::initializer_list<CCPoint> vertices,unsigned color) {
    std::vector<CCPoint> points(vertices);
    n->drawPolygon(points.data(),points.size(),ink(color),0,{0,0,0,0});
}

inline void plate(CCDrawNode* n,float x,float y,float w,float h,float cut,unsigned color) {
    CCPoint points[]={{x+cut,y},{x+w-cut,y},{x+w,y+cut},{x+w,y+h-cut},
                      {x+w-cut,y+h},{x+cut,y+h},{x,y+h-cut},{x,y+cut}};
    n->drawPolygon(points,8,ink(color),0,{0,0,0,0});
}

inline void frame(CCDrawNode* n,float w,float h,unsigned theme) {
    // The bevel follows the whole panel on both wide phones and unfolded screens.
    bool winter = theme == suite::winterTheme;
    plate(n,0,0,w,h,7,0x140e18);
    plate(n,1,1,w-2,h-2,6.5f,winter ? 0xd4f6ff : 0xffda88);
    plate(n,2.2f,2.2f,w-4.4f,h-4.4f,5.8f,winter ? 0x438fbc : 0xa55161);
    plate(n,3.7f,3.7f,w-7.4f,h-7.4f,4.8f,winter ? 0x93dfff : 0xff8e98);
    plate(n,5,5,w-10,h-10,4,winter ? 0x15283d : 0x261c2b);
    plate(n,6.4f,6.4f,w-12.8f,h-12.8f,3.4f,theme);
    // Dark glass lets the chosen theme show between the navigation and the tools.
    unsigned well=((theme>>1)&0x7f7f7f)+0x050508;
    plate(n,10,9,110,h-18,2,well);
    plate(n,124,9,w-134,h-18,2,well);
}

inline CCNode* tabIcon(Page page,unsigned color) {
    auto* n=CCDrawNode::create();
    auto c=ink(color);
    auto line=[&](float x,float y,float a,float b,float r=.8f){n->drawSegment({x,y},{a,b},r,c);};
    auto ring=[&](float x,float y,float r) {
        CCPoint last{x+r,y};
        for (int i=1;i<=16;++i) {
            float a=i*.39269908f;
            CCPoint next{x+r*std::cos(a),y+r*std::sin(a)};
            n->drawSegment(last,next,.65f,c); last=next;
        }
    };
    switch (page) {
        case Page::Level: polygon(n,{{-4,-5},{5,0},{-4,5}},color); break;
        case Page::Universal:
            ring(0,0,5); line(-5,0,5,0,.55f);
            for (int sign:{-1,1}) { line(0,-5,2*sign,-2,.55f); line(2*sign,-2,2*sign,2,.55f); line(2*sign,2,0,5,.55f); }
            break;
        case Page::Creator:
            line(-4,-4,3,3,1.1f); line(0,4,2.5f,1.5f,1.2f); line(2.5f,1.5f,5,3,1.2f);
            line(-4,3,4,-4); line(-5,4,-3,2,1.3f); break;
        case Page::Cosmetic:
            polygon(n,{{-1,5},{.5f,1.5f},{4,0},{.5f,-1.5f},{-1,-5},{-2.5f,-1.5f},{-5,0},{-2.5f,1.5f}},color);
            n->drawDot({4,4},1,c); break;
        case Page::Speedhack: ring(0,0,5); line(0,3.6f,0,0); line(0,0,2.6f,-1.6f); break;
        case Page::Icons:
            polygon(n,{{-3,1},{1,5},{5,1},{1,-3}},color);
            line(-1,-1,-4,-4,1.2f); n->drawDot({-4.5f,-4.5f},1.4f,c); break;
        case Page::Labels:
            polygon(n,{{-5,-1},{1,5},{5,5},{5,1},{-1,-5}},color); n->drawDot({2.7f,2.7f},.95f,ink(0x201a24)); break;
        case Page::Shortcuts:
            line(-1,3,-4,3); line(-4,3,-4,-4); line(-4,-4,4,-4); line(4,-4,4,-1);
            line(-1,-1,5,4); line(5,4,1,4); line(5,4,5,.5f); break;
        case Page::Config:
            line(-4,-4,2,2,1.35f); line(1,4,1.5f,1.5f,1); line(1.5f,1.5f,4,1,1); line(4,1,5,3); break;
        case Page::Search: ring(-1,1,3.7f); line(1.8f,-1.8f,5,-5,1.1f); break;
        case Page::Favourites:
            for(int i=0;i<5;++i){
                auto point=[](int k){float a=1.5707963f+k*.62831853f,r=k%2?2.4f:5.6f;return CCPoint{r*std::cos(a),r*std::sin(a)};};
                polygon(n,{{0,0},point(i*2),point(i*2+1)},color);
                polygon(n,{{0,0},point(i*2+1),point(i*2+2)},color);
            }
            break;
    }
    return n;
}

inline CCNode* face(float w,float h,bool selected,bool tab=false) {
    auto* face=CCNode::create();
    face->setContentSize({w,h});
    auto* n=CCDrawNode::create(); face->addChild(n);
    if (tab) {
        plate(n,0,0,w,h,2.8f,selected?0xf4eef8:0x18141c);
        plate(n,.8f,.8f,w-1.6f,h-1.6f,2.2f,selected?0x0f0c12:0x151117);
    } else {
        plate(n,0,0,w,h,3,selected?0xffdc96:0x18131d);
        plate(n,.8f,.8f,w-1.6f,h-1.6f,2.7f,selected?0xe7828f:0x8b8090);
        plate(n,1.6f,1.6f,w-3.2f,h-3.2f,2.3f,selected?0x48313e:0x342e3a);
    }
    return face;
}

inline bool assist(Tool t) {
    return t==noclip || t==boxes || t==trail || t==autoClick || t==noMirror ||
           t==instantMirror || t==showPlayer || t==gravity || t==manualSafe;
}
}
