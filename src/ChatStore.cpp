#include "ChatStore.hpp"

ChatStore& ChatStore::get() {
    static auto* instance = new ChatStore();
    return *instance;
}

std::string ChatStore::clean(std::string text) {
    std::string result;
    for (unsigned char c : text) {
        if (c >= 32 && c < 127) result += static_cast<char>(c);
    }
    auto const first = result.find_first_not_of(' ');
    if (first == std::string::npos) return {};
    auto const last = result.find_last_not_of(' ');
    result = result.substr(first, last - first + 1);
    if (result.size() > MAX_TEXT) result.resize(MAX_TEXT);
    return result;
}

std::vector<ChatLine> const& ChatStore::lines(std::string const& collabId) const {
    static std::vector<ChatLine> const empty;
    auto it = m_lines.find(collabId);
    return it == m_lines.end() ? empty : it->second;
}

bool ChatStore::add(std::string const& collabId, std::string sender, std::string text, bool mine) {
    text = clean(std::move(text));
    if (text.empty()) return false;
    auto& lines = m_lines[collabId];
    lines.push_back({ clean(std::move(sender)), std::move(text), mine });
    if (lines.size() > MAX_LINES) lines.erase(lines.begin());
    return true;
}

void ChatStore::clear(std::string const& collabId) {
    m_lines.erase(collabId);
}
