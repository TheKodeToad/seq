#include <cmath>
#include <cstddef>
#include <limits>
#include <numbers>

#include <fmt/base.h>

#include "sound.hpp"
#include "src/misc/misc.hpp"

namespace seq {
using SampleIntLimits = std::numeric_limits<SampleInt>;

static SampleInt sine_wave(SampleInt amp, double interval, int pressed_time) {
	return SampleInt(std::sin((pressed_time / interval) * std::numbers::pi * 2) * amp);
}

static SampleInt pulse_wave(SampleInt amp, double interval, double duty_cycle, int pressed_time) {
	if (std::fmod(pressed_time, interval) < interval * duty_cycle) {
		return SampleInt(-amp);
	} else {
		return amp;
	}
}

static SampleInt sawtooth_wave(SampleInt amp, double interval, int pressed_time) {
	double offset = amp * std::fmod(pressed_time, interval) / interval;
	return SampleInt(SampleInt(offset * 2.0F) - (amp / 2));
}

static SampleInt triangle_wave(SampleInt amp, double interval, int pressed_time) {
	double offset = amp * std::abs((std::fmod(pressed_time, interval) / interval) - 0.5);
	return SampleInt(SampleInt(offset * 2.0F) - (amp / 2));
}

SampleInt Voice::sample(double freq, int samples_per_sec, int pressed_time) const {
	double interval = samples_per_sec / freq;

	auto amp = SampleInt(std::numeric_limits<SampleInt>::max() * (float(volume) / 1000.0));
	switch (type) {
	case VoiceType::pulse:
		return pulse_wave(amp, interval, duty_cycle / 100.0, pressed_time);
	case VoiceType::sine:
		return sine_wave(amp, interval, pressed_time);
	case VoiceType::sawtooth:
		return sawtooth_wave(amp, interval, pressed_time);
	case VoiceType::triangle:
		return triangle_wave(amp, interval, pressed_time);
	}
	
	assert(false && "VoiceType not handled");
}

SampleInt ChannelState::next_sample(int samples_per_sec, const Voice &voice) {
	++_sample_counter;

	SampleInt result = 0;

	for (auto i = KeyIndex(0); i <= key_index_max; ++i) {
		const auto &key_state = _key_states[std::size_t(i)];
		if (!should_play(key_state)) {
			continue;
		}

		const Key &key = key_by_index(i);

		SampleInt sample = voice.sample(440 * key.freq_factor, samples_per_sec, _sample_counter);
		result = misc::add_saturating(result, sample);
	}

	return result;
}

void ChannelState::press_key(KeyIndex idx, int duration) {
	_key_states[std::size_t(idx)] = KeyState{
		.pressed_at = _sample_counter,
		.duration = duration,
	};
}

void ChannelState::release_key(KeyIndex idx) {
	_key_states[std::size_t(idx)].duration = 0;
}

void ChannelState::release_all() {
	for (auto &key : _key_states) {
		key.duration = 0;
	}
}

bool ChannelState::any_playing() const {
	for (const KeyState &state : _key_states) {
		if (should_play(state)) {
			return true;
		}
	}
	
	return false;
}

bool ChannelState::should_play(const KeyState &state) const {
	if (state.duration == 0) {
		return false;
	}
	if (state.duration < 0) {
		return true;
	}
	
	int pressed_time = _sample_counter - state.pressed_at;
	return pressed_time < state.duration;
}
} // namespace seq
