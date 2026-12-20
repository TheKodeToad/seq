#include <algorithm>
#include <cmath>

#include <SDL3/SDL.h>

#include "../editor.hpp"
#include "envelope_editor.hpp"
#include "src/core/sound.hpp"
#include "src/misc/misc.hpp"
#include "theme.hpp"
#include "ui.hpp"

namespace seq::editor::ui {
constexpr int envelope_editor_scale = 12;

std::optional<std::vector<int>> EnvelopeEditor::show(Context *ctx, SDL_Rect bounds, const std::vector<int> &values, const ValueParams &val_params) {
	ctx->push_clip(bounds);
	misc::ScopeGuard pop_clip{[&] { ctx->pop_clip(); }};

	SDL_Rect values_bounds{
		bounds.x + spacing_small,
		bounds.y + spacing_small,
		bounds.w - spacing_small,
		bounds.h - spacing_small * 2,
	};

	auto new_values = show_values(ctx, values_bounds, values, val_params);

	ctx->draw(DrawFilledRect{
		.rect = bounds,
		.color = ctx->theme->button_disabled,
	});

	update_scroll(ctx, bounds);

	return new_values;
}

std::optional<Envelope> EnvelopeEditor::show(Context *ctx, SDL_Rect bounds, const Envelope &envelope, const ValueParams &val_params) {
	ctx->push_clip(bounds);
	misc::ScopeGuard pop_clip{[&] { ctx->pop_clip(); }};

	std::optional<Envelope> result;

	SDL_Rect values_bounds{
		bounds.x + spacing_small,
		bounds.y + spacing_small,
		bounds.w - spacing_small,
		bounds.h - spacing_small - button_size_medium,
	};

	auto new_values = show_values(ctx, values_bounds, envelope.values, val_params);
	if (new_values.has_value()) {
		Envelope new_envelope = envelope;
		new_envelope.values = new_values.value();
		if (new_envelope.values.empty()) {
			new_envelope.loop_point = 0;
		} else if (
			envelope.loop_point >= new_envelope.values.size()
			|| envelope.values.empty()
			|| envelope.loop_point == envelope.values.size() - 1
		) {
			new_envelope.loop_point = new_envelope.values.size() - 1;
		}
		result = new_envelope;
	}

	constexpr int markers_height = button_size_small;
	SDL_Rect markers_bounds{
		bounds.x + spacing_small - int(std::round(_animated_scroll_x)),
		bounds.y + bounds.h - markers_height,
		envelope_editor_scale * int(envelope.values.size()),
		markers_height,
	};

	if (!envelope.values.empty()) {
		ID markers_id = ID{std::uintptr_t(this), __LINE__};
		bool markers_was_active = ctx->state->active == markers_id;
		SDL_Rect visible_markers_bounds;
		SDL_GetRectIntersection(&markers_bounds, &bounds, &visible_markers_bounds);
		clickable(ctx, markers_id, visible_markers_bounds);

		std::size_t loop_point = envelope.loop_point;
		if (ctx->state->active == markers_id || markers_was_active) {
			auto new_loop_point = (ctx->mouse_pos.x - markers_bounds.x) / envelope_editor_scale;
			new_loop_point = std::clamp(new_loop_point, 0, int(envelope.values.size() - 1));

			loop_point = std::size_t(new_loop_point);
		}

		static Program::TextureRef icon_envelope_restart_point{"editor/icon_envelope_restart_point.png"};
		ctx->draw(DrawTexture{
			.texture = icon_envelope_restart_point.get(ctx->prg),
			.src_rect = {},
			.dst_rect = SDL_Rect{
				markers_bounds.x + int(loop_point) * envelope_editor_scale + (envelope_editor_scale - markers_height) / 2,
				markers_bounds.y,
				markers_height,
				markers_height,
			},
			.tint = ctx->theme->fg,
		});

		if (ctx->state->active == markers_id) {
			ctx->set_cursor(SDL_SYSTEM_CURSOR_MOVE);
		} else {
			if (markers_was_active) {
				assert(!result.has_value());
				Envelope modified = envelope;
				modified.loop_point = loop_point;
				result = std::move(modified);
			}
			if (ctx->state->active == ID::null && ctx->state->hovered == markers_id) {
				ctx->set_cursor(SDL_SYSTEM_CURSOR_POINTER);
			}
		}
	}

	ctx->draw(DrawFilledRect{
		.rect = bounds,
		.color = ctx->theme->button_disabled,
	});

	update_scroll(ctx, bounds);

	return result;
}

void EnvelopeEditor::update_scroll(Context *ctx, SDL_Rect bounds) {
	if (SDL_PointInRect(&ctx->mouse_pos, &bounds)) {
		_target_scroll_x -= ctx->mouse_wheel_motion.y * 24;
	}
	_target_scroll_x = std::max(_target_scroll_x, 0);

	_animated_scroll_x = ctx->prg->config().smooth_scrolling
		? step_anim(_animated_scroll_x, _target_scroll_x, ctx->delta_time)
		: _target_scroll_x;
}

std::optional<std::vector<int>> EnvelopeEditor::show_values(Context *ctx, SDL_Rect bounds, const std::vector<int> &values, const ValueParams &params) {
	constexpr int grip_size = button_size_small;

	auto scroll_x = int(std::round(_animated_scroll_x));
	int graph_x = bounds.x + spacing_small - scroll_x;

	ID grip_id = ID{std::uintptr_t(this), __LINE__};
	bool grip_was_active = ctx->state->active == grip_id;
	std::size_t column_count = grip_was_active
		? std::size_t(std::max(0, (ctx->mouse_pos.x - graph_x) / envelope_editor_scale))
		: values.size();

	SDL_Rect graph_bounds{
		bounds.x - scroll_x,
		bounds.y,
		int(column_count * envelope_editor_scale),
		bounds.h,
	};

	if (ctx->state->active != grip_id) {
		// FIXME: this should be the responsibility of update_scroll
		int max_scroll = std::max(graph_bounds.w + spacing_small, 0);
		_target_scroll_x = std::min(_target_scroll_x, max_scroll);
	}

	ID graph_id = ID{std::uintptr_t(this), __LINE__};
	if (ctx->state->active == graph_id && ctx->key_pressed(SDL_SCANCODE_ESCAPE)) {
		ctx->state->active = ID::null;
	}
	SDL_Rect visible_graph_bounds;
	SDL_GetRectIntersection(&graph_bounds, &bounds, &visible_graph_bounds);
	bool graph_was_active = ctx->state->active == graph_id;
	clickable(ctx, graph_id, visible_graph_bounds);

	if (ctx->state->active == graph_id) {
		ctx->set_cursor(SDL_SYSTEM_CURSOR_NS_RESIZE);
		if (!graph_was_active) {
			_temp_values = values;
		}
	} else if (ctx->state->active == ID::null && ctx->state->hovered == graph_id) {
		ctx->set_cursor(SDL_SYSTEM_CURSOR_POINTER);
	}

	const auto *display_values = ctx->state->active == graph_id || graph_was_active
		? &_temp_values
		: &values;
	int values_filler = display_values->empty() ? params.default_val : display_values->back();

	for (std::size_t i = 0; i < column_count; ++i) {
		const int &value = i < display_values->size() ? (*display_values)[i] : values_filler;

		SDL_Rect column_bounds{
			graph_bounds.x + int(i) * envelope_editor_scale,
			graph_bounds.y,
			envelope_editor_scale,
			graph_bounds.h,
		};

		bool hovered = (ctx->state->hovered == graph_id || ctx->state->active == graph_id)
			&& ctx->mouse_pos.x >= column_bounds.x
			&& ctx->mouse_pos.x < column_bounds.x + column_bounds.w;

		if (ctx->state->active == graph_id && hovered) {
			auto new_value = ((column_bounds.y + column_bounds.h - ctx->mouse_pos.y) * (params.max - params.min)) / column_bounds.h + params.min;
			new_value = std::clamp(new_value, params.min, params.max);
			_temp_values[i] = new_value;
		}

		int filled_height = graph_bounds.h * (value - params.min) / (params.max - params.min);
		SDL_Rect filled_bounds{
			column_bounds.x,
			column_bounds.y + column_bounds.h,
			column_bounds.w - 1,
			-filled_height,
		};

		if (hovered) {
			ui::tooltip(ctx, column_bounds.x + column_bounds.w / 2, column_bounds.y + column_bounds.h + spacing_small, std::to_string(value));
		}

		ctx->draw(DrawFilledRect{
			.rect = filled_bounds,
			.color = hovered ? ctx->theme->button_pressed : ctx->theme->button_hover,
		});
	}

	SDL_Rect grip_bounds{
		graph_bounds.x + envelope_editor_scale * int(column_count),
		graph_bounds.y,
		grip_size,
		graph_bounds.h,
	};

	static Program::TextureRef icon_resize_horizontal{"editor/icon_resize_horizontal.png"};
	ctx->draw(DrawTexture{
		.texture = icon_resize_horizontal.get(ctx->prg),
		.src_rect = {},
		.dst_rect = {
			grip_bounds.x,
			grip_bounds.y + (grip_bounds.h - grip_bounds.w) / 2,
			grip_bounds.w,
			grip_bounds.w,
		},
		.tint = ctx->theme->fg,
	});

	SDL_Rect visible_grip_bounds;
	SDL_GetRectIntersection(&grip_bounds, &bounds, &visible_grip_bounds);
	clickable(ctx, grip_id, visible_grip_bounds);
	if (
		ctx->state->active == grip_id
		|| (ctx->state->active == ID::null && ctx->state->hovered == grip_id)
	) {
		ctx->set_cursor(SDL_SYSTEM_CURSOR_EW_RESIZE);
	}
	if (grip_was_active && ctx->state->active != grip_id) {
		std::vector<int> modified = values;
		modified.resize(column_count, values_filler);
		return modified;
	} else if (graph_was_active && ctx->state->active != graph_id) {
		return std::move(_temp_values);
	}

	return std::nullopt;
}
}; // namespace seq::editor::ui
