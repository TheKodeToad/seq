#pragma once

class EditorInstance;
class EditorProgram;
struct SDL_FRect;

class Toolbar {
public:
	void render(EditorProgram &prg, EditorInstance &inst, SDL_FRect region);
};
