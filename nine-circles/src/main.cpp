#include "classic.hpp"
#include "motifs.hpp"
#include "slope-ribbons.hpp"
#include "hill-fill.hpp"
#include "sequence.hpp"
#include "trigger-record.hpp"
#include <Geode/Geode.hpp>
#include "../../editor-layout/editor-menu.hpp"
#include <Geode/modify/EditorUI.hpp>
#include <Geode/ui/ColorPickPopup.hpp>
#include <Geode/ui/Notification.hpp>
#include <bitset>
#include <map>
#include <set>
#include <unordered_set>

using namespace geode::prelude;

namespace {
constexpr int backingOrder=870, bandOrder=871, fillOffset=-10;
constexpr int legacyOutlineOrder=backingOrder+fillOffset-1, outlineOrder=legacyOutlineOrder-1;
constexpr int square=3638, wedge=693, tooth=3628;
using circles::Point;
using circles::Face;
using circles::Size;
using circles::Style;

Size sprite(int id) {
    auto name=ObjectToolbox::sharedState()->intKeyToFrame(id);
    auto* frame=name?CCSpriteFrameCache::sharedSpriteFrameCache()->spriteFrameByName(name):nullptr;
    if (!frame) return {0,0};
    auto size=frame->getOriginalSize();
    return {size.width,size.height};
}

int maskID(GameObject* obj) {
    if(circles::isLightFace(obj->m_objectID))return obj->m_objectID==circles::blockFace?square:wedge;
    if(obj->m_objectType==GameObjectType::Solid)return square;
    if(obj->m_objectType==GameObjectType::Slope)return wedge;
    if(obj->m_objectType==GameObjectType::Hazard) {
        switch(obj->m_objectID) {
            case 8: case 39: case 103: case 392: case 216: case 217: case 218:
            case 458: case 177: case 178: case 179: return tooth;
        }
    }
    return 0;
}

Size dimensions(GameObject* obj,int mask) {
    auto size=obj->getContentSize();
    Size native{size.width,size.height};
    if(circles::isLightFace(obj->m_objectID))native=sprite(obj->m_objectID);
    else if(mask==wedge)native={obj->m_width,obj->m_height};
    if(obj->m_objectID==1)native={30,30};
    if(mask==tooth) {
        native=sprite(obj->m_objectID);
        if(obj->m_objectID>=177 && obj->m_objectID<=179)native.width*=.68f;
    }
    return {native.width*std::abs(obj->m_scaleX),native.height*std::abs(obj->m_scaleY)};
}

std::optional<Point> filePoint(GameObject* obj,LevelEditorLayer* ed) {
    auto data=obj->getSaveString(ed);
    std::string_view record(data.c_str(),data.size());
    if(record.ends_with(';'))record.remove_suffix(1);
    auto fields=geode::utils::string::split(record,",");
    if(fields.size()<2)return {};
    Point p{};
    for(size_t i=0;i+1<fields.size();i+=2) {
        if(fields[i]!="2" && fields[i]!="3")continue;
        auto value=geode::utils::numFromString<float>(fields[i+1]);
        if(!value || !std::isfinite(value.unwrap()))return {};
        (fields[i]=="2"?p.x:p.y)=value.unwrap();
    }
    return p;
}

struct Source {
    int mask,layer,layer2;
    Face face;
    std::string groups;
    bool paint=true,interior=false,addOutline=true;

