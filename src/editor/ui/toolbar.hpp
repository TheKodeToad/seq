#pragma once

struct SDL_Rect;

namespace seq::editor::ui {
struct Context;

void toolbar(Context *ctx, SDL_Rect bounds);
} // namespace seq::editor::ui
