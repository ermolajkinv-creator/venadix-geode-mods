#include "room.hpp"
#include <Geode/Geode.hpp>
#include <Geode/modify/EditorPauseLayer.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/ui/TextInput.hpp>
#include <Geode/utils/async.hpp>
#include <Geode/utils/web.hpp>
#include <chrono>
#include <unordered_map>
#include <unordered_set>

using namespace geode::prelude;
using namespace std::chrono_literals;
namespace {
using Clock=std::chrono::steady_clock;
struct Binding {room::Key key; int unique; std::string last;};

std::string saved(GameObject* obj, LevelEditorLayer* editor) {
    auto str=obj->getSaveString(editor);
    std::string s(str.data(),str.size());
    while(!s.empty() && s.back()==';')s.pop_back();
    return s;
}
// Treat the same key/value pairs in different serialization orders as one initial object.
std::string signature(std::string const& record) {
    std::vector<std::string_view> pairs;
    std::string_view text(record);
    for(size_t start=0;start<text.size();){
        auto keyEnd=text.find(',',start);
        if(keyEnd==text.npos)return record;
        auto end=text.find(',',keyEnd+1);
        pairs.push_back(text.substr(start,end==text.npos?text.size()-start:end-start));
        if(end==text.npos)break;
        start=end+1;
    }
    std::sort(pairs.begin(),pairs.end());
    std::string result;
    for(auto pair:pairs){result+=pair;result+=';';}
    return result;
}
// All positions are in editor-world coordinates, the same space as the presence overlay.
struct PartnerCamera {
    struct View { CCPoint center; float zoom; };
    std::optional<View> previous;
    std::optional<CCPoint> target;
    Clock::time_point lastActivity{};
    bool following=false;

    static bool available(LevelEditorLayer* ed) {
        return ed && ed->m_objectLayer && ed->m_editorUI && !ed->m_editorUI->m_isPaused &&
            ed->m_playbackMode==PlaybackMode::Not;
    }
    bool recent(Clock::time_point now) const {
        return target && now-lastActivity<30s;
    }
    static CCPoint screenCenter() {
        auto size=CCDirector::get()->getWinSize();
        return {size.width*.5f,size.height*.5f};
    }
    static void centerOn(LevelEditorLayer* ed,CCPoint point) {
        auto* layer=ed->m_objectLayer;
        layer->setPosition(screenCenter()-point*layer->getScale());
        ed->m_editorUI->constrainGameLayerPosition();
        ed->m_editorUI->updateSlider();
    }
    bool visit(LevelEditorLayer* ed,bool follow,Clock::time_point now) {
        if(!available(ed) || !recent(now))return false;
        auto* layer=ed->m_objectLayer;
        float zoom=layer->getScale();
        if(!std::isfinite(zoom) || zoom<=0)return false;
        if(!previous){
            auto origin=(screenCenter()-layer->getPosition())/zoom;
            if(!std::isfinite(origin.x) || !std::isfinite(origin.y))return false;
            previous=View{origin,zoom};
        }
        following=follow;
        centerOn(ed,*target);
        return true;
    }
    void observe(LevelEditorLayer* ed,room::Presence const& p,Clock::time_point now) {
        if(!p.valid() || (!p.pointing && !p.selected))return;
        CCPoint next=p.pointing?CCPoint{p.x,p.y}:CCPoint{(p.left+p.right)*.5f,(p.bottom+p.top)*.5f};
        bool moved=!target || next.x!=target->x || next.y!=target->y;
        target=next;
        lastActivity=now;
        if(moved && following && available(ed))centerOn(ed,next);
    }
    void resumeOwnView(LevelEditorLayer* ed) {
        if(!available(ed) || !previous)return;
        following=false;
        if(ed->m_objectLayer->getScale()!=previous->zoom)ed->m_editorUI->updateZoom(previous->zoom);
        centerOn(ed,previous->center);
        previous.reset();
    }
};

struct Session : CCObject {
    WeakRef<LevelEditorLayer> owner;
    bool host=false, initialized=false;
    std::string code, relay, message;
    room::Document doc;
    uint64_t peer=0, peerAck=0, received=0, step=0;
    std::unordered_map<GameObject*,Binding> local;
    std::map<room::Key,GameObject*> byKey;
    room::Hash txKey{},rxKey{};
    std::string sendUrl, readUrl;
    async::TaskHolder<web::WebResponse> sendTask,readTask;
    std::optional<room::Packet> inbox;
    Clock::time_point nextSend{},nextRead{},lastPeer{};
    uint64_t sentRevision=0,sentAck=0;
    uint64_t sentPeer=0;
    size_t selectedStep=0;
    int touchID=-1;
    CCPoint pointer{};
    Ref<CCDrawNode> overlay;
    PartnerCamera camera;
    room::Presence sentPresence{}, shownPresence{};
    Clock::time_point nextSurvey{}, lastSend{}, pointerUntil{}, overlayUntil{};
    static Session& get(){static auto* value=new Session;return *value;}

