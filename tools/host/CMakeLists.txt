# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: GPL-2.0-or-later
#
# The game for a PC, from the badge's own sources: see run.sh and host.cpp.
cmake_minimum_required(VERSION 3.16)
project(powerslave_host C CXX)

set(COMPONENT ${CMAKE_CURRENT_LIST_DIR}/../../components/exhumed)
set(NB_SRC ${COMPONENT}/NBlood/source)
set(NB ${CMAKE_CURRENT_BINARY_DIR}/source)
set(DATA ${CMAKE_CURRENT_BINARY_DIR}/sd CACHE PATH "In place of /sd")
include(${COMPONENT}/copy_sources.cmake)
include(${COMPONENT}/sources.cmake)

set(port_srcs)
foreach(name audio autorun cd game layer log memory stubs)
    list(APPEND port_srcs ${COMPONENT}/port/ps_${name}.cpp)
endforeach()
list(APPEND port_srcs ${COMPONENT}/port/ps_music.c host.cpp)

add_executable(powerslave ${nb_srcs} ${port_srcs})
target_include_directories(powerslave PRIVATE include ${COMPONENT}/port ${COMPONENT}/port/shim)
foreach(dir build/include mact/include audiolib/include glad/include voidwrap/include imgui/include
        exhumed/src build/src audiolib/src)
    target_include_directories(powerslave PRIVATE ${NB}/${dir})
endforeach()
target_compile_definitions(powerslave PRIVATE
    B_LITTLE_ENDIAN=1 B_BIG_ENDIAN=0 NDEBUG NOASM NETCODE_DISABLE RENDERTYPESDL=1 SDL_TARGET=2
    app_main=exhumed_app_main PS_HOST PS_SD_MOUNT="${DATA}")
target_compile_options(powerslave PRIVATE -g -O2 -w -funsigned-char -fno-strict-aliasing
    $<$<COMPILE_LANGUAGE:C>:-std=gnu11> $<$<COMPILE_LANGUAGE:CXX>:-std=gnu++14 -fno-exceptions -fno-rtti>)
set_source_files_properties(${NB}/build/src/compat.cpp PROPERTIES COMPILE_OPTIONS "-include;pwd.h")
# Without ALSA's MIDI, as on the badge.
set_source_files_properties(${NB}/audiolib/src/drivers.cpp ${NB}/audiolib/src/fx_man.cpp
    PROPERTIES COMPILE_OPTIONS "-U__linux__")
# On the badge ps_files.c wraps these.
set_source_files_properties(${COMPONENT}/port/ps_music.c PROPERTIES COMPILE_DEFINITIONS
    "__real_open=open;__real_close=close;__real_read=read;__real_lseek=lseek")
target_link_options(powerslave PRIVATE -Wl,--wrap=exit)
option(SANITIZE "AddressSanitizer" OFF)
if(SANITIZE)
    target_compile_options(powerslave PRIVATE -fsanitize=address -fno-omit-frame-pointer)
    target_link_options(powerslave PRIVATE -fsanitize=address)
endif()
target_link_libraries(powerslave PRIVATE m)
