#include <cstdlib>

#include "platform.hpp"

namespace seq::platform {
static std::string_view getenv_string_view(const char *name) {
	const char *cstr = std::getenv(name);
	if (cstr == nullptr) {
		return std::string_view{};
	}

	return cstr;
}

std::optional<std::filesystem::path> config_base() {
#ifdef SEQ_PLATFORM_LINUX
	std::string_view config_home = getenv_string_view("XDG_CONFIG_HOME");
	if (!config_home.empty()) {
		return std::filesystem::path{config_home};
	}

	std::string_view home = getenv_string_view("HOME");
	if (!home.empty()) {
		return std::filesystem::path{home} / ".config";
	}

	return std::nullopt;
#elif defined(SEQ_PLATFORM_OSX)
	// NOTE: this is not recommended by Apple for Reasons
	// perhaps it should be avoided
	std::string_view home{std::getenv("HOME")};
	if (!home.empty()) {
		return std::filesystem::path{home} / "Library/Application Support";
	}

	return std::nullopt;
#else
#error Platform could not be determined for seq::platform::config_base
#endif
}
} // namespace seq::platform
