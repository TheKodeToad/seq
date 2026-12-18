#pragma once

#include <array>
#include <filesystem>
#include <string>

#include <tl/expected.hpp>

namespace seq::editor {
class Config {
public:
	int window_width = 1000;
	int window_height = 800;
	bool window_maximized = false;
	std::array<std::string, 10> recent_files;
	std::string last_project_dir;
	std::string last_export_dir;

	enum class ThemeType {
		dark,
		light,
		device,
	};

	ThemeType theme_type = ThemeType::dark;
	bool smooth_scrolling = true;
	bool channel_ghost_notes_default = false;
	bool reset_playhead_on_pause = true;

	void add_recent_file(std::string path);

	static tl::expected<Config, std::string> load(const std::filesystem::path &path);

	[[nodiscard]] bool save(const std::filesystem::path &path) const;
};
}; // namespace seq::editor
