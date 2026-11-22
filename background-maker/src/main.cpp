#include "pulse.hpp"
#include <bitset>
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

using Sizes=std::array<CCSize,ids.size()>;

// Convert the editor's scene coordinates to saved level coordinates using a live object.
std::optional<CCPoint> fileOffset(LevelEditorLayer* ed,GameObject* anchor) {
    auto saved=anchor->getSaveString(ed);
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
    return file-anchor->getPosition();
}

std::string locate(LevelEditorLayer* ed,Field& field,CCSize square,GameObject*& existing) {
    auto* world=ed->getAllObjects();
    if(!world)return "Could not read the editor.";
    std::unordered_set<GameObject*> selected;
    if(auto* list=ed->m_editorUI->getSelectedObjects())
        for(auto* o:CCArrayExt<GameObject*>(list))selected.insert(o);
    std::optional<Bounds> section;
    std::optional<CCPoint> offset;
    std::vector<GameObject*> skies;
    for(auto* o:CCArrayExt<GameObject*>(world)) {
        if(!o)continue;
        if(!offset) {
            offset=fileOffset(ed,o);
            if(!offset)return "Could not locate the background in the level.";
        }
        if(generated(o)) {
            if(o->m_objectID==ids[0] && o->m_zOrder==backOrder)skies.push_back(o);
            continue;
        }
        if(o->m_isTrigger || !selected.contains(o))continue;
        auto r=ed->getObjectRect(o,false,false);
        Bounds b{r.getMinX()+offset->x,r.getMinY()+offset->y,r.getMaxX()+offset->x,r.getMaxY()+offset->y};
        if(!std::isfinite(b.left) || !std::isfinite(b.right) || !std::isfinite(b.bottom) || !std::isfinite(b.top))
            return "An object has invalid coordinates.";
        include(section,b);
    }
    field=fieldFor(section);
    for(auto* sky:skies) {
        auto p=sky->getPosition()+*offset;
        if(std::abs(square.width*std::abs(sky->m_scaleX)-panelWidth)>=.3f ||
           std::abs(square.height*std::abs(sky->m_scaleY)-panelHeight)>=.3f)continue;
        Point origin{p.x-panelWidth*.5f,p.y-panelHeight*.5f};
        if(!selected.empty() && !section) {
            if(!selected.contains(sky))continue;
            if(existing)return "Select one background to update.";
            field={origin,origin.x,std::nullopt};
        } else if(std::abs(origin.x-field.origin.x)>=.3f || std::abs(origin.y-field.origin.y)>=.3f)continue;
        existing=sky;
    }
    if(!selected.empty() && !section && !existing)return "Select level objects, a background sky or clear the selection.";
    return {};
}

class FreeGroups {
    LevelEditorLayer* editor;
    gd::unordered_set<int> reserved;
public:
    explicit FreeGroups(LevelEditorLayer* ed):editor(ed){}
    int next() {
        int id=editor->getNextFreeGroupID(reserved);
        return id>0 && id<=9999 && reserved.insert(id).second?id:0;
    }
};

