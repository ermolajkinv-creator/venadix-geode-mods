#pragma once

namespace editortools {
    // All coordinates are relative to a unit plate or tooth. The caller owns the drawing.
    struct Ink {
        void* context;
        void (*stroke)(void*, float x1, float y1, float x2, float y2, float width, float light);
        void (*disc)(void*, float x, float y, float diameter, float light);
    };
    struct MonsterFinish {
        int style = 0;
        bool glow = false;
        void (*paint)(int style, bool tooth, bool focal, bool mirror, Ink const&) = nullptr;
    };
    inline constexpr char monsterFinishEvent[] = "editortools.auto-decorator/monster-finish-v1";
}
