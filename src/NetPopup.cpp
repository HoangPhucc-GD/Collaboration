#include "Popups.hpp"
#include "Account.hpp"

using namespace geode::prelude;

namespace {
    constexpr float CONSENT_W = 380.f;
    constexpr float CONSENT_H = 290.f;
    constexpr float PRIVACY_W = 380.f;
    constexpr float PRIVACY_H = 250.f;
}

// -------------------------------------------------------------------- NetPopup

void NetPopup::makeStatus(CCPoint offsetFromCenter, float maxWidth, float scale) {
    m_statusWidth = maxWidth;
    m_statusScale = scale;
    m_status = CCLabelBMFont::create(" ", "bigFont.fnt");
    m_status->setID("status"_spr);
    m_mainLayer->addChildAtPosition(m_status, Anchor::Center, offsetFromCenter);
}

void NetPopup::setStatus(std::string const& text, ccColor3B color) {
    if (!m_status) return;
    m_status->setString(text.empty() ? " " : text.c_str());
    m_status->setColor(color);
    m_status->limitLabelWidth(m_statusWidth, m_statusScale, .1f);
    this->onStatusChanged(color.r == ui::WARNING.r && color.g == ui::WARNING.g && color.b == ui::WARNING.b);
}

void NetPopup::retry() {
    this->setStatus("Connecting...", ui::SOFT_TEXT);
    this->begin();
}

void NetPopup::begin() {
    // wait one frame: the window must be on screen before another one may open on top
    this->scheduleOnce(schedule_selector(NetPopup::beginLater), 0.f);
}

void NetPopup::beginLater(float) {
    this->start();
}

void NetPopup::start() {
    if (!net::onlineEnabled()) {
        // not a problem: the player chose this, so there is no RETRY button
        this->setStatus("Online features are turned off.\nTurn them on in the mod settings.", ui::SOFT_TEXT);
        return;
    }
    auto const url = net::serverUrl();
    if (!net::serverUrlLooksValid(url)) {
        this->setStatus("No server address yet.\nType it in the mod settings (or tap i in the list).", ui::WARNING);
        return;
    }
    if (!currentAccount().loggedIn()) {
        this->setStatus("Log in to your GD account first.", ui::WARNING);
        return;
    }
    if (!net::hasConsent()) {
        // nothing is sent until the player agrees
        this->setStatus("Waiting for your answer...", ui::SOFT_TEXT);
        Ref<NetPopup> self(this);
        ConsentPopup::open(
            [self] {
                if (self->getParent()) self->start();
            },
            [self] {
                if (self->getParent()) {
                    self->setStatus(
                        "Nothing was sent, because you did not agree.\nClose this window and open it again to be asked.",
                        ui::WARNING
                    );
                }
            }
        );
        return;
    }
    this->setStatus("Connecting...", ui::SOFT_TEXT);
    net::ensureSignedIn(m_auth, [this](bool ok, std::string error) {
        if (!ok) {
            this->setStatus(error, ui::WARNING);
            return;
        }
        this->setStatus("", ui::SOFT_TEXT);
        this->onReady();
    });
}

// ---------------------------------------------------------------- ConsentPopup

void ConsentPopup::open(std::function<void()> onAgree, std::function<void()> onDecline) {
    auto popup = new ConsentPopup();
    if (popup->init(std::move(onAgree), std::move(onDecline))) {
        popup->autorelease();
        popup->show();
        return;
    }
    delete popup;
}

bool ConsentPopup::init(std::function<void()> onAgree, std::function<void()> onDecline) {
    if (!Popup::init(CONSENT_W, CONSENT_H)) return false;
    m_onAgree = std::move(onAgree);
    m_onDecline = std::move(onDecline);

    this->setID("consent-popup"_spr);
    this->setTitle("Before you connect");
    auto at = [](float x, float y) { return ui::fromCenter(CONSENT_W, CONSENT_H, x, y); };

    auto const url = net::serverUrl();
    std::vector<std::pair<std::string, ccColor3B>> lines = {
        { "This mod connects to this server:", ccColor3B{ 255, 255, 255 } },
        { ui::ascii(url), ui::YELLOW },
        { "It will send:", ccColor3B{ 255, 255, 255 } },
        { "- your GD account ID and name", ui::SOFT_TEXT },
        { "- the names of your collabs", ui::SOFT_TEXT },
        { "- your chat messages", ui::SOFT_TEXT },
        { "It never sends your password.", ui::GREEN },
    };
    if (!net::isEncrypted(url)) {
        lines.push_back({ "Warning: this address is not encrypted.", ui::WARNING });
    }
    lines.push_back({ "You can stop any time with PRIVACY.", ui::SOFT_TEXT });

    float y = CONSENT_H - 62.f;
    for (auto const& [line, color] : lines) {
        auto label = CCLabelBMFont::create(line.c_str(), "bigFont.fnt");
        label->limitLabelWidth(CONSENT_W - 50.f, .4f, .1f);
        label->setColor(color);
        label->setAnchorPoint(CCPoint(0.f, .5f));
        label->setID("consent-line"_spr);
        m_mainLayer->addChildAtPosition(label, Anchor::Center, at(26.f, y));
        y -= 17.f;
    }

    auto decline = ui::makeItem(
        ui::makeButton("NO THANKS", 120.f, 28.f, ui::STEEL, .45f),
        [this] { this->decline(); }
    );
    auto agree = ui::makeItem(
        ui::makeButton("I AGREE", 120.f, 28.f, ui::GREEN, .5f), [this] { this->agree(); }
    );
    decline->setID("decline-button"_spr);
    agree->setID("agree-button"_spr);
    m_buttonMenu->addChildAtPosition(decline, Anchor::Center, at(CONSENT_W / 2 - 70.f, 34.f));
    m_buttonMenu->addChildAtPosition(agree, Anchor::Center, at(CONSENT_W / 2 + 70.f, 34.f));
    return true;
}

