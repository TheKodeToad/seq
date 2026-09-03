#include <SDL3_ttf/SDL_ttf.h>
#include <cassert>

#include <SDL3/SDL.h>
#include <fmt/base.h>

#include "../editor.hpp"
#include "side_pane.hpp"
#include "ui.hpp"

namespace seq::editor::ui {
#define UNIQUE_ID UNIQUE_SEQ_EDITOR_UI_ID

void SidePane::show(Context *ctx, SDL_FRect bounds) const {

	float y = bounds.y + spacing_base * 2;

	ProjectChannel &channel = ctx->inst()->project.active_channel();

	ctx->draw(DrawText{
		.engine = ctx->inst()->text_engine(),
		.font = ctx->prg()->ui_font_l(),
		.text = "Channel Properties",
		.pos = SDL_Point{int(bounds.x + spacing_base * 2), int(y)},
		.color = ctx->theme().fg,
	});

	y += float(TTF_GetFontHeight(ctx->prg()->ui_font_l())) + spacing_base;

	ctx->draw(DrawText{
		.engine = ctx->inst()->text_engine(),
		.font = ctx->prg()->ui_font(),
		.text = "Voice:",
		.pos = SDL_Point{int(bounds.x + spacing_base * 2), int(y)},
		.color = ctx->theme().fg,
	});

	y += float(TTF_GetFontHeight(ctx->prg()->ui_font())) + spacing_base;

	constexpr int voice_button_size = 32;
	float voice_button_x = bounds.x + spacing_base;
	for (VoiceType type : all_voice_types) {
		EditorRes icon = EditorRes::end;
		switch (type) {
		case VoiceType::sine:
			icon = EditorRes::icon_wave_sine;
			break;
		case VoiceType::pulse:
			icon = EditorRes::icon_wave_pulse;
			break;
		case VoiceType::sawtooth:
			icon = EditorRes::icon_wave_saw;
			break;
		case VoiceType::triangle:
			icon = EditorRes::icon_wave_tri;
			break;
		default:
			continue;
		}
		assert(icon != EditorRes::end);

		auto id = UNIQUE_ID;
		id.discrim = int(type);

		SDL_FRect button_bounds{voice_button_x, y, voice_button_size, voice_button_size};

		if (channel.voice.type == type) {
			ctx->draw(DrawStrokedRect{
				.rect = button_bounds,
				.color = ctx->theme().fg_faded,
			});
		}

		SDL_Texture *texture = ctx->inst()->texture(icon);
		ctx->draw(DrawTexture{
			.texture = texture,
			.src_rect = SDL_FRect{0, 0, float(texture->w), float(texture->h)},
			.dst_rect = button_bounds,
		});

		if (button(ctx, id, button_bounds)) {
			channel.voice.type = type;
		}

		voice_button_x += voice_button_size + spacing_base * 2;
	}

	y += voice_button_size + spacing_base * 2;

	if (channel.voice.type == VoiceType::pulse) {
		channel.voice.duty_cycle = slider(
			ctx,
			UNIQUE_ID,
			SDL_FRect{bounds.x + spacing_base, y, bounds.w - spacing_base * 2, 25},
			channel.voice.duty_cycle,
			1,
			50
		);
	}

	ctx->draw(DrawFilledRect{
		.rect = bounds,
		.color = ctx->theme().bg,
	});
}
} // namespace seq::editor::ui
