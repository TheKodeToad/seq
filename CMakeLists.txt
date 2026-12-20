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

set(RES_DIR ${PROJECT_SOURCE_DIR}/res)
set(RESOURCES 
	editor/font_ui.ttf
	editor/icon_channel_ghost_notes_off.png
	editor/icon_channel_ghost_notes_on.png
	editor/icon_channel_muted.png
	editor/icon_channel_unmuted.png
	editor/icon_clock_digits.png
	editor/icon_dropdown.png
	editor/icon_envelope_restart_point.png
	editor/icon_file_export.png
	editor/icon_file_new.png
	editor/icon_file_open.png
	editor/icon_file_save.png
	editor/icon_file_save_as.png
	editor/icon_message_box_error.png
	editor/icon_message_box_warning.png
	editor/icon_pause.png
	editor/icon_play.png
	editor/icon_playhead_stem.png
	editor/icon_preferences.png
	editor/icon_properties.png
	editor/icon_redo.png
	editor/icon_resize_horizontal.png
	editor/icon_rewind.png
	editor/icon_selection_clear.png
	editor/icon_selection_duration.png
	editor/icon_selection_move.png
	editor/icon_set_envelope.png
	editor/icon_set_envelope_done.png
	editor/icon_tab_close.png
	editor/icon_tab_close_unsaved.png
	editor/icon_tab_left.png
	editor/icon_tab_playing.png
	editor/icon_tab_right.png
	editor/icon_theme_dark.png
	editor/icon_theme_follow_device.png
	editor/icon_theme_light.png
	editor/icon_tick.png
	editor/icon_undo.png
	editor/icon_wave_custom.png
	editor/icon_wave_pulse.png
	editor/icon_wave_saw.png
	editor/icon_wave_sine.png
	editor/icon_wave_tri.png
	editor/theme_dark.ini
	editor/theme_light.ini
)
set(RESOURCES_PREFIXED ${EDITOR_RESOURCES})
list(TRANSFORM RESOURCES_PREFIXED PREPEND ${RES_DIR}/)

add_custom_command(
	OUTPUT ${PROJECT_BINARY_DIR}/resources.gen.hpp
	DEPENDS resource_bundler ${RESOURCES_PREFIXED}
	COMMAND resource_bundler ${PROJECT_BINARY_DIR}/resources.gen.hpp embedded_resources ${RESOURCES}
	WORKING_DIRECTORY ${RES_DIR}
	VERBATIM
)

add_executable(seq 
	src/core/key.cpp
	src/core/key.hpp
	src/core/resources.cpp
	src/core/resources.hpp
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

	$<$<NOT:$<CONFIG:DEBUG>>:${PROJECT_BINARY_DIR}/resources.gen.hpp>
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

target_compile_definitions(
	seq 
	PRIVATE 
	$<IF:$<CONFIG:DEBUG>,SEQ_RESOURCES_DIR="${RES_DIR}",SEQ_EMBED_RESOURCES>
)
