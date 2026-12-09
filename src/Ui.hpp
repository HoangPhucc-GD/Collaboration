#pragma once
#include <Geode/Geode.hpp>
#include <Geode/cocos/extensions/GUI/CCControlExtension/CCScale9Sprite.h>
#include <functional>
#include <string>

// Shared look of the mod: colors, rounded boxes and a chunky button
namespace ui {
    // palette taken from the mod icon: blue grid, yellow and cyan cubes, green tile
    inline cocos2d::ccColor3B const STEEL = { 58, 84, 150 };
    inline cocos2d::ccColor3B const INDIGO = { 86, 74, 170 };
    inline cocos2d::ccColor3B const DANGER = { 176, 56, 72 };
    inline cocos2d::ccColor3B const CONFIRM = { 240, 64, 72 };
    inline cocos2d::ccColor3B const GOLD = { 222, 168, 28 };
    inline cocos2d::ccColor3B const GREEN = { 46, 166, 84 };
    inline cocos2d::ccColor3B const ROW = { 24, 38, 82 };
    inline cocos2d::ccColor3B const SOFT_TEXT = { 150, 172, 224 };
    inline cocos2d::ccColor3B const YELLOW = { 255, 214, 40 };
    inline cocos2d::ccColor3B const CYAN = { 0, 230, 255 };
    inline cocos2d::ccColor3B const WARNING = { 255, 120, 120 };
    inline cocos2d::ccColor3B const DISABLED = { 92, 98, 116 };
    inline cocos2d::ccColor3B const INFO = { 52, 138, 214 };

    cocos2d::ccColor3B darker(cocos2d::ccColor3B color, float factor = .6f);

    // GD's fonts only know plain ASCII: anything else becomes '?'
    std::string ascii(std::string const& text);

    // like ascii(), and also without '<' and '>' which popups read as markup
    std::string plain(std::string const& text);

    // popup coordinates (origin bottom-left) -> offset from the popup center
    cocos2d::CCPoint fromCenter(float width, float height, float x, float y);

    // bounding box of a node in screen coordinates
    cocos2d::CCRect worldRect(cocos2d::CCNode* node);

    // rounded rectangle made from GD's square02b texture, centered at (w/2, h/2)
    cocos2d::extension::CCScale9Sprite* roundedBox(
        float width, float height, cocos2d::ccColor3B color, GLubyte opacity
    );

    // an icon packed with the mod, scaled to the given width (nullptr if missing)
    cocos2d::CCSprite* packedIcon(char const* name, float size);

    // A chunky "3D" button: darker edge under a colored face.
    struct Button {
        cocos2d::CCNode* node = nullptr;
        cocos2d::extension::CCScale9Sprite* edge = nullptr;
        cocos2d::extension::CCScale9Sprite* face = nullptr;
        cocos2d::CCLabelBMFont* label = nullptr;
        float width = 0.f;
        float height = 0.f;
    };

    Button makeButton(
        std::string const& text, float width, float height,
        cocos2d::ccColor3B color, float labelScale = .4f
    );
    void setButtonColor(Button& button, cocos2d::ccColor3B color);
    void setButtonText(Button& button, std::string const& text, float labelScale = .4f);

    // wraps a button in a tappable menu item
    CCMenuItemSpriteExtra* makeItem(Button const& button, std::function<void()> action);
}
