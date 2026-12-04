#pragma once

#include <span>

#include "src/core/sound.hpp"

struct SDL_Rect;

namespace seq::editor::ui {
struct Context;

class Toolbar {
public:
	struct Layout;

	void show(Context *ctx, SDL_Rect bounds);

	void consume_samples(std::span<SampleInt> samples);

private:
	std::array<SampleInt, 150> _sample_scope;
};
} // namespace seq::editor::ui
