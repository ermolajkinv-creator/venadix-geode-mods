#include <random>
#include "../../editor-layout/editor-menu.hpp"
#include "monster.hpp"
#include "gallery.hpp"
#include <Geode/Geode.hpp>
#include <Geode/loader/Dispatch.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <Geode/ui/Notification.hpp>
#include <Geode/ui/Popup.hpp>
#include <chrono>
#include <map>
#include <optional>

using namespace geode::prelude;

namespace {
    using namespace monsters;

    struct Texture {
        CCSpriteFrame* frame;
        CCSize size;
    };
    using Textures=std::map<int,Texture>;

    Textures textures() {
        Textures result;
        for(int id:{block,classicEdge,classicCorner,classicRail,spike,shortSpike,smallSpike,
                    jumpOrb,gravityOrb,pinkOrb,greenOrb,redOrb,square,circle,tooth,gradient,halo,rightTriangle}) {
            auto name=ObjectToolbox::sharedState()->intKeyToFrame(id);
            auto* frame=name && *name?CCSpriteFrameCache::sharedSpriteFrameCache()->spriteFrameByName(name):nullptr;
            if(!frame)return {};
            auto size=frame->getOriginalSize();
            if(size.width<=0 || size.height<=0)return {};
            result.emplace(id,Texture{frame,size});
        }
        return result;
    }

    ccColor3B color(Palette palette,float light) {
        float hue=(palette.hue+360)%360/60.f, chroma=light*saturation(palette,light);
        float x=chroma*(1.f-std::abs(std::fmod(hue,2.f)-1.f)),m=light-chroma;
        float channels[][3]={{chroma,x,0},{x,chroma,0},{0,chroma,x},{0,x,chroma},{x,0,chroma},{chroma,0,x}};
        auto rgb=channels[static_cast<int>(hue)];
        return ccc3(std::lround((rgb[0]+m)*255),std::lround((rgb[1]+m)*255),std::lround((rgb[2]+m)*255));
    }

    std::optional<CCPoint> savedOrigin(LevelEditorLayer* editor,CCPoint nativeOrigin) {
        // Ask the editor for the mapping between view coordinates and level-file coordinates.
        auto* anchor=editor->createObject(block,nativeOrigin,true);
        if(!anchor)return std::nullopt;
        auto record=anchor->getSaveString(editor);
        auto delta=nativeOrigin-anchor->getPosition();
        editor->removeObject(anchor,true);
        if(record.empty())return std::nullopt;
        CCPoint pos{0,0};
        std::string_view text{record.c_str(),record.size()};
        if(text.ends_with(';'))text.remove_suffix(1);
        auto fields=geode::utils::string::split(text,",");
        for(size_t i=0;i+1<fields.size();i+=2) {
            if(fields[i]!="2" && fields[i]!="3")continue;
            auto v=geode::utils::numFromString<float>(fields[i+1]);
            if(!v || !std::isfinite(v.unwrap()))return std::nullopt;
            if(fields[i]=="2")pos.x=v.unwrap();else pos.y=v.unwrap();
        }
        return pos+delta;
    }

    template<class Range,class Append>
    CCArray* insertRecords(LevelEditorLayer* editor,Range const& records,Append append) {
        auto* added=CCArray::create();
        std::string batch;
        size_t n=0;
        for(auto const& p:records) {
            append(batch,p);
            if(++n<256 && &p!=&records.back())continue;
            auto* placed=editor->createObjectsFromString(batch.c_str(),true,false);
            if(placed)added->addObjectsFromArray(placed);
            if(!placed || placed->count()!=n) {
                for(auto* o:CCArrayExt<GameObject*>(added))editor->removeObject(o,true);
                editor->m_editorUI->updateButtons();
                return nullptr;
            }
            batch.clear();n=0;
        }
        editor->addToUndoList(UndoObject::createWithArray(added,UndoCommand::Paste),false);
        return added;
    }

