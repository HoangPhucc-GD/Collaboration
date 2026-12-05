#pragma once
#include <matjson.hpp>
#include <optional>
#include <string>
#include <vector>

// Reading the server's answers. The server is untrusted: any field can be
// missing or have the wrong type, and these functions never assume otherwise.
namespace net {
    struct CollabInfo {
        std::string id;      // 8 characters, checked
        std::string name;
        std::string host;
        bool isHost = false;
        bool isMember = false;
        int members = 0;
    };

    struct Message {
        long long id = 0;
        std::string sender;
        std::string text;
    };

    std::optional<std::string> stringField(matjson::Value const& object, char const* key);
    std::optional<long long> numberField(matjson::Value const& object, char const* key);
    bool boolField(matjson::Value const& object, char const* key, bool fallback = false);

    // one collab, or nothing if it is not usable
    std::optional<CollabInfo> parseCollab(matjson::Value const& value);
    // root["collabs"]: unusable items are skipped
    std::vector<CollabInfo> parseCollabs(matjson::Value const& root);
    // root["messages"]: unusable items are skipped
    std::vector<Message> parseMessages(matjson::Value const& root);
}
