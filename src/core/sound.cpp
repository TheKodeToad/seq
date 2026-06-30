#include <cstdio>
#include <math.h>

#include "sound.hpp"
#include "src/misc/misc.hpp"

static SampleInt sine_wave(SampleInt amp, double interval, int pressed_time) {
	return (SampleInt)(sin((pressed_time / interval) * PI_VAL * 2) * amp);
}

static SampleInt pulse_wave(SampleInt amp, double interval, int pressed_time) {
	if (std::fmod(pressed_time, interval) < interval * .5) {
		return SampleInt(-amp);
	} else {
		return amp;
	}
}

static SampleInt sawtooth_wave(SampleInt amp, double interval, int pressed_time) {
	double offset = amp * fmod(pressed_time, interval) / interval;
	return SampleInt(SampleInt(offset * 2.0F) - (amp / 2));
}

static SampleInt triangle_wave(SampleInt amp, double interval, int pressed_time) {
	double offset = amp * abs((fmod(pressed_time, interval) / interval) - 0.5);
	return (SampleInt)((SampleInt)(offset * 2.0F) - (amp / 2));
}

SampleInt voice_sample(const Voice *voice, SampleInt amp, double freq, int samples_per_sec, int pressed_time) {
	double interval = samples_per_sec / freq;

	switch (voice->type) {
	case VOICE_TYPE_PULSE:
		return pulse_wave(amp, interval, pressed_time);
	case VOICE_TYPE_SINE:
		return sine_wave(amp, interval, pressed_time);
	case VOICE_TYPE_SAWTOOTH:
		return sawtooth_wave(amp, interval, pressed_time);
	case VOICE_TYPE_TRIANGLE:
		return triangle_wave(amp, interval, pressed_time);
	}
}

SampleInt channel_next_sample(ChannelState *state, int samples_per_sec, const Voice *voice) {
	++state->sample_counter;

	SampleInt result = 0;

	for (KeyIndex i = 0; i <= KEY_INDEX_MAX; ++i) {
		const KeyState *key_state = &state->key_states[i];
		if (key_state->volume == 0) {
			continue;
		}

		const Key *key = key_by_index(i);

		int pressed_time = state->sample_counter - key_state->pressed_at;
		if (key_state->duration != 0 && pressed_time > key_state->duration) {
			continue;
		}

		SampleInt amp = (SampleInt)(SAMPLE_INT_MAX * key_state->volume);

		SampleInt sample = voice_sample(voice, amp, 440 * key->freq_factor, samples_per_sec, state->sample_counter);
		result = add_saturating(result, sample);


	}

	return result;
}

void channel_release_all(ChannelState *state) {
	for (KeyIndex i = 0; i <= KEY_INDEX_MAX; ++i) {
		state->key_states[i].volume = 0;
	}
}
