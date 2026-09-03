#include <SDL3/SDL.h>

#include "side_pane.hpp"
#include "../editor.hpp"

namespace seq::editor::ui {
void SidePane::show(Context *ctx, SDL_FRect bounds) const {
	constexpr int spacing = 8;

	ctx->draw(DrawText{
		.engine = ctx->inst()->text_engine(),
		.font = ctx->prg()->ui_font_l(),
		.text = "Channel",
		.pos = SDL_Point{int(bounds.x + spacing), int(bounds.y + spacing)},
		.color = ctx->prg()->theme().fg
	});

	ctx->draw(DrawFilledRect{
		.rect = bounds,
		.color = ctx->prg()->theme().bg,
	});
}
} // namespace seq::editor::ui
