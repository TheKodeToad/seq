#pragma once

#include <cstdint>
#include <array>

#include "key.hpp"

using SampleInt = std::uint16_t;

enum class VoiceType {
	sine,
	pulse,
	sawtooth,
	triangle,
};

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
