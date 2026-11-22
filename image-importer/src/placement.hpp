#pragma once

#include "image.hpp"
#include <Geode/Geode.hpp>
#include <algorithm>
#include <array>
#include <cmath>
#include <unordered_set>

namespace mosaic {
using namespace geode::prelude;
inline constexpr int panel = 3638;

inline std::string tint(mosaic::Pixel c, bool precise) {
    int high = std::max({c.r,c.g,c.b}), low = std::min({c.r,c.g,c.b});
    int range = high-low;
    double hue = 0.;
    if (range) {
        if (high == c.r) hue = double(c.g-c.b)/range;
        else if (high == c.g) hue = 2.+double(c.b-c.r)/range;
        else hue = 4.+double(c.r-c.g)/range;
    }
    double degrees = precise ? hue*60. : std::round(hue*60.);
    if (degrees > 180.) degrees -= 360.;
    return fmt::format("{:.{}f}a{:.5f}a{:.5f}a1a1",degrees,precise ? 5 : 0,
        high ? double(range)/high : 0.,high/255.-1.);
}

// getSaveString uses the level-file origin, which can differ from the editor's view coordinates.
inline std::optional<CCPoint> fileCenter(LevelEditorLayer* ed) {
    auto win = CCDirector::get()->getWinSize();
    auto view = ed->m_objectLayer->convertToNodeSpace({win.width*.5f,win.height*.5f});
    if (!std::isfinite(view.x) || !std::isfinite(view.y)) return {};
    auto* probe = ed->createObject(panel,view,true);
    if (!probe) return {};
    auto text = probe->getSaveString(ed);
    auto offset = view-probe->getPosition();
    ed->removeObject(probe,true);
    std::string_view record(text.c_str(),text.size());
    if (record.empty()) return {};
    if (record.ends_with(';')) record.remove_suffix(1);
    auto fields = geode::utils::string::split(record,",");
    CCPoint center{0,0};
    for (size_t i=0; i+1<fields.size(); i+=2) {
        if (fields[i]!="2" && fields[i]!="3") continue;
        auto value = geode::utils::numFromString<float>(fields[i+1]);
        if (!value || !std::isfinite(value.unwrap())) return {};
        if (fields[i]=="2") center.x = value.unwrap(); else center.y = value.unwrap();
    }
    return center+offset;
}

// Keep partial imports out of the undo history until the entire picture exists.
class Placement {
    Ref<LevelEditorLayer> editor;
    mosaic::Plan const& plan;
    short layer;
    std::array<int,256> groups{};
    Ref<CCArray> added = CCArray::create();
    Ref<CCArray> art = CCArray::create();
    CCSize native{};
    float stepX=0, stepY=0, left=0, bottom=0;
    size_t initialCount=0;
    bool committed=false;

    void appendTile(std::string& text, mosaic::Tile const& t) const {
        float x = left+(t.x+t.width*.5f)*stepX;
        float y = bottom+(plan.preview.height-t.y-t.height*.5f)*stepY;
        auto hsv = tint(t.color,plan.sourceColors);
        fmt::format_to(std::back_inserter(text),
            "1,3638,2,{:.4f},3,{:.4f},20,{},24,{},25,1,128,{:.5f},129,{:.5f},"
            "21,1011,22,1011,41,1,42,1,43,{},44,{},96,1,64,1,67,1",
            x,y,layer,static_cast<int>(ZLayer::T1),stepX*t.width/native.width,
            stepY*t.height/native.height,hsv,hsv);
        if (int group=groups[t.color.a]) fmt::format_to(std::back_inserter(text),",57,{}",group);
        text.push_back(';');
    }
public:
    Placement(LevelEditorLayer* ed, mosaic::Plan const& p, short target)
      : editor(ed), plan(p), layer(target) {}

    std::string prepare(float pixelSize) {
        auto* name = ObjectToolbox::sharedState()->intKeyToFrame(panel);
        auto* frame = name ? CCSpriteFrameCache::sharedSpriteFrameCache()->spriteFrameByName(name) : nullptr;
        auto* world = editor->getAllObjects();
        if (!frame || !world || plan.tiles.empty()) return "Image placement is unavailable.";
        native = frame->getOriginalSize();
        if (!(native.width>0 && native.height>0)) return "The square decoration has no dimensions.";
        gd::unordered_set<int> reserved;
        for (auto a : plan.opacityLevels) {
            int id=editor->getNextFreeGroupID(reserved);
            if (id<=0 || id>9999 || reserved.find(id)!=reserved.end())
                return "Not enough free groups for PNG transparency. Try a pixel-art detail setting.";
            reserved.insert(id);
            groups[a]=id;
        }
        auto center=fileCenter(editor.data());
        if (!center) return "Could not locate the editor camera.";
        float width=plan.canvasWidth*pixelSize, height=plan.canvasHeight*pixelSize;
        stepX=width/plan.preview.width;
        stepY=height/plan.preview.height;
        left=std::max(0.f,center->x-width*.5f);
        bottom=std::max(0.f,center->y-height*.5f);
        initialCount=world->count();
        return {};
    }

    size_t count() const { return added->count(); }
    bool advance() {
        auto* world=editor->getAllObjects();
        if (!world || world->count()!=initialCount+count()) return false;
        size_t first=count();
        bool isArt=first<plan.tiles.size();
        size_t end=std::min(first+192,isArt ? plan.tiles.size() : plan.objectCount());
        std::string text;
        text.reserve((end-first)*150);
        for (size_t i=first; i<end; ++i) {
            if (isArt) appendTile(text,plan.tiles[i]);
            else {
                auto a=plan.opacityLevels[i-plan.tiles.size()];
                fmt::format_to(std::back_inserter(text),
                    "1,1007,2,0,3,{},20,{},10,0,35,{:.6f},51,{};",
                    30*(1+i-plan.tiles.size()),layer,a/255.,groups[a]);
            }
        }
        auto* batch=editor->createObjectsFromString(text.c_str(),true,false);
        if (!batch) return false;
        added->addObjectsFromArray(batch);
        if (isArt) art->addObjectsFromArray(batch);
        return batch->count()==end-first;
    }

    void commit() {
        editor->addToUndoList(UndoObject::createWithArray(added,UndoCommand::Paste),false);
        committed=true;
        auto* ui=editor->m_editorUI;
        ui->deselectAll();
        ui->selectObjects(art,true);
        ui->updateButtons();
        ui->updateObjectInfoLabel();
    }
    ~Placement() {
        if (committed || !count()) return;
        if (auto* world=editor->getAllObjects()) {
            std::unordered_set<GameObject*> live;
            for (auto* object : CCArrayExt<GameObject*>(world)) live.insert(object);
            for (auto* object : CCArrayExt<GameObject*>(added.data()))
                if (live.erase(object)) editor->removeObject(object,true);
        }
        if (auto* ui=editor->m_editorUI) { ui->updateButtons(); ui->updateObjectInfoLabel(); }
    }
};
}
