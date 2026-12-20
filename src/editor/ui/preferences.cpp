#include <SDL3/SDL.h>

#include "../editor.hpp"
#include "preferences.hpp"
#include "theme.hpp"
#include "ui.hpp"

namespace seq::editor::ui {
#define UNIQUE_ID UNIQUE_SEQ_EDITOR_UI_ID

static void theme_buttons(Context *ctx, int x, int y) {
	const auto &conf = ctx->prg->config();

	// FIXME: copypasta
	
	SDL_Rect dark_mode_bounds{
		x,
		y,
		button_size_large,
		button_size_large,
	};
	x += button_size_large + spacing_small;

	if (conf.theme_type == Config::ThemeType::dark) {
		ctx->draw(DrawStrokedRect{
			.rect = dark_mode_bounds,
			.color = ctx->theme->fg_faded,
		});
	}

	static Program::TextureRef icon_theme_dark{"editor/icon_theme_dark.png"};
	ctx->draw(DrawTexture{
		.texture = icon_theme_dark.get(ctx->prg),
		.dst_rect = dark_mode_bounds,
	});

	ID dark_mode_id = UNIQUE_ID;
	bool dark_mode_pressed = button(ctx, dark_mode_id, dark_mode_bounds);
	if (dark_mode_pressed) {
		ctx->prg->update_config().theme_type = Config::ThemeType::dark;
	}
	if (should_show_tooltip(*ctx->state, dark_mode_id)) {
		tooltip(
			ctx,
			dark_mode_bounds.x + dark_mode_bounds.w / 2,
			dark_mode_bounds.y + dark_mode_bounds.h + spacing_small,
			"Dark Mode"
		);
	}

	SDL_Rect light_mode_bounds{
		x,
		y,
		button_size_large,
		button_size_large,
	};
	x += button_size_large + spacing_small;

	if (conf.theme_type == Config::ThemeType::light) {
		ctx->draw(DrawStrokedRect{
			.rect = light_mode_bounds,
			.color = ctx->theme->fg_faded,
		});
	}

	static Program::TextureRef icon_theme_light{"editor/icon_theme_light.png"};
	ctx->draw(DrawTexture{
		.texture = icon_theme_light.get(ctx->prg),
		.dst_rect = light_mode_bounds,
	});

	ID light_mode_id = UNIQUE_ID;
	bool light_mode_pressed = button(ctx, light_mode_id, light_mode_bounds);
	if (light_mode_pressed) {
		ctx->prg->update_config().theme_type = Config::ThemeType::light;
	}
	if (should_show_tooltip(*ctx->state, light_mode_id)) {
		tooltip(
			ctx,
			light_mode_bounds.x + light_mode_bounds.w / 2,
			light_mode_bounds.y + light_mode_bounds.h + spacing_small,
			"Light Mode"
		);
	}

	SDL_Rect device_mode_bounds{
		x,
		y,
		button_size_large,
		button_size_large,
	};
	x += button_size_large + spacing_small;

	if (conf.theme_type == Config::ThemeType::device) {
		ctx->draw(DrawStrokedRect{
			.rect = device_mode_bounds,
			.color = ctx->theme->fg_faded,
		});
	}

	static Program::TextureRef icon_theme_follow_device{"editor/icon_theme_follow_device.png"};
	ctx->draw(DrawTexture{
		.texture = icon_theme_follow_device.get(ctx->prg),
		.dst_rect = device_mode_bounds,
	});

	ID device_mode_id = UNIQUE_ID;
	bool device_mode_pressed = button(ctx, device_mode_id, device_mode_bounds);
	if (device_mode_pressed) {
		ctx->prg->update_config().theme_type = Config::ThemeType::device;
	}
	if (should_show_tooltip(*ctx->state, device_mode_id)) {
		tooltip(
			ctx,
			device_mode_bounds.x + device_mode_bounds.w / 2,
			device_mode_bounds.y + device_mode_bounds.h + spacing_small,
			"Follow System Appearance"
		);
	}
}

void Preferences::operator()(Context *ctx) const {
	constexpr int dialog_width = 350;
	constexpr int dialog_height = 200;

	SDL_Rect dialog_bounds{
		_x,
		_y,
		dialog_width,
		dialog_height,
	};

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
		"Preferences",
		SDL_Point{bounds.x, bounds.y + y},
		ctx->theme->fg
	));
	y += ctx->font_height(ctx->ui_font_large) + spacing_medium;

	const auto &conf = ctx->prg->config();

	theme_buttons(ctx, bounds.x, bounds.y + y);

	y += button_size_large + spacing_medium;

	bool smooth_scrolling = checkbox(
		ctx,
		UNIQUE_ID,
		bounds.x,
		bounds.y + y,
		conf.smooth_scrolling,
		"Animate while scrolling"
	);
	if (smooth_scrolling != conf.smooth_scrolling) {
		ctx->prg->update_config().smooth_scrolling = smooth_scrolling;
	}
	y += button_size_small + spacing_medium;

	bool channel_ghost_default = checkbox(
		ctx,
		UNIQUE_ID,
		bounds.x,
		bounds.y + y,
		conf.channel_ghost_notes_default,
		"Show translucent notes for all channels by default"
	);
	if (channel_ghost_default != conf.channel_ghost_notes_default) {
		ctx->prg->update_config().channel_ghost_notes_default = channel_ghost_default;
	}
	y += button_size_small + spacing_medium;

	bool reset_playhead_on_pause = checkbox(
		ctx,
		UNIQUE_ID,
		bounds.x,
		bounds.y + y,
		conf.reset_playhead_on_pause,
		"Reset playhead to its last position when pausing"
	);
	if (reset_playhead_on_pause != conf.reset_playhead_on_pause) {
		ctx->prg->update_config().reset_playhead_on_pause = reset_playhead_on_pause;
	}
	y += button_size_small + spacing_medium;

	ctx->draw(DrawFilledRect{dialog_bounds, ctx->theme->bg});
}
} // namespace seq::editor::ui
