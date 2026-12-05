#pragma once
#include <cstddef>
#include <string>

// Text from outside (the server, other players) is never trusted.
// Everything that is shown goes through clean() first.
namespace text {
    constexpr size_t MAX_NAME = 20;     // collab names
    constexpr size_t MAX_MESSAGE = 100; // chat messages

    // printable ASCII only (the game's fonts can't draw more), trimmed, cut to maxLength
    std::string clean(std::string const& value, size_t maxLength);
}
