#include <Geode/Geode.hpp>
#include <Geode/loader/GameEvent.hpp>

#include "CollabStore.hpp"

using namespace geode::prelude;

// The collab list is read from disk once, when the game has finished loading.
$on_game(Loaded) {
    CollabStore::get().load();
}
