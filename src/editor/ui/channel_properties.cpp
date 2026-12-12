#include <SDL3/SDL.h>

#include "../editor.hpp"
#include "../project.hpp"
#include "channel_properties.hpp"
#include "theme.hpp"
#include "ui.hpp"

namespace seq::editor::ui {
#define UNIQUE_ID UNIQUE_SEQ_EDITOR_UI_ID

void ChannelPropertiesEditor::operator()(Context *ctx) {
	Project &project = ctx->prg->active_project();
	if (_channel_idx >= project.channels().size()) {
		return;
	}
	ProjectChannel &channel = project.channels()[_channel_idx];

	constexpr int dialog_width = 400;
	constexpr int dialog_height = 200;
	SDL_Rect dialog_bounds{_x, _y, dialog_width, dialog_height};

	SDL_Rect bounds{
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
		"Channel Properties",
		SDL_Point{bounds.x, bounds.y},
		ctx->theme->fg
	));
	y += ctx->font_height(ctx->ui_font_large) + spacing_medium;

	int color_x = 0;
	ID color_id_base = UNIQUE_ID;
	for (ChannelColor color : all_channel_colors) {
		ID color_id = color_id_base;
		color_id.discrim = std::size_t(color);

		SDL_Rect color_bounds{
			bounds.x + color_x,
			bounds.y + y,
			button_size_small,
			button_size_small,
		};
		if (color == channel.props().color) {
			ctx->draw(DrawTexture{
				.texture = ctx->prg->texture(ResID::icon_tick),
				.dst_rect = color_bounds,
			});
		}
		ctx->draw(DrawFilledRect{color_bounds, ctx->theme->piano_roll_note(color)});

		bool clicked = clickable(ctx, color_id, color_bounds);
		if (clicked) {
			ProjectChannelProperties new_props = channel.props();
			new_props.color = color;
			channel.update_props(&project, new_props);
		}
		if (ctx->state->hovered == color_id || ctx->state->active == color_id) {
			ctx->set_cursor(SDL_SYSTEM_CURSOR_POINTER);
		}

		color_x += button_size_small + spacing_small;
	}

	ctx->draw(DrawFilledRect{dialog_bounds, ctx->theme->bg});
}
} // namespace seq::editor::ui
