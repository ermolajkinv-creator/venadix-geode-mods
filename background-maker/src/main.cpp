#include "pulse.hpp"
#include "picture.hpp"
#include <Geode/utils/file.hpp>
#include <Geode/utils/async.hpp>
#include <bitset>
#include <Geode/Geode.hpp>
#include "../../editor-layout/editor-menu.hpp"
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
    return o->getObjectZLayer()==ZLayer::B5 && o->m_zOrder>=backOrder && o->m_zOrder<=backOrder+imageTileDepth &&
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

float savedPanelHeight(GameObject* sky,CCSize square) {
    float actual=square.height*std::abs(sky->m_scaleY);
    for(float height:{landscapeHeight,previousPanelHeight,panelHeight})
        if(std::abs(height-actual)<.3f)return height;
    return 0.f;
}

// Version 1.4.1 used this distance and a separate trigger to undo it at runtime.
constexpr float previousInset=3*blockSize;

// Offset of the directly activated Move from the sky center in the editor.
float moveRelativeX(GameObject* sky,float height) {
    if(height>=previousPanelHeight)return -moveInset;
    return sky->m_groupCount==2 ? -panelWidth*.5f : 0.f;
}

// The 1.3.x sky also belonged to a pivot group, and its left edge was on the
// activation X. A freshly generated sky only needs the shared artwork group.
bool targetsSky(EffectGameObject* e,GameObject* sky) {
    for(int i=0;i<sky->m_groupCount;++i)if(sky->getGroupID(i)==e->m_targetGroupID)return true;
    return false;
}

EffectGameObject* findPlayerMove(LevelEditorLayer* ed,GameObject* sky,float height) {
    CCPoint position=sky->getPosition();
    position.x+=moveRelativeX(sky,height);
    position.y+=moveHeight-height*.5f;
    EffectGameObject* found=nullptr;
    for(auto* o:CCArrayExt<GameObject*>(ed->getAllObjects())) {
        if(!o || o->m_objectID!=901 || o->m_editorLayer!=sky->m_editorLayer || o->m_editorLayer2 || o->m_groupCount)continue;
        auto p=o->getPosition()-position;
        bool previousX=height==previousPanelHeight && std::abs(o->getPositionX()-sky->getPositionX()+previousInset)<.3f;
        if((std::abs(p.x)>.3f && !previousX) || std::abs(p.y)>.3f)continue;
        auto e=typeinfo_cast<EffectGameObject*>(o);
        if(!e || !targetsSky(e,sky) || e->m_isSpawnTriggered || e->m_isTouchTriggered ||
           !e->m_lockToPlayerX || e->m_lockToPlayerY || e->m_useMoveTarget)continue;
        if(found)return nullptr;
        found=e;
    }
    return found;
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
    // 1.3.x placed narrow sections early to fit its initial panel in front of P1.
    float legacyEntry=section ? std::max(0.f,std::min(section->left,(section->left+section->right-panelWidth)*.5f)) : 0.f;
    float sectionEntry=field.entry;
    for(auto* sky:skies) {
        auto p=sky->getPosition()+*offset;
        float height=savedPanelHeight(sky,square);
        if(!height || std::abs(square.width*std::abs(sky->m_scaleX)-panelWidth)>=.3f)continue;
        Point origin{p.x-panelWidth*.5f,p.y-height*.5f};
        float entry=p.x+moveRelativeX(sky,height);
        bool skySelection=!selected.empty() && !section;
        float expected=sky->m_groupCount==2 ? legacyEntry : sectionEntry;
        if(skySelection) {
            if(!selected.contains(sky))continue;
        } else if(std::abs(origin.y-field.origin.y)>=.3f ||
                  (std::abs(entry-expected)>=.3f && (height!=previousPanelHeight || std::abs(p.x-previousInset-expected)>=.3f)))continue;
        if(height>=previousPanelHeight) {
            auto* move=findPlayerMove(ed,sky,height);
            if(!move)return "Could not identify this background's Move. Check its triggers in the editor.";
            entry=move->getPositionX()+offset->x;
            if(!skySelection && std::abs(entry-expected)>=.3f)continue;
        }
        if(existing)return "Multiple backgrounds here. Select one sky to update.";
        field.origin=origin;
        field.entry=entry;
        existing=sky;
    }
    if(!selected.empty() && !section && !existing)return "Select level objects, a background sky or clear the selection.";
    return {};
}

