#include <array>
#include <span>
#include <string_view>
#include <initializer_list>
#include <unordered_map>

#include <SDL3/SDL.h>

#include "resources.hpp"

struct Resource {
	std::string_view name;
	std::initializer_list<char> data;
};

const auto resources_data = std::to_array<Resource>({
#include "resources.gen.hpp"
});

static std::unordered_map<std::string_view, Resource> compute_resource_lookup() {
	std::unordered_map<std::string_view, Resource> result;

	for (const auto &resource : resources_data) {
		result[resource.name] = resource;
	}

	return result;
}

static const auto resource_lookup = compute_resource_lookup();

std::optional<std::span<const char>> resource_by_name(std::string_view name) {
	auto iter = resource_lookup.find(name);
	if (iter ==  resource_lookup.end()) {
		return std::nullopt;
	}

	const auto &resource = iter->second;
	return std::span<const char>{resource.data.begin(), resource.data.end()};
}
