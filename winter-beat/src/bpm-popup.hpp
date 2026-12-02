#pragma once
#include "bpm-layout.hpp"
#include "../../editor-layout/selection-edit.hpp"
#include <Geode/ui/Popup.hpp>
#include <Geode/ui/TextInput.hpp>
#include <Geode/ui/Notification.hpp>
#include <chrono>

namespace winterbeat {
using namespace geode::prelude;
class BPMPopup final : public Popup {
    Ref<LevelEditorLayer> editor;
    TextInput *bpm=nullptr,*bars=nullptr,*offset=nullptr;
    CCLabelBMFont* summary=nullptr;
    std::vector<double> taps;
    void message(std::string const& text) {
        summary->setString(text.c_str());
        summary->limitLabelWidth(300,.36f,.24f);
    }
    std::optional<std::vector<layout::Beat>> read() const {
        auto tempo=numFromString<double>(bpm->getString());
        auto length=numFromString<int>(bars->getString());
        auto first=numFromString<double>(offset->getString());
        if (!tempo || !length || !first || !editor->m_levelSettings) return {};
        return layout::plan(tempo.unwrap(),length.unwrap(),first.unwrap(),editor->m_levelSettings->m_songOffset);
    }
    void preview() {
        auto plan=read();
        if (!plan) { message("40-300 BPM, 1-64 bars, offset within 3600 s."); return; }
        auto jumps=std::count_if(plan->begin(),plan->end(),[](auto beat){return beat.spikes>0;});
        message(fmt::format("{} beats   /   {} jumps   /   last beat {:.1f} s",plan->size(),jumps,plan->back().time));
    }
    void tap(CCObject*) {
        double now=std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
        if (!taps.empty() && now-taps.back()>1.6) taps.clear();
        if (!taps.empty() && now-taps.back()<.16) return;
        taps.push_back(now);
        if (taps.size()>8) taps.erase(taps.begin());
        if (taps.size()==1) { message("Tap again on the next beat."); return; }
        auto tempo=60*(taps.size()-1)/(taps.back()-taps.front());
        if (tempo>=40 && tempo<=300) { bpm->setString(fmt::format("{:.2f}",tempo)); preview(); }
        else message("Tap a steady beat between 40 and 300 BPM.");
    }
    void generate(CCObject*) {
        auto plan=read();
        auto ed=editor.data();
        if (!plan) { preview(); return; }
        if (ed!=LevelEditorLayer::get() || ed->m_playbackMode!=PlaybackMode::Not || !ed->m_editorUI ||
            ed->m_editorUI->m_isPlayingMusic || !ed->getAllObjects() || !ed->m_drawGridLayer) {
            message("Stop playback in the level editor."); return;
        }
        auto st=ed->m_levelSettings;
        if (st->m_platformerMode || st->m_startMode!=0 || st->m_startMini || st->m_startDual ||
            st->m_rotateGameplay || st->m_reverseGameplay) {
            message("Use a classic level starting with a normal cube."); return;
        }

        venadix::selection_edit::EditBatch batch(ed);
        batch.layer=std::max<short>(0,ed->m_currentLayer);
        if (ed->isLayerLocked(batch.layer)) { message("Unlock the current editor layer."); return; }
        auto all=ed->getAllObjects();
        if (all->count()) {
            auto shift=venadix::selection_edit::fileOffset(static_cast<GameObject*>(all->firstObject()),ed);
            if (!shift) { message("Could not read the level coordinates."); return; }
            batch.fileShift=*shift;
        }
        ed->m_drawGridLayer->sortSpeedObjects();
        auto xAt=[&](double time)->std::optional<float> {
            int channel=0;
            auto p=batch.timed(float(time),0,channel);
            if (!p || channel!=0 || p->x<0 || p->x>999000.f) return {};
            return p->x;
        };
        auto end=xAt(plan->back().time+.65);
        if (!end) { message("Choose a shorter, forward-moving section."); return; }
        for (auto object:CCArrayExt<GameObject*>(all)) {
            if (object->getPositionX()+batch.fileShift.x > *end+30) continue;
            if (object->m_objectType!=GameObjectType::Decoration) {
                message("Use a level with an empty gameplay section."); return;
            }
        }
        std::string records;
        size_t count=0;
        auto put=[&](int id,float x,float y,float scale) {
            fmt::format_to(std::back_inserter(records),"1,{},2,{:.3f},3,{:.3f},32,{:.3f},20,{};",
                           id,x,y,scale,batch.layer);
            ++count;
        };
        for (auto beat:*plan) {
            auto x=xAt(beat.time);
            if (!x) { message("Could not map every beat."); return; }
            // Small floor dots mark the input time. Place the hazard under the arc of that jump.
            put(3637,*x,4,beat.spikes ? .32f : beat.downbeat ? .21f : .12f);
            if (beat.pad) put(35,*x,15,1);
            if (beat.spikes) {
                auto apex=xAt(beat.time+.23);
                if (!apex || *apex<=*x) { message("Unsupported timeline direction."); return; }
                if (beat.spikes==1) put(8,*apex,15,1);
                else { put(8,*apex-9,9,.60f); put(8,*apex+9,9,.60f); }
            }
        }
        put(3637,*end,6,.4f);
        if (auto error=batch.commit(records,count); !error.empty()) { message(error); return; }
        Notification::create(fmt::format("Placed {} beats. Undo restores the level.",plan->size()),
                             NotificationIcon::Success)->show();
        onClose(nullptr);
    }
    TextInput* field(char const* name,char const* initial,char const* allowed,float x) {
        auto label=CCLabelBMFont::create(name,"bigFont.fnt");
        label->setScale(.36f); label->setPosition({x,135}); m_mainLayer->addChild(label);
        auto input=TextInput::create(91,name);
        input->setScale(.86f); input->setPosition({x,110}); input->setFilter(allowed);
        input->setMaxCharCount(9); input->setString(initial); m_mainLayer->addChild(input);
        return input;
    }
    bool setup(LevelEditorLayer* ed) {
        if (!Popup::init(326,185,"GJ_square05.png")) return false;
        editor=ed; setTitle("BPM Layout");
        bpm=field("BPM","120","0123456789.",60);
        bars=field("Bars (4/4)","8","0123456789",163);
        offset=field("Beat 1 in song (s)","0","-0123456789.",266);
        auto help=CCLabelBMFont::create("Jump on large dots. Yellow pads launch you.","chatFont.fnt");
        help->limitLabelWidth(300,.64f,.38f); help->setPosition({163,81}); m_mainLayer->addChild(help);
        summary=CCLabelBMFont::create("","bigFont.fnt");
        summary->setPosition({163,61}); m_mainLayer->addChild(summary);
        for (auto input:{bpm,bars,offset}) input->setCallback([this](auto const&){preview();});
        auto button=[&](char const* text,float x,SEL_MenuHandler callback) {
            auto item=CCMenuItemSpriteExtra::create(ButtonSprite::create(text,.55f),this,callback);
            item->setPosition({x,28}); m_buttonMenu->addChild(item);
        };
        button("Tap BPM",83,menu_selector(BPMPopup::tap));
        button("Generate",242,menu_selector(BPMPopup::generate));
        preview(); return true;
    }
public:
    static void open(LevelEditorLayer* ed) {
        auto p=new BPMPopup;
        if (p->setup(ed)) { p->autorelease(); p->show(); }
        else delete p;
    }
};
}
