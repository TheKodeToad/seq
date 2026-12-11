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

	if (buttons(ctx, SDL_Point{bounds.x + bounds.w, bounds.y + bounds.h})) {
		// FIXME: we need to return right away since this is deleted
		// probably need a way to queue a modal
		ctx->state->modal_dialog = nullptr;
		return;
	}

	if (!_loaded) {
		load(ctx);
	}

	int y = 0;

	ctx->draw(ctx->make_text(
		ctx->ui_font_large,
		"Sequence Properties",
		SDL_Point{bounds.x, bounds.y + y},
		ctx->theme->fg
	));
	y += ctx->font_height(ctx->ui_font_large) + spacing_medium;

	ctx->draw(ctx->make_text(
		ctx->ui_font_normal,
		"Tempo:",
		SDL_Point{bounds.x, bounds.y + y},
		ctx->theme->fg
	));
	y += ctx->font_height(ctx->ui_font_large) + spacing_small;

	_tempo = slider(
		ctx,
		UNIQUE_ID,
		SDL_Rect{bounds.x, bounds.y + y, bounds.w, button_size_medium},
		_tempo,
		1,
		960,
		60,
		" steps per minute"
	);
	y += button_size_medium + spacing_medium;

	ctx->draw(ctx->make_text(
		ctx->ui_font_normal,
		"Tuning:",
		SDL_Point{bounds.x, bounds.y + y},
		ctx->theme->fg
	));
	y += ctx->font_height(ctx->ui_font_large) + spacing_small;

	_tuning = slider(
		ctx,
		UNIQUE_ID,
		SDL_Rect{bounds.x, bounds.y + y, bounds.w, button_size_medium},
		_tuning,
		300,
		500,
		5,
		"hz"
	);

	ctx->draw(DrawFilledRect{dialog_bounds, ctx->theme->bg});
}

void SequencePropertiesEditor::load(Context *ctx) {
	assert(!_loaded);
	_loaded = true;
	const auto &props = ctx->prg->active_project().props();
	_tempo = props.tempo;
	_tuning = props.tuning;
}

void SequencePropertiesEditor::save(Context *ctx) const {
	ProjectProperties new_props = ctx->prg->active_project().props();
	new_props.tempo = _tempo;
	new_props.tuning = _tuning;
	ctx->prg->active_project().update_props(std::move(new_props));
}

bool SequencePropertiesEditor::buttons(Context *ctx, SDL_Point start) {
	int x = start.x;

	std::string_view done_text = "Done";
	int done_width = text_button_width(ctx, done_text);
	x -= done_width;

	bool done_pressed = text_button(
		ctx,
		UNIQUE_ID,
		SDL_Rect{
			x,
			start.y - button_size_medium,
			done_width,
			button_size_medium,
		},
		done_text,
		true,
		ButtonPalette::transparent(*ctx->theme)
	);
	if (done_pressed) {
		save(ctx);
		return true;
	}

	std::string_view cancel_text = "Cancel";
	int cancel_width = text_button_width(ctx, cancel_text);
	x -= cancel_width + spacing_medium;

	bool cancel_pressed = text_button(
		ctx,
		UNIQUE_ID,
		SDL_Rect{
			x,
			start.y - button_size_medium,
			cancel_width,
			button_size_medium,
		},
		cancel_text,
		true,
		ButtonPalette::transparent(*ctx->theme)
	);
	if (cancel_pressed) {
		return true;
	}

	return false;
}
}; // namespace seq::editor::ui
