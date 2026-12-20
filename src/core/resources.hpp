#pragma once

#include <optional>
#include <string>
#include <tl/expected.hpp>

namespace seq {
std::optional<std::string_view> get_resource(const std::string &filename);
} // namespace seq::editor
