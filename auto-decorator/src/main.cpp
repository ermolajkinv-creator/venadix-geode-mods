#include "../../editor-layout/editor-menu.hpp"
#include "structure-picker.hpp"
#include "style-picker.hpp"
#include "classic.hpp"
#include "decoration-batches.hpp"
#include "structure.hpp"
#include "styles.hpp"
#include "aero.hpp"
#include "panels.hpp"
#include "black-blizzard.hpp"
#include "tabby.hpp"
#include "relief.hpp"
#include "scenery.hpp"
#include "accents.hpp"
#include "ridges.hpp"

#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <Geode/ui/Notification.hpp>

#include <algorithm>
#include <chrono>
#include <memory>
#include <unordered_set>
#include <cmath>
#include <cstdint>
#include <iterator>
#include <map>
#include <set>
#include <string>
#include <string_view>
#include <numbers>
#include <optional>
#include <tuple>
#include <vector>

using namespace geode::prelude;

namespace {
    constexpr int positionPrecision = 100;
    constexpr auto menuID = "editortools.auto-decorator/menu";

    constexpr int classicDefaultID = 1764;
    constexpr int panelID = 3638;
    constexpr int circleID = 3637;
    constexpr int glowID = 503; // Bottom edge is opaque, top edge is transparent.
    constexpr int cornerGlowID = 504; // Quarter gradient, brightest at bottom right.
    constexpr int spikePanelID = 3628; // Filled upright decorative triangle.
    constexpr int slopePanelID = 693; // Non-solid triangle, filled below its rising diagonal.
    using styles::Style;
    using styles::Theme;
    constexpr int whiteChannel = static_cast<int>(GJColorIndex::White);

    bool isCustomDecoration(int id) {
        auto const* frame = ObjectToolbox::sharedState()->intKeyToFrame(id);
        if (!frame || !*frame) return false;

        auto* sample = GameObject::createWithKey(id);
        if (!sample) return false;

        sample->customSetup();
        return sample->m_objectType == GameObjectType::Decoration
            && !sample->m_isTrigger;
    }

    CCSize spriteSize(int id) {
        auto const* name = ObjectToolbox::sharedState()->intKeyToFrame(id);
        auto* frame = name && *name
            ? CCSpriteFrameCache::sharedSpriteFrameCache()->spriteFrameByName(name)
            : nullptr;
        if (!frame) {
            if (id == cornerGlowID) return {20.f, 20.f};
            return id == glowID ? CCSize{30.f, 20.f} : CCSize{30.f, 30.f};
        }
        auto const size = frame->getOriginalSize();
        return {std::max(size.width, 1.f), std::max(size.height, 1.f)};
    }

    // The loader interprets keys 2 and 3 in level-file coordinates.
    std::optional<CCPoint> savedPosition(GameObject* block, LevelEditorLayer* editor) {
        auto const saved = block->getSaveString(editor);
        auto record = std::string_view(saved.c_str(), saved.size());
        if (record.ends_with(';')) record.remove_suffix(1);
        auto const fields = geode::utils::string::split(record, ",");
        CCPoint position{0.f, 0.f};
        for (size_t i = 0; i + 1 < fields.size(); i += 2) {
            if (fields[i] != "2" && fields[i] != "3") continue;
            auto value = geode::utils::numFromString<float>(fields[i + 1]);
            if (!value || !std::isfinite(value.unwrap())) return std::nullopt;
            if (fields[i] == "2") position.x = value.unwrap();
            else position.y = value.unwrap();
        }
        if (record.empty()) return std::nullopt;
        return position;
    }

    bool hiddenSource(GameObject* object) {
        // Node visibility also changes when the editor culls offscreen objects.
        return object->m_isHide || object->m_isInvisibleBlock || object->m_isInvisible;
    }

    bool isFillerTile(GameObject* object) {
        // The grid and colorable interior squares have artwork but no solid hitbox.
        if (object->m_objectID != 5 && object->m_objectID != 211) return false;
        // Classic also allows these IDs as its optional custom decorative stamp.
        return object->getObjectZLayer() != ZLayer::T3 || object->m_zOrder != styles::resolve("Classic").detailOrder;
    }

    bool isBlockSource(GameObject* object) {
        return object->m_objectType == GameObjectType::Solid || isFillerTile(object);
    }

    std::optional<structure::Cell> structureCell(GameObject* block) {
        if (!isBlockSource(block) ||
            std::abs(std::remainder(block->getRotation(), 90.f)) > 0.01f) return std::nullopt;
        auto const center = block->getPosition();
        // The basic square occupies one 30-unit editor cell at normal scale.
        if (block->m_objectID == 1 || isFillerTile(block)) {
            float const width = 30.f * std::abs(block->m_scaleX);
            float const height = 30.f * std::abs(block->m_scaleY);
            if (width <= 0.f || std::abs(width - height) > 0.01f) return std::nullopt;
            return structure::Cell{center.x, center.y, width, block->m_editorLayer, block->m_editorLayer2};
        }
        auto const& bounds = block->getObjectRect();
        float const side = bounds.size.width;
        if (side <= 0.f || std::abs(side - bounds.size.height) > 0.01f) return std::nullopt;
        if (std::abs(bounds.getMidX() - center.x) > 0.01f ||
            std::abs(bounds.getMidY() - center.y) > 0.01f) return std::nullopt;
        return structure::Cell{center.x, center.y, side, block->m_editorLayer, block->m_editorLayer2};
    }

    struct Membership {
        std::vector<int> ids;
        explicit Membership(GameObject* source) {
            for(int i=0;i<std::min<int>(source->m_groupCount,10);++i){
                int group=source->getGroupID(i);
                if(group>0)ids.push_back(group);
            }
            std::sort(ids.begin(),ids.end());
            ids.erase(std::unique(ids.begin(),ids.end()),ids.end());
        }
        uint64_t signature() const {
            uint64_t value=0;
            for(int id:ids)value=(value^static_cast<uint64_t>(id))*1099511628211ULL;
            return value;
        }
        std::string serialize() const {
            std::string value;
            for(int id:ids){if(!value.empty())value+='.';value+=std::to_string(id);}
            return value;
        }
    };

    void appendDecoration(std::string& output, GameObject* block, int id, CCPoint position,
                          float scale, int order, std::string_view hsv = {},
                          std::optional<CCSize> axisScales = std::nullopt, float axisRotation = 0.f, bool flipX = false, bool flipY = false,
                          std::string_view groupList = {}, ZLayer zLayer = ZLayer::T3, bool noTouch = false) {
        fmt::format_to(std::back_inserter(output),
            "1,{},2,{:.4f},3,{:.4f},6,{:.4f},20,{},24,{},25,{},61,{}",
            id, position.x, position.y, axisScales ? axisRotation : block->getRotation(), block->m_editorLayer,
            static_cast<int>(zLayer), order, block->m_editorLayer2);
        if (noTouch) output += ",121,1";
        if (axisScales) {
            fmt::format_to(std::back_inserter(output), ",128,{:.5f},129,{:.5f}",
                           axisScales->width, axisScales->height);
        } else {
            fmt::format_to(std::back_inserter(output), ",32,{:.4f}", scale);
        }
        if (flipX) output += ",4,1";
        if (flipY) output += ",5,1";
        if (!hsv.empty()) {
            fmt::format_to(std::back_inserter(output),
                ",21,{0},22,{0},41,1,42,1,43,{1},44,{1}", whiteChannel, hsv);
        }
        if (!groupList.empty()) {
            fmt::format_to(std::back_inserter(output), ",57,{}", groupList);
        } else if (block->m_groupCount > 0) {
            auto groups = Membership(block).serialize();
            if (!groups.empty()) fmt::format_to(std::back_inserter(output), ",57,{}", groups);
        }
        output += ';';
    }

    CCPoint offsetPosition(CCPoint center, float x, float y, float rotation) {
        auto const radians = -rotation * std::numbers::pi_v<float> / 180.f;
        auto const cosine = std::cos(radians);
        auto const sine = std::sin(radians);
        return {center.x + x * cosine - y * sine, center.y + x * sine + y * cosine};
    }

    using PositionKey = std::tuple<std::int64_t, std::int64_t, int, int>;

    PositionKey positionKey(GameObject* object, CCPoint position) {
        return {
            std::llround(position.x * positionPrecision),
            std::llround(position.y * positionPrecision),
            object->m_editorLayer, object->m_editorLayer2,
        };
    }

    auto panelKey(int id, GameObject* object, CCPoint point) {
        bool const triangle = id == slopePanelID;
        int turn = triangle ? static_cast<int>(std::lround(object->getRotation() * 100)) % 36000 : 0;
        return std::make_tuple(id, positionKey(object, point), (turn + 36000) % 36000,
                               triangle && object->isFlipX(), triangle && object->isFlipY());
    }
    using PanelKey = decltype(panelKey(0, nullptr, {}));

    void appendPanels(std::string& objects, GameObject* block, CCPoint position,
                      CCSize size, structure::Neighbors neighbors, Theme const& theme,
                      int frameOrder, float panelWidth) {
        float const side = std::min(size.width, size.height);
        float const angle = neighbors.connected() ? 0.f : block->getRotation();
        if (theme.flatSilhouette()) {
            appendDecoration(objects,block,panelID,position,1.f,frameOrder,theme.face,
                CCSize{size.width/panelWidth,size.height/panelWidth},angle);
            return;
        }
        auto const face = structure::face(size.width, size.height, neighbors, side * theme.rim);
        appendDecoration(objects, block, panelID, position, 1.f, frameOrder, theme.frame,
            CCSize{size.width / panelWidth, size.height / panelWidth}, angle);
        appendDecoration(objects, block, panelID, offsetPosition(position, face.x, face.y, angle),
            1.f, frameOrder + 1, theme.face, CCSize{face.width / panelWidth, face.height / panelWidth}, angle);
    }

    using FinishKey = std::tuple<int, int, PositionKey>;

    bool isFinish(int id, int order, Theme const& theme) {
        if (theme.flatSilhouette() && (id == spikePanelID || id == cornerGlowID)) return order == theme.motifOrder();
        if (id == panelID || id == circleID) {
            if (order == theme.sideOrder()) return true;
            if (order == theme.inlayOrder() || order == theme.motifOrder()) return true;
            if ((theme.pattern == Style::Dark || theme.pattern == Style::Neon || theme.pattern == Style::Magma) && order == theme.detailOrder + 1) return true;
            return theme.pattern == Style::Stars && id == circleID && order == theme.frameOrder + 3;
        }
        return theme.style != Style::Classic && order == theme.frameOrder + 3 &&
               (id == glowID || id == cornerGlowID || id == slopePanelID);
    }

    struct FinishIndex {
        std::set<FinishKey> present;
        std::set<FinishKey> loaded;
        std::multimap<FinishKey, GameObject*> grayStrips;
        std::vector<GameObject*> replacements;
        bool hasPanel = false;

        void index(GameObject* object, bool dark) {
            FinishKey key{object->m_objectID, object->m_zOrder, positionKey(object, object->getPosition())};
            auto* color = object->m_baseColor;
            if (dark && object->m_objectID == glowID && object->m_zOrder == styles::resolve("Dark Minimal").frameOrder + 3 &&
                object->m_groupCount == 0 && color && color->getColorMode() == whiteChannel && color->m_usesHSV) {
                auto const hsv = color->m_hsv;
                if (hsv.absoluteBrightness && hsv.absoluteSaturation && std::abs(hsv.h) < 0.001f &&
                    std::abs(hsv.s) < 0.001f && std::abs(hsv.v + 0.48f) < 0.001f) {
                    grayStrips.emplace(key, object);
                    return;
                }
            }
            present.insert(key);
            loaded.insert(key);
        }

        bool claim(int id, int order, PositionKey position, CCSize scales = {}, float angle = 0.f) {
            FinishKey key{id, order, position};
            if (id == glowID && !grayStrips.empty()) {
                auto [first, last] = grayStrips.equal_range(key);
                for (auto it = first; it != last; ++it) {
                    auto* old = it->second;
                    if (hasPanel && !old->isFlipX() && !old->isFlipY() &&
                        std::abs(old->m_scaleX - scales.width) < 0.011f &&
                        std::abs(old->m_scaleY - scales.height) < 0.011f &&
                        std::abs(std::remainder(old->getRotation() - angle, 360.f)) < 0.1f) {
                        replacements.push_back(old);
                    } else {
                        present.insert(key);
                    }
                }
                grayStrips.erase(first, last);
            }
            if (present.contains(key)) return false;
            // Saving rounds the object position. A point at a half-centiunit can
            // land in the next bucket when the editor restores the world offset.
            if (!loaded.empty()) {
                auto const [x, y, layer, secondLayer] = position;
                for (int dx : {-1, 0, 1}) for (int dy : {-1, 0, 1}) {
                    if ((dx || dy) && loaded.contains({id, order, {x + dx, y + dy, layer, secondLayer}})) {
                        return false;
                    }
                }
            }
            present.insert(key);
            return true;
        }
    };

    int motifSlot(CCPoint position, float step, Style style) {
        float const unit = std::max(step, 1.f);
        auto const col = static_cast<int64_t>(std::floor(position.x/unit + .0001f));
        auto const row = static_cast<int64_t>(std::floor(position.y/unit + .0001f));
        auto const index = col + 3*row + 5*static_cast<int>(style);
        int const stepInPhrase = static_cast<int>((index%8+8)%8);
        uint64_t group = static_cast<uint64_t>((index-stepInPhrase)/8);
        group = (group ^ (group>>30)) * 0xbf58476d1ce4e5b9ULL;
        constexpr int phrases[][8] = {
            {0,1,2,3,4,5,6,7}, {2,5,0,7,6,3,4,1},
            {4,3,6,1,0,7,2,5}, {6,7,4,5,2,1,0,3}
        };
        return phrases[(group^(group>>27))%4][stepInPhrase];
    }

    uint32_t infernoSample(CCPoint point, unsigned salt) {
        // Include sub-grid placement so short spikes and opposite side walls get independent accents.
        return relief::sample(std::llround(point.x*16.f),std::llround(point.y*16.f),salt);
    }

