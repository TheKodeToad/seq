#include <SDL3/SDL.h>

#include "sequence_properties.hpp"
#include "theme.hpp"
#include "ui.hpp"

namespace seq::editor::ui {
void sequence_properties(Context *ctx) {
	constexpr int dialog_width = 400;
	constexpr int dialog_height = 200;

	SDL_Rect dialog_bounds{
		(ctx->screen_bounds.w - dialog_width) / 2,
		(ctx->screen_bounds.h - dialog_height) / 2,
		dialog_width,
		dialog_height,
	};

	ctx->draw(ctx->make_text(
		ctx->ui_font_large, 
		"Sequence Properties",
		SDL_Point{dialog_bounds.x + spacing_medium, dialog_bounds.y + spacing_medium},
		ctx->theme->fg
	));

	ctx->draw(DrawFilledRect{dialog_bounds, ctx->theme->bg});
}
}; // namespace seq::editor::ui
