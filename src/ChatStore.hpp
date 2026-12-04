#pragma once
#include <string>
#include <unordered_map>
#include <vector>

struct ChatLine {
    std::string sender;
    std::string text;
    bool mine = false;
};

// Chat messages per collab. In Stage 1 they only live in memory on this device.
// Stage 2 will fill this from the server, and everything that comes from the
// server goes through clean() first because it can't be trusted.
class ChatStore {
public:
    static constexpr size_t MAX_LINES = 100;
    static constexpr size_t MAX_TEXT = 100;

    static ChatStore& get();

    // printable ASCII only, trimmed, at most MAX_TEXT characters
    static std::string clean(std::string text);

    std::vector<ChatLine> const& lines(std::string const& collabId) const;
    // returns false if the text is empty after cleaning
    bool add(std::string const& collabId, std::string sender, std::string text, bool mine);
    void clear(std::string const& collabId);

private:
    std::unordered_map<std::string, std::vector<ChatLine>> m_lines;
};
