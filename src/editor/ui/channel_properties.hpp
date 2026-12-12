#pragma once

#include <cstddef>

namespace seq::editor::ui {
struct Context;

class ChannelPropertiesEditor {
public:
	ChannelPropertiesEditor(int x, int y, std::size_t channel_idx) : _x{x}, _y{y}, _channel_idx{channel_idx} {}

	void operator()(Context *ctx);

private:
	int _x;
	int _y;
	std::size_t _channel_idx;
};
} // namespace seq::editor::ui
