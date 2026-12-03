#include "room.hpp"
#include "scenery.hpp"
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

// One reliable stream and one acknowledgement cursor per guest. The host fans out accepted edits.
struct Link {
    bool supportsStyle=false;
    uint64_t peer=0, peerAck=0, received=0, sentRevision=0, sentAck=0, sentPeer=0;
    std::string sendUrl, readUrl;
    room::Hash txKey{}, rxKey{};
    async::TaskHolder<web::WebResponse> sendTask, readTask;
    std::optional<room::Packet> inbox;
    Clock::time_point nextSend{}, nextRead{}, lastSend{}, lastPeer{};
    room::Presence sentPresence{}, presence{};
    std::map<uint64_t,room::Presence> sentMembers;
};

struct Session : CCObject {
    WeakRef<LevelEditorLayer> owner;
    bool host=false, initialized=false, group=false, leaving=false, flushSurvey=false;
    scenery::Values seenStyle;
    std::string code, secret, relay, message;
    room::Document doc;
    uint64_t step=0, selectedPeer=0;
    std::unordered_map<GameObject*,Binding> local;
    std::map<room::Key,GameObject*> byKey;
    std::map<uint64_t,Link> links;
    std::map<uint64_t,room::Presence> people;
    std::string lobbyUrl;
    room::Hash lobbyKey{};
    async::TaskHolder<web::WebResponse> lobbyTask, fullTask, leaveTask;
    Clock::time_point nextLobby{};
    size_t selectedStep=0;
    int touchID=-1;
    CCPoint pointer{};
    Ref<CCDrawNode> overlay;
    PartnerCamera camera;
    room::Presence shownPresence{};
    Clock::time_point nextSurvey{}, pointerUntil{}, overlayUntil{};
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
        leaving=flushSurvey=false;seenStyle.clear();
        lobbyTask.cancel();fullTask.cancel();links.clear();people.clear();local.clear();byKey.clear();
        owner=WeakRef<LevelEditorLayer>(nullptr);doc={};code.clear();secret.clear();step=selectedPeer=0;
        if(overlay){overlay->removeFromParent();overlay=nullptr;}
        shownPresence={};touchID=-1;selectedStep=0;
        nextLobby=nextSurvey=pointerUntil=overlayUntil={};message=std::move(reason);
    }

    std::string streamCode(uint64_t guest) const {
        return group ? secret+"/"+std::to_string(guest) : secret;
    }

    void openLink(uint64_t guest) {
        auto& link=links.try_emplace(host && group ? guest : 0).first->second;
        auto key=streamCode(guest);
        link.sendUrl=relay+room::route(key,host);link.readUrl=relay+room::route(key,!host);
        link.txKey=room::derive(key,host?"h-key":"g-key");link.rxKey=room::derive(key,host?"g-key":"h-key");
        if(host && group)link.peer=guest;
        link.lastPeer=Clock::now();
    }

    bool start(LevelEditorLayer* editor,bool asHost,std::string key) {
        stop();
        relay=Mod::get()->getSettingValue<std::string>("relay");
        while(!relay.empty() && relay.back()=='/')relay.pop_back();
        if(!relay.starts_with("https://") || relay.size()<=8 || relay.find_first_of("?# @\r\n")!=relay.npos) {
            message="Set a valid HTTPS Piping Server in mod settings.";return false;
        }
        uint64_t actor=0;
        auto roomSecret=room::sessionSecret(key);
        if(roomSecret.empty() || RAND_bytes(reinterpret_cast<unsigned char*>(&actor),sizeof(actor))!=1 || !actor){
            message="Could not create the room key.";return false;
        }
        host=asHost;initialized=asHost;owner=editor;code=std::move(key);doc.author=actor;
        secret=std::move(roomSecret);
        setCameraMenu(true);
        group=room::groupRoom(code);
        if(group){
            lobbyUrl=relay+room::route(secret+"/join",false);
            lobbyKey=room::derive(secret,"join-key");
        }
        if(!group || !host)openLink(actor);
        message=host?"Waiting for builders to join.":"Waiting for the host...";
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
    bool survey(LevelEditorLayer* ed,bool allValues=false) {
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
            }else if((sample || allValues) && !capture(obj,it->second,ed))return false;
        }
        step=total?(first+512)%total:0;
        for(auto it=local.begin();it!=local.end();){
            if(seen.contains(it->first)){++it;continue;}
            doc.edit(it->second.key,{});byKey.erase(it->second.key);it=local.erase(it);
        }
        return doc.entries.size()<=room::maxObjects;
    }

    void captureStyle(LevelEditorLayer* ed) {
        auto values=scenery::read(ed);
        if(values.empty())return;
        for(auto const& [key,value]:values){
            auto it=seenStyle.find(key);
            if(it==seenStyle.end() || it->second!=value)doc.editSetting(key,value);
        }
        for(auto const& [key,old]:seenStyle)
            if(room::paletteKey(key) && !values.contains(key))doc.editSetting(key,{});
        seenStyle=std::move(values);
    }

    void applyStyle(LevelEditorLayer* ed,room::Packet const& p,bool bootstrap) {
        if(p.style.empty())return;
        if(!bootstrap)captureStyle(ed);
        bool changed=false;
        auto values=scenery::read(ed);
        auto* settings=ed->m_levelSettings;
        int bg=settings->m_backgroundIndex, ground=settings->m_groundIndex, mg=settings->m_middleGroundIndex;
        for(auto const& field:p.style){
            if(!doc.acceptSetting(field,host && group))continue;
            auto it=values.find(field.key);
            if(it==values.end()?field.value.empty():it->second==field.value)continue;
            scenery::write(ed->m_levelSettings,field);
            changed=true;
        }
        // Use the same editor notification as closing Level Settings. It refreshes
        // the current scene from the persisted settings and honours editor preview mode.
        if(changed){
            ed->levelSettingsUpdated();
            int nextBG=std::max(1,settings->m_backgroundIndex), nextGround=std::max(1,settings->m_groundIndex);
            if(bg!=settings->m_backgroundIndex && ed->m_gameState.m_background!=nextBG)ed->swapBackground(nextBG);
            if(ground!=settings->m_groundIndex && ed->m_gameState.m_ground!=nextGround)ed->swapGround(nextGround);
            if(mg!=settings->m_middleGroundIndex && ed->m_gameState.m_middleground!=settings->m_middleGroundIndex)
                ed->swapMiddleground(settings->m_middleGroundIndex);
        }
        seenStyle=scenery::read(ed);
        if(bootstrap)std::erase_if(seenStyle,[this](auto const& kv){return !doc.style.contains(kv.first);});
    }

    bool apply(LevelEditorLayer* ed,room::Packet const& p,bool bootstrap) {
        std::map<std::string,std::vector<GameObject*>> matching;
        if(bootstrap){
            auto* objects=ed->getAllObjects();
            if(!objects || objects->count()>room::maxObjects)return false;
            for(auto* obj:CCArrayExt<GameObject*>(objects))if(obj->m_objectID>0)matching[signature(saved(obj,ed))].push_back(obj);
        }
        // Check the complete merge before creating anything. Unmatched objects
        // from a joining editor also need a slot in the shared document.
        size_t incoming=p.changes.size();
        if(doc.entries.size()+incoming+(bootstrap?ed->getAllObjects()->count():0)>room::maxObjects){
            size_t projected=doc.entries.size();
            std::map<std::string,size_t> available;
            for(auto const& [sig,objects]:matching){available[sig]=objects.size();projected+=objects.size();}
            for(auto const& c:p.changes){
                if(doc.entries.contains(c.key))continue;
                ++projected;
                if(bootstrap && !c.object.empty()){
                    auto i=available.find(signature(c.object));
                    if(i!=available.end() && i->second){--i->second;--projected;}
                }
            }
            if(projected>room::maxObjects)return false;
        }
        bool changed=false;
        auto* ui=ed->m_editorUI;
        std::optional<std::vector<room::Key>> selection;
        for(auto const& c:p.changes){
            auto known=byKey.find(c.key);
            auto* old=known==byKey.end()?nullptr:known->second;
            if(old && !capture(old,local.at(old),ed))return false;
            if(!doc.newer(c))continue;
            if(bootstrap && !old && !c.object.empty()){
                auto it=matching.find(signature(c.object));
                if(it!=matching.end()&&!it->second.empty()){
                    auto* obj=it->second.back();it->second.pop_back();remember(obj,c.key,saved(obj,ed));doc.accept(c,host && group);continue;
                }
            }
            if(!doc.entries.contains(c.key) && doc.entries.size()>=room::maxObjects)return false;
            if(old && local.at(old).last==c.object){doc.accept(c,host && group);continue;}
            GameObject* fresh=nullptr;
            if(!c.object.empty()){
                // Create before removing the old value, so a rejected object cannot erase the original.
                auto* made=ed->createObjectsFromString((c.object+";").c_str(),true,false);
                if(!made || made->count()!=1)return false;
                fresh=static_cast<GameObject*>(made->objectAtIndex(0));
            }
            if(old){
                if(ui && (ui->m_selectedObject==old || (ui->m_selectedObjects && ui->m_selectedObjects->containsObject(old)))){
                    if(!selection){
                        selection.emplace();
                        for(auto* selected:CCArrayExt<GameObject*>(ui->getSelectedObjects()))
                            if(auto i=local.find(selected);i!=local.end())selection->push_back(i->second.key);
                    }
                    ui->deselectObject(old);
                }
                byKey.erase(c.key);local.erase(old);ed->removeObject(old,true);
            }
            if(fresh)remember(fresh,c.key,saved(fresh,ed));
            doc.accept(c,host && group);changed=true;
        }
        if(selection){
            auto* remaining=CCArray::create();
            for(auto key:*selection)
                if(auto i=byKey.find(key);i!=byKey.end())remaining->addObject(i->second);
            ui->changeSelectedObjects(remaining,true);
        }
        if(p.hasStyle)applyStyle(ed,p,bootstrap);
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

    void selectPeer(LevelEditorLayer* ed,uint64_t actor) {
        selectedPeer=actor;
        camera.following=false;camera.target.reset();show(ed,{});
        if(auto it=people.find(actor);it!=people.end()){
            camera.observe(ed,it->second,Clock::now());show(ed,it->second);
            overlayUntil=Clock::now()+5s;
        }
    }

    void updatePeople(LevelEditorLayer* ed,std::map<uint64_t,room::Presence> members,Clock::time_point now) {
        members.erase(doc.author);
        people=std::move(members);
        auto it=people.find(selectedPeer);
        if(it==people.end()){
            selectPeer(ed,people.empty()?0:people.begin()->first);
        }else{
            camera.observe(ed,it->second,now);show(ed,it->second);overlayUntil=now+5s;
        }
    }

    void leave() {
        if(leaving || !initialized || links.empty()){leaveNow();return;}
        leaving=flushSurvey=true;
        message="Sending final edits. Tap Leave again to exit immediately.";
    }

    void leaveNow() {
        if(group && !host && !links.empty() && links.begin()->second.peer){
            room::Packet goodbye;
            goodbye.author=doc.author;goodbye.ackFor=links.begin()->second.peer;
            web::WebRequest req;req.timeout(asp::Duration::fromSecs(5)).header("Content-Type","application/octet-stream").body(room::seal(goodbye,lobbyKey));
            leaveTask.spawn(req.post(lobbyUrl),[](web::WebResponse){});
        }
        stop("Left the room. Save your local level as usual.");
    }

    void registerGuest(uint64_t guest,bool supportsStyle) {
        if(!guest || guest==doc.author || links.contains(guest) || leaving)return;
        if(links.size()<room::maxBuilders-1){
            openLink(guest);
            links.at(guest).supportsStyle=supportsStyle;
            return;
        }
        // Reply on the entrant's private host stream; existing editors keep their slots.
        if(fullTask.isPending())return;
        auto key=streamCode(guest);
        room::Packet full;
        full.author=doc.author;full.ackFor=guest;
        auto body=room::seal(full,room::derive(key,"h-key"));
        web::WebRequest req;req.timeout(asp::Duration::fromSecs(5)).header("Content-Type","application/octet-stream").body(std::move(body));
        fullTask.spawn(req.post(relay+room::route(key,true)),[](web::WebResponse){});
    }

    void rendezvous(Clock::time_point now) {
        if(lobbyTask.isPending() || now<nextLobby)return;
        web::WebRequest req;req.timeout(asp::Duration::fromSecs(12)).header("Cache-Control","no-store");
        if(host){
            lobbyTask.spawn(req.get(lobbyUrl),[this](web::WebResponse res){
                auto now=Clock::now();nextLobby=res.ok()?now:now+350ms;
                if(!res.ok())return;
                auto hello=room::open(res.data(),lobbyKey);
                if(!hello || hello->revision || !hello->members.empty())return;
                if(!hello->ackFor)registerGuest(hello->author,hello->ack==room::styleCapability);
                else if(hello->ackFor==doc.author)links.erase(hello->author);
            });
        }else{
            auto const& link=links.at(0);
            if(link.peer && now-link.lastPeer<16s)return;
            room::Packet hello;hello.author=doc.author;hello.ack=room::styleCapability;
            req.header("Content-Type","application/octet-stream").body(room::seal(hello,lobbyKey));
            lobbyTask.spawn(req.post(lobbyUrl),[this](web::WebResponse res){
                // Piping pairs one writer with one reader. Stagger simultaneous join retries.
                nextLobby=Clock::now()+(res.ok()?2400ms:300ms)+std::chrono::milliseconds(doc.author%601);
            });
        }
    }

    bool consume(LevelEditorLayer* ed,Link& link,Clock::time_point now) {
        if(!link.inbox)return true;
        auto p=std::move(*link.inbox);link.inbox.reset();
        if(p.author==doc.author || (link.peer && link.peer!=p.author))return true;
        if(group && !host && !p.revision && p.ackFor==doc.author && p.members.empty()){
            stop("Room full (8 builders). Join again when a place opens.");return false;
        }
        if(group && !host && (p.ackFor!=doc.author || !p.members.contains(p.author)))return true;
        if(p.hasStyle){
            if(!group || (host && !link.supportsStyle) || !ed->m_levelSettings || !ed->m_levelSettings->m_effectManager)return true;
            link.supportsStyle=true;
        }
        link.peer=p.author;link.lastPeer=now;
        if(p.ackFor==doc.author && p.ack<=doc.revision)link.peerAck=std::max(link.peerAck,p.ack);
        if(p.revision>link.received && (initialized || p.full)){
            if(!apply(ed,p,!initialized)){
                stop("Sync stopped: the editor could not apply a shared object.");return false;
            }
            initialized=true;link.received=p.revision;
        }
        link.presence=p.presence.value_or(room::Presence{});
        if(!host && group)updatePeople(ed,std::move(p.members),now);
        if(!group)updatePeople(ed,{{p.author,link.presence}},now);
        if(!leaving)message=initialized?"Connected - sharing edits and selection.":"Receiving the host level...";
        return true;
    }

    bool exchange(Link& link,room::Presence presence,std::map<uint64_t,room::Presence> const& members,Clock::time_point now) {
        if(!link.readTask.isPending() && !link.inbox && now>=link.nextRead){
            web::WebRequest req;req.timeout(asp::Duration::fromSecs(32)).header("Cache-Control","no-store");
            link.readTask.spawn(req.get(link.readUrl),[this,&link](web::WebResponse res){
                link.nextRead=Clock::now()+(res.ok()?0s:2s);
                if(res.ok()){
                    link.inbox=room::open(res.data(),link.rxKey);
                    if(!link.inbox){message="Unreadable room message. Retrying...";link.nextRead=Clock::now()+2s;}
                }
            });
        }
        bool fresh=link.sentRevision!=doc.revision || link.sentAck!=link.received ||
            link.sentPeer!=link.peer || presence!=link.sentPresence || members!=link.sentMembers;
        if(link.sendTask.isPending() || now<link.nextSend || (!fresh && now-link.lastSend<2s))return true;
        auto packet=doc.packet(link.peer,link.received,link.peerAck,initialized && link.peer,link.supportsStyle);
        packet.presence=presence;packet.members=members;
        auto data=room::seal(packet,link.txKey);
        if(data.empty()){stop("Sync stopped: the shared level exceeds the room limit.");return false;}
        link.sentRevision=doc.revision;link.sentAck=link.received;link.sentPeer=link.peer;
        link.sentPresence=presence;link.sentMembers=members;link.lastSend=now;
        web::WebRequest req;req.timeout(asp::Duration::fromSecs(32)).header("Content-Type","application/octet-stream").body(std::move(data));
        link.sendTask.spawn(req.post(link.sendUrl),[&link](web::WebResponse res){
            link.nextSend=res.ok()?link.lastSend+100ms:Clock::now()+2s;
            if(!res.ok())link.lastSend={};
        });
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
            bool applyEdits=std::any_of(links.begin(),links.end(),[](auto const& entry){
                auto const& l=entry.second;
                return l.inbox && l.inbox->revision>l.received && !l.inbox->changes.empty();
            });
            if(now>=nextSurvey || applyEdits || flushSurvey){
                if(!survey(ed.data(),flushSurvey)){stop("Sync stopped: object limit or unsupported object data.");return;}
                if(group && (host || links.at(0).supportsStyle))captureStyle(ed.data());
                flushSurvey=false;nextSurvey=now+250ms;
            }
            if(!captureSelection(ed.data())){stop("Sync stopped: unsupported selected object.");return;}
        }
        for(auto& [id,link]:links)if(!consume(ed.data(),link,now))return;
        if(group && host){
            std::erase_if(links,[now](auto const& entry){return now-entry.second.lastPeer>65s;});
        }
        if(leaving && std::all_of(links.begin(),links.end(),[this](auto const& item){
            return item.second.peerAck>=doc.revision;
        })){leaveNow();return;}
        if(group)rendezvous(now);
        auto presence=activity(ed.data(),now);
        std::map<uint64_t,room::Presence> members;
        if(group && host){
            for(auto const& [id,link]:links)
                members.emplace(id,now-link.lastPeer<5s?link.presence:room::Presence{});
            updatePeople(ed.data(),members,now);
            members.emplace(doc.author,presence);
            if(links.empty())message="Waiting for builders to join.";
        }
        for(auto& [id,link]:links){
            if(!host && link.peer && now-link.lastPeer>35s){
                message="Host offline or relay delayed. Retrying...";
                updatePeople(ed.data(),{},now);
            }
            if(!exchange(link,presence,members,now))return;
        }
    }

};

