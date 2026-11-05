#include <algorithm>
#include <cstddef>
#include <numeric>

#include <SDL3/SDL.h>
#include <SDL3_ttf/SDL_ttf.h>
#include <fmt/base.h>
#include <fmt/format.h>

#include "../editor.hpp"
#include "src/platform/platform.hpp"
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

static bool toolbar_button(ToolbarContext *ctx, ID id, ResID icon, std::string_view tooltip_text = "", bool enabled = true) {
	SDL_FRect bounds{
		ctx->bounds.x + ctx->x,
		ctx->bounds.y,
		ctx->bounds.h,
		ctx->bounds.h,
	};
	ctx->x += bounds.w;

	SDL_Color tint{255, 255, 255, 255};
	if (!enabled) {
		tint.a = 100;
	}

	ctx->ui->draw(DrawTexture{
		.texture = ctx->ui->inst->texture(icon),
		.dst_rect = bounds,
		.tint = tint,
	});

	bool triggered = button(ctx->ui, id, bounds, enabled);

	if (!tooltip_text.empty() && should_show_tooltip(*ctx->ui->state, id)) {
		tooltip(
			ctx->ui,
			bounds.x + bounds.w / 2,
			bounds.y + bounds.h + spacing_base,
			tooltip_text
		);
	}

	return triggered;
}

static bool toolbar_dropdown(ToolbarContext *ctx, ID id, bool enabled) {
	constexpr int icon_size = 16;
	SDL_FRect bounds{
		ctx->bounds.x + ctx->x,
		ctx->bounds.y,
		icon_size,
		ctx->bounds.h,
	};
	ctx->x += bounds.w;

	SDL_Color tint = ctx->ui->theme->fg;
	if (!enabled) {
		tint.a = 100;
	}

	ctx->ui->draw(DrawTexture{
		.texture = ctx->ui->inst->texture(ResID::icon_dropdown),
		.dst_rect = SDL_FRect{
			bounds.x,
			bounds.y + (bounds.h - icon_size) / 2,
			bounds.w,
			icon_size,
		},
		.tint = tint,
	});

	return button(ctx->ui, id, bounds, enabled);
}

static void toolbar_clock(ToolbarContext *ctx) {
	ctx->x += spacing_base;

	std::string time = ctx->ui->inst->playhead_time();
	SDL_Texture *texture = ctx->ui->inst->texture(ResID::icon_clock_digits);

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
			.texture = texture,
			.src_rect = src_rect,
			.dst_rect = dst_rect,
			.tint = ctx->ui->theme->fg,
		});

		ctx->x += dst_rect.w;
	}

	ctx->x += spacing_base;
}

static void toolbar_waveform(ToolbarContext *ctx) {
	ctx->x += spacing_base;

	float last_y = -1;
	for (SampleInt sample : ctx->ui->inst->waveform()) {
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
		ctx->ui->draw(DrawFilledRect{rect, ctx->ui->theme->fg});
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
			ctx->ui->theme->fg_faded,
		}
	);

	ctx->x += spacing_base;
}

static void recents_overlay(Context *ctx, SDL_FPoint pos) {
	const Config &config = ctx->prg->config();
	static const ID menu_id = UNIQUE_ID;

	static constexpr int width = 400;

	float y = pos.y;

	int index_col_width = 0;
	int filename_col_width = 0;
	int path_col_width = 0;

	auto format_index = [](std::size_t idx) {
		return fmt::format("{}", idx + 1);
	};

	for (std::size_t i = 0; i < config.recent_files.size(); ++i) {
		const std::string &path = config.recent_files[i];
		if (path.empty()) {
			continue;
		}

		std::string index = format_index(i);
		int index_width = 0;
		TTF_GetStringSize(ctx->prg->ui_font(), index.data(), index.size(), &index_width, nullptr);
		if (index_width > index_col_width) {
			index_col_width = index_width;
		}

		std::string_view filename = platform::last_path_segment(path);
		int filename_width = 0;
		TTF_GetStringSize(ctx->prg->ui_font(), filename.data(), filename.size(), &filename_width, nullptr);
		if (filename_width > filename_col_width) {
			filename_col_width = filename_width;
		}

		int path_width = 0;
		TTF_GetStringSize(ctx->prg->ui_font(), path.data(), path.size(), &path_width, nullptr);
		if (path_width > path_col_width) {
			path_col_width = path_width;
		}
	}

	bool hovering_any = false;
	int font_height = TTF_GetFontHeight(ctx->prg->ui_font());
	for (std::size_t i = 0; i < config.recent_files.size(); ++i) {
		const std::string &path = config.recent_files[i];
		if (path.empty()) {
			continue;
		}

		ID id = menu_id;
		id.discrim = i;

		SDL_FRect bounds{
			pos.x,
			y,
			float(index_col_width + filename_col_width + path_col_width + spacing_base * 4),
			button_size_normal,
		};
		hovering_any = hovering_any || hovering_rect(ctx->mouse_pos, bounds);

		ctx->draw(ctx->make_text(
			ctx->prg->ui_font(),
			format_index(i),
			SDL_Point{
				int(bounds.x + spacing_base),
				int(bounds.y + (bounds.h - float(font_height)) / 2),
			},
			ctx->theme->fg_faded
		));

		ctx->draw(ctx->make_text(
			ctx->prg->ui_font(),
			platform::last_path_segment(path),
			SDL_Point{
				int(bounds.x + spacing_base * 2 + float(index_col_width)),
				int(bounds.y + (bounds.h - float(font_height)) / 2),
			},
			ctx->theme->fg
		));

		ctx->draw(ctx->make_text(
			ctx->prg->ui_font(),
			path,
			SDL_Point{
				int(bounds.x + spacing_base * 3 + float(index_col_width) + float(filename_col_width)),
				int(bounds.y + (bounds.h - float(font_height)) / 2),
			},
			ctx->theme->fg_faded
		));

		ButtonPalette palette = ButtonPalette::transparent(*ctx->theme);
		palette.normal = ctx->theme->bg;

		bool pressed = button(ctx, id, bounds, true, palette);
		if (pressed) {
			ctx->inst->open_project(ctx->prg, path);
			ctx->state->modal_overlay = nullptr;
		}

		y += button_size_normal;
	}

	if (ctx->button_pressed(SDL_BUTTON_LEFT) && !hovering_any) {
		ctx->state->modal_overlay = nullptr;
	}
}

