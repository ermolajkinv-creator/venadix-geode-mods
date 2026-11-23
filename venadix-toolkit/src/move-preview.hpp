#pragma once

#include "motion-timeline.hpp"
#include <Geode/Geode.hpp>
#include <Geode/ui/Popup.hpp>
#include <limits>
#include <set>

namespace move_preview {
    using namespace geode::prelude;
    using Groups = std::vector<int>;

    inline CCPoint asCC(motion::Point p) { return {float(p.x), float(p.y)}; }

    inline bool addTrigger(motion::Events& events, EffectGameObject* move, LevelEditorLayer* editor, bool isolated) {
        if ((!isolated && (move->m_isSpawnTriggered || move->m_isTouchTriggered)) || move->m_useMoveTarget ||
            move->m_isDynamicMode || move->m_lockToCameraX || move->m_lockToCameraY ||
            move->m_lockToPlayerY || move->m_targetModCenterID || move->m_directionModeDistance) return false;

        if (isolated && move->m_lockToPlayerX) return false;
        double start = isolated ? 0. : editor->timeForPos(move->getPosition(), move->m_ordValue, move->m_channelValue, false, move->m_uniqueID);
        auto delta = move->m_moveOffset; // The editor stores the displacement in world units.
        double duration = move->m_duration;
        bool follow = move->m_lockToPlayerX;
        if (!std::isfinite(start) || start < 0 || !std::isfinite(duration) || duration < 0 ||
            !std::isfinite(delta.x) || !std::isfinite(delta.y) ||
            !std::isfinite(move->m_easingRate) || !std::isfinite(move->m_moveModX)) return false;
        int easing = int(move->m_easingType);
        int steps = easing ? 64 : 1;
        double playerX = 0;
        if (follow) {
            playerX = editor->posForTime(start).x;
            steps = std::max(steps, int(std::clamp(std::ceil(duration * 12.), 1., 256.)));
        }
        motion::addMove(events, start, duration, steps, [&](double u) -> motion::Point {
            double weight = u == 1. || !easing ? u : GameToolbox::getEasedValue(u, easing, move->m_easingRate);
            if (!std::isfinite(weight)) weight = u;
            double x = follow ? (editor->posForTime(start + u * duration).x - playerX) * move->m_moveModX
                              : delta.x * weight;
            return {x, delta.y * weight};
        });
        return true;
    }

    struct MovingSet {
        motion::Track track;
        CCNode* ghosts;
    };

    class Preview final : public Popup {
        Ref<LevelEditorLayer> editor;
        Ref<CCNode> overlay;
        CCDrawNode* paths = nullptr;
        std::vector<MovingSet> sets;
        Slider* slider = nullptr;
        CCLabelBMFont* clock = nullptr;
        ButtonSprite* playButton = nullptr;
        ButtonSprite* pathButton = nullptr;
        CCPoint originalCamera;
        double first = 0, last = 0, time = 0;
        bool playing = false;
        int panFinger = -1;

        void panTo(CCPoint position) {
            editor->m_objectLayer->setPosition(position);
            editor->m_editorUI->constrainGameLayerPosition();
            editor->m_editorUI->updateSlider();
        }

