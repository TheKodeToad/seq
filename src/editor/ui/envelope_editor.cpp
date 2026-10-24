#include <algorithm>

#include <SDL3/SDL.h>

#include "envelope_editor.hpp"
#include "src/core/sound.hpp"
#include "theme.hpp"
#include "ui.hpp"

namespace seq::editor::ui {
#define UNIQUE_ID UNIQUE_SEQ_EDITOR_UI_ID

void EnvelopeEditor::show(Context *ctx, ID id, SDL_FRect bounds, Envelope *envelope) {
	constexpr int scale = 20;

	SDL_FRect padded_bounds{
		bounds.x + spacing_base,
		bounds.y + spacing_base,
		bounds.w - spacing_base * 2,
		bounds.h - spacing_base * 2
	};

	for (std::size_t i = 0; i < envelope->values.size(); ++i) {
		std::uint8_t &value = envelope->values[i];

		SDL_FRect column_bounds{
			padded_bounds.x + float(i * scale),
			padded_bounds.y,
			scale,
			padded_bounds.h
		};

		ID column_id = id;
		column_id.discrim = i;
		clickable(ctx, column_id, column_bounds);

		if (ctx->state->active == column_id) {
			ctx->set_cursor(SDL_SYSTEM_CURSOR_NS_RESIZE);

			auto new_value = int((column_bounds.y + column_bounds.h - ctx->mouse_pos.y) * 100 / column_bounds.h);
			new_value = std::clamp(new_value, 0, 100);
			value = std::uint8_t(new_value);
		} else if (ctx->state->hovered == column_id) {
			ctx->set_cursor(SDL_SYSTEM_CURSOR_POINTER);
		}

		float filled_height = padded_bounds.h * (float(value) / 100.0F);
		SDL_FRect filled_bounds{
			column_bounds.x,
			column_bounds.y + column_bounds.h - filled_height,
			column_bounds.w,
			filled_height,
		};

		SDL_Color fill_color = ctx->state->hovered == column_id || ctx->state->active == column_id
			? ctx->theme->button_pressed
			: ctx->theme->button_hover;
		ctx->draw(DrawFilledRect{
			.rect = filled_bounds,
			.color = fill_color,
		});
	}

	ctx->draw(DrawFilledRect{
		.rect = bounds,
		.color = ctx->theme->button_disabled,
	});
}
}; // namespace seq::editor::ui
