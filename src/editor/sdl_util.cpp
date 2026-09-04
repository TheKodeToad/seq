#include <SDL3/SDL.h>
#include <SDL3/SDL_audio.h>
#include <SDL3_ttf/SDL_ttf.h>

#include "sdl_util.hpp"

namespace seq::editor {
void SDLDeleter::operator()(SDL_AudioStream *stream) const {
	SDL_DestroyAudioStream(stream);
}

void SDLDeleter::operator()(SDL_Window *window) const {
	SDL_DestroyWindow(window);
}

void SDLDeleter::operator()(SDL_Renderer *renderer) const {
	SDL_DestroyRenderer(renderer);
}

void SDLDeleter::operator()(SDL_Texture *texture) const {
	SDL_DestroyTexture(texture);
}

void SDLDeleter::operator()(SDL_Cursor *cursor) const {
	SDL_DestroyCursor(cursor);
}

void SDLDeleter::operator()(TTF_Font *font) const {
	TTF_CloseFont(font);
}

void SDLDeleter::operator()(TTF_Text *text) const {
	TTF_DestroyText(text);
}

void SDLDeleter::operator()(TTF_TextEngine *engine) const {
	// only the apppropriate function will do anything
	TTF_DestroyRendererTextEngine(engine);
	TTF_DestroySurfaceTextEngine(engine);
	TTF_DestroyGPUTextEngine(engine);
}

bool SDL_SetRenderDrawColor(SDL_Renderer *renderer, SDL_Color color) {
	return SDL_SetRenderDrawColor(renderer, color.r, color.g, color.b, color.a);
}

bool TTF_SetTextColor(TTF_Text *text, SDL_Color color) {
	return TTF_SetTextColor(text, color.r, color.g, color.b, color.a);
}

SDL_IOStream *SDL_IOFromConstMem(std::span<const char> mem) {
	return ::SDL_IOFromConstMem(mem.data(), mem.size());
}

bool hovering_rect(SDL_FPoint point, SDL_FRect rect) {
	return point.x >= rect.x
		&& point.y >= rect.y
		&& point.x < rect.x + rect.w
		&& point.y < rect.y + rect.h;
}
} // namespace seq::editor
