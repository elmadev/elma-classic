#ifndef API_TYPES_H
#define API_TYPES_H

#include <chrono>
#include <cstdint>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace api_type {

// References:
// https://github.com/elmadev/elmaonline-site/tree/dev/api/src/data/models
// https://sequelize.org/docs/v7/models/data-types/
// https://dev.mysql.com/doc/refman/8.4/en/data-types.html

using integer = std::int32_t;

using unix_time = std::chrono::system_clock::time_point;

struct team_data {
    integer TeamIndex;
    std::string Team;
    std::optional<std::string> Logo;
};

struct kuski {
    std::string Kuski;
    std::optional<team_data> TeamData;
};

struct tag {
    enum class TagType { Unknown, replay, level, levelpack, lgr };

    integer TagIndex;
    std::string Name;
    integer Hidden;
    TagType Type;

    bool operator<(const tag& other) const { return TagIndex < other.TagIndex; }
};

using tags = std::set<tag>;

struct lgr {
    unix_time Added;
    integer LGRIndex;
    std::string LGRName;
    std::string LGRDesc;
    integer KuskiIndex;
    integer Downloads;
    std::string FileLink;
    std::string PreviewLink;
    std::string ReplayUUID;
    std::string CRC;
    kuski KuskiData;
    tags Tags;
};

using lgr_info = std::vector<lgr>;

struct eol_version {
    int major;
    int minor;
    int patch;
    int beta;

    bool operator<(const eol_version& other) const {
        if (major != other.major) {
            return major < other.major;
        }
        if (minor != other.minor) {
            return minor < other.minor;
        }
        if (patch != other.patch) {
            return patch < other.patch;
        }

        int a = beta;
        int b = other.beta;
        if (a == 0) {
            a = std::numeric_limits<int>::max();
        }
        if (b == 0) {
            b = std::numeric_limits<int>::max();
        }
        return a < b;
    }
};

struct zip_comment {
    eol_version version;
};

struct zip_file_info {
    bool overwrite;
};

} // namespace api_type

#endif
