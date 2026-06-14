#include <cmath>
#include <limits>
#include <numbers>

#include <fmt/base.h>

#include "sound.hpp"
#include "src/misc/misc.hpp"

using SampleIntLimits = std::numeric_limits<SampleInt>;

static SampleInt add_saturating(SampleInt left, SampleInt right) {
	if (left > SampleIntLimits::max() - right) {
		return SampleIntLimits::max();
	} else {
		return SampleInt(left + right);
	}
}

static SampleInt sine_wave(SampleInt amp, double interval, int pressed_time) {
	return SampleInt(std::sin((pressed_time / interval) * std::numbers::pi * 2) * amp);
}

static SampleInt square_wave(SampleInt amp, double interval, int pressed_time) {
	if (std::fmod(pressed_time, interval) < interval * .5) {
		return SampleInt(-amp);
	} else {
		return amp;
	}
}

static SampleInt sawtooth_wave(SampleInt amp, double interval, int pressed_time) {
	double factor = amp * std::fmod(pressed_time, interval) / interval;
	return (factor * 2) - (amp / 2);
}

SampleInt Voice::sample(SampleInt amp, double freq, int samples_per_sec, int pressed_time) const {
	double interval = samples_per_sec / freq;

	switch (type) {
	case VoiceType::square:
		return square_wave(amp, interval, pressed_time);
	case VoiceType::sine:
		return sine_wave(amp, interval, pressed_time);
	case VoiceType::sawtooth:
		return sawtooth_wave(amp, interval, pressed_time);
	}

}

SampleInt ChannelState::next_sample(int samples_per_sec, const Voice &voice) {
	++_sample_counter;

	SampleInt result = 0;

	for (auto i = KeyIndex(0); i <= key_index_max; ++i) {
		const auto &state = _key_state[usize(i)];
		if (state.volume == 0) {
			continue;
		}

		const Key &key = key_by_index(i);

		int pressed_time = _sample_counter - state.pressed_at;
		if (state.duration != 0 && pressed_time > state.duration) {
			continue;
		}

		auto amp = SampleInt(SampleIntLimits::max() * state.volume);
		double interval = double(samples_per_sec) / (440 * key.freq_factor);

		SampleInt sample = voice.sample(amp, 440 * key.freq_factor, samples_per_sec, pressed_time);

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

void ChannelState::press_key(KeyIndex idx, float volume, int duration) {
	_key_state[usize(idx)] = KeyState{
		.volume = volume,
		.pressed_at = _sample_counter,
		.duration = duration,
	};
}

void ChannelState::release_key(KeyIndex idx) {
	_key_state[usize(idx)].volume = 0;
}

void ChannelState::release_all() {
	for (auto &key : _key_state) {
		key.volume = 0;
	}
}
