#include <cstdlib>

#include "platform.hpp"
#include "src/misc/misc.hpp"

#ifdef SEQ_PLATFORM_WINDOWS
#include <shlobj_core.h>
#include <combaseapi.h>
#endif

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
#elif defined(SEQ_PLATFORM_WINDOWS)
	wchar_t *path;
	HRESULT status = SHGetKnownFolderPath(FOLDERID_RoamingAppData, 0, nullptr, &path);
	if (status != S_OK) {
		return std::nullopt;
	}

	std::filesystem::path result{path};
	CoTaskMemFree(path);
	return result;
#else
#error Platform could not be determined for seq::platform::config_base
#endif
}

std::string_view last_path_segment(std::string_view path) {
#if defined(SEQ_PLATFORM_WINDOWS)
	const char *separators = "/\\";
#else
	const char *separators = "/";
#endif

	std::size_t split_point = path.find_last_of(separators);
	if (split_point == std::string_view::npos) {
		return std::string_view{};
	}
	return path.substr(split_point + 1);
}
} // namespace seq::platform
