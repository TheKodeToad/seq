#include <algorithm>
#include <cassert>
#include <fstream>
#include <optional>
#include <utility>
#include <variant>

#include <SDL3/SDL.h>
#include <fmt/base.h>

#include "project.hpp"
#include "src/misc/misc.hpp"

namespace seq::editor {
namespace {
struct UpdateProjectProps {
	std::optional<ProjectProperties> old_props;
	std::optional<ProjectProperties> new_props;

	void apply(Project *project) {
		assert(new_props.has_value() && !old_props.has_value());

		old_props = std::move(project->props_untracked());
		project->props_untracked() = std::move(new_props.value());
		new_props = std::nullopt;
	}

	void rollback(Project *project) {
		assert(old_props.has_value() && !new_props.has_value());

		new_props = std::move(project->props_untracked());
		project->props_untracked() = std::move(old_props.value());
		old_props = std::nullopt;
	}
};

struct UpdateProjectLength {
	std::size_t old_length;
	std::size_t new_length;
	std::vector<std::vector<ProjectChannel::Column>> removed_cols;

	void apply(Project *project) const {
		project->set_length_untracked(new_length);
	}

	void rollback(Project *project) const {
		project->set_length_untracked(old_length);
		if (old_length > new_length) {
			assert(removed_cols.size() == project->channels().size());
			for (std::size_t i = 0; i < removed_cols.size(); ++i) {
				ProjectChannel &channel = project->channels()[i];
				channel.overwrite_columns_untracked(new_length, removed_cols[i]);
			}
		}
	}
};

struct CreateChannel {
	std::size_t idx;

	static void apply(Project *project) {
		project->create_channel_untracked();
		project->set_active_channel(project->channels().size() - 1);
	}

	void rollback(Project *project) const {
		project->delete_channel_untracked(idx);
	}
};

struct DeleteChannel {
	std::size_t idx;
	ProjectChannel::Snapshot snapshot;

	void apply(Project *project) {
		snapshot = std::move(project->channels()[idx]).snapshot();
		project->delete_channel_untracked(idx);
	}

	void rollback(Project *project) {
		project->insert_channel_untracked(idx).restore(std::move(snapshot));
		project->set_active_channel(project->channels().size() - 1);
	}
};

struct CreateNote {
	std::size_t channel_idx;
	std::size_t start_col;
	SequenceNote note;

	void apply(Project *project) const {
		project->set_active_channel(channel_idx);
		project->channels()[channel_idx].create_note_untracked(start_col, note);
	}

	void rollback(Project *project) const {
		project->set_active_channel(channel_idx);
		project->channels()[channel_idx].delete_note_untracked(start_col, note.key);
	}
};

struct DeleteNote {
	std::size_t channel_idx;
	std::size_t start_col;
	SequenceNote note;

	void apply(Project *project) const {
		project->set_active_channel(channel_idx);
		project->channels()[channel_idx].delete_note_untracked(start_col, note.key);
	}

	void rollback(Project *project) const {
		project->set_active_channel(channel_idx);
		project->channels()[channel_idx].create_note_untracked(start_col, note);
	}
};

struct UpdateNote {
	std::size_t channel_idx;
	std::size_t source_col;
	SequenceNote source_note;
	std::size_t target_col;
	SequenceNote target_note;

	void apply(Project *project) const {
		project->set_active_channel(channel_idx);

		ProjectChannel &channel = project->channels()[channel_idx];
		channel.delete_note_untracked(source_col, source_note.key);
		channel.create_note_untracked(target_col, target_note);
	}

	void rollback(Project *project) const {
		project->set_active_channel(channel_idx);

		ProjectChannel &channel = project->channels()[channel_idx];
		channel.delete_note_untracked(target_col, target_note.key);
		channel.create_note_untracked(source_col, source_note);
	}
};

struct UpdateChannelProps {
	std::size_t channel_idx;
	std::optional<ProjectChannelProperties> old_props;
	std::optional<ProjectChannelProperties> new_props;

