#pragma once

#include <string>
#include <string_view>

#include <SDL3/SDL_pixels.h>
#include <tl/expected.hpp>

#include "src/core/sequence.hpp"

namespace seq::editor::ui {
struct Theme {
	std::string name;

	SDL_Color bg{};
	SDL_Color bg_alt{};
	SDL_Color fg{};
	SDL_Color fg_faded{};
	SDL_Color button_hover{};
	SDL_Color button_pressed{};
	SDL_Color button_disabled{};
	SDL_Color danger{};
	SDL_Color danger_hover{};
	SDL_Color danger_pressed{};
	SDL_Color danger_disabled{};
	SDL_Color tooltip{};
	SDL_Color tooltip_fg{};
	SDL_Color tooltip_outline{};
	SDL_Color playhead{};
	SDL_Color playhead_line{};
	SDL_Color piano_key{};
	SDL_Color piano_key_hover{};
	SDL_Color piano_key_sharp{};
	SDL_Color piano_key_sharp_hover{};
	SDL_Color piano_roll_note_red{};
	SDL_Color piano_roll_note_orange{};
	SDL_Color piano_roll_note_yellow{};
	SDL_Color piano_roll_note_green{};
	SDL_Color piano_roll_note_blue{};
	SDL_Color piano_roll_note_purple{};
	SDL_Color piano_roll_note_pink{};
	SDL_Color piano_roll_note_brown{};
	SDL_Color piano_roll_note_gray{};
	SDL_Color piano_roll_note_fg{};
	SDL_Color piano_roll_bg{};
	SDL_Color piano_roll_grid{};
	SDL_Color piano_roll_header{};
	SDL_Color piano_roll_resize_grip{};
	SDL_Color selection{};

	tl::expected<void, std::string> parse(std::string_view content);
	
	SDL_Color piano_roll_note(ChannelColor color) const;
};
} // namespace seq::editor::ui
