#include <cmath>

#include <SDL3/SDL.h>

#include "../editor.hpp"
#include "tab_strip.hpp"
#include "theme.hpp"
#include "ui.hpp"

namespace seq::editor::ui {
#define UNIQUE_ID UNIQUE_SEQ_EDITOR_UI_ID

constexpr int tab_width = 180;
constexpr int tab_stride = tab_width - button_size_large / 2;
constexpr int tab_top_spacing = spacing_small;

void TabStrip::show(Context *ctx, SDL_Rect bounds) {
	if (SDL_PointInRect(&ctx->mouse_pos, &bounds)) {
		_target_scroll -= ctx->mouse_wheel_motion.y * tab_width / 4;
	}

	int active_tab_pos = int(ctx->prg->active_tab_index()) * tab_stride;

	if (_prev_active_tab != ctx->prg->active_tab_index()) {
		// scroll the new active into view if possible
		if (active_tab_pos < _target_scroll) {
			_target_scroll = active_tab_pos;
		} else if (active_tab_pos + tab_width > _target_scroll + bounds.w) {
			_target_scroll = active_tab_pos + tab_width - bounds.w;
		}
	}
	_prev_active_tab = ctx->prg->active_tab_index();

	int full_width = tab_stride * int(ctx->prg->tabs().size() - 1) + tab_width;
	_target_scroll = std::max(_target_scroll, 0);
	_target_scroll = std::min(_target_scroll, std::max(full_width - bounds.w, 0));

	_scroll_anim = ctx->prg->config().smooth_scrolling
		? step_anim(_scroll_anim, _target_scroll, ctx->delta_time)
		: _target_scroll;

	auto scroll = int(std::round(_scroll_anim));

	bool any_hovered = false;

	ID base_id = UNIQUE_ID;
	SDL_Rect active_tab_bounds{
		bounds.x + active_tab_pos - scroll,
		bounds.y + tab_top_spacing,
		tab_width,
		bounds.h - tab_top_spacing,
	};
	bool active_tab_hovered = SDL_PointInRect(&ctx->mouse_pos, &active_tab_bounds);
	if (active_tab_hovered) {
		any_hovered = true;
	}

	show_tab(ctx, base_id, &ctx->prg->active_tab(), active_tab_bounds, active_tab_hovered);

	for (std::size_t i = 0; i < ctx->prg->tabs().size(); ++i) {
		Tab &tab = ctx->prg->tabs()[i];
		if (&tab == &ctx->prg->active_tab()) {
			continue;
		}
		SDL_Rect tab_bounds{
			bounds.x + int(i * tab_stride) - scroll,
			bounds.y + tab_top_spacing,
			tab_width,
			bounds.h - tab_top_spacing,
		};
		ID close_button_id = base_id;
		close_button_id.discrim = i + 1;

		bool hovered = !any_hovered && SDL_PointInRect(&ctx->mouse_pos, &tab_bounds);
		if (hovered) {
			any_hovered = true;
		}

		bool clicked = show_tab(ctx, close_button_id, &tab, tab_bounds, hovered);
		if (clicked) {
			ctx->prg->set_active_tab(i);
		}
	}

	ctx->draw(DrawFilledRect{bounds, ctx->theme->button_disabled});
}

bool TabStrip::show_tab(Context *ctx, ID close_button_id, Tab *tab, SDL_Rect bounds, bool hovered) const {
	int inner_padding = button_size_large / 2 + spacing_small;

	int decor_x = bounds.x + inner_padding;

	if (tab->playing()) {
		constexpr int playing_icon_size = 12;
		SDL_Rect playing_icon_bounds{
			decor_x,
			bounds.y + (bounds.h - playing_icon_size) / 2,
			playing_icon_size,
			playing_icon_size,
		};

		static Program::TextureRef icon_tab_playing{"editor/icon_tab_playing.png"};
		ctx->draw(DrawTexture{
			.texture = icon_tab_playing.get(ctx->prg),
			.dst_rect = playing_icon_bounds,
			.tint = ctx->theme->fg,
		});

		decor_x += playing_icon_bounds.w + spacing_small;
	}

	SDL_Point text_pos{
		decor_x,
		bounds.y + (bounds.h - ctx->font_height(ctx->ui_font_normal)) / 2,
	};
	ctx->draw(ctx->make_text(
		ctx->ui_font_normal,
		tab->project().display_filename_without_extension(),
		text_pos,
		ctx->theme->fg
	));

	SDL_Rect close_button_bounds{
		bounds.x + bounds.w - inner_padding - button_size_small,
		bounds.y + (bounds.h - button_size_small) / 2,
		button_size_small,
		button_size_small,
	};

	bool close_pressed = clickable(ctx, close_button_id, close_button_bounds);
	if (close_pressed) {
		tab->request_close();
	}

	if (ctx->state->hovered == close_button_id) {
		ctx->set_cursor(SDL_SYSTEM_CURSOR_POINTER);
	}

	bool show_unsaved = tab->project().has_unsaved_changes() && ctx->state->hovered != close_button_id;
	static Program::TextureRef icon_tab_close_unsaved{"editor/icon_tab_close_unsaved.png"};
	static Program::TextureRef icon_tab_close{"editor/icon_tab_close.png"};
	SDL_Texture *close_icon = show_unsaved ? icon_tab_close_unsaved.get(ctx->prg) : icon_tab_close.get(ctx->prg);
	ctx->draw(DrawTexture{
		.texture = close_icon,
		.dst_rect = close_button_bounds,
		.tint = ctx->theme->fg,
	});

	SDL_Color fill_color{};
	if (tab == &ctx->prg->active_tab()) {
		fill_color = ctx->theme->bg;
	} else if (hovered) {
		fill_color = ctx->theme->button_hover;
	}

	if (fill_color.a != 0) {
		SDL_Rect left_bounds{
			bounds.x,
			bounds.y,
			button_size_large,
			bounds.h,
		};
		SDL_Rect right_bounds{
			bounds.x + bounds.w - button_size_large,
			bounds.y,
			button_size_large,
			bounds.h,
		};
		SDL_Rect mid_bounds{
			bounds.x + button_size_large,
			bounds.y,
			bounds.w - button_size_large * 2,
			bounds.h,
		};

		static Program::TextureRef icon_tab_left{"editor/icon_tab_left.png"};
		static Program::TextureRef icon_tab_right{"editor/icon_tab_right.png"};

		ctx->draw(DrawTexture{
			.texture = icon_tab_left.get(ctx->prg),
			.dst_rect = left_bounds,
			.tint = fill_color,
		});
		ctx->draw(DrawFilledRect{mid_bounds, fill_color});
		ctx->draw(DrawTexture{
			.texture = icon_tab_right.get(ctx->prg),
			.dst_rect = right_bounds,
			.tint = fill_color,
		});
	}

	if (hovered) {
		if (
			!SDL_PointInRect(&ctx->mouse_pos, &close_button_bounds)
			&& ctx->button_pressed(SDL_BUTTON_LEFT)
		) {
			return true;
		} else if (ctx->button_pressed(SDL_BUTTON_MIDDLE)) {
			tab->request_close();
		}
	}

	return false;
}
}; // namespace seq::editor::ui
