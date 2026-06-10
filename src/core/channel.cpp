#include <cmath>
#include <limits>
#include <numbers>

#include <fmt/base.h>

#include "channel.hpp"
#include "src/misc/misc.hpp"

using SampleIntLimits = std::numeric_limits<SampleInt>;

static SampleInt add_saturating(SampleInt left, SampleInt right) {
	if (left > SampleIntLimits::max() - right) {
		return SampleIntLimits::max();
	} else {
		return SampleInt(left + right);
	}
}

static SampleInt sine_wave(int pressed_time, double interval, int amp) {
	return SampleInt(std::sin((pressed_time / interval) * std::numbers::pi * 2) * amp);
}

static SampleInt sine_wave_squared(int pressed_time, double interval, int amp) {
	SampleInt base = sine_wave(pressed_time, interval, amp);
	if (base < 0) {
		return SampleInt(-amp);
	} else if (base > 0) {
		return SampleInt(amp);
	} else {
		return 0;
	}
}

static SampleInt square_wave(int pressed_time, double interval, int amp) {
	if (std::fmod(pressed_time, interval) < interval / 2) {
		return SampleInt(-amp);
	} else {
		return SampleInt(amp);
	}
}

SampleInt Channel::next_sample(int total_per_second) {
	++_time;

	SampleInt result = 0;

	for (auto i = KeyIndex(0); i <= key_index_max; ++i) {
		const auto &state = _key_state[usize(i)];
		if (!state.pressed) {
			continue;
		}

		const Key &key = key_by_index(i);

		auto amp = SampleInt(SampleIntLimits::max() * state.volume);
		double interval = double(total_per_second) / (440 * key.freq_factor);
		int pressed_time = _time - state.pressed_at;

		SampleInt sample = square_wave(pressed_time, interval, amp);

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

void Channel::press_key(KeyIndex idx, double volume) {
	_key_state[usize(idx)] = KeyState{
		.pressed = true,
		.volume = volume,
		.pressed_at = _time,
	};
}

void Channel::release_key(KeyIndex idx) {
	_key_state[usize(idx)].pressed = false;
}
