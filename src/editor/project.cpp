#include <cassert>
#include <fstream>
#include <variant>

#include <fmt/base.h>

#include "project.hpp"

namespace seq::editor {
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
	SequenceNote note;

	void apply(Project &project) const {
		project.channels()[channel_idx].create_note_untracked(start_col, note);
	}

	void rollback(Project &project) const {
		project.channels()[channel_idx].delete_note_untracked(start_col, note.key);
	}
};

struct DeleteNote {
	std::size_t channel_idx;
	std::size_t start_col;
	SequenceNote note;

	void apply(Project &project) const {
		project.channels()[channel_idx].delete_note_untracked(start_col, note.key);
	}

	void rollback(Project &project) const {
		project.channels()[channel_idx].create_note_untracked(start_col, note);
	}
};

struct UpdateNote {
	std::size_t channel_idx;
	std::size_t source_col;
	SequenceNote source_note;
	std::size_t target_col;
	SequenceNote target_note;

	void apply(Project &project) const {
		ProjectChannel &channel = project.channels()[channel_idx];
		channel.delete_note_untracked(source_col, source_note.key);
		channel.create_note_untracked(target_col, target_note);
	}

	void rollback(Project &project) const {
		ProjectChannel &channel = project.channels()[channel_idx];
		channel.delete_note_untracked(target_col, target_note.key);
		channel.create_note_untracked(source_col, source_note);
	}
};

struct UpdateVoice {
	std::size_t channel_idx;
	Voice old_voice;
	Voice new_voice;

	void apply(Project &project) const {
		ProjectChannel &channel = project.channels()[channel_idx];
		channel.voice = new_voice;
	}

	void rollback(Project &project) const {
		ProjectChannel &channel = project.channels()[channel_idx];
		channel.voice = old_voice;
	}
};
} // namespace

using AnyAction = std::variant<
	CreateChannel,
	DeleteChannel,
	CreateNote,
	DeleteNote,
	UpdateNote,
	UpdateVoice>;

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

Project::Project(Project &&) noexcept = default;

Project::~Project() = default;

Project &Project::operator=(Project &&) noexcept = default;

void Project::set_path(std::filesystem::path path) {
	_path = std::move(path);
	_temp_path = _path;
	_temp_path += ".tmp";
	_filename = _path.filename().u8string();
}

misc::Result<Project, SequenceReadError> Project::load(std::filesystem::path path) {
	using enum SequenceReadError;

	Project result;
	// HACK: we always create an initial channel, but we don't want this as it'll be there in addition to the file's channels
	result._channels.clear();
	result.set_path(std::move(path));

	std::ifstream file{result._path, std::ios::binary};
	if (!file.is_open()) {
		return misc::err(io);
	}

	auto header_result = read_sequence_header(file);
	if (!header_result.is_ok()) {
		return misc::err(header_result.error());
	}

	const SequenceHeader &header = header_result.value();
	result.bpm = header.bpm;

	for (const auto &channel : header.channels) {
		result.create_channel_untracked().voice = channel.voice;
	}

	std::size_t col = 0;
	while (true) {
		auto event_result = read_sequence_event(file, header.version_major);
		if (!event_result.is_ok()) {
			if (event_result.error() == SequenceReadError::end_of_events) {
				break;
			}

			return misc::err(event_result.error());
		}

		const SequenceEvent &event = event_result.value();

		switch (event.type()) {
		case SequenceEvent::rest:
			col += event.get<SequenceEvent::rest>();
			break;
		case SequenceEvent::note:
			const SequenceNote &note = event.get<SequenceEvent::note>();

			if (event.channel_idx > result._channels.size()) {
				return misc::err(invalid_event_data);
			}

			result._channels[event.channel_idx].create_note_untracked(col, note);
			break;
		}
	}

	// NOTE: without this, fail() may remain true due to the end of the file being reached
	file.clear();

	file.close();
	if (file.fail()) {
		return misc::err(io);
	}

	return result;
}

