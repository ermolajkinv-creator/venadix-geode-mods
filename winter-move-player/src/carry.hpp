#pragma once
#include "passenger.hpp"
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/LevelEditorLayer.hpp>
#include <Geode/modify/PlayerObject.hpp>
#include <Geode/modify/SpawnTriggerGameObject.hpp>

namespace winterlift {
using namespace geode::prelude;

inline int liftSpeed() { return std::clamp(Mod::get()->getSettingValue<int>("lift-speed"), 1, 4); }

// Match the generated boarding trigger as well as the cap. Other sticky or invisible
// blocks must retain GD's usual collision behaviour.
class LiftSources : public CCObject {
    std::unordered_map<GameObject*, int> followGroups;
    struct Landing {
        WeakRef<GameObject> cap;
        WeakRef<EffectGameObject> sensor;
    };
    std::unordered_multimap<int, Landing> groupCaps;
    std::unordered_multimap<EffectGameObject*, WeakRef<GameObject>> sensorCaps;
    using SpawnGroups = std::unordered_map<int, std::vector<EffectGameObject*>>;
    std::unordered_set<EffectGameObject*> timedTriggers;
    int speed = liftSpeed();
    std::vector<WeakRef<GameObject>> legacyCaps;
    static constexpr char key[] = "venadix.winter-move-player/boarding";

    static bool isCap(GameObject* o) {
        return o && o->m_objectID == 1 && o->m_isHide && std::abs(o->m_scaleY - .1f) < .001f &&
               o->m_groupCount;
    }
    static bool aligned(CCPoint delta) {
        // Lifts through 1.2.0 placed their sensor above the player centre.
        return std::abs(delta.x) < .1f && (std::abs(delta.y - 3.f) < .1f || std::abs(delta.y - 21.5f) < .1f);
    }
    // Only retime complete chains exported by Lift. A Move and the Spawn scheduling
    // its successor must use the same clock; zero-distance keys are deliberate waits.
    void indexTiming(EffectGameObject* sensor, int platform, SpawnGroups const& groups) {
        auto moving = [](EffectGameObject* move) {
            return move->m_moveOffset.x != 0 || move->m_moveOffset.y != 0;
        };
        if (sensor->m_objectID == 901) {
            if (moving(sensor))
                timedTriggers.insert(sensor);
            return;
        }
        int leg = sensor->m_targetGroupID;
        std::unordered_set<int> visited;
        std::vector<EffectGameObject*> timed;
        while (true) {
            auto it = groups.find(leg);
            if (it == groups.end() || !visited.insert(leg).second)
                return;
            EffectGameObject* move = nullptr;
            SpawnTriggerGameObject* next = nullptr;
            for (auto member : it->second) {
                if (member->m_objectID == 901 && member->m_targetGroupID == platform && !move)
                    move = member;
                else if (member->m_objectID == 1268 && !next)
                    next = typeinfo_cast<SpawnTriggerGameObject*>(member);
                else
                    return;
            }
            if (!move || (next && (next->m_delayRange != 0 ||
                                   std::abs(next->m_spawnDelay - move->m_duration) > .0001f)))
                return;
            if (moving(move)) {
                timed.push_back(move);
                if (next)
                    timed.push_back(next);
            }
            if (!next)
                break;
            leg = next->m_targetGroupID;
        }
        timedTriggers.insert(timed.begin(), timed.end());
    }
    void build(GJBaseGameLayer* layer) {
        std::vector<EffectGameObject*> touch;
        std::unordered_multimap<int, GameObject*> caps;
        std::unordered_set<int> followX, otherMotion;
        SpawnGroups spawned;
        std::unordered_set<GameObject*> seen;
        auto add = [&](GameObject* o) {
            if (isCap(o)) {
                if (seen.insert(o).second)
                    for (int i = 0; i < o->m_groupCount; ++i)
                        caps.emplace(o->getGroupID(i), o);
                return;
            }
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
            else if (e->m_isSpawnTriggered)
                for (int i = 0; i < e->m_groupCount; ++i)
                    spawned[e->getGroupID(i)].push_back(e);
        };
        auto ed = typeinfo_cast<LevelEditorLayer*>(layer);
        if (auto objects = ed ? ed->getAllObjects() : layer->m_objects)
            for (auto o : CCArrayExt<GameObject*>(objects))
                add(o);
        if (layer->m_spawnObjectsArray)
            for (auto o : CCArrayExt<CCObject*>(layer->m_spawnObjectsArray))
                add(typeinfo_cast<GameObject*>(o));
        auto link = [&](int group, EffectGameObject* sensor) {
            auto [first, last] = caps.equal_range(group);
            for (; first != last; ++first) {
                auto cap = first->second;
                if (!aligned(sensor->m_startPosition - cap->m_startPosition) && !atBoardingPoint(cap, sensor))
                    continue;
                sensorCaps.emplace(sensor, cap);
                if (speed > 1)
                    indexTiming(sensor, group, spawned);
                if (!followGroups
                         .emplace(cap, followX.contains(group) && !otherMotion.contains(group) ? group : 0)
                         .second)
                    continue;
                groupCaps.emplace(group, Landing{cap, sensor});
                if (cap->m_isExtraSticky && cap->m_isDontBoostY) {
                    legacyCaps.emplace_back(cap);
                    cap->m_isExtraSticky = cap->m_isDontBoostY = false;
                }
            }
        };
        for (auto e : touch) {
            if (e->m_objectID == 901)
                link(e->m_targetGroupID, e);
            else {
                if (auto it = spawned.find(e->m_targetGroupID); it != spawned.end())
                    for (auto member : it->second)
                        if (member->m_objectID == 901)
                            link(member->m_targetGroupID, e);
            }
        }
    }

