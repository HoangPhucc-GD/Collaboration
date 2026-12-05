#include "Popups.hpp"
#include "CollabId.hpp"
#include "Text.hpp"

#include <Geode/utils/general.hpp>

#include <algorithm>
#include <climits>

using namespace geode::prelude;

namespace {
    constexpr float CHAT_W = 380.f;
    constexpr float CHAT_H = 300.f;
    constexpr int CHAT_LINES = 7;
    constexpr size_t KEEP_MESSAGES = 100;
    constexpr float POLL_SECONDS = 3.f;
}

ChatPopup* ChatPopup::create(net::CollabInfo info) {
    auto ret = new ChatPopup();
    if (ret->init(std::move(info))) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

bool ChatPopup::init(net::CollabInfo info) {
    if (!Popup::init(CHAT_W, CHAT_H)) return false;
    m_info = std::move(info);

    this->setID("collab-chat-popup"_spr);
    auto const title = "Chat: " + m_info.name;
    this->setTitle(title.c_str());
    auto at = [](float x, float y) { return ui::fromCenter(CHAT_W, CHAT_H, x, y); };

    // the ID row: this is what you send to a friend
    auto idLabel = CCLabelBMFont::create(("ID: " + collabid::pretty(m_info.id)).c_str(), "bigFont.fnt");
    idLabel->limitLabelWidth(210.f, .5f, .1f);
    idLabel->setColor(ui::YELLOW);
    idLabel->setAnchorPoint(CCPoint(0.f, .5f));
    idLabel->setID("id-label"_spr);
    m_mainLayer->addChildAtPosition(idLabel, Anchor::Center, at(28.f, CHAT_H - 50.f));
    auto const id = m_info.id;
    auto copyButton = ui::makeButton("COPY ID", 80.f, 24.f, ui::STEEL, .38f);
    auto copyItem = ui::makeItem(copyButton, [id, copyButton]() mutable {
        utils::clipboard::write(collabid::pretty(id).c_str());
        ui::setButtonText(copyButton, "COPIED", .35f);
    });
    copyItem->setID("copy-id-button"_spr);
    m_buttonMenu->addChildAtPosition(copyItem, Anchor::Center, at(CHAT_W - 28.f - 40.f, CHAT_H - 50.f));

    this->makeStatus(at(CHAT_W / 2, CHAT_H - 74.f), CHAT_W - 40.f, .34f);

    // the message area
    if (auto box = ui::roundedBox(340.f, 136.f, ui::ROW, 255)) {
        box->setID("message-box"_spr);
        m_mainLayer->addChildAtPosition(box, Anchor::Center, at(CHAT_W / 2, 150.f));
    }
    m_lines = CCNode::create();
    m_lines->setID("messages"_spr);
    m_lines->setContentSize(CCSize(CHAT_W, CHAT_H));
    // the node's corner (0, 0) sits on the popup's bottom-left, so lines use popup coordinates
    m_mainLayer->addChildAtPosition(m_lines, Anchor::Center, CCPoint(-CHAT_W / 2, -CHAT_H / 2));

    // type and send
    m_input = TextInput::create(250.f, "Write a message...", "bigFont.fnt");
    m_input->setID("message-input"_spr);
    m_input->setMaxCharCount(text::MAX_MESSAGE);
    m_input->setFilter(
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789 .,!?-_:;()'@#+/=*"
    );
    m_input->setEnterCallback([this](std::string const&) { this->send(); });
    m_mainLayer->addChildAtPosition(m_input, Anchor::Center, at(24.f + 125.f, 54.f));
    auto sendItem = ui::makeItem(
        ui::makeButton("SEND", 72.f, 28.f, ui::GREEN, .5f), [this] { this->send(); }
    );
    sendItem->setID("send-button"_spr);
    m_buttonMenu->addChildAtPosition(sendItem, Anchor::Center, at(CHAT_W - 24.f - 36.f, 54.f));

    auto note = CCLabelBMFont::create("Everyone in this collab can read the messages.", "bigFont.fnt");
    note->limitLabelWidth(CHAT_W - 40.f, .32f, .1f);
    note->setColor(ui::SOFT_TEXT);
    note->setID("note"_spr);
    m_mainLayer->addChildAtPosition(note, Anchor::Center, at(CHAT_W / 2, 22.f));

    this->refresh();
    this->begin();
    return true;
}

void ChatPopup::onReady() {
    this->poll();
    this->schedule(schedule_selector(ChatPopup::tick), POLL_SECONDS);
}

void ChatPopup::tick(float) {
    this->poll();
}

void ChatPopup::poll() {
    if (m_polling) return;
    m_polling = true;
    int const after = static_cast<int>(std::min<long long>(m_lastId, INT_MAX));
    auto body = matjson::makeObject({ { "id", m_info.id }, { "after", after } });
    net::call(m_web, "/v1/collabs/messages", body, [this](net::Reply reply) {
        m_polling = false;
        if (!reply.ok) {
            // the session ended: stop asking until the window is opened again
            if (reply.code == 401) this->unschedule(schedule_selector(ChatPopup::tick));
            this->setStatus(reply.error, ui::WARNING);
            return;
        }
        this->setStatus("", ui::SOFT_TEXT);
        this->merge(net::parseMessages(reply.json));
    });
}

void ChatPopup::merge(std::vector<net::Message> const& incoming) {
    bool changed = false;
    for (auto const& message : incoming) {
        if (message.id <= m_lastId) continue; // already shown
        m_lastId = message.id;
        m_messages.push_back(message);
        changed = true;
    }
    if (m_messages.size() > KEEP_MESSAGES) {
        m_messages.erase(m_messages.begin(), m_messages.end() - KEEP_MESSAGES);
    }
    if (changed) this->refresh();
}

void ChatPopup::send() {
    if (!m_input || m_sending || !net::signedIn()) return;
    auto const message = text::clean(std::string(m_input->getString().c_str()), text::MAX_MESSAGE);
    if (message.empty()) return;

    m_sending = true;
    auto body = matjson::makeObject({ { "id", m_info.id }, { "text", message } });
    net::call(m_send, "/v1/collabs/send", body, [this](net::Reply reply) {
        m_sending = false;
        if (!reply.ok) {
            // the typed text stays in the box, so nothing is lost
            this->setStatus(reply.error, ui::WARNING);
            return;
        }
        m_input->setString("", false);
        this->setStatus("", ui::SOFT_TEXT);
        this->poll(); // the new message comes back through the normal refresh, in order
    });
}

void ChatPopup::refresh() {
    // these are plain labels, not buttons, so rebuilding them inside a callback is safe
    m_lines->removeAllChildren();
    if (m_messages.empty()) {
        auto empty = CCLabelBMFont::create("No messages yet. Say hi!", "bigFont.fnt");
        empty->setScale(.4f);
        empty->setColor(ui::SOFT_TEXT);
        empty->setPosition(CCPoint(CHAT_W / 2, 150.f));
        m_lines->addChild(empty);
        return;
    }
    auto const me = net::username();
    int const shown = std::min<int>(CHAT_LINES, static_cast<int>(m_messages.size()));
    int const first = static_cast<int>(m_messages.size()) - shown;
    for (int i = 0; i < shown; ++i) {
        auto const& message = m_messages[first + i];
        // the newest line (last i) sits at the bottom, older ones are above it
        float const lineY = 96.f + (shown - 1 - i) * 17.f;
        auto name = CCLabelBMFont::create((message.sender + ":").c_str(), "bigFont.fnt");
        name->setScale(.34f);
        name->setColor(message.sender == me ? ui::YELLOW : ui::CYAN);
        name->setAnchorPoint(CCPoint(0.f, .5f));
        name->setPosition(CCPoint(32.f, lineY));
        m_lines->addChild(name);
        float const nameWidth = name->getContentSize().width * name->getScale();

        auto text = CCLabelBMFont::create(message.text.c_str(), "bigFont.fnt");
        text->limitLabelWidth(CHAT_W - 64.f - nameWidth - 6.f, .34f, .1f);
        text->setAnchorPoint(CCPoint(0.f, .5f));
        text->setPosition(CCPoint(32.f + nameWidth + 6.f, lineY));
        m_lines->addChild(text);
    }
}
