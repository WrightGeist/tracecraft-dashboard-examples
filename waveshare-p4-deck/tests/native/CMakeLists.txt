cmake_minimum_required(VERSION 3.20)
project(endurance_preview C CXX)
set(CMAKE_CXX_STANDARD 17)
get_filename_component(DECK "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
set(LVGL_DIR "${DECK}/.pio/libdeps/waveshare_p4_lcd5_deck/lvgl")
file(GLOB_RECURSE LV_SOURCES "${LVGL_DIR}/src/*.c")
add_library(lvgl STATIC ${LV_SOURCES})
target_include_directories(lvgl PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}" "${LVGL_DIR}" "${LVGL_DIR}/..")
target_compile_definitions(lvgl PUBLIC LV_CONF_INCLUDE_SIMPLE LV_LVGL_H_INCLUDE_SIMPLE)
file(READ "${DECK}/src/ui_p4dash/p4endurance.cpp" UI_SOURCE)
file(READ "${DECK}/src/ui_p4sys/p4sys.cpp" SYSTEM_SOURCE)
string(APPEND UI_SOURCE "${SYSTEM_SOURCE}")
file(READ "${DECK}/src/ui_p4fps/p4fps.cpp" FPS_SOURCE)
string(APPEND UI_SOURCE "${FPS_SOURCE}")
string(REGEX MATCHALL "TC_CH_[A-Z0-9_]+" CHANNELS "${UI_SOURCE}")
list(REMOVE_DUPLICATES CHANNELS)
set(CHANNEL_HEADER "#pragma once\nenum {\n")
foreach(CHANNEL IN LISTS CHANNELS)
  string(APPEND CHANNEL_HEADER "${CHANNEL},\n")
endforeach()
string(APPEND CHANNEL_HEADER "};\n")
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/tc_generated.h" "${CHANNEL_HEADER}")
add_executable(endurance_preview preview.cpp
  "${DECK}/src/ui_p4dash/fonts/barlow_semibold_28.c"
  "${DECK}/src/ui_p4dash/fonts/barlow_semibold_32.c"
  "${DECK}/src/ui_p4dash/fonts/barlow_semibold_40.c"
  "${DECK}/src/ui_p4dash/fonts/barlow_bold_text_56.c"
  "${DECK}/src/ui_p4dash/fonts/barlow_bold_text_80.c"
  "${DECK}/src/ui_p4dash/fonts/barlow_bold_time_120.c"
  "${DECK}/src/ui_p4dash/fonts/barlow_bold_240.c")
target_include_directories(endurance_preview PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
target_link_libraries(endurance_preview PRIVATE lvgl)

add_executable(system_preview system_preview.cpp
  "${DECK}/src/ui_p4dash/fonts/barlow_semibold_32.c"
  "${DECK}/src/ui_p4dash/fonts/barlow_bold_text_56.c"
  "${DECK}/src/ui_p4dash/fonts/barlow_semibold_16.c"
  "${DECK}/src/ui_p4dash/fonts/barlow_semibold_22.c"
  "${DECK}/src/ui_p4dash/fonts/barlow_semibold_24.c"
  "${DECK}/src/ui_p4dash/fonts/barlow_semibold_28.c"
  "${DECK}/src/ui_p4dash/fonts/barlow_semibold_40.c")
target_include_directories(system_preview PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
target_link_libraries(system_preview PRIVATE lvgl)

add_executable(fps_preview fps_preview.cpp
  "${DECK}/src/ui_p4dash/fonts/barlow_bold_text_56.c"
  "${DECK}/src/ui_p4dash/fonts/barlow_semibold_28.c"
  "${DECK}/src/ui_p4dash/fonts/barlow_bold_240.c")
target_include_directories(fps_preview PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
target_link_libraries(fps_preview PRIVATE lvgl)
