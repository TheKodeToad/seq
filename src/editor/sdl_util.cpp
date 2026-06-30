#include <SDL3/SDL.h>
#include <SDL3/SDL_audio.h>
#include <SDL3_ttf/SDL_ttf.h>

#include "sdl_util.hpp"

bool SDL_SetRenderDrawColor(SDL_Renderer *renderer, SDL_Color color) {
	return SDL_SetRenderDrawColor(renderer, color.r, color.g, color.b, color.a);
}

bool TTF_SetTextColor(TTF_Text *text, SDL_Color color) {
	return TTF_SetTextColor(text, color.r, color.g, color.b, color.a);
}

SDL_IOStream *SDL_IOFromConstMem(std::span<const char> mem) {
	return SDL_IOFromConstMem(mem.data(), mem.size());
}

bool hovering_rect(SDL_FPoint point, SDL_FRect rect) {
	return point.x >= rect.x
		&& point.y >= rect.y
		&& point.x < rect.x + rect.w
		&& point.y < rect.y + rect.h;
}
