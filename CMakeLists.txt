# Strife 360: Crispy Doom 7.2's Strife for the Xbox 360, built with xsdk and SDL-xenon (README.md), as Heretic 360 and
# Hexen 360 are.
#
#   cmake -S . -B build -G Ninja -DCMAKE_TOOLCHAIN_FILE=$HOME/xsdk/cmake/xsdk.cmake \
#     -DSDL3_DIR=$HOME/SDL-xenon/build-xsdk -DCMAKE_BUILD_TYPE=Release
#   cmake --build build
#
# That makes build/strife.xex.
cmake_minimum_required(VERSION 3.25)
project(strife360 C)

find_package(SDL3 CONFIG REQUIRED)

# Crispy Doom's sources, as released but for a few lines (README.md, "What changed in Crispy Doom's code").
file(GLOB CRISPY_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/*.c")
file(GLOB STRIFE_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/strife/*.c")
# d_main.c includes strife_icon.c itself.
list(FILTER STRIFE_SOURCES EXCLUDE REGEX "strife_icon\\.c$")
# Crispy Doom's OPL library: the music player's chip (Nuked OPL3) and its timing; opl_sdl.c's place is taken by
# xenon/opl_xsdk.c.
file(GLOB OPL_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/opl/*.c")
# The Xbox 360's side: video, controller, sound, timer, system, and stubs for what's left out. i_vorbis.c builds
# third_party/stb_vorbis.c, the Veteran Edition soundtrack's decoder.
file(GLOB PORT_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/xenon/*.c")

add_executable(strife ${PORT_SOURCES} ${CRISPY_SOURCES} ${STRIFE_SOURCES} ${OPL_SOURCES})
set_target_properties(strife PROPERTIES C_STANDARD 17 C_EXTENSIONS ON)
# xenon/ first: its headers replace Crispy Doom's SDL2 ones (i_swap.h, i_input.h, i_joystick.h, the textscreen
# headers) and give config.h.
target_include_directories(strife PRIVATE
	"${CMAKE_CURRENT_SOURCE_DIR}/xenon"
	"${CMAKE_CURRENT_SOURCE_DIR}/src"
	"${CMAKE_CURRENT_SOURCE_DIR}/src/strife"
	"${CMAKE_CURRENT_SOURCE_DIR}/opl"
	"${CMAKE_CURRENT_SOURCE_DIR}/third_party")
target_compile_definitions(strife PRIVATE STRIFE360)
# Crispy Doom's own code builds with warnings on PowerPC; they're shown, not fatal.
target_compile_options(strife PRIVATE -Wall -Wno-unused-parameter -fno-strict-aliasing)
target_link_libraries(strife PRIVATE SDL3::SDL3-static)

# Writes strife_shaders.h, with blit_vert, blit_frag (point or filtered), sharp_frag (sharp bilinear) and crt_frag.
xsdk_add_shaders(strife xenon/blit.vert xenon/blit.frag xenon/sharp.frag xenon/crt.frag)
# A title ID of its own ("ST36"; Heretic 360's is "H360", Hexen 360's "HX36") and the name Aurora and the dashboard
# show.
xsdk_add_xex(strife TITLE_ID 0x53543336 NAME "Strife" VERSION 0.6.2.0)