    void setCameraMenu(bool visible) {
        auto ed=owner.lock();
        if(ed && ed->m_editorUI)
            if(auto* menu=ed->m_editorUI->getChildByIDRecursive("partner-menu"_spr))
                menu->setVisible(visible);
    }
    void stop(std::string reason={}) {
        setCameraMenu(false);
        camera={};
        if(!code.empty())CCDirector::get()->getScheduler()->unscheduleSelector(schedule_selector(Session::tick),this);
        readTask.cancel();sendTask.cancel();inbox.reset();local.clear();byKey.clear();
        owner=WeakRef<LevelEditorLayer>(nullptr);doc={};code.clear();peer=peerAck=received=step=sentRevision=sentAck=0;
        if(overlay){overlay->removeFromParent();overlay=nullptr;}
        sentPresence={};shownPresence={};touchID=-1;selectedStep=sentPeer=0;
        nextSurvey=lastSend=pointerUntil=overlayUntil={};
        nextRead=nextSend=lastPeer={};message=std::move(reason);
    }

    bool start(LevelEditorLayer* editor,bool asHost,std::string key) {
        stop();
        relay=Mod::get()->getSettingValue<std::string>("relay");
        while(!relay.empty() && relay.back()=='/')relay.pop_back();
        if(!relay.starts_with("https://") || relay.size()<=8 || relay.find_first_of("?# @\r\n")!=relay.npos) {
            message="Set a valid HTTPS Piping Server in mod settings.";return false;
        }
        uint64_t actor=0;
        if(key.empty() || RAND_bytes(reinterpret_cast<unsigned char*>(&actor),sizeof(actor))!=1 || !actor){
            message="Could not create the room key.";return false;
        }
        host=asHost;initialized=asHost;owner=editor;code=std::move(key);doc.author=actor;
        setCameraMenu(true);
        sendUrl=relay+room::route(code,host);readUrl=relay+room::route(code,!host);
        txKey=room::derive(code,host?"h-key":"g-key");rxKey=room::derive(code,host?"g-key":"h-key");
        message=host?"Waiting for a friend to enter the code.":"Waiting for the host...";
        CCDirector::get()->getScheduler()->scheduleSelector(schedule_selector(Session::tick),this,.05f,false);
        return true;
    }

