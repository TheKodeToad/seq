cmake_minimum_required(VERSION 3.31.6)
project(seq LANGUAGES C CXX)

set(CMAKE_INCLUDE_CURRENT_DIR ON)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)

find_package(SDL3 REQUIRED)
find_package(SDL3_ttf REQUIRED)
add_subdirectory(external/fmt)

add_subdirectory(tools)

add_custom_command(
	OUTPUT ${PROJECT_BINARY_DIR}/resources.gen.hpp
	DEPENDS resource_bundler res/OpenSans-Regular.ttf
	COMMAND resource_bundler ${PROJECT_BINARY_DIR}/resources.gen.hpp OpenSans-Regular.ttf
	WORKING_DIRECTORY ${PROJECT_SOURCE_DIR}/res
	VERBATIM
)

add_executable(seq 
	src/editor/editor.cpp
	src/editor/editor.hpp
	src/editor/piano_roll.cpp
	src/editor/piano_roll.hpp
	src/editor/toolbar.cpp
	src/editor/toolbar.hpp
	src/core/channel.cpp
	src/core/channel.hpp
	src/core/key.cpp
	src/core/key.hpp
	src/core/project.cpp
	src/core/project.hpp
	src/misc/misc.hpp
	src/misc/result.hpp
	src/resources.cpp
	src/resources.hpp
	src/sdl_util.cpp
	src/sdl_util.hpp
	${PROJECT_BINARY_DIR}/resources.gen.hpp
)
target_link_libraries(seq SDL3::SDL3 SDL3_ttf::SDL3_ttf fmt::fmt)
target_compile_options(seq PRIVATE -Wall -Wextra -Wpedantic)

option(ASAN "Use address sanitizer in Debug Builds" ON)
if (CMAKE_BUILD_TYPE STREQUAL "Debug")
	if (ASAN)
		target_compile_options(seq PRIVATE -fsanitize=address,undefined)
		target_link_options(seq PRIVATE -fsanitize=address,undefined)
	endif()

	target_compile_options(seq PRIVATE -D_GLIBCXX_DEBUG)
endif()