void ConsentPopup::decline() {
    // `this` can be freed by onClose, so only locals are used after it
    auto callback = std::move(m_onDecline);
    this->onClose(nullptr);
    if (callback) callback();
}

void ConsentPopup::agree() {
    net::giveConsent();
    // `this` can be freed by onClose, so only locals are used after it
    auto callback = std::move(m_onAgree);
    this->onClose(nullptr);
    if (callback) callback();
}

// ---------------------------------------------------------------- PrivacyPopup

PrivacyPopup* PrivacyPopup::create() {
    auto ret = new PrivacyPopup();
    if (ret->init()) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

bool PrivacyPopup::init() {
    if (!Popup::init(PRIVACY_W, PRIVACY_H)) return false;

    this->setID("privacy-popup"_spr);
    this->setTitle("Privacy");
    auto at = [](float x, float y) { return ui::fromCenter(PRIVACY_W, PRIVACY_H, x, y); };

    auto const url = net::serverUrl();
    std::vector<std::pair<std::string, ccColor3B>> lines = {
        { "Server:", ccColor3B{ 255, 255, 255 } },
        { url.empty() ? "(none set)" : ui::ascii(url), ui::YELLOW },
        { "The server keeps your account ID and name,", ui::SOFT_TEXT },
        { "your collabs and your chat messages.", ui::SOFT_TEXT },
        { "DELETE MY DATA removes all of it.", ui::SOFT_TEXT },
    };
    float y = PRIVACY_H - 62.f;
    for (auto const& [line, color] : lines) {
        auto label = CCLabelBMFont::create(line.c_str(), "bigFont.fnt");
        label->limitLabelWidth(PRIVACY_W - 50.f, .4f, .1f);
        label->setColor(color);
        label->setAnchorPoint(CCPoint(0.f, .5f));
        label->setID("privacy-line"_spr);
        m_mainLayer->addChildAtPosition(label, Anchor::Center, at(26.f, y));
        y -= 17.f;
    }

    m_status = CCLabelBMFont::create(" ", "bigFont.fnt");
    m_status->setID("status"_spr);
    m_mainLayer->addChildAtPosition(m_status, Anchor::Center, at(PRIVACY_W / 2, 82.f));

    auto signOut = ui::makeItem(
        ui::makeButton("FORGET ME", 150.f, 28.f, ui::STEEL, .45f), [this] { this->forget(); }
    );
    m_deleteButton = ui::makeButton("DELETE MY DATA", 150.f, 28.f, ui::DANGER, .42f);
    auto deleteItem = ui::makeItem(m_deleteButton, [this] { this->deleteData(); });
    signOut->setID("forget-button"_spr);
    deleteItem->setID("delete-data-button"_spr);
    m_buttonMenu->addChildAtPosition(signOut, Anchor::Center, at(PRIVACY_W / 2 - 84.f, 38.f));
    m_buttonMenu->addChildAtPosition(deleteItem, Anchor::Center, at(PRIVACY_W / 2 + 84.f, 38.f));
    return true;
}

void PrivacyPopup::setStatus(std::string const& text, ccColor3B color) {
    m_status->setString(text.empty() ? " " : text.c_str());
    m_status->setColor(color);
    m_status->limitLabelWidth(PRIVACY_W - 40.f, .4f, .1f);
}

void PrivacyPopup::forget() {
    // signs out here and makes the mod ask again next time. Nothing is deleted on the server.
    net::signOut();
    net::forgetConsent();
    this->setStatus("Done. You will be asked again before connecting.", ui::GREEN);
}

void PrivacyPopup::deleteData() {
    if (m_busy) return;
    // the first tap only asks "SURE?", the second one deletes
    if (!m_confirming) {
        m_confirming = true;
        ui::setButtonText(m_deleteButton, "SURE?", .45f);
        ui::setButtonColor(m_deleteButton, ui::CONFIRM);
        return;
    }
    m_busy = true;
    this->setStatus("Deleting...", ui::SOFT_TEXT);
    net::ensureSignedIn(m_auth, [this](bool ok, std::string error) {
        if (!ok) {
            m_busy = false;
            this->setStatus(error, ui::WARNING);
            return;
        }
        net::call(m_web, "/v1/me/delete", matjson::makeObject({ { "v", 1 } }), [this](net::Reply reply) {
            m_busy = false;
            if (!reply.ok) {
                this->setStatus(reply.error, ui::WARNING);
                return;
            }
            net::signOut();
            net::forgetConsent();
            this->setStatus("Your data was deleted from the server.", ui::GREEN);
        });
    });
}
