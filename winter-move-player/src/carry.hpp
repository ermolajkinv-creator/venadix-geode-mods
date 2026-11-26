#pragma once
#include "passenger.hpp"
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/LevelEditorLayer.hpp>
#include <Geode/modify/PlayerObject.hpp>

namespace winterlift {
using namespace geode::prelude;

// Match the generated boarding trigger as well as the cap. Other sticky or invisible
// blocks must retain GD's usual collision behaviour.
class LiftSources : public CCObject {
    std::unordered_map<int, std::vector<CCPoint>> boarding;
    std::unordered_set<int> followX, otherMotion;
    std::vector<WeakRef<GameObject>> legacyCaps;
    static constexpr char key[] = "venadix.winter-move-player/boarding";

    void build(GJBaseGameLayer* layer) {
        std::vector<EffectGameObject*> touch;
        std::unordered_multimap<int, int> spawnedMoves;
        std::unordered_set<GameObject*> seen;
        auto add = [&](GameObject* o) {
            if (!o || (!o->m_isTrigger && o->m_objectID != 901 && o->m_objectID != 1268) ||
                !seen.insert(o).second)
                return;
            auto e = typeinfo_cast<EffectGameObject*>(o);
            if (!e)
                return;
            if (e->m_objectID == 901 && e->m_lockToPlayerX && e->m_moveOffset.x == 0 && !e->m_useMoveTarget &&
                !e->m_lockToCameraX)
                followX.insert(e->m_targetGroupID);
            else if (e->m_objectID != 1268)
                otherMotion.insert(e->m_targetGroupID);
            if (e->m_objectID != 901 && e->m_objectID != 1268)
                return;
            if (e->m_isTouchTriggered && !e->m_isSpawnTriggered)
                touch.push_back(e);
            else if (e->m_isSpawnTriggered && e->m_objectID == 901)
                for (int i = 0; i < e->m_groupCount; ++i)
                    spawnedMoves.emplace(e->getGroupID(i), e->m_targetGroupID);
        };
        auto ed = typeinfo_cast<LevelEditorLayer*>(layer);
        if (auto objects = ed ? ed->getAllObjects() : layer->m_objects)
            for (auto o : CCArrayExt<GameObject*>(objects))
                add(o);
        if (layer->m_spawnObjectsArray)
            for (auto o : CCArrayExt<CCObject*>(layer->m_spawnObjectsArray))
                add(typeinfo_cast<GameObject*>(o));
        for (auto e : touch) {
            if (e->m_objectID == 901)
                boarding[e->m_targetGroupID].push_back(e->m_startPosition);
            else {
                auto [begin, end] = spawnedMoves.equal_range(e->m_targetGroupID);
                for (auto i = begin; i != end; ++i)
                    boarding[i->second].push_back(e->m_startPosition);
            }
        }
    }

