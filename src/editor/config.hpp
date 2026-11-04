#pragma once

#include <array>
#include <filesystem>
#include <string>

#include "src/misc/result.hpp"

namespace seq::editor {
class Config {
public:
	int window_width = 1000;
	int window_height = 800;
	bool window_maximized = false;
	std::array<std::string, 10> recent_files;

	void add_recent_file(std::string path);

	static misc::Result<Config, std::string> load(const std::filesystem::path &path);

	[[nodiscard]] bool save(const std::filesystem::path &path) const;
};
}; // namespace seq::editor
