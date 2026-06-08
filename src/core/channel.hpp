#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include "key.hpp"

using SampleInt = std::int16_t;

class Channel {
public:
	SampleInt next_sample(int total_per_second);

	double freq = 440;
	double duty_cycle = 0.5;

	void press_key(KeyIndex idx, double volume);

	void release_key(KeyIndex idx);

	bool key_pressed(KeyIndex idx) const {
		return _key_state[std::size_t(idx)].pressed;
	}

private:
	int _time = 0;
	struct KeyState {
		bool pressed;
		double volume;
		int pressed_at;
	};
	std::array<KeyState, std::size_t(key_index_max) + 1> _key_state{};
};