class FreeGroups {
    LevelEditorLayer* editor;
    std::unordered_set<int> reserved;
public:
    explicit FreeGroups(LevelEditorLayer* ed):editor(ed){}
    int next() {
        int id=editor->getNextFreeGroupID(reserved);
        return id>0 && id<=9999 && reserved.insert(id).second?id:0;
    }
};

// Identify the stock 1.3.0 or 1.3.1 loop by its connections and editor positions.
// The Alpha gates and any independent Nine Circles circuit stay in the level.
bool collectLegacyLoop(LevelEditorLayer* ed,GameObject* sky,Field field,CCArray* old,int& art) {
    if(sky->m_groupCount!=2)return false;
    auto base=sky->getPosition()-CCPoint{panelWidth*.5f,landscapeHeight*.5f};
    base.y+=std::max(0.f,field.origin.y-60)-field.origin.y;
    auto close=[](float a,float b){return std::abs(a-b)<.3f;};
    std::vector<EffectGameObject*> controls;
    EffectGameObject* snap=nullptr;
    for(auto* o:CCArrayExt<GameObject*>(ed->getAllObjects())) {
        if(!o || o->m_editorLayer!=sky->m_editorLayer || o->m_editorLayer2)continue;
        if(o->m_objectID!=901 && o->m_objectID!=1268 && o->m_objectID!=1049 && o->m_objectID!=1616)continue;
        auto e=typeinfo_cast<EffectGameObject*>(o);
        if(!e || e->m_isTouchTriggered)continue;
        auto p=o->getPosition()-base;
        if(close(p.x,0) && close(p.y,24) && o->m_objectID==901 && o->m_groupCount==1 &&
           e->m_isMultiTriggered && e->m_isSpawnTriggered && e->m_isSilent && e->m_useMoveTarget && e->m_targetPlayer1 &&
           e->m_duration==0 && targetsSky(e,sky) && e->m_targetModCenterID!=e->m_targetGroupID &&
           (e->m_targetModCenterID==sky->getGroupID(0) || e->m_targetModCenterID==sky->getGroupID(1))) {
            if(snap)return false;
            snap=e;
        }
        controls.push_back(e);
    }
    if(!snap)return false;
    int loop=snap->getGroupID(0);
    art=snap->m_targetGroupID;
    bool relayVersion=snap->m_moveTargetMode==MoveTargetType::XOnly;
    if(!relayVersion && snap->m_moveTargetMode!=MoveTargetType::Both)return false;
    auto spawnTo=[](EffectGameObject* e,int target,float delay) {
        auto s=typeinfo_cast<SpawnTriggerGameObject*>(e);
        return s && (target==0 || s->m_targetGroupID==target) && std::abs(s->m_spawnDelay-delay)<.001f;
    };
    EffectGameObject *start=nullptr,*middle=nullptr,*repeat=nullptr,*toggle=nullptr,*stop=nullptr;
    for(auto* e:controls) {
        auto p=e->getPosition()-base;
        EffectGameObject** slot=nullptr;
        bool direct=!e->m_groupCount && !e->m_isSpawnTriggered;
        bool spawned=e->m_groupCount==1 && e->m_isSpawnTriggered && e->m_isMultiTriggered;
        if(close(p.x,0)) {
            if(close(p.y,12) && direct && spawnTo(e,loop,0))slot=&start;
            if(close(p.y,36) && spawned && e->getGroupID(0)==loop) {
                if(relayVersion ? (spawnTo(e,0,.01f) && e->m_targetGroupID>0 && e->m_targetGroupID!=loop) :
                    (e->m_objectID==901 && e->m_isSilent && e->m_lockToPlayerX && e->m_lockToPlayerY &&
                     e->m_targetGroupID==art && std::abs(e->m_duration-8.f)<.001f))slot=&middle;
            }
            if(close(p.y,48) && spawned && spawnTo(e,loop,relayVersion?0.f:8.f))slot=&repeat;
        } else if(p.x>0 && direct && e->m_targetGroupID==loop) {
            if(close(p.y,12) && e->m_objectID==1049 && !e->m_activateGroup)slot=&toggle;
            if(close(p.y,24) && e->m_objectID==1616)slot=&stop;
        }
        if(slot) {if(*slot)return false; *slot=e;}
    }
    if(!start || !middle || !repeat || repeat->getGroupID(0)!=(relayVersion?middle->m_targetGroupID:loop))return false;
    if(bool(toggle)!=bool(stop) || (toggle && !close(toggle->getPositionX(),stop->getPositionX())))return false;
    for(auto* e:{snap,start,middle,repeat,toggle,stop})if(e)old->addObject(e);
    return true;
}

