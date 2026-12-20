#include <algorithm>
#include <charconv>
#include <fstream>
#include <optional>
#include <sstream>
#include <string>

#include <fmt/format.h>

#include "config.hpp"
#include "src/misc/ini.hpp"

namespace seq::editor {
template <typename T>
static T parse(std::string_view str, T default_val = 0) {
	T val;
	std::from_chars_result result = std::from_chars(str.data(), str.data() + str.size(), val, 10);
	if (result.ec != std::errc{}) {
		return default_val;
	}
	if (result.ptr != str.data() + str.size()) {
		return default_val;
	}
	return val;
}

template <>
bool parse<bool>(std::string_view str, bool default_val) {
	if (str == "true") {
		return true;
	} else if (str == "false") {
		return false;
	} else {
		return default_val;
	}
}

void Config::add_recent_file(std::string path) {
	if (path.empty()) {
		return;
	}

	auto splice_point = std::ranges::find(recent_files, path);
	if (splice_point != recent_files.end()) {
		++splice_point;
	}
	std::shift_right(recent_files.begin(), splice_point, 1);

	recent_files[0] = std::move(path);
}

static std::string_view theme_type_to_string(Config::ThemeType type) {
	switch (type) {
	case Config::ThemeType::dark:
		return "dark";
	case Config::ThemeType::light:
		return "light";
	case Config::ThemeType::device:
		return "device";
	}
	assert(false && "invalid Config::ThemeType encountered");
}

static std::optional<Config::ThemeType> theme_type_from_string(std::string_view type) {
	if (type == "dark") {
		return Config::ThemeType::dark;
	} else if (type == "light") {
		return Config::ThemeType::light;
	} else if (type == "device") {
		return Config::ThemeType::device;
	} else {
		return std::nullopt;
	}
}

tl::expected<Config, std::string> Config::load(const std::filesystem::path &path) {
	std::stringstream str;
	std::ifstream stream{path};
	stream >> str.rdbuf();

	Config result;

	misc::INIReader reader{str.view()};
	while (true) {
		auto next = reader.next();
		if (!next.has_value()) {
			if (next.error() == misc::INIReader::Error::eof) {
				break;
			}
			return tl::unexpected(fmt::format("at {}: {}", reader.cursor, misc::INIReader::error_msg(next.error())));
		}
		auto entry = next.value();

		if (reader.current_section.empty()) {
			if (entry.key == "window_width") {
				result.window_width = parse<int>(entry.value);
			} else if (entry.key == "window_height") {
				result.window_height = parse<int>(entry.value);
			} else if (entry.key == "window_maximized") {
				result.window_maximized = parse<bool>(entry.value);
			} else if (entry.key == "last_project_dir") {
				result.last_project_dir = entry.value;
			} else if (entry.key == "last_export_dir") {
				result.last_export_dir = entry.value;
			}
		} else if (reader.current_section == "recent_files") {
			int idx = parse<int>(entry.key);
			if (idx >= 0 && idx < int(result.recent_files.size())) {
				result.recent_files[idx] = entry.value;
			}
		} else if (reader.current_section == "preferences") {
			if (entry.key == "theme_type") {
				result.theme_type = theme_type_from_string(entry.value).value_or(result.theme_type);
			} else if (entry.key == "smooth_scrolling") {
				result.smooth_scrolling = parse<bool>(entry.value);
			} else if (entry.key == "channel_ghost_notes_default") {
				result.channel_ghost_notes_default = parse<bool>(entry.value);
			} else if (entry.key == "reset_playhead_on_pause") {
				result.reset_playhead_on_pause = parse<bool>(entry.value);
			}
		}
	}

	return result;
}

bool Config::save(const std::filesystem::path &path) const {
	std::error_code create_error;
	std::filesystem::create_directories(path.parent_path(), create_error);
	if (create_error) {
		return false;
	}

	std::ofstream stream{path};
	stream << "; seq config file\n";
	stream << "window_width=" << window_width << '\n';
	stream << "window_height=" << window_height << '\n';
	stream << "window_maximized=" << (window_maximized ? "true" : "false") << '\n';
	stream << "last_project_dir=" << misc::INIString{last_project_dir} << '\n';
	stream << "last_export_dir=" << misc::INIString{last_export_dir} << '\n';
	stream << '\n';
	if (!recent_files[0].empty()) {
		stream << "[recent_files]\n";
		for (std::size_t i = 0; i < recent_files.size(); ++i) {
			if (!recent_files[i].empty()) {
				stream << i << "=" << misc::INIStringQuoted{recent_files[i]} << '\n';
			}
		}
	}
	stream << "[preferences]\n";
	stream << "theme_type=" << theme_type_to_string(theme_type) << '\n';
	stream << "smooth_scrolling=" << (smooth_scrolling ? "true" : "false") << '\n';
	stream << "channel_ghost_notes_default=" << (channel_ghost_notes_default ? "true" : "false") << '\n';
	stream << "reset_playhead_on_pause=" << (reset_playhead_on_pause ? "true" : "false") << '\n';
	return stream.good();
}
} // namespace seq::editor
