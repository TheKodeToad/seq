#include <SDL3/SDL.h>

#include <array>

#include "resources.hpp"

namespace seq::editor {
using Resource = EditorRes;
using ResourceData = EditorResData;
#include "editor_resources.gen.hpp"

static_assert(editor_resources_array.size() == std::size_t(EditorRes::end), "There are more members in the EditorRes enum than available resources - make sure that every resource is in CMakeLists.txt");

EditorResData EditorResData::get(EditorRes id) {
	return editor_resources_array[std::size_t(id)];
}
} // namespace seq::editor
