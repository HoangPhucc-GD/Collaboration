#include <Geode/Geode.hpp>
#include <Geode/modify/CreatorLayer.hpp>

#include "Popups.hpp"
#include "Ui.hpp"

using namespace geode::prelude;

namespace {
    constexpr float BUTTON_SIZE = 76.f;

    // the picture of the button plus a small caption under it
    CCNode* makeButtonArt() {
        auto holder = CCNode::create();
        holder->setContentSize(CCSize(BUTTON_SIZE, BUTTON_SIZE));
        holder->setAnchorPoint(CCPoint(.5f, .5f));
        if (auto icon = ui::packedIcon("collab-button.png"_spr, BUTTON_SIZE)) {
            icon->setPosition(CCPoint(BUTTON_SIZE / 2, BUTTON_SIZE / 2));
            holder->addChild(icon, 0);
        }
        // without the picture the caption still makes the button usable
        auto caption = CCLabelBMFont::create("Collab", "bigFont.fnt");
        caption->setScale(.42f);
        caption->setPosition(CCPoint(BUTTON_SIZE / 2, 8.f));
        holder->addChild(caption, 1);
        return holder;
    }
}

class $modify(CollabCreatorLayer, CreatorLayer) {
    bool init() {
        if (!CreatorLayer::init()) return false;

        auto button = CCMenuItemExt::createSpriteExtra(
            makeButtonArt(),
            [](CCMenuItemSpriteExtra*) {
                if (auto popup = CollabListPopup::create()) popup->show();
            }
        );
        button->setID("collab-button"_spr);

        // preferred place: next to the other Create menu buttons
        if (auto menu = typeinfo_cast<CCMenu*>(this->getChildByID("creator-buttons-menu"))) {
            menu->addChild(button);
            menu->updateLayout();
            return true;
        }

        // another mod changed the menu: use our own small menu instead of failing
        auto const win = CCDirector::get()->getWinSize();
        auto menu = CCMenu::create();
        menu->setID("collab-menu"_spr);
        menu->setPosition(CCPoint(0.f, 0.f));
        button->setPosition(CCPoint(win.width - BUTTON_SIZE / 2 - 12.f, BUTTON_SIZE / 2 + 12.f));
        menu->addChild(button);
        this->addChild(menu, 10);
        return true;
    }
};
