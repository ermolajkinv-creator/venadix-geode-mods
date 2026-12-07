#include "manifest.hpp"
#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
using namespace geode::prelude;

class WinterReadout final : public CCNode {
    WeakRef<PlayLayer> game;
    CCLabelBMFont* label=nullptr;
    wmod::Pack pack;
    int revision=-1;
    std::string previous;
    void refresh(float) {
        auto layer=game.lock();if(!layer)return;
        auto mod=Mod::get();int next=mod->getSavedValue<int>("hud-revision",0);
        if(next!=revision){
            revision=next;auto raw=mod->getSavedValue<std::string>("hud-data","");
            auto p=wmod::parse(raw);
            if(!p||p->kind!=wmod::Kind::Hud){pack.fields.clear();label->setVisible(false);return;}
            pack=std::move(*p);bool right=pack.anchor%2,top=pack.anchor<2;
            auto size=CCDirector::get()->getWinSize();
            label->setAnchorPoint({right?1.f:0.f,top?1.f:0.f});
            label->setPosition({right?size.width-9:9,top?size.height-15:17});
            label->setColor({(GLubyte)(pack.color>>16),(GLubyte)(pack.color>>8),(GLubyte)pack.color});
            label->setVisible(true);
        }
        if(pack.fields.empty())return;
        std::string s;
        for(auto f:pack.fields){
            if(!s.empty())s+="  ";
            switch(f){
                case 0:s+=fmt::format("{:.1f}%",layer->getCurrentPercent());break;
                case 1:s+=fmt::format("ATT {}",layer->m_attempts);break;
                case 2:s+=fmt::format("{} jumps",layer->m_jumps);break;
                case 3:s+=fmt::format("PB {}%",int(layer->m_level->m_normalPercent));break;
                case 4:s+=fmt::format("{:.1f}s",layer->m_attemptTime);break;
                case 5:s+=layer->m_isPracticeMode?"Practice":"Normal";break;
            }
        }
        if(s!=previous){label->setString(s.c_str());previous=std::move(s);}
    }
public:
    static void attach(PlayLayer* layer){
        if(!layer->m_uiLayer)return;
        auto self=new WinterReadout;
        if(!self->init()){delete self;return;}
        self->game=layer;self->label=CCLabelBMFont::create("","bigFont.fnt");
        self->label->setScale(.36f);self->addChild(self->label);self->setID("venadix.winter-loader/readout");
        layer->m_uiLayer->addChild(self,12);self->refresh(0);
        self->schedule(schedule_selector(WinterReadout::refresh),.15f);self->release();
    }
};
class $modify(WinterHudLayer,PlayLayer){
    void setupHasCompleted(){
        PlayLayer::setupHasCompleted();
        if(m_uiLayer && !m_uiLayer->getChildByID("venadix.winter-loader/readout")) WinterReadout::attach(this);
    }
};