    void remember(GameObject* obj,room::Key key,std::string text) {
        local.emplace(obj,Binding{key,obj->m_uniqueID,std::move(text)});byKey[key]=obj;
    }
    bool capture(GameObject* obj,Binding& b,LevelEditorLayer* ed) {
        auto s=saved(obj,ed);
        if(s.empty() || !room::validObject(s))return false;
        if(s!=b.last){doc.edit(b.key,s);b.last=std::move(s);}
        return true;
    }
    // Serialize changed candidates in slices. Before applying a peer's edit we always
    // capture the current local value for that same object, even outside this slice.
    bool survey(LevelEditorLayer* ed) {
        auto* objects=ed->getAllObjects();
        if(!objects || objects->count()>room::maxObjects)return false;
        std::unordered_set<GameObject*> seen;
        size_t const total=objects->count();
        size_t const first=total?step%total:0;
        size_t i=0;
        for(auto* obj:CCArrayExt<GameObject*>(objects)){
            bool sample=(i++ + total - first)%std::max<size_t>(1,total)<512;
            if(obj->m_objectID<=0 || !seen.insert(obj).second)continue;
            auto it=local.find(obj);
            if(it!=local.end() && it->second.unique!=obj->m_uniqueID) {
                doc.edit(it->second.key,{});byKey.erase(it->second.key);local.erase(it);it=local.end();
            }
            if(it==local.end()){
                auto s=saved(obj,ed);
                if(s.empty()||!room::validObject(s))return false;
                auto k=doc.nextKey();doc.edit(k,s);remember(obj,k,std::move(s));
            }else if(sample && !capture(obj,it->second,ed))return false;
        }
        step=total?(first+512)%total:0;
        for(auto it=local.begin();it!=local.end();){
            if(seen.contains(it->first)){++it;continue;}
            doc.edit(it->second.key,{});byKey.erase(it->second.key);it=local.erase(it);
        }
        return doc.entries.size()<=room::maxObjects;
    }

    bool apply(LevelEditorLayer* ed,room::Packet const& p,bool bootstrap) {
        std::map<std::string,std::vector<GameObject*>> matching;
        if(bootstrap){
            auto* objects=ed->getAllObjects();
            if(!objects || objects->count()>room::maxObjects)return false;
            for(auto* obj:CCArrayExt<GameObject*>(objects))if(obj->m_objectID>0)matching[signature(saved(obj,ed))].push_back(obj);
        }
        bool changed=false;
        auto* ui=ed->m_editorUI;
        for(auto const& c:p.changes){
            auto known=byKey.find(c.key);
            auto* old=known==byKey.end()?nullptr:known->second;
            if(old && !capture(old,local.at(old),ed))return false;
            if(!doc.newer(c))continue;
            if(bootstrap && !old && !c.object.empty()){
                auto it=matching.find(signature(c.object));
                if(it!=matching.end()&&!it->second.empty()){
                    auto* obj=it->second.back();it->second.pop_back();remember(obj,c.key,saved(obj,ed));doc.accept(c);continue;
                }
            }
            if(!doc.entries.contains(c.key) && doc.entries.size()>=room::maxObjects)return false;
            if(old && local.at(old).last==c.object){doc.accept(c);continue;}
            GameObject* fresh=nullptr;
            if(!c.object.empty()){
                // Create before removing the old value, so a rejected object cannot erase the original.
                auto* made=ed->createObjectsFromString((c.object+";").c_str(),true,false);
                if(!made || made->count()!=1)return false;
                fresh=static_cast<GameObject*>(made->objectAtIndex(0));
            }
            if(old){
                if(ui && (ui->m_selectedObject==old || (ui->m_selectedObjects && ui->m_selectedObjects->containsObject(old))))
                    ui->deselectObject(old);
                byKey.erase(c.key);local.erase(old);ed->removeObject(old,true);
            }
            if(fresh)remember(fresh,c.key,saved(fresh,ed));
            doc.accept(c);changed=true;
        }
        if(changed && ui){ui->updateButtons();ui->updateObjectInfoLabel();}
        return true;
    }

