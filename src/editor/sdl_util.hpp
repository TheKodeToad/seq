#pragma once

#include <cassert>
#include <memory>
#include <span>

#include <SDL3/SDL.h>
#include <SDL3_ttf/SDL_ttf.h>

namespace seq::editor {
class SDLDeleter {
public:
	void operator()(SDL_AudioStream *) const;
	void operator()(SDL_Renderer *) const;
	void operator()(SDL_Texture *) const;
	void operator()(SDL_Window *) const;
	void operator()(SDL_Cursor *) const;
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

template <typename T>
void SDL_ShowOpenFileDialog(
	T &&callback,
	SDL_Window *window,
	std::span<const SDL_DialogFileFilter> filters = {},
	const char *default_loc = nullptr,
	bool allow_many = false
) {
	auto wrapper_cb = [](void *userdata, const char *const *filelist, int filter) {
		std::unique_ptr<T> heap_cb{static_cast<T *>(userdata)};

		std::size_t files_count = 0;
		while (filelist[files_count] != nullptr) {
			++files_count;
		}
		std::span<const char *const> files{filelist, files_count};

		(*heap_cb)(files, filter);
	};

	auto heap_cb = new T{std::forward<T>(callback)};
	SDL_ShowOpenFileDialog(
		wrapper_cb,
		heap_cb,
		window,
		filters.data(),
		int(filters.size()),
		default_loc,
		allow_many
	);
}

template <typename T>
void SDL_ShowSaveFileDialog(
	T &&callback,
	SDL_Window *window,
	std::span<const SDL_DialogFileFilter> filters = {},
	const char *default_loc = nullptr
) {
	auto wrapper_cb = [](void *userdata, const char *const *filelist, int filter) {
		assert(filelist[0] == nullptr || filelist[1] == nullptr);
		std::unique_ptr<T> heap_cb{static_cast<T *>(userdata)};

		(*heap_cb)(filelist[0], filter);
	};

	auto heap_cb = new T{std::forward<T>(callback)};
	SDL_ShowSaveFileDialog(
		wrapper_cb,
		heap_cb,
		window,
		filters.data(),
		int(filters.size()),
		default_loc
	);
}

// hovering_rect returns true if the SDL_FPoint in inside the specified SDL_FRect - similar to SDL_PointInRectFloat except true is not returned if point.x == rect.x + rect.w or point.y == rect.y + rect.h.
bool hovering_rect(SDL_FPoint point, SDL_FRect rect);
} // namespace seq::editor
