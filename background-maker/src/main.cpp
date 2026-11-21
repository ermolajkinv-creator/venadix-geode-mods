#include "scene.hpp"
#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <Geode/ui/ColorPickPopup.hpp>
#include <Geode/ui/Notification.hpp>
#include <memory>
#include <optional>
#include <unordered_set>

using namespace geode::prelude;
namespace {
using namespace background;
constexpr int backOrder=-870;
constexpr std::array names{"Alpine","City","Orbit"};
constexpr auto& ids=nativeIDs;

bool generated(GameObject* o) {
    return o->getObjectZLayer()==ZLayer::B5 && o->m_zOrder>=backOrder && o->m_zOrder<=backOrder+lastDepth &&
        std::find(ids.begin(),ids.end(),o->m_objectID)!=ids.end();
}

void include(std::optional<Bounds>& bounds,Bounds b) {
    if(!bounds) {bounds=b;return;}
    bounds=Bounds{std::min(bounds->left,b.left),std::min(bounds->bottom,b.bottom),
                  std::max(bounds->right,b.right),std::max(bounds->top,b.top)};
}

struct Area {
    Bounds bounds{};
    CCPoint fileOffset{};
    int tiles=0;
    std::string scope;
};
using Sizes=std::array<CCSize,ids.size()>;

// Positions in a level string and the editor's object layer can have different origins.
std::optional<CCPoint> fileOffset(LevelEditorLayer* ed,GameObject* anchor) {
    bool temporary=!anchor;
    if(temporary)anchor=ed->createObject(ids[0],{150,150},true);
    if(!anchor)return {};
    auto native=anchor->getPosition();
    auto saved=anchor->getSaveString(ed);
    if(temporary)ed->removeObject(anchor,true);
    if(saved.empty())return {};
    std::string_view record(saved.c_str(),saved.size());
    if(record.ends_with(';'))record.remove_suffix(1);
    auto fields=geode::utils::string::split(record,",");
    CCPoint file{0,0};
    for(size_t i=0;i+1<fields.size();i+=2) {
        if(fields[i]!="2" && fields[i]!="3")continue;
        auto value=geode::utils::numFromString<float>(fields[i+1]);
        if(!value || !std::isfinite(value.unwrap()))return {};
        (fields[i]=="2"?file.x:file.y)=value.unwrap();
    }
    return file-native;
}

std::string locate(LevelEditorLayer* ed,Area& area,CCSize square) {
    auto* world=ed->getAllObjects();
    if(!world || !ed->m_objectLayer)return "Could not read the editor.";
    std::unordered_set<GameObject*> selected;
    if(auto* list=ed->m_editorUI->getSelectedObjects())
        for(auto* o:CCArrayExt<GameObject*>(list))selected.insert(o);
    std::optional<Bounds> geometry,any;
    std::vector<GameObject*> skyTiles;
    GameObject* anchor=nullptr;
    for(auto* o:CCArrayExt<GameObject*>(world)) {
        if(!o)continue;
        if(!anchor)anchor=o;
        if(generated(o)) {
            if(o->m_objectID==ids[0] && o->m_zOrder==backOrder)skyTiles.push_back(o);
            continue;
        }
        if(o->m_isTrigger || (!selected.empty() && !selected.contains(o)))continue;
        auto r=ed->getObjectRect(o,false,false);
        Bounds b{r.getMinX(),r.getMinY(),r.getMaxX(),r.getMaxY()};
        if(!std::isfinite(b.left) || !std::isfinite(b.right) || !std::isfinite(b.bottom) || !std::isfinite(b.top))
            return "An object has invalid coordinates.";
        include(any,b);
        if(o->m_objectType!=GameObjectType::Decoration)include(geometry,b);
    }
    if(selected.empty() && geometry)any=geometry;
    if(any) {
        area.scope=selected.empty()?"Whole level":"Selection";
        area.bounds=frame(*any,selected.empty());
    } else {
        if(!selected.empty())return "Select level objects or clear the selection.";
        area.scope="Camera";
        auto win=CCDirector::get()->getWinSize();
        auto a=ed->m_objectLayer->convertToNodeSpace({0,0});
        auto b=ed->m_objectLayer->convertToNodeSpace({win.width,win.height});
        area.bounds={std::min(a.x,b.x),std::min(a.y,b.y),std::max(a.x,b.x),std::max(a.y,b.y)};
    }
    area.tiles=tileCount(area.bounds);
    if(!area.tiles)return "Area too large. Select a shorter section.";
    auto& b=area.bounds;
    // Detect a complete existing row of sky tiles, including after a save and reload.
    std::vector<bool> covered(area.tiles);
    float tileW=b.width()/area.tiles;
    for(auto* o:skyTiles) {
        auto p=o->getPosition();
        float index=(p.x-b.left)/tileW-.5f;
        if(!std::isfinite(index) || index<-.01f || index>area.tiles-.99f)continue;
        int n=int(std::lround(index));
        if(std::abs((index-n)*tileW)<.3f && std::abs(p.y-(b.bottom+b.height()*.5f))<.3f &&
           std::abs(square.width*std::abs(o->m_scaleX)-tileW)<.3f &&
           std::abs(square.height*std::abs(o->m_scaleY)-b.height())<.3f)covered[n]=true;
    }
    if(std::all_of(covered.begin(),covered.end(),[](bool found){return found;}))
        return "Background already here. Undo or remove it to change the design.";
    auto offset=fileOffset(ed,anchor);
    if(!offset)return "Could not locate the background in the level.";
    area.fileOffset=*offset;
    return {};
}

std::string tint(Color c) {
    int high=std::max({c.r,c.g,c.b}), range=high-std::min({c.r,c.g,c.b});
    double hue=0.;
    if(range) {
        if(high==c.r)hue=double(c.g-c.b)/range;
        else if(high==c.g)hue=2.+double(c.b-c.r)/range;
        else hue=4.+double(c.r-c.g)/range;
    }
    return fmt::format("{:.3f}a{:.5f}a{:.5f}a1a1",std::remainder(hue*60.,360.),
        high?double(range)/high:0.,high/255.-1.);
}

class Placement {
    Ref<LevelEditorLayer> editor;
    Area area;
    Sizes sizes;
    int layer;
    std::vector<Piece> art;
    Ref<CCArray> added=CCArray::create();
    size_t initial;
    bool committed=false;
public:
    Placement(LevelEditorLayer* ed,Area a,Sizes s,int l,std::vector<Piece> pieces)
      :editor(ed),area(a),sizes(s),layer(l),art(std::move(pieces)),initial(ed->getAllObjects()->count()) {}
    size_t count() const {return added->count();}
    size_t total() const {return art.size();}
    bool advance() {
        auto* world=editor->getAllObjects();
        if(!world || world->count()!=initial+count())return false;
        size_t first=count(), end=std::min(first+192,total());
        auto b=area.bounds;
        std::string batch;
        batch.reserve((end-first)*160);
        for(size_t i=first;i<end;++i) {
            auto const& p=art[i];
            auto kind=static_cast<size_t>(p.shape);
            auto hsv=tint(p.color);
            fmt::format_to(std::back_inserter(batch),
                "1,{},2,{:.4f},3,{:.4f},6,{:.4f},4,{},20,{},24,{},25,{},128,{:.5f},129,{:.5f},"
                "21,1011,22,1011,41,1,42,1,43,{},44,{},96,1,64,1,67,1;",
                ids[kind],b.left+area.fileOffset.x+p.x,b.bottom+area.fileOffset.y+p.y,p.angle,
                int(p.shape==Shape::Fall),layer,int(ZLayer::B5),backOrder+p.depth,
                p.w/sizes[kind].width,p.h/sizes[kind].height,hsv,hsv);
        }
        auto* inserted=editor->createObjectsFromString(batch.c_str(),true,false);
        if(!inserted)return false;
        added->addObjectsFromArray(inserted);
        return inserted->count()==end-first;
    }
    void commit() {
        editor->addToUndoList(UndoObject::createWithArray(added,UndoCommand::Paste),false);
        committed=true;
        editor->m_editorUI->updateButtons();
        editor->m_editorUI->updateObjectInfoLabel();
    }
    ~Placement() {
        if(committed || !count())return;
        if(auto* world=editor->getAllObjects()) {
            std::unordered_set<GameObject*> live;
            for(auto* o:CCArrayExt<GameObject*>(world))live.insert(o);
            for(auto* o:CCArrayExt<GameObject*>(added.data()))if(live.erase(o))editor->removeObject(o,true);
        }
        if(auto* ui=editor->m_editorUI){ui->updateButtons();ui->updateObjectInfoLabel();}
    }
};

class BackgroundPopup final : public Popup {
    WeakRef<LevelEditorLayer> editor;
    Theme theme=Theme::Alpine;
    Palette palette=palettes[0];
    uint32_t seed=23;
    std::array<CCSpriteFrame*,ids.size()> frames{};
    Sizes sizes{};
    CCNode* preview=nullptr;
    CCLabelBMFont* status=nullptr;
    std::array<CCMenuItemSpriteExtra*,3> tabs{};
    std::array<CCLayerColor*,2> swatches{};
    std::unique_ptr<Placement> job;