    void touch(EditorUI* ui,CCTouch* t,bool begin,bool end) {
        if(code.empty())return;
        auto ed=owner.lock();
        if(!ed || ui!=ed->m_editorUI || ed->m_playbackMode!=PlaybackMode::Not)return;
        if(begin)camera.following=false;
        if(begin && touchID<0)touchID=t->getID();
        if(touchID!=t->getID())return;
        pointer=ed->m_objectLayer->convertToNodeSpace(t->getLocation());
        if(end){touchID=-1;pointerUntil=Clock::now()+180ms;}
    }
    room::Presence activity(LevelEditorLayer* ed,Clock::time_point now) {
        room::Presence p;
        if(!ed->m_editorUI || ed->m_editorUI->m_isPaused)return p;
        if(touchID>=0 || now<pointerUntil){
            p.pointing=true;p.x=pointer.x;p.y=pointer.y;
        }
        auto* ui=ed->m_editorUI;
        auto* focus=ui->m_selectedObject;
        if(!focus && ui->m_selectedObjects && ui->m_selectedObjects->count())
            focus=static_cast<GameObject*>(ui->m_selectedObjects->objectAtIndex(0));
        if(focus){
            auto r=focus->getObjectRect();
            p.selected=true;
            p.left=r.getMinX();p.bottom=r.getMinY();p.right=r.getMaxX();p.top=r.getMaxY();
        }
        return p.valid()?p:room::Presence{};
    }
    void show(LevelEditorLayer* ed,room::Presence const& v) {
        if(v==shownPresence)return;
        shownPresence=v;
        if(!v.selected && !v.pointing){if(overlay)overlay->clear();return;}
        if(!overlay){
            overlay=CCDrawNode::create();
            if(!overlay)return;
            ed->m_objectLayer->addChild(overlay,10000);
        }
        overlay->clear();
        ccColor4F ink{.25f,1.f,.87f,1.f};
        auto line=[&](float x,float y,float u,float w){
            overlay->drawSegment({x,y},{u,w},.8f,ink);
        };
        if(v.selected){
            float l=v.left-2,b=v.bottom-2,r=v.right+2,t=v.top+2;
            line(l,b,r,b);line(r,b,r,t);line(r,t,l,t);line(l,t,l,b);
        }
        if(v.pointing){
            line(v.x-6,v.y,v.x+6,v.y);line(v.x,v.y-6,v.x,v.y+6);
        }
    }
    bool captureSelection(LevelEditorLayer* ed) {
        auto* ui=ed->m_editorUI;
        if(!ui)return true;
        auto sample=[&](GameObject* obj){
            auto it=local.find(obj);
            if(it==local.end() || it->second.unique!=obj->m_uniqueID){nextSurvey={};return true;}
            return capture(obj,it->second,ed);
        };
        if(ui->m_selectedObject && !sample(ui->m_selectedObject))return false;
        auto* many=ui->m_selectedObjects;
        if(!many || !many->count()){selectedStep=0;return true;}
        size_t count=many->count(), budget=std::min(count,size_t(64));
        for(size_t i=0;i<budget;++i){
            auto* obj=static_cast<GameObject*>(many->objectAtIndex((selectedStep+i)%count));
            if(obj!=ui->m_selectedObject && !sample(obj))return false;
        }
        selectedStep=(selectedStep+budget)%count;
        return true;
    }

