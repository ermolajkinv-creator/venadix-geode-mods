#pragma once

#include "structures.hpp"
#include <Geode/Geode.hpp>
#include <Geode/ui/Notification.hpp>
#include <Geode/ui/Popup.hpp>
#include <algorithm>

namespace venadix::structures {
    using namespace geode::prelude;

    class Picker final : public Popup {
        Ref<LevelEditorLayer> editor;

        static CCNode* thumbnail(Pattern const& p) {
            auto* card = CCLayerColor::create({27,38,55,255}, 104.f, 47.f);
            card->ignoreAnchorPointForPosition(false);
            auto* ink = CCDrawNode::create();
            card->addChild(ink);
            float cell = std::min(8.f, 27.f / p.height());
            float left = (104.f - cell * p.width()) * .5f;
            float bottom = 15.f + (28.f - cell * p.height()) * .5f;
            forEachTile(p, [&](Tile tile) {
                float x = left + tile.x * cell, y = bottom + tile.y * cell;
                float s = cell - .38f;
                CCPoint shape[] = {{x,y}, {x+s,y}, {x+s,y+s}, {x,y+s}};
                ccColor4F color{.46f,.81f,.88f,1.f};
                if (tile.id == 8) {
                    shape[2] = CCPoint{x+s*.5f,y+s};
                    color = {.98f,.66f,.31f,1.f};
                } else if (tile.id == 371) {
                    shape[2] = CCPoint{tile.flipX ? x : x+s,y+s};
                    if (tile.flipY) {
                        for (int i = 0; i < 3; ++i) shape[i].y = y + s - (shape[i].y - y);
                        std::swap(shape[0],shape[1]);
                    }
                    color = {.68f,.91f,.83f,1.f};
                }
                ink->drawPolygon(shape, tile.id == 1 ? 4 : 3, color, 0, color);
                return true;
            });
            auto* name = CCLabelBMFont::create(p.name, "bigFont.fnt");
            name->setPosition({52,8});
            name->limitLabelWidth(96,.41f,.30f);
            card->addChild(name);
            return card;
        }

        bool setup(LevelEditorLayer* level) {
            if (!level || !level->m_editorUI || !level->m_objectLayer || !Popup::init(346,264,"GJ_square05.png")) return false;
            editor = level;
            setTitle("Structures","goldFont.fnt",.72f,17.f);
            for (size_t i = 0; i < patterns.size(); ++i) {
                auto* button = CCMenuItemSpriteExtra::create(thumbnail(patterns[i]),this,menu_selector(Picker::onPlace));
                button->setTag(static_cast<int>(i));
                button->setPosition({65.f + 108.f*(i%3),208.f - 50.f*(i/3)});
                m_buttonMenu->addChild(button);
            }
            auto* hint = CCLabelBMFont::create("Tap a shape to place it at the center of your view.","bigFont.fnt");
            hint->setPosition({173,17});
            hint->limitLabelWidth(314,.34f,.24f);
            m_mainLayer->addChild(hint,2);
            return true;
        }

        void onPlace(CCObject* sender) {
            auto index = static_cast<size_t>(static_cast<CCNode*>(sender)->getTag());
            if (index >= patterns.size()) return;
            auto* ui = editor->m_editorUI;
            if (ui->m_isPaused || editor->m_playbackMode != PlaybackMode::Not) return;
            short layer = std::max<short>(0, editor->m_currentLayer);
            if (editor->isLayerLocked(layer)) {
                Notification::create("Unlock the target editor layer first",NotificationIcon::Warning)->show();
                return;
            }

            auto const& pattern = patterns[index];
            auto* objects = editor->m_objectLayer;
            auto win = CCDirector::get()->getWinSize();
            auto center = objects->convertToNodeSpace({win.width*.5f,win.height*.5f});
            if (!std::isfinite(center.x) || !std::isfinite(center.y)) return;
            CCPoint origin{firstCenter(center.x,pattern.width()),firstCenter(center.y,pattern.height())};
            auto* added = CCArray::create();
            bool complete = forEachTile(pattern,[&](Tile t) {
                CCPoint pos = origin + CCPoint{30.f*t.x,30.f*t.y};
                auto* object = editor->createObject(t.id,pos,true);
                if (!object) return false;
                object->m_editorLayer = layer;
                if (t.flipX) object->setFlipX(true);
                if (t.flipY) object->setFlipY(true);
                added->addObject(object);
                return true;
            });
            if (!complete) {
                for (auto* object : CCArrayExt<GameObject*>(added)) editor->removeObject(object,true);
                ui->updateButtons();
                Notification::create("Could not place the structure",NotificationIcon::Error)->show();
                return;
            }

            editor->addToUndoList(UndoObject::createWithArray(added,UndoCommand::Paste),false);
            ui->changeSelectedObjects(added,true);
            ui->updateButtons();
            ui->updateObjectInfoLabel();
            onClose(nullptr);
        }
    public:
        static void open(LevelEditorLayer* editor) {
            auto* popup = new Picker;
            if (popup->setup(editor)) { popup->autorelease(); popup->show(); }
            else delete popup;
        }
    };
}
