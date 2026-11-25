#pragma once
#include "insert.hpp"
#include "studio-model.hpp"
#include "../../image-importer/src/tint.hpp"
#include <map>

namespace winterbeat::studio {
inline Point point(CCPoint p) { return {p.x, p.y}; }
inline CCPoint cc(Point p) { return {p.x, p.y}; }
struct Source {
    GameObject* object;
    Point center;
    std::vector<Point> hull;
    std::string stamp; // Original artwork properties, excluding transformation and group ownership.
};
struct Selection {
    LevelEditorLayer* editor;
    Ref<CCArray> targets = CCArray::create();
    std::vector<Source> items;
    Point center{}, extent{};
    float start = 0;
    explicit Selection(LevelEditorLayer* ed) : editor(ed) {}
    bool read(CCArray* picked) {
        Point low{INFINITY, INFINITY}, high{-INFINITY, -INFINITY};
        float earliest = INFINITY;
        editor->m_drawGridLayer->sortSpeedObjects();
        for (auto obj : CCArrayExt<GameObject*>(picked)) {
            if (!obj || obj->isTrigger() || targets->containsObject(obj))
                continue;
            Source source{obj, point(obj->getPosition()), {}, {}};
            float w = std::abs(obj->m_width * obj->m_scaleX), h = std::abs(obj->m_height * obj->m_scaleY);
            auto fallback = obj->getObjectRect().size;
            if (w < .01f)
                w = std::max(1.f, fallback.width);
            if (h < .01f)
                h = std::max(1.f, fallback.height);
            std::vector<Point> corners{{-1, -1}, {1, -1}, {1, 1}};
            if (obj->m_objectType != GameObjectType::Slope)
                corners.push_back({-1, 1});
            for (auto p : corners) {
                p = {p.x * w * (obj->isFlipX() ? -.5f : .5f), p.y * h * (obj->isFlipY() ? -.5f : .5f)};
                p = source.center + rotate(p, obj->getRotation());
                source.hull.push_back(p);
                low = {std::min(low.x, p.x), std::min(low.y, p.y)};
                high = {std::max(high.x, p.x), std::max(high.y, p.y)};
            }
            std::string raw = obj->getSaveString(editor);
            if (raw.ends_with(';'))
                raw.pop_back();
            auto fields = geode::utils::string::split(raw, ",");
            for (size_t i = 0; i + 1 < fields.size(); i += 2) {
                auto& k = fields[i];
                if (k == "2" || k == "3" || k == "6" || k == "32" || k == "128" || k == "129" || k == "34" ||
                    k == "57" || k == "108" || k == "274" || k == "279")
                    continue;
                if (!source.stamp.empty())
                    source.stamp += ',';
                source.stamp += k + "," + fields[i + 1];
            }
            if (source.stamp.empty())
                return false;
            targets->addObject(obj);
            items.push_back(std::move(source));
            float time = editor->timeForPos(obj->getPosition(), 0, editor->getSelectedOrderChannel(), false,
                                            obj->m_uniqueID);
            if (std::isfinite(time))
                earliest = std::min(earliest, time);
        }
        center = (low + high) * .5f;
        extent = high - low;
        start = std::isfinite(earliest) ? std::max(0.f, earliest) : 0;
        return !items.empty() && std::isfinite(extent.x) && std::isfinite(extent.y);
    }
};
inline constexpr size_t objectBudget = 4096;
inline std::string brush(EditBatch& batch, Selection const& s, std::vector<Stamp> const& marks) {
    if (marks.empty())
        return "Draw a path first.";
    if (marks.size() * s.items.size() > objectBudget)
        return "Increase spacing or shorten the brush stroke.";
    std::string out;
    for (auto const& mark : marks)
        for (auto const& item : s.items) {
            auto o = item.object;
            auto p = cc(mark.pos + rotate((item.center - s.center) * mark.scale, mark.angle)) + batch.fileShift;
            fmt::format_to(std::back_inserter(out), "{},2,{:.3f},3,{:.3f},6,{:.3f},128,{:.5f},129,{:.5f};",
                           item.stamp, p.x, p.y, o->getRotation() + mark.angle, o->m_scaleX * mark.scale,
                           o->m_scaleY * mark.scale);
        }
    return batch.commit(out, marks.size() * s.items.size());
}
inline std::string motion(EditBatch& batch, Selection const& s, std::vector<Frame> const& frames) {
    if (frames.size() < 2)
        return "Add a keyframe first.";
    if (std::all_of(frames.begin(), frames.end(),
                    [](auto const& f) { return length(f.offset) < .01f && std::abs(f.angle) < .01f; }))
        return "Drag the selection or change its angle.";
    int group = batch.groupFor(s.targets.data());
    if (!group)
        return "No free group or an object already uses 10 groups.";
    bool rotates =
        std::any_of(frames.begin(), frames.end(), [](auto const& f) { return std::abs(f.angle) > .001f; });
    int pivot = rotates ? batch.freeGroup() : 0;
    if (rotates && !pivot)
        return "No free group for the rotation centre.";
    std::string out;
    size_t count = 0;
    if (pivot) {
        auto p = cc(s.center) + batch.fileShift;
        // An invisible, non-solid decoration moves with the artwork and supplies the Rotate centre.
        out = fmt::format("1,3638,2,{:.4f},3,{:.4f},20,{},135,1,57,{};", p.x, p.y, batch.layer, pivot);
        ++count;
    }
    for (size_t i = 1; i < frames.size(); ++i) {
        auto a = frames[i - 1], b = frames[i];
        int channel = 0;
        auto p = batch.timed(s.start + a.time, s.center.y + 65, channel);
        if (!p)
            return "Could not place a keyframe on the timeline.";
        float duration = b.time - a.time;
        // Move fields are serialized in world units. Snap each endpoint before differencing.
        int dx = std::lround(b.offset.x) - std::lround(a.offset.x),
            dy = std::lround(b.offset.y) - std::lround(a.offset.y);
        if (dx || dy) {
            for (int moved : {group, pivot}) {
                if (!moved)
                    continue;
                fmt::format_to(std::back_inserter(out),
                               "1,901,2,{:.4f},3,{:.4f},36,1,20,{},51,{},10,{:.4f},28,{},29,{},170,{};", p->x,
                               p->y, batch.layer, moved, duration, dx, dy, channel);
                ++count;
            }
        }
        int angle = std::lround(b.angle) - std::lround(a.angle);
        if (angle) {
            fmt::format_to(std::back_inserter(out),
                           "1,1346,2,{:.4f},3,{:.4f},36,1,20,{},51,{},71,{},68,{},69,{},10,{:.4f},170,{};", p->x,
                           p->y, batch.layer, group, pivot, angle % 360, angle / 360, duration, channel);
            ++count;
        }
    }
    return batch.commit(out, count);
}
inline std::string light(EditBatch& batch, Selection const& s, Point lamp, float radius, ccColor3B color) {
    std::string out;
    size_t count = 0;
    auto art = [&](int id, Point pos, float width, float height, float rotation, float power, int order,
                   int zLayer) {
        auto p = cc(pos) + batch.fileShift;
        const auto hsv = mosaic::tint(
            {(uint8_t)(color.r * power), (uint8_t)(color.g * power), (uint8_t)(color.b * power)}, true);
        float nativeW = 30, nativeH = id == 503 ? 20.f : 30.f;
        auto name = ObjectToolbox::sharedState()->intKeyToFrame(id);
        if (auto frame = name ? CCSpriteFrameCache::sharedSpriteFrameCache()->spriteFrameByName(name) : nullptr) {
            auto size = frame->getOriginalSize();
            if (size.width > 0 && size.height > 0) {
                nativeW = size.width;
                nativeH = size.height;
            }
        }
        fmt::format_to(std::back_inserter(out),
                       "1,{},2,{:.3f},3,{:.3f},6,{:.3f},20,{},24,{},25,{},128,{:.5f},129,{:.5f},21,1011,22,1011,"
                       "41,1,42,1,43,{},44,{},64,1,67,1;",
                       id, p.x, p.y, rotation, batch.layer, zLayer, order, width / nativeW, height / nativeH, hsv,
                       hsv);
        ++count;
    };
    for (auto const& item : s.items)
        for (auto e : lighting(item.hull, lamp, radius)) {
            auto mid = (e.a + e.b) * .5f, along = e.b - e.a;
            float len = length(along), angle = -std::atan2(along.y, along.x) * 57.29578f;
            auto toward = rotate({0, 1}, angle);
            if (dot(toward, lamp - mid) < 0) {
                angle += 180;
                toward = toward * -1;
            }
            float depth = 3 + e.power * 7;
            int order = std::clamp(item.object->getObjectZOrder() + 1, -999, 995);
            int z = int(item.object->getObjectZLayer());
            art(503, mid + toward * (depth * .5f), len, depth, angle, e.power * .8f, order, z);
            art(3638, mid, len, .7f + 1.4f * e.power, angle, .3f + .7f * e.power, order + 1, z);
        }
    if (!count)
        return "Move the light closer to a selected face.";
    art(3637, lamp, 5, 5, 0, 1, 10, int(ZLayer::T3));
    return batch.commit(out, count);
}
inline std::string wave(EditBatch& batch, Selection const& s, Take const& take, double offset, Point from,
                        Point to, bool outward, int spread, ccColor3B color) {
    if (take.taps.empty())
        return "Record a beat first.";
    if (s.items.size() < 2 || length(to - from) < 1)
        return "Select two lamps and drag across them.";
    std::map<int, Ref<CCArray>> rows;
    for (auto const& item : s.items) {
        auto delay = int(std::lround(wavePhase(item.center, from, to, outward) * spread));
        auto& row = rows[delay];
        if (!row)
            row = CCArray::create();
        row->addObject(item.object);
    }
    if (rows.size() < 2)
        return "Drag along lamps at different distances.";
    if (rows.size() * take.taps.size() > objectBudget)
        return "Shorten the take or select fewer lamps.";
    std::ostringstream out;
    out.imbue(std::locale::classic());
    for (auto const& [delay, objects] : rows) {
        int id = batch.groupFor(objects.data());
        if (!id)
            return "No free group or a lamp already uses 10 groups.";
        for (auto ms : take.taps) {
            int channel = 0;
            auto p = batch.timed(float(levelTime(ms, offset) + delay / 1000.), s.center.y + 65, channel);
            if (!p)
                return "Could not map the beats to the level.";
            writePulse(out, p->x, p->y, batch.layer, color.r, color.g, color.b, id, channel);
        }
    }
    return batch.commit(out.str(), rows.size() * take.taps.size());
}
} // namespace winterbeat::studio
