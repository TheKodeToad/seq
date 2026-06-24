#include <cmath>
#include <cstddef>
#include <limits>
#include <numbers>

#include <fmt/base.h>

#include "sound.hpp"
#include "src/misc/misc.hpp"

using SampleIntLimits = std::numeric_limits<SampleInt>;

static SampleInt sine_wave(SampleInt amp, double interval, int pressed_time) {
	return SampleInt(std::sin((pressed_time / interval) * std::numbers::pi * 2) * amp);
}

static SampleInt pulse_wave(SampleInt amp, double interval, int pressed_time) {
	if (std::fmod(pressed_time, interval) < interval * .5) {
		return SampleInt(-amp);
	} else {
		return amp;
	}
}

static SampleInt sawtooth_wave(SampleInt amp, double interval, int pressed_time) {
	double offset = amp * std::fmod(pressed_time, interval) / interval;
	return (offset * 2) - (amp / 2);
}

static SampleInt triangle_wave(SampleInt amp, double interval, int pressed_time) {
	double offset = amp * std::abs((std::fmod(pressed_time, interval) / interval) - 0.5);
	return (offset * 2) - (amp / 2);
}

SampleInt Voice::sample(SampleInt amp, double freq, int samples_per_sec, int pressed_time) const {
	double interval = samples_per_sec / freq;

	switch (type) {
	case VoiceType::pulse:
		return pulse_wave(amp, interval, pressed_time);
	case VoiceType::sine:
		return sine_wave(amp, interval, pressed_time);
	case VoiceType::sawtooth:
		return sawtooth_wave(amp, interval, pressed_time);
	case VoiceType::triangle:
		return triangle_wave(amp, interval, pressed_time);
	}

}

SampleInt ChannelState::next_sample(int samples_per_sec, const Voice &voice) {
	++_sample_counter;

	SampleInt result = 0;

	for (auto i = KeyIndex(0); i <= key_index_max; ++i) {
		const auto &key_state = _key_states[std::size_t(i)];
		if (key_state.volume == 0) {
			continue;
		}

		const Key &key = key_by_index(i);

		int pressed_time = _sample_counter - key_state.pressed_at;
		if (key_state.duration != 0 && pressed_time > key_state.duration) {
			continue;
		}

		auto amp = SampleInt(SampleIntLimits::max() * key_state.volume);
		double interval = double(samples_per_sec) / (440 * key.freq_factor);

		SampleInt sample = voice.sample(amp, 440 * key.freq_factor, samples_per_sec, _sample_counter);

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
	_key_states[std::size_t(idx)] = KeyState{
		.volume = volume,
		.pressed_at = _sample_counter,
		.duration = duration,
	};
}

void ChannelState::release_key(KeyIndex idx) {
	_key_states[std::size_t(idx)].volume = 0;
}

void ChannelState::release_all() {
	for (auto &key : _key_states) {
		key.volume = 0;
	}
}
