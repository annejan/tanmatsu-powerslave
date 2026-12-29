# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: GPL-2.0-or-later
#
# PCExhumed, the port of PowerSlave (Exhumed) to the EDuke32 Build engine, as
# an ESP-IDF component. It comes with NBlood.
#
# NBlood/ is the unchanged upstream (a git submodule). The configure step
# copies the folders that this build needs to the build folder and changes
# the copies (copy_sources.cmake, patches.cmake). Not built:
#  - build/src/sdlayer.cpp, softsurface.cpp: port/ps_layer.cpp
#  - build/src/loguru.cpp: port/ps_log.cpp
#  - build/src/smmalloc*.cpp: port/ps_memory.cpp
#  - audiolib/src/driver_sdl.cpp: port/ps_audio.cpp
#  - exhumed/src/cd.cpp: port/ps_cd.cpp; memorystream.cpp: port/ps_film.h
#  - build/src/mmulti.cpp, communityapi.cpp, and the MIDI half of audiolib,
#    which this game does not use: port/ps_stubs.cpp
#  - OpenGL, Polymer, imgui, the map editor, network play. flac.cpp, vorbis.cpp
#    and xmp.cpp are empty without their HAVE_ defines

set(NB_SRC ${CMAKE_CURRENT_LIST_DIR}/NBlood/source)
set(NB ${CMAKE_CURRENT_BINARY_DIR}/source) # the copies

if(NOT EXISTS ${NB_SRC}/exhumed/src/exhumed.cpp)
    message(FATAL_ERROR "NBlood is missing. Run: git submodule update --init")
endif()

include(${CMAKE_CURRENT_LIST_DIR}/sources.cmake)

set(port_srcs
    port/ps_audio.cpp
    port/ps_autorun.cpp
    port/ps_cd.cpp
    port/ps_files.c
    port/ps_game.cpp
    port/ps_hot.c
    port/ps_hot_image.c
    port/ps_input.c
    port/ps_layer.cpp
    port/ps_log.cpp
    port/ps_memory.cpp
    port/ps_music.c
    port/ps_stubs.cpp
    port/ps_tanmatsu.cpp
)

set(nb_incs port/shim)
foreach(dir build/include mact/include audiolib/include glad/include voidwrap/include imgui/include
        exhumed/src build/src)
    list(APPEND nb_incs ${NB}/${dir})
endforeach()

# ESP-IDF reads this file twice; the first pass must make nothing.
if(NOT CMAKE_BUILD_EARLY_EXPANSION)
    include(${CMAKE_CURRENT_LIST_DIR}/copy_sources.cmake)
endif()

idf_component_register(
    SRCS ${nb_srcs} ${port_srcs}
    INCLUDE_DIRS port
    PRIV_INCLUDE_DIRS ${nb_incs}
    PRIV_REQUIRES badge-bsp esp_mm esp_timer esp_pm fatfs sdmmc
                  tpk_display tpk_audio tpk_sdlog tpk_crashlog tpk_badge_hid tpk_profiler
    LDFRAGMENTS linker.lf
)
if(CMAKE_BUILD_EARLY_EXPANSION)
    return()
endif()

set(PORT ${CMAKE_CURRENT_LIST_DIR}/port)
set(engine_cpp_port port/ps_audio.cpp port/ps_cd.cpp port/ps_game.cpp port/ps_layer.cpp port/ps_log.cpp port/ps_stubs.cpp port/ps_tanmatsu.cpp)

set_property(SOURCE port/ps_audio.cpp port/ps_stubs.cpp APPEND PROPERTY INCLUDE_DIRECTORIES ${NB}/audiolib/src)

# As upstream's Common.mak, for the parts that this build has. ESP-IDF turns
# jump tables off for its own code that runs without the flash cache.
set(nb_defs
    B_LITTLE_ENDIAN=1 B_BIG_ENDIAN=0 NDEBUG NOASM NETCODE_DISABLE RENDERTYPESDL=1 SDL_TARGET=2
    app_main=exhumed_app_main)
