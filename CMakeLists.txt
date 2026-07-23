cmake_minimum_required(VERSION 3.31.6)
project(seq LANGUAGES C CXX)

set(CMAKE_INCLUDE_CURRENT_DIR ON)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)

find_package(SDL3 REQUIRED)
find_package(SDL3_ttf REQUIRED)
find_package(SDL3_image REQUIRED)
add_subdirectory(external/fmt)

add_subdirectory(tools)

set(EDITOR_RES_DIR ${PROJECT_SOURCE_DIR}/src/editor/res)
set(EDITOR_RESOURCES 
	ui.ttf
	add.png
	clock_digits.png
	file_new.png
	file_open.png
	file_save.png
	file_save_as.png
	undo.png
	redo.png
	pause.png
	play.png
	playhead_stem.png
	rewind.png
	wave_pulse.png
)
set(EDITOR_RESOURCES_PREFIXED ${EDITOR_RESOURCES})
list(TRANSFORM EDITOR_RESOURCES_PREFIXED PREPEND ${EDITOR_RES_DIR}/)

add_custom_command(
	OUTPUT ${PROJECT_BINARY_DIR}/editor_resources.gen.hpp
	DEPENDS resource_bundler ${EDITOR_RESOURCES_PREFIXED}
	COMMAND resource_bundler ${PROJECT_BINARY_DIR}/editor_resources.gen.hpp editor_resources_array ${EDITOR_RESOURCES}
	WORKING_DIRECTORY ${EDITOR_RES_DIR}
	VERBATIM
)

add_executable(seq 
	src/core/key.cpp
	src/core/key.hpp
	src/core/sound.hpp
	src/core/sound.cpp
	src/core/sequence.hpp
	src/core/sequence_io.cpp
	src/editor/editor.cpp
	src/editor/editor.hpp
	src/editor/piano_roll.cpp
	src/editor/piano_roll.hpp
	src/editor/project.cpp
	src/editor/project.hpp
	src/editor/resources.cpp
	src/editor/resources.hpp
	src/editor/sdl_util.cpp
	src/editor/sdl_util.hpp
	src/editor/toolbar.cpp
	src/editor/toolbar.hpp
	src/misc/misc.hpp
	src/misc/result.hpp
	${PROJECT_BINARY_DIR}/editor_resources.gen.hpp
)
target_link_libraries(seq SDL3::SDL3 SDL3_ttf::SDL3_ttf SDL3_image::SDL3_image fmt::fmt)

if(MSVC)
	target_compile_options(seq PRIVATE /W4 /permissive-)
else()
	target_compile_options(seq PRIVATE -Wall -Wextra -pedantic-errors)
endif()

option(ASAN "Use address sanitizer in Debug Builds" ON)
if(CMAKE_BUILD_TYPE STREQUAL "Debug")
	if(ASAN)
		if(MSVC)
			target_compile_options(seq PRIVATE /fsanitize=address)
			target_link_options(seq PRIVATE /fsanitize=address)
		else()
			target_compile_options(seq PRIVATE -fsanitize=address,undefined)
			target_link_options(seq PRIVATE -fsanitize=address,undefined)
		end()
	endif()

	target_compile_options(seq PRIVATE -D_GLIBCXX_DEBUG)
endif()
