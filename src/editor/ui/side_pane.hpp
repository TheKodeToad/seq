#pragma once

struct SDL_FRect;

namespace seq::editor::ui {
class Context;

class SidePane {
public:
	void show(Context *ctx, SDL_FRect bounds) const;

private:

};
} // namespace seq::editor::ui