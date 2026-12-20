#include <algorithm>
#include <cassert>
#include <cmath>

#include <SDL3/SDL.h>
#include <fmt/format.h>

#include "../editor.hpp"
#include "../sdl_util.hpp"
#include "theme.hpp"
#include "ui.hpp"

namespace seq::editor::ui {
static float scale_floor(int val, float scale) {
	return std::floor(float(val) * scale);
}

static SDL_FRect scale_floor_rect(SDL_Rect rect, float scale) {
	return SDL_FRect{
		scale_floor(rect.x, scale),
		scale_floor(rect.y, scale),
		scale_floor(rect.w, scale),
		scale_floor(rect.h, scale),
	};
}

static void draw_cmd(SDL_Renderer *renderer, float scale, const DrawFilledRect &cmd) {
	SDL_SetRenderDrawColor(renderer, cmd.color);

	SDL_FRect rect = scale_floor_rect(cmd.rect, scale);
	SDL_RenderFillRect(renderer, &rect);
}

static void draw_cmd(SDL_Renderer *renderer, float scale, const DrawStrokedRect &cmd) {
	SDL_SetRenderDrawColor(renderer, cmd.color);

	SDL_FRect rect = scale_floor_rect(cmd.rect, scale);
	SDL_RenderRect(renderer, &rect);
}

static void draw_cmd(SDL_Renderer *renderer, float scale, const DrawTexture &cmd) {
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
	SDL_FRect dst_rect = scale_floor_rect(cmd.dst_rect, scale);
	SDL_RenderTexture(renderer, cmd.texture, &src_rect, &dst_rect);

	SDL_SetTextureColorMod(cmd.texture, 255, 255, 255);
	SDL_SetTextureAlphaMod(cmd.texture, 255);
}

static void draw_cmd(SDL_Renderer *, float scale, const DrawText &cmd) {
	TTF_SetTextColor(cmd.text, cmd.color);
	TTF_DrawRendererText(cmd.text, scale_floor(cmd.pos.x, scale), scale_floor(cmd.pos.y, scale));
}

static void draw_cmd(SDL_Renderer *, float scale, const DrawTempText &cmd) {
	TTF_DrawRendererText(cmd.text.get(), scale_floor(cmd.pos.x, scale), scale_floor(cmd.pos.y, scale));
}

static void draw_cmd(SDL_Renderer *renderer, float scale, const SetClipRect &cmd) {
	SDL_Rect rect{
		int(float(cmd.rect.x) * scale),
		int(float(cmd.rect.y) * scale),
		int(float(cmd.rect.w) * scale),
		int(float(cmd.rect.h) * scale),
	};
	SDL_SetRenderClipRect(renderer, &rect);
}

static void draw_cmd(SDL_Renderer *renderer, float, ClearClipRect) {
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

void DrawCommandBuffer::present(SDL_Renderer *renderer, float scale) {
	SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);

	assert(_clips.empty());

	for (std::size_t i = _commands.size(); i-- > 0;) {
		const auto &cmd = _commands[i];
		std::visit([&](const auto &cmd) { draw_cmd(renderer, scale, cmd); }, cmd);
	}
	_commands.clear();
}

bool Context::key_combo_pressed(KeyCombo combo) const {
	if (!key_pressed(combo.key)) {
		return false;
	}

	if ((combo.modifiers & SDL_KMOD_CTRL) != 0) {
		if ((combo.modifiers & modifier_keys & SDL_KMOD_CTRL) == 0) {
			// if either of the ctrl keys are required, and none of the required keys ctrl keys are present,
			// then don't consider the combination active
			return false;
		}
	} else if ((modifier_keys & SDL_KMOD_CTRL) != 0) {
		// if the neither of the ctrl keys are required, but are pressed anyway
		// then don't consider the combination active
		return false;
	}

	// same as above
	if ((combo.modifiers & SDL_KMOD_ALT) != 0) {
		if ((combo.modifiers & modifier_keys & SDL_KMOD_ALT) == 0) {
			return false;
		}
	} else if ((modifier_keys & SDL_KMOD_ALT) != 0) {
		return false;
	}

	// same as above
	if ((combo.modifiers & SDL_KMOD_SHIFT) != 0) {
		if ((combo.modifiers & modifier_keys & SDL_KMOD_SHIFT) == 0) {
			return false;
		}
	} else if ((modifier_keys & SDL_KMOD_SHIFT) != 0) {
		return false;
	}

	// same as above
	if ((combo.modifiers & SDL_KMOD_GUI) != 0) {
		if ((combo.modifiers & modifier_keys & SDL_KMOD_GUI) == 0) {
			return false;
		}
	} else if ((modifier_keys & SDL_KMOD_GUI) != 0) {
		return false;
	}

	return true;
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
	TTF_Text *ttf_text = TTF_CreateText(prg->text_engine(), font, text.data(), text.size());
	TTF_SetTextColor(ttf_text, color.r, color.g, color.b, color.a);
	return DrawTempText{UniqueSDLPtr<TTF_Text>{ttf_text}, pos};
}

int Context::text_width(TTF_Font *font, std::string_view text) const {
	int width = 0;
	TTF_GetStringSize(font, text.data(), text.size(), &width, nullptr);
	return int(float(width) / scale);
}

int Context::font_height(TTF_Font *font) const {
	return int(float(TTF_GetFontHeight(font)) / scale);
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
	int font_height = ctx->font_height(ctx->ui_font_normal);
	int text_width = ctx->text_width(ctx->ui_font_normal, text);

	SDL_Color text_color;
	if (enabled) {
		text_color = ctx->theme->fg;
	} else {
		text_color = ctx->theme->fg_faded;
	}
	ctx->draw(ctx->make_text(
		ctx->ui_font_normal,
		std::move(text),
		SDL_Point{
			bounds.x + (bounds.w - text_width) / 2,
			bounds.y + (bounds.h - font_height) / 2,
		},
		enabled ? ctx->theme->fg : ctx->theme->fg_faded
	));

	return button(ctx, id, bounds, enabled, palette);
}

int text_button_width(Context *ctx, std::string_view text) {
	return ctx->text_width(ctx->ui_font_normal, text) + spacing_large;
}

int slider(Context *ctx, ID id, SDL_Rect bounds, int current, int min, int max, int step, std::string_view suffix) {
	SDL_Rect inner{
		bounds.x + spacing_small,
		bounds.y + spacing_small,
		bounds.w - spacing_small * 2,
		bounds.h - spacing_small * 2,
	};

	bool was_active = ctx->state->active == id;
	int updated_value = current;

	clickable(ctx, id, bounds);

	if (ctx->state->active == id || was_active) {
		ctx->set_cursor(SDL_SYSTEM_CURSOR_EW_RESIZE);
		if (ctx->key_pressed(SDL_SCANCODE_ESCAPE)) {
			ctx->state->active = ID::null;
		} else {
			int relative_mouse = ctx->mouse_pos.x - inner.x;
			relative_mouse = std::clamp(relative_mouse, 0, inner.w - 1);

			float ratio = float(relative_mouse) / float(inner.w - 1);
			updated_value = min + int(ratio * float(max - min));
		}
	} else if (ctx->state->active == ID::null && ctx->state->hovered == id) {
		ctx->set_cursor(SDL_SYSTEM_CURSOR_POINTER);

		if (ctx->mouse_wheel_motion.y > 0) {
			updated_value += step;
		} else if (ctx->mouse_wheel_motion.y < 0) {
			updated_value -= step;
		}
		updated_value = std::clamp(updated_value, min, max);
	}

	int font_height = ctx->font_height(ctx->ui_font_normal);

	auto text = std::to_string(updated_value);
	if (min < 0 && updated_value >= 0) {
		text.insert(text.begin(), '+');
	}
	text += suffix;

	int text_width = ctx->text_width(ctx->ui_font_normal, text);

	ctx->draw(ctx->make_text(
		ctx->ui_font_normal,
		text,
		SDL_Point{
			bounds.x + (bounds.w - text_width) / 2,
			bounds.y + (bounds.h - font_height) / 2,
		},
		ctx->theme->fg
	));

	auto fraction = float(updated_value - min) / float(max - min);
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

	if (ctx->state->active != id) {
		return updated_value;
	} else {
		return current;
	}
}

bool checkbox(Context *ctx, ID id, int x, int y, bool value, std::string_view text) {
	int text_height = ctx->font_height(ctx->ui_font_normal);
	constexpr int checkbox_size = button_size_small;

	SDL_Rect bounds{
		x,
		y,
		checkbox_size + spacing_small + ctx->text_width(ctx->ui_font_normal, text),
		std::max(text_height, checkbox_size),
	};

	bool clicked = clickable(ctx, id, bounds);
	if (clicked) {
		value = !value;
	}

	if (ctx->state->active == id || ctx->state->hovered == id) {
		ctx->set_cursor(SDL_SYSTEM_CURSOR_POINTER);
	}

	SDL_Rect tick_bounds{
		bounds.x,
		bounds.y + (bounds.h - checkbox_size) / 2,
		checkbox_size,
		checkbox_size,
	};

	static Program::TextureRef icon_tick{"editor/icon_tick.png"};
	if (value) {
		ctx->draw(DrawTexture{
			.texture = icon_tick.get(ctx->prg),
			.dst_rect = tick_bounds,
			.tint = ctx->theme->fg,
		});
	}

	auto palette = ButtonPalette::transparent(*ctx->theme);
	SDL_Color tick_bg = palette.normal;
	if (ctx->state->active == id) {
		tick_bg = palette.pressed;
	} else if (ctx->state->hovered == id) {
		tick_bg = palette.hover;
	}
	ctx->draw(DrawFilledRect{tick_bounds, tick_bg});

	ctx->draw(ctx->make_text(
		ctx->ui_font_normal,
		text,
		SDL_Point{
			bounds.x + checkbox_size + spacing_small,
			bounds.y + (bounds.h - text_height) / 2,
		},
		ctx->theme->fg
	));

	return value;
}

bool should_show_tooltip(const State &state, ID id) {
	return state.active == id
		|| (state.active == ID::null && state.hovered == id);
}

void tooltip(Context *ctx, int center_x, int y, std::string_view text) {
	if (!ctx->state->tooltip_shown) {
		ctx->state->tooltip_shown = true;
		ctx->state->tooltip_duration += ctx->delta_time;
	}

	constexpr double open_delay = .2;
	if (ctx->state->tooltip_duration < open_delay) {
		return;
	}

	int font_height = ctx->font_height(ctx->ui_font_normal);
	int text_width = ctx->text_width(ctx->ui_font_normal, text);

	int tooltip_width = text_width + spacing_small * 2;
	SDL_Rect tooltip_bounds{
		center_x - tooltip_width / 2,
		y,
		tooltip_width,
		font_height + spacing_small * 2,
	};
	tooltip_bounds.x = std::clamp(
		tooltip_bounds.x,
		ctx->screen_bounds.x + spacing_small,
		ctx->screen_bounds.x + ctx->screen_bounds.w - tooltip_bounds.w - spacing_small
	);

	constexpr double fade_in_duration = .1;
	double fade_in_progress = (ctx->state->tooltip_duration - open_delay) / fade_in_duration;
	if (fade_in_progress > 1.0) {
		fade_in_progress = 1.0;
	}

	SDL_Color bg{ctx->theme->tooltip};
	bg.a = std::uint8_t(bg.a * fade_in_progress);

	SDL_Color outline{ctx->theme->tooltip_outline};
	outline.a = std::uint8_t(outline.a * fade_in_progress);

	ctx->draw_on_top(DrawFilledRect{tooltip_bounds, bg});
	ctx->draw_on_top(DrawStrokedRect{tooltip_bounds, outline});

	SDL_Color fg{ctx->theme->tooltip_fg};
	fg.a = std::uint8_t(fg.a * fade_in_progress);

	ctx->draw_on_top(ctx->make_text(
		ctx->ui_font_normal,
		text,
		SDL_Point{tooltip_bounds.x + spacing_small, tooltip_bounds.y + spacing_small},
		fg
	));
}

std::size_t message_box(Context *ctx, ID id, SDL_Rect bounds, std::string_view title, std::string_view description, std::vector<std::string_view> buttons, SDL_Texture *icon) {
	SDL_Rect bounds_inner = {
		bounds.x + spacing_medium,
		bounds.y + spacing_medium,
		bounds.w - spacing_medium * 2,
		bounds.h - spacing_medium * 2,
	};
	constexpr int icon_size = 48;

	ctx->draw(DrawTexture{
		.texture = icon,
		.dst_rect = {bounds_inner.x, bounds_inner.y + (bounds_inner.h - icon_size) / 2, icon_size, icon_size},
	});

	int x_offset = icon_size + spacing_medium;

	int ui_font_l_height = ctx->font_height(ctx->ui_font_large);

	ctx->draw(ctx->make_text(
		ctx->ui_font_large,
		title,
		SDL_Point{bounds_inner.x + x_offset, bounds_inner.y},
		ctx->theme->fg
	));

	ctx->draw(ctx->make_text(
		ctx->ui_font_normal,
		description,
		SDL_Point{
			bounds_inner.x + x_offset,
			bounds_inner.y + ui_font_l_height,
		},
		ctx->theme->fg
	));

	int button_x_offset = 0;

	std::size_t selected_button = 0;
	for (std::size_t i = buttons.size(); i-- > 0;) {
		std::string_view label = buttons[i];

		int button_width = text_button_width(ctx, label);
		if (button_x_offset != 0) {
			button_x_offset += spacing_medium;
		}
		button_x_offset += button_width;

		SDL_Rect button_bounds{
			bounds_inner.x + bounds_inner.w - button_x_offset,
			bounds_inner.y + bounds_inner.h - button_size_medium,
			button_width,
			button_size_medium,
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
	}

	ctx->draw(DrawFilledRect{
		.rect = bounds,
		.color = ctx->theme->bg,
	});

	return selected_button;
}

double step_anim(double current, double target, double delta) {
	// https://stackoverflow.com/a/2666355
	double factor = std::pow(.75, delta * 60);
	return ((current - target) * factor) + target;
}
} // namespace seq::editor::ui
