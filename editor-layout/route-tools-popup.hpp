#pragma once
#include "movement-popup.hpp"
#include "route-edit.hpp"
#include <Geode/utils/cocos.hpp>
#include <array>
#include <functional>
#include <type_traits>

namespace wintertools {
struct RouteOptions {
    static constexpr std::array grid{.1, .5, 1., .25, .05};
    static constexpr std::array speeds{1., .5, .25, 2.};
    size_t snap = 0, speed = 0;
    int slot = 1, liftSpeed = 1;
    bool loop = false, normalSpeed = false;
};

class RouteToolsPopup : public MovementPopup {
    motion::Draft& route;
    motion::History& history;
    RouteOptions& options;
    bool dash, replacing = false;
    std::function<void()> done;
    ButtonSprite *snapLabel, *slotLabel, *speedLabel, *loopLabel, *saveLabel;

    RouteToolsPopup(motion::Draft& r, motion::History& h, RouteOptions& o, bool d,
                    std::function<void()> close)
        : route(r), history(h), options(o), dash(d), done(std::move(close)) {}
    std::string slotKey() const { return fmt::format("route-slot-{}", options.slot); }
    std::string saved() const { return Mod::get()->getSavedValue<std::string>(slotKey(), ""); }
    void labels() {
        snapLabel->setString(fmt::format("Snap {:g}", options.grid[options.snap]).c_str());
        slotLabel->setString(
            fmt::format("Slot {}: {}", options.slot, saved().empty() ? "Empty" : "Saved").c_str());
        speedLabel->setString((dash ? fmt::format("Speed {:g}x", options.speeds[options.speed])
                                    : fmt::format("Lift {}x", options.liftSpeed)).c_str());
        loopLabel->setString(options.loop ? "Loop: On" : "Loop: Off");
        saveLabel->setString(replacing ? "Replace?" : "Save");
    }
    template <class Fn>
    ButtonSprite* action(char const* title, int column, float y, Fn run, bool save = false) {
        auto sprite = ButtonSprite::create(title, 120, 0, .44f, true);
        auto item = CCMenuItemExt::createSpriteExtra(sprite, [this, run, save](auto*) {
            if (!save)
                replacing = false;
            run();
        });
        item->setScale(.8f);
        item->setPosition({57.f + 114 * column, y});
        m_buttonMenu->addChild(item);
        return sprite;
    }
    template <class Fn> void edit(Fn change, char const* success) {
        auto before = route;
        if constexpr (std::is_void_v<std::invoke_result_t<Fn>>) {
            change();
        } else if (auto error = change()) {
            message(error);
            labels();
            return;
        }
        history.record(std::move(before), route);
        leave(success);
    }
    void leave(char const* result) {
        // Finish refreshing the parent before removing this popup.
        done();
        if (result)
            Notification::create(result, NotificationIcon::Success)->show();
        Popup::onClose(nullptr);
    }
    void onClose(CCObject*) override { leave(nullptr); }
    void save() {
        if (!saved().empty() && !replacing) {
            replacing = true;
            message(fmt::format("Replace the route in slot {}?", options.slot));
        } else {
            Mod::get()->setSavedValue(slotKey(), motion::encode(route));
            replacing = false;
            message(fmt::format("Saved {} keys to slot {}.", route.steps.size(), options.slot));
        }
        labels();
    }
    void load() {
        auto data = saved();
        auto draft = motion::decode(data, dash);
        if (!draft) {
            labels();
            message(data.empty() ? "This slot is empty." : "Could not read this route.");
            return;
        }
        edit([&] { route = std::move(*draft); }, "Route loaded");
    }
    bool setup() {
        if (!Popup::init(342, 258, "GJ_square05.png"))
            return false;
        setTitle("Route tools");
        status = label("", 171, 16, .33f);
        action("Split key", 0, 211, [this] {
            edit([&] { return motion::splitKey(route, dash ? .05 : .1, options.normalSpeed); }, "Key split");
        });
        action("Add pause", 1, 211,
               [this] { edit([&] { return motion::insertHold(route); }, "Pause inserted"); });
        snapLabel = action("Snap", 2, 211, [this] {
            options.snap = (options.snap + 1) % options.grid.size();
            labels();
            message("Grid step for dragging and placing keys.");
        });
        for (int axis = 0; axis < 2; ++axis)
            action(axis == 0 ? "Mirror X" : "Mirror Y", axis, 181, [this, axis] {
                edit(
                    [&] {
                        for (auto& s : route.steps) {
                            if (axis == 0)
                                s.dx = -s.dx;
                            else
                                s.dy = -s.dy;
                        }
                    },
                    "Route mirrored");
            });
        action("Reverse", 2, 181,
               [this] { edit([&] { motion::reversePath(route); }, "Direction reversed"); });
        action("Undo", 0, 151, [this] {
            if (history.undo(route))
                leave("Undone");
            else {
                labels();
                message("Nothing to undo.");
            }
        });
        action("Redo", 1, 151, [this] {
            if (history.redo(route))
                leave("Redone");
            else {
                labels();
                message("Nothing to redo.");
            }
        });
        action("Round trip", 2, 151, [this] {
            edit([&] { return motion::roundTrip(route, options.normalSpeed); }, "Return path added");
        });

        label("Route presets", 171, 128, .35f);
        constexpr std::array names{"Arch", "Zigzag", "Elevator"};
        for (int i = 0; i < 3; ++i)
            action(names[i], i, 109, [this, i] {
                edit([&] { motion::usePreset(route, static_cast<motion::Preset>(i)); }, "Preset loaded");
            });
        slotLabel = action("Slot", 0, 78, [this] {
            options.slot = options.slot % 3 + 1;
            labels();
            message("Save or load a route in this slot.");
        });
        saveLabel = action("Save", 1, 78, [this] { save(); }, true);
        action("Load", 2, 78, [this] { load(); });

        speedLabel = action("Speed", 0, 44, [this] {
            if (dash) {
                options.speed = (options.speed + 1) % options.speeds.size();
                message("Preview speed changed.");
            } else {
                options.liftSpeed = options.liftSpeed % 4 + 1;
                Mod::get()->setSettingValue("lift-speed", options.liftSpeed);
                message("Lift speed for preview and gameplay.");
            }
            labels();
        });
        loopLabel = action("Loop", 1, 44, [this] {
            options.loop = !options.loop;
            Mod::get()->setSavedValue("preview-loop", options.loop);
            labels();
            message(options.loop ? "Preview repeats at the end." : "Preview stops at the end.");
        });
        action("Done", 2, 44, [this] { leave(nullptr); });
        labels();
        message(fmt::format("Editing key {} of {}.", route.key + 1, route.steps.size()));
        return true;
    }

  public:
    static void open(motion::Draft& r, motion::History& h, RouteOptions& o, bool dash,
                     std::function<void()> done) {
        auto popup = new RouteToolsPopup(r, h, o, dash, std::move(done));
        if (!popup->setup()) {
            delete popup;
            return;
        }
        popup->autorelease();
        popup->show();
    }
};
} // namespace wintertools
