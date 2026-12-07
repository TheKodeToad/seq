#pragma once

#include <filesystem>
#include <optional>

#ifdef __linux__
#define SEQ_PLATFORM_LINUX
#endif

#ifdef _WIN32
#define SEQ_PLATFORM_WINDOWS
#endif

#if defined(__APPLE__) && defined(__MACH__)
#define SEQ_PLATFORM_OSX
#endif

namespace seq::platform {
std::optional<std::filesystem::path> config_base();

// last_path_segment returns the last segment of the specified path.
std::string_view last_path_segment(std::string_view path);

#ifdef SEQ_PLATFORM_WINDOWS
constexpr char path_separator = '\\';
#else
constexpr char path_separator = '/';
#endif
}
