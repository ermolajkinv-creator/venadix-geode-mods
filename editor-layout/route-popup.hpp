#pragma once
#include "route-tools-popup.hpp"
#include "stroke-route.hpp"

namespace wintertools {
class RouteEditor : public MovementPopup {
  protected:
    motion::Draft route;
    double normalPace = 0;

  private:
    static constexpr float width = 245, height = 108;
    motion::History history;
    RouteOptions options;
    motion::Timeline timeline;
    double minSeconds = .05, time = 0;
    int finger = -1;
    bool playing = false, dash = false;
    float zoom = 1;
    CCPoint origin{}, grab{};
    CCNode* canvas = nullptr;
    CCDrawNode* ink = nullptr;
    CCNode* cursor = nullptr;
    TextInput *xField, *yField, *seconds;
    Slider *slider, *seekSlider;
    CCLabelBMFont *durationLabel, *clockLabel;
    int lastTick = -1;
    ButtonSprite *keyLabel, *playLabel, *modeLabel;
    bool drawing = false;
    ButtonSprite* drawLabel = nullptr;
    std::vector<motion::Point> stroke;
    ButtonSprite* curveLabel = nullptr;

    virtual void insert() = 0;
    CCPoint screen(motion::Point p) const { return origin + CCPoint{float(p.x) * zoom, float(p.y) * zoom}; }
    void fit() {
        double left = 0, right = 0, bottom = 0, top = 0;
        motion::visitPath(route.steps, !route.keyframes, [&](motion::Point p) {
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
        motion::visitPath(route.steps, !route.keyframes, [&](motion::Point end) {
            if (end.x != p.x || end.y != p.y)
                ink->drawSegment(screen(p), screen(end), .85f, {.40f, .79f, .92f, .9f});
            p = end;
        });
        p = {};
        ink->drawDot(origin, 3.5f, {.56f, 1, .68f, 1});
        for (auto s : route.steps) {
            p.x += s.dx;
            p.y += s.dy;
            ink->drawDot(screen(p), 2.6f, {.72f, .89f, 1, 1});
        }
        auto selected = screen(motion::endpoint(route.steps, route.key + 1));
        ink->drawDot(selected, 4.f, {1, .77f, .29f, 1});
        cursor->setPosition(selected);
    }
    bool editsTravelTime() const {
        return route.keyframes && (route.steps[route.key].dx != 0 || route.steps[route.key].dy != 0);
    }
    double& editedSeconds() {
        return normalPace == 0 && editsTravelTime() ? route.travelSeconds : route.steps[route.key].seconds;
    }
    double autoDuration() const {
        if (normalPace <= 0)
            return 0;
        return motion::arcLength(motion::segment(route.steps, route.key, !route.keyframes)) / normalPace;
    }
    void syncDuration(bool writeField) {
        if (normalPace > 0) {
            auto duration = autoDuration();
            seconds->setEnabled(duration == 0);
            slider->setVisible(duration == 0);
            if (duration > 0) {
                slider->disableSlider();
                durationLabel->setString("Orb speed");
                seconds->setString(fmt::format("{:.3f}", duration));
                return;
            }
            slider->enableSlider();
        }
        double duration = editedSeconds();
        durationLabel->setString(normalPace > 0    ? "Pause"
                                 : route.keyframes ? (editsTravelTime() ? "Dist" : "Pause")
                                                   : "Duration");
        if (writeField)
            seconds->setString(fmt::format("{:g}", duration));
        slider->setValue(float(std::log(duration / minSeconds) / std::log(60. / minSeconds)));
    }
    void showTime(bool moveCursor) {
        if (moveCursor)
            cursor->setPosition(screen(timeline.position(time, !route.keyframes)));
        seekSlider->setValue(timeline.total > 0 ? float(time / timeline.total) : 0.f);
        int tick = int(std::round(time * 100));
        if (tick != lastTick) {
            clockLabel->setString(fmt::format("{:.2f} / {:.2f} s", time, timeline.total).c_str());
            clockLabel->limitLabelWidth(95, .32f, .21f);
            lastTick = tick;
        }
    }
    void resetPreview() {
        timeline.rebuild(route, normalPace, options.liftSpeed);
        time = 0;
        lastTick = -1;
        showTime(false);
    }
    void refresh(bool frame = true) {
        auto s = route.steps[route.key];
        xField->setString(fmt::format("{:g}", s.dx));
        yField->setString(fmt::format("{:g}", s.dy));
        syncDuration(true);
        modeLabel->setString(dash ? (route.keyframes ? "Keyframes" : "Moves") : "Flip Y");
        keyLabel->setString(fmt::format("Key {}/{}", route.key + 1, route.steps.size()).c_str());
        if (curveLabel) {
            curveLabel->getParent()->setVisible(route.keyframes);
            curveLabel->setString(s.curved ? "Curved: On" : "Curved: Off");
        }
        if (frame)
            fit();
        drawRoute();
        resetPreview();
    }
    bool read(void const* merge = nullptr) {
        auto x = number(xField), y = number(yField), t = number(seconds);
        if (!x || !y || std::abs(*x) > 100 || std::abs(*y) > 100) {
            message("Use -100 to 100 blocks per axis.");
            return false;
        }
        bool wasAuto = autoDuration() > 0;
        if (!wasAuto && (!t || *t < minSeconds || *t > 60)) {
            message(fmt::format("Use {} to 60 seconds.", minSeconds));
            return false;
        }
        auto before = route;
        bool wasTravel = editsTravelTime();
        auto& active = route.steps[route.key];
        // Rounded display text can stand for a much more precise split point.
        auto assign = [](double& target, double value, TextInput* field) {
            if (field->getString() != fmt::format("{:g}", target))
                target = value;
        };
        if (!wasAuto)
            assign(editedSeconds(), *t, seconds);
        assign(active.dx, *x, xField);
        assign(active.dy, *y, yField);
        if (before != route) {
            history.record(std::move(before), route, merge);
            resetPreview();
        }
        syncDuration(wasTravel != editsTravelTime() || wasAuto != (autoDuration() > 0));
        return true;
    }
    void stop() {
        if (playing) {
            playing = false;
            unscheduleUpdate();
            playLabel->setString("Play");
        }
    }
    void toggleDraw(CCObject*) {
        if (finger != -1) return;
        stop();
        if (!read()) return;
        drawing = !drawing;
        drawLabel->setString(drawing ? "Cancel" : "Draw");
        hint();
    }
    void strokePoint(CCPoint p, bool last = false) {
        motion::Point next{std::clamp(p.x, 0.f, width), std::clamp(p.y, 0.f, height)};
        auto prev = stroke.back();
        if (std::hypot(next.x-prev.x, next.y-prev.y) < (last ? .01 : 1.5)) return;
        if (stroke.size() == 2048) {
            for (size_t i = 1; i < 1024; ++i) stroke[i] = stroke[2*i];
            stroke.resize(1024);
        }
        stroke.push_back(next);
        ink->drawSegment({float(prev.x), float(prev.y)}, {float(next.x), float(next.y)}, 1.2f, {.5f,1.f,.85f,1});
    }
    void hint() {
        if (drawing) { message("Draw the flight path in one stroke."); return; }
        if (normalPace > 0)
            message(autoDuration() > 0 ? "Travel at normal dash speed."
                                       : "Pause: seconds to hold this position.");
        else if (editsTravelTime())
            message("Dist: seconds for the whole moving path.");
        else if (route.keyframes)
            message("Pause: seconds to hold this position.");
        else
            message("Drag a key. Tap the grid to place it.");
    }
    void selectKey(bool forward) {
        stop();
        if (!read())
            return;
        history.finishInput();
        route.key = (route.key + (forward ? 1 : route.steps.size() - 1)) % route.steps.size();
        refresh();
        hint();
    }
    void cycle(CCObject*) { selectKey(true); }
    void previous(CCObject*) { selectKey(false); }
    void append(CCObject*) {
        stop();
        if (!read())
            return;
        if (route.steps.size() == motion::maxKeys) {
            message("Maximum 32 keys.");
            return;
        }
        auto before = route;
        route.steps.push_back(route.steps.back());
        route.key = route.steps.size() - 1;
        history.record(std::move(before), route);
        refresh();
        hint();
    }
    void remove(CCObject*) {
        stop();
        if (!read())
            return;
        auto before = route;
        if (!motion::eraseKey(route.steps, route.key)) {
            message(route.steps.size() == 1 ? "Keep at least one key."
                                            : "The joined move exceeds 100 blocks.");
            return;
        }
        route.key = std::min(route.key, route.steps.size() - 1);
        history.record(std::move(before), route);
        refresh();
        hint();
    }
    void changeMode(CCObject*) {
        stop();
        if (!read())
            return;
        auto before = route;
        if (dash) {
            route.keyframes = !route.keyframes;
        } else {
            route.steps[route.key].dy *= -1;
        }
        history.record(std::move(before), route);
        refresh();
        hint();
    }
    void toggleCurve(CCObject*) {
        if (!route.keyframes)
            return;
        stop();
        if (!read())
            return;
        auto before = route;
        route.steps[route.key].curved = !route.steps[route.key].curved;
        history.record(std::move(before), route);
        refresh();
        if (route.steps[route.key].curved && route.steps.size() == 1)
            message("Add a key off the line to bend the path.");
        else
            hint();
    }
    void slide(CCObject*) {
        stop();
        if (autoDuration() > 0)
            return;
        double t = minSeconds * std::pow(60. / minSeconds, slider->getValue());
        seconds->setString(fmt::format("{:g}", std::clamp(std::round(t * 100) / 100., minSeconds, 60.)));
        if (read(slider)) {
            fit();
            drawRoute();
            hint();
        }
    }
    void tools(CCObject*) {
        stop();
        if (!read())
            return;
        history.finishInput();
        for (auto field : {xField, yField, seconds})
            field->unfocus();
        auto closed = [self = Ref(this), before = route, speed = options.liftSpeed]() {
            if (self->route != before || self->options.liftSpeed != speed)
                self->refresh();
            self->hint();
        };
        RouteToolsPopup::open(route, history, options, dash, std::move(closed));
    }
    void undo(CCObject*) {
        stop();
        if (history.undo(route)) {
            refresh();
            message("Undone. Open Tools for Redo.");
        } else {
            refresh();
            message("Nothing to undo.");
        }
    }
    void rewind(CCObject*) {
        stop();
        time = 0;
        showTime(true);
        hint();
    }
    void seek(CCObject*) {
        double fraction = seekSlider->getValue();
        stop();
        if (!read()) {
            showTime(false);
            return;
        }
        time = std::clamp(fraction, 0., 1.) * timeline.total;
        showTime(true);
        hint();
    }
    void play(CCObject*) {
        if (playing) {
            stop();
            message("Preview paused.");
            return;
        }
        if (!read())
            return;
        history.finishInput();
        if (time >= timeline.total)
            time = 0;
        showTime(true);
        playing = true;
        playLabel->setString("Pause");
        scheduleUpdate();
        message(
            fmt::format("Preview at {:g}x{}", dash ? options.speeds[options.speed] : double(options.liftSpeed),
                        options.loop ? " (loop)" : ""));
    }
    void update(float dt) override {
        time = timeline.advance(time, double(dt) * options.speeds[options.speed], options.loop);
        showTime(true);
        if (!options.loop && time >= timeline.total) {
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
            double grid = options.grid[options.snap];
            return std::round((std::clamp(value, 4.f, max - 4) - centre) / (zoom * grid)) * grid;
        };
        auto before = route;
        motion::moveKey(route.steps, route.key, {axis(p.x, origin.x, width), axis(p.y, origin.y, height)});
        history.record(std::move(before), route, canvas);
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
        history.finishInput();
        finger = t->getID();
        if (drawing) {
            stroke = {{p.x,p.y}};
            ink->clear();
            ink->drawDot(p, 2.5f, {.56f,1,.68f,1});
            cursor->setVisible(false);
            return true;
        }
        // Prefer the active key when handles overlap (a pause).
        auto active = screen(motion::endpoint(route.steps, route.key + 1));
        float distance = active.getDistance(p);
        size_t nearest = route.key;
        motion::Point end{};
        for (size_t i = 0; i < route.steps.size(); ++i) {
            end.x += route.steps[i].dx;
            end.y += route.steps[i].dy;
            float d = screen(end).getDistance(p);
            if (d < distance) {
                distance = d;
                nearest = i;
            }
        }
        if (distance <= 12) {
            route.key = nearest;
            grab = screen(motion::endpoint(route.steps, route.key + 1)) - p;
            refresh(false);
        } else {
            grab = CCPoint{};
            moveFinger(p);
        }
        hint();
        return true;
    }
    void ccTouchMoved(CCTouch* t, CCEvent* e) override {
        if (t->getID() == finger) {
            auto local = canvas->convertToNodeSpace(t->getLocation());
            if (drawing) strokePoint(local); else moveFinger(local);
        }
        else
            Popup::ccTouchMoved(t, e);
    }
    void ccTouchEnded(CCTouch* t, CCEvent* e) override {
        if (t->getID() == finger) {
            if (drawing) {
                strokePoint(canvas->convertToNodeSpace(t->getLocation()), true);
                auto keys = motion::strokeKeys(stroke, 17.);
                if (!keys.empty()) {
                    auto before = route;
                    route.steps = std::move(keys);
                    route.key = 0;
                    route.keyframes = true;
                    history.record(std::move(before), route);
                    drawing = false;
                    drawLabel->setString("Draw");
                }
                stroke.clear();
                cursor->setVisible(true);
                hint();
            }
            finger = -1;
            history.finishInput();
            refresh();
        } else
            Popup::ccTouchEnded(t, e);
    }
    void ccTouchCancelled(CCTouch* t, CCEvent* e) override {
        if (t->getID() == finger) {
            stroke.clear();
            cursor->setVisible(true);
            finger = -1;
            history.finishInput();
            refresh();
        } else
            Popup::ccTouchCancelled(t, e);
    }
    void onExit() override {
        stop();
        Popup::onExit();
    }

  protected:
    bool initRoute(LevelEditorLayer* ed, GameObject* object, bool isDash, double pace = 0, int liftSpeed = 1) {
        if (!Popup::init(356, 266, "GJ_square05.png"))
            return false;
        editor = ed;
        normalPace = pace;
        options.normalSpeed = pace > 0;
        options.loop = Mod::get()->getSavedValue<bool>("preview-loop", false);
        options.liftSpeed = liftSpeed;
        picked->addObject(object);
        dash = route.keyframes = isDash;
        minSeconds = dash ? .05 : .1;
        route.steps = {dash ? motion::Step{2, 1, 1} : motion::Step{0, 3, 1.5}};
        setTitle(dash ? "WinterDashOrb" : "WinterMovePlayer");
        if (dash) drawLabel = button("Draw", 57, 57, 245, menu_selector(RouteEditor::toggleDraw));
        button("Tools", 83, 310, 245, menu_selector(RouteEditor::tools));
        auto surface = CCLayerColor::create({23, 33, 49, 255}, width, height);
        auto clip = CCClippingNode::create(CCLayerColor::create({255, 255, 255, 255}, width, height));
        clip->setPosition({12, 123});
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
        xField = input("X blocks", "", 305, 203);
        yField = input("Y blocks", "", 305, 162);
        seconds = input(dash ? "Seconds" : "Base seconds", "", 305, 121);
        durationLabel = label("Duration", 44, 103, .34f);
        slider = Slider::create(this, menu_selector(RouteEditor::slide), .65f);
        slider->setLiveDragging(true);
        slider->setPosition({163, 103});
        m_mainLayer->addChild(slider, 4);
        label("Seek", 43, 78, .34f);
        seekSlider = Slider::create(this, menu_selector(RouteEditor::seek), .76f);
        seekSlider->setLiveDragging(true);
        seekSlider->setPosition({155, 78});
        m_mainLayer->addChild(seekSlider, 4);
        clockLabel = label("", 295, 78, .32f);
        button("<", 30, 22, 55, menu_selector(RouteEditor::previous));
        keyLabel = button("Key", 82, 77, 55, menu_selector(RouteEditor::cycle));
        button("+ Key", 58, 145, 55, menu_selector(RouteEditor::append));
        button("- Key", 58, 203, 55, menu_selector(RouteEditor::remove));
        modeLabel =
            button(dash ? "Keyframes" : "Flip Y", 102, 294, 55, menu_selector(RouteEditor::changeMode));
        status = label("", 178, 34, .34f);
        if (dash)
            curveLabel = button("Curved: Off", 92, 49, 15, menu_selector(RouteEditor::toggleCurve));
        button("Start", 61, dash ? 123 : 53, 15, menu_selector(RouteEditor::rewind));
        playLabel = button("Play", 69, dash ? 184 : 133, 15, menu_selector(RouteEditor::play));
        button("Undo", 58, dash ? 244 : 213, 15, menu_selector(RouteEditor::undo));
        button("Apply", 74, 315, 15, menu_selector(RouteEditor::apply));
        for (auto field : {xField, yField, seconds}) {
            field->setCallback([this, field](std::string const&) {
                stop();
                if (read(field)) {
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
