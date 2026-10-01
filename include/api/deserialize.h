#ifndef API_DESERIALIZE_H
#define API_DESERIALIZE_H

#include <string>
#include <vector>

namespace eol_api {

template <typename T> std::pair<T, std::string> deserialize(const std::vector<unsigned char>& data);

} // namespace eol_api

#endif
