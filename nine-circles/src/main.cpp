#include "pattern.hpp"
#include "sequence.hpp"
#include "trigger-record.hpp"
#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <Geode/ui/ColorPickPopup.hpp>
#include <Geode/ui/Notification.hpp>
#include <bitset>
#include <set>
#include <unordered_set>

using namespace geode::prelude;

namespace {
constexpr int backingOrder=870, bandOrder=871;
constexpr int square=3638, wedge=693, tooth=3628;
using circles::Point;
using circles::Polygon;
using circles::Size;

Size sprite(int id) {
    auto name=ObjectToolbox::sharedState()->intKeyToFrame(id);
    auto* frame=name?CCSpriteFrameCache::sharedSpriteFrameCache()->spriteFrameByName(name):nullptr;
    if (!frame) return {0,0};
    auto size=frame->getOriginalSize();
    return {size.width,size.height};
}

int maskID(GameObject* obj) {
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
    if(mask==wedge)native={obj->m_width,obj->m_height};
    if(obj->m_objectID==1)native={30,30};
    if(mask==tooth) {
        native=sprite(obj->m_objectID);
        if(obj->m_objectID>=177 && obj->m_objectID<=179)native.width*=.68f;
    }
    return {native.width*std::abs(obj->m_scaleX),native.height*std::abs(obj->m_scaleY)};
}

std::optional<Point> filePoint(GameObject* obj,LevelEditorLayer* ed) {
    auto data=obj->getSaveString(ed);
    auto fields=geode::utils::string::split(std::string(data.c_str(),data.size()),",");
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
    Point center;
    Size size;
    float angle;
    bool flipX,flipY;
    std::string groups;
    Polygon hull() const {
        Polygon points{{-.5f,-.5f},{.5f,-.5f}};
        if(mask==tooth)points.push_back({0,.5f});
        else {
            points.push_back({.5f,.5f});
            if(mask==square)points.push_back({-.5f,.5f});
        }
        float a=-angle*std::numbers::pi_v<float>/180.f;
        for(auto& p:points) {
            float x=p.x*size.width*(flipX?-1:1),y=p.y*size.height*(flipY?-1:1);
            p={center.x+x*std::cos(a)-y*std::sin(a),center.y+x*std::sin(a)+y*std::cos(a)};
        }
        if(flipX!=flipY)std::reverse(points.begin(),points.end());
        return points;
    }
};

std::string memberships(GameObject* obj) {
    std::set<int> ids;
    for(int i=0;i<obj->m_groupCount;++i)ids.insert(obj->getGroupID(i));
    return fmt::format("{}",fmt::join(ids,"."));
}

auto markerKey(GameObject* o,int mask,Size size) {
    auto p=o->getPosition();
    int angle=int(std::lround(std::remainder(o->getRotation(),360.f)*10));
    return std::tuple{mask,o->m_editorLayer,o->m_editorLayer2,std::llround(p.x*10),std::llround(p.y*10),
                      std::lround(size.width*10),std::lround(size.height*10),(angle+3600)%3600,
                      o->isFlipX(),o->isFlipY(),memberships(o)};
}

struct Plan {
    std::vector<Source> sources;
    circles::Bounds bounds;
    circles::Circuit circuit{};
    std::vector<std::string> records;

