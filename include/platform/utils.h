#ifndef PLATFORM_UTILS_H
#define PLATFORM_UTILS_H

#ifdef _WIN32
#define itoa _itoa
#define strcmpi _strcmpi
#define strncmpi _strncmpi
#define strlwr _strlwr
#endif

#ifndef _WIN32

#include <cstddef>

void itoa(int value, char* str, int base);

int strcmpi(const char* a, const char* b);
int strnicmp(const char* a, const char* b, size_t len);

char* strlwr(char* str);

#endif

#endif
