#include <cassert>
#include <fstream>
#include <optional>
#include <sstream>
#include <unordered_map>

#include "resources.hpp"

#ifdef SEQ_EDITOR_EMBED_RESOURCES
extern const std::unordered_map<std::string, std::string_view> seq_editor_embedded_resources;
#else
static std::unordered_map<std::string, std::optional<std::string>> cached_resources;
#endif

namespace seq::editor {
std::optional<std::string_view> editor_resource(const std::string &filename) {
#ifdef SEQ_EDITOR_EMBED_RESOURCES
	auto result = seq_editor_embedded_resources.find(filename);
	if (result == seq_editor_embedded_resources.end()) {
		return std::nullopt;
	}
	return (*result).second;
#else
	auto cached = cached_resources.find(filename);
	if (cached != cached_resources.end()) {
		return (*cached).second;
	}

	auto &entry = cached_resources[filename];

	std::ifstream file{std::string{SEQ_EDITOR_RESOURCES_DIR "/"} + filename};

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
