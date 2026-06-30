#pragma once

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#include "src/core/sequence.hpp"
#include "src/core/sound.hpp"
#include "src/misc/containers.hpp"

struct Project;
struct ProjectChannel;

#define PROJECT_CHANNEL_COLUMN_MAX_NOTES 16

typedef SequenceNote ProjectChannelColumn[PROJECT_CHANNEL_COLUMN_MAX_NOTES];

struct ProjectChannel {
	Voice voice;
	ChannelState state;
	DynArray(ProjectChannelColumn) grid;
};

void project_channel_deinit(ProjectChannel *channel);

void project_channel_create_note(ProjectChannel *channel, Project *project, size_t col, SequenceNote note);

void project_channel_create_note_untracked(ProjectChannel *channel, size_t col, SequenceNote note);

bool project_channel_delete_note(ProjectChannel *channel, Project *project, size_t col, KeyIndex key_idx, SequenceNote *note_out);

bool project_channel_delete_note_untracked(ProjectChannel *channel, size_t col, KeyIndex key_idx, SequenceNote *note_out);

struct ProjectAction;

struct Project {
	int bpm;

	DynArray(ProjectChannel) channels;
	size_t active_channel_idx;

	DynArray(ProjectAction) history;
	size_t history_count;
	size_t history_cap;
	size_t next_action;
	size_t last_save;
};

Project project_init();

void project_deinit(const Project *project);

SequenceReadError project_load(Project *project, FILE *file);

SequenceWriteError project_save(const Project *project, FILE *file);

// project_can_undo returns true if an undo is currently possible.
bool project_can_undo(const Project *project);

// project_can_redo returns true if a redo is currently possible.
bool project_can_redo(const Project *project);

bool project_has_unsaved_changes(const Project *history);

// project_undo rolls back the last applied change to the project.
void project_undo(Project *project);

// project_redo reapplies the last undone change to the project.
void project_redo(Project *project);

int project_samples_per_beat(const Project *project, int samples_per_second);

bool project_can_create_channel(const Project *project);

ProjectChannel *project_create_channel(Project *project);

ProjectChannel *project_create_channel_untracked(Project *project);

ProjectChannel *project_insert_channel_untracked(Project *project, size_t idx);

void project_delete_channel(Project *project, size_t idx);

void project_delete_channel_untracked(Project *project, size_t idx);
