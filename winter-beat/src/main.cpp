#include "insert.hpp"
#include "bpm-popup.hpp"
#include "studio-popup.hpp"
#include "../../editor-layout/editor-menu.hpp"
#include <Geode/modify/EditorUI.hpp>
#include <Geode/ui/ColorPickPopup.hpp>
#include <Geode/ui/Notification.hpp>
#include <Geode/ui/Popup.hpp>

using namespace geode::prelude;
namespace winterbeat {
class BeatPopup final : public Popup {
    enum class Mode { Idle, Record, Preview };
    Mode mode = Mode::Idle;
    Ref<LevelEditorLayer> editor;
    Ref<CCArray> targets = CCArray::create();
    Song song;
    Take take, recording;
    double fromSelection = 0, offset = 0;
    bool fromBeginning = false, arrangeWave = false;
    ccColor3B color{120, 220, 255};
    CCLabelBMFont *status = nullptr, *clock = nullptr, *padLabel = nullptr;
    CCMenuItemSpriteExtra *recordBtn = nullptr, *previewBtn = nullptr, *insertBtn = nullptr, *originBtn = nullptr,
                          *colorBtn = nullptr, *backBtn = nullptr;
    ButtonSprite *recordText = nullptr, *previewText = nullptr, *originText = nullptr;
    CCLayerColor *pad = nullptr, *swatch = nullptr, *fallbackFlash = nullptr;
    CCSprite* light = nullptr;
    CCRect padBounds{14, 69, 300, 38};

