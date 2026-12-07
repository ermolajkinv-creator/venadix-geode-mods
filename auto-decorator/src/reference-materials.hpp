#pragma once
#include "medieval-facades.hpp"
#include "level-facades.hpp"
#include "../../winter-worlds/preset-ids.hpp"

namespace styles::art::reference {
inline void amethyst(Design& d,float v) {
    // A lower blue vein and a violet ceiling light run behind the crystal clusters.
    d.shape({{0,.10f},{1.37f,.54f},{2.28f,.48f},{3.92f,0},{0,0}},Mist,1);
    d.line({0,.17f},{1.38f,.43f},.046f,Cool,2);
    d.line({1.38f,.43f},{2.48f,.30f},.031f,Edge,2);
    for(int k=0;k<6;++k){
        float x=.19f+.62f*k;
        d.line({x,1.91f},{x+.12f,1.76f},.025f,Plane,3);
        d.disc({x+.13f,1.70f},.031f,.058f,4,k%2?Edge:Cool,3);
    }
    // Facets punctuate the near wall; distant violet stalactites break its outline.
    for(int k=0;k<8;++k) {
        float x=.5f*k,h=.23f+.16f*((3*k+1)%5);
        d.shape({{x-.12f,2},{x+.43f,2},{x+.18f,2-h}},Haze,1);
        d.shape({{x+.12f,2},{x+.43f,2},{x+.18f,2-h}},Recess,2);
    }
    auto crystal=[&](float x,float y,float w,float h,bool blue) {
        Point base{x,y},heel{x+w*.55f,y},l{x-w*.09f,y+h*.68f};
        Point tip{x+w*(.54f+v),y+h},r{x+w*.82f,y+h*.70f},ridge{x+w*.39f,y+h*.57f};
        d.shape({base,l,ridge},blue?Cool:Pigment,2);
        d.shape({l,tip,ridge},blue?Cool:Pigment,2);
        d.shape({tip,r,ridge},blue?Edge:Ember,3);
        d.shape({ridge,r,heel,base},Plane,2);
        d.line(l,tip,.023f,Spark,4);
        Point gleam=l*.60f+tip*.40f;
        d.shape({gleam,tip,ridge},blue?Cool:Ember,3);
        d.shape({gleam,ridge,l*.45f+ridge*.55f},blue?Light:Edge,4);
        d.line(ridge,base,.019f,blue?Cool:Edge,4);
        d.line(ridge,r,.028f,Light,4);
        d.shape({{x+.05f*w,y+.36f*h},{x+.43f*w,y+.48f*h},{x+.37f*w,y+.40f*h}},Edge,4);
    };
    crystal(.09f,-.08f,.50f,.89f,true); crystal(.54f,-.06f,.83f,1.66f,false);
    crystal(1.28f,-.13f,.64f,.96f,true); crystal(2.66f,-.07f,.53f,1.12f,false);
    crystal(3.21f,-.10f,.73f,1.49f,true);
    Point star{2.14f+v,.92f};
    d.disc(star,.35f,.35f,8,Mist,1);
    d.disc(star,.26f,.26f,8,Bloom,2);
    for(int i=0;i<6;++i) {
        float a=float(i)*std::numbers::pi_v<float>/3.f+.15f;
        Point dir{std::cos(a),std::sin(a)},cross{-dir.y,dir.x};
        d.shape({star+dir*.06f+cross*.032f,star+dir*.23f,star+dir*.06f+cross*(-.032f)},Cool,3);
    }
    d.disc(star,.075f,.075f,6,Light,4);
    for(int k=0;k<10;++k) {
        float x=.15f+.38f*k,y=.25f+.18f*((k*7+2)%9);
        d.disc({x,y},.022f,.041f,4,k%3?Edge:Spark,4);
    }
}
inline void acu(Design& d,float v) {
    // Colour fields with a cut paper edge, a recessed arrow and clustered pinstripes.
    d.shape({{0,0},{0,.05f},{1.15f,1.65f},{1.15f,0}},Plane,1);
    d.shape({{1.15f,0},{1.15f,1.65f},{2.36f,1.47f},{3.29f,.46f},{3.29f,0}},Plane,1);
    d.rect(3.29f,0,4,.46f,Plane,1);
    d.shape({{0,1.73f},{.88f,.54f},{1.83f,1.52f},{1.36f,2},{0,2}},Pigment,2);
    d.shape({{1.95f,0},{3.15f,0},{3.52f,.51f},{3.24f,1.04f}},Ember,2);
    d.shape({{3.24f,1.04f},{3.52f,.51f},{4,1.17f},{4,1.72f}},Ember,2);
    d.line({-.08f,1.80f},{.88f,.54f},.085f,Light,3);
    d.line({.88f,.54f},{1.79f,1.48f},.085f,Light,3);
    d.line({.03f,1.74f},{.88f,.63f},.022f,Cool,4);
    for(int i=0;i<6;++i){
        float x=2.15f+.13f*i;
        d.rect(x,1.58f+.04f*(i%3),x+.021f,1.99f,Haze,2);
    }
    for(int k=0;k<4;++k) {
        float x=.83f+.16f*k;
        d.rect(x,1.80f,x+.030f,1.96f,k%2?Light:Edge,3);
    }
    d.line({2.12f,.09f},{3.22f,1.12f},.032f,Light,3);
    Point badge{2.43f+v,.92f};
    d.disc(badge,.319f,.319f,12,Light,3);
    d.disc(badge,.266f,.266f,12,Recess,4);
    d.shape({{badge.x-.10f,.75f},{badge.x+.135f,.92f},{badge.x-.10f,1.09f}},Spark,5);
    for(int i=0;i<3;++i) {
        float x=.16f+i*.21f;d.shape({{x,.13f},{x+.18f,.13f},{x+.18f,.31f}},Cool,3);
        d.rect(3.52f+.12f*i,1.55f,3.55f+.12f*i,1.59f,Spark,4);
    }
}
inline void thinkingSpace(Design& d,float v) {
    // Long interrupted pillars in front of mist, with triangular sockets and chain links.
    for(int i=0;i<4;++i){
        float x=float(i),peak=1.13f+.19f*((i+1)%3);
        d.shape({{x-.25f,0},{x+.91f,0},{x+.65f,peak}},Haze,1);
        d.shape({{x+.10f,2},{x+.91f,2},{x+.54f,1.42f+.08f*i}},Shadow,1);
    }
    for(int k=0;k<7;++k){
        float x=k*.58f,y=.16f+.095f*((k*3)%4);
        d.line({x,y},{x+.22f,y+.08f},.025f,Plane,2);
        d.shape({{x+.19f,y+.04f},{x+.31f,y+.09f},{x+.33f,y+.26f}},Edge,2);
    }
    d.disc({2.60f,1.43f},.27f,.27f,12,Mist,1);
    d.disc({2.66f,1.49f},.23f,.23f,12,Shadow,2);
    auto spar=[&](Point a,Point b){
        d.line(a,b,.31f,Recess,2); d.line(a,b,.20f,Plane,3);
        d.line({a.x-.05f,a.y},{b.x-.05f,b.y},.043f,Edge,4);
        for(float t:{.32f,.39f,.70f}) {
            Point c=a*(1.f-t)+b*t;d.line(c+Point{-.108f,.026f},c+Point{.082f,-.051f},.026f,Shadow,4);
        }
    };
    spar({-.08f,.12f},{1.14f,1.98f});spar({1.57f,0},{.91f,.92f});
    spar({2.07f,1.99f},{2.83f,.48f+v});spar({3.04f,0},{4.09f,1.55f});
    for(float x:{.35f,1.88f,3.52f}) {
        d.shape({{x-.19f,1.88f},{x+.19f,1.88f},{x,1.44f}},Edge,3);
        d.shape({{x-.11f,1.83f},{x+.12f,1.83f},{x,1.60f}},Recess,4);
    }
    for(int k=0;k<5;++k)d.link({1.59f+.041f*k,1.86f-.145f*k},k%2?.039f:.056f,.092f,Plane,Recess,3);
    d.rect(2.08f,.24f,2.77f,.56f,Edge,3);d.rect(2.11f,.27f,2.74f,.52f,Recess,4);
    for(int k=0;k<4;++k)d.rect(2.15f+.13f*k,.32f,2.20f+.13f*k,.42f,k==3?Spark:Plane,5);
}
inline void bloodlust(Design& d,float v) {
    // Furnace glow behind a ring of red iron, linked chains and heavy dark teeth.
    Point hub{1.25f+v,1.00f};
    d.disc(hub,1.10f,1.10f,12,Dusk,1);
    d.disc(hub,.99f,.99f,14,Mist,1);
    d.disc(hub,.93f,.93f,16,Bloom,1);
    d.disc(hub,.76f,.76f,16,Pigment,2);
    d.disc(hub,.66f,.66f,16,Shadow,3);
    for(int k=0;k<10;++k) {
        float a=float(k)*std::numbers::pi_v<float>/5.f;
        Point dir{std::cos(a),std::sin(a)},n{-dir.y,dir.x};
        d.shape({hub+dir*.58f+n*.09f,hub+dir*.78f+n*.045f,hub+dir*.83f+n*(-.045f),hub+dir*.58f},Ember,4);
    }
    for(int k=0;k<4;++k) {
        float a=float(k)*std::numbers::pi_v<float>*.5f+.38f;
        Point r{std::cos(a),std::sin(a)},o{-r.y,r.x};
        d.shape({hub+r*.32f,hub+r*.53f+o*.13f,hub+r*.46f+o*.23f},Plane,4);
    }
    d.disc(hub,.29f,.40f,4,Pigment,4);d.disc(hub,.12f,.18f,4,Light,5);
    d.rect(2.12f,.88f,3.98f,.95f,Haze,1);
    d.line({2.18f,.91f},{2.51f,.91f},.018f,Ember,2);
    for(int k=0;k<7;++k){
        float x=2.15f+k*.29f;
        d.rect(x,.66f,x+.042f,.84f,k%3?Plane:Pigment,2);
    }
    for(int k=0;k<8;++k) {
        Point c{2.09f+.25f*k,1.7f-.11f*k};
        d.link(c,.16f,k%2?.049f:.088f,Edge,Recess,3);
    }
    d.rect(2.29f,.17f,3.83f,.54f,Plane,2);d.rect(2.35f,.22f,3.77f,.47f,Recess,3);
    for(int k=0;k<6;++k)d.rect(2.41f+k*.22f,.28f,2.54f+k*.22f,.38f,k%3?Pigment:Ember,4);
    for(int k=0;k<5;++k){
        float x=.06f+k*.84f;
        d.shape({{x-.13f,2},{x+.45f,2},{x+.19f,1.47f-.15f*(k%2)}},Recess,4);
        d.line({x+.44f,1.99f},{x+.19f,1.47f-.15f*(k%2)},.026f,Pigment,5);
    }
}
inline void firework(Design& d,float v) {
    for(int k=0;k<4;++k){
        float x=k+.18f;
        d.line({x,.13f},{x+.43f,.51f},.026f,Plane,2);
        d.line({x+.43f,.51f},{x+.73f,.51f},.023f,Plane,2);
    }
    auto plate=[&](float x,float y,float w,float h) {
        d.rect(x,y,x+w,y+h,Haze,1); d.rect(x+.047f,y+.045f,x+w-.047f,y+h-.045f,Plane,2);
        d.rect(x+.10f,y+.10f,x+w-.10f,y+h-.10f,Shadow,3);
        d.rect(x+.04f,y+h-.085f,x+w-.04f,y+h-.033f,Light,4);
        d.rect(x+.13f,y+.13f,x+.155f,y+h-.14f,Edge,4);
        for(int k=0;k<3;++k) {
            float px=x+.20f+k*.105f;
            d.rect(px,y+h-.24f,px+.067f,y+h-.19f,k==0?Light:Edge,4);
        }
        d.line({x+w-.40f,y+.14f},{x+w-.16f,y+.31f},.027f,Edge,4);
    };
    plate(-.22f,1.12f,1.43f,1.07f);plate(.41f,-.13f,1.37f,.96f);
    plate(2.63f,1.46f,1.72f,.68f);plate(3.47f,.03f,.73f,.66f);
    Point gear{2.33f+v,.85f};
    d.disc(gear,.39f,.39f,12,Plane,2);
    for(int k=0;k<10;++k){
        float a=float(k)*std::numbers::pi_v<float>/5;Point p{std::cos(a),std::sin(a)},n{-p.y,p.x};
        d.shape({gear+p*.33f+n*.062f,gear+p*.45f+n*.040f,gear+p*.45f+n*(-.041f),gear+p*.33f+n*(-.064f)},Edge,3);
    }
    d.link(gear,.30f,.30f,Edge,Recess,3);d.disc(gear,.115f,.115f,8,Light,5);
    for(int k=0;k<6;++k) {
        float x=.10f+.66f*k,y=1.16f+.18f*(k%3);
        d.line({x,y},{x,y-.39f},.016f,Haze,2);
        d.rect(x-.027f,y-.40f,x+.027f,y-.35f,Light,4);
    }
    for(int k=0;k<4;++k)d.rect(.66f+.18f*k,.20f,.75f+.18f*k,.26f,Edge,4);
}
inline Sheet make(int family,int edition) {
    Design d;
    float variation=(edition%5)*.045f;
    // A shallow wash leaves room for the brighter surface and fine foreground marks.
    if(family!=1) {
        for(int i=0;i<8;++i)
            d.rect(0,.10f*i,4,.10f*(i+1),static_cast<Tone>(WashLast-i),1);
    }
    switch(family) {
        case 0: amethyst(d,variation); break;
        case 1: acu(d,variation); break;
        case 2: thinkingSpace(d,variation); break;
        case 3: griefRavine(d,variation); break;
        case 4: bloodlust(d,variation); break;
        case 5: firework(d,variation); break;
        case 6: cosmos(d,variation); break;
        case 7: limboRoom(d,variation); break;
        case 8: hellVault(d,variation,false); break;
        case 9: hellVault(d,variation,true); break;
    }
    return std::move(d.tiles);
}
inline Sheet const& sheetFor(int index) {
    struct Cached { std::once_flag once; Sheet sheet; };
    static std::array<Cached,winter::world::routePaletteCount> cache;
    auto& entry=cache[index];
    std::call_once(entry.once,[&]{if(index<winter::world::firstMedieval)entry.sheet=make(index/10,index%10);
        else if(winter::world::medievalPalette(index))entry.sheet=facade(index-winter::world::firstMedieval);
        else {
            Design d;
            switch(index-winter::world::firstShowcase){
                case 0: mechanical(d); break;
                case 1: spectrum(d); break;
                case 2: blizzardStorm(d); break;
            }
            entry.sheet=std::move(d.tiles);
        }});
    return entry.sheet;
}
inline Sheet const& compactFacade(unsigned site) {
    struct Cached {std::once_flag once; Sheet sheet;};
    static std::array<Cached,winter::medieval::locations.size()> cache;
    auto& e=cache[site];
    std::call_once(e.once,[&]{e.sheet=facade(site,.5f);});
    return e.sheet;
}
template<class Emit>
void paint(int index,int64_t col,int64_t row,Emit emit) {
    auto wrap=[](int64_t n,int size){return int((n%size+size)%size);};
    for(auto const& p:sheetFor(index)[4*wrap(row,2)+wrap(col+(index<100?index%10/2:0),4)])
        emit(p.points,p.tone,p.layer);
}
}
