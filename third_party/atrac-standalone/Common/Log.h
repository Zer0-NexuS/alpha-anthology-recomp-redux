#pragma once
#include <cstdio>
#define DEBUG_LOG(category, ...) ((void)0)
#define INFO_LOG(category, ...) ((void)0)
#define WARN_LOG(category, ...) do { std::fprintf(stderr, __VA_ARGS__); } while (0)
#define ERROR_LOG(category, ...) do { std::fprintf(stderr, __VA_ARGS__); } while (0)
