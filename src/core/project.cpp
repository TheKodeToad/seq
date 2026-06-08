#include <cassert>

#include "project.hpp"

ProjectTrack::ProjectTrack() {
#ifdef NDEBUG
	_grid.reserve(4096);
#endif
}

const ProjectTrack::Column &ProjectTrack::column(int col_idx) const {
	assert(col_idx >= 0);

	if (col_idx >= int(_grid.size())) {
		static const Column empty{};
		return empty;
	}

	return _grid[col_idx];
}

void ProjectTrack::place_note(int col_idx, Note note) {
	assert(col_idx >= 0);

	if (col_idx >= int(_grid.size())) {
		_grid.resize(col_idx + 1);
	}

	Column &col = _grid[col_idx];

	Note *free_cell = nullptr;
	for (auto &cell : col) {
		if (cell.duration == 0) {
			free_cell = &cell;
		}
	}

	if (free_cell != nullptr) {
		*free_cell = std::move(note);
	}
}
