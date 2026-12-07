#pragma once
#include "index-response.hpp"
#include <Geode/Geode.hpp>
#include <Geode/ui/GeodeUI.hpp>
#include <Geode/ui/TextInput.hpp>
#include <Geode/utils/async.hpp>
#include <Geode/utils/web.hpp>

namespace wmod {
using namespace geode::prelude;
class Panel : public Popup {
protected:
    CCMenuItemSpriteExtra* button(std::string const& title,float x,float y,float width,SEL_MenuHandler sel,int tag=0){
        auto image=ButtonSprite::create(title.c_str(),int(width),0,.46f,true);
        auto b=CCMenuItemSpriteExtra::create(image,this,sel);b->setTag(tag);b->setPosition({x,y});m_buttonMenu->addChild(b);return b;
    }
    CCLabelBMFont* label(float x,float y,bool left=false){
        auto l=CCLabelBMFont::create("","bigFont.fnt");l->setAnchorPoint({left?0.f:.5f,.5f});l->setPosition({x,y});m_mainLayer->addChild(l);return l;
    }
    static void set(CCLabelBMFont* l,std::string const& s,float width,float scale=.44f){l->setString(s.c_str());l->limitLabelWidth(width,scale,.17f);}
};
class IndexPopup final:public Panel {
    static constexpr int pageSize=5;
    int page=0,request=0;std::string query;
    IndexPage data; TextInput* input=nullptr; CCLabelBMFont* status=nullptr;
    CCMenuItemSpriteExtra *prev=nullptr,*next=nullptr;
    std::array<CCMenuItemSpriteExtra*,pageSize> rows{};
    async::TaskHolder<web::WebResponse> task;
    void message(std::string const& s){set(status,s,300);}
    void load(){
        auto token=++request;
        for(auto row:rows)row->setVisible(false);
        next->setVisible(false);prev->setVisible(page>0);
        message("Loading Geode Index...");
        web::WebRequest req;
        req.userAgent("Winter-Loader/1.0 Geode/"+Loader::get()->getVersion().toNonVString());
        req.param("gd",GEODE_STR(GEODE_GD_VERSION)).param("geode",Loader::get()->getVersion().toNonVString())
           .param("platforms",GEODE_PLATFORM_SHORT_IDENTIFIER).param("page",page+1).param("per_page",pageSize).param("sort","downloads");
        if(!query.empty())req.param("query",query);
        task.spawn(req.get("https://api.geode-sdk.org/v1/mods"),[this,token](web::WebResponse r){
            if(token!=request)return;
            if(r.code()==404){data={};message("No matching mods.");return;}
            if(!r.ok()){message(fmt::format("Index unavailable ({}). Press Search to retry.",r.code()));return;}
            auto json=r.json();if(!json){message("Invalid response. Press Search to retry.");return;}
            auto parsed=indexPage(json.unwrap());if(!parsed){message(parsed.error());return;}
            data=std::move(*parsed);
            for(size_t i=0;i<rows.size()&&i<data.mods.size();++i){
                auto image=static_cast<ButtonSprite*>(rows[i]->getNormalImage());
                image->setString(data.mods[i].second.c_str());rows[i]->setVisible(true);
            }
            next->setVisible((page+1)*pageSize<data.total);
            message(data.mods.empty()?"No matching mods.":fmt::format("Page {} of {}  /  {} mods",page+1,(data.total+pageSize-1)/pageSize,data.total));
        });
    }
    void search(CCObject*){query=input->getString();page=0;load();}
    void turn(CCObject* sender){page=std::max(0,page+static_cast<CCNode*>(sender)->getTag());load();}
    void choose(CCObject* sender){auto i=size_t(static_cast<CCNode*>(sender)->getTag());if(i<data.mods.size())(void)geode::openInfoPopup(data.mods[i].first);}
    void official(CCObject*){onClose(nullptr);geode::openModsList();}
    bool setup(){
        if(!Popup::init(360,245))return false;
        setTitle("Geode Library");input=TextInput::create(198,"Search all Geode mods");input->setPosition({137,198});m_mainLayer->addChild(input);
        button("Search",281,198,66,menu_selector(IndexPopup::search));
        for(int i=0;i<pageSize;++i)rows[i]=button("Loading",180,166-i*24,255,menu_selector(IndexPopup::choose),i);
        prev=button("<",32,24,28,menu_selector(IndexPopup::turn),-1);next=button(">",328,24,28,menu_selector(IndexPopup::turn),1);
        status=label(180,47);
        // Geode's full ModsLayer replaces the running scene. Use inline results
        // inside an editor or level so the user's session is preserved.
        if(!LevelEditorLayer::get() && !PlayLayer::get())button("Open Geode",180,22,101,menu_selector(IndexPopup::official));
        load();return true;
    }
public:
    static void open(){auto p=new IndexPopup;if(!p->setup()){delete p;return;}p->autorelease();p->show();}
};
}
