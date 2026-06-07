#include <cmath>
#include <limits>
#include <numbers>

#include <fmt/base.h>

#include "channel.hpp"

using SampleIntLimits = std::numeric_limits<Channel::SampleInt>;

static Channel::SampleInt add_saturating(Channel::SampleInt left, Channel::SampleInt right) {
	if (left > SampleIntLimits::max() - right) {
		return SampleIntLimits::max();
	} else {
		return left + right;
	}
}

Channel::SampleInt Channel::next_sample(int total_per_second) {
	++_time;

	SampleInt result = 0;

	for (int i = 0; i < int(_key_state.size()); ++i) {
		const auto &state = _key_state[i];
		if (!state.pressed) {
			continue;
		}

		const Key &key = key_by_index(i);

		SampleInt amp = SampleIntLimits::max() * state.volume;
		double interval = double(total_per_second) / (440 * key.freq_factor);
		int pressed_time = _time - state.pressed_at;

		SampleInt sample = std::sin((pressed_time / interval) * std::numbers::pi * 2) * amp;
		result = add_saturating(result, sample);
		// if (std::fmod(pressed_time, interval) < interval * duty_cycle) {
		// 	result += amp;
		// 	if (result < prev_result) {
		// 		result = SampleIntLimits::max();
		// 	}
		// } else {
		// 	result -= amp;
		// 	if (result > prev_result) {
		// 		result = SampleIntLimits::min();
		// 	}
		// }
	}

	return result;
}

void Channel::press_key(int idx, double volume) {
	_key_state[idx] = KeyState{
		.pressed = true,
		.volume = volume,
		.pressed_at = _time,
	};
}

void Channel::release_key(int idx) {
	_key_state[idx].pressed = false;
}