    CCArray* insert(LevelEditorLayer* editor,std::vector<Part> const& parts,Textures const& sprites,
                    Palette palette,CCPoint center,short layer) {
        Bounds b(parts);
        CCPoint first{parts.front().x*30,parts.front().y*30};
        CCPoint origin=center-CCPoint{15*(b.left+b.right),15*(b.top+b.bottom)};
        auto grid=[](float pos){return 15.f+30.f*std::round((pos-15.f)/30.f);};
        origin=CCPoint{grid(origin.x+first.x)-first.x,grid(origin.y+first.y)-first.y};
        auto saved=savedOrigin(editor,origin);
        if(!saved)return nullptr;
        // A cluster next to the level start or the ground still fits completely on the grid.
        saved->x+=30.f*std::ceil(std::max(0.f,-saved->x-30.f*b.left)/30.f);
        saved->y+=30.f*std::ceil(std::max(0.f,-saved->y-30.f*b.bottom)/30.f);
        return insertRecords(editor,parts,[&](auto& batch,auto const& p){
            auto size=sprites.at(p.id).size;
            fmt::format_to(std::back_inserter(batch),
                "1,{},2,{:.4f},3,{:.4f},6,{:.3f},20,{},24,9,25,{},128,{:.5f},129,{:.5f}",
                p.id,saved->x+p.x*30,saved->y+p.y*30,p.angle,layer,100+p.z,
                p.w*30/size.width,p.h*30/size.height);
            if(p.flipY)batch+=",5,1";
            if(!isOrb(p.id)) {
                auto hsv=fmt::format("{}a{:.3f}a{:.3f}a1a1",palette.hue,saturation(palette,p.light),p.light-1.f);
                fmt::format_to(std::back_inserter(batch),",21,1011,22,1011,41,1,42,1,43,{},44,{}",hsv,hsv);
            }
            batch.push_back(';');
        });
    }

    class LevelGallery final : public Popup {
        Ref<LevelEditorLayer> editor;
        static constexpr int rows=8, total=std::size(gallery::designs);
        int current=0;
        bool detailed=true;
        ButtonSprite* finishButton=nullptr;
        std::array<CCMenuItemSpriteExtra*,rows> items{};
        std::array<ButtonSprite*,rows> titles{};
        CCLabelBMFont *name=nullptr,*page=nullptr;
        CCSprite* picture=nullptr;

