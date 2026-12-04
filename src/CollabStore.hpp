#pragma once
#include <string>
#include <vector>

// A collaboration this player is part of.
// Stage 1 keeps these only on this device. Stage 2 will keep them on a server.
struct Collab {
    std::string id;        // normalized, e.g. ABCD2345
    std::string levelName;
    std::string host;      // GD username of the host
    bool isHost = true;
};

class CollabStore {
public:
    static CollabStore& get();

    std::vector<Collab> const& all() const { return m_collabs; }
    Collab const* findById(std::string const& id) const;
    Collab const* findByLevel(std::string const& levelName, std::string const& host) const;

    Collab create(std::string levelName, std::string host);
    bool remove(std::string const& id);

    void load();

private:
    void persist();

    std::vector<Collab> m_collabs;
};
