#pragma once

#include <array>
#include <cstdint>

#include "key.hpp"

namespace seq {
using SampleInt = std::int16_t;

enum class VoiceType : std::uint8_t {
	sine = 0,
	pulse = 1,
	sawtooth = 2,
	triangle = 3,
};

inline bool voice_type_valid(VoiceType type) {
	// the compiler should do a good job at optimising this
	switch (type) {
	case VoiceType::sine:
	case VoiceType::pulse:
	case VoiceType::sawtooth:
	case VoiceType::triangle:
		return true;
	default:
		return false;
	}
}

struct Voice {
	VoiceType type;

	SampleInt sample(SampleInt amp, double freq, int samples_per_sec, int pressed_time) const;
};

class ChannelState {
public:
	void press_key(KeyIndex idx, float volume, int duration);

	void release_key(KeyIndex idx);

	void release_all();

	SampleInt next_sample(int samples_per_sec, const Voice &voice);

private:
	struct KeyState {
		float volume;
		int pressed_at;
		int duration;
	};

	int _sample_counter = 0;
	std::array<KeyState, std::size_t(key_index_max) + 1> _key_states{};
};
} // namespace seq