        void drawPath(CCPoint origin, motion::Track const& track, float zoom) {
            ccColor4F const line{.16f,.88f,1.f,.85f};
            float radius = .85f / zoom;
            // Collapse consecutive straight segments so a long eased Move gets a single arrow.
            std::vector<CCPoint> points{origin};
            auto append = [&](motion::Point offset) {
                CCPoint point = origin + asCC(offset);
                auto prev = points.back();
                if (ccpDistance(prev, point) < .01f) return;
                if (points.size() >= 2) {
                    auto a = prev - points[points.size()-2], b = point - prev;
                    if (ccpDot(a,b) > 0 && std::abs(ccpCross(a,b)) < .001f * a.getLength() * b.getLength()) {
                        points.back() = point;
                        return;
                    }
                }
                points.push_back(point);
            };
            for (auto const& key : track) { append(key.before); append(key.after); }
            paths->drawDot(origin, 2.f / zoom, line);
            float sinceArrow = 0;
            for (size_t i = 1; i < points.size(); ++i) {
                auto a = points[i-1], b = points[i];
                float length = ccpDistance(a, b);
                paths->drawSegment(a, b, radius, line);
                sinceArrow += length;
                if (sinceArrow * zoom < 25.f && i + 1 < points.size()) continue;
                auto dir = (b - a) / length;
                float size = std::min(6.f / zoom, sinceArrow * .5f);
                auto normal = CCPoint{-dir.y,dir.x} * (size * .62f);
                paths->drawSegment(b, b - dir * size + normal, radius, line);
                paths->drawSegment(b, b - dir * size - normal, radius, line);
                sinceArrow = 0;
            }
        }

        void addGhost(GameObject* object, CCNode* group, CCDrawNode* outlines, bool textured, float zoom) {
            auto box = editor->getObjectRect(object, false, false);
            auto p = object->getPosition();
            if (box.size.width <= 0 || box.size.height <= 0) box = {p.x-3,p.y-3,6,6};
            CCPoint corners[] = {{box.getMinX(),box.getMinY()}, {box.getMaxX(),box.getMinY()},
                {box.getMaxX(),box.getMaxY()}, {box.getMinX(),box.getMaxY()}};
            outlines->drawPolygon(corners, 4, {.18f,1.f,.70f,.12f}, .55f / zoom, {.4f,1.f,.75f,.8f});
            if (!textured || !object->getTexture() || !object->getTextureRect().size.width) return;
            auto* ghost = CCSprite::createWithSpriteFrame(object->displayFrame());
            if (!ghost) return;
            ghost->setAnchorPoint(object->getAnchorPoint());
            ghost->setPosition(p);
            ghost->setScaleX(object->getScaleX());
            ghost->setScaleY(object->getScaleY());
            ghost->setRotationX(object->getRotationX());
            ghost->setRotationY(object->getRotationY());
            ghost->setFlipX(object->isFlipX());
            ghost->setFlipY(object->isFlipY());
            ghost->setColor({160,255,208});
            ghost->setOpacity(180);
            group->addChild(ghost);
        }