    void includeIn(circles::Bounds& bounds) const {
        bounds.include(face.point(-.5f,-.5f));
        bounds.include(face.point(.5f,-.5f));
        bounds.include(face.point(mask==tooth?0.f:.5f,.5f));
        if(mask==square)bounds.include(face.point(-.5f,.5f));
    }
};

std::string memberships(GameObject* obj,int omit=0) {
    std::set<int> ids;
    for(int i=0;i<obj->m_groupCount;++i)if(obj->getGroupID(i)!=omit)ids.insert(obj->getGroupID(i));
    return fmt::format("{}",fmt::join(ids,"."));
}

using Surface=std::tuple<int,int,std::string>;
Surface surface(Source const& s) {return {s.layer,s.layer2,s.groups};}

auto markerKey(Source const& s) {
    // The same square or triangle can be represented by several rotations/flips.
    // Match its vertices in saved level coordinates, including old 1.2 backings.
    std::array<std::pair<long long,long long>,4> vertices{};
    size_t count=0;
    auto vertex=[&](float u,float v) {
        auto p=s.face.point(u,v);
        vertices[count++]={std::llround(p.x*10.),std::llround(p.y*10.)};
    };
    vertex(-.5f,-.5f);vertex(.5f,-.5f);vertex(s.mask==tooth?0.f:.5f,.5f);
    if(s.mask==square)vertex(-.5f,.5f);
    std::sort(vertices.begin(),vertices.begin()+count);
    return std::tuple{surface(s),s.mask,vertices};
}

// Saved object positions and scales are decimal. Match nearby vertices rather
// than requiring the enlarged tip of a slope to round to the same tenth twice.
class EdgeIndex {
    using Key=std::tuple<int,int,int,int,int,int>;
    struct Shape {geometry::Polygon hull; std::string groups; GameObject* object;};
    std::multimap<Key,Shape> shapes;
    static int cell(float coordinate) {return int(std::floor(coordinate/4.f));}
public:
    void add(Source const& s,GameObject* o) {
        auto p=s.face.center;
        shapes.emplace(Key{s.layer,s.layer2,s.mask,o->m_zOrder,cell(p.x),cell(p.y)},
            Shape{circles::modern::outline(s.face,s.mask==tooth),s.groups,o});
    }
    bool empty() const {return shapes.empty();}
    GameObject* find(Source const& s,Face const& face,int spriteID,int order) const {
        if(shapes.empty())return nullptr;
        constexpr float tolerance=.15f;
        auto p=face.center;
        auto hull=circles::modern::outline(face,spriteID==tooth);
        for(int x=cell(p.x-tolerance);x<=cell(p.x+tolerance);++x)
        for(int y=cell(p.y-tolerance);y<=cell(p.y+tolerance);++y) {
            auto [it,end]=shapes.equal_range({s.layer,s.layer2,spriteID,order,x,y});
            for(;it!=end;++it) {
                auto const& saved=it->second;
                if(!std::all_of(hull.begin(),hull.end(),[&](Point a) {
                    return std::any_of(saved.hull.begin(),saved.hull.end(),[&](Point b){return std::hypot(a.x-b.x,a.y-b.y)<=tolerance;});
                }))continue;
                if(saved.groups==s.groups)return saved.object;
                // New rims inherit one extra Alpha group. Its opacity and its
                // trigger may be edited later without invalidating this match.
                if(order==outlineOrder)for(int i=0;i<saved.object->m_groupCount;++i)
                    if(memberships(saved.object,saved.object->getGroupID(i))==s.groups)return saved.object;
            }
        }
        return nullptr;
    }
};

double colorHue(circles::RGB color) {
    int high=std::max({color.r,color.g,color.b});
    int range=high-std::min({color.r,color.g,color.b});
    double hue=0.;
    if(range) {
        if(high==color.r)hue=double(color.g-color.b)/range;
        else if(high==color.g)hue=2.+double(color.b-color.r)/range;
        else hue=4.+double(color.r-color.g)/range;
    }
    return std::remainder(hue*60.,360.);
}

std::string outlineTint(circles::RGB color) {
    int high=std::max({color.r,color.g,color.b});
    int range=high-std::min({color.r,color.g,color.b});
    // Built-in White plus additive HSV keeps the rim visible between pulses.
    return fmt::format("{:.3f}a{:.5f}a{:.5f}a1a1",colorHue(color),
        high?.72*range/high:0.,std::max(.90,high/255.)-1.);
}

struct Plan {
    std::vector<Source> sources;
    circles::Bounds bounds;
    circles::Circuit circuit{};
    bool outlineOnly=false;
    int alphaGroup=0;
    EdgeIndex legacyRails;
    std::set<GameObject*> replaced;
    LevelEditorLayer* editor=nullptr; // read, draw and paste run in one editor callback.
    std::vector<std::string> records;

