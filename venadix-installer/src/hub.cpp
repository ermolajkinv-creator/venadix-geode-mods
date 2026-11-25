#include "panel.hpp"
#include "cheat-indicator.hpp"
#include "hub-skin.hpp"
#include "hub-help.hpp"
#include "suite.hpp"
#include <Geode/ui/ColorPickPopup.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/ui/Scrollbar.hpp>
#include <Geode/ui/ScrollLayer.hpp>
#include <Geode/ui/TextInput.hpp>
#include <Geode/utils/async.hpp>
#include <Geode/utils/file.hpp>
#include <fstream>

using namespace geode::prelude;
namespace {
using namespace hub;
using suite::options;
char const* tr(char const* en,char const* ru) { return options().russian ? ru : en; }

CCNode* caption(std::string const& text,float font,float width,ccColor3B color={245,241,247}) {
    if (options().russian) {
#ifdef GEODE_IS_ANDROID
        auto* label=CCLabelTTF::create(text.c_str(),"sans-serif",font);
#else
        auto* label=CCLabelTTF::create(text.c_str(),"Arial",font);
#endif
        label->setColor(color);
        if (label->getContentWidth()>width) label->setScale(width/label->getContentWidth());
        return label;
    }
    auto* label=CCLabelBMFont::create(text.c_str(),"bigFont.fnt");
    label->limitLabelWidth(width,font/31.f,.12f); label->setColor(color); return label;
}
void placeText(CCNode* node,std::string const& text,float x,float y,float font,float width,bool left=false,ccColor3B color={245,241,247},bool indicatorPreview=false) {
    if (indicatorPreview) {
        if (auto* dot=hud::makeCheatIndicator()) {
            hud::styleCheatIndicator(dot,5.f,isVenadixAttemptAssisted());
            dot->setPosition({x+2.5f,y}); node->addChild(dot);
            x+=8.f; width-=8.f;
        }
    }
    auto* label=caption(text,font,width,color);
    label->setAnchorPoint({left?0.f:.5f,.5f}); label->setPosition({x,y}); node->addChild(label);
}

CCLayerColor* buttonFace(ccColor4B color,float width,float height) {
    auto* face=CCLayerColor::create(color,width,height);
    // A menu item centers its normal image. CCLayer ignores that anchor by default.
    face->ignoreAnchorPointForPosition(false);
    return face;
}

bool tintTool(Tool t) { return (t>=primary && t<=dashColor) || t==ghostColor; }
int channel(Tool t) { return t==ghostColor ? 6 : int(t-primary); }
bool adjustable(Tool t) { return t==precise || t==respawn || t==autoClick || t==waveSize || t==pitchShift || tintTool(t); }
std::string valueOf(Tool t) {
    auto& o=options();
    if (t==precise) return std::to_string(o.percentPlaces);
    if (t==respawn) return fmt::format("{}s",delays[o.delay]);
    if (t==pitchShift) return fmt::format("{:+} st",(o.semitones-3)*2);
    if (t==waveSize) return fmt::format("{:.2f}x",.5+.25*o.waveWidth);
    if (t==autoClick) return fmt::format("{} CPS",clickRates[o.clickRate]);
    return {};
}
CCMenuItemSpriteExtra* menuItem(CCMenu* menu,CCNode* face,float x,float y,std::function<void()> cb) {
    auto* item=CCMenuItemExt::createSpriteExtra(face,[cb=std::move(cb)](auto*){cb();});
    item->setPosition({x,y}); menu->addChild(item);
    return item;
}
CCNode* checkmark(bool on,float width) {
    auto* box=CCSprite::createWithSpriteFrameName(on ? "GJ_checkOn_001.png" : "GJ_checkOff_001.png");
    box->setScale(width/box->getContentWidth()); return box;
}
class ToolCard final : public Popup {
    bool setup(Tool t,std::function<void(bool)> callback) {
        if (!Popup::init(252,132,"GJ_square01.png")) return false;
        auto& o=options();
        placeText(m_mainLayer,o.russian?ru[t]:entries[t].title,126,112,18,208);
        auto const& help=helpText[t];
        auto* body=CCLabelTTF::create(o.russian?help.ru:help.en,"Arial",12,{218,0},kCCTextAlignmentCenter);
        body->setPosition({126,77}); m_mainLayer->addChild(body);
        auto action=[&](std::string text,float x,float width,bool change){
            auto* face=skin::face(width,24,false);
            placeText(face,text,width/2,12,12,width-8);
            menuItem(m_buttonMenu,face,x,31,[this,callback,change]{
                queueInMainThread([callback,change]{callback(change);}); onClose(nullptr);
            });
        };
        bool custom=adjustable(t);
        action(o.fav[t]?tr("Remove favourite","Убрать из избранного"):tr("Add favourite","В избранное"),custom?70:126,112,false);
        if (custom) action(tintTool(t)?tr("Pick colour","Выбрать цвет"):std::string(tr("Change","Изменить"))+"  "+valueOf(t),184,105,true);
        return true;
    }
public:
    static void open(Tool t,std::function<void(bool)> callback) {
        auto* card=new ToolCard;
        if (!card->setup(t,std::move(callback))) { delete card; return; }
        card->autorelease(); card->show();
    }
};

class Grid final : public ScrollLayer {
public:
    enum Action { Toggle,Details,Star,Adjust };
    using Callback=std::function<void(Tool,Action)>;
private:
    std::vector<Tool> items;
    Callback callback;
    CCPoint down{};
    int finger=-1;
    bool moved=false;
    bool secondPalette=false;
    int columns;
    float fullHeight;
    Grid(float h,std::vector<Tool> values,Callback cb,bool second,int cols)
      : ScrollLayer({0,0,170.f*cols,h},true,true),items(std::move(values)),callback(std::move(cb)),
        secondPalette(second),columns(cols),fullHeight(std::max(h,27.f*((items.size()+cols-1)/cols))) {}
    bool inside(CCPoint world) { return CCRect{{0,0},getContentSize()}.containsPoint(convertToNodeSpace(world)); }
    bool ccTouchBegan(CCTouch* t,CCEvent* e) override {
        if (finger!=-1 || !inside(t->getLocation()) || !ScrollLayer::ccTouchBegan(t,e)) return false;
        finger=t->getID(); down=t->getLocation(); moved=false; return true;
    }
    void ccTouchMoved(CCTouch* t,CCEvent* e) override {
        if (finger!=t->getID()) return;
        moved |= down.getDistance(t->getLocation())>4.f;
        ScrollLayer::ccTouchMoved(t,e);
    }
    void ccTouchCancelled(CCTouch* t,CCEvent* e) override {
        if (finger==t->getID()) { finger=-1; ScrollLayer::ccTouchCancelled(t,e); }
    }
    void ccTouchEnded(CCTouch* t,CCEvent* e) override {
        if (finger!=t->getID()) return;
        finger=-1;
        auto world=t->getLocation(), local=m_contentLayer->convertToNodeSpace(world);
        ScrollLayer::ccTouchEnded(t,e);
        if (moved || down.getDistance(world)>4 || !inside(world)) return;
        auto i=hit(local.x,local.y,fullHeight,int(items.size()),columns);
        if (i<0) return;
        Tool tool=items[i]; auto x=std::fmod(local.x,170.f);
        if (x>=148) callback(tool,Details);
        else if (tintTool(tool) && x>=129) callback(tool,Adjust);
        else callback(tool,Toggle);
    }
    void populate() {
        m_contentLayer->setContentSize({170.f*columns,fullHeight});
        for (size_t i=0;i<items.size();++i) {
            auto t=items[i]; auto& o=options();
            auto* row=CCNode::create(); row->setContentSize({170,27});
            row->setAnchorPoint({0,0});
            row->setPosition({float(i%columns)*170,fullHeight-float(i/columns+1)*27}); m_contentLayer->addChild(row);
            auto* box=checkmark(o.checked(t),23);
            box->setPosition({14,13.5f}); row->addChild(box);
            auto color=skin::assist(t)?ccc3(255,103,112):ccc3(246,242,248);
            bool tint=tintTool(t);
            placeText(row,o.russian ? ru[t] : entries[t].title,29,13.5f,15,tint?98:117,true,color,t==indicator);
            if (tint) {
                auto c=suite::rgb((secondPalette?o.secondColors:o.colors)[channel(t)]);
                auto* swatch=CCLayerColor::create({c.r,c.g,c.b,255},14,14);
                swatch->setPosition({131,6.5f}); row->addChild(swatch);
            }
            if (adjustable(t)) {
                auto* plus=CCDrawNode::create(); row->addChild(plus); plus->setPosition({151,5});
                skin::plate(plus,0,0,17,17,2,0x0b100c);
                skin::plate(plus,1,1,15,15,1.6f,0xdce2d1);
                skin::plate(plus,2,2,13,13,1.4f,0x54b72a);
                plus->drawSegment({4.5f,8.5f},{12.5f,8.5f},1.4f,skin::ink(0xffffff));
                plus->drawSegment({8.5f,4.5f},{8.5f,12.5f},1.4f,skin::ink(0xffffff));
            } else {
                auto* info=CCSprite::createWithSpriteFrameName("GJ_infoIcon_001.png");
                info->setScale(12.f/info->getContentWidth()); info->setPosition({159,14}); row->addChild(info);
            }
        }
        scrollToTop();
    }
public:
    static Grid* create(float height,std::vector<Tool> values,Callback callback,bool second,int columns) {
        auto* g=new Grid(height,std::move(values),std::move(callback),second,columns); g->populate(); g->autorelease(); return g;
    }
    float scrollY() const { return m_contentLayer->getPositionY(); }
    void restore(float pos) { m_contentLayer->setPositionY(std::clamp(pos,getContentHeight()-fullHeight,0.f)); }
};

class Hub final : public Popup {
    Page page=Page::Level;
    Config config=Config::Menu;
    CCNode *section=nullptr, *backdrop=nullptr, *readout=nullptr;
    CCMenu *menu=nullptr;
    Grid* grid=nullptr;
    Scrollbar* bar=nullptr;
    CCNode* empty=nullptr;
    bool secondPalette=false,editingLabels=true,picking=false;
    int labelPage=0;
    async::TaskHolder<file::PickResult> picker;
    std::string query;
    float gridX=109,gridY=0,gridH=0,panelScale=1;
    int gridColumns=2;
    CCMenu* backMenu=nullptr;
    CCNode* version=nullptr;
    CCSize viewport{};
    Slider* scaleControl=nullptr;
    Slider* speedControl=nullptr;
    TextInput* speedInput=nullptr;
    void update(float) override {
        auto size=CCDirector::get()->getWinSize();
        if (size.width<=0 || size.height<=0) return;
        bool resized=size.width!=viewport.width || size.height!=viewport.height;
        if (resized) {
            viewport=size;
            m_mainLayer->stopAllActions();
            m_mainLayer->setPosition(size/2);
            setContentSize(size);
            backMenu->setPosition({19,size.height-19});
            version->setPosition({size.width-5,4});
            if (backdrop) updateBlur();
        } else if (scaleControl && scaleControl->getThumb()->isSelected()) return;
        auto fit=panelFit(size.width,size.height)*options().uiScale;
        if (resized || std::abs(panelScale-fit)>.001f) { panelScale=fit; m_mainLayer->setScale(fit); }
    }
    void chip(CCMenu* target,std::string const& text,float x,float y,float w,float h,std::function<void()> cb,bool selected=false,bool enabled=true) {
        auto* tile=skin::face(w,h,selected);
        placeText(tile,text,w/2,h/2,h>=23?14:12,w-8,false,enabled ? ccc3(250,245,250):ccc3(135,128,141));
        menuItem(target,tile,x,y,std::move(cb))->setEnabled(enabled);
    }
    void checkAction(std::string const& name,float x,float y,float w,bool on,std::function<void()> callback,bool assisted=false,bool indicatorPreview=false) {
        auto* area=CCNode::create(); area->setContentSize({w,25});
        auto* box=checkmark(on,22); box->setPosition({13,12.5f}); area->addChild(box);
        placeText(area,name,28,12.5f,15,w-31,true,assisted?ccc3(255,103,112):ccc3(246,242,248),indicatorPreview);
        menuItem(menu,area,x+w/2,y,std::move(callback));
    }
    void action(char const* en,char const* ru,float x,float y,float w,std::function<void()> cb,bool selected=false,bool enabled=true) {
        chip(menu,tr(en,ru),x,y,w,23,std::move(cb),selected,enabled);
    }
    void rebuildLater() {
        queueInMainThread([weak=WeakRef<Hub>(this)] {
            if (auto self=weak.lock(); self && self->isRunning()) self->build();
        });
    }
    void colorPicker(int value,std::function<void(int)> change) {
        auto* pick=ColorPickPopup::create(suite::rgb(value));
        pick->setCallback([weak=WeakRef<Hub>(this),change=std::move(change)](ccColor4B const& c){
            if (auto self=weak.lock(); self && self->isRunning()) { change(suite::packed(c)); self->rebuildLater(); }
        });
        pick->show();
    }
    void edit(Tool t,Grid::Action a) {
        auto& o=options();
        if (a==Grid::Details) {
            ToolCard::open(t,[weak=WeakRef<Hub>(this),t](bool change){
                if (auto self=weak.lock();self && self->isRunning()) self->edit(t,change?Grid::Adjust:Grid::Star);
            });
            return;
        }
        if (a==Grid::Star) o.star(t);
        else if (a==Grid::Adjust && tintTool(t)) {
            int i=channel(t); bool second=page==Page::Icons && secondPalette && o.iconMode==2;
            colorPicker((second ? o.secondColors : o.colors)[i],[i,t,second](int rgb) {
                auto& o=options(); (second ? o.secondColors : o.colors)[i]=rgb;
                o.mod->setSavedValue((second?"icon2-rgb-":"icon-rgb-")+std::to_string(i),rgb); o.set(t,true);
            }); return;
        } else if (a==Grid::Adjust && t==precise) {
            o.percentPlaces=(o.percentPlaces+1)%7;
            o.mod->setSavedValue("percent-places",o.percentPlaces); o.set(t,true);
        } else if (a==Grid::Adjust && t==respawn) {
            o.delay=(o.delay+1)%delays.size(); o.mod->setSavedValue("respawn-preset",o.delay); o.set(t,true);
        } else if (a==Grid::Adjust && t==autoClick) {
            o.clickRate=(o.clickRate+1)%clickRates.size(); o.mod->setSavedValue("click-rate-preset",o.clickRate); o.set(t,true);
        } else if (a==Grid::Adjust && t==pitchShift) {
            o.semitones=(o.semitones+1)%7; o.mod->setSavedValue("song-pitch-step",o.semitones); o.set(t,true);
        } else if (a==Grid::Adjust && t==waveSize) {
            o.waveWidth=(o.waveWidth+1)%5; o.mod->setSavedValue("wave-size",o.waveWidth); o.set(t,true);
        } else o.set(t,!o.checked(t));
        if (t==editorClean || t==editorGrid || (t>=followEditor && t<=smallStep)) applyEditorDisplay();
        // Remove touch delegates after dispatch, retaining the current scroll position.
        queueInMainThread([weak=WeakRef<Hub>(this),t]{
            if (auto self=weak.lock(); self && self->isRunning()) {
                if (t==enableFaves || t==enableSearch || t==enableShortcuts) self->build();
                else if (self->page==Page::Icons) self->build();
                else self->fill(true);
            }
        });
    }
    void fill(bool keep=false) {
        float old=grid && keep ? grid->scrollY() : 0;
        if (bar) { bar->removeFromParent(); bar=nullptr; }
        if (grid) { grid->removeFromParent(); grid=nullptr; }
        if (empty) { empty->removeFromParent(); empty=nullptr; }
        auto items=tools(page,config,query,options().fav);
        if (items.empty()) {
            if (page!=Page::Search && page!=Page::Favourites) return;
            auto message=page==Page::Favourites ? tr("Open a tool’s info and choose Add favourite.","Открой описание функции и нажми «В избранное».") : tr("No matches","Ничего не найдено");
            empty=caption(message,14,316); empty->setPosition({279,133}); section->addChild(empty); return;
        }
        bool scroll=27*((items.size()+gridColumns-1)/gridColumns)>gridH;
        grid=Grid::create(gridH,std::move(items),[this](Tool t,Grid::Action a){edit(t,a);},page==Page::Icons && secondPalette && options().iconMode==2,gridColumns);
        // Page coordinates place the lower-left corner of the scroll viewport.
        grid->setAnchorPoint({0,0});
        grid->setPosition({gridX,gridY}); section->addChild(grid);
        if (keep) grid->restore(old);
        if (scroll) {
            bar=Scrollbar::create(grid); bar->setPosition({gridX+170.f*gridColumns+3,gridY+gridH/2}); section->addChild(bar);
        }

    }
    void showGrid(float y,float height,int columns=2,float x=109) {
        gridY=y; gridH=height; gridColumns=columns; gridX=x; fill();
    }
    void nav(Page p) { page=p; rebuildLater(); }
    void sidebar() {
        auto& o=options(); std::vector<Page> visible;
        for (size_t i=0;i<pages.size();++i) {
            auto p=Page(i);
            if ((p==Page::Favourites && !o.flags[enableFaves]) || (p==Page::Search && !o.flags[enableSearch]) ||
                (p==Page::Shortcuts && !o.flags[enableShortcuts])) continue;
            visible.push_back(p);
        }
        if (std::find(visible.begin(),visible.end(),page)==visible.end()) page=Page::Config;
        // Keep Search and Favourites at the foot of the rail, even if optional tabs are hidden.
        float y=261;
        int pinned=std::count_if(visible.begin(),visible.end(),[](Page p){return p==Page::Search || p==Page::Favourites;});
        for (auto p:visible) {
            bool footer=p==Page::Search || p==Page::Favourites;
            float cy=footer?21.f+23*(--pinned):y;
            bool selected=p==page;
            auto* face=skin::face(106,20,selected,true);
            auto* icon=skin::tabIcon(p,selected?0xffffff:0x9a929f);
            icon->setPosition({10,10}); face->addChild(icon);
            placeText(face,(o.russian?pagesRu:pages)[int(p)],20,10,13.5f,82,true,selected?ccc3(255,255,255):ccc3(166,157,170));
            menuItem(menu,face,48,cy,[this,p]{nav(p);});
            if (!footer) y-=23.f;
        }
    }
    void headerTabs() {
        constexpr std::array en{"Menu","Button","Theme","Language"};
        constexpr std::array ru{"Меню","Кнопка","Тема","Язык"};
        for (int i=0;i<4;++i) chip(menu,(options().russian?ru:en)[i],151+85*i,260,81,21,
            [this,i]{ config=Config(i); rebuildLater(); },int(config)==i);
    }
    void displayValue(std::string value,float x,float y) {
        if (readout) readout->removeFromParent();
        readout=caption(value,16,128,{255,218,135}); readout->setPosition({x,y}); section->addChild(readout);
    }
    void onSlide(CCObject* obj) {
        auto* thumb=static_cast<SliderThumb*>(obj);
        auto& o=options(); float v=thumb->getValue();
        if (page==Page::Speedhack) {
            o.setSpeed(.1f+2.9f*v);
            speedInput->setString(fmt::format("{:.2f}",o.speed),false);
        } else if (config==Config::Button) {
            o.buttonScale=.65f+1.05f*v; o.mod->setSavedValue("button-scale",o.buttonScale);
            displayValue(fmt::format("{:.0f}%",100*o.buttonScale),399,71);
        } else {
            o.uiScale=.72f+.28f*v; o.mod->setSavedValue("panel-scale",o.uiScale);
            displayValue(fmt::format("{:.0f}%",100*o.uiScale),399,74);
        }
    }
    void slider(float x,float y,float v,float scale) {
        auto* slider=Slider::create(this,menu_selector(Hub::onSlide),scale);
        if (page==Page::Config && config==Config::Menu) scaleControl=slider;
        if (page==Page::Speedhack) speedControl=slider;
        slider->setPosition({x,y}); slider->setValue(v); section->addChild(slider);
    }
    void speed() {
        auto& o=options();
        speedInput=TextInput::create(104,"1.00","bigFont.fnt");
        speedInput->setFilter("0123456789.,"); speedInput->setMaxCharCount(4);
        speedInput->setPosition({307,219});
        speedInput->setString(fmt::format("{:.2f}",o.speed),false);
        speedInput->setCallback([this](std::string const& value) {
            if (auto v=controls::parseSpeed(value)) {
                options().setSpeed(*v);
                if (speedControl) speedControl->setValue((*v-.1f)/2.9f);
            }
        });
        section->addChild(speedInput);
        placeText(section,tr("Speed","Скорость"),210,219,18,72);
        chip(menu,"1x",386,219,34,22,[this]{ options().setSpeed(1); rebuildLater(); });
        slider(280,181,(o.speed-.1f)/2.9f,1.1f);
        checkAction(tr("Enabled","Включено"),191,145,167,o.speedOn,[this]{
            auto& o=options(); o.speedOn=!o.speedOn; o.mod->setSavedValue("speed-enabled",o.speedOn); rebuildLater();
        },true);
        showGrid(77,54,1,190);
        for (size_t i=0;i<suite::presets.size();++i) {
            float value=suite::presets[i];
            chip(menu,fmt::format("{:.2f}",value),130+i*42,24,39,17,[this,value]{options().setSpeed(value); rebuildLater();},std::abs(value-o.speed)<.004f);
        }
        size_t count=std::count_if(o.customPresets.begin(),o.customPresets.end(),[](float v){return v>0;});
        for (size_t i=0;i<count;++i) {
            float value=o.customPresets[i];
            chip(menu,fmt::format("{:.2f}",value),132+i*48,49,45,18,[this,value]{options().setSpeed(value); rebuildLater();});
        }
        chip(menu,"+",392,49,32,18,[this,count]{
            if (count>=4) return;
            auto& o=options(); o.customPresets[count]=o.speed;
            o.mod->setSavedValue("speed-preset-"+std::to_string(count),o.speed); rebuildLater();
        },false,count<4);
        chip(menu,"-",430,49,32,18,[this,count]{
            if (!count) return;
            auto& o=options(); o.customPresets[count-1]=0;
            o.mod->setSavedValue("speed-preset-"+std::to_string(count-1),0.f); rebuildLater();
        },false,count>0);
    }
    void creator() {
        showGrid(51,219);
        auto zoom=[](float factor){
            auto* ed=LevelEditorLayer::get();
            if (ed && ed->m_editorUI && ed->m_objectLayer)
                ed->m_editorUI->updateZoom(factor==0 ? 1.f : std::clamp(ed->m_objectLayer->getScale()*factor,.05f,12.f));
        };
        bool active=EditorUI::get()!=nullptr;
        action("Zoom -","Зум -",164,29,100,[=]{zoom(.75f);},false,active);
        action("1:1","1:1",280,29,100,[=]{zoom(0);},false,active);
        action("Zoom +","Зум +",396,29,100,[=]{zoom(1.3333f);},false,active);

    }
    template<class T> static T* find(CCNode* parent) {
        if (!parent) return nullptr;
        if (auto* direct=parent->getChildByType<T>(0)) return direct;
        if (auto* play=PlayLayer::get(); play && play->getParent()==parent) return play->getChildByType<T>(0);
        return nullptr;
    }
    void pauseAction(bool practice) {
        auto* play=PlayLayer::get();
        if (!play || play->m_hasCompletedLevel || play->m_levelEndAnimationStarted) return;
        WeakRef<PlayLayer> weak(play);
        onClose(nullptr);
        queueInMainThread([weak,practice] {
            auto layer=weak.lock();
            if (!layer || layer.data()!=PlayLayer::get() || !layer->isRunning() ||
                layer->m_hasCompletedLevel || layer->m_levelEndAnimationStarted) return;
            if (!layer->m_isPaused) layer->pauseGame(false);
            auto* pause=find<PauseLayer>(CCDirector::get()->getRunningScene());
            if (!pause || !layer->m_isPaused) return;
            if (!practice) pause->onRestart(nullptr);
            else if (layer->m_isPracticeMode) pause->onNormalMode(nullptr);
            else pause->onPracticeMode(nullptr);
        });
    }
    void shortcuts() {
        auto* play=PlayLayer::get();
        bool available=play && play->isRunning() && !play->m_hasCompletedLevel && !play->m_levelEndAnimationStarted;
        action("Restart Attempt","Начать заново",194,203,158,[this]{pauseAction(false);},false,available);
        action("Toggle Practice","Режим практики",365,203,158,[this]{pauseAction(true);},false,available);
        action("Open Settings","Настройки игры",194,161,158,[]{
            auto* scene = CCScene::get();
            auto* settings = OptionsLayer::create();
            if (scene && settings) {
                scene->addChild(settings, scene->getHighestChildZ() + 1);
                settings->showLayer(false);
            }
        });
        action("Graphics Settings","Настройки графики",365,161,158,[]{VideoOptionsLayer::create()->show();});
        action("Training","Тренировка",194,119,158,[]{openVenadixTraining(false);});
        action("Replays","Повторы",365,119,158,[]{openVenadixTraining(true);});
        action("My Mods","Мои моды",194,77,158,[]{openVenadixCatalog();});
        action("Back","Назад",365,77,158,[this]{onClose(nullptr);});
    }
    void profileFile(bool save) {
        if (picking) return;
        file::FilePickOptions opts;
        if (save) opts.defaultPath="Winter-HUD.txt";
#ifdef GEODE_IS_ANDROID
        opts.filters.push_back({"Winter HUD",{"text/plain","application/octet-stream"}});
#elif defined(GEODE_IS_IOS)
        opts.filters.push_back({"Winter HUD",{"txt"}});
#else
        opts.filters.push_back({"Winter HUD",{"*.txt"}});
#endif
        picking=true;
        picker.spawn(file::pick(save?file::PickMode::SaveFile:file::PickMode::OpenFile,std::move(opts)),
            [this,save](file::PickResult result) {
                picking=false;
                if (!result) { FLAlertLayer::create("Winter HUD",result.unwrapErr(),"OK")->show(); return; }
                if (!result.unwrap()) return;
                auto path=*result.unwrap();
                if (save) {
                    auto written=file::writeString(path,hud::encode(options().profile()));
                    if (!written) FLAlertLayer::create("Winter HUD",written.unwrapErr(),"OK")->show();
                    return;
                }
                std::ifstream stream(path.native(),std::ios::binary);
                std::array<char,4097> bytes{};
                stream.read(bytes.data(),bytes.size());
                auto parsed=hud::decode(std::string(bytes.data(),size_t(stream.gcount())));
                if (!parsed) { FLAlertLayer::create("Winter HUD",tr("Choose a Winter HUD profile.","Выбери файл профиля Winter HUD."),"OK")->show(); return; }
                options().importLayout(*parsed);
                rebuildLater();
            });
    }
    void labelLayout() {
        auto& o=options();
        constexpr int perPage=6;
        int count=int(o.order.size()),last=std::max(0,count-1)/perPage;
        labelPage=std::clamp(labelPage,0,last);
        for (int i=labelPage*perPage;i<std::min(count,(labelPage+1)*perPage);++i) {
            auto t=o.order[i].type;
            float y=215-28*(i%perPage);
            checkAction(o.russian?ru[t]:entries[t].title,111,y,121,o.flags[t] && o.order[i].visible,[this,i,t]{
                auto& o=options(); if (i>=int(o.order.size()) || o.order[i].type!=t) return;
                bool visible=!(o.flags[t] && o.order[i].visible);
                o.order[i].visible=visible;
                if (visible) o.set(t,true);
                o.saveLayout(); rebuildLater();
            },false,t==indicator);
            auto move=[this,i,t](int d) {
                auto& o=options();
                int next=i+d;
                if (i>=int(o.order.size()) || o.order[i].type!=t || next<0 || next>=int(o.order.size())) return;
                std::swap(o.order[i],o.order[next]); o.saveLayout();
                labelPage=next/perPage; rebuildLater();
            };
            chip(menu,"^",242,y,18,20,[move]{move(-1);},false,i>0);
            chip(menu,"v",263,y,18,20,[move]{move(1);},false,i+1<count);
            chip(menu,"+",285,y,18,20,[this,i,t]{
                auto& o=options(); if (i>=int(o.order.size()) || o.order[i].type!=t || o.order.size()>=hud::maxRows) return;
                o.order.insert(o.order.begin()+i+1,hud::Row{t}); o.set(t,true);
                labelPage=(i+1)/perPage; o.saveLayout(); rebuildLater();
            },false,o.order.size()<hud::maxRows);
            chip(menu,"x",307,y,18,20,[this,i,t]{
                auto& o=options(); if (i>=int(o.order.size()) || o.order[i].type!=t) return;
                o.order.erase(o.order.begin()+i);
                if (std::none_of(o.order.begin(),o.order.end(),[t](auto r){return r.type==t;})) o.set(t,false);
                o.saveLayout(); rebuildLater();
            });
        }
        chip(menu,"<",347,215,27,20,[this]{labelPage=std::max(0,labelPage-1); rebuildLater();},false,labelPage>0);
        placeText(section,fmt::format("{}/{}",labelPage+1,last+1),390,215,12,43);
        chip(menu,">",429,215,27,20,[this,last]{labelPage=std::min(last,labelPage+1); rebuildLater();},false,labelPage<last);
        action("QOL Layout","Как в QOL",389,115,109,[this]{
            createQuickPopup(tr("QOL Layout","Как в QOL"),tr("Apply the QOL label order and counters?","Применить набор и порядок надписей QOL?"),
                tr("Cancel","Отмена"),tr("Apply","Применить"),[self=WeakRef<Hub>(this)](auto*,bool yes){
                    if (auto hub=self.lock(); yes && hub && hub->isRunning()) {
                        auto& o=options(); auto layout=hud::referenceProfile(); layout.text=o.customText;
                        o.importLayout(layout); o.set(hideStats,false); hub->labelPage=0; hub->rebuildLater();
                    }
                });
        });
        action("Import","Импорт",389,176,109,[this]{profileFile(false);});
        action("Export","Экспорт",389,146,109,[this]{profileFile(true);});
        auto* custom=TextInput::create(312,tr("Custom label text","Своя надпись"),"chatFont.fnt");
        custom->setPosition({279,35}); custom->setScale(.98f); custom->setMaxCharCount(48); custom->setString(o.customText);
        custom->setCallback([](std::string const& text) {
            auto& o=options(); if (!hud::validText(text)) return;
            o.customText=text; o.set(customLabel,!text.empty()); o.saveLayout();
        });
        section->addChild(custom);
    }
    void iconEffects() {
        auto& o=options(); bool second=secondPalette && o.iconMode==2;
        auto* gm=GameManager::get();
        auto* icon=SimplePlayer::create(gm->getPlayerFrame());
        auto first=o.flags[primary]?suite::rgb(o.icon(0,second)):gm->colorForIdx(gm->getPlayerColor());
        auto other=o.flags[secondary]?suite::rgb(o.icon(1,second)):gm->colorForIdx(gm->getPlayerColor2());
        icon->setColors(first,other);
        if (o.flags[glow]) icon->setGlowOutline(suite::rgb(o.icon(2,second)));
        icon->setScale(1.4f); icon->setPosition({186,195}); section->addChild(icon);
        constexpr std::array en{"Same","Invert","Separate"}, ruNames{"Вместе","Инверсия","Раздельно"};
        for (int i=0;i<3;++i) {
            checkAction((o.russian?ruNames:en)[i],114,141-i*28,135,i==o.iconMode,[this,i]{
                auto& o=options(); o.iconMode=i; o.mod->setSavedValue("icon-mode",i); secondPalette=false; rebuildLater();
            });
        }
        chip(menu,"P1",147,43,56,21,[this]{secondPalette=false; rebuildLater();},!second);
        chip(menu,"P2",211,43,56,21,[this]{secondPalette=true; rebuildLater();},second,o.iconMode==2);
        showGrid(42,195,1,277);
    }
    void appearance() {
        auto& o=options();
        for (int i=0;i<6;++i) {
            auto color=suite::rgb(suite::palettes[i]);
            auto* tile=buttonFace({color.r,color.g,color.b,255},42,26);
            if (o.theme==suite::palettes[i]) placeText(tile,"*",21,13,16,35,false,{255,222,138});
            auto* btn=CCMenuItemExt::createSpriteExtra(tile,[this,i](auto*){
                auto& o=options(); o.theme=suite::palettes[i]; o.mod->setSavedValue("panel-color",o.theme); rebuildLater();
            });
            btn->setPosition({140.f+47*(i%3),193.f-31*(i/3)}); menu->addChild(btn);
        }
        chip(menu,"Winter",187,101,136,23,[this]{
            auto& o=options();
            o.theme=suite::winterTheme;
            o.mod->setSavedValue("panel-color",o.theme);
            rebuildLater();
        },o.theme==suite::winterTheme);
        action("Edit colours","Свой цвет",187,125,136,[this]{colorPicker(options().theme,[](int c){
            options().theme=c; options().mod->setSavedValue("panel-color",c);
        });});
        constexpr std::array en{"None","Scale","From top","From bottom","From left","From right","Fade in"};
        constexpr std::array ru{"Без анимации","Масштаб","Сверху","Снизу","Слева","Справа","Проявление"};
        for (size_t i=0;i<en.size();++i) {
            float x=310+88*(i%2),y=195-31*(i/2);
            chip(menu,(o.russian?ru:en)[i],x,y,85,23,[this,i]{
                options().animation=int(i); options().mod->setSavedValue("panel-animation",int(i)); rebuildLater();
            },o.animation==int(i));
        }
        action("Preview","Просмотр",398,102,84,[this]{animate();});
        action("Blur Background","Размыть фон",187,75,136,[this]{
            auto& o=options(); o.blur=!o.blur; o.mod->setSavedValue("blur-background",o.blur); updateBlur(); rebuildLater();
        },o.blur);
    }
    void configPage() {
        headerTabs(); auto& o=options();
        if (config==Config::Theme) { appearance(); return; }
        if (config==Config::Language) {
            action("English","English",197,171,148,[this]{options().russian=false; options().mod->setSavedValue("menu-russian",false); rebuildLater();},!o.russian);
            action("Russian","Русский",366,171,148,[this]{options().russian=true; options().mod->setSavedValue("menu-russian",true); rebuildLater();},o.russian);
            return;
        }
        if (config==Config::Button) {
            showGrid(93,112);
            placeText(section,tr("Button size","Размер кнопки"),171,71,12,109);
            slider(298,71,(o.buttonScale-.65f)/1.05f,.44f); displayValue(fmt::format("{:.0f}%",o.buttonScale*100),399,71);
        } else {
            showGrid(150,85);
            chip(menu,tr("Training","Тренировка"),161,30,98,21,[]{openVenadixTraining(false);});
            chip(menu,tr("Replays","Повторы"),278,30,98,21,[]{openVenadixTraining(true);});
            chip(menu,tr("My Mods","Мои моды"),395,30,98,21,[]{openVenadixCatalog();});
            placeText(section,tr("Menu size","Размер меню"),172,74,12,112);
            slider(298,74,(o.uiScale-.72f)/.28f,.44f); displayValue(fmt::format("{:.0f}%",o.uiScale*100),399,74);
        }
    }
    void updateBlur() {
        if (backdrop) { backdrop->removeFromParent(); backdrop=nullptr; }
        auto* scene=CCDirector::get()->getRunningScene();
        if (!options().blur || !scene) return;
        auto size=CCDirector::get()->getWinSize();
        auto* image=CCRenderTexture::create(int(std::ceil(size.width)),int(std::ceil(size.height)));
        if (!image) return;
        bool visible=isVisible();
        setVisible(false);
        image->beginWithClear(0,0,0,1); scene->visit(); image->end();
        setVisible(visible);
        auto* base=image->getSprite();
        auto* group=CCNode::create();
        // Blend nine offset samples of the frozen game screen, with equal final weights.
        int count=0;
        for (int j=-1;j<=1;++j) for (int i=-1;i<=1;++i) {
            auto* sample=CCSprite::createWithTexture(base->getTexture(),base->getTextureRect());
            sample->setFlipY(base->isFlipY()); sample->setColor({140,140,140});
            sample->setScale(1.025f);
            sample->setOpacity(255/++count); sample->setPosition({size.width/2+2*i,size.height/2+2*j});
            group->addChild(sample);
        }
        addChild(group,-1); backdrop=group;
    }
    void fadeTree(CCNode* node) {
        if (auto* rgba=typeinfo_cast<CCRGBAProtocol*>(node)) {
            constexpr int fadeTag=0x564641;
            if (!node->getActionByTag(fadeTag)) {
                auto target=rgba->getOpacity();
                rgba->setOpacity(0);
                auto* fade=CCFadeTo::create(.18f,target); fade->setTag(fadeTag); node->runAction(fade);
            }
            if (rgba->isCascadeOpacityEnabled()) return;
        }
        for (auto child : CCArrayExt<CCNode*>(node->getChildren())) fadeTree(child);
    }
    void animate() {
        auto screen=CCDirector::get()->getWinSize();
        auto center=CCPoint{screen.width/2,screen.height/2};
        m_mainLayer->stopAllActions();
        m_mainLayer->setScale(panelScale); m_mainLayer->setPosition(center);
        int a=options().animation;
        if (a==1) {
            m_mainLayer->setScale(.83f*panelScale);
            m_mainLayer->runAction(CCEaseSineOut::create(CCScaleTo::create(.17f,panelScale)));
        } else if (a>=2 && a<=5) {
            std::array<CCPoint,4> offset{CCPoint{0,screen.height},{0,-screen.height},{-screen.width,0},{screen.width,0}};
            m_mainLayer->setPosition(center+offset[a-2]);
            m_mainLayer->runAction(CCEaseSineOut::create(CCMoveTo::create(.18f,center)));
        } else if (a==6) {
            fadeTree(m_mainLayer);
        }
    }
    void build() {
        if (section) section->removeFromParent();
        section=CCNode::create(); section->setID("hub-page"_spr); m_mainLayer->addChild(section,3);
        menu=CCMenu::create(); menu->setAnchorPoint({0,0}); menu->setContentSize(m_size);
        menu->setPosition({0,0}); section->addChild(menu,5);
        grid=nullptr; bar=nullptr; empty=nullptr; readout=nullptr; scaleControl=nullptr; speedInput=nullptr; speedControl=nullptr;
        section->setPositionX(17);
        auto* frame=CCDrawNode::create();
        frame->setPositionX(-17); section->addChild(frame,-2);
        skin::frame(frame,panelWidth,panelHeight,options().theme);
        sidebar();
        switch (page) {
            case Page::Speedhack: speed(); break;
            case Page::Creator: creator(); break;
            case Page::Config: configPage(); break;
            case Page::Shortcuts: shortcuts(); break;
            case Page::Search: {
                auto* input=TextInput::create(295,tr("Search tools","Поиск"),"chatFont.fnt");
                input->setPosition({277,252}); input->setScale(.9f); input->setString(query); input->setMaxCharCount(64);
                input->setCallback([this](std::string const& q){query=q; fill();});
                section->addChild(input); showGrid(11,219); break;
            }
            case Page::Icons: iconEffects(); break;
            case Page::Labels: {
                constexpr std::array en{"Top left","Top right","Bottom left","Bottom right"};
                constexpr std::array ru{"Сверху слева","Сверху справа","Снизу слева","Снизу справа"};
                auto& o=options();
                action((o.russian?ru:en)[o.labelCorner],(o.russian?ru:en)[o.labelCorner],355,257,169,[this]{
                    auto& o=options(); o.labelCorner=(o.labelCorner+1)%4; o.mod->setSavedValue("label-corner",o.labelCorner); rebuildLater();
                });
                action(editingLabels?"Counters":"Edit layout",editingLabels?"Счётчики":"Порядок и текст",183,257,139,[this]{
                    editingLabels=!editingLabels; rebuildLater();
                });
                if (editingLabels) labelLayout(); else showGrid(11,223);
                break;
            }
            default: showGrid(11,260); break;
        }

    }
    bool initHub() {
        if (!Popup::init(panelWidth,panelHeight,"GJ_square01.png")) return false;
        setID("suite-hub"_spr); m_noElasticity=true;
        m_bgSprite->setVisible(false); m_buttonMenu->setVisible(false); m_buttonMenu->setEnabled(false);
        backMenu=CCMenu::create(); backMenu->setContentSize({0,0}); addChild(backMenu,20);
        auto* arrow=CCSprite::createWithSpriteFrameName("GJ_arrow_03_001.png");
        arrow->setScale(26.f/std::max(arrow->getContentHeight(),arrow->getContentWidth()));
        menuItem(backMenu,arrow,0,0,[this]{onClose(nullptr);});
        version=CCLabelBMFont::create(("WinterMod "+Mod::get()->getVersion().toVString()).c_str(),"chatFont.fnt");
        version->setAnchorPoint({1,0}); version->setScale(.48f);
        static_cast<CCLabelBMFont*>(version)->setColor({154,144,157}); addChild(version,1);
        update(0); updateBlur(); build(); scheduleUpdate();
        return true;
    }
public:
    static void close() {
        if (auto* scene=CCDirector::get()->getRunningScene()) {
            if (auto* hub=static_cast<Hub*>(scene->getChildByID("suite-hub"_spr))) hub->onClose(nullptr);
        }
    }
    static void open() {
        auto* p=new Hub;
        if (!p->initHub()) { delete p; return; }
        p->autorelease(); p->show(); p->animate();
    }
};
}
void openVenadixHub() { Hub::open(); }
void closeVenadixHub() { Hub::close(); }
