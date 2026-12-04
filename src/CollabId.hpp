#pragma once
#include <string>

// Collab IDs look like ABCD-2345 (8 letters and digits).
// Letters that are easy to mix up (I, L, O, 0, 1) are never used.
// An ID is only a name for a room, not a secret: Stage 2 will check on the
// server that you are really a member before anything is shared.
namespace collabid {
    std::string generate();
    std::string normalize(std::string text);  // trim, upper case, remove "-" and spaces
    bool isValid(std::string const& normalized);
    std::string pretty(std::string const& normalized); // ABCD2345 -> ABCD-2345
}