    std::string read(LevelEditorLayer* ed,CCArray* selection,circles::hills::Fill fill=circles::hills::Fill::Hills,Style style=Style::Classic) {
        editor=ed;
        auto* world=ed->getAllObjects();
        if(!world || !selection || !selection->count())return "Select blocks, slopes, spikes or Nine Circles pieces.";
        using Key=decltype(markerKey(std::declval<Source const&>()));
        std::set<Key> marked,selected;
        EdgeIndex outlined;
        std::map<GameObject*,Source> backings;
        std::unordered_set<GameObject*> live;
        std::bitset<1000> used;
        auto reserve=[&](int id){if(id>0 && id<1000)used.set(id);};
        for(auto* o:CCArrayExt<GameObject*>(world)) {
            if(!o)continue;
            live.insert(o);
            if(o->m_baseColor)reserve(o->m_baseColor->getColorMode());
            if(o->m_detailColor)reserve(o->m_detailColor->getColorMode());
            if(o->m_objectID==899)reserve(o->m_targetColor);
            if(auto* e=typeinfo_cast<EffectGameObject*>(o)) {
                reserve(e->m_copyColorID);
                if(o->m_objectID==1006 && e->m_pulseTargetType==0)reserve(e->m_targetGroupID);
            }
            if(o->getObjectZLayer()!=ZLayer::T3)continue;
            int order=o->m_zOrder,id=o->m_objectID;
            bool rim=order==outlineOrder || order==legacyOutlineOrder;
            bool backing=order==backingOrder || order==backingOrder+fillOffset;
            bool rail=(id==circles::modern::glowSprite && (order==bandOrder+2 || order==bandOrder+fillOffset+2)) ||
                      (id==square && (order==bandOrder+3 || order==bandOrder+fillOffset+3));
            if(!rail && (!(rim || backing) || (id!=square && id!=wedge && id!=tooth)))continue;
            auto native=sprite(id);
            auto p=filePoint(o,ed);
            Size size{native.width*std::abs(o->m_scaleX),native.height*std::abs(o->m_scaleY)};
            if(!p || size.width<.02f || size.height<.02f)continue;
            int shape=(rail || id==square)?circles::blockFace:circles::slopeFace(size);
            Source saved{id,o->m_editorLayer,o->m_editorLayer2,
                {shape,*p,size,o->getRotation(),o->isFlipX(),o->isFlipY()},memberships(o),false,order==backingOrder+fillOffset};
            if(rim)outlined.add(saved,o);
            else if(rail)legacyRails.add(saved,o);
            else {
                marked.insert(markerKey(saved));
                backings.emplace(o,std::move(saved));
            }
        }
        bool covered=false;
        std::vector<GameObject*> targets;
        std::vector<Source> selectedBackings;
        for(auto* o:CCArrayExt<GameObject*>(selection)) {
            if(!o || !live.erase(o))continue;
            if(auto it=backings.find(o);it!=backings.end()) {
                selectedBackings.push_back(it->second);
                continue;
            }
            if(circles::isLightFace(o->m_objectID) && o->getObjectZLayer()==ZLayer::T3 && (o->m_zOrder==bandOrder || o->m_zOrder==bandOrder+fillOffset)) {
                covered=true;
                continue;
            }
            if(maskID(o))targets.push_back(o);
        }
        // A hand-placed Light 04 may sit directly on its matching collision block.
        // Prefer the explicit face, even if its width was stretched in the editor.
        std::stable_partition(targets.begin(),targets.end(),[](GameObject* o){return circles::isLightFace(o->m_objectID);});
        for(auto* o:targets) {
            int mask=maskID(o);
            auto size=dimensions(o,mask);
            auto point=filePoint(o,ed);
            if(!point || !std::isfinite(size.width) || !std::isfinite(size.height) ||
               !std::isfinite(o->getRotation()))return "Could not read the selected geometry.";
            if(size.width<.02f || size.height<.02f)continue;
            int id=o->m_objectID;
            if(!circles::isLightFace(id)) {
                if(mask==square)id=circles::blockFace;
                else {
                    Size native{size.width/std::abs(o->m_scaleX),size.height/std::abs(o->m_scaleY)};
                    if(mask==tooth)native.width*=.5f;
                    id=circles::slopeFace(native);
                }
            }
            Source src{mask,o->m_editorLayer,o->m_editorLayer2,{id,*point,size,o->getRotation(),o->isFlipX(),o->isFlipY()},memberships(o)};
            auto key=markerKey(src);
            if(!selected.insert(key).second)continue;
            src.paint=!marked.contains(key);
            src.includeIn(bounds);
            sources.push_back(std::move(src));
        }
        for(auto& s:selectedBackings) {
            if(!selected.insert(markerKey(s)).second)continue;
            s.includeIn(bounds);
            sources.push_back(std::move(s));
        }
        if(sources.empty())return covered?"Already decorated. Undo to change this effect.":"Select blocks, slopes, spikes or Nine Circles pieces.";

        if(fill!=circles::hills::Fill::Outline) {
            std::map<Surface,std::vector<Face>> ramps;
            for(auto const& s:sources)if(s.mask==wedge && !s.interior)ramps[surface(s)].push_back(s.face);
            for(auto const& [layers,faces]:ramps) {
                auto const& [layer,layer2,groups]=layers;
                bool fits=circles::hills::fill(faces,fill,[&](Face f) {
                    Source added{f.id==circles::blockFace?square:wedge,layer,layer2,f,groups,true,true};
                    auto key=markerKey(added);
                    if(!selected.insert(key).second)return true;
                    added.paint=!marked.contains(key);
                    sources.push_back(std::move(added));
                    return selected.size()<=40000;
                });
                if(!fits)return "This hill is too large. Apply the effect in smaller sections.";
            }
        }
        for(auto& s:sources) {
            auto rim=circles::outlineBacking(s.face,s.mask==tooth);
            s.addOutline=!outlined.find(s,rim,s.mask,outlineOrder);
            if(s.addOutline)if(auto* old=outlined.find(s,rim,s.mask,legacyOutlineOrder))replaced.insert(old);
        }
        outlineOnly=std::none_of(sources.begin(),sources.end(),[](Source const& s){return s.paint;});
        std::unordered_set<int> reserved;
        auto group=[&] {
            int id=ed->getNextFreeGroupID(reserved);
            return id>0 && id<=9999 && reserved.insert(id).second?id:0;
        };
        if(outlineOnly && std::none_of(sources.begin(),sources.end(),[](Source const& s){return s.addOutline;}))
            return "Already decorated. Edit the Alpha trigger to change edge opacity.";
        if(!(alphaGroup=group()))return "One free group is needed for the edge Alpha trigger.";
        if(outlineOnly)return {};

        // The level's saved color table includes channels set up by the creator
        // even when no object currently uses them, including copy-color sources.
        if(!ed->m_levelSettings)return "Could not read the level colors.";
        auto settings=ed->m_levelSettings->getSaveString();
        auto header=geode::utils::string::split(std::string(settings.c_str(),settings.size()),",");
        for(size_t k=0;k+1<header.size();k+=2)if(header[k]=="kS38") {
            for(auto& channel:geode::utils::string::split(header[k+1],"|")) {
                auto f=geode::utils::string::split(channel,"_");
                for(size_t j=0;j+1<f.size();j+=2)if(f[j]=="6" || f[j]=="9")
                    reserve(geode::utils::numFromString<int>(f[j+1]).unwrapOr(0));
            }
        }
        int next=999;
        for(int i=0;i<(style==Style::Classic?3:4);++i) {
            while(next>0 && used.test(next))--next;
            if(!next)return style==Style::Classic?"Three free color channels are needed.":"Four free color channels are needed.";
            circuit.channels[i]=next--;
        }
        for(int& id:circuit.phases)if(!(id=group()))return "Six free groups are needed for the pulses and edge Alpha.";
        circuit.runGroup=group();
        return circuit.runGroup?"":"Six free groups are needed for the pulses and edge Alpha.";
    }

