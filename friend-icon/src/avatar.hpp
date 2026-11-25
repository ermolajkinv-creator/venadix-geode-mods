#pragma once
#include <cstring>
#include "avatar-plan.hpp"
#include "placement.hpp"
#include <Geode/ui/Popup.hpp>
#include <Geode/ui/TextInput.hpp>
#include <Geode/utils/async.hpp>
#include <Geode/utils/file.hpp>

namespace friendicon {
using namespace geode::prelude;

// The same composition drives the preview, PNG and editable mosaic.
inline CCNode* composeAvatar(CCLabelBMFont*& wordmark) {
    auto gm = GameManager::get();
    auto cube = SimplePlayer::create(gm->getPlayerFrame());
    auto ship = SimplePlayer::create(1);
    if (!cube || !ship) return nullptr;
    ship->updatePlayerFrame(gm->getPlayerShip(), IconType::Ship);
    auto root=CCNode::create();
    root->setContentSize({200,200});
    root->setAnchorPoint({0,0});
    auto bg=CCDrawNode::create();
    root->addChild(bg);
    CCPoint square[]={{0,0},{200,0},{200,200},{0,200}};
    ccColor4F dark{.015f,.052f,.083f,1};
    bg->drawPolygon(square,4,dark,0,dark);
    auto disc=[&](float radius, ccColor4F c) {
        // Use tessellated geometry for consistent curved edges in the 800 px export.
        std::array<CCPoint,120> points;
        for (size_t i=0;i<points.size();++i) {
            float a=float(i)*6.2831853f/points.size();
            points[i]=CCPoint{100+radius*std::cos(a),100+radius*std::sin(a)};
        }
        bg->drawPolygon(points.data(),points.size(),c,0,c);
    };
    disc(97,{.026f,.13f,.18f,1}); disc(95,{.06f,.27f,.32f,1});
    disc(93,{.22f,.62f,.70f,1}); disc(92,{.74f,.99f,1,1});
    disc(90,{.08f,.34f,.41f,1}); disc(87,{.025f,.12f,.17f,1});
    // Short branching ice cracks stay near the rim and frame the two icons.
    for (int i=0; i<14; ++i) {
        float a=i*.4488f+.17f;
        CCPoint radial{std::cos(a),std::sin(a)}, tangent{-radial.y,radial.x}, center{100,100};
        auto tip=center+radial*86.f;
        auto fork=center+radial*77.f+tangent*(i%2 ? 4.f : -3.f);
        bg->drawSegment(tip,fork,.32f,{.18f,.56f,.64f,.9f});
        bg->drawSegment(fork,center+radial*(67.f+i%7),.24f,{.14f,.42f,.53f,.9f});
        bg->drawSegment(fork,fork-radial*2.f+tangent*4.f,.22f,{.23f,.61f,.68f,.9f});
    }
    for (int i=0; i<38; ++i) {
        float angle=i*2.39996f, radius=std::sqrt((i+.5f)/38.f)*86;
        CCPoint p{100+radius*std::cos(angle),100+radius*std::sin(angle)};
        bg->drawDot(p,.35f+(i%3)*.16f,{.53f,.84f,.91f,.85f});
    }
    auto snow=[&](CCPoint p,float size) {
        ccColor4F ice{.60f,.94f,1,1};
        for(int i=0;i<6;++i) {
            float a=i*1.0472f;
            CCPoint ray{std::cos(a)*size,std::sin(a)*size}, perp{-ray.y,ray.x};
            bg->drawSegment(p,p+ray,.48f,ice);
            auto fork=p+ray*.54f;
            bg->drawSegment(fork,p+ray*.76f+perp*.21f,.36f,ice);
            bg->drawSegment(fork,p+ray*.76f-perp*.21f,.36f,ice);
        }
    };
    snow({38,130},7); snow({159,144},10); snow({50,65},4);
    for (auto icon : {cube,ship}) {
        icon->setColors(gm->colorForIdx(gm->getPlayerColor()),gm->colorForIdx(gm->getPlayerColor2()));
        if (gm->getPlayerGlow()) icon->setGlowOutline(gm->colorForIdx(gm->getPlayerGlowColor()));
        else icon->disableGlowOutline();
        root->addChild(icon);
    }
    cube->setScale(2.06f); cube->setRotation(-11); cube->setPosition({94,130});
    ship->setScale(2.18f); ship->setPosition({101,87});
    wordmark=CCLabelBMFont::create("", "bigFont.fnt");
    wordmark->setColor({207,251,255}); wordmark->setPosition({100,44});
    root->addChild(wordmark);
    return root;
}

class AvatarPlacement final : public mosaic::Placement {
    mosaic::Plan const& image;
public:
    AvatarPlacement(LevelEditorLayer* ed, mosaic::Plan const& p, short target)
        : mosaic::Placement(ed,p,target), image(p) {}

