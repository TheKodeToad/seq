#include <SDL3/SDL.h>

#include <array>

#include "resources.hpp"
#include "editor_resources.gen.hpp"

std::span<const Resource> editor_resources() {
	return editor_resources_array;
}
