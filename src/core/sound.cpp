#include <cassert>
#include <cmath>
#include <cstddef>
#include <limits>
#include <numbers>

#include <fmt/base.h>

#include "sound.hpp"
#include "src/misc/misc.hpp"

namespace seq {
std::string_view voice_type_name(VoiceType type) {
	switch (type) {
	case VoiceType::sine:
		return "Sine";
	case VoiceType::pulse:
		return "Pulse";
	case VoiceType::sawtooth:
		return "Sawtooth";
	case VoiceType::triangle:
		return "Triangle";
	}

	assert(false && "invalid VoiceType encountered");
}

using SampleIntLimits = std::numeric_limits<SampleInt>;

static SampleInt sine_wave(SampleInt amp, float phase) {
	return SampleInt(std::sin(phase * std::numbers::pi * 2) * amp);
}

static SampleInt pulse_wave(SampleInt amp, float phase, double duty_cycle) {
	if (phase < duty_cycle) {
		return SampleInt(-amp);
	} else {
		return amp;
	}
}

static SampleInt sawtooth_wave(SampleInt amp, float phase) {
	return SampleInt(SampleInt(float(amp) * phase * 2.0F) - (amp / 2));
}

static SampleInt triangle_wave(SampleInt amp, float phase) {
	float offset = float(amp) * std::abs(phase - 0.5F) * 2.0F;
	return SampleInt(SampleInt(offset * 2.0F) - (amp / 2));
}

int Envelope::sample(int samples_per_sec, int pressed_time, std::uint8_t def) const {
	if (values.empty()) {
		return def;
	}

	int counter = pressed_time / (samples_per_sec / 60);
	if (counter >= int(values.size())) {
		if (loop_point >= values.size() - 1) {
			return values[loop_point];
		}
		int post_loop_counter = counter - int(values.size());
		int index = int(loop_point) + (post_loop_counter % int(values.size() - loop_point));
		return values[index];
	} else {
		return values[counter];
	}
}

float Voice::frequency(float base, int samples_per_sec, int pressed_time) const {
	float result = base;
	result += float(pitch_shift);
	result += float(pitch_envelope.sample(samples_per_sec, pressed_time, 0));
	return result;
}

SampleInt Voice::sample(float phase, int samples_per_sec, int pressed_time) const {
	auto amp = SampleInt(std::numeric_limits<SampleInt>::max() * (float(volume) / 1000.0));
	amp = SampleInt(float(amp) * float(volume_envelope.sample(samples_per_sec, pressed_time, 100)) / 100.0F);
	
	switch (type) {
	case VoiceType::pulse: {
		double duty_cycle = duty_cycle_envelope.sample(samples_per_sec, pressed_time, 50);
		return pulse_wave(amp, phase, duty_cycle / 100.0);
	}
	case VoiceType::sine:
		return sine_wave(amp, phase);
	case VoiceType::sawtooth:
		return sawtooth_wave(amp, phase);
	case VoiceType::triangle:
		return triangle_wave(amp, phase);
	}

	assert(false && "invalid VoiceType encountered");
}

SampleInt ChannelState::next_sample(int samples_per_sec, const Voice &voice) {
	++_sample_counter;

	SampleInt result = 0;

	for (std::size_t i = _key_state_count; i-- > 0;) {
		auto &key_state = _key_states[i];
		if (!should_play(key_state)) {
			_key_states[i] = _key_states[_key_state_count - 1];
			--_key_state_count;
			continue;
		}

		const Key &key = key_by_index(key_state.key);

		int pressed_time = _sample_counter - key_state.pressed_at;
		float freq = voice.frequency(440 * key.freq_factor, samples_per_sec, pressed_time);

		key_state.phase += freq / float(samples_per_sec);
		key_state.phase = float(std::fmod(key_state.phase, 1));

		SampleInt sample = voice.sample(key_state.phase, samples_per_sec, pressed_time);
		result = misc::add_saturating(result, sample);
	}

	return result;
}

void ChannelState::press_key(KeyIndex key, int duration) {
	KeyState *target = nullptr;
	for (std::size_t i = 0; i < _key_state_count; ++i) {
		if (_key_states[i].key == key) {
			target = &_key_states[i];
			break;
		}
	}
	if (target == nullptr) {
		if (_key_state_count >= _key_states.size()) {
			return;
		}

		target = &_key_states[_key_state_count];
		++_key_state_count;
	}

	*target = KeyState{
		.key = key,
		.pressed_at = _sample_counter,
		.duration = duration,
		.phase = 0,
	};
}

void ChannelState::release_key(KeyIndex key) {
	for (std::size_t i = 0; i < _key_state_count; ++i) {
		if (_key_states[i].key == key) {
			_key_states[i] = _key_states[_key_state_count - 1];
			--_key_state_count;
			break;
		}
	}
}

void ChannelState::release_all() {
	for (auto &key : _key_states) {
		key.duration = 0;
	}
}

bool ChannelState::any_playing() const {
	for (std::size_t i = 0; i < _key_state_count; ++i) {
		if (should_play(_key_states[i])) {
			return true;
		}
	}

	return false;
}
bool ChannelState::key_playing(KeyIndex key) const {
	for (std::size_t i = 0; i < _key_state_count; ++i) {
		if (_key_states[i].key == key) {
			return should_play(_key_states[i]);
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
