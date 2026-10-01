#include "api/deserialize.h"
#include "api/types.h"
#include <format>

#define JSON_DIAGNOSTICS 1
#include <nlohmann/json.hpp>
using json = nlohmann::ordered_json;

namespace eol_api {

template <typename T>
std::pair<T, std::string> deserialize(const std::vector<unsigned char>& data) {
    try {
        json j = json::parse(data);
        return {j.get<T>(), ""};
    } catch (const json::exception& e) {
        return {T{}, std::format("Failed to parse json file: {}", e.what())};
    }
}

} // namespace eol_api
