#include <algorithm>
#include <cassert>

#include <SDL3/SDL.h>
#include <SDL3_ttf/SDL_ttf.h>
#include <fmt/base.h>
#include <fmt/format.h>

#include "../editor.hpp"
#include "../resources.hpp"
#include "sequence_properties.hpp"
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
	case VoiceType::custom_waveform:
		return ResID::icon_wave_custom;
	}

	assert(false && "invalid VoiceType encountered");
}

static bool envelope_toggle(Context *ctx, ID id, SDL_Rect bounds, bool active) {
	ResID icon = active ? ResID::icon_set_envelope_done : ResID::icon_set_envelope;
	ctx->draw(DrawTexture{
		.texture = ctx->prg->texture(icon),
		.src_rect = {},
		.dst_rect = bounds,
	});
	bool result = button(ctx, id, bounds);
	if (should_show_tooltip(*ctx->state, id)) {
		std::string_view text = active ? "Done" : "Set Envelope...";
		tooltip(
			ctx,
			bounds.x + bounds.w / 2,
			bounds.y + bounds.h + spacing_small,
			text
		);
	}

	return result;
}

constexpr int envelope_editor_height = 160;

void SidePane::show(Context *ctx, SDL_Rect bounds) {
	SDL_Rect inner_bounds{
		bounds.x + spacing_medium,
		bounds.y + spacing_medium,
		bounds.w - spacing_medium * 2,
		bounds.h - spacing_medium * 2,
	};

	int y = 0;

	int project_label_height = std::max(ctx->font_height(ctx->ui_font_large), button_size_medium);

	std::string_view project_name = ctx->prg->active_project().display_filename_without_extension();
	ctx->draw(ctx->make_text(
		ctx->ui_font_large,
		project_name,
		SDL_Point{
			inner_bounds.x,
			inner_bounds.y + y + (project_label_height - ctx->font_height(ctx->ui_font_large)) / 2,
		},
		ctx->theme->fg
	));
	int project_name_width = ctx->text_width(ctx->ui_font_large, project_name);

	SDL_Rect properties_bounds{
		inner_bounds.x + project_name_width + spacing_small,
		inner_bounds.y + y + (project_label_height - button_size_medium) / 2,
		button_size_medium,
		button_size_medium,
	};

	ctx->draw(DrawTexture{
		.texture = ctx->prg->texture(ResID::icon_properties),
		.dst_rect = properties_bounds,
	});

	ID properties_id = UNIQUE_ID;
	bool properties_clicked = button(ctx, properties_id, properties_bounds);
	if (properties_clicked) {
		ctx->state->modal_dialog = SequencePropertiesEditor{
			inner_bounds.x,
			inner_bounds.y + y + project_label_height
		};
	}
	if (should_show_tooltip(*ctx->state, properties_id)) {
		tooltip(
			ctx,
			properties_bounds.x + properties_bounds.w / 2,
			properties_bounds.y + properties_bounds.h + spacing_small,
			"Properties"
		);
	}

	y += project_label_height + spacing_medium;

	ctx->draw(DrawFilledRect{
		.rect = SDL_Rect{
			inner_bounds.x,
			inner_bounds.y + y,
			inner_bounds.w,
			1,
		},
		.color = ctx->theme->fg_faded,
	});

	y += spacing_medium;

	ctx->draw(ctx->make_text(
		ctx->ui_font_large,
		"Channels",
		SDL_Point{inner_bounds.x, inner_bounds.y + y},
		ctx->theme->fg
	));

	y += ctx->font_height(ctx->ui_font_large) + spacing_small;

	Project &project = ctx->prg->active_project();
	int ui_font_height = ctx->font_height(ctx->ui_font_normal);

	for (std::size_t i = 0; i < project.channels().size(); ++i) {
		SDL_Rect channel_bounds{
			inner_bounds.x,
			inner_bounds.y + y,
			inner_bounds.w,
			button_size_large,
		};

		ProjectChannel &channel = project.channels()[i];

		if (project.active_channel_index() == i) {
			ctx->draw(DrawStrokedRect{
				.rect = channel_bounds,
				.color = ctx->theme->fg_faded,
			});
		}

		SDL_Texture *channel_icon = ctx->prg->texture(voice_type_icon(channel.voice.type));
		ctx->draw(DrawTexture{
			.texture = channel_icon,
			.dst_rect = SDL_Rect{
				channel_bounds.x,
				channel_bounds.y,
				channel_bounds.h,
				channel_bounds.h,
			},
			.tint = ctx->theme->fg,
		});

		int button_offset = (channel_bounds.h - button_size_medium) / 2;

		SDL_Rect mute_bounds{
			channel_bounds.x + channel_bounds.w - button_size_medium - button_offset,
			channel_bounds.y + button_offset,
			button_size_medium,
			button_size_medium,
		};

		SDL_Texture *mute_icon = ctx->prg->texture(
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
				mute_bounds.y + mute_bounds.h + spacing_small,
				channel.muted ? "Unmute" : "Mute"
			);
		}

		SDL_Rect ghost_bounds{
			channel_bounds.x + channel_bounds.w - button_size_medium - button_offset - button_size_medium - spacing_small,
			channel_bounds.y + button_offset,
			button_size_medium,
			button_size_medium,
		};

		SDL_Texture *ghost_icon = ctx->prg->texture(
			channel.ghost_notes
				? ResID::icon_channel_ghost_notes_on
				: ResID::icon_channel_ghost_notes_off
		);
		ctx->draw(DrawTexture{
			.texture = ghost_icon,
			.dst_rect = ghost_bounds,
		});

		ID ghost_id = UNIQUE_ID;
		ghost_id.discrim = i;
		bool ghost_pressed = button(ctx, ghost_id, ghost_bounds);
		if (ghost_pressed) {
			channel.ghost_notes = !channel.ghost_notes;
		}
		if (should_show_tooltip(*ctx->state, ghost_id)) {
			tooltip(
				ctx,
				ghost_bounds.x + ghost_bounds.w / 2,
				ghost_bounds.y + ghost_bounds.h + spacing_small,
				channel.ghost_notes ? "Hide Translucent Notes" : "Show Translucent Notes"
			);
		}

		std::string text = fmt::format("Channel #{}", i + 1);

		ctx->draw(ctx->make_text(
			ctx->ui_font_normal,
			std::move(text),
			SDL_Point{
				channel_bounds.x + channel_bounds.h + spacing_small,
				inner_bounds.y + y + (channel_bounds.h - ui_font_height) / 2,
			},
			ctx->theme->fg
		));

		ID button_id = UNIQUE_ID;
		button_id.discrim = i;
		bool channel_pressed = button(ctx, button_id, channel_bounds);
		if (channel_pressed) {
			project.set_active_channel(i);
		} else if (
			SDL_PointInRect(&ctx->mouse_pos, &channel_bounds)
			&& ctx->button_pressed(SDL_BUTTON_MIDDLE)
		) {
			if (!project.set_solo_channel(i)) {
				for (ProjectChannel &other_channel : project.channels()) {
					other_channel.muted = false;
				}
			}
		}

		y += channel_bounds.h + spacing_small;
	}

	bool add_channel_pressed = text_button(
		ctx,
		UNIQUE_ID,
		SDL_Rect{
			inner_bounds.x,
			inner_bounds.y + y,
			inner_bounds.w,
			button_size_medium,
		},
		"New Channel",
		true,
		ButtonPalette::transparent(*ctx->theme)
	);
	if (add_channel_pressed) {
		project.create_channel();
		project.set_active_channel(project.channels().size() - 1);
	}

	y += button_size_medium + spacing_medium;

	ctx->draw(DrawFilledRect{
		.rect = SDL_Rect{
			inner_bounds.x,
			inner_bounds.y + y,
			inner_bounds.w,
			1,
		},
		.color = ctx->theme->fg_faded,
	});

	y += spacing_medium;

	ctx->draw(ctx->make_text(
		ctx->ui_font_large,
		"Selected Channel",
		SDL_Point{inner_bounds.x, inner_bounds.y + y},
		ctx->theme->fg
	));

	y += ctx->font_height(ctx->ui_font_large) + spacing_small;

	ProjectChannel &channel = ctx->prg->active_project().active_channel();

	ctx->draw(ctx->make_text(
		ctx->ui_font_normal,
		"Voice:",
		SDL_Point{inner_bounds.x, inner_bounds.y + y},
		ctx->theme->fg
	));

	y += ctx->font_height(ctx->ui_font_normal) + spacing_small;

	int voice_button_x = 0;
	for (VoiceType type : all_voice_types) {
		if (inner_bounds.x + voice_button_x + button_size_large > inner_bounds.x + inner_bounds.w) {
			voice_button_x = 0;
			y += button_size_large + spacing_medium;
		}

		ID id = UNIQUE_ID;
		id.discrim = int(type);

		SDL_Rect button_bounds{
			inner_bounds.x + voice_button_x,
			inner_bounds.y + y,
			button_size_large,
			button_size_large,
		};

		if (channel.voice.type == type) {
			ctx->draw(DrawStrokedRect{
				.rect = button_bounds,
				.color = ctx->theme->fg_faded,
			});
		}

		SDL_Texture *texture = ctx->prg->texture(voice_type_icon(type));
		ctx->draw(DrawTexture{
			.texture = texture,
			.dst_rect = button_bounds,
			.tint = ctx->theme->fg,
		});

		bool pressed = button(ctx, id, button_bounds);
		if (pressed && channel.voice.type != type) {
			Voice new_voice = channel.voice;
			new_voice.type = type;
			channel.update_voice(&ctx->prg->active_project(), new_voice);
		}
		if (should_show_tooltip(*ctx->state, id)) {
			tooltip(
				ctx,
				button_bounds.x + button_bounds.w / 2,
				button_bounds.y + button_bounds.h + spacing_small,
				voice_type_name(type)
			);
		}

		voice_button_x += button_size_large + spacing_medium;
	}

	y += button_size_large + spacing_medium;

	if (channel.voice.type == VoiceType::custom_waveform) {
		SDL_Rect waveform_envelope_bounds{
			inner_bounds.x,
			inner_bounds.y + y,
			inner_bounds.w,
			envelope_editor_height,
		};
		auto new_waveform = _waveform.show(ctx, waveform_envelope_bounds, channel.voice.custom_waveform, EnvelopeEditor::ValueParams{
															 .min = -100,
															 .max = 100,
															 .default_val = 0,
														 });
		if (new_waveform.has_value()) {
			auto new_voice = channel.voice;
			new_voice.custom_waveform = new_waveform.value();
			channel.update_voice(&project, std::move(new_voice));
		}

		y += envelope_editor_height + spacing_small;
	}

	ctx->draw(ctx->make_text(
		ctx->ui_font_normal,
		"Volume:",
		SDL_Point{inner_bounds.x, inner_bounds.y + y},
		ctx->theme->fg
	));

	y += ctx->font_height(ctx->ui_font_normal) + spacing_small;

	ID volume_slider_id = UNIQUE_ID;
	SDL_Rect volume_bounds{
		inner_bounds.x,
		inner_bounds.y + y,
		inner_bounds.w - button_size_medium - spacing_small,
		button_size_medium,
	};

	int volume = slider(ctx, volume_slider_id, volume_bounds, channel.voice.volume, 1, 100, 5, "%");
	if (ctx->state->active != volume_slider_id && volume != channel.voice.volume) {
		Voice new_voice = channel.voice;
		new_voice.volume = std::uint8_t(volume);
		channel.update_voice(&ctx->prg->active_project(), new_voice);
	}

	SDL_Rect volume_envelope_toggle_bounds{
		volume_bounds.x + volume_bounds.w + spacing_small,
		inner_bounds.y + y + (volume_bounds.h - button_size_medium) / 2,
		button_size_medium,
		button_size_medium,
	};
	bool volume_envelope_toggle_pressed = envelope_toggle(ctx, UNIQUE_ID, volume_envelope_toggle_bounds, _active_editor == ActiveEditor::volume_envelope);
	if (volume_envelope_toggle_pressed) {
		toggle_active_editor(ActiveEditor::volume_envelope);
	}

	y += button_size_medium;

	if (_active_editor == ActiveEditor::volume_envelope) {
		y += spacing_small;

		SDL_Rect volume_envelope_bounds{
			inner_bounds.x,
			inner_bounds.y + y,
			inner_bounds.w,
			envelope_editor_height,
		};
		auto new_envelope = _envelope_editor.show(
			ctx,
			volume_envelope_bounds,
			channel.voice.volume_envelope,
			EnvelopeEditor::ValueParams{
				.min = 0,
				.max = 100,
				.default_val = 100,
			}
		);
		if (new_envelope.has_value()) {
			Voice new_voice = channel.voice;
			new_voice.volume_envelope = new_envelope.value();
			channel.update_voice(&ctx->prg->active_project(), std::move(new_voice));
		}

		y += volume_envelope_bounds.h;
	}

	y += spacing_medium;

	if (channel.voice.type == VoiceType::pulse) {
		auto &duty_cycle_envelope = channel.voice.duty_cycle_envelope;

		ctx->draw(ctx->make_text(
			ctx->ui_font_normal,
			"Duty Cycle:",
			SDL_Point{inner_bounds.x, inner_bounds.y + y},
			ctx->theme->fg
		));

		y += ctx->font_height(ctx->ui_font_normal) + spacing_small;

		SDL_Rect duty_cycle_bounds{
			inner_bounds.x,
			inner_bounds.y + y,
			inner_bounds.w - spacing_small - button_size_medium,
			button_size_medium,
		};
		if (duty_cycle_envelope.values.size() == 1) {
			ID duty_cycle_slider_id = UNIQUE_ID;
			int duty_cycle = slider(ctx, duty_cycle_slider_id, duty_cycle_bounds, duty_cycle_envelope.values[0], 1, 50, 5, "%");

			// HACK: apply on release
			if (ctx->state->active != duty_cycle_slider_id && duty_cycle != duty_cycle_envelope.values[0]) {
				Voice new_voice = channel.voice;
				new_voice.duty_cycle_envelope.values = {std::uint8_t(duty_cycle)};
				channel.update_voice(&ctx->prg->active_project(), std::move(new_voice));
			}
		} else {
			ctx->draw(ctx->make_text(
				ctx->ui_font_normal,
				"(set by envelope)",
				SDL_Point{
					duty_cycle_bounds.x,
					duty_cycle_bounds.y + (duty_cycle_bounds.h - ctx->font_height(ctx->ui_font_normal)) / 2,
				},
				ctx->theme->fg
			));
		}

		SDL_Rect duty_cycle_envelope_toggle_bounds{
			inner_bounds.x + inner_bounds.w - button_size_medium,
			inner_bounds.y + y,
			button_size_medium,
			button_size_medium,
		};
		bool duty_cycle_envelope_toggle_pressed = envelope_toggle(ctx, UNIQUE_ID, duty_cycle_envelope_toggle_bounds, _active_editor == ActiveEditor::duty_cycle_envelope);
		if (duty_cycle_envelope_toggle_pressed) {
			toggle_active_editor(ActiveEditor::duty_cycle_envelope);
		}

		y += button_size_medium;

		if (_active_editor == ActiveEditor::duty_cycle_envelope) {
			y += spacing_small;

			SDL_Rect duty_cycle_envelope_bounds{
				inner_bounds.x,
				inner_bounds.y + y,
				inner_bounds.w,
				envelope_editor_height,
			};
			auto new_envelope = _envelope_editor.show(
				ctx,
				duty_cycle_envelope_bounds,
				channel.voice.duty_cycle_envelope,
				EnvelopeEditor::ValueParams{
					.min = 1,
					.max = 50,
					.default_val = 50,
				}
			);
			if (new_envelope.has_value()) {
				Voice new_voice = channel.voice;
				new_voice.duty_cycle_envelope = new_envelope.value();
				channel.update_voice(&ctx->prg->active_project(), new_voice);
			}

			y += duty_cycle_envelope_bounds.h;
		}

		y += spacing_medium;
	}

	ctx->draw(ctx->make_text(
		ctx->ui_font_normal,
		"Absolute Pitch:",
		SDL_Point{inner_bounds.x, inner_bounds.y + y},
		ctx->theme->fg
	));

	y += ctx->font_height(ctx->ui_font_normal) + spacing_small;

	ID pitch_slider_id = UNIQUE_ID;
	SDL_Rect pitch_bounds{
		inner_bounds.x,
		inner_bounds.y + y,
		inner_bounds.w - button_size_medium - spacing_small,
		button_size_medium,
	};
	int pitch = slider(
		ctx,
		pitch_slider_id,
		pitch_bounds,
		channel.voice.pitch_shift,
		Voice::min_pitch_shift,
		Voice::max_pitch_shift,
		5,
		"hz"
	);

	// HACK: apply on release
	if (ctx->state->active != pitch_slider_id && pitch != channel.voice.pitch_shift) {
		Voice new_voice = channel.voice;
		new_voice.pitch_shift = std::int8_t(pitch);
		channel.update_voice(&ctx->prg->active_project(), new_voice);
	}

	SDL_Rect pitch_envelope_toggle_bounds{
		pitch_bounds.x + pitch_bounds.w + spacing_small,
		inner_bounds.y + y + (pitch_bounds.h - button_size_medium) / 2,
		button_size_medium,
		button_size_medium,
	};
	bool pitch_envelope_toggle_pressed = envelope_toggle(ctx, UNIQUE_ID, pitch_envelope_toggle_bounds, _active_editor == ActiveEditor::pitch_envelope);
	if (pitch_envelope_toggle_pressed) {
		toggle_active_editor(ActiveEditor::pitch_envelope);
	}

	y += button_size_medium;

	if (_active_editor == ActiveEditor::pitch_envelope) {
		y += spacing_small;

		SDL_Rect pitch_envelope_bounds{
			inner_bounds.x,
			inner_bounds.y + y,
			inner_bounds.w,
			envelope_editor_height,
		};
		auto new_envelope = _envelope_editor.show(
			ctx,
			pitch_envelope_bounds,
			channel.voice.pitch_envelope,
			EnvelopeEditor::ValueParams{
				.min = Voice::min_pitch_shift,
				.max = Voice::max_pitch_shift,
				.default_val = 0,
			}
		);
		if (new_envelope.has_value()) {
			Voice new_voice = channel.voice;
			new_voice.pitch_envelope = new_envelope.value();
			channel.update_voice(&ctx->prg->active_project(), new_voice);
		}

		y += pitch_envelope_bounds.h + spacing_small;
	}

	y += spacing_medium;

	std::string_view delete_text = "Delete Channel";
	bool delete_pressed = text_button(
		ctx,
		UNIQUE_ID,
		SDL_Rect{
			inner_bounds.x,
			inner_bounds.y + y,
			text_button_width(ctx, delete_text),
			button_size_medium,
		},
		delete_text,
		project.channels().size() > 1,
		ButtonPalette::danger(*ctx->theme)
	);
	if (delete_pressed) {
		ctx->prg->active_project().delete_channel(project.active_channel_index());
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
