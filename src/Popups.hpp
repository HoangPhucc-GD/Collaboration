#pragma once
#include <Geode/Geode.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/ui/TextInput.hpp>
#include "Ui.hpp"
#include <string>
#include <vector>

// The list of collaborations you are part of
class CollabListPopup : public geode::Popup {
public:
    static CollabListPopup* create(int page = 0);

protected:
    bool init(int page);

private:
    struct Row {
        std::string id;
        ui::Button remove;
    };

    void showPage(int page);
    void setConfirm(int index);
    void onRemove(int index);
    void reopen(int page);

    std::vector<Row> m_rows;
    std::vector<std::vector<cocos2d::CCNode*>> m_pageNodes; // what each page shows
    std::vector<cocos2d::CCNode*> m_navNodes;               // page arrows
    cocos2d::CCLabelBMFont* m_pageLabel = nullptr;
    int m_page = 0;
    int m_pages = 1;
    int m_confirm = -1; // row whose remove button waits for a second tap
};

// Type a friend's collab ID to find their collab
class SearchPopup : public geode::Popup {
public:
    static SearchPopup* create();

protected:
    bool init();

private:
    void search();
    void showResult(std::string const& text, cocos2d::ccColor3B color);

    geode::TextInput* m_input = nullptr;
    cocos2d::CCLabelBMFont* m_result = nullptr;
};

// Chat of one collab. In Stage 1 messages stay on this device.
class ChatPopup : public geode::Popup {
public:
    static ChatPopup* create(std::string collabId);

protected:
    bool init(std::string collabId);

private:
    void send();
    void refresh();

    std::string m_id;
    geode::TextInput* m_input = nullptr;
    cocos2d::CCNode* m_lines = nullptr; // holds the message labels, rebuilt on refresh
};
