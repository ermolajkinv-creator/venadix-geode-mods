#include "font-picker.hpp"
#include "render.hpp"
#include "../../editor-layout/editor-menu.hpp"
#include "../../image-importer/src/placement.hpp"
#include <Geode/modify/EditorUI.hpp>
#include <Geode/ui/ColorPickPopup.hpp>
#include <Geode/ui/Notification.hpp>
#include <Geode/utils/async.hpp>
#include <Geode/utils/web.hpp>
#include <atomic>

using namespace geode::prelude;
namespace wintertype {
class TypePopup final : public Popup {
    WeakRef<LevelEditorLayer> editor;
    std::string family="Russo One";
    Direction direction=Direction::Across;
    std::array<ccColor3B,2> colors{ccc3(105,218,255),ccc3(178,116,255)};
    std::array<CCLayerColor*,2> chips{};
    TextInput* input=nullptr;
    ButtonSprite *fontButton=nullptr,*axisButton=nullptr;
    CCLabelTTF* status=nullptr;
    CCSprite* sample=nullptr;
    CCMenuItemSpriteExtra* insert=nullptr;
    async::TaskHolder<web::WebResponse> metadata,download;
    async::TaskHolder<Lettering> raster;
    std::unique_ptr<mosaic::Placement> placement;
    mosaic::Plan plan;
    uint64_t revision=0;

