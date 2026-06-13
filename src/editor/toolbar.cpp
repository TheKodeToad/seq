#include <SDL3/SDL.h>

#include "editor.hpp"
#include "toolbar.hpp"

void Toolbar::render(EditorProgram &prg, EditorInstance &inst, SDL_FRect region) {
	SDL_SetRenderDrawColor(inst.renderer(), prg.colors().bg);
	SDL_RenderFillRect(inst.renderer(), &region);

	SDL_Texture *texture = inst.texture("play.png");
	SDL_FRect texture_rect{0, 0, float(texture->w), float(texture->h)};
	SDL_FRect target_rect{0, 0, 32, 32};
	SDL_RenderTexture(
		inst.renderer(),
		texture,
		&texture_rect,
		&target_rect
	);
}

