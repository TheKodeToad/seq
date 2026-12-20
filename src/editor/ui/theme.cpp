#include <cassert>
#include <charconv>
#include <cstdint>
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

	int hex_value = 0;
	auto parse_result = std::from_chars(digits.data(), digits.data() + digits.size(), hex_value, 16);
	if (parse_result.ec != std::errc{}) {
		return std::nullopt;
	}
	if (parse_result.ptr != digits.data() + digits.size()) {
		return std::nullopt;
	}

	switch (digits.size()) {
	case 3: {
		int r = (hex_value & 0xF00) >> 8;
		int g = (hex_value & 0x0F0) >> 4;
		int b = (hex_value & 0x00F) >> 0;

		return SDL_Color{
			std::uint8_t((r * 16) + r),
			std::uint8_t((g * 16) + g),
			std::uint8_t((b * 16) + b),
			255,
		};
	}
	case 4: {
		int r = (hex_value & 0xF000) >> 12;
		int g = (hex_value & 0x0F00) >> 8;
		int b = (hex_value & 0x00F0) >> 4;
		int a = (hex_value & 0x000F) >> 0;

		return SDL_Color{
			std::uint8_t((r * 16) + r),
			std::uint8_t((g * 16) + g),
			std::uint8_t((b * 16) + b),
			std::uint8_t((a * 16) + a),
		};
	}
	case 6: {
		return SDL_Color{
			std::uint8_t((hex_value & 0xFF0000) >> 16),
			std::uint8_t((hex_value & 0x00FF00) >> 8),
			std::uint8_t((hex_value & 0x0000FF) >> 0),
			255,
		};
	}
	case 8: {
		return SDL_Color{
			std::uint8_t((hex_value & 0xFF000000) >> 24),
			std::uint8_t((hex_value & 0x00FF0000) >> 16),
			std::uint8_t((hex_value & 0x0000FF00) >> 8),
			std::uint8_t((hex_value & 0x000000FF) >> 0),
		};
	}
	default:
		return std::nullopt;
	}
}

tl::expected<void, std::string> Theme::parse(std::string_view content) {
	misc::INIReader reader{content};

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
			if (entry.key == "name") {
				name = entry.value;
			}
		} else if (reader.current_section == "colors") {
			auto color_result = parse_color(entry.value);
			if (!color_result.has_value()) {
				return tl::unexpected(fmt::format("could not parse color for '{}'", entry.key));
			}

			auto color = color_result.value();

#define MAP_COLOR(x)         \
	if (entry.key == #x) \
	(x) = color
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
			MAP_COLOR(tooltip);
			MAP_COLOR(tooltip_fg);
			MAP_COLOR(tooltip_outline);
			MAP_COLOR(playhead);
			MAP_COLOR(playhead_line);
			MAP_COLOR(piano_key);
			MAP_COLOR(piano_key_hover);
			MAP_COLOR(piano_key_sharp);
			MAP_COLOR(piano_key_sharp_hover);
			MAP_COLOR(piano_roll_note_red);
			MAP_COLOR(piano_roll_note_orange);
			MAP_COLOR(piano_roll_note_yellow);
			MAP_COLOR(piano_roll_note_green);
			MAP_COLOR(piano_roll_note_blue);
			MAP_COLOR(piano_roll_note_purple);
			MAP_COLOR(piano_roll_note_pink);
			MAP_COLOR(piano_roll_note_brown);
			MAP_COLOR(piano_roll_note_gray);
			MAP_COLOR(piano_roll_note_fg);
			MAP_COLOR(piano_roll_bg);
			MAP_COLOR(piano_roll_grid);
			MAP_COLOR(piano_roll_header);
			MAP_COLOR(piano_roll_resize_grip);
			MAP_COLOR(selection);
#undef MAP_COLOR
		}
	}

	return {};
}

SDL_Color Theme::piano_roll_note(ChannelColor color) const {
	switch (color) {
	case ChannelColor::blue:
		return piano_roll_note_blue;
	case ChannelColor::red:
		return piano_roll_note_red;
	case ChannelColor::orange:
		return piano_roll_note_orange;
	case ChannelColor::yellow:
		return piano_roll_note_yellow;
	case ChannelColor::green:
		return piano_roll_note_green;
	case ChannelColor::purple:
		return piano_roll_note_purple;
	case ChannelColor::pink:
		return piano_roll_note_pink;
	case ChannelColor::brown:
		return piano_roll_note_brown;
	case ChannelColor::gray:
		return piano_roll_note_gray;
	}

	assert(false && "invalid ChannelColor encountered");
}
} // namespace seq::editor::ui
