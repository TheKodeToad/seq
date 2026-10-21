#include <fstream>
#include <sstream>
#include <string>

#include <fmt/format.h>

#include "config.hpp"
#include "src/misc/ini.hpp"

using namespace std::literals;

namespace seq::editor {
misc::Result<Config, std::string> Config::load(const std::filesystem::path &path) {
	std::stringstream str;
	std::ifstream stream{path};
	stream >> str.rdbuf();

	Config result{path};

	misc::INIReader reader{str.view()};
	while (true) {
		auto next = reader.next();
		if (!next.is_ok()) {
			if (next.error() == misc::INIReader::Error::eof) {
				break;
			}
			return misc::err(fmt::format("at {}: {}", reader.cursor, misc::INIReader::error_msg(next.error())));
		}
		auto entry = next.value();

		if (reader.current_section.empty()) {
			if (entry.key == "window_width"sv) {
				result.window_width = std::stoi(entry.value);
			} else if (entry.key == "window_height"sv) {
				result.window_height = std::stoi(entry.value);
			} else if (entry.key == "window_maximized"sv) {
				result.window_maximized = entry.value == "true";
			}
		}
	}

	return result;
}

bool Config::save(const std::filesystem::path &path) const {
	std::ofstream stream{path};
	stream << "window_width=" << window_width << '\n';
	stream << "window_height=" << window_height << '\n';
	stream << "window_maximized=" << (window_maximized ? "true" : "false");
	return true;
}
} // namespace seq::editor
