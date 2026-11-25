#pragma once

#include "styles.hpp"
#include <Geode/Geode.hpp>
#include <Geode/ui/Popup.hpp>

namespace styles {
    using namespace geode::prelude;

    class Picker final : public Popup {
        Ref<ButtonSprite> toolbarLabel;
        std::array<CCMenuItemSpriteExtra*, themes.size()> cards{};
        std::array<ButtonSprite*, 4> tabs{};
        CCNode* underline = nullptr;

        void showTab(Tab tab) {
            auto const active = static_cast<size_t>(tab);
            for (size_t i = 0; i < tabs.size(); ++i) {
                tabs[i]->setColor(i == active ? ccWHITE : ccc3(153,157,170));
            }
            underline->setPositionX(44.f+86.f*active);
            for (auto const& theme : themes) {
                if (theme.style == Style::Winter) continue;
                bool show = tabFor(theme.style) == tab;
                auto* card = cards[static_cast<size_t>(theme.style)];
                card->setVisible(show);
                card->setEnabled(show);
            }
        }

        void onTab(CCObject* sender) {
            auto tag = static_cast<CCNode*>(sender)->getTag();
            if (tag>=0 && static_cast<size_t>(tag)<tabs.size()) showTab(static_cast<Tab>(tag));
        }

        void onEffect(CCObject* sender) {
            auto* button=static_cast<CCMenuItemSpriteExtra*>(sender);
            bool glow=button->getTag()==0;
            auto key=glow?"glow-deco":"trigger-deco";
            bool enabled=!Mod::get()->getSettingValue<bool>(key);
            Mod::get()->setSettingValue<bool>(key,enabled);
            auto* label=static_cast<ButtonSprite*>(button->getNormalImage());
            label->setString(glow?(enabled?"Glow: Strong":"Glow: Soft"):(enabled?"Trigger Deco On":"Trigger Deco Off"));
        }

        void addEffect(bool glow) {
            auto key=glow?"glow-deco":"trigger-deco";
            bool on=Mod::get()->getSettingValue<bool>(key);
            auto* sprite=ButtonSprite::create(glow?(on?"Glow: Strong":"Glow: Soft"):(on?"Trigger Deco On":"Trigger Deco Off"),115,0,.47f,true);
            auto* button=CCMenuItemSpriteExtra::create(sprite,this,menu_selector(Picker::onEffect));
            button->setID(key);
            button->setTag(glow?0:1);
            button->setScale(.84f);
            button->setPosition({glow?67.f:279.f,23.f});
            m_buttonMenu->addChild(button);
        }

        void onPick(CCObject* sender) {
            auto index = static_cast<size_t>(static_cast<CCNode*>(sender)->getTag());
            if (index >= themes.size()) return;
            auto name = std::string(themes[index].name);
            Mod::get()->setSettingValue<std::string>("style",name);
            toolbarLabel->setString(name.c_str());
            onClose(nullptr);
        }

        void addCard(Style style, size_t index, size_t count, Style current) {
            auto id = static_cast<size_t>(style);
            auto const& theme = themes[id];
            auto* card = CCLayerColor::create({27,32,47,255},102.f,47.f);
            card->ignoreAnchorPointForPosition(false);
            auto file = Mod::get()->expandSpriteName(fmt::format("style-{}.png",id));
            if (auto* preview = CCSprite::create(file.c_str())) {
                auto size = preview->getContentSize();
                preview->setScale(std::min(98.f/size.width,29.f/size.height));
                preview->setPosition({51,30});
                card->addChild(preview);
            }
            auto* title = CCLabelBMFont::create(theme.name.data(),"bigFont.fnt");
            title->limitLabelWidth(96.f,.40f,.25f);
            title->setPosition({51,8});
            card->addChild(title);
            if (style == current) {
                auto* ink = CCDrawNode::create();
                ink->drawSegment({89,39},{92,36},1.2f,{.70f,1.f,.53f,1});
                ink->drawSegment({92,36},{98,42},1.2f,{.70f,1.f,.53f,1});
                card->addChild(ink);
            }
            auto* button = CCMenuItemSpriteExtra::create(card,this,menu_selector(Picker::onPick));
            button->setID(fmt::format("preset-{}",id));
            button->setTag(static_cast<int>(id));
            size_t columns = std::min<size_t>(3,count-(index/3)*3);
            float x = 173.f + (float(index%3)-.5f*float(columns-1))*109.f;
            button->setPosition({x, 166.f-float(index/3)*52.f});
            if (tabFor(style) == Tab::Zodiac)
                button->setPosition({173.f + (float(index%2)-.5f)*112.f, 157.f-float(index/2)*61.f});
            m_buttonMenu->addChild(button);
            cards[id] = button;
        }

        bool setup(ButtonSprite* label) {
            if (!Popup::init(346,266,"GJ_square05.png")) return false;
            toolbarLabel = label;
            setTitle("Decoration Styles","goldFont.fnt",.72f,17.f);
            for (size_t i=0; i<tabs.size(); ++i) {
                auto* sprite = ButtonSprite::create(std::array{"General","Minimalistic","Realistic","Zodiac"}[i],85,0,.52f,true);
                auto* button = CCMenuItemSpriteExtra::create(sprite,this,menu_selector(Picker::onTab));
                button->setID(std::array{"general-tab","minimalistic-tab","realistic-tab","zodiac-tab"}[i]);
                button->setTag(static_cast<int>(i));
                button->setScale(.90f);
                button->setPosition({44.f+86.f*i,214});
                m_buttonMenu->addChild(button);
                tabs[i] = sprite;
            }
            auto* line = CCDrawNode::create();
            line->drawSegment({-32,0},{32,0},.95f,{.70f,1.f,.53f,1});
            line->setPositionY(197.f);
            m_mainLayer->addChild(line,2);
            underline = line;
            auto current = resolve(Mod::get()->getSettingValue<std::string>("style")).style;
            for (size_t i=0; i<general.size(); ++i) addCard(general[i],i,general.size(),current);
            for (size_t i=0; i<minimalistic.size(); ++i) addCard(minimalistic[i],i,minimalistic.size(),current);
            for (size_t i=0; i<realistic.size(); ++i) addCard(realistic[i],i,realistic.size(),current);
            for (size_t i=0; i<zodiacStyles.size(); ++i) addCard(zodiacStyles[i],i,zodiacStyles.size(),current);
            auto* snow = ButtonSprite::create("Winter", 84, 0, .55f, true);
            snow->setColor(current == Style::Winter ? ccc3(225,250,255) : ccc3(134,213,255));
            auto* winter = CCMenuItemSpriteExtra::create(snow,this,menu_selector(Picker::onPick));
            winter->setID(fmt::format("preset-{}", static_cast<int>(Style::Winter)));
            winter->setTag(static_cast<int>(Style::Winter));
            winter->setScale(.85f);
            winter->setPosition({173,23});
            m_buttonMenu->addChild(winter);
            addEffect(true);
            addEffect(false);
            showTab(tabFor(current));
            return true;
        }

    public:
        static void open(ButtonSprite* label) {
            auto* popup = new Picker;
            if (popup->setup(label)) { popup->autorelease(); popup->show(); }
            else delete popup;
        }
    };
}