  public:
    static void clear(GJBaseGameLayer* layer) {
        if (auto index = static_cast<LiftSources*>(layer->getUserObject(key))) {
            for (auto& ref : index->legacyCaps)
                if (auto cap = ref.lock())
                    cap->m_isExtraSticky = cap->m_isDontBoostY = true;
            layer->setUserObject(key, nullptr);
        }
    }
    // A zero group denotes a lift with independently authored horizontal movement.
    static std::optional<int> match(GJBaseGameLayer* layer, GameObject* cap) {
        if (!cap || cap->m_objectID != 1 || !cap->m_isHide || std::abs(cap->m_scaleY - .1f) > .001f ||
            !cap->m_groupCount || cap->m_isGroupDisabled || cap->m_isNoTouch ||
            (layer->m_isEditor && layer->m_playbackMode != PlaybackMode::Playing))
            return {};
        auto index = static_cast<LiftSources*>(layer->getUserObject(key));
        if (!index) {
            index = new LiftSources;
            index->build(layer);
            layer->setUserObject(key, index);
            index->release();
        }
        for (int i = 0; i < cap->m_groupCount; ++i) {
            auto found = index->boarding.find(cap->getGroupID(i));
            if (found == index->boarding.end())
                continue;
            for (auto p : found->second) {
                auto d = p - cap->m_startPosition;
                // 21.5 is the spacing in lifts generated up to 1.2.0.
                if (std::abs(d.x) < .1f && (std::abs(d.y - 3.f) < .1f || std::abs(d.y - 21.5f) < .1f)) {
                    if (cap->m_isExtraSticky && cap->m_isDontBoostY) {
                        index->legacyCaps.emplace_back(cap);
                        cap->m_isExtraSticky = cap->m_isDontBoostY = false;
                    }
                    int group = found->first;
                    return index->followX.contains(group) && !index->otherMotion.contains(group) ? group : 0;
                }
            }
        }
        return {};
    }
};
class $modify(LiftEditorSession, LevelEditorLayer) {
    void onPlaytest() {
        LiftSources::clear(this);
        LevelEditorLayer::onPlaytest();
    }
    void onStopPlaytest() {
        LiftSources::clear(this);
        LevelEditorLayer::onStopPlaytest();
    }
};

inline bool touchesSurface(PlayerObject* player, GameObject* cap) {
    if (cap->m_isGroupDisabled || cap->m_isNoTouch)
        return false;
    auto body = player->getObjectRect();
    auto surface = cap->getObjectRect();
    bool inverted = player->m_isUpsideDown;
    return onLift(body.getMinX(), body.getMaxX(), inverted ? body.getMaxY() : body.getMinY(),
                  surface.getMinX(), surface.getMaxX(), inverted ? surface.getMinY() : surface.getMaxY(),
                  inverted, player->m_isOnGround || player->m_touchingGround);
}

class $modify(LiftRider, PlayerObject) {
    struct Fields {
        WeakRef<GameObject> support, departed;
        bool pending = false;
        double jumpTimeAtPress = 0;
    };

