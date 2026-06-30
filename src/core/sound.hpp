#pragma once

#include <stdint.h>

#include "key.hpp"

typedef int16_t SampleInt;
#define SAMPLE_INT_MAX INT16_MAX

enum VoiceType {
	VOICE_TYPE_SINE = 0,
	VOICE_TYPE_PULSE = 1,
	VOICE_TYPE_SAWTOOTH = 2,
	VOICE_TYPE_TRIANGLE = 3,
};

static inline bool voice_type_valid(VoiceType type) {
	// the compiler should do a good job at optimising this
	switch (type) {
	case VOICE_TYPE_SINE:
	case VOICE_TYPE_PULSE:
	case VOICE_TYPE_SAWTOOTH:
	case VOICE_TYPE_TRIANGLE:
		return true;
	default:
		return false;
	}
}

struct Voice {
	VoiceType type;
};

SampleInt voice_sample(const Voice *voice, SampleInt amp, double freq, int samples_per_sec, int pressed_time);

struct KeyState {
	int pressed_at;
	int duration;
	float volume;
};

struct ChannelState {
	KeyState key_states[KEY_INDEX_MAX + 1];
	int sample_counter;	
};

void channel_release_all(ChannelState *state);

SampleInt channel_next_sample(ChannelState *state, int samples_per_sec, const Voice *voice);
