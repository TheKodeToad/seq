#pragma once

#include <array>
#include <cstdint>
#include <vector>

class ProjectTrack {
public:
	ProjectTrack();

	struct Note {
		// duration is the duration of the note, or 0 if there is no note.
		std::uint8_t duration;
	};

	static constexpr int max_column_notes = 12;
	using Column = std::array<Note, max_column_notes>;

	const Column &column(int x) const;
	void place_note(int x, int y, Note note);

private:
	std::vector<Column> _grid;
};

class Project {
public:
	ProjectTrack main_track;
};