    void tick(float) {
        auto ed=owner.lock();
        if(!ed || ed.data()!=LevelEditorLayer::get()){stop();return;}
        if(ed->m_playbackMode!=PlaybackMode::Not){
            camera.following=false;camera.target.reset();
            show(ed.data(),{});touchID=-1;pointerUntil={};return;
        }
        auto now=Clock::now();
        if(!camera.recent(now) || !PartnerCamera::available(ed.data()))camera.following=false;
        if(now>=overlayUntil)show(ed.data(),{});
        if(initialized){
            // Refresh membership before any incoming edit can dereference a
            // binding. Presence-only heartbeats do not rescan the whole level.
            bool applyEdits=inbox && inbox->revision>received && !inbox->changes.empty();
            if(now>=nextSurvey || applyEdits){
                if(!survey(ed.data())){stop("Sync stopped: object limit or unsupported object data.");return;}
                nextSurvey=now+250ms;
            }
            if(!captureSelection(ed.data())){stop("Sync stopped: unsupported selected object.");return;}
        }
        if(inbox){
            auto p=std::move(*inbox);inbox.reset();
            if(p.author!=doc.author && (!peer || peer==p.author)){
                peer=p.author;lastPeer=now;
                if(p.ackFor==doc.author && p.ack<=doc.revision)peerAck=std::max(peerAck,p.ack);
                if(p.revision>received && (initialized || p.full)){
                    if(!apply(ed.data(),p,!initialized)){
                        stop("Sync stopped: the editor could not apply a shared object.");return;
                    }
                    initialized=true;received=p.revision;
                }
                if(p.presence){
                    camera.observe(ed.data(),*p.presence,now);
                    show(ed.data(),*p.presence);overlayUntil=now+5s;
                }
                message=initialized?"Connected - sharing edits and selection.":"Connected - receiving the host level...";
            }
        }
        if(peer && now-lastPeer>35s)message="Peer offline or relay delayed. Retrying...";
        if(!readTask.isPending() && !inbox && now>=nextRead){
            web::WebRequest req;req.timeout(32s).header("Cache-Control","no-store");
            readTask.spawn(req.get(readUrl),[this](web::WebResponse res){
                nextRead=Clock::now()+(res.ok()?0s:2s);
                if(res.ok()){
                    inbox=room::open(res.data(),rxKey);
                    if(!inbox){message="Unreadable room message. Retrying...";nextRead=Clock::now()+2s;}
                }else if(res.code()>0 && !peer)message="Relay busy or unavailable. Retrying...";
            });
        }
        auto presence=activity(ed.data(),now);
        bool fresh=sentRevision!=doc.revision || sentAck!=received || sentPeer!=peer || presence!=sentPresence;
        if(!sendTask.isPending() && now>=nextSend && (fresh || now-lastSend>=2s)){
            auto packet=doc.packet(peer,received,peerAck,initialized && peer);
            packet.presence=presence;
            auto data=room::seal(packet,txKey);
            if(data.empty()){stop("Sync stopped: the shared level exceeds the room limit.");return;}
            sentRevision=doc.revision;sentAck=received;sentPeer=peer;sentPresence=presence;lastSend=now;
            web::WebRequest req;req.timeout(32s).header("Content-Type","application/octet-stream").body(std::move(data));
            sendTask.spawn(req.post(sendUrl),[this](web::WebResponse res){
                // Coalesce intermediate drag positions while a transfer is in flight.
                nextSend=res.ok()?lastSend+100ms:Clock::now()+2s;
                if(!res.ok())lastSend={};
            });
        }
    }
};

class PartnerPopup final : public Popup {
    CCLabelBMFont* status=nullptr;
    CCMenuItemSpriteExtra *find=nullptr,*follow=nullptr,*back=nullptr;

