#include <algorithm>
#include <cassert>

#include <SDL3/SDL.h>

#include "../editor.hpp"
#include "../sdl_util.hpp"
#include "theme.hpp"
#include "ui.hpp"

namespace seq::editor::ui {
static void draw_cmd(SDL_Renderer *renderer, const DrawFilledRect &cmd) {
	SDL_SetRenderDrawColor(renderer, cmd.color);

	SDL_FRect rect{
		float(cmd.rect.x),
		float(cmd.rect.y),
		float(cmd.rect.w),
		float(cmd.rect.h),
	};
	SDL_RenderFillRect(renderer, &rect);
}

static void draw_cmd(SDL_Renderer *renderer, const DrawStrokedRect &cmd) {
	SDL_SetRenderDrawColor(renderer, cmd.color);

	SDL_FRect rect{
		float(cmd.rect.x),
		float(cmd.rect.y),
		float(cmd.rect.w),
		float(cmd.rect.h),
	};
	SDL_RenderRect(renderer, &rect);
}

static void draw_cmd(SDL_Renderer *renderer, const DrawTexture &cmd) {
	SDL_SetTextureColorMod(cmd.texture, cmd.tint.r, cmd.tint.g, cmd.tint.b);
	SDL_SetTextureAlphaMod(cmd.texture, cmd.tint.a);

	SDL_FRect src_rect{
		float(cmd.src_rect.x),
		float(cmd.src_rect.y),
		float(cmd.src_rect.w),
		float(cmd.src_rect.h),
	};
	if (src_rect.w == 0 && src_rect.h == 0) {
		src_rect = SDL_FRect{0, 0, float(cmd.texture->w), float(cmd.texture->h)};
	}
	SDL_FRect dst_rect{
		float(cmd.dst_rect.x),
		float(cmd.dst_rect.y),
		float(cmd.dst_rect.w),
		float(cmd.dst_rect.h),
	};
	SDL_RenderTexture(renderer, cmd.texture, &src_rect, &dst_rect);

	SDL_SetTextureColorMod(cmd.texture, 255, 255, 255);
	SDL_SetTextureAlphaMod(cmd.texture, 255);
}

static void draw_cmd(SDL_Renderer *, const DrawText &cmd) {
	TTF_SetTextColor(cmd.text, cmd.color);
	TTF_DrawRendererText(cmd.text, float(cmd.pos.x), float(cmd.pos.y));
}

static void draw_cmd(SDL_Renderer *, const DrawTempText &cmd) {
	TTF_DrawRendererText(cmd.text.get(), float(cmd.pos.x), float(cmd.pos.y));
}

static void draw_cmd(SDL_Renderer *renderer, const SetClipRect &cmd) {
	SDL_SetRenderClipRect(renderer, &cmd.rect);
}

static void draw_cmd(SDL_Renderer *renderer, ClearClipRect) {
	SDL_SetRenderClipRect(renderer, nullptr);
}

void DrawCommandBuffer::push_clip(SDL_Rect rect) {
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

void DrawCommandBuffer::pop_clip() {
	assert(!_clips.empty());
	draw(SetClipRect{_clips.back()});
	_clips.pop_back();
}

void DrawCommandBuffer::present(SDL_Renderer *renderer) {
	SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);

	assert(_clips.empty());

	for (std::size_t i = _commands.size(); i-- > 0;) {
		const auto &cmd = _commands[i];
		std::visit([&](const auto &cmd) { draw_cmd(renderer, cmd); }, cmd);
	}
	_commands.clear();
}

void Context::block_input() {
	held_buttons = 0;
	pressed_buttons = 0;
	held_keys = 0;
	pressed_keys = 0;
	mouse_pos = SDL_Point{-1, -1};
	mouse_motion = SDL_Point{0, 0};
	mouse_wheel_motion = SDL_Point{0, 0};
}

DrawTempText Context::make_text(TTF_Font *font, std::string_view text, SDL_Point pos, SDL_Color color) const {
	TTF_Text *ttf_text = TTF_CreateText(inst->text_engine(), font, text.data(), text.size());
	TTF_SetTextColor(ttf_text, color.r, color.g, color.b, color.a);
	return DrawTempText{UniqueSDLPtr<TTF_Text>{ttf_text}, pos};
}

bool clickable(Context *ctx, ID id, SDL_Rect bounds) {
	if (SDL_PointInRect(&ctx->mouse_pos, &bounds)) {
		if (ctx->state->hovered == ID::null) {
			ctx->state->hovered = id;
		}
	} else if (ctx->state->hovered == id) {
		ctx->state->hovered = ID::null;
	}

	if (ctx->button_pressed(SDL_BUTTON_LEFT)) {
		if (ctx->state->hovered == id && ctx->state->active == ID::null) {
			ctx->state->active = id;
		}
	} else if (!ctx->button_held(SDL_BUTTON_LEFT) && ctx->state->active == id) {
		ctx->state->active = ID::null;
		return ctx->state->hovered == id;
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

void show_modals(Context *ctx) {
	if (ctx->state->modal_overlay != nullptr) {
		ctx->state->modal_overlay(ctx);
		ctx->block_input();
	}

	if (ctx->state->modal_dialog != nullptr) {
		ctx->state->modal_dialog(ctx);
		ctx->block_input();
		ctx->draw(ui::DrawFilledRect{
			.rect = ctx->screen_bounds,
			.color = {0, 0, 0, 150},
		});
	}
}

bool button(Context *ctx, ID id, SDL_Rect bounds, bool enabled) {
	return button(ctx, id, bounds, enabled, ButtonPalette::transparent(*ctx->theme));
}

bool button(Context *ctx, ID id, SDL_Rect bounds, bool enabled, ButtonPalette palette) {
	bool triggered = clickable(ctx, id, bounds);

	if (
		(ctx->state->hovered == id && ctx->state->active == ID::null)
		|| ctx->state->active == id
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
	} else if (ctx->state->active == id) {
		color = palette.pressed;
	} else if (ctx->state->hovered == id) {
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

bool text_button(Context *ctx, ID id, SDL_Rect bounds, std::string_view text, bool enabled, ButtonPalette palette) {
	int font_height = TTF_GetFontHeight(ctx->prg->ui_font());
	int text_width = 0;
	TTF_GetStringSize(ctx->prg->ui_font(), text.data(), text.size(), &text_width, nullptr);

	SDL_Color text_color;
	if (enabled) {
		text_color = ctx->theme->fg;
	} else {
		text_color = ctx->theme->fg_faded;
	}
	ctx->draw(ctx->make_text(
		ctx->prg->ui_font(),
		std::move(text),
		SDL_Point{
			bounds.x + (bounds.w - text_width) / 2,
			bounds.y + (bounds.h - font_height) / 2,
		},
		enabled ? ctx->theme->fg : ctx->theme->fg_faded
	));

	return button(ctx, id, bounds, enabled, palette);
}

int slider(Context *ctx, ID id, SDL_Rect bounds, int current, int min, int max, int step, std::string_view suffix) {
	SDL_Rect inner{
		bounds.x + spacing_base,
		bounds.y + spacing_base,
		bounds.w - spacing_base * 2,
		bounds.h - spacing_base * 2,
	};

	if (ctx->state->active == id) {
		if (ctx->key_pressed(SDL_SCANCODE_ESCAPE)) {
			ctx->state->active = ID::null;
		} else {
			int relative_mouse = ctx->mouse_pos.x - inner.x;
			relative_mouse = std::clamp(relative_mouse, 0, inner.w - 1);
			current = min + int((float(relative_mouse) / float(inner.w)) * float(max));
		}
	}

	// HACK: update when we stop being active so that apply on release can be implemented by caller
	clickable(ctx, id, bounds);

	if (ctx->state->active == id) {
		ctx->set_cursor(SDL_SYSTEM_CURSOR_EW_RESIZE);
	} else if (ctx->state->active == ID::null && ctx->state->hovered == id) {
		ctx->set_cursor(SDL_SYSTEM_CURSOR_POINTER);

		if (ctx->mouse_wheel_motion.y > 0) {
			current += step;
		} else if (ctx->mouse_wheel_motion.y < 0) {
			current -= step;
		}
		current = std::clamp(current, min, max);
	}

	int font_height = TTF_GetFontHeight(ctx->prg->ui_font());

	auto text = std::to_string(current);
	text += suffix;

	int text_width = 0;
	TTF_GetStringSize(ctx->prg->ui_font(), text.data(), text.size(), &text_width, nullptr);

	ctx->draw(ctx->make_text(
		ctx->prg->ui_font(),
		text,
		SDL_Point{
			bounds.x + (bounds.w - text_width) / 2,
			bounds.y + (bounds.h - font_height) / 2,
		},
		ctx->theme->fg
	));

	auto fraction = float(current - min) / float(max - min);
	SDL_Rect bar{inner.x, inner.y, int(float(inner.w) * fraction), inner.h};

	SDL_Color bar_color = ctx->theme->button_hover;
	if (ctx->state->hovered == id || ctx->state->active == id) {
		bar_color = ctx->theme->button_pressed;
	}
	ctx->draw(DrawFilledRect{
		.rect = bar,
		.color = bar_color,
	});

	ctx->draw(DrawFilledRect{
		.rect = bounds,
		.color = ctx->theme->button_disabled,
	});

	return current;
}

bool should_show_tooltip(const State &state, ID id) {
	return state.active == id
		|| (state.active == ID::null && state.hovered == id);
}

std::size_t message_box(Context *ctx, ID id, SDL_Rect bounds, std::string_view title, std::string_view description, std::vector<std::string_view> buttons, SDL_Texture *icon) {
	constexpr int icon_size = 48;

	ctx->draw(DrawTexture{
		.texture = icon,
		.dst_rect = {spacing_base * 2 + bounds.x, bounds.y + (bounds.h - icon_size) / 2, icon_size, icon_size},
	});

	int x_offset = spacing_base * 2 + icon_size + spacing_base * 2;

	int ui_font_l_height = TTF_GetFontHeight(ctx->prg->ui_font_l());

	ctx->draw(ctx->make_text(
		ctx->prg->ui_font_l(),
		title,
		SDL_Point{bounds.x + x_offset, bounds.y + spacing_base * 2},
		ctx->theme->fg
	));

	ctx->draw(ctx->make_text(
		ctx->prg->ui_font(),
		description,
		SDL_Point{
			bounds.x + x_offset,
			bounds.y + spacing_base * 2 + ui_font_l_height,
		},
		ctx->theme->fg
	));

	constexpr int button_width = 100;
	int button_x = bounds.x + bounds.w - button_width;

	std::size_t selected_button = 0;
	for (std::size_t i = buttons.size(); i-- > 0;) {
		std::string_view label = buttons[i];

		SDL_Rect button_bounds{
			button_x,
			bounds.y + bounds.h - button_size_normal,
			button_width,
			button_size_normal,
		};

		ID button_id = id;
		button_id.discrim = i;

		bool selected = text_button(
			ctx,
			button_id,
			button_bounds,
			std::move(label),
			true,
			ButtonPalette::transparent(*ctx->theme)
		);
		if (selected && selected_button == 0) {
			selected_button = i + 1;
		}

		button_x -= button_width;
	}

	ctx->draw(DrawFilledRect{
		.rect = bounds,
		.color = ctx->theme->bg,
	});

	return selected_button;
}

void tooltip(Context *ctx, int center_x, int y, std::string_view text) {
	int font_height = TTF_GetFontHeight(ctx->prg->ui_font());
	int text_width = 0;
	TTF_GetStringSize(ctx->prg->ui_font(), text.data(), text.size(), &text_width, nullptr);

	int tooltip_width = text_width + spacing_base * 2;
	SDL_Rect tooltip_bounds{
		center_x - tooltip_width / 2,
		y,
		tooltip_width,
		font_height + spacing_base * 2
	};
	tooltip_bounds.x = std::clamp(
		tooltip_bounds.x,
		ctx->screen_bounds.x + spacing_base,
		ctx->screen_bounds.x + ctx->screen_bounds.w - tooltip_bounds.w - spacing_base
	);

	ctx->draw_on_top(DrawFilledRect{tooltip_bounds, ctx->theme->button_hover});

	ctx->draw_on_top(ctx->make_text(
		ctx->prg->ui_font(),
		text,
		SDL_Point{int(tooltip_bounds.x + spacing_base), int(tooltip_bounds.y + spacing_base)},
		ctx->theme->fg
	));
}
} // namespace seq::editor::ui
