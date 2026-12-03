#include <asp/fs/std.hpp>
#include "mix.hpp"
#include "activation.hpp"
#include "timeline.hpp"
#include <Geode/Geode.hpp>
#include <Geode/modify/FLAlertLayer.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/ui/Notification.hpp>
#include <Geode/ui/ScrollLayer.hpp>
#include <Geode/ui/TextInput.hpp>
#include <Geode/utils/async.hpp>
#include <Geode/utils/base64.hpp>
#include <Geode/utils/file.hpp>
#include <algorithm>
#include <array>
#include <cmath>
#include <fstream>
#include <random>

using namespace geode::prelude;
namespace fs = std::filesystem;
namespace {

struct AudioFile {
    fs::path path;
    fs::path workDir; // Only set for files created by this mod.
    ~AudioFile() {
        if (!workDir.empty()) {
            std::error_code ec;
            fs::remove(path,ec);
            fs::remove(workDir,ec);
        }
    }
};
using File = std::shared_ptr<AudioFile>;

File tempFile(char const* filename) {
    auto parent=fs::path(dirs::getTempDir().native()) / Mod::get()->getID().c_str();
    std::error_code ec;
    fs::create_directories(parent,ec);
    if (ec) return {};
    std::random_device rng;
    for (int i=0;i<8;++i) {
        auto dir=parent/fmt::format("{:08x}{:08x}",rng(),rng());
        if (!fs::create_directory(dir,ec)) { if (ec) return {}; continue; }
        auto f=std::make_shared<AudioFile>();
        f->workDir=dir;
        f->path=dir/filename;
        return f;
    }
    return {};
}
File fromPath(fs::path p) {
    std::error_code ec;
    if (!fs::is_regular_file(p,ec)) return {};
    auto f=std::make_shared<AudioFile>();
    f->path=std::move(p);
    return f;
}

std::optional<int> levelOffset(GJGameLevel* level) {
    if (level->m_levelString.empty() && level->m_levelID.value()>0) {
        auto saved=GameLevelManager::sharedState()->getSavedLevel(level->m_levelID.value());
        if (saved) level=saved;
    }
    std::string_view data{level->m_levelString.c_str(),level->m_levelString.size()};
    if (data.empty()) return {};
    if (data.starts_with("k") && data.find(',',0)<16) return mashup::offsetFromSettings(data);
    // Most headers, including Subsuming Vortex's, fit in the first chunk.
    for (size_t limit : {8192u,2u*1024*1024}) {
        auto prefix=data.substr(0,limit);
        auto bytes=base64::decode(prefix);
        if (!bytes) return {};
        if (auto ms=mashup::offsetFromCompressed(bytes.unwrap())) return ms;
        if (prefix.size()==data.size()) break;
    }
    return {};
}

CCMenuItemSpriteExtra* nativeAddSong(CCMenu* menu) {
    auto frame=CCSpriteFrameCache::sharedSpriteFrameCache()->spriteFrameByName("GJ_plusBtn_001.png");
    if (!frame || !menu) return nullptr;
    for (auto node:CCArrayExt<CCNode*>(menu->getChildren())) {
        auto button=typeinfo_cast<CCMenuItemSpriteExtra*>(node);
        auto sprite=button ? typeinfo_cast<CCSprite*>(button->getNormalImage()) : nullptr;
        if (sprite && sprite->isFrameDisplayed(frame)) return button;
    }
    return nullptr;
}

// Keep the WAV until Jukebox copies it, or the user dismisses the fresh Add Song form.
struct PendingAudio : CCObject {
    File audio;
    CCNode* form = nullptr; // The form owns this callback and the inputs.
    CCNode* localTab = nullptr;
    TextInput* fileInput = nullptr;
    WeakRef<CCNode> songRows;
    CCObject* originalTarget = nullptr;
    SEL_MenuHandler originalAdd = nullptr;

