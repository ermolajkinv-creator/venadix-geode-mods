#pragma once
#include "beat-route.hpp"
#include "../../winter-worlds/editor.hpp"
#include <utility>
#include <Geode/modify/GJBaseGameLayer.hpp>

namespace winter::clicks {
using namespace geode::prelude;

inline std::string insertTake(LevelEditorLayer* ed, Take const& take, world::Options options, size_t light) {
    if (take.beats.empty()) return "No jump presses recorded.";
    if (!ed->m_editorUI || ed->m_playbackMode != PlaybackMode::Not || !ed->getAllObjects())
        return "Return to the editor to record a new take.";
    venadix::selection_edit::EditBatch batch(ed);
    batch.layer = std::max<short>(0, ed->m_currentLayer);
    if (ed->isLayerLocked(batch.layer)) return "Unlock the editor layer to record a route.";
    auto objects = ed->getAllObjects();
    auto reference = objects->count() ? static_cast<GameObject*>(objects->firstObject()) : nullptr;
    if (!reference) {
        // Even an empty editor can have an offset between world and save coordinates.
        reference = GameObject::createWithKey(1);
        if (!reference) return "Could not read the level coordinates.";
        reference->setStartPos({150,150});
        reference->setPosition({150,150});
    }
    auto shift = venadix::selection_edit::fileOffset(reference, ed);
    if (!shift) return "Could not read the level coordinates.";
    std::string records;
    size_t count = 0;
    auto put = [&](int id, Point p, float scale, int angle, std::string const& extra) {
        fmt::format_to(std::back_inserter(records), "1,{},2,{:.3f},3,{:.3f},32,{},6,{},20,{}{};",
                       id, p.x + shift->x, p.y + shift->y, scale, angle, batch.layer, extra);
        ++count;
    };
    options.seed = take.pattern();
    auto sections=terraces(take);
    auto triangle=options.bare?CCSize{}:world::artSpriteSize(693);
    if(!options.bare && (triangle.width<=0 || triangle.height<=0)) return "Missing the platform material sprite.";
    for (size_t i=0;i<take.beats.size();++i) {
        auto beat=take.beats[i];
        auto const& section=sections[i];
        beat.press.y+=section.offset;
        if(beat.obstacle) beat.obstacle->y+=section.offset;
        std::string color;
        if (!options.bare) {
            auto tile = int(std::floor((beat.press.x + shift->x) / 30.f));
            auto palette = world::palette(options, std::max(tile,0));
            auto theme = wmod::bind(styles::themeForPalette(palette,light));
            color = fmt::format(",21,1011,22,1011,41,1,42,1,43,{},44,{}", theme.accent, theme.accent);
        }
        for(auto span:section.platforms) {
            // Normal-sized tile faces at landings; using independent scale axes also
            // keeps the final partial tile flush with the recorded takeoff.
            float length=span.right-span.left;
            int tiles=int(std::ceil(length/30.f));
            float width=length/tiles;
            float depth=std::min(30.f,span.top-(take.beats[i].press.y-15.f));
            for(int j=0;j<tiles;++j) {
                float left=span.left+j*width+shift->x,top=span.top+shift->y;
                fmt::format_to(std::back_inserter(records),
                    "1,1,2,{:.3f},3,{:.3f},128,{:.4f},129,{:.4f},20,{};",
                    left+width*.5f,top-depth*.5f,width/30.f,depth/30.f,batch.layer);
                ++count;
                if(!options.bare) {
                    auto palette=world::palette(options,std::max(0,int(std::floor(left/30))));
                    auto theme=wmod::bind(styles::themeForPalette(palette,light));
                    count+=world::appendTileArt(records,theme,left,top-depth,width,depth,batch.layer,triangle,true);
                }
            }
        }
        if (beat.groundJump) {
            put(3637, {beat.press.x, beat.press.y - beat.up * 13.f}, .25f, 0, color);
            for(auto spike:section.spikes) put(8,spike,.75f,0,color);
            if (section.spikes.empty() && beat.obstacle) put(8, *beat.obstacle, .5f, beat.up == 1 ? 0 : 180, color);
        } else {
            // A toggle ring can follow the recorded path without a second jump impulse.
            int group = batch.freeGroup();
            if (!group) return "Not enough free groups for the recorded air clicks.";
            put(1594, beat.press, 1, 0, fmt::format(",11,1,36,1,56,0,51,{}", group));
            auto membership = fmt::format(",57,{}{}", group, color);
            if (beat.obstacle) put(1, *beat.obstacle, .65f, 0, membership);
            else put(1764, {beat.press.x, beat.press.y + 22.f}, .4f, 0, membership);
        }
    }
    auto error = batch.commit(records, count);
    if (error.empty()) Mod::get()->setSavedValue("world-seed", std::to_string(options.seed));
    return error;
}

class $modify(BeatRouteEditor, LevelEditorLayer) {
    struct Fields {
        bool armed = false;
        bool recording = false;
        Take take;
        world::Options options;
        size_t light = 0;
    };
    void onPlaytest() {
        auto& state = *m_fields.self();
        if (state.armed) {
            state.take = {};
            state.armed = false;
            state.recording = true;
        }
        LevelEditorLayer::onPlaytest();
    }
    void postUpdate(float dt) {
        LevelEditorLayer::postUpdate(dt);
        if (!m_fields->recording || m_playbackMode != PlaybackMode::Playing || !m_player1) return;
        if (m_player1->m_isDead) {
            if (!m_fields->take.beats.empty()) m_fields->take.finished = true;
            return;
        }
        auto p = m_player1->getPosition();
        m_fields->take.observe(m_gameState.m_levelTime, {p.x,p.y});
    }
    void onStopPlaytest() {
        auto& state = *m_fields.self();
        bool recorded = std::exchange(state.recording, false);
        auto take = std::move(state.take);
        auto options = state.options;
        auto light = state.light;
        LevelEditorLayer::onStopPlaytest();
        if (!recorded) return;
        queueInMainThread([weak=WeakRef<LevelEditorLayer>(this), take=std::move(take), options, light] {
            auto ed = weak.lock();
            if (!ed || ed.data() != LevelEditorLayer::get()) return;
            auto error = insertTake(ed.data(), take, options, light);
            auto text = error.empty() ? fmt::format("Placed {} beats. Undo removes this take.", take.beats.size()) : error;
            Notification::create(text, error.empty() ? NotificationIcon::Success : NotificationIcon::Info)->show();
        });
    }
    void input(bool down) {
        auto& state = *m_fields.self();
        if (!state.recording || m_playbackMode != PlaybackMode::Playing || !m_player1 || m_player1->m_isDead) return;
        auto p = m_player1;
        auto pos = p->getPosition();
        bool jump = (p->m_isOnGround || p->m_touchingGround) && !p->m_isSideways &&
                    !(p->m_isShip || p->m_isBird || p->m_isBall || p->m_isDart || p->m_isSpider || p->m_isSwing);
        state.take.input(down, m_gameState.m_levelTime, {pos.x,pos.y}, jump, p->m_isUpsideDown,
            !p->m_isShip && !p->m_isBird && !p->m_isBall && !p->m_isDart && !p->m_isSpider &&
            !p->m_isSwing && !p->m_isRobot && !p->m_isSideways && std::abs(p->m_vehicleSize-1.f)<.01f);
    }
    std::string arm(world::Options const& options, size_t light) {
        if (m_playbackMode != PlaybackMode::Not) return "Stop playback before recording.";
        if (isLayerLocked(std::max<short>(0, m_currentLayer))) return "Unlock the current editor layer.";
        m_fields->options = options;
        m_fields->light = light;
        m_fields->armed = !m_fields->armed;
        auto text = m_fields->armed ? "Start an editor playtest. Jump to the music, then stop." : "Beat recording cancelled.";
        Notification::create(text, NotificationIcon::Info)->show();
        return {};
    }
};

inline std::string armPlaytest(LevelEditorLayer* ed, world::Options const& options, size_t light) {
    return static_cast<BeatRouteEditor*>(ed)->arm(options,light);
}
class $modify(BeatRouteInput, GJBaseGameLayer) {
    void handleButton(bool down, int button, bool p1) {
        if (m_isEditor && p1 && button == int(PlayerButton::Jump)) {
            auto ed = LevelEditorLayer::get();
            if (ed && static_cast<GJBaseGameLayer*>(ed) == this)
                static_cast<BeatRouteEditor*>(ed)->input(down);
        }
        GJBaseGameLayer::handleButton(down, button, p1);
    }
};
}