    bool addRimPulse() {
        if (!canAppend() || art->count()!=image.tiles.size()) return false;
        int group=editor->getNextFreeGroupID({});
        if (group<=0 || group>9999) return false;
        bool found=false;
        for (size_t i=0;i<image.tiles.size();++i) {
            if (!isAvatarRim(image.tiles[i],image.preview.width)) continue;
            static_cast<GameObject*>(art->objectAtIndex(i))->addToGroup(group);
            found=true;
        }
        if (!found) return false;
        auto pos=lowerLeft();
        auto pulse=fmt::format("1,1006,2,{:.3f},3,{:.3f},20,{},36,1,7,210,8,255,9,255,"
            "45,0.18,46,0.20,47,0.8,48,0,51,{},52,1;",std::max(0.f,pos.x-30),pos.y,layer,group);
        return append(pulse,1,false);
    }
};

class AvatarPopup final : public Popup {
    WeakRef<LevelEditorLayer> editor;
    CCNode* composition=nullptr;
    CCLabelBMFont *wordmark=nullptr, *status=nullptr;
    TextInput* name=nullptr;
    CCMenuItemSpriteExtra *insert=nullptr, *exportPng=nullptr;
    async::TaskHolder<file::PickResult> picker;
    mosaic::Plan plan;
    std::unique_ptr<AvatarPlacement> placement;
    void message(char const* text) {
        status->setString(text);
        status->limitLabelWidth(271,.39f,.23f);
    }
    void controls(bool enabled) {
        insert->setEnabled(enabled); exportPng->setEnabled(enabled); name->setEnabled(enabled);
    }
    void setName(std::string const& text) {
        wordmark->setString(text.c_str()); wordmark->limitLabelWidth(134,.75f,.16f);
    }
    std::unique_ptr<CCImage> captureAvatar() {
        auto density=CCDirector::get()->getContentScaleFactor();
        if (!(density>0.f && std::isfinite(density))) return {};
        int points=static_cast<int>(std::ceil(800.f/density));
        auto rt=CCRenderTexture::create(points,points,kCCTexture2DPixelFormat_RGBA8888);
        if (!rt) return {};
        auto pos=composition->getPosition();
        float scale=composition->getScale();
        composition->setPosition({0,0}); composition->setScale(points/200.f);
        rt->beginWithClear(0,0,0,1); composition->visit(); rt->end();
        composition->setScale(scale); composition->setPosition(pos);
        return std::unique_ptr<CCImage>(rt->newCCImage(true));
    }
    void onInsert(CCObject*) {
        auto ed=editor.lock();
        if (!ed || ed.data()!=LevelEditorLayer::get() || !ed->m_editorUI ||
            ed->m_editorUI->m_isPaused || ed->m_playbackMode!=PlaybackMode::Not || placement) return;
        short layer=std::max<short>(0,ed->m_currentLayer);
        if (ed->isLayerLocked(layer)) { message("Unlock this editor layer first."); return; }
        name->unfocus();
        auto image=captureAvatar();
        if (!image || !image->getData() || !image->hasAlpha()) { message("Could not render this avatar."); return; }
        mosaic::Image raw{image->getWidth(),image->getHeight(),{}};
        raw.pixels.resize(size_t(raw.width)*raw.height);
        std::memcpy(raw.pixels.data(),image->getData(),raw.pixels.size()*sizeof(mosaic::Pixel));
        plan=avatarPlan(raw);
        if (plan.tiles.empty()) { message("Could not draw the level objects."); return; }
        placement=std::make_unique<AvatarPlacement>(ed.data(),plan,layer);
        auto error=placement->prepare(240.f/plan.canvasWidth);
        if (!error.empty()) { placement.reset(); message(error.c_str()); return; }
        controls(false); message("Placing avatar and rim pulse..."); scheduleUpdate();
    }
    void update(float) override {
        bool ok=placement->advance();
        if (ok && placement->count()<plan.objectCount()) return;
        unscheduleUpdate();
        if (ok && placement->addRimPulse()) {
            placement->commit(); placement.reset();
            Notification::create("YouTube avatar inserted",NotificationIcon::Success)->show();
            onClose(nullptr); return;
        }
        placement.reset(); controls(true); message("Insertion cancelled. Check free groups and retry.");
    }
    void onExport(CCObject*) {
        name->unfocus();
        auto image=captureAvatar();
        if (!image || !image->getData()) { message("Could not render this avatar."); return; }
        // The Android picker can return an extensionless file descriptor. Encode first.
        auto tmp=Mod::get()->getTempDir()/"avatar-export.png";
        if (!image->saveToFile(tmp.string().c_str(),true)) { message("Could not encode the PNG."); return; }
        auto bytes=file::readBinary(tmp);
        std::error_code ec; std::filesystem::remove(tmp.native(),ec);
        if (!bytes) { message("Could not read the PNG."); return; }
        file::FilePickOptions opts;
        opts.defaultPath="Winter-YouTube-Icon.png";
#ifdef GEODE_IS_ANDROID
        opts.filters.push_back({"PNG",{"image/png"}});
#else
        opts.filters.push_back({"PNG",{"*.png"}});
#endif
        controls(false);
        picker.spawn(file::pick(file::PickMode::SaveFile,std::move(opts)),
            [this,data=std::move(bytes).unwrap()](file::PickResult result) {
                controls(true);
                if (!result) { message("Could not open the save dialog."); return; }
                if (!result.unwrap()) return;
                auto written=file::writeBinary(*result.unwrap(),data);
                message(written ? "PNG saved." : "Could not write the PNG.");
            });
    }
    void onExit() override {
        unscheduleUpdate(); placement.reset(); picker.cancel(); Popup::onExit();
    }
    CCMenuItemSpriteExtra* button(char const* title,float x,SEL_MenuHandler fn) {
        auto b=CCMenuItemSpriteExtra::create(ButtonSprite::create(title,105,0,.52f,true),this,fn);
        b->setPosition({x,24}); b->setScale(.84f); m_buttonMenu->addChild(b); return b;
    }
    bool setup(LevelEditorLayer* ed) {
        if (!Popup::init(294,248,"GJ_square05.png")) return false;
        editor=ed;
        setTitle("YouTube Icon Generator","goldFont.fnt",.68f,16);
        composition=composeAvatar(wordmark);
        if (!composition) return false;
        composition->setPosition({83,90}); composition->setScale(.64f); m_mainLayer->addChild(composition);
        name=TextInput::create(196,"Channel name");
        name->setFilter("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 _-.");
        name->setMaxCharCount(32); name->setScale(.80f); name->setPosition({147,71});
        m_mainLayer->addChild(name);
        auto profile=GameManager::get()->m_playerName;
        name->setString(profile); setName(profile);
        name->setCallback([this](auto const& text){setName(text);});
        status=CCLabelBMFont::create("","bigFont.fnt");
        status->setPosition({147,48}); m_mainLayer->addChild(status);
        message("Your equipped cube and ship");
        insert=button("Insert in level",91,menu_selector(AvatarPopup::onInsert));
        exportPng=button("Save PNG",203,menu_selector(AvatarPopup::onExport));
        return true;
    }
public:
    static void open(LevelEditorLayer* ed) {
        auto popup=new AvatarPopup;
        if (popup->setup(ed)) { popup->autorelease(); popup->show(); }
        else delete popup;
    }
};
}
