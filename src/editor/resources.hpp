#pragma once

#include <optional>
#include <string>
#include <tl/expected.hpp>

namespace seq::editor {
std::optional<std::string_view> editor_resource(const std::string &filename);
} // namespace seq::editor
