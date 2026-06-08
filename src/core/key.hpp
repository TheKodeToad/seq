#pragma once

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
using KeyIndex = int;

// key_index_max is the highest value that should be passed as a KeyIndex.
constexpr KeyIndex key_index_max = (12 * 9) - 1;

// key_by_index returns a key by its index (computed at compile time).
const Key &key_by_index(KeyIndex idx);
