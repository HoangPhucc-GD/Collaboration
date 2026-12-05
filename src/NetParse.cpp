#include "NetParse.hpp"
#include "CollabId.hpp"
#include "Text.hpp"

#include <algorithm>

namespace net {
    namespace {
        constexpr size_t MAX_ITEMS = 200; // never read more than this from one answer
    }

    std::optional<std::string> stringField(matjson::Value const& object, char const* key) {
        if (!object.isObject()) return std::nullopt;
        auto result = object[key].asString();
        if (!result.isOk()) return std::nullopt;
        return std::move(result).unwrap();
    }

    std::optional<long long> numberField(matjson::Value const& object, char const* key) {
        if (!object.isObject()) return std::nullopt;
        auto result = object[key].asInt();
        if (!result.isOk()) return std::nullopt;
        return static_cast<long long>(std::move(result).unwrap());
    }

    bool boolField(matjson::Value const& object, char const* key, bool fallback) {
        if (!object.isObject()) return fallback;
        auto result = object[key].asBool();
        if (!result.isOk()) return fallback;
        return std::move(result).unwrap();
    }

    std::optional<CollabInfo> parseCollab(matjson::Value const& value) {
        if (!value.isObject()) return std::nullopt;
        auto id = stringField(value, "id");
        if (!id || !collabid::isValid(*id)) return std::nullopt; // an ID that is not valid is rejected

        CollabInfo info;
        info.id = *id;
        info.name = text::clean(stringField(value, "name").value_or(""), text::MAX_NAME);
        if (info.name.empty()) info.name = "Unnamed";
        info.host = text::clean(stringField(value, "host").value_or(""), 32);
        if (info.host.empty()) info.host = "Unknown";
        info.isHost = boolField(value, "is_host");
        info.isMember = boolField(value, "is_member");
        info.members = static_cast<int>(std::clamp<long long>(numberField(value, "members").value_or(0), 0, 99));
        return info;
    }

    std::vector<CollabInfo> parseCollabs(matjson::Value const& root) {
        std::vector<CollabInfo> result;
        if (!root.isObject()) return result;
        auto list = root["collabs"].asArray();
        if (!list.isOk()) return result;
        for (auto const& item : std::move(list).unwrap()) {
            if (result.size() >= MAX_ITEMS) break;
            if (auto info = parseCollab(item)) result.push_back(std::move(*info));
        }
        return result;
    }

    std::vector<Message> parseMessages(matjson::Value const& root) {
        std::vector<Message> result;
        if (!root.isObject()) return result;
        auto list = root["messages"].asArray();
        if (!list.isOk()) return result;
        for (auto const& item : std::move(list).unwrap()) {
            if (result.size() >= MAX_ITEMS) break;
            Message message;
            message.id = numberField(item, "id").value_or(0);
            message.sender = text::clean(stringField(item, "sender").value_or(""), 32);
            message.text = text::clean(stringField(item, "text").value_or(""), text::MAX_MESSAGE);
            if (message.id <= 0 || message.text.empty()) continue;
            if (message.sender.empty()) message.sender = "Unknown";
            result.push_back(std::move(message));
        }
        return result;
    }
}
