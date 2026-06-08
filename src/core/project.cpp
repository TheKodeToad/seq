#include <cassert>

#include "project.hpp"

ProjectTrack::ProjectTrack() {
	_grid.reserve(4096);
}

ProjectTrack::Note &ProjectTrack::note_at(int x, int y) const {
	assert(x >= 0);
	assert(y >= 0 && y <= key_index_max);

	if (x >= int(_grid.size())) {
		return;
	}

	return _grid[x][y];
}

void ProjectTrack::place_note(int x, int y, Note note) {
	assert(x >= 0);
	assert(y >= 0 && y <= key_index_max);

	if (x >= int(_grid.size())) {
		_grid.resize(x + 1);
	}

	_grid[x][y] = std::move(note);
}
