#pragma once
#include "studio-edit.hpp"
#include "song.hpp"
#include <Geode/ui/ColorPickPopup.hpp>
#include <Geode/ui/Notification.hpp>
#include <Geode/ui/Popup.hpp>

namespace winterbeat::studio {
enum class Tool { Motion, Light, Brush, Wave };
inline void openRecorder(LevelEditorLayer*, CCArray*, bool wave);
inline char const* title(Tool tool) {
    constexpr char const* names[] = {"WinterMotion", "WinterLight", "WinterBrush", "WinterWave"};
    return names[int(tool)];
}

class Canvas final : public Popup {
    Tool tool;
    Selection s;
    Take take;
    Song song;
    ccColor3B colour;
    double offset = 0;
    std::vector<Frame> frames{{0, {}, 0}, {1.5f, {}, 0}};
    size_t key = 1;
    std::vector<Point> stroke;
    Point lamp{}, from{}, to{}, anchor{}, dragOffset{};
    float radius = 90, spacing = 36, size = 1, scatter = 15, zoom = 1, time = 0;
    int spread = 450, param = 0, touchID = -1;
    bool outward = false, playing = false;
    static constexpr float width = 354, height = 121;
    CCNode *viewport = nullptr, *ghosts = nullptr;
    CCDrawNode* ink = nullptr;
    Ref<CCTexture2D> texture;
    CCRect textureRect;
    bool flipY = false;
    float textureScale = 1;
    CCSprite* original = nullptr;
    std::vector<CCSprite*> brushSprites;
    Slider* slider = nullptr;
    CCLabelBMFont *status = nullptr, *value = nullptr;
    ButtonSprite *paramLabel = nullptr, *actionLabel = nullptr, *playLabel = nullptr;
    explicit Canvas(Tool t, LevelEditorLayer* ed, Take const& recorded, ccColor3B rgb)
        : tool(t), s(ed), take(recorded), colour(rgb) {}
    Point view(Point p) const { return (p - s.center) * zoom + Point{width * .5f, height * .5f}; }
    Point finger(CCTouch* t) const {
        auto p = point(viewport->convertToNodeSpace(t->getLocation()));
        p = {std::clamp(p.x, 0.f, width), std::clamp(p.y, 0.f, height)};
        return s.center + (p - Point{width / 2, height / 2}) * (1 / zoom);
    }
    CCLabelBMFont* label(float x, float y, float scale) {
        auto l = CCLabelBMFont::create("", "bigFont.fnt");
        l->setScale(scale);
        l->setPosition({x, y});
        m_mainLayer->addChild(l);
        return l;
    }
    ButtonSprite* button(char const* text, int w, float x, float y, SEL_MenuHandler cb) {
        auto spr = ButtonSprite::create(text, w, 0, .44f, true);
        auto b = CCMenuItemSpriteExtra::create(spr, this, cb);
        b->setScale(.80f);
        b->setPosition({x, y});
        m_buttonMenu->addChild(b);
        return spr;
    }
    void message(std::string const& text) {
        status->setString(text.c_str());
        status->limitLabelWidth(width, .36f, .22f);
    }
    void hints() {
        char const* descriptions[] = {
            "Drag the keyframe. Set its time and angle.", "Drag from the light source to its outer radius.",
            "Draw a stroke. Tap the parameter to change sliders.", "Drag from the first lamp to the last."};
        message(descriptions[int(tool)]);
    }
    void segment(Point a, Point b, float thickness, ccColor4F c) {
        ink->drawSegment(cc(view(a)), cc(view(b)), thickness, c);
    }
    void dotAt(Point p, float r, ccColor4F c) { ink->drawDot(cc(view(p)), r, c); }
    void artwork() {
        std::string records;
        for (auto const& item : s.items) {
            auto text = item.object->getSaveString(s.editor);
            records += text;
            if (!records.empty() && !records.ends_with(';'))
                records += ';';
        }
        auto art = s.editor->m_editorUI->spriteFromObjectString(records, true, false, int(s.items.size()), nullptr,
                                                                nullptr, nullptr);
        if (!art || art->getContentWidth() <= 0 || art->getContentHeight() <= 0)
            return;
        float w = std::max(s.extent.x, 1.f), h = std::max(s.extent.y, 1.f);
        textureScale = std::min(512.f / w, 220.f / h);
        int tw = std::max(2, int(std::ceil(w * textureScale)) + 2),
            th = std::max(2, int(std::ceil(h * textureScale)) + 2);
        auto raster = CCRenderTexture::create(tw, th, kCCTexture2DPixelFormat_RGBA8888);
        if (!raster)
            return;
        art->setAnchorPoint({.5f, .5f});
        art->setScaleX((tw - 2.f) / art->getContentWidth());
        art->setScaleY((th - 2.f) / art->getContentHeight());
        art->setPosition({tw / 2.f, th / 2.f});
        raster->beginWithClear(0, 0, 0, 0);
        art->visit();
        raster->end();
        auto image = raster->getSprite();
        texture = image->getTexture();
        textureRect = image->getTextureRect();
        flipY = image->isFlipY();
    }
    CCSprite* image(CCNode* parent) {
        if (!texture)
            return nullptr;
        auto sprite = CCSprite::createWithTexture(texture.data(), textureRect);
        sprite->setFlipY(flipY);
        parent->addChild(sprite);
        return sprite;
    }
    void placeImage(CCSprite* sprite, Point p, float scale, float angle) {
        if (!sprite) {
            dotAt(p, 3, {.6f, .85f, 1, 1});
            return;
        }
        sprite->setPosition(cc(view(p)));
        sprite->setScale(zoom * scale / textureScale);
        sprite->setRotation(angle);
    }
    std::vector<Stamp> marks() const {
        return stamps(stroke, spacing, size, scatter, 1 + objectBudget / s.items.size());
    }
    void redrawPreview() {
        ink->clear();
        constexpr ccColor4F ice{.52f, .87f, 1, 1}, dim{.37f, .53f, .70f, .65f};
        ccColor4F light{colour.r / 255.f, colour.g / 255.f, colour.b / 255.f, 1};
        if (tool == Tool::Motion) {
            auto poseNow = playing ? pose(frames, time) : frames[key];
            placeImage(original, s.center + poseNow.offset, 1, poseNow.angle);
            for (size_t i = 1; i < frames.size(); ++i) {
                segment(s.center + frames[i - 1].offset, s.center + frames[i].offset, .65f, dim);
                dotAt(s.center + frames[i].offset, i == key ? 2.6f : 1.6f, ice);
            }
        } else if (tool == Tool::Brush) {

            auto all = marks();
            size_t samples = std::min<size_t>(all.size(), 180);
            for (size_t i = 0; i < samples; ++i) {
                auto const& mark = all[samples <= 1 ? 0 : i * (all.size() - 1) / (samples - 1)];
                if (i >= brushSprites.size())
                    brushSprites.push_back(image(ghosts));
                if (brushSprites[i])
                    brushSprites[i]->setVisible(true);
                placeImage(brushSprites[i], mark.pos, mark.scale, mark.angle);
            }
            for (size_t i = samples; i < brushSprites.size(); ++i)
                if (brushSprites[i])
                    brushSprites[i]->setVisible(false);
            for (size_t i = 1; i < stroke.size(); ++i)
                segment(stroke[i - 1], stroke[i], .55f, dim);
        } else if (tool == Tool::Light) {
            for (auto const& item : s.items)
                for (auto e : lighting(item.hull, lamp, radius)) {
                    light.a = .13f + .87f * e.power;
                    segment(e.a, e.b, 1 + 2 * e.power, light);
                }
            for (int i = 0; i < 48; ++i)
                segment(lamp + rotate({radius, 0}, i * 7.5f), lamp + rotate({radius, 0}, (i + 1) * 7.5f), .45f,
                        dim);
            light.a = 1;
            dotAt(lamp, 3, light);
        } else {
            segment(from, to, .8f, dim);
            dotAt(from, 2, ice);
            dotAt(to, 3, ice);
            for (auto const& item : s.items) {
                int delay = std::lround(wavePhase(item.center, from, to, outward) * spread);
                float brightness = 0;
                if (playing && time >= delay)
                    brightness = take.flash(Millis(time - delay));
                light.a = .20f + .80f * brightness;
                dotAt(item.center, 2 + 3 * brightness, light);
            }
        }
    }
    float duration() const { return frames[key].time - frames[key - 1].time; }
    void refresh(bool sync = true) {
        std::string name, display;
        float v = 0;
        if (tool == Tool::Motion) {
            name = param ? "Angle" : "Duration";
            v = param ? (frames[key].angle + 180) / 360 : (duration() - .1f) / 9.9f;
            display = param ? fmt::format("{:.0f} deg", frames[key].angle) : fmt::format("{:.1f} s", duration());
            actionLabel->setString(fmt::format("Key {}/{}", key, frames.size() - 1).c_str());
        } else if (tool == Tool::Brush) {
            constexpr char const* labels[] = {"Spacing", "Size", "Rotation"};
            name = labels[param];
            if (!param) {
                v = (spacing - 6) / 144;
                display = fmt::format("{:.1f} blocks", spacing / 30);
            }
            if (param == 1) {
                v = (size - .25f) / 2.75f;
                display = fmt::format("{:.2f}x", size);
            }
            if (param == 2) {
                v = scatter / 180;
                display = fmt::format("+/- {:.0f} deg", scatter);
            }
        } else if (tool == Tool::Light) {
            name = "Radius";
            v = (radius - 5) / 295;
            display = fmt::format("{:.1f} blocks", radius / 30);
        } else {
            name = "Travel";
            v = (spread - 50) / 1950.f;
            display = fmt::format("{:.2f} s", spread / 1000.f);
            actionLabel->setString(outward ? "Centre out" : "One way");
        }
        paramLabel->setString(name.c_str());
        value->setString(display.c_str());
        value->limitLabelWidth(91, .36f, .25f);
        if (sync)
            slider->setValue(std::clamp(v, 0.f, 1.f));
        if (playLabel)
            playLabel->setString(playing ? "Stop" : "Play");
        redrawPreview();
    }
    void stop() {
        playing = false;
        song.stop();
        unscheduleUpdate();
    }
    void onParam(CCObject*) {
        stop();
        if (tool == Tool::Motion)
            param = 1 - param;
        else if (tool == Tool::Brush)
            param = (param + 1) % 3;
        refresh();
    }
    void onSlide(CCObject*) {
        stop();
        float v = slider->getValue();
        if (tool == Tool::Motion) {
            if (param)
                frames[key].angle = std::round(v * 360 - 180);
            else {
                float shift = .1f + std::round(99 * v) * .1f - duration();
                for (size_t i = key; i < frames.size(); ++i)
                    frames[i].time += shift;
            }
        } else if (tool == Tool::Brush) {
            if (!param)
                spacing = 6 + 144 * v;
            else if (param == 1)
                size = .25f + 2.75f * v;
            else
                scatter = 180 * v;
        } else if (tool == Tool::Light)
            radius = 5 + 295 * v;
        else
            spread = 50 + std::lround(1950 * v);
        refresh(false);
    }
    void onAction(CCObject*) {
        stop();
        if (tool == Tool::Motion)
            key = key % (frames.size() - 1) + 1;
        else if (tool == Tool::Brush)
            stroke.clear();
        else if (tool == Tool::Wave)
            outward = !outward;
        else {
            auto picker = ColorPickPopup::create(colour);
            picker->setCallback([self = Ref<Canvas>(this)](ccColor4B const& c) {
                self->colour = {c.r, c.g, c.b};
                self->redrawPreview();
            });
            picker->show();
        }
        refresh();
    }
    void onZoom(CCObject* sender) {
        bool closer = static_cast<CCNode*>(sender)->getTag() > 0;
        zoom = std::clamp(zoom * (closer ? 1.5f : 1.f / 1.5f), .015f, 8.f);
        placeImage(original, s.center, 1, 0);
        redrawPreview();
    }
    void onAdd(CCObject*) {
        stop();
        if (frames.size() >= 65) {
            message("64 keyframes in this path.");
            return;
        }
        auto f = frames.back();
        f.time += 1.5f;
        frames.push_back(f);
        key = frames.size() - 1;
        refresh();
    }
    void onDelete(CCObject*) {
        stop();
        if (frames.size() > 2) {
            frames.erase(frames.begin() + key);
            key = std::min(key, frames.size() - 1);
        } else
            frames[key] = {1.5f, {}, 0};
        refresh();
    }
    void onPlay(CCObject*) {
        if (playing) {
            stop();
            refresh();
            return;
        }
        if (tool == Tool::Wave) {
            if (take.taps.empty()) {
                message("Record a beat first.");
                return;
            }
            if (auto error = song.load(s.editor->m_level); !error.empty()) {
                message(error);
                return;
            }
            if (auto error = song.play(take.start); !error.empty()) {
                message(error);
                return;
            }
            time = take.start;
        } else
            time = 0;
        playing = true;
        refresh();
        scheduleUpdate();
    }
    void update(float dt) override {
        if (tool == Tool::Wave) {
            auto ms = song.position();
            if (!ms ||
                double(*ms) >= double(take.taps.back()) + spread + Take::attack + Take::hold + Take::release) {
                stop();
                refresh();
                return;
            }
            time = *ms;
        } else {
            time += dt;
            if (time >= frames.back().time) {
                key = frames.size() - 1;
                stop();
                refresh();
                return;
            }
        }
        redrawPreview();
    }
    void onInsert(CCObject*) {
        stop();
        refresh();
        EditBatch batch(s.editor);
        auto error = batch.prepare(s.targets.data());
        if (error.empty()) {
            if (tool == Tool::Motion)
                error = motion(batch, s, frames);
            else if (tool == Tool::Light)
                error = light(batch, s, lamp, radius, colour);
            else if (tool == Tool::Brush)
                error = brush(batch, s, marks());
            else
                error = wave(batch, s, take, offset, from, to, outward, spread, colour);
        }
        if (!error.empty()) {
            message(error);
            return;
        }
        Notification::create("Placed in the level", NotificationIcon::Success)->show();
        onClose(nullptr);
    }
    bool ccTouchBegan(CCTouch* t, CCEvent* e) override {
        auto p = viewport->convertToNodeSpace(t->getLocation());
        if (!CCRect{0, 0, width, height}.containsPoint(p))
            return Popup::ccTouchBegan(t, e);
        if (touchID != -1)
            return false;
        touchID = t->getID();
        stop();
        anchor = finger(t);
        if (tool == Tool::Motion)
            dragOffset = frames[key].offset;
        else if (tool == Tool::Brush)
            stroke = {anchor};
        else if (tool == Tool::Light)
            lamp = anchor;
        else
            from = to = anchor;
        refresh();
        return true;
    }
    void ccTouchMoved(CCTouch* t, CCEvent* e) override {
        if (t->getID() != touchID) {
            Popup::ccTouchMoved(t, e);
            return;
        }
        auto p = finger(t);
        if (tool == Tool::Motion)
            frames[key].offset = dragOffset + (p - anchor);
        else if (tool == Tool::Brush) {
            if (length(p - stroke.back()) > 1 && stroke.size() < 8192)
                stroke.push_back(p);
        } else if (tool == Tool::Light) {
            if (length(p - anchor) > 1)
                radius = std::clamp(length(p - anchor), 5.f, 300.f);
        } else
            to = p;
        refresh();
    }
    void ccTouchEnded(CCTouch* t, CCEvent* e) override {
        if (t->getID() != touchID) {
            Popup::ccTouchEnded(t, e);
            return;
        }
        ccTouchMoved(t, e);
        touchID = -1;
    }
    void ccTouchCancelled(CCTouch* t, CCEvent* e) override {
        if (t->getID() == touchID)
            touchID = -1;
        else
            Popup::ccTouchCancelled(t, e);
    }
    void onExit() override {
        stop();
        Popup::onExit();
    }
    bool initCanvas(CCArray* picked) {
        if (!Popup::init(378, 256, "GJ_square05.png") || !s.read(picked))
            return false;
        setTitle(title(tool));
        for (int sign : {-1, 1}) {
            auto spr = button(sign < 0 ? "-" : "+", 31, sign < 0 ? 312 : 352, 232, menu_selector(Canvas::onZoom));
            spr->getParent()->setTag(sign);
        }
        offset = s.editor->m_levelSettings->m_songOffset;
        zoom = std::min(width / std::max(300.f, s.extent.x * 1.45f + 60),
                        height / std::max(125.f, s.extent.y * 1.45f + 30));
        lamp = s.center + Point{0, s.extent.y / 2 + 25};
        from = s.center - Point{std::max(15.f, s.extent.x / 2), 0};
        to = s.center + (s.center - from);
        auto mask = CCLayerColor::create({255, 255, 255, 255}, width, height);
        auto clip = CCClippingNode::create(mask);
        clip->setPosition({12, 93});
        m_mainLayer->addChild(clip);
        viewport = CCNode::create();
        clip->addChild(viewport);
        auto surface = CCLayerColor::create({23, 33, 49, 255}, width, height);
        viewport->addChild(surface);
        artwork();
        ghosts = CCNode::create();
        viewport->addChild(ghosts, 2);
        original = image(viewport);
        if (original)
            original->setZOrder(1);
        ink = CCDrawNode::create();
        viewport->addChild(ink, 3);
        placeImage(original, s.center, 1, 0);
        if (original && tool == Tool::Brush)
            original->setOpacity(95);
        paramLabel = button("Parameter", 85, 48, 73, menu_selector(Canvas::onParam));
        slider = Slider::create(this, menu_selector(Canvas::onSlide), .72f);
        slider->setLiveDragging(true);
        slider->setPosition({191, 73});
        m_mainLayer->addChild(slider, 4);
        value = label(321, 73, .36f);
        status = label(189, 47, .36f);
        hints();
        actionLabel = button(tool == Tool::Brush   ? "Clear"
                             : tool == Tool::Light ? "Colour"
                                                   : "Key",
                             77, 45, 21, menu_selector(Canvas::onAction));
        if (tool == Tool::Motion) {
            button("+ Key", 55, 110, 21, menu_selector(Canvas::onAdd));
            button("- Key", 55, 171, 21, menu_selector(Canvas::onDelete));
        }
        if (tool == Tool::Motion || tool == Tool::Wave)
            playLabel = button("Play", 70, 245, 21, menu_selector(Canvas::onPlay));
        button("Insert", 87, 329, 21, menu_selector(Canvas::onInsert));
        refresh();
        return true;
    }

public:
    static void open(Tool t, LevelEditorLayer* ed, CCArray* picked, Take const& take = {},
                     ccColor3B colour = {125, 216, 255}) {
        if (!picked || !picked->count()) {
            Notification::create("Select the objects first.", NotificationIcon::Info)->show();
            return;
        }
        if (picked->count() > 512) {
            Notification::create("Select up to 512 objects per edit.", NotificationIcon::Info)->show();
            return;
        }
        if ((t == Tool::Motion || t == Tool::Wave) && ed->m_levelSettings->m_platformerMode) {
            Notification::create("This tool uses the classic level timeline.", NotificationIcon::Info)->show();
            return;
        }
        auto canvas = new Canvas(t, ed, take, colour);
        if (!canvas->initCanvas(picked)) {
            delete canvas;
            Notification::create("Select visible objects to edit.", NotificationIcon::Info)->show();
            return;
        }
        canvas->autorelease();
        canvas->show();
    }
};
class StudioMenu final : public Popup {
    Ref<LevelEditorLayer> editor;
    Ref<CCArray> targets;
    void onTool(CCObject* sender) {
        auto t = Tool(static_cast<CCNode*>(sender)->getTag());
        if (t == Tool::Wave)
            openRecorder(editor.data(), targets.data(), true);
        else
            Canvas::open(t, editor.data(), targets.data());
    }

public:
    static void open(LevelEditorLayer* ed, CCArray* selected) {
        auto menu = new StudioMenu;
        if (!menu->init(282, 165, "GJ_square05.png")) {
            delete menu;
            return;
        }
        menu->autorelease();
        menu->editor = ed;
        menu->targets = selected;
        menu->setTitle("Winter Studio");
        for (int i = 0; i < 4; ++i) {
            auto b = CCMenuItemSpriteExtra::create(ButtonSprite::create(title(Tool(i)), 129, 0, .48f, true), menu,
                                                   menu_selector(StudioMenu::onTool));
            b->setTag(i);
            b->setScale(.88f);
            b->setPosition({75.f + 132 * (i % 2), 98.f - 49 * (i / 2)});
            menu->m_buttonMenu->addChild(b);
        }
        menu->show();
    }
};
} // namespace winterbeat::studio
