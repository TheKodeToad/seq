#pragma once

#include <string>
#include <vector>

#include "../resources.hpp"

struct SDL_FRect;

namespace seq::editor::ui {
class Context;
struct ID;

std::size_t message_box(Context *ctx, ID id, SDL_FRect bounds, std::string title, std::string description, std::vector<std::string> buttons, ResID icon);
} // namespace seq::editor::ui
