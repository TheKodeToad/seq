#pragma once

class EditorInstance;
class EditorProgram;
struct SDL_FRect;
struct SDL_Texture;

class Toolbar {
public:
	void render(EditorProgram &prg, EditorInstance &inst, SDL_FRect region);

private:
	SDL_Texture *play_icon(EditorInstance &inst);
	SDL_Texture *pause_icon(EditorInstance &inst);

	SDL_Texture *_play_icon = nullptr;
	SDL_Texture *_pause_icon = nullptr;
};
