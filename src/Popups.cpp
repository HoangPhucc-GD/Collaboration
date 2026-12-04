#include "Popups.hpp"
#include "Account.hpp"
#include "ChatStore.hpp"
#include "CollabId.hpp"
#include "CollabStore.hpp"

#include <Geode/utils/general.hpp>

#include <algorithm>

using namespace geode::prelude;

namespace {
    // collab list
    constexpr float LIST_W = 360.f;
    constexpr float LIST_H = 280.f;
    constexpr int PER_PAGE = 3;
    constexpr float ROW_W = 320.f;
    constexpr float ROW_H = 40.f;
    constexpr float BOTTOM_Y = 34.f;

    // search
    constexpr float SEARCH_W = 320.f;
    constexpr float SEARCH_H = 200.f;

    // chat
    constexpr float CHAT_W = 360.f;
    constexpr float CHAT_H = 290.f;
    constexpr int CHAT_LINES = 7;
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

bool CollabListPopup::init(int page) {
    if (!Popup::init(LIST_W, LIST_H)) return false;

    this->setID("collab-list-popup"_spr);
    this->setTitle("Collaboration");
    auto at = [](float x, float y) { return ui::fromCenter(LIST_W, LIST_H, x, y); };

    // who is logged in (only read from the game, never a password)
    auto const account = currentAccount();
    auto const accountText = account.loggedIn()
        ? "Signed in as " + ui::ascii(account.name)
        : std::string("Log in to your GD account to use Collaboration");
    auto accountLabel = CCLabelBMFont::create(accountText.c_str(), "bigFont.fnt");
    accountLabel->limitLabelWidth(LIST_W - 40.f, .4f, .1f);
    accountLabel->setColor(account.loggedIn() ? ui::SOFT_TEXT : ui::WARNING);
    accountLabel->setID("account-label"_spr);
    m_mainLayer->addChildAtPosition(accountLabel, Anchor::Center, at(LIST_W / 2, LIST_H - 46.f));

    auto const& collabs = CollabStore::get().all();
    int const total = static_cast<int>(collabs.size());
    m_pages = std::max(1, (total + PER_PAGE - 1) / PER_PAGE);
    m_page = std::clamp(page, 0, m_pages - 1);
    m_pageNodes.assign(m_pages, {});

    if (total == 0) {
        // an empty list tells the player what to do next
        auto title = CCLabelBMFont::create("No collaborations yet", "bigFont.fnt");
        title->setScale(.55f);
        title->setID("empty-title"_spr);
        m_mainLayer->addChildAtPosition(title, Anchor::Center, CCPoint(0.f, 26.f));
        auto hint1 = CCLabelBMFont::create("Open a level in the editor, pause,", "bigFont.fnt");
        auto hint2 = CCLabelBMFont::create("and tap TURN TO COLLAB. Or search an ID.", "bigFont.fnt");
        for (auto hint : { hint1, hint2 }) {
            hint->limitLabelWidth(LIST_W - 40.f, .4f, .1f);
            hint->setColor(ui::SOFT_TEXT);
            hint->setID("empty-hint"_spr);
        }
        m_mainLayer->addChildAtPosition(hint1, Anchor::Center, CCPoint(0.f, 2.f));
        m_mainLayer->addChildAtPosition(hint2, Anchor::Center, CCPoint(0.f, -14.f));
    }

    for (int i = 0; i < total; ++i) {
        auto const& collab = collabs[i];
        int const pageIndex = i / PER_PAGE;
        float const y = LIST_H - 84.f - (i % PER_PAGE) * 44.f;

        // the row: background, level name and a small subtitle
        auto row = CCNode::create();
        row->setContentSize(CCSize(ROW_W, ROW_H));
        row->setAnchorPoint(CCPoint(.5f, .5f));
        row->setID("collab-row"_spr);
        if (auto background = ui::roundedBox(ROW_W, ROW_H, ui::ROW, 255)) {
            row->addChild(background, 0);
        }
        auto name = CCLabelBMFont::create(ui::ascii(collab.levelName).c_str(), "bigFont.fnt");
        name->limitLabelWidth(148.f, .5f, .15f);
        name->setAnchorPoint(CCPoint(0.f, .5f));
        name->setPosition(CCPoint(12.f, ROW_H / 2 + 8.f));
        row->addChild(name, 1);
        auto detail = CCLabelBMFont::create(
            fmt::format("{}  |  {}", collabid::pretty(collab.id),
                collab.isHost ? "Host" : "Member").c_str(),
            "bigFont.fnt"
        );
        detail->limitLabelWidth(148.f, .32f, .1f);
        detail->setColor(ui::SOFT_TEXT);
        detail->setAnchorPoint(CCPoint(0.f, .5f));
        detail->setPosition(CCPoint(12.f, ROW_H / 2 - 9.f));
        row->addChild(detail, 1);
        m_mainLayer->addChildAtPosition(row, Anchor::Center, at(LIST_W / 2, y));
        m_pageNodes[pageIndex].push_back(row);

        // CHAT, COPY and a remove button on the right side of the row
        float const rightEdge = LIST_W / 2 + ROW_W / 2 - 8.f;
        auto removeButton = ui::makeButton("X", 40.f, 24.f, ui::DANGER, .5f);
        auto copyButton = ui::makeButton("COPY", 48.f, 24.f, ui::STEEL, .36f);
        auto chatButton = ui::makeButton("CHAT", 48.f, 24.f, ui::GREEN, .36f);

        std::string const id = collab.id;
        auto chatItem = ui::makeItem(chatButton, [id] {
            if (auto popup = ChatPopup::create(id)) popup->show();
        });
        auto copyItem = ui::makeItem(copyButton, [id, copyButton]() mutable {
            utils::clipboard::write(collabid::pretty(id).c_str());
            ui::setButtonText(copyButton, "COPIED", .3f);
        });
        auto removeItem = ui::makeItem(removeButton, [this, i] { this->onRemove(i); });
        chatItem->setID("chat-button"_spr);
        copyItem->setID("copy-button"_spr);
        removeItem->setID("remove-button"_spr);
        m_buttonMenu->addChildAtPosition(chatItem, Anchor::Center, at(rightEdge - 40.f - 4.f - 48.f - 4.f - 24.f, y));
        m_buttonMenu->addChildAtPosition(copyItem, Anchor::Center, at(rightEdge - 40.f - 4.f - 24.f, y));
        m_buttonMenu->addChildAtPosition(removeItem, Anchor::Center, at(rightEdge - 20.f, y));
        m_pageNodes[pageIndex].push_back(chatItem);
        m_pageNodes[pageIndex].push_back(copyItem);
        m_pageNodes[pageIndex].push_back(removeItem);
        m_rows.push_back({ collab.id, removeButton });
    }

    // honest note: this is the prototype stage
    auto note = CCLabelBMFont::create("Prototype: nothing is sent online yet", "bigFont.fnt");
    note->limitLabelWidth(LIST_W - 40.f, .32f, .1f);
    note->setColor(ui::SOFT_TEXT);
    note->setID("prototype-note"_spr);
    m_mainLayer->addChildAtPosition(note, Anchor::Center, at(LIST_W / 2, 68.f));

    // bottom row: page arrows on the left, SEARCH on the right
    auto previous = ui::makeItem(ui::makeButton("<", 26.f, 24.f, ui::STEEL, .5f), [this] {
        this->showPage(m_page - 1);
    });
    auto next = ui::makeItem(ui::makeButton(">", 26.f, 24.f, ui::STEEL, .5f), [this] {
        this->showPage(m_page + 1);
    });
    previous->setID("previous-page-button"_spr);
    next->setID("next-page-button"_spr);
    m_buttonMenu->addChildAtPosition(previous, Anchor::Center, at(36.f, BOTTOM_Y));
    m_buttonMenu->addChildAtPosition(next, Anchor::Center, at(100.f, BOTTOM_Y));
    m_pageLabel = CCLabelBMFont::create("1/1", "bigFont.fnt");
    m_pageLabel->setScale(.5f);
    m_pageLabel->setID("page-label"_spr);
    m_mainLayer->addChildAtPosition(m_pageLabel, Anchor::Center, at(68.f, BOTTOM_Y));
    m_navNodes = { previous, next, m_pageLabel };

    auto searchItem = ui::makeItem(
        ui::makeButton("SEARCH BY ID", 140.f, 28.f, ui::GOLD, .45f),
        [] { if (auto popup = SearchPopup::create()) popup->show(); }
    );
    searchItem->setID("search-button"_spr);
    m_buttonMenu->addChildAtPosition(searchItem, Anchor::Center, at(LIST_W - 22.f - 70.f, BOTTOM_Y));

    this->showPage(m_page);
    return true;
}

void CollabListPopup::showPage(int page) {
    m_page = std::clamp(page, 0, m_pages - 1);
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
    // put the previous remove button back to normal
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
    // the first tap only asks "SURE?", the second one removes it from this list
    if (m_confirm != index) {
        this->setConfirm(index);
        return;
    }
    auto const id = m_rows[index].id;
    CollabStore::get().remove(id);
    ChatStore::get().clear(id);
    this->reopen(m_page);
}

void CollabListPopup::reopen(int page) {
    // `this` can be freed by onClose, so only the argument is used after it
    this->onClose(nullptr);
    if (auto popup = CollabListPopup::create(page)) popup->show();
}

// ----------------------------------------------------------------- SearchPopup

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

