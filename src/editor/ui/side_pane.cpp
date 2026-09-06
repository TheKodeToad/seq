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
	constexpr float padding = spacing_base * 2;
	float y = bounds.y + spacing_base * 2;

	ProjectChannel &channel = ctx->inst()->project.active_channel();

	ctx->draw(DrawText{
		.engine = ctx->inst()->text_engine(),
		.font = ctx->prg()->ui_font_l(),
		.text = "Channel Properties",
		.pos = SDL_Point{int(bounds.x + padding), int(y)},
		.color = ctx->theme().fg,
	});

	y += float(TTF_GetFontHeight(ctx->prg()->ui_font_l())) + spacing_base;

	ctx->draw(DrawText{
		.engine = ctx->inst()->text_engine(),
		.font = ctx->prg()->ui_font(),
		.text = "Voice:",
		.pos = SDL_Point{int(bounds.x + padding), int(y)},
		.color = ctx->theme().fg,
	});

	y += float(TTF_GetFontHeight(ctx->prg()->ui_font())) + spacing_base;

	constexpr int voice_button_size = 32;
	float voice_button_x = bounds.x + padding;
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

		bool pressed = button(ctx, id, button_bounds);
		if (pressed && channel.voice.type != type) {
			Voice new_voice = channel.voice;
			new_voice.type = type;
			channel.update_voice(ctx->inst()->project, new_voice);
		}

		voice_button_x += voice_button_size + spacing_base * 2;
	}

	y += voice_button_size + spacing_base * 2;

	if (channel.voice.type == VoiceType::pulse) {
		ctx->draw(DrawText{
			.engine = ctx->inst()->text_engine(),
			.font = ctx->prg()->ui_font(),
			.text = "Duty Cycle:",
			.pos = SDL_Point{int(bounds.x + padding), int(y)},
			.color = ctx->theme().fg,
		});

		y += float(TTF_GetFontHeight(ctx->prg()->ui_font())) + spacing_base;

		static const auto slider_id = UNIQUE_ID;
		int duty_cycle = slider(
			ctx,
			slider_id,
			SDL_FRect{bounds.x + padding, y, bounds.w - padding * 2, button_size_normal},
			channel.voice.duty_cycle,
			1,
			50,
			"%"
		);

		// HACK: apply on release
		if (ctx->state()->active != slider_id && duty_cycle != channel.voice.duty_cycle) {
			Voice new_voice = channel.voice;
			new_voice.duty_cycle = std::uint8_t(duty_cycle);
			channel.update_voice(ctx->inst()->project, new_voice);
		}

		y += button_size_normal + spacing_base * 2;
	}

	bool delete_pressed = text_button(ctx, UNIQUE_ID, SDL_FRect{bounds.x + padding, y, 100, button_size_normal}, "Delete Channel", ButtonPalette::danger(ctx->theme()));
	if (delete_pressed) {
		ctx->inst()->project.delete_channel(ctx->inst()->project.active_channel_index());
	}

	ctx->draw(DrawFilledRect{
		.rect = bounds,
		.color = ctx->theme().bg,
	});
}
} // namespace seq::editor::ui
