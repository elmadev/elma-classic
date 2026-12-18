#ifndef PLATFORM_UTILS_H
#define PLATFORM_UTILS_H

#ifndef _WIN32

#include <cstddef>

int strcmpi(const char* a, const char* b);
int strnicmp(const char* a, const char* b, size_t len);

char* strlwr(char* str);

#endif

#endif
