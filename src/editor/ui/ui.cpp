#include <cassert>

#include <SDL3/SDL.h>

#include "../editor.hpp"
#include "../sdl_util.hpp"
#include "ui.hpp"

namespace seq::editor::ui {
Context::Context(
	State *state,
	Program *prg,
	Instance *inst,
	FrameData frame_data,
	const Theme &theme
) : _state{state},
    _prg{prg},
    _inst{inst},
    _frame_data{frame_data},
    _theme{&theme} {}

static void draw_cmd(SDL_Renderer *renderer, DrawFilledRect rect) {
	SDL_SetRenderDrawColor(renderer, rect.color);
	SDL_RenderFillRect(renderer, &rect.rect);
}

static void draw_cmd(SDL_Renderer *renderer, DrawStrokedRect rect) {
	SDL_SetRenderDrawColor(renderer, rect.color);
	SDL_RenderRect(renderer, &rect.rect);
}

static void draw_cmd(SDL_Renderer *renderer, DrawTexture tex) {
	SDL_SetTextureColorMod(tex.texture, tex.tint.r, tex.tint.g, tex.tint.b);
	SDL_SetTextureAlphaMod(tex.texture, tex.tint.a);
	SDL_RenderTexture(renderer, tex.texture, &tex.src_rect, &tex.dst_rect);
	SDL_SetTextureColorMod(tex.texture, 255, 255, 255);
	SDL_SetTextureAlphaMod(tex.texture, 255);
}

static void draw_cmd(SDL_Renderer *, DrawTextRaw text) {
	TTF_SetTextColor(text.text, text.color);
	TTF_DrawRendererText(text.text, float(text.pos.x), float(text.pos.y));
}

static void draw_cmd(SDL_Renderer *, DrawText text) {
	TTF_Text *ttf_text = TTF_CreateText(text.engine, text.font, text.text.data(), text.text.size());
	misc::ScopeGuard auto_destroy_text{[&] { TTF_DestroyText(ttf_text); }};

	TTF_SetTextColor(ttf_text, text.color);
	TTF_DrawRendererText(ttf_text, float(text.pos.x), float(text.pos.y));
}

static void draw_cmd(SDL_Renderer *renderer, SetClipRect rect) {
	SDL_SetRenderClipRect(renderer, &rect.rect);
}

static void draw_cmd(SDL_Renderer *renderer, ClearClipRect) {
	SDL_SetRenderClipRect(renderer, nullptr);
}

void Context::draw_to(SDL_Renderer *renderer) {
	std::vector<DrawCommand> commands = std::move(_commands);
	_commands.clear();

	assert(_clips.empty());

	for (std::size_t i = commands.size(); i-- > 0;) {
		const auto &cmd = commands[i];
		std::visit([&](auto cmd) { draw_cmd(renderer, cmd); }, cmd);
	}
}

void Context::push_clip(SDL_Rect rect) {
	// NOTE: push/pop need to be reversed
	SDL_Rect clipped_rect = rect;
	if (_clips.empty()) {
		draw(ClearClipRect{});
	} else {
		draw(SetClipRect{_clips.back()});
		SDL_GetRectIntersection(&rect, &_clips.back(), &clipped_rect);
	}

	_clips.push_back(clipped_rect);
}

void Context::pop_clip() {
	assert(!_clips.empty());
	draw(SetClipRect{_clips.back()});
	_clips.pop_back();
}

bool clickable(Context *ctx, ID id, SDL_FRect bounds) {
	if (hovering_rect(ctx->mouse_pos(), bounds)) {
		if (ctx->state()->hovered == ID::null) {
			ctx->state()->hovered = id;
		}
	} else if (ctx->state()->hovered == id) {
		ctx->state()->hovered = ID::null;
	}

	if (ctx->button_pressed(SDL_BUTTON_LEFT)) {
		if (ctx->state()->hovered == id && ctx->state()->active == ID::null) {
			ctx->state()->active = id;
		}
	} else if (!ctx->button_held(SDL_BUTTON_LEFT) && ctx->state()->active == id) {
		ctx->state()->active = ID::null;
		return ctx->state()->hovered == id;
	}

	return false;
}

bool button(Context *ctx, ID id, SDL_FRect bounds) {
	bool triggered = clickable(ctx, id, bounds);

	SDL_Color color{};
	if (ctx->state()->active == id) {
		color = ctx->prg()->theme().bg_pressed;
	} else if (ctx->state()->hovered == id) {
		color = ctx->prg()->theme().bg_hover;
	}

	if (color.a != 0) {
		ctx->draw(DrawFilledRect{
			.rect = bounds,
			.color = color,
		});
	}

	return triggered;
}
} // namespace seq::editor::ui
