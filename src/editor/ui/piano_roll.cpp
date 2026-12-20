#include <algorithm>
#include <cmath>
#include <cstddef>
#include <stdexcept>

#include <SDL3/SDL.h>
#include <SDL3_ttf/SDL_ttf.h>
#include <fmt/format.h>

#include "../editor.hpp"
#include "piano_roll.hpp"
#include "src/core/key.hpp"
#include "src/misc/misc.hpp"
#include "theme.hpp"
#include "ui.hpp"

namespace seq::editor::ui {
constexpr int piano_roll_keys_width = 40;
constexpr int piano_roll_header_height = button_size_small;

static SDL_Rect piano_roll_header_bounds(SDL_Rect bounds) {
	return SDL_Rect{
		bounds.x,
		bounds.y,
		bounds.w,
		piano_roll_header_height,
	};
}

static SDL_Rect piano_roll_grid_bounds(SDL_Rect bounds) {
	return SDL_Rect{
		bounds.x + piano_roll_keys_width,
		bounds.y + piano_roll_header_height,
		bounds.w - piano_roll_keys_width,
		bounds.h - piano_roll_header_height,
	};
}

void PianoRoll::show(Context *ctx, SDL_Rect bounds) {
	SDL_Rect headerless_bounds{
		bounds.x,
		bounds.y + piano_roll_header_height,
		bounds.w,
		bounds.h - piano_roll_header_height,
	};

	update_scroll(ctx, headerless_bounds, piano_roll_grid_bounds(bounds));
	update_header(ctx, piano_roll_header_bounds(bounds), piano_roll_keys_width);

	update_grid(ctx, piano_roll_grid_bounds(bounds));

	render_header(ctx, piano_roll_header_bounds(bounds), piano_roll_keys_width);

	SDL_Rect key_bounds{
		bounds.x,
		bounds.y + piano_roll_header_height,
		piano_roll_keys_width,
		bounds.h - piano_roll_header_height,
	};
	if (ctx->button_pressed(SDL_BUTTON_LEFT) && SDL_PointInRect(&ctx->mouse_pos, &key_bounds)) {
		_should_play_preview_key = true;
	}
	// NOLINTNEXTLINE readability-suspicious-call-argument
	render_keys(ctx, key_bounds, bounds);
	render_grid(ctx, piano_roll_grid_bounds(bounds));

	if (!ctx->button_held(SDL_BUTTON_LEFT)) {
		_should_play_preview_key = false;
	}

	int hovered_row = _floating_note_type == FloatingNoteType::none
		? screen_pos_cell(ctx->mouse_pos, bounds).y
		: _floating_note_row;
	if (_should_play_preview_key && valid_key_index(hovered_row)) {
		replace_preview_key(ctx->prg->preview_channel(), KeyIndex(hovered_row));
	} else {
		clear_preview_key(ctx->prg->preview_channel());
	}
}

void PianoRoll::update_header(Context *ctx, SDL_Rect bounds, int playhead_offset) {
	int seek_col = screen_pos_cell(SDL_Point{ctx->mouse_pos.x - playhead_offset, 0}, bounds).x;
	seek_col = std::clamp(seek_col, 0, _grid_width);

	if (!ctx->button_held(SDL_BUTTON_LEFT)) {
		if (_seeking) {
			ctx->prg->active_tab().seek(seek_col);
		}
		_seeking = false;
	} else if (ctx->button_pressed(SDL_BUTTON_LEFT) && SDL_PointInRect(&ctx->mouse_pos, &bounds)) {
		_seeking = true;
	}

	if (_seeking && !ctx->prg->active_tab().playing()) {
		ctx->prg->active_tab().seek(seek_col);
	}
}

void PianoRoll::update_scroll(Context *ctx, SDL_Rect bounds, SDL_Rect grid_bounds) {
	if (_scroll_to_playhead) {
		_target_x_scroll = int(ctx->prg->active_tab().playhead_fractional() * float(_x_scale)) - grid_bounds.w / 2;
		_scroll_to_playhead = false;
	}

	if (SDL_PointInRect(&ctx->mouse_pos, &bounds)) {
		if (ctx->key_held(SDL_SCANCODE_LCTRL)) {
			auto scale_change = (ctx->mouse_wheel_motion.x + ctx->mouse_wheel_motion.y) * 5;
			if (SDL_PointInRect(&ctx->mouse_pos, &grid_bounds)) {
				int prev_x_scale = _x_scale;
				_x_scale += scale_change;
				_x_scale = std::max(_x_scale, 5);

				auto change_factor = float(_x_scale) / float(prev_x_scale);
				if (change_factor != 1) {
					int mouse_offset = ctx->mouse_pos.x - grid_bounds.x;
					int pivot = _x_scroll + mouse_offset;
					_target_x_scroll = int(float(pivot) * change_factor) - mouse_offset;
					_x_scroll_anim = _target_x_scroll;
				}
			} else {
				int prev_y_scale = _y_scale;
				_y_scale += scale_change;
				_y_scale = std::clamp(_y_scale, 10, 30);

				auto change_factor = float(_y_scale) / float(prev_y_scale);
				if (change_factor != 1) {
					int mouse_offset = grid_bounds.y + grid_bounds.h - 1 - ctx->mouse_pos.y;
					int pivot = _y_scroll + mouse_offset;
					_target_y_scroll = int(float(pivot) * change_factor) - mouse_offset;
					_y_scroll_anim = _target_y_scroll;
				}
			}
		} else {
			int scroll_x = ctx->mouse_wheel_motion.x * 50;
			int scroll_y = ctx->mouse_wheel_motion.y * -50;

			if (ctx->key_held(SDL_SCANCODE_LSHIFT)) {
				_target_x_scroll += scroll_y;
				_target_y_scroll -= scroll_x;
			} else {
				_target_x_scroll += scroll_x;
				_target_y_scroll -= scroll_y;
			}
		}

		if (ctx->button_held(SDL_BUTTON_MIDDLE)) {
			int dx = ctx->mouse_motion.x;
			int dy = ctx->mouse_motion.y;
			// NOTE: bypass animation
			_target_x_scroll -= dx;
			_x_scroll_anim -= dx;
			_target_y_scroll += dy;
			_y_scroll_anim += dy;
		}
	}

	// NOTE: the animated value can go out of bounds too if animation is bypassed (like with middle-click-and-drag)
	auto max_x_scroll = int(_x_scale * ctx->prg->active_project().length());
	if (_resizing_grid) {
		_target_x_scroll = std::max(_target_x_scroll, 0);
		_x_scroll_anim = std::max(_x_scroll_anim, 0.0);
	} else {
		_target_x_scroll = std::clamp(_target_x_scroll, 0, max_x_scroll);
		_x_scroll_anim = std::clamp(_x_scroll_anim, 0.0, double(max_x_scroll));
	}

	auto max_y_scroll = _y_scale * (int(key_index_max) + 1) - bounds.h;
	// NOTE: can't use std::clamp due to constraints
	_target_y_scroll = std::min(std::max(_target_y_scroll, 0), max_y_scroll);
	_y_scroll_anim = std::min(std::max(_y_scroll_anim, 0.0), double(max_y_scroll));

	_x_scroll_anim = ctx->prg->config().smooth_scrolling
		? step_anim(_x_scroll_anim, _target_x_scroll, ctx->delta_time)
		: _target_x_scroll;
	_y_scroll_anim = ctx->prg->config().smooth_scrolling
		? step_anim(_y_scroll_anim, _target_y_scroll, ctx->delta_time)
		: _target_y_scroll;
	_x_scroll = int(std::round(_x_scroll_anim));
	_y_scroll = int(std::round(_y_scroll_anim));
}

static SDL_Rect piano_roll_resize_zone(SDL_Rect bounds, int available_width) {
	constexpr int width = 6;
	return {
		bounds.x + available_width - width / 2,
		bounds.y,
		width,
		bounds.h,
	};
}

static int piano_roll_note_resize_zone(int width) {
	if (width < 20) {
		return 4;
	} else {
		return 8;
	}
}

static SDL_Rect piano_roll_note_resize_zone_left(SDL_Rect note_bounds) {
	int zone = piano_roll_note_resize_zone(note_bounds.w);

	return SDL_Rect{
		note_bounds.x,
		note_bounds.y,
		zone,
		note_bounds.h,
	};
}

static SDL_Rect piano_roll_note_resize_zone_right(SDL_Rect note_bounds) {
	int zone = piano_roll_note_resize_zone(note_bounds.w);

	return SDL_Rect{
		note_bounds.x + note_bounds.w - zone,
		note_bounds.y,
		zone,
		note_bounds.h,
	};
}

void PianoRoll::update_grid(Context *ctx, SDL_Rect bounds) {
	Project &project = ctx->prg->active_project();
	ProjectChannel &channel = project.active_channel();

	if (_resizing_grid) {
		_grid_width = (_x_scroll + (ctx->mouse_pos.x - bounds.x)) / _x_scale;
		_grid_width = std::max(_grid_width, 1);

		if (!ctx->button_held(SDL_BUTTON_LEFT)) {
			_resizing_grid = false;
			project.set_length(_grid_width);
		} else {
			return;
		}
	}

	SDL_Point hovered_cell = screen_pos_cell(ctx->mouse_pos, bounds);

	bool note_hit = false;

	if (!ctx->button_held(SDL_BUTTON_LEFT)) {
		_casting_selection = false;
		if (_selection.w == 1 && _selection.h == 1) {
			_selection = SDL_Rect{};
		}
	}

	if (_casting_selection) {
		if (hovered_cell.x < _cast_selection_origin.x) {
			_selection.x = hovered_cell.x;
			_selection.w = _cast_selection_origin.x - hovered_cell.x + 1;
		} else {
			_selection.x = _cast_selection_origin.x;
			_selection.w = hovered_cell.x - _cast_selection_origin.x + 1;
		}

		if (hovered_cell.y < _cast_selection_origin.y) {
			_selection.y = hovered_cell.y;
			_selection.h = _cast_selection_origin.y - hovered_cell.y + 1;
		} else {
			_selection.y = _cast_selection_origin.y;
			_selection.h = hovered_cell.y - _cast_selection_origin.y + 1;
		}

		clamp_selection(_grid_width - 1);
		return;
	}

	if (ctx->key_combo_pressed(shortcut_paste)) {
		_stamping_clipboard = true;
		_selection = {};
	}

	if (_stamping_clipboard) {
		if (
			!std::holds_alternative<ClipboardNotes>(ctx->prg->clipboard())
			|| ctx->key_pressed(SDL_SCANCODE_ESCAPE)
		) {
			_stamping_clipboard = false;
		} else if (
			SDL_PointInRect(&ctx->mouse_pos, &bounds)
			&& ctx->button_pressed(SDL_BUTTON_LEFT)
		) {
			commit_paste(ctx, hovered_cell);
			// NOTE: wait another frame to avoid extra actions triggering
			// TODO: maybe we should just consume the pressed status?
			return;
		} else {
			return;
		}
	}

	_grid_width = int(project.length());
	int available_width = _grid_width * _x_scale - _x_scroll;

	SDL_Rect resize_zone = piano_roll_resize_zone(bounds, available_width);

	if (
		ctx->button_pressed(SDL_BUTTON_LEFT)
		&& SDL_PointInRect(&ctx->mouse_pos, &resize_zone)
	) {
		_resizing_grid = true;
		return;
	}

	bool cut = ctx->key_combo_pressed(shortcut_cut);

	if (ctx->key_combo_pressed(shortcut_copy) || cut) {
		ctx->prg->copy(ClipboardNotes{
			.selection = _selection,
			.columns = channel.notes_starting_in_rect(_selection),
		});
	}

	if (ctx->key_combo_pressed(shortcut_select_all)) {
		_selection = SDL_Rect{0, 0, _grid_width, int(key_index_max) + 1};
	}

	if (ctx->key_pressed(SDL_SCANCODE_DELETE) || cut) {
		channel.clear_region(&project, _selection);
		_selection = SDL_Rect{};
	}

	for_each_note_col(bounds, _grid_width, [&](int col) {
		ProjectChannel::Column notes = channel.notes_starting_at(col);
		for (const SequenceNote &note : notes) {
			if (note.duration == 0) {
				continue;
			}

			SDL_Rect note_bounds = this->note_bounds(bounds, col, int(note.key), int(note.duration));

			if (!SDL_PointInRect(&ctx->mouse_pos, &bounds) || !SDL_PointInRect(&ctx->mouse_pos, &note_bounds)) {
				continue;
			}

			if (note_hit) {
				continue;
			}
			note_hit = true;

			if (ctx->button_held(SDL_BUTTON_RIGHT)) {
				channel.delete_note(&project, col, note.key);
				continue;
			}

			if (ctx->button_pressed(SDL_BUTTON_LEFT)) {
				SDL_Rect resize_zone_left = piano_roll_note_resize_zone_left(note_bounds);
				SDL_Rect resize_zone_right = piano_roll_note_resize_zone_right(note_bounds);

				SDL_Point note_cell{col, int(note.key)};
				bool touching_selection = SDL_PointInRect(&note_cell, &_selection);
				if (!touching_selection) {
					_selection = SDL_Rect{};
					_should_play_preview_key = true;

					if (SDL_PointInRect(&ctx->mouse_pos, &resize_zone_left)) {
						_floating_note_type = FloatingNoteType::resize;
						_floating_note_col = col + note.duration - 1;
						_floating_note_row = int(note.key);
					} else if (SDL_PointInRect(&ctx->mouse_pos, &resize_zone_right)) {
						_floating_note_type = FloatingNoteType::resize;
						_floating_note_col = col;
						_floating_note_row = int(note.key);
					} else {
						_floating_note_type = FloatingNoteType::move;
						_floating_note_col = col;
						_floating_note_row = int(note.key);
						_floating_note_extent = note.duration - 1;
					}

					_floating_note_source_col = col;
					_floating_note_source_key = note.key;
					_floating_note_drag_origin = hovered_cell.x;
				} else {
					if (
						SDL_PointInRect(&ctx->mouse_pos, &resize_zone_left)
						|| SDL_PointInRect(&ctx->mouse_pos, &resize_zone_right)
					) {
						_selection_drag_mode = SelectionDragMode::resize;
					} else if (ctx->key_held(SDL_SCANCODE_LCTRL)) {
						_selection_drag_mode = SelectionDragMode::clone;
					} else {
						_selection_drag_mode = SelectionDragMode::move;
					}
					_selection_drag_origin = hovered_cell;
				}
			}
		}
	});

	if (
		ctx->button_pressed(SDL_BUTTON_LEFT)
		&& SDL_PointInRect(&ctx->mouse_pos, &bounds)
		&& hovered_cell.x < _grid_width
		&& !note_hit
	) {
		if (ctx->key_held(SDL_SCANCODE_LCTRL)) {
			_casting_selection = true;
			_cast_selection_origin = hovered_cell;
		} else if (_floating_note_type == FloatingNoteType::none) {
			_should_play_preview_key = true;
			_selection = SDL_Rect{};
			_floating_note_type = FloatingNoteType::create;
			_floating_note_col = hovered_cell.x;
			// NOTE: floating_note_y will be updated below
			_floating_note_extent = _last_note_extent;
			_floating_note_extent_changed = false;
		}
	} else if (!ctx->button_held(SDL_BUTTON_LEFT)) {
		commit_floating_note(ctx);
		commit_dragged_selection(ctx);
	}

	switch (_floating_note_type) {
	case FloatingNoteType::none:
		break;
	case FloatingNoteType::create:
		_floating_note_row = hovered_cell.y;
		if (hovered_cell.x != _floating_note_col || _floating_note_extent_changed) {
			_floating_note_extent_changed = true;
			_floating_note_extent = hovered_cell.x - _floating_note_col;
		}
		break;
	case FloatingNoteType::move:
		_floating_note_row = hovered_cell.y;
		_floating_note_col = int(_floating_note_source_col) + (hovered_cell.x - _floating_note_drag_origin);
		_floating_note_col = std::clamp(_floating_note_col, 0, _grid_width - _floating_note_extent - 1);
		break;
	case FloatingNoteType::resize:
		_floating_note_extent = hovered_cell.x - _floating_note_col;
		break;
	}

	if (_floating_note_type == FloatingNoteType::create || _floating_note_type == FloatingNoteType::resize) {
		_floating_note_extent = std::clamp(
			_floating_note_extent,
			-SequenceNote::max_duration - 1,
			SequenceNote::max_duration - 1
		);

		// prevent clipping off the start or end
		_floating_note_extent = std::clamp(
			_floating_note_extent,
			-_floating_note_col,
			_grid_width - _floating_note_col - 1
		);
	}

	if (_selection_drag_mode != SelectionDragMode::none) {
		_selection_drag_offset = SDL_Point{
			hovered_cell.x - _selection_drag_origin.x,
			hovered_cell.y - _selection_drag_origin.y,
		};
	}
}

void PianoRoll::commit_floating_note(Context *ctx) {
	if (_floating_note_type == FloatingNoteType::none) {
		return;
	}

	int abs_floating_note_extent = std::abs(_floating_note_extent);
	_last_note_extent = abs_floating_note_extent;

	if (valid_key_index(_floating_note_row)) {
		int note_start_col = _floating_note_col;
		if (_floating_note_extent < 0) {
			note_start_col += _floating_note_extent;
		}

		SequenceNote note{
			.key = KeyIndex(_floating_note_row),
			.duration = SequenceNote::Duration(abs_floating_note_extent + 1),
		};

		ProjectChannel &channel = ctx->prg->active_project().active_channel();
		if (_floating_note_type == FloatingNoteType::create) {
			channel.create_note(
				&ctx->prg->active_project(),
				note_start_col,
				note
			);
		} else {
			channel.update_note(
				&ctx->prg->active_project(),
				_floating_note_source_col,
				_floating_note_source_key,
				note_start_col,
				note
			);
		}
	}

	_floating_note_type = FloatingNoteType::none;
}

void PianoRoll::commit_dragged_selection(Context *ctx) {
	ProjectChannel &channel = ctx->prg->active_project().active_channel();

	switch (_selection_drag_mode) {
	case SelectionDragMode::none:
		break;
	case SelectionDragMode::move:
	case SelectionDragMode::clone: {
		SDL_Point target{
			_selection.x + _selection_drag_offset.x,
			_selection.y + _selection_drag_offset.y,
		};
		if (_selection_drag_mode == SelectionDragMode::clone) {
			channel.clone_region(&ctx->prg->active_project(), _selection, target);
		} else {
			channel.move_region(&ctx->prg->active_project(), _selection, target);
		}

		_selection.x += _selection_drag_offset.x;
		_selection.y += _selection_drag_offset.y;

		clamp_selection(int(ctx->prg->active_project().length()) - 1);
		break;
	}
	case SelectionDragMode::resize:
		channel.adjust_region_duration(&ctx->prg->active_project(), _selection, _selection_drag_offset.x);
		break;
	}
	_selection_drag_mode = SelectionDragMode::none;
}

void PianoRoll::commit_paste(Context *ctx, SDL_Point cell) {
	if (!_stamping_clipboard) {
		return;
	}
	if (!std::holds_alternative<ClipboardNotes>(ctx->prg->clipboard())) {
		return;
	}

	_stamping_clipboard = false;
	auto clipboard_notes = std::get<ClipboardNotes>(ctx->prg->clipboard());

	Project &project = ctx->prg->active_project();
	ProjectChannel &channel = project.active_channel();

	int middle_row = clipboard_notes.selection.y + clipboard_notes.selection.h / 2;
	channel.overlay_columns(
		&project,
		cell.x - clipboard_notes.selection.w / 2,
		clipboard_notes.columns,
		cell.y - middle_row
	);

	_selection = SDL_Rect{
		cell.x - clipboard_notes.selection.w / 2,
		cell.y - clipboard_notes.selection.h / 2,
		clipboard_notes.selection.w,
		clipboard_notes.selection.h,
	};
	clamp_selection(int(project.length() - 1));
}

void PianoRoll::render_keys(Context *ctx, SDL_Rect bounds, SDL_Rect outer_bounds) {
	ctx->push_clip(bounds);
	misc::ScopeGuard auto_pop_clip{[&] { ctx->pop_clip(); }};

	ProjectChannel &channel = ctx->prg->active_project().active_channel();

	for_each_row(bounds, [&](int y, int row) {
		if (!valid_key_index(row)) {
			return;
		}

		auto key_idx = KeyIndex(row);
		const Key &key = key_by_index(key_idx);

		SDL_Rect key_rect{bounds.x, y, bounds.w, _y_scale};

		TTF_Text *text = make_key_text(ctx, key_idx, key);
		int font_height = ctx->font_height(ctx->ui_font_normal);

		SDL_Color key_fg_color;
		if (key.is_sharp()) {
			key_fg_color = ctx->theme->piano_key;
		} else {
			key_fg_color = ctx->theme->piano_key_sharp;
		}

		ctx->draw(DrawText{
			text,
			SDL_Point{
				key_rect.x + 3,
				key_rect.y + ((key_rect.h - font_height) / 2),
			},
			key_fg_color,
		});

		bool hovered = (SDL_PointInRect(&ctx->mouse_pos, &outer_bounds) || _playing_preview_key)
			&& ctx->mouse_pos.y >= key_rect.y && ctx->mouse_pos.y < key_rect.y + key_rect.h;

		if (channel.state.key_playing(key_idx)) {
			SDL_Color note_color = ctx->theme->piano_roll_note(
				ctx->prg->active_project().active_channel().props().color
			);
			note_color.a = std::uint8_t(note_color.a * 0.7);
			ctx->draw(DrawFilledRect{key_rect, note_color});
		}

		SDL_Color key_bg_color;
		if (key.is_sharp()) {
			if (hovered) {
				key_bg_color = ctx->theme->piano_key_sharp_hover;
			} else {
				key_bg_color = ctx->theme->piano_key_sharp;
			}
		} else {
			if (hovered) {
				key_bg_color = ctx->theme->piano_key_hover;
			} else {
				key_bg_color = ctx->theme->piano_key;
			}
		}
		ctx->draw(DrawFilledRect{
			key_rect,
			key_bg_color,
		});
	});
}

void PianoRoll::render_header(Context *ctx, SDL_Rect bounds, int playhead_offset) const {
	int seek_col = screen_pos_cell(SDL_Point{ctx->mouse_pos.x - playhead_offset, 0}, bounds).x;
	seek_col = std::clamp(seek_col, 0, _grid_width);

	float playhead_pos = _seeking ? float(seek_col) : ctx->prg->active_tab().playhead_fractional();

	int playhead_x = playhead_offset + this->playhead_x(playhead_pos);

	static Program::TextureRef icon_playhead_stem{"editor/icon_playhead_stem.png"};
	ctx->draw(DrawTexture{
		.texture = icon_playhead_stem.get(ctx->prg),
		.dst_rect = SDL_Rect{bounds.x + playhead_x - bounds.h / 2, bounds.y, bounds.h, bounds.h},
		.tint = ctx->theme->playhead,
	});

	ctx->draw(DrawFilledRect{bounds, ctx->theme->piano_roll_header});
}

void PianoRoll::render_grid(Context *ctx, SDL_Rect bounds) {
	// TODO: split this into separate methods
	// (there isn't much value in having most of the rendering logic in one big function in this case)

	ctx->push_clip(bounds);
	misc::ScopeGuard auto_pop_clip{[&] { ctx->pop_clip(); }};

	ProjectChannel &channel = ctx->prg->active_project().active_channel();

	int available_width = _x_scale * _grid_width - _x_scroll;

	// playhead line

	auto draw_playhead = [&](float x, SDL_Color color) {
		constexpr int playhead_thickness = 1;
		int playhead_x = this->playhead_x(x);

		if (playhead_x + playhead_thickness >= 0) {
			SDL_Rect playhead_bounds{
				bounds.x + playhead_x - playhead_thickness,
				bounds.y,
				playhead_thickness * 2,
				bounds.h,
			};
			ctx->draw(DrawFilledRect{playhead_bounds, color});
		}
	};

	if (ctx->prg->active_tab().playing()) {
		draw_playhead(ctx->prg->active_tab().playhead_fractional(), ctx->theme->playhead_line);
	}

	if (_seeking) {
		int seek_col = screen_pos_cell(ctx->mouse_pos, bounds).x;
		seek_col = std::clamp(seek_col, 0, _grid_width);

		SDL_Color line_color = ctx->theme->playhead_line;
		line_color.a /= 2;
		draw_playhead(float(seek_col), line_color);
	}

	// resize line
	int resize_x = bounds.x + available_width;

	SDL_Rect resize_zone = piano_roll_resize_zone(bounds, available_width);
	bool hovering_resize_zone = SDL_PointInRect(&ctx->mouse_pos, &resize_zone) || _resizing_grid;
	if (hovering_resize_zone) {
		ctx->set_cursor(SDL_SYSTEM_CURSOR_EW_RESIZE);
	}

	int resize_width = hovering_resize_zone ? 4 : 2;
	ctx->draw(DrawFilledRect{
		SDL_Rect{resize_x - resize_width / 2, bounds.y, resize_width, bounds.h},
		ctx->theme->piano_roll_resize_grip,
	});

	// selection

	if (_casting_selection) {
		ctx->set_cursor(SDL_SYSTEM_CURSOR_CROSSHAIR);
	} else if (
		_selection_drag_mode == SelectionDragMode::move
		|| _selection_drag_mode == SelectionDragMode::clone
	) {
		ctx->set_cursor(SDL_SYSTEM_CURSOR_MOVE);
	} else if (_selection_drag_mode == SelectionDragMode::resize) {
		ctx->set_cursor(SDL_SYSTEM_CURSOR_EW_RESIZE);
	}

	if (_selection.w != 0 && _selection.h != 0) {
		SDL_Point selection_pos{_selection.x, _selection.y};
		if (_selection_drag_mode == SelectionDragMode::move || _selection_drag_mode == SelectionDragMode::clone) {
			selection_pos.x += _selection_drag_offset.x;
			selection_pos.y += _selection_drag_offset.y;
		}

		SDL_Rect selection_rect{
			bounds.x + selection_pos.x * _x_scale - _x_scroll,
			bounds.y + bounds.h - selection_pos.y * _y_scale + _y_scroll,
			_selection.w * _x_scale,
			_selection.h * -_y_scale,
		};
		selection_rect.x += 1;
		selection_rect.w -= 1;
		selection_rect.h += 1;

		ctx->draw(DrawFilledRect{selection_rect, ctx->theme->selection});
	}

	// floating note

	if (_floating_note_type != FloatingNoteType::none) {
		int note_start_col = _floating_note_col;
		if (_floating_note_extent < 0) {
			note_start_col += _floating_note_extent;
		}

		SDL_Rect note_bounds = this->note_bounds(bounds, note_start_col, _floating_note_row, std::abs(_floating_note_extent) + 1);

		bool left_handle_active = false;
		bool right_handle_active = false;
		if (_floating_note_type == FloatingNoteType::resize) {
			left_handle_active = _floating_note_extent < 0;
			right_handle_active = _floating_note_extent > 0;
		}

		render_note(
			ctx,
			note_bounds,
			NoteRenderParams{
				.row = _floating_note_row,
				.active = true,
				.left_handle_active = left_handle_active,
				.right_handle_active = right_handle_active,
			}
		);
	}

	switch (_floating_note_type) {
	case FloatingNoteType::none:
		break;
	case FloatingNoteType::create:
		ctx->set_cursor(SDL_SYSTEM_CURSOR_EW_RESIZE);
		break;
	case FloatingNoteType::move:
		ctx->set_cursor(SDL_SYSTEM_CURSOR_MOVE);
		break;
	case FloatingNoteType::resize:
		ctx->set_cursor(SDL_SYSTEM_CURSOR_EW_RESIZE);
		break;
	}

	// stamped notes

	if (_stamping_clipboard && SDL_PointInRect(&ctx->mouse_pos, &bounds)) {
		ctx->set_cursor(SDL_SYSTEM_CURSOR_MOVE);

		SDL_Point hovered_cell = this->screen_pos_cell(ctx->mouse_pos, bounds);

		assert(std::holds_alternative<ClipboardNotes>(ctx->prg->clipboard()));
		const auto &clipboard_notes = std::get<ClipboardNotes>(ctx->prg->clipboard());

		int middle_row = clipboard_notes.selection.y + clipboard_notes.selection.h / 2;
		int row_offset = hovered_cell.y - middle_row;
		for (std::size_t col = 0; col < clipboard_notes.columns.size(); ++col) {
			const auto &notes = clipboard_notes.columns[col];

			for (const SequenceNote &note : notes) {
				if (note.duration == 0) {
					continue;
				}

				int row = int(note.key) + row_offset;
				SDL_Rect note_bounds = this->note_bounds(
					bounds,
					int(col) + hovered_cell.x - clipboard_notes.selection.w / 2,
					row,
					note.duration
				);

				if (note_bounds.x + note_bounds.w < 0) {
					continue;
				}

				if (note_bounds.y + note_bounds.h < bounds.y) {
					continue;
				}

				if (note_bounds.y > bounds.y + bounds.h) {
					continue;
				}

				render_note(
					ctx,
					note_bounds,
					NoteRenderParams{
						.row = int(note.key) + row_offset,
						.active = false,
						.opacity = 0.5,
					}
				);
			}
		}
	}

	// grid notes

	if (
		_selection_drag_mode == SelectionDragMode::move
		|| _selection_drag_mode == SelectionDragMode::clone
	) {
		// TODO: optimise this more (if it needs it for big selections)
		for (int col = _selection.x; col < _selection.x + _selection.w; ++col) {
			ProjectChannel::Column notes = channel.notes_starting_at(col);

			for (const SequenceNote &note : notes) {
				if (note.duration == 0) {
					continue;
				}

				if (int(note.key) < _selection.y || int(note.key) >= _selection.y + _selection.h) {
					continue;
				}

				SDL_Rect note_bounds = this->note_bounds(bounds, col + _selection_drag_offset.x, int(note.key) + _selection_drag_offset.y, note.duration);

				if (note_bounds.x + note_bounds.w < 0) {
					continue;
				}

				if (note_bounds.y + note_bounds.h < bounds.y) {
					continue;
				}

				if (note_bounds.y > bounds.y + bounds.h) {
					continue;
				}

				render_note(
					ctx,
					note_bounds,
					NoteRenderParams{
						.row = int(note.key) + _selection_drag_offset.y,
						.active = true,
					}
				);
			}
		}
	}

	bool note_hit = false;
	for_each_note_col(bounds, ctx->prg->active_project().length(), [&](int col) {
		ProjectChannel::Column notes = channel.notes_starting_at(col);

		for (const SequenceNote &note : notes) {
			if (note.duration == 0) {
				continue;
			}

			SDL_Point note_cell{col, int(note.key)};
			bool touching_selection = SDL_PointInRect(&note_cell, &_selection);
			if (touching_selection && _selection_drag_mode == SelectionDragMode::move) {
				continue;
			}

			int width = note.duration;
			if (touching_selection && _selection_drag_mode == SelectionDragMode::resize) {
				width += _selection_drag_offset.x;
				width = std::clamp<int>(width, 1, SequenceNote::max_duration);
			}
			SDL_Rect note_bounds = this->note_bounds(bounds, col, int(note.key), width);

			if (note_bounds.x + note_bounds.w < 0) {
				continue;
			}

			if (note_bounds.y + note_bounds.h < bounds.y) {
				continue;
			}

			if (note_bounds.y > bounds.y + bounds.h) {
				continue;
			}

			if (_floating_note_type != FloatingNoteType::none && _floating_note_type != FloatingNoteType::create) {
				if (_floating_note_source_col == std::size_t(col) && _floating_note_source_key == note.key) {
					continue;
				}
			}

			bool active = !_casting_selection && SDL_PointInRect(&ctx->mouse_pos, &bounds) && SDL_PointInRect(&ctx->mouse_pos, &note_bounds);
			if (active) {
				note_hit = true;
			}

			SDL_Rect resize_zone_left = piano_roll_note_resize_zone_left(note_bounds);
			SDL_Rect resize_zone_right = piano_roll_note_resize_zone_right(note_bounds);

			bool left_handle_active = !_casting_selection
				&& SDL_PointInRect(&ctx->mouse_pos, &bounds)
				&& SDL_PointInRect(&ctx->mouse_pos, &resize_zone_left);
			bool right_handle_active = !_casting_selection
				&& SDL_PointInRect(&ctx->mouse_pos, &bounds)
				&& SDL_PointInRect(&ctx->mouse_pos, &resize_zone_right);

			if (left_handle_active || right_handle_active) {
				ctx->set_cursor(SDL_SYSTEM_CURSOR_EW_RESIZE);
			} else if (active) {
				ctx->set_cursor(SDL_SYSTEM_CURSOR_MOVE);
			}
			render_note(
				ctx,
				note_bounds,
				NoteRenderParams{
					.row = int(note.key),
					.active = touching_selection || active,
					.left_handle_active = left_handle_active,
					.right_handle_active = right_handle_active,
				}
			);
		}
	});

	// ghost notes
	for_each_note_col(bounds, ctx->prg->active_project().length(), [&](int col) {
		for (const auto &other_channel : ctx->prg->active_project().channels()) {
			if (&other_channel == &channel) {
				continue;
			}
			if (!other_channel.ghost_notes) {
				continue;
			}

			ProjectChannel::Column ghost_notes = other_channel.notes_starting_at(col);
			for (const auto &ghost_note : ghost_notes) {
				if (ghost_note.duration == 0) {
					continue;
				}

				SDL_Rect note_bounds = this->note_bounds(bounds, col, int(ghost_note.key), ghost_note.duration);
				if (note_bounds.w == 0) {
					continue;
				}

				note_bounds.x += 1;
				note_bounds.y += 1;
				note_bounds.w -= 1;
				note_bounds.h -= 1;

				SDL_Color note_color = ctx->theme->piano_roll_note(other_channel.props().color);
				note_color.a = std::uint8_t(note_color.a * 0.3);
				ctx->draw(DrawFilledRect{note_bounds, note_color});
			}
		}
	});

	// selection cursor

	if (!note_hit && ctx->key_held(SDL_SCANCODE_LCTRL) && SDL_PointInRect(&ctx->mouse_pos, &bounds)) {
		ctx->set_cursor(SDL_SYSTEM_CURSOR_CROSSHAIR);
	}

	// grid lines

	for_each_col(bounds, [&](int x, int) {
		if (x >= bounds.x) {
			ctx->draw(DrawFilledRect{SDL_Rect{x, bounds.y, 1, bounds.h}, ctx->theme->piano_roll_grid});
		}
	});

	for_each_row(bounds, [&](int y, int row) {
		if (!valid_key_index(row)) {
			return;
		}

		if (y >= bounds.y) {
			ctx->draw(DrawFilledRect{SDL_Rect{bounds.x, y, bounds.w, 1}, ctx->theme->piano_roll_grid});
		}
	});

	ctx->draw(DrawFilledRect{
		SDL_Rect{bounds.x, bounds.y, std::min(bounds.w, available_width), bounds.h},
		ctx->theme->piano_roll_bg,
	});
	ctx->draw(DrawFilledRect{
		bounds,
		ctx->theme->piano_roll_header,
	});
}

void PianoRoll::render_note(Context *ctx, SDL_Rect bounds, NoteRenderParams params) {
	if (bounds.w <= 0) {
		return;
	}

	bounds.x += 1;
	bounds.y += 1;
	bounds.w -= 1;
	bounds.h -= 1;

	constexpr SDL_Color handle_color{0, 0, 0, 100};
	constexpr SDL_Color active_color{255, 255, 255, 255};

	constexpr int handle_padding = 2;
	int handle_width = 3;
	if (bounds.h < 10) {
		handle_width = 2;
	}

	constexpr int min_width_for_label = 34;
	if (valid_key_index(params.row) && bounds.w >= min_width_for_label) {
		auto key_idx = KeyIndex(params.row);
		const Key &key = key_by_index(key_idx);

		TTF_Text *text = make_key_text(ctx, key_idx, key);
		int font_height = ctx->font_height(ctx->ui_font_normal);

		ctx->draw(DrawText{
			text,
			SDL_Point{
				bounds.x + handle_width + handle_padding * 2,
				bounds.y + (bounds.h - font_height) / 2,
			},
			ctx->theme->piano_roll_note_fg,
		});
	}

	if (bounds.w >= handle_padding * 3 + handle_width * 2) {
		SDL_Rect left_handle{
			bounds.x + handle_padding,
			bounds.y + handle_padding,
			handle_width,
			bounds.h - (handle_padding * 2),
		};
		SDL_Rect right_handle = left_handle;
		right_handle.x = bounds.x + bounds.w - handle_padding - handle_width;

		ctx->draw(DrawFilledRect{left_handle, params.left_handle_active ? active_color : handle_color});

		ctx->draw(DrawFilledRect{right_handle, params.right_handle_active ? active_color : handle_color});
	}

	if (params.active) {
		ctx->draw(DrawStrokedRect{bounds, active_color});
	}

	SDL_Color note_color = ctx->theme->piano_roll_note(
		ctx->prg->active_project().active_channel().props().color
	);
	note_color.a = std::uint8_t(float(note_color.a) * params.opacity);
	ctx->draw(DrawFilledRect{bounds, note_color});
}

SDL_Rect PianoRoll::note_bounds(SDL_Rect grid_bounds, int col, int row, int width) const {
	width = std::min(width, _grid_width - col);
	width = std::max(width, 0);
	SDL_Rect result{
		grid_bounds.x + col * _x_scale - _x_scroll,
		grid_bounds.y + grid_bounds.h - _y_scale - row * _y_scale + _y_scroll,
		_x_scale * width,
		_y_scale,
	};

	return result;
}

int PianoRoll::playhead_x(float playhead) const {
	return int(float(_x_scale) * playhead) - _x_scroll;
}

SDL_Point PianoRoll::screen_pos_to_grid_pos(SDL_Point pos, SDL_Rect bounds) const {
	return SDL_Point{
		pos.x - bounds.x + _x_scroll,
		bounds.y + bounds.h - 1 - pos.y + _y_scroll,
	};
}

SDL_Point PianoRoll::screen_pos_cell(SDL_Point pos, SDL_Rect bounds) const {
	return grid_pos_cell(screen_pos_to_grid_pos(pos, bounds));
}

SDL_Point PianoRoll::grid_pos_cell(SDL_Point pos) const {
	return SDL_Point{
		pos.x / _x_scale,
		pos.y / _y_scale,
	};
}

void PianoRoll::clamp_selection(int max_col) {
	if (_selection.x < 0) {
		_selection.w += _selection.x;
		_selection.x = 0;
	}
	if (_selection.x + _selection.w - 1 > max_col) {
		_selection.w = max_col - _selection.x + 1;
	}
	if (_selection.y < 0) {
		_selection.h += _selection.y;
		_selection.y = 0;
	}
	if (_selection.y + _selection.h - 1 > int(key_index_max)) {
		_selection.h = int(key_index_max) - _selection.y + 1;
	}
}

// for_each_col iterates over all the columns in the passed region applying the X scroll.
// T = (int x, int col)
template <typename T>
void PianoRoll::for_each_col(SDL_Rect bounds, const T &func) const {
	int start_x = bounds.x - (_x_scroll % _x_scale);
	int end_x = bounds.x + std::min(bounds.w, (_grid_width * _x_scale) - _x_scroll);
	int col = _x_scroll / _x_scale;
	for (int x = start_x; x < end_x; x += _x_scale, ++col) {
		func(x, col);
	}
}

// for_each_row iterates over all the rows in the passed region applying the Y scroll.
// T = (int y, int row)
template <typename T>
void PianoRoll::for_each_row(SDL_Rect bounds, const T &func) const {
	int start_y = bounds.y + bounds.h - _y_scale + (_y_scroll % _y_scale);
	int row = _y_scroll / _y_scale;
	for (int y = start_y; y > bounds.y - _y_scale; y -= _y_scale, ++row) {
		func(y, row);
	}
}

template <typename T>
void PianoRoll::for_each_note_col(SDL_Rect bounds, int project_length, const T &func) const {
	int start_col = 0;
	int scroll_col = _x_scroll / _x_scale;
	if (scroll_col > SequenceNote::max_duration) {
		start_col = scroll_col - SequenceNote::max_duration;
	}
	int end_col = std::min((_x_scroll + bounds.w) / _x_scale + 1, project_length);

	for (int col = end_col - 1; col >= start_col; --col) {
		func(col);
	}
}

void PianoRoll::replace_preview_key(ChannelState &channel, KeyIndex key) {
	if (!_playing_preview_key || key != _preview_key) {
		clear_preview_key(channel);

		channel.press_key(key, -1);
		_preview_key = key;
		_playing_preview_key = true;
	}
}

void PianoRoll::clear_preview_key(ChannelState &channel) {
	if (_playing_preview_key) {
		channel.release_key(_preview_key);
		_playing_preview_key = false;
	}
}

// make_key_text prepares key text for rendering, caching the result (with a lot of notes in view it can become very laggy).
TTF_Text *PianoRoll::make_key_text(Context *ctx, KeyIndex idx, const Key &key) {
	TTF_Font *font = ctx->ui_font_normal;
	if (_key_text_cache_font != std::uintptr_t(font)) {
		_key_text_cache_font = std::uintptr_t(font);
		_key_text_cache = {};
	}

	auto &entry = _key_text_cache[std::size_t(idx)];

	if (entry == nullptr) {
		std::string display_name = key.display_name();
		TTF_Text *result = TTF_CreateText(
			ctx->prg->text_engine(),
			font,
			display_name.data(),
			display_name.size()
		);

		if (result == nullptr) {
			throw std::runtime_error{fmt::format("TTF_CreateText failed for make_key_text: {}", SDL_GetError())};
		}

		entry.reset(result);
		return result;
	}

	return entry.get();
}
} // namespace seq::editor::ui
