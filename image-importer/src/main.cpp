#include "image.hpp"
#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/ui/Notification.hpp>
#include <Geode/utils/async.hpp>
#include <Geode/utils/file.hpp>
#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <unordered_set>

using namespace geode::prelude;

namespace {
constexpr int panel = 3638;
constexpr std::array resolutions{0,32,64,96};
constexpr std::array detailNames{"Source","32 px","64 px","96 px"};
constexpr std::array pixelSizes{3.75f,7.5f,15.f};
constexpr std::array palettes{mosaic::Palette::Original, mosaic::Palette::Arcade16, mosaic::Palette::Pocket4};
constexpr std::array paletteNames{"Original","Arcade 16","Pocket 4"};
constexpr std::array<size_t,4> objectLimits{0,250,500,1000};

constexpr std::array<size_t,4> sourceLimits{16384,65536,1024,4096};

std::string tint(mosaic::Pixel c, bool precise) {
    int high = std::max({c.r,c.g,c.b}), low = std::min({c.r,c.g,c.b});
    int range = high-low;
    double hue = 0.;
    if (range) {
        if (high == c.r) hue = double(c.g-c.b)/range;
        else if (high == c.g) hue = 2.+double(c.b-c.r)/range;
        else hue = 4.+double(c.r-c.g)/range;
    }
    double degrees = precise ? hue*60. : std::round(hue*60.);
    if (degrees > 180.) degrees -= 360.;
    return fmt::format("{:.{}f}a{:.5f}a{:.5f}a1a1",degrees,precise ? 5 : 0,
        high ? double(range)/high : 0.,high/255.-1.);
}

// getSaveString uses the level-file origin, which can differ from the editor's view coordinates.
std::optional<CCPoint> fileCenter(LevelEditorLayer* ed) {
    auto win = CCDirector::get()->getWinSize();
    auto view = ed->m_objectLayer->convertToNodeSpace({win.width*.5f,win.height*.5f});
    if (!std::isfinite(view.x) || !std::isfinite(view.y)) return {};
    auto* probe = ed->createObject(panel,view,true);
    if (!probe) return {};
    auto text = probe->getSaveString(ed);
    auto offset = view-probe->getPosition();
    ed->removeObject(probe,true);
    std::string_view record(text.c_str(),text.size());
    if (record.empty()) return {};
    if (record.ends_with(';')) record.remove_suffix(1);
    auto fields = geode::utils::string::split(record,",");
    CCPoint center{0,0};
    for (size_t i=0; i+1<fields.size(); i+=2) {
        if (fields[i]!="2" && fields[i]!="3") continue;
        auto value = geode::utils::numFromString<float>(fields[i+1]);
        if (!value || !std::isfinite(value.unwrap())) return {};
        if (fields[i]=="2") center.x = value.unwrap(); else center.y = value.unwrap();
    }
    return center+offset;
}

// Keep partial imports out of the undo history until the entire picture exists.
class Placement {
    Ref<LevelEditorLayer> editor;
    mosaic::Plan const& plan;
    short layer;
    std::array<int,256> groups{};
    Ref<CCArray> added = CCArray::create();
    Ref<CCArray> art = CCArray::create();
    CCSize native{};
    float stepX=0, stepY=0, left=0, bottom=0;
    size_t initialCount=0;
    bool committed=false;

    void appendTile(std::string& text, mosaic::Tile const& t) const {
        float x = left+(t.x+t.width*.5f)*stepX;
        float y = bottom+(plan.preview.height-t.y-t.height*.5f)*stepY;
        auto hsv = tint(t.color,plan.sourceColors);
        fmt::format_to(std::back_inserter(text),
            "1,3638,2,{:.4f},3,{:.4f},20,{},24,{},25,1,128,{:.5f},129,{:.5f},"
            "21,1011,22,1011,41,1,42,1,43,{},44,{},96,1,64,1,67,1",
            x,y,layer,static_cast<int>(ZLayer::T1),stepX*t.width/native.width,
            stepY*t.height/native.height,hsv,hsv);
        if (int group=groups[t.color.a]) fmt::format_to(std::back_inserter(text),",57,{}",group);
        text.push_back(';');
    }
public:
    Placement(LevelEditorLayer* ed, mosaic::Plan const& p, short target)
      : editor(ed), plan(p), layer(target) {}

