#ifndef EOL_VERSION_H
#define EOL_VERSION_H

#include <compare>
#include <limits>
#include <string>

struct eol_version {
    int major;
    int minor;
    int patch;
    int beta;

    auto operator<=>(const eol_version& other) const {
        if (auto order = major <=> other.major; order != 0) {
            return order;
        }
        if (auto order = minor <=> other.minor; order != 0) {
            return order;
        }
        if (auto order = patch <=> other.patch; order != 0) {
            return order;
        }
        const int this_beta = beta == 0 ? std::numeric_limits<int>::max() : beta;
        const int other_beta = other.beta == 0 ? std::numeric_limits<int>::max() : other.beta;
        return this_beta <=> other_beta;
    }

    bool operator==(const eol_version&) const = default;

    operator std::string() const {
        std::string result =
            std::to_string(major) + "." + std::to_string(minor) + "." + std::to_string(patch);
        if (beta != 0) {
            result += ".beta";
            result += std::to_string(beta);
        }
        return result;
    }
};

#if defined(ELMA_VERSION_MAJOR) && defined(ELMA_VERSION_MINOR) && defined(ELMA_VERSION_PATCH) &&   \
    defined(ELMA_VERSION_BETA)
constexpr eol_version CURRENT_VERSION{ELMA_VERSION_MAJOR, ELMA_VERSION_MINOR, ELMA_VERSION_PATCH,
                                      ELMA_VERSION_BETA};
#else
constexpr eol_version CURRENT_VERSION{0, 0, 0, 0};
#endif

#endif
