#include <assert.h>
#include <stdlib.h>

#include <fmt/base.h>

#include "project.hpp"

enum ProjectActionType {
	PROJECT_ACTION_CREATE_CHANNEL,
	PROJECT_ACTION_DELETE_CHANNEL,
	PROJECT_ACTION_CREATE_NOTE,
	PROJECT_ACTION_DELETE_NOTE,
};

struct CreateChannelAction {
	size_t idx;
};

struct DeleteChannelAction {
	size_t idx;
	ProjectChannel channel;
};

struct CreateDeleteNoteAction {
	size_t channel_idx;
	size_t start_col;
	SequenceNote note;
};

struct ProjectAction {
	ProjectActionType type;
	union {
		CreateChannelAction create_channel;
		DeleteChannelAction delete_channel;
		CreateDeleteNoteAction create_delete_note;
	} d;
};

static void project_action_deinit(const ProjectAction *action) {
	switch (action->type) {
	case PROJECT_ACTION_DELETE_CHANNEL:
		free(action->d.delete_channel.channel.grid.items);
		break;
	default:
		break;
	}
}

static ProjectChannel project_release_channel(Project *project, size_t idx) {
	ProjectChannel result = project->channels.items[idx];

	ProjectChannel *target = &project->channels.items[idx];
	memmove(target, target + 1, project->channels.count - idx - 1);

	return result;
}

static void project_action_apply(const ProjectAction *action, Project *project) {
	switch (action->type) {
	case PROJECT_ACTION_CREATE_CHANNEL: {
		const CreateChannelAction *create_channel_action = &action->d.create_channel;
		project_insert_channel_untracked(project, create_channel_action->idx);
		break;
	}
	case PROJECT_ACTION_DELETE_CHANNEL: {
		const DeleteChannelAction *delete_channel_action = &action->d.delete_channel;
		project_release_channel(project, delete_channel_action->idx);
		break;
	}
	case PROJECT_ACTION_CREATE_NOTE:
	case PROJECT_ACTION_DELETE_NOTE: {
		const CreateDeleteNoteAction *create_delete_note = &action->d.create_delete_note;
		ProjectChannel *channel = &project->channels.items[create_delete_note->channel_idx];
		if (action->type == PROJECT_ACTION_CREATE_NOTE) {
			project_channel_create_note_untracked(channel, create_delete_note->start_col, create_delete_note->note);
		} else {
			project_channel_delete_note_untracked(channel, create_delete_note->start_col, create_delete_note->note.key, NULL);
		}
		break;
	}
	}
}

static void project_action_rollback(const ProjectAction *action, Project *project) {
	switch (action->type) {
	case PROJECT_ACTION_CREATE_CHANNEL: {
		const CreateChannelAction *create_channel = &action->d.create_channel;
		project_delete_channel_untracked(project, create_channel->idx);
		break;
	}
	case PROJECT_ACTION_DELETE_CHANNEL: {
		const DeleteChannelAction *delete_channel = &action->d.delete_channel;
		ProjectChannel *channel = project_insert_channel_untracked(project, delete_channel->idx);
		*channel = delete_channel->channel;
		break;
	}
	case PROJECT_ACTION_CREATE_NOTE:
	case PROJECT_ACTION_DELETE_NOTE:
		const CreateDeleteNoteAction *create_delete_note = &action->d.create_delete_note;
		ProjectChannel *channel = &project->channels.items[create_delete_note->channel_idx];
		if (action->type == PROJECT_ACTION_CREATE_NOTE) {
			project_channel_delete_note_untracked(channel, create_delete_note->start_col, create_delete_note->note.key, NULL);
		} else {
			project_channel_create_note_untracked(channel, create_delete_note->start_col, create_delete_note->note);
		}
		break;
	}
}

void project_channel_deinit(ProjectChannel *channel) {
	free(channel->grid.items);
}

Project project_init() {
	Project result = {.bpm = 480};
	project_create_channel_untracked(&result);
	return result;
}