    this->setID("collab-search-popup"_spr);
    this->setTitle("Find a collab");
    auto at = [](float x, float y) { return ui::fromCenter(SEARCH_W, SEARCH_H, x, y); };

    m_input = TextInput::create(210.f, "ABCD-2345", "bigFont.fnt");
    m_input->setID("id-input"_spr);
    m_input->setMaxCharCount(9);
    m_input->setFilter("ABCDEFGHJKMNPQRSTUVWXYZabcdefghjkmnpqrstuvwxyz23456789-");
    m_input->setEnterCallback([this](std::string const&) { this->search(); });
    m_mainLayer->addChildAtPosition(m_input, Anchor::Center, at(SEARCH_W / 2, 124.f));

    auto hint = CCLabelBMFont::create("Type the ID your friend sent you.", "bigFont.fnt");
    hint->limitLabelWidth(SEARCH_W - 40.f, .4f, .1f);
    hint->setColor(ui::SOFT_TEXT);
    hint->setID("hint"_spr);
    m_mainLayer->addChildAtPosition(hint, Anchor::Center, at(SEARCH_W / 2, 94.f));

    m_result = CCLabelBMFont::create(" ", "bigFont.fnt");
    m_result->setID("result"_spr);
    m_mainLayer->addChildAtPosition(m_result, Anchor::Center, at(SEARCH_W / 2, 70.f));