    // Motif coordinates fit within a circle of radius 0.5, so the same artwork
    // can be fitted to a square face or to the incircle of a rotated slope.
    void appendPattern(std::string& objects, GameObject* block, CCPoint position, CCPoint center,
                       float size, float angle, Theme const& theme, float panelWidth,
                       float circleWidth, FinishIndex& finishes, float gridStep = 30.f, bool landmark = false) {
        auto const phase = std::llround(position.x / 30.f) + std::llround(position.y / 30.f);
        bool const alternate = phase % 2 != 0;
        auto place = [&](int id, float x, float y, float w, float h, float turn, std::string_view color,
                         int order = 0) {
            if (!order) order = theme.motifOrder();
            auto offset = offsetPosition(center, x * size, y * size, angle);
            if (!finishes.claim(id, order, positionKey(block, block->getPosition() + offset))) return;
            auto const sprite = (id == spikePanelID || id == cornerGlowID) ? spriteSize(id) :
                (id == circleID ? CCSize{circleWidth,circleWidth} : CCSize{panelWidth,panelWidth});
            appendDecoration(objects, block, id, position + offset, 1.f, order, color,
                CCSize{size * w / sprite.width, size * h / sprite.height}, angle + turn);
        };
        auto bar = [&](float x, float y, float w, float h, float turn, std::string_view color) {
            place(panelID, x, y, w, h, turn, color);
        };

        auto line = [&](CCPoint a, CCPoint b, float width, std::string_view color) {
            float const dx = b.x - a.x, dy = b.y - a.y;
            float const turn = std::atan2(-dy, dx) * 180.f / std::numbers::pi_v<float>;
            bar((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f, std::hypot(dx, dy), width, turn, color);
        };

        // A landmark, two secondary figures and breathing space form a phrase across eight cells.
        int const slot = motifSlot(position, gridStep, theme.style);
        float const sign = alternate ? -1.f : 1.f;
        auto dot = [&](float x, float y, float diameter, std::string_view color) {
            place(circleID, x, y, diameter, diameter, 0.f, color);
        };
        if (theme.style == Style::Winter) {
            if (slot == 0 || landmark) {
                auto stroke = [&](float x,float y,float u,float v,float w,std::string_view tint,int = 0) {
                    line({x,y},{u,v},w,tint);
                };
                auto disc = [&](float x,float y,float d,std::string_view tint,int = 0) { dot(x,y,d,tint); };
                accents::emblem(theme,true,alternate,stroke,disc);
            } else if (slot == 2 || slot == 5) {
                line({-.32f,.11f},{-.06f,-.08f},.022f,theme.secondary);
                line({-.06f,-.08f},{.15f,.06f},.019f,theme.glow);
                line({.07f,.01f},{.06f,.15f},.017f,theme.frame);
            }
            return;
        }
        if (theme.flatSilhouette()) {
            auto col = static_cast<int64_t>(std::floor(position.x/gridStep+.0001f));
            auto row = static_cast<int64_t>(std::floor(position.y/gridStep+.0001f));
            auto beat = col+3*row+static_cast<int>(theme.style);
            if (!landmark && beat%7 != 0) return;
            float const cx = sign * .065f;
            if (theme.style == Style::Prism) {
                if ((beat/7)%2) {
                    place(spikePanelID,cx-.12f,0,.24f,.20f,90,theme.accent);
                    place(spikePanelID,cx+.12f,0,.24f,.20f,90,theme.secondary);
                    return;
                }
                // The ground remains visible inside the four-point sun.
                std::array<CCPoint,8> sun{{{0,.32f},{.067f,.072f},{.28f,0},{.067f,-.072f},
                                          {0,-.25f},{-.067f,-.072f},{-.28f,0},{-.067f,.072f}}};
                for (size_t i=0; i<sun.size(); ++i) line(sun[i],sun[(i+1)%sun.size()],.04f,theme.accent);
            } else if (theme.style == Style::Mint) {
                place(circleID,cx,0,.62f,.62f,0,"-30a0.32a-0.77a1a1",theme.inlayOrder());
                place(spikePanelID,cx+.022f,0,.28f,.27f,90,theme.face);
            } else {
                if ((beat/7)%2 != 0) {
                    // The bright corner of each quarter gradient meets at the central light.
                    constexpr float r=.26f;
                    place(cornerGlowID,cx-r/2,r/2,r,r,0,theme.accent);
                    place(cornerGlowID,cx+r/2,r/2,r,r,90,theme.accent);
                    place(cornerGlowID,cx+r/2,-r/2,r,r,180,theme.accent);
                    place(cornerGlowID,cx-r/2,-r/2,r,r,-90,theme.accent);
                    dot(cx,0,.085f,"0a0a0a1a1");
                    return;
                }
                auto ring = theme.style == Style::Bloom ? theme.accent : theme.glow;
                place(circleID,cx,0,.62f,.62f,0,ring,theme.inlayOrder());
                place(circleID,cx,0,.43f,.43f,0,theme.face);
            }
            return;
        }
        if (theme.style == Style::Inferno) {
            auto ash = infernoSample(position,89);
            if (ash % 6 == 0) {
                float drift = (static_cast<int>((ash >> 8) % 11)-5)*.023f;
                bar(drift-.055f,.23f,.040f,.083f,28,theme.secondary);
                dot(drift+.025f,.31f,.038f,theme.accent);
            }
            return;
        }
        if (theme.style == Style::Solar) {
            if (slot == 0) {
                place(circleID,-.06f,.18f,.26f,.26f,0,theme.accent,theme.inlayOrder());
                dot(-.017f,.196f,.17f,theme.face);
                bar(.145f,.23f,.09f,.020f,-35,theme.secondary);
            }
            return;
        }
        // Use one focal ornament and leave the flanking panels to carry the terrain.
        if (slot == 3 || slot == 6 || slot == 7) return;
        if (theme.pattern == Style::Dark && (slot == 0 || slot == 4)) {
            place(panelID,0,.025f,.30f,.30f,45,theme.secondary,theme.inlayOrder());
            bar(0,.025f,.24f,.24f,45,theme.face);
            place(panelID,0,.025f,.091f,.091f,45,theme.glow,theme.detailOrder+1);
            line({-.30f,.025f},{-.21f,.025f},.020f,theme.accent);
            line({.21f,.025f},{.30f,.025f},.020f,theme.accent);
            return;
        }
        if (slot != 0) {
            int const family = slot % 4;
            switch (theme.pattern) {
                case Style::ZodiacCobalt: case Style::ZodiacNeon: case Style::ZodiacRuins: case Style::ZodiacEmber: case Style::Depressed: case Style::Harbor: case Style::Canyon: case Style::Foundry: case Style::Dusk: case Style::Noir: return;
                case Style::Synthwave:
                    if (family == 1) {
                        float peak = slot == 1 ? -.12f : .06f;
                        line({-.40f,-.11f},{peak,.17f},.027f,theme.secondary);
                        line({peak,.17f},{.22f,-.11f},.027f,theme.glow);
                        line({.07f,.018f},{.20f,.12f},.019f,theme.frame);
                        line({.20f,.12f},{.38f,-.07f},.019f,theme.secondary);
                        bar(0,-.16f,.70f,.018f,0,theme.secondary);
                    } else if (family == 0) {
                        constexpr float heights[]{.09f,.23f,.14f,.31f,.18f};
                        for (int i=0;i<5;++i) {
                            float x=-.265f+i*.13f, h=heights[i];
                            bar(x,-.10f+h*.5f,.10f,h,0,theme.frame);
                            bar(x,-.10f+h,.10f,.021f,0,i==3?theme.accent:theme.glow);
                        }
                    } else if (family == 2) {
                        line({-.30f,-.20f},{sign*.10f,.04f},.018f,theme.secondary);
                        line({.30f,-.20f},{sign*.10f,.04f},.018f,theme.secondary);
                        bar(0,-.105f,.34f,.018f,0,theme.frame);
                        bar(0,.04f,.65f,.025f,0,theme.glow);
                    } else {
                        bar(sign*.04f,-.04f,slot==3?.56f:.36f,.025f,0,theme.frame);
                        bar(-sign*.14f,-.12f,.22f,.016f,0,theme.secondary);
                        line({sign*.15f,.12f},{sign*.26f,.17f},.018f,theme.accent);
                    }
                    return;
                case Style::Winter: case Style::Glacier:
                    if (family == 1) {
                        for(int i=0;i<3;++i) {
                            float x=(i-1)*.13f, h=(i==1?.27f:.14f);
                            bar(x,-h*.20f,.060f,h,sign*16.f,i==1?theme.secondary:theme.frame);
                            bar(x+.02f*sign,.10f,.048f,.048f,45,theme.accent);
                        }
                    } else if (family == 0) {
                        for(float a:{0.f,60.f,120.f}) bar(.011f*a/60.f,0,.38f,.023f,a,theme.glow);
                        bar(0,.012f,.075f,.075f,45,theme.accent);
                    } else if (family == 2) {
                        line({-.35f,-.06f},{-.07f,.09f},.023f,theme.frame);
                        line({-.07f,.09f},{.09f,-.03f},.023f,theme.secondary);
                        line({.09f,-.03f},{.33f,.06f},.020f,theme.frame);
                    } else {
                        bar(-.09f,.03f,.13f,.13f,45,theme.secondary);
                        bar(.11f,-.04f,.064f,.064f,45,theme.glow);
                    }
                    return;
                case Style::Magma:
                    if (family == 1) {
                        line({-.33f,-.08f},{-.09f,.085f},.045f,theme.glow);
                        line({-.09f,.085f},{.08f,-.09f},.039f,theme.accent);
                        line({.08f,-.09f},{.30f,.03f},.033f,theme.secondary);
                    } else if (family == 0) {
                        bar(0,0,.32f,.32f,45,theme.frame);
                        place(panelID,0,.012f,.18f,.18f,45,theme.accent,theme.detailOrder+1);
                    } else if (family == 2) {
                        bar(-.10f,.09f,.34f,.038f,0,theme.frame);
                        bar(.09f,-.09f,.29f,.030f,0,theme.secondary);
                        bar(-.15f,-.03f,.07f,.07f,45,theme.glow);
                    } else {
                        for(int i=0;i<3;++i) bar((i-1)*.14f,0,.044f,.15f+.04f*i,sign*36.f,i==2?theme.glow:theme.frame);
                    }
                    return;
                case Style::Stars:
                    if (family == 0) {
                        place(circleID,0,0,.48f,.063f,sign*24.f,theme.secondary,theme.inlayOrder());
                        dot(0,0,.17f,theme.glow);
                        dot(.29f,.13f,.035f,theme.accent);
                    } else if (family == 1) {
                        line({-.25f,-.09f},{-.01f,.13f},.013f,theme.secondary);
                        line({-.01f,.13f},{.21f,.03f},.013f,theme.secondary);
                        dot(-.25f,-.09f,.040f,theme.glow);dot(-.01f,.13f,.064f,theme.accent);dot(.21f,.03f,.035f,theme.glow);
                    } else if (family == 2) {
                        bar(-.08f,.035f,.20f,.023f,0,theme.glow);
                        bar(-.08f,.037f,.023f,.20f,0,theme.accent);
                        dot(.17f,-.09f,.030f,theme.secondary);
                    } else {
                        dot(-.19f,-.03f,.034f,theme.secondary);dot(.045f,.12f,.046f,theme.accent);
                        dot(.20f,-.07f,.028f,theme.glow);
                    }
                    return;
                case Style::Neon:
                    if (family == 1) {
                        for(int i=0;i<2;++i){
                            float x=-.16f+.18f*i;
                            line({x,.04f},{x+.08f,.14f},.039f,i?theme.accent:theme.secondary);
                            line({x+.08f,.14f},{x,.24f},.039f,i?theme.accent:theme.secondary);
                        }
                    } else if (family == 0) {
                        line({-.27f,.08f},{-.09f,.08f},.026f,theme.secondary);
                        line({-.09f,.08f},{.02f,.22f},.036f,theme.accent);
                        line({.02f,.22f},{.14f,.065f},.028f,theme.glow);
                    } else if (family == 2) {
                        bar(-.12f,.14f,.27f,.040f,-18,theme.secondary);
                        bar(.14f,.18f,.11f,.030f,-18,theme.accent);
                    } else {
                        bar(-.08f,.13f,.13f,.13f,45,theme.secondary);
                        bar(.10f,.14f,.060f,.060f,45,theme.accent);
                    }
                    return;
                case Style::Dark:
                    if (family == 1) {
                        for(int i=0;i<3;++i)bar((i-1)*.085f,.13f,.026f,.14f,25,i==2?theme.accent:theme.secondary);
                    } else if (family == 0) {
                        line({-.22f,.08f},{-.10f,.18f},.026f,theme.secondary);
                        line({-.10f,.18f},{.17f,.18f},.025f,theme.accent);
                        dot(.22f,.18f,.042f,theme.glow);
                    } else if (family == 2) {
                        bar(0,.12f,.38f,.023f,0,theme.secondary);
                        bar(.14f,.16f,.070f,.019f,0,theme.accent);
                    } else {
                        dot(-.09f,.13f,.060f,theme.secondary);
                        dot(.06f,.13f,.041f,theme.accent);
                    }
                    return;
                case Style::Copper:
                    if (family == 1) {
                        line({-.26f,-.06f},{-.06f,-.06f},.025f,theme.frame);
                        line({-.06f,-.06f},{.09f,.09f},.025f,theme.secondary);
                        line({.09f,.09f},{.25f,.09f},.025f,theme.secondary);
                        dot(.27f,.09f,.063f,theme.accent);
                    } else if (family == 2) {
                        for(int i=0;i<4;++i){float h=.10f+.045f*i;bar((i-1.5f)*.086f,-.09f+h/2,.045f,h,0,i==3?theme.accent:theme.secondary);}
                        bar(0,-.13f,.40f,.018f,0,theme.frame);
                    } else if (family == 3) {
                        bar(0,0,.39f,.027f,0,theme.frame);dot(-.20f,0,.07f,theme.secondary);dot(.20f,0,.06f,theme.accent);
                    } else {
                        bar(-.06f,0,.18f,.18f,45,theme.secondary);bar(.14f,0,.075f,.075f,45,theme.accent);
                    }
                    return;
                case Style::Bloom: case Style::Prism: case Style::Mint: case Style::Lime:
                case Style::Inferno: case Style::Solar: case Style::Classic: return;
            }
        }
        switch (theme.pattern) {
            case Style::ZodiacCobalt: case Style::ZodiacNeon: case Style::ZodiacRuins: case Style::ZodiacEmber: case Style::Depressed: case Style::Harbor: case Style::Canyon: case Style::Foundry: case Style::Dusk: case Style::Noir: return;
            case Style::Neon: {
                float const cx = alternate ? -0.11f : 0.09f;
                // An acid-coloured disc with a violet crescent and a diagonal highlight.
                place(circleID, cx, 0.14f, 0.31f, 0.31f, 0.f, "-68a0.70a-0.65a1a1", theme.inlayOrder());
                place(circleID, cx + 0.035f, 0.16f, 0.205f, 0.205f, 0.f, "88a0.86a-0.02a1a1");
                place(panelID, cx + 0.025f, 0.161f, 0.095f, 0.029f, -48.f, "-65a0.75a-0.65a1a1", theme.detailOrder + 1);
                bar(cx - 0.173f, 0.18f, 0.071f, 0.023f, -48.f, "-43a0.48a0a1a1");
                break;
            }
            case Style::Dark: {
                // Chamfered instrument line and recessed white pilot on graphite.
                place(panelID, 0.004f, 0.126f, 0.47f, 0.16f, 0.f, "0a0a-0.83a1a1", theme.inlayOrder());
                line({-0.21f, 0.09f}, {-0.15f, 0.151f}, 0.022f, theme.secondary);
                line({-0.15f, 0.151f}, {0.075f, 0.151f}, 0.022f, theme.secondary);
                place(circleID, 0.163f, 0.126f, 0.099f, 0.099f, 0.f, "0a0a-0.68a1a1");
                place(circleID, 0.163f, 0.126f, 0.048f, 0.048f, 0.f, theme.glow, theme.detailOrder + 1);
                break;
            }
            case Style::Bloom: case Style::Prism: case Style::Mint: case Style::Lime:
                case Style::Inferno: case Style::Solar: case Style::Classic:
                break; // Uses the structure perimeter in appendClassic.
            case Style::Copper: {
                // A recessed meter and a separate vertical calibration strip.
                place(panelID, -0.033f, 0.004f, 0.58f, 0.36f, 0.f, "-174a0.75a-0.90a1a1", theme.inlayOrder());
                bar(0.307f, 0.006f, 0.016f, 0.31f, 0.f, theme.frame);
                for (int i = -1; i <= 1; ++i) {
                    bar(0.329f, i * 0.106f, i == 0 ? 0.060f : 0.040f, 0.019f, 0.f, theme.glow);
                }
                // A left-aligned three-step readout with a separate terminal on each row.
                for (int row = 0; row < 3; ++row) {
                    float const y = -0.11f + 0.115f * row;
                    float const length = 0.46f - 0.095f * row;
                    bar(-0.275f + length * 0.5f, y, length, 0.050f, 0.f,
                        row == 2 ? theme.secondary : theme.accent);
                    bar(-0.275f + length + 0.055f, y, 0.047f, 0.047f, 45.f, theme.secondary);
                }
                break;
            }
            case Style::Winter: case Style::Glacier: {
                float const cx = alternate ? -0.085f : 0.085f;
                float const sign = alternate ? -1.f : 1.f;
                place(panelID, cx, 0.f, 0.30f, 0.30f, 45.f, "-148a0.69a-0.48a1a1", theme.inlayOrder());
                line({-0.34f * sign, -0.16f}, {-0.19f * sign, -0.24f}, 0.018f, theme.frame);
                line({-0.19f * sign, -0.24f}, {-0.04f * sign, -0.19f}, 0.018f, theme.frame);
                line({cx + 0.057f * sign, 0.176f}, {cx + 0.137f * sign, 0.096f}, 0.018f, theme.accent);
                bar(cx, 0.103f, 0.138f, 0.138f, 45.f, theme.accent);
                bar(cx - 0.103f, 0.f, 0.138f, 0.138f, 45.f, theme.glow);
                bar(cx + 0.103f, 0.f, 0.138f, 0.138f, 45.f, theme.frame);
                bar(cx, -0.103f, 0.138f, 0.138f, 45.f, theme.secondary);
                bar(-2.55f * cx, 0.072f, 0.090f, 0.090f, 45.f, theme.glow);
                bar(-3.35f * cx, -0.045f, 0.037f, 0.037f, 45.f, theme.accent);
                break;
            }
            case Style::Magma: {
                place(panelID, 0.f, 0.f, 0.62f, 0.32f, 0.f, "4a0.79a-0.71a1a1", theme.inlayOrder());
                for (int sign : {-1, 1}) {
                    bar(sign * 0.31f, 0.f, 0.039f, 0.34f, 0.f, theme.frame);
                    place(circleID, sign * 0.31f, sign * 0.106f, 0.037f, 0.037f, 0.f, theme.accent);
                }
                float const tilt = alternate ? 25.f : -25.f;
                for (int i = 0; i < 4; ++i) {
                    auto color = i == (alternate ? 2 : 1) ? theme.accent : (i % 2 ? theme.glow : theme.secondary);
                    bar(-0.19f + 0.125f * i, 0.f, 0.060f, 0.23f, tilt, color);
                }
                bar(0.f, -0.185f, 0.59f, 0.032f, 0.f, theme.frame);
                bar(0.f, 0.185f, 0.59f, 0.032f, 0.f, theme.frame);
                break;
            }
            case Style::Stars: {
                float const sign = alternate ? 1.f : -1.f;
                // A tilted planetary ring behind the foreground disc, opposite the constellation.
                place(circleID, 0.211f, 0.190f * sign, 0.21f, 0.044f, -22.f * sign, theme.secondary, theme.inlayOrder());
                place(circleID, 0.211f, 0.190f * sign, 0.096f, 0.096f, 0.f, theme.glow, theme.frameOrder + 3);
                place(circleID, -0.12f, 0.15f * sign, 0.147f, 0.147f, 0.f, "-112a0.57a-0.52a1a1", theme.inlayOrder());
                std::array<CCPoint, 4> const stars{CCPoint{-0.31f, 0.035f * sign}, {-0.12f, 0.15f * sign},
                                                   {0.06f, -0.115f * sign}, {0.28f, -0.015f * sign}};
                for (size_t i = 0; i < stars.size(); ++i) {
                    auto const p = stars[i];
                    if (i) {
                        auto const q = stars[i - 1];
                        float const dx = p.x - q.x, dy = p.y - q.y;
                        float const turn = std::atan2(-dy, dx) * 180.f / std::numbers::pi_v<float>;
                        bar((p.x + q.x) / 2, (p.y + q.y) / 2, std::hypot(dx, dy) - 0.055f,
                            0.020f, turn, theme.secondary);
                    }
                    float const diameter = i == 1 ? 0.089f : 0.055f;
                    place(i == 1 ? panelID : circleID, p.x, p.y, diameter, diameter, 45.f, theme.accent);
                }
                place(circleID, 0.22f, 0.19f * sign, 0.032f, 0.032f, 0.f, theme.glow);
                break;
            }
            case Style::Synthwave: {
                float const cx = alternate ? -0.09f : 0.09f;
                // Perspective lines converge under the lowest band of the sun.
                for (int i : {-1, 0, 1}) {
                    line({cx * 0.3f + i * 0.085f, -0.194f},
                         {cx * 0.3f + i * 0.235f, -0.321f}, 0.014f, "-98a0.61a-0.27a1a1");
                }
                bar(cx * 0.3f, -0.215f, 0.34f, 0.016f, 0.f, theme.secondary);
                bar(cx * 0.3f, -0.278f, 0.49f, 0.016f, 0.f, "-77a0.60a-0.25a1a1");
                // Chords of a sunset disc, with wider gaps towards the horizon.
                bar(cx, 0.156f, 0.18f, 0.050f, 0.f, theme.accent);
                bar(cx, 0.100f, 0.29f, 0.050f, 0.f, theme.accent);
                bar(cx, 0.042f, 0.34f, 0.050f, 0.f, "2a0.57a0a1a1");
                bar(cx, -0.021f, 0.35f, 0.043f, 0.f, theme.glow);
                bar(cx, -0.085f, 0.30f, 0.032f, 0.f, theme.glow);
                bar(cx, -0.145f, 0.20f, 0.022f, 0.f, theme.secondary);
                bar(-2.2f * cx, -0.10f, 0.145f, 0.022f, 0.f, theme.secondary);
                bar(-2.7f * cx, -0.156f, 0.12f, 0.018f, 0.f, theme.frame);
                break;
            }
        }
    }

    void appendLights(std::string& objects, GameObject* block, CCPoint position, CCSize size,
                      structure::Neighbors n, float angle, Theme const& theme, CCSize glowSize,
                      CCSize cornerSize, float panelWidth, float circleWidth, int glowOrder,
                      int detailOrder, FinishIndex& finishes) {
        bool const dark = theme.pattern == Style::Dark;
        float const side = std::min(size.width, size.height);
        if (theme.flatSilhouette()) {
            if (!(n.left && n.right && n.top && n.bottom))
                appendPattern(objects,block,position,{0,0},side,angle,theme,panelWidth,circleWidth,finishes,side,!n.connected());
            return;
        }
        float const halfW = 0.5f * size.width / side, halfH = 0.5f * size.height / side;
        auto place = [&](int id, int order, float x, float y, CCSize scale,
                         float rotation, std::string_view hsv) {
            auto offset = offsetPosition({0, 0}, x * side, y * side, angle);
            auto world = block->getPosition() + offset;
            if (!finishes.claim(id, order, positionKey(block, world), scale, angle + rotation)) return;
            appendDecoration(objects, block, id, position + offset, 1.f, order,
                             hsv, scale, angle + rotation);
        };

        // The bottom of sprite 503 is the bright edge. Its local +Y points inward.
        float const depth = theme.depth;
        float const centerX = halfW - depth * 0.5f, centerY = halfH - depth * 0.5f;
        auto light = [&](int dx, int dy) {
            float const turn = std::atan2(-float(dx), -float(dy)) * 180.f / std::numbers::pi_v<float>;
            float const length = dx ? size.height : size.width;
            place(glowID, glowOrder, dx * centerX, dy * centerY,
                  {length / glowSize.width, depth * side / glowSize.height}, turn,
                  theme.glow);
        };
        if (!n.left) light(-1, 0);
        if (!n.right) light(1, 0);
        if (!n.bottom) light(0, -1);
        if (!n.top) light(0, 1);

        // The cell diagonally across from the opening owns the whole inside join.
        float const unit = side / panelWidth;
        for (int dx : {-1, 1}) for (int dy : {-1, 1}) {
            if (!n.insideCorners[structure::Neighbors::cornerIndex(dx, dy)]) continue;
            float const stroke = theme.rim;
            place(panelID, glowOrder - 1, dx * (halfW - stroke * 0.5f), dy * (halfH - stroke * 0.5f),
                  {unit * stroke, unit * stroke}, 0.f,
                  theme.frame);
            float const turn = std::atan2(float(dx), float(dy)) * 180.f / std::numbers::pi_v<float> - 135.f;
            place(cornerGlowID, glowOrder, dx * centerX, dy * centerY,
                  {depth * side / cornerSize.width, depth * side / cornerSize.height}, turn, theme.glow);
        }

        if (theme.pattern == Style::Copper) {
            for (int dx : {-1, 1}) for (int dy : {-1, 1}) {
                if ((dx < 0 ? n.left : n.right) || (dy < 0 ? n.bottom : n.top)) continue;
                // A diagonal copper strap spans the two rails at an exposed corner.
                place(panelID, detailOrder, dx * (halfW - 0.115f), dy * (halfH - 0.115f),
                      {unit * 0.225f, unit * 0.048f}, dx * dy * 45.f, theme.secondary);
            }
            if (!n.top && !n.left) {
                // A signal trace leaves the upper rail and ends at a copper contact.
                place(panelID, detailOrder, -halfW + 0.265f, halfH - 0.081f,
                      {unit * 0.021f, unit * 0.082f}, 0.f, theme.frame);
                place(panelID, detailOrder, -halfW + 0.305f, halfH - 0.162f,
                      {unit * 0.119f, unit * 0.021f}, 45.f, theme.frame);
                place(panelID, detailOrder, -halfW + 0.427f, halfH - 0.202f,
                      {unit * 0.166f, unit * 0.021f}, 0.f, theme.frame);
                place(panelID, detailOrder, -halfW + 0.534f, halfH - 0.202f,
                      {unit * 0.053f, unit * 0.053f}, 45.f, theme.secondary);
            }
            if (!n.bottom && !n.left) {
                auto anchor = offsetPosition({0, 0}, (-halfW + 0.5f) * side, (-halfH + 0.34f) * side, angle);
                appendPattern(objects, block, position, anchor, side, angle, theme, panelWidth, circleWidth, finishes, side);
            } else if (n.left && n.right && !n.top) {
                int const slot = motifSlot(position,side,theme.style);
                if (slot==1 || slot==4 || slot==6)
                    appendPattern(objects,block,position,{0,0},side*.80f,angle,theme,panelWidth,circleWidth,finishes,side);
            }
            return;
        }
        bool const vertical = (n.top || n.bottom) && !(n.left && n.right) &&
                              ((n.top && n.bottom) || !(n.left || n.right));
        if (!(n.left && n.right && n.bottom && n.top)) {
            // Leave room for the existing rivets and end caps on exposed corners.
            bool const hasEndCap = !theme.hasPattern() && !(n.left && n.right) && !(n.top && n.bottom);
            CCPoint const anchor = hasEndCap
                ? offsetPosition({0, 0}, (n.right ? 0.16f : -0.16f) * side, 0.f, angle)
                : CCPoint{0, 0};
            appendPattern(objects, block, position, anchor, hasEndCap ? 0.83f * side : side,
                          angle + (vertical && theme.pattern != Style::Synthwave ? -90.f : 0.f), theme, panelWidth, circleWidth, finishes, side);
            if (theme.pattern == Style::Synthwave && (n.left || n.right) && !vertical) {
                // Adjacent cells sample the same end height, forming one distant ridgeline.
                auto const column=static_cast<int64_t>(std::floor(position.x/side+.0001f));
                auto const row=static_cast<int64_t>(std::floor(position.y/side+.0001f));
                constexpr float ridge[]{-.23f,-.32f,-.29f,-.18f,-.31f,-.25f,-.33f};
                auto h=[&](int64_t x){return ridge[((x+row)%7+7)%7];};
                float const x0=n.left?-.5f:-.38f, x1=n.right?.5f:.38f;
                float const dy=h(column+1)-h(column), dx=x1-x0;
                place(panelID, detailOrder,(x0+x1)*.5f,(h(column)+h(column+1))*.5f,
                      {unit*std::hypot(dx,dy),unit*.017f},
                      std::atan2(-dy,dx)*180.f/std::numbers::pi_v<float>,"-94a0.65a-0.40a1a1");
            }
            if (theme.hasPattern()) return;
            auto dash = [&](float along, float across, float length, float width,
                            float tilt, std::string_view color) {
                place(panelID, detailOrder, vertical ? -across : along, vertical ? along : across,
                      {unit * length, unit * width}, tilt + (vertical ? -90.f : 0.f), color);
            };
            if ((n.left != n.right) && (n.top != n.bottom)) {
                float const hx = n.left ? -1.f : 1.f;
                float const vy = n.bottom ? -1.f : 1.f;
                float const x = -hx * 0.07f, y = -vy * 0.07f;
                auto const trace = dark ? "0a0a-0.60a1a1" : "-75a0.56a-0.29a1a1";
                auto const contact = dark ? "0a0a-0.12a1a1" : "85a0.34a0a1a1";
                place(panelID, detailOrder, x + hx * 0.16f, y,
                      {unit * 0.32f, unit * 0.034f}, 0.f, trace);
                place(panelID, detailOrder, x, y + vy * 0.13f,
                      {unit * 0.034f, unit * 0.26f}, 0.f, trace);
                place(panelID, detailOrder, x, y, {unit * 0.067f, unit * 0.067f},
                      dark ? 0.f : 45.f, contact);
            } else if (motifSlot(position,side,theme.style)%3 == 1) {
                dash(.04f,-.15f,.23f,.021f,0.f,theme.secondary);
            } else if (motifSlot(position,side,theme.style)%3 == 2) {
                dash(-.13f,-.12f,.074f,.025f,-38.f,theme.secondary);
                dash(-.045f,-.12f,.074f,.025f,-38.f,theme.accent);
            } else if (dark) {
                // A fine etched track with a short silver contact and a second offset tick.
                dash(-0.08f, -0.09f, 0.38f, 0.029f, 0.f, "0a0a-0.64a1a1");
                dash(0.17f, -0.09f, 0.080f, 0.043f, 0.f, "0a0a-0.12a1a1");
                dash(-0.19f, -0.16f, 0.12f, 0.024f, 0.f, "0a0a-0.52a1a1");
            } else {
                // Parallel magenta and lime tracks run down the purple face.
                dash(-0.04f, -0.10f, 0.40f, 0.045f, 0.f, "-75a0.56a-0.29a1a1");
                dash(-0.14f, -0.17f, 0.16f, 0.029f, 0.f, "92a0.82a-0.16a1a1");
                dash(0.22f, -0.10f, 0.082f, 0.047f, -48.f, "85a0.34a0a1a1");
            }
        }

        if ((n.left && n.right) || (n.top && n.bottom)) return;
        float const x = n.right ? -1.f : 1.f;
        float const y = n.top ? -1.f : 1.f;
        if (dark) {
            float const diameter = side * 0.085f / circleWidth;
            place(circleID, detailOrder, x * 0.32f, y * 0.32f, {diameter, diameter},
                  0.f, "0a0a-0.23a1a1");
            float const pin = diameter * 0.60f;
            place(circleID, detailOrder, x * 0.18f, y * 0.32f, {pin, pin},
                  0.f, "0a0a-0.48a1a1");
        } else {
            place(panelID, detailOrder, x * 0.28f, y * 0.26f, {unit * 0.052f, unit * 0.22f},
                  x * y * 28.f, "85a0.34a0a1a1");
            place(panelID, detailOrder, x * 0.15f, y * 0.26f, {unit * 0.045f, unit * 0.13f},
                  x * y * 28.f, "92a0.75a-0.1a1a1");
        }
    }

    struct Slope {
        float width, height, angle;
        bool flipX, flipY;

        CCPoint offset(float x, float y) const {
            return offsetPosition({0, 0}, flipX ? -x : x, flipY ? -y : y, angle);
        }

        static Slope from(GameObject* block) {
            float const angle = block->getRotation();
            float w = std::abs(block->m_width * block->m_scaleX);
            float h = std::abs(block->m_height * block->m_scaleY);
            if (std::abs(std::remainder(angle, 90.f)) < 0.01f) {
                auto const size = block->getObjectRect().size;
                if (size.width > 0.f && size.height > 0.f) {
                    bool const swapAxes = std::lround(angle / 90.f) % 2 != 0;
                    w = swapAxes ? size.height : size.width;
                    h = swapAxes ? size.width : size.height;
                }
            }
            return {w, h, angle, block->isFlipX(), block->isFlipY()};
        }
    };

    bool isSpike(GameObject* obj) {
        if (obj->m_objectType != GameObjectType::Hazard) return false;
        switch (obj->m_objectID) {
            case 8: case 39: case 103: case 392:         // Gradient spikes
            case 216: case 217: case 218: case 458:     // Two-color spikes
            case 177: case 178: case 179:               // Ice spikes
                return true;
            default: return false;
        }
    }

    Slope spikeGeometry(GameObject* block) {
        auto size = spriteSize(block->m_objectID);
        float w = size.width*std::abs(block->m_scaleX), h = size.height*std::abs(block->m_scaleY);
        if (block->m_objectID >= 177 && block->m_objectID <= 179) w *= .68f;
        return {w,h,block->getRotation(),block->isFlipX(),block->isFlipY()};
    }

    struct SpikePlacement {
        float sx, sy, angle;
        bool flipX, flipY;
        bool matches(SpikePlacement const& other) const {
            return std::abs(sx-other.sx) < .006f && std::abs(sy-other.sy) < .006f &&
                std::abs(std::remainder(angle-other.angle,360.f)) < .011f &&
                flipX == other.flipX && flipY == other.flipY;
        }
    };
    using SpikePanels = std::multimap<PositionKey, SpikePlacement>;

    void appendSpike(std::string& out, GameObject* block, CCPoint pos, Theme const& theme,
                     CCSize sprite, CCSize gradient, CCSize corner, float panelWidth,
                     float pinWidth, SpikePanels& panels) {
        auto const g = spikeGeometry(block);
        float w = g.width, h = g.height;
        if (w <= .01f || h <= .01f) return;
        SpikePlacement pose{w/sprite.width, h/sprite.height, g.angle, g.flipX, g.flipY};
        auto key = positionKey(block,block->getPosition());
        auto [first,last] = panels.equal_range(key);
        for (auto it=first; it!=last; ++it) if (it->second.matches(pose)) return;
        panels.emplace(key,pose);

        int const base = theme.spikeOrder();
        float const unit = std::min(w,h);
        float const radius = w*h / (w + 2.f*std::hypot(w/2.f,h));
        auto triangle = [&](float scale,int z,std::string_view tint) {
            auto p = pos + g.offset(0, (radius-h*.5f)*(1.f-scale));
            appendDecoration(out,block,spikePanelID,p,1.f,base+z,tint,
                CCSize{pose.sx*scale,pose.sy*scale},g.angle,g.flipX,g.flipY);
        };
        if (theme.flatSilhouette()) {
            triangle(1.f,0,theme.face);
            return;
        }
        auto spikeRim = theme.pattern == Style::Dark ? theme.glow : theme.frame;
        if (theme.style == Style::Solar) spikeRim = theme.accent;
        if (theme.style == Style::Inferno) spikeRim = theme.secondary;
        triangle(1.f,0,spikeRim);
        triangle(.87f,1,theme.style == Style::Solar ? theme.secondary : theme.face);

        auto point = [&](float x,float y) { return g.offset(x*w,(y-.5f)*h); };
        auto glow = [&](int id,CCSize tex,float x,float width,bool mirror) {
            appendDecoration(out,block,id,pos+point(x,.125f),1.f,base+2,theme.style == Style::Solar ? theme.accent : theme.glow,
                CCSize{width*w/tex.width,.15f*h/tex.height},g.angle,g.flipX!=mirror,g.flipY);
        };
        glow(glowID,gradient,0,.50f,false);
        glow(cornerGlowID,corner,-.32f,.14f,false);
        glow(cornerGlowID,corner, .32f,.14f,true);

        int variant = motifSlot(pos,unit,theme.style);
        if (theme.style == Style::Inferno) {
            auto col = static_cast<int64_t>(std::floor(pos.x/30.f+.0001f));
            auto row = static_cast<int64_t>(std::floor(pos.y/30.f+.0001f));
            variant = static_cast<int>(2*relief::inferno::spikeMotif(col,row) + infernoSample(pos,97)%2);
        }
        float const sign = variant % 2 ? -1.f : 1.f;
        auto stroke = [&](float x1,float y1,float x2,float y2,float width,std::string_view tint) {
            auto a=point(sign*x1,y1), b=point(sign*x2,y2);
            float const dx=b.x-a.x, dy=b.y-a.y;
            float angle=std::atan2(-dy,dx)*180.f/std::numbers::pi_v<float>;
            appendDecoration(out,block,panelID,pos+(a+b)*.5f,1.f,base+3,tint,
                CCSize{std::hypot(dx,dy)/panelWidth,width*unit/panelWidth},angle);
        };
        auto star = [&](float x,float y,float diameter,std::string_view tint) {
            appendDecoration(out,block,circleID,pos+point(sign*x,y),diameter*unit/pinWidth,base+4,tint);
        };
        float const apex = .46f + .045f*(variant%4);
        switch (theme.pattern) {
            case Style::ZodiacCobalt: case Style::ZodiacNeon: case Style::ZodiacRuins: case Style::ZodiacEmber: case Style::Depressed: case Style::Harbor: case Style::Canyon: case Style::Foundry: case Style::Dusk: case Style::Noir: return;
            case Style::Bloom: case Style::Prism: case Style::Mint: case Style::Lime: break;
            case Style::Inferno:
                switch (variant / 2) {
                    case 0: // A single glass blade.
                        stroke(-.15f,.20f,.008f,.73f,.027f,theme.glow);
                        break;
                    case 1: // Two tributaries converge halfway up the spike.
                        stroke(-.19f,.19f,.018f,.42f,.044f,theme.secondary);
                        stroke(.14f,.26f,.018f,.42f,.028f,theme.glow);
                        stroke(.018f,.42f,-.018f,.64f,.023f,theme.accent);
                        break;
                    case 2: // Coals embedded low in the darker spikes.
                        star(-.11f,.23f,.074f,theme.secondary);
                        star(.055f,.31f,.04f,theme.accent);
                        break;
                    case 3:
                        stroke(-.17f,.27f,.09f,.34f,.060f,theme.glow);
                        stroke(-.09f,.36f,.055f,.40f,.029f,theme.secondary);
                        break;
                }
                break;
            case Style::Solar:
                stroke(-.14f,.22f,-.035f,.46f,.030f,theme.accent);
                break;
            case Style::Neon:
                stroke(-.19f,.24f,-.02f,apex,.050f,theme.accent);
                stroke(-.02f,apex,.12f,.32f,.038f,theme.secondary);
                break;
            case Style::Dark:
                stroke(-.11f,.24f,-.025f,apex,.031f,theme.secondary);
                star(.075f,.28f,.067f,theme.glow);
                break;
            case Style::Winter: case Style::Glacier:
                stroke(-.13f,.25f,.015f,apex+.06f,.051f,theme.secondary);
                stroke(.015f,apex+.06f,.09f,.35f,.03f,theme.accent);
                stroke(.09f,.35f,-.13f,.25f,.024f,theme.glow);
                break;
            case Style::Magma:
                stroke(-.13f,.23f,.045f,.37f,.052f,theme.accent);
                stroke(.045f,.37f,-.025f,.43f,.046f,theme.secondary);
                stroke(-.025f,.43f,.04f,apex+.05f,.033f,theme.glow);
                break;
            case Style::Stars:
                stroke(-.15f,.25f,.06f,.36f,.019f,theme.secondary);
                stroke(.06f,.36f,-.02f,apex,.019f,theme.secondary);
                star(-.15f,.25f,.055f,theme.accent);
                star(.06f,.36f,.081f,theme.accent);
                star(-.02f,apex,.052f,theme.glow);
                break;
            case Style::Synthwave:
                for (int i=0; i<3+variant%2; ++i) {
                    float half=.18f-i*.034f, y=.25f+i*.096f;
                    stroke(-half,y,half,y,.041f,i<2 ? theme.secondary : theme.accent);
                }
                break;
            case Style::Copper:
                stroke(-.15f,.25f,-.045f,.25f,.031f,theme.secondary);
                stroke(-.045f,.25f,.055f,.36f,.031f,theme.secondary);
                stroke(.055f,.36f,.055f,apex,.031f,theme.secondary);
                star(.055f,apex,.071f,theme.accent);
                break;
            case Style::Classic:
                stroke(-.13f,.25f,0,apex,.042f,theme.glow);
                stroke(0,apex,.13f,.25f,.03f,theme.secondary);
                star(0,.28f,.085f,theme.accent);
                break;
        }
    }

    struct ClassicEdge {
        CCPoint start, along, inward;
        float length, startTaper, endTaper;
    };

    std::vector<ClassicEdge> classicOutline(Slope g, bool ramp) {
        float const w = g.width, h = g.height;
        if (w < 0.01f || h < 0.01f) return {};
        float const x = w/2, y = h/2;
        std::vector<ClassicEdge> edges;
        auto add = [&](float px, float py, float tx, float ty, float len, float start = 0.f, float end = 0.f) {
            edges.push_back({g.offset(px, py), g.offset(tx, ty), g.offset(-ty, tx), len, start, end});
        };
        add(-x,-y, 1,0, w, ramp ? w/h : 0.f);
        add( x,-y, 0,1, h, 0.f, ramp ? h/w : 0.f);
        if (ramp) {
            float const len = std::hypot(w,h);
            add(x,y, -w/len,-h/len, len, h/w,w/h);
        } else {
            add(x,y, -1,0, w);
            add(-x,y, 0,-1, h);
        }
        return edges;
    }

    bool isThinRail(Slope g) {
        float thickness = std::min(g.width,g.height);
        return thickness > 0.f && thickness <= 3.f && std::max(g.width,g.height) >= 6.f*thickness;
    }

    Slope classicGeometry(GameObject* block, bool ramp) {
        if (ramp) return Slope::from(block);
        auto size = block->getContentSize();
        if (block->m_objectID == 1 || isFillerTile(block)) size = CCSize{30.f,30.f};
        if (block->m_objectID == 468) size = spriteSize(468);
        Slope visual{size.width * std::abs(block->m_scaleX),size.height * std::abs(block->m_scaleY),
                     block->getRotation(),false,false};
        if (isThinRail(visual)) return visual;
        if (auto cell = structureCell(block)) {
            float const side = static_cast<float>(cell->side);
            return {side, side, 0.f, false, false};
        }
        return visual;
    }

    void appendSideDetails(std::string& out, GameObject* block, CCPoint pos, Slope g, bool ramp,
                           classic::Edges const& outline, Theme const& theme, float panelWidth,
                           float circleWidth, FinishIndex& finishes) {
        if (theme.flatSilhouette()) return;
        auto const edges = classicOutline(g, ramp);
        if (edges.empty()) return;
        float const unit = std::min(g.width, g.height);
        // Pick the pair closest to world vertical. On slopes only the straight legs are side walls.
        bool const verticalFirst = std::abs(edges[0].along.y) > std::abs(edges[1].along.y) + 0.0001f;
        for (size_t i = verticalFirst ? 0 : 1; i < (ramp ? 2u : 4u); i += 2) {
            auto const& edge = edges[i];
            auto const world = block->getPosition() + edge.start;
            auto const spans = outline.exposed(world.x, world.y, edge.along.x, edge.along.y,
                edge.inward.x, edge.inward.y, edge.length, block->m_editorLayer, block->m_editorLayer2);
            for (auto span : spans) {
                // Reserve the full depth at sloping tips so even the stroke corners stay inside.
                float const lo = std::max(static_cast<float>(span.from), edge.startTaper * unit * .23f);
                float const hi = std::min(static_cast<float>(span.to), edge.length - edge.endTaper * unit * .23f);
                float const run = hi - lo;
                if (run < unit * .16f) continue;
                int const count = static_cast<int>(std::clamp(std::round(run / unit), 1.f, 64.f));
                float const pitch = run / count;
                float const size = std::min(unit, pitch);
                for (int k = 0; k < count; ++k) {
                    auto mid = edge.start + edge.along * (lo + (k + .5f) * pitch);
                    // Sample just inside the wall to keep both sides of the same column distinct.
                    auto const seed = pos + mid + edge.inward * (.12f * unit);
                    int const variant = theme.style == Style::Inferno ? static_cast<int>(infernoSample(seed,101)%8)
                        : (motifSlot(seed, unit, theme.style) + (edge.inward.x > 0 ? 3 : 0)) % 8;
                    float const sign = variant & 1 ? -1.f : 1.f;
                    auto point = [&](float t, float depth) {
                        return mid + edge.along * (t * size * sign) + edge.inward * (depth * unit);
                    };
                    auto place = [&](int id, CCPoint offset, float length, float width, float turn, std::string_view tint) {
                        if (!finishes.claim(id, theme.sideOrder(), positionKey(block, block->getPosition() + offset))) return;
                        float const sprite = id == circleID ? circleWidth : panelWidth;
                        appendDecoration(out, block, id, pos + offset, 1.f, theme.sideOrder(), tint,
                                         CCSize{length / sprite, width / sprite}, turn);
                    };
                    auto stroke = [&](float a, float da, float b, float db, float weight, std::string_view tint) {
                        auto p = point(a, da), q = point(b, db);
                        float const dx = q.x - p.x, dy = q.y - p.y;
                        float const turn = std::atan2(-dy, dx) * 180.f / std::numbers::pi_v<float>;
                        place(panelID, (p + q) * .5f, std::hypot(dx,dy), size * weight, turn, tint);
                    };
                    auto stud = [&](float t, float depth, float diameter, std::string_view tint) {
                        place(circleID, point(t,depth), size * diameter, size * diameter, 0.f, tint);
                    };
                    float const tip = .16f + .035f * (variant % 4);
                    switch (theme.pattern) {
                        case Style::ZodiacCobalt: case Style::ZodiacNeon: case Style::ZodiacRuins: case Style::ZodiacEmber: case Style::Depressed: case Style::Harbor: case Style::Canyon: case Style::Foundry: case Style::Dusk: case Style::Noir: return;
                        case Style::Bloom: case Style::Prism: case Style::Mint: case Style::Lime: break;
                        case Style::Inferno:
                            if (variant < 3) {
                                stroke(-tip,.08f,-.03f,.17f,.041f,theme.glow);
                                stroke(-.03f,.17f,.14f,.12f,.023f,theme.secondary);
                            } else if (variant < 5) {
                                stroke(-.16f,.09f,.05f,.09f,.039f,theme.secondary);
                                stud(.14f,.105f,.041f,theme.accent);
                            } else if (variant == 5) {
                                stroke(-.12f,.10f,-.06f,.16f,.032f,theme.glow);
                            }
                            break;
                        case Style::Solar:
                            if (variant % 3 == 0) {
                                stroke(-.17f,.105f,.04f,.105f,.033f,theme.accent);
                                stroke(.08f,.105f,.14f,.105f,.022f,theme.secondary);
                            }
                            break;
                        case Style::Neon:
                            stroke(-tip,.105f,-.04f,.17f,.044f,theme.secondary);
                            stroke(-.04f,.17f,.12f,.105f,.042f,theme.accent);
                            if (variant >= 4) stroke(.13f,.17f,.23f,.128f,.029f,theme.accent);
                            break;
                        case Style::Dark:
                            stroke(-tip,.12f,.035f,.12f,.032f,theme.secondary);
                            if (variant % 3) stroke(.09f,.12f,.185f,.12f,.033f,theme.accent);
                            else stud(.14f,.12f,.055f,theme.glow);
                            break;
                        case Style::Winter: case Style::Glacier:
                            stroke(-tip,.085f,.08f,.18f,.044f,theme.secondary);
                            stroke(.08f,.18f,.20f,.11f,.03f,theme.accent);
                            if (variant >= 4) stroke(-.15f,.16f,-.04f,.191f,.022f,theme.glow);
                            break;
                        case Style::Magma:
                            for (int j = 0; j < 2 + variant % 2; ++j) {
                                float const t = -.14f + .12f * j;
                                stroke(t,.085f,t+.072f,.166f + .013f*(j%2),.045f,
                                       j == variant % 2 ? theme.accent : theme.secondary);
                            }
                            break;
                        case Style::Stars:
                            stroke(-tip,.09f,.045f,.17f,.016f,theme.secondary);
                            stud(-tip,.09f,.051f,theme.glow);
                            stud(.045f,.17f,.058f,theme.accent);
                            if (variant >= 4) stud(.21f,.116f,.037f,theme.accent);
                            break;
                        case Style::Synthwave:
                            stroke(-tip,.098f,.13f,.098f,.039f,theme.secondary);
                            stroke(-.16f,.145f,.045f,.145f,.032f,theme.glow);
                            if (variant % 3) stroke(-.12f,.187f,-.035f,.187f,.024f,theme.accent);
                            break;
                        case Style::Copper:
                            stroke(-tip,.098f,-.035f,.098f,.029f,theme.secondary);
                            stroke(-.035f,.098f,.055f,.165f,.028f,theme.secondary);
                            stroke(.055f,.165f,.17f,.165f,.028f,theme.secondary);
                            stud(.17f,.165f,.061f,theme.accent);
                            break;
                        case Style::Classic:
                            stroke(-tip,.105f,.19f,.105f,.039f,theme.secondary);
                            stroke(-.12f,.142f,.105f,.142f,.026f,theme.glow);
                            stroke(variant % 3 ? -.12f : .105f,.112f,
                                   variant % 3 ? -.12f : .105f,.182f,.04f,theme.accent);
                            break;
                    }
                }
            }
        }
    }

    void appendClassic(std::string& out, GameObject* block, CCPoint pos, Slope g, bool ramp,
                       structure::Neighbors n, classic::Edges const& selection, Theme const& theme,
                       int decorationID, float detailScale, float panelWidth, CCSize triangle, CCSize gradient, CCSize corner,
                       float pinWidth) {
        auto const edges = classicOutline(g, ramp);
        if (edges.empty()) return;
        int const base = theme.frameOrder;
        int const slot = motifSlot(pos,std::min(g.width,g.height),theme.style);
        float const unit = std::min(g.width, g.height);
        CCSize const sprite = ramp ? triangle : CCSize{panelWidth, panelWidth};
        appendDecoration(out, block, ramp ? slopePanelID : panelID, pos, 1.f, base, theme.face,
            CCSize{g.width/sprite.width, g.height/sprite.height}, g.angle, g.flipX, g.flipY);

        std::array<std::vector<classic::Span>, 4> gaps;
        auto angleOf = [](CCPoint dir) { return std::atan2(-dir.y, dir.x) * 180.f / std::numbers::pi_v<float>; };
        for (size_t i = 0; i < edges.size(); ++i) {
            auto const& e = edges[i];
            auto const world = block->getPosition() + e.start;
            gaps[i] = selection.exposed(world.x, world.y, e.along.x, e.along.y, e.inward.x, e.inward.y,
                                        e.length, block->m_editorLayer, block->m_editorLayer2);
            float const angle = angleOf(e.along);
            bool const mirrored = e.along.x * e.inward.y - e.along.y * e.inward.x < 0.f;
            auto piece = [&](float t, float d, float w, float h, int order, std::string_view tint,
                             bool wedge = false, bool falling = false) {
                if (w < 0.001f || h < 0.001f) return;
                auto const where = pos + e.start + e.along*t + e.inward*d;
                CCSize const size = wedge ? triangle : CCSize{panelWidth, panelWidth};
                appendDecoration(out, block, wedge ? slopePanelID : panelID, where, 1.f, order, tint,
                                 CCSize{w/size.width,h/size.height}, angle, wedge && falling, wedge && mirrored);
            };
            // At either sloping tip the available band height is linear in distance from the vertex.
            // Splitting there gives exact rectangular and triangular pieces, including partial joins.
            auto band = [&](float lo, float hi, float depth, int order, std::string_view tint) {
                float const a = depth * e.startTaper, b = e.length - depth * e.endTaper;
                std::array cuts{lo, std::clamp(a,lo,hi), std::clamp(b,lo,hi), hi};
                auto height = [&](float t) {
                    if (t < a) return t / e.startTaper;
                    if (t > b) return (e.length - t) / e.endTaper;
                    return depth;
                };
                for (size_t k = 1; k < cuts.size(); ++k) {
                    float const left = cuts[k-1], right = cuts[k], w = right-left;
                    if (w < 0.001f) continue;
                    float const h0 = height(left), h1 = height(right), h = std::min(h0,h1);
                    float const mid = (left+right)*0.5f;
                    piece(mid, h/2, w, h, order, tint);
                    piece(mid, (h0+h1)/2, w, std::abs(h1-h0), order, tint, true, h1<h0);
                }
            };
            for (auto span : gaps[i]) {
                float const lo = static_cast<float>(span.from), hi = static_cast<float>(span.to);
                if (i == 2) {
                    // A soft reflection sits under the bevel. The quarter gradients fade the
                    // shortened ends on a ramp while adjacent horizontal sections meet flush.
                    float const depth = unit*0.39f;
                    float const a = std::max(lo, depth*e.startTaper);
                    float const b = std::min(hi, e.length-depth*e.endTaper);
                    if (b > a + 0.001f) {
                        float const tip = ramp ? std::min(unit*0.12f, (b-a)*0.25f) : 0.f;
                        auto reflection = [&](int id, CCSize size, float left, float right, bool flipX) {
                            auto mid = pos + e.start + e.along*((left+right)/2) + e.inward*(depth/2);
                            appendDecoration(out,block,id,mid,1.f,base+1,"-140a0.57a-0.47a1a1",
                                CCSize{(right-left)/size.width,depth/size.height},angle,flipX,mirrored);
                        };
                        if (tip > 0.f) {
                            reflection(cornerGlowID,corner,a,a+tip,false);
                            reflection(cornerGlowID,corner,b-tip,b,true);
                        }
                        reflection(glowID,gradient,a+tip,b-tip,false);
                    }
                }
                band(lo,hi, unit*0.13f, base+2, theme.secondary);
                band(lo,hi, unit*0.072f, base+3, theme.frame);
                band(lo,hi, unit*0.028f, base+4, theme.glow);
                if (i == 2 && hi-lo > unit*0.65f) {
                    // A pair of offset brass inlays follows the upper rail or the diagonal.
                    float const d = unit*0.050f;
                    float const first = std::max(lo, e.startTaper * (d+unit*0.011f));
                    float const last = std::min(hi, e.length - e.endTaper*(d+unit*0.011f));
                    float const mid = (first+last)*0.5f;
                    if (last-first > unit*0.45f) {
                        if (slot==0 || slot==4) {
                            piece(mid,d,unit*.35f,unit*.022f,base+5,theme.accent);
                        } else if (slot==2 || slot==6) {
                            for(int k=-1;k<=1;++k) piece(mid+unit*k*.079f,d,unit*.036f,unit*.024f,base+5,theme.accent);
                        } else if (slot==1 || slot==5) {
                            piece(mid-unit*.06f,d,unit*.16f,unit*.022f,base+5,theme.accent);
                            piece(mid+unit*.092f,d,unit*.06f,unit*.022f,base+5,theme.accent);
                        }
                    }
                }
            }
        }
        for (int dx : {-1,1}) for (int dy : {-1,1}) {
            if (!n.insideCorners[structure::Neighbors::cornerIndex(dx,dy)]) continue;
            auto patch = [&](float width, int order, std::string_view tint) {
                auto p = g.offset(dx*(g.width-width)/2, dy*(g.height-width)/2);
                appendDecoration(out, block, panelID, pos+p, 1.f, order, tint,
                                 CCSize{width/panelWidth,width/panelWidth}, g.angle);
            };
            patch(unit*0.13f,base+2,theme.secondary);
            patch(unit*0.072f,base+3,theme.frame);
            patch(unit*0.028f,base+4,theme.glow);
        }

        // Key-pattern corners mark the two ends of a platform and the right angle of a ramp.
        for (size_t i : {1u,3u}) {
            if (i >= edges.size()) continue;
            auto const& edge = edges[i];
            auto const& prev = edges[i-1];
            if (gaps[i].empty() || gaps[i-1].empty() || gaps[i].front().from > 0.001 ||
                gaps[i-1].back().to < prev.length-0.001 ||
                gaps[i].front().to < unit*0.40f || prev.length-gaps[i-1].back().from < unit*0.40f) continue;
            CCPoint const u = prev.along * -1.f, v = edge.along;
            auto local = [&](float x, float y) { return pos + edge.start + u*(unit*x) + v*(unit*y); };
            auto segment = [&](float x, float y, float w, float h, std::string_view tint) {
                appendDecoration(out,block,panelID,local(x,y),1.f,base+5,tint,
                                 CCSize{w*unit/panelWidth,h*unit/panelWidth},angleOf(u));
            };
            if ((slot+i)%3==0) {
                segment(.25f,.17f,.20f,.028f,theme.frame);
                segment(.20f,.23f,.10f,.022f,theme.accent);
            } else if ((slot+i)%3==1) {
                segment(.20f,.22f,.025f,.16f,theme.frame);
                segment(.255f,.26f,.11f,.025f,theme.accent);
            } else {
            segment(0.296f,0.188f,0.172f,0.026f,theme.frame);
            segment(0.219f,0.222f,0.026f,0.093f,theme.frame);
            segment(0.186f,0.256f,0.080f,0.026f,theme.frame);
            }
            if (decorationID == classicDefaultID) {
                float const diameter = unit * std::clamp(detailScale*0.075f,0.023f,0.095f);
                appendDecoration(out,block,decorationID,local(0.358f,0.188f),diameter/pinWidth,
                                 theme.detailOrder,theme.accent);
            }
        }
    }

    void appendSlope(std::string& output, GameObject* block, CCPoint pos, Slope slope,
                     Theme const& theme, bool hasPanel, int frameOrder, int glowOrder, int detailOrder,
                     CCSize triangle, CCSize gradient, float pinWidth, float panelWidth, FinishIndex& finishes) {
        bool const dark = theme.pattern == Style::Dark;
        float const w = slope.width, h = slope.height;
        if (w < 0.01f || h < 0.01f) return;
        float const diagonal = std::hypot(w, h);
        // Incenter of the triangle with its right angle at (+w/2, -h/2).
        float const radius = w * h / (w + h + diagonal);
        auto const inner = slope.offset(w * 0.5f - radius, -h * 0.5f + radius);
        if (theme.flatSilhouette()) {
            if (!hasPanel) appendDecoration(output,block,slopePanelID,pos,1.f,frameOrder,theme.face,
                CCSize{w/triangle.width,h/triangle.height},slope.angle,slope.flipX,slope.flipY);
            appendPattern(output,block,pos,inner,2.f*radius,slope.angle,theme,panelWidth,pinWidth,finishes,std::min(w,h));
            return;
        }
        if (!hasPanel) {
            appendDecoration(output, block, slopePanelID, pos, 1.f, frameOrder,
                theme.frame,
                CCSize{w / triangle.width, h / triangle.height}, slope.angle, slope.flipX, slope.flipY);
            float const inset = theme.hasPattern() ? theme.rim * 1.8f : (dark ? 0.10f : 0.17f);
            appendDecoration(output, block, slopePanelID, pos + inner * inset, 1.f, frameOrder + 1,
                theme.face,
                CCSize{w * (1.f-inset) / triangle.width, h * (1.f-inset) / triangle.height},
                slope.angle, slope.flipX, slope.flipY);
        }
        // The full-depth strip fits between the two triangular ends of the diagonal band.
        float const depth = radius * (theme.hasPattern() ? 2.8f * theme.depth : (dark ? 0.65f : 0.9f));
        float const start = depth * w / h;
        float const end = diagonal - depth * h / w;
        float const mid = (start + end) * 0.5f;
        auto const normal = slope.offset(h / diagonal, -w / diagonal);
        auto const strip = slope.offset(-w * 0.5f + mid * w / diagonal,
                                       -h * 0.5f + mid * h / diagonal) + normal * (depth * 0.5f);
        auto const key = [&](CCPoint offset) { return positionKey(block, block->getPosition() + offset); };
        float const turn = std::atan2(normal.x, normal.y) * 180.f / std::numbers::pi_v<float>;
        CCSize const stripScales{(end - start) / gradient.width, depth / gradient.height};
        if (finishes.claim(glowID, glowOrder, key(strip), stripScales, turn)) {
            appendDecoration(output, block, glowID, pos + strip, 1.f, glowOrder,
                theme.glow, stripScales, turn);
        }
        auto const tangent = slope.offset(w / diagonal, h / diagonal);
        // At each tip the available depth grows linearly from zero up to the strip depth.
        // Place a solid triangular point, then inward-facing gradients clipped to the leg.
        auto finishTip = [&](CCPoint tip, CCPoint direction, float length) {
            // Use finer sections near the vertex, where the available depth changes fastest.
            constexpr std::array fractions{0.08f, 0.12f, 0.17f, 0.23f, 0.30f, 0.38f,
                                           0.47f, 0.57f, 0.67f, 0.78f, 0.89f, 1.f};
            float previous = 0.f;
            for (float fraction : fractions) {
                bool const point = previous == 0.f;
                float const height = depth * (point ? fraction : previous);
                float const width = length * (fraction - previous);
                auto const offset = tip + direction * (length * (previous + fraction) * 0.5f)
                                        + normal * (height * 0.5f);
                auto const sprite = point ? triangle : gradient;
                int const id = point ? slopePanelID : glowID;
                CCSize const scales{width / sprite.width, height / sprite.height};
                if (finishes.claim(id, glowOrder, key(offset), scales, turn)) {
                    bool const flipX = point && direction.x * normal.y - direction.y * normal.x < 0.f;
                    appendDecoration(output, block, id, pos + offset, 1.f, glowOrder,
                                     theme.glow, scales, turn, flipX);
                }
                previous = fraction;
            }
        };
        finishTip(slope.offset(-w * 0.5f, -h * 0.5f), tangent, start);
        finishTip(slope.offset(w * 0.5f, h * 0.5f), tangent * -1.f, diagonal - end);
        float const motifAngle = std::atan2(-tangent.y, tangent.x) * 180.f / std::numbers::pi_v<float>;
        appendPattern(output, block, pos, inner, 2.f * radius, motifAngle, theme, panelWidth, pinWidth, finishes, std::min(w,h));
        if (theme.hasPattern()) return;
        if (finishes.claim(circleID, detailOrder, key(inner))) {
            appendDecoration(output, block, circleID, pos + inner, radius * 0.28f / pinWidth,
                             detailOrder, dark ? "0a0a-0.23a1a1" : "85a0.34a0a1a1");
        }
        // Keep the stripe and its end contact within the incircle at every aspect ratio.
        for (int i : {0, 1}) {
            auto const offset = inner + normal * (radius * 0.46f) + tangent * (radius * (i ? 0.32f : -0.20f));
            if (!finishes.claim(panelID, detailOrder, key(offset))) continue;
            appendDecoration(output, block, panelID, pos + offset, 1.f, detailOrder,
                i ? (dark ? "0a0a-0.12a1a1" : "85a0.34a0a1a1")
                  : (dark ? "0a0a-0.52a1a1" : "-75a0.56a-0.29a1a1"),
                CCSize{radius * (i ? 0.18f : 0.68f) / panelWidth, radius * 0.1f / panelWidth}, turn);
        }
    }

    // A clipped polygon can produce multiple triangles at the same center. Retain their
    // scale and pose so an upgrade or a second press can add only the missing pieces.
    struct FacetIndex {
        struct Pose { float sx, sy, angle; bool flipX; int id = slopePanelID; uint64_t groupKey=0; GameObject* original=nullptr; };
        std::multimap<std::pair<int,PositionKey>, Pose> pieces;

        struct Coverage { size_t found = 0, total = 0; };
        Coverage* checking = nullptr;
        std::map<std::string,cocos2d::ccHSVValue,std::less<>> savedTints;
        bool hasSavedLights=false;
        std::unordered_set<GameObject*> retired, kept;

        void index(GameObject* obj,uint64_t groupKey=0,bool light=false) {
            if (obj->isFlipY()) return;
            hasSavedLights |= light;
            pieces.emplace(std::pair{obj->m_zOrder,positionKey(obj,obj->getPosition())},
                           Pose{std::abs(obj->m_scaleX),std::abs(obj->m_scaleY),obj->getRotation(),obj->isFlipX(),obj->m_objectID,groupKey,light?obj:nullptr});
        }

        Pose const* find(int order, PositionKey key, Pose pose) const {
            auto [x,y,layer,layer2] = key;
            for (int dx : {-1,0,1}) for (int dy : {-1,0,1}) {
                auto [first,last] = pieces.equal_range({order,{x+dx,y+dy,layer,layer2}});
                for (auto it = first; it != last; ++it) {
                    auto const& p = it->second;
                    if (p.id == pose.id && p.groupKey == pose.groupKey && p.flipX == pose.flipX && std::abs(p.sx-pose.sx) < .001f &&
                        std::abs(p.sy-pose.sy) < .001f &&
                        std::abs(std::remainder(p.angle-pose.angle,360.f)) < .02f) {
                        return &p;
                    }
                }
            }
            return nullptr;
        }

        bool contains(int order, PositionKey key, Pose pose) const {return find(order,key,pose)!=nullptr;}

        // Only replace a saved piece with the original layers, group, geometry and palette.
        void retire(int order,PositionKey key,Pose pose,std::string_view tint) {
            if(!hasSavedLights) return;
            auto* old=find(order,key,pose);
            if(!old || !old->original || kept.contains(old->original)) return;
            auto* color=old->original->m_baseColor;
            if(!color || color->getColorMode()!=whiteChannel || !color->m_usesHSV) return;
            auto it=savedTints.find(tint);
            if(it==savedTints.end()) {
                auto value=GameToolbox::hsvFromString(std::string(tint).c_str(),"a");
                it=savedTints.emplace(tint,value).first;
            }
            auto const hsv=color->m_hsv, expected=it->second;
            if(hsv.absoluteBrightness==expected.absoluteBrightness && hsv.absoluteSaturation==expected.absoluteSaturation &&
               std::abs(std::remainder(hsv.h-expected.h,360.f))<.01f &&
               std::abs(hsv.s-expected.s)<.002f && std::abs(hsv.v-expected.v)<.002f)
                retired.insert(old->original);
        }

        bool claim(int order, PositionKey key, Pose pose) {
            if (checking) ++checking->total;
            if (auto* saved=find(order,key,pose)) {
                if(!checking && saved->original) kept.insert(saved->original);
                if (checking) ++checking->found;
                return false;
            }
            if (checking) return false;
            pieces.emplace(std::pair{order,key},pose);
            return true;
        }
    };

    auto trianglePieces(CCPoint a, CCPoint b, CCPoint c, CCSize triangle) {
        return geometry::trianglePieces<FacetIndex::Pose>(a,b,c,triangle);
    }

    // All marks are non-solid native sprites. Use their complete poses so concentric
    // cuts and crossing teeth survive serialization and a second press of Decor.
    constexpr int haloID=3828, flareID=3969, ringID=3636, pulseID=1006;

    struct DetailBrush {
        std::string& out;
        GameObject* source;
        CCPoint saved;
        Theme const& theme;
        FacetIndex& pieces;
        float square, circle;

        int baseOrder=0;
        std::string_view groupList{};
        uint64_t groupKey=0;
        bool retireOnly=false;

        void sprite(int id,CCSize native,CCPoint p,float w,float h,float turn,std::string_view tint,int layer,bool flipX=false) {
            if (w < .018f || h < .018f) return;
            int order=(baseOrder?baseOrder:theme.accentOrder())+layer;
            bool zodiacRim=theme.zodiac() && baseOrder==theme.zodiacHaloOrder();
            bool effect=baseOrder==theme.effectOrder() && layer<=6;
            auto retire=[&] {
                pieces.retire(order,positionKey(source,source->getPosition()+p),
                              {w/native.width,h/native.height,turn,flipX,id,groupKey},tint);
            };
            if((effect || zodiacRim) && (id==1011 || id==glowID || id==cornerGlowID || id==haloID || id==flareID)) {
                retire();
                bool outer=id==1011 || id==cornerGlowID || ((zodiacRim || layer==0) && id==haloID);
                float factor=outer ? .40f : .61f;
                float oldW=w, oldH=h;
                h*=factor;
                if(id==cornerGlowID || id==haloID || id==flareID) w*=factor;
                // Keep the bright edge (or the bright corner of 504) on the original contour.
                if(id==1011 || id==glowID) p=p+offsetPosition({0,0},0,(h-oldH)*.5f,turn);
                if(id==cornerGlowID) p=p+offsetPosition({0,0},(oldW-w)*.5f,(h-oldH)*.5f,turn);
                if(outer && (!zodiacRim || layer!=2)) tint=theme.style==Style::PolarGradient?theme.face:relief::material(theme).body;
            }
            if(retireOnly) {retire();return;}
            CCSize scale{w/native.width,h/native.height};
            if (!pieces.claim(order,positionKey(source,source->getPosition()+p),{scale.width,scale.height,turn,flipX,id,groupKey})) return;
            appendDecoration(out,source,id,saved+p,1.f,order,tint,scale,turn,flipX,false,groupList);
        }
        void place(int id,CCPoint p,float w,float h,float turn,std::string_view tint,int layer) {
            float size=id==circleID?circle:square;
            sprite(id,{size,size},p,w,h,turn,tint,layer);
        }
        void line(CCPoint a, CCPoint b, float weight, std::string_view tint, int layer=0) {
            float dx=b.x-a.x, dy=b.y-a.y;
            place(panelID,(a+b)*.5f,std::hypot(dx,dy),weight,
                  std::atan2(-dy,dx)*180.f/std::numbers::pi_v<float>,tint,layer);
        }
        void dot(CCPoint p,float d,std::string_view tint,int layer=0) {
            place(circleID,p,d,d,0.f,tint,layer);
        }
    };

    enum class TrimKind { None, Orb, Saw, Portal, Speed, Ridge };
    struct ObjectTrim {
        TrimKind kind;
        ridges::Profile const* ridge = nullptr;
    };
    constexpr int fringeOrder = -500;
    bool generatedFringe(GameObject* object) {
        return object->m_objectID >= 18 && object->m_objectID <= 21 && object->m_isNoTouch &&
               object->m_zOrder <= fringeOrder &&
               (fringeOrder - object->m_zOrder) % 32 < static_cast<int>(styles::themes.size());
    }

    ObjectTrim objectTrim(GameObject* object) {
        if (generatedFringe(object)) return {TrimKind::None};
        if (auto ridge = ridges::forID(object->m_objectID)) {
            if (ridge == &ridges::original[0]) {
                // The editor can select any of three native frames for the full pit.
                constexpr char const* names[] = {"pit_01_001.png","pit_02_001.png","pit_03_001.png"};
                auto* cache = CCSpriteFrameCache::sharedSpriteFrameCache();
                auto const* defaultName = ObjectToolbox::sharedState()->intKeyToFrame(object->m_objectID);
                for (int i=0; i<3; ++i) {
                    if (defaultName && std::string_view(defaultName) == names[i]) ridge = &ridges::original[i];
                    auto* frame = cache->spriteFrameByName(names[i]);
                    if (frame && object->isFrameDisplayed(frame)) { ridge = &ridges::original[i]; break; }
                }
            }
            return {TrimKind::Ridge, ridge};
        }
        using enum GameObjectType;
        switch (object->m_objectType) {
            case YellowJumpRing: case PinkJumpRing: case GravityRing: case GreenRing:
            case RedJumpRing: case DropRing: case CustomRing: case DashRing:
            case GravityDashRing: case SpiderOrb: case TeleportOrb: return {TrimKind::Orb};
            case InverseGravityPortal: case NormalGravityPortal: case GravityTogglePortal:
            case ShipPortal: case CubePortal: case BallPortal: case UfoPortal: case WavePortal:
            case RobotPortal: case SpiderPortal: case SwingPortal: case TeleportPortal:
            case InverseMirrorPortal: case NormalMirrorPortal: case RegularSizePortal:
            case MiniSizePortal: case DualPortal: case SoloPortal: return {TrimKind::Portal};
            default: break;
        }
        // Native saw families, including the black, outlined, scythe and gear blades.
        switch(object->m_objectID) {
            // Standalone teleport exits can be classified as decorations.
            case 747: case 749: case 2064: case 2902: return {TrimKind::Portal};
            case 200: case 201: case 202: case 203: case 1334: return {TrimKind::Speed};
            case 88: case 89: case 98: case 154: case 155: case 156:
            case 183: case 184: case 185: case 186: case 187: case 188:
            case 397: case 398: case 399: case 678: case 679: case 680:
            case 740: case 741: case 742: case 1619: case 1620: case 1702:
            case 1705: case 1706: case 1707: case 1708: case 1709: case 1710:
            case 1734: case 1735: case 1736: return {TrimKind::Saw};
            default: return {TrimKind::None};
        }
    }

    Slope roundGeometry(GameObject* source) {
        auto size=spriteSize(source->m_objectID);
        // Some blades are assembled from partial frames or an empty placeholder.
        float diameter=std::max({size.width,size.height,source->getContentSize().width,
                                 source->getContentSize().height,2.f*source->m_objectRadius});
        if(diameter<5.f)diameter=30.f;
        return {diameter*std::abs(source->m_scaleX),diameter*std::abs(source->m_scaleY),
                source->getRotation(),source->isFlipX(),source->isFlipY()};
    }

    Slope sourceGeometry(GameObject* source, ObjectTrim trim, bool ramp, bool spike) {
        if (trim.kind == TrimKind::Orb || trim.kind == TrimKind::Saw) return roundGeometry(source);
        if (trim.kind == TrimKind::None) return spike ? spikeGeometry(source) : classicGeometry(source,ramp);
        auto size = spriteSize(source->m_objectID);
        return {size.width * std::abs(source->m_scaleX), size.height * std::abs(source->m_scaleY),
                source->getRotation(), source->isFlipX(), source->isFlipY()};
    }

    struct LightSprites {
        CCSize corner=spriteSize(cornerGlowID);
        CCSize halo=spriteSize(haloID), flare=spriteSize(flareID), ring=spriteSize(ringID);
        CCSize strip=spriteSize(glowID), smallGlow=spriteSize(1292), wideGlow=spriteSize(1011);
    };

    void roundTrim(DetailBrush& brush,Slope g,TrimKind kind,LightSprites const& tex,bool glow) {
        auto const& t=brush.theme;
        float unit=std::min(g.width,g.height);
        bool orb=kind==TrimKind::Orb;
        float phase=(relief::sample(std::llround(brush.saved.x),std::llround(brush.saved.y),int(t.style))%36)*.017453293f;
        auto polar=[&](float angle,float r){return g.offset(std::cos(angle)*r*g.width,std::sin(angle)*r*g.height);};
        if (orb) {
            // Leave the actionable center and dash direction visible between the arcs.
            for(int arc=0;arc<3;++arc) {
                float start=phase+arc*2.0943951f;
                for(int i=0;i<3;++i)brush.line(polar(start+i*.23f,.60f),polar(start+(i+1)*.23f,.60f),
                                               unit*.025f,i==2?t.accent:t.secondary,1);
                brush.dot(polar(start+.87f,.60f),unit*.062f,t.glow,2);
            }
        } else {
            brush.sprite(ringID,tex.ring,{0,0},g.width*.43f,g.height*.43f,g.angle,t.secondary,1);
            brush.dot({0,0},unit*.105f,t.accent,2);
            for(int i=0;i<5;++i){
                float a=phase+i*1.2566371f;
                brush.line(polar(a,.115f),polar(a+.21f,.28f),unit*.023f,t.frame,2);
                brush.dot(polar(a+.21f,.285f),unit*.038f,t.accent,2);
            }
        }
        for(int i=0;i<(orb?3:5);++i){
            float a=phase+i*(orb?2.0943951f:1.2566371f);
            auto p=polar(a,orb?.595f:.285f);
            brush.sprite(haloID,tex.halo,p,unit*.46f,unit*.46f,0,t.glow,4);
            if(glow) brush.sprite(flareID,tex.flare,p,unit*.23f,unit*.23f,0,t.accent,6);
        }
    }

    CCPoint ridgePoint(Slope g, ridges::Profile const& ridge, ridges::Point p, float inset) {
        float x = (p.x + .5f) / ridge.width - .5f;
        float y = .5f - (std::lerp(float(p.y), float(ridge.base), inset) + .5f) / ridge.height;
        return g.offset(g.width*x, g.height*y);
    }

    // These four native decorations already have the fading tips seen behind black pits.
    class PitBackings {
        struct Row {
            int angle, phase, pitch, scaleY, layer, layer2, depth, order, base;
            int64_t across;
            uint64_t groups;
            auto operator<=>(Row const&) const = default;
        };
        struct Piece { CCPoint offset; FacetIndex::Pose pose; };
        struct Tile {
            Row row;
            int64_t cell;
            CCPoint along, up;
            float pitch, scaleY, baseline, angle;

            Piece fringe(int span, int index, CCSize native) const {
                constexpr float heights[] = {19, 25, 30, 34, 37, 40};
                float width = pitch * span * (span < 3 ? .92f : .76f);
                float height = scaleY * heights[span-1];
                auto offset = along * (pitch * (.5f * (span-1) - index)) + up * (baseline + .5f * height);
                return {offset,{width/native.width,height/native.height,angle,false,fringeID(span),row.groups}};
            }
        };

        std::map<Row,ridges::Runs> rows;
        std::map<ZLayer,FacetIndex> existing, placed;
        CCSize sizes[4] = {spriteSize(18),spriteSize(19),spriteSize(20),spriteSize(21)};

        static int fringeID(int span) { return span >= 4 ? 18 : 22 - span; }

        static Tile locate(GameObject* source, Theme const& theme, uint64_t groups) {
            // Reversing the outward normal also reverses the row axis on a ceiling.
            int angle = static_cast<int>(std::lround(source->getRotation()*100)) % 36000;
            angle = (angle + 36000 + (source->isFlipY() ? 18000 : 0)) % 36000;
            double rad = angle * std::numbers::pi / 18000.;
            double dx = std::cos(rad), dy = -std::sin(rad);
            auto center = source->getPosition();
            float pitch = 30.f * std::abs(source->m_scaleX), scaleY = std::abs(source->m_scaleY);
            auto tick = std::llround(32 * (center.x*dx+center.y*dy) / pitch);
            int phase = static_cast<int>((tick % 32 + 32) % 32);
            auto const& profile = *ridges::forID(source->m_objectID);
            float baseline = spriteSize(source->m_objectID).height * scaleY * (.5f - (profile.base+.5f)/profile.height);
            int order = fringeOrder - static_cast<int>(theme.style);
            int sourceOrder = source->getObjectZOrder();
            if (sourceOrder <= order) order -= 32 * (1 + (order-sourceOrder)/32);
            Row row{angle,phase,static_cast<int>(std::lround(pitch*100)),static_cast<int>(std::lround(scaleY*1000)),
                    source->m_editorLayer,source->m_editorLayer2,static_cast<int>(source->getObjectZLayer()),order,
                    static_cast<int>(std::lround(baseline*100)),std::llround((-center.x*dy+center.y*dx)*100),groups};
            return {row,(tick-phase)/32,{float(dx),float(dy)},{float(-dy),float(dx)},pitch,scaleY,baseline,angle*.01f};
        }

    public:
        void index(GameObject* obj) {
            existing[obj->getObjectZLayer()].index(obj,Membership(obj).signature());
        }

        void select(GameObject* source, Theme const& theme) {
            if (std::abs(source->m_scaleX) < .001f || std::abs(source->m_scaleY) < .001f) return;
            auto tile = locate(source,theme,Membership(source).signature());
            auto previous = existing.find(source->getObjectZLayer());
            if (previous != existing.end()) {
                // An earlier selection may have covered only part of the current strip.
                for (int span=1; span<=6; ++span) for (int i=0; i<span; ++i) {
                    auto piece = tile.fringe(span,i,sizes[fringeID(span)-18]);
                    if (previous->second.contains(tile.row.order,positionKey(source,source->getPosition()+piece.offset),piece.pose))
                        return;
                }
            }
            rows[tile.row].add(tile.cell);
        }

        void paint(DetailBrush& brush) {
            if (rows.empty() || std::abs(brush.source->m_scaleX) < .001f || std::abs(brush.source->m_scaleY) < .001f) return;
            auto tile = locate(brush.source,brush.theme,brush.groupKey);
            auto row = rows.find(tile.row);
            if (row == rows.end()) return;
            int span = row->second.spanStartingAt(tile.cell);
            if (!span) return;
            auto [offset,pose] = tile.fringe(span,0,sizes[fringeID(span)-18]);
            auto layer = brush.source->getObjectZLayer();
            if (!placed[layer].claim(tile.row.order,positionKey(brush.source,brush.source->getPosition()+offset),pose)) return;
            auto tint = brush.theme.pattern == Style::Stars ? "-78a0.18a0a1a1" : brush.theme.glow;
            appendDecoration(brush.out,brush.source,pose.id,brush.saved+offset,1.f,tile.row.order,tint,
                             CCSize{pose.sx,pose.sy},pose.angle,false,false,brush.groupList,layer,true);
        }
    };

    void ridgeTrim(DetailBrush& brush, Slope g, ridges::Profile const& ridge, LightSprites const& tex, bool glow) {
        auto const& t = brush.theme;
        float unit = std::min(g.width, g.height);
        auto const crest = ridge.crest;
        auto tallest = std::min_element(crest.begin(),crest.end(),[](auto a,auto b){return a.y < b.y;});
        auto peak=ridgePoint(g,ridge,*tallest,.44f);
        brush.sprite(haloID,tex.halo,peak,unit*.41f,unit*.41f,0,t.glow,4);
        for (size_t i=1; i<crest.size(); ++i) {
            auto a = crest[i-1], b = crest[i];
            bool rising = a.y > b.y;
            auto inside = ridgePoint(g,ridge,b,.17f);
            brush.line(ridgePoint(g,ridge,a,.17f),inside,unit*.025f,rising?t.glow:t.secondary,2);
            if (!rising || i+1 == crest.size() || b.y >= crest[i+1].y || b.y > ridge.base*.53f) continue;
            // Inset facets stop above the base and leave the original silhouette visible.
            auto foot = ridgePoint(g,ridge,{(a.x+2*b.x)/3,b.y},.80f);
            brush.line(foot,ridgePoint(g,ridge,b,.31f),unit*.043f,t.frame,1);
            brush.dot(foot,unit*.045f,t.accent,3);
            if (glow) brush.sprite(haloID,tex.halo,ridgePoint(g,ridge,b,.44f),unit*.41f,unit*.41f,0,t.glow,4);
            if (&crest[i] == &*tallest) {
                float width = 2.f*std::min(b.x-a.x,crest[i+1].x-b.x)*g.width/ridge.width;
                float height = (ridge.base-b.y)*g.height/ridge.height;
                auto base = ridgePoint(g,ridge,b,.90f);
                auto at = [&](float x,float y) { return base + g.offset(x*width,y*height*.74f); };
                auto stroke = [&](float x,float y,float u,float v,float w,std::string_view tint) {
                    brush.line(at(x,y),at(u,v),w*std::min(width,height),tint,3);
                };
                auto dot = [&](float x,float y,float d,std::string_view tint) {
                    brush.dot(at(x,y),d*std::min(width,height),tint,3);
                };
                accents::spike(t,relief::sample(std::llround(brush.saved.x),std::llround(brush.saved.y),unsigned(t.style))%2,stroke,dot);
            }
        }
        brush.line(ridgePoint(g,ridge,crest.front(),1.f),ridgePoint(g,ridge,crest.back(),1.f),unit*.029f,t.secondary,1);
    }

    void portalTrim(DetailBrush& brush, Slope g, bool speed, LightSprites const& tex, bool glow) {
        auto const& t = brush.theme;
        float unit = std::min(g.width,g.height);
        auto point = [&](float x,float y) { return g.offset(x*g.width,y*g.height); };
        for (float sign : {-1.f,1.f}) {
            if (speed) {
                // Short corner brackets above and below the native speed arrows.
                brush.line(point(-.43f,sign*.46f),point(-.33f,sign*.58f),unit*.041f,t.frame,1);
                brush.line(point(-.33f,sign*.58f),point(.14f,sign*.58f),unit*.035f,t.secondary,2);
                brush.line(point(.20f,sign*.58f),point(.34f,sign*.58f),unit*.025f,t.glow,3);
            } else {
                // Two open arcs following the tall portal. Keep the entire center clear.
                for (float side : {-1.f,1.f}) {
                    auto shoulder = point(side*.56f,sign*.28f);
                    auto elbow = point(side*.42f,sign*.46f);
                    brush.line(shoulder,elbow,unit*.047f,t.frame,1);
                    brush.line(elbow,point(side*.18f,sign*.548f),unit*.032f,t.glow,2);
                    brush.line(point(side*.59f,sign*.23f),point(side*.61f,sign*.16f),unit*.022f,t.secondary,2);
                }
            }
            auto lamp = point(speed?.40f:0.f,sign*.56f);
            brush.dot(lamp,unit*.083f,t.frame,2);
            brush.dot(lamp,unit*.04f,t.accent,3);
            brush.sprite(haloID,tex.halo,lamp,unit*.54f,unit*.54f,0,t.glow,4);
            if (glow) {
                brush.sprite(flareID,tex.flare,lamp,unit*.22f,unit*.22f,0,t.accent,6);
            }
        }
        // The style emblem fits in the side gap between the two halves of the frame.
        bool reverse = relief::sample(std::llround(brush.saved.x),std::llround(brush.saved.y),unsigned(t.style))%2;
        float size = unit*(speed?.34f:.44f);
        auto center = point(reverse?-.70f:.70f,0);
        auto at = [&](float x,float y) { return center + g.offset(x*size,y*size); };
        auto stroke = [&](float x,float y,float u,float v,float w,std::string_view tint,int z=0) {
            brush.line(at(x,y),at(u,v),w*size,tint,2+z);
        };
        auto dot = [&](float x,float y,float d,std::string_view tint,int z=0) {
            brush.dot(at(x,y),d*size,tint,2+z);
        };
        accents::emblem(t,true,reverse,stroke,dot);
    }

    // Seat the small fittings inside the face. The incircle also fits flipped and shallow slopes.
    void insetLight(DetailBrush& brush,Slope g,bool ramp,LightSprites const& tex,uint32_t seed) {
        auto const& t=brush.theme;
        if(t.pattern==Style::Stars) return;
        float unit=std::min(g.width,g.height);
        float radius=ramp ? g.width*g.height/(g.width+g.height+std::hypot(g.width,g.height)) : unit*.5f;
        CCPoint center=ramp ? g.offset(g.width*.5f-radius,radius-g.height*.5f) : CCPoint{0,0};
        float side=(seed&1) ? 1.f : -1.f;
        auto at=[&](float x,float y){return center+g.offset(side*x*radius,y*radius);};
        auto line=[&](float x,float y,float u,float v,float width,std::string_view color,int layer) {
            brush.line(at(x,y),at(u,v),width*radius,color,layer);
        };
        auto lamp=[&](float x,float y,float size) {
            auto p=at(x,y);
            brush.sprite(haloID,tex.halo,p,size*radius,size*radius,0,t.glow,4);
            brush.dot(p,.072f*radius,t.accent,5);
        };
        if(t.realistic() || t.zodiac()) {
            // Small reflections along the scene leave the landscape and the Zodiac emblems readable.
            float y=(seed&2) ? .52f : -.50f;
            line(.15f,y,.46f,y,.033f,t.secondary,3);
            lamp(.49f,y,.35f);
            if(seed%3==0) line(.22f,y+.08f,.34f,y+.08f,.025f,t.accent,4);
        } else if((seed>>2)%3==0) {
            // A recessed, crosshatched pane with a narrow lit bevel.
            auto pane=[&](float x,float y){return at(.26f+(x-y)*.23f,-.05f+(x+y)*.23f);};
            auto p=pane(0,0);
            brush.place(panelID,p,.66f*radius,.66f*radius,g.angle+45.f,t.frame,1);
            brush.place(panelID,p,.56f*radius,.56f*radius,g.angle+45.f,t.secondary,2);
            for(float v:{-.54f,0.f,.54f}) {
                brush.line(pane(v,-.86f),pane(v,.86f),.025f*radius,t.face,3);
                brush.line(pane(-.86f,v),pane(.86f,v),.025f*radius,t.face,3);
            }
            brush.line(pane(-1,1),pane(1,1),.045f*radius,t.accent,4);
            lamp(-.44f,-.17f,.42f);
        } else if((seed>>2)%3==1) {
            // Two traces run to a recessed socket with a bright rim.
            line(-.64f,-.34f,-.31f,-.34f,.048f,t.secondary,2);
            line(-.31f,-.34f,-.12f,-.15f,.048f,t.secondary,2);
            line(-.12f,-.15f,.35f,-.15f,.048f,t.glow,3);
            line(.01f,-.27f,.26f,-.27f,.026f,t.accent,4);
            auto p=at(.47f,-.15f);
            brush.dot(p,.24f*radius,t.glow,3);
            brush.dot(p,.16f*radius,t.face,4);
            lamp(-.64f,-.34f,.40f);
        } else {
            line(-.55f,.32f,.09f,.32f,.077f,t.frame,2);
            for(int i=0;i<3;++i) {
                float x=-.51f+.17f*i;
                line(x,.27f,x+.102f,.42f,.044f,i==2?t.accent:t.glow,4);
            }
            lamp(.30f,.33f,.36f);
        }
    }

    // Draw from the exposed contour inward. A thin hot core sits over a wide soft band.
    void luminousEdges(DetailBrush& brush,Slope g,bool ramp,bool spike,classic::Edges const& perimeter,LightSprites const& tex,bool extra) {
        auto const& t=brush.theme;
        float unit=std::min(g.width,g.height);
        if(unit<.05f)return;
        if(spike) {
            auto point=[&](float x,float y){return g.offset(x*g.width,(y-.5f)*g.height);};
            for(int side:{-1,1}) {
                auto p=point(side*.22f,.16f),q=point(0,.69f);
                for(int i=0;i<(extra?3:1);++i) {
                    auto star=point(side*(.22f-.071f*i),.16f+.165f*i);
                    brush.sprite(haloID,tex.halo,star,unit*.39f,unit*.39f,0,t.glow,4);
                }
                brush.line(p,q,unit*.021f,t.accent,5);
            }
            brush.sprite(flareID,tex.flare,point(0,.66f),unit*.32f,unit*.32f,0,t.accent,6);
            return;
        }
        auto edges=classicOutline(g,ramp);
        std::array<std::vector<classic::Span>,4> visible;
        for(size_t i=0;i<edges.size();++i) {
            auto const& e=edges[i];
            auto world=brush.source->getPosition()+e.start;
            visible[i]=perimeter.exposed(world.x,world.y,e.along.x,e.along.y,e.inward.x,e.inward.y,e.length,
                                         brush.source->m_editorLayer,brush.source->m_editorLayer2);
        }
        for(size_t i=0;i<edges.size();++i) {
            auto const& e=edges[i];
            auto const& spans=visible[i];
            auto world=brush.source->getPosition()+e.start;
            float angle=std::atan2(e.inward.x,e.inward.y)*180.f/std::numbers::pi_v<float>;
            auto point=[&](float along,float depth){return e.start+e.along*along+e.inward*depth;};
            for(auto span:spans){
                auto band=[&](float inset,float depth,std::string_view tint,int layer){
                    float lo=std::max<float>(span.from,e.startTaper*(inset+depth));
                    float hi=std::min<float>(span.to,e.length-e.endTaper*(inset+depth));
                    if(hi>lo)brush.sprite(glowID,tex.strip,point((lo+hi)*.5f,inset+depth*.5f),hi-lo,depth,angle,tint,layer);
                };
                float middle=float((span.from+span.to)*.5), width=float(span.to-span.from);
                if (t.aero()) {
                    band(0,.040f*unit,t.accent,2);
                    band(.033f*unit,(extra?.12f:.055f)*unit,t.glow,3);
                    continue;
                }
                if (t.style == Style::Tabby) {
                    band(0, .022f * unit, t.frame, 2);
                    band(.022f * unit, (extra ? .10f : .03f) * unit, t.glow, 3);
                    continue;
                }
                if (t.style == Style::BlackBlizzard) {
                    // Silver trim only on the exposed contour of the black casing.
                    band(0, .025f * unit, t.accent, 2);
                    band(.025f * unit, (extra ? .12f : .045f) * unit, t.secondary, 3);
                    continue;
                }
                if(!t.zodiac()) {
                    float depth=unit*(t.realistic() ? .18f : .26f);
                    auto tint=t.realistic()?t.frame:t.secondary;
                    brush.sprite(1011,tex.wideGlow,point(middle,-depth*.5f),width,depth,angle+180.f,
                                 tint,0);
                    size_t prev=(i+edges.size()-1)%edges.size();
                    auto const& last=edges[prev];
                    if(span.from<.001 && !visible[prev].empty() && visible[prev].back().to>last.length-.001) {
                        auto bisector=last.inward+e.inward;
                        if(std::abs(last.along.x*e.along.x+last.along.y*e.along.y)<.001f) {
                            float turn=std::atan2(bisector.x,bisector.y)*180.f/std::numbers::pi_v<float>-135.f;
                            brush.sprite(cornerGlowID,tex.corner,e.start+bisector*(-depth*.5f),depth,depth,turn,tint,0);
                        } else {
                            brush.sprite(haloID,tex.halo,e.start,depth*2.f,depth*2.f,0,tint,0);
                        }
                    }
                    band(.012f*unit,.055f*unit,t.accent,2);
                }
                if(extra) {
                    band(.04f*unit,.26f*unit,t.glow,3);
                    band(.05f*unit,.095f*unit,t.accent,4);
                }
                float depth=.16f*unit;
                float lo=std::max<float>(span.from,e.startTaper*(depth+.04f*unit)+.05f*unit);
                float hi=std::min<float>(span.to,e.length-e.endTaper*(depth+.04f*unit)-.05f*unit);
                if(hi-lo<unit*.25f)continue;
                if(!t.realistic() && !t.zodiac() && t.pattern!=Style::Stars && e.inward.y<-.25f) {
                    brush.line(point(lo,depth),point(hi,depth),unit*.018f,t.secondary,2);
                }
                int stars=static_cast<int>(std::clamp(std::round((hi-lo)/unit),1.f,20.f));
                auto seed=relief::sample(std::llround(world.x),std::llround(world.y),419+int(t.style));
                if(!extra && (t.zodiac() || t.pattern==Style::Stars || e.inward.y>-.30f || seed%5!=0))continue;
                for(int i=0;i<stars;++i) {
                    float f=(i+.31f+.10f*(seed%4))/stars;
                    auto p=point(lo+(hi-lo)*f,depth);
                    brush.sprite(haloID,tex.halo,p,.49f*unit,.49f*unit,0,t.glow,4);
                    brush.sprite(flareID,tex.flare,p,.29f*unit,.29f*unit,0,t.accent,6);
                    if(t.pattern!=Style::Stars && !t.zodiac()) brush.dot(p,.040f*unit,"0a0a0a1a1",6);
                }
            }
        }
        // Small etched panes remain visible behind the edge light on broad structures.
        auto noise=relief::sample(std::llround(brush.saved.x),std::llround(brush.saved.y),433+int(t.style));
        if(t.pattern==Style::Stars && std::all_of(visible.begin(),visible.end(),[](auto const& spans){return spans.empty();})) {
            float r=g.width*g.height/(g.width+g.height+std::hypot(g.width,g.height));
            auto center=ramp?g.offset(g.width*.5f-r,r-g.height*.5f):CCPoint{0,0};
            brush.sprite(haloID,tex.halo,center,unit*.32f,unit*.32f,0,t.secondary,1);
        }
        if (t.platformScene()) return;
        insetLight(brush,g,ramp,tex,noise);
        if(!extra || noise%3 != 0)return;
        float radius=ramp?g.width*g.height/(g.width+g.height+std::hypot(g.width,g.height)):unit*.5f;
        auto origin=ramp?g.offset(g.width*.5f-radius,radius-g.height*.5f):CCPoint{0,0};
        auto pane=[&](float x,float y){return origin+g.offset((x-y)*radius*.52f,(x+y)*radius*.52f);};
        brush.sprite(panelID,{brush.square,brush.square},origin,radius*.78f,radius*.78f,g.angle+45.f,
                     relief::material(t).plane,3);
        for(float a:{-.5f,-.17f,.17f,.5f}){
            brush.line(pane(a,-.5f),pane(a,.5f),unit*.013f,t.face,4);
            brush.line(pane(-.5f,a),pane(.5f,a),unit*.013f,t.face,4);
        }
    }

    CCPoint passageLamp(Slope g,bool ramp,bool spike,ObjectTrim trim) {
        if (trim.kind == TrimKind::Ridge) {
            auto const& profile = *trim.ridge;
            return ridgePoint(g,profile,profile.crest[profile.crest.size()/2],.72f);
        }
        if (trim.kind == TrimKind::Portal || trim.kind == TrimKind::Speed)
            return g.offset((trim.kind == TrimKind::Speed ? .40f : 0.f)*g.width,.56f*g.height);
        if (trim.kind != TrimKind::None) return g.offset((trim.kind==TrimKind::Orb?.57f:.20f)*g.width,.06f*g.height);
        if(spike)return g.offset(0,-.22f*g.height);
        if(ramp){
            float r=g.width*g.height/(g.width+g.height+std::hypot(g.width,g.height));
            return g.offset(g.width*.5f-r,r-g.height*.5f);
        }
        float u=std::min(g.width,g.height);
        return g.offset(-.16f*u,.19f*u);
    }
    void edgeAccents(DetailBrush& brush,Slope g,bool ramp,structure::Neighbors n,classic::Edges const& perimeter) {
        auto const edges=classicOutline(g,ramp);
        if (edges.empty()) return;
        auto const metal=accents::edgeFinish(brush.theme);
        float unit=std::min(g.width,g.height);
        std::array<std::vector<classic::Span>,4> gaps;
        for (size_t i=0;i<edges.size();++i) {
            auto const& e=edges[i];
            auto p=brush.source->getPosition()+e.start;
            gaps[i]=perimeter.exposed(p.x,p.y,e.along.x,e.along.y,e.inward.x,e.inward.y,e.length,
                                      brush.source->m_editorLayer,brush.source->m_editorLayer2);
        }
        auto miter = [](CCPoint a,CCPoint b) {
            return (1.f-a.x*b.x-a.y*b.y)/std::max(.00001f,std::abs(a.x*b.y-a.y*b.x));
        };
        for (size_t i=0;i<edges.size();++i) {
            size_t prev=(i+edges.size()-1)%edges.size(),next=(i+1)%edges.size();
            auto const& e=edges[i];
            bool startCorner=!gaps[prev].empty() && gaps[prev].back().to>edges[prev].length-.002;
            bool endCorner=!gaps[next].empty() && gaps[next].front().from<.002;
            auto point=[&](float t,float d){return e.start+e.along*t+e.inward*d;};
            for(auto span:gaps[i]) {
                auto bounds=[&](float depth,float width) {
                    float d=depth*unit,half=.5f*width*unit;
                    float lo=e.startTaper*(d+half),hi=e.length-e.endTaper*(d+half);
                    if(startCorner)lo=std::max(lo,d*miter(edges[prev].along,e.along));
                    if(endCorner)hi=std::min(hi,e.length-d*miter(e.along,edges[next].along));
                    return std::pair{std::max(lo,static_cast<float>(span.from)),std::min(hi,static_cast<float>(span.to))};
                };
                auto rail=[&](float depth,float width,std::string_view color) {
                    if (width<=0) return;
                    auto [a,b]=bounds(depth,width);
                    if(b>a)brush.line(point(a,depth*unit),point(b,depth*unit),width*unit,color);
                };
                rail(metal.inset,metal.rail,metal.metal);
                rail(metal.inset+.084f,metal.secondRail,metal.metal);
                float depth=metal.inset+(metal.rail?.060f:0.f);
                auto [a,b]=bounds(depth,.032f);
                if(b-a<.17f*unit)continue;
                int count=static_cast<int>(std::clamp(std::round((b-a)/unit),1.f,32.f));
                float pitch=(b-a)/count;
                for(int j=0;j<count;++j) {
                    float start=a+j*pitch;
                    auto mid=brush.saved+point(start+pitch*.5f,unit*depth);
                    auto seed=relief::sample(std::llround(mid.x*8),std::llround(mid.y*8),233+int(brush.theme.style));
                    if(seed%5 >= (metal.rail?4u:2u))continue;
                    float t=start+(.10f+.25f*((seed>>8)%17)/16.f)*pitch;
                    float len=(.21f+.33f*((seed>>16)%7)/6.f)*pitch;
                    brush.line(point(t,unit*depth),point(t+len,unit*depth),unit*.024f,metal.reflection,1);
                    if ((seed>>12)%3==0) {
                        float end=std::min(t+len+.13f*pitch,start+.97f*pitch);
                        brush.line(point(end-.056f*pitch,unit*depth),point(end,unit*depth),unit*.019f,metal.reflection,1);
                    }
                }
            }
        }
        if(ramp||!metal.rail)return;
        for(int dx:{-1,1})for(int dy:{-1,1}) {
            if(!n.insideCorners[structure::Neighbors::cornerIndex(dx,dy)])continue;
            auto corner=[&](float depth,float weight) {
                if(weight<=0)return;
                float x=dx*g.width*.5f,y=dy*g.height*.5f,d=depth*unit;
                auto p=g.offset(x-dx*d,y-dy*d);
                brush.line(g.offset(x,y-dy*d),p,weight*unit,metal.metal);
                brush.line(p,g.offset(x-dx*d,y),weight*unit,metal.metal);
            };
            corner(metal.inset,metal.rail);
            corner(metal.inset+.084f,metal.secondRail);
        }
    }

    struct LandscapeCanvas {
        DetailBrush& brush;
        CCSize triangle,halo,washSize;
        relief::Polygon const& outline;
        float left, bottom, width, height;

        relief::Point at(float x,float y) const { return {left+x*width,bottom+y*height}; }
        bool inside(relief::Point p) const {
            for (size_t i=0;i<outline.size();++i)
                if (relief::cross(outline[i],outline[(i+1)%outline.size()],p)<-.0001f) return false;
            return true;
        }
        void fill(relief::Polygon shape,std::string_view color,int layer) {
            auto clipped=relief::clip(std::move(shape),outline);
            for (size_t i=2;i<clipped.size();++i) {
                auto point=[](relief::Point p){return CCPoint{p.x,p.y};};
                for (auto const& [offset,pose] : trianglePieces(point(clipped[0]),point(clipped[i-1]),point(clipped[i]),triangle)) {
                    if (pose.sx*triangle.width<.018f || pose.sy*triangle.height<.018f) continue;
                    int order=brush.baseOrder+layer;
                    auto key=positionKey(brush.source,brush.source->getPosition()+offset);
                    auto grouped=pose;
                    grouped.groupKey=brush.groupKey;
                    if (brush.retireOnly) {
                        brush.pieces.retire(order,key,grouped,color);
                        continue;
                    }
                    if (!brush.pieces.claim(order,key,grouped)) continue;
                    appendDecoration(brush.out,brush.source,slopePanelID,brush.saved+offset,1.f,order,color,
                                     CCSize{pose.sx,pose.sy},pose.angle,pose.flipX,false,brush.groupList);
                }
            }
        }
        void poly(relief::Polygon points,std::string_view color,int layer) {
            for (auto& p:points) p=at(p.x,p.y);
            fill(std::move(points),color,layer);
        }
        void box(float x,float y,float u,float v,std::string_view color,int layer) {
            auto a=at(x,y),b=at(u,y),c=at(u,v),d=at(x,v);
            if (inside(a)&&inside(b)&&inside(c)&&inside(d)) {
                brush.place(panelID,{(a.x+c.x)*.5f,(a.y+c.y)*.5f},c.x-a.x,c.y-a.y,0,color,layer);
            } else fill({a,b,c,d},color,layer);
        }
        void segment(relief::Point a,relief::Point b,float weight,std::string_view color,int layer) {
            float dx=b.x-a.x, dy=b.y-a.y,len=std::hypot(dx,dy);
            if (len<.018f) return;
            float nx=-dy*.5f*weight/len,ny=dx*.5f*weight/len;
            relief::Polygon corners{{a.x+nx,a.y+ny},{a.x-nx,a.y-ny},{b.x-nx,b.y-ny},{b.x+nx,b.y+ny}};
            if (std::all_of(corners.begin(),corners.end(),[&](auto p){return inside(p);}))
                brush.line({a.x,a.y},{b.x,b.y},weight,color,layer);
            else fill(std::move(corners),color,layer);
        }
        void stroke(float x,float y,float u,float v,float thickness,std::string_view color,int layer) {
            segment(at(x,y),at(u,v),thickness*std::min(width,height),color,layer);
        }
        void ellipse(float x,float y,float w,float h,std::string_view color,int layer) {
            auto p=at(x,y);
            float rx=w*width*.5f, ry=h*height*.5f;
            if(inside({p.x-rx,p.y-ry}) && inside({p.x+rx,p.y-ry}) &&
               inside({p.x+rx,p.y+ry}) && inside({p.x-rx,p.y+ry})) {
                brush.place(circleID,{p.x,p.y},2*rx,2*ry,0,color,layer);
            } else {
                relief::Polygon rim;
                for(int i=0;i<16;++i) {
                    float a=i*std::numbers::pi_v<float>/8;
                    rim.push_back({p.x+rx*std::cos(a),p.y+ry*std::sin(a)});
                }
                fill(std::move(rim),color,layer);
            }
        }
        void dot(float x,float y,float d,std::string_view color,int layer) {
            auto p=at(x,y);
            float size=d*std::min(width,height),r=size*.5f;
            if (inside({p.x-r,p.y-r})&&inside({p.x+r,p.y-r})&&inside({p.x-r,p.y+r})&&inside({p.x+r,p.y+r}))
                brush.dot({p.x,p.y},size,color,layer);
        }
        // Keep the soft edge of a native gradient inside the source silhouette.
        void wash(float x,float y,float u,float v,std::string_view tint,int layer,bool top=false) {
            auto a=at(x,y), b=at(u,v);
            if (inside(a)&&inside({b.x,a.y})&&inside(b)&&inside({a.x,b.y}))
                brush.sprite(glowID,washSize,{(a.x+b.x)*.5f,(a.y+b.y)*.5f},b.x-a.x,b.y-a.y,top?180.f:0.f,tint,layer);
        }
        void bloom(float x,float y,float diameter,std::string_view color,int layer) {
            auto p=at(x,y);
            float size=diameter*std::min(width,height),r=size*.5f;
            if (inside({p.x-r,p.y-r})&&inside({p.x+r,p.y-r})&&inside({p.x-r,p.y+r})&&inside({p.x+r,p.y+r}))
                brush.sprite(haloID,halo,{p.x,p.y},size,size,0,color,layer);
        }

    };

    // The folds are level-aligned. Adjacent selected blocks clip the same band
    // at their common boundary even when one of them is a reflected slope.
    void emberFolds(LandscapeCanvas& c) {
        auto const& t=c.brush.theme;
        auto origin=c.brush.saved;
        float scale=std::max(1.f,std::ceil(std::max(c.width/(12.f*61.f),c.height/(12.f*66.f))));
        float step=61.f*scale, pitch=66.f*scale;
        float left=origin.x+c.left, bottom=origin.y+c.bottom;
        int x0=int(std::floor(left/step)), x1=int(std::floor((left+c.width)/step));
        int y0=int(std::floor((bottom-58.f*scale)/pitch)), y1=int(std::floor((bottom+c.height+9.f*scale)/pitch));
        auto panel=[&](auto a,auto b,float low,float high,std::string_view tint) {
            c.fill({{a.x,a.y+scale*low},{b.x,b.y+scale*low},{b.x,b.y+scale*high},{a.x,a.y+scale*high}},tint,1);
        };
        for (int row=y0;row<=y1;++row) {
            auto knot=[&](int col) {
                float y=(col%2==0?10.f:46.f)+8.f*relief::noise(col,row,487);
                return relief::Point{col*step-origin.x,row*pitch+y*scale-origin.y};
            };
            for (int col=x0;col<=x1;++col) {
                auto a=knot(col), b=knot(col+1);
                panel(a,b,-7.f,-1.5f,t.secondary);
                panel(a,b,-1.5f,2.f,t.frame);
                // Let one face of the fold catch the orange light. The opposite
                // face stays in shadow and the next valley is visible on slopes.
                if (a.y < b.y) panel(a,b,2.f,3.3f,t.glow);
            }
        }
    }

    // Draw once per source face. The small motifs use its local axes, while the
    // brick courses use level coordinates to continue across neighbouring faces.
    void zodiacTerrain(LandscapeCanvas& canvas, Slope g, bool ramp, bool spike,
                       classic::Edges const& perimeter, LightSprites const& light, bool strongGlow) {
        auto& brush = canvas.brush;
        auto const& t = brush.theme;
        bool const cobalt = t.style == Style::ZodiacCobalt;
        bool const neon = t.style == Style::ZodiacNeon;
        bool const ruins = t.style == Style::ZodiacRuins;
        bool const circuit = cobalt || neon;
        float const unit = std::min(g.width,g.height);
        auto const& hull = canvas.outline;
        int const slot = motifSlot(brush.saved, unit, t.style);
        auto col=static_cast<int64_t>(std::floor(brush.saved.x/unit));
        auto row=static_cast<int64_t>(std::floor(brush.saved.y/unit));
        auto seed=relief::sample(col,row,251);
        bool const bright=neon && (spike ? seed%5==0 : (col+2*row-relief::sample(0,row,181)%2)%5==0);
        auto base = bright ? t.secondary : t.face;
        if (ramp || spike) canvas.fill(hull,base,0);
        else brush.place(panelID,{0,0},g.width,g.height,g.angle,base,0);

        // On a long platform only the outer lip gets a bevel. Leave its inner
        // edge continuous where adjacent caps meet, including block–slope joins.
        auto lamp = brush;
        lamp.baseOrder=t.zodiacHaloOrder();
        struct Edge {
            CCPoint along, inward;
            float length;
            std::vector<classic::Span> spans;
        };
        std::vector<Edge> edges;
        bool hasHorizontalJoin=false;
        for (size_t i=0;i<hull.size();++i) {
            auto a=hull[i], b=hull[(i+1)%hull.size()];
            float len=std::hypot(b.x-a.x,b.y-a.y);
            CCPoint along{(b.x-a.x)/len,(b.y-a.y)/len}, inward{-along.y,along.x};
            auto world=brush.source->getPosition()+CCPoint{a.x,a.y};
            auto spans=perimeter.exposed(world.x,world.y,along.x,along.y,inward.x,inward.y,len,
                                         brush.source->m_editorLayer,brush.source->m_editorLayer2);
            if (spans.empty() && std::abs(inward.x)>.9f) hasHorizontalJoin=true;
            edges.push_back({along,inward,len,std::move(spans)});
        }
        for (size_t i=0;i<hull.size();++i) {
            auto a=hull[i], b=hull[(i+1)%hull.size()];
            CCPoint origin{a.x,a.y};
            auto const& [along,inward,length,spans]=edges[i];
            auto taper = [&](relief::Point p, relief::Point next, float sign) {
                float x=next.x-p.x,y=next.y-p.y;
                return std::max(0.f,sign*(x*along.x+y*along.y)/std::max(.0001f,x*inward.x+y*inward.y));
            };
            float const start=taper(a,hull[(i+hull.size()-1)%hull.size()],1);
            float const end=taper(b,hull[(i+2)%hull.size()],-1);
            float const angle=std::atan2(inward.x,inward.y)*180.f/std::numbers::pi_v<float>;
            bool const cap = inward.y < -.35f;
            bool const right = inward.x < -.8f;
            for (auto span : spans) {
                auto point = [&](float s,float d) { return origin+along*s+inward*d; };
                auto band = [&](int id,CCSize native,float inset,float depth,std::string_view color,int order) {
                    float lo=std::max(float(span.from),start*(inset+depth));
                    float hi=std::min(float(span.to),length-end*(inset+depth));
                    if (hi>lo) brush.sprite(id,native,point((lo+hi)*.5f,inset+depth*.5f),
                                            hi-lo,depth,angle,color,order);
                };
                // Gradient 1011 is opaque on its bottom edge. Point its fade
                // away from the collision surface and keep it below the face.
                float middle=(span.from+span.to)*.5f, width=span.to-span.from;
                float depth=unit*(neon?.19f:(ruins?.26f:.34f));
                auto outside=[&](float d,std::string_view tint,int layer) {
                    lamp.retireOnly=layer==0 && !strongGlow;
                    lamp.sprite(1011,light.wideGlow,point(middle,-d*.5f),width,d,angle+180.f,tint,layer);
                };
                if (strongGlow || brush.pieces.hasSavedLights) outside(depth*1.75f,t.frame,0);
                outside(depth,(ruins || neon)?t.frame:t.secondary,1);
                outside(depth*.34f,t.glow,2);
                auto const& previous=edges[(i+edges.size()-1)%edges.size()];
                if (span.from<.01 && !previous.spans.empty() && previous.spans.back().to>previous.length-.01) {
                    lamp.sprite(haloID,light.halo,origin,depth*2.1f,depth*2.1f,0,t.glow,1);
                    if (strongGlow || brush.pieces.hasSavedLights) {
                        auto outerLamp=lamp;
                        outerLamp.retireOnly=!strongGlow;
                        outerLamp.sprite(haloID,light.halo,origin,depth*3.2f,depth*3.2f,0,t.secondary,0);
                    }
                }
                CCSize square{brush.square,brush.square};
                if (ruins) {
                    band(glowID,canvas.washSize,0,.21f*unit,t.face,4);
                    // A chipped reveal leaves irregular notches along the masonry.
                    if (!spike && (cap || right) && width>unit*.44f) {
                        auto chipAt=[&](float f,float size) {
                            auto a=point(float(span.from)+width*f-size,0);
                            auto b=point(float(span.from)+width*f+size,0);
                            auto tip=point(float(span.from)+width*f+size*.32f,size*1.56f);
                            canvas.fill({{a.x,a.y},{b.x,b.y},{tip.x,tip.y}},t.face,5);
                            canvas.segment({a.x,a.y},{tip.x,tip.y},.018f*unit,t.frame,6);
                        };
                        chipAt(.36f,.082f*unit);
                        if (seed%3==1) chipAt(.67f,.046f*unit);
                    }
                    continue;
                }
                if (!circuit) {
                    band(1292,light.smallGlow,.06f*unit,.29f*unit,t.glow,3);
                    band(panelID,square,.075f*unit,.048f*unit,t.frame,4);
                    band(panelID,square,.26f*unit,.037f*unit,t.face,4);
                } else if (!spike && (cap || right)) {
                    // A dark metal top with a bright inner line and a diagonal
                    // fold at the start of the slab (the 2.1 perspective cap).
                    float depth=(cap?.16f:.12f)*unit;
                    band(panelID,square,0,depth,bright?t.glow:t.secondary,2);
                    band(1292,light.smallGlow,depth,.26f*unit,bright?t.face:t.glow,3);
                    band(panelID,square,depth-.018f*unit,.024f*unit,t.accent,4);
                    float lo=std::max(float(span.from),start*depth);
                    float hi=std::min(float(span.to),length-end*depth);
                    if (hi-lo>unit*.42f) {
                        // Fold a visible corner back into the face. The cap and
                        // the wall meet at a diagonal like the native 3DL blocks.
                        brush.line(point(lo+.03f*unit,.014f*unit),point(lo+.17f*unit,depth),
                                   .025f*unit,t.accent,4);
                        if (cobalt && cap && slot%3!=2) {
                            float mid=(lo+hi)*.5f;
                            for (float offset : {-.105f,.10f})
                                brush.line(point(mid+(offset-.05f)*unit,.038f*unit),
                                           point(mid+(offset+.02f)*unit,.112f*unit),
                                           .050f*unit,t.accent,4);
                        }
                    }
                }
                band(panelID,square,0,.032f*unit,t.accent,5);
            }
        }

        float radius=.5f*unit;
        CCPoint center{0,0};
        if (ramp) {
            radius=g.width*g.height/(g.width+g.height+std::hypot(g.width,g.height));
            center=g.offset(g.width*.5f-radius,radius-g.height*.5f);
        } else if (spike) {
            radius=g.width*g.height/(g.width+2.f*std::hypot(g.width*.5f,g.height));
            center=g.offset(0,radius-g.height*.5f);
        }
        auto at=[&](float x,float y) { return center+g.offset(x*radius,y*radius); };
        auto box=[&](float x,float y,float w,float h,std::string_view color,int z) {
            brush.place(panelID,at(x,y),w*radius,h*radius,g.angle,color,z);
        };
        if (spike) {
            // Inset triangles have an even border on wide and short spikes too.
            bool layered=ruins || (!circuit && (seed%3)==0);
            for (int i=0;i<(layered?2:1);++i) {
                auto nested=hull;
                float factor=i==0?.75f:.55f;
                for (auto& p:nested) {p.x=center.x+(p.x-center.x)*factor;p.y=center.y+(p.y-center.y)*factor;}
                auto outer=layered?t.accent:(bright?t.glow:(!circuit?t.secondary:t.face));
                canvas.fill(nested,i==0?outer:(ruins?t.face:t.glow),2+i);
            }
            if (neon || (!ruins && !cobalt && !layered)) {
                auto a=g.offset(-.37f*g.width,-.42f*g.height);
                auto b=g.offset(0,.38f*g.height);
                auto c=g.offset(-.09f*g.width,-.18f*g.height);
                canvas.fill({{a.x,a.y},{b.x,b.y},{c.x,c.y}},neon?t.frame:t.secondary,4);
            }
            return;
        }

        if (ruins) {
            // Stagger broad brick courses across the structure. The gradient is shared
            // across a patch of masonry, so some courses disappear into shadow.
            constexpr float bw=23.f, bh=9.f;
            float left=canvas.left+brush.saved.x,bottom=canvas.bottom+brush.saved.y;
            float width=std::max(bw,canvas.width/8.f), height=std::max(bh,canvas.height/8.f);
            int row0=int(std::floor(bottom/height));
            int row1=int(std::ceil((bottom+canvas.height)/height));
            for(int row=row0;row<row1;++row) {
                float shift=(row%2!=0)?.5f:0.f;
                int first=int(std::floor(left/width-shift));
                int last=int(std::ceil((left+canvas.width)/width-shift));
                for(int brick=first;brick<last;++brick) {
                    float x=(brick+shift)*width-left,y=row*height-bottom;
                    auto pattern=relief::sample(brick,row,99);
                    float light=std::sin((brick+shift)*1.27f+row*.51f);
                    if ((light<-.60f && pattern%3!=0) || pattern%13==0) continue;
                    auto tint=light>.68f?t.frame:(light>-.30f?t.secondary:std::string_view("-39a0.72a-0.83a1a1"));
                    float x0=std::max(0.f,(x+.6f)/canvas.width),x1=std::min(1.f,(x+width-.8f)/canvas.width);
                    float y0=std::max(0.f,(y+.6f)/canvas.height),y1=std::min(1.f,(y+height-.7f)/canvas.height);
                    if (x1<=x0 || y1<=y0) continue;
                    canvas.box(x0,y0,x1,y1,tint,1);
                    if (light>.20f) {
                        canvas.wash(x0,y0,x1,y1,light>.77f?t.glow:t.frame,2);
                        float rim=std::min(y1-y0,1.05f/canvas.height);
                        canvas.box(x0,y1-rim,x1,y1,light>.73f?"-34a0.47a-0.34a1a1":t.frame,3);
                    }
                }
            }
            if (slot%3!=2) {
                auto glow=at(-.08f,.05f);
                brush.sprite(haloID,canvas.halo,glow,radius*1.28f,radius*1.28f,0,t.glow,3);
            }
            if (slot==0 || slot==6) {
                float size=radius*(slot==0?.70f:.55f),turn=g.angle+(slot==0?45.f:0.f);
                brush.place(panelID,center,size,size,turn,t.accent,5);
                brush.place(panelID,center,size*.81f,size*.81f,turn,t.face,6);
                brush.place(panelID,center,size*.32f,size*.32f,turn,t.frame,7);
            }
            return;
        }

        if (!circuit) {
            emberFolds(canvas);
            bool focal=!ramp && relief::zodiac::emberDiamond(col,row);
            if (focal || seed%4==0)
                brush.sprite(haloID,canvas.halo,center,radius*1.39f,radius*1.39f,0,t.glow,1);
            if (ramp) {
                int teeth=seed%3;
                for (int i=0;i<teeth;++i) {
                    float x=-.25f+.13f*((seed>>4)%3)+i*.26f;
                    auto p=g.offset(x*g.width,(x-.07f)*g.height);
                    auto q=g.offset((x+.18f)*g.width,(x+.11f)*g.height);
                    auto r=g.offset((x+.18f)*g.width,(x-.07f)*g.height);
                    canvas.fill({{p.x,p.y},{q.x,q.y},{r.x,r.y}},t.frame,4);
                }
            } else if (focal) {
                for (int i=0;i<4;++i) {
                    float size=(1.30f-.22f*i)*radius;
                    auto tint=std::array{t.glow,t.accent,t.face,t.frame}[i];
                    brush.place(panelID,center,size,size,g.angle+45.f,tint,2+i);
                }
                brush.place(panelID,center,.44f*radius,.44f*radius,g.angle+45.f,t.face,6);
            } else {
                float sign=(seed&1u)?1.f:-1.f;
                switch ((seed>>8)%5) {
                    case 0: // Offset corner irons.
                        for (float d : {0.f,.25f}) {
                            brush.line(at(sign*(-.50f+d),.23f-d),at(sign*(.12f+d),.23f-d),.10f*radius,t.secondary,2);
                            brush.line(at(sign*(.12f+d),.23f-d),at(sign*(.12f+d),-.35f-d),.10f*radius,t.frame,2);
                        }
                        break;
                    case 1: // A single kink in a cooling seam.
                        brush.line(at(-.52f,-.18f*sign),at(-.08f,.11f*sign),.048f*radius,t.frame,2);
                        brush.line(at(-.08f,.11f*sign),at(.37f,.11f*sign),.031f*radius,t.secondary,2);
                        break;
                    case 2:
                        brush.line(at(-.36f,-.21f),at(.04f,.17f),.13f*radius,t.secondary,2);
                        brush.line(at(.02f,-.18f),at(.24f,.03f),.06f*radius,t.frame,2);
                        break;
                    default: break; // Leave the two remaining panels open.
                }
            }
            return;
        }

        bool horizontal = hasHorizontalJoin || g.width>g.height*1.25f;
        auto rail=[&](float x,float y){return horizontal?at(x,y):at(y,x);};
        auto line=[&](float x,float y,float u,float v,float weight,std::string_view color,int z) {
            brush.line(rail(x,y),rail(u,v),weight*radius,color,z);
        };
        if (cobalt) {
            // Square pads with a continuous track, and an offset right-angle trace.
            float reach=(ramp?.79f:.995f);
            line(-reach,0,reach,0,.13f,t.secondary,2);
            brush.sprite(haloID,canvas.halo,center,1.16f*radius,1.16f*radius,0,t.secondary,2);
            box(0,0,.53f,.53f,t.frame,3);
            box(0,0,.31f,.31f,t.glow,4);
            if (slot==1 || slot==4) box(0,0,.14f,.14f,t.accent,5);
            if ((slot%2)==0) {
                line(-.70f,.25f,-.30f,.25f,.045f,t.accent,3);
                line(-.30f,.25f,-.30f,.50f,.045f,t.accent,3);
                line(-.30f,.50f,.14f,.50f,.045f,t.accent,3);
            }
        } else {
            // A pair of luminous terminals on the black panels, with the same
            // connector cut into the neighbouring bright magenta extrusion.
            float stripe=bright?-.32f:.56f;
            brush.sprite(1292,light.smallGlow,at(stripe,0),1.28f*radius,.32f*radius,g.angle+90.f,
                         bright?t.accent:t.frame,2);
            if (!bright && seed%3!=0) {
                // A recessed glass cartridge on the quieter panels.
                float sign=(seed&1u)?1.f:-1.f;
                auto a=rail(-.68f,-.36f*sign), b=rail(.31f,-.36f*sign);
                auto c=rail(.64f,-.05f*sign), d=rail(.64f,.34f*sign), e=rail(-.68f,.34f*sign);
                canvas.fill({{a.x,a.y},{b.x,b.y},{c.x,c.y},{d.x,d.y},{e.x,e.y}},
                            "-71a0.61a-0.78a1a1",2);
                line(-.68f,.34f*sign,.64f,.34f*sign,.047f,t.frame,3);
                line(.31f,-.36f*sign,.64f,-.05f*sign,.045f,t.accent,3);
                if (seed%2==0) {
                    line(-.48f,0,-.22f,0,.11f,t.secondary,3);
                    line(-.11f,0,.03f,0,.11f,t.frame,3);
                }
                return;
            }
            auto railColor=bright?t.face:t.glow;
            line(-.57f,0,.57f,0,.09f,railColor,3);
            for(float x:{-.57f,.57f}) {
                auto p=rail(x,0);
                brush.sprite(haloID,canvas.halo,p,.43f*radius,.43f*radius,0,bright?t.face:t.glow,4);
                brush.dot(p,.23f*radius,bright?t.face:t.accent,5);
            }
        }
    }

    struct GradientPaint {
        styles::prompt::Recipe recipe;
        std::array<std::string,32> bands;
        float low=std::numeric_limits<float>::infinity(), high=-std::numeric_limits<float>::infinity();
        void include(CCPoint origin,Slope g,bool ramp,bool spike) {
            auto corner=[&](float x,float y) {
                auto p=origin+g.offset(g.width*x,g.height*y);
                float coord=recipe.vertical?p.y:p.x;
                low=std::min(low,coord); high=std::max(high,coord);
            };
            corner(-.5f,-.5f);corner(.5f,-.5f);
            if(spike) corner(0,.5f);
            else {corner(.5f,.5f);if(!ramp) corner(-.5f,.5f);}
        }
        std::string accent, edge;
        explicit GradientPaint(styles::prompt::Recipe r) : recipe(r) {
            using namespace styles::prompt;
            auto hsv=[](RGB c) {
                int hi=std::max({c.r,c.g,c.b}), lo=std::min({c.r,c.g,c.b}), span=hi-lo;
                double hue=span ? (hi==c.r ? double(c.g-c.b)/span :
                    hi==c.g ? 2.+double(c.b-c.r)/span : 4.+double(c.r-c.g)/span)*60. : 0.;
                if(hue>180.) hue-=360.;
                return fmt::format("{:.2f}a{:.4f}a{:.4f}a1a1",hue,hi?double(span)/hi:0.,hi/255.-1.);
            };
            for(size_t i=0;i<bands.size();++i)
                bands[i]=hsv(mix(r.from,r.to,r.gradient?float(i)/(bands.size()-1):0.f));
            accent=hsv(mix(r.to,{255,255,255},.65f));
            edge=hsv(mix(r.from,{8,14,28},.46f));
        }
        void draw(LandscapeCanvas& c, classic::Edges const& perimeter) const {
            auto const& r=recipe;
            int n=r.gradient?int(bands.size()):1;
            // Sample in level coordinates so adjoining selected pieces share one gradient.
            auto origin=c.brush.source->getPosition();
            float start=r.vertical?origin.y+c.bottom:origin.x+c.left;
            float length=r.vertical?c.height:c.width;
            float first=high>low?low:start,span=high>low?high-low:length;
            if(length<=0.f) return;
            for(int i=0;i<n;++i) {
                float a=i==0?0.f:std::max(0.f,(first+span*i/n-start)/length);
                float b=i+1==n?1.f:std::min(1.f,(first+span*(i+1)/n-start)/length);
                if(b<=a) continue;
                if(r.vertical) c.box(0,a,1,b,bands[i],0);
                else c.box(a,0,b,1,bands[i],0);
            }
            auto seed=relief::sample(std::llround(c.brush.saved.x),std::llround(c.brush.saved.y),83);
            if(r.grid) for(int i=1;i<=r.density+1;++i) {
                float a=float(i)/(r.density+2);
                c.stroke(a,0,a,1,.014f,edge,2); c.stroke(0,a,1,a,.014f,edge,2);
            }
            for(int i=0;i<r.density;++i) {
                auto value=relief::sample(seed%32767,i,117);
                float x=.17f+.65f*(value%127)/126.f, y=.18f+.62f*((value/127)%107)/106.f;
                if(r.stars) {
                    c.stroke(x-.07f,y,x+.07f,y,.017f,accent,4);
                    c.stroke(x,y-.10f,x,y+.10f,.017f,accent,4);
                }
                if(r.crystals) {
                    float cx=r.stars?1.f-x:x;
                    c.poly({{cx-.07f,y},{cx,y-.14f},{cx+.08f,y},{cx,y+.18f}},edge,2);
                    c.poly({{cx-.07f,y},{cx,y-.14f},{cx,y+.18f}},accent,3);
                }
            }
            // Older levels have this cap across the entire bounding box, even on slopes.
            // Recreate its exact pose for migration and keep any still-visible pieces.
            auto cap=[&](float left,float right) {
                c.stroke(left,.96f,right,.96f,.022f,accent,4);
                if (r.glow!=0 || c.brush.retireOnly) c.wash(left,.76f,right,.99f,bands.back(),1,true);
            };
            if (c.brush.pieces.hasSavedLights) {
                c.brush.retireOnly=true;
                cap(0.f,1.f);
                c.brush.retireOnly=false;
            }
            // Other sides, including inclined edges, get their rim from luminousEdges.
            // A point at the top of a triangle is not a horizontal top face.
            auto top=c.bottom+c.height;
            for (size_t i=0;i<c.outline.size();++i) {
                auto a=c.outline[i],b=c.outline[(i+1)%c.outline.size()];
                if (std::abs(top-a.y)>.001f || std::abs(top-b.y)>.001f) continue;
                float left=std::min(a.x,b.x),width=std::abs(b.x-a.x);
                for (auto span:perimeter.exposed(origin.x+left,origin.y+top,1,0,0,-1,width,
                        c.brush.source->m_editorLayer,c.brush.source->m_editorLayer2)) {
                    cap(float((left-c.left+span.from)/c.width),float((left-c.left+span.to)/c.width));
                }
            }
        }
    };

    void landscape(DetailBrush brush,Slope g,bool ramp,bool spike,classic::Edges const& perimeter,CCSize triangle,LightSprites const& light,bool strongGlow, GradientPaint const& gradient, styles::Panels<GameObject*>::Bounds const* panel) {
        if (std::min(g.width,g.height)<.05f) return;
        auto const& t=brush.theme;
        brush.baseOrder=t.landscapeOrder();
        // Work in world axes so snow settles on the upper side of a flipped roof.
        relief::Polygon outline;
        auto corner=[&](float x,float y) {
            auto p=g.offset(x*g.width,y*g.height);
            outline.push_back({p.x,p.y});
        };
        corner(-.5f,-.5f); corner(.5f,-.5f);
        if (spike) corner(0,.5f);
        else { corner(.5f,.5f); if (!ramp) corner(-.5f,.5f); }
        if (relief::cross(outline[0],outline[1],outline[2])<0) std::reverse(outline.begin(),outline.end());
        float x0=outline[0].x,x1=x0,y0=outline[0].y,y1=y0;
        for (auto p:outline) {
            x0=std::min(x0,p.x); x1=std::max(x1,p.x);
            y0=std::min(y0,p.y); y1=std::max(y1,p.y);
        }
        LandscapeCanvas whole{brush,triangle,light.halo,light.strip,outline,x0,y0,x1-x0,y1-y0};
        if (panel) {
            if (panel->right<=panel->left) return; // Another selected block owns the mural.
            auto origin=brush.source->getPosition();
            whole.left=panel->left-origin.x; whole.bottom=panel->bottom-origin.y;
            whole.width=panel->right-panel->left; whole.height=panel->top-panel->bottom;
            x0=whole.left; x1=x0+whole.width; y0=whole.bottom; y1=y0+whole.height;
            outline={{x0,y0},{x1,y0},{x1,y1},{x0,y1}};
        }
        if (t.style == Style::Tabby) {
            // Both native stamps are decorative. Keep each complete sprite inside
            // the selected silhouette, including on mirrored and rotated slopes.
            static const auto gradientSize = spriteSize(styles::tabby::gradientID);
            static const auto glintSize = spriteSize(styles::tabby::glintID);
            auto stamp = [&](int id,float x,float y,float w,float h,float turn,bool flip,
                             std::string_view tint,int layer) {
                auto p = whole.at(x,y);
                w *= whole.width;
                h *= whole.height;
                float rx = w*.5f, ry = h*.5f;
                if (whole.inside({p.x-rx,p.y-ry}) && whole.inside({p.x+rx,p.y-ry}) &&
                    whole.inside({p.x-rx,p.y+ry}) && whole.inside({p.x+rx,p.y+ry}))
                    brush.sprite(id, id==styles::tabby::gradientID ? gradientSize : glintSize,
                                 {p.x,p.y},w,h,turn,tint,layer,flip);
            };
            auto lights = styles::tabby::rainbow(std::llround(brush.saved.x / 30.f),
                                                 std::llround(brush.saved.y / 30.f));
            styles::tabby::draw(whole, t, lights, stamp);
            return;
        }
        if (t.style == Style::BlackBlizzard) {
            auto patch = styles::blizzard::patchIndex(std::llround(brush.saved.x / 30.f),
                                                      std::llround(brush.saved.y / 30.f));
            auto cornerLight = [&](float x, float y, float diameter, float turn, auto tint, int layer) {
                auto p = whole.at(x, y);
                float size = diameter * std::min(whole.width, whole.height);
                float r = size * .5f;
                if (whole.inside({p.x-r,p.y-r}) && whole.inside({p.x+r,p.y-r}) &&
                    whole.inside({p.x-r,p.y+r}) && whole.inside({p.x+r,p.y+r}))
                    brush.sprite(cornerGlowID, light.corner, {p.x,p.y}, size, size, turn, tint, layer);
            };
            styles::blizzard::draw(whole, t, patch, cornerLight);
            return;
        }
        if(t.aero()) { styles::drawAero(whole,t); return; }
        if(t.style==Style::PolarGradient) { gradient.draw(whole,perimeter); return; }
        if (t.studio()) {
            whole.box(0,0,1,1,t.face,0);
            if (t.style == Style::NightDesk) {
                for (int row=0; row<3; ++row) for (int col=0; col<4; ++col)
                    whole.dot(.14f+.24f*col,.22f+.27f*row,.075f,t.frame,1);
            } else if (t.style == Style::AuroraRibbon) {
                for (int strip=0; strip<3; ++strip) {
                    float y=.16f+.17f*strip;
                    auto ink=strip==0?t.secondary:strip==1?t.glow:t.accent;
                    whole.stroke(0,y,.42f,y+.21f,.052f,ink,2);
                    whole.stroke(.42f,y+.21f,1,y,.052f,ink,2);
                }
            } else {
                whole.poly({{0,0},{.42f,.16f},{.24f,.87f}},t.secondary,1);
                whole.poly({{.42f,.16f},{1,.75f},{.72f,1}},t.frame,1);
                whole.stroke(.24f,.87f,.42f,.16f,.025f,t.glow,2);
                whole.stroke(.42f,.16f,1,.75f,.025f,t.accent,2);
            }
            return;
        }
        if (t.zodiac()) {
            zodiacTerrain(whole,g,ramp,spike,perimeter,light,strongGlow);
            return;
        }
        float unit=std::min(whole.width,whole.height);
        bool top=false,base=false;
        for(size_t i=0;i<outline.size();++i) {
            auto a=outline[i], b=outline[(i+1)%outline.size()];
            float len=std::hypot(b.x-a.x,b.y-a.y), dx=(b.x-a.x)/len,dy=(b.y-a.y)/len;
            auto p=brush.source->getPosition()+CCPoint{a.x,a.y};
            auto spans=spike ? std::vector<classic::Span>{{0,len}} :
                perimeter.exposed(p.x,p.y,dx,dy,-dy,dx,len,brush.source->m_editorLayer,brush.source->m_editorLayer2);
            bool sky=dx<-.22f;
            top|=sky && !spans.empty();
            base|=dx>.8f && !spans.empty();
            for(auto span:spans) {
                if(t.tileMaterial()) {
                    auto bevel=[&](float width,unsigned rgb,int layer) {
                        auto ink=winter::medieval::hsv(rgb);
                        auto at=[&](float d){return relief::Point{a.x+dx*d-dy*width*.5f,a.y+dy*d+dx*width*.5f};};
                        whole.segment(at(span.from),at(span.to),width,ink.data(),layer);
                    };
                    auto palette=styles::art::colors(t);
                    auto edge=styles::art::rim(t,sky);
                    bevel(unit*edge.bevel,palette[edge.bevelInk],6);
                    bevel(unit*edge.line,palette[edge.lineInk],7);
                    continue;
                }
                float thick=(sky?.037f:.018f)*unit;
                auto point=[&](float distance) {
                    return relief::Point{a.x+dx*distance-dy*thick*.5f,a.y+dy*distance+dx*thick*.5f};
                };
                whole.segment(point(span.from),point(span.to),thick,sky?t.glow:t.frame,7);
            }
        }
        if (t.tileMaterial()) {
            auto palette=styles::art::colors(t);
            std::array<std::array<char,32>,styles::art::ToneCount> ink{};
            for(size_t i=0;i<ink.size();++i) ink[i]=winter::medieval::hsv(palette[i]);
            int nx=std::clamp(int(std::round(whole.width/unit)),1,32);
            int ny=std::clamp(int(std::round(whole.height/unit)),1,32);
            float w=whole.width/nx,h=whole.height/ny;
            for(int j=0;j<ny;++j) for(int i=0;i<nx;++i) {
                auto x=x0+i*w,y=y0+j*h;
                int64_t col=int64_t(std::floor((brush.saved.x+x+.5f*w)/30.f));
                int64_t row=int64_t(std::floor((brush.saved.y+y+.5f*h)/30.f));
                LandscapeCanvas tile{brush,triangle,light.halo,light.strip,outline,x,y,w,h};
                styles::art::platformTile(t,col,row,top && base && ny==1 && !ramp && !spike,[&](relief::Polygon p,styles::art::Tone tone,int layer){
                    if(auto box=styles::art::rectangularFace(p))
                        tile.box(box->left,box->bottom,box->right,box->top,ink[tone].data(),layer);
                    else tile.poly(std::move(p),ink[tone].data(),layer);
                });
            }
            return;
        }
        if (spike) {
            whole.box(0,0,1,1,t.face,0);
            auto center=g.offset(0,0);
            auto foot=g.offset(-.21f*g.width,-.49f*g.height);
            auto tip=g.offset(0,.48f*g.height);
            whole.fill({{foot.x,foot.y},{tip.x,tip.y},{center.x,center.y}},t.secondary,2);
            auto line=[&](float x,float y,float u,float v,float w,auto tint) {
                auto a=g.offset(x*g.width,(y-.5f)*g.height),b=g.offset(u*g.width,(v-.5f)*g.height);
                whole.segment({a.x,a.y},{b.x,b.y},unit*w,tint,4);
            };
            auto dot=[&](float x,float y,float d,auto tint) {brush.dot(g.offset(x*g.width,(y-.5f)*g.height),d*unit,tint,5);};
            accents::spike(t,relief::sample(std::llround(brush.saved.x),std::llround(brush.saved.y),699)&1,line,dot);
            return;
        }
        int nx=std::clamp(int(std::round(whole.width/unit)),1,24);
        int ny=std::clamp(int(std::round(whole.height/unit)),1,24);
        float w=whole.width/nx,h=whole.height/ny;
        for (int j=0;j<ny;++j) for (int i=0;i<nx;++i) {
            float left=x0+i*w,bottom=y0+j*h;
            auto mask=relief::clip({{left,bottom},{left+w,bottom},{left+w,bottom+h},{left,bottom+h}},outline);
            float twiceArea=0;
            for (size_t k=2;k<mask.size();++k) twiceArea+=relief::cross(mask[0],mask[k-1],mask[k]);
            if (twiceArea<.0003f) continue;
            LandscapeCanvas c{brush,triangle,light.halo,light.strip,mask,left,bottom,w,h};
            scenery::Site site{int64_t(std::floor((brush.saved.x+left+w*.5f)/w+.0001f)),
                               int64_t(std::floor((brush.saved.y+bottom+h*.5f)/h+.0001f))};
            bool open=top && j==ny-1;
            switch (t.style) {
                case Style::Depressed: scenery::winter(c,site,open,base && j==0,t); break;
                case Style::Harbor: scenery::harbor(c,site,open,t); break;
                case Style::Canyon: scenery::sandstone(c,site,open,t); break;
                case Style::Foundry: scenery::foundry(c,site,open,t); break;
                case Style::Dusk: scenery::dusk(c,site,t); break;
                case Style::Noir: scenery::noir(c,site,t); break;
                default: break;
            }
        }
    }

    void appendAccents(DetailBrush brush,Slope g,bool ramp,bool spike,structure::Neighbors n,classic::Edges const& perimeter) {
        float w=g.width,h=g.height,unit=std::min(w,h);
        if(unit<.05f)return;
        auto seedAt=[&](CCPoint position){
            return relief::sample(std::llround(position.x*8),std::llround(position.y*8),257+int(brush.theme.style));
        };
        if(spike) {
            auto point=[&](float x,float y){return g.offset(x*w,(y-.5f)*h);};
            auto stroke=[&](float x,float y,float u,float v,float weight,std::string_view tint) {
                brush.line(point(x,y),point(u,v),weight*unit,tint,1);
            };
            auto dot=[&](float x,float y,float d,std::string_view tint){brush.dot(point(x,y),d*unit,tint,2);};
            accents::spike(brush.theme,seedAt(brush.saved)%2,stroke,dot);
            return;
        }
        edgeAccents(brush,g,ramp,n,perimeter);
        bool tall = h>w*1.1f || (h>=w*.95f && (n.top||n.bottom) && !(n.left&&n.right));
        float length=tall?h:w;
        int plates=ramp?1:static_cast<int>(std::clamp(std::round(length/unit),1.f,24.f));
        float radius=ramp?w*h/(w+h+std::hypot(w,h)):0.f;
        for(int j=0;j<plates;++j) {
            float along=((j+.5f)/plates-.5f)*length;
            CCPoint anchor=ramp?g.offset(.5f*w-radius,radius-.5f*h):g.offset(tall?0.f:along,tall?along:0.f);
            auto mid=brush.saved+anchor;
            auto seed=seedAt(mid);
            auto cell=static_cast<int64_t>(std::floor((tall?mid.y:mid.x)/unit));
            auto lane=static_cast<int64_t>(std::floor((tall?mid.x:mid.y)/unit));
            // Place one emblem per four cells. Prefer the rests in the original motif
            // sequence so a gear or a seal gets its own space beside the existing ornament.
            int local=static_cast<int>((cell%4+4)%4);
            auto rhythm=relief::sample((cell-local)/4,lane,271+int(brush.theme.style));
            int focalCell=rhythm%4;
            for(int i=0;i<4;++i) {
                int candidate=(static_cast<int>(rhythm%4)+i*((rhythm&4)?1:3))%4;
                float distance=(candidate-local)*unit;
                auto where=mid+(tall?CCPoint{0,distance}:CCPoint{distance,0});
                int slot=motifSlot(where,unit,brush.theme.style);
                if(slot==3 || slot==6 || slot==7) { focalCell=candidate; break; }
            }
            bool focal=local==focalCell || ramp || (!n.connected()&&plates==1);
            if(!focal && seed%5 >= (brush.theme.flatSilhouette()?2u:3u))continue;
            float size=ramp?1.62f*radius:(focal?.70f:.48f)*unit;
            float side=(seed&32)?1.f:-1.f;
            if(!ramp)anchor=anchor+g.offset(tall?side*.073f*unit:0.f,tall?0.f:side*.073f*unit);
            auto point=[&](float x,float y){
                x*=side*size;y*=size;
                return anchor+(tall?g.offset(-y,x):g.offset(x,y));
            };
            auto stroke=[&](float x,float y,float u,float v,float width,std::string_view tint,int layer=0){
                brush.line(point(x,y),point(u,v),width*size,tint,1+layer);
            };
            auto disc=[&](float x,float y,float d,std::string_view tint,int layer=0){
                brush.dot(point(x,y),d*size,tint,1+layer);
            };
            accents::emblem(brush.theme,focal,seed%2,stroke,disc);
        }
    }

    void appendRelief(std::string& out, GameObject* block, CCPoint pos, Slope g, bool ramp, bool spike,
                      structure::Neighbors neighbors, Theme const& theme, CCSize triangle, FacetIndex& facets, bool legacy = false) {
        if (spike) g = spikeGeometry(block);
        float w = g.width, h = g.height;
        if (w < .01f || h < .01f) return;
        relief::Polygon mask;
        if (ramp || spike) {
            float const radius = w*h / (spike ? w+2*std::hypot(w*.5f,h) : w+h+std::hypot(w,h));
            relief::Point center{spike ? .5f : 1.f-radius/w, radius/h};
            mask = {{0,0},{1,0},{spike ? .5f : 1.f,1}};
            float inset = theme.flatSilhouette() ? 0.f : spike ? .15f : theme.style == Style::Classic ? .17f :
                theme.hasPattern() ? theme.rim*1.8f : theme.pattern == Style::Dark ? .10f : .17f;
            for (auto& p : mask) {
                p.x += (center.x-p.x)*inset;
                p.y += (center.y-p.y)*inset;
                if (g.flipX) p.x = 1.f-p.x;
                if (g.flipY) p.y = 1.f-p.y;
            }
            if (g.flipX != g.flipY) std::reverse(mask.begin(),mask.end());
        } else {
            auto face = structure::face(w,h,neighbors,std::min(w,h)*(theme.style == Style::Classic ? .13f : theme.rim));
            float x = .5f+face.x/w, y = .5f+face.y/h, a = face.width/(2*w), b = face.height/(2*h);
            mask = {{x-a,y-b},{x+a,y-b},{x+a,y+b},{x-a,y+b}};
        }

        // A quarter-turned ramp still belongs to the same world-space vein as the
        // block beside it. Rotate its clipping mask into that grid before painting.
        if (!spike && std::abs(std::remainder(g.angle,90.f)) < .001f) {
            int turn = (static_cast<int>(std::lround(g.angle/90.f)) % 4 + 4) % 4;
            for (auto& p : mask) {
                for (int i=0; i<turn; ++i) p = {p.y,1.f-p.x};
            }
            if (turn % 2) std::swap(w,h);
            g.angle = 0.f;
        }
        int const order = spike ? theme.spikeOrder()+2 : theme.reliefOrder();
        auto project = [&](relief::Point p) {
            return offsetPosition({0,0},(p.x-.5f)*w,(p.y-.5f)*h,g.angle);
        };
        auto paint = [&](relief::Polygon subject, std::string_view tint) {
            if (spike) {
                for (auto& p : subject) {
                    if (g.flipX) p.x = 1-p.x;
                    if (g.flipY) p.y = 1-p.y;
                }
            }
            auto clipped = relief::clip(std::move(subject),mask);
            for (size_t i=2; i<clipped.size(); ++i) {
                for (auto const& [offset,pose] : trianglePieces(project(clipped[0]),project(clipped[i-1]),project(clipped[i]),triangle)) {
                    if (pose.sx*triangle.width < .015f || pose.sy*triangle.height < .015f) continue;
                    if (!facets.claim(order,positionKey(block,block->getPosition()+offset),pose)) continue;
                    appendDecoration(out,block,slopePanelID,pos+offset,1.f,order,tint,
                        CCSize{pose.sx,pose.sy},pose.angle,pose.flipX);
                }
            }
        };
        auto column = static_cast<int64_t>(std::floor(pos.x/w+.0001f));
        auto row = static_cast<int64_t>(std::floor(pos.y/h+.0001f));
        if (!legacy && !spike && (neighbors.top || neighbors.bottom || h > 1.45f*w)) {
            // Stretched sources use the same panel slices as a column of square blocks.
            int rows = static_cast<int>(std::clamp(std::round(h/w),1.f,32.f));
            float unit = h/rows;
            auto first = static_cast<int64_t>(std::floor((pos.y-.5f*h)/unit+.5001f));
            for (int n=0; n<rows; ++n) {
                auto slice = [&](relief::Polygon poly, std::string_view tint) {
                    if (rows>1) {
                        // Each multi-row panel is visited once per slice: crop before remapping.
                        static const relief::Polygon tile{{0,0},{1,0},{1,1},{0,1}};
                        poly = relief::clip(std::move(poly),tile);
                        for (auto& p : poly) p.y = (n+p.y)/rows;
                    }
                    paint(std::move(poly),tint);
                };
                relief::columnSurface(theme,column,first+n,slice);
            }
        } else {
            bool upright = legacy && (neighbors.top || neighbors.bottom) && !(neighbors.left && neighbors.right);
            relief::surface(theme,column,row,spike,paint,legacy,upright);
        }
    }


    constexpr auto busyID = "editortools.auto-decorator/running";

    class DecorationRun {
        Ref<LevelEditorLayer> editor;
        Ref<CCArray> selection;
        Ref<CCArray> levelObjects;
        GradientPaint gradient;
        size_t const medievalLight=winter::medieval::lightIndex(Mod::get()->getSettingValue<std::string>("medieval-light"));
        Theme theme;
        bool const paintSky=theme.medieval() && Mod::get()->getSettingValue<bool>("medieval-sky");
        GameObject* skySource=nullptr;
        std::vector<GameObject*> skyTriggers;
        static constexpr int skyOrder=10650;
        bool const classic = theme.style == Style::Classic;
        bool const dark = theme.pattern == Style::Dark;
        bool const heavyGlow=theme.style==Style::PolarGradient && gradient.recipe.glow>=0 ? gradient.recipe.glow==2 : Mod::get()->getSettingValue<bool>("glow-deco");
        bool const triggerDeco=theme.style==Style::NightDesk || gradient.recipe.pulse.value_or(Mod::get()->getSettingValue<bool>("trigger-deco"));
        LightSprites lightSprites;
        int const frameOrder = theme.frameOrder;
        int const glowOrder = frameOrder + 3;
        int const detailOrder = theme.detailOrder;
        bool const hasLegacyLights = !theme.layered() && (dark || theme.pattern == Style::Neon);
        int const frameBudget = std::clamp<int>(Mod::get()->getSettingValue<int64_t>("frame-budget"), 1, 12);
        int const customID = Mod::get()->getSettingValue<int>("decoration-id");
        bool const fallback = classic && customID != classicDefaultID && !isCustomDecoration(customID);
        int const decorationID = classic ? (fallback ? classicDefaultID : customID) : panelID;
        float const scaleFactor = static_cast<float>(Mod::get()->getSettingValue<double>("detail-size"));
        float const panelWidth = spriteSize(panelID).width;
        float const circleWidth = spriteSize(circleID).width;
        CCSize const glowSize = spriteSize(glowID), cornerSize = spriteSize(cornerGlowID);
        CCSize const triangleSize = spriteSize(slopePanelID), spikeSprite = spriteSize(spikePanelID);
        CCSize const oldGlowSize = hasLegacyLights ? spriteSize(1754) : CCSize{};
        float const pinWidth = classic ? spriteSize(classicDefaultID).width : 1.f;
        std::set<PositionKey> classicSymbols;
        std::set<PanelKey> occupied, visited;
        FinishIndex finishes;
        SpikePanels spikePanels;
        FacetIndex facets;
        PitBackings pitBackings;
        std::multimap<PositionKey, GameObject*> previousGlows;
        Ref<CCArray> replaced = CCArray::create();
        std::unordered_set<GameObject*> replacementSet;
        Ref<CCArray> added = CCArray::create();
        structure::Selection structureSelection;
        styles::Panels<GameObject*> panels;
        std::set<PanelKey> mappedPanels;
        classic::Edges perimeter;

        enum class Phase { Index, Outline, Groups, Decorate, Rollback, Done };
        Phase phase = Phase::Index;
        unsigned cursor = 0;
        unsigned initialSlots = 0;
        DecorationBatches batches;
        std::unordered_set<GameObject*> rollbackObjects;
        unsigned rollbackIndex = 0;
        bool removedThisPass = false;
        bool reportError = false;
        char const* error = "The editor could not insert all decorations";

        using ZoneKey=std::tuple<int64_t,int,int>;
        struct Zone { int group=0; float floor=0, firstX=0; };
        std::map<ZoneKey,Zone> zones;
        std::map<ZoneKey,int> savedZones;
        std::set<int> existingPulses;
        std::set<std::pair<int,int>> alphaSteps;
        std::multimap<PositionKey,Membership> savedLamps;
        std::unordered_set<int> reserved;
        std::map<ZoneKey,Zone>::iterator nextZone;
        bool fullGroups=false;

        ZoneKey zoneAt(GameObject* object,float savedX) const {
            return {static_cast<int64_t>(std::floor(savedX/90.f)),object->m_editorLayer,object->m_editorLayer2};
        }

        void planLamp(GameObject* source) {
            auto trim=objectTrim(source);
            bool ramp=source->m_objectType==GameObjectType::Slope,spike=isSpike(source);
            if(trim.kind==TrimKind::None && !spike && !ramp && !isBlockSource(source))return;
            Membership membership(source);
            if(membership.ids.size()>=10) {fullGroups=true;return;}
            auto g=sourceGeometry(source,trim,ramp,spike);
            if(std::min(g.width,g.height)<.05f)return;
            auto pos=savedPosition(source,editor);
            if(!pos)return; // decorateBlock reports the coordinate error before committing.
            auto key=zoneAt(source,pos->x);
            auto [it,inserted]=zones.try_emplace(key,Zone{0,pos->y,pos->x});
            auto& zone=it->second;
            zone.floor=std::min(zone.floor,pos->y);
            zone.firstX=std::min(zone.firstX,pos->x);
            if(zone.group)return;
            if(auto prev=savedZones.find(key);prev!=savedZones.end()){zone.group=prev->second;return;}
            // Recover the private group from a saved lamp even if a trigger was moved or deleted.
            auto p=source->getPosition()+passageLamp(g,ramp,spike,trim);
            auto [x,y,l,m]=positionKey(source,p);
            for(int dx:{0,-1,1})for(int dy:{0,-1,1}){
                auto [first,last]=savedLamps.equal_range({x+dx,y+dy,l,m});
                for(auto k=first;k!=last;++k) {
                    auto const& ids=k->second.ids;
                    if(ids.size()!=membership.ids.size()+1 || !std::includes(ids.begin(),ids.end(),membership.ids.begin(),membership.ids.end()))continue;
                    for(int id:ids)if(!std::binary_search(membership.ids.begin(),membership.ids.end(),id)){
                        zone.group=id;return;
                    }
                }
            }
        }

        bool prepareZone(ZoneKey key,Zone& zone) {
            if(!zone.group) {
                zone.group=editor->getNextFreeGroupID(reserved);
                if(zone.group<=0 || zone.group>9999 || reserved.find(zone.group)!=reserved.end()){
                    error="No free group for Trigger Deco";return false;
                }
            }
            reserved.insert(zone.group);
            auto [sector,l,m]=key;
            float y=std::max(0.f,zone.floor-36.f);
            float arrival=std::max(1.f,zone.firstX);
            std::string record;
            if (existingPulses.insert(zone.group).second) {
                constexpr std::array<std::array<int,3>,4> lamps{{{71,235,215},{244,108,203},{255,180,66},{128,151,255}}};
                auto rgb = theme.style==Style::NightDesk ? lamps[(sector%4+4)%4] : std::array<int,3>{255,250,243};
                fmt::format_to(std::back_inserter(record),
                    "1,1006,2,{:.4f},3,{:.4f},36,1,20,{},24,{},25,{},61,{},7,{},8,{},9,{},45,0.04,46,0.12,47,0.45,48,0,51,{},52,1;",
                    arrival,y,l,int(ZLayer::T3),theme.pulseOrder(),m,rgb[0],rgb[1],rgb[2],zone.group);
            }
            // A group RGB pulse changes color, not visibility. Give each light an
            // explicit off -> on -> fade envelope, also when repairing older levels.
            auto alpha=[&](int step,float x,float opacity,float seconds) {
                int order=theme.pulseOrder()+100+20*step;
                if (!alphaSteps.emplace(zone.group,order).second) return;
                fmt::format_to(std::back_inserter(record),
                    "1,1007,2,{:.4f},3,{:.4f},36,1,20,{},24,{},25,{},61,{},10,{},35,{},51,{};",
                    x,y-3.f*(step+1),l,int(ZLayer::T3),order,m,seconds,opacity,zone.group);
            };
            alpha(0,-30.f,0.f,0.f);
            alpha(1,arrival,1.f,0.f);
            alpha(2,arrival+18.f,0.f,.42f);
            return batches.append(record);
        }

        // A native outline can be only two units thick (object 468). Tiling a
        // full block motif at that thickness creates dozens of subpixel pieces.
        void appendRail(DetailBrush& brush, Slope g, bool existingPanel) {
            bool horizontal = g.width >= g.height;
            float thickness = std::min(g.width,g.height);
            float length = std::max(g.width,g.height);
            auto at = [&](float along,float across) {
                return horizontal ? g.offset(along,across) : g.offset(across,along);
            };
            if (!existingPanel) {
                brush.place(panelID,{0,0},g.width,g.height,g.angle,theme.face,0);
                brush.line(at(-.5f*length,.22f*thickness),at(.5f*length,.22f*thickness),
                           .32f*thickness,theme.accent,1);
            }
            brush.sprite(glowID,glowSize,{0,0},length,thickness,
                         g.angle + (horizontal ? 180.f : -90.f),theme.glow,3);
            if(!theme.zodiac()) {
                float depth=std::min(length*.18f,thickness*1.6f);
                brush.sprite(1011,lightSprites.wideGlow,at(0,(thickness+depth)*.5f),length,depth,
                             g.angle+(horizontal?0.f:90.f),theme.glow,0);
            }
        }

        void appendEffects(std::string& out,GameObject* source,CCPoint pos,Slope g,bool ramp,bool spike,ObjectTrim trim,bool rail,bool existingPanel) {
            float unit=std::min(g.width,g.height);
            if(unit<.05f)return;
            Membership groups(source);
            auto ids=groups.serialize();
            DetailBrush brush{out,source,pos,theme,facets,panelWidth,circleWidth,theme.effectOrder(),ids,groups.signature()};
            if (theme.zodiac() && (rail || trim.kind!=TrimKind::None)) {
                auto lamp=brush;
                lamp.baseOrder=theme.zodiacHaloOrder();
                auto glowAt=[&](CCPoint p,float size) {
                    lamp.sprite(haloID,lightSprites.halo,p,size,size,0,theme.glow,1);
                };
                if (rail) {
                    bool horizontal=g.width>=g.height;
                    float length=std::max(g.width,g.height), depth=std::min(length*.23f,unit*3.2f);
                    for (float sign : {-1.f,1.f}) {
                        auto n=horizontal?g.offset(0,sign):g.offset(sign,0);
                        float angle=std::atan2(n.x,n.y)*180.f/std::numbers::pi_v<float>;
                        lamp.sprite(1011,lightSprites.wideGlow,n*((unit+depth)*.5f),length,depth,angle,theme.glow,1);
                    }
                } else if (trim.kind==TrimKind::Ridge) {
                    auto const& ridge=*trim.ridge;
                    for (size_t i=1;i<ridge.crest.size();++i)
                        if (ridge.crest[i].y<ridge.crest[i-1].y) glowAt(ridgePoint(g,ridge,ridge.crest[i],.04f),unit*.67f);
                } else if (trim.kind==TrimKind::Portal || trim.kind==TrimKind::Speed) {
                    for (float sign : {-1.f,1.f}) glowAt(g.offset(0,sign*.50f*g.height),unit*.82f);
                } else {
                    for (int i=0;i<4;++i) {
                        float a=i*std::numbers::pi_v<float>*.5f;
                        glowAt(g.offset(std::cos(a)*g.width*.42f,std::sin(a)*g.height*.42f),unit*.68f);
                    }
                }
            }
            if (trim.kind==TrimKind::Ridge && ridges::isPit(source->m_objectID)) pitBackings.paint(brush);
            auto finishSurface=[&](DetailBrush pass,bool strong) {
                if(trim.kind==TrimKind::Ridge) ridgeTrim(pass,g,*trim.ridge,lightSprites,strong);
                else if(trim.kind==TrimKind::Speed || trim.kind==TrimKind::Portal)
                    portalTrim(pass,g,trim.kind==TrimKind::Speed,lightSprites,strong);
                else if(trim.kind!=TrimKind::None) roundTrim(pass,g,trim.kind,lightSprites,strong);
                else if(rail) appendRail(pass,g,existingPanel);
                else if(!theme.zodiac() || !spike || strong) luminousEdges(pass,g,ramp,spike,perimeter,lightSprites,strong);
            };
            if (facets.hasSavedLights && theme.style==Style::PolarGradient &&
                !rail && !spike && trim.kind==TrimKind::None) {
                // A tile decorated on its own may have all four old rims. Claiming the
                // current outline below preserves the ones that still face open space.
                auto old=brush;
                old.retireOnly=true;
                classic::Edges isolated;
                luminousEdges(old,g,ramp,false,isolated,lightSprites,true);
                luminousEdges(old,g,ramp,false,isolated,lightSprites,false);
            }
            if(facets.hasSavedLights && !heavyGlow) {
                auto old=brush;
                old.retireOnly=true;
                finishSurface(old,true);
            }
            if(theme.style!=Style::PolarGradient || gradient.recipe.glow!=0) finishSurface(brush,heavyGlow);
            if(!triggerDeco || groups.ids.size()>=10)return;
            auto it=zones.find(zoneAt(source,pos.x));if(it==zones.end())return;
            groups.ids.push_back(it->second.group);
            std::sort(groups.ids.begin(),groups.ids.end());
            ids=groups.serialize();brush.groupList=ids;brush.groupKey=groups.signature();
            auto p=passageLamp(g,ramp,spike,trim);
            if(theme.style==Style::NightDesk && !rail && !ramp && !spike && trim.kind==TrimKind::None) {
                for(int row=0;row<3;++row) for(int col=0;col<4;++col) {
                    if ((row+col+int(std::floor(pos.x/30.f)))%3!=0) continue;
                    auto point=g.offset((-.36f+.24f*col)*g.width,(-.28f+.27f*row)*g.height);
                    brush.dot(point,.073f*unit,(row%2)?theme.accent:theme.glow,6);
                    brush.sprite(haloID,lightSprites.halo,point,.23f*unit,.23f*unit,0,theme.secondary,7);
                }
            }
            // A bright core also upgrades lamps from the old, permanently dim pair.
            brush.dot(p,.17f*unit,theme.glow,6);
            if(theme.style==Style::PolarGradient && gradient.recipe.glow==0) return;
            brush.sprite(haloID,lightSprites.halo,p,.68f*unit,.68f*unit,0,theme.style==Style::PolarGradient?theme.face:relief::material(theme).body,7);
            brush.sprite(flareID,lightSprites.flare,p,.38f*unit,.38f*unit,0,theme.style==Style::PolarGradient?theme.secondary:relief::material(theme).plane,8);
        }

        void indexObject(GameObject* object) {
            if(paintSky && object->m_objectID==899 && object->m_zOrder==skyOrder &&
               object->m_targetColor==1000)
                skyTriggers.push_back(object);
            if (hiddenSource(object) && object->m_objectID != pulseID && object->m_objectID != 1007) return;
            if (generatedFringe(object)) { pitBackings.index(object); return; }
            if (hasLegacyLights && object->m_objectID == 1754 && object->m_zOrder == (dark ? 86 : 87)
                && object->getObjectZLayer() == ZLayer::T3 && object->m_groupCount == 0) {
                previousGlows.emplace(positionKey(object, object->getPosition()), object);
            }
            bool const onDecorationLayer = object->getObjectZLayer() == ZLayer::T3;
            if(onDecorationLayer && object->m_zOrder>=theme.effectOrder() && object->m_zOrder<=theme.effectOrder()+8) {
                Membership groups(object);
                facets.index(object,groups.signature(),true);
                if(triggerDeco && object->m_objectID==flareID && object->m_zOrder==theme.effectOrder()+8)
                    savedLamps.emplace(positionKey(object,object->getPosition()),std::move(groups));
            }
            if (triggerDeco && onDecorationLayer && object->m_objectID==1007) {
                auto* alpha=static_cast<EffectGameObject*>(object);
                alphaSteps.emplace(alpha->m_targetGroupID,object->m_zOrder);
            }
            if(triggerDeco && onDecorationLayer && object->m_zOrder==theme.pulseOrder() && object->m_objectID==pulseID) {
                auto* pulse=static_cast<EffectGameObject*>(object);
                if(pulse->m_pulseTargetType==1 && pulse->m_targetGroupID>0) {
                    existingPulses.insert(pulse->m_targetGroupID);
                    if(auto pos=savedPosition(object,editor))
                        savedZones.try_emplace(zoneAt(object,pos->x),pulse->m_targetGroupID);
                }
            }
            if (theme.zodiac() && onDecorationLayer && object->m_zOrder >= theme.zodiacHaloOrder() &&
                object->m_zOrder <= theme.zodiacHaloOrder()+2 && (object->m_objectID==1011 || object->m_objectID==haloID)) {
                facets.index(object,Membership(object).signature(),true);
                return;
            }
            if (theme.usesLandscape()) {
                int landscapeOrder=theme.landscapeOrder();
                if (onDecorationLayer && object->m_zOrder>=landscapeOrder && object->m_zOrder<=landscapeOrder+7 &&
                    (object->m_objectID==panelID || object->m_objectID==circleID || object->m_objectID==slopePanelID || object->m_objectID==haloID || object->m_objectID==glowID || (theme.zodiac() && object->m_objectID==1292) ||
                     (theme.style==Style::BlackBlizzard && object->m_objectID==cornerGlowID) ||
                     (theme.style==Style::Tabby && (object->m_objectID==styles::tabby::gradientID ||
                                                    object->m_objectID==styles::tabby::glintID))))
                    facets.index(object,Membership(object).signature(),theme.style==Style::PolarGradient &&
                        (object->m_zOrder==frameOrder+1 || object->m_zOrder==frameOrder+4));
                return;
            }
            if (onDecorationLayer && object->m_objectID == slopePanelID &&
                (object->m_zOrder == theme.reliefOrder() || object->m_zOrder == theme.spikeOrder()+2)) {
                facets.index(object);
            }
            if (onDecorationLayer && (object->m_objectID == panelID || object->m_objectID == circleID) &&
                object->m_zOrder >= theme.accentOrder() && object->m_zOrder < theme.accentOrder()+4) {
                facets.index(object);
            }
            if (onDecorationLayer && object->m_objectID == spikePanelID && object->m_zOrder == theme.spikeOrder()) {
                spikePanels.emplace(positionKey(object,object->getPosition()), SpikePlacement{
                    std::abs(object->m_scaleX),std::abs(object->m_scaleY),object->getRotation(),object->isFlipX(),object->isFlipY()});
            }
            if ((!classic || onDecorationLayer) && (object->m_objectID == panelID || object->m_objectID == slopePanelID) && object->m_zOrder == frameOrder) {
                occupied.insert(panelKey(object->m_objectID, object, object->getPosition()));
            }
            if (onDecorationLayer && classic && decorationID != classicDefaultID && object->m_objectID == decorationID &&
                object->m_zOrder == detailOrder) {
                classicSymbols.insert(positionKey(object, object->getPosition()));
            }
            if (onDecorationLayer && (!classic || object->m_zOrder == theme.sideOrder()) && isFinish(object->m_objectID, object->m_zOrder, theme)) {
                finishes.index(object, dark);
            }
        }

        void mapStructure(GameObject* block) {
            if (hiddenSource(block)) return;
            if(paintSky && (isBlockSource(block) || block->m_objectType==GameObjectType::Slope || isSpike(block)) &&
               (!skySource || block->getPositionX()<skySource->getPositionX())) skySource=block;
            if (ridges::isPit(block->m_objectID)) pitBackings.select(block,theme);
            if(triggerDeco)planLamp(block);
            bool const slope = block->m_objectType == GameObjectType::Slope;
            if(theme.platformScene() && !slope && !isSpike(block) && isBlockSource(block) &&
               objectTrim(block).kind==TrimKind::None && std::abs(std::remainder(block->getRotation(),90.f))<.001f) {
                auto g=classicGeometry(block,false);
                auto center=block->getPosition();
                if(!isThinRail(g) && mappedPanels.insert(panelKey(panelID,block,center)).second) {
                    auto diagonal=g.offset(g.width*.5f,g.height*.5f);
                    float dx=std::abs(diagonal.x),dy=std::abs(diagonal.y);
                    panels.add(block,{center.x-dx,center.y-dy,center.x+dx,center.y+dy},
                               block->m_editorLayer,block->m_editorLayer2,Membership(block).signature());
                }
            }
            if(theme.style==Style::PolarGradient && (slope || isSpike(block) || isBlockSource(block))) {
                bool spike=isSpike(block);
                auto g=sourceGeometry(block,objectTrim(block),slope,spike);
                if(!isThinRail(g)) gradient.include(block->getPosition(),g,slope,spike);
            }
            if (theme.zodiac() && isSpike(block)) {
                auto g=spikeGeometry(block);
                auto a=block->getPosition()+g.offset(-g.width*.5f,-g.height*.5f);
                auto tangent=g.offset(1,0), normal=g.offset(0,1);
                perimeter.add(a.x,a.y,tangent.x,tangent.y,normal.x,normal.y,g.width,
                              block->m_editorLayer,block->m_editorLayer2);
            }
            if (slope || isBlockSource(block)) {
                auto geometry = classicGeometry(block,slope);
                if (!slope && !isThinRail(geometry)) {
                    if (auto cell = structureCell(block)) structureSelection.add(*cell);
                }
                std::vector<classic::TerrainOutline::Side> footprint;
                for (auto const& edge : classicOutline(geometry, slope)) {
                    auto const p = block->getPosition() + edge.start;
                    if (theme.style==Style::PolarGradient)
                        footprint.push_back({p.x,p.y,edge.inward.x,edge.inward.y});
                    else perimeter.add(p.x, p.y, edge.along.x, edge.along.y, edge.inward.x, edge.inward.y,
                                       edge.length, block->m_editorLayer, block->m_editorLayer2);
                }
                if (!footprint.empty()) perimeter.terrain.add(std::move(footprint));
            }
            if (!classic && slope) {
                auto const ramp = Slope::from(block);
                auto leg = [&](float x, float y, float nx, float ny, float length) {
                    auto mid = block->getPosition() + ramp.offset(x, y);
                    auto inward = ramp.offset(nx, ny);
                    structureSelection.addSlopeLeg(mid.x, mid.y, length, inward.x, inward.y,
                                                   block->m_editorLayer, block->m_editorLayer2);
                };
                leg(0, -ramp.height / 2, 0, 1, ramp.width);
                leg(ramp.width / 2, 0, -1, 0, ramp.height);
            }
        }

        void appendSky() {
            if(!skySource) return;
            auto pos=savedPosition(skySource,editor);
            if(!pos) return;
            float x=std::max(0.f,pos->x-15.f);
            auto const rgb=winter::medieval::paints[theme.medievalIndex()][medievalLight].sky;
            bool exists=false;
            for(auto* obj:skyTriggers) {
                if(obj->m_editorLayer!=skySource->m_editorLayer || obj->m_editorLayer2!=skySource->m_editorLayer2) continue;
                auto old=savedPosition(obj,editor);
                if(!old || std::abs(old->x-x)>.05f) continue;
                auto c=static_cast<EffectGameObject*>(obj)->m_triggerTargetColor;
                if(!exists && ((unsigned(c.r)<<16)|(unsigned(c.g)<<8)|c.b)==rgb) exists=true;
                else markReplacement(obj);
            }
            if(!exists) batches.append(fmt::format(
                "1,899,2,{:.3f},3,{:.3f},7,{},8,{},9,{},10,0,23,1000,35,1,36,1,20,{},61,{},24,{},25,{};",
                x,pos->y-45.f,rgb>>16,(rgb>>8)&255,rgb&255,skySource->m_editorLayer,skySource->m_editorLayer2,int(ZLayer::T3),skyOrder));
        }
        bool decorateBlock(GameObject* block) {
            if (hiddenSource(block)) return true;
            bool const slope = block->m_objectType == GameObjectType::Slope;
            bool const spike = isSpike(block);
            auto const trim=objectTrim(block);
            if (trim.kind==TrimKind::None && !spike && !slope && !isBlockSource(block)) {
                return true;
            }
            auto const geometry = sourceGeometry(block,trim,slope,spike);
            auto const sourceCenter = block->getPosition();
            auto const key = panelKey(slope ? slopePanelID : panelID, block, sourceCenter);
            bool const hasPanels = occupied.contains(key);
            bool const rail = isBlockSource(block) && trim.kind == TrimKind::None
                && isThinRail(geometry)
                && (!classic || decorationID == classicDefaultID);
            if (trim.kind==TrimKind::None && !spike && !rail && !visited.insert(key).second) {
                return true;
            }
            auto const saved = savedPosition(block, editor);
            if (!saved) {
                error = "Could not read block coordinates";
                return false;
            }
            auto const position = *saved;
            auto const blockScale = std::abs(block->m_scaleX);
            std::string motif;
            appendEffects(motif,block,position,geometry,slope,spike,trim,rail,hasPanels);
            if(rail || trim.kind!=TrimKind::None)return batches.append(motif);
            if (theme.usesLandscape()) {
                Membership groups(block);
                auto ids=groups.serialize();
                DetailBrush brush{motif,block,position,theme,facets,panelWidth,circleWidth,frameOrder,ids,groups.signature()};
                landscape(brush,geometry,slope,spike,perimeter,triangleSize,lightSprites,heavyGlow,gradient,panels.get(block));
                return batches.append(motif);
            }
            finishes.hasPanel = hasPanels;
            finishes.replacements.clear();
            auto cell = structureCell(block);
            auto neighbors = cell ? structureSelection.neighbors(*cell) : structure::Neighbors{};
            appendAccents({motif,block,position,theme,facets,panelWidth,circleWidth},geometry,slope,spike,neighbors,perimeter);
            // Keep the saved lava layout, including those produced before version 1.16.
            if (!spike && theme.style == Style::Inferno && hasPanels) return batches.append(motif);
            if (slope) {
                // A ramp can cap a pier with either flat leg after rotation or reflection.
                for (auto const& edge : classicOutline(geometry,true)) {
                    if (std::abs(edge.along.y) > .0001f) continue;
                    auto start = sourceCenter + edge.start;
                    if (perimeter.exposed(start.x,start.y,edge.along.x,edge.along.y,
                            edge.inward.x,edge.inward.y,edge.length,block->m_editorLayer,block->m_editorLayer2).empty()) {
                        if (edge.inward.y > 0.f) neighbors.bottom = true;
                        else neighbors.top = true;
                    }
                }
            }
            std::string spikeArt;
            if (spike) {
                appendSpike(spikeArt, block, position, theme, spikeSprite, glowSize, cornerSize, panelWidth, circleWidth, spikePanels);
                if (theme.style == Style::Inferno && spikeArt.empty()) return batches.append(motif);
            }
            auto drawRelief = [&](bool legacy) {
                auto adj = legacy && slope ? structure::Neighbors{} : neighbors;
                appendRelief(motif,block,position,geometry,slope,spike,adj,theme,triangleSize,facets,legacy);
            };
            if (spike ? spikeArt.empty() : hasPanels) {
                // Native objects carry no generator version. Recognize the saved layout by
                // its triangle poses before restoring a missing piece of either generation.
                auto coverage = [&](bool legacy) {
                    FacetIndex::Coverage result;
                    facets.checking = &result;
                    drawRelief(legacy);
                    facets.checking = nullptr;
                    return result;
                };
                auto current = coverage(false);
                if (current.found < current.total) {
                    auto previous = coverage(true);
                    bool usePrevious = previous.found && previous.found*current.total >= current.found*previous.total;
                    if (!usePrevious || previous.found < previous.total) drawRelief(usePrevious);
                }
            } else {
                drawRelief(false);
            }
            if (spike) {
                motif += spikeArt;
            } else if (classic) {
                if (!hasPanels) {
                    appendClassic(motif, block, position, geometry, slope, neighbors, perimeter, theme,
                                  decorationID, scaleFactor, panelWidth, triangleSize, glowSize, cornerSize, pinWidth);
                }
                if (decorationID != classicDefaultID) {
                    auto const offset = slope ? geometry.offset(geometry.width/6, -geometry.height/6) : CCPoint{0,0};
                    if (classicSymbols.insert(positionKey(block, sourceCenter + offset)).second) {
                        float const scale = std::clamp(blockScale * scaleFactor, 0.05f, 8.f);
                        appendDecoration(motif, block, decorationID, position + offset, scale, detailOrder);
                    }
                }
            } else if (slope) {
                appendSlope(motif, block, position, geometry, theme, hasPanels, frameOrder, glowOrder,
                            detailOrder, triangleSize, glowSize, circleWidth, panelWidth, finishes);
            } else {
                auto const blockSize = isFillerTile(block) ? CCSize{30.f,30.f} : block->getContentSize();
                float const side = neighbors.connected() ? static_cast<float>(cell->side) : std::clamp(
                    std::min(blockSize.width * blockScale, blockSize.height * std::abs(block->m_scaleY)),
                    1.f, 120.f);
                CCSize size{side, side};
                if (!neighbors.connected() && (theme.pattern == Style::Copper || std::abs(geometry.width - geometry.height) > .01f)) {
                    size = CCSize{std::max(1.f, geometry.width), std::max(1.f, geometry.height)};
                }
                if (!hasPanels) {
                    appendPanels(motif, block, position, size, neighbors, theme, frameOrder, panelWidth);
                }
                appendLights(motif, block, position, size, neighbors,
                             neighbors.connected() ? 0.f : block->getRotation(), theme,
                             glowSize, cornerSize, panelWidth, circleWidth, glowOrder, detailOrder, finishes);
            }
            if (!spike) appendSideDetails(motif, block, position, geometry, slope, perimeter, theme, panelWidth, circleWidth, finishes);
            for (auto* old : finishes.replacements) markReplacement(old);
            // Only retire 1.4 edge lights belonging to a matching, already styled block.
            if (!spike && !slope && hasPanels && !previousGlows.empty()) {
                auto const cell = structureCell(block);
                auto const size = block->getContentSize();
                float const freeSide = std::clamp(std::min(size.width * blockScale,
                    size.height * std::abs(block->m_scaleY)), 1.f, 120.f);
                auto collect = [&](float side, float angle) {
                    for (CCPoint dir : {CCPoint{1,0}, CCPoint{-1,0}, CCPoint{0,1}, CCPoint{0,-1}}) {
                        auto mid = offsetPosition(sourceCenter, dir.x * side / 2, dir.y * side / 2, angle);
                        auto matches = previousGlows.equal_range(positionKey(block, mid));
                        bool const verticalFrame = oldGlowSize.height > oldGlowSize.width;
                        float const length = 0.98f * side;
                        float const depth = (dark ? 0.17f : 0.25f) * side;
                        float const sx = (verticalFrame ? depth : length) / oldGlowSize.width;
                        float const sy = (verticalFrame ? length : depth) / oldGlowSize.height;
                        float const turn = angle + ((dir.x != 0) == verticalFrame ? 0.f : 90.f);
                        for (auto it = matches.first; it != matches.second;) {
                            auto* old = it->second;
                            if (std::abs(old->m_scaleX - sx) < 0.011f && std::abs(old->m_scaleY - sy) < 0.011f
                                && std::abs(std::remainder(old->getRotation() - turn, 360.f)) < 0.1f) {
                                markReplacement(old);
                                it = previousGlows.erase(it);
                            } else ++it;
                        }
                    }
                };
                collect(freeSide, block->getRotation());
                if (cell) collect(static_cast<float>(cell->side), 0.f);
            }
            return batches.append(motif);
        }

        void markReplacement(GameObject* object) {
            if (replacementSet.insert(object).second) replaced->addObject(object);
        }

        bool pasteBatch() {
            size_t count;
            auto records = batches.take(count);
            auto start = std::chrono::steady_clock::now();
            // Each batch belongs to one undo entry and must finish even past the manual paste limit.
            auto* objects = editor->createObjectsFromString(records.c_str(), /* noUndo */ true, /* noLimit */ true);
            unsigned before = added->count();
            if (objects) for (auto* obj : CCArrayExt<GameObject*>(objects)) {
                if (obj) added->addObject(obj);
            }
            batches.recordPasteTime(std::chrono::steady_clock::now() - start, count);
            return added->count() - before == count;
        }

        void finish() {
            // A collab update can replace an object between frames without changing the count.
            // Check identities before committing any deletion or undo entry.
            std::unordered_set<GameObject*> live;
            for (auto* obj : CCArrayExt<GameObject*>(editor->getAllObjects())) live.insert(obj);
            for (auto* snapshot : {levelObjects.data(), added.data()}) {
                for (auto* obj : CCArrayExt<GameObject*>(snapshot)) if (!live.contains(obj)) {
                    error = "Level changed. Select objects and try Decor again.";
                    fail();
                    return;
                }
            }
            unsigned placed = added->count();
            auto* ui = editor->m_editorUI;
            for(auto* obj:facets.retired) if(!facets.kept.contains(obj)) markReplacement(obj);
            if (replaced->count()) {
                auto* undo = UndoObject::createWithArray(replaced,UndoCommand::DeleteMulti);
                for (auto* old : CCArrayExt<GameObject*>(replaced)) {
                    if (ui->m_selectedObject == old ||
                        (ui->m_selectedObjects && ui->m_selectedObjects->containsObject(old))) ui->deselectObject(old);
                    editor->removeObject(old,true);
                }
                editor->addToUndoList(undo,false);
            }
            if (placed) editor->addToUndoList(UndoObject::createWithArray(added,UndoCommand::Paste),false);
            phase = Phase::Done;
            editor->setUserObject(busyID,nullptr);
            ui->updateButtons();
            ui->updateObjectInfoLabel();
            if (!placed && !replaced->count()) {
                Notification::create(fullGroups?"No new details; some sources already use 10 groups":"No new details for the selection",NotificationIcon::Info)->show();
            } else {
                auto message = fallback ? fmt::format("Added {} details using Classic default",placed)
                                        : fmt::format("Added {} decorations",placed);
                if (!placed) message=fmt::format("Removed {} old decorations",replaced->count());
                if(fullGroups)message+=" (some sources already use 10 groups)";
                Notification::create(message,NotificationIcon::Success)->show();
            }
        }

        void fail() {
            reportError = true;
            requestCancel();
        }

        void finishRollback() {
            phase = Phase::Done;
            editor->setUserObject(busyID,nullptr);
            if (added->count() && editor->m_editorUI) {
                editor->m_editorUI->updateButtons();
                editor->m_editorUI->updateObjectInfoLabel();
            }
            if (reportError) Notification::create(error,NotificationIcon::Error)->show();
        }

        void rollbackSlice(std::chrono::steady_clock::time_point until) {
            auto* world = editor->getAllObjects();
            unsigned removed = 0;
            do {
                if (!world || rollbackObjects.empty()) break;
                // Only delete retained objects that are still in the live level.
                rollbackIndex = std::min(rollbackIndex, world->count());
                if (!rollbackIndex) {
                    if (!removedThisPass) break;
                    rollbackIndex = world->count();
                    removedThisPass = false;
                    continue;
                }
                auto* obj = static_cast<GameObject*>(world->objectAtIndex(--rollbackIndex));
                if (rollbackObjects.erase(obj)) {
                    editor->removeObject(obj,true);
                    removedThisPass = true;
                    ++removed;
                }
                if (removed >= 32 || std::chrono::steady_clock::now() >= until) return;
            } while (true);
            finishRollback();
        }

    public:
        DecorationRun(LevelEditorLayer* layer, CCArray* selected, std::optional<styles::prompt::Recipe> recipe)
          : editor(layer), selection(CCArray::create()), levelObjects(CCArray::create()),
            gradient(recipe.value_or(styles::prompt::Recipe{})),
            theme(wmod::bind(styles::resolve(recipe ? "Polar Gradient" : Mod::get()->getSettingValue<std::string>("style")))) {
            if(theme.medieval()) theme=styles::medievalTheme(theme.medievalIndex(),medievalLight);
            if(theme.style==Style::PolarGradient) {
                theme.face=gradient.bands.front(); theme.frame=gradient.edge; theme.glow=gradient.bands.back();
                theme.secondary=gradient.bands[gradient.bands.size()/2]; theme.accent=gradient.accent;
            }
            // CCArray::createWithArray copies the elements. GameObjects must keep their
            // original identity and some object classes do not support copying at all.
            auto* world = layer->getAllObjects();
            if (world) {
                initialSlots = world->count();
                std::unordered_set<GameObject*> members;
                members.reserve(initialSlots);
                for (auto* obj : CCArrayExt<GameObject*>(world)) {
                    if (obj && members.insert(obj).second) levelObjects->addObject(obj);
                }
                for (auto* obj : CCArrayExt<GameObject*>(selected)) {
                    if (members.erase(obj)) selection->addObject(obj);
                }
            }
            editor->setUserObject(busyID,CCBool::create(true));
        }

        ~DecorationRun() { cancel(); }

        void requestCancel() {
            if (phase == Phase::Done || phase == Phase::Rollback) return;
            phase = Phase::Rollback;
            rollbackObjects.reserve(added->count());
            for (auto* obj : CCArrayExt<GameObject*>(added)) rollbackObjects.insert(obj);
            auto* world = editor->getAllObjects();
            rollbackIndex = world ? world->count() : 0;
            if (rollbackObjects.empty()) finishRollback();
        }

        // On scene teardown there will be no more scheduled frames.
        void cancel() {
            requestCancel();
            while (phase == Phase::Rollback)
                rollbackSlice(std::chrono::steady_clock::time_point::max());
        }

        std::string progress() const {
            if (phase == Phase::Rollback) return fmt::format("Removing details  {}",rollbackObjects.size());
            if (phase == Phase::Decorate)
                return fmt::format("Decorating  {} / {}\nPlaced  {}",cursor,selection->count(),added->count());
            if (phase == Phase::Groups) return "Preparing passage lights";
            if (phase == Phase::Index) return fmt::format("Reading level  {} / {}",cursor,levelObjects->count());
            return fmt::format("Reading selection  {} / {}",cursor,selection->count());
        }

        bool advance() {
            if (phase == Phase::Done) return true;
            auto until = std::chrono::steady_clock::now() + std::chrono::milliseconds(frameBudget);
            if (phase == Phase::Rollback) {
                rollbackSlice(until);
                return phase == Phase::Done;
            }
            if (!selection->count()) {
                error = "Select objects that are still in the level.";
                fail();
                return phase == Phase::Done;
            }
            auto* world = editor->getAllObjects();
            if (!world || world->count() != initialSlots + added->count()) {
                error = "Level changed. Select objects and try Decor again.";
                fail();
                return phase == Phase::Done;
            }
            bool pasted = false;
            do {
                bool sourcesDone = phase == Phase::Decorate && cursor == selection->count();
                if (batches.ready() || (sourcesDone && !batches.empty())) {
                    if (pasted) return false;
                    if (!pasteBatch()) {
                        fail();
                        return phase == Phase::Done;
                    }
                    pasted = true;
                    continue;
                }
                switch (phase) {
                    case Phase::Index:
                        if (cursor < levelObjects->count()) {
                            indexObject(static_cast<GameObject*>(levelObjects->objectAtIndex(cursor++)));
                        } else {
                            cursor = 0;
                            phase = Phase::Outline;
                        }
                        break;
                    case Phase::Outline:
                        if (cursor < selection->count()) {
                            mapStructure(static_cast<GameObject*>(selection->objectAtIndex(cursor++)));
                        } else {
                            perimeter.merge();
                            appendSky();
                            if(theme.platformScene()) panels.finish();
                            cursor = 0;
                            nextZone=zones.begin();
                            phase = zones.empty()?Phase::Decorate:Phase::Groups;
                        }
                        break;
                    case Phase::Groups:
                        if(nextZone==zones.end())phase=Phase::Decorate;
                        else {auto& [key,zone]=*nextZone++;if(!prepareZone(key,zone))fail();}
                        break;
                    case Phase::Decorate:
                        if (cursor < selection->count()) {
                            if (!decorateBlock(static_cast<GameObject*>(selection->objectAtIndex(cursor++)))) fail();
                        } else finish();
                        break;
                    case Phase::Rollback: return false;
                    case Phase::Done: break;
                }
                if (phase == Phase::Rollback || phase == Phase::Done) return phase == Phase::Done;
            } while (std::chrono::steady_clock::now() < until);
            return false;
        }
    };

    class DecorationProgress final : public Popup {
        std::unique_ptr<DecorationRun> run;
        CCLabelBMFont* status = nullptr;

        bool setup(std::unique_ptr<DecorationRun> job) {
            run = std::move(job);
            if (!Popup::init(280,122,"GJ_square05.png")) return false;
            setTitle("Winter Auto Decorator");
            status = CCLabelBMFont::create("","bigFont.fnt");
            status->setAlignment(kCCTextAlignmentCenter);
            status->setPosition({140,66});
            m_mainLayer->addChild(status);
            showProgress();
            auto* cancelButton = CCMenuItemSpriteExtra::create(ButtonSprite::create("Cancel",.5f),
                this,menu_selector(DecorationProgress::onClose));
            cancelButton->setPosition({140,28});
            m_buttonMenu->addChild(cancelButton);
            return true;
        }

        void showProgress() {
            status->setString(run->progress().c_str());
            status->limitLabelWidth(248,.50f,.22f);
        }

        void update(float) override {
            if (run->advance()) {
                unscheduleUpdate();
                Popup::onClose(nullptr);
            } else showProgress();
        }

        void onEnter() override {
            Popup::onEnter();
            scheduleUpdate();
        }

        void onExit() override {
            unscheduleUpdate();
            run->cancel();
            Popup::onExit();
        }

        void onClose(CCObject*) override {
            run->requestCancel();
            showProgress();
        }

    public:
        static void start(LevelEditorLayer* editor, CCArray* selection,std::optional<styles::prompt::Recipe> recipe) {
            if (editor->getUserObject(busyID)) return;
            auto run = std::make_unique<DecorationRun>(editor,selection,recipe);
            if (run->advance()) return;
            auto* popup = new DecorationProgress;
            if (!popup->setup(std::move(run))) {
                popup->run->cancel();
                delete popup;
                Notification::create("Could not open decoration progress",NotificationIcon::Error)->show();
                return;
            }
            popup->autorelease();
            popup->show();
        }
    };

}

class $modify(AutoDecoratorEditor, EditorUI) {
    struct Fields {
        std::string promptText;
        std::optional<styles::prompt::Recipe> nextPrompt;
    };
    bool init(LevelEditorLayer* editor) {
        if (!EditorUI::init(editor)) {
            return false;
        }

        auto sprite = ButtonSprite::create("Decor");
        sprite->setScale(0.55f);
        auto button = CCMenuItemSpriteExtra::create(
            sprite, this, menu_selector(AutoDecoratorEditor::onDecorate)
        );
        button->setID("auto-decorator-button");

        auto menu = CCMenu::create();
        menu->setID(menuID);
        menu->addChild(button);
        auto style = Mod::get()->getSettingValue<std::string>("style");
        auto* styleSprite = ButtonSprite::create(style.c_str(), 99, 0, 0.65f, true);
        styleSprite->setScale(0.53f);
        auto* styleButton = CCMenuItemSpriteExtra::create(
            styleSprite, this, menu_selector(AutoDecoratorEditor::onStylePicker)
        );
        styleButton->setID("auto-decorator-style");
        styleButton->setPosition({0.f, -21.f});
        menu->addChild(styleButton);
        venadix::editor_menu::add(this,menu);
        return true;
    }