        CCMenuItemSpriteExtra* button(char const* label,int width,float x,float y,
                                      SEL_MenuHandler action,int tag,ButtonSprite** keep=nullptr) {
            auto* sprite=ButtonSprite::create(label,width,0,.48f,true);
            if(keep)*keep=sprite;
            auto* item=CCMenuItemSpriteExtra::create(sprite,this,action);
            item->setPosition({x,y});item->setScale(.76f);item->setTag(tag);
            m_buttonMenu->addChild(item);
            return item;
        }
        void refresh() {
            auto const& design=gallery::designs[current];
            int start=current/rows*rows;
            for(int i=0;i<rows;++i) {
                bool present=start+i<total;
                items[i]->setVisible(present);
                if(!present)continue;
                titles[i]->setString(gallery::designs[start+i].title);
                titles[i]->setColor(start+i==current?ccWHITE:ccc3(170,176,185));
            }
            name->setString(design.title);
            name->setScale(.48f);
            float w=name->getContentSize().width;
            if(w>0)name->setScale(std::min(.48f,166.f/w));
            page->setString(fmt::format("{} / {}",start/rows+1,(total+rows-1)/rows).c_str());
            if(picture){picture->removeFromParent();picture=nullptr;}
            finishButton->setString(detailed?"Detailed":"Original");
            auto data=gallery::preview(design,detailed);
            picture=editor->m_editorUI->spriteFromObjectString(data.c_str(),true,false,
                design.visibleAndHiddenParts+(detailed?design.detailCount:0),nullptr,nullptr,nullptr);
            if(picture) {
                auto size=picture->getContentSize();
                if(size.width>0 && size.height>0) {
                    picture->setScale(std::min(162.f/size.width,131.f/size.height));
                    picture->setAnchorPoint({.5f,.5f});picture->setPosition({282,142});
                    m_mainLayer->addChild(picture);
                }else picture=nullptr;
            }
            Mod::get()->setSavedValue("roster-index",current);
        }
        void select(CCObject* sender) {
            int next=current/rows*rows+static_cast<CCNode*>(sender)->getTag();
            if(next<total){current=next;refresh();}
        }
        void onFinish(CCObject*) {
            detailed=!detailed;
            Mod::get()->setSavedValue("collection-detailed",detailed);
            refresh();
        }
        void turnPage(CCObject* sender) {
            constexpr int pages=(total+rows-1)/rows;
            int dir=static_cast<CCNode*>(sender)->getTag();
            current=((current/rows+dir+pages)%pages)*rows;
            refresh();
        }
        void place(CCObject*) {
            auto* ui=editor->m_editorUI;
            if(!ui || ui->m_isPaused || editor->m_playbackMode!=PlaybackMode::Not)return;
            short layer=std::max<short>(editor->m_currentLayer,0);
            if(editor->isLayerLocked(layer)){
                Notification::create("Unlock the target editor layer first",NotificationIcon::Warning)->show();return;
            }
            auto win=CCDirector::get()->getWinSize();
            auto center=editor->m_objectLayer->convertToNodeSpace({win.width*.5f,win.height*.5f});
            if(!std::isfinite(center.x)||!std::isfinite(center.y))return;
            auto origin=savedOrigin(editor,center);
            if(!origin)return;
            auto const& d=gallery::designs[current];
            auto offset=[](float value,float edge){
                return 30.f*std::max(std::round(value/30.f),std::ceil(-edge/30.f));
            };
            std::vector<int> ids(d.groupCount+1);
            std::unordered_set<int> reserved;
            for(int i=1;i<=d.groupCount;++i) {
                int id=editor->getNextFreeGroupID(reserved);
                if(id<=0 || id>9999 || reserved.find(id)!=reserved.end()){
                    Notification::create("No free groups for this monster",NotificationIcon::Warning)->show();return;
                }
                ids[i]=id;reserved.insert(id);
            }
            auto* added=insertRecords(editor,d.parts(detailed),[&](auto& batch,auto const& piece){
                gallery::append(batch,piece,offset(origin->x,d.left),offset(origin->y,d.bottom),layer,ids);
            });
            if(!added){Notification::create("Could not insert this monster",NotificationIcon::Error)->show();return;}
            ui->changeSelectedObjects(added,true);ui->updateButtons();ui->updateObjectInfoLabel();onClose(nullptr);
        }
        bool setup(LevelEditorLayer* level) {
            if(!Popup::init(392,272,"GJ_square05.png"))return false;
            editor=level;
            detailed=Mod::get()->getSavedValue<bool>("collection-detailed",true);
            auto* mod=Mod::get();
            int old=mod->getSavedValue<int>("collection-index",-1);
            int fallback=old>=0 && old<static_cast<int>(std::size(gallery::previousSelection))
                ? gallery::previousSelection[old] : 0;
            current=std::clamp(mod->getSavedValue<int>("roster-index",fallback),0,total-1);
            if (mod->getSettingValue<bool>("gallery-shuffle"))
                {
                    static std::mt19937 galleryRng{std::random_device{}()};
                    current = std::uniform_int_distribution<int>(0, total - 1)(galleryRng);
                }
            setTitle("Monster collection","goldFont.fnt",.72f,14);
            for(int i=0;i<rows;++i)
                items[i]=button("Monster",190,105,220-i*24,menu_selector(LevelGallery::select),i,&titles[i]);
            button("<",42,58,24,menu_selector(LevelGallery::turnPage),-1);
            button(">",42,153,24,menu_selector(LevelGallery::turnPage),1);
            page=CCLabelBMFont::create("","bigFont.fnt");page->setScale(.43f);
            page->setPosition({105,24});m_mainLayer->addChild(page);
            name=CCLabelBMFont::create("","bigFont.fnt");name->setPosition({282,224});
            m_mainLayer->addChild(name);
            button("Place",134,282,25,menu_selector(LevelGallery::place),0);
            button("Detailed",121,282,57,menu_selector(LevelGallery::onFinish),0,&finishButton);
            refresh();return true;
        }
    public:
        static LevelGallery* create(LevelEditorLayer* level) {
            auto* p=new LevelGallery;
            if(!p->setup(level)){delete p;return nullptr;}
            p->autorelease();return p;
        }
    };

    class Maker final : public Popup {
        Ref<LevelEditorLayer> editor;
        Textures sprites;
        editortools::MonsterFinish finish;
        std::vector<Part> parts;
        bool random=false;
        int preset=0, palette=0, count=1;
        uint32_t seed=1;
        CCNode* picture=nullptr;
        std::array<ButtonSprite*,2> tabs{};
        ButtonSprite *variant=nullptr,*amount=nullptr;
        CCLabelBMFont* colorName=nullptr;
        CCDrawNode* marker=nullptr;

