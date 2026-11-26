#pragma once
#include "player-path.hpp"
#include <Geode/modify/LevelEditorLayer.hpp>
#include <Geode/modify/PlayerObject.hpp>

namespace winterdash {
using namespace geode::prelude;
class $modify(RideEditor, LevelEditorLayer) {
    void onPlaytest() {
        RouteIndex::clear(this);
        LevelEditorLayer::onPlaytest();
    }
    void onStopPlaytest() {
        LevelEditorLayer::onStopPlaytest();
        RouteIndex::clear(this);
    }
};
struct PlayerRide : Ride {
    std::shared_ptr<wintertools::motion::DashDistance const> normalPath;
    wintertools::motion::DashCursor cursor;
    double lastTime = 0;
    WeakRef<DashRingObject> anchor;
    Point anchorStart{};
    bool anchorMoved = false;
};
struct SavedRide final : public CCObject {
    PlayerRide value;
};
class $modify(RoutedPlayer, PlayerObject) {
    struct Fields {
        PlayerRide ride;
    };
    static constexpr char checkpointKey[] = "venadix.winter-dash-orb/ride";
    void startDashing(DashRingObject* orb) {
        PlayerObject::startDashing(orb);
        m_fields->ride = {};
        if (!orb || !m_isDashing || !m_gameLayer || !orb->m_groupCount)
            return;
        bool linked = false;
        auto track = RouteIndex::get(m_gameLayer)->find(orb, linked);
        if (!track || track->duration <= 0)
            return;
        auto& ride = m_fields->ride;
        ride.track = std::move(track);
        ride.start = m_gameLayer->m_gameState.m_levelTime;
        ride.origin = {m_position.x, m_position.y};
        if (Mod::get()->getSettingValue<bool>("normal-dash-speed")) {
            ride.normalPath = ride.track->distancePath();
            ride.lastTime = ride.start;
            if (ride.normalPath)
                return;
        }
        // The new graph launches on the same click. Once its native animation
        // moves, sample the engine's actual position (including curve edits).
        if (linked && std::abs(orb->m_positionX - orb->m_startPosition.x) < .1 &&
            std::abs(orb->m_positionY - orb->m_startPosition.y) < .1) {
            ride.anchor = orb;
            ride.anchorStart = {orb->m_positionX, orb->m_positionY};
        }
    }
    void update(float dt) {
        auto before = m_position;
        auto active = m_fields->ride.track.get();
        PlayerObject::update(dt);
        auto& ride = m_fields->ride;
        if (!ride.track)
            return;
        if (!m_gameLayer || m_isDead || !m_isDashing) {
            ride = {};
            return;
        }
        auto now = m_gameLayer->m_gameState.m_levelTime;
        Point position;
        bool finished;
        if (ride.normalPath) {
            // Capture what GD just moved, including the ring's Dash Speed, portals and time warp.
            // The historical route clock/slow moving trigger must not overwrite this progress.
            auto from = active == ride.track.get() ? Point{before.x, before.y} : ride.origin;
            double distance = std::hypot(m_position.x - from.x, m_position.y - from.y);
            if (!std::isfinite(distance) || !std::isfinite(now) || now < ride.lastTime) {
                ride = {};
                return;
            }
            auto offset = ride.normalPath->advance(ride.cursor, distance, now - ride.lastTime);
            ride.lastTime = now;
            position = {ride.origin.x + offset.x, ride.origin.y + offset.y};
            finished = ride.normalPath->finished(ride.cursor);
        } else {
            auto p = ride.position(now, [](float t, int easing, float rate) {
                return GameToolbox::getEasedValue(t, easing, rate);
            });
            if (!p) {
                ride = {};
                return;
            }
            position = *p;
            finished = now - ride.start >= ride.track->duration;
            if (auto orb = ride.anchor.lock(); orb && !finished) {
                double dx = orb->m_positionX - ride.anchorStart.x, dy = orb->m_positionY - ride.anchorStart.y;
                ride.anchorMoved |= std::abs(dx) + std::abs(dy) > 0.0001;
                if (ride.anchorMoved)
                    position = {ride.origin.x + dx, ride.origin.y + dy};
            }
        }
        CCPoint next{float(position.x), float(position.y)};
        // Both collision physics and rendering must see the same sample.
        setPosition(next);
        m_position = next;
        if (finished) {
            ride = {};
            stopDashing();
        }
    }
    void stopDashing() {
        m_fields->ride = {};
        PlayerObject::stopDashing();
    }
    void resetObject() {
        m_fields->ride = {};
        PlayerObject::resetObject();
    }
    void saveToCheckpoint(PlayerCheckpoint* point) {
        PlayerObject::saveToCheckpoint(point);
        if (!point)
            return;
        if (!m_fields->ride.track) {
            point->setUserObject(checkpointKey, nullptr);
            return;
        }
        auto saved = new SavedRide;
        saved->value = m_fields->ride;
        point->setUserObject(checkpointKey, saved);
        saved->release();
    }
    void loadFromCheckpoint(PlayerCheckpoint* point) {
        PlayerObject::loadFromCheckpoint(point);
        auto saved = point ? static_cast<SavedRide*>(point->getUserObject(checkpointKey)) : nullptr;
        m_fields->ride = (m_isDashing && saved) ? saved->value : PlayerRide{};
    }
};
} // namespace winterdash