static void toolbar(ToolbarContext ctx) {
	bool new_pressed = toolbar_button(&ctx, UNIQUE_ID, ResID::icon_file_new, "New");
	if (new_pressed) {
		ctx.ui->prg->try_spawn_instance();
	}

	float open_x = ctx.x;
	bool open_pressed = toolbar_button(&ctx, UNIQUE_ID, ResID::icon_file_open, "Open...");
	if (open_pressed) {
		ctx.ui->inst->trigger_open();
	}

	if (!ctx.ui->prg->config().recent_files[0].empty()) {
		bool open_dropdown = toolbar_dropdown(&ctx, UNIQUE_ID, true);
		if (open_dropdown) {
			SDL_FPoint pos{open_x, ctx.bounds.y + ctx.bounds.h};
			ctx.ui->state->modal_overlay = [pos](Context *ctx) { recents_overlay(ctx, pos); };
		}
	}

	bool save_as = ctx.ui->key_held(SDL_SCANCODE_LSHIFT);
	ResID save_icon = save_as ? ResID::icon_file_save_as : ResID::icon_file_save;
	std::string_view save_text = save_as ? "Save As..." : "Save";
	bool save_pressed = toolbar_button(&ctx, UNIQUE_ID, save_icon, save_text, ctx.ui->inst->project().has_unsaved_changes() || save_as);
	if (save_pressed) {
		if (save_as) {
			ctx.ui->inst->trigger_save_as();
		} else {
			ctx.ui->inst->trigger_save();
		}
	}

	bool export_pressed = toolbar_button(&ctx, UNIQUE_ID, ResID::icon_file_export, "Export...");
	if (export_pressed) {
		ctx.ui->inst->trigger_export();
	}

	bool undo_pressed = toolbar_button(&ctx, UNIQUE_ID, ResID::icon_undo, "Undo", ctx.ui->inst->project().can_undo());
	if (undo_pressed) {
		ctx.ui->inst->project().undo();
	}

	bool redo_pressed = toolbar_button(&ctx, UNIQUE_ID, ResID::icon_redo, "Redo", ctx.ui->inst->project().can_redo());
	if (redo_pressed) {
		ctx.ui->inst->project().redo();
	}

	toolbar_separator(&ctx);

	ResID play_pause_icon = ctx.ui->inst->playing() ? ResID::icon_pause : ResID::icon_play;
	std::string_view play_pause_text = ctx.ui->inst->playing() ? "Pause" : "Play";
	bool play_pause_pressed = toolbar_button(&ctx, UNIQUE_ID, play_pause_icon, play_pause_text);
	if (play_pause_pressed) {
		if (ctx.ui->inst->playing()) {
			ctx.ui->inst->pause();
		} else {
			ctx.ui->inst->play();
		}
	}

	bool rewind_pressed = toolbar_button(&ctx, UNIQUE_ID, ResID::icon_rewind, "Rewind", ctx.ui->inst->playing() || ctx.ui->inst->playhead_fractional() != 0);
	if (rewind_pressed) {
		ctx.ui->inst->pause();
		ctx.ui->inst->seek(0);
	}

	toolbar_clock(&ctx);

	toolbar_waveform(&ctx);

	ctx.ui->draw(DrawFilledRect{
		ctx.bounds,
		ctx.ui->theme->bg,
	});
}

void toolbar(Context *ctx, SDL_FRect bounds) {
	toolbar(ToolbarContext{ctx, bounds});
}
} // namespace seq::editor::ui