        std::string collect(std::string& info) {
            auto* all = editor->getAllObjects();
            auto* selection = editor->m_editorUI->getSelectedObjects();
            bool selected = selection && selection->count();
            std::set<GameObject*> chosen;
            std::set<int> chosenGroups;
            if (selected) for (auto* object : CCArrayExt<GameObject*>(selection)) {
                if (object->m_objectID == 901) chosenGroups.insert(static_cast<EffectGameObject*>(object)->m_targetGroupID);
                else chosen.insert(object);
            }
            EffectGameObject* isolated = nullptr;
            bool platformer = editor->m_levelSettings->m_platformerMode;
            if (selected && selection->count() == 1 && !chosenGroups.empty()) {
                auto* move = static_cast<EffectGameObject*>(selection->objectAtIndex(0));
                if (platformer || move->m_isSpawnTriggered || move->m_isTouchTriggered) isolated = move;
            }
            if (platformer && !isolated) return "Select one Move trigger to preview it from 0 s in platformer mode.";

            std::map<int, std::vector<EffectGameObject*>> triggers;
            for (auto* object : CCArrayExt<GameObject*>(all)) {
                if (object->m_objectID == 901 && (!isolated || object == isolated)) {
                    auto* move = static_cast<EffectGameObject*>(object);
                    if (move->m_targetGroupID > 0) triggers[move->m_targetGroupID].push_back(move);
                }
            }
            auto* world = editor->m_objectLayer;
            auto win = CCDirector::get()->getWinSize();
            auto low = world->convertToNodeSpace({0,0}), high = world->convertToNodeSpace({win.width,win.height});
            CCRect visible{low.x,low.y,high.x-low.x,high.y-low.y};
            CCPoint center = (low + high) * .5f;
            std::map<Groups, std::vector<GameObject*>> members;
            std::set<int> needed;
            size_t count = 0;
            for (auto* object : CCArrayExt<GameObject*>(all)) {
                if (!object->m_groups || object->m_groupCount <= 0 || object->m_isTrigger) continue;
                if (!selected && !visible.containsPoint(object->getPosition())) continue;
                bool include = !selected || chosen.contains(object);
                Groups groups;
                for (int i = 0; i < std::min<int>(object->m_groupCount, object->m_groups->size()); ++i) {
                    int id = (*object->m_groups)[i];
                    if (triggers.contains(id)) groups.push_back(id);
                    if (chosenGroups.contains(id)) include = true;
                }
                if (!include || groups.empty()) continue;
                std::sort(groups.begin(), groups.end());
                groups.erase(std::unique(groups.begin(), groups.end()), groups.end());
                needed.insert(groups.begin(), groups.end());
                members[groups].push_back(object);
                ++count;
            }
            if (members.empty()) return "Select a moved object or a Move trigger with a target group.";
            std::map<int, motion::Events> events;
            int skipped = 0;
            for (int id : needed)
                for (auto* move : triggers[id])
                    if (!addTrigger(events[id], move, editor, isolated != nullptr)) ++skipped;

            first = std::numeric_limits<double>::infinity();
            float zoom = std::max(.01f, world->getScale());
            float nearest = std::numeric_limits<float>::infinity();
            CCPoint focus{};
            size_t shown = 0;
            for (auto const& [groups, objects] : members) {
                motion::Events combined;
                for (int id : groups) motion::merge(combined, events[id]);
                auto track = motion::build(combined);
                if (track.empty()) continue;
                auto* ghosts = CCNode::create();
                overlay->addChild(ghosts, 1);
                auto* outlines = CCDrawNode::create();
                ghosts->addChild(outlines, 1);
                CCPoint anchor = objects.front()->getPosition();
                for (auto* object : objects) {
                    auto p = object->getPosition();
                    if (ccpDistance(p, center) < ccpDistance(anchor, center)) anchor = p;
                    addGhost(object, ghosts, outlines, count <= 256, zoom);
                }
                shown += objects.size();
                if (ccpDistance(anchor, center) < nearest) { nearest = ccpDistance(anchor, center); focus = anchor; }
                drawPath(anchor, track, zoom);
                first = std::min(first, track.front().time);
                last = std::max(last, track.back().time);
                sets.push_back({std::move(track), ghosts});
            }
            if (sets.empty()) return "These Moves need a playtest. Preview supports timed XY moves and Player X lock.";
            if (!visible.containsPoint(focus)) panTo(originalCamera + (center - focus) * zoom);
            first = std::max(0., first - .25);
            last += .25;
            info = isolated ? fmt::format("Single Move  /  {} objects", shown) : fmt::format("{} objects", shown);
            if (skipped) info += fmt::format("  /  {} Moves need playtest", skipped);
            return {};
        }

        void display(double value) {
            time = std::clamp(value, first, last);
            for (auto const& set : sets) set.ghosts->setPosition(asCC(motion::at(set.track, time)));
            slider->setValue((time - first) / (last - first));
            clock->setString(fmt::format("{:.2f} s", time).c_str());
        }
        void setPlaying(bool on) { playing = on; playButton->setString(on ? "Pause" : "Play"); }
        void onSlide(CCObject* sender) {
            double fraction = static_cast<SliderThumb*>(sender)->getValue();
            setPlaying(false);
            display(first + fraction * (last - first));
        }
        void onPlay(CCObject*) {
            if (!playing && time >= last) display(first);
            setPlaying(!playing);
        }
        void onPaths(CCObject*) {
            paths->setVisible(!paths->isVisible());
            pathButton->setString(paths->isVisible() ? "Paths ON" : "Paths OFF");
        }

