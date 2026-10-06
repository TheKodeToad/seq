#include <cstdint>
#include <charconv>
#include <optional>

#include <fmt/format.h>

#include "src/misc/ini.hpp"
#include "theme.hpp"

namespace seq::editor::ui {
static std::optional<SDL_Color> parse_color(std::string_view val) {
	if (!val.starts_with('#')) {
		return std::nullopt;
	}

	std::string_view digits = val.substr(1);
	if (digits.size() != 3 && digits.size() != 6) {
		return std::nullopt;
	}
			
	bool short_format = digits.size() == 3;
	int hex_value;
	auto parse_result = std::from_chars(digits.data(), digits.data() + digits.size(), hex_value, 16);
	if (parse_result.ec != std::errc{}) {
		return std::nullopt;
	}
	if (parse_result.ptr != digits.data() + digits.size()) {
		return std::nullopt;
	}
	
	if (short_format) {
		int r = (hex_value & 0xF00) >> 8;
		int g = (hex_value & 0x0F0) >> 4;
		int b = (hex_value & 0x00F) >> 0;
				
		return SDL_Color{
			std::uint8_t((r * 16) + r),
			std::uint8_t((g * 16) + g),
			std::uint8_t((b * 16) + b),
			255
		};
	} else {
		return SDL_Color{
			std::uint8_t((hex_value & 0xFF0000) >> 16),
			std::uint8_t((hex_value & 0x00FF00) >> 8),
			std::uint8_t((hex_value & 0x0000FF) >> 0),
			255
		};
	}
	
}
	
misc::Result<misc::Unit, std::string> Theme::parse(std::string_view content) {
	misc::INIReader reader{content};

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
			if (entry.key == "name") {
				name = entry.value;
			}
		} else if (reader.current_section == "colors") {
			auto color_result = parse_color(entry.value);
			if (!color_result.has_value()) {
				return misc::err(fmt::format("could not parse color for '{}'", entry.key));
			}
			
			auto color = color_result.value();

#define MAP_COLOR(x) if (entry.key == #x) x = color
			MAP_COLOR(bg);
			MAP_COLOR(bg_alt);
			MAP_COLOR(fg);
			MAP_COLOR(fg_faded);
			MAP_COLOR(button_hover);
			MAP_COLOR(button_pressed);
			MAP_COLOR(button_disabled);
			MAP_COLOR(danger);
			MAP_COLOR(danger_hover);
			MAP_COLOR(danger_pressed);
			MAP_COLOR(danger_disabled);
			MAP_COLOR(playhead);
			MAP_COLOR(piano_key);
			MAP_COLOR(piano_key_hover);
			MAP_COLOR(piano_key_sharp);
			MAP_COLOR(piano_key_sharp_hover);
			MAP_COLOR(piano_roll_bg);
			MAP_COLOR(piano_roll_grid);
#undef MAP_COLOR
		}
	}

	return misc::Unit{};
}
} // namespace seq::editor::ui
