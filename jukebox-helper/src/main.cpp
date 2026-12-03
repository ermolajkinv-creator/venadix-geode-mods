#include <Geode/binding/ButtonSprite.hpp>
#include <Geode/modify/FLAlertLayer.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/ui/TextInput.hpp>
#include <Geode/utils/async.hpp>
#include <Geode/utils/base64.hpp>
#include <Geode/utils/file.hpp>
#include <Geode/utils/general.hpp>
#include <Geode/utils/web.hpp>
#include <random>
#ifdef GEODE_IS_WINDOWS
#include "linux-setup.hpp"
#endif

using namespace geode::prelude;

namespace {
#ifdef GEODE_IS_WINDOWS
constexpr char setupHint[] = "First time? Tap Setup for your Linux terminal.";
constexpr char connectionHint[] = "Run ~/.local/bin/winter-jukebox on Linux, or tap Setup.";
#else
constexpr char setupHint[] = "First time? Tap Setup to connect Termux.";
constexpr char connectionHint[] = "Open Termux and run nong-helper. First time? Tap Setup.";
#endif
constexpr char origin[] = "http://127.0.0.1:38743";

bool hexId(std::string_view id) {
    return id.size() == 32 && id.find_first_not_of("0123456789abcdef") == std::string_view::npos;
}

std::string pairKey() {
    auto mod = Mod::get();
    auto key = mod->getSavedValue<std::string>("local-pair-key");
    if (hexId(key)) return key;
    std::random_device random;
    key.clear();
    for (int i = 0; i < 4; ++i) key += fmt::format("{:08x}",static_cast<uint32_t>(random()));
    mod->setSavedValue("local-pair-key",key);
    return key;
}

CCMenuItemSpriteExtra* namedButton(CCMenu* menu, std::string_view caption) {
    if (!menu) return nullptr;
    for (auto node : CCArrayExt<CCNode*>(menu->getChildren())) {
        auto item = typeinfo_cast<CCMenuItemSpriteExtra*>(node);
        auto sprite = item ? typeinfo_cast<ButtonSprite*>(item->getNormalImage()) : nullptr;
        if (sprite && sprite->m_label && caption == sprite->m_label->getString()) return item;
    }
    return nullptr;
}

// Jukebox 3.9 has no exported import API. Submit through its own Add Song form so it
// owns the active song, the level's song ID, the file and the saved manifest.
struct SongForm {
    CCMenu* tabs;
    CCMenuItemSpriteExtra* hosted;
    CCMenuItemSpriteExtra* add;
    TextInput* url;
    TextInput* title;
    TextInput* artist;

    static std::optional<SongForm> find(FLAlertLayer* popup) {
        auto box = popup->getChildByIDRecursive("container");
        if (!box) return {};
        auto tabs = typeinfo_cast<CCMenu*>(box->getChildByID("switch-menu"));
        auto menu = typeinfo_cast<CCMenu*>(box->getChildByID("add-song-menu"));
        auto hosted = namedButton(tabs,"Hosted");
        auto add = namedButton(menu,"Add");
        if (!hosted || !add) return {};
        auto input = typeinfo_cast<TextInput*>(box->getChildByIDRecursive("special-input"));
        auto title = typeinfo_cast<TextInput*>(box->getChildByID("song-name-input"));
        // Jukebox labels both artist and level with the same ID. Artist is the first.
        auto artist = typeinfo_cast<TextInput*>(box->getChildByID("artist-name-input"));
        if (!input || !title || !artist) return {};
        return SongForm{tabs,hosted,add,input,title,artist};
    }
};

class VideoPopup : public Popup {
    WeakRef<FLAlertLayer> owner;
    async::TaskHolder<web::WebResponse> request;
    TextInput* url = nullptr;
    CCLabelBMFont* status = nullptr;
    CCMenuItemSpriteExtra* convert = nullptr;

