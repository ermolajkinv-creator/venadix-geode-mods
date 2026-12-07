#pragma once
#include "engraving.hpp"
#include "preset-ids.hpp"
#include <algorithm>
#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace winter::world {
enum class Tool { Route, Caverns, Skyline, Relics, Weather, Waymarks };
inline constexpr std::array titles{"Level Maker","Cave Painter","Skyline","Relic Builder","Weather","Waymarks"};
inline constexpr int chunkWidth=32, lastChunk=999;
enum class Ink { Face, Rim, Light, Accent };
enum class GroupRole { None, Target, Member };
struct Piece {
    int id;
    float x,y,scaleX,scaleY,angle;
    int z;
    unsigned palette;
    Ink ink;
    GroupRole link=GroupRole::None;
    bool operator==(Piece const&) const = default;
};
enum class Layout { Classic, Mixed, GoldenBrown, RicochetLove, WavePassage, OrbRuns };
inline constexpr std::array layoutNames{"Classic", "Mixed", "Golden Brown", "Ricochet Love", "Wave passage", "Orb runs"};
inline constexpr int cubePortal=12, wavePortal=660, normalGravityPortal=10, stopDashBlock=1829;
inline constexpr int yellowOrb=36, pinkOrb=141, redOrb=1333, blackOrb=1330, blueOrb=84, greenOrb=1022;
inline constexpr int dashOrb=1704, gravityDashOrb=1751, spiderOrb=3004, toggleOrb=1594;
struct OrbSwatch { int id; unsigned rgb; };
inline constexpr std::array orbSwatches{
    OrbSwatch{yellowOrb,0xffdd52}, OrbSwatch{pinkOrb,0xff6fae}, OrbSwatch{redOrb,0xff524b},
    OrbSwatch{blackOrb,0x353544}, OrbSwatch{blueOrb,0x69d7ff}, OrbSwatch{greenOrb,0x73fa69},
    OrbSwatch{dashOrb,0x30ef89}, OrbSwatch{gravityDashOrb,0xf788ed}, OrbSwatch{spiderOrb,0xaf69ff},
    OrbSwatch{toggleOrb,0xffefcb}
};
constexpr unsigned orbColor(int id) {
    for(auto swatch:orbSwatches) if(swatch.id==id) return swatch.rgb;
    return 0;
}
constexpr bool modePortal(int id) { return id==cubePortal || id==wavePortal; }
constexpr bool jumpOrb(int id) { return orbColor(id)!=0; }
constexpr bool gameplayPiece(Piece const& p) {
    return p.id==1 || p.id==8 || jumpOrb(p.id) || modePortal(p.id) || p.id==normalGravityPortal ||
           p.id==stopDashBlock || p.link!=GroupRole::None;
}
inline std::string gameplayProperties(Piece const& piece,int group) {
    std::string fields;
    if(jumpOrb(piece.id)) fields=",11,1,36,1";
    if(piece.id==toggleOrb) fields+=",56,0";
    if(piece.link!=GroupRole::None) {
        fields+=piece.link==GroupRole::Target?",51,":",57,";
        fields+=std::to_string(group);
    }
    return fields;
}

struct Options {
    uint32_t seed=12345;
    int first=0, count=2, difficulty=1;
    int palette=-1; // Biomes, 100 world presets, then 11 medieval settings.
    Layout layout=Layout::Classic;
    bool bare=false;
};

