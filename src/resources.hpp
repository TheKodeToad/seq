#pragma once

#include <span>
#include <string_view>

#include "src/misc.hpp"

Opt<std::span<const char>> resource_by_name(std::string_view name);