    void message(std::string const& text) {
        status->setString(text.c_str());
        status->limitLabelWidth(289.f,.38f,.23f);
    }
    void onSetup(CCObject*) {
        auto script = file::readString(Mod::get()->getResourcesDir() / "nong.py");
        if (!script) { message("Converter file is missing. Reinstall this mod."); return; }
        auto data = base64::encode(script.unwrap(),base64::Base64Variant::Normal);
#ifdef GEODE_IS_WINDOWS
        auto setup = file::readString(Mod::get()->getResourcesDir() / "setup-linux.sh");
        if (!setup) { message("Linux setup file is missing. Reinstall this mod."); return; }
        auto command = jukebox::linuxSetupCommand(setup.unwrap(), pairKey(), data);
        if (clipboard::write(command)) {
            FLAlertLayer::create("Linux setup",
                "Paste the copied command into a <cg>Linux terminal</c> on this computer. "
                "When you see <cy>NONG converter ready</c>, return here. "
                "Keep that terminal open until Jukebox finishes downloading the song.", "OK")->show();
        } else message("Could not copy setup. Tap Setup to retry.");
#else
        // Both interpolated values are generated locally and contain only base64 or hex.
        auto command = fmt::format(
            R"(umask 077 && pkg install -y python python-pip ffmpeg nodejs-lts && python -m pip install -U yt-dlp yt-dlp-ejs && d="$HOME/.venadix-nong" && mkdir -p "$d" && printf '%s' '{}' | base64 -d > "$d/nong.py.new" && mv "$d/nong.py.new" "$d/nong.py" && printf '%s' '{}' > "$d/pair" && printf '#!%s/bin/sh\n%s\n' "$PREFIX" 'exec python "$HOME/.venadix-nong/nong.py"' > "$PREFIX/bin/nong-helper" && chmod 700 "$PREFIX/bin/nong-helper" && nong-helper)",
            data,pairKey());
        if (clipboard::write(command)) {
            FLAlertLayer::create("Termux setup",
                "Paste the copied command into <cg>Termux</c> on this phone. When it says "
                "<cy>NONG converter ready</c>, return here. Next time, run <cg>nong-helper</c> in Termux.",
                "OK")->show();
        } else message("Could not copy setup. Tap Setup to retry.");
#endif
    }
    void onPaste(CCObject*) {
        url->setString(clipboard::read());
    }
    void onConvert(CCObject*) {
        std::string link = url->getString();
        if (link.empty()) { message("Paste a video link first."); return; }
        url->unfocus();
        convert->setEnabled(false);
        message("Extracting audio...");
        auto post = web::WebRequest();
        post.timeout(asp::Duration::fromSecs(625)).followRedirects(false)
            .header("Authorization","Bearer " + pairKey())
            .bodyJSON(matjson::makeObject({{"url",link}}));
        request.spawn(post.post(std::string(origin) + "/convert"),[this](web::WebResponse result) {
            convert->setEnabled(true);
            if (result.code() <= 0) {
                message(connectionHint);
                return;
            }
            auto json = result.json();
            if (!json || !json.unwrap().isObject()) { message("Unexpected response from the local converter."); return; }
            auto& body = json.unwrap();
            if (!result.ok()) {
                message(body["error"].asString().unwrapOr("Could not convert this video."));
                return;
            }
            auto id = body["id"].asString().unwrapOr("");
            auto title = body["title"].asString().unwrapOr("");
            auto artist = body["artist"].asString().unwrapOr("");
            if (!hexId(id) || title.empty() || artist.empty()) {
                message("Incomplete audio information. Tap Convert to retry."); return;
            }
            auto parent = owner.lock();
            auto form = parent && parent->getParent() ? SongForm::find(parent.data()) : std::nullopt;
            if (!form) { message("Reopen Add Song in Jukebox and try again."); return; }
            form->hosted->activate();
            form->url->setString(std::string(origin) + "/audio/" + id + ".mp3");
            if (form->title->getString().empty()) form->title->setString(title);
            if (form->artist->getString().empty()) form->artist->setString(artist);
            // Hold the native form while its own Add handler dismisses it.
            Popup::onClose(nullptr);
            form->add->activate();
        });
    }
    void onExit() override {
        request.cancel();
        Popup::onExit();
    }
    CCMenuItemSpriteExtra* button(char const* text, float x, SEL_MenuHandler callback) {
        auto item = CCMenuItemSpriteExtra::create(ButtonSprite::create(text,.65f),this,callback);
        item->setScale(.8f);
        item->setPosition({x,42});
        m_buttonMenu->addChild(item);
        return item;
    }
    bool setup(FLAlertLayer* form) {
        if (!Popup::init(320,181,"GJ_square05.png")) return false;
        owner = form;
        setTitle("Winter Jukebox Helper","goldFont.fnt",.76f,16);
        url = TextInput::create(280,"YouTube, live replay or TikTok link");
        url->setCommonFilter(CommonFilter::Any);
        url->setMaxCharCount(2048);
        url->setPosition({160,115});
        m_mainLayer->addChild(url);
        status = CCLabelBMFont::create(setupHint,"bigFont.fnt");
        status->setPosition({160,79}); status->setScale(.36f);
        m_mainLayer->addChild(status);
        button("Setup",52,menu_selector(VideoPopup::onSetup));
        button("Paste",148,menu_selector(VideoPopup::onPaste));
        convert = button("Convert",251,menu_selector(VideoPopup::onConvert));
        return true;
    }
public:
    static void open(FLAlertLayer* form) {
        auto p = new VideoPopup;
        if (p->setup(form)) { p->autorelease(); p->show(); }
        else delete p;
    }
};
}

class $modify(JukeboxVideoButton, FLAlertLayer) {
    void show() {
        FLAlertLayer::show();
#ifdef GEODE_IS_WINDOWS
        if (!utils::platform::isWine()) return;
#endif
        auto form = SongForm::find(this);
        if (!form || form->tabs->getChildByID("video-button"_spr)) return;
        auto item = CCMenuItemSpriteExtra::create(ButtonSprite::create("Video"),this,
            menu_selector(JukeboxVideoButton::onVideo));
        item->setID("video-button"_spr);
        form->tabs->addChild(item);
        form->tabs->updateLayout();
    }
    void onVideo(CCObject*) { VideoPopup::open(this); }
};