    std::string read(LevelEditorLayer* ed,CCArray* selection) {
        auto* world=ed->getAllObjects();
        if(!world || !selection || !selection->count())return "Select blocks, slopes or spikes first.";
        using Key=decltype(markerKey(nullptr,0,{}));
        std::set<Key> marked;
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
            if(o->getObjectZLayer()==ZLayer::T3 && o->m_zOrder==backingOrder &&
               (o->m_objectID==square || o->m_objectID==wedge || o->m_objectID==tooth)) {
                auto s=sprite(o->m_objectID);
                marked.insert(markerKey(o,o->m_objectID,{s.width*std::abs(o->m_scaleX),s.height*std::abs(o->m_scaleY)}));
            }
        }
        bool covered=false;
        for(auto* o:CCArrayExt<GameObject*>(selection)) {
            if(!live.erase(o))continue;
            int mask=maskID(o);
            if(!mask)continue;
            auto size=dimensions(o,mask);
            auto point=filePoint(o,ed);
            if(!point || !std::isfinite(size.width) || !std::isfinite(size.height) ||
               !std::isfinite(o->getRotation()))return "Could not read the selected geometry.";
            if(size.width<.02f || size.height<.02f)continue;
            if(!marked.insert(markerKey(o,mask,size)).second){covered=true;continue;}
            Source src{mask,o->m_editorLayer,o->m_editorLayer2,*point,size,o->getRotation(),o->isFlipX(),o->isFlipY(),memberships(o)};
            for(auto p:src.hull())bounds.include(p);
            sources.push_back(std::move(src));
        }
        if(sources.empty())return covered?"Already decorated. Undo to change this effect.":"Select blocks, slopes or spikes first.";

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
        for(int& channel:circuit.channels) {
            while(next>0 && used.test(next))--next;
            if(!next)return "Four free color channels are needed.";
            channel=next--;
        }
        gd::unordered_set<int> reserved;
        auto group=[&] {
            int id=ed->getNextFreeGroupID(reserved);
            return id>0 && id<=9999 && reserved.insert(id).second?id:0;
        };
        for(int& id:circuit.phases)if(!(id=group()))return "Five free groups are needed.";
        circuit.runGroup=group();
        return circuit.runGroup?"":"Five free groups are needed.";
    }

    void art(Source const& s,int id,Point p,circles::Pose pose,int channel,int order,bool flipY=false) {
        auto str=fmt::format("1,{},2,{:.4f},3,{:.4f},6,{:.3f},20,{},61,{},24,{},25,{},21,{},22,{},128,{:.5f},129,{:.5f},64,1,67,1",
            id,p.x,p.y,pose.angle,s.layer,s.layer2,int(ZLayer::T3),order,channel,channel,pose.sx,pose.sy);
        if(pose.flipX)str+=",4,1";
        if(flipY)str+=",5,1";
        if(!s.groups.empty())str+=",57,"+s.groups;
        records.push_back(str+";");
    }

