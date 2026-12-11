#pragma once

struct SDL_Point;

namespace seq::editor::ui {
struct Context;

class SequencePropertiesEditor {
public:
	SequencePropertiesEditor(int x, int y): _x{x}, _y{y} {}
	
	void operator()(Context *ctx);
private:
	void load(Context *ctx);

	void save(Context *ctx) const;

	bool buttons(Context *ctx, SDL_Point start);

	int _x;
	int _y;
	bool _loaded = false;
	int _tempo = 0;
	int _tuning = 0;
};
}; // namespace seq::editor::ui
