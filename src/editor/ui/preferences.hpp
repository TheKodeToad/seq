#pragma once

namespace seq::editor::ui {
struct Context;

class Preferences {
public:
	Preferences(int x, int y) : _x{x}, _y{y} {}

	void operator()(Context *ctx) const;

private:
	int _x;
	int _y;
};
}; // namespace seq::editor::ui
