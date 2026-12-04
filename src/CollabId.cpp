#include "CollabId.hpp"
#include <cctype>
#include <cstring>
#include <random>

namespace {
    constexpr char const* ALPHABET = "ABCDEFGHJKMNPQRSTUVWXYZ23456789";
    constexpr size_t LENGTH = 8;

    std::mt19937_64& engine() {
        static std::mt19937_64 rng = [] {
            std::random_device device;
            std::seed_seq seed{ device(), device(), device(), device() };
            return std::mt19937_64(seed);
        }();
        return rng;
    }
}

namespace collabid {
    std::string generate() {
        std::uniform_int_distribution<size_t> pick(0, std::strlen(ALPHABET) - 1);
        std::string id;
        for (size_t i = 0; i < LENGTH; ++i) id += ALPHABET[pick(engine())];
        return id;
    }

    std::string normalize(std::string text) {
        std::string result;
        for (unsigned char c : text) {
            if (c == '-' || std::isspace(c)) continue;
            result += static_cast<char>(std::toupper(c));
        }
        return result;
    }

    bool isValid(std::string const& id) {
        if (id.size() != LENGTH) return false;
        for (char c : id) {
            if (!std::strchr(ALPHABET, c)) return false;
        }
        return true;
    }

    std::string pretty(std::string const& id) {
        if (id.size() != LENGTH) return id;
        return id.substr(0, 4) + "-" + id.substr(4);
    }
}
