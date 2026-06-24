#include <cassert>
#include <variant>

#include "project.hpp"

namespace {
struct CreateChannel {
	std::size_t idx;

	void apply(Project &project) const {
		project.create_channel_untracked();
	}

	void rollback(Project &project) const {
		project.delete_channel_untracked(idx);
	}
};

struct DeleteChannel {
	std::size_t idx;
	ProjectChannel::Snapshot snapshot;

	void apply(Project &project) {
		snapshot = std::move(project.channels()[idx]).snapshot();
		project.delete_channel_untracked(idx);
	}

	void rollback(Project &project) {
		project.insert_channel_untracked(idx).restore(std::move(snapshot));
	}
};

struct CreateNote {
	std::size_t channel_idx;
	std::size_t start_col;
	ProjectChannel::Note note;

	void apply(Project &project) const {
		project.channels()[channel_idx].place_note_untracked(start_col, note);
	}

	void rollback(Project &project) const {
		project.channels()[channel_idx].remove_note_untracked(start_col, note.key);
	}
};

struct DeleteNote {
	std::size_t channel_idx;
	std::size_t start_col;
	ProjectChannel::Note note;

	void apply(Project &project) const {
		project.channels()[channel_idx].remove_note_untracked(start_col, note.key);
	}

	void rollback(Project &project) const {
		project.channels()[channel_idx].place_note_untracked(start_col, note);
	}
};
}; // namespace

using AnyAction = std::variant<
	CreateChannel,
	DeleteChannel,
	CreateNote,
	DeleteNote>;

class Project::Action : public AnyAction {
public:
	using AnyAction::AnyAction;

	void apply(Project &project) {
		std::visit([&](auto &value) { value.apply(project); }, *this);
	}

	void rollback(Project &project) {
		std::visit([&](auto &value) { value.rollback(project); }, *this);
	}
};

// NOTE: now that Action is a complete type, we can define the constructors
// the compiler freaks out if the constructors are inline (or not specified at all) since std::vector wants a proper declaration of Action


Project::Project() {
	create_channel_untracked();
}

Project::Project(const Project&) = default;

Project::~Project() = default;

Project &Project::operator=(const Project &) = default;

bool Project::can_undo() const {
	return _next_action > 0;
}

bool Project::can_redo() const {
	return _next_action < _actions.size();
}

void Project::undo() {
	assert(can_undo());

	--_next_action;
	_actions[_next_action].rollback(*this);
}

void Project::redo() {
	assert(can_redo());

	_actions[_next_action].apply(*this);
	++_next_action;
}

void Project::push_action(Action action) {
	if (can_redo()) {
		_actions.resize(_next_action);
	}

	++_next_action;
	_actions.emplace_back(std::move(action));
}

ProjectChannel &Project::create_channel() {
	ProjectChannel &result = create_channel_untracked();
	push_action(CreateChannel{
		.idx = _channels.size() - 1,
	});
	return result;
}

ProjectChannel &Project::create_channel_untracked() {
	return _channels.emplace_back();
}

ProjectChannel &Project::insert_channel_untracked(std::size_t idx) {
	ProjectChannel &result = *_channels.emplace(_channels.begin() + idx);

	if (_active_channel_idx >= idx) {
		++_active_channel_idx;
	}

	return result;
}

void Project::delete_channel(std::size_t idx) {
	push_action(DeleteChannel{
		.idx = idx,
		.snapshot = std::move(_channels[idx]).snapshot(),
	});
	delete_channel_untracked(idx);
}

void Project::delete_channel_untracked(std::size_t idx) {
	_channels.erase(_channels.begin() + idx);

	if (_channels.size() == 0) {
		create_channel_untracked();
	} else if (
		_active_channel_idx > idx
		|| (_active_channel_idx == idx && _active_channel_idx == _channels.size())
	) {
		--_active_channel_idx;
	}
}

ProjectChannel::ProjectChannel() {
#ifdef NDEBUG
	_grid.reserve(4096);
#endif
}

ProjectChannel::Column ProjectChannel::notes_starting_at(std::size_t col) const {
	if (col >= _grid.size()) {
		return {};
	}

	return _grid[col];
}

void ProjectChannel::place_note(Project &project, std::size_t col, Note note) {
	place_note_untracked(col, note);

	auto idx = std::size_t(this - project.channels().data());
	project.push_action(CreateNote{
		.channel_idx = idx,
		.start_col = col,
		.note = note,
	});

}

void ProjectChannel::place_note_untracked(std::size_t col, Note note) {
	if (col >= _grid.size()) {
		_grid.resize(col + 1);
	}

	Column &notes = _grid[col];

	Note *free_cell = nullptr;
	for (auto &cell : notes) {
		if (cell.key == note.key) {
			cell.duration = 0;
		}

		if (cell.duration == 0) {
			if (free_cell == nullptr) {
				free_cell = &cell;
			}
		}
	}

	if (free_cell != nullptr) {
		*free_cell = std::move(note);
	}
}

std::pair<ProjectChannel::Note, bool> ProjectChannel::remove_note(Project &project, std::size_t start_col, KeyIndex idx) {
	auto channel_idx = std::size_t(this - project.channels().data());

	auto [note, removed] = remove_note_untracked(start_col, idx);
	if (removed) {
		project.push_action(DeleteNote{
			.channel_idx = channel_idx,
			.start_col = start_col,
			.note = note,
		});
	}

	return {note, removed};
}

std::pair<ProjectChannel::Note, bool> ProjectChannel::remove_note_untracked(std::size_t start_col, KeyIndex idx) {
	// FIXME: eurgh...

	if (start_col >= _grid.size()) {
		return {Note{}, false};
	}

	for (auto &note : _grid[start_col]) {
		if (note.key == idx) {
			Note old_note = note;
			note.duration = 0;
			return {old_note, true};
		}
	}

	return {Note{}, false};
}
