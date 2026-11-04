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
}
