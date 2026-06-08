#pragma once

#include <span>
#include <string_view>
#include <utility>

std::pair<std::span<const char>, bool> resource_by_name(std::string_view name);