    CCLabelBMFont* label(char const* text, float x, float y, float scale) {
        auto l = CCLabelBMFont::create(text, "bigFont.fnt");
        l->setScale(scale);
        l->setPosition({x, y});
        m_mainLayer->addChild(l, 3);
        return l;
    }
    CCMenuItemSpriteExtra* button(char const* text, int width, float x, float y, SEL_MenuHandler cb,
                                  ButtonSprite** keep = nullptr) {
        auto spr = ButtonSprite::create(text, width, 0, .48f, true);
        auto b = CCMenuItemSpriteExtra::create(spr, this, cb);
        b->setScale(.80f);
        b->setPosition({x, y});
        m_buttonMenu->addChild(b);
        if (keep)
            *keep = spr;
        return b;
    }
    CCLayerColor* surface(ccColor4B c, CCRect r) {
        auto p = CCLayerColor::create(c, r.size.width, r.size.height);
        p->ignoreAnchorPointForPosition(false);
        p->setAnchorPoint({0, 0});
        p->setPosition(r.origin);
        m_mainLayer->addChild(p, 1);
        return p;
    }
    void message(std::string const& text) {
        status->setString(text.c_str());
        status->limitLabelWidth(300, .36f, .23f);
    }
    void controls() {
        bool idle = mode == Mode::Idle, record = mode == Mode::Record;
        auto enable = [](CCMenuItemSpriteExtra* item, bool on) {
            item->setEnabled(on);
            if (auto rgba = typeinfo_cast<CCRGBAProtocol*>(item->getNormalImage()))
                rgba->setOpacity(on ? 255 : 110);
        };
        recordText->setString(record ? "Stop" : take.taps.empty() ? "Record" : "New take");
        previewText->setString(mode == Mode::Preview ? "Stop" : "Preview");
        originText->setString(fromBeginning ? "From start" : "From selection");
        enable(recordBtn, mode != Mode::Preview);
        enable(previewBtn, !record && !take.taps.empty());
        enable(insertBtn, idle && !take.taps.empty());
        enable(originBtn, idle);
        enable(colorBtn, idle);
        enable(backBtn, record ? !recording.taps.empty() : idle && !take.taps.empty());
        padLabel->setString(record ? "BEAT" : mode == Mode::Preview ? "PREVIEW" : "BEAT");
        pad->setColor(record ? ccc3(40, 85, 109) : ccc3(40, 51, 72));
    }
    void showTime(Millis t) {
        auto count = mode == Mode::Record ? recording.taps.size() : take.taps.size();
        auto bpm = (mode == Mode::Record ? recording : take).recentBpm();
        auto text = fmt::format("{} beats   |   {:.2f} s", count, levelTime(t, offset));
        if (bpm) text += fmt::format("   |   {} BPM", *bpm);
        clock->setString(text.c_str());
    }
    void showLight(float weight) {
        auto opacity = GLubyte(255 * std::clamp(weight, 0.f, 1.f));
        if (light)
            light->setOpacity(opacity);
        if (fallbackFlash)
            fallbackFlash->setOpacity(opacity);
    }
    void stopSession(std::string statusText) {
        if (mode == Mode::Record && !recording.taps.empty())
            take = std::move(recording);
        recording = {};
        mode = Mode::Idle;
        song.stop();
        unscheduleUpdate();
        showLight(0);
        showTime(take.taps.empty() ? audioStart(fromBeginning ? 0 : fromSelection, offset).value_or(0)
                                   : take.taps.back());
        controls();
        message(statusText);
    }
    void start(bool record) {
        if (mode != Mode::Idle)
            return;
        auto start =
            record ? audioStart(fromBeginning ? 0 : fromSelection, offset) : std::optional<Millis>(take.start);
        if (!start) {
            message("This section has an invalid song time.");
            return;
        }
        if (auto err = song.load(editor->m_level); !err.empty()) {
            message(err);
            return;
        }
        if (auto err = song.play(*start); !err.empty()) {
            message(err);
            return;
        }
        if (record) {
            recording = {};
            recording.start = *start;
        }
        mode = record ? Mode::Record : Mode::Preview;
        controls();
        showTime(*start);
        scheduleUpdate();
        message(record ? "Tap BEAT to the music, then Stop." : "Replaying your taps on the selection.");
    }
    void onRecord(CCObject*) {
        if (mode == Mode::Record)
            stopSession(recording.taps.empty() ? "No new taps recorded." : "Take ready.");
        else
            start(true);
    }
    void onPreview(CCObject*) {
        if (mode == Mode::Preview)
            stopSession("Preview stopped.");
        else if (!take.taps.empty())
            start(false);
    }
    void onWave(CCObject*) {
        if (mode != Mode::Idle || take.taps.empty()) {
            message("Record and stop a take first.");
            return;
        }
        studio::Canvas::open(studio::Tool::Wave, editor.data(), targets.data(), take, color);
    }
    void onBackTap(CCObject*) {
        if (mode == Mode::Preview)
            return;
        auto& beats = mode == Mode::Record ? recording.taps : take.taps;
        if (beats.empty())
            return;
        beats.pop_back();
        controls();
        if (mode == Mode::Idle)
            showTime(beats.empty() ? take.start : beats.back());
    }
    void onOrigin(CCObject*) {
        fromBeginning = !fromBeginning;
        controls();
        showTime(audioStart(fromBeginning ? 0 : fromSelection, offset).value_or(0));
        message("Starting point for the next recording.");
    }
    void onColor(CCObject*) {
        auto picker = ColorPickPopup::create(color);
        picker->setCallback([self = Ref<BeatPopup>(this)](ccColor4B const& picked) {
            self->color = {picked.r, picked.g, picked.b};
            self->swatch->setColor(self->color);
            if (self->light)
                self->light->setColor(self->color);
            if (self->fallbackFlash)
                self->fallbackFlash->setColor(self->color);
        });
        picker->show();
    }
    void onInsert(CCObject*) {
        if (mode != Mode::Idle || take.taps.empty())
            return;
        if (arrangeWave) {
            studio::Canvas::open(studio::Tool::Wave, editor.data(), targets.data(), take, color);
            return;
        }
        if (auto err = insert(editor.data(), targets.data(), take, color, offset); !err.empty()) {
            message(err);
            return;
        }
        Notification::create(fmt::format("Placed {} Pulse triggers", take.taps.size()), NotificationIcon::Success)
            ->show();
        onClose(nullptr);
    }
    bool ccTouchBegan(CCTouch* touch, CCEvent* event) override {
        auto pos = m_mainLayer->convertToNodeSpace(touch->getLocation());
        if (mode == Mode::Record && padBounds.containsPoint(pos)) {
            if (auto time = song.position(); time && recording.add(*time)) {
                showTime(*time);
                showLight(1);
                if (recording.taps.size() == 1)
                    controls();
                if (recording.taps.size() == Take::limit)
                    stopSession("Take full. Preview or insert the beats.");
            }
            return true;
        }
        return Popup::ccTouchBegan(touch, event);
    }
    void update(float) override {
        auto t = song.position();
        if (!t) {
            stopSession("Song finished.");
            return;
        }
        if (mode == Mode::Preview && take.previewFinished(*t)) {
            stopSession("Preview finished.");
            return;
        }
        showTime(*t);
        showLight((mode == Mode::Record ? recording : take).flash(*t));
    }
    void onExit() override {
        song.stop();
        unscheduleUpdate();
        Popup::onExit();
    }
    bool picture() {
        // Rasterize a bounded sample for the small preview. All targets receive the actual pulse.
        auto count = targets->count(), shown = std::min(count, 160u);
        std::string records;
        for (unsigned i = 0; i < shown; ++i) {
            unsigned index = shown == 1 ? 0 : unsigned(uint64_t(i) * (count - 1) / (shown - 1));
            auto o = static_cast<GameObject*>(targets->objectAtIndex(index));
            auto line = o->getSaveString(editor.data());
            if (line.empty())
                continue;
            records += line;
            if (records.back() != ';')
                records += ';';
        }
        if (records.empty())
            return false;
        auto art = editor->m_editorUI->spriteFromObjectString(records, true, false, int(shown), nullptr, nullptr,
                                                              nullptr);
        if (!art || art->getContentWidth() <= 0 || art->getContentHeight() <= 0)
            return false;
        constexpr int w = 284, h = 62;
        auto image = CCRenderTexture::create(w, h, kCCTexture2DPixelFormat_RGBA8888);
        if (!image)
            return false;
        art->setAnchorPoint({.5f, .5f});
        art->setPosition({w * .5f, h * .5f});
        art->setScale(std::min((w - 4.f) / art->getContentWidth(), (h - 4.f) / art->getContentHeight()));
        image->beginWithClear(0, 0, 0, 0);
        art->visit();
        image->end();
        auto base = image->getSprite();
        auto quad = [&] {
            auto s = CCSprite::createWithTexture(base->getTexture(), base->getTextureRect());
            s->setFlipY(base->isFlipY());
            s->setPosition({164, 149});
            m_mainLayer->addChild(s, 2);
            return s;
        };
        quad();
        light = quad();
        light->setShaderProgram(
            CCShaderCache::sharedShaderCache()->programForKey(kCCShader_PositionTextureA8Color));
        light->setColor(color);
        showLight(0);
        return true;
    }
    bool setup(LevelEditorLayer* ed, CCArray* picked) {
        if (!Popup::init(328, 246, "GJ_square05.png"))
            return false;
        editor = ed;
        offset = ed->m_levelSettings->m_songOffset;
        auto grid = ed->m_drawGridLayer;
        grid->sortSpeedObjects();
        double earliest = std::numeric_limits<double>::infinity();
        std::unordered_set<GameObject*> seen;
        for (auto o : CCArrayExt<GameObject*>(picked)) {
            if (!o || o->isTrigger() || !seen.insert(o).second)
                continue;
            targets->addObject(o);
            auto time = ed->timeForPos(o->getPosition(), 0, ed->getSelectedOrderChannel(), false, o->m_uniqueID);
            if (std::isfinite(time))
                earliest = std::min(earliest, double(time));
        }
        if (!targets->count())
            return false;
        fromSelection = std::isfinite(earliest) ? std::max(0., earliest) : 0.;
        setTitle(arrangeWave ? "WinterWave" : "WinterBeat");
        if (!arrangeWave)
            button("Wave", 53, 286, 229, menu_selector(BeatPopup::onWave));
        originBtn = button("From selection", 130, 73, 199, menu_selector(BeatPopup::onOrigin), &originText);
        colorBtn = button("Colour", 74, 181, 199, menu_selector(BeatPopup::onColor));
        swatch = surface({color.r, color.g, color.b, 255}, {218, 193, 13, 13});
        backBtn = button("Undo tap", 82, 278, 199, menu_selector(BeatPopup::onBackTap));
        surface({20, 25, 38, 255}, {14, 116, 300, 66});
        if (!picture()) {
            // A visible swatch keeps the timing preview available for invisible game objects.
            surface({72, 80, 100, 255}, {115, 133, 98, 32});
            fallbackFlash = surface({color.r, color.g, color.b, 0}, {115, 133, 98, 32});
            label("Pulse", 164, 150, .45f);
        }
        pad = surface({40, 51, 72, 255}, padBounds);
        padLabel = label("BEAT", 164, 88, .67f);
        clock = label("", 164, 59, .40f);
        status = label("", 164, 44, .33f);
        recordBtn = button("Record", 105, 64, 21, menu_selector(BeatPopup::onRecord), &recordText);
        previewBtn = button("Preview", 105, 164, 21, menu_selector(BeatPopup::onPreview), &previewText);
        insertBtn = button(arrangeWave ? "Arrange" : "Insert", 105, 264, 21, menu_selector(BeatPopup::onInsert));
        controls();
        showTime(audioStart(fromSelection, offset).value_or(0));
        message(fmt::format("{} selected. Record along to the level song.", targets->count()));
        return true;
    }

public:
    static void open(LevelEditorLayer* ed, CCArray* selected, bool wave = false) {
        auto p = new BeatPopup;
        p->arrangeWave = wave;
        if (!p->setup(ed, selected)) {
            delete p;
            Notification::create("Select visible level objects to pulse.", NotificationIcon::Info)->show();
            return;
        }
        p->autorelease();
        p->show();
    }
};
} // namespace winterbeat
void winterbeat::studio::openRecorder(LevelEditorLayer* ed, CCArray* sel, bool wave) {
    if (ed->m_levelSettings->m_platformerMode) {
        Notification::create("Beat placement uses the classic timeline.", NotificationIcon::Info)->show();
        return;
    }
    winterbeat::BeatPopup::open(ed, sel, wave);
}
class $modify(WinterBeatEditor, EditorUI) {
    bool init(LevelEditorLayer* ed) {
        if (!EditorUI::init(ed))
            return false;
        auto menu = CCMenu::create();
        menu->setID("beat-menu"_spr);
        auto b = CCMenuItemSpriteExtra::create(ButtonSprite::create("Beat", .48f), this,
                                               menu_selector(WinterBeatEditor::openBeat));
        b->setScale(.82f);
        menu->addChild(b);
        venadix::editor_menu::add(this, menu);
        auto studio = CCMenu::create();
        studio->setID("studio-menu"_spr);
        auto entry = CCMenuItemSpriteExtra::create(ButtonSprite::create("Studio", .48f), this,
                                                   menu_selector(WinterBeatEditor::openStudio));
        entry->setScale(.82f);
        studio->addChild(entry);
        venadix::editor_menu::add(this, studio);
        auto layout = CCMenu::create();
        layout->setID("bpm-layout-menu"_spr);
        auto generator = CCMenuItemSpriteExtra::create(ButtonSprite::create("BPM Layout", .48f), this,
                                                       menu_selector(WinterBeatEditor::openLayout));
        generator->setScale(.82f);
        layout->addChild(generator);
        venadix::editor_menu::add(this, layout);
        return true;
    }
    void showUI(bool show) {
        EditorUI::showUI(show);
        if (auto n = getChildByID("bpm-layout-menu"_spr))
            n->setVisible(show);
        if (auto n = getChildByID("studio-menu"_spr))
            n->setVisible(show);
        if (auto n = getChildByID("beat-menu"_spr))
            n->setVisible(show);
    }
    void openLayout(CCObject*) {
        if (m_editorLayer && m_editorLayer->m_levelSettings && !m_isPaused &&
            m_editorLayer->m_playbackMode == PlaybackMode::Not && !m_isPlayingMusic)
            winterbeat::BPMPopup::open(m_editorLayer);
        else Notification::create("Stop editor playback first.",NotificationIcon::Info)->show();
    }
    void openStudio(CCObject*) {
        auto ed = m_editorLayer;
        if (!ed || !ed->m_levelSettings || !ed->m_drawGridLayer || m_isPlayingMusic || m_isPaused ||
            ed->m_playbackMode != PlaybackMode::Not) {
            Notification::create("Stop playback first.", NotificationIcon::Info)->show();
            return;
        }
        auto sel = getSelectedObjects();
        if (!sel || !sel->count()) {
            Notification::create("Select the objects first.", NotificationIcon::Info)->show();
            return;
        }
        winterbeat::studio::StudioMenu::open(ed, sel);
    }
    void openBeat(CCObject*) {
        auto ed = m_editorLayer;
        if (!ed || !ed->m_levelSettings || !ed->m_drawGridLayer || m_isPaused ||
            ed->m_playbackMode != PlaybackMode::Not || m_isPlayingMusic) {
            Notification::create("Stop editor playback before opening WinterBeat.", NotificationIcon::Info)
                ->show();
            return;
        }
        if (ed->m_levelSettings->m_platformerMode) {
            Notification::create("Beat placement uses the classic level timeline.", NotificationIcon::Info)
                ->show();
            return;
        }
        auto selected = getSelectedObjects();
        if (!selected || !selected->count()) {
            Notification::create("Select the decorations to pulse first.", NotificationIcon::Info)->show();
            return;
        }
        winterbeat::BeatPopup::open(ed, selected);
    }
};