        CCMenuItemSpriteExtra* button(CCNode* sprite,SEL_MenuHandler handler,int tag,float x,float y,float scale) {
            auto* b=CCMenuItemSpriteExtra::create(sprite,this,handler);
            b->setTag(tag);b->setPosition({x,y});b->setScale(scale);m_buttonMenu->addChild(b);
            return b;
        }
        ButtonSprite* textButton(char const* text,int width,SEL_MenuHandler handler,int tag,float x,float y,float scale) {
            auto* sprite=ButtonSprite::create(text,width,0,.50f,true);
            button(sprite,handler,tag,x,y,scale);
            return sprite;
        }
        void refresh() {
            parts=cluster(preset,random,count,random?seed:13u+97u*preset,finish);
            auto p=palettes[palette];
            colorName->setString(p.name);
            marker->setPosition({33.f+palette*29.f,60});
            tabs[0]->setColor(random?ccc3(151,153,170):ccWHITE);
            tabs[1]->setColor(random?ccWHITE:ccc3(151,153,170));
            variant->setString(random?"Reroll":presets[preset]);
            amount->setString(fmt::format("Heads: {}",count).c_str());
            if(picture)picture->removeFromParent();
            constexpr int width=307,height=107;
            auto* scene=CCNode::create();
            Bounds b(parts);
            // Keep the preview zoom fixed when switching between one head and a cluster.
            constexpr float scale=std::min((width-8)/22.f,(height-6)/12.3f);
            float ox=width*.5f-scale*(b.left+b.right)*.5f, oy=height*.5f-scale*(b.bottom+b.top)*.5f;
            for(auto const& part:parts) {
                auto tex=sprites.at(part.id);
                auto* s=CCSprite::createWithSpriteFrame(tex.frame);
                s->setScaleX(part.w*scale/tex.size.width);s->setScaleY((part.flipY?-1.f:1.f)*part.h*scale/tex.size.height);
                s->setRotation(part.angle);s->setColor(isOrb(part.id)?ccWHITE:color(p,part.light));
                s->setPosition({ox+part.x*scale,oy+part.y*scale});scene->addChild(s,part.z);
            }
            // Cache the many native sprites in one preview draw between clicks.
            if(auto* image=CCRenderTexture::create(width,height)) {
                image->beginWithClear(.069f,.064f,.094f,1.f);scene->visit();image->end();
                picture=image;picture->setPosition({174,159});
            }else{
                picture=scene;picture->setPosition({174-width*.5f,159-height*.5f});
            }
            m_mainLayer->addChild(picture,1);
        }

