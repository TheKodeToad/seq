#pragma once

#include <array>
#include <cstdint>
#include <vector>

#include "key.hpp"

class ProjectTrack {
public:
	ProjectTrack();

	struct Note {
		KeyIndex key;
		// duration is the duration of the note, or 0 if there is no note.
		std::uint8_t duration;
	};

	static constexpr int max_column_notes = 16;
	using Column = std::array<Note, max_column_notes>;

	// column returns the column of notes at the provided x position.
	// It is legal to pass 0 or above, but no negative indices are allowed.
	const Column &column(int col_idx) const;

	void place_note(int col_idx, Note note);

private:
	std::vector<Column> _grid;
};

class Project {
public:
	ProjectTrack main_track;
};