	void apply(Project *project) {
		project->set_active_channel(channel_idx);

		assert(new_props.has_value() && !old_props.has_value());

		ProjectChannel &channel = project->channels()[channel_idx];
		old_props = std::move(channel.props_untracked());
		channel.props_untracked() = std::move(new_props.value());
		new_props = std::nullopt;
	}

	void rollback(Project *project) {
		project->set_active_channel(channel_idx);

		assert(old_props.has_value() && !new_props.has_value());

		ProjectChannel &channel = project->channels()[channel_idx];
		new_props = std::move(channel.props_untracked());
		channel.props_untracked() = std::move(old_props.value());
		old_props = std::nullopt;
	}
};

struct UpdateVoice {
	std::size_t channel_idx;
	std::optional<Voice> old_voice;
	std::optional<Voice> new_voice;

	void apply(Project *project) {
		project->set_active_channel(channel_idx);

		assert(new_voice.has_value() && !old_voice.has_value());

		ProjectChannel &channel = project->channels()[channel_idx];
		old_voice = std::move(channel.voice_untracked());
		channel.voice_untracked() = std::move(new_voice.value());
		new_voice = std::nullopt;
	}

	void rollback(Project *project) {
		project->set_active_channel(channel_idx);

		assert(old_voice.has_value() && !new_voice.has_value());

		ProjectChannel &channel = project->channels()[channel_idx];
		new_voice = std::move(channel.voice_untracked());
		channel.voice_untracked() = std::move(old_voice.value());
		old_voice = std::nullopt;
	}
};

struct MoveRegion {
	std::size_t channel_idx;
	SDL_Rect source;
	SDL_Point target;
	std::vector<ProjectChannel::Column> old_source_columns;
	std::vector<ProjectChannel::Column> old_target_columns;

	void apply(Project *project) {
		project->set_active_channel(channel_idx);

		ProjectChannel &channel = project->channels()[channel_idx];

		assert(old_source_columns.empty());
		assert(old_target_columns.empty());
		auto source_range = channel.notes_starting_in_range(source.x, source.w);
		old_source_columns = {source_range.begin(), source_range.end()};

		std::span<const ProjectChannel::Column> target_range;
		if (target.x < 0) {
			target_range = channel.notes_starting_in_range(0, source.w);
		} else {
			target_range = channel.notes_starting_in_range(
				target.x,
				std::min(std::size_t(source.w), project->length() - target.x)
			);
		}
		old_target_columns = {target_range.begin(), target_range.end()};

		channel.move_region_untracked(source, target);
	}

	void rollback(Project *project) {
		project->set_active_channel(channel_idx);

		ProjectChannel &channel = project->channels()[channel_idx];

		channel.overwrite_columns_untracked(source.x, old_source_columns);
		if (target.x < 0) {
			channel.overwrite_columns_untracked(0, old_target_columns);
		} else {
			channel.overwrite_columns_untracked(target.x, old_target_columns);
		}
		old_source_columns = {};
		old_target_columns = {};
	}
};

struct CloneRegion {
	std::size_t channel_idx;
	SDL_Rect source;
	SDL_Point target;
	std::vector<ProjectChannel::Column> old_target_columns;

	void apply(Project *project) {
		project->set_active_channel(channel_idx);

		ProjectChannel &channel = project->channels()[channel_idx];

		assert(old_target_columns.empty());

		std::span<const ProjectChannel::Column> range;
		if (target.x < 0) {
			range = channel.notes_starting_in_range(0, source.w);
		} else {
			range = channel.notes_starting_in_range(
				target.x,
				std::min(std::size_t(source.w), project->length() - target.x)
			);
		}
		old_target_columns = {range.begin(), range.end()};

		channel.clone_region_untracked(source, target);
	}

