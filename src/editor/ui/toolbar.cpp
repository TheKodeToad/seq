#include <algorithm>
#include <cstddef>
#include <numeric>

#include <SDL3/SDL.h>
#include <SDL3_ttf/SDL_ttf.h>
#include <fmt/base.h>

#include "../editor.hpp"
#include "theme.hpp"
#include "toolbar.hpp"
#include "ui.hpp"

namespace seq::editor::ui {
#define UNIQUE_ID UNIQUE_SEQ_EDITOR_UI_ID

struct ToolbarContext {
	Context *ui;
	SDL_FRect bounds;
	float x = 0;
};

static SDL_FRect toolbar_button_bounds(ToolbarContext *ctx) {
	SDL_FRect button_bounds{
		ctx->bounds.x + ctx->x,
		ctx->bounds.y,
		ctx->bounds.h,
		ctx->bounds.h,
	};
	ctx->x += button_bounds.w;
	return button_bounds;
}

static bool toolbar_button(ToolbarContext *ctx, ID id, EditorRes icon, std::string_view tooltip = "", bool enabled = true) {
	SDL_FRect button_bounds = toolbar_button_bounds(ctx);
	SDL_Texture *icon_tex = ctx->ui->inst()->texture(icon);

	SDL_Color tint{255, 255, 255, 255};
	if (!enabled) {
		tint.a = 100;
	}

	ctx->ui->draw(DrawTexture{
		.texture = icon_tex,
		.dst_rect = SDL_FRect{button_bounds.x, button_bounds.y, float(icon_tex->w) * 2, float(icon_tex->h) * 2},
		.tint = tint,
	});

	bool triggered = button(ctx->ui, id, button_bounds, enabled);

	if (
		ctx->ui->state()->active == id
		|| (ctx->ui->state()->active == ID::null && ctx->ui->state()->hovered == id)
	) {
		int font_height = TTF_GetFontHeight(ctx->ui->prg()->ui_font());
		int text_width = 0;
		TTF_GetStringSize(ctx->ui->prg()->ui_font(), tooltip.data(), tooltip.size(), &text_width, nullptr);

		int tooltip_width = text_width + spacing_base * 2;
		SDL_FRect tooltip_bounds{
			button_bounds.x + (button_bounds.w - float(tooltip_width)) / 2,
			button_bounds.y + button_bounds.h + spacing_base,
			float(tooltip_width),
			float(font_height + spacing_base * 2)
		};
		tooltip_bounds.x = std::max(tooltip_bounds.x, ctx->bounds.x + spacing_base);

		ctx->ui->draw_on_top(DrawFilledRect{tooltip_bounds, ctx->ui->prg()->theme().button_hover});

		ctx->ui->draw_on_top(DrawText{
			ctx->ui->inst()->text_engine(),
			ctx->ui->prg()->ui_font(),
			std::string{tooltip},
			SDL_Point{int(tooltip_bounds.x + spacing_base), int(tooltip_bounds.y + spacing_base)},
			ctx->ui->prg()->theme().fg,
		});
	}

	return triggered;
}

static void toolbar_clock(ToolbarContext *ctx) {
	ctx->x += spacing_base;

	std::string time = ctx->ui->inst()->playhead_time();
	SDL_Texture *texture = ctx->ui->inst()->texture(EditorRes::icon_clock_digits);

	for (char ch : time) {
		int ch_idx;
		if (ch >= '0' && ch <= '9') {
			ch_idx = ch - '0';
		} else if (ch == ':') {
			ch_idx = 10;
		} else {
			continue;
		}

		SDL_FRect src_rect{float(ch_idx * texture->h), 0, float(texture->h), float(texture->h)};
		if (src_rect.x + src_rect.w > float(texture->w)) {
			// truncate if texture lacks enough data
			src_rect.w = float(texture->w) - src_rect.x;
		}

		SDL_FRect dst_rect{
			ctx->bounds.x + ctx->x,
			ctx->bounds.y + ctx->bounds.h / 2 - float(texture->h),
			src_rect.w * 2,
			src_rect.h * 2
		};

		ctx->ui->draw(DrawTexture{
			texture,
			src_rect,
			dst_rect,
		});

		ctx->x += dst_rect.w;
	}

	ctx->x += spacing_base;
}

static void toolbar_waveform(ToolbarContext *ctx) {
	ctx->x += spacing_base;

	float last_y = -1;
	for (SampleInt sample : ctx->ui->inst()->waveform()) {
		auto relative_y = float(sample) / float(std::numeric_limits<SampleInt>::max()) / 2.0F + 0.5F;
		float next_y = ctx->bounds.y + (relative_y * ctx->bounds.h);
		SDL_FRect rect{};
		rect.x = ctx->bounds.x + ctx->x;
		rect.w = 1;
		if (last_y == -1) {
			rect.y = next_y;
			rect.h = 1;
		} else if (last_y < next_y) {
			rect.y = last_y;
			rect.h = next_y - last_y + 1;
		} else {
			rect.y = next_y;
			rect.h = last_y - next_y + 1;
		}
		ctx->ui->draw(DrawFilledRect{rect, SDL_Color{255, 255, 255, 255}});
		last_y = next_y;

		++ctx->x;
	}

	ctx->x += spacing_base;
}

static void toolbar_separator(ToolbarContext *ctx) {
	ctx->x += spacing_base;

	ctx->ui->draw(
		DrawFilledRect{
			SDL_FRect{
				ctx->bounds.x + ctx->x,
				ctx->bounds.y + spacing_base,
				1,
				ctx->bounds.h - spacing_base * 2,
			},
			ctx->ui->prg()->theme().fg_faded,
		}
	);

	ctx->x += spacing_base;
}

static void toolbar(ToolbarContext ctx) {
	bool new_pressed = toolbar_button(&ctx, UNIQUE_ID, EditorRes::icon_file_new, "New");
	if (new_pressed) {
		ctx.ui->prg()->try_spawn_instance();
	}

	bool open_pressed = toolbar_button(&ctx, UNIQUE_ID, EditorRes::icon_file_open, "Open...");
	if (open_pressed) {
		ctx.ui->inst()->trigger_open(ctx.ui->prg());
	}

	bool save_as = ctx.ui->key_held(SDL_SCANCODE_LSHIFT);
	EditorRes save_icon = save_as ? EditorRes::icon_file_save_as : EditorRes::icon_file_save;
	std::string_view save_text = save_as ? "Save As..." : "Save";
	bool save_pressed = toolbar_button(&ctx, UNIQUE_ID, save_icon, save_text, ctx.ui->inst()->project().has_unsaved_changes() || save_as);
	if (save_pressed) {
		if (save_as) {
			ctx.ui->inst()->trigger_save_as();
		} else {
			ctx.ui->inst()->trigger_save();
		}
	}

	bool export_pressed = toolbar_button(&ctx, UNIQUE_ID, EditorRes::icon_file_export, "Export");
	if (export_pressed) {
		ctx.ui->inst()->trigger_export();
	}

	bool undo_pressed = toolbar_button(&ctx, UNIQUE_ID, EditorRes::icon_undo, "Undo", ctx.ui->inst()->project().can_undo());
	if (undo_pressed) {
		ctx.ui->inst()->project().undo();
	}

	bool redo_pressed = toolbar_button(&ctx, UNIQUE_ID, EditorRes::icon_redo, "Redo", ctx.ui->inst()->project().can_redo());
	if (redo_pressed) {
		ctx.ui->inst()->project().redo();
	}

	toolbar_separator(&ctx);

	EditorRes play_pause_icon = ctx.ui->inst()->playing() ? EditorRes::icon_pause : EditorRes::icon_play;
	std::string_view play_pause_text = ctx.ui->inst()->playing() ? "Pause" : "Play";
	bool play_pause_pressed = toolbar_button(&ctx, UNIQUE_ID, play_pause_icon, play_pause_text);
	if (play_pause_pressed) {
		if (ctx.ui->inst()->playing()) {
			ctx.ui->inst()->pause();
		} else {
			ctx.ui->inst()->play();
		}
	}

	bool rewind_pressed = toolbar_button(&ctx, UNIQUE_ID, EditorRes::icon_rewind, "Rewind", ctx.ui->inst()->playing() || ctx.ui->inst()->playhead_fractional() != 0);
	if (rewind_pressed) {
		ctx.ui->inst()->pause();
		ctx.ui->inst()->seek(0);
	}

	toolbar_clock(&ctx);

	toolbar_waveform(&ctx);

	ctx.ui->draw(DrawFilledRect{
		ctx.bounds,
		ctx.ui->prg()->theme().bg,
	});
}

void toolbar(Context *ctx, SDL_FRect bounds) {
	toolbar(ToolbarContext{ctx, bounds});
}
} // namespace seq::editor::ui