    bool canRide(GameObject* cap) {
        bool grounded = m_isOnGround || m_touchingGround;
        return !m_isDead && !m_isDashing && !m_isSideways &&
               canBoard(grounded, m_isRising, playerIsMovingUp(), m_fields->pending,
                        m_fields->departed.lock() == cap);
    }
    void groundForTakeoff() {
        if ((isInNormalMode() || m_isRobot) && !(m_isRising && playerIsMovingUp()))
            m_isOnGround = m_touchingGround = true;
    }
    void requestTakeoff() {
        if (!isVanillaPlayer() || m_fields->pending || m_isDead || m_controlsDisabled || m_isLocked)
            return;
        auto support = m_fields->support.lock();
        auto cap = support.data();
        if (!cap || !touchesSurface(this, cap)) {
            if (!m_isOnGround && !m_touchingGround)
                return;
            cap = m_lastGroundObject;
            if (!LiftSources::match(m_gameLayer, cap) || !touchesSurface(this, cap))
                return;
        }
        if (!canRide(cap))
            return;
        m_fields->support = nullptr;
        m_fields->departed = cap;
        m_fields->pending = true;
        m_fields->jumpTimeAtPress = m_lastJumpTime;
        // A manually carried cube/robot can touch the face between GD's collision passes.
        // Give the ordinary jump code its ground contact; it supplies the mode's impulse.
        groundForTakeoff();
    }
    bool pushButton(PlayerButton button) {
        if (button == PlayerButton::Jump)
            requestTakeoff();
        return PlayerObject::pushButton(button);
    }
    void updateJump(float dt) {
        if (!m_fields->pending && (m_jumpBuffered || m_stateJumpBuffered))
            requestTakeoff();
        bool tap = false;
        if (m_fields->pending && !m_isDead && !m_isDashing && !m_controlsDisabled && !m_isLocked &&
            !m_wasTeleported && m_fields->departed.lock() && m_lastJumpTime == m_fields->jumpTimeAtPress &&
            !(m_isRising && playerIsMovingUp()) && (isInNormalMode() || m_isRobot)) {
            // The verified face may already have moved since the press. Keep a released tap
            // for this native physics step only, without turning it into a held robot jump.
            groundForTakeoff();
            tap = !m_jumpBuffered && !m_stateJumpBuffered;
            if (tap)
                m_jumpBuffered = true;
        }
        PlayerObject::updateJump(dt);
        if (tap)
            m_jumpBuffered = false;
        m_fields->pending = false;
    }
    void boarded(GameObject* cap) {
        m_fields->support = cap;
        m_fields->departed = nullptr;
    }
    bool left(GameObject* cap) { return m_fields->departed.lock() == cap; }
    void resetObject() {
        *m_fields.self() = {};
        PlayerObject::resetObject();
    }
    static constexpr char checkpointKey[] = "venadix.winter-move-player/departed";
    void saveToCheckpoint(PlayerCheckpoint* point) {
        PlayerObject::saveToCheckpoint(point);
        if (point)
            point->setUserObject(checkpointKey, m_fields->departed.lock().data());
    }
    void loadFromCheckpoint(PlayerCheckpoint* point) {
        *m_fields.self() = {};
        PlayerObject::loadFromCheckpoint(point);
        if (point)
            m_fields->departed = static_cast<GameObject*>(point->getUserObject(checkpointKey));
    }
};

struct Passenger {
    LiftRider* player;
    GameObject* cap = nullptr;
    double capY = 0, playerY = 0;
    void board(GameObject* candidate) {
        if (cap || !player || !player->canRide(candidate) || !touchesSurface(player, candidate))
            return;
        player->boarded(candidate);
        cap = candidate;
        capY = cap->getRealPosition().y;
        playerY = player->getRealPosition().y;
    }
    void carry() const {
        if (!cap || !player->canRide(cap))
            return;
        auto pos = player->getRealPosition();
        auto dy = remainingTravel(cap->getRealPosition().y - capY, pos.y - playerY);
        if (!std::isfinite(dy) || dy == 0)
            return;
        pos.y += static_cast<float>(dy);
        player->setPosition(pos);
        player->m_position = pos;
    }
};
class $modify(LiftMotion, GJBaseGameLayer) {
    bool isLiftBatch(CCArray* objects, int group) {
        auto members = getGroup(group);
        if (members == objects)
            return true;
        if (!members || members->count() != objects->count())
            return false;
        // The movement pass can hand us a working copy of the group.
        for (auto o : CCArrayExt<GameObject*>(objects)) {
            bool belongs = false;
            for (int i = 0; i < o->m_groupCount && !belongs; ++i)
                belongs = o->getGroupID(i) == group;
            if (!belongs)
                return false;
        }
        return true;
    }
    void moveObjects(CCArray* objects, double dx, double dy, bool lockPlayerY) {
        Passenger first{static_cast<LiftRider*>(m_player1)};
        Passenger second{m_gameState.m_isDualMode ? static_cast<LiftRider*>(m_player2) : nullptr};
        bool stopFollowing = false;
        if ((dy != 0 || dx != 0) && objects && m_player1)
            for (auto o : CCArrayExt<GameObject*>(objects)) {
                auto group = LiftSources::match(this, o);
                if (!group)
                    continue;
                first.board(o);
                second.board(o);
                // Only gate the native X lock for this lift's own vertical Move group.
                if (dx != 0 && *group &&
                    (first.player->left(o) || (second.player && second.player->left(o))) &&
                    isLiftBatch(objects, *group))
                    stopFollowing = true;
            }
        if (stopFollowing && !first.cap && !second.cap)
            dx = 0;
        GJBaseGameLayer::moveObjects(objects, dx, dy, lockPlayerY);
        first.carry();
        second.carry();
    }
};
} // namespace winterlift
