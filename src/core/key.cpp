#include <array>
#include <cassert>
#include <cmath>

#include <fmt/format.h>

#include "key.hpp"

std::string Key::display_name() const {
	return fmt::format("{}{}", note_name, octave);
}

template <int N>
static consteval std::array<Key, N> compute_key_table() {
	std::array<Key, N> result;

	constexpr double semitone = 1.0594630943592953;
	double freq = 0.037162722343835034;

	for (int i = 0; i < N; ++i) {
		Key &key = result[i];
		key.octave = i / 12;

		switch (i % 12) {
		case 0:
			key.note_name = "C";
			break;
		case 1:
			key.note_name = "C#";
			break;
		case 2:
			key.note_name = "D";
			break;
		case 3:
			key.note_name = "D#";
			break;
		case 4:
			key.note_name = "E";
			break;
		case 5:
			key.note_name = "F";
			break;
		case 6:
			key.note_name = "F#";
			break;
		case 7:
			key.note_name = "G";
			break;
		case 8:
			key.note_name = "G#";
			break;
		case 9:
			key.note_name = "A";
			break;
		case 10:
			key.note_name = "A#";
			break;
		case 11:
			key.note_name = "B";
			break;
		default:
			assert(false);
			break;
		}

		key.freq_factor = freq;
		freq *= semitone;
	}

	return result;
}

constexpr auto key_table = compute_key_table<std::size_t(key_index_max) + 1>();

const Key &key_by_index(KeyIndex idx) {
	assert(idx >= static_cast<KeyIndex>(0) && idx <= key_index_max);
	return key_table[std::size_t(idx)];
}
