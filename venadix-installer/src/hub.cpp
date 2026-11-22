#include "panel.hpp"
#include "hub-model.hpp"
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
void placeText(CCNode* node,std::string const& text,float x,float y,float font,float width,bool left=false,ccColor3B color={245,241,247}) {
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
class Grid final : public ScrollLayer {
public:
    enum Action { Toggle,Star,Adjust };
    using Callback=std::function<void(Tool,Action)>;
private:
    std::vector<Tool> items;
    Callback callback;
    CCPoint down{};
    int finger=-1;
    bool moved=false;
    bool secondPalette=false;
    float fullHeight;
    Grid(float h,std::vector<Tool> values,Callback cb,bool second)
      : ScrollLayer({0,0,340,h},true,true),items(std::move(values)),callback(std::move(cb)),secondPalette(second),fullHeight(std::max(h,27.f*((items.size()+1)/2))) {}
    bool inside(CCPoint world) { return CCRect{{0,0},getContentSize()}.containsPoint(convertToNodeSpace(world)); }
    static bool adjustable(Tool t) { return t==respawn || t==autoClick || t==waveSize || t==pitchShift || tintTool(t); }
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
        auto i=hit(local.x,local.y,fullHeight,int(items.size()));
        if (i<0) return;
        Tool tool=items[i]; auto x=std::fmod(local.x,170.f);
        callback(tool,x>=150 ? Star : adjustable(tool) && x>=116 ? Adjust : Toggle);
    }
    void populate() {
        m_contentLayer->setContentSize({340,fullHeight});
        for (size_t i=0;i<items.size();++i) {
            auto t=items[i]; auto& o=options();
            auto* row=CCLayerColor::create(i/2%2 ? ccc4(44,38,48,237) : ccc4(34,30,39,235),169,26);
            row->setAnchorPoint({0,0}); // ScrollLayer culls rows using their anchor.
            row->setPosition({float(i%2)*170,fullHeight-float(i/2+1)*27}); m_contentLayer->addChild(row);
            auto* box=CCSprite::createWithSpriteFrameName(o.checked(t) ? "GJ_checkOn_001.png" : "GJ_checkOff_001.png");
            box->setScale(18.f/box->getContentWidth()); box->setPosition({12,13}); row->addChild(box);
            placeText(row,o.russian ? ru[t] : entries[t].title,24,13,11,adjustable(t)?89:123,true);
            if (t==respawn || t==autoClick || t==waveSize || t==pitchShift) {
                std::string v=t==respawn ? fmt::format("{}s+",delays[o.delay]) : t==pitchShift ? fmt::format("{:+} st",(o.semitones-3)*2) : t==waveSize ? fmt::format("{:.2g}x+",.5+.25*o.waveWidth) : fmt::format("{}+",clickRates[o.clickRate]);
                placeText(row,v,133,13,10,32,false,{255,210,110});
            } else if (tintTool(t)) {
                auto c=suite::rgb((secondPalette?o.secondColors:o.colors)[channel(t)]);
                auto* swatch=CCLayerColor::create({c.r,c.g,c.b,255},24,13);
                swatch->setPosition({120,6}); row->addChild(swatch);
            }
            auto* star=CCSprite::createWithSpriteFrameName("GJ_starsIcon_001.png");
            if (star) {
                star->setScale(10.f/star->getContentWidth()); star->setPosition({159,13});
                star->setOpacity(o.fav[t]?255:65); row->addChild(star);
            } else placeText(row,"*",159,13,14,17,false,o.fav[t]?ccc3(255,218,99):ccc3(115,107,123));
        }
        scrollToTop();
    }
public:
    static Grid* create(float height,std::vector<Tool> values,Callback callback,bool second) {
        auto* g=new Grid(height,std::move(values),std::move(callback),second); g->populate(); g->autorelease(); return g;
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
    bool secondPalette=false,editingLabels=false,picking=false;
    int metricIndex=0;
    async::TaskHolder<file::PickResult> picker;
    std::string query;
    float gridY=0, gridH=0, panelScale=1;
    CCSize viewport{};
    Slider* scaleControl=nullptr;
    Slider* speedControl=nullptr;
    TextInput* speedInput=nullptr;
    void update(float) override {
        auto size=CCDirector::get()->getWinSize();
        bool resized=size.width!=viewport.width || size.height!=viewport.height;
        if (resized) {
            viewport=size;
            m_mainLayer->stopAllActions();
            m_mainLayer->setPosition(size/2);
            setContentSize(size);
            if (backdrop) updateBlur();
        } else if (scaleControl && scaleControl->getThumb()->isSelected()) return;
        auto fit=std::min({1.f,(size.width-18)/m_size.width,(size.height-14)/m_size.height})*options().uiScale;
        if (resized || std::abs(panelScale-fit)>.001f) { panelScale=fit; m_mainLayer->setScale(fit); }
    }
    void chip(CCMenu* target,std::string const& text,float x,float y,float w,float h,std::function<void()> cb,bool selected=false,bool enabled=true) {
        auto c=suite::rgb(options().theme);
        auto* tile=buttonFace(selected?ccc4(c.r+int((255-c.r)*.20),c.g+int((255-c.g)*.20),c.b+int((255-c.b)*.20),255):ccc4(28,25,34,244),w,h);
        if (selected) {
            auto* stripe=CCLayerColor::create({255,207,107,255},2,h); tile->addChild(stripe);
        }
        placeText(tile,text,w/2,h/2,h>=24?13:11,w-6,false,enabled ? ccc3(250,245,250):ccc3(130,126,135));
        auto* item=CCMenuItemExt::createSpriteExtra(tile,[cb=std::move(cb)](CCMenuItemSpriteExtra*){cb();});
        item->setPosition({x,y}); item->setEnabled(enabled); target->addChild(item);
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
        if (a==Grid::Star) o.star(t);
        else if (a==Grid::Adjust && tintTool(t)) {
            int i=channel(t); bool second=page==Page::Icons && secondPalette && o.iconMode==2;
            colorPicker((second ? o.secondColors : o.colors)[i],[i,t,second](int rgb) {
                auto& o=options(); (second ? o.secondColors : o.colors)[i]=rgb;
                o.mod->setSavedValue((second?"icon2-rgb-":"icon-rgb-")+std::to_string(i),rgb); o.set(t,true);
            }); return;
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
            auto message=page==Page::Favourites ? tr("Tap a star beside a tool.","Нажми звезду рядом с функцией.") : tr("No matches","Ничего не найдено");
            empty=caption(message,14,316); empty->setPosition({279,133}); section->addChild(empty); return;
        }
        bool scroll=27*((items.size()+1)/2)>gridH;
        grid=Grid::create(gridH,std::move(items),[this](Tool t,Grid::Action a){edit(t,a);},page==Page::Icons && secondPalette && options().iconMode==2);
        grid->setPosition({109,gridY}); section->addChild(grid);
        if (keep) grid->restore(old);
        if (scroll) {
            bar=Scrollbar::create(grid); bar->setPosition({455,gridY+gridH/2}); section->addChild(bar);
        }
        cocos::handleTouchPriority(this);
    }
    void showGrid(float y,float height) { gridY=y; gridH=height; fill(); }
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
        float y=238;
        for (auto p:visible) {
            chip(menu,(o.russian?pagesRu:pages)[int(p)],56,y,91,18,[this,p]{nav(p);},p==page);
            y-=19.6f;
        }
    }
    void headerTabs() {
        constexpr std::array en{"Menu","Button","Theme","Language"};
        constexpr std::array ru{"Меню","Кнопка","Тема","Язык"};
        for (int i=0;i<4;++i) chip(menu,(options().russian?ru:en)[i],151+85*i,234,81,21,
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
        speedInput->setPosition({280,216}); speedInput->setScale(.8f);
        speedInput->setString(fmt::format("{:.2f}",o.speed),false);
        speedInput->setCallback([this](std::string const& value) {
            if (auto v=controls::parseSpeed(value)) {
                options().setSpeed(*v);
                if (speedControl) speedControl->setValue((*v-.1f)/2.9f);
            }
        });
        section->addChild(speedInput);
        placeText(section,tr("Speed","Скорость"),193,216,13,78);
        slider(279,178,(o.speed-.1f)/2.9f,.85f);
        action(o.speedOn?"Enabled":"Disabled",o.speedOn?"Включено":"Выключено",170,141,115,[this]{
            auto& o=options(); o.speedOn=!o.speedOn; o.mod->setSavedValue("speed-enabled",o.speedOn); rebuildLater();
        },o.speedOn);
        action("Reset to 1x","Сброс до 1x",379,141,112,[this]{ options().setSpeed(1); rebuildLater(); });
        showGrid(96,29);
        for (size_t i=0;i<suite::presets.size();++i) {
            float value=suite::presets[i];
            chip(menu,fmt::format("{:.2f}",value),130+i*42,81,39,21,[this,value]{options().setSpeed(value); rebuildLater();},std::abs(value-o.speed)<.004f);
        }
        size_t count=std::count_if(o.customPresets.begin(),o.customPresets.end(),[](float v){return v>0;});
        for (size_t i=0;i<count;++i) {
            float value=o.customPresets[i];
            chip(menu,fmt::format("{:.2f}",value),132+i*48,54,45,20,[this,value]{options().setSpeed(value); rebuildLater();});
        }
        chip(menu,"+",392,54,32,20,[this,count]{
            if (count>=4) return;
            auto& o=options(); o.customPresets[count]=o.speed;
            o.mod->setSavedValue("speed-preset-"+std::to_string(count),o.speed); rebuildLater();
        },false,count<4);
        chip(menu,"-",430,54,32,20,[this,count]{
            if (!count) return;
            auto& o=options(); o.customPresets[count-1]=0;
            o.mod->setSavedValue("speed-preset-"+std::to_string(count-1),0.f); rebuildLater();
        },false,count>0);
    }
    void creator() {
        showGrid(100,141);
        auto zoom=[](float factor){
            auto* ed=LevelEditorLayer::get();
            if (ed && ed->m_editorUI && ed->m_objectLayer)
                ed->m_editorUI->updateZoom(factor==0 ? 1.f : std::clamp(ed->m_objectLayer->getScale()*factor,.05f,12.f));
        };
        bool active=EditorUI::get()!=nullptr;
        action("Zoom -","Зум -",164,79,100,[=]{zoom(.75f);},false,active);
        action("1:1","1:1",280,79,100,[=]{zoom(0);},false,active);
        action("Zoom +","Зум +",396,79,100,[=]{zoom(1.3333f);},false,active);

    }
    template<class T> static T* find(CCNode* parent) {
        if (!parent) return nullptr;
        if (auto* direct=parent->getChildByType<T>(0)) return direct;
        if (auto* play=PlayLayer::get(); play && play->getParent()==parent) return play->getChildByType<T>(0);
        return nullptr;
    }
    void pauseAction(bool practice) {
        auto* pause=find<PauseLayer>(CCDirector::get()->getRunningScene()); auto* play=PlayLayer::get();
        if (!pause || !play) return;
        WeakRef<PauseLayer> weak(pause); bool wasPractice=play->m_isPracticeMode;
        onClose(nullptr);
        queueInMainThread([weak,practice,wasPractice] {
            if (auto p=weak.lock();p && p->isRunning()) {
                if (!practice) p->onRestart(nullptr);
                else if (wasPractice) p->onNormalMode(nullptr); else p->onPracticeMode(nullptr);
            }
        });
    }
    void shortcuts() {
        bool paused=find<PauseLayer>(CCDirector::get()->getRunningScene())!=nullptr;
        action("Restart Attempt","Начать заново",194,203,158,[this]{pauseAction(false);},false,paused);
        action("Toggle Practice","Режим практики",365,203,158,[this]{pauseAction(true);},false,paused);
        action("Open Settings","Настройки игры",194,161,158,[]{MoreOptionsLayer::create()->show();});
        action("Graphics Settings","Настройки графики",365,161,158,[]{VideoOptionsLayer::create()->show();});
        action("Training","Тренировка",194,119,158,[]{openVenadixTraining(false);});
        action("Replays","Повторы",365,119,158,[]{openVenadixTraining(true);});
        action("My Mods","Мои моды",194,77,158,[]{openVenadixCatalog();});
        action("Back","Назад",365,77,158,[this]{onClose(nullptr);});
    }
    void profileFile(bool save) {
        if (picking) return;
        file::FilePickOptions opts;
        if (save) opts.defaultPath="Venadix-HUD.txt";
#ifdef GEODE_IS_ANDROID
        opts.filters.push_back({"Venadix HUD",{"text/plain","application/octet-stream"}});
#elif defined(GEODE_IS_IOS)
        opts.filters.push_back({"Venadix HUD",{"txt"}});
#else
        opts.filters.push_back({"Venadix HUD",{"*.txt"}});
#endif
        picking=true;
        picker.spawn(file::pick(save?file::PickMode::SaveFile:file::PickMode::OpenFile,std::move(opts)),
            [this,save](file::PickResult result) {
                picking=false;
                if (!result) { FLAlertLayer::create("Venadix HUD",result.unwrapErr(),"OK")->show(); return; }
                if (!result.unwrap()) return;
                auto path=*result.unwrap();
                if (save) {
                    auto written=file::writeString(path,hud::encode(options().profile()));
                    if (!written) FLAlertLayer::create("Venadix HUD",written.unwrapErr(),"OK")->show();
                    return;
                }
                std::ifstream stream(path,std::ios::binary);
                std::array<char,4097> bytes{};
                stream.read(bytes.data(),bytes.size());
                auto parsed=hud::decode(std::string(bytes.data(),size_t(stream.gcount())));
                if (!parsed) { FLAlertLayer::create("Venadix HUD",tr("Choose a Venadix HUD profile.","Выбери файл профиля Venadix HUD."),"OK")->show(); return; }
                options().importLayout(*parsed);
                rebuildLater();
            });
    }
    void labelLayout() {
        auto& o=options(); auto t=o.order[metricIndex];
        auto choose=[this](int delta) {
            int n=int(hud::metrics.size());
            metricIndex=(metricIndex+delta+n)%n; rebuildLater();
        };
        auto move=[this](int delta) {
            auto& o=options(); int i=metricIndex+delta;
            if (i<0 || i>=int(o.order.size())) return;
            std::swap(o.order[i],o.order[metricIndex]); metricIndex=i; o.saveLayout(); rebuildLater();
        };
        action("<","<",131,199,39,[=]{choose(-1);});
        action(">",">",427,199,39,[=]{choose(+1);});
        placeText(section,o.russian?ru[t]:entries[t].title,279,199,15,236);
        chip(menu,o.flags[t]?tr("Visible","Видно"):tr("Hidden","Скрыто"),171,166,111,21,[this,t]{
            auto& o=options(); o.set(t,!o.flags[t]); rebuildLater();
        },o.flags[t]);
        action("Move up","Выше",291,166,106,[=]{move(-1);},false,metricIndex>0);
        action("Move down","Ниже",397,166,98,[=]{move(1);},false,metricIndex+1<int(o.order.size()));
        auto* custom=TextInput::create(308,tr("Custom label text","Своя надпись"),"chatFont.fnt");
        custom->setPosition({278,124}); custom->setScale(.91f); custom->setMaxCharCount(48); custom->setString(o.customText);
        custom->setCallback([](std::string const& text) {
            auto& o=options(); if (!hud::validText(text)) return;
            o.customText=text; o.set(customLabel,!text.empty()); o.saveLayout();
        });
        section->addChild(custom);
        action("Import","Импорт",193,78,153,[this]{profileFile(false);});
        action("Export","Экспорт",365,78,153,[this]{profileFile(true);});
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
            showGrid(133,77);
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
        auto c=suite::rgb(options().theme);
        auto* paper=CCLayerColor::create({c.r,c.g,c.b,251},447,233); paper->setPosition({10,14}); section->addChild(paper,-2);
        sidebar();
        chip(menu,tr("Training","Тренировка"),161,28,98,19,[]{openVenadixTraining(false);});
        chip(menu,tr("Replays","Повторы"),278,28,98,19,[]{openVenadixTraining(true);});
        chip(menu,tr("My Mods","Мои моды"),395,28,98,19,[]{openVenadixCatalog();});
        switch (page) {
            case Page::Speedhack: speed(); break;
            case Page::Creator: creator(); break;
            case Page::Config: configPage(); break;
            case Page::Shortcuts: shortcuts(); break;
            case Page::Search: {
                auto* input=TextInput::create(295,tr("Search tools","Поиск"),"chatFont.fnt");
                input->setPosition({277,229}); input->setScale(.9f); input->setString(query); input->setMaxCharCount(64);
                input->setCallback([this](std::string const& q){query=q; fill();});
                section->addChild(input); showGrid(43,161); break;
            }
            case Page::Icons: {
                constexpr std::array en{"Same","Invert","Separate"}, ru{"Одинаково","Инверсия","Раздельно"};
                auto& o=options();
                for (int i=0;i<3;++i) chip(menu,(o.russian?ru:en)[i],155+i*91,229,85,22,[this,i]{
                    auto& o=options(); o.iconMode=i; o.mod->setSavedValue("icon-mode",i); secondPalette=false; rebuildLater();
                },o.iconMode==i);
                chip(menu,secondPalette?"P2":"P1",426,229,45,22,[this]{secondPalette=!secondPalette; rebuildLater();},false,o.iconMode==2);
                showGrid(56,149); break;
            }
            case Page::Labels: {
                constexpr std::array en{"Top left","Top right","Bottom left","Bottom right"};
                constexpr std::array ru{"Сверху слева","Сверху справа","Снизу слева","Снизу справа"};
                auto& o=options();
                action((o.russian?ru:en)[o.labelCorner],(o.russian?ru:en)[o.labelCorner],355,227,169,[this]{
                    auto& o=options(); o.labelCorner=(o.labelCorner+1)%4; o.mod->setSavedValue("label-corner",o.labelCorner); rebuildLater();
                });
                action(editingLabels?"Counters":"Edit layout",editingLabels?"Счётчики":"Порядок и текст",183,227,139,[this]{
                    editingLabels=!editingLabels; rebuildLater();
                });
                if (editingLabels) labelLayout(); else showGrid(43,164);
                break;
            }
            default: showGrid(43,199); break;
        }
        cocos::handleTouchPriority(this);
    }
    bool initHub() {
        if (!Popup::init(468,276,"GJ_square05.png")) return false;
        setID("suite-hub"_spr); setTitle("VenadixMod","goldFont.fnt",.70f,13); m_noElasticity=true;
        // Fit the close button inside the title band, including on nearly square screens.
        auto* icon=m_closeBtn->getNormalImage();
        icon->setScale(icon->getScale()*std::min(1.f,26.f/m_closeBtn->getContentHeight()));
        m_closeBtn->updateSprite();
        auto half=m_closeBtn->getContentSize()/2;
        m_closeBtn->updateAnchoredPosition(Anchor::TopLeft,{half.width+2,-half.height-1});
        update(0); updateBlur(); build(); scheduleUpdate();
        return true;
    }
public:
    static void open() {
        auto* p=new Hub;
        if (!p->initHub()) { delete p; return; }
        p->autorelease(); p->show(); p->animate();
    }
};
}
void openVenadixHub() { Hub::open(); }
