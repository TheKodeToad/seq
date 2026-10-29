#include <cassert>

#include <SDL3/SDL.h>
#include <SDL3_ttf/SDL_ttf.h>
#include <fmt/base.h>
#include <fmt/format.h>

#include "../editor.hpp"
#include "../resources.hpp"
#include "side_pane.hpp"
#include "theme.hpp"
#include "ui.hpp"

namespace seq::editor::ui {
#define UNIQUE_ID UNIQUE_SEQ_EDITOR_UI_ID

static ResID voice_type_icon(VoiceType type) {
	switch (type) {
	case VoiceType::sine:
		return ResID::icon_wave_sine;
	case VoiceType::pulse:
		return ResID::icon_wave_pulse;
	case VoiceType::sawtooth:
		return ResID::icon_wave_saw;
	case VoiceType::triangle:
		return ResID::icon_wave_tri;
	}

	assert(false && "invalid VoiceType encountered");
}

void SidePane::show(Context *ctx, SDL_FRect bounds) {
	constexpr float padding = spacing_base * 2;
	float y = bounds.y + spacing_base * 2;

	ctx->draw(ctx->make_text(
		ctx->prg->ui_font_l(),
		"Channels",
		SDL_Point{int(bounds.x + padding), int(y)},
		ctx->theme->fg
	));

	y += float(TTF_GetFontHeight(ctx->prg->ui_font_l())) + spacing_base;

	Project &project = ctx->inst->project();
	int ui_font_height = TTF_GetFontHeight(ctx->prg->ui_font());

	for (std::size_t i = 0; i < project.channels().size(); ++i) {
		SDL_FRect channel_bounds{
			bounds.x + padding,
			y,
			bounds.w - padding * 2,
			32,
		};

		ProjectChannel &channel = project.channels()[i];

		if (project.active_channel_index() == i) {
			ctx->draw(DrawStrokedRect{
				.rect = channel_bounds,
				.color = ctx->theme->fg_faded,
			});
		}

		SDL_Texture *channel_icon = ctx->inst->texture(voice_type_icon(channel.voice.type));
		ctx->draw(DrawTexture{
			.texture = channel_icon,
			.dst_rect = SDL_FRect{
				channel_bounds.x,
				channel_bounds.y,
				channel_bounds.h,
				channel_bounds.h,
			},
			.tint = ctx->theme->fg,
		});

		constexpr int mute_size = 24;
		float mute_offset = (channel_bounds.h - mute_size) / 2;
		SDL_FRect mute_bounds{
			channel_bounds.x + channel_bounds.w - mute_size - mute_offset,
			channel_bounds.y + mute_offset,
			mute_size,
			mute_size,
		};

		SDL_Texture *mute_icon = ctx->inst->texture(
			channel.muted
				? ResID::icon_channel_muted
				: ResID::icon_channel_unmuted
		);
		ctx->draw(DrawTexture{
			.texture = mute_icon,
			.dst_rect = mute_bounds,
		});

		ID mute_id = UNIQUE_ID;
		mute_id.discrim = i;
		bool mute_pressed = button(ctx, mute_id, mute_bounds);
		if (mute_pressed) {
			channel.muted = !channel.muted;
		}
		if (should_show_tooltip(*ctx->state, mute_id)) {
			tooltip(
				ctx,
				mute_bounds.x + mute_bounds.w / 2,
				mute_bounds.y + mute_bounds.h + spacing_base,
				channel.muted ? "Unmute" : "Mute"
			);
		}

		std::string text = fmt::format("Channel #{}", i + 1);

		ctx->draw(ctx->make_text(
			ctx->prg->ui_font(),
			std::move(text),
			SDL_Point{
				int(channel_bounds.x + channel_bounds.h + spacing_base),
				int(y + (channel_bounds.h - float(ui_font_height)) / 2),
			},
			ctx->theme->fg
		));

		ID button_id = UNIQUE_ID;
		button_id.discrim = i;
		bool channel_pressed = button(ctx, button_id, channel_bounds);
		if (channel_pressed) {
			project.set_active_channel(i);
		} else if (
			hovering_rect(ctx->mouse_pos, channel_bounds)
			&& ctx->button_pressed(SDL_BUTTON_MIDDLE)
		) {
			if (!project.set_solo_channel(i)) {
				for (ProjectChannel &other_channel : project.channels()) {
					other_channel.muted = false;
				}
			}
		}

		y += channel_bounds.h + spacing_base;
	}

	bool add_channel_pressed = text_button(
		ctx,
		UNIQUE_ID,
		SDL_FRect{
			bounds.x + padding,
			y,
			bounds.w - padding * 2,
			button_size_normal,
		},
		"New Channel",
		true,
		ButtonPalette::transparent(*ctx->theme)
	);
	if (add_channel_pressed) {
		project.create_channel();
		project.set_active_channel(project.channels().size() - 1);
	}

	y += button_size_normal + spacing_base * 2;

	ctx->draw(DrawFilledRect{
		.rect = SDL_FRect{
			bounds.x + padding,
			y,
			bounds.w - padding * 2,
			1,
		},
		.color = ctx->theme->fg_faded,
	});

	y += spacing_base * 2;

	ctx->draw(ctx->make_text(
		ctx->prg->ui_font_l(),
		"Selected Channel",
		SDL_Point{int(bounds.x + padding), int(y)},
		ctx->theme->fg
	));

	y += float(TTF_GetFontHeight(ctx->prg->ui_font_l())) + spacing_base;

	ProjectChannel &channel = ctx->inst->project().active_channel();

	ctx->draw(ctx->make_text(
		ctx->prg->ui_font(),
		"Voice:",
		SDL_Point{int(bounds.x + padding), int(y)},
		ctx->theme->fg
	));

	y += float(TTF_GetFontHeight(ctx->prg->ui_font())) + spacing_base;

	constexpr int voice_button_size = 32;
	float voice_button_x = bounds.x + padding;
	for (VoiceType type : all_voice_types) {
		ID id = UNIQUE_ID;
		id.discrim = int(type);

		SDL_FRect button_bounds{voice_button_x, y, voice_button_size, voice_button_size};

		if (channel.voice.type == type) {
			ctx->draw(DrawStrokedRect{
				.rect = button_bounds,
				.color = ctx->theme->fg_faded,
			});
		}

		SDL_Texture *texture = ctx->inst->texture(voice_type_icon(type));
		ctx->draw(DrawTexture{
			.texture = texture,
			.dst_rect = button_bounds,
			.tint = ctx->theme->fg,
		});

		bool pressed = button(ctx, id, button_bounds);
		if (pressed && channel.voice.type != type) {
			Voice new_voice = channel.voice;
			new_voice.type = type;
			channel.update_voice(&ctx->inst->project(), new_voice);
		}
		if (should_show_tooltip(*ctx->state, id)) {
			tooltip(
				ctx,
				button_bounds.x + button_bounds.w / 2,
				button_bounds.y + button_bounds.h + spacing_base,
				voice_type_name(type)
			);
		}

		voice_button_x += voice_button_size + spacing_base * 2;
	}

	y += voice_button_size + spacing_base * 2;

	ctx->draw(ctx->make_text(
		ctx->prg->ui_font(),
		"Volume:",
		SDL_Point{int(bounds.x + padding), int(y)},
		ctx->theme->fg
	));

	y += float(TTF_GetFontHeight(ctx->prg->ui_font())) + spacing_base;

	const auto volume_slider_id = UNIQUE_ID;
	constexpr int volume_envelope_toggle_size = 24;
	static const auto volume_envelope_toggle_id = UNIQUE_ID;
	SDL_FRect volume_bounds{
		bounds.x + padding,
		y,
		bounds.w - volume_envelope_toggle_size - padding * 2 - spacing_base,
		button_size_normal,
	};
	SDL_FRect volume_envelope_toggle_bounds{
		volume_bounds.x + volume_bounds.w + spacing_base,
		y + (volume_bounds.h - volume_envelope_toggle_size) / 2,
		volume_envelope_toggle_size,
		volume_envelope_toggle_size
	};

	int volume = slider(ctx, volume_slider_id, volume_bounds, channel.voice.volume, 1, 100, 5, "%");
	if (ctx->state->active != volume_slider_id && volume != channel.voice.volume) {
		Voice new_voice = channel.voice;
		new_voice.volume = std::uint8_t(volume);
		channel.update_voice(&ctx->inst->project(), new_voice);
	}

	ResID set_envelope_icon = _active_editor == ActiveEditor::volume_envelope ? ResID::icon_set_envelope_done : ResID::icon_set_envelope;
	ctx->draw(DrawTexture{
		.texture = ctx->inst->texture(set_envelope_icon),
		.src_rect = {},
		.dst_rect = volume_envelope_toggle_bounds,
	});
	bool volume_envelope_toggled = button(ctx, volume_envelope_toggle_id, volume_envelope_toggle_bounds);
	if (volume_envelope_toggled) {
		toggle_active_editor(ActiveEditor::volume_envelope);
	}
	if (should_show_tooltip(*ctx->state, volume_envelope_toggle_id)) {
		std::string_view text = _active_editor == ActiveEditor::volume_envelope ? "Done" : "Set Envelope...";
		tooltip(
			ctx,
			volume_envelope_toggle_bounds.x + volume_envelope_toggle_bounds.w / 2,
			volume_envelope_toggle_bounds.y + volume_envelope_toggle_bounds.h + spacing_base,
			text
		);
	}

	y += button_size_normal + spacing_base;

	if (_active_editor == ActiveEditor::volume_envelope) {
		SDL_FRect volume_envelope_bounds{bounds.x + padding, y, bounds.w - padding * 2, 160};
		auto new_envelope = _envelope.show(ctx, volume_envelope_bounds, channel.voice.volume_envelope);
		if (new_envelope.has_value()) {
			Voice new_voice = channel.voice;
			new_voice.volume_envelope = new_envelope.value();
			channel.update_voice(&ctx->inst->project(), new_voice);
		}

		y += volume_envelope_bounds.h + spacing_base;
	}
	y += spacing_base;

	if (channel.voice.type == VoiceType::pulse) {
		ctx->draw(ctx->make_text(
			ctx->prg->ui_font(),
			"Duty Cycle:",
			SDL_Point{int(bounds.x + padding), int(y)},
			ctx->theme->fg
		));

		y += float(TTF_GetFontHeight(ctx->prg->ui_font())) + spacing_base;

		static const auto duty_cycle_slider_id = UNIQUE_ID;
		SDL_FRect duty_cycle_bounds{bounds.x + padding, y, bounds.w - padding * 2, button_size_normal};
		int duty_cycle = slider(ctx, duty_cycle_slider_id, duty_cycle_bounds, channel.voice.duty_cycle, 1, 50, 5, "%");

		// HACK: apply on release
		if (ctx->state->active != duty_cycle_slider_id && duty_cycle != channel.voice.duty_cycle) {
			Voice new_voice = channel.voice;
			new_voice.duty_cycle = std::uint8_t(duty_cycle);
			channel.update_voice(&ctx->inst->project(), new_voice);
		}

		y += button_size_normal + spacing_base * 2;
	}

	bool delete_pressed = text_button(
		ctx,
		UNIQUE_ID,
		SDL_FRect{
			bounds.x + padding,
			y,
			100,
			button_size_normal,
		},
		"Delete Channel",
		project.channels().size() > 1,
		ButtonPalette::danger(*ctx->theme)
	);
	if (delete_pressed) {
		ctx->inst->project().delete_channel(project.active_channel_index());
	}

	ctx->draw(DrawFilledRect{
		.rect = bounds,
		.color = ctx->theme->bg_alt,
	});
}

void SidePane::toggle_active_editor(ActiveEditor editor) {
	if (_active_editor != editor) {
		_active_editor = editor;
	} else {
		_active_editor = ActiveEditor::none;
	}
}
} // namespace seq::editor::ui
