#pragma once

#include <cstddef>

struct SDL_Rect;

namespace seq::editor {
class Tab;
};

namespace seq::editor::ui {
struct ID;
struct Context;

class TabStrip {
public:
	void show(Context *ctx, SDL_Rect bounds);

private:
	bool show_tab(Context *ctx, ID close_button_id, Tab *tab, SDL_Rect bounds, bool hovered) const;

	int _target_scroll = 0;
	double _scroll_anim = 0;
	std::size_t _prev_active_tab = 0;
};
}; // namespace seq::editor::ui
