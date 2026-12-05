#include "Text.hpp"

namespace text {
    std::string clean(std::string const& value, size_t maxLength) {
        std::string result;
        for (unsigned char c : value) {
            if (c >= 32 && c < 127) result += static_cast<char>(c);
        }
        auto const first = result.find_first_not_of(' ');
        if (first == std::string::npos) return {};
        auto const last = result.find_last_not_of(' ');
        result = result.substr(first, last - first + 1);
        if (result.size() > maxLength) {
            result.resize(maxLength);
            auto const end = result.find_last_not_of(' ');
            result = end == std::string::npos ? std::string() : result.substr(0, end + 1);
        }
        return result;
    }
}