class PartnerPopup final : public Popup {
    CCLabelBMFont* status=nullptr;
    ButtonSprite* builder=nullptr;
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
            s.people.empty()?"Waiting for a builder to join.":
            "Ask your partner to touch or select an object.";
        builder->setString(s.selectedPeer ? fmt::format("Builder {:08X}  >",uint32_t(s.selectedPeer)).c_str() : "No partner yet");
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
    void onBuilder(CCObject*) {
        auto& s=Session::get();
        if(auto ed=s.owner.lock(); ed && s.people.size()>1){
            auto it=s.people.upper_bound(s.selectedPeer);
            s.selectPeer(ed.data(),it==s.people.end()?s.people.begin()->first:it->first);
        }
        refresh(0);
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
        if(!Popup::init(294,156,"GJ_square05.png"))return false;
        setTitle("Partner camera");
        status=CCLabelBMFont::create("","bigFont.fnt");
        status->setPosition({147,77});m_mainLayer->addChild(status);
        builder=ButtonSprite::create("Choose builder",157,0,.49f,true);
        auto* choose=CCMenuItemSpriteExtra::create(builder,this,menu_selector(PartnerPopup::onBuilder));
        choose->setPosition({147,104});m_buttonMenu->addChild(choose);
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
    CCMenuItemSpriteExtra *pasteButton=nullptr,*hostButton=nullptr,*joinButton=nullptr,*copyButton=nullptr,*leaveButton=nullptr;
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
        setTitle("Winter Collab Rooms");
        note=label("",153,.39f);
        input=TextInput::create(209,"Room code (ABCDE-FGHJK)");input->setPosition({145,116});
        pasteButton=button("Paste",281,menu_selector(RoomPopup::onPaste));
        pasteButton->setPositionY(116);
        pasteButton->setScale(.69f);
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
        for(auto* b:{hostButton,joinButton,pasteButton}){b->setVisible(!active);b->setEnabled(!active);}
        for(auto* b:{copyButton,leaveButton}){b->setVisible(active);b->setEnabled(active);}
        input->setEnabled(!active);
        if(active && input->getString()!=room::pretty(s.code).c_str())input->setString(room::pretty(s.code).c_str());
        auto count=s.group?room::maxBuilders:2;
        auto summary=fmt::format("{}/{} builders  |  Your ID {:08X}",s.people.size()+1,count,uint32_t(s.doc.author));
        note->setString(active?summary.c_str():"Up to 8 builders. Join from a blank level for a fresh copy.");
        note->limitLabelWidth(326,.39f,.22f);
        status->setString(s.message.empty()?"Create a room or enter your friend's code.":s.message.c_str());
        status->limitLabelWidth(322,.35f,.22f);
    }
    void begin(bool host,std::string code){
        if(auto* ed=LevelEditorLayer::get())Session::get().start(ed,host,std::move(code));
        refresh(0);
    }
    void onPaste(CCObject*) {
        auto code=room::cleanCode(clipboard::read());
        if (code.empty()) { Session::get().message="Clipboard has no valid room code."; refresh(0); return; }
        input->setString(room::pretty(code));
        Session::get().message="Code pasted. Tap Join room to connect.";
        refresh(0);
    }
    void onHost(CCObject*){begin(true,room::newCode());}
    void onJoin(CCObject*){
        auto raw=input->getString();auto code=room::cleanCode({raw.data(),raw.size()});
        if(code.empty()){Session::get().message="Enter 10 letters or digits, or paste an older room code.";refresh(0);return;}
        auto* ed=LevelEditorLayer::get();
        if(ed && ed->getAllObjects()->count()){
            Ref<RoomPopup> keep=this;
            createQuickPopup("Join room","Objects already in this editor will also be shared with everyone in the room.",
                "Cancel","Join",[keep,code](auto*,bool join){if(join)keep->begin(false,code);});
        } else begin(false,std::move(code));
    }
    void onCopy(CCObject*){
        auto& s=Session::get();s.message=clipboard::write(room::pretty(s.code))?"Room code copied.":"Clipboard unavailable. Share the displayed code.";
        refresh(0);
    }
    void onLeave(CCObject*){Session::get().leave();input->setString("");refresh(0);}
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
