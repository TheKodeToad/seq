#include "../editor.hpp"
#include "message_box.hpp"
#include "theme.hpp"
#include "ui.hpp"

namespace seq::editor::ui {
#define UNIQUE_ID UNIQUE_SEQ_EDITOR_UI_ID

std::size_t message_box(Context *ctx, ID id, SDL_FRect bounds, std::string title, std::string description, std::vector<std::string> buttons, EditorRes icon) {
	static constexpr int icon_size = 48;

	SDL_Texture *icon_texture = ctx->inst()->texture(icon);
	ctx->draw(DrawTexture{
		.texture = icon_texture,
		.dst_rect = {spacing_base * 2 + bounds.x, bounds.y + (bounds.h - icon_size) / 2, icon_size, icon_size},
	});

	int x_offset = spacing_base * 2 + icon_size + spacing_base * 2;

	int ui_font_l_height = TTF_GetFontHeight(ctx->prg()->ui_font_l());

	ctx->draw(DrawText{
		.engine = ctx->inst()->text_engine(),
		.font = ctx->prg()->ui_font_l(),
		.text = title,
		.pos = SDL_Point{int(bounds.x) + x_offset, int(bounds.y + spacing_base * 2)},
		.color = ctx->theme().fg,
	});

	ctx->draw(DrawText{
		.engine = ctx->inst()->text_engine(),
		.font = ctx->prg()->ui_font(),
		.text = description,
		.pos = SDL_Point{int(bounds.x) + x_offset, int(bounds.y + spacing_base * 2 + ui_font_l_height)},
		.color = ctx->theme().fg,
	});

	constexpr int button_width = 100;
	float button_x = bounds.x + bounds.w - button_width;

	std::size_t selected_button = 0;
	for (std::size_t i = buttons.size(); i-- > 0;) {
		std::string &label = buttons[i];

		SDL_FRect button_bounds{
			button_x,
			bounds.y + bounds.h - button_size_normal,
			button_width,
			button_size_normal,
		};

		ID button_id = id;
		button_id.discrim = i;

		bool selected = text_button(
			ctx,
			button_id,
			button_bounds,
			std::move(label),
			true,
			ButtonPalette::transparent(ctx->theme())
		);
		if (selected && selected_button == 0) {
			selected_button = i + 1;
		}

		button_x -= button_width;
	}

	ctx->draw(DrawFilledRect{
		.rect = bounds,
		.color = ctx->theme().bg,
	});

	return selected_button;
}
} // namespace seq::editor::ui
