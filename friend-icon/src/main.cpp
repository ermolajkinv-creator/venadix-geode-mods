#include "../../editor-layout/editor-menu.hpp"
#include <cstring>
#include "profile.hpp"
#include "raster.hpp"
#include "avatar.hpp"
#include "placement.hpp"
#include <Geode/modify/EditorUI.hpp>
#include <Geode/ui/Notification.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/ui/TextInput.hpp>
#include <Geode/utils/async.hpp>
#include <Geode/utils/web.hpp>

using namespace geode::prelude;

namespace {
constexpr char userCharacters[] = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_ -";

web::WebFuture lookup(char const* endpoint, std::string form) {
    web::WebRequest request;
    request.timeout(asp::Duration::fromSecs(15)).userAgent("")
        .header("Content-Type","application/x-www-form-urlencoded")
        .bodyString("gameVersion=22&secret=Wmfd2893gb7&" + form);
    return request.post(std::string("https://www.boomlings.com/database/") + endpoint);
}

mosaic::Plan capture(SimplePlayer* player) {
    // CCRenderTexture takes points. Capture the same supersampled frame on each display density.
    float density = CCDirector::get()->getContentScaleFactor();
    if (!(density > 0.f) || !std::isfinite(density)) return {};
    int side = static_cast<int>(std::ceil(480.f / density));
    auto* texture = CCRenderTexture::create(side, side, kCCTexture2DPixelFormat_RGBA8888);
    if (!texture) return {};
    player->setScale(5.f / density);
    player->setPosition({side*.5f, side*.5f});
    texture->beginWithClear(0,0,0,0);
    player->visit();
    texture->end();
    std::unique_ptr<CCImage> image(texture->newCCImage(true));
    if (!image || !image->getData() || !image->hasAlpha()) return {};
    int w=image->getWidth(), h=image->getHeight();
    if (w<=0 || h<=0 || w>1024 || h>1024) return {};
    // Read back a top-down RGBA buffer. The framebuffer uses premultiplied colors.
    std::vector<mosaic::Pixel> pixels(size_t(w)*h);
    std::memcpy(pixels.data(),image->getData(),pixels.size()*sizeof(mosaic::Pixel));
    return friendicon::iconPlan(pixels,w,h);
}

class FriendIconPopup final : public Popup {
    WeakRef<LevelEditorLayer> editor;
    TextInput* input = nullptr;
    CCLabelBMFont* status = nullptr;
    CCMenuItemSpriteExtra* insert = nullptr;
    CCMenuItemSpriteExtra* find = nullptr;
    SimplePlayer* preview = nullptr;
    async::TaskHolder<web::WebResponse> searchTask, profileTask;
    mosaic::Plan plan;
    std::unique_ptr<mosaic::Placement> placement;

