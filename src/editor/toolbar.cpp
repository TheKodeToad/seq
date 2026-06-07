#include <SDL3/SDL.h>

#include "editor.hpp"
#include "toolbar.hpp"

void Toolbar::render(EditorProgram &prg, EditorInstance &inst, SDL_FRect region) {
	SDL_SetRenderDrawColor(inst.renderer(), prg.colors().bg);
	SDL_RenderFillRect(inst.renderer(), &region);
}
