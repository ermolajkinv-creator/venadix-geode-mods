#pragma once
#include "generation.hpp"
#include "platform-art.hpp"
#include "../auto-decorator/src/styles.hpp"
#include "../editor-layout/pause-tools.hpp"
#include "../editor-layout/selection-edit.hpp"
#include <Geode/ui/TextInput.hpp>
#include <Geode/modify/EditorPauseLayer.hpp>
#include <charconv>

namespace winter::world {
using namespace geode::prelude;
constexpr char registryID[]="winter/procedural-world-tools";

class Toolbox final : public Popup {
    Ref<CCNode> registry;
    void choose(CCObject* sender) {
        auto action=static_cast<CCMenuItem*>(registry->getChildByTag(static_cast<CCNode*>(sender)->getTag()));
        if(action) { Ref<CCMenuItem> retained=action; onClose(nullptr); retained->activate(); }
    }
public:
    static void open(CCNode* registry) {
        if(!registry) return;
        auto p=new Toolbox;
        if(!p->init(300,182)) { delete p; return; }
        p->autorelease();
        p->registry=registry;
        p->setTitle("World tools");
        int slot=0;
        for(int i=0;i<int(titles.size());++i) if(registry->getChildByTag(i)) {
            pause_tools::button(p,p->m_buttonMenu,titles[i],i,83.f+134*(slot%2),118.f-37*(slot/2),menu_selector(Toolbox::choose));
            ++slot;
        }
        p->show();
    }
};

inline void registerTool(EditorPauseLayer* pause, Tool tool, SEL_MenuHandler showMenu, SEL_MenuHandler generate) {
    auto list=pause->getChildByID(registryID);
    if(!list) {
        list=CCNode::create(); list->setID(registryID); list->setVisible(false); pause->addChild(list);
        pause_tools::add(pause,"Worlds","winter/procedural-worlds",showMenu);
    }
    auto action=CCMenuItem::create(pause,generate);
    action->setTag(int(tool)); list->addChild(action);
}

inline bool number(std::string const& text,uint32_t& value) {
    if(text.empty()) return false;
    auto end=text.data()+text.size();
    auto result=std::from_chars(text.data(),end,value);
    return result.ec==std::errc{} && result.ptr==end;
}

using RecordPlaytest = std::string (*)(LevelEditorLayer*, Options const&, size_t);

class WorldEditor final : public Popup {
    Tool tool;
    RecordPlaytest recordPlaytest=nullptr;
    WeakRef<LevelEditorLayer> editor;
    Ref<CCArray> anchor;
    Options options;
    size_t routeLight=0;
    ButtonSprite *lightControl=nullptr,*layoutControl=nullptr,*artControl=nullptr;
    bool hasSky() const { return medievalPalette(options.palette) && !options.bare; }
    styles::Theme themeFor(unsigned palette) const {
        return wmod::bind(styles::themeForPalette(palette,routeLight));
    }
    TextInput *seedBox=nullptr,*chunkBox=nullptr;
    ButtonSprite *length=nullptr,*feature=nullptr,*styleButton=nullptr;
    CCLabelBMFont* status=nullptr;
    CCDrawNode* sketch=nullptr;
    Mod* preferences() const {
        auto primary=Loader::get()->getLoadedMod("venadix.level-maker");
        return primary ? primary : Mod::get();
    }