        int savedPalette() const {
            return std::clamp(Mod::get()->getSavedValue<int>(random?"palette-random":"palette-monsters",random?0:1),
                              0,static_cast<int>(palettes.size()-1));
        }
        void onTab(CCObject* s) {
            random=static_cast<CCNode*>(s)->getTag()==1;
            palette=savedPalette();
            Mod::get()->setSavedValue("random-tab",random);
            refresh();
        }
        void onGallery(CCObject*) {
            if(auto* gallery=LevelGallery::create(editor)){onClose(nullptr);gallery->show();}
        }
        void onVariant(CCObject*) {
            if(random){Dice d{seed};d.pick(17);seed=d.state;}
            else {preset=(preset+1)%presets.size();Mod::get()->setSavedValue("preset",preset);}
            refresh();
        }
        void onCount(CCObject*) {
            count=count%3+1;Mod::get()->setSavedValue("heads",count);refresh();
        }
        void onPalette(CCObject* s) {
            palette=static_cast<CCNode*>(s)->getTag();
            Mod::get()->setSavedValue(random?"palette-random":"palette-monsters",palette);refresh();
        }
        void onPlace(CCObject*) {
            auto* ui=editor->m_editorUI;
            if(!ui || ui->m_isPaused || editor->m_playbackMode!=PlaybackMode::Not)return;
            short layer=std::max<short>(0,editor->m_currentLayer);
            if(editor->isLayerLocked(layer)) {
                Notification::create("Unlock the target editor layer first",NotificationIcon::Warning)->show();return;
            }
            auto win=CCDirector::get()->getWinSize();
            auto center=editor->m_objectLayer->convertToNodeSpace({win.width*.5f,win.height*.5f});
            if(!std::isfinite(center.x) || !std::isfinite(center.y))return;
            auto* added=insert(editor,parts,sprites,palettes[palette],center,layer);
            if(!added){Notification::create("Could not insert the cluster",NotificationIcon::Error)->show();return;}
            ui->changeSelectedObjects(added,true);ui->updateButtons();ui->updateObjectInfoLabel();onClose(nullptr);
        }
        bool setup(LevelEditorLayer* level) {
            if(!level || !level->m_editorUI || !level->m_objectLayer)return false;
            geode::Dispatch<editortools::MonsterFinish*>(editortools::monsterFinishEvent).send(&finish);
            if(!finish.paint) {
                Notification::create("Enable Winter Auto Decorator",NotificationIcon::Error)->show();return false;
            }
            sprites=textures();
            if(sprites.empty()){Notification::create("Missing Geometry Dash sprites",NotificationIcon::Error)->show();return false;}
            if(!Popup::init(348,278,"GJ_square05.png"))return false;
            editor=level;
            auto mod=Mod::get();
            random=mod->getSavedValue<bool>("random-tab",false);
            preset=std::clamp(mod->getSavedValue<int>("preset",0),0,static_cast<int>(presets.size()-1));
            palette=savedPalette();
            count=std::clamp(mod->getSavedValue<int>("heads",1),1,3);
            seed=static_cast<uint32_t>(std::chrono::steady_clock::now().time_since_epoch().count())|1u;
            setTitle("Winter Clubstep Monster Maker","goldFont.fnt",.69f,15.f);
            tabs[0]=textButton("Monsters",106,menu_selector(Maker::onTab),0,78,236,.82f);
            tabs[1]=textButton("Random",106,menu_selector(Maker::onTab),1,174,236,.82f);
            variant=textButton("Chain Maw",121,menu_selector(Maker::onVariant),0,112,90,.83f);
            amount=textButton("Heads: 1",110,menu_selector(Maker::onCount),0,235,90,.83f);
            for(size_t i=0;i<palettes.size();++i) {
                auto* swatch=CCLayerColor::create({40,38,54,255},25,18);
                swatch->ignoreAnchorPointForPosition(false);
                auto c=color(palettes[i],.92f);
                auto* chip=CCLayerColor::create({c.r,c.g,c.b,255},21,14);
                chip->setPosition({2,2});swatch->addChild(chip);
                button(swatch,menu_selector(Maker::onPalette),static_cast<int>(i),33+i*29.f,61,1);
            }
            marker=CCDrawNode::create();marker->drawSegment({-9,-10},{9,-10},1,{1,1,1,1});
            m_mainLayer->addChild(marker,2);
            colorName=CCLabelBMFont::create("Violet","bigFont.fnt");
            colorName->setPosition({305,61});colorName->setScale(.36f);m_mainLayer->addChild(colorName,2);
            textButton("Place",122,menu_selector(Maker::onPlace),0,174,26,.94f);
            textButton("Level",106,menu_selector(Maker::onGallery),0,270,236,.82f);
            refresh();return true;
        }
    public:
        static void open(LevelEditorLayer* level) {
            auto* p=new Maker;
            if(p->setup(level)){p->autorelease();p->show();}else delete p;
        }
    };
}

class $modify(MonsterEditor,EditorUI) {
    struct Fields { bool visible=true; };
    bool init(LevelEditorLayer* editor) {
        if(!EditorUI::init(editor))return false;
        auto* menu=CCMenu::create();menu->setID("maker-menu"_spr);
        auto* item=CCMenuItemSpriteExtra::create(ButtonSprite::create("Monsters",.49f),this,menu_selector(MonsterEditor::onMaker));
        item->setScale(.83f);item->setID("open-maker"_spr);
        menu->addChild(item);menu->setVisible(m_fields->visible);venadix::editor_menu::add(this,menu);
        return true;
    }
    void showUI(bool show) {
        EditorUI::showUI(show);m_fields->visible=show;
        if(auto* menu=getChildByID("maker-menu"_spr))menu->setVisible(show);
    }
    void onMaker(CCObject*) {
        if(!m_isPaused && m_editorLayer && m_editorLayer->m_playbackMode==PlaybackMode::Not)Maker::open(m_editorLayer);
    }
};
