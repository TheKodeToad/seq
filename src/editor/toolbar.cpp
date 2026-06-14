#include <SDL3/SDL.h>

#include "editor.hpp"
#include "toolbar.hpp"

struct ToolbarRenderCtx {
	EditorProgram &prg;
	EditorInstance &inst;
	SDL_FRect bounds;
	float x;
};

static bool toolbar_button(ToolbarRenderCtx &ctx, std::string_view icon) {
	SDL_FRect button_bounds{
		ctx.bounds.x + ctx.x,
		ctx.bounds.y,
		32,
		32,
	};
	bool hovered = SDL_PointInRectFloat(&ctx.inst.mouse_pos(), &button_bounds);

	if (hovered) {
		SDL_SetRenderDrawColor(ctx.inst.renderer(), ctx.prg.colors().bg_hover);
		SDL_RenderFillRect(ctx.inst.renderer(), &button_bounds);
	}

	SDL_Texture *texture = ctx.inst.texture(icon);
	SDL_FRect src{0, 0, float(texture->w), float(texture->h)};
	SDL_RenderTexture(ctx.inst.renderer(), texture, &src, &button_bounds);

	ctx.x += button_bounds.w;

	return hovered && ctx.inst.mouse_button_pressed(SDL_BUTTON_LEFT);
}

void toolbar(EditorProgram &prg, EditorInstance &inst, SDL_FRect bounds) {
	ToolbarRenderCtx ctx{
		.prg = prg,
		.inst = inst,
		.bounds = bounds,
		.x = 0,
	};

	SDL_SetRenderDrawColor(inst.renderer(), prg.colors().bg);
	SDL_RenderFillRect(inst.renderer(), &ctx.bounds);

	std::string_view icon = inst.playing() ? "pause.png" : "play.png";
	bool play_pause_pressed = toolbar_button(ctx, icon);
	if (play_pause_pressed) {
		if (inst.playing()) {
			inst.pause();
		} else {
			inst.play();	
		}
	}

	bool rewind_pressed = toolbar_button(ctx, "rewind.png");
	if (rewind_pressed) {
		inst.pause();
		inst.move_playhead(0);
	}
}
