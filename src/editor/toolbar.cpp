#include <cmath>
#include <cstddef>

#include <SDL3/SDL.h>
#include <SDL3_ttf/SDL_ttf.h>

#include "editor.hpp"
#include "toolbar.hpp"

enum class ToolbarPhase {
	update,
	render,
	render_tooltips,
};

struct ToolbarContext {
	const EditorFrameContext *frame;
	ToolbarPhase phase;
	SDL_FRect bounds;
	float x = 0;
};

constexpr int toolbar_spacing_base = 4;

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

static bool toolbar_button(ToolbarContext *ctx, EditorRes icon, std::string_view tooltip = "", bool enabled = true) {
	SDL_FRect button_bounds = toolbar_button_bounds(ctx);
	bool hovered = hovering_rect(ctx->frame->mouse_pos, button_bounds);

	switch (ctx->phase) {
	case ToolbarPhase::update:
		return enabled && hovered && ctx->frame->button_pressed(SDL_BUTTON_LEFT);
	case ToolbarPhase::render: {
		if (enabled && hovered) {
			SDL_SetRenderDrawColor(ctx->frame->inst->renderer(), ctx->frame->prg->colors().bg_hover);
			SDL_RenderFillRect(ctx->frame->inst->renderer(), &button_bounds);
		}

		SDL_Texture *texture = ctx->frame->inst->texture(icon);

		if (!enabled) {
			SDL_SetTextureAlphaMod(texture, 100);
		}

		SDL_FRect src{0, 0, float(texture->w), float(texture->h)};
		SDL_RenderTexture(ctx->frame->inst->renderer(), texture, &src, &button_bounds);

		SDL_SetTextureAlphaMod(texture, 255);
		return false;
	}
	case ToolbarPhase::render_tooltips: {
		if (!hovered) {
			return false;
		}

		int font_height = TTF_GetFontHeight(ctx->frame->prg->ui_font());
		int text_width = 0;
		TTF_GetStringSize(ctx->frame->prg->ui_font(), tooltip.data(), tooltip.size(), &text_width, nullptr);

		int tooltip_width = text_width + toolbar_spacing_base * 2;
		SDL_FRect tooltip_bounds{
			button_bounds.x + (button_bounds.w - float(tooltip_width)) / 2,
			button_bounds.y + button_bounds.h + toolbar_spacing_base,
			float(tooltip_width),
			float(font_height + toolbar_spacing_base * 2)
		};
		tooltip_bounds.x = std::max(tooltip_bounds.x, ctx->bounds.x + toolbar_spacing_base);
		SDL_SetRenderDrawColor(ctx->frame->inst->renderer(), ctx->frame->prg->colors().bg_hover);
		SDL_RenderFillRect(ctx->frame->inst->renderer(), &tooltip_bounds);

		TTF_Text *text = TTF_CreateText(
			ctx->frame->inst->text_engine(),
			ctx->frame->prg->ui_font(),
			tooltip.data(),
			tooltip.size()
		);
		TTF_SetTextColor(text, ctx->frame->prg->colors().fg);
		AT_SCOPE_END([&] { TTF_DestroyText(text); });
		TTF_DrawRendererText(text, tooltip_bounds.x + toolbar_spacing_base, tooltip_bounds.y + toolbar_spacing_base);

		return false;
	}
	}
}

static void toolbar_channel(ToolbarContext *ctx, std::size_t idx) {
	SDL_FRect button_bounds = toolbar_button_bounds(ctx);

	bool hovered = hovering_rect(ctx->frame->mouse_pos, button_bounds);

	switch (ctx->phase) {
	case ToolbarPhase::update:
		if (hovered) {
			if (ctx->frame->button_pressed(SDL_BUTTON_LEFT)) {
				ctx->frame->inst->project.set_active_channel(idx);
			} else if (ctx->frame->button_pressed(SDL_BUTTON_RIGHT)) {
				ctx->frame->inst->project.delete_channel(idx);
			}
		}
		break;
	case ToolbarPhase::render: {
		constexpr int spacing = 4;
		SDL_FRect rendered_button_bounds{
			.x = button_bounds.x + spacing,
			.y = button_bounds.y + spacing,
			.w = button_bounds.w - spacing * 2,
			.h = button_bounds.h - spacing * 2,
		};

		if (hovered) {
			SDL_SetRenderDrawColor(ctx->frame->inst->renderer(), ctx->frame->prg->colors().bg_hover);
			SDL_RenderFillRect(ctx->frame->inst->renderer(), &rendered_button_bounds);
		}

		if (ctx->frame->inst->project.active_channel_index() == idx) {
			SDL_SetRenderDrawColor(ctx->frame->inst->renderer(), ctx->frame->prg->colors().fg_faded);
			SDL_RenderRect(ctx->frame->inst->renderer(), &rendered_button_bounds);
		}
		break;
	}
	case ToolbarPhase::render_tooltips:
		break;
	}
}

