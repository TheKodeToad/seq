#pragma once

#include <string>
#include <string_view>

#include <SDL3/SDL_pixels.h>

#include "src/misc/misc.hpp"
#include "src/misc/result.hpp"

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
	SDL_Color playhead{};
	SDL_Color piano_key{};
	SDL_Color piano_key_hover{};
	SDL_Color piano_key_sharp{};
	SDL_Color piano_key_sharp_hover{};
	SDL_Color piano_roll_bg{};
	SDL_Color piano_roll_grid{};
	SDL_Color piano_roll_header{};
	SDL_Color selection{};

	misc::Result<misc::Unit, std::string> parse(std::string_view content);
};
} // namespace seq::editor::ui
