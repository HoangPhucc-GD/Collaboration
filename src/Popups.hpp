#pragma once
#include <Geode/Geode.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/ui/TextInput.hpp>

#include "Net.hpp"
#include "Ui.hpp"

#include <functional>
#include <string>
#include <vector>

// Base of every window that talks to the server. It asks for the player's
// consent when needed, signs in, and only then calls onReady().
class NetPopup : public geode::Popup {
protected:
    // call at the end of init(); it starts a moment later, once the window is on screen
    void begin();
    virtual void onReady() = 0;

    void makeStatus(cocos2d::CCPoint offsetFromCenter, float maxWidth, float scale = .42f);
    void setStatus(std::string const& text, cocos2d::ccColor3B color);
    // called after every status change; isError is true for a warning message
    virtual void onStatusChanged(bool isError) {}
    // tries to connect again (for example after the server was started)
    void retry();

    net::Tasks m_auth; // sign-in tasks
    net::Holder m_web; // the window's own requests
    cocos2d::CCLabelBMFont* m_status = nullptr;

private:
    void beginLater(float);
    void start();

    float m_statusWidth = 300.f;
    float m_statusScale = .42f;
};

// Says exactly what will be sent, and asks first
class ConsentPopup : public geode::Popup {
public:
    // onAgree runs after "I AGREE"; onDecline after "NO THANKS"
    static void open(std::function<void()> onAgree, std::function<void()> onDecline);

protected:
    bool init(std::function<void()> onAgree, std::function<void()> onDecline);

private:
    void agree();
    void decline();
    std::function<void()> m_onAgree;
    std::function<void()> m_onDecline;
};

// Sign out, forget the consent, delete everything the server has about you
class PrivacyPopup : public geode::Popup {
public:
    static PrivacyPopup* create();

protected:
    bool init();

private:
    void setStatus(std::string const& text, cocos2d::ccColor3B color);
    void forget();
    void deleteData();

    net::Tasks m_auth;
    net::Holder m_web;
    ui::Button m_deleteButton;
    cocos2d::CCLabelBMFont* m_status = nullptr;
    bool m_confirming = false;
    bool m_busy = false;
};

// "How to connect": how to turn the server address on and off
class HelpPopup : public geode::Popup {
public:
    static HelpPopup* create();

protected:
    bool init();

private:
    void test();
    void showResult(std::string const& text, cocos2d::ccColor3B color);

    net::Holder m_test;
    cocos2d::CCLabelBMFont* m_result = nullptr;
    bool m_testing = false;
};

// The collabs you are in
class CollabListPopup : public NetPopup {
public:
    static CollabListPopup* create(int page = 0);
    ~CollabListPopup();

    // Asks the open list (if there is one) to reload. The windows opened from the
    // list call this. It is a plain function on purpose: a callback that held the
    // list would keep it alive forever.
    static void refreshOpen();

protected:
    bool init(int page);
    void onReady() override;

private:
    struct Row {
        std::string id;
        ui::Button remove;
    };

    void onStatusChanged(bool isError) override;
    void fetch();
    void showProblem(std::string const& text);
    void refreshAccount();
    void populate(std::vector<net::CollabInfo> const& collabs);
    void showPage(int page);
    void setConfirm(int index);
    void onRemove(int index);

    net::Holder m_leave; // separate from m_web: leaving then reloading must not replace its own task
    CCMenuItemSpriteExtra* m_retryItem = nullptr; // shown when the list could not be loaded
    cocos2d::CCLabelBMFont* m_account = nullptr;
    cocos2d::CCLabelBMFont* m_pageLabel = nullptr;
    std::vector<cocos2d::CCNode*> m_dynamic;                // rows made for the current list
    std::vector<Row> m_rows;
    std::vector<std::vector<cocos2d::CCNode*>> m_pageNodes; // what each page shows
    std::vector<cocos2d::CCNode*> m_navNodes;               // page arrows
    int m_page = 0;
    int m_pages = 1;
    int m_confirm = -1; // row whose remove button waits for a second tap
};

// Makes a new collab and shows its ID
class NewCollabPopup : public NetPopup {
public:
    static NewCollabPopup* create();

protected:
    bool init();
    void onReady() override;

private:
    void submit();

    geode::TextInput* m_input = nullptr;
    ui::Button m_createButton; // grey until the connection is ready
    bool m_ready = false;
    bool m_busy = false;
};

// Type a friend's ID to see their collab and join it
class SearchPopup : public NetPopup {
public:
    static SearchPopup* create();

protected:
    bool init();
    void onReady() override;

private:
    void search();
    void join();

    geode::TextInput* m_input = nullptr;
    CCMenuItemSpriteExtra* m_joinItem = nullptr;
    ui::Button m_searchButton; // grey until the connection is ready
    std::string m_found; // ID that JOIN would join
    bool m_ready = false;
    bool m_busy = false;
};

// The chat of one collab, refreshed every few seconds while it is open
class ChatPopup : public NetPopup {
public:
    static ChatPopup* create(net::CollabInfo info);

protected:
    bool init(net::CollabInfo info);
    void onReady() override;

private:
    void tick(float);
    void poll();
    void send();
    void merge(std::vector<net::Message> const& incoming);
    void refresh();

    net::CollabInfo m_info;
    net::Holder m_send;
    geode::TextInput* m_input = nullptr;
    cocos2d::CCNode* m_lines = nullptr; // holds the message labels, rebuilt on refresh
    std::vector<net::Message> m_messages;
    long long m_lastId = 0;
    bool m_polling = false;
    bool m_sending = false;
};

// shows "Your collab ID is ..." with a Copy button
void showCreatedCollab(net::CollabInfo const& collab);