    void showUI(bool show) {
        EditorUI::showUI(show);
        if (auto* menu = getChildByID(menuID)) {
            menu->setVisible(show);
        }
    }

    void onStylePicker(CCObject* sender) {
        if (m_isPaused || !m_editorLayer || m_editorLayer->m_playbackMode != PlaybackMode::Not) return;
        auto* button = static_cast<CCMenuItemSpriteExtra*>(sender);
        auto* label = static_cast<ButtonSprite*>(button->getNormalImage());
        auto* selection = getSelectedObjects();
        styles::Picker::open(label, m_fields->promptText, selection && selection->count(),
            [self = Ref<AutoDecoratorEditor>(this)](std::string text, auto recipe) {
                if (LevelEditorLayer::get() != self->m_editorLayer) return;
                self->m_fields->nextPrompt = recipe;
                if (!recipe) return;
                self->m_fields->promptText = std::move(text);
                auto selected = self->getSelectedObjects();
                if (selected && selected->count()) self->onDecorate(nullptr);
                else Notification::create("Prompt saved. Select objects, then tap Decor.", NotificationIcon::Info)->show();
            });
    }

    void onDecorate(CCObject*) {
        if (m_fields->nextPrompt) {
            if (m_isPaused || !m_editorLayer || m_editorLayer->m_playbackMode != PlaybackMode::Not ||
                m_editorLayer->getUserObject(busyID)) return;
            auto selection = getSelectedObjects();
            if (!selection || !selection->count()) {
                Notification::create("Select objects for your prompt first.", NotificationIcon::Info)->show();
                return;
            }
            decorateSelection(std::exchange(m_fields->nextPrompt, std::nullopt));
            return;
        }
        decorateSelection(std::nullopt);
    }

    void decorateSelection(std::optional<styles::prompt::Recipe> recipe) {
        auto* editor = m_editorLayer;
        if (!editor || m_isPaused || editor->m_playbackMode != PlaybackMode::Not) {
            return;
        }

        auto* selected = getSelectedObjects();
        if (!selected || selected->count() == 0) {
            if(!recipe) venadix::structures::Picker::open(editor);
            return;
        }

        DecorationProgress::start(editor,selected,recipe);
    }
};