    void message(std::string const& s) {
        status->setString(s.c_str());
        status->setScale(std::min(1.f,285.f/std::max(1.f,status->getContentWidth())));
    }
    void invalidate() {
        ++revision;metadata.cancel();download.cancel();raster.cancel();
        insert->setEnabled(false); plan={};
        if(sample) {sample->removeFromParent();sample=nullptr;}
        message("Tap Preview to render the text.");
    }
    CCMenuItemSpriteExtra* button(char const* text,int width,float x,float y,
                                  SEL_MenuHandler selector,ButtonSprite** visual=nullptr) {
        auto spr=ButtonSprite::create(text,width,0,.47f,true);
        auto item=CCMenuItemSpriteExtra::create(spr,this,selector);
        item->setPosition({x,y});item->setScale(.79f);m_buttonMenu->addChild(item);
        if(visual) *visual=spr;
        return item;
    }
    void pickFamily(CCObject*) {
        if(placement) return;
        FontPicker::open([self=Ref<TypePopup>(this)](std::string picked){
            self->family=std::move(picked);
            Mod::get()->setSavedValue("last-family", self->family); self->fontButton->setString(self->family.c_str());
            self->invalidate();
        });
    }
    void pickColor(CCObject* sender) {
        if(placement) return;
        int i=static_cast<CCNode*>(sender)->getTag();
        auto popup=ColorPickPopup::create(colors[i]);
        popup->setCallback([self=Ref<TypePopup>(this),i](ccColor4B const& c){
            self->colors[i]={c.r,c.g,c.b};self->chips[i]->setColor(self->colors[i]);self->invalidate();
        });
        popup->show();
    }
    void changeAxis(CCObject*) {
        if(placement) return;
        direction=static_cast<Direction>((int(direction)+1)%3);
        axisButton->setString(std::array{"Across","Down","Solid"}[int(direction)]);
        invalidate();
    }
    void showResult(Lettering result) {
        if(!result.error.empty()){message(result.error);return;}
        plan=std::move(result.plan);
        auto& img=plan.preview;
        auto tex=new CCTexture2D;
        if(tex->initWithData(img.pixels.data(),kCCTexture2DPixelFormat_RGBA8888,img.width,img.height,{float(img.width),float(img.height)})) {
            tex->setAliasTexParameters();
            sample=CCSprite::createWithTexture(tex);
            sample->setOpacityModifyRGB(false);sample->setBlendFunc({GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA});
            auto size=sample->getContentSize();
            sample->setScale(std::min(284.f/size.width,44.f/size.height));
            sample->setPosition({164,76});m_mainLayer->addChild(sample,3);
        }
        tex->release();
        message(fmt::format("{} objects",plan.objectCount()));
        insert->setEnabled(true);
    }
    static void storeFont(asp::fs::Path const& path,ByteVector const& bytes) {
        static std::atomic<uint64_t> sequence{0};
        auto temp=path;
        temp+=fmt::format(".{}.partial",sequence.fetch_add(1));
        auto result=file::writeBinary(temp,bytes);
        std::error_code ec;
        if(result) std::filesystem::rename(temp.native(),path.native(),ec);
        if(!result || ec) std::filesystem::remove(temp.native(),ec);
    }
    void draw(asp::fs::Path path,ByteVector bytes={},bool cache=false) {
        auto text=input->getString();
        auto rgba=[](ccColor3B c)->mosaic::Pixel{return {c.r,c.g,c.b,255};};
        auto a=rgba(colors[0]), b=rgba(colors[1]); auto axis=direction;
        bool bundled=family=="Russo One";
        message("Rendering...");
        raster.spawn(async::runtime().spawnBlocking<Lettering>(
            [path=std::move(path),bytes=std::move(bytes),cache,text=std::move(text),a,b,axis,bundled]() mutable {
                if(bytes.empty()) {
                    auto read=file::readBinary(path);
                    if(!read) return Lettering{{},"Could not open the font file. Tap Preview to retry."};
                    bytes=std::move(read).unwrap();
                }
                auto result=render(bytes,text,a,b,axis);
                if(cache && result.error.empty()) storeFont(path,bytes);
                if(!cache && !bundled && result.error=="Could not read this font file.") {
                    std::error_code ec;std::filesystem::remove(path.native(),ec);
                    result.error="Cached font unreadable. Tap Preview to download it again.";
                }
                return result;
            }),[this,token=revision](Lettering result) {
                if(token==revision) showResult(std::move(result));
            });
    }
    void preview(CCObject*) {
        if(placement) return;
        invalidate();
        if(input->getString().empty()) {message("Enter the text first.");return;}
        if(family=="Russo One") {draw(Mod::get()->getResourcesDir()/"RussoOne.ttf");return;}
        // Only catalogue family names can be selected. Encode all punctuation in cache keys.
        std::string key="font-";
        for(unsigned char c:family) fmt::format_to(std::back_inserter(key),"{:02x}",c);
        auto path=Mod::get()->getSaveDir()/(key+".font");
        std::error_code ec;
        if(std::filesystem::is_regular_file(std::filesystem::path(path.native()),ec)) {draw(path);return;}
        message("Requesting font from Google Fonts...");
        web::WebRequest request;
        request.param("family",family).timeout(asp::Duration::fromSecs(20));
        metadata.spawn(request.get("https://fonts.google.com/download/list"),[this,path,token=revision](web::WebResponse response){
            if(token!=revision) return;
            auto url=response.ok()?fontURL(response.string().unwrapOr(""),family):"";
            if(url.empty()){message("Font unavailable. Check the connection or choose Russo One.");return;}
            message("Downloading font...");
            web::WebRequest req;req.timeout(asp::Duration::fromSecs(60));
            download.spawn(req.get(url),[this,path,token](web::WebResponse response){
                if(token!=revision) return;
                if(!response.ok() || response.data().empty() || response.data().size()>32*1024*1024){
                    message("Font download failed or exceeds 32 MB.");return;
                }
                draw(path,std::move(response).data(),true);
            });
        });
    }
    void place(CCObject*) {
        auto ed=editor.lock();
        if(placement || plan.tiles.empty() || !ed || LevelEditorLayer::get()!=ed.data() ||
           ed->m_editorUI->m_isPaused || ed->m_playbackMode!=PlaybackMode::Not) return;
        auto layer=std::max<short>(0,ed->m_currentLayer);
        if(ed->isLayerLocked(layer)){message("Unlock the current editor layer first.");return;}
        placement=std::make_unique<mosaic::Placement>(ed.data(),plan,layer);
        auto error=placement->prepare(30.f/plan.canvasHeight);
        if(!error.empty()){placement.reset();message(error);return;}
        insert->setEnabled(false);input->setEnabled(false);scheduleUpdate();
    }
    void update(float) override {
        if(!placement->advance()) {
            unscheduleUpdate();placement.reset();input->setEnabled(true);insert->setEnabled(true);
            message("Could not insert the lettering. Try again.");return;
        }
        if(placement->count()==plan.objectCount()) {
            unscheduleUpdate();placement->commit();placement.reset();onClose(nullptr);return;
        }
        message(fmt::format("{} / {}",placement->count(),plan.objectCount()));
    }
    void onExit() override {
        ++revision;metadata.cancel();download.cancel();raster.cancel();unscheduleUpdate();placement.reset();Popup::onExit();
    }
    bool setup(LevelEditorLayer* ed) {
        if(!Popup::init(328,236,"GJ_square05.png")) return false;
        editor=ed;setTitle("WinterType");
        family = Mod::get()->getSavedValue<std::string>("last-family", "Russo One");
        input=TextInput::create({290,28},"Text for the level","chatFont.fnt");
        input->setMaxCharCount(96);input->setFilter("");input->setPosition({164,184});m_mainLayer->addChild(input);
        caption(m_mainLayer,"Google Fonts",9,87,158);
        caption(m_mainLayer,"Gradient",9,240,158);
        button(family.c_str(),144,86,138,menu_selector(TypePopup::pickFamily),&fontButton);
        button("Across",75,265,138,menu_selector(TypePopup::changeAxis),&axisButton);
        for(int i=0;i<2;++i) {
            auto c=colors[i]; chips[i]=CCLayerColor::create({c.r,c.g,c.b,255},25,19);
            chips[i]->ignoreAnchorPointForPosition(false);
            auto item=CCMenuItemSpriteExtra::create(chips[i],this,menu_selector(TypePopup::pickColor));
            item->setTag(i);item->setPosition({175.f+i*31,138});m_buttonMenu->addChild(item);
        }
        auto bg=CCLayerColor::create({23,26,40,255},292,51);
        bg->setPosition({18,50});m_mainLayer->addChild(bg,1);
        status=caption(m_mainLayer,"",10,164,110);
        button("Preview",105,101,25,menu_selector(TypePopup::preview));
        insert=button("Insert",105,227,25,menu_selector(TypePopup::place));
        input->setCallback([this](auto const&){if(!placement) invalidate();});
        invalidate();
        return true;
    }
public:
    static void open(LevelEditorLayer* editor) {
        auto p=new TypePopup;
        if(!p->setup(editor)){delete p;return;}p->autorelease();p->show();
    }
};
}
class $modify(WinterTypeEditor,EditorUI) {
    bool init(LevelEditorLayer* ed) {
        if(!EditorUI::init(ed)) return false;
        auto menu=CCMenu::create();menu->setID("type-menu"_spr);
        auto item=CCMenuItemSpriteExtra::create(ButtonSprite::create("Type",.48f),this,menu_selector(WinterTypeEditor::openType));
        item->setScale(.82f);menu->addChild(item);venadix::editor_menu::add(this,menu);return true;
    }
    void showUI(bool visible) {
        EditorUI::showUI(visible);
        if(auto menu=getChildByID("type-menu"_spr)) menu->setVisible(visible);
    }
    void openType(CCObject*) {
        if(m_editorLayer && !m_isPaused && m_editorLayer->m_playbackMode==PlaybackMode::Not)
            wintertype::TypePopup::open(m_editorLayer);
    }
};