static void toolbar_clock(ToolbarContext *ctx) {
	ctx->x += toolbar_spacing_base;

	std::string time = ctx->frame->inst->playhead_time();
	SDL_Texture *texture = ctx->frame->inst->texture(EditorRes::icon_clock_digits);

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

		if (ctx->phase == ToolbarPhase::render) {
			SDL_RenderTexture(ctx->frame->inst->renderer(), texture, &src_rect, &dst_rect);
		}

		ctx->x += dst_rect.w;
	}

	ctx->x += toolbar_spacing_base;
}

static void toolbar_separator(ToolbarContext *ctx) {
	ctx->x += toolbar_spacing_base;

	if (ctx->phase == ToolbarPhase::render) {
		SDL_SetRenderDrawColor(ctx->frame->inst->renderer(), ctx->frame->prg->colors().fg_faded);
		SDL_RenderLine(
			ctx->frame->inst->renderer(),
			ctx->bounds.x + ctx->x,
			ctx->bounds.y + toolbar_spacing_base,
			ctx->bounds.x + ctx->x,
			ctx->bounds.h - toolbar_spacing_base
		);
	}

	ctx->x += toolbar_spacing_base;
}

static void toolbar(ToolbarContext ctx) {
	if (ctx.phase == ToolbarPhase::render) {
		SDL_SetRenderDrawColor(ctx.frame->inst->renderer(), ctx.frame->prg->colors().bg);
		SDL_RenderFillRect(ctx.frame->inst->renderer(), &ctx.bounds);
	}

	bool new_pressed = toolbar_button(&ctx, EditorRes::icon_file_new, "New");
	if (new_pressed) {
		ctx.frame->prg->spawn_instance();
	}

	bool open_pressed = toolbar_button(&ctx, EditorRes::icon_file_open, "Open...");
	if (open_pressed) {
		ctx.frame->inst->trigger_open();
	}

	bool save_as = ctx.frame->held_keys[SDL_SCANCODE_LSHIFT];
	EditorRes save_icon = save_as ? EditorRes::icon_file_save_as : EditorRes::icon_file_save;
	std::string_view save_text = save_as ? "Save As..." : "Save";
	bool save_pressed = toolbar_button(&ctx, save_icon, save_text, ctx.frame->inst->project.has_unsaved_changes() || save_as);
	if (save_pressed) {
		if (save_as) {
			ctx.frame->inst->trigger_save_as();
		} else {
			ctx.frame->inst->trigger_save();
		}
	}

	bool undo_pressed = toolbar_button(&ctx, EditorRes::icon_undo, "Undo", ctx.frame->inst->project.can_undo());
	if (undo_pressed) {
		ctx.frame->inst->project.undo();
	}

	bool redo_pressed = toolbar_button(&ctx, EditorRes::icon_redo, "Redo", ctx.frame->inst->project.can_redo());
	if (redo_pressed) {
		ctx.frame->inst->project.redo();
	}

	toolbar_separator(&ctx);

	EditorRes play_pause_icon = ctx.frame->inst->playing() ? EditorRes::icon_pause : EditorRes::icon_play;
	std::string_view play_pause_text = ctx.frame->inst->playing() ? "Pause" : "Play";
	bool play_pause_pressed = toolbar_button(&ctx, play_pause_icon, play_pause_text);
	if (play_pause_pressed) {
		if (ctx.frame->inst->playing()) {
			ctx.frame->inst->pause();
		} else {
			ctx.frame->inst->play();
		}
	}

	bool rewind_pressed = toolbar_button(&ctx, EditorRes::icon_rewind, "Rewind", ctx.frame->inst->playing() || ctx.frame->inst->playhead_fractional() != 0);
	if (rewind_pressed) {
		ctx.frame->inst->pause();
		ctx.frame->inst->seek(0);
	}

	toolbar_clock(&ctx);

	toolbar_separator(&ctx);

	for (std::size_t i = 0; i < ctx.frame->inst->project.channels().size(); ++i) {
		toolbar_channel(&ctx, i);
	}

	bool add_channel_pressed = toolbar_button(&ctx, EditorRes::icon_add, "Add Channel");
	if (add_channel_pressed) {
		ctx.frame->inst->project.create_channel();
		ctx.frame->inst->project.set_active_channel(ctx.frame->inst->project.channels().size() - 1);
	}
}

void update_toolbar(const EditorFrameContext &ctx, SDL_FRect bounds) {
	toolbar(ToolbarContext{&ctx, ToolbarPhase::update, bounds});
}

void render_toolbar(const EditorFrameContext &ctx, SDL_FRect bounds) {
	toolbar(ToolbarContext{&ctx, ToolbarPhase::render, bounds});
}

void render_toolbar_tooltips(const EditorFrameContext &ctx, SDL_FRect bounds) {
	toolbar(ToolbarContext{&ctx, ToolbarPhase::render_tooltips, bounds});
}
