#pragma once

#include "style-art.hpp"
#include "../../extensions/winter-loader/src/bridge.hpp"
#include "../../winter-worlds/engraving.hpp"
#include "prompt.hpp"
#include <Geode/ui/TextInput.hpp>
#include <Geode/Geode.hpp>
#include <Geode/ui/Popup.hpp>
#include <functional>

namespace styles {
using namespace geode::prelude;

inline CCLabelTTF* caption(std::string const& text, float size, ccColor3B ink) {
    auto label = CCLabelTTF::create(text.c_str(), "Arial", size);
    label->setColor(ink);
    return label;
}

using Apply = std::function<void(std::string, std::optional<prompt::Recipe>)>;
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
        auto text=input->getString();
        auto recipe=prompt::parse(text);
        if(!recipe) {
            status->setString("Try a colour, gradient, crystals, stars or grid.");
            return;
        }
        auto cb=std::move(apply);
        onClose(nullptr);
        cb(std::move(text), recipe);
    }
public:
    static void open(Apply apply, std::string const& draft, bool selected) {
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
        p->input->setString(draft);
        p->preview(draft);
        auto button=CCMenuItemSpriteExtra::create(ButtonSprite::create(selected ? "Decorate selection" : "Save for selection",120,0,.52f,true),p,menu_selector(PromptPopup::generate));
        button->setPosition({156,27}); p->m_buttonMenu->addChild(button);
        p->show();
    }
};

    class Picker final : public Popup {
        Ref<ButtonSprite> toolbarLabel;
        std::array<CCMenuItemSpriteExtra*, themes.size()> cards{};
        std::array<ButtonSprite*, pages.size()> tabs{};
        CCNode* underline = nullptr;
        struct TabButton { char const* title; char const* id; float x, y; };
        static constexpr std::array tabButtons{
            TabButton{"General","general-tab",52,240}, TabButton{"Minimalistic","minimalistic-tab",133,240},
            TabButton{"Realistic","realistic-tab",214,240}, TabButton{"Zodiac","zodiac-tab",295,240},
            TabButton{"Studio","studio-tab",36,208}, TabButton{"Frutiger Aero","frutiger-aero-tab",109,208},
            TabButton{"Levels","levels-tab",180,208}, TabButton{"Atlas","atlas-tab",240,208},
            TabButton{"Medieval","medieval-tab",306,208}
        };
        static_assert(tabButtons.size()==pages.size());
        CCLabelTTF* emptyLevels = nullptr;
        CCMenuItemSpriteExtra* lightButton = nullptr;
        CCLabelBMFont* pageLabel = nullptr;
        CCMenuItemSpriteExtra *previousPage = nullptr, *nextPage = nullptr, *winterShortcut = nullptr;
        size_t levelPage = 0;
        Tab activeTab=Tab::General;
        static constexpr bool paged(Tab tab){return tab==Tab::Levels || tab==Tab::Atlas || tab==Tab::Medieval;}
        Apply applyPrompt;
        std::string promptText;
        bool hasSelection = false;

        size_t lightingIndex() const {
            return winter::medieval::lightIndex(Mod::get()->getSettingValue<std::string>("medieval-light"));
        }
        void cycleLight(CCObject*) {
            auto const& lights=winter::medieval::lighting;
            auto next=lights[(lightingIndex()+1)%lights.size()].name;
            Mod::get()->setSettingValue<std::string>("medieval-light",std::string(next));
            showTab(activeTab,levelPage);
        }
        void onPrompt(CCObject*) {
            PromptPopup::open([self = Ref<Picker>(this)](auto text, auto recipe) {
                auto apply = std::move(self->applyPrompt);
                self->onClose(nullptr);
                apply(std::move(text), recipe);
            }, promptText, hasSelection);
        }

        void showTab(Tab tab, size_t page = 0) {
            auto const active = static_cast<size_t>(tab);
            for (size_t i = 0; i < tabs.size(); ++i) {
                tabs[i]->setColor(i == active ? ccWHITE : ccc3(153,157,170));
            }
            underline->setPosition({tabButtons[active].x,tabButtons[active].y-15});
            activeTab=tab;
            bool levels = paged(tab);
            auto visibleStyles=pages[active];
            auto count = levelPageCount(visibleStyles.size());
            levelPage = count ? std::min(page,count-1) : 0;
            emptyLevels->setVisible(levels && count==0);
            winterShortcut->setVisible(!levels);
            lightButton->setVisible(tab==Tab::Medieval);
            if(tab==Tab::Medieval)
                static_cast<ButtonSprite*>(lightButton->getNormalImage())->setString(winter::medieval::lighting[lightingIndex()].name.data());
            for (auto id : {"glow-deco","trigger-deco"})
                m_buttonMenu->getChildByID(id)->setVisible(!levels || count>0);
            previousPage->setVisible(levels && levelPage>0);
            nextPage->setVisible(levels && levelPage+1<count);
            pageLabel->setVisible(levels && count>1);
            if (levels && count>1)
                pageLabel->setString(fmt::format("{} / {}",levelPage+1,count).c_str());
            for (auto& card : cards) {
                if (card) { card->removeFromParent(); card=nullptr; }
            }
            auto first = levels ? levelPage*levelsPerPage : 0;
            auto last = levels ? std::min(first+levelsPerPage, visibleStyles.size()) : visibleStyles.size();
            auto selected = resolve(Mod::get()->getSettingValue<std::string>("style")).style;
            for (size_t i=first; i<last; ++i)
                addCard(visibleStyles[i], i-first, last-first, selected);

        }

        void changePage(CCObject* sender) {
            if (sender==nextPage && levelPage+1<levelPageCount(pages[static_cast<size_t>(activeTab)].size()))
                showTab(activeTab, levelPage+1);
            else if (sender==previousPage && levelPage>0)
                showTab(activeTab, levelPage-1);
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
            if (!glow && resolve(Mod::get()->getSettingValue<std::string>("style")).style == Style::NightDesk) {
                sprite->setString("Desk pulse");
                button->setEnabled(false);
            }
            m_buttonMenu->addChild(button);
        }

        void onPick(CCObject* sender) {
            auto index = static_cast<size_t>(static_cast<CCNode*>(sender)->getTag());
            if (index >= themes.size()) return;
            auto name = std::string(themes[index].name);
            Mod::get()->setSettingValue<std::string>("style",name);
            toolbarLabel->setString(name.c_str());
            applyPrompt({}, std::nullopt);
            onClose(nullptr);
        }

        void addCard(Style style, size_t index, size_t count, Style current) {
            auto id = static_cast<size_t>(style);
            auto const& theme = themes[id];
            auto* card = CCLayerColor::create({27,32,47,255},102.f,47.f);
            card->ignoreAnchorPointForPosition(false);
            if (theme.tileMaterial()) {
                auto active=theme.medieval()?medievalTheme(theme.medievalIndex(),lightingIndex()):wmod::bind(theme);
                auto palette=art::colors(active);
                auto drawing=CCDrawNode::create();
                card->addChild(drawing);
                auto color=[](unsigned c){return ccColor4F{float(c>>16)/255.f,float((c>>8)&255)/255.f,float(c&255)/255.f,1};};
                if(active.medieval()) {
                    auto sky=color(winter::medieval::paints[active.medievalIndex()][lightingIndex()].sky);
                    drawing->drawRect({2,15},{100,46},sky,0,sky);
                }
                art::preview(active,[&](geometry::Polygon const& polygon,art::Tone tone){
                    std::vector<CCPoint> points;
                    for(auto p:polygon) points.push_back({6.f+11.f*p.x,16.f+9.5f*p.y});
                    auto ink=color(palette[tone]);
                    drawing->drawPolygon(points.data(),points.size(),ink,0,ink);
                });
            } else {
            auto file = Mod::get()->expandSpriteName(fmt::format("style-{}.png",id));
            if (auto* preview = CCSprite::create(file.c_str())) {
                auto size = preview->getContentSize();
                preview->setScale(std::min(98.f/size.width,29.f/size.height));
                preview->setPosition({51,30});
                card->addChild(preview);
            }
            }
            auto* title = CCLabelBMFont::create(theme.name.data(),"bigFont.fnt");
            title->limitLabelWidth(96.f,.40f,.25f);
            title->setPosition({51,8});
            card->addChild(title);
            if (style == current) {
                auto* ink = CCDrawNode::create();
                ink->drawSegment({89,39},{92,36},1.2f,{.60f,.90f,1.f,1});
                ink->drawSegment({92,36},{98,42},1.2f,{.60f,.90f,1.f,1});
                card->addChild(ink);
            }
            auto* button = CCMenuItemSpriteExtra::create(card,this,menu_selector(Picker::onPick));
            button->setID(fmt::format("preset-{}",id));
            button->setTag(static_cast<int>(id));
            size_t columns = std::min<size_t>(3,count-(index/3)*3);
            float x = 173.f + (float(index%3)-.5f*float(columns-1))*109.f;
            button->setPosition({x, 166.f-float(index/3)*52.f});
            if (theme.aero()) {
                auto rowSize=std::min<size_t>(4,count-(index/4)*4);
                button->setScale(.79f);
                button->setPosition({173.f+(float(index%4)-.5f*float(rowSize-1))*82.f,164.f-float(index/4)*48.f});
            }
            if (count == 4)
                button->setPosition({173.f + (float(index%2)-.5f)*112.f, 157.f-float(index/2)*61.f});
            m_buttonMenu->addChild(button);
            cards[id] = button;
        }

        bool setup(ButtonSprite* label, std::string draft, bool selected, Apply prompt) {
            if (!Popup::init(346,284,"GJ_square05.png")) return false;
            toolbarLabel = label;
            applyPrompt = std::move(prompt);
            promptText = std::move(draft);
            hasSelection = selected;
            {
                auto sprite = ButtonSprite::create("Prompt", 59, 0, .50f, true);
                auto button = CCMenuItemSpriteExtra::create(sprite, this, menu_selector(Picker::onPrompt));
                button->setID("decor-prompt");
                button->setScale(.8f);
                button->setPosition({308,266});
                m_buttonMenu->addChild(button);
            }
            setTitle("Decoration Styles","goldFont.fnt",.72f,17.f);
            for (size_t i=0; i<tabs.size(); ++i) {
                auto const& tab=tabButtons[i];
                auto* sprite = ButtonSprite::create(tab.title, i==5 ? 88 : (i>=4 ? 67 : 75),0,.49f,true);
                auto* button = CCMenuItemSpriteExtra::create(sprite,this,menu_selector(Picker::onTab));
                button->setID(tab.id);
                button->setTag(static_cast<int>(i));
                button->setScale(i>=4 ? .83f : .90f);
                button->setPosition({tab.x,tab.y});
                m_buttonMenu->addChild(button);
                tabs[i] = sprite;
            }
            auto* line = CCDrawNode::create();
            line->drawSegment({-25,0},{25,0},.95f,{.60f,.90f,1.f,1});

            m_mainLayer->addChild(line,2);
            underline = line;
            auto current = resolve(Mod::get()->getSettingValue<std::string>("style")).style;
            auto currentTab = pages[static_cast<size_t>(tabFor(current))];
            auto selectedIt = std::find(currentTab.begin(),currentTab.end(),current);
            size_t currentPage = selectedIt == currentTab.end() ? 0 : (selectedIt-currentTab.begin())/levelsPerPage;
            emptyLevels=caption("No level presets yet.",14,ccc3(220,230,242));
            emptyLevels->setID("levels-empty");
            emptyLevels->setPosition({173,125});
            m_mainLayer->addChild(emptyLevels);
            pageLabel=CCLabelBMFont::create("","bigFont.fnt");
            pageLabel->setScale(.38f);
            pageLabel->setPosition({173,60});
            m_mainLayer->addChild(pageLabel);
            auto pager=[&](char const* text, char const* id, float x) {
                auto item=CCMenuItemSpriteExtra::create(ButtonSprite::create(text,42,0,.46f,true),
                                                        this,menu_selector(Picker::changePage));
                item->setID(id);
                item->setScale(.75f);
                item->setPosition({x,60});
                m_buttonMenu->addChild(item);
                return item;
            };
            previousPage=pager("Prev","levels-previous",117);
            nextPage=pager("Next","levels-next",229);
            auto* snow = ButtonSprite::create("Winter", 84, 0, .55f, true);
            snow->setColor(current == Style::Winter ? ccc3(225,250,255) : ccc3(134,213,255));
            auto* winter = CCMenuItemSpriteExtra::create(snow,this,menu_selector(Picker::onPick));
            winter->setID(fmt::format("preset-{}", static_cast<int>(Style::Winter)));
            winter->setTag(static_cast<int>(Style::Winter));
            winter->setScale(.85f);
            winter->setPosition({173,23});
            m_buttonMenu->addChild(winter);
            winterShortcut=winter;
            lightButton=CCMenuItemSpriteExtra::create(ButtonSprite::create("Original",95,0,.49f,true),this,menu_selector(Picker::cycleLight));
            lightButton->setID("medieval-light"); lightButton->setScale(.85f);
            lightButton->setPosition({173,23}); m_buttonMenu->addChild(lightButton);
            addEffect(true);
            addEffect(false);
            showTab(tabFor(current),currentPage);
            return true;
        }

    public:
        static void open(ButtonSprite* label, std::string draft, bool selected, Apply prompt) {
            auto* popup = new Picker;
            if (popup->setup(label, std::move(draft), selected, std::move(prompt))) { popup->autorelease(); popup->show(); }
            else delete popup;
        }
    };
}