	void rollback(Project *project) {
		project->set_active_channel(channel_idx);

		ProjectChannel &channel = project->channels()[channel_idx];

		if (target.x < 0) {
			channel.overwrite_columns_untracked(0, old_target_columns);
		} else {
			channel.overwrite_columns_untracked(target.x, old_target_columns);
		}
		old_target_columns = {};
	}
};

struct OverwriteColumns {
	std::size_t channel_idx;
	std::size_t start_col;
	std::vector<ProjectChannel::Column> old_columns;
	std::vector<ProjectChannel::Column> new_columns{};

	void apply(Project *project) {
		project->set_active_channel(channel_idx);

		assert(old_columns.empty());

		ProjectChannel &channel = project->channels()[channel_idx];

		auto range = channel.notes_starting_in_range(start_col, new_columns.size());
		old_columns = {range.begin(), range.end()};

		channel.overwrite_columns_untracked(start_col, new_columns);
		new_columns = {};
	}

	void rollback(Project *project) {
		project->set_active_channel(channel_idx);

		assert(new_columns.empty());

		ProjectChannel &channel = project->channels()[channel_idx];

		auto range = channel.notes_starting_in_range(start_col, old_columns.size());
		new_columns = {range.begin(), range.end()};

		channel.overwrite_columns_untracked(start_col, old_columns);
		old_columns = {};
	}
};

struct AdjustRegionDuration {
	std::size_t channel_idx;
	SDL_Rect region;
	std::vector<ProjectChannel::Column> old_columns;
	int difference;

	void apply(Project *project) {
		project->set_active_channel(channel_idx);

		ProjectChannel &channel = project->channels()[channel_idx];

		assert(old_columns.empty());
		auto range = channel.notes_starting_in_range(region.x, region.w);
		old_columns = {range.begin(), range.end()};

		channel.adjust_region_duration_untracked(region, difference);
	}

	void rollback(Project *project) {
		project->set_active_channel(channel_idx);

		ProjectChannel &channel = project->channels()[channel_idx];

		channel.overwrite_columns_untracked(region.x, old_columns);
		old_columns = std::vector<ProjectChannel::Column>{};
	}
};

struct ClearRegion {
	std::size_t channel_idx;
	SDL_Rect region;
	std::vector<ProjectChannel::Column> old_columns;

	void apply(Project *project) {
		project->set_active_channel(channel_idx);

		ProjectChannel &channel = project->channels()[channel_idx];

		assert(old_columns.empty());
		auto old_range = channel.notes_starting_in_range(region.x, region.w);
		old_columns = {old_range.begin(), old_range.end()};

		channel.clear_region_untracked(region);
	}

	void rollback(Project *project) {
		project->set_active_channel(channel_idx);

		ProjectChannel &channel = project->channels()[channel_idx];

		channel.overwrite_columns_untracked(region.x, old_columns);
		old_columns = std::vector<ProjectChannel::Column>{};
	}
};
} // namespace

using AnyAction = std::variant<
	UpdateProjectProps,
	UpdateProjectLength,
	CreateChannel,
	DeleteChannel,
	CreateNote,
	DeleteNote,
	UpdateNote,
	UpdateChannelProps,
	UpdateVoice,
	MoveRegion,
	CloneRegion,
	OverwriteColumns,
	AdjustRegionDuration,
	ClearRegion>;

class Project::Action : public AnyAction {
public:
	using AnyAction::AnyAction;

	void apply(Project *project) {
		std::visit([&](auto &value) { value.apply(project); }, *this);
	}

