#pragma once

class EditorProgram;
class EditorInstance;
struct SDL_FRect;

void update_toolbar(EditorProgram &prg, EditorInstance &inst, SDL_FRect bounds);

void render_toolbar(EditorProgram &prg, EditorInstance &inst, SDL_FRect bounds);

void render_toolbar_tooltips(EditorProgram &prg, EditorInstance &inst, SDL_FRect bounds);
