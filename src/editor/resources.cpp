#include <SDL3/SDL.h>

#include <array>

#include "resources.hpp"

using Resource = EditorRes;
using ResourceData = EditorResData;
#include "editor_resources.gen.hpp"

EditorResData EditorResData::get(EditorRes id) {
	return editor_resources_array[std::size_t(id)];
}