    std::string draw(circles::RGB color,float step) {
        Size tri=sprite(wedge),rect=sprite(square),spike=sprite(tooth);
        if(tri.width<=0 || rect.width<=0 || spike.width<=0)return "Missing a native decoration sprite.";
        Point origin{(bounds.left+bounds.right)*.5f,(bounds.bottom+bounds.top)*.5f};
        for(auto const& s:sources) {
            Size native=s.mask==wedge?tri:s.mask==square?rect:spike;
            art(s,s.mask,s.center,{s.size.width/native.width,s.size.height/native.height,s.angle,s.flipX},1010,backingOrder,s.flipY);
            if(!circles::bands(s.hull(),origin,[&](int band,Point a,Point b,Point c) {
                for(auto [p,pose]:geometry::trianglePieces<circles::Pose>(a,b,c,tri)) {
                    if(pose.sx*tri.width<.016f || pose.sy*tri.height<.016f)continue;
                    art(s,wedge,p,pose,circuit.channels[band],bandOrder);
                }
                return records.size()<80000;
            }))return "This selection makes over 80,000 decorations. Apply in sections.";
        }
        float entry=std::max(1.f,bounds.left-90.f);
        for(auto t:circles::sequence(circuit,color,step,entry,std::max(entry+120.f,bounds.right+120.f),std::max(0.f,bounds.bottom-90.f))) {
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
        ed->addToUndoList(UndoObject::createWithArray(added,UndoCommand::Paste),false);
        ed->m_editorUI->updateButtons();
        ed->m_editorUI->updateObjectInfoLabel();
        return true;
    }
};

class CirclesPopup final : public Popup {
    Ref<EditorUI> editor;
    ccColor3B color{};
    int speed=1;
    CCLabelBMFont* hex=nullptr;
    ButtonSprite* tempo=nullptr;
    static constexpr std::array names{"Slow","Classic","Fast"};
    void refresh() {
        hex->setString(fmt::format("#{:02X}{:02X}{:02X}",color.r,color.g,color.b).c_str());
        hex->setColor(color);
        tempo->setString(names[speed]);
    }
    void onColor(CCObject*) {
        auto* picker=ColorPickPopup::create(color);
        picker->setCallback([self=Ref<CirclesPopup>(this)](ccColor4B const& value) {
            self->color={value.r,value.g,value.b};self->refresh();
        });
        picker->show();
    }
    void onTempo(CCObject*) {speed=(speed+1)%names.size();refresh();}
    void onApply(CCObject*) {
        auto* ed=editor->m_editorLayer;
        if(!ed || ed->m_playbackMode!=PlaybackMode::Not)return;
        Plan plan;
        auto error=plan.read(ed,editor->getSelectedObjects());
        constexpr std::array steps{.18f,.105f,.07f};
        if(error.empty())error=plan.draw({color.r,color.g,color.b},steps[speed]);
        if(error.empty() && !plan.paste(ed))error="Could not insert the effect.";
        if(!error.empty()){Notification::create(error,NotificationIcon::Warning)->show();return;}
        Mod::get()->setSavedValue("rgb",(color.r<<16)|(color.g<<8)|color.b);
        Mod::get()->setSavedValue("tempo",speed);
        onClose(nullptr);
        Notification::create("Nine Circles added - playtest to see the pulse",NotificationIcon::Success)->show();
    }
    bool initWithEditor(EditorUI* ui) {
        if(!Popup::init(245,145,"GJ_square05.png"))return false;
        editor=ui;setTitle("Nine Circles");
        int rgb=Mod::get()->getSavedValue<int>("rgb",0xff9b26);
        color={static_cast<GLubyte>(rgb>>16),static_cast<GLubyte>(rgb>>8),static_cast<GLubyte>(rgb)};
        speed=std::clamp(Mod::get()->getSavedValue<int>("tempo",1),0,2);
        auto button=[&](char const* label,float x,float y,SEL_MenuHandler action) {
            auto* s=ButtonSprite::create(label,65,0,.55f,true);
            auto* item=CCMenuItemSpriteExtra::create(s,this,action);
            item->setPosition({x,y});m_buttonMenu->addChild(item);return s;
        };
        button("Color",69,76,menu_selector(CirclesPopup::onColor));
        tempo=button("Classic",176,76,menu_selector(CirclesPopup::onTempo));
        hex=CCLabelBMFont::create("","bigFont.fnt");
        hex->setScale(.34f);hex->setPosition({69,99});m_mainLayer->addChild(hex);
        auto* label=CCLabelBMFont::create("Pulse speed","bigFont.fnt");
        label->setScale(.34f);label->setPosition({176,99});m_mainLayer->addChild(label);
        button("Apply",122.5f,32,menu_selector(CirclesPopup::onApply));refresh();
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
        auto size=CCDirector::sharedDirector()->getWinSize();
        menu->setPosition({size.width-179.f,size.height-55.f});
        auto* item=CCMenuItemSpriteExtra::create(ButtonSprite::create("Circles",.52f),this,menu_selector(NineCirclesEditor::onCircles));
        item->setScale(.80f);menu->addChild(item);menu->setVisible(m_fields->visible);addChild(menu,2);return true;
    }
    void showUI(bool show) {
        EditorUI::showUI(show);m_fields->visible=show;
        if(auto* menu=getChildByID("circles-menu"_spr))menu->setVisible(show);
    }
    void onCircles(CCObject*) {
        if(m_editorLayer && !m_isPaused && m_editorLayer->m_playbackMode==PlaybackMode::Not)CirclesPopup::open(this);
    }
};