    auto cancel = ui::makeItem(
        ui::makeButton("CLOSE", 100.f, 28.f, ui::STEEL, .5f), [this] { this->onClose(nullptr); }
    );
    auto searchItem = ui::makeItem(
        ui::makeButton("SEARCH", 100.f, 28.f, ui::GOLD, .5f), [this] { this->search(); }
    );
    cancel->setID("close-button"_spr);
    searchItem->setID("search-button"_spr);
    m_buttonMenu->addChildAtPosition(cancel, Anchor::Center, at(SEARCH_W / 2 - 62.f, 32.f));
    m_buttonMenu->addChildAtPosition(searchItem, Anchor::Center, at(SEARCH_W / 2 + 62.f, 32.f));
    return true;
}

void SearchPopup::showResult(std::string const& text, ccColor3B color) {
    m_result->setString(text.c_str());
    m_result->setColor(color);
    m_result->limitLabelWidth(SEARCH_W - 30.f, .38f, .1f);
}

void SearchPopup::search() {
    if (!currentAccount().loggedIn()) {
        this->showResult("Log in to your GD account first.", ui::WARNING);
        return;
    }
    auto const id = collabid::normalize(m_input ? std::string(m_input->getString().c_str()) : "");
    if (!collabid::isValid(id)) {
        this->showResult("That is not a valid collab ID.", ui::WARNING);
        return;
    }
    if (auto collab = CollabStore::get().findById(id)) {
        this->showResult("You are already in: " + ui::ascii(collab->levelName), ui::GREEN);
        return;
    }
    // Stage 1 has no server, so nothing can be found online yet and nothing is sent
    this->showResult("Not found. Online search comes in Stage 2.", ui::YELLOW);
}

// ------------------------------------------------------------------- ChatPopup