    std::string prepare(float pixelSize) {
        auto* name = ObjectToolbox::sharedState()->intKeyToFrame(panel);
        auto* frame = name ? CCSpriteFrameCache::sharedSpriteFrameCache()->spriteFrameByName(name) : nullptr;
        auto* world = editor->getAllObjects();
        if (!frame || !world || plan.tiles.empty()) return "Image placement is unavailable.";
        native = frame->getOriginalSize();
        if (!(native.width>0 && native.height>0)) return "The square decoration has no dimensions.";
        gd::unordered_set<int> reserved;
        for (auto a : plan.opacityLevels) {
            int id=editor->getNextFreeGroupID(reserved);
            if (id<=0 || id>9999 || reserved.find(id)!=reserved.end())
                return "Not enough free groups for PNG transparency. Try a pixel-art detail setting.";
            reserved.insert(id);
            groups[a]=id;
        }
        auto center=fileCenter(editor.data());
        if (!center) return "Could not locate the editor camera.";
        float width=plan.canvasWidth*pixelSize, height=plan.canvasHeight*pixelSize;
        stepX=width/plan.preview.width;
        stepY=height/plan.preview.height;
        left=std::max(0.f,center->x-width*.5f);
        bottom=std::max(0.f,center->y-height*.5f);
        initialCount=world->count();
        return {};
    }

    size_t count() const { return added->count(); }
    bool advance() {
        auto* world=editor->getAllObjects();
        if (!world || world->count()!=initialCount+count()) return false;
        size_t first=count();
        bool isArt=first<plan.tiles.size();
        size_t end=std::min(first+192,isArt ? plan.tiles.size() : plan.objectCount());
        std::string text;
        text.reserve((end-first)*150);
        for (size_t i=first; i<end; ++i) {
            if (isArt) appendTile(text,plan.tiles[i]);
            else {
                auto a=plan.opacityLevels[i-plan.tiles.size()];
                fmt::format_to(std::back_inserter(text),
                    "1,1007,2,0,3,{},20,{},10,0,35,{:.6f},51,{};",
                    30*(1+i-plan.tiles.size()),layer,a/255.,groups[a]);
            }
        }
        auto* batch=editor->createObjectsFromString(text.c_str(),true,false);
        if (!batch) return false;
        added->addObjectsFromArray(batch);
        if (isArt) art->addObjectsFromArray(batch);
        return batch->count()==end-first;
    }

    void commit() {
        editor->addToUndoList(UndoObject::createWithArray(added,UndoCommand::Paste),false);
        committed=true;
        auto* ui=editor->m_editorUI;
        ui->deselectAll();
        ui->selectObjects(art,true);
        ui->updateButtons();
        ui->updateObjectInfoLabel();
    }
    ~Placement() {
        if (committed || !count()) return;
        if (auto* world=editor->getAllObjects()) {
            std::unordered_set<GameObject*> live;
            for (auto* object : CCArrayExt<GameObject*>(world)) live.insert(object);
            for (auto* object : CCArrayExt<GameObject*>(added.data()))
                if (live.erase(object)) editor->removeObject(object,true);
        }
        if (auto* ui=editor->m_editorUI) { ui->updateButtons(); ui->updateObjectInfoLabel(); }
    }
};

class ImagePopup final : public Popup {
    WeakRef<LevelEditorLayer> editor;
    async::TaskHolder<file::PickResult> picker;
    async::TaskHolder<mosaic::Loaded> decoder;
    async::TaskHolder<mosaic::Plan> planner;
    std::shared_ptr<const mosaic::Loaded> image;
    mosaic::Plan plan;
    std::unique_ptr<Placement> placement;
    int detail=0, pixel=1, palette=0, limit=0, sourceLimit=0;
    ButtonSprite *detailText=nullptr, *pixelText=nullptr, *paletteText=nullptr, *limitText=nullptr;
    CCMenuItemSpriteExtra *choose=nullptr, *insert=nullptr, *paletteButton=nullptr;
    CCLabelBMFont *status=nullptr, *sourceInfo=nullptr;
    CCSprite* preview=nullptr;