    void art(Source const& s,Face const& f,Size spriteSize,int channel,int order,std::string_view hsv={},bool edge=false) {
        auto str=fmt::format("1,{},2,{:.4f},3,{:.4f},6,{:.3f},20,{},61,{},24,{},25,{},21,{},22,{},128,{:.5f},129,{:.5f},64,1,67,1",
            f.id,f.center.x,f.center.y,f.angle,s.layer,s.layer2,int(ZLayer::T3),order+(s.interior && order!=outlineOrder?fillOffset:0),channel,channel,
            f.size.width/spriteSize.width,f.size.height/spriteSize.height);
        if(!hsv.empty())str+=fmt::format(",41,1,42,1,43,{0},44,{0}",hsv);
        if(f.flipX)str+=",4,1";
        if(f.flipY)str+=",5,1";
        if(edge)str+=fmt::format(",57,{}{}",s.groups.empty()?"":s.groups+".",alphaGroup);
        else if(!s.groups.empty())str+=",57,"+s.groups;
        records.push_back(str+";");
    }

    template<class Emit>
    void edgeDetails(Source const& s,geometry::Polygon const& hull,circles::modern::Borders const& border,Emit emit) {
        float depth=std::min({3.8f,s.face.size.width*.12f,s.face.size.height*.12f});
        for(size_t i=0;i<hull.size();++i) {
            auto e=circles::modern::edge(hull[i],hull[(i+1)%hull.size()]);
            border.exposed(e,[&](circles::modern::Span span) {
                auto strip=[&](int id,circles::modern::Span part,float inset,float width,int offset,bool next=false) {
                    if(auto f=circles::modern::rail(hull,e,part,inset,width,id))
                        emit(*f,bandOrder+offset,next);
                };
                strip(circles::modern::glowSprite,span,0,depth,2);
                strip(square,span,0,depth*.23f,3);
                // A short inset contact leaves breathing room along the rim.
                if(span.hi-span.lo>=20 && depth>1.f) {
                    float length=span.hi-span.lo;
                    auto start=span.lo+length*(circles::phaseAt(e.at(span.lo,0))%2?.62f:.17f);
                    strip(square,{start,start+std::min(7.f,length*.20f)},depth*.87f,
                        depth*.23f,3,true);
                }
            });
        }
    }

