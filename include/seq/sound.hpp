#pragma once

#include <array>
#include <cstdint>
#include <vector>

#include "key.hpp"

namespace seq {
using SampleInt = std::int16_t;

enum class VoiceType : std::uint8_t {
	sine = 0,
	pulse = 1,
	sawtooth = 2,
	triangle = 3,
	custom_waveform = 4,
};

constexpr std::array all_voice_types{
	VoiceType::sine,
	VoiceType::pulse,
	VoiceType::sawtooth,
	VoiceType::triangle,
	VoiceType::custom_waveform,
};

std::string_view voice_type_name(VoiceType type);

struct Envelope {
	static constexpr std::uint8_t max_length = std::numeric_limits<std::uint8_t>::max(); 

	std::vector<int> values;
	std::size_t loop_point = 0;

	int sample(int counter, std::uint8_t def) const;
};

struct Voice {
	static constexpr std::int8_t min_pitch_shift = std::numeric_limits<std::int8_t>::min();
	static constexpr std::int8_t max_pitch_shift = std::numeric_limits<std::int8_t>::max();
	static constexpr int envelope_sample_rate = 60;

	// NOTE: voice-specific properties are not mutually exclusive to avoid them being discarded when switching type
	// duty_cycle holds the pulse wave duty cycle, as a percent.
	VoiceType type{};
	std::uint8_t volume = 100;
	Envelope volume_envelope{};
	Envelope duty_cycle_envelope{
		.values = {50},
	};
	std::int8_t pitch_shift = 0;
	Envelope pitch_envelope{};
	std::vector<int> custom_waveform{};
	bool interpolated = true;

	float frequency(float base, int samples_per_sec, int pressed_time) const;

	SampleInt sample(float phase, int samples_per_sec, int pressed_time) const;
};

class ChannelState {
public:
	SampleInt next_sample(int samples_per_sec, int tuning, const Voice &voice);
	
	void press_key(KeyIndex key, int duration);

	void release_key(KeyIndex key);

	void release_all();

	bool any_playing() const {
		return _key_state_count != 0;
	}

	bool key_playing(KeyIndex key) const;

private:
	struct KeyState {
		KeyIndex key;
		int pressed_at;
		int duration;
		float phase;
	};

	void remove_expired();

	void remove_key(std::size_t idx);

	int _sample_counter = 0;
	std::array<KeyState, std::size_t(key_index_max) + 1> _key_states{};
	std::size_t _key_state_count = 0;

	// NOTE: used to store phases of keys that were just released on the previous sample
	// then if another key is pressed we can reuse the same phase to avoid popping
	std::array<float, 16> _dead_phases{};
	std::size_t _dead_phase_count = 0;
};
} // namespace seq
