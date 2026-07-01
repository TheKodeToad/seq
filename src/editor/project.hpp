#pragma once

#include <array>
#include <span>
#include <utility>
#include <vector>

#include "src/core/key.hpp"
#include "src/core/sequence.hpp"
#include "src/core/sound.hpp"

class Project;
class ProjectChannel;

// ProjectChannel represents a channel in a project, as well as the in-editor state.
class ProjectChannel {
public:
	ProjectChannel();

	Voice voice{VoiceType::triangle};
	ChannelState state;

	static constexpr int max_column_notes = 16;
	using Column = std::array<SequenceNote, max_column_notes>;

	std::size_t column_count() const;

	Column notes_starting_at(std::size_t col) const;

	void create_note(Project &project, std::size_t start_col, SequenceNote note);

	void create_note_untracked(std::size_t start_col, SequenceNote note);

	std::pair<SequenceNote, bool> delete_note(Project &project, std::size_t start_col, KeyIndex idx);

	std::pair<SequenceNote, bool> delete_note_untracked(std::size_t start_col, KeyIndex idx);

	struct Snapshot {
		Voice voice;
		std::vector<Column> grid;
	};

	Snapshot snapshot() && {
		return Snapshot{std::move(voice), std::move(_grid)};
	}

	void restore(Snapshot &&snapshot) {
		voice = std::move(snapshot.voice);
		_grid = std::move(snapshot.grid);
	}

private:
	std::vector<Column> _grid;
};

// Project represents a project's content as well as the in-editor state.
class Project {
public:
	Project();

	Project(const Project &) = delete;

	Project(Project &&) noexcept;

	~Project();

	Project &operator=(const Project &) = delete;

	Project &operator=(Project &&) noexcept;

	bool has_unsaved_changes() const;

	Result<Unit, SequenceReadError> load(std::FILE *file);

	Result<Unit, SequenceWriteError> save(std::FILE *file);

	// can_undo returns true if an undo is currently possible.
	bool can_undo() const;

	// can_redo returns true if a redo is currently possible.
	bool can_redo() const;

	// undo rolls back the last applied change to the project.
	void undo();

	// redo reapplies the last undone change to the project.
	void redo();

	int bpm = 480;

	int samples_per_beat(int samples_per_second) const {
		return samples_per_second * 60 / bpm;
	}

	std::span<ProjectChannel> channels() {
		return _channels;
	}

	std::span<const ProjectChannel> channels() const {
		return _channels;
	}

	ProjectChannel &create_channel();

	ProjectChannel &create_channel_untracked();

	ProjectChannel &insert_channel_untracked(std::size_t idx);

	void delete_channel(std::size_t idx);

	void delete_channel_untracked(std::size_t idx);

	ProjectChannel &active_channel() {
		return _channels[_active_channel_idx];
	}

	std::size_t active_channel_index() const {
		return _active_channel_idx;
	}

	void set_active_channel(std::size_t idx) {
		assert(idx < channels().size());
		_active_channel_idx = idx;
	}

private:
	class Action;
	friend ProjectChannel;

	void push_action(Action action);

	std::vector<Action> _history;
	std::size_t _next_action = 0;
	std::size_t _last_save = 0;

	std::vector<ProjectChannel> _channels;
	std::size_t _active_channel_idx = 0;
};
