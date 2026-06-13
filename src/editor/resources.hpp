#pragma once

#include <span>
#include <string_view>

struct Resource {
	std::string_view name;
	std::span<const char> data;
};

std::span<const Resource> editor_resources();