inline uint32_t mix(uint32_t x) {
    x ^= x>>16; x *= 0x7feb352du;
    x ^= x>>15; x *= 0x846ca68bu;
    return x ^ (x>>16);
}
inline uint32_t sample(uint32_t seed,int position,uint32_t stream) {
    return mix(seed ^ mix(uint32_t(position)+0x9e3779b9u*stream));
}
// Fixed-point smooth value noise. Every request samples an absolute world coordinate.
inline int noise(uint32_t seed,int x,int period,unsigned stream) {
    x=std::max(0,x);
    int segment=x/period;
    int u=(x%period)*256/period;
    int smooth=u*u*(768-2*u)/65536;
    int a=sample(seed,segment,stream)%256, b=sample(seed,segment+1,stream)%256;
    return (a*(256-smooth)+b*smooth)/256;
}
inline unsigned biome(uint32_t seed,int x) {
    return std::min(4,noise(seed,x,84,3)/52);
}
inline int height(uint32_t seed,int x) {
    int shelf=std::max(0,x)/6;
    auto raw=[&](int i) {
        i=std::max(0,i);
        constexpr int amplitude[]{2,4,6,3,5};
        int hill=(2*noise(seed,i,8,1)+noise(seed,i,5,2))*amplitude[biome(seed,i*6)]/765;
        return std::min(i,hill);
    };
    // Bound the gradient near climate transitions to one rise per six blocks.
    int h=raw(shelf);
    for(int d=1;d<h;++d) h=std::min({h, d+raw(shelf-d), d+raw(shelf+d)});
    return h;
}
inline int rockDensity(uint32_t seed,int x,int row) {
    int band=row/3, u=(row%3)*256/3;
    int a=noise(seed,x,7,41+band), b=noise(seed,x,7,42+band);
    return (a*(256-u)+b*u)/256;
}
inline unsigned palette(Options const& o,int x) {
    constexpr std::array series{1u,7u,0u,6u,9u};
    return o.palette>=0 ? unsigned(o.palette) :
        series[biome(o.seed,x)]*10+unsigned(noise(o.seed,x,42,4)/26);
}
inline bool spike(Options const& o,int x) {
    if (!o.difficulty || x<12) return false;
    int cell=x/12;
    if (x%12!=3+int(sample(o.seed,cell,6)%6)) return false;
    if (o.difficulty==1 && sample(o.seed,cell,7)%3) return false;
    int y=height(o.seed,x);
    return height(o.seed,x-3)==y && height(o.seed,x+3)==y;
}

inline Layout layoutForChunk(Options const& options,int chunk) {
    if(options.layout!=Layout::Mixed) return options.layout;
    // Each aligned set of four contains both cube references, one wave and one
    // orb exercise. Each station is chosen by absolute chunk, across Place calls.
    int waveSlot=int(sample(options.seed,0,85)%4);
    int slot=(chunk%4-waveSlot+4)%4;
    if(slot==0) return Layout::WavePassage;
    if(slot==2) return Layout::OrbRuns;
    bool reverse=(sample(options.seed,chunk/4,80)&1)!=0;
    return (slot==1)!=reverse ? Layout::GoldenBrown : Layout::RicochetLove;
}

struct RouteColumn {
    int floor=0, ceiling=0;
    float offset=0;
    bool platform=true, pier=false, overheadSpike=false, floorSpike=false;
    int orb=0, portal=0;
    float orbOffset=0, orbHeight=2.f;
};

inline RouteColumn stairColumn(uint32_t seed,int chunk,int col,int difficulty) {
    // The sample descends one tile per detached pier, with 2.5 tiles between centers.
    // Vary the approach, number of landings and spacing while retaining that cadence.
    auto r=sample(seed,chunk,83);
    int piers=3+int(r%3), first=14+int((r>>4)%4);
    int spacingInHalves=4+int((r>>7)%2);
    int lastHalf=first*2+(piers-1)*spacingInHalves;
    RouteColumn p;
    if(col<first) {
        int run=3+int((r>>10)%2);
        p.floor=std::max(0,piers-1-(first-col+run-1)/run);
    } else if(col<=lastHalf/2) {
        p.platform=false;
        for(int i=0;i<piers;++i) {
            int half=first*2+i*spacingInHalves;
            if(half/2!=col)continue;
            p.platform=true;p.pier=true;p.floor=piers-1-i;p.offset=.5f*(half%2);
            break;
        }
    }
    // A low pink ring sits between the first two descending piers. It shares the
    // opening's height and spacing and never replaces either landing surface.
    if(difficulty>0 && col==first+1) {
        p.orb=pinkOrb;
        p.orbOffset=spacingInHalves*.25f-1.f;
        p.orbHeight=piers+.35f;
    }
    // Leave room to land after the last pier and before the chunk boundary.
    p.floorSpike=difficulty && col==28 && (difficulty==2 || ((r>>15)%3)==0);
    return p;
}

inline RouteColumn corridorColumn(uint32_t seed,int chunk,int col,int difficulty) {
    // Ricochet Love alternates runs of downward-facing spikes with open transition
    // space and rings. Build two rooms around a jump, with clear takeoff and landing.
    auto r=sample(seed,chunk,84);
    int entrance=4+int(r%3), opening=entrance+6+int((r>>3)%3);
    int nextRoom=opening+5+int((r>>7)%2), exit=nextRoom+4+int((r>>11)%3);
    bool first=col>=entrance && col<opening;
    bool second=col>=nextRoom && col<exit;
    RouteColumn p;
    p.floor=int(col>=entrance-1 && col<=exit);
    if(first || second) {
        p.ceiling=p.floor+6+int((r>>(first?13:15))%2);
        p.overheadSpike=difficulty>0 && (difficulty==2 || (col-entrance)%2==0);
    }
    if(difficulty>0) {
        int jump=opening+2;
        p.platform=col!=jump && (difficulty!=2 || col!=jump+1);
        if(col==jump) p.orb=yellowOrb;
        p.floorSpike=col==28 && difficulty==2;
    }
    return p;
}