    std::string draw(circles::RGB color,float step,Style style=Style::Classic) {
        std::map<int,Size> sprites;
        for(int id:{square,wedge,tooth,circles::blockFace,circles::steepFace,circles::shallowFace}) {
            auto sz=sprite(id);
            if(sz.width<=0 || sz.height<=0)return "Missing a native Nine Circles sprite.";
            sprites.emplace(id,sz);
        }
        // All rims go behind both physical backings and generated hill fill.
        // Their overlap closes corners, while opaque backings hide tile seams.
        auto tint=outlineTint(color);
        for(auto const& s:sources)if(s.addOutline) {
            auto rim=circles::outlineBacking(s.face,s.mask==tooth);
            rim.id=s.mask;
            art(s,rim,sprites.at(s.mask),1011,outlineOrder,tint,true);
            if(records.size()>80000)return "This selection makes over 80,000 decorations. Apply in sections.";
        }
        records.push_back(circles::edgeAlphaRecord(alphaGroup,std::max(15.f,bounds.bottom-60.f),sources.front().layer,sources.front().layer2));
        if(outlineOnly && legacyRails.empty())return {};
        std::string starHighlight;
        if(style==Style::Stars) {
            auto size=sprite(circles::motifs::disc);
            if(size.width<=0 || size.height<=0)return "Missing the Star Map planet sprite.";
            sprites.emplace(circles::motifs::disc,size);
            // Star Map uses pale gold guide stars. Keep their value on the pulse
            // channel, and let the chosen color tint the lines and planetary rings.
            starHighlight=fmt::format("{:.3f}a0.34a1a0a0",std::remainder(42.-colorHue(color),360.));
        }
        std::map<Surface,circles::modern::Borders> borders;
        std::vector<circles::classic::Frame> classicFrames;
        std::vector<size_t> ribbonOwner;
        std::map<size_t,circles::modern::SlopeProfile> profiles;
        std::vector<std::optional<circles::motifs::Field>> badges;
        if(style!=Style::Classic) {
            auto glow=sprite(circles::modern::glowSprite);
            if(glow.width<=0 || glow.height<=0)return "Missing the inward glow sprite.";
            sprites.emplace(circles::modern::glowSprite,glow);
            ribbonOwner.resize(sources.size());
            if(style!=Style::Modern)badges.resize(sources.size());
        } else classicFrames.resize(sources.size());

        std::map<Surface,std::vector<size_t>> surfaces;
        for(size_t i=0;i<sources.size();++i)surfaces[surface(sources[i])].push_back(i);
        for(auto const& [surfaceId,indices]:surfaces) {
            std::vector<geometry::Polygon> hulls;
            for(auto i:indices)hulls.push_back(circles::modern::outline(sources[i].face,sources[i].mask==tooth));
            bool upgrade=!legacyRails.empty() && std::any_of(indices.begin(),indices.end(),[&](size_t i) {
                return !sources[i].paint && sources[i].addOutline;
            });
            auto& border=borders[surfaceId];
            if(style!=Style::Classic || upgrade) {
                for(auto const& h:hulls)border.add(h);
                border.finish();
            }
            if(upgrade)for(size_t j=0;j<indices.size();++j) {
                auto const& s=sources[indices[j]];
                if(s.paint || !s.addOutline)continue;
                bool valid=true;
                edgeDetails(s,hulls[j],border,[&](Face f,int order,bool) {
                    int id=f.id;
                    f.id=circles::blockFace; // Glow and rail sprites both occupy rectangles.
                    auto* old=legacyRails.find(s,f,id,order+(s.interior?fillOffset:0));
                    if(!old || !replaced.insert(old).second)return;
                    auto saved=old->getSaveString(editor);
                    auto updated=circles::withEdgeAlpha({saved.c_str(),saved.size()},alphaGroup);
                    if(updated.empty())valid=false;
                    else records.push_back(std::move(updated));
                });
                if(!valid)return "Could not read the existing edge decoration.";
                if(records.size()>80000)return "This selection makes over 80,000 decorations. Apply in sections.";
            }
            if(outlineOnly)continue;
            if(style==Style::Classic) {
                auto frames=circles::classic::frames(hulls);
                for(size_t j=0;j<indices.size();++j)classicFrames[indices[j]]=frames[j];
                continue;
            }
            auto component=circles::modern::components(hulls);
            if(style!=Style::Modern) {
                std::vector<size_t> count(hulls.size());
                for(auto owner:component)++count[owner];
                for(size_t j=0;j<indices.size();++j)if(count[component[j]]==1)
                    badges[indices[j]]=circles::motifs::Field::forSingle(hulls[j]);
            }
            for(size_t j=0;j<indices.size();++j) {
                auto i=indices[j],owner=indices[component[j]];
                ribbonOwner[i]=owner;
                if(sources[i].mask==wedge)profiles[owner].observe(sources[i].face,border);
            }
            for(size_t j=0;j<indices.size();++j) {
                auto profile=profiles.find(ribbonOwner[indices[j]]);
                if(profile!=profiles.end())profile->second.add(hulls[j],border);
            }
        }
        if(outlineOnly)return {};
        for(auto& [owner,profile]:profiles)profile.finish();
        constexpr std::string_view graphite="0a0.75a0.29a0a0", soft="0a0.78a0.70a0a0";
        for(size_t i=0;i<sources.size();++i) {
            auto const& s=sources[i];
            if(!s.paint)continue;
            auto backing=s.face;
            backing.id=s.mask;
            art(s,backing,sprites.at(s.mask),1010,backingOrder);
            auto hull=circles::modern::outline(s.face,s.mask==tooth);
            if(style==Style::Classic) {
                bool fits=circles::classic::bands(hull,classicFrames[i],[&](Face const& f,int phase) {
                    art(s,f,sprites.at(f.id),circuit.channels[phase],bandOrder);
                    return records.size()<=80000;
                });
                if(!fits)return "This selection makes over 80,000 decorations. Apply in sections.";
            } else {
                auto profile=profiles.find(ribbonOwner[i]);
                bool followsSlope=profile!=profiles.end() && profile->second.active();
                int rimPhase=followsSlope?0:circles::phaseAt(s.face.center);
                if(followsSlope) {
                    // A seamless dark panel lets the parallel lines carry across the fill tiles.
                    art(s,backing,sprites.at(s.mask),circuit.channels[0],bandOrder,"0a0.75a0.14a0a0");
                } else {
                    circles::faces(s.face,s.mask==tooth,[&](Face const& f) {
                        art(s,f,sprites.at(f.id),circuit.channels[rimPhase],bandOrder,graphite);
                    });
                }
                auto ribbon=[&](Face const& f,int phase,bool filament) {
                    art(s,f,sprites.at(wedge),circuit.channels[phase],bandOrder+1,filament?soft:std::string_view{});
                    return records.size()<=80000;
                };
                auto detail=[&](Face const& f,int phase,circles::motifs::Tone tone) {
                    constexpr std::array<std::string_view,3> shades{"0a0.85a0.32a0a0","0a0.75a0.72a0a0","0a0.60a0.94a0a0"};
                    using circles::motifs::Tone;
                    std::string_view tint=shades[static_cast<int>(tone)];
                    int order=bandOrder+1;
                    if(style==Style::Stars) {
                        constexpr std::string_view halo="0a0.75a0.66a0a0", link="0a0.50a0.92a0a0";
                        tint=tone==Tone::Light?std::string_view(starHighlight):tone==Tone::Mid?link:halo;
                        order+=static_cast<int>(tone);
                    }
                    art(s,f,sprites.at(f.id),circuit.channels[phase],order,tint);
                    return records.size()<=80000;
                };
                bool single=style!=Style::Modern && badges[i].has_value();
                if(single) {
                    auto field=*badges[i];
                    uint32_t variant=0;
                    if(style==Style::Stars) {
                        variant=circles::motifs::seed(std::llround(s.face.center.x/30.),std::llround(s.face.center.y/30.));
                        if(s.mask==square)variant-=variant%3; // A lone block shows the complete chart.
                        field.scale*=variant%3==0?.4f:.53f;
                    }
                    if(!circles::motifs::accent(style,hull,field,variant,rimPhase,detail))
                        return "This selection makes over 80,000 decorations. Apply in sections.";
                }
                auto accents=[&](geometry::Polygon const& slice,circles::modern::RibbonGuide guide,float low,float high) {
                    return style==Style::Modern || single || circles::motifs::betweenRibbons(style,slice,guide,low,high,detail);
                };
                bool fits=followsSlope?profile->second.draw(hull,wedge,ribbon,accents):circles::modern::ribbons(hull,wedge,ribbon,accents);
                if(!fits)return "This selection makes over 80,000 decorations. Apply in sections.";
                int channel=circuit.channels[rimPhase];
                edgeDetails(s,hull,borders.at(surface(s)),[&](Face const& f,int order,bool next) {
                    art(s,f,sprites.at(f.id),next?circuit.channels[(rimPhase+1)%4]:channel,order,{},true);
                });
            }
            if(records.size()>80000)return "This selection makes over 80,000 decorations. Apply in sections.";
        }
        float entry=std::max(1.f,bounds.left-90.f);
        for(auto t:circles::sequence(circuit,color,step,entry,std::max(entry+120.f,bounds.right+120.f),std::max(0.f,bounds.bottom-90.f),style!=Style::Classic)) {
            records.push_back(circles::record(t,sources.front().layer,sources.front().layer2));
        }
        return {};
    }

