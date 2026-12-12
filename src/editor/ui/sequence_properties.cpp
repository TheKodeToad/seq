#include <cassert>
#include <string_view>
#include <utility>

#include <SDL3/SDL.h>

#include "../editor.hpp"
#include "sequence_properties.hpp"
#include "theme.hpp"
#include "ui.hpp"

namespace seq::editor::ui {
#define UNIQUE_ID UNIQUE_SEQ_EDITOR_UI_ID

void SequencePropertiesEditor::operator()(Context *ctx) {
	constexpr int dialog_width = 400;
	constexpr int dialog_height = 200;

	SDL_Rect dialog_bounds{_x, _y, dialog_width, dialog_height};
	SDL_Rect bounds = {
		dialog_bounds.x + spacing_medium,
		dialog_bounds.y + spacing_medium,
		dialog_bounds.w - spacing_medium * 2,
		dialog_bounds.h - spacing_medium * 2,
	};

	std::string_view done_text = "Done";
	int done_width = text_button_width(ctx, done_text);

	bool done_pressed = text_button(
		ctx,
		UNIQUE_ID,
		SDL_Rect{
			bounds.x + bounds.w - done_width,
			bounds.y + bounds.h - button_size_medium,
			done_width,
			button_size_medium,
		},
		done_text,
		true,
		ButtonPalette::transparent(*ctx->theme)
	);
	if (done_pressed) {
		ctx->state->modal_dialog = nullptr;
		return;
	}

	int y = 0;

	ctx->draw(ctx->make_text(
		ctx->ui_font_large,
		"Sequence Properties",
		SDL_Point{bounds.x, bounds.y + y},
		ctx->theme->fg
	));
	y += ctx->font_height(ctx->ui_font_large) + spacing_medium;

	const ProjectProperties &props = ctx->prg->active_project().props();

	ctx->draw(ctx->make_text(
		ctx->ui_font_normal,
		"Tempo:",
		SDL_Point{bounds.x, bounds.y + y},
		ctx->theme->fg
	));
	y += ctx->font_height(ctx->ui_font_large) + spacing_small;

	int tempo = slider(
		ctx,
		UNIQUE_ID,
		SDL_Rect{bounds.x, bounds.y + y, bounds.w, button_size_medium},
		props.tempo,
		1,
		960,
		60,
		" steps per minute"
	);
	if (tempo != props.tempo) {
		ProjectProperties new_props = props;
		new_props.tempo = tempo;
		ctx->prg->active_project().update_props(new_props);
	}
	y += button_size_medium + spacing_medium;

	ctx->draw(ctx->make_text(
		ctx->ui_font_normal,
		"Tuning:",
		SDL_Point{bounds.x, bounds.y + y},
		ctx->theme->fg
	));
	y += ctx->font_height(ctx->ui_font_large) + spacing_small;

	int tuning = slider(
		ctx,
		UNIQUE_ID,
		SDL_Rect{bounds.x, bounds.y + y, bounds.w, button_size_medium},
		props.tuning,
		300,
		500,
		5,
		"hz"
	);
	if (tuning != props.tuning) {
		ProjectProperties new_props = props;
		new_props.tuning = tuning;
		ctx->prg->active_project().update_props(new_props);
	}

	ctx->draw(DrawFilledRect{dialog_bounds, ctx->theme->bg});
}

bool SequencePropertiesEditor::buttons(Context *ctx, SDL_Point start) {

	return false;
}
}; // namespace seq::editor::ui
