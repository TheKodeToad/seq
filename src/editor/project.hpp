#pragma once

#include <array>
#include <filesystem>
#include <span>
#include <utility>
#include <vector>

#include <tl/expected.hpp>

#include "src/core/key.hpp"
#include "src/core/sequence.hpp"
#include "src/core/sound.hpp"

struct SDL_Point;
struct SDL_Rect;

namespace seq::editor {
class Project;
class ProjectChannel;

struct ProjectProperties {
	std::uint16_t tempo = 480;
	std::uint16_t tuning = 440;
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

	// load reads a project from the specified path.
	static tl::expected<Project, SequenceReadError> load(std::filesystem::path path);

	const std::filesystem::path &path() const {
		return _path;
	}

	const std::u8string &filename() const {
		return _filename;
	}

	std::string_view display_filename() const;

	std::string_view display_filename_without_extension() const;

	void set_path(std::filesystem::path path);

	// save writes the project to the current file path (using a temporary file to avoid a partially written file).
	// It is not legal to call this function if a path has not been set - please call set_path first.
	tl::expected<void, SequenceWriteError> save();

	// pristine returns true if the project is newly created and has no history.
	bool pristine() const { return _pristine; }

	bool has_unsaved_changes() const;

	// can_undo returns true if an undo is currently possible.
	bool can_undo() const;

	// can_redo returns true if a redo is currently possible.
	bool can_redo() const;

	// undo rolls back the last applied change to the project.
	void undo();

	// redo reapplies the last undone change to the project.
	void redo();

	const ProjectProperties &props() const {
		return _props;
	}

	ProjectProperties &props_untracked() {
		return _props;
	}

	void update_props(ProjectProperties props);

	int samples_per_beat(int samples_per_second) const {
		return samples_per_second * 60 / _props.tempo;
	}

	int millis_per_beat() const {
		return 60'000 / _props.tempo;
	}

	std::size_t length() const {
		return _length;
	}

	void set_length(std::size_t length);

	void set_length_untracked(std::size_t length);

	std::span<ProjectChannel> channels();

	std::span<const ProjectChannel> channels() const;

	ProjectChannel &active_channel();

	ProjectChannel &create_channel();

	ProjectChannel &create_channel_untracked();

	ProjectChannel &insert_channel_untracked(std::size_t idx);

	void delete_channel(std::size_t idx);

	void delete_channel_untracked(std::size_t idx);

	std::size_t active_channel_index() const {
		return _active_channel_idx;
	}

	void set_active_channel(std::size_t idx) {
		assert(idx < channels().size());
		_active_channel_idx = idx;
	}

	bool set_solo_channel(std::size_t idx);

private:
	class Action;
	friend ProjectChannel;

	void push_action(Action action);

	std::filesystem::path _path;
	std::filesystem::path _temp_path;
	// NOTE: using this to avoid constant copies of the filename
	std::u8string _filename;

	ProjectProperties _props;

	bool _pristine = true;
	std::vector<Action> _history;
	std::size_t _next_action = 0;
	std::size_t _last_save = 0;

	std::size_t _length = 64;
	std::vector<ProjectChannel> _channels;
	std::size_t _active_channel_idx = 0;
};

struct ProjectChannelProperties {
	ChannelColor color{};
};

// ProjectChannel represents a channel in a project, as well as the in-editor state.
class ProjectChannel {
public:
	ProjectChannel(std::size_t length);

	bool muted = false;
	bool ghost_notes = false;
	ChannelState state;

	const ProjectChannelProperties &props() const {
		return _props;
	}

	ProjectChannelProperties &props_untracked() {
		return _props;
	}

	void update_props(Project *project, ProjectChannelProperties new_props);

	const Voice &voice() const {
		return _voice;
	}

	Voice &voice_untracked() {
		return _voice;
	}

	void update_voice(Project *project, Voice new_voice);

	static constexpr int max_column_notes = 16;
	using Column = std::array<SequenceNote, max_column_notes>;

	const Column &notes_starting_at(std::size_t col) const;

	std::span<const Column> notes_starting_in_range(std::size_t start, std::size_t count) const;

	std::vector<Column> notes_starting_in_rect(SDL_Rect rect) const;

	bool create_note(Project *project, std::size_t start_col, SequenceNote note);

	bool create_note_untracked(std::size_t start_col, SequenceNote note);

	std::pair<SequenceNote, bool> delete_note(Project *project, std::size_t start_col, KeyIndex idx);

	std::pair<SequenceNote, bool> delete_note_untracked(std::size_t start_col, KeyIndex idx);

	void update_note(
		Project *project,
		std::size_t source_col,
		KeyIndex source_key,
		std::size_t target_col,
		SequenceNote target_props
	);

	void overwrite_column_untracked(std::size_t col, Column notes);

	void overwrite_columns_untracked(std::size_t start, std::span<const Column> notes);

	void overlay_column_untracked(std::size_t col, const Column &notes, int row_offset = 0);

	void overlay_columns(Project *project, std::size_t start, std::span<const Column> notes, int row_offset = 0);

	void overlay_columns_untracked(std::size_t start, std::span<const Column> notes, int row_offset = 0);

	void move_region(Project *project, SDL_Rect source, SDL_Point target);

	void move_region_untracked(SDL_Rect source, SDL_Point target);

	void clone_region(Project *project, SDL_Rect source, SDL_Point target);

	void clone_region_untracked(SDL_Rect source, SDL_Point target);

	void adjust_region_duration(Project *project, SDL_Rect region, int difference);

	void adjust_region_duration_untracked(SDL_Rect region, int difference);

	void clear_region(Project *project, SDL_Rect region);

	void clear_region_untracked(SDL_Rect region);

	struct Snapshot {
		Voice voice;
		ProjectChannelProperties props;
		std::vector<Column> grid;
	};

	Snapshot snapshot() && {
		return Snapshot{
			std::move(_voice),
			std::move(_props),
			std::move(_grid),
		};
	}

	// NOLINTNEXTLINE cppcoreguidelines-rvalue-reference-param-not-moved
	void restore(Snapshot &&snapshot) {
		_voice = std::move(snapshot.voice);
		_props = std::move(snapshot.props);
		_grid = std::move(snapshot.grid);
	}

private:
	friend Project;

	void resize(std::size_t length);

	std::size_t index_within(const Project &project) const;

	void translate_region(SDL_Rect source, SDL_Point target, bool clone);

	Voice _voice{VoiceType::pulse};
	ProjectChannelProperties _props;
	std::vector<Column> _grid;
};
} // namespace seq::editor
