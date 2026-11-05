#pragma once

struct SDL_FRect;

namespace seq::editor::ui {
struct Context;

void toolbar(Context *ctx, SDL_FRect bounds);
} // namespace seq::editor::ui
