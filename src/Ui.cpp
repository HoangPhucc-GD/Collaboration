#include "Ui.hpp"
#include <algorithm>

using namespace geode::prelude;

namespace ui {
    namespace {
        constexpr float CORNER_SCALE = .3f; // the texture is drawn small, its box large
        constexpr float EDGE = 2.f;         // thickness of the darker bottom edge
    }

    ccColor3B darker(ccColor3B color, float factor) {
        return {
            static_cast<GLubyte>(color.r * factor),
            static_cast<GLubyte>(color.g * factor),
            static_cast<GLubyte>(color.b * factor),
        };
    }

    std::string ascii(std::string const& text) {
        std::string result;
        for (unsigned char c : text) result += (c >= 32 && c < 127) ? static_cast<char>(c) : '?';
        return result;
    }

    std::string plain(std::string const& text) {
        auto result = ascii(text);
        for (auto& c : result) {
            if (c == '<' || c == '>') c = '?';
        }
        return result;
    }

    CCPoint fromCenter(float width, float height, float x, float y) {
        return CCPoint(x - width / 2, y - height / 2);
    }

    CCRect worldRect(CCNode* node) {
        auto const size = node->getContentSize();
        CCPoint const corners[4] = {
            CCPoint(0.f, 0.f), CCPoint(size.width, 0.f),
            CCPoint(size.width, size.height), CCPoint(0.f, size.height)
        };
        auto const first = node->convertToWorldSpace(corners[0]);
        float minX = first.x, maxX = first.x, minY = first.y, maxY = first.y;
        for (auto const& corner : corners) {
            auto const p = node->convertToWorldSpace(corner);
            minX = std::min(minX, p.x);
            maxX = std::max(maxX, p.x);
            minY = std::min(minY, p.y);
            maxY = std::max(maxY, p.y);
        }
        return CCRect(minX, minY, maxX - minX, maxY - minY);
    }

    extension::CCScale9Sprite* roundedBox(
        float width, float height, ccColor3B color, GLubyte opacity
    ) {
        auto box = extension::CCScale9Sprite::create(
            "square02b_001.png", CCRect(0.f, 0.f, 80.f, 80.f)
        );
        if (!box) return nullptr;
        box->setAnchorPoint(CCPoint(.5f, .5f));
        box->setScale(CORNER_SCALE);
        box->setColor(color);
        box->setOpacity(opacity);
        box->setContentSize(CCSize(width / CORNER_SCALE, height / CORNER_SCALE));
        box->setPosition(CCPoint(width / 2, height / 2));
        return box;
    }

    CCSprite* packedIcon(char const* name, float size) {
        auto sprite = CCSprite::create(name);
        if (sprite && sprite->getContentSize().width > 0.f) {
            sprite->setScale(size / sprite->getContentSize().width);
        }
        return sprite;
    }

    Button makeButton(
        std::string const& text, float width, float height, ccColor3B color, float labelScale
    ) {
        Button button;
        button.width = width;
        button.height = height;

        button.node = CCNode::create();
        button.node->setContentSize(CCSize(width, height));
        button.node->setAnchorPoint(CCPoint(.5f, .5f));

        float const body = height - EDGE;
        // a thin dark outline makes the button stand out from the brown window
        if (auto outline = roundedBox(width + 3.f, height + 3.f, ccColor3B{ 0, 0, 0 }, 150)) {
            outline->setPosition(CCPoint(width / 2, height / 2));
            button.node->addChild(outline, -1);
        }
        button.edge = roundedBox(width, body, darker(color), 255);
        button.face = roundedBox(width, body, color, 255);
        if (button.edge) {
            button.edge->setPosition(CCPoint(width / 2, body / 2));
            button.node->addChild(button.edge, 0);
        }
        if (button.face) {
            button.face->setPosition(CCPoint(width / 2, body / 2 + EDGE));
            button.node->addChild(button.face, 1);
        }

        // a light line near the top of the face gives the glossy look of the game's own buttons
        if (height >= 20.f) {
            if (auto gloss = CCLayerColor::create(ccColor4B{ 255, 255, 255, 60 }, width - 14.f, 2.f)) {
                gloss->setPosition(CCPoint(7.f, height - 5.f));
                button.node->addChild(gloss, 1);
            }
        }

        button.label = CCLabelBMFont::create(text.c_str(), "bigFont.fnt");
        if (button.label) button.node->addChild(button.label, 2);
        setButtonText(button, text, labelScale);
        return button;
    }

    void setButtonColor(Button& button, ccColor3B color) {
        if (button.face) button.face->setColor(color);
        if (button.edge) button.edge->setColor(darker(color));
    }

    void setButtonText(Button& button, std::string const& text, float labelScale) {
        if (!button.label) return;
        button.label->setString(text.c_str());
        button.label->limitLabelWidth(button.width - 8.f, labelScale, .1f);
        button.label->setPosition(CCPoint(button.width / 2, button.height / 2 + 1.5f));
    }

    CCMenuItemSpriteExtra* makeItem(Button const& button, std::function<void()> action) {
        return CCMenuItemExt::createSpriteExtra(
            button.node, [action = std::move(action)](CCMenuItemSpriteExtra*) { action(); }
        );
    }
}