	void rollback(Project *project) {
		std::visit([&](auto &value) { value.rollback(project); }, *this);
	}
};

// NOTE: now that Action is a complete type, we can define the constructors
// the compiler freaks out if the constructors are inline (or not specified at all) since std::vector wants a proper declaration of Action

Project::Project() {
	create_channel_untracked();
}

Project::Project(Project &&) noexcept = default;

Project::~Project() = default;

Project &Project::operator=(Project &&) noexcept = default;

void Project::set_path(std::filesystem::path path) {
	_path = std::move(path);
	_temp_path = _path;
	_temp_path += ".tmp";
	_filename = _path.filename().u8string();
}

tl::expected<Project, SequenceReadError> Project::load(std::filesystem::path path) {
	using enum SequenceReadError;

	Project result;
	result._pristine = false;
	// HACK: we always create an initial channel, but we don't want this as it'll be there in addition to the file's channels
	result._channels.clear();
	result.set_path(std::move(path));

	std::ifstream file{result._path, std::ios::binary};
	if (!file.is_open()) {
		return tl::unexpected(io);
	}

	auto header_result = read_sequence_header(file);
	if (!header_result.has_value()) {
		return tl::unexpected(header_result.error());
	}

	SequenceHeader &header = header_result.value();
	result._props = ProjectProperties{
		.tempo = header.tempo,
		.tuning = header.tuning,
	};
	result.set_length_untracked(std::max<std::uint32_t>(1, header.length));

	for (auto &channel_desc : header.channels) {
		auto &channel = result.create_channel_untracked();
		channel.voice_untracked() = std::move(channel_desc.voice);
		channel.props_untracked() = ProjectChannelProperties{
			.color = channel_desc.color,
		};
	}

	std::size_t col = 0;
	while (true) {
		auto event_result = read_sequence_event(file, header.version_major);
		if (!event_result.has_value()) {
			if (event_result.error() == SequenceReadError::end_of_events) {
				break;
			}

			return tl::unexpected(event_result.error());
		}

		const SequenceEvent &event = event_result.value();

		switch (event.type()) {
		case SequenceEvent::rest:
			col += event.get<SequenceEvent::rest>();
			if (col >= result.length()) {
				// TODO: remove this at some point when all files are migrated (this software only exists on my PC at the time of writing)
				if (header.length == 0) {
					result.set_length_untracked(col + 1);
				} else {
					return tl::unexpected(events_exceed_length);
				}
			}
			break;
		case SequenceEvent::note:
			const SequenceNote &note = event.get<SequenceEvent::note>();

			if (event.channel_idx > result._channels.size()) {
				return tl::unexpected(invalid_event_data);
			}

			result._channels[event.channel_idx].create_note_untracked(col, note);
			break;
		}
	}

	// TODO: remove this at some point, it's just for older files (created in early dev builds)
	if (result.length() == 0) {
		result._length = col + 1;
	}

	// NOTE: without this, fail() may remain true due to the end of the file being reached
	file.clear();

	file.close();
	if (file.fail()) {
		return tl::unexpected(io);
	}

	return result;
}

std::string_view Project::display_filename() const {
	if (_path.empty()) {
		return "Untitled Sequence";
	} else {
		return misc::u8_to_char_string_view(_filename);
	}
}

std::string_view Project::display_filename_without_extension() const {
	std::string_view filename = display_filename();
	std::string_view optional_prefix = ".seq";
	if (filename.ends_with(optional_prefix)) {
		return filename.substr(0, filename.size() - optional_prefix.size());
	}
	return filename;
}

tl::expected<void, SequenceWriteError> Project::save() {
	using enum SequenceWriteError;

	assert(!_path.empty());

	std::filesystem::path tmp_path = _path;
	tmp_path += std::string_view{".tmp"};

	std::ofstream file{tmp_path, std::ios::binary};
	if (!file.is_open()) {
		return tl::unexpected(io);
	}

	std::vector<SequenceHeader::Channel> channels;
	channels.reserve(_channels.size());

	for (const auto &channel : _channels) {
		channels.push_back(SequenceHeader::Channel{
			.voice = channel.voice(),
			.color = channel.props().color,
		});
	}

	auto write_result = write_sequence_header(
		SequenceHeader{
			.version_major = 0, // it doesn't matter (shuttup warnings)
			.tempo = _props.tempo,
			.length = std::uint32_t(_length),
			.tuning = _props.tuning,
			.channels = std::move(channels),
		},
		file
	);
	if (!write_result.has_value()) {
		return tl::unexpected(write_result.error());
	}

	std::uint16_t rest_duration = 0;
	for (std::size_t col = 0; col < _length; ++col) {
		for (std::uint8_t channel_idx = 0; channel_idx < std::uint8_t(_channels.size()); ++channel_idx) {
			const auto &channel = _channels[channel_idx];

			ProjectChannel::Column notes = channel.notes_starting_at(col);

			for (const auto &note : notes) {
				if (note.duration == 0) {
					continue;
				}

				if (rest_duration != 0) {
					bool ok = write_sequence_rest_event(file, rest_duration);
					if (!ok) {
						return tl::unexpected(io);
					}
				}
				rest_duration = 0;

				bool ok = write_sequence_note_event(file, channel_idx, note);
				if (!ok) {
					return tl::unexpected(io);
				}
			}
		}

		++rest_duration;
	}

	file.close();
	if (file.fail()) {
		return tl::unexpected(io);
	}

	_last_save = _next_action;

	std::error_code err_code;
	std::filesystem::rename(tmp_path, _path, err_code);
	if (err_code.value() != 0) {
		return tl::unexpected(io);
	}

	_pristine = false;
	return {};
}

bool Project::has_unsaved_changes() const {
	return _last_save != _next_action;
}

bool Project::can_undo() const {
	return _next_action > 0;
}

bool Project::can_redo() const {
	return _next_action < _history.size();
}

void Project::undo() {
	assert(can_undo());

	--_next_action;
	_history[_next_action].rollback(this);
}

void Project::redo() {
	assert(can_redo());

	_history[_next_action].apply(this);
	++_next_action;
}

void Project::update_props(ProjectProperties props) {
	ProjectProperties old_props = std::move(_props);
	_props = std::move(props);
	push_action(UpdateProjectProps{
		.old_props = std::move(old_props),
		.new_props = std::nullopt,
	});
}

void Project::set_length(std::size_t length) {
	std::size_t old_length = _length;
	std::vector<std::vector<ProjectChannel::Column>> removed_cols;
	if (length < old_length) {
		removed_cols.reserve(_channels.size());
		for (std::size_t i = 0; i < _channels.size(); ++i) {
			auto range = _channels[i].notes_starting_in_range(length, old_length - length);
			removed_cols.emplace_back(range.begin(), range.end());
		}
	}

	push_action(UpdateProjectLength{
		.old_length = old_length,
		.new_length = length,
		.removed_cols = std::move(removed_cols),
	});

	set_length_untracked(length);
}

void Project::set_length_untracked(std::size_t length) {
	for (auto &channel : _channels) {
		channel.resize(length);
	}
	_length = length;
}

std::span<ProjectChannel> Project::channels() {
	return _channels;
}

std::span<const ProjectChannel> Project::channels() const {
	return _channels;
}

ProjectChannel &Project::create_channel() {
	ProjectChannel &result = create_channel_untracked();
	push_action(CreateChannel{
		.idx = _channels.size() - 1,
	});
	return result;
}

ProjectChannel &Project::create_channel_untracked() {
	ProjectChannel &result = _channels.emplace_back(_length);

	ChannelColor color{};
	if (_channels.size() > 1) {
		ProjectChannel &last_channel = _channels[_channels.size() - 2];
		auto new_color = ChannelColor(int(last_channel.props().color) + 1);
		if (misc::contains(all_channel_colors, new_color)) {
			color = new_color;
		}
	}
	result.props_untracked().color = color;

	return result;
}

ProjectChannel &Project::active_channel() {
	return _channels[_active_channel_idx];
}

ProjectChannel &Project::insert_channel_untracked(std::size_t idx) {
	ProjectChannel &result = *_channels.emplace(_channels.begin() + std::ptrdiff_t(idx), _length);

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
	_channels.erase(_channels.begin() + std::ptrdiff_t(idx));

	if (_channels.empty()) {
		create_channel_untracked();
	} else if (
		_active_channel_idx > idx
		|| (_active_channel_idx == idx && _active_channel_idx == _channels.size())
	) {
		--_active_channel_idx;
	}
}

bool Project::set_solo_channel(std::size_t idx) {
	bool changed = false;

	for (std::size_t channel_idx = 0; channel_idx < _channels.size(); ++channel_idx) {
		ProjectChannel &channel = _channels[channel_idx];

		bool should_mute = channel_idx != idx;
		if (channel.muted != should_mute) {
			changed = true;
		}
		channel.muted = should_mute;
	}

	return changed;
}

void Project::push_action(Action action) {
	_pristine = false;
	if (can_redo()) {
		if (_last_save > _next_action) {
			// the point in history where the file was saved is lost forever, this will make it take as good as forever to make the unsaved indicator go away
			_last_save = std::numeric_limits<std::size_t>::max();
		}
		_history.resize(_next_action);
	}

	++_next_action;
	_history.emplace_back(std::move(action));
}

ProjectChannel::ProjectChannel(std::size_t length) {
	_grid.resize(length);
}

void ProjectChannel::update_props(Project *project, ProjectChannelProperties new_props) {
	ProjectChannelProperties old_props = std::move(_props);
	_props = std::move(new_props);

	project->push_action(UpdateChannelProps{
		.channel_idx = index_within(*project),
		.old_props = std::move(old_props),
		.new_props = std::nullopt,
	});
}

void ProjectChannel::update_voice(Project *project, Voice new_voice) {
	Voice old_voice = std::move(_voice);
	_voice = std::move(new_voice);

	project->push_action(UpdateVoice{
		.channel_idx = index_within(*project),
		.old_voice = std::move(old_voice),
		.new_voice = std::nullopt,
	});
}

const ProjectChannel::Column &ProjectChannel::notes_starting_at(std::size_t col) const {
	return _grid[col];
}

std::span<const ProjectChannel::Column> ProjectChannel::notes_starting_in_range(std::size_t start, std::size_t count) const {
	return {&_grid[start], count};
}

std::vector<ProjectChannel::Column> ProjectChannel::notes_starting_in_rect(SDL_Rect rect) const {
	assert(rect.w >= 0);

	auto view = notes_starting_in_range(rect.x, rect.w);
	std::vector<ProjectChannel::Column> result{view.begin(), view.end()};

	for (auto &col : result) {
		for (auto &note : col) {
			if (note.duration == 0) {
				continue;
			}
			if (int(note.key) < rect.y || int(note.key) >= rect.y + rect.h) {
				note.duration = 0;
			}
		}
	}

	return result;
}

bool ProjectChannel::create_note(Project *project, std::size_t col, SequenceNote note) {
	if (!create_note_untracked(col, note)) {
		return false;
	}

	project->push_action(CreateNote{
		.channel_idx = index_within(*project),
		.start_col = col,
		.note = note,
	});
	return true;
}

bool ProjectChannel::create_note_untracked(std::size_t col, SequenceNote note) {
	Column &notes = _grid[col];

	for (auto &cell : notes) {
		if (cell.duration != 0 && cell.key == note.key) {
			return false;
		}
	}

	for (auto &cell : notes) {
		if (cell.duration == 0) {
			cell = std::move(note);
			return true;
		}
	}

	return false;
}

std::pair<SequenceNote, bool> ProjectChannel::delete_note(Project *project, std::size_t start_col, KeyIndex idx) {
	auto [note, removed] = delete_note_untracked(start_col, idx);
	if (removed) {
		project->push_action(DeleteNote{
			.channel_idx = index_within(*project),
			.start_col = start_col,
			.note = note,
		});
	}

	return {note, removed};
}

std::pair<SequenceNote, bool> ProjectChannel::delete_note_untracked(std::size_t start_col, KeyIndex idx) {
	// FIXME: eurgh...
	if (start_col >= _grid.size()) {
		return {SequenceNote{}, false};
	}

	for (auto &note : _grid[start_col]) {
		if (note.duration == 0) {
			continue;
		}

		if (note.key == idx) {
			SequenceNote old_note = note;
			note.duration = 0;

			return {old_note, true};
		}
	}

	return {SequenceNote{}, false};
}

void ProjectChannel::update_note(
	Project *project,
	std::size_t source_col,
	KeyIndex source_key,
	std::size_t target_col,
	SequenceNote target_props
) {
	auto [removed_note, ok] = delete_note_untracked(source_col, source_key);
	create_note_untracked(target_col, target_props);

	if (removed_note == target_props && source_col == target_col) {
		return;
	}

	project->push_action(UpdateNote{
		.channel_idx = index_within(*project),
		.source_col = source_col,
		.source_note = removed_note,
		.target_col = target_col,
		.target_note = target_props,
	});
}

void ProjectChannel::overwrite_column_untracked(std::size_t col, Column notes) {
	_grid[col] = notes;
}

void ProjectChannel::overwrite_columns_untracked(std::size_t start, std::span<const Column> notes) {
	for (std::size_t col = 0; col < notes.size(); ++col) {
		overwrite_column_untracked(start + col, notes[col]);
	}
}

void ProjectChannel::overlay_column_untracked(std::size_t col, const Column &notes, int row_offset) {
	for (const auto &note : notes) {
		int new_row = int(note.key) + row_offset;
		if (!valid_key_index(new_row)) {
			continue;
		}

		SequenceNote offset_note = note;
		offset_note.key = KeyIndex(new_row);
		create_note_untracked(col, offset_note);
	}
}

void ProjectChannel::overlay_columns(Project *project, int start, std::span<const Column> notes, int row_offset) {
	std::size_t start_idx = std::max(start, 0);
	std::size_t end_idx = std::min(start_idx + notes.size(), _grid.size());
	std::vector<Column> old_columns{_grid.begin() + std::ptrdiff_t(start_idx), _grid.begin() + std::ptrdiff_t(end_idx)};

	overlay_columns_untracked(start, notes, row_offset);

	project->push_action(OverwriteColumns{
		.channel_idx = index_within(*project),
		.start_col = start_idx,
		.old_columns = old_columns,
	});
}

void ProjectChannel::overlay_columns_untracked(int start, std::span<const Column> notes, int row_offset) {
	for (std::size_t col = std::max(0, -start); col < std::min(notes.size(), _grid.size() - start); ++col) {
		if (start + col < 0) {
			continue;
		}
		overlay_column_untracked(start + col, notes[col], row_offset);
	}
}

void ProjectChannel::move_region(Project *project, SDL_Rect source, SDL_Point target) {
	if (source.x == target.x && source.y == target.y) {
		return;
	}

	MoveRegion action{
		.channel_idx = index_within(*project),
		.source = source,
		.target = target,
		.old_source_columns = {},
		.old_target_columns = {},
	};
	action.apply(project);
	project->push_action(std::move(action));
}

void ProjectChannel::move_region_untracked(SDL_Rect source, SDL_Point target) {
	translate_region(source, target, false);
}

void ProjectChannel::clone_region(Project *project, SDL_Rect source, SDL_Point target) {
	CloneRegion action{
		.channel_idx = index_within(*project),
		.source = source,
		.target = target,
		.old_target_columns = {},
	};
	action.apply(project);
	project->push_action(std::move(action));
}

void ProjectChannel::clone_region_untracked(SDL_Rect source, SDL_Point target) {
	translate_region(source, target, true);
}

void ProjectChannel::adjust_region_duration(Project *project, SDL_Rect region, int difference) {
	auto range = notes_starting_in_range(region.x, region.w);
	std::vector<Column> old_columns{range.begin(), range.end()};

	adjust_region_duration_untracked(region, difference);

	if (difference == 0) {
		return;
	}

	project->push_action(AdjustRegionDuration{
		.channel_idx = index_within(*project),
		.region = region,
		.old_columns = std::move(old_columns),
		.difference = difference,
	});
}

void ProjectChannel::adjust_region_duration_untracked(SDL_Rect region, int difference) {
	assert(region.x >= 0 && region.y >= 0);
	assert(region.w >= 0 && region.h >= 0);
	if (region.w == 0 || region.h == 0) {
		return;
	}
	assert(region.x + region.w <= int(_grid.size()));
	assert(valid_key_index(region.y + region.h - 1));

	auto end = std::size_t(region.x + region.w);
	for (std::size_t col = region.x; col < end; ++col) {
		Column &notes = _grid[col];
		for (SequenceNote &note : notes) {
			if (note.duration == 0) {
				continue;
			}

			if (int(note.key) >= region.y && int(note.key) < region.y + region.h) {
				int new_duration = int(note.duration) + difference;
				new_duration = std::clamp<int>(new_duration, 1, SequenceNote::max_duration);
				note.duration = SequenceNote::Duration(new_duration);
			}
		}
	}
}

void ProjectChannel::clear_region(Project *project, SDL_Rect region) {
	if (region.w == 0) {
		return;
	}

	auto range = notes_starting_in_range(region.x, region.w);
	std::vector<Column> old_columns{range.begin(), range.end()};

	clear_region_untracked(region);

	project->push_action(ClearRegion{
		.channel_idx = index_within(*project),
		.region = region,
		.old_columns = std::move(old_columns),
	});
}

void ProjectChannel::clear_region_untracked(SDL_Rect region) {
	assert(region.x >= 0 && region.y >= 0);
	assert(region.w >= 0 && region.h >= 0);
	if (region.w == 0 || region.h == 0) {
		return;
	}
	assert(valid_key_index(region.y + region.h - 1));

	auto end = std::size_t(region.x + region.w);
	for (std::size_t col = region.x; col < end; ++col) {
		Column &notes = _grid[col];
		for (SequenceNote &note : notes) {
			if (int(note.key) >= region.y && int(note.key) < region.y + region.h) {
				note.duration = 0;
			}
		}
	}
}

void ProjectChannel::resize(std::size_t length) {
	_grid.resize(length);
}

std::size_t ProjectChannel::index_within(const Project &project) const {
	return std::size_t(this - project.channels().data());
}

void ProjectChannel::translate_region(SDL_Rect source, SDL_Point target, bool keep_original) {
	assert(source.x >= 0 && source.y >= 0);
	assert(source.w >= 0 && source.h >= 0);
	if (source.w == 0 || source.h == 0) {
		return;
	}
	assert(source.x + source.w <= int(_grid.size()));
	assert(source.y + source.h - 1 <= int(key_index_max));
	if (source.x == target.x && source.y == target.y) {
		return;
	}

	// NOTE: if we're moving to the right, we need to copy from right-to-left to avoid notes being processed multiple times
	bool reverse = target.x > source.x;

	for (std::size_t i = 0; i < std::size_t(source.w); ++i) {
		std::size_t col = reverse ? source.w - 1 - i : i;
		std::size_t source_col = source.x + col;

		if (source_col >= _grid.size()) {
			continue;
		}

		Column notes = notes_starting_at(source_col);
		if (!keep_original) {
			_grid[source_col] = {};
		}
		for (const SequenceNote &note : notes) {
			if (note.duration == 0) {
				continue;
			}

			if (int(note.key) < source.y || int(note.key) >= source.y + source.h) {
				if (!keep_original) {
					create_note_untracked(source_col, note);
				}
				continue;
			}

			if (target.x < 0 && std::size_t(-target.x) > col) {
				// it's going off the left...
				continue;
			}
			if (target.x + col >= _grid.size()) {
				// it's going off the right...
				continue;
			}

			std::size_t target_col = target.x + col;
			SequenceNote target_note = note;

			int new_row = int(note.key) + (target.y - source.y);
			if (!valid_key_index(new_row)) {
				continue;
			}

			target_note.key = KeyIndex(new_row);

			create_note_untracked(target_col, target_note);
		}
	}
}
} // namespace seq::editor
