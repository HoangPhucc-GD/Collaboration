#include "Popups.hpp"
#include "CollabId.hpp"
#include "Text.hpp"

#include <Geode/utils/general.hpp>

#include <algorithm>

using namespace geode::prelude;

namespace {
    // collab list
    constexpr float LIST_W = 400.f;
    constexpr float LIST_H = 290.f;
    constexpr int PER_PAGE = 3;
    constexpr float ROW_W = 360.f;
    constexpr float ROW_H = 40.f;
    constexpr float BOTTOM_Y = 34.f;

    // help
    constexpr float HELP_W = 390.f;
    constexpr float HELP_H = 360.f;

    // new collab
    constexpr float NEW_W = 320.f;
    constexpr float NEW_H = 210.f;

    // search
    constexpr float SEARCH_W = 340.f;
    constexpr float SEARCH_H = 240.f;

    // the list that is open right now (set and cleared by the list itself)
    CollabListPopup* g_openList = nullptr;

    matjson::Value requestBody() {
        return matjson::makeObject({ { "v", 1 } }); // "v" is the protocol version
    }
}

void showCreatedCollab(net::CollabInfo const& collab) {
    auto const id = collab.id;
    createQuickPopup(
        "Collab created",
        fmt::format(
            "Your collab ID is:\n{}\n\nSend it to your friends. They can join with FIND ID.",
            collabid::pretty(id)
        ),
        "Close", "Copy ID",
        [id](auto, bool copy) {
            if (copy) utils::clipboard::write(collabid::pretty(id).c_str());
        }
    );
}

// ------------------------------------------------------------- CollabListPopup