  public:
    static bool atBoardingPoint(GameObject* cap, EffectGameObject* sensor) {
        return aligned(sensor->getRealPosition() - cap->getRealPosition());
    }
    static LiftSources* get(GJBaseGameLayer* layer) {
        if (!layer || (layer->m_isEditor && layer->m_playbackMode != PlaybackMode::Playing))
            return nullptr;
        auto index = static_cast<LiftSources*>(layer->getUserObject(key));
        if (!index) {
            index = new LiftSources;
            index->build(layer);
            layer->setUserObject(key, index);
            index->release();
        }
        return index;
    }
    // GD reads the duration when it schedules the action. Keep the editable
    // record intact for saves, repeats, restarts and undo in the editor.
    template <class Run>
    static void runTimed(GJBaseGameLayer* layer, EffectGameObject* trigger, float& seconds, Run run) {
        auto index = layer ? static_cast<LiftSources*>(layer->getUserObject(key)) : nullptr;
        if (!index && trigger->m_isTouchTriggered)
            index = get(layer);
        if (!index || !index->timedTriggers.contains(trigger)) {
            run();
            return;
        }
        struct Restore {
            float& value;
            float original;
            ~Restore() { value = original; }
        } restore{seconds, seconds};
        seconds /= index->speed;
        run();
    }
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
        if (!isCap(cap) || cap->m_isGroupDisabled || cap->m_isNoTouch)
            return {};
        if (auto index = get(layer)) {
            auto found = index->followGroups.find(cap);
            if (found != index->followGroups.end())
                return found->second;
        }
        return {};
    }
    template <class Board> void onSensor(EffectGameObject* sensor, Board board) {
        auto [first, last] = sensorCaps.equal_range(sensor);
        for (; first != last; ++first)
            if (auto cap = first->second.lock())
                board(cap.data(), followGroups.at(cap.data()));
    }
    template <class Board> void onGround(GameObject* ground, Board board) {
        for (int i = 0; i < ground->m_groupCount; ++i) {
            auto [first, last] = groupCaps.equal_range(ground->getGroupID(i));
            for (; first != last; ++first)
                if (auto cap = first->second.cap.lock())
                    board(cap.data(), followGroups.at(cap.data()), first->second.sensor.lock().data());
        }
    }
};
inline bool touchesSurface(PlayerObject* player, GameObject* cap, double aboveFace = 1.) {
    if (cap->m_isGroupDisabled || cap->m_isNoTouch)
        return false;
    auto body = player->getObjectRect();
    auto surface = cap->getObjectRect();
    bool inverted = player->m_isUpsideDown;
    return onLift(body.getMinX(), body.getMaxX(), inverted ? body.getMaxY() : body.getMinY(),
                  surface.getMinX(), surface.getMaxX(), inverted ? surface.getMinY() : surface.getMaxY(),
                  inverted, player->m_isOnGround || player->m_touchingGround, aboveFace);
}

struct SavedSeat : CCObject {
    WeakRef<GameObject> cap, departed;
    Seat seat{};
    bool inverted;
};

class $modify(LiftRider, PlayerObject) {
    struct Fields {
        WeakRef<GameObject> support, departed;
        Seat seat{};
        bool inverted = false;
        bool pending = false;
        double jumpTimeAtPress = 0;
    };