    void addAndUse(CCObject* sender) {
        // Successful Add closes the form before returning to this method.
        Ref<CCNode> keepForm = form;
        auto content = songRows.lock();
        bool isMix = localTab->isVisible() && fileInput->getString()==asp::fs::Path::fromStdPath(audio->path).string();
        auto rows = [&] {
            mashup::RowIds ids;
            if (content && content->getChildrenCount()) {
                for (auto child : CCArrayExt<CCNode*>(content->getChildren())) {
                    auto const& id = child->getID();
                    if (!id.empty()) ids.emplace(id);
                }
            }
            return ids;
        };
        auto save = [&] {
            (originalTarget->*originalAdd)(sender);
            return !keepForm->getParent();
        };
        auto select = [&](std::string const& id) {
            auto row = content ? content->getChildByID(id) : nullptr;
            if (!row) return false;
            auto edit = row->getChildByIDRecursive("edit-button");
            auto button = typeinfo_cast<CCMenuItemSpriteExtra*>(row->getChildByIDRecursive("set-button"));
            if (!edit || !edit->isVisible() || !button || !button->isVisible() || !button->isEnabled()) return false;
            // Selecting a song rebuilds the row, including the button being activated.
            Ref<CCMenuItemSpriteExtra> keepButton = button;
            keepButton->activate();
            return true;
        };
        if (mashup::saveAndUse(isMix,rows,save,select)==mashup::Activation::SelectManually)
            Notification::create("Mix saved. Tap its checkbox in Jukebox.",NotificationIcon::Info)->show();
    }
};

bool fillNewForm(CCNode* node, CCNode* songRows, File file, std::string const& name) {
    auto box=node->getChildByIDRecursive("container");
    auto menu=box ? box->getChildByID("add-song-menu") : nullptr;
    if (!menu || !menu->getChildrenCount() || menu->getChildByID("publish-song-button")) return false;
    auto local=box->getChildByIDRecursive("local-song-menu");
    auto path=typeinfo_cast<TextInput*>(box->getChildByIDRecursive("special-input"));
    auto title=typeinfo_cast<TextInput*>(box->getChildByID("song-name-input"));
    auto artist=typeinfo_cast<TextInput*>(box->getChildByID("artist-name-input"));
    if (!local || !local->isVisible() || !path || !title || !artist || !path->getString().empty()) return false;
    auto holder=new PendingAudio;
    holder->audio=std::move(file);
    holder->form=node;
    holder->fileInput=path;
    holder->localTab=local;
    holder->songRows=songRows;
    for (auto child : CCArrayExt<CCNode*>(menu->getChildren())) {
        auto add=typeinfo_cast<CCMenuItemSpriteExtra*>(child);
        // On a fresh Add Song form the only native button in this menu submits Add.
        // Its caption can be translated or reskinned.
        if (!add || add->m_pListener!=node || !add->m_pfnSelector) continue;
        holder->originalTarget=add->m_pListener;
        holder->originalAdd=add->m_pfnSelector;
        add->setTarget(holder,menu_selector(PendingAudio::addAndUse));
        break;
    }
    node->setUserObject("mix-file"_spr,holder);
    holder->release();
    path->setString(asp::fs::Path::fromStdPath(holder->audio->path).string());
    title->setString(name);
    artist->setString("Mashup Maker");
    if (!holder->originalAdd)
        Notification::create("After Add, tap the mix checkbox in Jukebox.",NotificationIcon::Info)->show();
    return true;
}

class Mixer : public Popup {
    struct TrackRow {
        File audio;
        std::string name;
        CCLabelBMFont* label=nullptr;
        CCLabelBMFont* percent=nullptr;
        TextInput* id=nullptr;
        Slider* gain=nullptr;
    };
    std::array<TrackRow,2> tracks;
    WeakRef<CCMenuItemSpriteExtra> nativeAdd;
    TextInput* offset=nullptr;
    TextInput* listenFrom=nullptr;
    TextInput* levelStart=nullptr;
    CCLabelBMFont* status=nullptr;
    File playing;
    FMOD::Channel* voice=nullptr;
    FMOD::Sound* sound=nullptr;
    std::vector<FMOD::Channel*> paused;
    bool busy=false;
    int pitchB=0;
    CCLabelBMFont* pitchLabel=nullptr;
    std::shared_ptr<std::atomic_bool> cancellation;
    async::TaskHolder<file::PickResult> picker;
    async::TaskHolder<std::string> worker;

