#pragma once
#include "motion-route.hpp"
#include "movement-popup.hpp"

namespace wintertools {
class RouteEditor : public MovementPopup {
  protected:
    std::vector<motion::Step> steps;
    bool keyframes = false;
    double travelSeconds = 1.;

  private:
    static constexpr float width = 245, height = 116;
    size_t key = 0;
    double minSeconds = .05, time = 0, total = 0;
    int finger = -1;
    bool playing = false, dash = false;
    float zoom = 1;
    CCPoint origin{}, grab{};
    CCNode* canvas = nullptr;
    CCDrawNode* ink = nullptr;
    CCNode* cursor = nullptr;
    TextInput *xField, *yField, *seconds;
    Slider* slider;
    CCLabelBMFont* durationLabel;
    std::vector<motion::Step> preview;
    ButtonSprite *keyLabel, *playLabel, *modeLabel;
    ButtonSprite* curveLabel = nullptr;

    virtual void insert() = 0;
    CCPoint screen(motion::Point p) const { return origin + CCPoint{float(p.x) * zoom, float(p.y) * zoom}; }
    void fit() {
        double left = 0, right = 0, bottom = 0, top = 0;
        motion::visitPath(steps, !keyframes, [&](motion::Point p) {
            left = std::min(p.x, left);
            right = std::max(p.x, right);
            bottom = std::min(p.y, bottom);
            top = std::max(p.y, top);
        });
        zoom = float(std::min({19., (width - 28) / (right - left + 1), (height - 24) / (top - bottom + 1)}));
        origin =
            CCPoint{width / 2 - float(left + right) * zoom / 2, height / 2 - float(bottom + top) * zoom / 2};
    }
    void drawRoute() {
        ink->clear();
        // Keep the grid sparse even for routes hundreds of blocks across.
        float grid = zoom;
        while (grid < 10)
            grid *= 2;
        ccColor4F lines{.28f, .40f, .51f, .45f};
        for (float x = std::fmod(origin.x, grid); x < width; x += grid)
            if (x > 0)
                ink->drawSegment({x, 0}, {x, height}, .35f, lines);
        for (float y = std::fmod(origin.y, grid); y < height; y += grid)
            if (y > 0)
                ink->drawSegment({0, y}, {width, y}, .35f, lines);
        motion::Point p{};
        motion::visitPath(steps, !keyframes, [&](motion::Point end) {
            if (end.x != p.x || end.y != p.y)
                ink->drawSegment(screen(p), screen(end), .85f, {.40f, .79f, .92f, .9f});
            p = end;
        });
        p = {};
        ink->drawDot(origin, 3.5f, {.56f, 1, .68f, 1});
        for (auto s : steps) {
            p.x += s.dx;
            p.y += s.dy;
            ink->drawDot(screen(p), 2.6f, {.72f, .89f, 1, 1});
        }
        auto selected = screen(motion::endpoint(steps, key + 1));
        ink->drawDot(selected, 4.f, {1, .77f, .29f, 1});
        cursor->setPosition(selected);
    }
    bool editsTravelTime() const { return keyframes && (steps[key].dx != 0 || steps[key].dy != 0); }
    double& editedSeconds() { return editsTravelTime() ? travelSeconds : steps[key].seconds; }
    void syncDuration(bool writeField) {
        double duration = editedSeconds();
        durationLabel->setString(keyframes ? (editsTravelTime() ? "Dist" : "Pause") : "Duration");
        if (writeField)
            seconds->setString(fmt::format("{:g}", duration));
        slider->setValue(float(std::log(duration / minSeconds) / std::log(60. / minSeconds)));
    }
    void refresh(bool frame = true) {
        auto s = steps[key];
        xField->setString(fmt::format("{:g}", s.dx));
        yField->setString(fmt::format("{:g}", s.dy));
        syncDuration(true);
        keyLabel->setString(fmt::format("Key {}/{}", key + 1, steps.size()).c_str());
        if (curveLabel) {
            curveLabel->getParent()->setVisible(keyframes);
            curveLabel->setString(s.curved ? "Curved: On" : "Curved: Off");
        }
        if (frame)
            fit();
        drawRoute();
    }
    bool read() {
        auto x = number(xField), y = number(yField), t = number(seconds);
        if (!x || !y || std::abs(*x) > 100 || std::abs(*y) > 100) {
            message("Use -100 to 100 blocks per axis.");
            return false;
        }
        if (!t || *t < minSeconds || *t > 60) {
            message(fmt::format("Use {} to 60 seconds.", minSeconds));
            return false;
        }
        bool wasTravel = editsTravelTime();
        editedSeconds() = *t;
        steps[key].dx = *x;
        steps[key].dy = *y;
        syncDuration(wasTravel != editsTravelTime());
        return true;
    }
    void stop() {
        if (playing) {
            playing = false;
            unscheduleUpdate();
            playLabel->setString("Play");
        }
    }
    void hint() {
        if (editsTravelTime())
            message("Dist: seconds for the whole moving path.");
        else if (keyframes)
            message("Pause: seconds to hold this position.");
        else
            message("Drag a key. Tap the grid to place it.");
    }
    void cycle(CCObject*) {
        stop();
        if (!read())
            return;
        key = (key + 1) % steps.size();
        refresh();
        hint();
    }
    void append(CCObject*) {
        stop();
        if (!read())
            return;
        if (steps.size() == motion::maxKeys) {
            message("Maximum 32 keys.");
            return;
        }
        steps.push_back(steps.back());
        key = steps.size() - 1;
        refresh();
        hint();
    }
    void remove(CCObject*) {
        stop();
        if (!read())
            return;
        if (!motion::eraseKey(steps, key)) {
            message(steps.size() == 1 ? "Keep at least one key." : "The joined move exceeds 100 blocks.");
            return;
        }
        key = std::min(key, steps.size() - 1);
        refresh();
        hint();
    }
    void changeMode(CCObject*) {
        stop();
        if (!read())
            return;
        if (dash) {
            keyframes = !keyframes;
            modeLabel->setString(keyframes ? "Keyframes" : "Moves");
        } else {
            steps[key].dy *= -1;
        }
        refresh();
        hint();
    }
    void toggleCurve(CCObject*) {
        if (!keyframes)
            return;
        stop();
        if (!read())
            return;
        steps[key].curved = !steps[key].curved;
        refresh();
        if (steps[key].curved && steps.size() == 1)
            message("Add a key off the line to bend the path.");
        else
            hint();
    }
    void slide(CCObject*) {
        stop();
        double t = minSeconds * std::pow(60. / minSeconds, slider->getValue());
        seconds->setString(fmt::format("{:g}", std::clamp(std::round(t * 100) / 100., minSeconds, 60.)));
        if (read()) {
            fit();
            drawRoute();
            hint();
        }
    }
    void play(CCObject*) {
        if (playing) {
            stop();
            drawRoute();
            hint();
            return;
        }
        if (!read())
            return;
        refresh();
        time = 0;
        total = 0;
        preview = steps;
        if (keyframes) {
            auto timing = motion::distanceKeys(steps, travelSeconds);
            motion::resolveKeyTimes(
                timing, [&](size_t i, motion::KeyRun, double duration) { preview[i].seconds = duration; });
        }
        for (auto s : preview)
            total += s.seconds;
        cursor->setPosition(origin);
        playing = true;
        playLabel->setString("Stop");
        scheduleUpdate();
        message(fmt::format("Preview: {:g} s", total));
    }
    void update(float dt) override {
        time = std::min(total, time + dt);
        cursor->setPosition(screen(motion::sample(preview, time, !keyframes)));
        if (time >= total) {
            stop();
            hint();
        }
    }
    void apply(CCObject*) {
        stop();
        if (read())
            insert();
    }
    void moveFinger(CCPoint local) {
        auto p = local + grab;
        auto axis = [&](float value, float centre, float max) {
            return std::round((std::clamp(value, 4.f, max - 4) - centre) / zoom * 10.) / 10.;
        };
        motion::moveKey(steps, key, {axis(p.x, origin.x, width), axis(p.y, origin.y, height)});
        refresh(false);
    }
    bool ccTouchBegan(CCTouch* t, CCEvent* e) override {
        auto p = canvas->convertToNodeSpace(t->getLocation());
        if (!CCRect{0, 0, width, height}.containsPoint(p))
            return Popup::ccTouchBegan(t, e);
        if (finger != -1)
            return false;
        stop();
        if (!read())
            return true;
        xField->unfocus();
        yField->unfocus();
        seconds->unfocus();
        fit();
        finger = t->getID();
        // Prefer the active key when handles overlap (a pause).
        auto active = screen(motion::endpoint(steps, key + 1));
        float distance = active.getDistance(p);
        size_t nearest = key;
        motion::Point end{};
        for (size_t i = 0; i < steps.size(); ++i) {
            end.x += steps[i].dx;
            end.y += steps[i].dy;
            float d = screen(end).getDistance(p);
            if (d < distance) {
                distance = d;
                nearest = i;
            }
        }
        if (distance <= 12) {
            key = nearest;
            grab = screen(motion::endpoint(steps, key + 1)) - p;
            refresh(false);
        } else {
            grab = CCPoint{};
            moveFinger(p);
        }
        hint();
        return true;
    }
    void ccTouchMoved(CCTouch* t, CCEvent* e) override {
        if (t->getID() == finger)
            moveFinger(canvas->convertToNodeSpace(t->getLocation()));
        else
            Popup::ccTouchMoved(t, e);
    }
    void ccTouchEnded(CCTouch* t, CCEvent* e) override {
        if (t->getID() == finger) {
            finger = -1;
            refresh();
        } else
            Popup::ccTouchEnded(t, e);
    }
    void ccTouchCancelled(CCTouch* t, CCEvent* e) override {
        if (t->getID() == finger) {
            finger = -1;
            refresh();
        } else
            Popup::ccTouchCancelled(t, e);
    }
    void onExit() override {
        stop();
        Popup::onExit();
    }

