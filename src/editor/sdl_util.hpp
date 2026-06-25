#pragma once

#include <memory>
#include <span>

struct SDL_AudioStream;
struct SDL_Color;
struct SDL_FPoint;
struct SDL_FRect;
struct SDL_Renderer;
struct SDL_Texture;
struct SDL_Window;
struct SDL_IOStream;
struct TTF_Font;
struct TTF_Text;
struct TTF_TextEngine;

class SDLDeleter {
public:
	void operator()(SDL_AudioStream *) const;
	void operator()(SDL_Renderer *) const;
	void operator()(SDL_Texture *) const;
	void operator()(SDL_Window *) const;
	void operator()(TTF_Font *) const;
	void operator()(TTF_Text *) const;
	void operator()(TTF_TextEngine *) const;
};

template <typename T>
concept SDLDeletable = requires(T *v) {
	{ SDLDeleter{}(v) };
};

template <SDLDeletable T>
using UniqueSDLPtr = std::unique_ptr<T, SDLDeleter>;

// NOTE: what follows are a few useful overloads of SDL functions.
// That is why they are using SDL naming conventions.

bool SDL_SetRenderDrawColor(SDL_Renderer *renderer, SDL_Color color);
bool TTF_SetTextColor(TTF_Text *text, SDL_Color color);

SDL_IOStream *SDL_IOFromConstMem(std::span<const char> mem);

// hovering_rect returns true if the SDL_FPoint in inside the specified SDL_FRect - similar to SDL_PointInRectFloat except true is not returned if point.x == rect.x + rect.w or point.y == rect.y + rect.h.
bool hovering_rect(SDL_FPoint point, SDL_FRect rect);