    CCLabelBMFont* label(std::string const& s,float x,float y,float scale) {
        auto text=CCLabelBMFont::create(s.c_str(),"bigFont.fnt");
        text->setScale(scale); text->setPosition({x,y});
        m_mainLayer->addChild(text); return text;
    }
    void message(std::string const& s) {
        status->setString(s.c_str()); status->limitLabelWidth(338,.36f,.22f);
    }
    CCMenuItemSpriteExtra* button(char const* caption,float x,float y,float scale,SEL_MenuHandler cb,int tag=0) {
        auto item=CCMenuItemSpriteExtra::create(ButtonSprite::create(caption,.62f),this,cb);
        item->setPosition({x,y}); item->setScale(scale); item->setTag(tag);
        m_buttonMenu->addChild(item); return item;
    }
    TextInput* field(float x,float y,int width,char const* placeholder,char const* filter) {
        auto input=TextInput::create(width,placeholder);
        input->setFilter(filter); input->setMaxCharCount(14); input->setScale(.75f);
        input->setPosition({x,y}); m_mainLayer->addChild(input); return input;
    }
    void stop() {
        unscheduleUpdate();
        if (voice) { voice->stop(); voice=nullptr; }
        if (sound) { sound->release(); sound=nullptr; }
        playing.reset();
        for (auto channel:paused) channel->setPaused(false);
        paused.clear();
    }
    void play(File out) {
        auto engine=FMODAudioEngine::sharedEngine();
        auto system=engine->m_system;
        auto path=asp::fs::Path::fromStdPath(out->path).string();
        if (!system || system->createSound(path.c_str(),FMOD_CREATESTREAM|FMOD_LOOP_OFF,nullptr,&sound)!=FMOD_OK ||
            system->playSound(sound,engine->m_backgroundMusicChannel,true,&voice)!=FMOD_OK) {
            stop(); message("Could not start audio playback."); return;
        }
        // Silence only music that was playing when the preview began.
        for (auto const& entry:engine->m_fmodMusic) {
            auto channel=engine->getActiveMusicChannel(entry.first);
            bool alreadyPaused=true, active=false;
            if (channel && channel!=voice && channel->isPlaying(&active)==FMOD_OK && active &&
                channel->getPaused(&alreadyPaused)==FMOD_OK && !alreadyPaused && channel->setPaused(true)==FMOD_OK)
                paused.push_back(channel);
        }
        if (voice->setPaused(false)!=FMOD_OK) { stop(); message("Could not start audio playback."); return; }
        playing=std::move(out);
        scheduleUpdate();
        message("Playing preview. Tap Preview again to stop.");
    }
    void update(float) override {
        bool active=false;
        if (!voice || voice->isPlaying(&active)!=FMOD_OK || !active) {
            stop(); message("Preview finished.");
        }
    }
    void settingsChanged() {
        stop();
        if (cancellation) cancellation->store(true);
    }
    void selectTrack(int index,File file,std::string name) {
        if (!file) { message("Download this song first or choose an audio file."); return; }
        settingsChanged();
        auto& t=tracks[index];
        t.audio=std::move(file);
        t.name=std::move(name);
        t.label->setString(t.name.c_str());
        t.label->limitLabelWidth(170,.42f,.2f);
        if (tracks[0].audio && tracks[1].audio) onMatch(nullptr);
        else message("Choose the other track for Auto Mix.");
    }
    void loadID(int index,int id) {
        auto manager=MusicDownloadManager::sharedState();
        auto path=manager->pathForSong(id);
        auto info=manager->getSongInfoObject(id);
        auto name=info && !info->m_songName.empty() ? std::string(info->m_songName.c_str()) : fmt::format("Song {}",id);
        selectTrack(index,fromPath(fs::u8path(path.c_str())),name);
    }
    void loadLevelSong(CCMenuItemSpriteExtra* plus) {
        auto scene=CCDirector::get()->getRunningScene();
        GJGameLevel* level=nullptr;
        if (auto page=scene->getChildByType<LevelInfoLayer>(0)) level=page->m_level;
        else if (auto page=scene->getChildByType<EditLevelLayer>(0)) level=page->m_level;
        // Jukebox shows a back button after selecting a song in a multi-song
        // level. Its playback may start at a separate Song trigger.
        auto panel=plus->getParent() ? plus->getParent()->getParent() : nullptr;
        auto list=panel ? panel->getChildByIDRecursive("NongList") : nullptr;
        auto back=list ? list->getChildByIDRecursive("back-btn") : nullptr;
        if (!level) {
            message("Set the song start time if this section uses an offset.");
            return;
        }
        auto start=(back && back->isVisible()) ? std::nullopt : levelOffset(level);
        if (start) levelStart->setString(fmt::format("{:.3f}",*start/1000.));
        if (level->m_songID>0) {
            tracks[0].id->setString(std::to_string(level->m_songID));
            loadID(0,level->m_songID);
            if (!start && tracks[0].audio) message("Level start unknown. Enter its song time or use 0.");
            return;
        }
        auto filename=level->getAudioFileName();
        if (filename.empty()) return;
        auto utils=CCFileUtils::sharedFileUtils();
        auto path=utils->fullPathForFilename(filename.c_str(),false);
        File song=fromPath(fs::u8path(path.c_str()));
        // On Android built-in music may be packed inside the APK.
        if (!song && utils->isFileExist(filename)) {
            unsigned long size=0;
            std::unique_ptr<unsigned char[]> data(utils->getFileData(filename.c_str(),"rb",&size));
            if (data && size) {
                auto extracted=tempFile("level-song");
                if (extracted) {
                    std::ofstream out(extracted->path,std::ios::binary);
                    out.write(reinterpret_cast<char const*>(data.get()),size);
                    out.close();
                    if (out) song=std::move(extracted);
                }
            }
        }
        if (song) selectTrack(0,std::move(song),"Level song");
    }
    void onID(CCObject* sender) {
        if (busy) return;
        int i=static_cast<CCNode*>(sender)->getTag();
        auto id=numFromString<int>(tracks[i].id->getString());
        if (!id || id.unwrap()<=0) { message("Enter a downloaded song's numeric ID."); return; }
        tracks[i].id->unfocus(); loadID(i,id.unwrap());
    }
    void onFile(CCObject* sender) {
        if (busy) return;
        stop(); busy=true;
        int i=static_cast<CCNode*>(sender)->getTag();
        file::FilePickOptions options;
#ifdef GEODE_IS_IOS
        options.filters.push_back({"Audio",{"mp3","wav","ogg","flac"}});
#else
        options.filters.push_back({"Audio",{"*.mp3","*.wav","*.ogg","*.flac"}});
#endif
        picker.spawn(file::pick(file::PickMode::OpenFile,std::move(options)),[this,i](file::PickResult result){
            busy=false;
            if (!result) { message("Could not open the file picker."); return; }
            if (!result.unwrap()) return;
            auto path=std::move(*result.unwrap());
            selectTrack(i,fromPath(path.native()),std::string(path.stem().value_or("")));
        });
    }
    void onVolume(CCObject*) {
        settingsChanged();
        for (auto& t:tracks) if (t.gain && t.percent)
            t.percent->setString(fmt::format("{}%",std::lround(100*t.gain->getValue())).c_str());
    }
    void showPitch() {
        pitchLabel->setString(fmt::format("B pitch {:+d}",pitchB).c_str());
    }
    void onPitch(CCObject* sender) {
        settingsChanged();
        pitchB=std::clamp(pitchB+static_cast<CCNode*>(sender)->getTag(),-12,12);
        showPitch();
    }
    void onMatch(CCObject*) {
        if (busy) return;
        auto a=tracks[0].audio,b=tracks[1].audio;
        if (!a || !b) { message("Choose both tracks first."); return; }
        stop(); busy=true;
        auto cancel=std::make_shared<std::atomic_bool>(false);
        cancellation=cancel;
        auto result=std::make_shared<mashup::Balance>();
        message("Matching track levels and pitch...");
        worker.spawn(async::runtime().spawnBlocking<std::string>([a,b,result,cancel] {
            return mashup::match(a->path,b->path,*result,*cancel);
        }),[this,result,cancel](std::string error) {
            busy=false; cancellation.reset();
            if (*cancel) { message("Manual settings kept."); return; }
            if (!error.empty()) { message(error); return; }
            for (int i=0;i<2;++i) {
                tracks[i].gain->setValue(i ? result->gainB : result->gainA);
                tracks[i].gain->updateBar();
            }
            onVolume(nullptr);
            pitchB=result->pitchB; showPitch();
            message(result->tonalMatch ? "Pitch and levels matched. Tap Preview." :
                    "Levels matched. Key unclear; B pitch is 0.");
        });
    }
    static std::optional<int> millis(TextInput* input,bool signedValue) {
        auto text=input->getString();
        if (text.empty()) return 0;
        auto value=numFromString<double>(text);
        if (!value || !std::isfinite(value.unwrap()) || std::abs(value.unwrap())>86400. ||
            (!signedValue && value.unwrap()<0)) return {};
        return static_cast<int>(std::lround(value.unwrap()*1000));
    }
    void nudge(CCObject* sender) {
        auto ms=millis(offset,true);
        if (!ms) { message("Enter the track B offset in seconds."); return; }
        settingsChanged();
        offset->setString(fmt::format("{:.3f}",(*ms+static_cast<CCNode*>(sender)->getTag())/1000.));
    }
    void finish(File audio) {
        auto plus=nativeAdd.lock();
        auto scene=CCDirector::get()->getRunningScene();
        if (!plus || !plus->isVisible() || !plus->getParent()) { message("Select a target song in Jukebox first."); return; }
        std::vector<CCNode*> before;
        for (auto n:CCArrayExt<CCNode*>(scene->getChildren())) before.push_back(n);
        auto name=tracks[0].name+" + "+tracks[1].name;
        auto panel=plus->getParent()->getParent();
        auto list=panel ? panel->getChildByIDRecursive("NongList") : nullptr;
        auto scroll=list ? typeinfo_cast<ScrollLayer*>(list->getChildByID("list")) : nullptr;
        plus->activate();
        for (auto n:CCArrayExt<CCNode*>(scene->getChildren())) {
            if (std::find(before.begin(),before.end(),n)==before.end() && fillNewForm(n,scroll ? scroll->m_contentLayer : nullptr,audio,name)) {
                Popup::onClose(nullptr); return;
            }
        }
        message("Could not open Jukebox Add Song. Check the Jukebox version.");
    }
    void render(bool preview) {
        if (busy) return;
        if (preview && playing) {
            stop(); message("Preview stopped."); return;
        }
        stop();
        auto offsetMs=millis(offset,true);
        auto start=preview ? millis(listenFrom,false) : std::optional<int>(0);
        if (!offsetMs || !start) { message("Enter a valid time in seconds."); return; }
        auto origin=millis(levelStart,true);
        auto times=origin ? mashup::fileTimes(*origin,*offsetMs,*start) : std::nullopt;
        if (!times) { message("Check the song start and level times."); return; }
        auto a=tracks[0].audio,b=tracks[1].audio;
        if (!a || !b) { message("Choose both tracks using File or Load ID."); return; }
        auto out=tempFile(preview ? "preview.wav" : "mashup.wav");
        if (!out) { message("Could not create a temporary audio file."); return; }
        offset->unfocus(); listenFrom->unfocus(); levelStart->unfocus();
        auto cancel=std::make_shared<std::atomic_bool>(false);
        cancellation=cancel; busy=true;
        mashup::Mix mix{a->path,b->path,tracks[0].gain->getValue(),tracks[1].gain->getValue(),times->trackB,pitchB};
        message(preview ? "Preparing preview..." : "Rendering full mix...");
        auto previewMs = preview ? 1000 * Mod::get()->getSettingValue<int64_t>("preview-duration") : 0;
        worker.spawn(async::runtime().spawnBlocking<std::string>([a,b,out,mix,start=preview ? times->preview : 0,previewMs,cancel] {
            return mashup::render(mix,out->path,start,previewMs,*cancel);
        }),[this,out,preview,cancel](std::string error) {
            busy=false; cancellation.reset();
            if (*cancel) { message("Settings changed. Try the new mix."); return; }
            if (!error.empty()) { message(error); return; }
            if (!preview) { finish(out); return; }
            play(std::move(out));
        });
    }
    void onPreview(CCObject*) { render(true); }
    void onSave(CCObject*) { render(false); }
    void onExit() override {
        settingsChanged(); picker.cancel(); worker.cancel(); Popup::onExit();
    }
    bool setup(CCMenuItemSpriteExtra* plus) {
        if (!Popup::init(370,287,"GJ_square05.png")) return false;
        nativeAdd=plus;
        setTitle("Winter Mashup Maker","goldFont.fnt",.7f,12.f);
        for (int i=0;i<2;++i) {
            float x=94.f+182*i;
            auto& t=tracks[i];
            label(i?"Track B":"Track A",x,248,.53f);
            t.label=label("Choose a song",x,228,.38f);
            button("File",x-61,206,.69f,menu_selector(Mixer::onFile),i);
            t.id=field(x-5,206,82,"Song ID","0123456789");
            button("Load ID",x+61,206,.64f,menu_selector(Mixer::onID),i);
            t.gain=Slider::create(this,menu_selector(Mixer::onVolume),.63f);
            t.gain->setPosition({x-13,178}); m_mainLayer->addChild(t.gain);
            t.gain->setValue(.5f); t.gain->updateBar();
            t.percent=label("50%",x+65,178,.36f);
        }
        button("Auto Mix",94,150,.71f,menu_selector(Mixer::onMatch));
        pitchLabel=label("B pitch +0",272,150,.38f);
        button("-",215,150,.60f,menu_selector(Mixer::onPitch),-1);
        button("+",332,150,.60f,menu_selector(Mixer::onPitch),1);
        label("Start B in level (s)",103,122,.37f);
        label("Preview level time (s)",272,122,.37f);
        offset=field(103,102,105,"0.000","-0123456789.");
        listenFrom=field(272,102,115,"0.000","0123456789.");
        button("-",43,102,.58f,menu_selector(Mixer::nudge),-100);
        button("+",161,102,.58f,menu_selector(Mixer::nudge),100);
        offset->setCallback([this](std::string const&){ settingsChanged(); });
        listenFrom->setCallback([this](std::string const&){ settingsChanged(); });
        label("Song time at level start (s)",138,76,.37f);
        levelStart=field(280,76,100,"0.000","-0123456789.");
        levelStart->setCallback([this](std::string const&){ settingsChanged(); });
        status=label("Choose two songs to mix.",185,51,.36f);
        button("Preview",107,27,.83f,menu_selector(Mixer::onPreview));
        button("Save NONG",255,27,.83f,menu_selector(Mixer::onSave));
        loadLevelSong(plus);
        return true;
    }
public:
    static void open(CCMenuItemSpriteExtra* plus) {
        auto p=new Mixer;
        if (p->setup(plus)) { p->autorelease(); p->show(); } else delete p;
    }
};
}

class $modify(MashupJukeboxMenu,FLAlertLayer) {
    void show() {
        FLAlertLayer::show();
        auto menu=typeinfo_cast<CCMenu*>(getChildByIDRecursive("bottom-right-menu"));
        if (!menu || !menu->getChildByID("discord-button") || !getChildByIDRecursive("manifest-label") ||
            !nativeAddSong(menu) || menu->getChildByID("mix"_spr)) return;
        auto item=CCMenuItemSpriteExtra::create(ButtonSprite::create("Mix",.55f),this,menu_selector(MashupJukeboxMenu::onMix));
        item->setID("mix"_spr); menu->addChild(item); menu->updateLayout();
    }
    void onMix(CCObject* sender) {
        auto menu=typeinfo_cast<CCMenu*>(static_cast<CCNode*>(sender)->getParent());
        auto plus=nativeAddSong(menu);
        if (!plus || !plus->isVisible()) {
            FLAlertLayer::create("Mashup Maker","Select the song to replace in Jukebox first.","OK")->show(); return;
        }
        Mixer::open(plus);
    }
};