    CCLabelBMFont* label(char const* text, float x, float y, float scale) {
        auto* l=CCLabelBMFont::create(text,"bigFont.fnt");
        l->setPosition({x,y}); l->setScale(scale);
        m_mainLayer->addChild(l,2);
        return l;
    }
    CCMenuItemSpriteExtra* button(char const* text, int width, float x, float y,
                                  SEL_MenuHandler handler, ButtonSprite** visual=nullptr) {
        auto* sprite=ButtonSprite::create(text,width,0,.55f,true);
        auto* item=CCMenuItemSpriteExtra::create(sprite,this,handler);
        item->setScale(.81f); item->setPosition({x,y});
        m_buttonMenu->addChild(item);
        if (visual) *visual=sprite;
        return item;
    }
    void enableInsert(bool on) {
        insert->setEnabled(on);
        static_cast<ButtonSprite*>(insert->getNormalImage())->setColor(on ? ccWHITE : ccc3(125,125,125));
    }
    void redraw() {
        if (preview) { preview->removeFromParent(); preview=nullptr; }
        auto const& pic=plan.preview;
        if (!pic.pixels.empty()) {
            auto* texture=new CCTexture2D;
            if (texture->initWithData(pic.pixels.data(),kCCTexture2DPixelFormat_RGBA8888,
                    pic.width,pic.height,{float(pic.width),float(pic.height)})) {
                texture->setAliasTexParameters();
                preview=CCSprite::createWithTexture(texture);
                preview->setOpacityModifyRGB(false);
                preview->setBlendFunc({GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA});
                preview->setPosition({96,121});
                auto size=preview->getContentSize();
                preview->setScale(std::min(148.f/size.width,124.f/size.height));
                m_mainLayer->addChild(preview,1);
            }
            texture->release();
            status->setString(fmt::format("{} x {}   |   {} objects",pic.width,pic.height,plan.objectCount()).c_str());
            status->limitLabelWidth(170,.38f,.21f);
            bool originalGrid=pic.width==image->originalWidth && pic.height==image->originalHeight;
            sourceInfo->setString(fmt::format("{} x {}  |  {}",image->originalWidth,image->originalHeight,
                originalGrid ? "1:1 grid" : "Resized").c_str());
            sourceInfo->limitLabelWidth(170,.33f,.21f);
        }
        enableInsert(!plan.tiles.empty());
    }
    size_t budget() const { return detail ? objectLimits[limit] : sourceLimits[sourceLimit]; }
    void updateControls() {
        detailText->setString(detailNames[detail]);
        paletteButton->setEnabled(detail!=0);
        paletteText->setColor(detail ? ccWHITE : ccc3(155,155,155));
        paletteText->setString(detail ? paletteNames[palette] : "Original");
        auto count=budget();
        limitText->setString(count ? std::to_string(count).c_str() : "Off");
    }
    void refreshPlan() {
        if (!image || picker.isPending() || decoder.isPending()) return;
        enableInsert(false);
        status->setString("Building preview...");
        sourceInfo->setString("");
        auto input=image;
        planner.spawn(async::runtime().spawnBlocking<mosaic::Plan>(
            [input,side=resolutions[detail],colors=palettes[palette],cap=budget()]{
                return side ? mosaic::plan(input->image,side,colors,cap)
                            : mosaic::sourcePlan(input->source,cap);
            }),[this](mosaic::Plan result){
                plan=std::move(result);
                redraw();
            });
    }
    void onDetail(CCObject*) {
        if (placement) return;
        detail=(detail+1)%resolutions.size();
        updateControls();
        refreshPlan();
    }
    void onPalette(CCObject*) {
        if (placement || !detail) return;
        palette=(palette+1)%palettes.size();
        updateControls();
        refreshPlan();
    }
    void onLimit(CCObject*) {
        if (placement) return;
        if (detail) limit=(limit+1)%objectLimits.size();
        else sourceLimit=(sourceLimit+1)%sourceLimits.size();
        updateControls();
        refreshPlan();
    }
    void onPixel(CCObject*) {
        if (placement) return;
        pixel=(pixel+1)%pixelSizes.size();
        pixelText->setString(std::array{"1/8 block","1/4 block","1/2 block"}[pixel]);
    }
    void onChoose(CCObject*) {
        if (placement || picker.isPending() || decoder.isPending()) return;
        planner.cancel();
        file::FilePickOptions opts;
#ifdef GEODE_IS_IOS
        opts.filters.push_back({"Images",{"png","jpg","jpeg"}});
#else
        opts.filters.push_back({"Images",{"*.png","*.jpg","*.jpeg"}});
#endif
        choose->setEnabled(false);
        enableInsert(false);
        picker.spawn(file::pick(file::PickMode::OpenFile,std::move(opts)),[this](file::PickResult result){
            if (!result || !result.unwrap()) {
                choose->setEnabled(true);
                refreshPlan();
                if (!result) FLAlertLayer::create("File picker",result.unwrapErr(),"OK")->show();
                return;
            }
            status->setString("Reading image...");
            auto path=std::move(*result.unwrap());
            decoder.spawn(async::runtime().spawnBlocking<mosaic::Loaded>([path=std::move(path)]{
                return mosaic::load(path);
            }),[this](mosaic::Loaded loaded){
                choose->setEnabled(true);
                if (!loaded.error.empty()) {
                    refreshPlan();
                    if (!image) status->setString("Choose a PNG or JPEG.");
                    FLAlertLayer::create("Image Importer",loaded.error,"OK")->show();
                    return;
                }
                image=std::make_shared<mosaic::Loaded>(std::move(loaded));
                refreshPlan();
            });
        });
    }
    void onInsert(CCObject*) {
        auto ed=editor.lock();
        if (placement || planner.isPending() || !ed || LevelEditorLayer::get()!=ed.data() || ed->m_playbackMode!=PlaybackMode::Not ||
            ed->m_editorUI->m_isPaused || plan.tiles.empty() || decoder.isPending() || picker.isPending()) return;
        auto layer=std::max<short>(0,ed->m_currentLayer);
        if (ed->isLayerLocked(layer)) {
            Notification::create("Unlock the current editor layer first",NotificationIcon::Warning)->show();
            return;
        }
        placement=std::make_unique<Placement>(ed.data(),plan,layer);
        auto error=placement->prepare(pixelSizes[pixel]);
        if (!error.empty()) {
            placement.reset();
            FLAlertLayer::create("Image Importer",error,"OK")->show();
            return;
        }
        enableInsert(false);
        choose->setEnabled(false);
        sourceInfo->setString("Close to cancel");
        scheduleUpdate();
    }
    void update(float) override {
        if (!placement->advance()) {
            unscheduleUpdate();
            placement.reset();
            choose->setEnabled(true);
            redraw();
            FLAlertLayer::create("Image Importer","The editor could not finish inserting this image.","OK")->show();
        } else if (placement->count()==plan.objectCount()) {
            unscheduleUpdate();
            placement->commit();
            placement.reset();
            Notification::create(fmt::format("Inserted {} objects",plan.objectCount()),NotificationIcon::Success)->show();
            onClose(nullptr);
        } else {
            status->setString(fmt::format("Inserting {} / {}",placement->count(),plan.objectCount()).c_str());
            status->limitLabelWidth(170,.38f,.21f);
        }
    }
    void onExit() override {
        unscheduleUpdate();
        placement.reset();
        picker.cancel();
        decoder.cancel();
        planner.cancel();
        Popup::onExit();
    }
    bool setup(LevelEditorLayer* ed) {
        if (!Popup::init(376,232,"GJ_square05.png")) return false;
        editor=ed;
        setTitle("Image Importer","goldFont.fnt",.75f,16);
        auto* bg=CCLayerColor::create({22,27,40,255},152.f,128.f);
        bg->ignoreAnchorPointForPosition(false); bg->setAnchorPoint({0,0}); bg->setPosition({20,57});
        m_mainLayer->addChild(bg);
        for (int y=0; y<8; ++y) for (int x=y%2; x<10; x+=2) {
            auto* cell=CCLayerColor::create({46,52,66,255},std::min(16,152-16*x),16);
            cell->ignoreAnchorPointForPosition(false); cell->setAnchorPoint({0,0});
            cell->setPosition({float(16*x),float(16*y)}); bg->addChild(cell);
        }
        choose=button("Choose file",132,271,177,menu_selector(ImagePopup::onChoose));
        label("Detail",224,151,.35f);
        button("Source",96,224,132,menu_selector(ImagePopup::onDetail),&detailText);
        label("Pixel size",318,151,.35f);
        button("1/4 block",96,318,132,menu_selector(ImagePopup::onPixel),&pixelText);
        label("Palette",224,102,.35f);
        paletteButton=button("Original",96,224,82,menu_selector(ImagePopup::onPalette),&paletteText);
        label("Object limit",318,102,.35f);
        button("Off",96,318,82,menu_selector(ImagePopup::onLimit),&limitText);
        updateControls();
        sourceInfo=label("",100,45,.33f);
        status=label("Choose a PNG or JPEG.",100,30,.38f);
        status->limitLabelWidth(165,.38f,.24f);
        insert=button("Insert",118,271,30,menu_selector(ImagePopup::onInsert));
        enableInsert(false);
        return true;
    }
public:
    static void open(LevelEditorLayer* ed) {
        auto* layer=new ImagePopup;
        if (layer->setup(ed)) { layer->autorelease(); layer->show(); }
        else delete layer;
    }
};
}

class $modify(VenadixImageEditor,EditorUI) {
    bool init(LevelEditorLayer* layer) {
        if (!EditorUI::init(layer)) return false;
        auto win=CCDirector::get()->getWinSize();
        auto* menu=CCMenu::create();
        menu->setID("image-menu"_spr);
        menu->setPosition({win.width-111.f,win.height-101.f});
        auto* item=CCMenuItemSpriteExtra::create(ButtonSprite::create("Image",.5f),this,
            menu_selector(VenadixImageEditor::onImage));
        item->setID("open-importer"_spr); item->setScale(.82f);
        menu->addChild(item); addChild(menu,2);
        return true;
    }
    void showUI(bool visible) {
        EditorUI::showUI(visible);
        if (auto* menu=getChildByID("image-menu"_spr)) menu->setVisible(visible);
    }
    void onImage(CCObject*) {
        if (m_editorLayer && !m_isPaused && m_editorLayer->m_playbackMode==PlaybackMode::Not)
            ImagePopup::open(m_editorLayer);
    }
};