    CCMenuItemSpriteExtra* button(char const* title,float x,SEL_MenuHandler callback) {
        auto* visual=ButtonSprite::create(title,78,0,.49f,true);
        auto* b=CCMenuItemSpriteExtra::create(visual,this,callback);
        b->setPosition({x,35});
        m_buttonMenu->addChild(b);
        return b;
    }
    void enable(CCMenuItemSpriteExtra* b,bool active) {
        b->setEnabled(active);
        static_cast<ButtonSprite*>(b->getNormalImage())->setColor(active?ccWHITE:ccc3(134,137,146));
    }
    void refresh(float) {
        auto& s=Session::get();
        if(s.code.empty()){onClose(nullptr);return;}
        auto& cam=s.camera;
        bool recent=cam.recent(Clock::now());
        auto text=cam.following?"Following your partner. Touch the level to stop.":
            recent?"Jump to your partner's last touch or selection.":
            !s.peer?"Waiting for your partner to join.":
            "Ask your partner to touch or select an object.";
        status->setString(text);
        status->limitLabelWidth(266,.39f,.2f);
        static_cast<ButtonSprite*>(follow->getNormalImage())->setString(cam.following?"Stop":"Follow");
        enable(find,recent);enable(follow,recent || cam.following);enable(back,cam.previous.has_value());
    }
    void visit(bool keepFollowing) {
        auto& s=Session::get();
        auto ed=s.owner.lock();
        if(ed && ed.data()==LevelEditorLayer::get() && s.camera.visit(ed.data(),keepFollowing,Clock::now()))
            onClose(nullptr);
        else refresh(0);
    }
    void onFind(CCObject*) { visit(false); }
    void onFollow(CCObject*) {
        auto& cam=Session::get().camera;
        if(cam.following){cam.following=false;onClose(nullptr);}
        else visit(true);
    }
    void onBack(CCObject*) {
        auto& s=Session::get();
        auto ed=s.owner.lock();
        if(ed && ed.data()==LevelEditorLayer::get())s.camera.resumeOwnView(ed.data());
        onClose(nullptr);
    }
    bool setup() {
        if(!Popup::init(294,127,"GJ_square05.png"))return false;
        setTitle("Partner camera");
        status=CCLabelBMFont::create("","bigFont.fnt");
        status->setPosition({147,77});m_mainLayer->addChild(status);
        find=button("Find",54,menu_selector(PartnerPopup::onFind));
        follow=button("Follow",147,menu_selector(PartnerPopup::onFollow));
        back=button("Back",240,menu_selector(PartnerPopup::onBack));
        refresh(0);schedule(schedule_selector(PartnerPopup::refresh),.25f);
        return true;
    }
public:
    static void open() {
        if(Session::get().code.empty())return;
        auto* p=new PartnerPopup;
        if(p->setup()){p->autorelease();p->show();}else delete p;
    }
};

class RoomPopup final : public Popup {
    TextInput* input=nullptr;
    CCLabelBMFont* status=nullptr;
    CCLabelBMFont* note=nullptr;
    CCMenuItemSpriteExtra *hostButton=nullptr,*joinButton=nullptr,*copyButton=nullptr,*leaveButton=nullptr;
    CCMenuItemSpriteExtra* button(char const* text,float x,SEL_MenuHandler callback) {
        auto* visual=ButtonSprite::create(text,104,0,.5f,true);
        auto* b=CCMenuItemSpriteExtra::create(visual,this,callback);b->setPosition({x,49});
        m_buttonMenu->addChild(b);return b;
    }
    CCLabelBMFont* label(char const* text,float y,float scale) {
        auto* l=CCLabelBMFont::create(text,"bigFont.fnt");l->setPosition({178,y});
        l->limitLabelWidth(325.f,scale,.22f);m_mainLayer->addChild(l,2);return l;
    }
    bool initRoom() {
        if(!Popup::init(356,210,"GJ_square05.png"))return false;
        setTitle("Editor Collab Rooms");
        note=label("",153,.39f);
        input=TextInput::create(268,"Room code");input->setPosition({178,116});
        input->setMaxCharCount(34);input->setID("room-code");m_mainLayer->addChild(input,2);
        status=label("",83,.34f);
        hostButton=button("Create room",116,menu_selector(RoomPopup::onHost));
        joinButton=button("Join room",240,menu_selector(RoomPopup::onJoin));
        copyButton=button("Copy code",116,menu_selector(RoomPopup::onCopy));
        leaveButton=button("Leave room",240,menu_selector(RoomPopup::onLeave));
        auto relay=Mod::get()->getSettingValue<std::string>("relay");
        label(("Encrypted transfer via "+relay).c_str(),16,.29f);
        refresh(0);schedule(schedule_selector(RoomPopup::refresh),.35f);return true;
    }
    void refresh(float){
        auto& s=Session::get();bool active=!s.code.empty();
        for(auto* b:{hostButton,joinButton}){b->setVisible(!active);b->setEnabled(!active);}
        for(auto* b:{copyButton,leaveButton}){b->setVisible(active);b->setEnabled(active);}
        input->setEnabled(!active);
        if(active && input->getString()!=room::pretty(s.code).c_str())input->setString(room::pretty(s.code).c_str());
        note->setString(active?"Share this code with one collaborator.":"Both editors share objects. Join from a blank level for a fresh copy.");
        note->limitLabelWidth(326,.39f,.22f);
        status->setString(s.message.empty()?"Create a room or enter your friend's code.":s.message.c_str());
        status->limitLabelWidth(322,.35f,.22f);
    }
    void begin(bool host,std::string code){
        if(auto* ed=LevelEditorLayer::get())Session::get().start(ed,host,std::move(code));
        refresh(0);
    }
    void onHost(CCObject*){begin(true,room::newCode());}
    void onJoin(CCObject*){
        auto raw=input->getString();auto code=room::cleanCode({raw.data(),raw.size()});
        if(code.empty()){Session::get().message="Enter all 20 letters and digits of the room code.";refresh(0);return;}
        auto* ed=LevelEditorLayer::get();
        if(ed && ed->getAllObjects()->count()){
            Ref<RoomPopup> keep=this;
            createQuickPopup("Join room","Objects already in this editor will also be shared with your collaborator.",
                "Cancel","Join",[keep,code](auto*,bool join){if(join)keep->begin(false,code);});
        } else begin(false,std::move(code));
    }
    void onCopy(CCObject*){
        auto& s=Session::get();s.message=clipboard::write(room::pretty(s.code))?"Room code copied.":"Clipboard unavailable. Share the displayed code.";
        refresh(0);
    }
    void onLeave(CCObject*){Session::get().stop("Left the room. Save your local level as usual.");input->setString("");refresh(0);}
public:
    static void open(){
        auto* p=new RoomPopup;
        if(p->initRoom()){p->autorelease();p->show();}else delete p;
    }
};
}
class $modify(RoomEditor,EditorUI) {
    bool init(LevelEditorLayer* ed) {
        if(!EditorUI::init(ed))return false;
        auto* hud=CCNode::create();
        hud->setID("partner-hud"_spr);
        auto* menu=CCMenu::create();
        menu->setID("partner-menu"_spr);
        auto win=CCDirector::get()->getWinSize();
        menu->setPosition({win.width*.5f,win.height-84.f});
        auto* b=CCMenuItemSpriteExtra::create(ButtonSprite::create("Partner",.5f),this,menu_selector(RoomEditor::onPartner));
        b->setID("partner-camera"_spr);b->setScale(.82f);menu->addChild(b);
        menu->setVisible(false);hud->addChild(menu);addChild(hud,2);
        return true;
    }
    void showUI(bool show) {
        EditorUI::showUI(show);
        if(auto* hud=getChildByID("partner-hud"_spr))hud->setVisible(show);
    }
    void onPartner(CCObject*) {
        if(PartnerCamera::available(m_editorLayer))PartnerPopup::open();
    }
    bool ccTouchBegan(CCTouch* touch,CCEvent* event){
        bool claimed=EditorUI::ccTouchBegan(touch,event);
        if(claimed)Session::get().touch(this,touch,true,false);
        return claimed;
    }
    void ccTouchMoved(CCTouch* touch,CCEvent* event){
        EditorUI::ccTouchMoved(touch,event);Session::get().touch(this,touch,false,false);
    }
    void ccTouchEnded(CCTouch* touch,CCEvent* event){
        Session::get().touch(this,touch,false,true);EditorUI::ccTouchEnded(touch,event);
    }
    void ccTouchCancelled(CCTouch* touch,CCEvent* event){
        Session::get().touch(this,touch,false,true);EditorUI::ccTouchCancelled(touch,event);
    }
};
class $modify(RoomPause,EditorPauseLayer) {
    bool init(LevelEditorLayer* layer){
        if(!EditorPauseLayer::init(layer))return false;
        auto* menu=CCMenu::create();menu->setID("rooms-menu"_spr);
        auto win=CCDirector::get()->getWinSize();menu->setPosition({win.width*.5f,win.height-19.f});
        auto* item=CCMenuItemSpriteExtra::create(ButtonSprite::create("Rooms",.58f),this,menu_selector(RoomPause::onRoom));
        item->setID("open-room"_spr);menu->addChild(item);addChild(menu,12);
        return true;
    }
    void onRoom(CCObject*){RoomPopup::open();}
};
