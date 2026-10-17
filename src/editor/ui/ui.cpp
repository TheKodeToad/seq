#include <algorithm>
#include <cassert>

#include <SDL3/SDL.h>

#include "../editor.hpp"
#include "../sdl_util.hpp"
#include "theme.hpp"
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

void Context::block_input() {
	_frame_data.held_buttons = 0;
	_frame_data.pressed_buttons = 0;
	_frame_data.held_keys = 0;
	_frame_data.pressed_keys = 0;
	_frame_data.mouse_pos = SDL_FPoint{-1, -1};
	_frame_data.mouse_motion = SDL_FPoint{0, 0};
	_frame_data.mouse_wheel_motion = SDL_FPoint{0, 0};
}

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

	SDL_FRect src_rect = tex.src_rect;
	if (src_rect.w == 0 && src_rect.h == 0) {
		src_rect = {0, 0, float(tex.texture->w), float(tex.texture->h)};
	}
	SDL_RenderTexture(renderer, tex.texture, &src_rect, &tex.dst_rect);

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

	SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);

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

void Context::set_cursor(SDL_SystemCursor cursor) {
	if (_cursor == SDL_SYSTEM_CURSOR_DEFAULT) {
		_cursor = cursor;
	}
}

SDL_SystemCursor Context::cursor() const {
	return _cursor;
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

ButtonPalette ButtonPalette::transparent(const Theme &theme) {
	return ButtonPalette{
		.normal = SDL_Color{},
		.hover = theme.button_hover,
		.pressed = theme.button_pressed,
		.disabled = SDL_Color{},
	};
}

ButtonPalette ButtonPalette::danger(const Theme &theme) {
	return ButtonPalette{
		.normal = theme.danger,
		.hover = theme.danger_hover,
		.pressed = theme.danger_pressed,
		.disabled = theme.danger_disabled,
	};
}

bool button(Context *ctx, ID id, SDL_FRect bounds, bool enabled) {
	return button(ctx, id, bounds, enabled, ButtonPalette::transparent(ctx->theme()));
}

bool button(Context *ctx, ID id, SDL_FRect bounds, bool enabled, ButtonPalette palette) {
	bool triggered = clickable(ctx, id, bounds);

	if (
		(ctx->state()->hovered == id && ctx->state()->active == ID::null) 
		|| ctx->state()->active == id
	) {
		if (enabled) {
			ctx->set_cursor(SDL_SYSTEM_CURSOR_POINTER);
		} else {
			ctx->set_cursor(SDL_SYSTEM_CURSOR_NOT_ALLOWED);
		}
	}
	SDL_Color color{};
	if (!enabled) {
		color = palette.disabled;
	} else if (ctx->state()->active == id) {
		color = palette.pressed;
	} else if (ctx->state()->hovered == id) {
		color = palette.hover;
	} else {
		color = palette.normal;
	}

	if (color.a != 0) {
		ctx->draw(DrawFilledRect{
			.rect = bounds,
			.color = color,
		});
	}

	return enabled && triggered;
}

bool text_button(Context *ctx, ID id, SDL_FRect bounds, std::string text, bool enabled, ButtonPalette palette) {
	int font_height = TTF_GetFontHeight(ctx->prg()->ui_font());
	int text_width = 0;
	TTF_GetStringSize(ctx->prg()->ui_font(), text.data(), text.size(), &text_width, nullptr);

	SDL_Color text_color;
	if (enabled) {
		text_color = ctx->theme().fg;
	} else {
		text_color = ctx->theme().fg_faded;
	}
	ctx->draw(DrawText{
		.engine = ctx->inst()->text_engine(),
		.font = ctx->prg()->ui_font(),
		.text = std::move(text),
		.pos = SDL_Point{
			int(bounds.x + (bounds.w - float(text_width)) / 2),
			int(bounds.y + (bounds.h - float(font_height)) / 2),
		},
		.color = enabled ? ctx->theme().fg : ctx->theme().fg_faded,
	});

	return button(ctx, id, bounds, enabled, palette);
}

int slider(Context *ctx, ID id, SDL_FRect bounds, int current, int min, int max, int step, std::string_view suffix) {
	SDL_FRect inner{
		bounds.x + spacing_base,
		bounds.y + spacing_base,
		bounds.w - spacing_base * 2,
		bounds.h - spacing_base * 2,
	};

	if (ctx->state()->active == id) {
		float relative_mouse = ctx->mouse_pos().x - inner.x;
		relative_mouse = std::clamp(relative_mouse, 0.0F, inner.w - 1);
		current = min + int((relative_mouse / inner.w) * float(max));
	}

	// HACK: update when we stop being active so that apply on release can be implemented by caller
	clickable(ctx, id, bounds);

	if (ctx->state()->active == id) {
		ctx->set_cursor(SDL_SYSTEM_CURSOR_EW_RESIZE);
	} else if (ctx->state()->hovered == id) {
		ctx->set_cursor(SDL_SYSTEM_CURSOR_POINTER);

		if (ctx->mouse_wheel_motion().y > 0) {
			current += step;
		} else if (ctx->mouse_wheel_motion().y < 0) {
			current -= step;
		}
		current = std::clamp(current, min, max);
	}

	int font_height = TTF_GetFontHeight(ctx->prg()->ui_font());
	auto text = std::to_string(current);
	text += suffix;
	int text_width = 0;
	TTF_GetStringSize(ctx->prg()->ui_font(), text.data(), text.size(), &text_width, nullptr);

	ctx->draw(DrawText{
		.engine = ctx->inst()->text_engine(),
		.font = ctx->prg()->ui_font(),
		.text = text,
		.pos = SDL_Point{
			int(bounds.x + (bounds.w - float(text_width)) / 2),
			int(bounds.y + (bounds.h - float(font_height)) / 2),
		},
		.color = ctx->theme().fg,
	});

	float fraction = float(current - min) / float(max - min);
	SDL_FRect bar{inner.x, inner.y, inner.w * fraction, inner.h};

	SDL_Color bar_color = ctx->theme().button_hover;
	if (ctx->state()->hovered == id || ctx->state()->active == id) {
		bar_color = ctx->theme().button_pressed;
	}
	ctx->draw(DrawFilledRect{
		.rect = bar,
		.color = bar_color,
	});

	ctx->draw(DrawFilledRect{
		.rect = bounds,
		.color = ctx->theme().button_disabled,
	});

	return current;
}
} // namespace seq::editor::ui