void project_deinit(const Project *project) {
	for (size_t i = 0; i < project->channels.count; ++i) {
		project_channel_deinit(&project->channels.items[i]);
	}

	free(project->channels.items);

	for (size_t i = 0; i < project->history.count; ++i) {
		project_action_deinit(&project->history.items[i]);
	}

	free(project->history.items);
}

bool project_can_undo(const Project *project) {
	return project->next_action > 0;
}

bool project_can_redo(const Project *project) {
	return project->next_action < project->history_count;
}

bool project_has_unsaved_changes(const Project *project) {
	return project->last_save < project->next_action;
}

void project_undo(Project *project) {
	assert(project_can_undo(project));

	--project->next_action;
	project_action_rollback(&project->history.items[project->next_action], project);
}

void project_redo(Project *project) {
	assert(project_can_redo(project));

	project_action_apply(&project->history.items[project->next_action], project);
	++project->next_action;
}

int project_samples_per_beat(const Project *project, int samples_per_second) {
	return samples_per_second * 60 / project->bpm;
}

SequenceReadError project_load(Project *project, FILE *file) {
	*project = Project{0};

	auto header_result = read_sequence_header(file);
	if (!header_result.is_ok()) {
		return header_result.error();
	}

	const SequenceHeader &header = header_result.value();
	project->bpm = header.bpm;

	for (const auto &channel : header.channels) {
		ProjectChannel *new_channel = project_create_channel_untracked(project);
		new_channel->voice = channel.voice;
	}

	std::size_t col = 0;
	while (true) {
		auto event_result = read_sequence_event(file, header.version_major);
		if (!event_result.is_ok()) {
			if (event_result.error() == SEQUENCE_READ_ERR_END_OF_EVENTS) {
				break;
			}

			return event_result.error();
		}

		const SequenceEvent &event = event_result.value();

		switch (event.type()) {
		case SequenceEvent::rest:
			col += event.get<SequenceEvent::rest>();
			break;
		case SequenceEvent::note:
			const SequenceNote &note = event.get<SequenceEvent::note>();

			if (event.channel_idx > project->channels.count) {
				return SEQUENCE_READ_ERR_INVALID_EVENT_DATA;
			}

			project_channel_create_note_untracked(&project->channels.items[event.channel_idx], col, note);
			break;
		}
	}

	return SEQUENCE_READ_OK;
}

SequenceWriteError project_save(const Project *project, FILE *file) {
	std::vector<SequenceHeader::Channel> channels;
	channels.reserve(project->channels.count);

	for (size_t i = 0; i < project->channels.count; ++i) {
		channels.push_back(SequenceHeader::Channel{
			.voice = {project->channels.items[i].voice}
		});
	}

	auto write_result = write_sequence_header(
		SequenceHeader{
			.version_major = 0, // it doesn't matter (it's a shame we can't omit this in C++ (or maybe we can))
			.bpm = (uint16_t)project->bpm,
			.channels = std::move(channels),
		},
		file
	);
	if (!write_result.is_ok()) {
		return write_result.error();
	}

	bool done = false;
	std::uint16_t rest_duration = 0;
	for (std::size_t col = 0; !done; ++col) {
		done = true;
		++rest_duration;

		for (std::uint8_t channel_idx = 0; channel_idx < project->channels.count; ++channel_idx) {
			const ProjectChannel *channel = &project->channels.items[channel_idx];
			if (col >= channel->grid.count) {
				continue;
			}

			done = false;

			ProjectChannelColumn *notes = &channel->grid.items[col];

			for (size_t i = 0; i < COUNT_OF(*notes); ++i) {
				SequenceNote *note = &(*notes)[i];
				
				if (note->duration == 0) {
					continue;
				}

				if (rest_duration != 0) {
					bool ok = write_sequence_rest_event(file, rest_duration);
					if (!ok) {
						return SEQUENCE_WRITE_ERR_IO;
					}
				}
				rest_duration = 0;

				bool ok = write_sequence_note_event(file, channel_idx, *note);
				if (!ok) {
					return SEQUENCE_WRITE_ERR_IO;
				}
			}
		}
	}

	return SEQUENCE_WRITE_OK; 
}

