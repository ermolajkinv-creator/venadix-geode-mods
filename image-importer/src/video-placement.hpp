#pragma once
#include "placement.hpp"
#include "video-record.hpp"

namespace mosaic::video {
class MoviePlacement : public ObjectBatch {
    Clip const& clip;
    bool follow;
    std::vector<int> groups, events;
    std::vector<Control> triggers;
    int moveGroup = 0;
    float step = 0, left = 0, bottom = 0, entry = 0, endMarker = 0, baseY = 0;
    CCSize native{};
    size_t frame = 0, tile = 0;

    void appendTrigger(std::string& text, size_t i) const {
        auto it = std::back_inserter(text);
        if (i == triggers.size()) {
            fmt::format_to(it,"1,901,2,{:.3f},3,{:.3f},36,1,20,{},51,{},58,1,143,1,29,0,30,0,10,{:.6f};",
                entry,baseY+60,layer,moveGroup,clip.duration/double(second));
            return;
        }
        auto const& c = triggers[i];
        // Spawn-triggered controls can sit beside the timing column. All normal Spawns share its X.
        float x = c.atOrigin ? 0 : entry + (c.member ? 30 : 0);
        if (i+1 == triggers.size()) x=endMarker;
        float y = baseY + 15*float(i%12);
        text += record(c,x,y,layer);
    }
public:
    MoviePlacement(LevelEditorLayer* ed, short layer, Clip const& movie, bool track)
      : ObjectBatch(ed,layer), clip(movie), follow(track) {}
    std::string prepare() {
        auto const& pic = clip.frames.front().art.preview;
        auto name = ObjectToolbox::sharedState()->intKeyToFrame(panel);
        auto sprite = name ? CCSpriteFrameCache::sharedSpriteFrameCache()->spriteFrameByName(name) : nullptr;
        auto world = editor->getAllObjects();
        if (!sprite || !world) return "Could not prepare the video screen.";
        native = sprite->getOriginalSize();
        if (native.width <= 0 || native.height <= 0) return "Invalid decoration size.";
        auto center = fileCenter(editor.data());
        if (!center) return "Could not locate the editor camera.";
        std::unordered_set<int> reserved;
        size_t n = clip.frames.size();
        for (size_t i = 0; i < 2*n+1+size_t(follow); ++i) {
            int id = editor->getNextFreeGroupID(reserved);
            if (id <= 0 || id > 9999 || reserved.find(id) != reserved.end())
                return "Not enough free groups. Reduce the FPS or clip length.";
            reserved.insert(id);
            if (i < n) groups.push_back(id);
            else if (i <= 2*n) events.push_back(id);
            else moveGroup = id;
        }
        triggers = controls(clip,groups,events);
        step = 360.f / std::max(pic.width,pic.height);
        left = std::max(0.f,center->x-step*pic.width/2);
        bottom = std::max(0.f,center->y-step*pic.height/2);
        entry = std::max(30.f, left + (follow ? step*pic.width/2 : 0));
        // Put the final (spawn-triggered) Toggle at the visual end of the clip.
        // This also gives a new classic level enough length to play the whole video.
        float startTime = editor->timeForPos({entry,0},0,0,false,0);
        float endX = editor->posForTime(startTime + float(clip.duration)/second).x;
        endMarker = std::isfinite(endX) ? std::max(entry,endX) : entry;
        baseY = bottom + step*pic.height + 30;
        initialCount = world->count();
        return {};
    }
    bool advance() {
        if (!canAppend()) return false;
        bool isArt = frame < clip.frames.size();
        std::string text;
        size_t n = 0;
        if (isArt) {
            while (n < 128 && frame < clip.frames.size()) {
                auto const& art = clip.frames[frame].art;
                auto const& t = art.tiles[tile++];
                appendPanel(text,t,false,layer,left+(t.x+t.width*.5f)*step,
                    bottom+(art.preview.height-t.y-t.height*.5f)*step,
                    step*t.width/native.width,step*t.height/native.height,groups[frame],moveGroup);
                ++n;
                if (tile == art.tiles.size()) { ++frame; tile = 0; }
            }
        } else {
            size_t first = count()-clip.tiles;
            n = std::min<size_t>(128,triggers.size()+size_t(follow)-first);
            for (size_t i = first; i < first+n; ++i) appendTrigger(text,i);
        }
        return n && append(text,n,isArt);
    }
};
}