    void setStatus(std::string const& message) {
        status->setString(message.c_str());
        status->limitLabelWidth(265,.40f,.24f);
    }
    void enableInsert(bool active) {
        insert->setEnabled(active);
        static_cast<ButtonSprite*>(insert->getNormalImage())->setColor(active ? ccWHITE : ccc3(125,125,125));
    }
    void resetLookup() {
        searchTask.cancel(); profileTask.cancel();
        if (preview) { preview->removeFromParent(); preview=nullptr; }
        plan={};
        enableInsert(false);
        find->setEnabled(true);
        setStatus("Enter a Geometry Dash username.");
    }
    CCMenuItemSpriteExtra* button(char const* caption, float x, SEL_MenuHandler action) {
        auto* sprite=ButtonSprite::create(caption,94,0,.55f,true);
        auto* item=CCMenuItemSpriteExtra::create(sprite,this,action);
        item->setScale(.83f);
        item->setPosition({x,30});
        m_buttonMenu->addChild(item);
        return item;
    }
    void showProfile(friendicon::Profile const& profile, std::string const& name) {
        auto* manager=GameManager::get();
        auto type = static_cast<IconType>(profile.type);
        if (profile.icon > manager->countForType(type)) {
            setStatus("This icon is unavailable in this game version.");
            return;
        }
        auto* player=SimplePlayer::create(type == IconType::Cube ? profile.icon : 1);
        if (!player) { setStatus("Could not load the icon."); return; }
        if (type != IconType::Cube) player->updatePlayerFrame(profile.icon,type);
        player->setColors(manager->colorForIdx(profile.primary),manager->colorForIdx(profile.secondary));
        if (profile.glow) player->setGlowOutline(manager->colorForIdx(*profile.glow));
        else player->disableGlowOutline();
        plan=capture(player);
        if (plan.tiles.empty()) { setStatus("Could not draw this icon. Try Lookup again."); return; }
        preview=player;
        preview->setPosition({148,99}); preview->setScale(1.35f);
        m_mainLayer->addChild(preview,2);
        enableInsert(true);
        setStatus(fmt::format("{}  |  {} objects",name,plan.objectCount()));
    }
    void onAvatar(CCObject*) {
        auto ed=editor.lock();
        if (!placement && ed && ed.data()==LevelEditorLayer::get()) {
            onClose(nullptr);
            friendicon::AvatarPopup::open(ed.data());
        }
    }
    void onLookup(CCObject*) {
        if (placement) return;
        std::string raw=input->getString();
        std::string name(friendicon::trimmed(raw));
        resetLookup();
        if (name.empty()) return;
        input->unfocus();
        find->setEnabled(false);
        setStatus("Finding player...");
        std::string query=name;
        std::replace(query.begin(),query.end(),' ','+');
        searchTask.spawn(lookup("getGJUsers20.php","page=0&total=0&str="+query),
            [this,name](web::WebResponse response) {
                find->setEnabled(true);
                if (!response.ok()) { setStatus("Search unavailable. Tap Lookup to retry."); return; }
                auto body=response.string().unwrapOr("");
                auto record=friendicon::trimmed(body);
                if (record!="-1" && (record.empty() || record.front()<'0' || record.front()>'9')) {
                    setStatus("Unexpected search response. Try again."); return;
                }
                auto account=friendicon::findAccount(record,name);
                if (!account) { setStatus("No account with that exact username."); return; }
                find->setEnabled(false);
                setStatus("Loading profile...");
                profileTask.spawn(lookup("getGJUserInfo20.php","targetAccountID="+std::to_string(account->id)),
                    [this,account=*account,name](web::WebResponse result) {
                        find->setEnabled(true);
                        if (!result.ok()) { setStatus("Profile unavailable. Tap Lookup to retry."); return; }
                        auto body=result.string().unwrapOr("");
                        auto info=friendicon::readProfile(friendicon::trimmed(body),account,name);
                        if (!info) { setStatus("Could not read this player's icon."); return; }
                        showProfile(*info, name);
                    });
            });
    }
    void onInsert(CCObject*) {
        auto ed=editor.lock();
        if (placement || plan.tiles.empty() || !ed || LevelEditorLayer::get()!=ed.data()
            || !ed->m_editorUI || ed->m_editorUI->m_isPaused || ed->m_playbackMode!=PlaybackMode::Not) return;
        auto layer=std::max<short>(0,ed->m_currentLayer);
        if (ed->isLayerLocked(layer)) { setStatus("Unlock the current editor layer first."); return; }
        placement=std::make_unique<mosaic::Placement>(ed.data(),plan,layer);
        auto error=placement->prepare(friendicon::blockPixelSize(plan) * Mod::get()->getSettingValue<int64_t>("icon-blocks"));
        if (!error.empty()) { placement.reset(); setStatus(error); return; }
        enableInsert(false); find->setEnabled(false); input->setEnabled(false);
        setStatus("Inserting icon...");
        scheduleUpdate();
    }
    void update(float) override {
        if (!placement->advance()) {
            unscheduleUpdate(); placement.reset();
            enableInsert(true); find->setEnabled(true); input->setEnabled(true);
            setStatus("Could not finish inserting the icon. Try again.");
        } else if (placement->count()==plan.objectCount()) {
            unscheduleUpdate(); placement->commit(); placement.reset();
            Notification::create("Icon inserted",NotificationIcon::Success)->show();
            onClose(nullptr);
        }
    }
    void onExit() override {
        unscheduleUpdate(); placement.reset();
        searchTask.cancel(); profileTask.cancel();
        Popup::onExit();
    }
    bool setup(LevelEditorLayer* ed) {
        if (!Popup::init(296,208,"GJ_square05.png")) return false;
        editor=ed;
        setTitle("Winter Friend Icon","goldFont.fnt",.75f,17.f);
        input=TextInput::create(230,"GD username");
        input->setFilter(userCharacters); input->setMaxCharCount(32);
        input->setScale(.84f); input->setPosition({148,154});
        m_mainLayer->addChild(input);
        status=CCLabelBMFont::create("","bigFont.fnt");
        status->setPosition({148,61}); m_mainLayer->addChild(status);
        auto avatar=button("YouTube Icon",247,menu_selector(FriendIconPopup::onAvatar));
        avatar->setID("youtube-icon-generator");
        find=button("Lookup",49,menu_selector(FriendIconPopup::onLookup));
        insert=button("Insert",148,menu_selector(FriendIconPopup::onInsert));
        resetLookup();
        input->setCallback([this](std::string const&) { if (!placement) resetLookup(); });
        return true;
    }
public:
    static void open(LevelEditorLayer* ed) {
        auto* popup=new FriendIconPopup;
        if (popup->setup(ed)) { popup->autorelease(); popup->show(); }
        else delete popup;
    }
};
}

class $modify(VenadixFriendIconEditor, EditorUI) {
    bool init(LevelEditorLayer* ed) {
        if (!EditorUI::init(ed)) return false;
        auto* menu=CCMenu::create();
        menu->setID("friend-icon-menu"_spr);
        auto* item=CCMenuItemSpriteExtra::create(ButtonSprite::create("Icon",.5f),this,
            menu_selector(VenadixFriendIconEditor::onFriendIcon));
        item->setID("open-friend-icon"_spr); item->setScale(.82f);
        menu->addChild(item); venadix::editor_menu::add(this,menu);
        return true;
    }
    void showUI(bool visible) {
        EditorUI::showUI(visible);
        if (auto* menu=getChildByID("friend-icon-menu"_spr)) menu->setVisible(visible);
    }
    void onFriendIcon(CCObject*) {
        if (m_editorLayer && !m_isPaused && m_editorLayer->m_playbackMode==PlaybackMode::Not)
            FriendIconPopup::open(m_editorLayer);
    }
};
