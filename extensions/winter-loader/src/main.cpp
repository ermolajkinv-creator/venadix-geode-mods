#include "index.hpp"
#include "storage.hpp"
#include "bridge.hpp"
#include "../../../editor-layout/pause-tools.hpp"
#include "../../../editor-layout/selection-edit.hpp"
#include "../../../winter-worlds/medieval.hpp"
#include <Geode/modify/MenuLayer.hpp>
#include <Geode/modify/EditorPauseLayer.hpp>
#include <Geode/loader/SettingV3.hpp>

using namespace geode::prelude;
namespace wmod {
static void notify(std::string const& s){Notification::create(s,NotificationIcon::Info)->show();}
static std::string selectMatching(LevelEditorLayer* ed,Pack const& p){
    if(!ed||!ed->m_editorUI||ed->m_playbackMode!=PlaybackMode::Not)return "Open a level in the editor first.";
    auto picked=CCArray::create();int layer=ed->m_currentLayer;
    for(auto o:CCArrayExt<GameObject*>(ed->getAllObjects())){
        if(layer>=0 && o->m_editorLayer!=layer && !(o->m_editorLayer2 && o->m_editorLayer2==layer))continue;
        if(!ed->isLayerLocked(o->m_editorLayer) && (!o->m_editorLayer2 || !ed->isLayerLocked(o->m_editorLayer2)) &&
           std::find(p.objects.begin(),p.objects.end(),o->m_objectID)!=p.objects.end())picked->addObject(o);
    }
    if(!picked->count())return "No matches on unlocked layers.";
    auto ui=ed->m_editorUI;ui->deselectAll();ui->selectObjects(picked,true);ui->updateButtons();ui->updateObjectInfoLabel();
    return fmt::format("Selected {} objects.",picked->count());
}
static std::string place(LevelEditorLayer* ed,Grid const& g){
    if(!ed||!ed->m_editorUI)return "Select an anchor in the editor and open Winter Loader from pause.";
    auto anchors=ed->m_editorUI->getSelectedObjects();
    if(!anchors||anchors->count()!=1)return "Select one object as the anchor.";
    venadix::selection_edit::EditBatch batch(ed);
    if(auto error=batch.prepare(anchors);!error.empty())return error;
    auto frameName=ObjectToolbox::sharedState()->intKeyToFrame(3638);
    auto frame=frameName?CCSpriteFrameCache::sharedSpriteFrameCache()->spriteFrameByName(frameName):nullptr;
    if(!frame)return "Missing rectangle sprite.";
    auto size=frame->getOriginalSize();if(size.width<=0||size.height<=0)return "Invalid sprite dimensions.";
    auto anchor=static_cast<GameObject*>(anchors->firstObject())->getPosition()+batch.fileShift;
    float width=30.f*g.span,height=width*g.height/g.width;
    std::string records;size_t count=0;
    g.rectangles([&](float x,float y,float u,float v,unsigned c){
        auto tint=winter::medieval::hsv(g.colors[c]);
        fmt::format_to(std::back_inserter(records),
            "1,3638,2,{:.3f},3,{:.3f},128,{:.5f},129,{:.5f},20,{},24,1,25,4,21,1011,22,1011,41,1,42,1,43,{},44,{};",
            anchor.x+width*((x+u)*.5f-.5f),anchor.y+height*((y+v)*.5f-.5f),
            width*(u-x)/size.width,height*(v-y)/size.height,batch.layer,tint.data(),tint.data());++count;
    });
    auto error=batch.commit(records,count);
    return error.empty()?fmt::format("Placed {} editable rectangles in one undo.",count):error;
}
static void toggle(Entry const& e){
    auto mod=Mod::get();bool mat=e.pack.kind==Kind::Material;
    std::string prefix=mat?"material":"hud";
    bool off=mod->getSavedValue<std::string>(prefix+"-id","")==e.pack.id;
    mod->setSavedValue(prefix+"-data",off?std::string{}:e.raw);
    mod->setSavedValue(prefix+"-id",off?std::string{}:e.pack.id);
    mod->setSavedValue(prefix+"-revision",mod->getSavedValue<int>(prefix+"-revision",0)+1);
    if(mat){
        auto decor=Loader::get()->getLoadedMod("editortools.auto-decorator");
        if(decor && decor->getVersion()>=VersionInfo(1,45,0)) {
            auto current=decor->getSettingValue<std::string>("style");
            if(!off){
                if(current!=styleName)mod->setSavedValue("previous-style",current);
                decor->setSettingValue<std::string>("style",styleName);
            } else if(current==styleName) decor->setSettingValue<std::string>("style",mod->getSavedValue<std::string>("previous-style","Dark Minimal"));
        }
    }
}
class Library final:public Panel {
    static constexpr int pageSize=4;
    int tab=0,page=0;bool busy=false;
    std::vector<Entry> all;std::vector<size_t> visible;
    WeakRef<LevelEditorLayer> editor;
    CCLabelBMFont* status=nullptr;
    std::array<CCMenuItemSpriteExtra*,pageSize> actions{};
    std::array<CCLabelBMFont*,pageSize> titles{},details{};
    std::array<CCDrawNode*,pageSize> icons{};
    CCMenuItemSpriteExtra *prev=nullptr,*next=nullptr;
    async::TaskHolder<file::PickResult> picker;
    async::TaskHolder<std::string> native;
    void message(std::string const& s){set(status,s,350);}
    void addArt(CCDrawNode* node,Pack const& p){
        node->clear();auto& grid=p.grid;
        if(!grid.valid())return;
        grid.rectangles([&](float x,float y,float u,float v,unsigned ink){
            auto c=grid.colors[ink];ccColor4F color{float(c>>16)/255.f,float((c>>8)&255)/255.f,float(c&255)/255.f,1};
            node->drawRect({x*31,y*20},{u*31,v*20},color,0,color);
        });
    }
    bool active(Pack const& p)const{
        auto mod=Mod::get();
        if(p.kind==Kind::Material)return mod->getSavedValue<std::string>("material-id","")==p.id;
        if(p.kind==Kind::Hud)return mod->getSavedValue<std::string>("hud-id","")==p.id;
        return false;
    }
    void render(){
        visible.clear();for(size_t i=0;i<all.size();++i)if(int(all[i].pack.kind)==tab)visible.push_back(i);
        page=std::min(page,std::max(0,(int(visible.size())-1)/pageSize));
        for(size_t i=0;i<pageSize;++i){
            auto idx=page*pageSize+i;bool shown=idx<visible.size();
            titles[i]->setVisible(shown);details[i]->setVisible(shown);icons[i]->setVisible(shown);actions[i]->setVisible(shown);
            if(!shown)continue;
            auto& p=all[visible[idx]].pack;
            set(titles[i],p.name,207,.5f);set(details[i],p.description,207,.30f);
            addArt(icons[i],p);
            auto btn=static_cast<ButtonSprite*>(actions[i]->getNormalImage());
            btn->setString(active(p)?"Turn off":p.kind==Kind::Community?"Open":p.kind==Kind::Stamp?"Place":p.kind==Kind::Select?"Select":"Use");
        }
        prev->setVisible(page>0);next->setVisible((page+1)*pageSize<int(visible.size()));
        message(fmt::format("{}   /   {} packs   /   page {}",labels[tab],visible.size(),page+1));
    }
    void choose(CCObject* sender){
        if(busy)return;
        size_t i=page*pageSize+static_cast<CCNode*>(sender)->getTag();if(i>=visible.size())return;
        auto& e=all[visible[i]];auto ed=editor.lock();
        switch(e.pack.kind){
            case Kind::Community:(void)geode::openInfoPopup(e.pack.target);return;
            case Kind::Select:message(selectMatching(ed.data(),e.pack));return;
            case Kind::Stamp:message(place(ed.data(),e.pack.grid));return;
            default:toggle(e);render();
        }
    }
    void swatch(CCObject*){
        auto raw=Mod::get()->getSavedValue<std::string>("material-data","");
        auto pack=parse(raw);if(!pack||pack->kind!=Kind::Material){message("Choose a material first.");return;}
        auto ed=editor.lock();message(place(ed.data(),pack->grid));
    }
    void category(CCObject* sender){if(!busy){tab=static_cast<CCNode*>(sender)->getTag();page=0;render();}}
    void turn(CCObject* sender){if(!busy){page=std::max(0,page+static_cast<CCNode*>(sender)->getTag());render();}}
    void online(CCObject*){IndexPopup::open();}
    void importFile(CCObject*){
        if(busy)return;
        file::FilePickOptions options;options.filters.push_back({"WMOD or Geode",{"*.wmod","*.geode"}});
        busy=true;picker.spawn(file::pick(file::PickMode::OpenFile,std::move(options)),[this](file::PickResult got){
            busy=false;if(!got){message(got.unwrapErr());return;}if(!got.unwrap())return;
            fs::path file(got.unwrap()->native());auto ext=venadix::filenameKey(file);
            if(ext.ends_with(u8".geode")){
                busy=true;message("Checking native package...");
                native.spawn(async::runtime().spawnBlocking<std::string>([device=transfer::snapshot(),file]{return importNative(device,file);}),
                    [this](std::string result){busy=false;message(result);});
                return;
            }
            if(!ext.ends_with(u8".wmod")){message("Choose a .wmod or .geode file.");return;}
            auto entry=importPack(file,all);if(!entry){message(entry.error());return;}
            auto list=catalogue();if(!list){message(list.error());return;}
            auto wasActive=active(entry->pack);
            all=std::move(*list);tab=int(entry->pack.kind);page=0;render();
            auto found=std::find_if(visible.begin(),visible.end(),[&](size_t i){return all[i].pack.id==entry->pack.id;});
            if(found!=visible.end())page=int(found-visible.begin())/pageSize;
            if(wasActive){
                auto mod=Mod::get();std::string key=entry->pack.kind==Kind::Material?"material":"hud";
                mod->setSavedValue(key+"-data",entry->raw);mod->setSavedValue(key+"-revision",mod->getSavedValue<int>(key+"-revision",0)+1);
            }
            render();message("Imported "+entry->pack.name);
        });
    }
    bool setup(){
        if(!Popup::init(397,251))return false;
        editor=LevelEditorLayer::get();setTitle("Winter Loader");
        button("Geode Library",106,208,125,menu_selector(Library::online));button("Import file",282,208,106,menu_selector(Library::importFile));
        for(int i=0;i<int(labels.size());++i)button(labels[i],43+77*i,180,69,menu_selector(Library::category),i);
        for(int i=0;i<pageSize;++i){
            float y=153-i*30;icons[i]=CCDrawNode::create();icons[i]->setPosition({20,y-12});m_mainLayer->addChild(icons[i]);
            titles[i]=label(62,y+2,true);details[i]=label(62,y-8,true);details[i]->setColor({190,204,217});
            actions[i]=button("Use",335,y-3,73,menu_selector(Library::choose),i);
        }
        status=label(198,43);
        prev=button("<",35,19,32,menu_selector(Library::turn),-1);next=button(">",361,19,32,menu_selector(Library::turn),1);
        if(LevelEditorLayer::get())button("Place material swatch",198,19,148,menu_selector(Library::swatch));
        auto list=catalogue();if(list)all=std::move(*list);render();if(!list)message(list.error());
        return true;
    }
public:
    static void open(){auto p=new Library;if(!p->setup()){delete p;return;}p->autorelease();p->show();}
};
}
class $modify(WinterLoaderMenu,MenuLayer){
    bool init(){
        if(!MenuLayer::init())return false;
        if(auto menu=typeinfo_cast<CCMenu*>(getChildByID("bottom-menu"))){
            auto btn=CCMenuItemSpriteExtra::create(ButtonSprite::create("WMOD",.43f),this,menu_selector(WinterLoaderMenu::catalog));
            btn->setID("venadix.winter-loader/catalog");menu->addChild(btn);if(menu->getLayout())menu->updateLayout();
        }
        return true;
    }
    void catalog(CCObject*){wmod::Library::open();}
};
class $modify(WinterLoaderPause,EditorPauseLayer){
    bool init(LevelEditorLayer* ed){
        if(!EditorPauseLayer::init(ed))return false;
        winter::pause_tools::add(this,"WMOD","venadix.winter-loader/catalog",menu_selector(WinterLoaderPause::catalog));return true;
    }
    void catalog(CCObject*){wmod::Library::open();}
};
$on_mod(Loaded) {
    ButtonSettingPressedEventV3(Mod::get(),"catalog").listen([](auto){wmod::Library::open();}).leak();
}