inline RouteColumn waveColumn(uint32_t seed,int chunk,int col,int difficulty) {
    // All coordinates are tile centers. Keep a wide mouth on both ends, then give
    // the returning cube a flat runway before its takeoff. The orb and landing
    // are laid out from the same gap bounds so rerolling cannot split the jump.
    auto r=sample(seed,chunk,86);
    int enter=2+int(r%2), leave=17+int((r>>2)%2);
    int roof=8+int((r>>4)%2);
    int ramp=2+int((r>>6)%2);
    RouteColumn p;
    if(col>=enter-1 && col<=leave+1) {
        int depth=std::max(0,std::min(col-enter-2,leave-2-col))/ramp;
        depth=std::min(depth,difficulty==0?1:2);
        p.floor=depth;
        p.ceiling=roof-depth;
        if(col==enter) p.portal=wavePortal;
        if(col==leave) p.portal=cubePortal;
    }
    int firstGap=leave+8+int((r>>8)%2);
    int gapWidth=2+(difficulty==2);
    if(col>=firstGap && col<firstGap+gapWidth) {
        p.platform=difficulty==0;
        if(col==firstGap) {
            p.orb=yellowOrb;
            p.orbOffset=(gapWidth-1)*.5f;
            p.orbHeight=2.15f;
        }
    }
    return p;
}

enum class Exercise { BoostDrop, Gravity, Spider, Dash, GravityDash, Gate };
inline Exercise exerciseForChunk(Options const& options,int chunk) {
    std::array order{Exercise::BoostDrop, Exercise::Gravity, Exercise::Spider,
                     Exercise::Dash, Exercise::GravityDash, Exercise::Gate};
    // The seed fixes the order across separately generated chunk ranges.
    for (int i=int(order.size())-1; i>0; --i) {
        auto other=sample(options.seed,i,88)%(i+1);
        std::swap(order[i],order[other]);
    }
    int station=options.layout==Layout::Mixed?chunk/4:chunk;
    return order[station%order.size()];
}

inline RouteColumn orbColumn(std::vector<Piece>& out,Options const& options,int x,unsigned palette) {
    const int chunk=x/chunkWidth, col=x%chunkWidth;
    auto r=sample(options.seed,chunk,89);
    int start=6+int(r%3), t=col-start, roof=5+int((r>>4)%2);
    auto exercise=exerciseForChunk(options,chunk);
    RouteColumn p;
    auto add=[&](int id,float y,float scaleY=1.f,GroupRole link=GroupRole::None) {
        out.push_back({id,float(x),y,1,scaleY,0,3,palette,Ink::Light,link});
    };
    auto covered=[&]{ if(t>=-3 && t<=14)p.ceiling=roof; };
    auto resetGravity=[&]{ if(t==12)p.portal=normalGravityPortal; };
    switch(exercise) {
    case Exercise::BoostDrop:
        if(t==0) p.orb=redOrb;
        if(t>=1 && t<=3) p.platform=options.difficulty==0;
        if(t>=4 && t<=9) p.floor=2;
        if(t==10) {p.orb=blackOrb;p.orbHeight=3.25f;}
        break;
    case Exercise::Gravity:
    case Exercise::Spider:
        covered(); resetGravity();
        if(t==0)p.orb=exercise==Exercise::Spider?spiderOrb:blueOrb;
        if(t==7) {
            p.orb=exercise==Exercise::Spider?spiderOrb:greenOrb;
            p.orbHeight=roof-1.6f;
        }
        break;
    case Exercise::Dash:
    case Exercise::GravityDash:
        if(exercise==Exercise::GravityDash) {covered();resetGravity();}
        if(t==0)p.orb=exercise==Exercise::Dash?dashOrb:gravityDashOrb;
        if(t>=1 && t<=5)p.platform=options.difficulty==0;
        // The S block stops a held dash above the landing, before gravity resets.
        if(t==7) add(stopDashBlock,2.25f,4.f);
        break;
    case Exercise::Gate:
        if(t==0)p.orb=toggleOrb;
        if(t==6) {
            // Gate blocks start active. The orb switches only this gate off.
            int lowest=options.difficulty==0?2:1;
            for(int y=lowest;y<=3;++y)add(1,float(y),1,GroupRole::Member);
        }
        break;
    }
    return p;
}

