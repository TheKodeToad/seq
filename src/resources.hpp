#pragma once

#include <optional>
#include <span>
#include <string_view>

std::optional<std::span<const char>> resource_by_name(std::string_view name);