    bool paste(LevelEditorLayer* ed) {
        auto* added=CCArray::create();
        for(size_t begin=0;begin<records.size();begin+=192) {
            size_t end=std::min(begin+192,records.size());
            std::string batch;
            for(size_t i=begin;i<end;++i)batch+=records[i];
            auto* inserted=ed->createObjectsFromString(batch.c_str(),true,false);
            if(inserted)added->addObjectsFromArray(inserted);
            if(!inserted || inserted->count()!=end-begin) {
                for(auto* o:CCArrayExt<GameObject*>(added))ed->removeObject(o,true);
                ed->m_editorUI->updateButtons();
                return false;
            }
        }
        if(!replaced.empty()) {
            auto* old=CCArray::create();
            for(auto* obj:replaced)old->addObject(obj);
            auto* undo=UndoObject::createWithArray(old,UndoCommand::DeleteMulti);
            auto* ui=ed->m_editorUI;
            for(auto* obj:replaced) {
                if(ui->m_selectedObject==obj || (ui->m_selectedObjects && ui->m_selectedObjects->containsObject(obj)))ui->deselectObject(obj);
                ed->removeObject(obj,true);
            }
            ed->addToUndoList(undo,false);
        }
        ed->addToUndoList(UndoObject::createWithArray(added,UndoCommand::Paste),false);
        ed->m_editorUI->updateButtons();
        ed->m_editorUI->updateObjectInfoLabel();
        return true;
    }
};

class CirclesPopup final : public Popup {
    struct Preset { char const* name; ccColor3B color; };
    static constexpr std::array<Preset,12> presets{{
        {"Inferno",{255,58,19}}, {"Amber",{255,155,38}}, {"Lime",{158,245,52}},
        {"Ice",{54,223,255}}, {"Cobalt",{75,116,255}}, {"Violet",{176,98,255}},
        {"Pink",{255,78,161}}, {"White",{255,255,255}},
        {"Aurora",{63,255,178}}, {"Orchid",{224,106,255}}, {"Sunrise",{255,119,76}}, {"Lagoon",{31,181,185}}
    }};
    Ref<EditorUI> editor;
    ccColor3B color{};
    int speed=1;
    ccColor3B colorBeforeWinter{255,155,38};
    Style style=Style::Classic;
    circles::hills::Fill fill=circles::hills::Fill::Hills;
    ButtonSprite* fillButton=nullptr;
    ButtonSprite* styleButton=nullptr;
    CCLabelBMFont* colorLabel=nullptr;
    CCLayerColor* colorPreview=nullptr;
    std::array<CCLayerColor*,presets.size()> swatches{};
    ButtonSprite* tempo=nullptr;
    static constexpr std::array names{"Slow","Classic","Fast"};
    void refresh() {
        char const* name="Custom";
        for(size_t i=0;i<presets.size();++i) {
            bool selected=ccc3BEqual(color,presets[i].color);
            swatches[i]->setColor(selected?ccWHITE:ccc3(48,46,58));
            if(selected)name=presets[i].name;
        }
        colorPreview->setColor(color);
        colorLabel->setString(fmt::format("{}   #{:02X}{:02X}{:02X}",name,color.r,color.g,color.b).c_str());
        tempo->setString(names[speed]);
        constexpr std::array fillNames{"Hills","Fake pass","Outline"};
        fillButton->setString(fillNames[static_cast<int>(fill)]);
        styleButton->setString(circles::styleNames[static_cast<size_t>(style)]);
    }
    void onPreset(CCObject* sender) {
        color=presets[static_cast<CCNode*>(sender)->getTag()].color;
        refresh();
    }
    void onColor(CCObject*) {
        auto* picker=ColorPickPopup::create(color);
        picker->setCallback([self=Ref<CirclesPopup>(this)](ccColor4B const& value) {
            self->color={value.r,value.g,value.b};self->refresh();
        });
        picker->show();
    }
    void onStyle(CCObject*) {
        if (style == Style::Winter) color = colorBeforeWinter;
        else colorBeforeWinter = color;
        style=static_cast<Style>((static_cast<size_t>(style)+1)%circles::styleNames.size());
        if (style == Style::Winter) color = {151,223,255};
        refresh();
    }
    void onFill(CCObject*) {fill=static_cast<circles::hills::Fill>((static_cast<int>(fill)+1)%3);refresh();}
    void onTempo(CCObject*) {speed=(speed+1)%names.size();refresh();}
    void onApply(CCObject*) {
        auto* ed=editor->m_editorLayer;
        if(!ed || ed->m_playbackMode!=PlaybackMode::Not)return;
        Plan plan;
        auto error=plan.read(ed,editor->getSelectedObjects(),fill,style);
        if(error.empty())error=plan.draw({color.r,color.g,color.b},circles::pulseStep(speed,style!=Style::Classic),style);
        if(error.empty() && !plan.paste(ed))error="Could not insert the effect.";
        if(!error.empty()){Notification::create(error,NotificationIcon::Warning)->show();return;}
        Mod::get()->setSavedValue("rgb",(color.r<<16)|(color.g<<8)|color.b);
        Mod::get()->setSavedValue("tempo",speed);
        if (style==Style::Winter)
            Mod::get()->setSavedValue("rgb-before-winter",(colorBeforeWinter.r<<16)|(colorBeforeWinter.g<<8)|colorBeforeWinter.b);
        Mod::get()->setSavedValue("style",static_cast<int>(style));
        Mod::get()->setSavedValue("hill-fill",static_cast<int>(fill));
        onClose(nullptr);
        Notification::create(plan.outlineOnly?"Edge Alpha added":"Nine Circles added - playtest to see the pulse",NotificationIcon::Success)->show();
    }
    bool initWithEditor(EditorUI* ui) {
        if(!Popup::init(304,244,"GJ_square05.png"))return false;
        editor=ui;setTitle("Winter Nine Circles");
        int legacy=Mod::get()->getSavedValue<bool>("modern-style",false)?1:0;
        int saved=Mod::get()->getSavedValue<int>("style",legacy);
        style=saved>=0 && saved<static_cast<int>(circles::styleNames.size())?static_cast<Style>(saved):Style::Classic;
        int rgb=Mod::get()->getSavedValue<int>("rgb",style==Style::Classic?0xff3a13:0xff9b26);
        color={static_cast<GLubyte>(rgb>>16),static_cast<GLubyte>(rgb>>8),static_cast<GLubyte>(rgb)};
        int regular=Mod::get()->getSavedValue<int>("rgb-before-winter",0xff9b26);
        colorBeforeWinter={static_cast<GLubyte>(regular>>16),static_cast<GLubyte>(regular>>8),static_cast<GLubyte>(regular)};
        speed=std::clamp(Mod::get()->getSavedValue<int>("tempo",1),0,2);
        fill=static_cast<circles::hills::Fill>(std::clamp(Mod::get()->getSavedValue<int>("hill-fill",0),0,2));
        auto button=[&](char const* label,float x,float y,SEL_MenuHandler action) {
            auto* s=ButtonSprite::create(label,65,0,.55f,true);
            auto* item=CCMenuItemSpriteExtra::create(s,this,action);
            item->setPosition({x,y});m_buttonMenu->addChild(item);return s;
        };
        auto caption=[&](char const* text,float x,float y) {
            auto* label=CCLabelBMFont::create(text,"bigFont.fnt");
            label->setScale(.34f);label->setPosition({x,y});m_mainLayer->addChild(label);return label;
        };
        caption("Style",54,196);caption("Fill",152,196);caption("Pulse speed",250,196);
        styleButton=button("Classic",54,172,menu_selector(CirclesPopup::onStyle));
        fillButton=button("Hills",152,172,menu_selector(CirclesPopup::onFill));
        tempo=button("Classic",250,172,menu_selector(CirclesPopup::onTempo));

        auto* frame=CCLayerColor::create({195,192,204,255},20,20);
        frame->setPosition({20,118});m_mainLayer->addChild(frame);
        colorPreview=CCLayerColor::create({255,255,255,255},16,16);
        colorPreview->setPosition({2,2});frame->addChild(colorPreview);
        colorLabel=caption("",49,128);
        colorLabel->setAnchorPoint({0,.5f});
        button("Custom",250,128,menu_selector(CirclesPopup::onColor));

        for(size_t i=0;i<presets.size();++i) {
            auto* swatch=CCLayerColor::create({48,46,58,255},30,28);
            swatch->ignoreAnchorPointForPosition(false);
            auto c=presets[i].color;
            auto* chip=CCLayerColor::create({c.r,c.g,c.b,255},24,22);
            chip->setPosition({3,3});swatch->addChild(chip);
            auto* item=CCMenuItemSpriteExtra::create(swatch,this,menu_selector(CirclesPopup::onPreset));
            item->setTag(static_cast<int>(i));item->setPosition({52.f+40.f*(i%6),91.f-32.f*(i/6)});
            m_buttonMenu->addChild(item);swatches[i]=swatch;
        }
        button("Apply",152,25,menu_selector(CirclesPopup::onApply));refresh();
        return true;
    }
public:
    static void open(EditorUI* ui) {
        auto* p=new CirclesPopup;
        if(p->initWithEditor(ui)){p->autorelease();p->show();}else delete p;
    }
};
}

class $modify(NineCirclesEditor,EditorUI) {
    struct Fields {bool visible=true;};
    bool init(LevelEditorLayer* ed) {
        if(!EditorUI::init(ed))return false;
        auto* menu=CCMenu::create();menu->setID("circles-menu"_spr);
        auto* item=CCMenuItemSpriteExtra::create(ButtonSprite::create("Circles",.52f),this,menu_selector(NineCirclesEditor::onCircles));
        item->setScale(.80f);menu->addChild(item);menu->setVisible(m_fields->visible);venadix::editor_menu::add(this,menu);return true;
    }
    void showUI(bool show) {
        EditorUI::showUI(show);m_fields->visible=show;
        if(auto* menu=getChildByID("circles-menu"_spr))menu->setVisible(show);
    }
    void onCircles(CCObject*) {
        if(m_editorLayer && !m_isPaused && m_editorLayer->m_playbackMode==PlaybackMode::Not)CirclesPopup::open(this);
    }
};
