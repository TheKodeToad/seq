#pragma once

struct EditorFrameContext;
struct SDL_FRect;

void update_toolbar(const EditorFrameContext &ctx, SDL_FRect bounds);

void render_toolbar(const EditorFrameContext &ctx, SDL_FRect bounds);

void render_toolbar_tooltips(const EditorFrameContext &ctx, SDL_FRect bounds);
