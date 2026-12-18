cmake_minimum_required(VERSION 3.31.6)
project(seq LANGUAGES C CXX)

set(CMAKE_INCLUDE_CURRENT_DIR ON)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(SDL3 REQUIRED)
find_package(SDL3_ttf REQUIRED)
find_package(SDL3_image REQUIRED)
find_package(fmt REQUIRED)
find_package(tl-expected REQUIRED)

add_subdirectory(tools)

set(EDITOR_RES_DIR ${PROJECT_SOURCE_DIR}/src/editor/res)
set(EDITOR_RESOURCES 
	font_ui.ttf
	icon_channel_ghost_notes_off.png
	icon_channel_ghost_notes_on.png
	icon_channel_muted.png
	icon_channel_unmuted.png
	icon_clock_digits.png
	icon_dropdown.png
	icon_envelope_restart_point.png
	icon_file_export.png
	icon_file_new.png
	icon_file_open.png
	icon_file_save.png
	icon_file_save_as.png
	icon_message_box_error.png
	icon_message_box_warning.png
	icon_pause.png
	icon_play.png
	icon_playhead_stem.png
	icon_preferences.png
	icon_properties.png
	icon_redo.png
	icon_resize_horizontal.png
	icon_rewind.png
	icon_selection_clear.png
	icon_selection_duration.png
	icon_selection_move.png
	icon_set_envelope.png
	icon_set_envelope_done.png
	icon_tab_close.png
	icon_tab_close_unsaved.png
	icon_tab_left.png
	icon_tab_playing.png
	icon_tab_right.png
	icon_theme_dark.png
	icon_theme_follow_device.png
	icon_theme_light.png
	icon_tick.png
	icon_undo.png
	icon_wave_custom.png
	icon_wave_pulse.png
	icon_wave_saw.png
	icon_wave_sine.png
	icon_wave_tri.png
	theme_dark.ini
	theme_light.ini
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
	src/core/sequence.hpp
	src/core/sequence_io.cpp
	src/core/sound.cpp
	src/core/sound.hpp
	src/editor/config.cpp
	src/editor/config.hpp
	src/editor/editor.cpp
	src/editor/editor.hpp
	src/editor/export.cpp
	src/editor/export.hpp
	src/editor/project.cpp
	src/editor/project.hpp
	src/editor/resources.cpp
	src/editor/resources.hpp
	src/editor/sdl_util.cpp
	src/editor/sdl_util.hpp
	src/editor/ui/envelope_editor.cpp
	src/editor/ui/envelope_editor.hpp
	src/editor/ui/piano_roll.cpp
	src/editor/ui/piano_roll.hpp
	src/editor/ui/preferences.cpp
	src/editor/ui/preferences.hpp
	src/editor/ui/sequence_properties.cpp
	src/editor/ui/sequence_properties.hpp
	src/editor/ui/side_pane.cpp
	src/editor/ui/side_pane.hpp
	src/editor/ui/tab_strip.cpp
	src/editor/ui/tab_strip.hpp
	src/editor/ui/theme.cpp
	src/editor/ui/theme.hpp
	src/editor/ui/toolbar.cpp
	src/editor/ui/toolbar.hpp
	src/editor/ui/ui.cpp
	src/editor/ui/ui.hpp
	src/misc/ini.cpp
	src/misc/ini.hpp
	src/misc/io.cpp
	src/misc/io.hpp
	src/misc/misc.hpp
	src/platform/platform.cpp
	src/platform/platform.hpp

	${PROJECT_BINARY_DIR}/editor_resources.gen.hpp
)
target_link_libraries(seq SDL3::SDL3 SDL3_ttf::SDL3_ttf SDL3_image::SDL3_image fmt::fmt tl::expected)

if(MSVC)
	target_compile_options(seq PRIVATE /W4 /permissive-)
else()
	target_compile_options(seq PRIVATE -Wall -Wextra -pedantic-errors -Werror=switch)
endif()

option(ASAN "Use address sanitizer in Debug Builds" ON)
if(ASAN)
	if(MSVC)
		target_compile_options(seq PRIVATE $<$<CONFIG:Debug>:/fsanitize=address>)
	else()
		target_compile_options(seq PRIVATE $<$<CONFIG:Debug>:-fsanitize=address,undefined>)
		target_link_options(seq PRIVATE $<$<CONFIG:Debug>:-fsanitize=address,undefined>)
	endif()
endif()

target_compile_options(seq PRIVATE $<$<CONFIG:Debug>:-D_GLIBCXX_DEBUG> -DWIN32_LEAN_AND_MEAN -DNOMINMAX)
