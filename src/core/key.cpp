#include <array>
#include <cassert>
#include <cmath>
#include <cstddef>

#include <fmt/format.h>

#include "key.hpp"

namespace seq {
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

		constexpr std::array<std::string_view, 12> note_name_table = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
		key.note_name = note_name_table[i % 12];

		key.freq_factor = freq;
		freq *= semitone;
	}

	return result;
}

constexpr auto key_table = compute_key_table<std::size_t(key_index_max) + 1>();

const Key &key_by_index(KeyIndex idx) {
	return key_table[std::size_t(idx)];
}
} // namespace seq