static void project_push_action(Project *project, ProjectAction action) {
	if (project->next_action < project->history.count) {
		for (size_t i = project->next_action; i < project->history.count; ++i) {
			project_action_deinit(&project->history.items[i]);
		}

		project->history.count = project->next_action;

	}

	++project->next_action;
	DYN_ARRAY_PUSH(&project->history, action);
}

ProjectChannel *project_create_channel(Project *project) {
	project_push_action(
		project,
		ProjectAction{
			PROJECT_ACTION_CREATE_CHANNEL,
			{.create_channel = CreateChannelAction{project->channels.count}}
		}
	);

	ProjectChannel *result = project_create_channel_untracked(project);
	return result;
}

ProjectChannel *project_create_channel_untracked(Project *project) {
	DYN_ARRAY_PUSH(&project->channels, ProjectChannel{});
	return &project->channels.items[project->channels.count - 1];
}

ProjectChannel *project_insert_channel_untracked(Project *project, size_t idx) {
	++project->channels.count;
	DYN_ARRAY_GROW(&project->channels);

	ProjectChannel *result = &project->channels.items[idx];
	memmove(result + 1, result, project->channels.count - idx);
	*result = ProjectChannel{};

	return result;
}

void project_delete_channel(Project *project, std::size_t idx) {
	project_push_action(
		project,
		ProjectAction{
			PROJECT_ACTION_DELETE_CHANNEL,
			{.delete_channel = {idx, project_release_channel(project, idx)}}
		}
	);
}

void project_delete_channel_untracked(Project *project, size_t idx) {
	ProjectChannel channel = project_release_channel(project, idx);
	project_channel_deinit(&channel);
}

void project_channel_create_note(ProjectChannel *channel, Project *project, size_t col, SequenceNote note) {
	project_channel_create_note_untracked(channel, col, note);

	size_t channel_idx = channel - project->channels.items;
	project_push_action(
		project,
		ProjectAction{
			PROJECT_ACTION_CREATE_NOTE,
			{.create_delete_note = {channel_idx, col, note}}
		}
	);
}

void project_channel_create_note_untracked(ProjectChannel *channel, size_t col, SequenceNote note) {
	if (col >= channel->grid.count) {
		size_t old_count = channel->grid.count;
		channel->grid.count = col + 1;

		DYN_ARRAY_GROW(&channel->grid);
		memset(&channel->grid.items[old_count], 0, (channel->grid.count - old_count) * sizeof channel->grid.items[0]);
	}

	ProjectChannelColumn *notes = &channel->grid.items[col];

	SequenceNote *free_cell = NULL;
	for (size_t i = 0; i < COUNT_OF(*notes); ++i) {
		SequenceNote *cell = &(*notes)[i];
		if (cell->key == note.key) {
			cell->duration = 0;
		}

		if (cell->duration == 0) {
			if (free_cell == NULL) {
				free_cell = cell;
			}
		}
	}

	if (free_cell != NULL) {
		*free_cell = note;
	}
}

bool project_channel_delete_note(ProjectChannel *channel, Project *project, size_t start_col, KeyIndex idx, SequenceNote *note_out) {
	size_t channel_idx = channel - project->channels.items;

	SequenceNote note_out_placeholder;
	if (note_out == NULL) {
		note_out = &note_out_placeholder;
	}

	bool removed = project_channel_delete_note_untracked(channel, start_col, idx, note_out);
	if (removed) {
		project_push_action(
			project,
			ProjectAction{
				PROJECT_ACTION_DELETE_NOTE,
				{.create_delete_note = {channel_idx, start_col, *note_out}}
			}
		);
	}

	return false;
}

bool project_channel_delete_note_untracked(ProjectChannel *channel, size_t col, KeyIndex idx, SequenceNote *note_out) {
	// FIXME: eurgh...
	if (col >= channel->grid.count) {
		return false;
	}

	ProjectChannelColumn *notes = &channel->grid.items[col];

	// TODO: shrink grid
	for (size_t i = 0; i < COUNT_OF(*notes); ++i) {
		SequenceNote *cell = &(*notes)[i];

		if (cell->key == idx) {
			if (note_out != NULL) {
				*note_out = *cell;
			}
			cell->duration = 0;
			return true;
		}
	}

	return false;
}