// Reuse the existing art and pulse channels when Apply finds a 1.3.0 panel.
// Only replace the three generated, spawn-triggered controls with the stock
// layout and group assignments. Custom or ambiguous setups are left to the editor.
std::string repairTracking(LevelEditorLayer* ed,GameObject* sky,Field field) {
    constexpr auto already="Background already here. Undo or remove it to change the design.";
    if(sky->m_groupCount!=2)return already;
    int layer=sky->m_editorLayer;
    if(ed->isLayerLocked(layer))return "Unlock the background's editor layer first.";
    auto base=sky->getPosition()-CCPoint{panelWidth*.5f,panelHeight*.5f};
    float y=std::max(0.f,field.origin.y-60);
    base.y+=y-field.origin.y;
    std::array<EffectGameObject*,3> old{};
    for(auto* o:CCArrayExt<GameObject*>(ed->getAllObjects())) {
        if(!o || o->m_editorLayer!=layer || o->m_editorLayer2!=0 || o->m_groupCount!=1)continue;
        if(o->m_objectID!=901 && o->m_objectID!=1268)continue;
        auto p=o->getPosition()-base;
        if(std::abs(p.x)>.3f)continue;
        auto e=typeinfo_cast<EffectGameObject*>(o);
        if(!e || !e->m_isSpawnTriggered || !e->m_isMultiTriggered)continue;
        if(!(p.y>=23.7f && p.y<=48.3f))continue;
        int index=int(std::lround((p.y-24)/12));
        if(std::abs(p.y-(24+index*12))>.3f)continue;
        if(index==2) {
            auto repeat=typeinfo_cast<SpawnTriggerGameObject*>(e);
            if(!repeat || repeat->m_targetGroupID!=o->getGroupID(0) || std::abs(repeat->m_spawnDelay-8.f)>.001f)continue;
        } else {
            if(o->m_objectID!=901 || !e->m_isSilent)continue;
            int target=e->m_targetGroupID;
            if(target!=sky->getGroupID(0) && target!=sky->getGroupID(1))continue;
            if(index==0) {
                int pivot=e->m_targetModCenterID;
                if(!e->m_useMoveTarget || !e->m_targetPlayer1 || e->m_moveTargetMode!=MoveTargetType::Both ||
                   e->m_duration!=0 || pivot==target || (pivot!=sky->getGroupID(0) && pivot!=sky->getGroupID(1)))continue;
            } else if(!e->m_lockToPlayerX || !e->m_lockToPlayerY || std::abs(e->m_duration-8.f)>.001f)continue;
        }
        if(old[index])return already;
        old[index]=e;
    }
    if(!old[0] || !old[1] || !old[2] || old[0]->m_targetGroupID!=old[1]->m_targetGroupID)return already;
    int loop=old[0]->getGroupID(0);
    if(loop!=old[1]->getGroupID(0) || loop!=old[2]->getGroupID(0))return already;
    FreeGroups free(ed);
    FollowGroups groups{old[0]->m_targetGroupID,old[0]->m_targetModCenterID,loop,free.next()};
    if(!groups.relay)return "One free group is needed to update tracking.";
    std::string batch;
    for(auto const& record:trackingRecords(field.entry,y,groups,layer))batch+=record;
    auto added=ed->createObjectsFromString(batch.c_str(),true,false);
    if(!added || added->count()!=old.size()) {
        if(added)for(auto* o:CCArrayExt<GameObject*>(added))ed->removeObject(o,true);
        return "Could not update tracking. Try again.";
    }
    auto originals=CCArray::create();
    for(auto* e:old)originals->addObject(e);
    auto restore=UndoObject::createWithArray(originals,UndoCommand::DeleteMulti);
    auto ui=ed->m_editorUI;
    for(auto* e:old) {
        if(ui->m_selectedObject==e || (ui->m_selectedObjects && ui->m_selectedObjects->containsObject(e)))ui->deselectObject(e);
        ed->removeObject(e,true);
    }
    ed->addToUndoList(restore,false);
    ed->addToUndoList(UndoObject::createWithArray(added,UndoCommand::Paste),false);
    ui->updateButtons();
    ui->updateObjectInfoLabel();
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

std::string preparePulse(LevelEditorLayer* ed,Field field,Palette palette,int layer,FreeGroups& groups,PulsePlan& plan) {
    if(!ed->m_levelSettings)return "Could not read the level colors.";
    std::bitset<1000> used;
    auto reserve=[&](int id){if(id>0 && id<1000)used.set(id);};
    for(auto* o:CCArrayExt<GameObject*>(ed->getAllObjects())) {
        if(!o)continue;
        if(o->m_baseColor)reserve(o->m_baseColor->getColorMode());
        if(o->m_detailColor)reserve(o->m_detailColor->getColorMode());
        if(o->m_objectID==899)reserve(o->m_targetColor);
        if(auto* e=typeinfo_cast<EffectGameObject*>(o)) {
            reserve(e->m_copyColorID);
            if(o->m_objectID==1006 && e->m_pulseTargetType==0)reserve(e->m_targetGroupID);
        }
    }
    auto settings=ed->m_levelSettings->getSaveString();
    auto header=geode::utils::string::split(std::string_view(settings.c_str(),settings.size()),",");
    for(size_t k=0;k+1<header.size();k+=2)if(header[k]=="kS38") {
        for(auto& channel:geode::utils::string::split(header[k+1],"|")) {
            auto fields=geode::utils::string::split(channel,"_");
            for(size_t j=0;j+1<fields.size();j+=2)if(fields[j]=="6" || fields[j]=="9")
                reserve(geode::utils::numFromString<int>(fields[j+1]).unwrapOr(0));
        }
    }
    int next=999;
    for(int& id:plan.circuit.channels) {
        while(next>0 && used.test(next))--next;
        if(!next)return "Nine Circles needs four free color channels.";
        id=next--;
    }
    for(int& id:plan.circuit.phases)if(!(id=groups.next()))return "Nine Circles needs five more free groups.";
    if(!(plan.circuit.runGroup=groups.next()))return "Nine Circles needs five more free groups.";
    plan.build(palette,field,layer);
    return {};
}

class Placement {
    Ref<LevelEditorLayer> editor;
    Field field;
    FollowGroups follow;
    Sizes sizes;
    int layer;
    std::vector<Piece> art;
    PulsePlan pulse;
    Ref<CCArray> added=CCArray::create();
    size_t initial;
    bool committed=false;
public:
    Placement(LevelEditorLayer* ed,Field f,FollowGroups groups,Sizes s,int l,std::vector<Piece> pieces,PulsePlan effect)
      :editor(ed),field(f),follow(groups),sizes(s),layer(l),art(std::move(pieces)),pulse(std::move(effect)),initial(ed->getAllObjects()->count()) {
        auto controls=followRecords(field,follow,layer);
        pulse.records.insert(pulse.records.end(),controls.begin(),controls.end());
    }
    size_t count() const {return added->count();}
    size_t total() const {return art.size()+pulse.records.size();}
    bool advance() {
        auto* world=editor->getAllObjects();
        if(!world || world->count()!=initial+count())return false;
        size_t first=count(), end=std::min(first+192,total());

        std::string batch;
        batch.reserve((end-first)*160);
        for(size_t i=first;i<end;++i) {
            if(i>=art.size()){batch+=pulse.records[i-art.size()];continue;}
            auto const& p=art[i];
            auto kind=static_cast<size_t>(p.shape);

            fmt::format_to(std::back_inserter(batch),
                "1,{},2,{:.4f},3,{:.4f},6,{:.4f},4,{},20,{},24,{},25,{},128,{:.5f},129,{:.5f},"
                "96,1,64,1,67,1,121,1,57,{},",
                ids[kind],field.origin.x+p.x,field.origin.y+p.y,p.angle,
                int(p.shape==Shape::Fall),layer,int(ZLayer::B5),backOrder+p.depth,
                p.w/sizes[kind].width,p.h/sizes[kind].height,follow.memberships(p.depth==0));
            if(p.phase>=0) {
                int channel=pulse.circuit.channels[p.phase];
                fmt::format_to(std::back_inserter(batch),"21,{},22,{};",channel,channel);
            } else {
                auto hsv=tint(p.color);
                fmt::format_to(std::back_inserter(batch),"21,1011,22,1011,41,1,42,1,43,{},44,{};",hsv,hsv);
            }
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
    std::array<CCMenuItemSpriteExtra*,names.size()> tabs{};
    std::array<CCLayerColor*,2> swatches{};
    std::unique_ptr<Placement> job;
    ButtonSprite* pulseButton=nullptr;
    bool pulses=false;
    float elapsed=0;
    std::vector<std::pair<CCSprite*,int>> bands;

    void animate(float dt) {
        elapsed=std::fmod(elapsed+dt,4*pulseStep());
        std::array<Color,4> colors{};
        for(int i=0;i<4;++i)colors[i]=phaseColor(palette,i,elapsed);
        for(auto [sprite,phase]:bands) {
            auto c=colors[phase];
            sprite->setColor(ccc3(c.r,c.g,c.b));
        }
    }

    static int pack(Color c) {return (c.r<<16)|(c.g<<8)|c.b;}
    static Color unpack(int n) {return {(n>>16)&255,(n>>8)&255,n&255};}
    void redraw() {
        bands.clear();
        preview->removeAllChildren();
        for(auto const& p:panelArt(theme,palette,seed,pulses)) {
            auto k=size_t(p.shape);
            auto* s=CCSprite::createWithSpriteFrame(frames[k]);
            s->setScaleX(.4f*p.w/sizes[k].width);
            s->setScaleY(.4f*p.h/sizes[k].height);
            s->setPosition({p.x*.4f,p.y*.4f});
            s->setRotation(p.angle);
            s->setFlipX(p.shape==Shape::Fall);
            s->setColor(ccc3(p.color.r,p.color.g,p.color.b));
            preview->addChild(s);
            if(p.phase>=0)bands.emplace_back(s,p.phase);
        }
        if(pulses)animate(0);
        for(size_t i=0;i<tabs.size();++i)tabs[i]->setOpacity(i==size_t(theme)?255:146);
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
    void onPulse(CCObject*) {
        if(job)return;
        pulses=!pulses;
        Mod::get()->setSavedValue("nine-circles",pulses);
        pulseButton->setString(pulses?"Nine Circles ON":"Nine Circles OFF");
        if(pulses)scheduleUpdate();else unscheduleUpdate();
        redraw();
    }
    void onShuffle(CCObject*) {
        if(job)return;
        seed=(seed+1)%1000000;redraw();
    }
    void onApply(CCObject*) {
        auto ed=editor.lock();
        if(job || !ed || LevelEditorLayer::get()!=ed.data() || ed->m_playbackMode!=PlaybackMode::Not || ed->m_editorUI->m_isPaused)return;
        int layer=std::max<int>(0,ed->m_currentLayer);
        Field field{};
        GameObject* existing=nullptr;
        std::string error=ed->isLayerLocked(layer)?"Unlock the current editor layer first.":locate(ed.data(),field,sizes[0],existing);
        if(error.empty() && existing) {
            error=repairTracking(ed.data(),existing,field);
            if(error.empty()) {
                Notification::create("Background tracking updated",NotificationIcon::Success)->show();
                onClose(nullptr);
                return;
            }
        }
        FreeGroups groups(ed.data());
        FollowGroups follow{};
        if(error.empty()) {
            follow={groups.next(),groups.next(),groups.next(),groups.next()};
            if(!follow.art || !follow.center || !follow.loop || !follow.relay)error="The player-following background needs four free groups.";
        }
        PulsePlan pulse;
        if(error.empty() && pulses)error=preparePulse(ed.data(),field,palette,layer,groups,pulse);
        if(!error.empty()){FLAlertLayer::create("Background Maker",error,"OK")->show();return;}
        auto art=panelArt(theme,palette,seed,pulses);
        job=std::make_unique<Placement>(ed.data(),field,follow,sizes,layer,std::move(art),std::move(pulse));
        status->setString("Adding player-following background...");
        if(!pulses)scheduleUpdate();
    }
    void update(float dt) override {
        if(!job){if(pulses)animate(dt);return;}
        if(!job->advance()) {
            if(!pulses)unscheduleUpdate();
            job.reset();
            status->setString("Could not finish inserting. Try again.");
        } else if(job->count()==job->total()) {
            job->commit();job.reset();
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
        if(!Popup::init(304,268,"GJ_square05.png"))return false;
        editor=ed;setTitle("Background Maker");
        for(size_t k=0;k<ids.size();++k) {
            auto* name=ObjectToolbox::sharedState()->intKeyToFrame(ids[k]);
            frames[k]=name?CCSpriteFrameCache::sharedSpriteFrameCache()->spriteFrameByName(name):nullptr;
            if(!frames[k])return false;
            sizes[k]=frames[k]->getOriginalSize();
            if(sizes[k].width<=0 || sizes[k].height<=0)return false;
        }
        theme=static_cast<Theme>(std::clamp(Mod::get()->getSavedValue<int>("style",0),0,int(names.size())-1));
        seed=std::clamp(Mod::get()->getSavedValue<int>("variant",23),0,999999);
        pulses=Mod::get()->getSavedValue<bool>("nine-circles",false);
        loadColors();
        auto button=[&](char const* label,int w,float x,float y,SEL_MenuHandler action,int tag=0) {
            auto* sprite=ButtonSprite::create(label,w,0,.52f,true);
            auto* b=CCMenuItemSpriteExtra::create(sprite,this,action);
            b->setScale(.82f);b->setPosition({x,y});b->setTag(tag);m_buttonMenu->addChild(b);return b;
        };
        for(size_t i=0;i<tabs.size();++i)
            tabs[i]=button(names[i],93,58.f+94*(i%3),222.f-24*(i/3),menu_selector(BackgroundPopup::onTab),i);
        preview=CCNode::create();preview->setPosition({44,67});m_mainLayer->addChild(preview);
        for(int i=0;i<2;++i) {
            float x=34.f+i*56;
            auto* b=button(i?"Accent":"Sky",57,x,48,menu_selector(BackgroundPopup::onColor),i);
            swatches[i]=CCLayerColor::create({255,255,255,255},36,3);
            swatches[i]->setPosition({b->getContentSize().width*.5f-18,1});
            b->addChild(swatches[i],2);
        }
        auto* toggle=button(pulses?"Nine Circles ON":"Nine Circles OFF",119,177,48,menu_selector(BackgroundPopup::onPulse));
        pulseButton=static_cast<ButtonSprite*>(toggle->getNormalImage());
        button("Shuffle",69,263,48,menu_selector(BackgroundPopup::onShuffle));
        button("Apply",69,263,20,menu_selector(BackgroundPopup::onApply));
        auto* selected=ed->m_editorUI->getSelectedObjects();
        const char* hint=selected && selected->count()?"18 x 10  /  Follow P1 X in section":"18 x 10  /  Follow P1 X";
        status=CCLabelBMFont::create(hint,"bigFont.fnt");
        status->setScale(.33f);status->setPosition({119,20});m_mainLayer->addChild(status);
        redraw();if(pulses)scheduleUpdate();return true;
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