    bool read() {
        uint32_t first;
        if((seedBox && !number(seedBox->getString(),options.seed)) || !number(chunkBox->getString(),first) ||
           first>lastChunk || first+options.count>lastChunk+1) return false;
        options.first=int(first);
        return true;
    }
    void message(std::string const& msg) {
        status->setString(msg.c_str()); status->limitLabelWidth(323,.50f,.32f);
    }
    void refresh() {
        length->setString(fmt::format("{} chunks",options.count).c_str());
        if(feature) feature->setString(std::array{"Walk","Normal","Dense"}[options.difficulty]);
        auto name=options.palette<0 ? std::string("Biomes") :
                  std::string(styles::themes[size_t(styles::Style::WorldFirst)+options.palette].name);
        styleButton->setString(name.c_str());
        sketch->clear();
        if(layoutControl) {
            layoutControl->setString(fmt::format("Layout: {}",layoutNames[int(options.layout)]).c_str());
            artControl->setString(options.bare?"Layout only":"With decor");
        }
        if(lightControl) {
            lightControl->setString(medievalPalette(options.palette)?medieval::lighting[routeLight].name.data():"Lighting");
            lightControl->setColor(hasSky()?ccWHITE:ccc3(140,140,140));
        }
        if(!read()) { message(seedBox?"Enter a seed and a chunk range within 0-999.":"Enter a chunk range within 0-999."); return; }
        auto pieces=generate(tool,options);
        if(hasSky()){
            auto rgb=medieval::paints[options.palette-100][routeLight].sky;
            ccColor4F sky{float(rgb>>16)/255.f,float((rgb>>8)&255)/255.f,float(rgb&255)/255.f,1};
            sketch->drawRect({23,121},{329,165},sky,0,sky);
        }
        float dx=300.f/(options.count*chunkWidth);
        for(auto const& p:pieces) {
            float x=26+(p.x-options.first*chunkWidth)*dx, y=131.f+p.y*3.1f;
            auto t=themeFor(p.palette);
            auto rgb=p.ink==Ink::Face?t.faceRGB:(p.ink==Ink::Rim?t.secondaryRGB:t.accentRGB);
            if(options.bare) rgb=p.id==8?0xff8575u:0xc2d7e5u;
            if(jumpOrb(p.id)) rgb=orbColor(p.id);
            if(modePortal(p.id) || p.id==normalGravityPortal) rgb=p.id==cubePortal?0x79f97du:0x45d9ffu;
            ccColor4F color{float((rgb>>16)&255)/255,float((rgb>>8)&255)/255,float(rgb&255)/255,1};
            if(jumpOrb(p.id)) {
                sketch->drawDot({x,y},1.7f,color);
                continue;
            }
            if(modePortal(p.id) || p.id==normalGravityPortal) {
                float halfHeight=p.scaleY*3.1f;
                sketch->drawSegment({x,y-halfHeight},{x,y+halfHeight},1.f,color);
                continue;
            }
            sketch->drawSegment({x,y},{x+std::max(.4f,dx*p.scaleX*.78f),y},
                                std::clamp(p.scaleY*1.1f,.65f,10.f),color);
        }
        message(fmt::format("{} blocks wide / {} objects / one undo",options.count*chunkWidth,(pieces.size()+hasSky())));
    }
    void settings(CCObject* sender) {
        switch(static_cast<CCNode*>(sender)->getTag()) {
            case 0: options.count=options.count==8 ? 1 : options.count*2; break;
            case 1: options.difficulty=(options.difficulty+1)%3; break;
            case 2:
                if(tool==Tool::Route && options.palette>=90 && options.palette<100) {options.palette=firstShowcase;break;}
                if(tool==Tool::Route && options.palette>=firstShowcase) {
                    if(++options.palette>=routePaletteCount)options.palette=-1;
                    break;
                }
                options.palette=options.palette<0 ? 0 : (options.palette>=90 ? -1 : (options.palette/10+1)*10);
                break;
            case 5: {
                auto mod=Loader::get()->getLoadedMod("editortools.auto-decorator");
                if(mod) {
                    auto const& theme=styles::resolve(mod->getSettingValue<std::string>("style"));
                    if(tool==Tool::Route && theme.medieval()) {
                        options.palette=int(theme.medievalIndex())+100;
                        routeLight=medieval::lightIndex(mod->getSettingValue<std::string>("medieval-light"));
                        break;
                    }
                    if(theme.world() || (tool==Tool::Route && theme.showcase())) { options.palette=int(theme.worldIndex()); break; }
                }
                message(tool==Tool::Route?"Choose a Levels or Medieval preset in Decor.":"Choose a world preset from Levels in Decor.");
                return;
            }
            case 10: {
                auto ed=editor.lock();
                if(!recordPlaytest || !ed || ed.data()!=LevelEditorLayer::get()) return;
                auto error=recordPlaytest(ed.data(),options,routeLight);
                if(error.empty()) onClose(nullptr);
                else message(error);
                return;
            }
            case 3: seedBox->setString(std::to_string(mix(options.seed+0x9e3779b9u))); break;
            case 6: options.palette=medievalPalette(options.palette) ? 100+(options.palette-99)%medieval::locations.size() : 100; break;
            case 7:
                if(!hasSky()) {message("Choose Medieval and With decor for sky lighting.");return;}
                routeLight=(routeLight+1)%medieval::lighting.size(); break;
            case 8: options.layout=static_cast<Layout>((unsigned(options.layout)+1)%layoutNames.size()); break;
            case 9: options.bare=!options.bare; break;
            case 4: if(options.palette>=firstShowcase)options.palette=firstShowcase+(options.palette-firstShowcase+1)%(routePaletteCount-firstShowcase);
                    else if(medievalPalette(options.palette)) options.palette=100+(options.palette-99)%medieval::locations.size();
                    else if(options.palette<0) options.palette=0;
                    else options.palette=(options.palette/10)*10+(options.palette+1)%10;
                    break;
        }
        refresh();
    }
    void place(CCObject*) {
        if(!read()) { refresh(); return; }
        auto ed=editor.lock(); if(!ed || !ed->m_editorUI) return;
        venadix::selection_edit::EditBatch batch(ed.data());
        CCPoint origin{15,15};
        if(anchor && anchor->count()>1) { message("Select one origin or clear the selection."); return; }
        if(anchor && anchor->count()) {
            auto error=batch.prepare(anchor);
            if(!error.empty()) { message(error); return; }
            origin=static_cast<GameObject*>(anchor->firstObject())->getPosition()+batch.fileShift;
        } else {
            if(ed.data()!=LevelEditorLayer::get() || ed->m_playbackMode!=PlaybackMode::Not) { message("Stop playback first."); return; }
            batch.layer=std::max<short>(0,ed->m_currentLayer);
            if(ed->isLayerLocked(batch.layer)) { message("Unlock the current editor layer."); return; }
        }
        auto pieces=generate(tool,options);
        std::array<CCSize,2> frames{};
        for(int i=0;!options.bare && i<2;++i) {
            auto name=ObjectToolbox::sharedState()->intKeyToFrame(i==0?3638:1764);
            auto sprite=name ? CCSpriteFrameCache::sharedSpriteFrameCache()->spriteFrameByName(name) : nullptr;
            if(!sprite) { message("Missing a decoration sprite."); return; }
            frames[i]=sprite->getOriginalSize();
            if(frames[i].width<=0 || frames[i].height<=0) { message("Missing sprite dimensions."); return; }
        }
        auto triangle=tool==Tool::Route && !options.bare?artSpriteSize(693):CCSize{};
        if(tool==Tool::Route && !options.bare && (triangle.width<=0 || triangle.height<=0)) {
            message("Missing the platform material sprite."); return;
        }
        size_t count=0;
        std::string records;
        std::array<int,8> groups{};
        for(auto const& piece:pieces) {
            if(tool==Tool::Route && !options.bare && !gameplayPiece(piece) && piece.z>=1) continue;
            ++count;
            int link=0;
            if(piece.link!=GroupRole::None) {
                auto& group=groups[int(piece.x)/chunkWidth-options.first];
                if(!group)group=batch.freeGroup();
                if(!group){ message("No free group for this orb. Try fewer chunks."); return; }
                link=group;
            }
            if(modePortal(piece.id) || piece.id==normalGravityPortal || piece.id==stopDashBlock) {
                fmt::format_to(std::back_inserter(records),"1,{},2,{:.2f},3,{:.2f},128,1,129,{:.3f},20,{}{};",
                    piece.id,origin.x+30*piece.x,origin.y+30*piece.y,piece.scaleY,batch.layer,
                    piece.id==stopDashBlock?",36,1":"");
                continue;
            }
            if(options.bare || jumpOrb(piece.id) || piece.link!=GroupRole::None) {
                fmt::format_to(std::back_inserter(records),"1,{},2,{:.2f},3,{:.2f},6,{:.2f},20,{}{};",
                    piece.id,origin.x+30*piece.x,origin.y+30*piece.y,piece.angle,batch.layer,
                    gameplayProperties(piece,link));
                continue;
            }
            auto t=themeFor(piece.palette);
            if(tool==Tool::Route && piece.id==1)
                count+=appendTileArt(records,t,origin.x+30*piece.x-15,origin.y+30*piece.y-15,30,30,batch.layer,triangle,true);
            auto color=std::array{t.face,t.frame,t.glow,t.accent}[int(piece.ink)];
            CCSize size=(piece.id==1 || piece.id==8) ? CCSize{30,30} : frames[piece.id==1764];
            fmt::format_to(std::back_inserter(records),
                "1,{},2,{:.2f},3,{:.2f},6,{:.2f},20,{},24,{},25,{},128,{:.3f},129,{:.3f},21,1011,22,1011,41,1,42,1,43,{},44,{};",
                piece.id,origin.x+30*piece.x,origin.y+30*piece.y,piece.angle,batch.layer,
                piece.z<0?-1:1,piece.z,30*piece.scaleX/size.width,30*piece.scaleY/size.height,color,color);
        }

        if(hasSky()) {
            auto rgb=medieval::paints[options.palette-100][routeLight].sky;
            fmt::format_to(std::back_inserter(records),
                "1,899,2,{:.2f},3,{:.2f},7,{},8,{},9,{},23,1000,10,0,35,1,36,1,20,{};",
                std::max(0.f,origin.x+30*options.first*chunkWidth-15),origin.y-45,rgb>>16,(rgb>>8)&255,rgb&255,batch.layer);
            ++count;
        }
        auto error=batch.commit(records,count);
        if(!error.empty()) { message(error); return; }
        auto mod=preferences();
        if(seedBox) mod->setSavedValue("world-seed",seedBox->getString());
        if(tool==Tool::Route) {
            mod->setSavedValue("route-shape",int(options.layout));
            mod->setSavedValue("route-bare",options.bare);
            mod->setSavedValue("route-location",options.palette>=100?options.palette:-1);
            mod->setSavedValue("route-light",int(routeLight));
        }
        if(options.palette<100) mod->setSavedValue("world-palette",options.palette);
        mod->setSavedValue("world-difficulty",options.difficulty);
        mod->setSavedValue("world-length",options.count);
        int next=options.first+options.count;
        if(next+options.count<=lastChunk+1) {
            chunkBox->setString(std::to_string(next)); refresh();
            message(fmt::format("Placed. Next range starts at chunk {}.",next));
        } else onClose(nullptr);
    }
    bool setup(LevelEditorLayer* ed,Tool mode,RecordPlaytest record) {
        if(!init(352,mode==Tool::Route?270:239)) return false;
        editor=ed; tool=mode; recordPlaytest=record;
        auto selected=ed->m_editorUI->getSelectedObjects();
        if(!record && selected && selected->count()>1) return false;
        if(selected) anchor=CCArray::createWithArray(selected);
        setTitle(titles[int(tool)]);
        auto label=[&](char const* text,float x,float y) {
            auto l=CCLabelBMFont::create(text,"chatFont.fnt"); l->setScale(.52f);
            l->setPosition({x,y});m_mainLayer->addChild(l);return l;
        };
        auto field=[&](float x,float width,char const* placeholder,char const* id) {
            auto f=TextInput::create({width,28},placeholder,"chatFont.fnt");
            f->setFilter("0123456789"); f->setMaxCharCount(10); f->setID(id);
            f->setPosition({x,184});m_mainLayer->addChild(f);return f;
        };
        label("Start chunk",209,203);
        chunkBox=field(209,80,"0","world-chunk");
        auto mod=preferences();
        bool priorWorld=mod->hasSavedValue("world-seed");
        auto savedSeed=mod->getSavedValue<std::string>("world-seed","12345");
        if(record) {
            number(savedSeed,options.seed);
            label("Jump to the music",87,203);
        } else {
            label("Seed",87,203);
            seedBox=field(87,125,"Seed","world-seed");
            seedBox->setString(savedSeed);
        }
        chunkBox->setString("0");
        options.difficulty=std::clamp(mod->getSavedValue<int>("world-difficulty",1),0,2);
        options.palette=std::clamp(mod->getSavedValue<int>("world-palette",-1),-1,99);
        if(tool==Tool::Route) {
            int location=mod->getSavedValue<int>("route-location",-1);
            if(location>=100 && location<routePaletteCount)options.palette=location;
            // Match previously saved routes. Fresh installs start with the mixed route.
            auto initial=!priorWorld ? Layout::Mixed :
                location==int(100+medieval::golden) ? Layout::GoldenBrown :
                location>=100 ? Layout::Mixed : Layout::Classic;
            options.layout=static_cast<Layout>(std::clamp(mod->getSavedValue<int>("route-shape",int(initial)),0,int(layoutNames.size()-1)));
            options.bare=mod->getSavedValue<bool>("route-bare",!priorWorld);
            routeLight=std::clamp(mod->getSavedValue<int>("route-light",0),0,int(medieval::lighting.size()-1));
        }
        auto count=mod->getSavedValue<int>("world-length",2);
        if(count==1 || count==2 || count==4 || count==8) options.count=count;
        sketch=CCDrawNode::create();m_mainLayer->addChild(sketch);
        auto option=[&](int tag,char const* text,float x,float y,int width) {
            auto sprite=ButtonSprite::create(text,width,0,.49f,true);
            auto btn=CCMenuItemSpriteExtra::create(sprite,this,menu_selector(WorldEditor::settings));
            btn->setTag(tag);btn->setPosition({x,y});m_buttonMenu->addChild(btn);return sprite;
        };
        if(tool==Tool::Route) {
            layoutControl=option(8,"Layout: Mixed",78,228,138);
            option(6,"Medieval",198,228,82);
            lightControl=option(7,"Lighting",290,228,85);
        }
        if(record) option(10,"Record playtest",87,184,130);
        else option(3,"Reroll",299,184,68);
        length=option(0,"2 chunks",tool==Tool::Route?51:68,99,74);
        if(tool==Tool::Route) {
            feature=option(1,"Normal",126,99,65);
            artControl=option(9,"Layout only",214,99,93);
        }
        option(4,"Variant",tool==Tool::Route?303:282,99,68);
        if(Loader::get()->getLoadedMod("editortools.auto-decorator"))
            option(5,"Use Decor",187,63,73);
        styleButton=option(2,"Biomes",80,63,130);
        pause_tools::button(this,m_buttonMenu,"Place",0,285,63,menu_selector(WorldEditor::place));
        status=label("",176,28);
        if(seedBox) seedBox->setCallback([this](auto const&){refresh();});
        chunkBox->setCallback([this](auto const&){refresh();});
        refresh(); return true;
    }
public:
    static void open(LevelEditorLayer* ed,Tool mode,RecordPlaytest record=nullptr) {
        if(!ed || !ed->m_editorUI) return;
        auto popup=new WorldEditor;
        if(!popup->setup(ed,mode,record)) {
            delete popup;
            Notification::create("Select one origin or clear the selection.",NotificationIcon::Info)->show(); return;
        }
        popup->autorelease();popup->show();
    }
};
}
