#include <algorithm>
#include <cstddef>
#include <limits>
#include <span>

#include <SDL3/SDL.h>
#include <SDL3_ttf/SDL_ttf.h>
#include <fmt/base.h>
#include <fmt/format.h>

#include "../editor.hpp"
#include "preferences.hpp"
#include "src/platform/platform.hpp"
#include "theme.hpp"
#include "toolbar.hpp"
#include "ui.hpp"

namespace seq::editor::ui {
#define UNIQUE_ID UNIQUE_SEQ_EDITOR_UI_ID

struct Toolbar::Layout {
	SDL_Rect bounds;
	int x = 0;
};

static bool toolbar_button(Context *ctx, Toolbar::Layout *layout, ID id, SDL_Texture *icon, std::string_view tooltip_text = "", bool enabled = true) {
	SDL_Rect bounds{
		layout->bounds.x + layout->x,
		layout->bounds.y,
		layout->bounds.h,
		layout->bounds.h,
	};
	layout->x += bounds.w;

	SDL_Color tint{255, 255, 255, 255};
	if (!enabled) {
		tint.a = 100;
	}

	ctx->draw(DrawTexture{
		.texture = icon,
		.dst_rect = bounds,
		.tint = tint,
	});

	bool triggered = button(ctx, id, bounds, enabled);

	if (!tooltip_text.empty() && should_show_tooltip(*ctx->state, id)) {
		tooltip(
			ctx,
			bounds.x + bounds.w / 2,
			bounds.y + bounds.h + spacing_small,
			tooltip_text
		);
	}

	return triggered;
}

static bool toolbar_dropdown(Context *ctx, Toolbar::Layout *layout, ID id, bool enabled) {
	constexpr int icon_size = 16;
	SDL_Rect bounds{
		layout->bounds.x + layout->x,
		layout->bounds.y,
		icon_size,
		layout->bounds.h,
	};
	layout->x += bounds.w;

	SDL_Color tint = ctx->theme->fg;
	if (!enabled) {
		tint.a = 100;
	}

	static Program::TextureRef icon_dropdown{"editor/icon_dropdown.png"};
	ctx->draw(DrawTexture{
		.texture = icon_dropdown.get(ctx->prg),
		.dst_rect = SDL_Rect{
			bounds.x,
			bounds.y + (bounds.h - icon_size) / 2,
			bounds.w,
			icon_size,
		},
		.tint = tint,
	});

	return button(ctx, id, bounds, enabled);
}

void Toolbar::clock(Context *ctx, Toolbar::Layout *layout) {
	layout->x += spacing_small;

	static Program::TextureRef icon_clock_digits{"editor/icon_clock_digits.png"};
	std::string time = ctx->prg->active_tab().playhead_time();
	SDL_Texture *texture = icon_clock_digits.get(ctx->prg);

	int start_x = layout->x;
	constexpr int digit_size = 16;

	for (char ch : time) {
		int ch_idx;
		if (ch >= '0' && ch <= '9') {
			ch_idx = ch - '0';
		} else if (ch == ':') {
			ch_idx = 10;
		} else {
			continue;
		}

		SDL_Rect src_rect{ch_idx * texture->h, 0, texture->h, texture->h};
		if (src_rect.x + src_rect.w > texture->w) {
			// truncate if texture lacks enough data
			src_rect.w = texture->w - src_rect.x;
		}

		float aspect_ratio = float(src_rect.w) / float(src_rect.h);

		SDL_Rect dst_rect{
			layout->bounds.x + layout->x,
			layout->bounds.y + (layout->bounds.h - digit_size) / 2,
			int(digit_size * aspect_ratio),
			digit_size,
		};

		ctx->draw(DrawTexture{
			.texture = texture,
			.src_rect = src_rect,
			.dst_rect = dst_rect,
			.tint = ctx->theme->fg,
		});

		layout->x += dst_rect.w;
	}

	Tab &tab = ctx->prg->active_tab();
	SDL_Rect bounds{
		layout->bounds.x + start_x,
		layout->bounds.y,
		layout->x - start_x,
		layout->bounds.h,
	};
	ID id = UNIQUE_ID;
	clickable(ctx, id, bounds);
	if (ctx->state->active == id) {
		ctx->set_cursor(SDL_SYSTEM_CURSOR_EW_RESIZE);

		if (!_dragging_clock) {
			_dragging_clock = true;
			_clock_drag_start = ctx->mouse_pos.x;
			_clock_playhead_start = tab.playhead();
		}

		int new_playhead = _clock_playhead_start + ((ctx->mouse_pos.x - _clock_drag_start) * int(tab.project().length()) / (bounds.w * 4));
		new_playhead = std::min(new_playhead, int(tab.project().length()));
		if (ctx->mouse_motion.x != 0 && tab.playhead() != new_playhead) {
			tab.seek(new_playhead);
		}

		tab.piano_roll().scroll_to_playhead();
	} else {
		_dragging_clock = false;
		if (ctx->state->hovered == id) {
			ctx->set_cursor(SDL_SYSTEM_CURSOR_POINTER);
		}
	}

	layout->x += spacing_small;
}

static void toolbar_waveform(Context *ctx, Toolbar::Layout *layout, std::span<SampleInt> samples) {
	layout->x += spacing_small;

	int last_y = -1;
	for (SampleInt sample : samples) {
		auto relative_y = float(sample) / float(std::numeric_limits<SampleInt>::max()) / 2.0F + 0.5F;
		int next_y = layout->bounds.y + int(relative_y * float(layout->bounds.h));
		SDL_Rect rect{};
		rect.x = layout->bounds.x + layout->x;
		rect.w = 1;
		if (last_y == -1) {
			rect.y = next_y;
			rect.h = 1;
		} else if (last_y < next_y) {
			rect.y = last_y;
			rect.h = next_y - last_y + 1;
		} else {
			rect.y = next_y;
			rect.h = last_y - next_y + 1;
		}
		ctx->draw(DrawFilledRect{rect, ctx->theme->fg});
		last_y = next_y;

		++layout->x;
	}

	layout->x += spacing_small;
}

static void toolbar_separator(Context *ctx, Toolbar::Layout *layout) {
	layout->x += spacing_small;

	ctx->draw(
		DrawFilledRect{
			SDL_Rect{
				layout->bounds.x + layout->x,
				layout->bounds.y + spacing_small,
				1,
				layout->bounds.h - spacing_small * 2,
			},
			ctx->theme->fg_faded,
		}
	);

	layout->x += spacing_small;
}

static void recents_overlay(Context *ctx, SDL_Point pos) {
	const Config &config = ctx->prg->config();
	static const ID menu_id = UNIQUE_ID;

	int y = pos.y;

	int index_col_width = 0;
	int filename_col_width = 0;
	int path_col_width = 0;

	auto format_index = [](std::size_t idx) {
		return fmt::format("{}", idx + 1);
	};

	for (std::size_t i = 0; i < config.recent_files.size(); ++i) {
		const std::string &path = config.recent_files[i];
		if (path.empty()) {
			continue;
		}

		std::string index = format_index(i);
		int index_width = ctx->text_width(ctx->ui_font_normal, index);
		if (index_width > index_col_width) {
			index_col_width = index_width;
		}

		std::string_view filename = platform::last_path_segment(path);
		int filename_width = ctx->text_width(ctx->ui_font_normal, filename);
		if (filename_width > filename_col_width) {
			filename_col_width = filename_width;
		}

		int path_width = ctx->text_width(ctx->ui_font_normal, path);
		if (path_width > path_col_width) {
			path_col_width = path_width;
		}
	}

	bool hovering_any = false;
	int font_height = ctx->font_height(ctx->ui_font_normal);
	for (std::size_t i = 0; i < config.recent_files.size(); ++i) {
		const std::string &path = config.recent_files[i];
		if (path.empty()) {
			continue;
		}

		ID id = menu_id;
		id.discrim = i;

		SDL_Rect bounds{
			pos.x,
			y,
			index_col_width + filename_col_width + path_col_width + spacing_small * 4,
			button_size_medium,
		};
		hovering_any = hovering_any || SDL_PointInRect(&ctx->mouse_pos, &bounds);

		ctx->draw(ctx->make_text(
			ctx->ui_font_normal,
			format_index(i),
			SDL_Point{
				bounds.x + spacing_small,
				bounds.y + (bounds.h - font_height) / 2,
			},
			ctx->theme->fg_faded
		));

		ctx->draw(ctx->make_text(
			ctx->ui_font_normal,
			platform::last_path_segment(path),
			SDL_Point{
				bounds.x + spacing_small * 2 + index_col_width,
				bounds.y + (bounds.h - font_height) / 2,
			},
			ctx->theme->fg
		));

		ctx->draw(ctx->make_text(
			ctx->ui_font_normal,
			path,
			SDL_Point{
				bounds.x + spacing_small * 3 + index_col_width + filename_col_width,
				bounds.y + (bounds.h - font_height) / 2,
			},
			ctx->theme->fg_faded
		));

		ButtonPalette palette = ButtonPalette::transparent(*ctx->theme);
		palette.normal = ctx->theme->bg;

		bool pressed = button(ctx, id, bounds, true, palette);
		if (pressed) {
			ctx->prg->open_project(path);
			ctx->state->modal_overlay = nullptr;
		}

		y += button_size_medium;
	}

	if (ctx->button_pressed(SDL_BUTTON_LEFT) && !hovering_any) {
		ctx->state->modal_overlay = nullptr;
	}
}

void Toolbar::show(Context *ctx, SDL_Rect bounds) {
	Toolbar::Layout layout{bounds};

	static Program::TextureRef icon_file_new{"editor/icon_file_new.png"};
	bool new_pressed = toolbar_button(ctx, &layout, UNIQUE_ID, icon_file_new.get(ctx->prg), "New");
	if (new_pressed) {
		ctx->prg->new_tab();
	}

	static Program::TextureRef icon_file_open{"editor/icon_file_open.png"};
	int open_x = layout.x;
	bool open_pressed = toolbar_button(ctx, &layout, UNIQUE_ID, icon_file_open.get(ctx->prg), "Open...");
	if (open_pressed) {
		ctx->prg->trigger_open();
	}

	if (!ctx->prg->config().recent_files[0].empty()) {
		bool open_dropdown = toolbar_dropdown(ctx, &layout, UNIQUE_ID, true);
		if (open_dropdown) {
			SDL_Point pos{open_x, layout.bounds.y + layout.bounds.h};
			ctx->state->modal_overlay = [pos](Context *ctx) { recents_overlay(ctx, pos); };
		}
	}

	static Program::TextureRef icon_file_save{"editor/icon_file_save.png"};
	static Program::TextureRef icon_file_save_as{"editor/icon_file_save_as.png"};
	bool unsaved = ctx->prg->active_project().has_unsaved_changes();
	bool save_as = ctx->key_held(SDL_SCANCODE_LSHIFT);
	SDL_Texture *save_icon = save_as ? icon_file_save_as.get(ctx->prg) : icon_file_save.get(ctx->prg);
	std::string_view save_text = save_as ? "Save As..." : "Save";
	if (save_as) {
		save_text = "Save As...";
	} else {
		save_text = unsaved ? "Save" : "(Already Saved)";
	}
	bool save_pressed = toolbar_button(ctx, &layout, UNIQUE_ID, save_icon, save_text, unsaved || save_as);
	if (save_pressed) {
		if (save_as) {
			ctx->prg->trigger_save_as();
		} else {
			ctx->prg->trigger_save();
		}
	}

	static Program::TextureRef icon_file_export{"editor/icon_file_export.png"};
	bool export_pressed = toolbar_button(ctx, &layout, UNIQUE_ID, icon_file_export.get(ctx->prg), "Export...");
	if (export_pressed) {
		ctx->prg->trigger_export();
	}

	static Program::TextureRef icon_undo{"editor/icon_undo.png"};
	bool undo_pressed = toolbar_button(
		ctx, &layout,
		UNIQUE_ID,
		icon_undo.get(ctx->prg),
		ctx->prg->active_project().can_undo() ? "Undo" : "(Nothing to Undo)",
		ctx->prg->active_project().can_undo()
	);
	if (undo_pressed) {
		ctx->prg->active_project().undo();
	}

	static Program::TextureRef icon_redo{"editor/icon_redo.png"};
	bool redo_pressed = toolbar_button(
		ctx, &layout,
		UNIQUE_ID,
		icon_redo.get(ctx->prg),
		ctx->prg->active_project().can_redo() ? "Redo" : "(Nothing to Redo)",
		ctx->prg->active_project().can_redo()
	);
	if (redo_pressed) {
		ctx->prg->active_project().redo();
	}

	toolbar_separator(ctx, &layout);

	static Program::TextureRef icon_preferences{"editor/icon_preferences.png"};
	int preferences_x = layout.x;
	bool preferences_pressed = toolbar_button(
		ctx, &layout,
		UNIQUE_ID,
		icon_preferences.get(ctx->prg),
		"Preferences"
	);
	if (preferences_pressed) {
		ctx->state->modal_dialog = Preferences{preferences_x, layout.bounds.y + layout.bounds.h};
	}

	toolbar_separator(ctx, &layout);

	static Program::TextureRef icon_pause{"editor/icon_pause.png"};
	static Program::TextureRef icon_play{"editor/icon_play.png"};
	SDL_Texture *play_pause_icon = ctx->prg->active_tab().playing() ? icon_pause.get(ctx->prg) : icon_play.get(ctx->prg);
	std::string_view play_pause_text = ctx->prg->active_tab().playing() ? "Pause" : "Play";
	bool play_pause_pressed = toolbar_button(ctx, &layout, UNIQUE_ID, play_pause_icon, play_pause_text);
	if (play_pause_pressed) {
		if (ctx->prg->active_tab().playing()) {
			ctx->prg->active_tab().pause(ctx->prg->config().reset_playhead_on_pause);
		} else {
			ctx->prg->active_tab().play();
		}
	}

	static Program::TextureRef icon_rewind{"editor/icon_rewind.png"};
	bool can_rewind = ctx->prg->active_tab().playing() || ctx->prg->active_tab().playhead_fractional() != 0;
	bool rewind_pressed = toolbar_button(
		ctx, &layout,
		UNIQUE_ID,
		icon_rewind.get(ctx->prg),
		can_rewind ? "Rewind" : "(Already Rewound)",
		can_rewind
	);
	if (rewind_pressed) {
		ctx->prg->active_tab().pause(false);
		ctx->prg->active_tab().seek(0);
	}

	clock(ctx, &layout);

	toolbar_waveform(ctx, &layout, _sample_scope);

	ctx->draw(DrawFilledRect{
		layout.bounds,
		ctx->theme->bg,
	});
}

void Toolbar::consume_samples(std::span<SampleInt> samples) {
	if (samples.size() < _sample_scope.size()) {
		std::shift_left(
			_sample_scope.begin(),
			_sample_scope.end(),
			samples.size()
		);
		std::copy(
			samples.begin(),
			samples.end(),
			_sample_scope.begin() + _sample_scope.size() - samples.size()
		);
	} else {
		std::copy(
			samples.begin() + samples.size() - _sample_scope.size(),
			samples.begin() + samples.size(),
			_sample_scope.begin()
		);
	}
}
} // namespace seq::editor::ui
