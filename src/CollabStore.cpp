#include "CollabStore.hpp"
#include "CollabId.hpp"

#include <Geode/Geode.hpp>
#include <matjson/std.hpp>
#include <algorithm>
#include <map>

using namespace geode::prelude;

CollabStore& CollabStore::get() {
    // never deleted on purpose: avoids destruction-order crashes on exit
    static auto* instance = new CollabStore();
    return *instance;
}

Collab const* CollabStore::findById(std::string const& id) const {
    for (auto const& collab : m_collabs) {
        if (collab.id == id) return &collab;
    }
    return nullptr;
}

Collab const* CollabStore::findByLevel(std::string const& levelName, std::string const& host) const {
    for (auto const& collab : m_collabs) {
        if (collab.isHost && collab.levelName == levelName && collab.host == host) return &collab;
    }
    return nullptr;
}

Collab CollabStore::create(std::string levelName, std::string host) {
    Collab collab;
    do {
        collab.id = collabid::generate();
    } while (this->findById(collab.id));
    collab.levelName = std::move(levelName);
    collab.host = std::move(host);
    collab.isHost = true;
    m_collabs.push_back(collab);
    this->persist();
    return collab;
}

bool CollabStore::remove(std::string const& id) {
    auto it = std::find_if(m_collabs.begin(), m_collabs.end(), [&](Collab const& collab) {
        return collab.id == id;
    });
    if (it == m_collabs.end()) return false;
    m_collabs.erase(it);
    this->persist();
    return true;
}

void CollabStore::load() {
    m_collabs.clear();
    auto const order = Mod::get()->getSavedValue<std::vector<std::string>>("collab-order");
    auto const data = Mod::get()->getSavedValue<std::map<std::string, std::vector<std::string>>>("collab-data");
    for (auto const& id : order) {
        auto it = data.find(id);
        // data from disk is never trusted: wrong shape or a bad ID is skipped
        if (it == data.end() || it->second.size() != 3 || !collabid::isValid(id)) continue;
        Collab collab;
        collab.id = id;
        collab.levelName = it->second[0];
        collab.host = it->second[1];
        collab.isHost = it->second[2] == "1";
        m_collabs.push_back(std::move(collab));
    }
}

void CollabStore::persist() {
    std::vector<std::string> order;
    std::map<std::string, std::vector<std::string>> data;
    for (auto const& collab : m_collabs) {
        order.push_back(collab.id);
        data[collab.id] = { collab.levelName, collab.host, collab.isHost ? "1" : "0" };
    }
    Mod::get()->setSavedValue<std::vector<std::string>>("collab-order", order);
    Mod::get()->setSavedValue<std::map<std::string, std::vector<std::string>>>("collab-data", data);
    auto result = Mod::get()->saveData();
    if (!result) log::warn("Could not save the collab list: {}", result.unwrapErr());
}
