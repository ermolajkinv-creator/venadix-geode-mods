#pragma once

#include "styles.hpp"
#include "prompt.hpp"
#include <Geode/ui/TextInput.hpp>
#include <Geode/Geode.hpp>
#include <Geode/ui/Popup.hpp>
#include <cmath>
#include <functional>

namespace styles {
using namespace geode::prelude;

inline CCLabelTTF* caption(std::string const& text, float size, ccColor3B ink) {
    auto label = CCLabelTTF::create(text.c_str(), "Arial", size);
    label->setColor(ink);
    return label;
}

// Flat, rounded Material surfaces in editor points, independent of the user's GD texture pack.
inline CCDrawNode* surface(float w, float h, float r, ccColor4F color) {
    auto shape = CCDrawNode::create();
    std::array<CCPoint, 28> points;
    CCPoint centers[] = {{w-r,h-r},{r,h-r},{r,r},{w-r,r}};
    for (int corner=0; corner<4; ++corner) for (int step=0; step<=6; ++step) {
        float a=(corner+step/6.f)*1.57079633f;
        points[corner*7+step]=centers[corner]+CCPoint{r*std::cos(a),r*std::sin(a)};
    }
    shape->drawPolygon(points.data(), points.size(), color, 0, color);
    shape->setContentSize({w,h});
    shape->setAnchorPoint({.5f,.5f});
    return shape;
}

inline CCNode* pill(std::string const& text,float w,float h,bool primary=false) {
    auto node=surface(w,h,h*.48f,primary?ccc4f(.76f,.94f,.81f,1):ccc4f(.24f,.25f,.32f,1));
    auto label=caption(text, h*.46f, primary?ccc3(23,52,38):ccc3(237,232,248));
    label->setPosition({w/2,h/2}); node->addChild(label);
    return node;
}

using Apply = std::function<void(std::optional<prompt::Recipe>)>;
class PromptPopup final : public Popup {
    Apply apply;
    TextInput* input=nullptr;
    CCLabelTTF* status=nullptr;
    CCDrawNode* palette=nullptr;
    void preview(std::string const& text) {
        palette->clear();
        auto parsed=prompt::parse(text);
        if(!parsed) {status->setString(text.empty()?"Blue to mint, crystals, soft glow":"Try a colour, crystals, stars or grid.");return;}
        auto const& r=*parsed;
        std::string detail=r.gradient?(r.vertical?"Vertical gradient":"Horizontal gradient"):"Solid colour";
        if(r.crystals) detail+="  /  Crystals";
        if(r.stars) detail+="  /  Stars";
        if(r.grid) detail+="  /  Grid";
        if(r.pulse.value_or(false)) detail+="  /  Pulse";
        status->setString(detail.c_str());
        status->setScale(std::min(1.f,275.f/std::max(1.f,status->getContentWidth())));
        for(int i=0;i<20;++i) {
            auto c=prompt::mix(r.from,r.to,r.gradient?float(i)/19:0.f);
            ccColor4F ink{c.r/255.f,c.g/255.f,c.b/255.f,1};
            float left=r.vertical?46.f:46.f+11.f*i, right=r.vertical?266.f:left+11.f;
            float bottom=r.vertical?70.f+i*.6f:70.f,top=r.vertical?bottom+.6f:82.f;
            CCPoint rect[]={{left,bottom},{right,bottom},{right,top},{left,top}};
            palette->drawPolygon(rect,4,ink,0,ink);
        }
    }
    void generate(CCObject*) {
        auto recipe=prompt::parse(input->getString());
        if(!recipe) {
            status->setString("Try a colour, gradient, crystals, stars or grid.");
            return;
        }
        auto cb=std::move(apply);
        onClose(nullptr);
        cb(recipe);
    }
public:
    static void open(Apply apply) {
        auto p=new PromptPopup;
        if(!p->init(312,170)) {delete p;return;}
        p->autorelease(); p->apply=std::move(apply);
        p->setTitle("Decor Prompt");
        p->input=TextInput::create({275,34},"Describe the selection","chatFont.fnt");
        p->input->setFilter(""); p->input->setMaxCharCount(220);
        p->input->setPosition({156,108}); p->m_mainLayer->addChild(p->input);
        p->status=caption("Blue to mint, crystals, soft glow",10,ccc3(223,229,243));
        p->palette=CCDrawNode::create(); p->m_mainLayer->addChild(p->palette);
        p->input->setCallback([p](auto const& s){p->preview(s);});
        p->status->setPosition({156,57}); p->m_mainLayer->addChild(p->status);
        auto button=CCMenuItemSpriteExtra::create(pill("Decorate selection",140,25,true),p,menu_selector(PromptPopup::generate));
        button->setPosition({156,27}); p->m_buttonMenu->addChild(button);
        p->show();
    }
};

class Picker final : public Popup {
    Apply apply;
    size_t index=0;
    CCSprite* preview=nullptr;
    CCLabelTTF *name=nullptr, *counter=nullptr;
    CCMenuItemSpriteExtra *glow=nullptr, *triggers=nullptr;
    Slider* slider=nullptr;
    CCDrawNode* track=nullptr;
    static constexpr float center=144.f, trackWidth=178.f;