    bool canRide(GameObject* cap) {
        bool grounded = m_isOnGround || m_touchingGround;
        return !m_isDead && !m_isDashing && !m_isSideways &&
               canBoard(grounded, m_isRising, playerIsMovingUp(), m_fields->pending,
                        m_fields->departed.lock() == cap);
    }
    bool validPassenger() {
        return isVanillaPlayer() && !m_isDead && !m_isDashing && !m_isSideways && !m_wasTeleported &&
               !m_isLocked &&
               (!m_gameLayer->m_isEditor || m_gameLayer->m_playbackMode == PlaybackMode::Playing);
    }
    // Called on landing or on the first moving step. Subsequent steps reuse this contact.
    bool board(GameObject* cap, int followsX, double aboveFace = 1.) {
        if (m_fields->support.lock() == cap)
            return true;
        if (m_fields->support.lock() || !validPassenger() || !canRide(cap) ||
            !touchesSurface(this, cap, aboveFace))
            return false;
        auto p = getRealPosition(), c = cap->getRealPosition();
        auto surface = cap->getObjectRect(), body = getObjectRect();
        double foot = m_isUpsideDown ? body.getMaxY() : body.getMinY();
        double face = m_isUpsideDown ? surface.getMinY() : surface.getMaxY();
        m_fields->seat = {p.x - c.x, (face - c.y) + (p.y - foot), followsX != 0 && !m_isPlatformer};
        m_fields->inverted = m_isUpsideDown;
        m_fields->support = cap;
        m_fields->departed = nullptr;
        return true;
    }
    void detach() {
        m_fields->departed = WeakRef<GameObject>(m_fields->support);
        m_fields->support = nullptr;
    }
    void carry() {
        auto cap = m_fields->support.lock();
        if (!cap)
            return;
        if (!validPassenger() || cap->m_isGroupDisabled || cap->m_isNoTouch ||
            m_fields->inverted != m_isUpsideDown) {
            detach();
            return;
        }
        auto p = getRealPosition(), c = cap->getRealPosition();
        auto target = m_fields->seat.position(c.x, c.y, p.x);
        if (m_isPlatformer || m_fields->seat.nativeFollowX) {
            auto surface = cap->getObjectRect(), body = getObjectRect();
            double dx = target.x - p.x;
            if (body.getMaxX() + dx <= surface.getMinX() || body.getMinX() + dx >= surface.getMaxX()) {
                detach();
                return;
            }
        }
        CCPoint next{float(target.x), float(target.y)};
        if (next.x != p.x || next.y != p.y) {
            setPosition(next);
            m_position = next;
        }
        // Hold the foot on the surface between collision passes, including a stationary key.
        if (isInNormalMode() || m_isRobot) {
            m_isRising = false;
            m_isOnGround = m_touchingGround = true;
            m_yVelocity = 0;
        }
    }
    void hitGround(GameObject* ground, bool notFlipped) {
        PlayerObject::hitGround(ground, notFlipped);
        if (ground && ground->m_groupCount && !m_fields->support.lock() && validPassenger())
            if (auto index = LiftSources::get(m_gameLayer))
                index->onGround(ground, [&](GameObject* cap, int follow, EffectGameObject* sensor) {
                    if (board(cap, follow) && sensor && !sensor->m_isGroupDisabled && !sensor->m_isNoTouch &&
                        LiftSources::atBoardingPoint(cap, sensor) && !sensor->hasBeenActivated() &&
                        !sensor->hasBeenActivatedByPlayer(this)) {
                        // Collision with the solid can stop the foot just outside the thin touch hitbox.
                        // Dispatch through GD so the same native Move/Spawn chain starts on landing.
                        m_gameLayer->playerTouchedTrigger(this, sensor);
                    }
                });
    }
    void update(float dt) {
        auto before = m_fields->support.lock();
        bool walking = before && m_isPlatformer;
        float startX = walking ? getRealPosition().x - before->getRealPosition().x : 0.f;
        PlayerObject::update(dt);
        auto cap = m_fields->support.lock();
        if (!cap)
            return;
        if (walking && before.data() == cap.data()) {
            // Player physics owns walking. A nested platform update may have carried us too.
            m_fields->seat.x += (getRealPosition().x - cap->getRealPosition().x) - startX;
        }
        carry();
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
        if (cap) {
            if (!validPassenger() || cap->m_isGroupDisabled || cap->m_isNoTouch ||
                m_isUpsideDown != m_fields->inverted)
                return;
        } else {
            if (!m_isOnGround && !m_touchingGround)
                return;
            cap = m_lastGroundObject;
            if (!LiftSources::match(m_gameLayer, cap) || !touchesSurface(this, cap) || !canRide(cap))
                return;
        }
        m_fields->support = nullptr;
        m_fields->departed = WeakRef<GameObject>(cap);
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
        auto jumpTime = m_lastJumpTime;
        PlayerObject::updateJump(dt);
        if (m_fields->support.lock() && m_lastJumpTime != jumpTime && playerIsMovingUp())
            detach();
        if (tap)
            m_jumpBuffered = false;
        m_fields->pending = false;
    }
    bool left(GameObject* cap) { return m_fields->departed.lock() == cap; }
    void resetObject() {
        *m_fields.self() = {};
        PlayerObject::resetObject();
    }
    static constexpr char checkpointKey[] = "venadix.winter-move-player/seat";
    void saveToCheckpoint(PlayerCheckpoint* point) {
        PlayerObject::saveToCheckpoint(point);
        if (!point)
            return;
        if (!m_fields->support.lock() && !m_fields->departed.lock()) {
            point->setUserObject(checkpointKey, nullptr);
            return;
        }
        auto saved = new SavedSeat;
        saved->cap = m_fields->support;
        saved->departed = m_fields->departed;
        saved->seat = m_fields->seat;
        saved->inverted = m_fields->inverted;
        point->setUserObject(checkpointKey, saved);
        saved->release();
    }
    void loadFromCheckpoint(PlayerCheckpoint* point) {
        *m_fields.self() = {};
        PlayerObject::loadFromCheckpoint(point);
        if (auto saved = point ? static_cast<SavedSeat*>(point->getUserObject(checkpointKey)) : nullptr) {
            m_fields->support = saved->cap;
            m_fields->departed = saved->departed;
            m_fields->seat = saved->seat;
            m_fields->inverted = saved->inverted;
        }
    }
    void clearSeat() { *m_fields.self() = {}; }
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
    void triggerMoveCommand(EffectGameObject* move) {
        LiftSources::runTimed(this, move, move->m_duration,
                              [&] { GJBaseGameLayer::triggerMoveCommand(move); });
    }
    int checkCollisions(PlayerObject* player, float dt, bool ignoreDamage) {
        int result = GJBaseGameLayer::checkCollisions(player, dt, ignoreDamage);
        // Native contact may adjust the cube again after its update (e.g. a rising solid).
        if (player && !player->m_isPlatformer)
            static_cast<LiftRider*>(player)->carry();
        return result;
    }
    void playerTouchedTrigger(PlayerObject* player, EffectGameObject* sensor) {
        auto index = player && sensor && sensor->m_isTouchTriggered &&
                             (sensor->m_objectID == 901 || sensor->m_objectID == 1268)
                         ? LiftSources::get(this)
                         : nullptr;
        GJBaseGameLayer::playerTouchedTrigger(player, sensor);
        if (index)
            index->onSensor(sensor, [&](GameObject* cap, int follow) {
                // The thin sensor extends three units above the cap.
                static_cast<LiftRider*>(player)->board(cap, follow, 3.1);
            });
    }
    void moveObjects(CCArray* objects, double dx, double dy, bool lockPlayerY) {
        auto first = static_cast<LiftRider*>(m_player1);
        auto second = m_gameState.m_isDualMode ? static_cast<LiftRider*>(m_player2) : nullptr;
        bool stopFollowing = false, carryFirst = false, carrySecond = false;
        if ((dy != 0 || dx != 0) && objects && first)
            for (auto o : CCArrayExt<GameObject*>(objects)) {
                auto group = LiftSources::match(this, o);
                if (!group)
                    continue;
                bool rider1 = first->board(o, *group);
                bool rider2 = second && second->board(o, *group);
                carryFirst |= rider1;
                carrySecond |= rider2;
                if (!rider1 && !rider2 && dx != 0 && *group &&
                    (first->left(o) || (second && second->left(o))) && isLiftBatch(objects, *group))
                    stopFollowing = true;
            }
        GJBaseGameLayer::moveObjects(objects, stopFollowing ? 0 : dx, dy, lockPlayerY);
        if (carryFirst)
            first->carry();
        if (carrySecond)
            second->carry();
    }
};
class $modify(LiftSpawn, SpawnTriggerGameObject) {
    void triggerObject(GJBaseGameLayer* layer, int id, std::vector<int> const* remap) {
        LiftSources::runTimed(layer, this, m_spawnDelay,
                              [&] { SpawnTriggerGameObject::triggerObject(layer, id, remap); });
    }
};
class $modify(LiftEditorSession, LevelEditorLayer) {
    void clearPassengers() {
        if (m_player1)
            static_cast<LiftRider*>(m_player1)->clearSeat();
        if (m_player2)
            static_cast<LiftRider*>(m_player2)->clearSeat();
        LiftSources::clear(this);
    }
    void onPlaytest() {
        clearPassengers();
        LevelEditorLayer::onPlaytest();
    }
    void onStopPlaytest() {
        clearPassengers();
        LevelEditorLayer::onStopPlaytest();
    }
};

} // namespace winterlift