// Copy the native record so group memberships, colors and editor edits survive an upgrade.
std::string rewriteRecord(LevelEditorLayer* ed,GameObject* object,
                          std::initializer_list<std::pair<std::string_view,float>> changes) {
    auto saved=object->getSaveString(ed);
    std::string_view record(saved.c_str(),saved.size());
    if(record.ends_with(';'))record.remove_suffix(1);
    auto fields=geode::utils::string::split(record,",");
    if(fields.size()<2 || fields.size()%2)return {};
    std::string out;
    for(size_t i=0;i<fields.size();i+=2) {
        if(std::none_of(changes.begin(),changes.end(),[&](auto& c){return c.first==fields[i];}))
            fmt::format_to(std::back_inserter(out),"{},{},",fields[i],fields[i+1]);
    }
    for(auto [key,value]:changes)fmt::format_to(std::back_inserter(out),"{},{:.5f},",key,value);
    out.back()=';';
    return out;
}

Color savedBaseColor(LevelEditorLayer* ed,GameObject* object) {
    auto color=ccc3(255,255,255);
    if(auto* base=object->m_baseColor) {
        int channel=base->getColorMode();
        if(channel!=static_cast<int>(GJColorIndex::White) && ed->m_effectManager)
            color=ed->m_effectManager->colorForIndex(channel);
        if(base->m_usesHSV)color=GameToolbox::transformColor(color,base->m_hsv);
    }
    return {color.r,color.g,color.b};
}

// Read the old panel itself, including custom colors and its actual Alpha gates.
// The popup may be on a different preset or have only the sky selected.
std::string addExistingGround(LevelEditorLayer* ed,GameObject* sky,int art,Field field,float height,
                              std::string& batch,size_t& expected) {
    GroundSample sample(savedBaseColor(ed,sky));
    auto offset=fileOffset(ed,sky);
    if(!offset)return "Could not locate the background's ground colors.";
    float worldEntry=field.entry-offset->x;
    float bottom=sky->getPosition().y-height*.5f;
    float gateY=std::max(0.f,field.origin.y-60)-offset->y;
    float squareWidth=panelWidth/std::abs(sky->m_scaleX), squareHeight=height/std::abs(sky->m_scaleY);
    std::optional<float> end;
    bool opens=false;
    for(auto* o:CCArrayExt<GameObject*>(ed->getAllObjects())) {
        if(!o)continue;
        auto pos=o->getPosition();
        if(o->m_objectID==1007 && o->m_editorLayer==sky->m_editorLayer && o->m_editorLayer2==0 &&
           !o->m_groupCount && std::abs(pos.y-gateY)<.3f) {
            auto e=typeinfo_cast<EffectGameObject*>(o);
            if(e && e->m_targetGroupID==art && !e->m_isSpawnTriggered && !e->m_isTouchTriggered && e->m_duration==0) {
                if(std::abs(pos.x-worldEntry)<.3f && e->m_opacity==1)opens=true;
                float x=pos.x+offset->x;
                if(x>field.entry && e->m_opacity==0 && (!end || x<*end))end=x;
            }
        }
        if(o->m_objectID!=ids[0] || !generated(o))continue;
        int depth=o->m_zOrder-backOrder;
        if(!sample.covers(depth,pos.x-sky->getPositionX(),pos.y-bottom,squareWidth*std::abs(o->m_scaleX),
                          squareHeight*std::abs(o->m_scaleY),o->getRotation()))continue;
        for(int i=0;i<o->m_groupCount;++i)if(o->getGroupID(i)==art) {
            sample.surface=savedBaseColor(ed,o);
            sample.depth=depth;
            break;
        }
    }
    field.exit=opens?end:std::nullopt;
    if(opens && !end)return "Could not find the end of the background section.";
    int group=field.exit?FreeGroups(ed).next():0;
    if(field.exit && !group)return "The section ground needs one free group.";
    auto records=groundRecords(field,sky->m_editorLayer,sample.colors(),group);
    for(auto& record:records)batch+=record;
    expected+=records.size();
    return {};
}

