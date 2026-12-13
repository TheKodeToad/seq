#pragma once

struct SDL_Point;

namespace seq::editor::ui {
struct Context;

class SequencePropertiesEditor {
public:
	SequencePropertiesEditor(int x, int y): _x{x}, _y{y} {}
	
	void operator()(Context *ctx);
private:
	int _x;
	int _y;
};
}; // namespace seq::editor::ui
