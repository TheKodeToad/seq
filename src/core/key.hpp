#pragma once

#include <cassert>
#include <cstdint>
#include <string>
#include <string_view>

struct Key {
	std::string_view note_name;
	int octave;
	// freq_factor holds the frequency relative to A4.
	double freq_factor;

	bool is_sharp() const {
		return note_name.length() == 2;
	}

	std::string display_name() const;
};

// KeyIndex represents the index of a key starting at C0 and ending at B8 (key_index_max).
enum class KeyIndex : std::int8_t {};

// key_index_max is the highest value that should be passed as a KeyIndex.
constexpr auto key_index_max = KeyIndex((12 * 9) - 1);

template <typename T>
bool key_index_valid(T value) {
	return value > 0 && value <= T(key_index_max);
}

template <typename T>
KeyIndex to_key_index(T value) {
	assert(key_index_valid(value));
	return KeyIndex(value);
}

inline KeyIndex &operator++(KeyIndex &idx) {
	idx = KeyIndex(std::int8_t(idx) + 1);
	return idx;
}

inline KeyIndex &operator--(KeyIndex &idx) {
	idx = KeyIndex(std::int8_t(idx) - 1);
	return idx;
}

// key_by_index returns a key by its index (computed at compile time).
const Key &key_by_index(KeyIndex idx);