template<class Stroke,class Dot>
inline void routeEmblem(unsigned palette,bool mirror,Stroke stroke,Dot dot) {
    if(medievalPalette(palette)) medieval::engrave(palette-100,true,mirror,stroke,dot);
    else if(palette<firstMedieval) engrave(palette,true,mirror,stroke,dot);
}

inline void referenceRoute(std::vector<Piece>& out,Options const& options,int x,unsigned palette) {
    int chunk=x/chunkWidth, col=x%chunkWidth;
    auto shape=layoutForChunk(options,chunk);
    RouteColumn p;
    switch(shape) {
        case Layout::GoldenBrown: p=stairColumn(options.seed,chunk,col,options.difficulty); break;
        case Layout::RicochetLove: p=corridorColumn(options.seed,chunk,col,options.difficulty); break;
        case Layout::OrbRuns: p=orbColumn(out,options,x,palette); break;
        case Layout::WavePassage: p=waveColumn(options.seed,chunk,col,options.difficulty); break;
        default: return;
    }
    auto put=[&](int id,float localX,float y,float w,float h,float angle,int z,Ink ink,GroupRole link=GroupRole::None){
        out.push_back({id,float(x)+p.offset+localX,y,w,h,angle,z,palette,ink,link});
    };
    if(p.ceiling) put(1,0,float(p.ceiling),1,1,0,1,Ink::Face);
    if(p.overheadSpike) put(8,0,float(p.ceiling-1),1,1,180,3,Ink::Light);
    if(p.portal) put(p.portal,0,(p.floor+p.ceiling)*.5f,1,(p.ceiling-p.floor)/2.f,0,3,Ink::Light);
    if(p.orb) {
        auto link=p.orb==toggleOrb ? GroupRole::Target:GroupRole::None;
        put(p.orb,p.orbOffset,p.floor+p.orbHeight,1,1,0,3,Ink::Light,link);
    }
    if(!p.platform) return;
    put(1,0,float(p.floor),1,1,0,1,Ink::Rim);
    if(p.floorSpike) put(8,0,p.floor+1.f,1,1,0,3,Ink::Light);
    if(options.bare) return;
    if(p.floor>0) put(3638,0,(p.floor-1)*.5f,1,float(p.floor),0,-2,Ink::Face);
    put(3638,0,p.floor+.41f,.98f,.12f,0,2,Ink::Accent);
    if(p.pier || col%6==2) {
        routeEmblem(palette,false,
            [&](float a,float b,float c,float d,float width,int ink){
                float u=c-a,v=d-b;
                put(3638,(a+c)*.5f,p.floor+(b+d)*.5f,std::hypot(u,v),width,
                    -std::atan2(v,u)*180.f/std::numbers::pi_v<float>,3,ink?Ink::Rim:Ink::Accent);
            },
            [&](float a,float b,float size,int ink){put(1764,a,p.floor+b,size,size,0,3,ink?Ink::Rim:Ink::Light);});
    }
}
// Output is in block units. Scenery uses ordinary non-solid decoration objects.
// Each chunk owns the objects whose origin is inside it, including its boundary tiles.
inline std::vector<Piece> generate(Tool tool,Options const& o) {
    std::vector<Piece> out;
    if(o.first<0 || o.first>lastChunk || o.count<1 || o.count>8 ||
       o.first+o.count>lastChunk+1 || o.difficulty<0 || o.difficulty>2 ||
       o.palette< -1 || o.palette>=(tool==Tool::Route?routePaletteCount:firstMedieval)) return out;
    if(tool==Tool::Route && static_cast<unsigned>(o.layout)>=layoutNames.size()) return out;
    for(int x=o.first*chunkWidth;x<(o.first+o.count)*chunkWidth;++x) {
        unsigned style=palette(o,x);
        if(tool==Tool::Route && o.layout!=Layout::Classic) { referenceRoute(out,o,x,style); continue; }
        float surface=float(height(o.seed,x));
        auto put=[&](int id,float dx,float y,float sx,float sy,float angle,int z,Ink ink) {
            out.push_back({id,float(x)+dx,y,sx,sy,angle,z,style,ink});
        };
        auto random=sample(o.seed,x,10);
        switch(tool) {
        case Tool::Route:
            put(1,0,surface,1,1,0,1,Ink::Rim);
            if(!o.bare) put(3638,0,surface+.05f,.75f,.15f,0,2,Ink::Accent);
            if(x%6==0)
                for(int y=0;y<int(surface);++y) put(1,0,float(y),1,1,0,1,Ink::Face);
            if(!o.bare && x%8==4) {
                routeEmblem(style, (x/8)%2,
                    [&](float ax,float ay,float bx,float by,float width,int ink) {
                        auto dx=bx-ax, dy=by-ay;
                        put(3638,(ax+bx)*.5f,surface+(ay+by)*.5f,std::hypot(dx,dy),width,
                            -std::atan2(dy,dx)*180.f/std::numbers::pi_v<float>,3,ink?Ink::Rim:Ink::Accent);
                    },
                    [&](float dx,float dy,float size,int ink) {
                        put(1764,dx,surface+dy,size,size,0,3,ink?Ink::Rim:Ink::Light);
                    });
                auto region=biome(o.seed,x);
                if(region==2 || region==4) put(1764,.25f,surface+.75f,.30f,.58f,18,-2,Ink::Light);
                else put(3638,0,surface-.30f,.45f,.13f,float(int(region)*12),2,Ink::Rim);
            }
            if(spike(o,x)) put(8,0,surface+1,1,1,0,3,Ink::Light);
            break;
        case Tool::Caverns: {
            // Sample absolute columns of a two-dimensional density field. Empty cells
            // form openings; exposed cells above them can carry stalactites.
            for(int row=0; row<6; ++row) {
                if(rockDensity(o.seed,x,row)<120) continue;
                float y=surface+row+.7f;
                put(3638,0,y,1.04f,1.04f,0,-6,Ink::Face);
                if(row==0 || rockDensity(o.seed,x,row-1)<120) {
                    put(3638,0,y-.42f,1.04f,.14f,0,-5,Ink::Rim);
                    if(random%4==0) put(1764,.2f,y-.60f,.25f,.53f,20,-4,Ink::Light);
                }
            }
            break;
        }
        case Tool::Skyline: {
            for(int band=0;band<2;++band) {
                float hill=3.f+float(noise(o.seed,x,19+band*14,22+band))/(band?55:33);
                put(3638,0,hill*.5f,1.08f,hill,0,-12+band,band?Ink::Face:Ink::Rim);
            }
            if(x%9==0) put(1764,0,9.f+float(random%5),.30f,.30f,0,-13,Ink::Accent);
            break;
        }
        case Tool::Relics: {
            int cell=x/12, offset=x%12;
            int width=4+sample(o.seed,cell,30)%4;
            int start=2+int(sample(o.seed,cell,31)%2);
            int foot=height(o.seed,cell*12+start);
            float top=foot+3.f+float(sample(o.seed,cell,32)%3);
            if(offset==start || offset==start+width) {
                put(3638,0,(top+foot)*.5f,.52f,top-foot,0,-3,Ink::Rim);
                put(1764,0,top+.3f,.62f,.62f,45,-2,Ink::Accent);
            }
            if(offset>=start && offset<=start+width)
                put(3638,0,top,1.04f,.35f,0,-2,Ink::Face);
            break;
        }
        case Tool::Weather: {
            int climate=biome(o.seed,x);
            float altitude=surface+2+float(random%700)/100;
            if(climate<2) put(3638,0,altitude,.06f,.54f,-21,-7,Ink::Accent);
            else if(climate<4) put(1764,0,altitude,.16f,.16f,float(random%90),-7,Ink::Light);
            else put(3638,0,altitude,.10f,.26f,24,-7,Ink::Rim);
            break;
        }
        case Tool::Waymarks: {
            // Gold cap at each chunk entrance; ticks encode its low five index bits.
            if(x%chunkWidth==0 || x%chunkWidth==16) {
                bool major=x%chunkWidth==0;
                float high=major?2.3f:1.3f;
                put(3638,0,surface+high*.5f,.12f,high,0,-2,Ink::Rim);
                put(1764,0,surface+high,.38f,.38f,45,-1,Ink::Light);
                if(major) for(int bit=0;bit<5;++bit) {
                    bool set=((x/chunkWidth)>>bit)&1;
                    put(3638,.24f,surface+.56f+.26f*bit,set?.42f:.15f,.08f,0,-1,set?Ink::Light:Ink::Face);
                }
            }
            break;
        }
        }
    }
    return out;
}
}
