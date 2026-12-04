#ifndef API_DESERIALIZE_H
#define API_DESERIALIZE_H

#include <string>
#include <vector>

template <typename T> std::pair<T, std::string> deserialize(const std::vector<unsigned char>& data);

#endif
