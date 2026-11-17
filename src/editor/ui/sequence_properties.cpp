#include <SDL3/SDL.h>

#include "sequence_properties.hpp"
#include "theme.hpp"
#include "ui.hpp"

namespace seq::editor::ui {
#define UNIQUE_ID UNIQUE_SEQ_EDITOR_UI_ID

void sequence_properties(Context *ctx) {
	constexpr int dialog_width = 400;
	constexpr int dialog_height = 200;

	SDL_Rect dialog_bounds{
		(ctx->screen_bounds.w - dialog_width) / 2,
		(ctx->screen_bounds.h - dialog_height) / 2,
		dialog_width,
		dialog_height,
	};

	SDL_Rect bounds = {
		dialog_bounds.x + spacing_medium,
		dialog_bounds.y + spacing_medium,
		dialog_bounds.w - spacing_medium * 2,
		dialog_bounds.h - spacing_medium * 2,
	};

	ctx->draw(ctx->make_text(
		ctx->ui_font_large, 
		"Sequence Properties",
		SDL_Point{bounds.x + spacing_medium, bounds.y + spacing_medium},
		ctx->theme->fg
	));

	button(ctx, UNIQUE_ID, SDL_Rect{bounds.x, bounds.w});

	ctx->draw(DrawFilledRect{dialog_bounds, ctx->theme->bg});
}
}; // namespace seq::editor::ui
