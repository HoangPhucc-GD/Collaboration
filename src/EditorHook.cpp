#include <Geode/Geode.hpp>
#include <Geode/modify/EditorPauseLayer.hpp>
#include <Geode/binding/GJGameLevel.hpp>
#include <Geode/binding/LevelEditorLayer.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/utils/general.hpp>

#include "Account.hpp"
#include "CollabId.hpp"
#include "CollabStore.hpp"
#include "Popups.hpp"
#include "Ui.hpp"

#include <array>
#include <vector>

using namespace geode::prelude;

namespace {
    constexpr float BUTTON_W = 140.f;
    constexpr float BUTTON_H = 26.f;
    constexpr float EDGE_GAP = 8.f;   // distance from the screen edge
    constexpr float CLEARANCE = 4.f;  // free space wanted around the button

    char const* const TURN_TEXT = "TURN TO COLLAB";
    char const* const CHAT_TEXT = "COLLAB CHAT";

    std::string levelNameOf(LevelEditorLayer* layer) {
        if (!layer || !layer->m_level) return "Untitled";
        std::string name = layer->m_level->m_levelName.c_str();
        return name.empty() ? "Untitled" : name;
    }

    // screen rectangles of every button already in the layer
    void collectButtons(CCNode* node, std::vector<CCRect>& out) {
        if (!node || !node->isVisible()) return;
        if (auto item = typeinfo_cast<CCMenuItem*>(node)) {
            out.push_back(ui::worldRect(item));
            return;
        }
        if (node->getChildrenCount() == 0) return;
        for (CCNode* child : CCArrayExt<CCNode*>(node->getChildren())) {
            collectButtons(child, out);
        }
    }

    bool overlaps(CCRect const& a, CCRect const& b) {
        return a.getMinX() < b.getMaxX() && a.getMaxX() > b.getMinX() &&
               a.getMinY() < b.getMaxY() && a.getMaxY() > b.getMinY();
    }

    // The pause menu has no free slot we know of, and its layout differs between
    // devices. So look at where the buttons really are and use the first corner or
    // edge spot that doesn't touch any of them.
    CCPoint findFreeSpot(CCNode* layer) {
        std::vector<CCRect> taken;
        collectButtons(layer, taken);

        auto const win = CCDirector::get()->getWinSize();
        float const halfW = BUTTON_W / 2 + EDGE_GAP;
        float const halfH = BUTTON_H / 2 + EDGE_GAP;
        std::array<CCPoint, 6> const candidates = {
            CCPoint(win.width - halfW, halfH),              // bottom right
            CCPoint(halfW, halfH),                          // bottom left
            CCPoint(win.width - halfW, win.height - halfH), // top right
            CCPoint(halfW, win.height - halfH),             // top left
            CCPoint(win.width / 2, halfH),                  // bottom middle
            CCPoint(win.width / 2, win.height - halfH),     // top middle
        };
        for (auto const& center : candidates) {
            CCRect const area(
                center.x - BUTTON_W / 2 - CLEARANCE, center.y - BUTTON_H / 2 - CLEARANCE,
                BUTTON_W + CLEARANCE * 2, BUTTON_H + CLEARANCE * 2
            );
            bool free = true;
            for (auto const& rect : taken) {
                if (overlaps(area, rect)) { free = false; break; }
            }
            if (free) return center;
        }
        return candidates[0];
    }

    void showCreated(Collab const& collab) {
        auto const id = collab.id;
        createQuickPopup(
            "Collab created",
            fmt::format(
                "Your collab ID is:\n{}\n\nSend it to your friend. They can find it with SEARCH BY ID.",
                collabid::pretty(id)
            ),
            "Close", "Copy ID",
            [id](auto, bool copy) {
                if (copy) utils::clipboard::write(collabid::pretty(id).c_str());
            }
        );
    }

    // `button` and `holder` are used to change the button's label after the switch
    void onPressed(std::string levelName, ui::Button button, Ref<CCNode> holder) {
        auto const account = currentAccount();
        if (!account.loggedIn()) {
            FLAlertLayer::create(
                "Collaboration", "Log in to your Geometry Dash account first.", "OK"
            )->show();
            return;
        }

        // already a collab: the button opens its chat
        if (auto existing = CollabStore::get().findByLevel(levelName, account.name)) {
            if (auto popup = ChatPopup::create(existing->id)) popup->show();
            return;
        }

        createQuickPopup(
            "Turn to collab",
            fmt::format(
                "Do you want to turn \"{}\" into a Collaboration?\n\n"
                "This is a prototype, so nothing is uploaded yet.",
                ui::plain(levelName)
            ),
            "No", "Yes",
            [levelName, button, holder](auto, bool yes) mutable {
                if (!yes) return;
                auto const host = currentAccount();
                if (!host.loggedIn()) return;
                auto const collab = CollabStore::get().create(levelName, host.name);
                // the pause menu may have been closed while the question was open
                if (holder && holder->getParent()) {
                    ui::setButtonText(button, CHAT_TEXT, .36f);
                    ui::setButtonColor(button, ui::INDIGO);
                }
                showCreated(collab);
            }
        );
    }

    void addCollabButton(CCNode* layer, LevelEditorLayer* editor) {
        auto const levelName = levelNameOf(editor);
        auto const account = currentAccount();
        bool const isCollab = account.loggedIn() &&
            CollabStore::get().findByLevel(levelName, account.name) != nullptr;

        auto button = ui::makeButton(
            isCollab ? CHAT_TEXT : TURN_TEXT, BUTTON_W, BUTTON_H,
            isCollab ? ui::INDIGO : ui::GREEN, .36f
        );
        // The callback must not point at local variables of this function: they are
        // gone when it runs. `holder` keeps the button picture alive instead, and its
        // parent is empty once the pause menu has been closed.
        Ref<CCNode> holder(button.node);
        auto item = ui::makeItem(button, [levelName, button, holder] {
            onPressed(levelName, button, holder);
        });
        item->setID("collab-button"_spr);

        auto menu = CCMenu::create();
        menu->setID("collab-menu"_spr);
        menu->setPosition(CCPoint(0.f, 0.f));
        item->setPosition(layer->convertToNodeSpace(findFreeSpot(layer)));
        menu->addChild(item);
        layer->addChild(menu, 100);
    }
}

class $modify(CollabPauseLayer, EditorPauseLayer) {
    bool init(LevelEditorLayer* layer) {
        if (!EditorPauseLayer::init(layer)) return false;
        addCollabButton(this, layer);
        return true;
    }
};