misc::Result<misc::Unit, SequenceWriteError> Project::save() {
	using enum SequenceWriteError;

	assert(!_path.empty());

	std::filesystem::path tmp_path = _path;
	tmp_path += std::string_view{".tmp"};

	std::ofstream file{tmp_path, std::ios::binary};
	if (!file.is_open()) {
		return misc::err(io);
	}

	std::vector<SequenceHeader::Channel> channels;
	channels.reserve(_channels.size());

	for (const auto &channel : _channels) {
		channels.push_back(SequenceHeader::Channel{.voice = {channel.voice}});
	}

	auto write_result = write_sequence_header(
		SequenceHeader{
			.version_major = 0, // it doesn't matter (it's a shame we can't omit this in C++ (or maybe we can))
			.bpm = std::uint16_t(bpm),
			.channels = std::move(channels),
		},
		file
	);
	if (!write_result.is_ok()) {
		return misc::err(write_result.error());
	}

	std::uint16_t rest_duration = 0;
	for (std::size_t col = 0;; ++col) {
		bool done = true;

		for (std::uint8_t channel_idx = 0; channel_idx < std::uint8_t(_channels.size()); ++channel_idx) {
			const auto &channel = _channels[channel_idx];
			if (col >= channel.column_count()) {
				continue;
			}

			done = false;

			ProjectChannel::Column notes = channel.notes_starting_at(col);

			for (const auto &note : notes) {
				if (note.duration == 0) {
					continue;
				}

				if (rest_duration != 0) {
					bool ok = write_sequence_rest_event(file, rest_duration);
					if (!ok) {
						return misc::err(io);
					}
				}
				rest_duration = 0;

				bool ok = write_sequence_note_event(file, channel_idx, note);
				if (!ok) {
					return misc::err(io);
				}
			}
		}

		if (done) {
			break;
		}

		++rest_duration;
	}

	file.close();
	if (file.fail()) {
		return misc::err(io);
	}

	_last_save = _next_action;

	std::error_code err_code;
	std::filesystem::rename(tmp_path, _path, err_code);
	if (err_code.value() != 0) {
		return misc::err(io);
	}

	return misc::Unit{};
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
	_history[_next_action].rollback(*this);
}

void Project::redo() {
	assert(can_redo());

	_history[_next_action].apply(*this);
	++_next_action;
}

void Project::push_action(Action action) {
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
	return _channels.emplace_back();
}

ProjectChannel &Project::active_channel() {
	return _channels[_active_channel_idx];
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

ProjectChannel::ProjectChannel() {
#ifdef NDEBUG
	_grid.reserve(4096);
#endif
}

void ProjectChannel::update_voice(Project &project, Voice voice) {
	Voice old_voice = std::move(this->voice);
	this->voice = voice;

	auto idx = std::size_t(this - project.channels().data());
	project.push_action(UpdateVoice{
		.channel_idx = idx,
		.old_voice = old_voice,
		.new_voice = std::move(voice),
	});
}

std::size_t ProjectChannel::column_count() const {
	return _grid.size();
}

ProjectChannel::Column ProjectChannel::notes_starting_at(std::size_t col) const {
	if (col >= _grid.size()) {
		return {};
	}

	return _grid[col];
}

bool ProjectChannel::create_note(Project &project, std::size_t col, SequenceNote note) {
	if (!create_note_untracked(col, note)) {
		return false;
	}

	auto idx = std::size_t(this - project.channels().data());
	project.push_action(CreateNote{
		.channel_idx = idx,
		.start_col = col,
		.note = note,
	});
	return true;
}

bool ProjectChannel::create_note_untracked(std::size_t col, SequenceNote note) {
	if (col >= _grid.size()) {
		_grid.resize(col + 1);
	}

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

std::pair<SequenceNote, bool> ProjectChannel::delete_note(Project &project, std::size_t start_col, KeyIndex idx) {
	auto channel_idx = std::size_t(this - project.channels().data());

	auto [note, removed] = delete_note_untracked(start_col, idx);
	if (removed) {
		project.push_action(DeleteNote{
			.channel_idx = channel_idx,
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

	// TODO: shrink grid
	for (auto &note : _grid[start_col]) {
		if (note.key == idx) {
			SequenceNote old_note = note;
			note.duration = 0;
			return {old_note, true};
		}
	}

	return {SequenceNote{}, false};
}

void ProjectChannel::update_note(
	Project &project,
	std::size_t source_col,
	KeyIndex source_key,
	std::size_t target_col,
	SequenceNote target_props
) {
	auto [removed_note, ok] = delete_note_untracked(source_col, source_key);
	create_note_untracked(target_col, target_props);

	auto idx = std::size_t(this - project.channels().data());
	project.push_action(UpdateNote{
		.channel_idx = idx,
		.source_col = source_col,
		.source_note = removed_note,
		.target_col = target_col,
		.target_note = target_props,
	});
}
} // namespace seq::editor
