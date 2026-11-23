#pragma once
#include "video-placement.hpp"
#include <Geode/ui/Notification.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/utils/async.hpp>
#include <Geode/utils/file.hpp>
#include <array>
#include <memory>

namespace mosaic::video {
using namespace geode::prelude;

class VideoPopup final : public Popup {
    WeakRef<LevelEditorLayer> editor;
    async::TaskHolder<file::PickResult> picker;
    async::TaskHolder<Clip> decoder;
    std::shared_ptr<std::atomic_bool> cancelled;
    std::filesystem::path path;
    Clip movie;
    std::unique_ptr<MoviePlacement> insertion;
    CCMenuItemSpriteExtra *choose = nullptr, *insert = nullptr;
    ButtonSprite *detailText = nullptr, *fpsText = nullptr, *lengthText = nullptr, *modeText = nullptr;
    CCLabelBMFont *status = nullptr, *info = nullptr;
    CCSprite* preview = nullptr;
    int detail = 2, rate = 1, length = 1;
    bool follow = true;
    double playTime = 0;
    size_t shown = SIZE_MAX;
    static constexpr std::array sides{16,24,32,48}, lengths{3,6,10,0};
    static constexpr std::array rates{4,6,8,12};

    CCLabelBMFont* label(char const* str, float x, float y, float size) {
        auto* item = CCLabelBMFont::create(str,"bigFont.fnt");
        item->setPosition({x,y}); item->setScale(size); m_mainLayer->addChild(item,2);
        return item;
    }
    CCMenuItemSpriteExtra* button(char const* str,int width,float x,float y,SEL_MenuHandler handler,
                                  ButtonSprite** out=nullptr) {
        auto* sprite = ButtonSprite::create(str,width,0,.54f,true);
        auto* item = CCMenuItemSpriteExtra::create(sprite,this,handler);
        item->setPosition({x,y}); item->setScale(.83f); m_buttonMenu->addChild(item);
        if (out) *out = sprite;
        return item;
    }
    void enableInsert(bool enabled) {
        insert->setEnabled(enabled);
        static_cast<ButtonSprite*>(insert->getNormalImage())->setColor(enabled ? ccWHITE : ccc3(130,130,130));
    }
    void updateCount() {
        if (movie.frames.empty()) return;
        info->setString(fmt::format("{:.2f}s   |   {} frames",movie.duration/double(second),movie.frames.size()).c_str());
        status->setString(fmt::format("{} objects   |   {} groups",movie.objectCount(follow),
            2*movie.frames.size()+1+size_t(follow)).c_str());
        status->limitLabelWidth(173,.38f,.23f);
    }
    void clearPreview() {
        if (preview) { preview->removeFromParent(); preview=nullptr; }
        shown = SIZE_MAX; playTime = 0;
    }
    void draw(size_t i) {
        auto const& pic = movie.frames[i].art.preview;
        auto* texture = new CCTexture2D;
        if (texture->initWithData(pic.pixels.data(),kCCTexture2DPixelFormat_RGBA8888,
                pic.width,pic.height,{float(pic.width),float(pic.height)})) {
            texture->setAliasTexParameters();
            if (preview) preview->setTexture(texture);
            else {
                preview = CCSprite::createWithTexture(texture);
                preview->setPosition({99,130});
                auto size = preview->getContentSize();
                preview->setScale(std::min(151.f/size.width,114.f/size.height));
                m_mainLayer->addChild(preview,1);
            }
        }
        texture->release(); shown=i;
    }
    void reload() {
        if (cancelled) *cancelled = true;
        decoder.cancel();
        movie = {}; clearPreview(); enableInsert(false);
        if (path.empty()) return;
        info->setString("Reading frames..."); status->setString("Close to cancel");
        auto token = std::make_shared<std::atomic_bool>(false);
        cancelled = token;
        Settings settings{sides[detail],rates[rate],lengths[length]};
        decoder.spawn(async::runtime().spawnBlocking<Clip>([file=path,settings,token] {
            return decode(file,settings,*token);
        }),[this,token](Clip clip) {
            if (*token) return;
            if (!clip.error.empty()) {
                info->setString("Could not import clip"); status->setString("Change file or settings");
                FLAlertLayer::create("Video Importer",clip.error,"OK")->show();
                return;
            }
            movie = std::move(clip);
            draw(0); updateCount(); enableInsert(true);
        });
    }
    void onDetail(CCObject*) {
        if (insertion) return;
        detail=(detail+1)%sides.size(); detailText->setString(fmt::format("{} px",sides[detail]).c_str()); reload();
    }
    void onRate(CCObject*) {
        if (insertion) return;
        rate=(rate+1)%rates.size(); fpsText->setString(fmt::format("{} FPS",rates[rate]).c_str()); reload();
    }
    void onLength(CCObject*) {
        if (insertion) return;
        length=(length+1)%lengths.size(); lengthText->setString(lengths[length] ? fmt::format("{} sec",lengths[length]).c_str() : "Full clip"); reload();
    }
    void onMode(CCObject*) {
        if (insertion) return;
        follow=!follow; modeText->setString(follow ? "Follow X" : "Fixed"); updateCount();
    }
    void onChoose(CCObject*) {
        if (insertion || picker.isPending()) return;
        file::FilePickOptions opts;
#ifdef GEODE_IS_IOS
        opts.filters.push_back({"Video",{"mp4","mov","m4v"}});
#else
        opts.filters.push_back({"Video",{"*.mp4","*.mov","*.m4v"}});
#endif
        choose->setEnabled(false);
        picker.spawn(file::pick(file::PickMode::OpenFile,std::move(opts)),[this](file::PickResult result) {
            choose->setEnabled(true);
            if (!result) { FLAlertLayer::create("File picker",result.unwrapErr(),"OK")->show(); return; }
            if (!result.unwrap()) return;
            path=std::move(*result.unwrap()); reload();
        });
    }
    void onInsert(CCObject*) {
        auto ed = editor.lock();
        if (!ed || ed.data()!=LevelEditorLayer::get() || ed->m_playbackMode!=PlaybackMode::Not ||
            ed->m_editorUI->m_isPaused || insertion || movie.frames.empty() || picker.isPending()) return;
        auto layer = std::max<short>(0,ed->m_currentLayer);
        if (ed->isLayerLocked(layer)) {
            Notification::create("Unlock the current editor layer first",NotificationIcon::Warning)->show(); return;
        }
        insertion=std::make_unique<MoviePlacement>(ed.data(),layer,movie,follow);
        auto error=insertion->prepare();
        if (!error.empty()) {
            insertion.reset(); FLAlertLayer::create("Video Importer",error,"OK")->show(); return;
        }
        enableInsert(false); choose->setEnabled(false);
        info->setString("Close to cancel");
    }
    void update(float dt) override {
        if (insertion) {
            if (!insertion->advance()) {
                insertion.reset(); updateCount(); enableInsert(true); choose->setEnabled(true);
                FLAlertLayer::create("Video Importer","The editor could not finish inserting the clip.","OK")->show();
            } else if (insertion->count()==movie.objectCount(follow)) {
                insertion->commit(); insertion.reset();
                Notification::create("Video inserted",NotificationIcon::Success)->show(); onClose(nullptr);
            } else {
                status->setString(fmt::format("{} / {}",insertion->count(),movie.objectCount(follow)).c_str());
            }
        } else if (!movie.frames.empty()) {
            playTime=std::fmod(playTime+dt,movie.duration/double(second));
            auto it=std::upper_bound(movie.frames.begin(),movie.frames.end(),Time(playTime*second),
                [](Time t,Frame const& f){ return t<f.start; });
            size_t i=size_t(it-movie.frames.begin()-1);
            if (i!=shown) draw(i);
        }
    }
    void onExit() override {
        if (cancelled) *cancelled=true;
        unscheduleUpdate(); decoder.cancel(); picker.cancel(); insertion.reset();
        Popup::onExit();
    }
    bool setup(LevelEditorLayer* ed) {
        if (!Popup::init(376,238,"GJ_square05.png")) return false;
        editor=ed; setTitle("Video Importer","goldFont.fnt",.75f,16);
        auto* back=CCLayerColor::create({24,24,30,255},155,118);
        back->ignoreAnchorPointForPosition(false); back->setAnchorPoint({0,0}); back->setPosition({21,71});
        m_mainLayer->addChild(back);
        choose=button("Choose video",139,271,178,menu_selector(VideoPopup::onChoose));
        label("Detail",222,151,.35f); label("Frame rate",317,151,.35f);
        button("32 px",94,222,132,menu_selector(VideoPopup::onDetail),&detailText);
        button("6 FPS",94,317,132,menu_selector(VideoPopup::onRate),&fpsText);
        label("First",222,104,.35f); label("Screen",317,104,.35f);
        button("6 sec",94,222,84,menu_selector(VideoPopup::onLength),&lengthText);
        button("Follow X",94,317,84,menu_selector(VideoPopup::onMode),&modeText);
        info=label("Choose a local MP4",99,51,.37f);
        status=label("",99,32,.37f);
        insert=button("Insert",120,271,33,menu_selector(VideoPopup::onInsert));
        enableInsert(false); scheduleUpdate(); return true;
    }
public:
    static void open(LevelEditorLayer* ed) {
        auto* layer=new VideoPopup;
        if (layer->setup(ed)) { layer->autorelease(); layer->show(); } else delete layer;
    }
};
}