std::string repairTracking(LevelEditorLayer* ed,GameObject* sky,Field field,float height,int time) {
    int layer=sky->m_editorLayer;
    if(ed->isLayerLocked(layer))return "Unlock the background's editor layer first.";
    auto originals=CCArray::create();
    bool oldLayout=height==landscapeHeight;
    bool resize=height!=panelHeight;
    float shift=moveRelativeX(sky,height)+moveInset;
    std::string batch;
    int art=0;
    if(auto move=findPlayerMove(ed,sky,height)) {
        art=move->m_targetGroupID;
        shift=(move->getPositionX()-sky->getPositionX())+moveInset;
        if(!oldLayout || sky->m_groupCount==2) {
            // Only remove a stock alignment belonging to this panel.
            float offset=oldLayout ? panelWidth*.5f : previousInset;
            auto position=move->getPosition()-CCPoint{blockSize,oldLayout?0.f:moveHeight+blockSize};
            EffectGameObject* align=nullptr;
            for(auto* o:CCArrayExt<GameObject*>(ed->getAllObjects())) {
                if(!o || o->m_objectID!=901 || o->m_editorLayer!=layer || o->m_editorLayer2 || o->m_groupCount)continue;
                auto d=o->getPosition()-position;
                if(std::abs(d.x)>.3f || std::abs(d.y)>.3f)continue;
                auto e=typeinfo_cast<EffectGameObject*>(o);
                if(!e || e->m_targetGroupID!=art || !e->m_isSilent || e->m_duration!=0 ||
                   e->m_lockToPlayerX || e->m_isSpawnTriggered || e->m_isTouchTriggered ||
                   std::abs(e->m_moveOffset.x+offset)>.3f || std::abs(e->m_moveOffset.y)>.3f)continue;
                if(align)return "Multiple alignment triggers. Check the background in the editor.";
                align=e;
            }
            if(oldLayout && !align)return "Could not identify the old alignment trigger.";
            if(align)originals->addObject(align);
        }
        if(!resize && std::abs(shift)<.3f && !originals->count() && std::abs(move->m_duration-time/100.f)<.0001f)return {};
        batch=rewriteRecord(ed,move,{{"10",time/100.f}});
        if(batch.empty())return "Could not read the Move trigger.";
        originals->addObject(move);
    } else {
        if(!oldLayout || !collectLegacyLoop(ed,sky,field,originals,art))
            return "Could not identify this background's Move. Check its triggers in the editor.";
        batch=playerMove(field,art,layer,time);
    }
    size_t expected=1;
    auto artwork=CCArray::create();
    if(resize) {
        auto resizedSky=rewriteRecord(ed,sky,{{"2",field.entry+moveInset},{"3",field.origin.y+panelHeight*.5f},
                                             {"128",sky->m_scaleX},{"129",sky->m_scaleY*panelHeight/height}});
        if(resizedSky.empty())return "Could not read the background sky.";
        originals->addObject(sky);
        batch+=resizedSky;
        ++expected;
        if(auto error=addExistingGround(ed,sky,art,field,height,batch,expected);!error.empty())return error;
    }
    if(std::abs(shift)>=.3f) {
        if(!resize)artwork->addObject(sky);
        for(auto* o:CCArrayExt<GameObject*>(ed->getAllObjects())) {
            if(!o || o==sky || !generated(o))continue;
            for(int i=0;i<o->m_groupCount;++i)if(o->getGroupID(i)==art) {
                if(o->m_objectID==ids[0] && o->m_zOrder==backOrder)
                    return "Two skies share this group. Give each background its own group first.";
                if(ed->isLayerLocked(o->m_editorLayer))return "Unlock the background artwork first.";
                artwork->addObject(o);break;
            }
        }
    }
    auto added=ed->createObjectsFromString(batch.c_str(),true,false);
    if(!added || added->count()!=expected) {
        if(added)for(auto* o:CCArrayExt<GameObject*>(added))ed->removeObject(o,true);
        return "Could not update the background. Try again.";
    }
    if(artwork->count()) {
        auto undo=UndoObject::createWithTransformObjects(artwork,UndoCommand::Transform);
        for(auto* o:CCArrayExt<GameObject*>(artwork))ed->m_editorUI->moveObject(o,{shift,0.f});
        ed->addToUndoList(undo,false);
    }
    auto restore=UndoObject::createWithArray(originals,UndoCommand::DeleteMulti);
    auto ui=ed->m_editorUI;
    for(auto* e:CCArrayExt<GameObject*>(originals)) {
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
    int artGroup;
    Sizes sizes;
    int layer;
    std::vector<Piece> art;
    PulsePlan pulse;
    Ref<CCArray> added=CCArray::create();
    size_t initial;
    bool committed=false;
    Ref<CCArray> oldPicture=CCArray::create();
public:
    Placement(LevelEditorLayer* ed,Field f,int group,int groundGroup,int time,Sizes s,int l,std::vector<Piece> pieces,PulsePlan effect,bool picture=false,bool reuse=false)
      :editor(ed),field(f),artGroup(group),sizes(s),layer(l),art(std::move(pieces)),pulse(std::move(effect)),initial(ed->getAllObjects()->count()) {
        if(reuse) {
            for(auto* obj:CCArrayExt<GameObject*>(ed->getAllObjects())) {
                if(!obj || obj->m_objectID!=ids[0] || obj->getObjectZLayer()!=ZLayer::B5 ||
                   obj->m_editorLayer!=layer || obj->m_groupCount!=1 || obj->getGroupID(0)!=artGroup) continue;
                if(obj->m_zOrder==backOrder+imageMatteDepth || obj->m_zOrder==backOrder+imageTileDepth)
                    oldPicture->addObject(obj);
            }
            return;
        }
        if(!picture) {
            auto ground=groundRecords(field,layer,groundColors(art),groundGroup);
            pulse.records.insert(pulse.records.end(),ground.begin(),ground.end());
        }
        auto controls=followRecords(field,artGroup,layer,time);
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
                p.w/sizes[kind].width,p.h/sizes[kind].height,artGroup);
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
        if(oldPicture->count()) {
            auto undo=UndoObject::createWithArray(oldPicture,UndoCommand::DeleteMulti);
            for(auto* obj:CCArrayExt<GameObject*>(oldPicture.data())) {
                if(editor->m_editorUI->m_selectedObject==obj || (editor->m_editorUI->m_selectedObjects && editor->m_editorUI->m_selectedObjects->containsObject(obj)))
                    editor->m_editorUI->deselectObject(obj);
                editor->removeObject(obj,true);
            }
            editor->addToUndoList(undo,false);
        }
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
    async::TaskHolder<file::PickResult> filePicker;
    async::TaskHolder<std::pair<std::vector<Piece>,std::string>> decode;
    std::vector<Piece> picture;
    CCMenuItemSpriteExtra* photoButton=nullptr;
    bool reading=false;
    bool keepMove=false;
    std::array<CCMenuItemSpriteExtra*,4> sceneControls{};
    CCLabelBMFont* timeCaption=nullptr;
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
    Slider* timeSlider=nullptr;
    CCLabelBMFont* timeLabel=nullptr;
    int moveTime=defaultMoveTime;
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
        auto art=picture.empty()?panelArt(theme,palette,seed,pulses):picture;
        auto ground=groundColors(art);
        for(int i=0;picture.empty() && i<2;++i) {
            auto c=ground[i];
            auto strip=CCLayerColor::create(ccc4(c.r,c.g,c.b,255),panelWidth*.4f,3);
            strip->setPosition({0.f,-3.f*(1+i)});
            preview->addChild(strip);
        }
        for(auto const& p:art) {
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
        for(size_t i=0;i<tabs.size();++i)tabs[i]->setOpacity(picture.empty() && i==size_t(theme)?255:146);
        photoButton->setOpacity(picture.empty()?146:255);
        for(auto control:sceneControls) control->setVisible(picture.empty());
        bool editTime=picture.empty() || !keepMove;
        timeSlider->setVisible(editTime);
        timeCaption->setVisible(editTime);
        timeLabel->setVisible(editTime);
        for(int i=0;i<2;++i) {
            auto c=i?palette.accent:palette.sky;
            swatches[i]->setColor(ccc3(c.r,c.g,c.b));
        }
    }
    void onPhoto(CCObject*) {
        if(job || reading) return;
        file::FilePickOptions options;
        options.filters.push_back({"Images",{"*.png","*.jpg","*.jpeg"}});
        reading=true;
        filePicker.spawn(file::pick(file::PickMode::OpenFile,std::move(options)),[this](file::PickResult r) {
            if(!r || !r.unwrap()) {
                reading=false;
                if(!r) FLAlertLayer::create("Image",r.unwrapErr(),"OK")->show();
                return;
            }
            status->setString("Reading image...");
            auto path=r.unwrap()->native();
            using Result=std::pair<std::vector<Piece>,std::string>;
            decode.spawn(async::runtime().spawnBlocking<Result>([path=std::move(path), budget=Mod::get()->getSettingValue<int64_t>("photo-budget")] {
                auto loaded=mosaic::load(path);
                return Result{loaded.error.empty()?pictureArt(std::move(loaded.image), budget):std::vector<Piece>{},loaded.error};
            }),[this](Result result) {
                reading=false;
                if(result.first.empty()) {
                    status->setString("Choose another PNG or JPEG.");
                    FLAlertLayer::create("Image",result.second.empty()?"Could not read this picture.":result.second,"OK")->show();
                    return;
                }
                auto ed=editor.lock();
                if(!ed) return;
                Field field{};
                GameObject* existing=nullptr;
                keepMove=locate(ed.data(),field,sizes[0],existing).empty() && existing;
                picture=std::move(result.first);
                redraw();
                status->setString(keepMove?"Photo  /  keeps current Move":fmt::format("Photo  /  {} shapes",picture.size()).c_str());
            });
        });
    }
    void onTab(CCObject* sender) {
        if(job)return;
        auto t=static_cast<Theme>(static_cast<CCNode*>(sender)->getTag());
        if(reading || (theme==t && picture.empty()))return;
        picture.clear();status->setString("18 x 11.5  /  Follow P1 X");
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
        if(job || reading || !picture.empty())return;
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
        if(job || reading || !picture.empty())return;
        pulses=!pulses;
        Mod::get()->setSavedValue("nine-circles",pulses);
        pulseButton->setString(pulses?"Nine Circles ON":"Nine Circles OFF");
        if(pulses)scheduleUpdate();else unscheduleUpdate();
        redraw();
    }
    void onMoveTime(CCObject* sender) {
        if(job)return;
        moveTime=sliderTime(static_cast<SliderThumb*>(sender)->getValue());
        timeLabel->setString(fmt::format("{:.2f} s",moveTime/100.).c_str());
    }
    void onShuffle(CCObject*) {
        if(job || reading || !picture.empty())return;
        seed=(seed+1)%1000000;redraw();
    }
    void onApply(CCObject*) {
        auto ed=editor.lock();
        if(job || reading || !ed || LevelEditorLayer::get()!=ed.data() || ed->m_playbackMode!=PlaybackMode::Not || ed->m_editorUI->m_isPaused)return;
        int layer=std::max<int>(0,ed->m_currentLayer);
        Field field{};
        GameObject* existing=nullptr;
        std::string error=ed->isLayerLocked(layer)?"Unlock the current editor layer first.":locate(ed.data(),field,sizes[0],existing);
        if(error.empty() && !picture.empty()) {
            FreeGroups groups(ed.data());
            int group=0;
            auto art=picture;
            if(existing) {
                layer=existing->m_editorLayer;
                auto move=findPlayerMove(ed.data(),existing,savedPanelHeight(existing,sizes[0]));
                if(move) group=move->m_targetGroupID;
                if(!group || ed->isLayerLocked(layer)) error="Select an unlocked background with its Follow Move.";
            } else {
                group=groups.next();
                auto sky=art.front();sky.depth=0;art.insert(art.begin(),sky);
            }
            if(!group || !error.empty()) {
                FLAlertLayer::create("Image",error.empty()?"One free group is needed.":error,"OK")->show();return;
            }
            job=std::make_unique<Placement>(ed.data(),field,group,0,moveTime,sizes,layer,std::move(art),PulsePlan{},true,existing!=nullptr);
            timeSlider->disableSlider();scheduleUpdate();status->setString("Adding photo...");return;
        }
        if(error.empty() && existing) {
            error=repairTracking(ed.data(),existing,field,savedPanelHeight(existing,sizes[0]),moveTime);
            if(error.empty()) {
                Mod::get()->setSavedValue("move-time-centiseconds",moveTime);
                Notification::create("Background updated",NotificationIcon::Success)->show();
                onClose(nullptr);
                return;
            }
        }
        FreeGroups groups(ed.data());
        int group=error.empty()?groups.next():0;
        if(error.empty() && !group)error="The background needs one free group.";
        int groundGroup=error.empty() && field.exit?groups.next():0;
        if(error.empty() && field.exit && !groundGroup)error="The section ground needs one more free group.";
        PulsePlan pulse;
        if(error.empty() && pulses)error=preparePulse(ed.data(),field,palette,layer,groups,pulse);
        if(!error.empty()){FLAlertLayer::create("Background Maker",error,"OK")->show();return;}
        auto art=panelArt(theme,palette,seed,pulses);
        job=std::make_unique<Placement>(ed.data(),field,group,groundGroup,moveTime,sizes,layer,std::move(art),std::move(pulse));
        timeSlider->disableSlider();
        status->setString("Adding background...");
        if(!pulses)scheduleUpdate();
    }
    void update(float dt) override {
        if(!job){if(pulses)animate(dt);return;}
        if(!job->advance()) {
            if(!pulses)unscheduleUpdate();
            job.reset();
            timeSlider->enableSlider();
            status->setString("Could not finish inserting. Try again.");
        } else if(job->count()==job->total()) {
            job->commit();job.reset();
            Mod::get()->setSavedValue("move-time-centiseconds",moveTime);
            Mod::get()->setSavedValue("style",int(theme));
            Mod::get()->setSavedValue("variant",int(seed));
            Notification::create("Background added",NotificationIcon::Success)->show();
            onClose(nullptr);
        } else status->setString(fmt::format("Placing {} / {}   -   close to cancel",job->count(),job->total()).c_str());
    }
    void onClose(CCObject* sender) override {
        filePicker.cancel();decode.cancel();unscheduleUpdate();job.reset();Popup::onClose(sender);
    }
    bool setup(LevelEditorLayer* ed) {
        if(!Popup::init(304,268,"GJ_square05.png"))return false;
        editor=ed;setTitle("Winter Background Maker");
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
            tabs[i]=button(names[i],78,42.f+73*(i%4),222.f-24*(i/4),menu_selector(BackgroundPopup::onTab),i);
        photoButton=button("Image...",78,261,198,menu_selector(BackgroundPopup::onPhoto));
        preview=CCNode::create();preview->setScale(.72f);preview->setPosition({74,88});m_mainLayer->addChild(preview);
        moveTime=std::clamp(Mod::get()->getSavedValue<int>("move-time-centiseconds",defaultMoveTime),0,maxMoveTime);
        auto* selection=ed->m_editorUI->getSelectedObjects();
        if(selection && selection->count()==1) {
            auto* sky=static_cast<GameObject*>(selection->objectAtIndex(0));
            if(sky && generated(sky) && sky->m_objectID==ids[0] && sky->m_zOrder==backOrder)
                if(auto move=findPlayerMove(ed,sky,savedPanelHeight(sky,sizes[0]));move && std::isfinite(move->m_duration))
                    moveTime=int(std::lround(std::clamp(move->m_duration,0.f,maxMoveTime/100.f)*100));
        }
        timeCaption=CCLabelBMFont::create("Move Time","goldFont.fnt");
        timeCaption->setScale(.47f);timeCaption->setPosition({47,72});m_mainLayer->addChild(timeCaption);
        timeLabel=CCLabelBMFont::create(fmt::format("{:.2f} s",moveTime/100.).c_str(),"bigFont.fnt");
        timeLabel->setScale(.42f);timeLabel->setPosition({264,72});m_mainLayer->addChild(timeLabel);
        timeSlider=Slider::create(this,menu_selector(BackgroundPopup::onMoveTime),.70f);
        timeSlider->setID("move-time-slider"_spr);
        timeSlider->setPosition({153,72});timeSlider->setValue(sliderPosition(moveTime));
        timeSlider->setLiveDragging(true);m_mainLayer->addChild(timeSlider);
        for(int i=0;i<2;++i) {
            float x=34.f+i*56;
            auto* b=button(i?"Accent":"Sky",57,x,48,menu_selector(BackgroundPopup::onColor),i);
            sceneControls[i]=b;
            swatches[i]=CCLayerColor::create({255,255,255,255},36,3);
            swatches[i]->setPosition({b->getContentSize().width*.5f-18,1});
            b->addChild(swatches[i],2);
        }
        auto* toggle=button(pulses?"Nine Circles ON":"Nine Circles OFF",119,177,48,menu_selector(BackgroundPopup::onPulse));
        sceneControls[2]=toggle;
        pulseButton=static_cast<ButtonSprite*>(toggle->getNormalImage());
        sceneControls[3]=button("Shuffle",69,263,48,menu_selector(BackgroundPopup::onShuffle));
        button("Apply",69,263,20,menu_selector(BackgroundPopup::onApply));
        auto* selected=ed->m_editorUI->getSelectedObjects();
        const char* hint=selected && selected->count()?"18 x 11.5  /  Follow P1 X in section":"18 x 11.5  /  Follow P1 X";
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
        auto* item=CCMenuItemSpriteExtra::create(ButtonSprite::create("BG",.52f),this,menu_selector(BackgroundMakerEditor::onBackground));
        item->setScale(.80f);menu->addChild(item);
        menu->setVisible(m_fields->visible);venadix::editor_menu::add(this,menu);return true;
    }
    void showUI(bool show) {
        EditorUI::showUI(show);m_fields->visible=show;
        if(auto* menu=getChildByID("background-menu"_spr))menu->setVisible(show);
    }
    void onBackground(CCObject*) {
        if(m_editorLayer && !m_isPaused && m_editorLayer->m_playbackMode==PlaybackMode::Not)BackgroundPopup::open(m_editorLayer);
    }
};