ChatPopup* ChatPopup::create(std::string collabId) {
    auto ret = new ChatPopup();
    if (ret->init(std::move(collabId))) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

bool ChatPopup::init(std::string collabId) {
    if (!Popup::init(CHAT_W, CHAT_H)) return false;
    m_id = std::move(collabId);

    auto const collab = CollabStore::get().findById(m_id);
    this->setID("collab-chat-popup"_spr);
    auto const title = collab ? "Chat: " + ui::ascii(collab->levelName) : std::string("Chat");
    this->setTitle(title.c_str());
    auto at = [](float x, float y) { return ui::fromCenter(CHAT_W, CHAT_H, x, y); };

    // the ID row: this is what you send to a friend
    auto idLabel = CCLabelBMFont::create(
        ("ID: " + collabid::pretty(m_id)).c_str(), "bigFont.fnt"
    );
    idLabel->limitLabelWidth(200.f, .5f, .1f);
    idLabel->setColor(ui::YELLOW);
    idLabel->setAnchorPoint(CCPoint(0.f, .5f));
    idLabel->setID("id-label"_spr);
    m_mainLayer->addChildAtPosition(idLabel, Anchor::Center, at(26.f, CHAT_H - 50.f));
    auto const id = m_id;
    auto copyButton = ui::makeButton("COPY ID", 80.f, 24.f, ui::STEEL, .38f);
    auto copyItem = ui::makeItem(copyButton, [id, copyButton]() mutable {
        utils::clipboard::write(collabid::pretty(id).c_str());
        ui::setButtonText(copyButton, "COPIED", .35f);
    });
    copyItem->setID("copy-id-button"_spr);
    m_buttonMenu->addChildAtPosition(copyItem, Anchor::Center, at(CHAT_W - 26.f - 40.f, CHAT_H - 50.f));

    // the message area
    if (auto box = ui::roundedBox(320.f, 134.f, ui::ROW, 255)) {
        box->setID("message-box"_spr);
        m_mainLayer->addChildAtPosition(box, Anchor::Center, at(CHAT_W / 2, 156.f));
    }
    m_lines = CCNode::create();
    m_lines->setID("messages"_spr);
    m_lines->setContentSize(CCSize(CHAT_W, CHAT_H));
    // the node's corner (0, 0) sits on the popup's bottom-left, so lines use popup coordinates
    m_mainLayer->addChildAtPosition(m_lines, Anchor::Center, CCPoint(-CHAT_W / 2, -CHAT_H / 2));

    // type and send
    m_input = TextInput::create(236.f, "Write a message...", "bigFont.fnt");
    m_input->setID("message-input"_spr);
    m_input->setMaxCharCount(ChatStore::MAX_TEXT);
    m_input->setFilter(
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789 .,!?-_:;()'@#+/=*"
    );
    m_input->setEnterCallback([this](std::string const&) { this->send(); });
    m_mainLayer->addChildAtPosition(m_input, Anchor::Center, at(24.f + 118.f, 56.f));
    auto sendItem = ui::makeItem(
        ui::makeButton("SEND", 72.f, 28.f, ui::GREEN, .5f), [this] { this->send(); }
    );
    sendItem->setID("send-button"_spr);
    m_buttonMenu->addChildAtPosition(sendItem, Anchor::Center, at(CHAT_W - 24.f - 36.f, 56.f));

    auto note = CCLabelBMFont::create("Prototype: messages stay on this device", "bigFont.fnt");
    note->limitLabelWidth(CHAT_W - 40.f, .32f, .1f);
    note->setColor(ui::SOFT_TEXT);
    note->setID("prototype-note"_spr);
    m_mainLayer->addChildAtPosition(note, Anchor::Center, at(CHAT_W / 2, 22.f));

    this->refresh();
    return true;
}

void ChatPopup::refresh() {
    // these are plain labels, not buttons, so rebuilding them inside a callback is safe
    m_lines->removeAllChildren();
    auto const& lines = ChatStore::get().lines(m_id);
    if (lines.empty()) {
        auto empty = CCLabelBMFont::create("No messages yet. Say hi!", "bigFont.fnt");
        empty->setScale(.4f);
        empty->setColor(ui::SOFT_TEXT);
        empty->setPosition(CCPoint(CHAT_W / 2, 156.f));
        m_lines->addChild(empty);
        return;
    }
    int const shown = std::min<int>(CHAT_LINES, static_cast<int>(lines.size()));
    int const first = static_cast<int>(lines.size()) - shown;
    for (int i = 0; i < shown; ++i) {
        auto const& line = lines[first + i];
        // the newest line (last i) sits at the bottom, older ones are above it
        float const lineY = 100.f + (shown - 1 - i) * 17.f;
        auto name = CCLabelBMFont::create((ui::ascii(line.sender) + ":").c_str(), "bigFont.fnt");
        name->setScale(.34f);
        name->setColor(line.mine ? ui::YELLOW : ui::CYAN);
        name->setAnchorPoint(CCPoint(0.f, .5f));
        name->setPosition(CCPoint(30.f, lineY));
        m_lines->addChild(name);
        float const nameWidth = name->getContentSize().width * name->getScale();

        auto text = CCLabelBMFont::create(line.text.c_str(), "bigFont.fnt");
        text->limitLabelWidth(CHAT_W - 60.f - nameWidth - 6.f, .34f, .1f);
        text->setAnchorPoint(CCPoint(0.f, .5f));
        text->setPosition(CCPoint(30.f + nameWidth + 6.f, lineY));
        m_lines->addChild(text);
    }
}

void ChatPopup::send() {
    if (!m_input) return;
    auto const account = currentAccount();
    auto const text = std::string(m_input->getString().c_str());
    // empty messages are ignored; the box is only cleared when a message was added
    if (ChatStore::get().add(m_id, account.loggedIn() ? account.name : "Me", text, true)) {
        m_input->setString("", false);
        this->refresh();
    }
}