        ButtonSprite* button(char const* title, char const* id, float x, SEL_MenuHandler action) {
            auto* sprite = ButtonSprite::create(title, 68, 0, .49f, true);
            auto* item = CCMenuItemSpriteExtra::create(sprite, this, action);
            item->setID(id);
            item->setScale(.81f);
            item->setPosition({x,21});
            m_buttonMenu->addChild(item);
            return sprite;
        }

        std::string setup(LevelEditorLayer* ed) {
            if (!ed->m_levelSettings) return "Could not read level settings.";
            if (!Popup::init(322.f, 62.f, "GJ_square05.png")) return "Could not open Move Preview.";
            m_noElasticity = true;
            setOpacity(0);
            editor = ed;
            originalCamera = ed->m_objectLayer->getPosition();
            overlay = CCNode::create();
            overlay->setID("move-preview-world"_spr);
            paths = CCDrawNode::create();
            overlay->addChild(paths);
            std::string info;
            if (auto error = collect(info); !error.empty()) return error;
            editor->m_objectLayer->addChild(overlay, 10000);
            auto win = CCDirector::get()->getWinSize();
            m_mainLayer->setPosition({win.width*.5f, win.height-40.f});
            auto* title = CCLabelBMFont::create("Move Preview", "goldFont.fnt");
            title->setPosition({63,45}); title->setScale(.5f); m_mainLayer->addChild(title);
            auto* hint = CCLabelBMFont::create(info.c_str(), "bigFont.fnt");
            hint->limitLabelWidth(136,.35f,.20f);
            hint->setPosition({183,45}); m_mainLayer->addChild(hint);
            clock = CCLabelBMFont::create("", "bigFont.fnt");
            clock->setScale(.45f); clock->setPosition({284,45}); m_mainLayer->addChild(clock);
            playButton = button("Play", "move-preview-play", 43, menu_selector(Preview::onPlay));
            pathButton = button("Paths ON", "move-preview-paths", 279, menu_selector(Preview::onPaths));
            slider = Slider::create(this, menu_selector(Preview::onSlide), .72f);
            slider->setID("move-preview-time");
            slider->setLiveDragging(true); slider->setPosition({161,21}); m_mainLayer->addChild(slider);
            display(first);
            scheduleUpdate();
            return {};
        }

        void update(float dt) override {
            if (!playing || !std::isfinite(dt) || dt <= 0) return;
            display(time + dt);
            if (time >= last) setPlaying(false);
        }
        bool ccTouchBegan(CCTouch* touch, CCEvent*) override {
            auto p = m_mainLayer->convertToNodeSpace(touch->getLocation());
            if (panFinger == -1 && !CCRect(0,0,m_size.width,m_size.height).containsPoint(p))
                panFinger = touch->getID();
            return true;
        }
        void ccTouchMoved(CCTouch* touch, CCEvent*) override {
            if (touch->getID() == panFinger) panTo(editor->m_objectLayer->getPosition() + touch->getDelta());
        }
        void ccTouchEnded(CCTouch* touch, CCEvent*) override { if (touch->getID() == panFinger) panFinger = -1; }
        void ccTouchCancelled(CCTouch* touch, CCEvent* e) override { ccTouchEnded(touch,e); }
        void onExit() override {
            if (overlay && overlay->getParent()) {
                overlay->removeFromParent();
                if (editor->isRunning()) panTo(originalCamera);
            }
            Popup::onExit();
        }

    public:
        static void open(LevelEditorLayer* editor) {
            auto* preview = new Preview;
            auto error = preview->setup(editor);
            if (!error.empty()) {
                delete preview;
                FLAlertLayer::create("Move Preview", error.c_str(), "OK")->show();
                return;
            }
            preview->autorelease();
            preview->show();
        }
    };
}