set_property(SOURCE ${nb_srcs} ${engine_cpp_port} APPEND PROPERTY COMPILE_DEFINITIONS ${nb_defs})
set_property(SOURCE ${nb_srcs} ${engine_cpp_port} APPEND PROPERTY COMPILE_OPTIONS
    -include ${PORT}/ps_prefix.h
    -funsigned-char -fno-strict-aliasing -fjump-tables -ftree-switch-conversion -O2
    $<$<COMPILE_LANGUAGE:C>:-std=gnu11>
    $<$<COMPILE_LANGUAGE:CXX>:-std=gnu++14>
    $<$<COMPILE_LANGUAGE:CXX>:-fno-exceptions>
    $<$<COMPILE_LANGUAGE:CXX>:-fno-rtti>
    $<$<COMPILE_LANGUAGE:CXX>:-fno-threadsafe-statics>)
# getpwuid(): port/ps_stubs.cpp.
set_property(SOURCE ${NB}/build/src/compat.cpp APPEND PROPERTY COMPILE_OPTIONS -include pwd.h)
# Upstream's code is not ours to fix: no warnings for it.
set_property(SOURCE ${nb_srcs} ${engine_cpp_port} APPEND PROPERTY COMPILE_OPTIONS -w)
set_property(SOURCE port/ps_input.c port/ps_files.c port/ps_memory.cpp port/ps_music.c APPEND PROPERTY COMPILE_OPTIONS -O2)

# Names without a slash, missing files and reads: port/ps_files.c. exit():
# port/ps_tanmatsu.cpp.
foreach(sym open close read lseek fopen opendir stat access unlink rename mkdir exit fflush
            sdmmc_read_sectors sdmmc_write_sectors)
    target_link_libraries(${COMPONENT_LIB} INTERFACE "-Wl,--wrap=${sym}")
endforeach()

# The busiest functions run from PSRAM: hot/functions.txt as input sections of
# hot/hot.ld.in. The project's CMakeLists.txt adds the script to the app's
# link, ahead of ESP-IDF's own, and runs hot/fill_image.py after it.
set(PS_HOT_KB 288)
target_compile_definitions(${COMPONENT_LIB} PRIVATE PS_HOT_KB=${PS_HOT_KB})
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${CMAKE_CURRENT_LIST_DIR}/hot/functions.txt)
file(STRINGS hot/functions.txt hot_lines REGEX "^[a-z]")
set(PS_HOT_INPUT "")
foreach(line ${hot_lines})
    string(REGEX REPLACE "^.* " "" name "${line}")
    string(REGEX REPLACE " .*$" "" from "${line}")
    if(from STREQUAL "maths")
        set(from "*libc.a:libm_*")
    else()
        set(from "*lib${from}.a:*")
    endif()
    # With the compiler's copies of it (.isra.0, .constprop.0, .part.0)
    string(APPEND PS_HOT_INPUT
        "        ${from}(.text.${name} .text.${name}.isra.* .text.${name}.constprop.* .text.${name}.part.* .rodata.${name})\n")
endforeach()
configure_file(hot/hot.ld.in ${CMAKE_CURRENT_BINARY_DIR}/hot.ld @ONLY)
target_link_libraries(${COMPONENT_LIB} INTERFACE "-Wl,-u,ps_hot_load" "-Wl,-u,ps_hot_image")
set_property(GLOBAL PROPERTY PS_HOT_SCRIPT ${CMAKE_CURRENT_BINARY_DIR}/hot.ld)
set_property(GLOBAL PROPERTY PS_HOT_FILL ${CMAKE_CURRENT_LIST_DIR}/hot/fill_image.py)

if(PS_RELEASE)
    target_compile_definitions(${COMPONENT_LIB} PRIVATE PS_RELEASE=1)
endif()
