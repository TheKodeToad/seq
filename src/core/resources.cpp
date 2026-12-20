#include <cassert>
#include <fstream>
#include <sstream>
#ifdef SEQ_EMBED_RESOURCES
#include <unordered_map>
#endif

#include "resources.hpp"

#ifdef SEQ_EMBED_RESOURCES
#include "resources.gen.hpp"
#else
static std::unordered_map<std::string, std::optional<std::string>> cached_resources;
#endif

namespace seq {
std::optional<std::string_view> get_resource(const std::string &filename) {
#ifdef SEQ_EMBED_RESOURCES
	auto result = embedded_resources.find(filename);
	if (result == embedded_resources.end()) {
		return std::nullopt;
	}
	return (*result).second;
#else
	auto cached = cached_resources.find(filename);
	if (cached != cached_resources.end()) {
		return (*cached).second;
	}

	auto &entry = cached_resources[filename];

	std::ifstream file{std::string{SEQ_RESOURCES_DIR "/"} + filename};

	if (file.fail()) {
		return std::nullopt;
	}

	std::stringstream s;
	s << file.rdbuf();

	if (file.fail()) {
		return std::nullopt;
	}

	entry = std::move(s).str();
	return entry;
#endif
}
} // namespace seq::editor