CollabListPopup* CollabListPopup::create(int page) {
    auto ret = new CollabListPopup();
    if (ret->init(page)) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

CollabListPopup::~CollabListPopup() {
    if (g_openList == this) g_openList = nullptr;
}

void CollabListPopup::refreshOpen() {
    if (g_openList && g_openList->getParent()) g_openList->fetch();
}

bool CollabListPopup::init(int page) {
    if (!Popup::init(LIST_W, LIST_H)) return false;
    m_page = page;
    g_openList = this;

    this->setID("collab-list-popup"_spr);
    this->setTitle("Collaboration");
    auto at = [](float x, float y) { return ui::fromCenter(LIST_W, LIST_H, x, y); };

    m_account = CCLabelBMFont::create("Not connected", "bigFont.fnt");
    m_account->limitLabelWidth(LIST_W - 40.f, .4f, .1f);
    m_account->setColor(ui::SOFT_TEXT);
    m_account->setID("account-label"_spr);
    m_mainLayer->addChildAtPosition(m_account, Anchor::Center, at(LIST_W / 2, LIST_H - 46.f));

    this->makeStatus(at(LIST_W / 2, 150.f), LIST_W - 50.f);

    // bottom row: the three main buttons in the middle, page arrows at the sides
    auto previous = ui::makeItem(ui::makeButton("<", 26.f, 24.f, ui::STEEL, .5f), [this] {
        this->showPage(m_page - 1);
    });
    auto next = ui::makeItem(ui::makeButton(">", 26.f, 24.f, ui::STEEL, .5f), [this] {
        this->showPage(m_page + 1);
    });
    previous->setID("previous-page-button"_spr);
    next->setID("next-page-button"_spr);
    m_buttonMenu->addChildAtPosition(previous, Anchor::Center, at(30.f, BOTTOM_Y));
    m_buttonMenu->addChildAtPosition(next, Anchor::Center, at(LIST_W - 30.f, BOTTOM_Y));
    m_pageLabel = CCLabelBMFont::create("1/1", "bigFont.fnt");
    m_pageLabel->setScale(.5f);
    m_pageLabel->setID("page-label"_spr);
    m_mainLayer->addChildAtPosition(m_pageLabel, Anchor::Center, at(LIST_W / 2, 68.f));
    m_navNodes = { previous, next, m_pageLabel };

    auto privacy = ui::makeItem(
        ui::makeButton("PRIVACY", 64.f, 28.f, ui::STEEL, .38f),
        [] { if (auto popup = PrivacyPopup::create()) popup->show(); }
    );
    auto create = ui::makeItem(
        ui::makeButton("NEW COLLAB", 92.f, 28.f, ui::GREEN, .4f),
        [] { if (auto popup = NewCollabPopup::create()) popup->show(); }
    );
    auto find = ui::makeItem(
        ui::makeButton("FIND ID", 80.f, 28.f, ui::GOLD, .45f),
        [] { if (auto popup = SearchPopup::create()) popup->show(); }
    );
    // the "i" button: how to turn the server address on and off
    auto help = ui::makeItem(
        ui::makeButton("i", 26.f, 26.f, ui::INFO, .6f),
        [] { if (auto popup = HelpPopup::create()) popup->show(); }
    );
    help->setID("help-button"_spr);
    m_buttonMenu->addChildAtPosition(help, Anchor::Center, at(LIST_W - 30.f, LIST_H - 30.f));

    privacy->setID("privacy-button"_spr);
    create->setID("new-collab-button"_spr);
    find->setID("find-id-button"_spr);
    m_buttonMenu->addChildAtPosition(privacy, Anchor::Center, at(106.f, BOTTOM_Y));
    m_buttonMenu->addChildAtPosition(create, Anchor::Center, at(192.f, BOTTOM_Y));
    m_buttonMenu->addChildAtPosition(find, Anchor::Center, at(286.f, BOTTOM_Y));

    // when loading fails (for example the server is not running yet), RETRY tries again
    m_retryItem = ui::makeItem(
        ui::makeButton("RETRY", 90.f, 26.f, ui::GOLD, .5f), [this] { this->retry(); }
    );
    m_retryItem->setID("retry-button"_spr);
    m_retryItem->setVisible(false);
    m_buttonMenu->addChildAtPosition(m_retryItem, Anchor::Center, at(LIST_W / 2, 112.f));

    this->showPage(0);
    this->begin();
    return true;
}

void CollabListPopup::onStatusChanged(bool isError) {
    // RETRY only makes sense when there is no list on screen that it could cover
    if (m_retryItem) m_retryItem->setVisible(isError && m_rows.empty());
}

void CollabListPopup::refreshAccount() {
    auto const name = net::username();
    m_account->setString(name.empty() ? "Connected" : ("Signed in as " + ui::ascii(name)).c_str());
    m_account->setColor(ui::SOFT_TEXT);
    m_account->limitLabelWidth(LIST_W - 40.f, .4f, .1f);
}

// With no list on screen the problem is written in the middle; with a list it goes to the
// top line, so it never covers the rows.
void CollabListPopup::showProblem(std::string const& text) {
    if (m_rows.empty()) {
        this->setStatus(text, ui::WARNING);
        return;
    }
    m_account->setString(text.c_str());
    m_account->setColor(ui::WARNING);
    m_account->limitLabelWidth(LIST_W - 40.f, .4f, .1f);
}

void CollabListPopup::onReady() {
    this->refreshAccount();
    this->fetch();
}

void CollabListPopup::fetch() {
    this->setStatus(m_rows.empty() ? "Loading..." : "", ui::SOFT_TEXT);
    net::call(m_web, "/v1/collabs/list", requestBody(), [this](net::Reply reply) {
        if (!reply.ok) {
            this->showProblem(reply.error);
            return;
        }
        this->populate(net::parseCollabs(reply.json));
    });
}

void CollabListPopup::populate(std::vector<net::CollabInfo> const& collabs) {
    auto at = [](float x, float y) { return ui::fromCenter(LIST_W, LIST_H, x, y); };

    this->refreshAccount(); // clears an earlier problem message from the top line
    // remove the rows of the previous list (this is not inside one of their callbacks)
    for (auto node : m_dynamic) node->removeFromParent();
    m_dynamic.clear();
    m_rows.clear();
    m_confirm = -1;

    int const total = static_cast<int>(collabs.size());
    m_pages = std::max(1, (total + PER_PAGE - 1) / PER_PAGE);
    m_pageNodes.assign(m_pages, {});
    // the empty list explains what to do next
    this->setStatus(
        total == 0 ? "No collaborations yet.\nTap NEW COLLAB to start one,\nor FIND ID to join a friend." : "",
        ui::SOFT_TEXT
    );

    for (int i = 0; i < total; ++i) {
        auto const& collab = collabs[i];
        int const pageIndex = i / PER_PAGE;
        float const y = LIST_H - 90.f - (i % PER_PAGE) * 44.f;

        // the row: background, collab name and a small subtitle
        auto row = CCNode::create();
        row->setContentSize(CCSize(ROW_W, ROW_H));
        row->setAnchorPoint(CCPoint(.5f, .5f));
        row->setID("collab-row"_spr);
        if (auto background = ui::roundedBox(ROW_W, ROW_H, ui::ROW, 255)) {
            row->addChild(background, 0);
        }
        auto name = CCLabelBMFont::create(collab.name.c_str(), "bigFont.fnt");
        name->limitLabelWidth(190.f, .5f, .15f);
        name->setAnchorPoint(CCPoint(0.f, .5f));
        name->setPosition(CCPoint(12.f, ROW_H / 2 + 8.f));
        row->addChild(name, 1);
        auto detail = CCLabelBMFont::create(
            fmt::format("{}  |  {}  |  {}", collabid::pretty(collab.id),
                collab.isHost ? "Host" : "Host: " + collab.host,
                collab.members == 1 ? "1 member" : std::to_string(collab.members) + " members").c_str(),
            "bigFont.fnt"
        );
        detail->limitLabelWidth(190.f, .3f, .1f);
        detail->setColor(ui::SOFT_TEXT);
        detail->setAnchorPoint(CCPoint(0.f, .5f));
        detail->setPosition(CCPoint(12.f, ROW_H / 2 - 9.f));
        row->addChild(detail, 1);
        m_mainLayer->addChildAtPosition(row, Anchor::Center, at(LIST_W / 2, y));

        // CHAT, COPY and a leave button on the right side of the row
        float const rightEdge = LIST_W / 2 + ROW_W / 2 - 8.f;
        auto removeButton = ui::makeButton("X", 40.f, 24.f, ui::DANGER, .5f);
        auto copyButton = ui::makeButton("COPY", 48.f, 24.f, ui::STEEL, .36f);
        auto chatButton = ui::makeButton("CHAT", 48.f, 24.f, ui::GREEN, .36f);

        auto const id = collab.id;
        auto info = collab;
        auto chatItem = ui::makeItem(chatButton, [info] {
            if (auto popup = ChatPopup::create(info)) popup->show();
        });
        auto copyItem = ui::makeItem(copyButton, [id, copyButton]() mutable {
            utils::clipboard::write(collabid::pretty(id).c_str());
            ui::setButtonText(copyButton, "COPIED", .3f);
        });
        auto removeItem = ui::makeItem(removeButton, [this, i] { this->onRemove(i); });
        chatItem->setID("chat-button"_spr);
        copyItem->setID("copy-button"_spr);
        removeItem->setID("leave-button"_spr);
        m_buttonMenu->addChildAtPosition(chatItem, Anchor::Center, at(rightEdge - 40.f - 4.f - 48.f - 4.f - 24.f, y));
        m_buttonMenu->addChildAtPosition(copyItem, Anchor::Center, at(rightEdge - 40.f - 4.f - 24.f, y));
        m_buttonMenu->addChildAtPosition(removeItem, Anchor::Center, at(rightEdge - 20.f, y));

        m_pageNodes[pageIndex].push_back(row);
        m_pageNodes[pageIndex].push_back(chatItem);
        m_pageNodes[pageIndex].push_back(copyItem);
        m_pageNodes[pageIndex].push_back(removeItem);
        for (auto node : { static_cast<CCNode*>(row), static_cast<CCNode*>(chatItem),
                           static_cast<CCNode*>(copyItem), static_cast<CCNode*>(removeItem) }) {
            m_dynamic.push_back(node);
        }
        m_rows.push_back({ collab.id, removeButton });
    }

    this->showPage(m_page);
}

void CollabListPopup::showPage(int page) {
    m_page = std::clamp(page, 0, std::max(0, m_pages - 1));
    for (int p = 0; p < static_cast<int>(m_pageNodes.size()); ++p) {
        for (auto node : m_pageNodes[p]) node->setVisible(p == m_page);
    }
    for (auto node : m_navNodes) node->setVisible(m_pages > 1);
    if (m_pageLabel) {
        m_pageLabel->setString(fmt::format("{}/{}", m_page + 1, m_pages).c_str());
    }
    this->setConfirm(-1);
}

void CollabListPopup::setConfirm(int index) {
    // put the previous leave button back to normal
    if (m_confirm >= 0 && m_confirm < static_cast<int>(m_rows.size())) {
        auto& old = m_rows[m_confirm].remove;
        ui::setButtonText(old, "X", .5f);
        ui::setButtonColor(old, ui::DANGER);
    }
    m_confirm = index;
    if (index >= 0 && index < static_cast<int>(m_rows.size())) {
        auto& button = m_rows[index].remove;
        ui::setButtonText(button, "SURE?", .32f);
        ui::setButtonColor(button, ui::CONFIRM);
    }
}

void CollabListPopup::onRemove(int index) {
    if (index < 0 || index >= static_cast<int>(m_rows.size())) return;
    // the first tap only asks "SURE?", the second one leaves the collab
    if (m_confirm != index) {
        this->setConfirm(index);
        return;
    }
    auto const id = m_rows[index].id;
    auto body = matjson::makeObject({ { "id", id } });
    net::call(m_leave, "/v1/collabs/leave", body, [this](net::Reply reply) {
        if (!reply.ok) {
            this->showProblem(reply.error);
            return;
        }
        this->fetch();
    });
}

// ------------------------------------------------------------- NewCollabPopup

NewCollabPopup* NewCollabPopup::create() {
    auto ret = new NewCollabPopup();
    if (ret->init()) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

bool NewCollabPopup::init() {
    if (!Popup::init(NEW_W, NEW_H)) return false;

    this->setID("new-collab-popup"_spr);
    this->setTitle("New collab");
    auto at = [](float x, float y) { return ui::fromCenter(NEW_W, NEW_H, x, y); };

    m_input = TextInput::create(230.f, "My collab", "bigFont.fnt");
    m_input->setID("name-input"_spr);
    m_input->setMaxCharCount(text::MAX_NAME);
    m_input->setFilter("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789 _-.!");
    m_input->setEnterCallback([this](std::string const&) { this->submit(); });
    m_mainLayer->addChildAtPosition(m_input, Anchor::Center, at(NEW_W / 2, 132.f));

    auto hint = CCLabelBMFont::create("Pick a name. You get an ID for your friends.", "bigFont.fnt");
    hint->limitLabelWidth(NEW_W - 40.f, .38f, .1f);
    hint->setColor(ui::SOFT_TEXT);
    hint->setID("hint"_spr);
    m_mainLayer->addChildAtPosition(hint, Anchor::Center, at(NEW_W / 2, 102.f));

    this->makeStatus(at(NEW_W / 2, 76.f), NEW_W - 30.f, .38f);

    auto cancel = ui::makeItem(
        ui::makeButton("CLOSE", 100.f, 28.f, ui::STEEL, .5f), [this] { this->onClose(nullptr); }
    );
    m_createButton = ui::makeButton("CREATE", 100.f, 28.f, ui::DISABLED, .5f);
    auto create = ui::makeItem(m_createButton, [this] { this->submit(); });
    cancel->setID("close-button"_spr);
    create->setID("create-button"_spr);
    m_buttonMenu->addChildAtPosition(cancel, Anchor::Center, at(NEW_W / 2 - 62.f, 32.f));
    m_buttonMenu->addChildAtPosition(create, Anchor::Center, at(NEW_W / 2 + 62.f, 32.f));

    this->begin();
    return true;
}

void NewCollabPopup::onReady() {
    m_ready = true;
    ui::setButtonColor(m_createButton, ui::GREEN);
}

void NewCollabPopup::submit() {
    if (!m_ready) { // not connected yet: pressing the button tries again and says why
        this->retry();
        return;
    }
    if (m_busy) return;
    // an empty box means "My collab"
    auto name = text::clean(std::string(m_input->getString().c_str()), text::MAX_NAME);
    if (name.empty()) name = "My collab";

    m_busy = true;
    this->setStatus("Creating...", ui::SOFT_TEXT);
    net::call(m_web, "/v1/collabs/create", matjson::makeObject({ { "name", name } }), [this](net::Reply reply) {
        m_busy = false;
        if (!reply.ok) {
            this->setStatus(reply.error, ui::WARNING);
            return;
        }
        matjson::Value const& json = reply.json;
        auto info = json.isObject() ? net::parseCollab(json["collab"]) : std::nullopt;
        if (!info) {
            this->setStatus("The server's answer is not valid.", ui::WARNING);
            return;
        }
        // `this` can be freed by onClose, so only locals are used after it
        auto collab = *info;
        this->onClose(nullptr);
        CollabListPopup::refreshOpen();
        showCreatedCollab(collab);
    });
}

// --------------------------------------------------------------- SearchPopup

SearchPopup* SearchPopup::create() {
    auto ret = new SearchPopup();
    if (ret->init()) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

bool SearchPopup::init() {
    if (!Popup::init(SEARCH_W, SEARCH_H)) return false;

    this->setID("find-collab-popup"_spr);
    this->setTitle("Find a collab");
    auto at = [](float x, float y) { return ui::fromCenter(SEARCH_W, SEARCH_H, x, y); };

    m_input = TextInput::create(210.f, "ABCD-2345", "bigFont.fnt");
    m_input->setID("id-input"_spr);
    m_input->setMaxCharCount(9);
    m_input->setFilter("ABCDEFGHJKMNPQRSTUVWXYZabcdefghjkmnpqrstuvwxyz23456789-");
    m_input->setEnterCallback([this](std::string const&) { this->search(); });
    m_mainLayer->addChildAtPosition(m_input, Anchor::Center, at(SEARCH_W / 2, 158.f));

    auto hint = CCLabelBMFont::create("Type the ID your friend sent you.", "bigFont.fnt");
    hint->limitLabelWidth(SEARCH_W - 40.f, .4f, .1f);
    hint->setColor(ui::SOFT_TEXT);
    hint->setID("hint"_spr);
    m_mainLayer->addChildAtPosition(hint, Anchor::Center, at(SEARCH_W / 2, 130.f));

    this->makeStatus(at(SEARCH_W / 2, 102.f), SEARCH_W - 30.f, .38f);

    // JOIN appears only after a collab was found that you are not in yet
    m_joinItem = ui::makeItem(
        ui::makeButton("JOIN", 110.f, 26.f, ui::GREEN, .5f), [this] { this->join(); }
    );
    m_joinItem->setID("join-button"_spr);
    m_joinItem->setVisible(false);
    m_buttonMenu->addChildAtPosition(m_joinItem, Anchor::Center, at(SEARCH_W / 2, 70.f));

    auto cancel = ui::makeItem(
        ui::makeButton("CLOSE", 100.f, 28.f, ui::STEEL, .5f), [this] { this->onClose(nullptr); }
    );
    m_searchButton = ui::makeButton("SEARCH", 100.f, 28.f, ui::DISABLED, .5f);
    auto searchItem = ui::makeItem(m_searchButton, [this] { this->search(); });
    cancel->setID("close-button"_spr);
    searchItem->setID("search-button"_spr);
    m_buttonMenu->addChildAtPosition(cancel, Anchor::Center, at(SEARCH_W / 2 - 62.f, 32.f));
    m_buttonMenu->addChildAtPosition(searchItem, Anchor::Center, at(SEARCH_W / 2 + 62.f, 32.f));

    this->begin();
    return true;
}

void SearchPopup::onReady() {
    m_ready = true;
    ui::setButtonColor(m_searchButton, ui::GOLD);
}

void SearchPopup::search() {
    if (!m_ready) { // not connected yet: pressing the button tries again and says why
        this->retry();
        return;
    }
    if (m_busy) return;
    m_joinItem->setVisible(false);
    m_found.clear();

    auto const id = collabid::normalize(std::string(m_input->getString().c_str()));
    if (!collabid::isValid(id)) {
        this->setStatus("That is not a valid collab ID.", ui::WARNING);
        return;
    }
    m_busy = true;
    this->setStatus("Searching...", ui::SOFT_TEXT);
    net::call(m_web, "/v1/collabs/lookup", matjson::makeObject({ { "id", id } }), [this](net::Reply reply) {
        m_busy = false;
        if (!reply.ok) {
            this->setStatus(reply.error, ui::WARNING);
            return;
        }
        matjson::Value const& json = reply.json;
        auto info = json.isObject() ? net::parseCollab(json["collab"]) : std::nullopt;
        if (!info) {
            this->setStatus("The server's answer is not valid.", ui::WARNING);
            return;
        }
        auto summary = fmt::format(
            "{}\nby {}  |  {}", info->name, info->host,
            info->members == 1 ? "1 member" : std::to_string(info->members) + " members"
        );
        if (info->isMember) {
            this->setStatus(summary + "\nYou are already in it.", ui::GREEN);
            return;
        }
        this->setStatus(summary, ui::YELLOW);
        m_found = info->id;
        m_joinItem->setVisible(true);
    });
}

void SearchPopup::join() {
    if (!m_ready || m_busy || m_found.empty()) return;
    m_busy = true;
    this->setStatus("Joining...", ui::SOFT_TEXT);
    net::call(m_web, "/v1/collabs/join", matjson::makeObject({ { "id", m_found } }), [this](net::Reply reply) {
        m_busy = false;
        if (!reply.ok) {
            this->setStatus(reply.error, ui::WARNING);
            return;
        }
        // `this` can be freed by onClose, so nothing of it is used after it
        this->onClose(nullptr);
        CollabListPopup::refreshOpen();
    });
}

// ------------------------------------------------------------------ HelpPopup

HelpPopup* HelpPopup::create() {
    auto ret = new HelpPopup();
    if (ret->init()) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

bool HelpPopup::init() {
    if (!Popup::init(HELP_W, HELP_H)) return false;

    this->setID("help-popup"_spr);
    this->setTitle("How to connect");
    auto at = [](float x, float y) { return ui::fromCenter(HELP_W, HELP_H, x, y); };

    // what is set right now, so the player can see it at a glance
    auto const url = net::serverUrl();
    bool const on = net::onlineEnabled();
    std::vector<std::pair<std::string, ccColor3B>> lines = {
        { on ? "Online features: ON" : "Online features: OFF", on ? ui::GREEN : ui::WARNING },
        { url.empty() ? "Server address: (none yet)" : "Server address: " + ui::ascii(url),
          url.empty() ? ui::WARNING : ui::YELLOW },
        { "", ui::SOFT_TEXT },
        { "TO TURN IT ON", ui::GOLD },
        { "1. Get a server address, or run your own (server folder).", ui::SOFT_TEXT },
        { "2. Open this mod's settings, type it in Server address.", ui::SOFT_TEXT },
        { "Same phone as the game: http://127.0.0.1:8787", ui::SOFT_TEXT },
        { "3. Tap TEST SERVER below to check that it works.", ui::SOFT_TEXT },
        { "4. Open Collab and tap I AGREE.", ui::SOFT_TEXT },
        { "TO TURN IT OFF", ui::GOLD },
        { "Switch off Online features in the settings,", ui::SOFT_TEXT },
        { "or clear the address.", ui::SOFT_TEXT },
        { "PRIVACY > DELETE MY DATA erases what the server keeps.", ui::SOFT_TEXT },
    };

    float y = HELP_H - 62.f;
    for (auto const& [line, color] : lines) {
        if (line.empty()) { // a small gap
            y -= 8.f;
            continue;
        }
        auto label = CCLabelBMFont::create(line.c_str(), "bigFont.fnt");
        label->limitLabelWidth(HELP_W - 50.f, .4f, .1f);
        label->setColor(color);
        label->setAnchorPoint(CCPoint(0.f, .5f));
        label->setID("help-line"_spr);
        m_mainLayer->addChildAtPosition(label, Anchor::Center, at(26.f, y));
        y -= 17.f;
    }

    // the connection test: shows at once whether the address reaches a server
    m_result = CCLabelBMFont::create(" ", "bigFont.fnt");
    m_result->setID("test-result"_spr);
    m_mainLayer->addChildAtPosition(m_result, Anchor::Center, at(HELP_W / 2, 72.f));
    auto testItem = ui::makeItem(
        ui::makeButton("TEST SERVER", 150.f, 28.f, ui::GOLD, .5f), [this] { this->test(); }
    );
    testItem->setID("test-button"_spr);
    m_buttonMenu->addChildAtPosition(testItem, Anchor::Center, at(HELP_W / 2, 32.f));
    return true;
}

void HelpPopup::showResult(std::string const& text, ccColor3B color) {
    m_result->setString(text.c_str());
    m_result->setColor(color);
    m_result->limitLabelWidth(HELP_W - 40.f, .4f, .1f);
}

void HelpPopup::test() {
    if (m_testing) return;
    m_testing = true;
    this->showResult("Testing...", ui::SOFT_TEXT);
    net::ping(m_test, [this](net::Reply reply) {
        m_testing = false;
        if (!reply.ok) {
            // the address is shown too, so a typing mistake is easy to spot
            this->showResult(reply.error + "\n" + ui::ascii(net::serverUrl()), ui::WARNING);
            return;
        }
        auto const version = text::clean(net::stringField(reply.json, "version").value_or("?"), 12);
        this->showResult("The server answered! Version " + version, ui::GREEN);
    });
}