  protected:
    bool initRoute(LevelEditorLayer* ed, GameObject* object, bool isDash) {
        if (!Popup::init(356, 253, "GJ_square05.png"))
            return false;
        editor = ed;
        picked->addObject(object);
        dash = keyframes = isDash;
        minSeconds = dash ? .05 : .1;
        steps = {dash ? motion::Step{2, 1, 1} : motion::Step{0, 3, 1.5}};
        setTitle(dash ? "WinterDashOrb" : "WinterMovePlayer");
        auto surface = CCLayerColor::create({23, 33, 49, 255}, width, height);
        auto clip = CCClippingNode::create(CCLayerColor::create({255, 255, 255, 255}, width, height));
        clip->setPosition({12, 104});
        m_mainLayer->addChild(clip);
        canvas = surface;
        clip->addChild(canvas);
        ink = CCDrawNode::create();
        canvas->addChild(ink);
        auto art = ed->m_editorUI->spriteFromObjectString(object->getSaveString(ed), true, false, 1, nullptr,
                                                          nullptr, nullptr);
        if (art && art->getContentWidth() > 0 && art->getContentHeight() > 0) {
            art->setScale(16.f / std::max(art->getContentWidth(), art->getContentHeight()));
            art->setAnchorPoint({.5f, .5f});
            cursor = art;
        } else {
            auto dot = CCDrawNode::create();
            dot->drawDot({}, 5, {1, 1, 1, 1});
            cursor = dot;
        }
        canvas->addChild(cursor, 1);
        xField = input("X blocks", "", 305, 191);
        yField = input("Y blocks", "", 305, 146);
        seconds = input("Seconds", "", 305, 101);
        durationLabel = label("Duration", 44, 84, .34f);
        slider = Slider::create(this, menu_selector(RouteEditor::slide), .65f);
        slider->setLiveDragging(true);
        slider->setPosition({163, 84});
        m_mainLayer->addChild(slider, 4);
        keyLabel = button("Key", 86, 49, 59, menu_selector(RouteEditor::cycle));
        button("+ Key", 63, 129, 59, menu_selector(RouteEditor::append));
        button("- Key", 63, 196, 59, menu_selector(RouteEditor::remove));
        modeLabel =
            button(dash ? "Keyframes" : "Flip Y", 102, 296, 59, menu_selector(RouteEditor::changeMode));
        status = label("", 178, 37, .34f);
        if (dash)
            curveLabel = button("Curved: Off", 108, 65, 16, menu_selector(RouteEditor::toggleCurve));
        playLabel = button("Play", 95, dash ? 178 : 125, 16, menu_selector(RouteEditor::play));
        button("Apply", 95, dash ? 287 : 231, 16, menu_selector(RouteEditor::apply));
        for (auto field : {xField, yField, seconds}) {
            field->setCallback([this](std::string const&) {
                stop();
                if (read()) {
                    fit();
                    drawRoute();
                    hint();
                }
            });
        }
        refresh();
        hint();
        return true;
    }
};
} // namespace wintertools