    CCMenuItemSpriteExtra* action(CCNode* visual,float x,float y,SEL_MenuHandler handler) {
        auto item=CCMenuItemSpriteExtra::create(visual,this,handler);
        item->setPosition({x,y}); m_buttonMenu->addChild(item);
        return item;
    }
    void effects() {
        bool strong=Mod::get()->getSettingValue<bool>("glow-deco");
        bool automatic=themes[index].style==Style::NightDesk;
        bool pulse=automatic || Mod::get()->getSettingValue<bool>("trigger-deco");
        glow->setNormalImage(pill(strong?"Glow +":"Soft glow",69,22,strong));
        triggers->setNormalImage(pill(automatic?"Desk pulse":pulse?"Pulse on":"Pulse off",72,22,pulse));
        triggers->setEnabled(!automatic);
    }
    void showStyle(size_t next) {
        index=next;
        auto const& theme=themes[index];
        name->setString(theme.name.data());
        name->setScale(std::min(1.f,128.f/std::max(1.f,name->getContentWidth())));
        counter->setString(fmt::format("{} / {}",index+1,themes.size()).c_str());
        if(preview) { preview->removeFromParent(); preview=nullptr; }
        auto path=Mod::get()->expandSpriteName(fmt::format("style-{}.png",index));
        preview=CCSprite::create(path.c_str());
        if(preview) {
            auto s=preview->getContentSize();
            preview->setScale(std::min(236.f/s.width,57.f/s.height));
            preview->setPosition({center,103});m_mainLayer->addChild(preview,3);
        }
        float value=float(index)/(themes.size()-1);
        slider->setValue(value);
        track->clear();
        auto left=CCPoint{center-trackWidth/2,53},right=CCPoint{center+trackWidth/2,53};
        auto active=CCPoint{left.x+trackWidth*value,53};
        track->drawSegment(left,right,2.3f,{.32f,.32f,.40f,1});
        if(index) track->drawSegment(left,active,2.3f,{.79f,.72f,.99f,1});
        track->drawSegment(active-CCPoint{0,5},active+CCPoint{0,5},3.f,{.91f,.84f,1,1});
        effects();
    }
    void drag(CCObject* sender) {
        auto v=static_cast<SliderThumb*>(sender)->getValue();
        auto next=size_t(std::lround(std::clamp(v,0.f,1.f)*(themes.size()-1)));
        if(next!=index) showStyle(next);
    }
    void step(CCObject* sender) {
        int count=int(themes.size());
        showStyle((int(index)+static_cast<CCNode*>(sender)->getTag()+count)%count);
    }
    void toggle(CCObject* sender) {
        auto key=sender==glow?"glow-deco":"trigger-deco";
        Mod::get()->setSettingValue<bool>(key,!Mod::get()->getSettingValue<bool>(key));
        effects();
    }
    void confirm(CCObject*) {
        Mod::get()->setSettingValue<std::string>("style",std::string(themes[index].name));
        auto cb=std::move(apply);
        onClose(nullptr);
        cb(std::nullopt);
    }
    void onPrompt(CCObject*) {
        PromptPopup::open([self=Ref<Picker>(this)](auto recipe){
            auto cb=std::move(self->apply); self->onClose(nullptr); cb(recipe);
        });
    }
    bool setup(Apply callback,bool selection) {
        if(!Popup::init(288,176)) return false;
        apply=std::move(callback);
        m_bgSprite->setVisible(false);m_closeBtn->setVisible(false);
        auto panel=surface(288,176,21,{.12f,.12f,.16f,1});
        panel->setPosition({center,88});m_mainLayer->addChild(panel,1);
        auto plate=surface(256,62,12,{.08f,.09f,.13f,1});
        plate->setPosition({center,103});m_mainLayer->addChild(plate,2);
        name=caption("",18,{241,235,251});name->setAnchorPoint({0,.5f});
        name->setPosition({17,152});m_mainLayer->addChild(name,2);
        if(selection) action(pill("Prompt",53,21),174,151,menu_selector(Picker::onPrompt));
        counter=caption("",10,{200,192,217});counter->setPosition({218,151});
        m_mainLayer->addChild(counter,2);
        action(pill("×",26,24),260,152,menu_selector(Picker::onClose));
        action(pill("‹",28,25),28,53,menu_selector(Picker::step))->setTag(-1);
        action(pill("›",28,25),260,53,menu_selector(Picker::step))->setTag(1);
        slider=Slider::create(this,menu_selector(Picker::drag),.90f);
        slider->setID("style-slider");slider->setPosition({center,53});
        slider->setLiveDragging(true);
        slider->m_groove->setVisible(false);slider->m_sliderBar->setVisible(false);
        slider->getThumb()->setOpacity(0);
        m_mainLayer->addChild(slider,4);
        track=CCDrawNode::create();m_mainLayer->addChild(track,5);
        glow=action(pill("",69,22),52,22,menu_selector(Picker::toggle));
        triggers=action(pill("",72,22),129,22,menu_selector(Picker::toggle));
        action(pill(selection?"Apply":"Structures",94,26,true),224,22,menu_selector(Picker::confirm));
        showStyle(size_t(resolve(Mod::get()->getSettingValue<std::string>("style")).style));
        return true;
    }
public:
    static void open(Apply callback,bool selection) {
        auto popup=new Picker;
        if(popup->setup(std::move(callback),selection)) {popup->autorelease();popup->show();}
        else delete popup;
    }
};
}
