#pragma once

#include <span>

#include <SDL3/SDL_rect.h>

#include "src/core/sound.hpp"

namespace seq::editor::ui {
struct Context;

class Toolbar {
public:
	struct Layout;

	void show(Context *ctx, SDL_Rect bounds);

	void consume_samples(std::span<SampleInt> samples);

private:
	void clock(Context *ctx, Layout *layout);

	std::array<SampleInt, 150> _sample_scope;
	bool _dragging_clock = false;
	int _clock_drag_start = 0;
	int _clock_playhead_start = 0;
};
} // namespace seq::editor::ui