    static int pack(Color c) {return (c.r<<16)|(c.g<<8)|c.b;}
    static Color unpack(int n) {return {(n>>16)&255,(n>>8)&255,n&255};}
    void redraw() {
        preview->removeAllChildren();
        for(auto const& p:Scene(theme,palette,seed).generate(1)) {
            auto k=size_t(p.shape);
            auto* s=CCSprite::createWithSpriteFrame(frames[k]);
            s->setScaleX(.5f*p.w/sizes[k].width);
            s->setScaleY(.5f*p.h/sizes[k].height);
            s->setPosition({p.x*.5f,p.y*.5f});
            s->setRotation(p.angle);
            s->setFlipX(p.shape==Shape::Fall);
            s->setColor(ccc3(p.color.r,p.color.g,p.color.b));
            preview->addChild(s);
        }
        for(int i=0;i<3;++i)tabs[i]->setOpacity(i==int(theme)?255:146);
        for(int i=0;i<2;++i) {
            auto c=i?palette.accent:palette.sky;
            swatches[i]->setColor(ccc3(c.r,c.g,c.b));
        }
    }
    void onTab(CCObject* sender) {
        if(job)return;
        auto t=static_cast<Theme>(static_cast<CCNode*>(sender)->getTag());
        if(theme==t)return;
        theme=t;loadColors();redraw();
    }
    void loadColors() {
        auto p=palettes[int(theme)];
        auto stored=[&](char const* role,Color fallback){
            return unpack(Mod::get()->getSavedValue<int>(fmt::format("{}-{}",names[int(theme)],role),pack(fallback)));
        };
        palette={stored("sky",p.sky),stored("accent",p.accent)};
    }
    void onColor(CCObject* sender) {
        if(job)return;
        bool accent=static_cast<CCNode*>(sender)->getTag()==1;
        auto c=accent?palette.accent:palette.sky;
        auto* picker=ColorPickPopup::create(ccc3(c.r,c.g,c.b));
        picker->setCallback([self=Ref<BackgroundPopup>(this),accent](ccColor4B const& v){
            auto& c=accent?self->palette.accent:self->palette.sky;
            c={v.r,v.g,v.b};
            Mod::get()->setSavedValue(fmt::format("{}-{}",names[int(self->theme)],accent?"accent":"sky"),pack(c));
            self->redraw();
        });
        picker->show();
    }
    void onShuffle(CCObject*) {
        if(job)return;
        seed=(seed+1)%1000000;redraw();
    }
    void onApply(CCObject*) {
        auto ed=editor.lock();
        if(job || !ed || LevelEditorLayer::get()!=ed.data() || ed->m_playbackMode!=PlaybackMode::Not || ed->m_editorUI->m_isPaused)return;
        int layer=std::max<int>(0,ed->m_currentLayer);
        Area area;
        std::string error=ed->isLayerLocked(layer)?"Unlock the current editor layer first.":locate(ed.data(),area,sizes[0]);
        std::vector<Piece> art;
        if(error.empty()) {
            art=Scene(theme,palette,seed,area.bounds.width()/(480.f*area.tiles),area.bounds.height()/240.f).generate(area.tiles);
            if(art.empty())error="This design needs over 12,000 objects. Select a shorter section.";
        }
        if(!error.empty()){FLAlertLayer::create("Background Maker",error,"OK")->show();return;}
        job=std::make_unique<Placement>(ed.data(),area,sizes,layer,std::move(art));
        status->setString(fmt::format("{} - adding background...",area.scope).c_str());
        scheduleUpdate();
    }
    void update(float) override {
        if(!job)return;
        if(!job->advance()) {
            unscheduleUpdate();job.reset();
            status->setString("Could not finish inserting. Try again.");
        } else if(job->count()==job->total()) {
            unscheduleUpdate();job->commit();job.reset();
            Mod::get()->setSavedValue("style",int(theme));
            Mod::get()->setSavedValue("variant",int(seed));
            Notification::create("Background added",NotificationIcon::Success)->show();
            onClose(nullptr);
        } else status->setString(fmt::format("Placing {} / {}   -   close to cancel",job->count(),job->total()).c_str());
    }
    void onClose(CCObject* sender) override {
        unscheduleUpdate();job.reset();Popup::onClose(sender);
    }
    bool setup(LevelEditorLayer* ed) {
        if(!Popup::init(276,245,"GJ_square05.png"))return false;
        editor=ed;setTitle("Background Maker");
        for(size_t k=0;k<ids.size();++k) {
            auto* name=ObjectToolbox::sharedState()->intKeyToFrame(ids[k]);
            frames[k]=name?CCSpriteFrameCache::sharedSpriteFrameCache()->spriteFrameByName(name):nullptr;
            if(!frames[k])return false;
            sizes[k]=frames[k]->getOriginalSize();
            if(sizes[k].width<=0 || sizes[k].height<=0)return false;
        }
        theme=static_cast<Theme>(std::clamp(Mod::get()->getSavedValue<int>("style",0),0,2));
        seed=std::clamp(Mod::get()->getSavedValue<int>("variant",23),0,999999);
        loadColors();
        auto button=[&](char const* label,int w,float x,float y,SEL_MenuHandler action,int tag=0) {
            auto* sprite=ButtonSprite::create(label,w,0,.52f,true);
            auto* b=CCMenuItemSpriteExtra::create(sprite,this,action);
            b->setScale(.82f);b->setPosition({x,y});b->setTag(tag);m_buttonMenu->addChild(b);return b;
        };
        for(int i=0;i<3;++i)tabs[i]=button(names[i],84,56.f+82*i,202,menu_selector(BackgroundPopup::onTab),i);
        preview=CCNode::create();preview->setPosition({18,69});m_mainLayer->addChild(preview);
        for(int i=0;i<2;++i) {
            float x=47.f+i*65;
            auto* b=button(i?"Accent":"Sky",64,x,51,menu_selector(BackgroundPopup::onColor),i);
            swatches[i]=CCLayerColor::create({255,255,255,255},36,3);
            swatches[i]->setPosition({b->getContentSize().width*.5f-18,1});
            b->addChild(swatches[i],2);
        }
        button("Shuffle",65,178,51,menu_selector(BackgroundPopup::onShuffle));
        button("Apply",65,238,51,menu_selector(BackgroundPopup::onApply));
        auto* selected=ed->m_editorUI->getSelectedObjects();
        const char* hint=selected && selected->count()?"Apply to the selected section":
            ed->getAllObjects() && ed->getAllObjects()->count()?"Apply to the level":"Apply to the camera view";
        status=CCLabelBMFont::create(hint,"bigFont.fnt");
        status->setScale(.33f);status->setPosition({138,22});m_mainLayer->addChild(status);
        redraw();return true;
    }
public:
    static void open(LevelEditorLayer* ed) {
        auto* p=new BackgroundPopup;
        if(p->setup(ed)){p->autorelease();p->show();}
        else {delete p;Notification::create("Could not load background sprites",NotificationIcon::Warning)->show();}
    }
};
}

class $modify(BackgroundMakerEditor,EditorUI) {
    struct Fields {bool visible=true;};
    bool init(LevelEditorLayer* ed) {
        if(!EditorUI::init(ed))return false;
        auto* menu=CCMenu::create();
        menu->setID("background-menu"_spr);
        auto size=CCDirector::sharedDirector()->getWinSize();
        menu->setPosition({size.width-179.f,size.height-79.f});
        auto* item=CCMenuItemSpriteExtra::create(ButtonSprite::create("BG",.52f),this,menu_selector(BackgroundMakerEditor::onBackground));
        item->setScale(.80f);menu->addChild(item);
        menu->setVisible(m_fields->visible);addChild(menu,2);return true;
    }
    void showUI(bool show) {
        EditorUI::showUI(show);m_fields->visible=show;
        if(auto* menu=getChildByID("background-menu"_spr))menu->setVisible(show);
    }
    void onBackground(CCObject*) {
        if(m_editorLayer && !m_isPaused && m_editorLayer->m_playbackMode==PlaybackMode::Not)BackgroundPopup::open(m_editorLayer);
    }
};
