#include <stddef.h>

#include <SDL3/SDL.h>

#include "editor.hpp"
#include "toolbar.hpp"

struct ToolbarRenderCtx {
	EditorProgram *prg;
	EditorInstance *inst;
	SDL_FRect bounds;
	float x;
};

static SDL_FRect toolbar_button_bounds(ToolbarRenderCtx *ctx) {
	SDL_FRect button_bounds{
		ctx->bounds.x + ctx->x,
		ctx->bounds.y,
		ctx->bounds.h,
		ctx->bounds.h,
	};
	ctx->x += button_bounds.w;
	return button_bounds;
}

static bool toolbar_button(ToolbarRenderCtx *ctx, String icon) {
	SDL_FRect button_bounds = toolbar_button_bounds(ctx);
	bool hovered = hovering_rect(ctx->inst->mouse_pos, button_bounds);

	if (hovered) {
		SDL_SetRenderDrawColor(ctx->inst->renderer, ctx->prg->colors.bg_hover);
		SDL_RenderFillRect(ctx->inst->renderer, &button_bounds);
	}

	SDL_Texture *texture = editor_instance_texture(ctx->inst, icon);
	SDL_FRect src{0, 0, (float)texture->w, (float)texture->h};
	SDL_RenderTexture(ctx->inst->renderer, texture, &src, &button_bounds);

	return hovered && editor_instance_mouse_button_pressed(ctx->inst, SDL_BUTTON_LEFT);
}

static void toolbar_channel(ToolbarRenderCtx *ctx, std::size_t idx) {
	SDL_FRect button_bounds = toolbar_button_bounds(ctx);

	bool hovered = hovering_rect(ctx->inst->mouse_pos, button_bounds);

	constexpr int spacing = 4;
	SDL_FRect rendered_button_bounds{
		.x = button_bounds.x + spacing,
		.y = button_bounds.y + spacing,
		.w = button_bounds.w - spacing * 2,
		.h = button_bounds.h - spacing * 2,
	};

	if (hovered) {
		SDL_SetRenderDrawColor(ctx->inst->renderer, ctx->prg->colors.bg_hover);
		SDL_RenderFillRect(ctx->inst->renderer, &rendered_button_bounds);
	}

	if (hovered) {
		if (editor_instance_mouse_button_pressed(ctx->inst, SDL_BUTTON_LEFT)) {
			ctx->inst->project.active_channel_idx = idx;
		} else if (editor_instance_mouse_button_pressed(ctx->inst, SDL_BUTTON_RIGHT)) {
			project_delete_channel(&ctx->inst->project, idx);
		}

	}

	if (ctx->inst->project.active_channel_idx == idx) {
		SDL_SetRenderDrawColor(ctx->inst->renderer, ctx->prg->colors.fg_faded);
		SDL_RenderRect(ctx->inst->renderer, &rendered_button_bounds);
	}
}

static void toolbar_separator(ToolbarRenderCtx *ctx) {
	constexpr int spacing = 4;

	ctx->x += spacing;

	SDL_SetRenderDrawColor(ctx->inst->renderer, ctx->prg->colors.fg_faded);
	SDL_RenderLine(
		ctx->inst->renderer,
		ctx->bounds.x + ctx->x,
		ctx->bounds.y + spacing,
		ctx->bounds.x + ctx->x,
		ctx->bounds.h - spacing
	);

	ctx->x += spacing;
}

void toolbar(EditorProgram *prg, EditorInstance *inst, SDL_FRect bounds) {
	ToolbarRenderCtx ctx{
		.prg = prg,
		.inst = inst,
		.bounds = bounds,
		.x = 0,
	};

	SDL_SetRenderDrawColor(inst->renderer, prg->colors.bg);
	SDL_RenderFillRect(inst->renderer, &ctx.bounds);

	bool new_pressed = toolbar_button(&ctx, STRING_LITERAL("file_new.png"));
	if (new_pressed) {
		editor_program_spawn_instance(prg);
	}

	bool open_pressed = toolbar_button(&ctx, STRING_LITERAL("file_open.png"));
	if (open_pressed) {
		editor_instance_show_open(inst);
	}

	bool save_pressed = toolbar_button(&ctx, STRING_LITERAL("file_save.png"));
	if (save_pressed) {
		editor_instance_show_save(inst);
	}

	bool undo_pressed = toolbar_button(&ctx, STRING_LITERAL("undo.png"));
	if (undo_pressed && project_can_undo(&inst->project)) {
		project_undo(&inst->project);
	}

	bool redo_pressed = toolbar_button(&ctx, STRING_LITERAL("redo.png"));
	if (redo_pressed && project_can_redo(&inst->project)) {
		project_redo(&inst->project);
	}

	toolbar_separator(&ctx);

	String icon = inst->playing ? STRING_LITERAL("pause.png") : STRING_LITERAL("play.png");
	bool play_pause_pressed = toolbar_button(&ctx, icon);
	if (play_pause_pressed) {
		if (inst->playing) {
			editor_instance_pause(inst);
		} else {
			editor_instance_play(inst);
		}
	}

	bool rewind_pressed = toolbar_button(&ctx, STRING_LITERAL("rewind.png"));
	if (rewind_pressed) {
		editor_instance_seek(inst, 0);
	}

	toolbar_separator(&ctx);

	for (size_t i = 0; i < inst->project.channels.count; ++i) {
		toolbar_channel(&ctx, i);
	}

	bool add_channel_pressed = toolbar_button(&ctx, STRING_LITERAL("add.png"));
	if (add_channel_pressed) {
		project_create_channel(&inst->project);
		inst->project.active_channel_idx = inst->project.channels.count - 1;
	}
}
